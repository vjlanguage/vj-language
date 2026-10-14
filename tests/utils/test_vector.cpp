#include "../test.h"
#include "vj/vector.hpp"
#include "vj/vector_view.hpp"

#include <cstring>

static void test_vector_create(void) {
    vj::VectorGuard vec = vj::VectorGuard::create();
    TEST_ASSERT(vec, "vector_create should not return nullptr");
    TEST_ASSERT(vec.view().empty(), "new vector should be empty");
    TEST_ASSERT(vec.view().size() == 0, "new vector size should be 0");
}

static void test_vector_push_pop(void) {
    Vector* vec = vector_create();

    int a = 42;
    int b = 100;
    int c = 200;
    vector_push(vec, &a);
    vector_push(vec, &b);
    vector_push(vec, &c);
    
    TEST_ASSERT(vector_size(vec) == 3, "size should be 3");
    TEST_ASSERT(vector_pop(vec) == &c, "should pop c");
    TEST_ASSERT(vector_pop(vec) == &b, "should pop b");
    TEST_ASSERT(vector_size(vec) == 1, "size should be 1");
    
    vector_destroy(vec);
}

static void test_vector_get_set(void) {
    Vector* vec = vector_create();

    int a = 1;
    int b = 2;
    int c = 3;
    vector_push(vec, &a);
    vector_push(vec, &b);
    vector_push(vec, &c);
    
    TEST_ASSERT(vector_get(vec, 0) == &a, "get(0) should return a");
    TEST_ASSERT(vector_get(vec, 1) == &b, "get(1) should return b");
    TEST_ASSERT(vector_get(vec, 2) == &c, "get(2) should return c");
    
    int d = 999;
    vector_set(vec, 1, &d);
    TEST_ASSERT(vector_get(vec, 1) == &d, "get(1) should return d after set");
    
    vector_destroy(vec);
}

static void test_vector_first_last(void) {
    Vector* vec = vector_create();

    int a = 10;
    int b = 20;
    int c = 30;
    vector_push(vec, &a);
    vector_push(vec, &b);
    vector_push(vec, &c);
    
    TEST_ASSERT(vector_first(vec) == &a, "first should be a");
    TEST_ASSERT(vector_last(vec) == &c, "last should be c");
    
    vector_destroy(vec);
}

static void test_vector_clear(void) {
    Vector* vec = vector_create();

    int a = 1;
    int b = 2;
    vector_push(vec, &a);
    vector_push(vec, &b);
    
    TEST_ASSERT(vector_size(vec) == 2, "size should be 2");
    
    vector_clear(vec);
    TEST_ASSERT(vector_is_empty(vec), "should be empty after clear");
    TEST_ASSERT(vector_size(vec) == 0, "size should be 0 after clear");
    
    vector_destroy(vec);
}

static void test_vector_reserve(void) {
    Vector* vec = vector_create();
    
    vector_reserve(vec, 100);
    TEST_ASSERT(vec->capacity >= 100, "capacity should be at least 100");
    
    // Should not crash or leak when pushing after reserve
    for (int i = 0; i < 50; i++) {
        static int dummy = 0;
        vector_push(vec, &dummy);
    }
    
    TEST_ASSERT(vector_size(vec) == 50, "size should be 50");
    
    vector_destroy(vec);
}

int main(void) {
    TEST_BEGIN();
    
    TEST_RUN(test_vector_create);
    TEST_RUN(test_vector_push_pop);
    TEST_RUN(test_vector_get_set);
    TEST_RUN(test_vector_first_last);
    TEST_RUN(test_vector_clear);
    TEST_RUN(test_vector_reserve);
    
    TEST_END();
}
