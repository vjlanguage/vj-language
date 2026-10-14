#include "vj/native_completion_inbox.hpp"

#include <atomic>
#include <barrier>
#include <cassert>
#include <cstdlib>
#include <latch>
#include <new>
#include <set>

namespace {
std::atomic<bool> fail_allocations{false};
}
void* operator new(std::size_t size) {
    if (fail_allocations.load(std::memory_order_relaxed)) throw std::bad_alloc();
    if (void* result = std::malloc(size ? size : 1)) return result;
    throw std::bad_alloc();
}
void operator delete(void* value) noexcept { std::free(value); }
void operator delete(void* value, std::size_t) noexcept { std::free(value); }
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete[](void* value) noexcept { ::operator delete(value); }
void operator delete[](void* value, std::size_t) noexcept { ::operator delete(value); }

using namespace vj::engine::cpp;
struct Payload {
    std::uint64_t id;
    std::string text;
    std::vector<std::uint8_t> bytes;
};
using Inbox = NativeCompletionInbox<Payload>;
using namespace std::chrono_literals;

void test_capacity_identity_and_order() {
    Inbox inbox(2), foreign(1);
    std::string error;
    auto first = inbox.reserve(error), second = inbox.reserve(error);
    assert(first && second && !inbox.reserve(error));
    assert(!foreign.cancel(first->handle, error) && !error.empty());
    assert(!first->ticket.acknowledge_cancel());
    assert(second->ticket.post(Payload{2, "second", {2}}));
    assert(first->ticket.post(Payload{1, std::string("a\0b", 3), {1, 0, 3}}));
    assert(!first->ticket.fail(1));
    assert(!inbox.reserve(error)); // Queued payloads still own their capacity.
    auto delivery = inbox.pop(error);
    assert(delivery && delivery->handle == second->handle && delivery->payload->id == 2);
    const auto stale = second->handle;
    auto replacement = inbox.reserve(error);
    assert(replacement && !(replacement->handle == stale));
    assert(!inbox.cancel(stale, error));
    assert(!second->ticket.post(Payload{99, {}, {}}));
    delivery = inbox.pop(error);
    assert(delivery && delivery->handle == first->handle && delivery->payload->text.size() == 3);
    assert(delivery->payload->text[1] == '\0' && delivery->payload->bytes.size() == 3);
    assert(replacement->ticket.fail(-27));
    delivery = inbox.pop(error);
    assert(delivery && delivery->outcome == Inbox::Outcome::Failed && delivery->failure == -27 && !delivery->payload);
    assert(!inbox.pop(error) && error.empty());
    assert(inbox.statistics(error)->quiescent());
    assert(!inbox.wait_for(1ms, error));
}

void test_cancel_and_close_acknowledgement() {
    Inbox inbox(3);
    std::string error;
    auto pending = inbox.reserve(error), queued = inbox.reserve(error), abandoned = inbox.reserve(error);
    assert(pending && queued && abandoned);
    std::latch running(1), finish(1);
    std::thread worker([ticket = std::move(pending->ticket), &running, &finish]() mutable {
        running.count_down(); finish.wait();
        assert(ticket.cancellation_requested() == true);
        assert(ticket.post(Payload{1, "discarded", {}}));
    });
    running.wait();
    assert(queued->ticket.post(Payload{2, "queued before close", {}}));
    assert(inbox.close(error));
    assert(!inbox.reserve(error));
    auto stats = inbox.statistics(error);
    assert(stats->closed && stats->producers == 2 && stats->queued == 1 && !stats->quiescent());
    auto delivery = inbox.pop(error);
    assert(delivery && delivery->outcome == Inbox::Outcome::Cancelled && !delivery->payload);
    assert(!inbox.wait_for(1ms, error));
    assert(!inbox.statistics(error)->quiescent()); // Timeout is not physical acknowledgement.
    assert(abandoned->ticket.acknowledge_cancel());
    finish.count_down(); worker.join();
    assert(inbox.statistics(error)->producers == 0 && inbox.statistics(error)->queued == 2);
    assert(!inbox.statistics(error)->quiescent());
    while ((delivery = inbox.pop(error))) assert(delivery->outcome == Inbox::Outcome::Cancelled && !delivery->payload);
    assert(inbox.statistics(error)->quiescent());
    assert(inbox.close(error));

    Inbox selective(2);
    auto a = selective.reserve(error), b = selective.reserve(error);
    assert(a && b && selective.cancel(a->handle, error));
    assert(a->ticket.acknowledge_cancel());
    assert(b->ticket.post(Payload{3, "ready", {}}));
    assert(selective.cancel(b->handle, error));
    assert(selective.pop(error)->outcome == Inbox::Outcome::Cancelled);
    assert(selective.pop(error)->outcome == Inbox::Outcome::Cancelled);
    assert(!selective.cancel(b->handle, error));
}

