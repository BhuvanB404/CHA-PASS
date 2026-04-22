#!/usr/bin/env bash
# Usage: ./scripts/run.sh <path-to-ll-file>
# Example: ./scripts/run.sh test/simple.ll

set -e

PLUGIN=./build/CHA.so
INPUT=${1:-test/simple.ll}

if [ ! -f "$PLUGIN" ]; then
  echo "Plugin not found. Build first:"
  echo "  mkdir build && cd build && cmake .. -DLLVM_DIR=\$(llvm-config --cmakedir) && make"
  exit 1
fi

opt -load-pass-plugin "$PLUGIN" \
    -passes=cha \
    -disable-output \
    "$INPUT"
