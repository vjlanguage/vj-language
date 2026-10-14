#include "vj/sqlite_cleanup_queue.hpp"
#include <atomic>
#include <barrier>
#include <cassert>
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
        assert(changed.wait_for(lock, 5s, [&] { return calls >= count; }));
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
        assert(changed.wait_for(lock, 5s, [&] { return count >= expected; }));
    }
};

static void capacity_and_shutdown() {
    Queue queue;
    std::array<std::shared_ptr<Record>, 64> records;
    std::array<Queue::Reservation, 64> tokens;
    for (std::size_t i = 0; i < records.size(); ++i) {
        records[i] = std::make_shared<Record>(); tokens[i] = queue.reserve(records[i]);
        assert(tokens[i]);
    }
    assert(queue.reserved() == 64);
    auto overflow = std::make_shared<Record>(); assert(!queue.reserve(overflow));
    assert(!queue.reserve(records[0]));
    auto old = tokens[0]; assert(tokens[0].cancel_unopened());
    tokens[0] = queue.reserve(overflow); assert(tokens[0]);
    assert(!old.request() && !old.cancel_unopened());
    const auto host = std::this_thread::get_id();
    allocations = 0; tracking = true;
    queue.stop();
    tracking = false; assert(allocations == 0);
    assert(queue.reserved() == 0);
    for (std::size_t i = 1; i < records.size(); ++i) {
        assert(records[i]->closing && records[i]->execution != host && records[i]->calls == 1);
        assert(!tokens[i].request());
    }
    assert(overflow->calls == 1 && overflow->execution != host);
    assert(!queue.reserve(std::make_shared<Record>()));
    queue.stop();
}

static void coalescing_and_retention() {
    Notifications notifications;
    Queue queue(Notifications::notify, &notifications);
    auto record = std::make_shared<Record>(); record->blocked = true;
    auto token = queue.reserve(record); assert(token && token.request());
    record->wait_calls(1);
    assert(!token.cancel_unopened());
    allocations = 0; tracking = true;
    for (int i = 0; i < 1000; ++i) assert(token.request());
    tracking = false; assert(allocations == 0);
    record->unblock(); notifications.wait(2);
    assert(record->calls == 2 && queue.reserved() == 1);
    // No phase is pending, but native ownership remains reserved.
    assert(!token.cancel_unopened());
    record->request_shutdown(); assert(token.request()); notifications.wait(3);
    assert(queue.reserved() == 0 && !token.request());
    queue.stop();
}

static void mailbox_outlives_worker() {
    Queue::Reservation token;
    std::weak_ptr<Record> weak;
    {
        Queue queue;
        auto record = std::make_shared<Record>(); weak = record;
        token = queue.reserve(record); assert(token);
        record.reset(); assert(!weak.expired());
        // Shutdown retires abandoned state while a token retains only mailbox.
        queue.stop(); assert(weak.expired());
    }
    assert(!token.request() && !token.cancel_unopened());
}

static void shutdown_waits_for_lease_acknowledgment() {
    Notifications notifications;
    Queue queue(Notifications::notify, &notifications);
    auto record = std::make_shared<Record>(); record->leased = true;
    auto token = queue.reserve(record); assert(token);
    std::atomic<bool> stopped{false};
    std::thread stopper([&] { queue.stop(); stopped = true; });
    notifications.wait(1);
    assert(record->closing && !stopped && queue.reserved() == 1);
    // The execution owner can continue while native finalization waits.
    assert(!queue.reserve(std::make_shared<Record>()));
    record->leased = false; assert(token.request());
    notifications.wait(2); stopper.join();
    assert(stopped && queue.reserved() == 0 && !token.request());
}

static void admission_shutdown_races() {
    for (int round = 0; round < 100; ++round) {
        Queue queue;
        auto record = std::make_shared<Record>();
        auto token = queue.reserve(record); assert(token);
        std::barrier<> gate(4);
        bool requested = false, cancelled = false;
        std::thread requesting([&] { gate.arrive_and_wait(); requested = token.request(); });
        std::thread cancelling([&] { gate.arrive_and_wait(); cancelled = token.cancel_unopened(); });
        std::thread stopping([&] { gate.arrive_and_wait(); queue.stop(); });
        gate.arrive_and_wait();
        requesting.join(); cancelling.join(); stopping.join();
        assert(!(requested && cancelled));
        if (cancelled) assert(record->calls == 0);
        assert(queue.reserved() == 0 && !token.request());
    }
}

static void abandoned_error_outcomes() {
    Queue queue;
    auto first = std::make_shared<Record>(); first->error = 42;
    auto second = std::make_shared<Record>(); second->error = 7;
    std::weak_ptr<Record> first_state=first,second_state=second;
    auto a=queue.reserve(first),b=queue.reserve(second);assert(a && b);
    first.reset();second.reset();queue.stop();
    assert(first_state.expired() && second_state.expired());
    const auto outcome=queue.outcome();
    assert(outcome.first_error==42 && outcome.failed_records==2);
}

int main() {
    capacity_and_shutdown(); coalescing_and_retention(); mailbox_outlives_worker();
    shutdown_waits_for_lease_acknowledgment(); admission_shutdown_races(); abandoned_error_outcomes();
}
