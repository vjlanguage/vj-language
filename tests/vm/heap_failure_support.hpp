#pragma once

// One-shot, owner-thread injection. Unmatched allocations use the real heap.
struct TestHeapFailure {
    unsigned kind;
    size_t count;
    size_t size;
    unsigned hits = 0;
};
static thread_local TestHeapFailure* active_test_heap_failure = nullptr;

bool vj_test_heap_should_fail(unsigned kind, size_t count, size_t size) {
    auto* failure = active_test_heap_failure;
    if (!failure || failure->hits || failure->kind != kind ||
        failure->count != count || failure->size != size) return false;
    ++failure->hits;
    return true;
}

class TestHeapFailureScope {
    TestHeapFailure* previous_;
public:
    explicit TestHeapFailureScope(TestHeapFailure& failure)
        : previous_(active_test_heap_failure) { active_test_heap_failure = &failure; }
    ~TestHeapFailureScope() { active_test_heap_failure = previous_; }
    TestHeapFailureScope(const TestHeapFailureScope&) = delete;
    TestHeapFailureScope& operator=(const TestHeapFailureScope&) = delete;
};
