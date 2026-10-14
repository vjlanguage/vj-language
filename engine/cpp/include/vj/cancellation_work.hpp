#pragma once

#include "vj/cancellation_domains.hpp"
#include "vj/native_abi.h"
#include <memory>
#include <stdexcept>

namespace vj::engine::cpp {
// Execution-thread owned resource work; acknowledgement follows native cleanup.
// Shared registry lifetime protects capabilities that outlive their scheduler.
class CancellationWorkLease final {
public:
    CancellationWorkLease(std::shared_ptr<CancellationDomains> registry,
        CancellationDomains::Identity identity)
        : registry_(std::move(registry)), identity_(identity) {
        if (!registry_ || !registry_->pin(identity_, CancellationDomains::Pin::NativeOperation))
            throw std::runtime_error("resource cancellation domain rejects admission");
    }
    ~CancellationWorkLease() {
        registry_->acknowledge(identity_, CancellationDomains::Pin::NativeOperation);
    }
    CancellationWorkLease(const CancellationWorkLease&) = delete;
    CancellationWorkLease& operator=(const CancellationWorkLease&) = delete;
    bool cancellation_requested() const noexcept {
        return registry_->state(identity_) != CancellationDomains::State::Active;
    }
private:
    std::shared_ptr<CancellationDomains> registry_;
    CancellationDomains::Identity identity_;
};
// Owner-thread subscription. Destroying the token disconnects the borrowed
// callback even while the scheduler retains its notification record.
class CancellationSubscription final {
public:
    struct Record {
        void (*notify)(void*) noexcept;
        void* context;
    };
    explicit CancellationSubscription(std::shared_ptr<Record> record) : record_(std::move(record)) {}
    ~CancellationSubscription() { record_->notify = nullptr; record_->context = nullptr; }
    CancellationSubscription(const CancellationSubscription&) = delete;
    CancellationSubscription& operator=(const CancellationSubscription&) = delete;
private:
    std::shared_ptr<Record> record_;
};
std::unique_ptr<CancellationSubscription> subscribe_scheduler_cancellation(
    void* scheduler, void (*notify)(void*) noexcept, void* context);
bool scheduler_task_cancellation_requested(void* scheduler, VjValue task) noexcept;
std::unique_ptr<CancellationWorkLease> retain_task_cancellation_work(
    void* scheduler, VjValue task, std::string& error);
} // namespace vj::engine::cpp
