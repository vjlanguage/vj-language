// Standard Library tests for vjlanguage
#include <cstdint>
#include "../test.h"
#include "vj/string_lib.hpp"
#include "vj/math_lib.hpp"
#include "vj/io_lib.hpp"
#include "vj/stdlib.hpp"
#include "vj/exceptions.hpp"
#include "vj/value.hpp"
extern "C" {

void vj_test_reset_vm_throw_stub(void);
int vj_test_get_last_throw_type(void);
int vj_test_get_throw_count(void);
const char* vj_test_get_last_throw_message(void);
}

#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <limits>


// ============================================================================
// Value Helper Tests (test value creation used by stdlib)
// ============================================================================

static void test_value_creation(void) {
    VjValue const null_val = vj_null_value();
    TEST_ASSERT(vj_is_null(null_val), "should create null value");

    VjValue const bool_val = vj_bool_value(true);
    TEST_ASSERT(vj_is_bool(bool_val), "should create bool value");
    TEST_ASSERT(vj_as_bool(bool_val) == true, "bool value should be true");

    VjValue const int_val = vj_int_value(42);
    TEST_ASSERT(vj_is_int(int_val), "should create int value");
    TEST_ASSERT(vj_as_int(int_val) == 42, "int value should be 42");

    VjValue const num_val = vj_number_value(3.14);
    TEST_ASSERT(vj_is_number(num_val), "should create number value");
    TEST_ASSERT(fabs(vj_as_number(num_val) - 3.14) < 0.001, "number should be 3.14");
}

static void test_value_string(void) {
    VjValue const str_val = vj_string_value("hello");
    TEST_ASSERT(vj_is_string(str_val), "should create string value");
    TEST_ASSERT(strcmp(vj_as_cstring(str_val), "hello") == 0, "string should be 'hello'");
}

static void test_value_truthiness(void) {
    TEST_ASSERT(vj_value_truthy(vj_null_value()) == false, "null should be falsy");
    TEST_ASSERT(vj_value_truthy(vj_bool_value(false)) == false, "false should be falsy");
    TEST_ASSERT(vj_value_truthy(vj_int_value(0)) == false, "zero int should be falsy");
    TEST_ASSERT(vj_value_truthy(vj_number_value(0.0)) == false, "zero float should be falsy");
    TEST_ASSERT(vj_value_truthy(vj_string_value("")) == false, "empty string should be falsy");
    TEST_ASSERT(vj_value_truthy(vj_string_value("hello")) == true, "non-empty string should be truthy");
}

// ============================================================================
// String Library Tests
// ============================================================================

static void test_string_length(void) {
    VjValue args[1] = { vj_string_value("hello") };
    VjValue const result = vj_string_length(nullptr, args, 1);

    TEST_ASSERT(vj_is_int(result), "should return int");
    TEST_ASSERT(vj_as_int(result) == 5, "length should be 5");
}

static void test_string_upper(void) {
    VjValue args[1] = { vj_string_value("hello") };
    VjValue const result = vj_string_upper(nullptr, args, 1);

    TEST_ASSERT(vj_is_string(result), "should return string");
    TEST_ASSERT(strcmp(vj_as_cstring(result), "HELLO") == 0, "should be uppercase");
}

static void test_string_lower(void) {
    VjValue args[1] = { vj_string_value("WORLD") };
    VjValue const result = vj_string_lower(nullptr, args, 1);

    TEST_ASSERT(vj_is_string(result), "should return string");
    TEST_ASSERT(strcmp(vj_as_cstring(result), "world") == 0, "should be lowercase");
}

static void test_string_trim(void) {
    VjValue args[1] = { vj_string_value("  hello  ") };
    VjValue const result = vj_string_trim(nullptr, args, 1);

    TEST_ASSERT(vj_is_string(result), "should return string");
    TEST_ASSERT(strcmp(vj_as_cstring(result), "hello") == 0, "should be trimmed");
}

static void test_string_substring(void) {
    VjValue args[3] = { 
        vj_string_value("hello world"), 
        vj_int_value(0), 
        vj_int_value(5) 
    };
    VjValue const result = vj_string_substring(nullptr, args, 3);

    TEST_ASSERT(vj_is_string(result), "should return string");
    TEST_ASSERT(strcmp(vj_as_cstring(result), "hello") == 0, "should be 'hello'");
}

