#pragma once
/**
 * @file vm.hpp
 * @brief Root namespace for C++20 VM module declarations.
 *
 * Production VM core (`interpreter.c`, `vm.c`) remains C. C++20 coverage includes
 * VM stdlib modules (`vm_stdlib_*.cpp`), `vm_debug.cpp`, and view wrappers
 * (`vm_view.hpp`, `value_view.hpp`, `callframe_view.hpp`).
 *
 * @namespace vj::vm
 * @see vm_view.hpp
 * @see value_view.hpp
 * @see vm_cpp20_scaffold.hpp
 */

namespace vj::vm {}
