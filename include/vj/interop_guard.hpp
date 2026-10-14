/**
 * interop_guard.hpp — Compile-time ABI compatibility assertions
 *
 * Ensures that fundamental C/C++ type widths match what VJ Language
 * assumes throughout its interop layer. Include this from C++ interop
 * implementation files (*.cpp) only.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace vj::interop {

static_assert(sizeof(void*)  == sizeof(std::uintptr_t), "pointer size mismatch");
static_assert(sizeof(int)    == 4,  "int must be 32-bit");
static_assert(sizeof(long)   >= 4,  "long must be at least 32-bit");
static_assert(sizeof(size_t) == sizeof(void*), "size_t must match pointer width");

// Verify that the opaque handle type (void*) round-trips through C safely
static_assert(std::is_trivially_copyable_v<void*>, "void* must be trivially copyable");

} // namespace vj::interop