static void test_string_index_of(void) {
    VjValue args[2] = { 
        vj_string_value("hello world"), 
        vj_string_value("world") 
    };
    VjValue const result = vj_string_indexOf(nullptr, args, 2);

    TEST_ASSERT(vj_is_int(result), "should return int");
    TEST_ASSERT(vj_as_int(result) == 6, "index should be 6");
}

static void test_string_index_of_not_found(void) {
    VjValue args[2] = { 
        vj_string_value("hello"), 
        vj_string_value("xyz") 
    };
    VjValue const result = vj_string_indexOf(nullptr, args, 2);

    TEST_ASSERT(vj_as_int(result) == -1, "should return -1 when not found");
}

static void test_string_contains(void) {
    VjValue args[2] = { 
        vj_string_value("hello world"), 
        vj_string_value("world") 
    };
    VjValue const result = vj_string_contains(nullptr, args, 2);

    TEST_ASSERT(vj_is_bool(result), "should return bool");
    TEST_ASSERT(vj_as_bool(result) == true, "should contain 'world'");
}

static void test_string_starts_with(void) {
    VjValue args[2] = { 
        vj_string_value("hello world"), 
        vj_string_value("hello") 
    };
    VjValue result = vj_string_startsWith(nullptr, args, 2);
    
    TEST_ASSERT(vj_as_bool(result) == true, "should start with 'hello'");
    
    args[1] = vj_string_value("world");
    result = vj_string_startsWith(nullptr, args, 2);
    TEST_ASSERT(vj_as_bool(result) == false, "should not start with 'world'");
}

static void test_string_ends_with(void) {
    VjValue args[2] = { 
        vj_string_value("hello world"), 
        vj_string_value("world") 
    };
    VjValue const result = vj_string_endsWith(nullptr, args, 2);

    TEST_ASSERT(vj_as_bool(result) == true, "should end with 'world'");
}

static void test_string_repeat(void) {
    VjValue args[2] = { 
        vj_string_value("ab"), 
        vj_int_value(3) 
    };
    VjValue const result = vj_string_repeat(nullptr, args, 2);

    TEST_ASSERT(vj_is_string(result), "should return string");
    TEST_ASSERT(strcmp(vj_as_cstring(result), "ababab") == 0, "should repeat 3 times");
}

static void test_string_reverse(void) {
    VjValue args[1] = { vj_string_value("hello") };
    VjValue const result = vj_string_reverse(nullptr, args, 1);

    TEST_ASSERT(vj_is_string(result), "should return string");
    TEST_ASSERT(strcmp(vj_as_cstring(result), "olleh") == 0, "should be reversed");
}

static void test_string_char_at(void) {
    VjValue args[2] = { 
        vj_string_value("hello"), 
        vj_int_value(1) 
    };
    VjValue const result = vj_string_charAt(nullptr, args, 2);

    TEST_ASSERT(vj_is_string(result), "should return string");
    TEST_ASSERT(strcmp(vj_as_cstring(result), "e") == 0, "should be 'e'");
}

static void write_binary_io_fixture(const char* path, const char* binary_bytes, size_t byte_count) {
    VjValue const path_val = vj_string_value(path);
    VjValue const write_mode = vj_string_value("wb");
    VjValue const payload = vj_value_string(vj_string_new(binary_bytes, byte_count));

    VjValue open_write_args[2] = {path_val, write_mode};
    VjValue file = vj_io_open(nullptr, open_write_args, 2);
    TEST_ASSERT(!vj_is_null(file), "open for write should succeed");

    VjValue write_args[2] = {file, payload};
    VjValue const written = vj_io_write(nullptr, write_args, 2);
    TEST_ASSERT(vj_as_int(written) == 3, "write should preserve embedded null bytes");
    TEST_ASSERT(vj_as_bool(vj_io_close(nullptr, &file, 1)) == true, "close after write should succeed");
}

