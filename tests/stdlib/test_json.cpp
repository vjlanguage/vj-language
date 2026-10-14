/**
 * @file test_json.cpp
 * @brief Tests for JSON library
 */

#include <cstdio>
#include "../test.h"
#include "vj/json.hpp"
#include "vj/json_stdlib_impl.hpp"
#include "vj/json_view.hpp"

#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>


// ============================================================================
// Value Construction Tests
// ============================================================================

TEST(test_json_null) {
    vj::JsonValueGuard v(vj_json_null());
    vj::JsonValueView const view(v.get());
    TEST_ASSERT(v, "Should create null value");
    TEST_ASSERT(view.is_null(), "Should be null type");
    TEST_ASSERT(view.type() == vj::JsonType::null_value, "Type should be null_value");
}

TEST(test_json_bool) {
    vj::JsonValueGuard t(vj_json_bool(true));
    vj::JsonValueGuard f(vj_json_bool(false));
    vj::JsonValueView const true_view(t.get());
    vj::JsonValueView const false_view(f.get());
    
    TEST_ASSERT(true_view.is_bool(), "Should be bool type");
    TEST_ASSERT(true_view.boolean() == true, "Should be true");
    TEST_ASSERT(false_view.boolean() == false, "Should be false");
}

TEST(test_json_number) {
    VjJsonValue* n = vj_json_number(42.5);
    TEST_ASSERT(vj_json_is_number(n), "Should be number type");
    TEST_ASSERT(vj_json_get_number(n) == 42.5, "Should equal 42.5");
    vj_json_free(n);
}

TEST(test_json_string) {
    VjJsonValue* s = vj_json_string("hello");
    TEST_ASSERT(vj_json_is_string(s), "Should be string type");
    TEST_ASSERT(strcmp(vj_json_get_string(s), "hello") == 0, "Should equal 'hello'");
    vj_json_free(s);
}

// ============================================================================
// Array Tests
// ============================================================================

TEST(test_json_array) {
    VjJsonValue* arr = vj_json_array();
    TEST_ASSERT(vj_json_is_array(arr), "Should be array type");
    TEST_ASSERT(vj_json_array_length(arr) == 0, "Should be empty");
    
    vj_json_array_push(arr, vj_json_number(1));
    vj_json_array_push(arr, vj_json_number(2));
    vj_json_array_push(arr, vj_json_number(3));
    
    TEST_ASSERT(vj_json_array_length(arr) == 3, "Should have 3 elements");
    TEST_ASSERT(vj_json_get_number(vj_json_array_get(arr, 0)) == 1, "First element should be 1");
    TEST_ASSERT(vj_json_get_number(vj_json_array_get(arr, 2)) == 3, "Third element should be 3");
    TEST_ASSERT(vj_json_array_get(arr, 5) == nullptr, "Out of bounds should return nullptr");
    
    vj_json_free(arr);
}

// ============================================================================
// Object Tests
// ============================================================================

TEST(test_json_object) {
    VjJsonValue* obj = vj_json_object();
    TEST_ASSERT(vj_json_is_object(obj), "Should be object type");
    TEST_ASSERT(vj_json_object_size(obj) == 0, "Should be empty");
    
    vj_json_object_set(obj, "name", vj_json_string("Alice"));
    vj_json_object_set(obj, "age", vj_json_number(30));
    
    TEST_ASSERT(vj_json_object_size(obj) == 2, "Should have 2 pairs");
    TEST_ASSERT(vj_json_object_has(obj, "name"), "Should have 'name' key");
    TEST_ASSERT(strcmp(vj_json_get_string(vj_json_object_get(obj, "name")), "Alice") == 0, "Name should be Alice");
    TEST_ASSERT(vj_json_get_number(vj_json_object_get(obj, "age")) == 30, "Age should be 30");
    
    vj_json_free(obj);
}

TEST(test_json_object_update) {
    VjJsonValue* obj = vj_json_object();
    vj_json_object_set(obj, "key", vj_json_number(1));
    vj_json_object_set(obj, "key", vj_json_number(2));  // Update
    
    TEST_ASSERT(vj_json_object_size(obj) == 1, "Should still have 1 pair");
    TEST_ASSERT(vj_json_get_number(vj_json_object_get(obj, "key")) == 2, "Value should be updated to 2");
    
    vj_json_free(obj);
}

