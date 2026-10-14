#pragma once
/**
 * @file exceptions_impl.hpp
 * @brief C++20 exception-handling implementation hooks.
 *
 * Backing implementation in `src/runtime/exceptions.cpp`; C callers use
 * `exceptions_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stdbool.h>
#include <stdarg.h>

#include "vj/exceptions.hpp"
#include "vj/vm.hpp"

namespace vj::runtime {

const char* exception_type_name_impl(VjExceptionType type);
VjException* exception_create_impl(VjExceptionType type, const char* message);
VjException* exception_createf_impl(VjExceptionType type, const char* format, va_list args);
void exception_free_impl(VjException* ex);
void throw_impl(VjVM* vm, VjException* ex);
void throw_error_impl(VjVM* vm, VjExceptionType type, const char* message);
void throw_errorf_impl(VjVM* vm, VjExceptionType type, const char* format, va_list args);
bool exception_pending_impl(VjVM* vm);
VjException* exception_get_impl(VjVM* vm);
VjException* exception_clear_impl(VjVM* vm);
void exception_capture_trace_impl(VjVM* vm, VjException* ex);
void exception_print_impl(const VjException* ex);
void exception_push_handler_impl(VjVM* vm, VjExceptionHandler* handler);
VjExceptionHandler* exception_pop_handler_impl(VjVM* vm);

}  // namespace vj::runtime
