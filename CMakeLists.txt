cmake_minimum_required(VERSION 3.13)

project(LLVMCHA LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(LLVM REQUIRED CONFIG)

list(APPEND CMAKE_MODULE_PATH "${LLVM_CMAKE_DIR}")
include(AddLLVM)

if (NOT LLVM_VERSION_MAJOR EQUAL 22)
  message(FATAL_ERROR "CHA-main is LLVM 22 only. Found LLVM ${LLVM_PACKAGE_VERSION}")
endif()

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

include_directories(${LLVM_INCLUDE_DIRS})
add_definitions(${LLVM_DEFINITIONS})

add_llvm_pass_plugin(CHA
  lib/CHA.cpp
  lib/CHAPass.cpp
)

target_include_directories(CHA PRIVATE include)
target_link_libraries(CHA PRIVATE LLVMDemangle)