TEST(test_json_object_remove) {
    VjJsonValue* obj = vj_json_object();
    vj_json_object_set(obj, "a", vj_json_number(1));
    vj_json_object_set(obj, "b", vj_json_number(2));
    
    TEST_ASSERT(vj_json_object_remove(obj, "a"), "Should remove 'a'");
    TEST_ASSERT(!vj_json_object_has(obj, "a"), "Should not have 'a'");
    TEST_ASSERT(vj_json_object_size(obj) == 1, "Should have 1 pair");
    
    vj_json_free(obj);
}

TEST(test_json_object_add_helpers_copy_dynamic_keys) {
    VjJsonValue* obj = vj_json_object();
    TEST_ASSERT(obj != nullptr, "Should create object");

    char* string_key = strdup("content-type");
    char* integer_key = strdup("content-length");
    char* bool_key = strdup("secure");
    char* object_key = strdup("headers");
    TEST_ASSERT(string_key && integer_key && bool_key && object_key,
                "Should allocate dynamic keys");

    TEST_ASSERT(vj_json_object_add_string(obj, string_key, "application/json"),
                "String helper should add a field");
    TEST_ASSERT(vj_json_object_add_integer(obj, integer_key, 39),
                "Integer helper should add a field");
    TEST_ASSERT(vj_json_object_add_bool(obj, bool_key, true),
                "Bool helper should add a field");
    VjJsonValue* nested = vj_json_object_add_object(obj, object_key);
    TEST_ASSERT(nested != nullptr, "Object helper should add a field");
    TEST_ASSERT(vj_json_object_add_string(nested, "accept", "*/*"),
                "Nested object should remain writable");
    vj_json_free(nested);

    free(string_key);
    free(integer_key);
    free(bool_key);
    free(object_key);

    TEST_ASSERT(strcmp(vj_json_object_get_string(obj, "content-type"), "application/json") == 0,
                "String helper must own its key");
    TEST_ASSERT(vj_json_get_number(vj_json_object_get(obj, "content-length")) == 39,
                "Integer helper must own its key");
    TEST_ASSERT(vj_json_get_bool(vj_json_object_get(obj, "secure")),
                "Bool helper must own its key");
    VjJsonValue* retained = vj_json_object_get(obj, "headers");
    TEST_ASSERT(retained != nullptr, "Object helper must own its key");
    TEST_ASSERT(strcmp(vj_json_object_get_string(retained, "accept"), "*/*") == 0,
                "Nested object remains readable after dynamic key release");
    vj_json_free(retained);
    vj_json_free(obj);
}

static bool test_json_write_callback(void* context, const char* data, size_t length) {
    auto* const output = static_cast<std::string*>(context);
    if (!output || (!data && length != 0)) return false;
    output->append(data ? data : "", length);
    return true;
}

TEST(test_json_internal_object_entry_write) {
    VjJsonResult parsed = vj_json_parse("{\"stable\":{\"x\":1},\"message\":\"hi\"}");
    std::string nested;
    std::string string;
    bool const nested_ok = vj::stdlib::vj_json_object_write_entry_impl(
        parsed.value, 0, &nested, test_json_write_callback);
    bool const string_ok = vj::stdlib::vj_json_object_write_entry_impl(
        parsed.value, 1, &string, test_json_write_callback);

    TEST_ASSERT(nested_ok && nested == "{\"x\":1}",
                "internal entry writer should preserve nested JSON values");
    TEST_ASSERT(string_ok && string == "\"hi\"",
                "internal entry writer should preserve scalar JSON values");

    vj_json_result_free(&parsed);
}

TEST(test_json_internal_value_write) {
    VjJsonResult parsed = vj_json_parse("{\"stable\":[1,{\"x\":true}],\"message\":\"hi\"}");
    std::string output;
    bool const written = vj::stdlib::vj_json_write_value_impl(
        parsed.value, &output, test_json_write_callback);

    TEST_ASSERT(written && output == "{\"stable\":[1,{\"x\":true}],\"message\":\"hi\"}",
                "internal value writer should preserve the complete JSON tree");

    vj_json_result_free(&parsed);
}

