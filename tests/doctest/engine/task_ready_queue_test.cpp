#include "doctest/doctest.h"

#include "vj/task_ready_queue.hpp"

#include <cstdlib>
#include <deque>
#include <limits>
#include <new>

namespace {
bool forbid_allocation = false;
bool forbidden_allocation_attempted = false;
bool fail_allocation = false;
}

void* operator new(std::size_t size) {
    if (forbid_allocation) forbidden_allocation_attempted = true;
    if (fail_allocation) throw std::bad_alloc();
    if (auto* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

TEST_CASE("task ready queue preserves FIFO order across reserved growth") {
    using vj::engine::cpp::TaskReadyQueue;
    TaskReadyQueue queue;
    CHECK(queue.empty());
    CHECK(queue.size() == 0);
    forbid_allocation = true;
    queue.reserve_additional(0);
    forbid_allocation = false;
    CHECK_FALSE(forbidden_allocation_attempted);
    queue.reserve_additional(8);
    forbid_allocation = true;
    for (std::uint32_t i = 0; i < 8; ++i) queue.push_reserved(i);
    for (std::uint32_t i = 0; i < 5; ++i) {
        CHECK(queue.front() == i);
        queue.pop_front();
    }
    for (std::uint32_t i = 8; i < 13; ++i) queue.push_reserved(i);
    forbid_allocation = false;
    CHECK_FALSE(forbidden_allocation_attempted);

    // Failure while growing a wrapped queue preserves its order and count.
    fail_allocation = true;
    bool failed = false;
    try { queue.reserve_additional(1); }
    catch (const std::bad_alloc&) { failed = true; }
    fail_allocation = false;
    CHECK(failed);
    CHECK(queue.size() == 8);
    CHECK(queue.front() == 5);
    queue.reserve_additional(9); // Abandoning capacity reservation changes no entries.
    CHECK(queue.size() == 8);
    CHECK(queue.front() == 5);
    forbid_allocation = true;
    for (std::uint32_t i = 13; i < 22; ++i) queue.push_reserved(i);
    for (std::uint32_t i = 5; i < 22; ++i) {
        CHECK(queue.front() == i);
        queue.pop_front();
    }
    queue.clear();
    forbid_allocation = false;
    CHECK_FALSE(forbidden_allocation_attempted);
    CHECK(queue.empty());

    failed = false;
    try { queue.reserve_additional(std::numeric_limits<std::size_t>::max()); }
    catch (const std::length_error&) { failed = true; }
    CHECK(failed);
    CHECK(queue.empty());

    // Compare mixed wrap/growth cycles against the standard FIFO reference.
    std::deque<std::uint32_t> expected;
    for (std::uint32_t i = 0; i < 100000; ++i) {
        queue.push_back(i);
        expected.push_back(i);
        if (i % 3 != 0) {
            CHECK(queue.front() == expected.front());
            queue.pop_front();
            expected.pop_front();
        }
        CHECK(queue.size() == expected.size());
    }
    while (!expected.empty()) {
        CHECK(queue.front() == expected.front());
        queue.pop_front();
        expected.pop_front();
    }
    queue.push_back(42);
    queue.clear();
    queue.push_back(77);
    CHECK(queue.front() == 77);
    CHECK(queue.size() == 1);
}
