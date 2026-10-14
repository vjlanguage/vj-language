/**
 * @file vm_cpp20_scaffold.hpp
 * @brief Temporary declarations for C++20 vm.cpp migration scaffolds.
 *
 * These declarations expose the non-production C++ migration helpers to
 * smoke tests without changing the public C API or switching build paths.
 */

#pragma once
#ifndef VJ_VM_CPP20_SCAFFOLD_HPP
#define VJ_VM_CPP20_SCAFFOLD_HPP

#include "vj/vm.hpp"

#include <cstddef>
#include <cstdint>

namespace vj::vm {

[[nodiscard]]
VjVMConfig defaultConfigCpp20();
[[nodiscard]]
VjVM* createWithConfigCpp20(const VjVMConfig* config);
void destroyCpp20(VjVM* vm);

[[nodiscard]]
VjResult loadModuleCpp20(VjVM* vm, BCModule* module);
[[nodiscard]]
VjResult loadBytesCpp20(VjVM* vm, const std::uint8_t* data, std::size_t size);
[[nodiscard]]
VjResult loadFileCpp20(VjVM* vm, const char* filename);

[[nodiscard]]
VjResult getErrorCpp20(const VjVM* vm);
[[nodiscard]]
const char* getErrorMessageCpp20(const VjVM* vm);
void clearErrorCpp20(VjVM* vm);
void runtimeErrorCpp20(VjVM* vm, VjResult code, const char* format, ...);

[[nodiscard]]
bool defineGlobalCpp20(VjVM* vm, const char* name, VjValue value);
[[nodiscard]]
bool getGlobalCpp20(VjVM* vm, const char* name, VjValue* value);
[[nodiscard]]
bool setGlobalCpp20(VjVM* vm, const char* name, VjValue value);

[[nodiscard]]
VjResult callCpp20(VjVM* vm, const char* name, VjValue* args, int arg_count, VjValue* result);
[[nodiscard]]
VjResult callValueCpp20(VjVM* vm, VjValue callee, VjValue* args, int arg_count, VjValue* result);

}  // namespace vj::vm

#endif
