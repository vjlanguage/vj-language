#pragma once
#include "vj/sqlite_execution_pool.hpp"
#include <atomic>
#include <bit>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <type_traits>
#include <vector>

namespace vj::engine::cpp {
// Request and completion rings share one budget including undrained results.
// Domain validation precedes admission; rejection never consumes caller state.
// Perform must map its domain exceptions into a detached completion.
template<class Request, class Completion, class Perform>
class NativeWorkerQueue final {
    static_assert(std::is_nothrow_move_constructible_v<Request>);
    static_assert(std::is_nothrow_move_assignable_v<Request>);
    static_assert(std::is_nothrow_move_constructible_v<Completion>);
    static_assert(std::is_nothrow_move_assignable_v<Completion>);
    static_assert(std::is_nothrow_invocable_r_v<Completion, Perform, Request&&>);
    static_assert(std::is_nothrow_default_constructible_v<Perform>);
public:
    using CompletionPublished = void (*)(Completion&) noexcept;
    NativeWorkerQueue(std::size_t workers, std::size_t capacity,
        void (*notify)(void*) noexcept = nullptr, void* notify_context = nullptr,
        CompletionPublished completion_published = nullptr,
        std::shared_ptr<SqliteExecutionPool<Request>> shared_pool = {})
        : requests_(checked_capacity(workers, capacity)), completions_(capacity),
          worker_signals_(shared_pool ? nullptr : std::make_unique<std::condition_variable[]>(workers)),
          shared_pool_(std::move(shared_pool)),
          shared_pending_(shared_pool_ ? std::make_shared<std::atomic<std::size_t>>(0) : nullptr),
          worker_limit_(workers), notify_(notify), notify_context_(notify_context),
          completion_published_(completion_published) {
        if (shared_pool_) return;
        threads_.reserve(workers);
    }
    NativeWorkerQueue(const NativeWorkerQueue&) = delete;
    NativeWorkerQueue& operator=(const NativeWorkerQueue&) = delete;
    bool submit(Request& request) {
        std::condition_variable* signal = nullptr;
        {
            std::lock_guard lock(mutex_);
            if (closing_ || admitted_ == completions_.size()) return false;
            if (shared_pool_) {
                shared_pending_->fetch_add(1, std::memory_order_relaxed);
                if (!shared_pool_->submit(this, run_shared, request)) {
                    shared_pending_->fetch_sub(1, std::memory_order_relaxed);
                    return false;
                }
                ++admitted_;
                return true;
            }
            // Idle and starting workers can cover work already queued.
            if (threads_.size() < worker_limit_ && request_count_ >= threads_.size() - running_workers_) {
                const auto worker = threads_.size();
                try {
                    threads_.emplace_back([this, worker] { work(worker); });
                } catch (const std::system_error&) {
                    // Existing workers can still drain the queue. With no
                    // worker, reject admission before taking caller state.
                    if (threads_.empty()) return false;
                }
            }
            requests_[(request_head_ + request_count_) % requests_.size()].emplace(std::move(request));
            ++request_count_; ++admitted_;
            if (idle_workers_) {
                const auto worker = std::countr_zero(idle_workers_);
                idle_workers_ &= idle_workers_ - 1;
                signal = &worker_signals_[worker];
            }
        }
        if (signal) signal->notify_one();
        return true;
    }
    std::optional<Completion> take() {
        std::lock_guard lock(mutex_);
        return take_locked();
    }
    // The caller must synchronize prior publications before polling.
    std::optional<Completion> take_if_published() {
        if (!completion_count_.load(std::memory_order_acquire)) return std::nullopt;
        return take();
    }
    std::size_t pending_results() {
        std::lock_guard lock(mutex_);
        return completion_count_.load(std::memory_order_relaxed);
    }
    // Native tooling may wait; product event-loop integration must use take().
    std::optional<Completion> wait_take(std::chrono::milliseconds timeout) {
        std::unique_lock lock(mutex_);
        finished_.wait_for(lock, timeout, [this] {
            return completion_count_.load(std::memory_order_relaxed) != 0;
        });
        return take_locked();
    }
    // One lifecycle owner calls stop; no callback or worker outlives return.
    void stop() noexcept {
        std::uint64_t idle;
        {
            std::unique_lock lock(mutex_);
            if (closing_) return;
            closing_ = true;
            if (shared_pool_) {
                lock.unlock();
                auto pending = shared_pending_->load(std::memory_order_acquire);
                while (pending != 0) {
                    shared_pending_->wait(pending, std::memory_order_acquire);
                    pending = shared_pending_->load(std::memory_order_acquire);
                }
                return;
            }
            idle = idle_workers_;
            idle_workers_ = 0;
        }
        while (idle) {
            worker_signals_[std::countr_zero(idle)].notify_one();
            idle &= idle - 1;
        }
        for (auto& thread : threads_) if (thread.joinable()) thread.join();
    }
    ~NativeWorkerQueue() { stop(); }
private:
    static std::size_t checked_capacity(std::size_t workers, std::size_t capacity) {
        if (!workers || workers > 64 || !capacity || capacity > 65536)
            throw std::invalid_argument("Invalid native worker count or capacity");
        return capacity;
    }
    std::optional<Completion> take_locked() {
        const auto count = completion_count_.load(std::memory_order_relaxed);
        if (!count) return std::nullopt;
        auto result = std::move(completions_[completion_head_]);
        completions_[completion_head_].reset();
        completion_head_ = (completion_head_ + 1) % completions_.size();
        completion_count_.store(count - 1, std::memory_order_release);
        --admitted_;
        return result;
    }
    void work(std::size_t worker) noexcept {
        const auto idle_bit = std::uint64_t{1} << worker;
        for (;;) {
            std::optional<Request> request;
            {
                std::unique_lock lock(mutex_);
                while (!request_count_) {
                    if (closing_) return;
                    idle_workers_ |= idle_bit;
                    worker_signals_[worker].wait(lock, [&] {
                        return (idle_workers_ & idle_bit) == 0;
                    });
                }
                request = pop_request_locked();
                ++running_workers_;
            }
            perform_and_publish<true>(std::move(*request));
        }
    }
    std::optional<Request> pop_request_locked() {
        auto request = std::move(requests_[request_head_]);
        requests_[request_head_].reset();
        request_head_ = (request_head_ + 1) % requests_.size();
        --request_count_;
        return request;
    }
    static void run_shared(void* context, Request&& request) noexcept {
        auto& endpoint = *static_cast<NativeWorkerQueue*>(context);
        const auto pending = endpoint.shared_pending_;
        endpoint.template perform_and_publish<false>(std::move(request));
        if (pending->fetch_sub(1, std::memory_order_acq_rel) == 1)
            pending->notify_one();
    }
    template<bool private_worker>
    void perform_and_publish(Request&& request) noexcept {
        Completion result = Perform{}(std::move(request));
        {
            std::lock_guard lock(mutex_);
            if constexpr (private_worker) --running_workers_;
            const auto count = completion_count_.load(std::memory_order_relaxed);
            auto& slot = completions_[(completion_head_ + count) % completions_.size()];
            slot.emplace(std::move(result));
            if (completion_published_) completion_published_(*slot);
            completion_count_.store(count + 1, std::memory_order_release);
        }
        finished_.notify_one();
        if (notify_) notify_(notify_context_);
    }
    std::mutex mutex_;
    std::condition_variable finished_;
    std::vector<std::optional<Request>> requests_;
    std::vector<std::optional<Completion>> completions_;
    std::unique_ptr<std::condition_variable[]> worker_signals_;
    std::shared_ptr<SqliteExecutionPool<Request>> shared_pool_;
    std::shared_ptr<std::atomic<std::size_t>> shared_pending_;
    std::vector<std::thread> threads_;
    const std::size_t worker_limit_;
    std::size_t running_workers_ = 0;
    std::uint64_t idle_workers_ = 0;
    std::size_t request_head_ = 0, request_count_ = 0;
    std::size_t completion_head_ = 0, admitted_ = 0;
    std::atomic<std::size_t> completion_count_{0};
    bool closing_ = false;
    void (*notify_)(void*) noexcept;
    void* notify_context_;
    CompletionPublished completion_published_;

};
}
