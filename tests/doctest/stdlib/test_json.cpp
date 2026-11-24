/**
 * @file test_json.cpp
 * @brief Tests for JSON library
 */

#include <doctest/doctest.h>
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

TEST_CASE("test_json_null") {
    vj::JsonValueGuard v(vj_json_null());
    vj::JsonValueView const view(v.get());
    CHECK(v);
    CHECK(view.is_null());
    CHECK(view.type() == vj::JsonType::null_value);
}

TEST_CASE("test_json_bool") {
    vj::JsonValueGuard t(vj_json_bool(true));
    vj::JsonValueGuard f(vj_json_bool(false));
    vj::JsonValueView const true_view(t.get());
    vj::JsonValueView const false_view(f.get());
    
    CHECK(true_view.is_bool());
    CHECK(true_view.boolean() == true);
    CHECK(false_view.boolean() == false);
}

TEST_CASE("test_json_number") {
    VjJsonValue* n = vj_json_number(42.5);
    CHECK(vj_json_is_number(n));
    CHECK(vj_json_get_number(n) == 42.5);
    vj_json_free(n);
}

TEST_CASE("test_json_string") {
    VjJsonValue* s = vj_json_string("hello");
    CHECK(vj_json_is_string(s));
    CHECK(strcmp(vj_json_get_string(s), "hello") == 0);
    vj_json_free(s);
}

// ============================================================================
// Array Tests
// ============================================================================

TEST_CASE("test_json_array") {
    VjJsonValue* arr = vj_json_array();
    CHECK(vj_json_is_array(arr));
    CHECK(vj_json_array_length(arr) == 0);
    
    vj_json_array_push(arr, vj_json_number(1));
    vj_json_array_push(arr, vj_json_number(2));
    vj_json_array_push(arr, vj_json_number(3));
    
    CHECK(vj_json_array_length(arr) == 3);
    CHECK(vj_json_get_number(vj_json_array_get(arr, 0)) == 1);
    CHECK(vj_json_get_number(vj_json_array_get(arr, 2)) == 3);
    CHECK(vj_json_array_get(arr, 5) == nullptr);
    
    vj_json_free(arr);
}

// ============================================================================
// Object Tests
// ============================================================================

TEST_CASE("test_json_object") {
    VjJsonValue* obj = vj_json_object();
    CHECK(vj_json_is_object(obj));
    CHECK(vj_json_object_size(obj) == 0);
    
    vj_json_object_set(obj, "name", vj_json_string("Alice"));
    vj_json_object_set(obj, "age", vj_json_number(30));
    
    CHECK(vj_json_object_size(obj) == 2);
    CHECK(vj_json_object_has(obj, "name"));
    CHECK(strcmp(vj_json_get_string(vj_json_object_get(obj, "name")), "Alice") == 0);
    CHECK(vj_json_get_number(vj_json_object_get(obj, "age")) == 30);
    
    vj_json_free(obj);
}

TEST_CASE("test_json_object_update") {
    VjJsonValue* obj = vj_json_object();
    vj_json_object_set(obj, "key", vj_json_number(1));
    vj_json_object_set(obj, "key", vj_json_number(2));  // Update
    
    CHECK(vj_json_object_size(obj) == 1);
    CHECK(vj_json_get_number(vj_json_object_get(obj, "key")) == 2);
    
    vj_json_free(obj);
}

TEST_CASE("test_json_object_remove") {
    VjJsonValue* obj = vj_json_object();
    vj_json_object_set(obj, "a", vj_json_number(1));
    vj_json_object_set(obj, "b", vj_json_number(2));
    
    CHECK(vj_json_object_remove(obj, "a"));
    CHECK(!vj_json_object_has(obj, "a"));
    CHECK(vj_json_object_size(obj) == 1);
    
    vj_json_free(obj);
}