void test_ticket_abandonment_and_late_publication() {
    std::string error;
    Inbox inbox(2);
    auto a = inbox.reserve(error), b = inbox.reserve(error);
    assert(a && b);
    const auto abandoned = a->handle;
    a->ticket = std::move(b->ticket); // Reports abandonment for the overwritten producer.
    auto delivery = inbox.pop(error);
    assert(delivery && delivery->handle == abandoned && delivery->outcome == Inbox::Outcome::Abandoned);
    std::thread worker([ticket = std::move(a->ticket)] {}); worker.join();
    delivery = inbox.pop(error);
    assert(delivery && delivery->handle == b->handle && delivery->outcome == Inbox::Outcome::Abandoned);
    assert(inbox.statistics(error)->quiescent());

    auto doomed = std::make_unique<Inbox>(1);
    auto late = doomed->reserve(error); assert(late);
    doomed.reset();
    std::thread late_worker([ticket = std::move(late->ticket)]() mutable {
        assert(!ticket.cancellation_requested());
        assert(!ticket.post(Payload{4, "after disposal", {}}));
        assert(!ticket.fail(-1));
    }); late_worker.join();
}

void test_concurrent_publication_and_owner_affinity() {
    constexpr std::uint32_t count = 32;
    Inbox inbox(count);
    std::string error;
    std::vector<Inbox::Reservation> reservations;
    std::vector<std::thread> workers;
    reservations.reserve(count); workers.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        auto reserved = inbox.reserve(error); assert(reserved);
        reservations.push_back(std::move(*reserved));
    }
    std::barrier start(static_cast<std::ptrdiff_t>(count + 1));
    for (std::uint32_t i = 0; i < count; ++i) {
        workers.emplace_back([ticket = std::move(reservations[i].ticket), i, &start]() mutable {
            Payload payload{i, "native-owned data", {0, 1, 2}};
            start.arrive_and_wait(); assert(ticket.post(std::move(payload)));
        });
    }
    start.arrive_and_wait();
    std::set<std::uint64_t> delivered;
    while (delivered.size() < count) {
        assert(inbox.wait_for(5s, error));
        while (auto delivery = inbox.pop(error)) {
            assert(delivery->outcome == Inbox::Outcome::Success && delivery->payload);
            assert(delivered.insert(delivery->payload->id).second);
            assert(delivery->handle == reservations[delivery->payload->id].handle);
        }
    }
    for (auto& worker : workers) worker.join();
    assert(inbox.statistics(error)->quiescent());
    std::thread foreign([&] {
        std::string diagnostic;
        assert(!inbox.reserve(diagnostic) && !diagnostic.empty());
        assert(!inbox.pop(diagnostic) && !diagnostic.empty());
        assert(!inbox.close(diagnostic) && !diagnostic.empty());
        assert(!inbox.cancel(reservations[0].handle, diagnostic) && !diagnostic.empty());
        assert(!inbox.statistics(diagnostic) && !diagnostic.empty());
        assert(!inbox.wait_for(1ms, diagnostic) && !diagnostic.empty());
    }); foreign.join();
    assert(!inbox.statistics(error)->closed);
}

