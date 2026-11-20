#pragma once
#include <chrono>
#include <condition_variable>
#include <optional>
#include <stdexcept>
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
        CompletionPublished completion_published = nullptr)
        : requests_(checked_capacity(workers, capacity)), completions_(capacity),
          notify_(notify), notify_context_(notify_context),
          completion_published_(completion_published) {
        threads_.reserve(workers);
        try {
            for (std::size_t i = 0; i < workers; ++i)
                threads_.emplace_back([this] { work(); });
        } catch (...) {
            stop();
            throw;
        }
    }
    NativeWorkerQueue(const NativeWorkerQueue&) = delete;
    NativeWorkerQueue& operator=(const NativeWorkerQueue&) = delete;
    bool submit(Request& request) {
        std::lock_guard lock(mutex_);
        if (closing_ || admitted_ == requests_.size()) return false;
        requests_[(request_head_ + request_count_) % requests_.size()].emplace(std::move(request));
        ++request_count_; ++admitted_;
        ready_.notify_one();
        return true;
    }
    std::optional<Completion> take() {
        std::lock_guard lock(mutex_);
        return take_locked();
    }
    std::size_t pending_results() {
        std::lock_guard lock(mutex_);
        return completion_count_;
    }
    // Native tooling may wait; product event-loop integration must use take().
    std::optional<Completion> wait_take(std::chrono::milliseconds timeout) {
        std::unique_lock lock(mutex_);
        finished_.wait_for(lock, timeout, [this] { return completion_count_ != 0; });
        return take_locked();
    }
    // One lifecycle owner calls stop; no callback or worker outlives return.
    void stop() noexcept {
        { std::lock_guard lock(mutex_); closing_ = true; }
        ready_.notify_all();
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
        if (!completion_count_) return std::nullopt;
        auto result = std::move(completions_[completion_head_]);
        completions_[completion_head_].reset();
        completion_head_ = (completion_head_ + 1) % completions_.size();
        --completion_count_; --admitted_;
        return result;
    }
    void work() noexcept {
        for (;;) {
            std::optional<Request> request;
            {
                std::unique_lock lock(mutex_);
                ready_.wait(lock, [this] { return closing_ || request_count_; });
                if (!request_count_) return;
                request = std::move(requests_[request_head_]);
                requests_[request_head_].reset();
                request_head_ = (request_head_ + 1) % requests_.size();
                --request_count_;
            }
            Completion result = Perform{}(std::move(*request));
            {
                std::lock_guard lock(mutex_);
                auto& slot = completions_[(completion_head_ + completion_count_) % completions_.size()];
                slot.emplace(std::move(result));
                ++completion_count_;
                if (completion_published_) completion_published_(*slot);
            }
            finished_.notify_one();
            if (notify_) notify_(notify_context_);
        }
    }
    std::mutex mutex_;
    std::condition_variable ready_, finished_;
    std::vector<std::optional<Request>> requests_;
    std::vector<std::optional<Completion>> completions_;
    std::vector<std::thread> threads_;
    std::size_t request_head_ = 0, request_count_ = 0;
    std::size_t completion_head_ = 0, completion_count_ = 0, admitted_ = 0;
    bool closing_ = false;
    void (*notify_)(void*) noexcept;
    void* notify_context_;
    CompletionPublished completion_published_;

};
}