static void assert_binary_io_readback(const char* path, const char* binary_bytes) {
    VjValue const path_val = vj_string_value(path);
    VjValue const read_mode = vj_string_value("rb");
    VjValue read_all_args[1] = {path_val};
    VjValue const read_all = vj_io_readAll(nullptr, read_all_args, 1);
    TEST_ASSERT(vj_is_string(read_all), "readAll should return string");
    VjString* read_all_str = vj_as_string(read_all);
    TEST_ASSERT(read_all_str->length == 3, "readAll should preserve byte length");
    TEST_ASSERT(std::memcmp(read_all_str->chars, binary_bytes, 3) == 0,
                "readAll should preserve embedded null bytes");

    VjValue open_read_args[2] = {path_val, read_mode};
    VjValue read_file = vj_io_open(nullptr, open_read_args, 2);
    TEST_ASSERT(!vj_is_null(read_file), "open for read should succeed");

    VjValue read_args[2] = {read_file, vj_int_value(8)};
    VjValue const read_result = vj_io_read(nullptr, read_args, 2);
    TEST_ASSERT(vj_is_string(read_result), "read should return string");
    VjString* read_str = vj_as_string(read_result);
    TEST_ASSERT(read_str->length == 3, "read should preserve byte length");
    TEST_ASSERT(std::memcmp(read_str->chars, binary_bytes, 3) == 0,
                "read should preserve embedded null bytes");
    TEST_ASSERT(vj_as_bool(vj_io_close(nullptr, &read_file, 1)) == true, "close after read should succeed");
}

static void test_io_binary_safe_read_write(void) {
    const char* path = "/tmp/vj_io_binary_safe_read_write.bin";
    const char binary_bytes[] = {'a', '\0', 'b'};
    write_binary_io_fixture(path, binary_bytes, sizeof(binary_bytes));
    assert_binary_io_readback(path, binary_bytes);
    std::remove(path);
}

// ============================================================================
// Math Library Tests
// ============================================================================

static void test_math_constants(void) {
    TEST_ASSERT(fabs(vj_math_pi() - 3.14159265) < 0.00001, "PI should be correct");
    TEST_ASSERT(fabs(vj_math_e() - 2.71828182) < 0.00001, "E should be correct");
    TEST_ASSERT(fabs(vj_math_tau() - 6.28318530) < 0.00001, "TAU should be correct");
}

static void test_math_nan_preserves_number_representation(void) {
    VjValue args[1] = { vj_number_value(vj_math_nan()) };
    TEST_ASSERT(vj_is_double(args[0]), "quiet NaN remains a double value");
    TEST_ASSERT(vj_is_number(args[0]), "quiet NaN remains a numeric value");
    VjValue const is_nan = vj_math_isNaN(nullptr, args, 1);
    TEST_ASSERT(vj_is_bool(is_nan) && vj_as_bool(is_nan),
                "math.isNaN accepts a quiet NaN numeric value");

    uint64_t const positive_nan_bits = UINT64_C(0x7FF8000000000001);
    double positive_nan = 0.0;
    memcpy(&positive_nan, &positive_nan_bits, sizeof(positive_nan));
    args[0] = vj_number_value(positive_nan);
    TEST_ASSERT(vj_is_double(args[0]), "positive-payload NaN remains a double value");
    TEST_ASSERT(vj_is_bool(vj_math_isNaN(nullptr, args, 1)) &&
                    vj_as_bool(vj_math_isNaN(nullptr, args, 1)),
                "positive-payload NaN remains detectable by math.isNaN");
}

static void test_math_abs(void) {
    VjValue args[1] = { vj_int_value(-42) };
    VjValue result = vj_math_abs(nullptr, args, 1);
    TEST_ASSERT(vj_as_int(result) == 42, "abs(-42) should be 42");
    
    args[0] = vj_number_value(-3.14);
    result = vj_math_abs(nullptr, args, 1);
    TEST_ASSERT(fabs(vj_as_number(result) - 3.14) < 0.001, "abs(-3.14) should be 3.14");
}

static void test_math_min_max(void) {
    VjValue args[3] = { 
        vj_number_value(5.0), 
        vj_number_value(2.0), 
        vj_number_value(8.0) 
    };

    VjValue const min_result = vj_math_min(nullptr, args, 3);
    TEST_ASSERT(fabs(vj_as_number(min_result) - 2.0) < 0.001, "min should be 2");

    VjValue const max_result = vj_math_max(nullptr, args, 3);
    TEST_ASSERT(fabs(vj_as_number(max_result) - 8.0) < 0.001, "max should be 8");
}