TEST(test_json_internal_string_write) {
    const char input[] = "middleware \"rejected\"\nrequest";
    std::string output;
    bool const written = vj::stdlib::vj_json_write_string_impl(
        input, sizeof(input) - 1, &output, test_json_write_callback);

    TEST_ASSERT(written && output == "\"middleware \\\"rejected\\\"\\nrequest\"",
                "internal string writer should preserve JSON escaping");
}

// ============================================================================
// Parsing Tests
// ============================================================================

TEST(test_json_parse_null) {
    vj::JsonResultGuard r(vj_json_parse("null"));
    TEST_ASSERT(r.error() == nullptr, "Should not have error");
    TEST_ASSERT(r.view().is_null(), "Should parse null");
}

TEST(test_json_parse_bool) {
    VjJsonResult r1 = vj_json_parse("true");
    VjJsonResult r2 = vj_json_parse("false");
    
    TEST_ASSERT(vj_json_get_bool(r1.value) == true, "Should parse true");
    TEST_ASSERT(vj_json_get_bool(r2.value) == false, "Should parse false");
    
    vj_json_result_free(&r1);
    vj_json_result_free(&r2);
}

TEST(test_json_parse_number) {
    VjJsonResult r1 = vj_json_parse("42");
    VjJsonResult r2 = vj_json_parse("-3.14");
    VjJsonResult r3 = vj_json_parse("1.5e10");
    
    TEST_ASSERT(vj_json_get_number(r1.value) == 42, "Should parse integer");
    TEST_ASSERT(fabs(vj_json_get_number(r2.value) - (-3.14)) < 0.001, "Should parse negative decimal");
    TEST_ASSERT(vj_json_get_number(r3.value) == 1.5e10, "Should parse scientific notation");
    
    vj_json_result_free(&r1);
    vj_json_result_free(&r2);
    vj_json_result_free(&r3);
}

TEST(test_json_parse_string) {
    VjJsonResult r = vj_json_parse("\"hello world\"");
    TEST_ASSERT(strcmp(vj_json_get_string(r.value), "hello world") == 0, "Should parse string");
    vj_json_result_free(&r);
}

TEST(test_json_parse_string_escapes) {
    VjJsonResult r = vj_json_parse("\"line1\\nline2\\ttab\\\"quote\\\"\"");
    const char* s = vj_json_get_string(r.value);
    TEST_ASSERT(strcmp(s, "line1\nline2\ttab\"quote\"") == 0, "Should parse escape sequences");
    vj_json_result_free(&r);
}

TEST(test_json_parse_array) {
    VjJsonResult r = vj_json_parse("[1, 2, 3]");
    TEST_ASSERT(vj_json_is_array(r.value), "Should be array");
    TEST_ASSERT(vj_json_array_length(r.value) == 3, "Should have 3 elements");
    TEST_ASSERT(vj_json_get_number(vj_json_array_get(r.value, 1)) == 2, "Second element should be 2");
    vj_json_result_free(&r);
}

TEST(test_json_parse_object) {
    VjJsonResult r = vj_json_parse("{\"name\": \"Bob\", \"age\": 25}");
    TEST_ASSERT(vj_json_is_object(r.value), "Should be object");
    TEST_ASSERT(strcmp(vj_json_get_string(vj_json_object_get(r.value, "name")), "Bob") == 0, "Name should be Bob");
    TEST_ASSERT(vj_json_get_number(vj_json_object_get(r.value, "age")) == 25, "Age should be 25");
    vj_json_result_free(&r);
}

