#pragma once
#include "llvm/IR/Value.h"
#include "llvm/IR/Function.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include <string>

using namespace llvm;

struct VTableEntry {
  std::string className;
  SmallVector<Function *, 8> slots;
};

class VTableInfo {
public:
  StringMap<VTableEntry> vtables;

  void add(StringRef cls, VTableEntry entry) {
    vtables[cls] = std::move(entry);
  }
};
