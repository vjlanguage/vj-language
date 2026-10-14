/**
 * @file exceptions_interop.cpp
 * @brief C ABI bridge for the C++20 exception-handling implementation.
 */

#include "vj/runtime/exceptions_impl.hpp"

#include "vj/exceptions.hpp"

#include <cstdarg>

const char* vj_exception_type_name(VjExceptionType type) {
    return vj::runtime::exception_type_name_impl(type);
}

VjException* vj_exception_create(VjExceptionType type, const char* message) {
    return vj::runtime::exception_create_impl(type, message);
}

VjException* vj_exception_createf(VjExceptionType type, const char* format, ...) {
    va_list args;
    va_start(args, format);
    VjException* ex = vj::runtime::exception_createf_impl(type, format, args);
    va_end(args);
    return ex;
}

void vj_exception_free(VjException* ex) {
    vj::runtime::exception_free_impl(ex);
}

void vj_throw(VjVM* vm, VjException* ex) {
    vj::runtime::throw_impl(vm, ex);
}

void vj_throw_error(VjVM* vm, VjExceptionType type, const char* message) {
    vj::runtime::throw_error_impl(vm, type, message);
}

void vj_throw_errorf(VjVM* vm, VjExceptionType type, const char* format, ...) {
    va_list args;
    va_start(args, format);
    vj::runtime::throw_errorf_impl(vm, type, format, args);
    va_end(args);
}

bool vj_exception_pending(VjVM* vm) {
    return vj::runtime::exception_pending_impl(vm);
}

VjException* vj_exception_get(VjVM* vm) {
    return vj::runtime::exception_get_impl(vm);
}

VjException* vj_exception_clear(VjVM* vm) {
    return vj::runtime::exception_clear_impl(vm);
}

void vj_exception_capture_trace(VjVM* vm, VjException* ex) {
    vj::runtime::exception_capture_trace_impl(vm, ex);
}

void vj_exception_print(const VjException* ex) {
    vj::runtime::exception_print_impl(ex);
}

void vj_exception_push_handler(VjVM* vm, VjExceptionHandler* handler) {
    vj::runtime::exception_push_handler_impl(vm, handler);
}

VjExceptionHandler* vj_exception_pop_handler(VjVM* vm) {
    return vj::runtime::exception_pop_handler_impl(vm);
}