static void test_math_floor_ceil_round(void) {
    VjValue args[1] = { vj_number_value(3.7) };

    VjValue const floor_result = vj_math_floor(nullptr, args, 1);
    TEST_ASSERT(fabs(vj_as_number(floor_result) - 3.0) < 0.001, "floor(3.7) should be 3");

    VjValue const ceil_result = vj_math_ceil(nullptr, args, 1);
    TEST_ASSERT(fabs(vj_as_number(ceil_result) - 4.0) < 0.001, "ceil(3.7) should be 4");

    VjValue const round_result = vj_math_round(nullptr, args, 1);
    TEST_ASSERT(fabs(vj_as_number(round_result) - 4.0) < 0.001, "round(3.7) should be 4");
}

static void test_math_pow_sqrt(void) {
    VjValue pow_args[2] = { vj_number_value(2.0), vj_number_value(3.0) };
    VjValue const pow_result = vj_math_pow(nullptr, pow_args, 2);
    TEST_ASSERT(fabs(vj_as_number(pow_result) - 8.0) < 0.001, "2^3 should be 8");
    
    VjValue sqrt_args[1] = { vj_number_value(16.0) };
    VjValue const sqrt_result = vj_math_sqrt(nullptr, sqrt_args, 1);
    TEST_ASSERT(fabs(vj_as_number(sqrt_result) - 4.0) < 0.001, "sqrt(16) should be 4");
}

static void test_math_trig(void) {
    VjValue args[1] = { vj_number_value(0.0) };

    VjValue const sin_result = vj_math_sin(nullptr, args, 1);
    TEST_ASSERT(fabs(vj_as_number(sin_result)) < 0.001, "sin(0) should be 0");

    VjValue const cos_result = vj_math_cos(nullptr, args, 1);
    TEST_ASSERT(fabs(vj_as_number(cos_result) - 1.0) < 0.001, "cos(0) should be 1");
}

static void test_math_clamp(void) {
    VjValue args[3] = { 
        vj_number_value(15.0),  // value
        vj_number_value(0.0),   // min
        vj_number_value(10.0)   // max
    };
    
    VjValue result = vj_math_clamp(nullptr, args, 3);
    TEST_ASSERT(fabs(vj_as_number(result) - 10.0) < 0.001, "clamp(15,0,10) should be 10");
    
    args[0] = vj_number_value(-5.0);
    result = vj_math_clamp(nullptr, args, 3);
    TEST_ASSERT(fabs(vj_as_number(result) - 0.0) < 0.001, "clamp(-5,0,10) should be 0");
    
    args[0] = vj_number_value(5.0);
    result = vj_math_clamp(nullptr, args, 3);
    TEST_ASSERT(fabs(vj_as_number(result) - 5.0) < 0.001, "clamp(5,0,10) should be 5");
}

static void test_math_sign(void) {
    VjValue args[1] = { vj_number_value(42.0) };
    VjValue result = vj_math_sign(nullptr, args, 1);
    TEST_ASSERT(vj_as_int(result) == 1, "sign(42) should be 1");
    
    args[0] = vj_number_value(-42.0);
    result = vj_math_sign(nullptr, args, 1);
    TEST_ASSERT(vj_as_int(result) == -1, "sign(-42) should be -1");
    
    args[0] = vj_number_value(0.0);
    result = vj_math_sign(nullptr, args, 1);
    TEST_ASSERT(vj_as_int(result) == 0, "sign(0) should be 0");
}

static void test_math_random(void) {
    // Seed for reproducibility
    VjValue seed_args[1] = { vj_int_value(12345) };
    vj_math_seed(nullptr, seed_args, 1);
    
    // Test random is in [0, 1)
    for (int i = 0; i < 10; i++) {
        VjValue const result = vj_math_random(nullptr, nullptr, 0);
        double const val = vj_as_number(result);
        TEST_ASSERT(val >= 0.0 && val < 1.0, "random should be in [0,1)");
    }
}

static void test_math_random_int(void) {
    VjValue seed_args[1] = { vj_int_value(54321) };
    vj_math_seed(nullptr, seed_args, 1);
    
    VjValue args[2] = { vj_int_value(1), vj_int_value(10) };
    
    for (int i = 0; i < 10; i++) {
        VjValue const result = vj_math_randomInt(nullptr, args, 2);
        int64_t const val = vj_as_int(result);
        TEST_ASSERT(val >= 1 && val <= 10, "randomInt should be in [1,10]");
    }
}