TEST_CASE("test_json_object_add_helpers_copy_dynamic_keys") {
    VjJsonValue* obj = vj_json_object();
    CHECK(obj != nullptr);

    char* string_key = strdup("content-type");
    char* integer_key = strdup("content-length");
    char* bool_key = strdup("secure");
    char* object_key = strdup("headers");
    CHECK((string_key && integer_key && bool_key && object_key) == true);

    CHECK(vj_json_object_add_string(obj, string_key, "application/json"));
    CHECK(vj_json_object_add_integer(obj, integer_key, 39));
    CHECK(vj_json_object_add_bool(obj, bool_key, true));
    VjJsonValue* nested = vj_json_object_add_object(obj, object_key);
    CHECK(nested != nullptr);
    CHECK(vj_json_object_add_string(nested, "accept", "*/*"));
    vj_json_free(nested);

    free(string_key);
    free(integer_key);
    free(bool_key);
    free(object_key);

    CHECK(strcmp(vj_json_object_get_string(obj, "content-type"), "application/json") == 0);
    CHECK(vj_json_get_number(vj_json_object_get(obj, "content-length")) == 39);
    CHECK(vj_json_get_bool(vj_json_object_get(obj, "secure")));
    VjJsonValue* retained = vj_json_object_get(obj, "headers");
    CHECK(retained != nullptr);
    CHECK(strcmp(vj_json_object_get_string(retained, "accept"), "*/*") == 0);
    vj_json_free(retained);
    vj_json_free(obj);
}

static bool test_json_write_callback(void* context, const char* data, size_t length) {
    auto* const output = static_cast<std::string*>(context);
    if (!output || (!data && length != 0)) return false;
    output->append(data ? data : "", length);
    return true;
}

TEST_CASE("test_json_internal_object_entry_write") {
    VjJsonResult parsed = vj_json_parse("{\"stable\":{\"x\":1},\"message\":\"hi\"}");
    std::string nested;
    std::string string;
    bool const nested_ok = vj::stdlib::vj_json_object_write_entry_impl(
        parsed.value, 0, &nested, test_json_write_callback);
    bool const string_ok = vj::stdlib::vj_json_object_write_entry_impl(
        parsed.value, 1, &string, test_json_write_callback);

    CHECK((nested_ok && nested == "{\"x\":1}") == true);
    CHECK((string_ok && string == "\"hi\"") == true);

    vj_json_result_free(&parsed);
}

TEST_CASE("test_json_internal_value_write") {
    VjJsonResult parsed = vj_json_parse("{\"stable\":[1,{\"x\":true}],\"message\":\"hi\"}");
    std::string output;
    bool const written = vj::stdlib::vj_json_write_value_impl(
        parsed.value, &output, test_json_write_callback);

    CHECK((written && output == "{\"stable\":[1,{\"x\":true}],\"message\":\"hi\"}") == true);

    vj_json_result_free(&parsed);
}

TEST_CASE("test_json_internal_string_write") {
    const char input[] = "middleware \"rejected\"\nrequest";
    std::string output;
    bool const written = vj::stdlib::vj_json_write_string_impl(
        input, sizeof(input) - 1, &output, test_json_write_callback);

    CHECK((written && output == "\"middleware \\\"rejected\\\"\\nrequest\"") == true);
}

// ============================================================================
// Parsing Tests
// ============================================================================

TEST_CASE("test_json_parse_null") {
    vj::JsonResultGuard r(vj_json_parse("null"));
    CHECK(r.error() == nullptr);
    CHECK(r.view().is_null());
}

TEST_CASE("test_json_parse_bool") {
    VjJsonResult r1 = vj_json_parse("true");
    VjJsonResult r2 = vj_json_parse("false");
    
    CHECK(vj_json_get_bool(r1.value) == true);
    CHECK(vj_json_get_bool(r2.value) == false);
    
    vj_json_result_free(&r1);
    vj_json_result_free(&r2);
}

TEST_CASE("test_json_parse_number") {
    VjJsonResult r1 = vj_json_parse("42");
    VjJsonResult r2 = vj_json_parse("-3.14");
    VjJsonResult r3 = vj_json_parse("1.5e10");
    
    CHECK(vj_json_get_number(r1.value) == 42);
    CHECK(fabs(vj_json_get_number(r2.value) - (-3.14)) < 0.001);
    CHECK(vj_json_get_number(r3.value) == 1.5e10);
    
    vj_json_result_free(&r1);
    vj_json_result_free(&r2);
    vj_json_result_free(&r3);
}

TEST_CASE("test_json_parse_string") {
    VjJsonResult r = vj_json_parse("\"hello world\"");
    CHECK(strcmp(vj_json_get_string(r.value), "hello world") == 0);
    vj_json_result_free(&r);
}

TEST_CASE("test_json_parse_string_escapes") {
    VjJsonResult r = vj_json_parse("\"line1\\nline2\\ttab\\\"quote\\\"\"");
    const char* s = vj_json_get_string(r.value);
    CHECK(strcmp(s, "line1\nline2\ttab\"quote\"") == 0);
    vj_json_result_free(&r);
}