void test_publication_without_allocation() {
    Inbox inbox(4);
    std::string error;
    auto success = inbox.reserve(error), failure = inbox.reserve(error), cancel = inbox.reserve(error), abandoned = inbox.reserve(error);
    assert(success && failure && cancel && abandoned);
    Payload payload{5, std::string(100, 'x'), std::vector<std::uint8_t>(100, 9)};
    assert(inbox.cancel(cancel->handle, error));
    fail_allocations.store(true);
    assert(success->ticket.post(std::move(payload)));
    assert(failure->ticket.fail(-12));
    assert(cancel->ticket.acknowledge_cancel());
    abandoned.reset();
    assert(inbox.statistics(error)->producers == 0);
    for (unsigned i = 0; i < 4; ++i) assert(inbox.pop(error));
    fail_allocations.store(false);
    assert(inbox.statistics(error)->quiescent());

    auto worker_reservation = inbox.reserve(error); assert(worker_reservation);
    std::latch ready(1), release(1), published(1);
    Payload native{6, std::string(100, 'n'), std::vector<std::uint8_t>(100, 2)};
    std::thread worker([ticket = std::move(worker_reservation->ticket), data = std::move(native),
                        &ready, &release, &published]() mutable {
        ready.count_down(); release.wait();
        assert(ticket.post(std::move(data))); published.count_down();
    });
    ready.wait(); fail_allocations.store(true); release.count_down(); published.wait();
    auto delivery = inbox.pop(error);
    assert(delivery && delivery->payload->id == 6 && inbox.statistics(error)->quiescent());
    fail_allocations.store(false); worker.join();
}

void test_contended_cancellation_and_close() {
    for (unsigned round = 0; round < 64; ++round) {
        Inbox inbox(1);
        std::string error;
        auto reservation = inbox.reserve(error); assert(reservation);
        std::barrier start(2);
        std::thread worker([ticket = std::move(reservation->ticket), &start]() mutable {
            Payload data{7, "racing completion", {}};
            start.arrive_and_wait(); assert(ticket.post(std::move(data)));
        });
        start.arrive_and_wait();
        if (round % 2) assert(inbox.cancel(reservation->handle, error));
        else assert(inbox.close(error));
        worker.join();
        auto delivery = inbox.pop(error);
        assert(delivery && delivery->outcome == Inbox::Outcome::Cancelled && !delivery->payload);
        assert(inbox.statistics(error)->quiescent());
    }
}

struct PublicationGate {
    std::latch moving{1}, disposing{1}, release{1};
};
struct BlockingPayload {
    std::shared_ptr<PublicationGate> gate;
    bool block = false;
    explicit BlockingPayload(std::shared_ptr<PublicationGate> value) : gate(std::move(value)) {}
    BlockingPayload(const BlockingPayload&) = delete;
    BlockingPayload& operator=(const BlockingPayload&) = delete;
    BlockingPayload(BlockingPayload&& other) noexcept : gate(std::move(other.gate)), block(other.block) {
        if (block) { gate->moving.count_down(); gate->release.wait(); block = false; }
    }
    BlockingPayload& operator=(BlockingPayload&&) = delete;
};

void test_owner_disposal_during_publication() {
    // Native synchronization deliberately holds the publication lock while a
    // different thread releases it. The payload never calls inbox/VM methods.
    using BlockingInbox = NativeCompletionInbox<BlockingPayload>;
    auto gate = std::make_shared<PublicationGate>();
    auto inbox = std::make_unique<BlockingInbox>(1);
    std::string error;
    auto reservation = inbox->reserve(error); assert(reservation);
    std::thread worker([ticket = std::move(reservation->ticket), gate]() mutable {
        BlockingPayload data(gate); data.block = true;
        assert(ticket.post(std::move(data)));
    });
    std::thread releaser([gate] { gate->disposing.wait(); gate->release.count_down(); });
    gate->moving.wait(); gate->disposing.count_down(); inbox.reset();
    worker.join(); releaser.join();
}

int main() {
    bool rejected = false;
    try { Inbox invalid(0); } catch (const std::invalid_argument&) { rejected = true; }
    assert(rejected);
    test_capacity_identity_and_order();
    test_cancel_and_close_acknowledgement();
    test_ticket_abandonment_and_late_publication();
    test_concurrent_publication_and_owner_affinity();
    test_publication_without_allocation();
    test_contended_cancellation_and_close();
    test_owner_disposal_during_publication();
}