// ============================================================================
// Builtin Function Tests
// ============================================================================

static void test_builtin_type(void) {
    VjValue args[1] = { vj_int_value(42) };
    VjValue result = vj_builtin_type(nullptr, args, 1);
    TEST_ASSERT(strcmp(vj_as_cstring(result), "int") == 0, "type(42) should be 'int'");
    
    args[0] = vj_string_value("hello");
    result = vj_builtin_type(nullptr, args, 1);
    TEST_ASSERT(strcmp(vj_as_cstring(result), "string") == 0, "type('hello') should be 'string'");
    
    args[0] = vj_bool_value(true);
    result = vj_builtin_type(nullptr, args, 1);
    TEST_ASSERT(strcmp(vj_as_cstring(result), "bool") == 0, "type(true) should be 'bool'");
    
    args[0] = vj_null_value();
    result = vj_builtin_type(nullptr, args, 1);
    TEST_ASSERT(strcmp(vj_as_cstring(result), "null") == 0, "type(null) should be 'null'");
}

static void test_builtin_len(void) {
    VjValue args[1] = { vj_string_value("hello") };
    VjValue result = vj_builtin_len(nullptr, args, 1);
    TEST_ASSERT(vj_as_int(result) == 5, "len('hello') should be 5");
    
    args[0] = vj_string_value("");
    result = vj_builtin_len(nullptr, args, 1);
    TEST_ASSERT(vj_as_int(result) == 0, "len('') should be 0");
}

static void test_builtin_str(void) {
    VjValue args[1] = { vj_int_value(42) };
    VjValue result = vj_builtin_str(nullptr, args, 1);
    TEST_ASSERT(strcmp(vj_as_cstring(result), "42") == 0, "str(42) should be '42'");
    
    args[0] = vj_bool_value(true);
    result = vj_builtin_str(nullptr, args, 1);
    TEST_ASSERT(strcmp(vj_as_cstring(result), "true") == 0, "str(true) should be 'true'");
    
    args[0] = vj_null_value();
    result = vj_builtin_str(nullptr, args, 1);
    TEST_ASSERT(strcmp(vj_as_cstring(result), "null") == 0, "str(null) should be 'null'");
}

static void test_builtin_int(void) {
    VjValue args[1] = { vj_string_value("42") };
    VjValue result = vj_builtin_int(nullptr, args, 1);
    TEST_ASSERT(vj_as_int(result) == 42, "int('42') should be 42");
    
    args[0] = vj_number_value(3.14);
    result = vj_builtin_int(nullptr, args, 1);
    TEST_ASSERT(vj_as_int(result) == 3, "int(3.14) should be 3");
    
    args[0] = vj_bool_value(true);
    result = vj_builtin_int(nullptr, args, 1);
    TEST_ASSERT(vj_as_int(result) == 1, "int(true) should be 1");
}

static void test_builtin_float(void) {
    VjValue args[1] = { vj_string_value("3.14") };
    VjValue result = vj_builtin_float(nullptr, args, 1);
    TEST_ASSERT(fabs(vj_as_number(result) - 3.14) < 0.001, "float('3.14') should be 3.14");
    
    args[0] = vj_int_value(42);
    result = vj_builtin_float(nullptr, args, 1);
    TEST_ASSERT(fabs(vj_as_number(result) - 42.0) < 0.001, "float(42) should be 42.0");
}

static void test_builtin_bool(void) {
    VjValue args[1] = { vj_int_value(0) };
    VjValue result = vj_builtin_bool(nullptr, args, 1);
    TEST_ASSERT(vj_as_bool(result) == false, "bool(0) should be false");
    
    args[0] = vj_int_value(1);
    result = vj_builtin_bool(nullptr, args, 1);
    TEST_ASSERT(vj_as_bool(result) == true, "bool(1) should be true");
    
    args[0] = vj_string_value("");
    result = vj_builtin_bool(nullptr, args, 1);
    TEST_ASSERT(vj_as_bool(result) == false, "bool('') should be false");
    
    args[0] = vj_string_value("hello");
    result = vj_builtin_bool(nullptr, args, 1);
    TEST_ASSERT(vj_as_bool(result) == true, "bool('hello') should be true");
    
    args[0] = vj_null_value();
    result = vj_builtin_bool(nullptr, args, 1);
    TEST_ASSERT(vj_as_bool(result) == false, "bool(null) should be false");
}