TEST(test_json_parse_nested) {
    const char* json = "{\"users\": [{\"id\": 1}, {\"id\": 2}], \"count\": 2}";
    VjJsonResult r = vj_json_parse(json);
    
    TEST_ASSERT(vj_json_is_object(r.value), "Should be object");

    VjJsonValue const* users = vj_json_object_get(r.value, "users");
    TEST_ASSERT(vj_json_is_array(users), "users should be array");
    TEST_ASSERT(vj_json_array_length(users) == 2, "users should have 2 elements");

    VjJsonValue const* first_user = vj_json_array_get(users, 0);
    TEST_ASSERT(vj_json_get_number(vj_json_object_get(first_user, "id")) == 1, "First user id should be 1");
    
    vj_json_result_free(&r);
}

TEST(test_json_parse_error) {
    VjJsonResult r = vj_json_parse("{invalid}");
    TEST_ASSERT(r.error != nullptr, "Should have error");
    TEST_ASSERT(r.value == nullptr, "Should not have value");
    vj_json_result_free(&r);
}

// ============================================================================
// Serialization Tests
// ============================================================================

TEST(test_json_stringify_primitives) {
    char* s1 = vj_json_stringify(vj_json_null());
    char* s2 = vj_json_stringify(vj_json_bool(true));
    char* s3 = vj_json_stringify(vj_json_number(42));
    char* s4 = vj_json_stringify(vj_json_string("hello"));
    
    TEST_ASSERT(strcmp(s1, "null") == 0, "Should stringify null");
    TEST_ASSERT(strcmp(s2, "true") == 0, "Should stringify true");
    TEST_ASSERT(strcmp(s3, "42") == 0, "Should stringify integer");
    TEST_ASSERT(strcmp(s4, "\"hello\"") == 0, "Should stringify string");
    
    free(s1);
    free(s2);
    free(s3);
    free(s4);
}

TEST(test_json_stringify_array) {
    VjJsonValue* arr = vj_json_array();
    vj_json_array_push(arr, vj_json_number(1));
    vj_json_array_push(arr, vj_json_number(2));
    
    char* s = vj_json_stringify(arr);
    TEST_ASSERT(strcmp(s, "[1,2]") == 0, "Should stringify array");
    
    free(s);
    vj_json_free(arr);
}

TEST(test_json_stringify_object) {
    VjJsonValue* obj = vj_json_object();
    vj_json_object_set(obj, "x", vj_json_number(10));
    
    char* s = vj_json_stringify(obj);
    TEST_ASSERT(strcmp(s, "{\"x\":10}") == 0, "Should stringify object");
    
    free(s);
    vj_json_free(obj);
}

TEST(test_json_roundtrip) {
    const char* original = "{\"name\":\"test\",\"values\":[1,2,3],\"nested\":{\"key\":true}}";
    
    VjJsonResult r = vj_json_parse(original);
    TEST_ASSERT(r.error == nullptr, "Should parse original");
    
    char* serialized = vj_json_stringify(r.value);
    VjJsonResult r2 = vj_json_parse(serialized);
    TEST_ASSERT(r2.error == nullptr, "Should parse serialized");
    
    TEST_ASSERT(vj_json_equals(r.value, r2.value), "Roundtrip should preserve value");
    
    free(serialized);
    vj_json_result_free(&r);
    vj_json_result_free(&r2);
}

// ============================================================================
// Path Access Tests
// ============================================================================

TEST(test_json_path_simple) {
    const char* json = "{\"user\": {\"name\": \"Alice\", \"tags\": [\"admin\", \"user\"]}}";
    VjJsonResult r = vj_json_parse(json);

    VjJsonValue const* name = vj_json_get_path(r.value, "user.name");
    TEST_ASSERT(strcmp(vj_json_get_string(name), "Alice") == 0, "Should get nested name");

    VjJsonValue const* tag = vj_json_get_path(r.value, "user.tags[1]");
    TEST_ASSERT(strcmp(vj_json_get_string(tag), "user") == 0, "Should get array element");
    
    vj_json_result_free(&r);
}

// ============================================================================
// Clone and Equality Tests
// ============================================================================