TEST_CASE("test_json_parse_array") {
    VjJsonResult r = vj_json_parse("[1, 2, 3]");
    CHECK(vj_json_is_array(r.value));
    CHECK(vj_json_array_length(r.value) == 3);
    CHECK(vj_json_get_number(vj_json_array_get(r.value, 1)) == 2);
    vj_json_result_free(&r);
}

TEST_CASE("test_json_parse_object") {
    VjJsonResult r = vj_json_parse("{\"name\": \"Bob\", \"age\": 25}");
    CHECK(vj_json_is_object(r.value));
    CHECK(strcmp(vj_json_get_string(vj_json_object_get(r.value, "name")), "Bob") == 0);
    CHECK(vj_json_get_number(vj_json_object_get(r.value, "age")) == 25);
    vj_json_result_free(&r);
}

TEST_CASE("test_json_parse_nested") {
    const char* json = "{\"users\": [{\"id\": 1}, {\"id\": 2}], \"count\": 2}";
    VjJsonResult r = vj_json_parse(json);
    
    CHECK(vj_json_is_object(r.value));

    VjJsonValue const* users = vj_json_object_get(r.value, "users");
    CHECK(vj_json_is_array(users));
    CHECK(vj_json_array_length(users) == 2);

    VjJsonValue const* first_user = vj_json_array_get(users, 0);
    CHECK(vj_json_get_number(vj_json_object_get(first_user, "id")) == 1);
    
    vj_json_result_free(&r);
}

TEST_CASE("test_json_parse_error") {
    VjJsonResult r = vj_json_parse("{invalid}");
    CHECK(r.error != nullptr);
    CHECK(r.value == nullptr);
    vj_json_result_free(&r);
}

// ============================================================================
// Serialization Tests
// ============================================================================

TEST_CASE("test_json_stringify_primitives") {
    char* s1 = vj_json_stringify(vj_json_null());
    char* s2 = vj_json_stringify(vj_json_bool(true));
    char* s3 = vj_json_stringify(vj_json_number(42));
    char* s4 = vj_json_stringify(vj_json_string("hello"));
    
    CHECK(strcmp(s1, "null") == 0);
    CHECK(strcmp(s2, "true") == 0);
    CHECK(strcmp(s3, "42") == 0);
    CHECK(strcmp(s4, "\"hello\"") == 0);
    
    free(s1);
    free(s2);
    free(s3);
    free(s4);
}

TEST_CASE("test_json_stringify_array") {
    VjJsonValue* arr = vj_json_array();
    vj_json_array_push(arr, vj_json_number(1));
    vj_json_array_push(arr, vj_json_number(2));
    
    char* s = vj_json_stringify(arr);
    CHECK(strcmp(s, "[1,2]") == 0);
    
    free(s);
    vj_json_free(arr);
}

TEST_CASE("test_json_stringify_object") {
    VjJsonValue* obj = vj_json_object();
    vj_json_object_set(obj, "x", vj_json_number(10));
    
    char* s = vj_json_stringify(obj);
    CHECK(strcmp(s, "{\"x\":10}") == 0);
    
    free(s);
    vj_json_free(obj);
}

TEST_CASE("test_json_roundtrip") {
    const char* original = "{\"name\":\"test\",\"values\":[1,2,3],\"nested\":{\"key\":true}}";
    
    VjJsonResult r = vj_json_parse(original);
    CHECK(r.error == nullptr);
    
    char* serialized = vj_json_stringify(r.value);
    VjJsonResult r2 = vj_json_parse(serialized);
    CHECK(r2.error == nullptr);
    
    CHECK(vj_json_equals(r.value, r2.value));
    
    free(serialized);
    vj_json_result_free(&r);
    vj_json_result_free(&r2);
}

// ============================================================================
// Path Access Tests
// ============================================================================

TEST_CASE("test_json_path_simple") {
    const char* json = "{\"user\": {\"name\": \"Alice\", \"tags\": [\"admin\", \"user\"]}}";
    VjJsonResult r = vj_json_parse(json);

    VjJsonValue const* name = vj_json_get_path(r.value, "user.name");
    CHECK(strcmp(vj_json_get_string(name), "Alice") == 0);

    VjJsonValue const* tag = vj_json_get_path(r.value, "user.tags[1]");
    CHECK(strcmp(vj_json_get_string(tag), "user") == 0);
    
    vj_json_result_free(&r);
}

// ============================================================================
// Clone and Equality Tests
// ============================================================================

