#pragma once

#include <stddef.h>
#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

void print_int_impl(int64_t value);
void print_float_impl(double value);
void print_str_impl(const VjNativeString* string);
void print_bool_impl(int64_t value);
void print_any_impl(int64_t value_bits);
void println_int_impl(int64_t value);
void println_float_impl(double value);
void println_str_impl(const VjNativeString* string);
void println_bool_impl(int64_t value);
void println_any_impl(int64_t value_bits);
void println_void_impl(void);
void eprint_int_impl(int64_t value);
void eprint_float_impl(double value);
void eprint_str_impl(const VjNativeString* string);
void eprint_bool_impl(int64_t value);
void eprint_any_impl(int64_t value_bits);
void eprintln_int_impl(int64_t value);
void eprintln_float_impl(double value);
void eprintln_str_impl(const VjNativeString* string);
void eprintln_bool_impl(int64_t value);
void eprintln_any_impl(int64_t value_bits);
void flush_impl(void);
void clear_impl(void);
VjNativeString* readln_impl(void);

}  // namespace vj::runtime
