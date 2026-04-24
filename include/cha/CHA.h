#pragma once
#include "ClassHierarchy.h"
#include "VTableInfo.h"
#include "llvm/IR/Module.h"

class CHAAnalysis {
public:
  // Rebuild the hierarchy and vtable layouts from the _ZTV/_ZTI globals.
  void analyze(llvm::Module &M);

  const ClassHierarchy &getHierarchy() const { return CH; }
  const VTableInfo &getVTableInfo() const { return VTI; }

private:
  ClassHierarchy CH;
  VTableInfo VTI;

  std::string demangle(llvm::StringRef mangledVTV);

  void parseVTable(llvm::GlobalVariable &GV, llvm::StringRef className);
  void parseTypeInfo(llvm::GlobalVariable &GV, llvm::StringRef derivedClass);
};
