#pragma once

#ifndef _WIN32
#include "vj/component_product_session.hpp"
#include "vj/http_shared_listener.hpp"
#include <future>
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
        error = "HTTP supervision requires one to four workers and bounded connection queues";
        return false;
    }

    using Queue = std::shared_ptr<ComponentHttpJobCoordinator::ConnectionHandoff>;
    using Ready = ComponentProductSession::HttpWorkerReady;
    HostLoop control;
    struct ListenRequest {
        std::pair<std::string, unsigned> endpoint;
        std::vector<Queue> queues;
    };
    struct WorkerListener {
        std::optional<HttpSharedListener> listener;
        HostLoop* watched_loop = nullptr;
        ~WorkerListener() {
            if (watched_loop) watched_loop->unwatch(this);
        }
    };
    std::optional<std::promise<ListenRequest>> start_listener(std::in_place);
    auto listen_request = start_listener->get_future();
    std::promise<unsigned> listener_publication;
    auto listener_ready = listener_publication.get_future();
    std::atomic<bool> worker_exited{false};
    std::vector<std::string> worker_errors(worker_count);
    std::vector<std::jthread> workers;
    workers.reserve(worker_count);
    bool control_has_work = false;
    const auto stop_workers = [&] {
        if (control_has_work) {
            control.release_work();
            control_has_work = false;
        }
        start_listener.reset();
        for (auto& worker : workers) worker.request_stop();
    };
    std::optional<ProcessShutdown> shutdown;
    try {
        shutdown.emplace(control, stop_workers);
        std::shared_ptr<SqliteWorkerQueue::ExecutionPool> sqlite_executor;
        auto rate_limits = std::make_shared<SharedHttpRateLimits>();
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
                        {
                            WorkerListener acceptor;
                            result = session->execute_http_worker(queue_capacity, [&](Ready worker) {
                                drain.emplace(stop, [queue = worker.queue] { queue->request_drain(); });
                                auto& loop = worker.loop;
                                auto local_queue = worker.queue;
                                publication.set_value(std::move(worker));
                                if (index != 0) return;
                                try {
                                    auto request = listen_request.get();
                                    acceptor.listener.emplace(loop, HttpConnectionDispatcher(std::move(request.queues)));
                                    std::string listen_error;
                                    if (!acceptor.listener->listen(request.endpoint.first, request.endpoint.second, listen_error))
                                        throw std::runtime_error(listen_error);
                                    loop.watch(&acceptor, [&, local_queue = std::move(local_queue)] {
                                        if (stop.stop_requested()) acceptor.listener->close();
                                        try {
                                            acceptor.listener->rethrow_dispatch_failure();
                                        } catch (...) {
                                            acceptor.listener->close();
                                            local_queue->request_drain();
                                            throw;
                                        }
                                    });
                                    acceptor.watched_loop = &loop;
                                    listener_publication.set_value(acceptor.listener->port());
                                } catch (...) {
                                    listener_publication.set_exception(std::current_exception());
                                    throw;
                                }
                            }, detail);
                        }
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
                worker_exited.store(true, std::memory_order_release);
                control.wake();
            });
        }

        std::vector<Queue> queues;
        queues.reserve(worker_count);
        const auto first = ready.front().get();
        queues.push_back(first.queue);
        for (std::size_t index = 1; index < ready.size(); ++index) {
            auto worker = ready[index].get();
            if (worker.endpoint != first.endpoint)
                throw std::runtime_error("HTTP workers disagree on the checked listener endpoint");
            queues.push_back(std::move(worker.queue));
        }
        if (worker_exited.load(std::memory_order_acquire)) {
            error = "HTTP execution worker exited during listener startup";
        } else if (!shutdown->requested()) {
            start_listener->set_value({first.endpoint, std::move(queues)});
            const auto port = listener_ready.get();
            control.watch(&worker_exited, [&] {
                if (worker_exited.load(std::memory_order_acquire)) stop_workers();
            });
            struct Unwatch {
                HostLoop& loop;
                void* key;
                ~Unwatch() { loop.unwatch(key); }
            } unwatch{control, &worker_exited};
            control.retain_work();
            control_has_work = true;
            if (listening) listening(port);
            control.run();
            if (shutdown->failed()) error = "HTTP process signal reader failed";
            else if (!shutdown->requested()) error = "HTTP execution worker exited before shutdown";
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
