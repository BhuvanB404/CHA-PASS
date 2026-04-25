#include "cha/CHA.h"
#include "cha/ClassHierarchy.h"
#include "cha/VTableInfo.h"

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Plugins/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

namespace {

static bool getVCallSlotIndex(CallBase &CB, unsigned &slot) {
  Value *called = CB.getCalledOperand()->stripPointerCasts();
  auto *fnLoad = dyn_cast<LoadInst>(called);
  if (!fnLoad)
    return false;

  Value *slotPtr = fnLoad->getPointerOperand();

  auto *slotGEP = dyn_cast<GetElementPtrInst>(slotPtr);
  if (!slotGEP)
    return false;

  if (slotGEP->getNumOperands() < 2)
    return false;

  auto *idx = dyn_cast<ConstantInt>(
      slotGEP->getOperand(slotGEP->getNumOperands() - 1));
  if (!idx)
    return false;

  slot = static_cast<unsigned>(idx->getZExtValue());
  return true;
}

static bool rewriteIndirectCall(CallBase &CB, Function *target) {
  if (auto *II = dyn_cast<InvokeInst>(&CB)) {
    SmallVector<Value *, 8> args;
    for (Use &arg : II->args())
      args.push_back(arg.get());
    IRBuilder<> B(II);
    InvokeInst *directInvoke = B.CreateInvoke(
        II->getFunctionType(), target,
        II->getNormalDest(), II->getUnwindDest(), args);
    directInvoke->setCallingConv(II->getCallingConv());
    directInvoke->setAttributes(II->getAttributes());
    directInvoke->setDebugLoc(II->getDebugLoc());
    if (!II->getType()->isVoidTy())
      II->replaceAllUsesWith(directInvoke);
    II->eraseFromParent();
    return true;
  }

  auto *CI = dyn_cast<CallInst>(&CB);
  if (!CI) {
    errs() << "  skipping unknown CallBase (not yet supported)\n";
    return false;
  }

  SmallVector<Value *, 8> args;
  for (Use &arg : CI->args())
    args.push_back(arg.get());

  Value *directCallee = target;

  IRBuilder<> B(CI);
  CallInst *directCall = B.CreateCall(CI->getFunctionType(), directCallee, args);
  directCall->setCallingConv(CI->getCallingConv());
  directCall->setAttributes(CI->getAttributes());
  directCall->setTailCallKind(CI->getTailCallKind());
  directCall->setDebugLoc(CI->getDebugLoc());

  if (!CI->getType()->isVoidTy())
    CI->replaceAllUsesWith(directCall);

  CI->eraseFromParent();
  return true;
}

struct CHAModulePass : public PassInfoMixin<CHAModulePass> {

  PreservedAnalyses run(Module &M, ModuleAnalysisManager &) {
    errs() << "[CHA] analyzing module\n";

    CHAAnalysis CA;
    CA.analyze(M);

    const ClassHierarchy &CH = CA.getHierarchy();
    const VTableInfo &VTI = CA.getVTableInfo();

    errs() << "== Class Hierarchy Analysis ==\n";
    errs() << "Classes found: " << VTI.vtables.size() << "\n";

    for (auto &[cls, entry] : VTI.vtables) {
      errs() << "  class " << cls << " {\n";
      for (unsigned i = 0; i < entry.slots.size(); ++i) {
        Function *F = entry.slots[i];
        errs() << "    slot[" << i << "]: ";
        if (F)
          errs() << F->getName();
        else
          errs() << "<offset-to-top / rtti / pure>";
        errs() << "\n";
      }
      errs() << "  }\n";
    }

    errs() << "\n== Inheritance Edges ==\n";
    for (auto &[base, derived_list] : CH.children) {
      for (StringRef derived : derived_list) {
        errs() << "  " << base << " -> " << derived << "\n";
      }
    }

    // Slots 0 and 1 of each vtable are the offset-to-top entry and the RTTI
    // pointer, so the first real virtual function starts at index 2.
    DenseMap<unsigned, SmallPtrSet<Function *, 8>> slotTargets;
    for (auto &it : VTI.vtables) {
      const VTableEntry &entry = it.second;
      for (unsigned i = 2; i < entry.slots.size(); ++i) {
        Function *F = entry.slots[i];
        if (!F)
          continue;
        slotTargets[i - 2].insert(F);
      }
    }

    errs() << "\n== Devirtualization ==\n";
    bool changed = false;
    unsigned indirectCalls = 0;
    unsigned rewrittenCalls = 0;

    for (Function &F : M) {
      if (F.isDeclaration())
        continue;
      for (auto &BB : F) {
        for (auto it = BB.begin(); it != BB.end();) {
          Instruction *I = &*it++;
          auto *CB = dyn_cast<CallBase>(I);
          if (!CB || !CB->isIndirectCall())
            continue;

          ++indirectCalls;

          unsigned slot = 0;
          if (!getVCallSlotIndex(*CB, slot)) {
            errs() << "  could not resolve vtable slot for call in "
                   << F.getName() << "\n";
            continue;
          }

          auto slotIt = slotTargets.find(slot);
          if (slotIt == slotTargets.end() || slotIt->second.empty()) {
            errs() << "  slot " << slot << " has no recovered virtual targets\n";
            continue;
          }

          if (slotIt->second.size() != 1) {
            errs() << "  slot " << slot << " has multiple targets ("
                   << slotIt->second.size() << "), skip\n";
            continue;
          }

          Function *target = *slotIt->second.begin();
          if (!rewriteIndirectCall(*CB, target)) {
            errs() << "  slot " << slot
                   << " unique target but call form not rewritten\n";
            continue;
          }

          changed = true;
          ++rewrittenCalls;
          errs() << "  devirtualized in " << F.getName()
                 << " -> " << target->getName() << " (slot " << slot << ")\n";
        }
      }
    }

    errs() << "Indirect calls seen: " << indirectCalls << "\n";
    errs() << "Indirect calls rewritten: " << rewrittenCalls << "\n";

    if (changed)
      return PreservedAnalyses::none();
    return PreservedAnalyses::all();
  }
};

}

extern "C" LLVM_ATTRIBUTE_WEAK PassPluginLibraryInfo llvmGetPassPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION, "CHA", LLVM_VERSION_STRING,
          [](PassBuilder &PB) {
            PB.registerPipelineParsingCallback(
                [](StringRef Name, ModulePassManager &MPM,
                   ArrayRef<PassBuilder::PipelineElement>) {
                  if (Name == "cha") {
                    MPM.addPass(CHAModulePass());
                    return true;
                  }
                  return false;
                });
          }};
}
