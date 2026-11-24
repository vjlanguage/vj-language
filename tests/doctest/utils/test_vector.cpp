#include "doctest/doctest.h"
#include "vj/vector.hpp"
#include "vj/vector_view.hpp"

#include <cstring>

TEST_CASE("vector_create") {
    vj::VectorGuard vec = vj::VectorGuard::create();
    REQUIRE(vec);
    REQUIRE(vec.view().empty());
    REQUIRE(vec.view().size() == 0);
}

TEST_CASE("vector_push_pop") {
    Vector* vec = vector_create();

    int a = 42;
    int b = 100;
    int c = 200;
    vector_push(vec, &a);
    vector_push(vec, &b);
    vector_push(vec, &c);
    
    REQUIRE(vector_size(vec) == 3);
    REQUIRE(vector_pop(vec) == &c);
    REQUIRE(vector_pop(vec) == &b);
    REQUIRE(vector_size(vec) == 1);
    
    vector_destroy(vec);
}

TEST_CASE("vector_get_set") {
    Vector* vec = vector_create();

    int a = 1;
    int b = 2;
    int c = 3;
    vector_push(vec, &a);
    vector_push(vec, &b);
    vector_push(vec, &c);
    
    REQUIRE(vector_get(vec, 0) == &a);
    REQUIRE(vector_get(vec, 1) == &b);
    REQUIRE(vector_get(vec, 2) == &c);
    
    int d = 999;
    vector_set(vec, 1, &d);
    REQUIRE(vector_get(vec, 1) == &d);
    
    vector_destroy(vec);
}

TEST_CASE("vector_first_last") {
    Vector* vec = vector_create();

    int a = 10;
    int b = 20;
    int c = 30;
    vector_push(vec, &a);
    vector_push(vec, &b);
    vector_push(vec, &c);
    
    REQUIRE(vector_first(vec) == &a);
    REQUIRE(vector_last(vec) == &c);
    
    vector_destroy(vec);
}

TEST_CASE("vector_clear") {
    Vector* vec = vector_create();

    int a = 1;
    int b = 2;
    vector_push(vec, &a);
    vector_push(vec, &b);
    
    REQUIRE(vector_size(vec) == 2);
    
    vector_clear(vec);
    REQUIRE(vector_is_empty(vec));
    REQUIRE(vector_size(vec) == 0);
    
    vector_destroy(vec);
}

TEST_CASE("vector_reserve") {
    Vector* vec = vector_create();
    
    vector_reserve(vec, 100);
    REQUIRE(vec->capacity >= 100);
    
    // Should not crash or leak when pushing after reserve
    for (int i = 0; i < 50; i++) {
        static int dummy = 0;
        vector_push(vec, &dummy);
    }
    
    REQUIRE(vector_size(vec) == 50);
    
    vector_destroy(vec);
}

