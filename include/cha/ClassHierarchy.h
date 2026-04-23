#pragma once
#include "llvm/IR/Module.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include <string>

using namespace llvm;

class ClassHierarchy {
public:
  StringMap<SmallVector<std::string, 4>> children;
  StringMap<std::string> parent;

  void addEdge(StringRef base, StringRef derived) {
    children[base].emplace_back(derived.str());
    parent[derived] = base.str();
  }
};
