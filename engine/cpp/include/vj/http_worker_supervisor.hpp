#pragma once

#ifndef _WIN32
#include "vj/component_product_session.hpp"
#include "vj/http_shared_listener.hpp"
#include <future>
#include <stop_token>

namespace vj::engine::cpp {

// The caller supplies isolated product session creation. The supervisor
// owns process signals, listener visibility, and execution thread lifetime.
inline bool run_http_workers(const std::string& host, unsigned port,
    std::size_t worker_count, std::size_t queue_capacity,
    const std::function<std::unique_ptr<ComponentProductSession>(std::shared_ptr<SharedHttpRateLimits>, std::string&)>& create_session,
    const std::function<void(unsigned)>& listening, std::string& error) {
    error.clear();
    if (!worker_count || worker_count > 4 || !queue_capacity || !create_session) {
        error = "HTTP supervision requires one to four workers and bounded connection queues";
        return false;
    }

    using Queue = std::shared_ptr<ComponentHttpJobCoordinator::ConnectionHandoff>;
    HostLoop control;
    std::optional<HttpSharedListener> listener;
    std::atomic<bool> worker_exited{false};
    std::vector<std::string> worker_errors(worker_count);
    std::vector<std::jthread> workers;
    workers.reserve(worker_count);
    const auto stop_workers = [&] {
        if (listener) listener->close();
        for (auto& worker : workers) worker.request_stop();
    };
    std::optional<ProcessShutdown> shutdown;
    try {
        shutdown.emplace(control, stop_workers);
        auto rate_limits = std::make_shared<SharedHttpRateLimits>();
        std::vector<std::future<Queue>> ready;
        ready.reserve(worker_count);
        for (std::size_t index = 0; index < worker_count; ++index) {
            std::promise<Queue> publication;
            ready.push_back(publication.get_future());
            workers.emplace_back([&, index, rate_limits, publication = std::move(publication)](std::stop_token stop) mutable {
                auto& detail = worker_errors[index];
                try {
                    auto session = create_session(rate_limits, detail);
                    if (session) {
                        std::optional<std::stop_callback<std::function<void()>>> drain;
                        const auto result = session->execute_http_worker(host, port, queue_capacity, [&](Queue queue) {
                            drain.emplace(stop, [queue] { queue->request_drain(); });
                            publication.set_value(std::move(queue));
                        }, detail);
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
                worker_exited.store(true, std::memory_order_release);
                control.wake();
            });
        }

        std::vector<Queue> queues;
        queues.reserve(worker_count);
        for (auto& worker : ready) queues.push_back(worker.get());
        if (worker_exited.load(std::memory_order_acquire)) {
            error = "HTTP execution worker exited during listener startup";
        } else if (!shutdown->requested()) {
            listener.emplace(control, HttpConnectionDispatcher(std::move(queues)));
            if (listener->listen(host, port, error)) {
                control.watch(&worker_exited, [&] {
                    listener->rethrow_dispatch_failure();
                    if (worker_exited.load(std::memory_order_acquire)) stop_workers();
                });
                struct Unwatch {
                    HostLoop& loop;
                    void* key;
                    ~Unwatch() { loop.unwatch(key); }
                } unwatch{control, &worker_exited};
                if (listening) listening(listener->port());
                control.run();
                if (shutdown->failed()) error = "HTTP process signal reader failed";
                else if (!shutdown->requested()) error = "HTTP execution worker exited before shutdown";
            }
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
