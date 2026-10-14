/** @file vj_native_print.cpp */
#include "vj/runtime/vj_native_print_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"

#include <cstdio>
#include <cstring>

#include "runtime/vj_native_runtime.hpp"

namespace vj::runtime {

void print_int_impl(int64_t value) {
    printf("%lld", static_cast<long long>(value));
    fflush(stdout);
}

void print_float_impl(double value) {
    printf("%g", value);
    fflush(stdout);
}

void print_str_impl(const VjNativeString* string) {
    if (string && string->length > 0) {
        fwrite(string->chars, 1, static_cast<size_t>(string->length), stdout);
    }
    fflush(stdout);
}

void print_bool_impl(int64_t value) {
    printf("%s", value ? "true" : "false");
    fflush(stdout);
}

void print_any_impl(int64_t value_bits) {
    char buffer[4096];
    native_value_to_string_from_bits_impl(value_bits, buffer, sizeof(buffer));
    fputs(buffer, stdout);
    fflush(stdout);
}

void println_int_impl(int64_t value) {
    printf("%lld\n", static_cast<long long>(value));
    fflush(stdout);
}

void println_float_impl(double value) {
    printf("%g\n", value);
    fflush(stdout);
}

void println_str_impl(const VjNativeString* string) {
    if (!string) {
        puts("null");
        return;
    }
    if (string->length > 0) {
        fwrite(string->chars, 1, static_cast<size_t>(string->length), stdout);
    }
    fputc('\n', stdout);
    fflush(stdout);
}

void println_bool_impl(int64_t value) {
    printf("%s\n", value ? "true" : "false");
    fflush(stdout);
}

void println_any_impl(int64_t value_bits) {
    char buffer[4096];
    native_value_to_string_from_bits_impl(value_bits, buffer, sizeof(buffer));
    puts(buffer);
    fflush(stdout);
}

void println_void_impl(void) {
    printf("\n");
    fflush(stdout);
}

void eprint_int_impl(int64_t value) {
    fprintf(stderr, "%lld", static_cast<long long>(value));
}

void eprint_float_impl(double value) {
    fprintf(stderr, "%g", value);
}

void eprint_str_impl(const VjNativeString* string) {
    if (string && string->length > 0) {
        fwrite(string->chars, 1, static_cast<size_t>(string->length), stderr);
    }
}

void eprint_bool_impl(int64_t value) {
    fprintf(stderr, "%s", value ? "true" : "false");
}

void eprint_any_impl(int64_t value_bits) {
    char buffer[4096];
    native_value_to_string_from_bits_impl(value_bits, buffer, sizeof(buffer));
    fputs(buffer, stderr);
}

void eprintln_int_impl(int64_t value) {
    fprintf(stderr, "%lld\n", static_cast<long long>(value));
}

void eprintln_float_impl(double value) {
    fprintf(stderr, "%g\n", value);
}

void eprintln_str_impl(const VjNativeString* string) {
    if (!string) {
        fprintf(stderr, "null\n");
        return;
    }
    if (string->length > 0) {
        fwrite(string->chars, 1, static_cast<size_t>(string->length), stderr);
    }
    fputc('\n', stderr);
}

void eprintln_bool_impl(int64_t value) {
    fprintf(stderr, "%s\n", value ? "true" : "false");
}

void eprintln_any_impl(int64_t value_bits) {
    char buffer[4096];
    native_value_to_string_from_bits_impl(value_bits, buffer, sizeof(buffer));
    fprintf(stderr, "%s\n", buffer);
}

void flush_impl(void) {
    fflush(stdout);
}

void clear_impl(void) {
    printf("\033[2J\033[H");
    fflush(stdout);
}

VjNativeString* readln_impl(void) {
    char buffer[4096];
    if (!fgets(buffer, sizeof(buffer), stdin)) {
        return native_make_string_cstr_impl("");
    }
    size_t length = strlen(buffer);
    if (length > 0 && buffer[length - 1] == '\n') {
        buffer[--length] = '\0';
    }
    if (length > 0 && buffer[length - 1] == '\r') {
        buffer[--length] = '\0';
    }
    return native_make_string_impl(buffer, length);
}

}  // namespace vj::runtime
