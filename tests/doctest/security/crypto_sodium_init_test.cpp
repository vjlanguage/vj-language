#include "doctest/doctest.h"

#include <array>
#include <atomic>
#include <barrier>
#include <chrono>
#include <thread>
#include <vector>

namespace {
std::atomic<unsigned> initialization_calls{0};
std::atomic<bool> release_initialization{false};
std::atomic<int> initialization_result{0};
}

extern "C" int vj_sodium_init_from_second_translation_unit(void);

#include <sodium.h>
#include "vj/crypto_sodium_init.hpp"

extern "C" int test_sodium_init(void);

extern "C" int test_sodium_init(void) {
    initialization_calls.fetch_add(1, std::memory_order_relaxed);
    while (!release_initialization.load(std::memory_order_acquire)) {
        std::this_thread::yield();
    }
    return initialization_result.load(std::memory_order_relaxed);
}

TEST_CASE("libsodium initialization is serialized on concurrent first use") {
    constexpr std::size_t worker_count = 8;
    std::barrier start(static_cast<std::ptrdiff_t>(worker_count + 1));
    std::array<int, worker_count> statuses{};
    std::vector<std::thread> workers;
    workers.reserve(worker_count);

    for (std::size_t index = 0; index < worker_count; ++index) {
        workers.emplace_back([&, index] {
            start.arrive_and_wait();
            statuses[index] = index < worker_count / 2
                                  ? vj::crypto::detail::sodium_init_once_using<&test_sodium_init>()
                                  : vj_sodium_init_from_second_translation_unit();
        });
    }

    start.arrive_and_wait();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (initialization_calls.load(std::memory_order_relaxed) < worker_count &&
           std::chrono::steady_clock::now() < deadline) {
        std::this_thread::yield();
    }
    release_initialization.store(true, std::memory_order_release);

    for (auto& worker : workers) {
        worker.join();
    }

    CHECK(initialization_calls.load(std::memory_order_relaxed) == 1);
    for (const int status : statuses) {
        CHECK(status == 0);
    }
}

TEST_CASE("libsodium initialization retries after failure") {
    release_initialization.store(true, std::memory_order_release);
    initialization_result.store(-1, std::memory_order_relaxed);

    CHECK(vj::crypto::detail::sodium_init_once_using<&test_sodium_init>() == -1);
    CHECK(initialization_calls.load(std::memory_order_relaxed) == 1);

    initialization_result.store(0, std::memory_order_relaxed);
    CHECK(vj::crypto::detail::sodium_init_once_using<&test_sodium_init>() == 0);
    CHECK(vj::crypto::detail::sodium_init_once_using<&test_sodium_init>() == 0);
    CHECK(initialization_calls.load(std::memory_order_relaxed) == 2);
}
