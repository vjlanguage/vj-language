#pragma once

#ifndef _WIN32
#include "vj/component_product_session.hpp"
#include "vj/native_worker_sizing.hpp"
#include <future>
#include <limits>
#include <stop_token>

namespace vj::engine::cpp {

// The caller supplies isolated product session creation. The supervisor
// owns process signals, listener visibility, and execution thread lifetime.
inline bool run_http_workers(std::size_t worker_count, std::size_t queue_capacity,
    const std::function<std::unique_ptr<ComponentProductSession>(std::shared_ptr<SharedHttpRateLimits>,
        std::shared_ptr<SqliteWorkerQueue::ExecutionPool>, std::string&)>& create_session,
    const std::function<void(unsigned)>& listening, std::string& error) {
    error.clear();
    if (!worker_count || worker_count > 4 || !queue_capacity || !create_session) {
        error = "HTTP supervision requires one to four workers and a bounded SQLite queue";
        return false;
    }

    using Ready = ComponentProductSession::HttpWorkerReady;
    HostLoop control;
    std::atomic<bool> worker_exited{false}, worker_failed{false};
    std::atomic<std::size_t> workers_finished{0};
    std::vector<std::string> worker_errors(worker_count);
    std::vector<std::jthread> workers;
    workers.reserve(worker_count);
    bool control_has_work = false;
    const auto stop_workers = [&] {
        if (control_has_work) {
            control.release_work();
            control_has_work = false;
        }
        for (auto& worker : workers) worker.request_stop();
    };
    std::optional<ProcessShutdown> shutdown;
    try {
        shutdown.emplace(control, stop_workers);
        if (queue_capacity > std::numeric_limits<std::size_t>::max() / worker_count) {
            error = "HTTP worker SQLite queue capacity overflows its shared pool";
            return false;
        }
        auto sqlite_executor = std::make_shared<SqliteWorkerQueue::ExecutionPool>(
            bounded_native_worker_count(SqliteWorkerQueue::maximum_worker_count, worker_count),
            queue_capacity * worker_count);
        auto rate_limits = std::make_shared<SharedHttpRateLimits>();
        auto listener_binding = std::make_shared<HttpWorkerListenerBinding>(worker_count);
        std::vector<std::future<Ready>> ready;
        ready.reserve(worker_count);
        for (std::size_t index = 0; index < worker_count; ++index) {
            std::promise<Ready> publication;
            ready.push_back(publication.get_future());
            workers.emplace_back([&, index, rate_limits, sqlite_executor, publication = std::move(publication)](std::stop_token stop) mutable {
                auto& detail = worker_errors[index];
                try {
                    auto session = create_session(rate_limits, sqlite_executor, detail);
                    if (session) {
                        std::optional<std::stop_callback<std::function<void()>>> drain;
                        std::optional<ComponentProductResult> result;
                        result = session->execute_http_worker([&](Ready worker) {
                            drain.emplace(stop, worker.request_drain);
                            publication.set_value(std::move(worker));
                        }, detail, listener_binding,index);
                        if (result && detail.empty()) {
                            const auto status = result->scalar(detail);
                            if (status && status->kind != ComponentProductResult::Scalar::Kind::Void &&
                                (status->kind != ComponentProductResult::Scalar::Kind::Integer || status->bits != 0))
                                detail = "HTTP execution worker completed with a nonzero or invalid process status";
                        }
                        std::string close_error;
                        if (!session->close(close_error) && detail.empty()) detail = std::move(close_error);
                        if (!result && detail.empty()) detail = "HTTP execution worker returned no result";
                    } else if (detail.empty()) {
                        detail = "HTTP execution worker session creation failed";
                    }
                } catch (const std::exception& failure) {
                    detail = failure.what();
                } catch (...) {
                    detail = "HTTP execution worker failed";
                }
                if (!detail.empty()) {
                    worker_failed.store(true,std::memory_order_release);
                    std::lock_guard lock(listener_binding->mutex);
                    listener_binding->fail_locked(detail);
                }
                workers_finished.fetch_add(1,std::memory_order_release);
                worker_exited.store(true, std::memory_order_release);
                control.wake();
            });
        }

        const auto port = ready.front().get().port;
        for (std::size_t index = 1; index < ready.size(); ++index) {
            auto worker = ready[index].get();
            if (worker.port != port)
                throw std::runtime_error("HTTP workers disagree on the reuse-port listener");
        }
        if (worker_failed.load(std::memory_order_acquire)) {
            error = "HTTP execution worker failed during listener startup";
        } else if (!shutdown->requested() && workers_finished.load(std::memory_order_acquire) != worker_count) {
            control.watch(&worker_exited, [&] {
                if (worker_exited.exchange(false,std::memory_order_acq_rel) &&
                    (worker_failed.load(std::memory_order_acquire) ||
                     workers_finished.load(std::memory_order_acquire) == worker_count)) stop_workers();
            });
            struct Unwatch {
                HostLoop& loop;
                void* key;
                ~Unwatch() { loop.unwatch(key); }
            } unwatch{control, &worker_exited};
            control.retain_work();
            control_has_work = true;
            if (port && listening) listening(port);
            if (worker_failed.load(std::memory_order_acquire) ||
                workers_finished.load(std::memory_order_acquire) == worker_count) stop_workers();
            control.run();
            if (shutdown->failed()) error = "HTTP process signal reader failed";
            else if (worker_failed.load(std::memory_order_acquire)) error = "HTTP execution worker failed";
        }
        stop_workers();
        workers.clear();
    } catch (const std::exception& failure) {
        error = failure.what();
        stop_workers();
        workers.clear();
    }
    for (const auto& detail : worker_errors) {
        if (!detail.empty()) {
            error = detail;
            break;
        }
    }
    return error.empty();
}

} // namespace vj::engine::cpp
#endif