TEST(test_json_clone) {
    const char* json = "{\"a\": [1, 2], \"b\": {\"c\": 3}}";
    VjJsonResult r = vj_json_parse(json);
    
    VjJsonValue* clone = vj_json_clone(r.value);
    TEST_ASSERT(clone != r.value, "Clone should be different pointer");
    TEST_ASSERT(vj_json_equals(r.value, clone), "Clone should be equal");
    
    // Modify clone shouldn't affect original
    vj_json_array_push(vj_json_object_get(clone, "a"), vj_json_number(4));
    TEST_ASSERT(vj_json_array_length(vj_json_object_get(r.value, "a")) == 2, "Original should be unchanged");
    TEST_ASSERT(vj_json_array_length(vj_json_object_get(clone, "a")) == 3, "Clone should be modified");
    
    vj_json_free(clone);
    vj_json_result_free(&r);
}

TEST(test_json_object_key_at) {
    VjJsonValue* obj = vj_json_object();
    vj_json_object_set(obj, "first", vj_json_number(1));
    vj_json_object_set(obj, "second", vj_json_number(2));

    VjJsonValue* key0 = vj_json_object_key_at(obj, 0);
    VjJsonValue* key1 = vj_json_object_key_at(obj, 1);
    VjJsonValue const* key2 = vj_json_object_key_at(obj, 2);

    TEST_ASSERT(key0 != nullptr, "First key should exist");
    TEST_ASSERT(strcmp(vj_json_get_string(key0), "first") == 0, "First key should preserve insertion order");
    TEST_ASSERT(key1 != nullptr, "Second key should exist");
    TEST_ASSERT(strcmp(vj_json_get_string(key1), "second") == 0, "Second key should preserve insertion order");
    TEST_ASSERT(key2 == nullptr, "Out-of-range key lookup should return null");

    vj_json_free(key0);
    vj_json_free(key1);
    vj_json_free(obj);
}

TEST(test_json_internal_scalar_entry_copy) {
    VjJsonValue* source = vj_json_object();
    vj_json_object_set(source, "first", vj_json_integer(1));
    vj_json_object_set(source, "second", vj_json_string("two"));
    VjJsonValue* nested = vj_json_object_add_object(source, "nested");
    vj_json_object_set(nested, "value", vj_json_bool(true));

    const char* key = nullptr;
    size_t key_length = 0;
    TEST_ASSERT(vj::stdlib::vj_json_object_key_view_impl(
                    source, 1, &key, &key_length),
                "Internal key view should find the second entry");
    TEST_ASSERT(key_length == 6 && strncmp(key, "second", key_length) == 0,
                "Internal key view should preserve key bytes");

    VjJsonValue* target = vj_json_object();
    TEST_ASSERT(vj::stdlib::vj_json_object_copy_scalar_entry_impl(target, source, 0),
                "Internal entry copy should copy scalar values");
    TEST_ASSERT(vj::stdlib::vj_json_object_copy_scalar_entry_impl(target, source, 1),
                "Internal entry copy should copy string values");
    TEST_ASSERT(!vj::stdlib::vj_json_object_copy_scalar_entry_impl(target, source, 2),
                "Internal scalar entry copy should reject compound values");

    char* serialized = vj_json_stringify(target);
    TEST_ASSERT(strcmp(serialized, "{\"first\":1,\"second\":\"two\"}") == 0,
                "Internal entry copy should preserve JSON output");

    free(serialized);
    vj_json_free(target);
    vj_json_free(source);
}

TEST(test_json_equals) {
    VjJsonResult r1 = vj_json_parse("{\"x\": 1}");
    VjJsonResult r2 = vj_json_parse("{\"x\": 1}");
    VjJsonResult r3 = vj_json_parse("{\"x\": 2}");
    
    TEST_ASSERT(vj_json_equals(r1.value, r2.value), "Same content should be equal");
    TEST_ASSERT(!vj_json_equals(r1.value, r3.value), "Different content should not be equal");
    
    vj_json_result_free(&r1);
    vj_json_result_free(&r2);
    vj_json_result_free(&r3);
}

