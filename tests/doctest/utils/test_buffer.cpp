#include "doctest/doctest.h"
#include "vj/buffer.hpp"
#include "vj/buffer_view.hpp"

#include <cstdlib>
#include <cstring>


TEST_CASE("buffer_create") {
    vj::BufferGuard buf(buffer_create());
    REQUIRE(static_cast<bool>(buf));
    vj::BufferView const view(buf.get());
    REQUIRE(view.empty());
    REQUIRE(view.length() == 0);
}

TEST_CASE("buffer_append") {
    Buffer* buf = buffer_create();
    
    buffer_append(buf, "Hello");
    REQUIRE(buffer_length(buf) == 5);
    REQUIRE(strcmp(buffer_cstr(buf), "Hello") == 0);
    
    buffer_append(buf, " World");
    REQUIRE(buffer_length(buf) == 11);
    REQUIRE(strcmp(buffer_cstr(buf), "Hello World") == 0);
    
    buffer_destroy(buf);
}

TEST_CASE("buffer_append_char") {
    Buffer* buf = buffer_create();
    
    buffer_append_char(buf, 'A');
    buffer_append_char(buf, 'B');
    buffer_append_char(buf, 'C');
    
    REQUIRE(buffer_length(buf) == 3);
    REQUIRE(strcmp(buffer_cstr(buf), "ABC") == 0);
    
    buffer_destroy(buf);
}

TEST_CASE("buffer_append_format") {
    Buffer* buf = buffer_create();
    
    buffer_append_format(buf, "Number: %d", 42);
    REQUIRE(strcmp(buffer_cstr(buf), "Number: 42") == 0);
    
    buffer_append_format(buf, ", Float: %.2f", 3.14);
    REQUIRE(strcmp(buffer_cstr(buf), "Number: 42, Float: 3.14") == 0);
    
    buffer_destroy(buf);
}

TEST_CASE("buffer_clear") {
    Buffer* buf = buffer_create();
    
    buffer_append(buf, "Some text");
    REQUIRE(buffer_length(buf) == 9);
    
    buffer_clear(buf);
    REQUIRE(buffer_is_empty(buf));
    REQUIRE(buffer_length(buf) == 0);
    REQUIRE(strcmp(buffer_cstr(buf), "") == 0);
    
    buffer_destroy(buf);
}

TEST_CASE("buffer_large_append") {
    Buffer* buf = buffer_create();
    
    // Append many times to test growth
    for (int i = 0; i < 100; i++) {
        buffer_append(buf, "test");
    }
    
    REQUIRE(buffer_length(buf) == 400);
    
    buffer_destroy(buf);
}

TEST_CASE("buffer_reserve") {
    Buffer* buf = buffer_create();
    
    buffer_reserve(buf, 1000);
    REQUIRE(buf->capacity >= 1000);
    
    // Should not reallocate when appending small amounts
    buffer_append(buf, "test");
    REQUIRE(buffer_length(buf) == 4);
    
    buffer_destroy(buf);
}

TEST_CASE("buffer_to_string") {
    vj::BufferGuard buf(buffer_create());
    
    buffer_append(buf.get(), "Convert");
    char* str = buf.consume_to_string();
    
    // Note: buffer_to_string destroys the buffer
    REQUIRE(str != nullptr);
    REQUIRE(strcmp(str, "Convert") == 0);
    
    free(str);
}

