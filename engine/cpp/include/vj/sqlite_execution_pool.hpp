#pragma once

#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <utility>
#include <stdexcept>
#include <thread>
#include <vector>

namespace vj::engine::cpp {

template<class Request>
class SqliteExecutionPool final {
public:
    struct Work {
        void* owner;
        void (*execute)(void*, Request&&) noexcept;
        Request request;
    };

    SqliteExecutionPool(std::size_t workers, std::size_t capacity)
        : queue_(capacity) {
        if (!workers || !capacity) throw std::invalid_argument("SQLite execution pool requires workers and capacity");
        threads_.reserve(workers);
        try {
            for (std::size_t i = 0; i < workers; ++i)
                threads_.emplace_back([this] { run(); });
        } catch (...) {
            stop();
            throw;
        }
    }

    SqliteExecutionPool(const SqliteExecutionPool&) = delete;
    SqliteExecutionPool& operator=(const SqliteExecutionPool&) = delete;
    ~SqliteExecutionPool() { stop(); }

    bool submit(void* owner, void (*execute)(void*, Request&&) noexcept, Request& request) noexcept {
        {
            std::lock_guard lock(mutex_);
            if (closing_ || size_ == queue_.size()) return false;
            queue_[(head_ + size_) % queue_.size()].emplace(owner, execute, std::move(request));
            ++size_;
        }
        ready_.notify_one();
        return true;
    }

private:
    void stop() noexcept {
        {
            std::lock_guard lock(mutex_);
            closing_ = true;
        }
        ready_.notify_all();
        for (auto& thread : threads_) thread.join();
    }

    void run() noexcept {
        for (;;) {
            std::optional<Work> work;
            {
                std::unique_lock lock(mutex_);
                ready_.wait(lock, [this] { return closing_ || size_ != 0; });
                if (!size_) return;
                work = std::move(queue_[head_]);
                queue_[head_].reset();
                head_ = (head_ + 1) % queue_.size();
                --size_;
            }
            work->execute(work->owner, std::move(work->request));
        }
    }

    std::mutex mutex_;
    std::condition_variable ready_;
    std::vector<std::optional<Work>> queue_;
    std::vector<std::thread> threads_;
    std::size_t head_ = 0;
    std::size_t size_ = 0;
    bool closing_ = false;
};

} // namespace vj::engine::cpp
