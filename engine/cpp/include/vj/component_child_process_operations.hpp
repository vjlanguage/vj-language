#pragma once

#include "vj/component_child_process_service.hpp"
#include "vj/native_completion_inbox.hpp"

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace vj::engine::cpp {

// Native-only operation owner. A later component binding maps its deliveries
// to canonical Task values on the execution thread.
class ComponentChildProcessOperations final {
public:
    enum class Kind { ReadStdout, ReadStderr, WriteStdin, CloseStdin, Wait };
    struct Result {
        std::vector<std::uint8_t> bytes;
        std::int64_t number = 0;
        bool eof = false;
        std::string error;
    };
    using Inbox = NativeCompletionInbox<Result>;
    using Handle = Inbox::Handle;
    using Delivery = Inbox::Delivery;
    struct ScopeState {
        std::atomic<bool> cancelled{false};
        const ComponentChildProcessOperations* owner = nullptr;
    };
    using Scope = std::shared_ptr<ScopeState>;

private:
    struct Child {
        std::shared_ptr<ComponentChildProcess> process;
        Scope scope;
        std::mutex input;
        std::mutex output;
        std::mutex diagnostic;
        std::mutex exit;
    };
    struct Job {
        Handle handle;
        Scope scope;
        std::uint64_t child = 0;
        std::atomic<bool> finished{false};
        bool delivered = false;
        std::thread worker;
        ~Job() { if (worker.joinable()) worker.join(); }
    };
    struct Cleanup {
        std::atomic<bool> finished{false};
        std::thread worker;
        ~Cleanup() { if (worker.joinable()) worker.join(); }
    };
    Inbox inbox_{32};
    std::map<std::uint64_t, std::shared_ptr<Child>> children_;
    std::vector<std::unique_ptr<Job>> jobs_;
    std::vector<std::unique_ptr<Cleanup>> cleanup_;
    std::uint64_t next_child_ = 1;
    bool closed_ = false;
    const std::thread::id thread_ = std::this_thread::get_id();

    bool enter(std::string& error) const {
        error.clear();
        if (thread_ != std::this_thread::get_id()) {
            error = "child operation owner requires its execution thread"; return false;
        }
        return true;
    }
    void retire_finished() {
        for (auto found = jobs_.begin(); found != jobs_.end();) {
            if ((*found)->delivered && (*found)->finished.load(std::memory_order_acquire)) found = jobs_.erase(found);
            else ++found;
        }
        for (auto found = cleanup_.begin(); found != cleanup_.end();) {
            if ((*found)->finished.load(std::memory_order_acquire)) found = cleanup_.erase(found);
            else ++found;
        }
    }
    void retire_child(std::shared_ptr<Child> child) {
        auto cleanup = std::make_unique<Cleanup>();
        auto* state = cleanup.get();
        cleanup->worker = std::thread([child = std::move(child), state] {
            while (child.use_count() > 1) std::this_thread::sleep_for(std::chrono::milliseconds(10));
            child->process->close();
            state->finished.store(true, std::memory_order_release);
        });
        cleanup_.push_back(std::move(cleanup));
    }

public:
    ComponentChildProcessOperations() = default;
    ComponentChildProcessOperations(const ComponentChildProcessOperations&) = delete;
    ComponentChildProcessOperations& operator=(const ComponentChildProcessOperations&) = delete;
    ~ComponentChildProcessOperations() {
        std::string error;
        if (!close(error)) std::terminate();
    }

    Scope create_scope(std::string& error) {
        if (!enter(error) || closed_) return {};
        auto scope = std::make_shared<ScopeState>();
        scope->owner = this;
        return scope;
    }

    std::optional<std::uint64_t> launch(const Scope& scope, std::string_view executable,
        std::span<const std::string> arguments, std::string_view cwd, std::string& error) {
        if (!enter(error)) return {};
        retire_finished();
        if (closed_ || !scope || scope->owner != this || scope->cancelled.load()) {
            error = "child launch requires a live owned scope"; return {};
        }
        if (children_.size() + cleanup_.size() >= 16 || next_child_ == 0) {
            error = "child process capacity reached"; return {};
        }
        auto native = ComponentChildProcess::launch(executable, arguments, cwd, error);
        if (!native) return {};
        const auto token = next_child_++;
        auto child = std::make_shared<Child>();
        child->process = std::shared_ptr<ComponentChildProcess>(std::move(native));
        child->scope = scope;
        children_.emplace(token, std::move(child));
        return token;
    }

    std::optional<Handle> submit(const Scope& scope, std::uint64_t token, Kind kind,
        std::size_t max_bytes, std::span<const std::uint8_t> input, std::string& error) {
        if (!enter(error)) return {};
        const auto found = children_.find(token);
        if (closed_ || !scope || scope->owner != this || scope->cancelled.load() ||
            found == children_.end() || found->second->scope != scope ||
            ((kind == Kind::ReadStdout || kind == Kind::ReadStderr) &&
             (max_bytes == 0 || max_bytes > 65536)) ||
            (kind == Kind::WriteStdin && input.size() > 16 * 1024 * 1024)) {
            error = "child operation requires a live owned child and valid byte limit"; return {};
        }
        retire_finished();
        auto reservation = inbox_.reserve(error);
        if (!reservation) return {};
        auto job = std::make_unique<Job>();
        job->handle = reservation->handle;
        job->scope = scope;
        job->child = token;
        auto* state = job.get();
        auto child = found->second;
        std::vector<std::uint8_t> data(input.begin(), input.end());
        try {
            job->worker = std::thread([child = std::move(child), scope, kind, max_bytes,
                data = std::move(data), ticket = std::move(reservation->ticket), state]() mutable {
                Result result;
                const auto cancelled = [&] {
                    return scope->cancelled.load(std::memory_order_acquire) ||
                        ticket.cancellation_requested() == true;
                };
                bool completed = false;
                if (kind == Kind::ReadStdout || kind == Kind::ReadStderr) {
                    std::lock_guard lock(kind == Kind::ReadStdout ? child->output : child->diagnostic);
                    ComponentChildProcess::Read read;
                    completed = kind == Kind::ReadStdout
                        ? child->process->read_stdout(max_bytes, cancelled, read, result.error)
                        : child->process->read_stderr(max_bytes, cancelled, read, result.error);
                    result.bytes = std::move(read.bytes);
                    result.eof = read.eof;
                } else if (kind == Kind::WriteStdin) {
                    std::lock_guard lock(child->input);
                    completed = child->process->write_stdin(data, cancelled, result.error);
                    result.number = static_cast<std::int64_t>(data.size());
                } else if (kind == Kind::CloseStdin) {
                    std::lock_guard lock(child->input);
                    completed = child->process->close_stdin(result.error);
                } else {
                    std::lock_guard lock(child->exit);
                    int status = 0;
                    completed = child->process->wait(cancelled, status, result.error);
                    result.number = status;
                }
                if (cancelled()) (void)ticket.acknowledge_cancel();
                else if (completed || !result.error.empty()) (void)ticket.post(std::move(result));
                else (void)ticket.fail(1);
                state->finished.store(true, std::memory_order_release);
            });
        } catch (...) {
            (void)reservation->ticket.discard_reserved();
            throw;
        }
        const auto handle = job->handle;
        jobs_.push_back(std::move(job));
        return handle;
    }

    bool cancel(const Handle& handle, std::string& error) {
        return enter(error) && inbox_.cancel(handle, error);
    }
    bool close_child(const Scope& scope, std::uint64_t token, std::string& error) {
        if (!enter(error) || !scope || scope->owner != this) return false;
        retire_finished();
        const auto found = children_.find(token);
        if (found == children_.end() || found->second->scope != scope) {
            error = "child close requires its live owned handle"; return false;
        }
        for (const auto& job : jobs_) if (job->child == token) (void)inbox_.cancel(job->handle, error);
        retire_child(found->second);
        children_.erase(found);
        return true;
    }
    bool cancel_scope(const Scope& scope, std::string& error) {
        if (!enter(error) || !scope || scope->owner != this) return false;
        retire_finished();
        scope->cancelled.store(true, std::memory_order_release);
        for (const auto& job : jobs_) if (job->scope == scope) (void)inbox_.cancel(job->handle, error);
        for (auto found = children_.begin(); found != children_.end();) {
            if (found->second->scope == scope) {
                retire_child(found->second);
                found = children_.erase(found);
            }
            else ++found;
        }
        return true;
    }
    std::optional<Delivery> pop(std::string& error) {
        if (!enter(error)) return {};
        auto result = inbox_.pop(error);
        if (result) {
            for (auto& job : jobs_) {
                if (job->handle == result->handle) { job->delivered = true; break; }
            }
        }
        retire_finished();
        return result;
    }
    bool wait_for(std::chrono::milliseconds duration, std::string& error) {
        return enter(error) && inbox_.wait_for(duration, error);
    }
    bool set_wakeup(std::shared_ptr<NativeCompletionWake> wake, std::string& error) {
        return enter(error) && inbox_.set_wakeup(std::move(wake), error);
    }
    bool close(std::string& error) {
        if (!enter(error)) return false;
        if (closed_) return true;
        closed_ = true;
        for (const auto& [_, child] : children_) child->scope->cancelled.store(true);
        if (!inbox_.close(error)) return false;
        for (const auto& [_, child] : children_) retire_child(child);
        children_.clear();
        jobs_.clear();
        cleanup_.clear();
        while (inbox_.pop(error)) {}
        return error.empty();
    }
};

} // namespace vj::engine::cpp