TEST(test_json_length_delimited_entry_visit) {
    const char* raw = "{\"a\":7,\"a\\u0000b\":[true,null],\"\":2}";
    VjJsonResult source = vj_json_parse(raw);
    VjJsonValue* target = vj_json_object();
    struct CopyContext { VjJsonValue* target; size_t calls; } context{target, 0};
    const auto copy = [](void* opaque, const char* key, size_t length,
                         const VjJsonValue* child) -> bool {
        auto* state = static_cast<CopyContext*>(opaque);
        ++state->calls;
        return vj::stdlib::vj_json_object_set_key_n_impl(
            state->target, key, length, vj_json_clone(child));
    };
    TEST_ASSERT(vj::stdlib::vj_json_object_visit_impl(source.value, &context, copy),
                "Visitor copies each exact key and corresponding value");
    TEST_ASSERT(context.calls == 3, "Each entry is visited once");
    vj_json_result_free(&source);
    char* text = vj_json_stringify(target);
    TEST_ASSERT(strcmp(text, raw) == 0, "Independent copy survives source destruction");
    free(text);
    size_t calls = 0;
    const auto stop = [](void* opaque, const char*, size_t, const VjJsonValue*) -> bool {
        ++*static_cast<size_t*>(opaque);
        return false;
    };
    TEST_ASSERT(!vj::stdlib::vj_json_object_visit_impl(target, &calls, stop) && calls == 1,
                "Callback failure stops traversal without replay");
    TEST_ASSERT(!vj::stdlib::vj_json_object_visit_impl(nullptr, &context, copy),
                "Invalid object is rejected");
    TEST_ASSERT(!vj::stdlib::vj_json_object_visit_impl(target, &context, nullptr),
                "Missing callback is rejected");
    VjJsonValue* empty = vj_json_object();
    calls = 0;
    TEST_ASSERT(vj::stdlib::vj_json_object_visit_impl(empty, &calls, stop) && calls == 0,
                "Empty object succeeds without callbacks");
    vj_json_free(empty);
    vj_json_free(target);
}

// ============================================================================
// Main
// ============================================================================

static void run_json_construction_tests(void) {
    printf("\n-- Value Construction Tests --\n");
    TEST_RUN(test_json_null);
    TEST_RUN(test_json_bool);
    TEST_RUN(test_json_number);
    TEST_RUN(test_json_string);
    
    printf("\n-- Array Tests --\n");
    TEST_RUN(test_json_array);
}

static void run_json_object_tests(void) {
    printf("\n-- Object Tests --\n");
    TEST_RUN(test_json_object);
    TEST_RUN(test_json_object_update);
    TEST_RUN(test_json_object_remove);
    TEST_RUN(test_json_object_add_helpers_copy_dynamic_keys);
    TEST_RUN(test_json_internal_object_entry_write);
}

static void run_json_parsing_tests(void) {
    printf("\n-- Parsing Tests --\n");
    TEST_RUN(test_json_parse_null);
    TEST_RUN(test_json_parse_bool);
    TEST_RUN(test_json_parse_number);
    TEST_RUN(test_json_parse_string);
    TEST_RUN(test_json_parse_string_escapes);
}

static void run_json_composite_parsing_tests(void) {
    TEST_RUN(test_json_parse_array);
    TEST_RUN(test_json_parse_object);
    TEST_RUN(test_json_parse_nested);
    TEST_RUN(test_json_parse_error);
}

static void run_json_serialization_tests(void) {
    printf("\n-- Serialization Tests --\n");
    TEST_RUN(test_json_stringify_primitives);
    TEST_RUN(test_json_stringify_array);
    TEST_RUN(test_json_stringify_object);
    TEST_RUN(test_json_roundtrip);
}

static void run_json_access_tests(void) {
    printf("\n-- Path Access Tests --\n");
    TEST_RUN(test_json_path_simple);
    TEST_RUN(test_json_object_key_at);
    TEST_RUN(test_json_internal_scalar_entry_copy);
    TEST_RUN(test_json_length_delimited_entry_visit);
    
    printf("\n-- Clone and Equality Tests --\n");
    TEST_RUN(test_json_clone);
    TEST_RUN(test_json_equals);
}

int main(void) {
    TEST_BEGIN();
    run_json_construction_tests();
    run_json_object_tests();
    run_json_parsing_tests();
    run_json_composite_parsing_tests();
    run_json_serialization_tests();
    run_json_access_tests();
    
    TEST_END();
}
