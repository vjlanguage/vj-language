/** @file vj_native_print_interop.cpp */
#include "vj/runtime/vj_native_print_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
void vj_print_int(int64_t value) {
    vj::runtime::print_int_impl(value);
}

void vj_print_float(double value) {
    vj::runtime::print_float_impl(value);
}

void vj_print_str(const VjNativeString* string) {
    vj::runtime::print_str_impl(string);
}

void vj_print_bool(int64_t value) {
    vj::runtime::print_bool_impl(value);
}

void vj_print_any(int64_t value_bits) {
    vj::runtime::print_any_impl(value_bits);
}

void vj_println_int(int64_t value) {
    vj::runtime::println_int_impl(value);
}

void vj_println_float(double value) {
    vj::runtime::println_float_impl(value);
}

void vj_println_str(const VjNativeString* string) {
    vj::runtime::println_str_impl(string);
}

void vj_println_bool(int64_t value) {
    vj::runtime::println_bool_impl(value);
}

void vj_println_any(int64_t value_bits) {
    vj::runtime::println_any_impl(value_bits);
}

void vj_println_void(void) {
    vj::runtime::println_void_impl();
}

void vj_eprint_int(int64_t value) {
    vj::runtime::eprint_int_impl(value);
}

void vj_eprint_float(double value) {
    vj::runtime::eprint_float_impl(value);
}

void vj_eprint_str(const VjNativeString* string) {
    vj::runtime::eprint_str_impl(string);
}

void vj_eprint_bool(int64_t value) {
    vj::runtime::eprint_bool_impl(value);
}

void vj_eprint_any(int64_t value_bits) {
    vj::runtime::eprint_any_impl(value_bits);
}

void vj_eprintln_int(int64_t value) {
    vj::runtime::eprintln_int_impl(value);
}

void vj_eprintln_float(double value) {
    vj::runtime::eprintln_float_impl(value);
}

void vj_eprintln_str(const VjNativeString* string) {
    vj::runtime::eprintln_str_impl(string);
}

void vj_eprintln_bool(int64_t value) {
    vj::runtime::eprintln_bool_impl(value);
}

void vj_eprintln_any(int64_t value_bits) {
    vj::runtime::eprintln_any_impl(value_bits);
}

void vj_flush(void) {
    vj::runtime::flush_impl();
}

void vj_clear(void) {
    vj::runtime::clear_impl();
}

VjNativeString* vj_readln(void) {
    return vj::runtime::readln_impl();
}
}