TEST_CASE("test_json_clone") {
    const char* json = "{\"a\": [1, 2], \"b\": {\"c\": 3}}";
    VjJsonResult r = vj_json_parse(json);
    
    VjJsonValue* clone = vj_json_clone(r.value);
    CHECK(clone != r.value);
    CHECK(vj_json_equals(r.value, clone));
    
    // Modify clone shouldn't affect original
    vj_json_array_push(vj_json_object_get(clone, "a"), vj_json_number(4));
    CHECK(vj_json_array_length(vj_json_object_get(r.value, "a")) == 2);
    CHECK(vj_json_array_length(vj_json_object_get(clone, "a")) == 3);
    
    vj_json_free(clone);
    vj_json_result_free(&r);
}

TEST_CASE("test_json_object_key_at") {
    VjJsonValue* obj = vj_json_object();
    vj_json_object_set(obj, "first", vj_json_number(1));
    vj_json_object_set(obj, "second", vj_json_number(2));

    VjJsonValue* key0 = vj_json_object_key_at(obj, 0);
    VjJsonValue* key1 = vj_json_object_key_at(obj, 1);
    VjJsonValue const* key2 = vj_json_object_key_at(obj, 2);

    CHECK(key0 != nullptr);
    CHECK(strcmp(vj_json_get_string(key0), "first") == 0);
    CHECK(key1 != nullptr);
    CHECK(strcmp(vj_json_get_string(key1), "second") == 0);
    CHECK(key2 == nullptr);

    vj_json_free(key0);
    vj_json_free(key1);
    vj_json_free(obj);
}

TEST_CASE("test_json_internal_scalar_entry_copy") {
    VjJsonValue* source = vj_json_object();
    vj_json_object_set(source, "first", vj_json_integer(1));
    vj_json_object_set(source, "second", vj_json_string("two"));
    VjJsonValue* nested = vj_json_object_add_object(source, "nested");
    vj_json_object_set(nested, "value", vj_json_bool(true));

    const char* key = nullptr;
    size_t key_length = 0;
    CHECK(vj::stdlib::vj_json_object_key_view_impl(
                    source, 1, &key, &key_length));
    CHECK((key_length == 6 && strncmp(key, "second", key_length) == 0) == true);

    VjJsonValue* target = vj_json_object();
    CHECK(vj::stdlib::vj_json_object_copy_scalar_entry_impl(target, source, 0));
    CHECK(vj::stdlib::vj_json_object_copy_scalar_entry_impl(target, source, 1));
    CHECK(!vj::stdlib::vj_json_object_copy_scalar_entry_impl(target, source, 2));

    char* serialized = vj_json_stringify(target);
    CHECK(strcmp(serialized, "{\"first\":1,\"second\":\"two\"}") == 0);

    free(serialized);
    vj_json_free(target);
    vj_json_free(source);
}

TEST_CASE("test_json_equals") {
    VjJsonResult r1 = vj_json_parse("{\"x\": 1}");
    VjJsonResult r2 = vj_json_parse("{\"x\": 1}");
    VjJsonResult r3 = vj_json_parse("{\"x\": 2}");
    
    CHECK(vj_json_equals(r1.value, r2.value));
    CHECK(!vj_json_equals(r1.value, r3.value));
    
    vj_json_result_free(&r1);
    vj_json_result_free(&r2);
    vj_json_result_free(&r3);
}

TEST_CASE("test_json_length_delimited_entry_visit") {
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
    CHECK(vj::stdlib::vj_json_object_visit_impl(source.value, &context, copy));
    CHECK(context.calls == 3);
    vj_json_result_free(&source);
    char* text = vj_json_stringify(target);
    CHECK(strcmp(text, raw) == 0);
    free(text);
    size_t calls = 0;
    const auto stop = [](void* opaque, const char*, size_t, const VjJsonValue*) -> bool {
        ++*static_cast<size_t*>(opaque);
        return false;
    };
    CHECK((!vj::stdlib::vj_json_object_visit_impl(target, &calls, stop) && calls == 1) == true);
    CHECK(!vj::stdlib::vj_json_object_visit_impl(nullptr, &context, copy));
    CHECK(!vj::stdlib::vj_json_object_visit_impl(target, &context, nullptr));
    VjJsonValue* empty = vj_json_object();
    calls = 0;
    CHECK((vj::stdlib::vj_json_object_visit_impl(empty, &calls, stop) && calls == 0) == true);
    vj_json_free(empty);
    vj_json_free(target);
}

