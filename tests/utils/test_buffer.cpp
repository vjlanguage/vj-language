#include "../test.h"
#include "vj/buffer.hpp"
#include "vj/buffer_view.hpp"

#include <cstdlib>
#include <cstring>


static void test_buffer_create(void) {
    vj::BufferGuard buf(buffer_create());
    TEST_ASSERT(static_cast<bool>(buf), "buffer_create should not return nullptr");
    vj::BufferView const view(buf.get());
    TEST_ASSERT(view.empty(), "new buffer should be empty");
    TEST_ASSERT(view.length() == 0, "new buffer length should be 0");
}

static void test_buffer_append(void) {
    Buffer* buf = buffer_create();
    
    buffer_append(buf, "Hello");
    TEST_ASSERT(buffer_length(buf) == 5, "length should be 5");
    TEST_ASSERT(strcmp(buffer_cstr(buf), "Hello") == 0, "should contain 'Hello'");
    
    buffer_append(buf, " World");
    TEST_ASSERT(buffer_length(buf) == 11, "length should be 11");
    TEST_ASSERT(strcmp(buffer_cstr(buf), "Hello World") == 0, "should contain 'Hello World'");
    
    buffer_destroy(buf);
}

static void test_buffer_append_char(void) {
    Buffer* buf = buffer_create();
    
    buffer_append_char(buf, 'A');
    buffer_append_char(buf, 'B');
    buffer_append_char(buf, 'C');
    
    TEST_ASSERT(buffer_length(buf) == 3, "length should be 3");
    TEST_ASSERT(strcmp(buffer_cstr(buf), "ABC") == 0, "should contain 'ABC'");
    
    buffer_destroy(buf);
}

static void test_buffer_append_format(void) {
    Buffer* buf = buffer_create();
    
    buffer_append_format(buf, "Number: %d", 42);
    TEST_ASSERT(strcmp(buffer_cstr(buf), "Number: 42") == 0, "should format correctly");
    
    buffer_append_format(buf, ", Float: %.2f", 3.14);
    TEST_ASSERT(strcmp(buffer_cstr(buf), "Number: 42, Float: 3.14") == 0, "should append format");
    
    buffer_destroy(buf);
}

static void test_buffer_clear(void) {
    Buffer* buf = buffer_create();
    
    buffer_append(buf, "Some text");
    TEST_ASSERT(buffer_length(buf) == 9, "length should be 9");
    
    buffer_clear(buf);
    TEST_ASSERT(buffer_is_empty(buf), "should be empty after clear");
    TEST_ASSERT(buffer_length(buf) == 0, "length should be 0");
    TEST_ASSERT(strcmp(buffer_cstr(buf), "") == 0, "should be empty string");
    
    buffer_destroy(buf);
}

static void test_buffer_large_append(void) {
    Buffer* buf = buffer_create();
    
    // Append many times to test growth
    for (int i = 0; i < 100; i++) {
        buffer_append(buf, "test");
    }
    
    TEST_ASSERT(buffer_length(buf) == 400, "length should be 400");
    
    buffer_destroy(buf);
}

static void test_buffer_reserve(void) {
    Buffer* buf = buffer_create();
    
    buffer_reserve(buf, 1000);
    TEST_ASSERT(buf->capacity >= 1000, "capacity should be at least 1000");
    
    // Should not reallocate when appending small amounts
    buffer_append(buf, "test");
    TEST_ASSERT(buffer_length(buf) == 4, "length should be 4");
    
    buffer_destroy(buf);
}

static void test_buffer_to_string(void) {
    vj::BufferGuard buf(buffer_create());
    
    buffer_append(buf.get(), "Convert");
    char* str = buf.consume_to_string();
    
    // Note: buffer_to_string destroys the buffer
    TEST_ASSERT(str != nullptr, "should return string");
    TEST_ASSERT(strcmp(str, "Convert") == 0, "string should be 'Convert'");
    
    free(str);
}

static void run_buffer_mutation_tests(void) {
    TEST_RUN(test_buffer_create);
    TEST_RUN(test_buffer_append);
    TEST_RUN(test_buffer_append_char);
    TEST_RUN(test_buffer_append_format);
}

static void run_buffer_lifecycle_tests(void) {
    TEST_RUN(test_buffer_clear);
    TEST_RUN(test_buffer_large_append);
    TEST_RUN(test_buffer_reserve);
    TEST_RUN(test_buffer_to_string);
}

int main(void) {
    TEST_BEGIN();

    run_buffer_mutation_tests();
    run_buffer_lifecycle_tests();
    
    TEST_END();
}
