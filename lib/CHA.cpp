#include "cha/CHA.h"
#include "llvm/Demangle/Demangle.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/GlobalAlias.h"
#include "llvm/IR/GlobalVariable.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"
#include <cctype>

using namespace llvm;

static std::string demangleClassName(llvm::StringRef mangledName, llvm::StringRef prefix) {
  if (!mangledName.starts_with(prefix))
    return "";
  std::string demangled = llvm::demangle(mangledName.str());
  const char *vtablePrefix = "vtable for ";
  const char *typeinfoPrefix = "typeinfo for ";
  if (demangled.find(vtablePrefix) == 0)
    return demangled.substr(strlen(vtablePrefix));
  if (demangled.find(typeinfoPrefix) == 0)
    return demangled.substr(strlen(typeinfoPrefix));
  llvm::StringRef rest = mangledName.drop_front(prefix.size());
  size_t i = 0;
  while (i < rest.size() && std::isdigit((unsigned char)rest[i]))
    ++i;
  return rest.drop_front(i).str();
}

static Constant *stripConstCasts(Constant *C) {
  while (auto *CE = dyn_cast<ConstantExpr>(C)) {
    if (!CE->isCast())
      break;
    C = cast<Constant>(CE->getOperand(0));
  }
  return C;
}

static void flattenAggregate(Constant *C, SmallVectorImpl<Constant *> &out) {
  C = stripConstCasts(C);

  if (auto *CS = dyn_cast<ConstantStruct>(C)) {
    for (unsigned i = 0; i < CS->getNumOperands(); ++i)
      flattenAggregate(cast<Constant>(CS->getOperand(i)), out);
    return;
  }

  if (auto *CA = dyn_cast<ConstantArray>(C)) {
    for (unsigned i = 0; i < CA->getNumOperands(); ++i)
      flattenAggregate(cast<Constant>(CA->getOperand(i)), out);
    return;
  }

  out.push_back(C);
}

static Function *getFunctionFromConstant(Constant *C) {
  C = stripConstCasts(C);

  if (auto *F = dyn_cast<Function>(C))
    return F;

  if (auto *GA = dyn_cast<GlobalAlias>(C)) {
    if (auto *F = dyn_cast_or_null<Function>(GA->getAliaseeObject()))
      return F;
  }

  return nullptr;
}

static GlobalVariable *getGlobalFromConstant(Constant *C) {
  C = stripConstCasts(C);

  if (auto *GV = dyn_cast<GlobalVariable>(C))
    return GV;

  if (auto *CE = dyn_cast<ConstantExpr>(C)) {
    if (CE->getOpcode() == Instruction::GetElementPtr) {
      if (auto *GV = dyn_cast<GlobalVariable>(CE->getOperand(0)))
        return GV;
    }
  }

  return nullptr;
}

std::string CHAAnalysis::demangle(StringRef name) {
  return demangleClassName(name, "_ZTV");
}

void CHAAnalysis::parseVTable(GlobalVariable &GV, StringRef className) {
  Constant *init = GV.getInitializer();
  if (!init)
    return;

  VTableEntry entry;
  entry.className = className;

  SmallVector<Constant *, 16> flatSlots;
  flattenAggregate(init, flatSlots);

  for (Constant *C : flatSlots) {
    if (Function *F = getFunctionFromConstant(C)) {
      entry.slots.push_back(F);
    } else {
      entry.slots.push_back(nullptr);
    }
  }

  VTI.add(className, std::move(entry));
}

void CHAAnalysis::parseTypeInfo(GlobalVariable &GV, StringRef derivedClass) {
  Constant *init = GV.getInitializer();
  if (!init)
    return;

  SmallVector<Constant *, 16> operands;
  flattenAggregate(init, operands);

  for (Constant *C : operands) {
    GlobalVariable *baseGV = getGlobalFromConstant(C);
    if (!baseGV)
      continue;

    StringRef baseName = baseGV->getName();
    if (!baseName.starts_with("_ZTI"))
      continue;

    std::string baseClass = demangleClassName(baseName, "_ZTI");
    if (!baseClass.empty() && baseClass != derivedClass)
      CH.addEdge(baseClass, derivedClass);
  }
}

void CHAAnalysis::analyze(Module &M) {
  for (GlobalVariable &GV : M.globals()) {
    if (!GV.hasInitializer())
      continue;

    StringRef name = GV.getName();
    if (name.starts_with("_ZTV")) {
      std::string className = demangle(name);
      if (!className.empty())
        parseVTable(GV, className);
    } else if (name.starts_with("_ZTI")) {
      std::string className = demangleClassName(name, "_ZTI");
      if (!className.empty())
        parseTypeInfo(GV, className);
    }
  }
}