static void test_builtin_assert_truthiness(void) {
    VjValue args[2] = { vj_string_value(""), vj_string_value("empty string should fail") };
    vj_test_reset_vm_throw_stub();
    VjValue const result = vj_builtin_assert(reinterpret_cast<VjVM*>(1), args, 2);
    TEST_ASSERT(vj_is_null(result), "assert should return null");
    TEST_ASSERT(vj_test_get_throw_count() == 1, "assert should throw once for empty string");
    TEST_ASSERT(vj_test_get_last_throw_type() == VJ_EXCEPTION_ASSERTION_ERROR,
                "assert should throw assertion error");
    TEST_ASSERT(strcmp(vj_test_get_last_throw_message(), "empty string should fail") == 0,
                "assert should preserve the custom message");

    args[0] = vj_int_value(0);
    args[1] = vj_string_value("zero should fail");
    vj_test_reset_vm_throw_stub();
    vj_builtin_assert(reinterpret_cast<VjVM*>(1), args, 2);
    TEST_ASSERT(vj_test_get_throw_count() == 1, "assert should throw once for zero int");
    TEST_ASSERT(strcmp(vj_test_get_last_throw_message(), "zero should fail") == 0,
                "assert should keep zero-int failure message");

    args[0] = vj_string_value("ok");
    vj_test_reset_vm_throw_stub();
    vj_builtin_assert(reinterpret_cast<VjVM*>(1), args, 2);
    TEST_ASSERT(vj_test_get_throw_count() == 0, "assert should stay quiet for truthy values");
}

// ============================================================================
// Main
// ============================================================================

static void run_value_and_string_tests(void) {
    // Value creation
    TEST_RUN(test_value_creation);
    TEST_RUN(test_value_string);
    TEST_RUN(test_value_truthiness);
    
}

static void run_string_tests(void) {
    // String library
    TEST_RUN(test_string_length);
    TEST_RUN(test_string_upper);
    TEST_RUN(test_string_lower);
    TEST_RUN(test_string_trim);
    TEST_RUN(test_string_substring);
    TEST_RUN(test_string_index_of);
    TEST_RUN(test_string_index_of_not_found);
}

static void run_string_lookup_tests(void) {
    TEST_RUN(test_string_contains);
}

static void run_string_extra_tests(void) {
    TEST_RUN(test_string_starts_with);
    TEST_RUN(test_string_ends_with);
    TEST_RUN(test_string_repeat);
    TEST_RUN(test_string_reverse);
    TEST_RUN(test_string_char_at);
    TEST_RUN(test_io_binary_safe_read_write);
}

static void run_math_tests(void) {
    // Math library
    TEST_RUN(test_math_constants);
    TEST_RUN(test_math_nan_preserves_number_representation);
    TEST_RUN(test_math_abs);
    TEST_RUN(test_math_min_max);
    TEST_RUN(test_math_floor_ceil_round);
    TEST_RUN(test_math_pow_sqrt);
    TEST_RUN(test_math_trig);
}

static void run_math_extra_tests(void) {
    TEST_RUN(test_math_clamp);
    TEST_RUN(test_math_sign);
    TEST_RUN(test_math_random);
    TEST_RUN(test_math_random_int);
}

static void run_builtin_tests(void) {
    // Builtins
    TEST_RUN(test_builtin_type);
    TEST_RUN(test_builtin_len);
    TEST_RUN(test_builtin_str);
    TEST_RUN(test_builtin_int);
    TEST_RUN(test_builtin_float);
    TEST_RUN(test_builtin_bool);
    TEST_RUN(test_builtin_assert_truthiness);
}

int main(void) {
    printf("\n=== Standard Library Tests ===\n\n");
    TEST_BEGIN();
    run_value_and_string_tests();
    run_string_tests();
    run_string_lookup_tests();
    run_string_extra_tests();
    run_math_tests();
    run_math_extra_tests();
    run_builtin_tests();
    
    TEST_END();
}
