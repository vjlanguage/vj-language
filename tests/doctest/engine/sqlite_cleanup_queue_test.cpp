#include "vj/sqlite_cleanup_queue.hpp"
#include <atomic>
#include <barrier>
#include "doctest/doctest.h"
#include <chrono>
#include <cstdlib>
#include <new>

static std::atomic<bool> tracking{false};
static std::atomic<std::size_t> allocations{0};
void* operator new(std::size_t size) {
    if (tracking.load()) ++allocations;
    if (auto* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

using Queue = vj::engine::cpp::SqliteCleanupQueue;
using namespace std::chrono_literals;
struct Record final : Queue::Record {
    std::mutex mutex;
    std::condition_variable changed;
    std::atomic<bool> closing{false};
    std::atomic<bool> leased{false};
    int calls = 0;
    int error = 0;
    int unobserved_cleanup_error() noexcept override { return error; }
    bool blocked = false;
    std::thread::id execution;
    void request_shutdown() noexcept override { closing = true; }
    Queue::Result perform_cleanup() noexcept override {
        std::unique_lock lock(mutex);
        execution = std::this_thread::get_id(); ++calls; changed.notify_all();
        changed.wait(lock, [&] { return !blocked; });
        return closing.load() && !leased.load() ? Queue::Result::Retired : Queue::Result::Retained;
    }
    void wait_calls(int count) {
        std::unique_lock lock(mutex);
        REQUIRE(changed.wait_for(lock, 5s, [&] { return calls >= count; }));
    }
    void unblock() {
        std::lock_guard lock(mutex); blocked = false; changed.notify_all();
    }
};
struct Notifications {
    std::mutex mutex;
    std::condition_variable changed;
    int count = 0;
    static void notify(void* p) noexcept {
        auto& state = *static_cast<Notifications*>(p);
        std::lock_guard lock(state.mutex); ++state.count; state.changed.notify_all();
    }
    void wait(int expected) {
        std::unique_lock lock(mutex);
        REQUIRE(changed.wait_for(lock, 5s, [&] { return count >= expected; }));
    }
};

TEST_CASE("SQLite cleanup queue capacity and shutdown") {
    Queue queue;
    std::array<std::shared_ptr<Record>, 64> records;
    std::array<Queue::Reservation, 64> tokens;
    for (std::size_t i = 0; i < records.size(); ++i) {
        records[i] = std::make_shared<Record>(); tokens[i] = queue.reserve(records[i]);
        REQUIRE(tokens[i]);
    }
    REQUIRE(queue.reserved() == 64);
    auto overflow = std::make_shared<Record>(); REQUIRE(!queue.reserve(overflow));
    REQUIRE(!queue.reserve(records[0]));
    auto old = tokens[0]; REQUIRE(tokens[0].cancel_unopened());
    tokens[0] = queue.reserve(overflow); REQUIRE(tokens[0]);
    REQUIRE((!old.request() && !old.cancel_unopened()));
    const auto host = std::this_thread::get_id();
    allocations = 0; tracking = true;
    queue.stop();
    tracking = false; REQUIRE(allocations == 0);
    REQUIRE(queue.reserved() == 0);
    for (std::size_t i = 1; i < records.size(); ++i) {
        REQUIRE((records[i]->closing && records[i]->execution != host && records[i]->calls == 1));
        REQUIRE(!tokens[i].request());
    }
    REQUIRE((overflow->calls == 1 && overflow->execution != host));
    REQUIRE(!queue.reserve(std::make_shared<Record>()));
    queue.stop();
}

TEST_CASE("SQLite cleanup queue coalescing and retention") {
    Notifications notifications;
    Queue queue(Notifications::notify, &notifications);
    auto record = std::make_shared<Record>(); record->blocked = true;
    auto token = queue.reserve(record); REQUIRE((token && token.request()));
    record->wait_calls(1);
    REQUIRE(!token.cancel_unopened());
    allocations = 0; tracking = true;
    for (int i = 0; i < 1000; ++i) REQUIRE(token.request());
    tracking = false; REQUIRE(allocations == 0);
    record->unblock(); notifications.wait(2);
    REQUIRE((record->calls == 2 && queue.reserved() == 1));
    // No phase is pending, but native ownership remains reserved.
    REQUIRE(!token.cancel_unopened());
    record->request_shutdown(); REQUIRE(token.request()); notifications.wait(3);
    REQUIRE((queue.reserved() == 0 && !token.request()));
    queue.stop();
}

TEST_CASE("SQLite cleanup mailbox outlives worker") {
    Queue::Reservation token;
    std::weak_ptr<Record> weak;
    {
        Queue queue;
        auto record = std::make_shared<Record>(); weak = record;
        token = queue.reserve(record); REQUIRE(token);
        record.reset(); REQUIRE(!weak.expired());
        // Shutdown retires abandoned state while a token retains only mailbox.
        queue.stop(); REQUIRE(weak.expired());
    }
    REQUIRE((!token.request() && !token.cancel_unopened()));
}

TEST_CASE("SQLite cleanup shutdown waits for lease acknowledgment") {
    Notifications notifications;
    Queue queue(Notifications::notify, &notifications);
    auto record = std::make_shared<Record>(); record->leased = true;
    auto token = queue.reserve(record); REQUIRE(token);
    std::atomic<bool> stopped{false};
    std::thread stopper([&] { queue.stop(); stopped = true; });
    notifications.wait(1);
    REQUIRE((record->closing && !stopped && queue.reserved() == 1));
    // The execution owner can continue while native finalization waits.
    REQUIRE(!queue.reserve(std::make_shared<Record>()));
    record->leased = false; REQUIRE(token.request());
    notifications.wait(2); stopper.join();
    REQUIRE((stopped && queue.reserved() == 0 && !token.request()));
}

TEST_CASE("SQLite cleanup admission and shutdown races") {
    for (int round = 0; round < 100; ++round) {
        Queue queue;
        auto record = std::make_shared<Record>();
        auto token = queue.reserve(record); REQUIRE(token);
        std::barrier<> gate(4);
        bool requested = false, cancelled = false;
        std::thread requesting([&] { gate.arrive_and_wait(); requested = token.request(); });
        std::thread cancelling([&] { gate.arrive_and_wait(); cancelled = token.cancel_unopened(); });
        std::thread stopping([&] { gate.arrive_and_wait(); queue.stop(); });
        gate.arrive_and_wait();
        requesting.join(); cancelling.join(); stopping.join();
        REQUIRE((!(requested && cancelled)));
        if (cancelled) REQUIRE(record->calls == 0);
        REQUIRE((queue.reserved() == 0 && !token.request()));
    }
}

TEST_CASE("SQLite cleanup abandoned error outcomes") {
    Queue queue;
    auto first = std::make_shared<Record>(); first->error = 42;
    auto second = std::make_shared<Record>(); second->error = 7;
    std::weak_ptr<Record> first_state=first,second_state=second;
    auto a=queue.reserve(first),b=queue.reserve(second);REQUIRE((a && b));
    first.reset();second.reset();queue.stop();
    REQUIRE((first_state.expired() && second_state.expired()));
    const auto outcome=queue.outcome();
    REQUIRE((outcome.first_error==42 && outcome.failed_records==2));
}


