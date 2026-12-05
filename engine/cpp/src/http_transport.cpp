#include "vj/http_transport.hpp"
#include "vj/http_request_body_limit.hpp"
#include "vj/http_request_framing.hpp"
#include "vj/http_request_target.hpp"
#include "vj/http_remote_address.hpp"
#include "vj/http_response_headers.hpp"
#include "vj/http_response_body.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include "App.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <future>
#include <mutex>
#include <thread>
#include <variant>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <variant>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#ifndef _WIN32
#include <fcntl.h>
#include <sys/socket.h>
#endif

namespace vj::engine::cpp {
namespace {
std::uint64_t profile_request_id_hash(std::string_view value) noexcept {
    if (value.empty() || value.size() > 128)
        return 0;
    std::uint64_t hash = 14695981039346656037ull;
    for (const unsigned char ch : value) {
        const bool safe = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                          (ch >= '0' && ch <= '9') || ch == '.' || ch == '_' || ch == '-';
        if (!safe)
            return 0;
        hash ^= ch;
        hash *= 1099511628211ull;
    }
    return hash;
}
bool identity_content_coding(std::string_view value) noexcept {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t'))
        value.remove_prefix(1);
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t'))
        value.remove_suffix(1);
    constexpr std::string_view identity = "identity";
    if (value.size() != identity.size())
        return false;
    for (std::size_t i = 0; i < identity.size(); ++i) {
        const auto ch = static_cast<unsigned char>(value[i]);
        const auto lowered = ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch;
        if (lowered != static_cast<unsigned char>(identity[i]))
            return false;
    }
    return true;
}
void finish_bodyless_response(uWS::HttpResponse<false>* response,
                              std::optional<std::size_t> representation_length,
                              bool close = false) {
    // uWS completes its response when the logical offset reaches the reported
    // length. HEAD carries its representation length; the status policy omits
    // Content-Length for 204/304 and sets it to zero for 205.
    response->overrideWriteOffset(representation_length.value_or(0));
    response->endWithoutBody(representation_length, close);
}
}  // namespace
struct HttpTransport::Impl {
    // Keep diagnostic resolution at one microsecond while avoiding the old
    // 4.095 ms ceiling, which made ordinary Blog API p99 values indistinguishable
    // from histogram saturation.  This state is allocated only when profiling
    // is explicitly enabled, so it does not change the disabled request path.
    static constexpr std::size_t profile_bucket_count = 65536;
    static constexpr std::size_t profile_window_max_requests = 65536;
    static constexpr std::size_t profile_request_sample_max = 4096;

    static std::size_t profile_window_capacity_from_environment() {
        const char* value = std::getenv("VJ_HTTP_PROFILE_WINDOW_REQUESTS");
        if (!value || !*value)
            return 0;
        const auto* end = value + std::strlen(value);
        std::uint64_t parsed = 0;
        const auto result = std::from_chars(value, end, parsed);
        if (result.ec != std::errc{} || result.ptr != end || parsed == 0 ||
            parsed > profile_window_max_requests) {
            throw std::invalid_argument(
                "VJ_HTTP_PROFILE_WINDOW_REQUESTS must be an integer from 1 to 65536");
        }
        return static_cast<std::size_t>(parsed);
    }

    struct Profile {
        static inline std::atomic<std::uint64_t> next_owner_id{0};
        const std::uint64_t owner_id = next_owner_id.fetch_add(1, std::memory_order_relaxed);
        struct RequestSample {
            std::uint64_t transport_id = 0;
            std::uint64_t request_id_hash = 0;
            std::uint64_t received_us = 0;
            std::uint64_t elapsed_us = 0;
            std::uint64_t admission_us = 0;
            std::uint64_t handler_response_us = 0;
            std::uint64_t response_write_us = 0;
        };

        std::uint64_t count = 0;
        std::uint64_t overflow = 0;
        std::array<std::uint64_t, profile_bucket_count> latency_us{};

        // Optional bounded trailing window lets a load generator separate its
        // measured requests from completed readiness and warmup traffic.
        std::vector<std::uint64_t> trailing_latency_us;
        std::size_t trailing_next = 0;
        std::size_t trailing_count = 0;
        std::vector<RequestSample> request_samples;
        std::size_t request_sample_next = 0;
        std::size_t request_sample_count = 0;

        explicit Profile(std::size_t window_capacity)
            : trailing_latency_us(window_capacity),
              request_samples(std::min(window_capacity, profile_request_sample_max)) {}

        void record(std::uint64_t transport_id, std::uint64_t request_id_hash,
                    std::chrono::steady_clock::time_point received,
                    std::chrono::steady_clock::duration elapsed,
                    std::chrono::steady_clock::duration admission,
                    std::chrono::steady_clock::duration handler_response,
                    std::chrono::steady_clock::duration response_write) noexcept {
            const auto micros =
                std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();
            ++count;
            const auto nonnegative_micros =
                micros < 0 ? std::uint64_t{0} : static_cast<std::uint64_t>(micros);
            if (!trailing_latency_us.empty()) {
                trailing_latency_us[trailing_next] = nonnegative_micros;
                trailing_next = (trailing_next + 1) % trailing_latency_us.size();
                if (trailing_count < trailing_latency_us.size())
                    ++trailing_count;
            }
            if (request_id_hash != 0 && !request_samples.empty()) {
                const auto to_us = [](auto duration) {
                    const auto value =
                        std::chrono::duration_cast<std::chrono::microseconds>(duration).count();
                    return value < 0 ? std::uint64_t{0} : static_cast<std::uint64_t>(value);
                };
                request_samples[request_sample_next] = {
                    transport_id,     request_id_hash,         to_us(received.time_since_epoch()),
                    nonnegative_micros,
                    to_us(admission), to_us(handler_response), to_us(response_write)};
                request_sample_next = (request_sample_next + 1) % request_samples.size();
                if (request_sample_count < request_samples.size())
                    ++request_sample_count;
            }
            if (micros < 0) {
                ++latency_us[0];
            } else if (static_cast<std::uint64_t>(micros) >= profile_bucket_count) {
                ++overflow;
            } else {
                ++latency_us[static_cast<std::size_t>(micros)];
            }
        }
        void report() noexcept {
            const auto percentile = [&](std::uint64_t fraction) {
                if (count == 0)
                    return std::uint64_t{0};
                const auto rank = (count * fraction + 99) / 100;
                std::uint64_t cumulative = 0;
                for (std::size_t bucket = 0; bucket < latency_us.size(); ++bucket) {
                    cumulative += latency_us[bucket];
                    if (cumulative >= rank)
                        return static_cast<std::uint64_t>(bucket);
                }
                if (cumulative + overflow >= rank)
                    return static_cast<std::uint64_t>(latency_us.size());
                return static_cast<std::uint64_t>(latency_us.size());
            };
            std::fprintf(
                stderr,
                "[VJ_HTTP_PROFILE] owner=component-http-transport count=%llu "
                "request_span_p50_ms=%.3f request_span_p95_ms=%.3f request_span_p99_ms=%.3f "
                "request_span_overflow_count=%llu\n",
                static_cast<unsigned long long>(count),
                static_cast<double>(percentile(50)) / 1000.0,
                static_cast<double>(percentile(95)) / 1000.0,
                static_cast<double>(percentile(99)) / 1000.0,
                static_cast<unsigned long long>(overflow));

            if (trailing_count != 0) {
                std::sort(
                    trailing_latency_us.begin(),
                    trailing_latency_us.begin() + static_cast<std::ptrdiff_t>(trailing_count));
                const auto trailing_percentile = [&](std::uint64_t fraction) {
                    const auto rank = (trailing_count * fraction + 99) / 100;
                    return trailing_latency_us[static_cast<std::size_t>(rank - 1)];
                };
                std::fprintf(stderr,
                             "[VJ_HTTP_PROFILE] owner=component-http-transport "
                             "window_capacity=%llu window_count=%llu "
                             "request_span_window_p50_ms=%.3f "
                             "request_span_window_p95_ms=%.3f "
                             "request_span_window_p99_ms=%.3f\n",
                             static_cast<unsigned long long>(trailing_latency_us.size()),
                             static_cast<unsigned long long>(trailing_count),
                             static_cast<double>(trailing_percentile(50)) / 1000.0,
                             static_cast<double>(trailing_percentile(95)) / 1000.0,
                             static_cast<double>(trailing_percentile(99)) / 1000.0);
            }
            const auto first_sample = request_sample_count == request_samples.size()
                                          ? request_sample_next
                                          : std::size_t{0};
            for (std::size_t offset = 0; offset < request_sample_count; ++offset) {
                const auto& sample =
                    request_samples[(first_sample + offset) % request_samples.size()];
                std::fprintf(stderr,
                             "[VJ_HTTP_PROFILE] owner=component-http-transport transport_id=%llu "
                             "request_id_hash=%016llx owner_id=%llu received_us=%llu "
                             "request_span_us=%llu admission_us=%llu handler_response_us=%llu "
                             "response_write_us=%llu thread_key=%llu\n",
                             static_cast<unsigned long long>(sample.transport_id),
                             static_cast<unsigned long long>(sample.request_id_hash),
                             static_cast<unsigned long long>(owner_id),
                             static_cast<unsigned long long>(sample.received_us),
                             static_cast<unsigned long long>(sample.elapsed_us),
                             static_cast<unsigned long long>(sample.admission_us),
                             static_cast<unsigned long long>(sample.handler_response_us),
                             static_cast<unsigned long long>(sample.response_write_us),
                             static_cast<unsigned long long>(
                                 std::hash<std::thread::id>{}(std::this_thread::get_id())));
            }
        }
    };
    std::unique_ptr<Profile> profile;
    struct Connection {
        std::uint64_t id;
        uWS::HttpResponse<false>* response;
        HttpTransportRequest request;
        HttpTransportText output;
        std::unique_ptr<std::ifstream> file;
        std::size_t file_length = 0;
        std::uint64_t profile_request_id_hash = 0;
        std::chrono::steady_clock::time_point started{};
        std::chrono::steady_clock::time_point dispatched_at{};
        std::chrono::steady_clock::time_point response_ready_at{};
        bool head = false;
        bool dispatched = false;
        bool writing = false;
        bool response_completed = false;
        bool profile_recorded = false;
    };
    std::thread::id owner = std::this_thread::get_id();
    std::unique_ptr<uWS::App> app;
    HostLoop* loop = nullptr;
    us_listen_socket_t* listener = nullptr;
    std::function<void()> drain_complete;
    bool draining = false;
    bool drain_queued = false;
    RequestCallback request_callback;
    AbortCallback abort_callback;
    std::unordered_map<std::uint64_t, std::shared_ptr<Connection>> connections;
    std::unordered_set<uWS::HttpResponse<false>*> sockets;
    std::uint64_t next = 1;
    std::size_t limit = 0;
    unsigned bound_port = 0;
    bool stopping = false;
    bool listening = false;

    void check_owner() const {
        if (owner != std::this_thread::get_id())
            throw std::logic_error("HTTP transport accessed from another thread");
    }
    void notify_abort(std::uint64_t id) noexcept {
        try {
            if (abort_callback)
                abort_callback(id);
        } catch (...) {
        }
    }
    void finish_drain() noexcept {
        if (!draining || stopping || drain_queued || !connections.empty())
            return;
        // Persistent loop registration owns callback storage. Socket callbacks
        // only publish state and wake; no allocation or exception crosses C.
        drain_queued = true;
        loop->wake();
    }
    void complete_drain() {
        if (!draining || stopping || !connections.empty())
            return;
        // The loop invokes persistent sources after socket callbacks uncork.
        // Native open/close filters establish the lifetime of every pointer.
        for (auto* socket : sockets)
            if (socket->pendingOutputBytes() != 0)
                return;
        stopping = true;
        app->close();
        auto completed = std::move(drain_complete);
        if (completed)
            completed();
    }
    void discard(const std::shared_ptr<Connection>& connection) {
        if (connection->response_completed && !connection->profile_recorded) {
            connection->profile_recorded = true;
            if (vj::runtime::startup_trace_process_enabled())
                vj::runtime::startup_trace_process_metric("cpp.http.transport.write-completed",
                                                          connection->id);
            if (profile) {
                const auto completed_at = std::chrono::steady_clock::now();
                profile->record(connection->id, connection->profile_request_id_hash,
                                connection->started,
                                completed_at - connection->started,
                                connection->dispatched_at - connection->started,
                                connection->response_ready_at - connection->dispatched_at,
                                completed_at - connection->response_ready_at);
            }
        }
        connection->response = nullptr;
        connection->file.reset();
        connections.erase(connection->id);
        finish_drain();
    }
    bool write(const std::shared_ptr<Connection>& connection, std::uint64_t offset) {
        if (!connection->response)
            return false;
        if (connection->file)
            return write_file(connection, offset);
        if (offset > connection->output.view().size()) {
            connection->response->close();
            return false;
        }
        const auto [accepted, complete] = connection->response->tryEnd(
            connection->output.view().substr(static_cast<std::size_t>(offset)),
            connection->output.view().size());
        if (complete) {
            connection->response_completed = true;
            discard(connection);
        }
        return accepted;
    }
    bool write_file(const std::shared_ptr<Connection>& connection, std::uint64_t offset) {
        if (offset > connection->file_length) {
            connection->response->close();
            return false;
        }
        std::array<char, 65536> chunk;
        auto& file = *connection->file;
        file.seekg(static_cast<std::streamoff>(offset));
        for (;;) {
            const auto size =
                std::min(chunk.size(), connection->file_length - static_cast<std::size_t>(offset));
            if (!file ||
                (size != 0 && !file.read(chunk.data(), static_cast<std::streamsize>(size)))) {
                connection->response->close();
                return false;
            }
            const auto [accepted, complete] = connection->response->tryEnd(
                std::string_view(chunk.data(), size), connection->file_length);
            if (complete) {
                connection->response_completed = true;
                discard(connection);
                return accepted;
            }
            if (!accepted)
                return false;
            offset += size;
        }
    }
    void dispatch(const std::shared_ptr<Connection>& connection) {
        if (!connection->response || stopping || connection->dispatched)
            return;
        connection->dispatched = true;
        if (profile)
            connection->dispatched_at = std::chrono::steady_clock::now();
        try {
            request_callback(connection->id, std::move(connection->request));
        } catch (...) {
            // No exception may unwind through the socket event loop.
            connection->dispatched = false;
            if (connection->response)
                connection->response->close();
        }
    }
};
HttpTransport::HttpTransport(HostLoop& loop, RequestCallback request, AbortCallback aborted)
    : loop_(loop) {
    loop_.check_owner();
    if (!request)
        throw std::invalid_argument("HTTP transport requires a request callback");
    auto impl = std::make_shared<Impl>();
    impl->loop = &loop_;
    impl->request_callback = std::move(request);
    impl->abort_callback = std::move(aborted);
    impl->app = std::make_unique<uWS::App>();
    // Keep implementation-specific server markers out of the public response.
    impl->app->getLoop()->setSilent(true);
    impl_ = std::move(impl);
    auto* owner = impl_.get();
    if (const char* value = std::getenv("VJ_HTTP_PROFILE");
        value && value[0] != '\0' && value[0] != '0') {
        owner->profile =
            std::make_unique<Impl::Profile>(Impl::profile_window_capacity_from_environment());
    }
    owner->app->filter([owner](auto* socket, int change) {
        if (change < 0) {
            owner->sockets.erase(socket);
            owner->finish_drain();
        } else {
            try {
                owner->sockets.insert(socket);
            } catch (...) {
                socket->close();
            }
        }
    });
    owner->app->any("/*", [owner](auto* response, auto* request) {
        std::shared_ptr<Impl::Connection> connection;
        try {
            if (owner->stopping || owner->draining ||
                owner->next == std::numeric_limits<std::uint64_t>::max()) {
                response->writeStatus("503 Service Unavailable")->end("", true);
                return;
            }
            const auto request_target = parse_http_request_target(request->getFullUrl());
            if (!request_target) {
                response->writeStatus("400 Bad Request")
                    ->writeHeader("Connection", "close")
                    ->end("invalid request target", true);
                return;
            }
            const auto framing_error = validate_http_request_framing(*request);
            if (framing_error != HttpRequestFramingError::none) {
                response->writeStatus("400 Bad Request")
                    ->writeHeader("Connection", "close")
                    ->end("invalid request framing", true);
                return;
            }
            bool coding_seen = false, unsupported_coding = false;
            for (const auto& [name, value] : *request) {
                if (name != "content-encoding")
                    continue;
                if (coding_seen || !identity_content_coding(value))
                    unsupported_coding = true;
                coding_seen = true;
            }
            if (unsupported_coding) {
                constexpr std::string_view body = "unsupported content encoding";
                response->writeStatus("415 Unsupported Media Type")
                    ->writeHeader("Accept-Encoding", "identity")
                    ->writeHeader("Content-Type", "text/plain; charset=utf-8")
                    ->writeHeader("Connection", "close");
                if (request->getCaseSensitiveMethod() == "HEAD")
                    finish_bodyless_response(response, body.size(), true);
                else
                    response->end(body, true);
                return;
            }
            connection = std::make_shared<Impl::Connection>();
            connection->id = owner->next++;
            connection->response = response;
            if (owner->profile)
                connection->started = std::chrono::steady_clock::now();
            if (vj::runtime::startup_trace_process_enabled())
                vj::runtime::startup_trace_process_metric("cpp.http.transport.request-started",
                                                          connection->id);
            response->onAborted([owner, connection] {
                const auto id = connection->id;
                const bool active = connection->response != nullptr;
                if (vj::runtime::startup_trace_process_enabled())
                    vj::runtime::startup_trace_process_metric("cpp.http.abort.callback", id);
                owner->discard(connection);
                if (active)
                    owner->notify_abort(id);
            });
            connection->head = request->getCaseSensitiveMethod() == "HEAD";
            connection->request.method = request->getCaseSensitiveMethod();
            connection->request.path = request_target->path;
            connection->request.query = request_target->query;
            connection->request.remote_address =
                http_remote_address_text(response->getRemoteAddress());
            for (const auto& [name, value] : *request) {
                if (request_target->absolute_form && name == "host") {
                    connection->request.headers.emplace_back(name, request_target->authority);
                } else {
                    connection->request.headers.emplace_back(name, value);
                }
            }
            std::stable_sort(
                connection->request.headers.begin(), connection->request.headers.end(),
                [](const auto& left, const auto& right) { return left.first < right.first; });
            owner->connections.emplace(connection->id, connection);
            response->onData([owner, connection](std::string_view bytes, bool last) {
                if (!connection->response || connection->dispatched)
                    return;
                if (bytes.size() > owner->limit - connection->request.body.size()) {
                    connection->response->writeStatus("413 Payload Too Large");
                    if (connection->head)
                        finish_bodyless_response(connection->response, 27, true);
                    else
                        connection->response->end("request body limit exceeded", true);
                    owner->discard(connection);
                    return;
                }
                try {
                    connection->request.body.append(bytes);
                    if (last)
                        owner->dispatch(connection);
                } catch (...) {
                    if (connection->response)
                        connection->response->close();
                }
            });
            // uWS does not reliably emit the terminal onData callback for a
            // request whose framing declares no body. Dispatch it at the
            // header boundary; the dispatched guard keeps framed requests
            // and parser callbacks from submitting the same connection twice.
            if (request->getHeader("content-length").empty() &&
                request->getHeader("transfer-encoding").empty()) {
                owner->dispatch(connection);
            }
        } catch (...) {
            if (connection && connection->response)
                connection->response->close();
            else
                response->writeStatus("500 Internal Server Error")->end();
        }
    });
    loop_.attach_service();
    try {
        loop_.watch(impl_.get(), [owner] { owner->complete_drain(); });
    } catch (...) {
        loop_.detach_service();
        throw;
    }
}
struct HttpTransport::Reactor : std::enable_shared_from_this<Reactor> {
    struct Request { std::uint64_t id; HttpTransportRequest value; };
    struct Abort { std::uint64_t id; };
    struct Response { std::uint64_t id; HttpTransportResponse value; };
    using Completion = std::function<void()>;
    using Inbound = std::variant<Request, Abort, Completion>;
    struct ForceClose { Completion completed; };
    using Outbound = std::variant<Response, Completion, ForceClose>;
    static constexpr std::size_t mailbox_capacity = 65536;

    RequestCallback request;
    AbortCallback aborted;
    std::vector<Inbound> inbound, inbound_batch;
    std::vector<Outbound> outbound, outbound_batch;
    HostLoop& worker;
    std::mutex mutex;
    HostLoop* loop = nullptr;
    std::string failure;
    unsigned port = 0;
    bool active = true;
    std::atomic<bool> stopping{false};
    std::thread thread;

    Reactor(HostLoop& owner, RequestCallback request, AbortCallback aborted)
        : request(std::move(request)), aborted(std::move(aborted)), worker(owner) {}

    ~Reactor() {
        stop();
        if (thread.joinable()) thread.join();
    }

    void stop() {
        std::lock_guard lock(mutex);
        stopping.store(true, std::memory_order_relaxed);
        if (loop) loop->wake();
    }

    void report_failure(std::string message) {
        {
            std::lock_guard lock(mutex);
            failure = std::move(message);
        }
        worker.wake();
    }

    void send_to_worker(Inbound message) {
        std::lock_guard lock(mutex);
        if (inbound.size() == mailbox_capacity)
            throw std::length_error("HTTP worker mailbox is full");
        const bool notify = inbound.empty();
        inbound.push_back(std::move(message));
        if (!notify) return;
        try {
            // Keep the mailbox drain in the callback phase, before the checked
            // coordinator pumps the newly admitted requests.
            worker.post([weak = weak_from_this()] {
                if (auto state = weak.lock()) state->receive_on_worker();
            });
        } catch (...) {
            inbound.pop_back();
            throw;
        }
    }

    void receive_on_worker() {
        {
            std::lock_guard lock(mutex);
            inbound.swap(inbound_batch);
        }
        struct Clear {
            std::vector<Inbound>& batch;
            ~Clear() { batch.clear(); }
        } clear{inbound_batch};
        for (auto& message : inbound_batch) {
            if (!active) break;
            if (auto* input = std::get_if<Request>(&message))
                request(input->id, std::move(input->value));
            else if (auto* abort = std::get_if<Abort>(&message))
                aborted(abort->id);
            else
                std::get<Completion>(message)();
        }
    }

    bool send_to_reactor(Outbound message, std::string& error) {
        std::lock_guard lock(mutex);
        if (!loop || !active) {
            error = "HTTP reactor is closed";
            return false;
        }
        if (outbound.size() == mailbox_capacity) {
            error = "HTTP reactor mailbox is full";
            return false;
        }
        const bool notify = outbound.empty();
        try {
            outbound.push_back(std::move(message));
        } catch (const std::exception& failure) {
            error = failure.what();
            return false;
        }
        if (notify) loop->wake();
        return true;
    }

    void receive_on_reactor(HttpTransport& target) {
        {
            std::lock_guard lock(mutex);
            outbound.swap(outbound_batch);
        }
        try {
            for (auto& message : outbound_batch) {
                if (auto* response = std::get_if<Response>(&message)) {
                    std::string detail;
                    // A disconnect can retire the socket before its response arrives.
                    (void)target.respond(response->id, std::move(response->value), detail);
                } else {
                    auto completed = std::holds_alternative<Completion>(message)
                        ? std::move(std::get<Completion>(message))
                        : std::move(std::get<ForceClose>(message).completed);
                    auto notify = [this, completed = std::move(completed)]() mutable {
                        try { send_to_worker(std::move(completed)); }
                        catch (const std::exception& exception) { report_failure(exception.what()); }
                    };
                    if (std::holds_alternative<Completion>(message)) target.drain(std::move(notify));
                    else target.force_close(std::move(notify));
                }
            }
        } catch (const std::exception& exception) {
            report_failure(exception.what());
            target.close();
        }
        outbound_batch.clear();
    }
};

HttpTransport::HttpTransport(HostLoop& loop) : loop_(loop) {}

std::unique_ptr<HttpTransport> HttpTransport::listen_on_reactor(
    HostLoop& loop, RequestCallback request, AbortCallback aborted,
    std::function<void(std::string)> failure, const std::string& host,
    unsigned port, std::size_t body_limit, std::string& error) {
    auto owner = std::unique_ptr<HttpTransport>(new HttpTransport(loop));
    auto reactor = std::make_shared<Reactor>(loop, std::move(request), std::move(aborted));
    std::promise<unsigned> ready;
    auto opened = ready.get_future();
    auto* state = reactor.get();
    reactor->thread = std::thread(
        [state, ready = std::move(ready), host, port, body_limit]() mutable {
            bool published = false;
            try {
                HostLoop reactor_loop;
                HttpTransport transport(reactor_loop,
                    [state](auto id, auto input) {
                        state->send_to_worker(Reactor::Request{id, std::move(input)});
                    },
                    [state](auto id) {
                        try {
                            state->send_to_worker(Reactor::Abort{id});
                        } catch (const std::exception& failure) {
                            state->report_failure(failure.what());
                        }
                    });
                std::string error;
                if (!transport.listen(host, port, body_limit, error))
                    throw std::runtime_error(error);
                reactor_loop.watch(state, [&] {
                    if (state->stopping.load(std::memory_order_relaxed)) transport.close();
                    else state->receive_on_reactor(transport);
                });
                struct Detach {
                    Reactor& state;
                    HostLoop& loop;
                    ~Detach() {
                        std::lock_guard lock(state.mutex);
                        state.loop = nullptr;
                        loop.unwatch(&state);
                    }
                } detach{*state, reactor_loop};
                {
                    std::lock_guard lock(state->mutex);
                    state->loop = &reactor_loop;
                }
                ready.set_value(transport.port());
                published = true;
                reactor_loop.run();
            } catch (...) {
                if (!published) {
                    ready.set_exception(std::current_exception());
                } else {
                    try {
                        throw;
                    } catch (const std::exception& failure) {
                        state->report_failure(failure.what());
                    } catch (...) {
                        state->report_failure("HTTP reactor failed");
                    }
                }
            }
        });
    try {
        reactor->port = opened.get();
        loop.watch(state, [state, failure = std::move(failure)] {
            std::string error;
            {
                std::lock_guard lock(state->mutex);
                error = std::exchange(state->failure, {});
            }
            if (!error.empty() && state->active) failure(std::move(error));
        });
    } catch (const std::exception& failure) {
        error = failure.what();
        return {};
    }
    owner->reactor_ = std::move(reactor);
    return owner;
}

HttpTransport::~HttpTransport() {
    if (reactor_) {
        close();
        reactor_->thread.join();
        loop_.unwatch(reactor_.get());
        return;
    }

    if (!impl_)
        return;
    // Owners must be destroyed on the thread that runs their callbacks.
    if (impl_->owner != std::this_thread::get_id())
        std::terminate();
    loop_.unwatch(impl_.get());
    impl_->stopping = true;
    impl_->app->close();
    impl_->connections.clear();
    impl_->app.reset();
    if (impl_->profile)
        impl_->profile->report();
    impl_.reset();
    loop_.detach_service();
}
bool HttpTransport::listen(const std::string& host, unsigned port, std::size_t body_limit,
                           std::string& error) {
    return listen(host, port, body_limit, error, false);
}
bool HttpTransport::listen_exclusive(const std::string& host, unsigned port,
                                     std::size_t body_limit, std::string& error) {
    return listen(host, port, body_limit, error, true);
}
bool HttpTransport::listen(const std::string& host, unsigned port, std::size_t body_limit,
                           std::string& error, bool exclusive_port) {
    impl_->check_owner();
    error.clear();
    if (impl_->listening || impl_->draining || impl_->stopping || port > 65535 ||
        host.find('\0') != std::string::npos) {
        error = "HTTP listen configuration or lifecycle is invalid";
        return false;
    }
    if (!valid_http_request_body_limit(body_limit)) {
        error = "HTTP maxRequestBodyBytes must be in the range 1..67108864";
        return false;
    }
    impl_->limit = body_limit;
    impl_->app->listen(host, static_cast<int>(port),
                       exclusive_port ? LIBUS_LISTEN_EXCLUSIVE_PORT : 0, [this](auto* socket) {
        if (socket) {
            impl_->listener = socket;
            impl_->bound_port = static_cast<unsigned>(
                us_socket_local_port(0, reinterpret_cast<us_socket_t*>(socket)));
            impl_->listening = true;
        }
    });
    if (!impl_->listening)
        error = "HTTP listener bind failed (host=" + host + ", port=" +
            std::to_string(port) + ", errno=" + std::to_string(errno) + ")";
    else
        vj::runtime::startup_trace_process_event("listener.ready", 0.0);
    return impl_->listening;
}
#ifndef _WIN32
bool HttpTransport::open_for_handoff(std::size_t body_limit, std::string& error) {
    impl_->check_owner();
    error.clear();
    if (impl_->listening || impl_->draining || impl_->stopping ||
        !valid_http_request_body_limit(body_limit)) {
        error = "HTTP handoff configuration or lifecycle is invalid";
        return false;
    }
    impl_->limit = body_limit;
    impl_->listening = true;
    return true;
}
bool HttpTransport::adopt_connection(int descriptor, std::string& error) {
    return adopt_connection(descriptor, error, false);
}
bool HttpTransport::adopt_configured_connection(int descriptor, std::string& error) {
    return adopt_connection(descriptor, error, true);
}
bool HttpTransport::adopt_connection(int descriptor, std::string& error, bool configured) {
    impl_->check_owner();
    error.clear();
    if (!impl_->listening || impl_->listener || impl_->draining || impl_->stopping) {
        error = "HTTP connection handoff requires an open transport without a listener";
        return false;
    }
    if (!configured) {
        const int status = fcntl(descriptor, F_GETFL);
        if (status < 0 || fcntl(descriptor, F_SETFL, status | O_NONBLOCK) < 0 ||
            fcntl(descriptor, F_SETFD, FD_CLOEXEC) < 0) {
            error = "HTTP handed-off socket descriptor setup failed";
            return false;
        }
#ifdef SO_NOSIGPIPE
        const int enabled = 1;
        if (setsockopt(descriptor, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled)) != 0) {
            error = "HTTP handed-off socket signal suppression setup failed";
            return false;
        }
#endif
    }
    impl_->app->adoptSocket(descriptor);
    return true;
}
#endif
unsigned HttpTransport::port() const noexcept {
    if (reactor_) return reactor_->port;
    return impl_->bound_port;
}
void HttpTransport::run() {
    impl_->check_owner();
    loop_.run();
}
bool HttpTransport::respond(std::uint64_t id, HttpTransportResponse response, std::string& error) {
    if (reactor_) {
        return reactor_->send_to_reactor(Reactor::Response{id, std::move(response)}, error);
    }
    impl_->check_owner();
    error.clear();
    const auto found = impl_->connections.find(id);
    if (found == impl_->connections.end() || !found->second->dispatched || found->second->writing ||
        impl_->stopping) {
        error = "HTTP response refers to an absent or completed request";
        return false;
    }
    auto connection = found->second;
    const auto reject_application_response = [&](const char* reason) {
        std::fprintf(stderr, "[http-transport] invalid application response (%s); sending 500\n",
                     reason);
        response = HttpTransportResponse{
            500, {{"content-type", "application/json"}}, "{\"error\":\"internal_error\"}"};
        error.clear();
    };
    if (response.status < 200 || response.status > 599)
        reject_application_response("status");
    const auto header_validation = validate_http_response_headers(response.headers);
    if (!header_validation.valid) {
        reject_application_response("headers");
    }
    if (vj::runtime::startup_trace_process_enabled())
        vj::runtime::startup_trace_process_metric("cpp.http.response.ready", id);
    if (impl_->profile)
        connection->response_ready_at = std::chrono::steady_clock::now();
    if (impl_->profile) {
        for (const auto& [header_name, value] : response.headers) {
            const auto name=header_name.view();
            if (name.size() != 12)
                continue;
            constexpr std::string_view request_id_header = "x-request-id";
            bool matches = true;
            for (std::size_t index = 0; index < request_id_header.size(); ++index) {
                const auto ch = static_cast<unsigned char>(name[index]);
                const auto lowered = ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch;
                if (lowered != static_cast<unsigned char>(request_id_header[index])) {
                    matches = false;
                    break;
                }
            }
            if (matches) {
                connection->profile_request_id_hash = profile_request_id_hash(value);
                break;
            }
        }
    }
    const bool response_content_suppressed =
        http_response_body_policy(response.status, connection->head, 0).suppress_body;
    if (!response.file_path.empty()) {
        if (!response.body.view().empty() || response.file_path.find('\0') != std::string::npos) {
            reject_application_response("file-shape");
        }
        if (!response.file_path.empty()) {
            std::error_code file_error;
            const std::filesystem::path path(response.file_path);
            const bool regular_file = std::filesystem::is_regular_file(path, file_error);
            if (file_error && file_error != std::errc::no_such_file_or_directory &&
                file_error != std::errc::permission_denied) {
                // Match Rust: expected absence/inaccessibility is a 404, but
                // an unexpected filesystem failure is an internal error.
                reject_application_response("file-inspection");
            } else if (regular_file) {
                errno = 0;
                auto file = std::make_unique<std::ifstream>(path, std::ios::binary | std::ios::ate);
                if (!file->is_open()) {
                    const int open_error = errno;
                    const bool expected_open_failure = open_error == ENOENT ||
                                                       open_error == EACCES ||
                                                       open_error == EPERM;
                    if (!expected_open_failure) {
                        std::error_code status_error;
                        const auto status = std::filesystem::status(path, status_error);
                        const bool unavailable =
                            (!status_error && (!std::filesystem::exists(status) ||
                                               !std::filesystem::is_regular_file(status))) ||
                            status_error == std::errc::no_such_file_or_directory ||
                            status_error == std::errc::permission_denied;
                        if (!unavailable)
                            reject_application_response("file-open");
                    }
                } else {
                    const auto length = file->tellg();
                    if (length < 0 || static_cast<std::uintmax_t>(length) > SIZE_MAX ||
                        !file->seekg(0)) {
                        reject_application_response("file-inspection");
                    } else {
                        // A response that sends no content must not consume a one-shot file.
                        if (response.remove_file_after_open && !response_content_suppressed &&
                            !std::filesystem::remove(path, file_error)) {
                            reject_application_response("file-cleanup");
                        } else {
                            connection->file_length = static_cast<std::size_t>(length);
                            connection->file = std::move(file);
                        }
                    }
                }
            }
            if (response.file_path.empty()) {
                connection->file.reset();
                connection->file_length = 0;
            } else if (!connection->file) {
                response.status = 404;
                response.headers = {{"content-type", "text/plain; charset=utf-8"}};
                response.body = "not found";
            }
        }
    }
    connection->output = std::move(response.body);
    connection->writing = true;
    const auto policy = http_response_body_policy(
        response.status, connection->head,
        connection->file ? connection->file_length : connection->output.view().size());
    connection->response->cork([&] {
        const auto status_line = std::to_string(response.status) + " ";
        connection->response->writeStatus(status_line);
        for (const auto& [name, value] : response.headers) {
            connection->response->writeHeader(name, value);
        }
        if (policy.suppress_body) {
            finish_bodyless_response(connection->response, policy.content_length);
            return;
        }
        connection->response->onWritable([owner = impl_.get(), connection](std::uint64_t offset) {
            return owner->write(connection, offset);
        });
        impl_->write(connection, 0);
    });
    if (policy.suppress_body) {
        connection->response_completed = true;
        impl_->discard(connection);
        return true;
    }
    return true;
}
void HttpTransport::drain(std::function<void()> completed) {
    if (reactor_) {
        std::string error;
        if (!reactor_->send_to_reactor(std::move(completed), error))
            throw std::runtime_error(error);
        return;
    }
    impl_->check_owner();
    if (impl_->draining)
        return;
    if (impl_->stopping || !impl_->listening || !completed)
        throw std::logic_error("HTTP drain requires an open listener and completion callback");
    impl_->drain_complete = std::move(completed);
    impl_->draining = true;
    if (impl_->listener) {
        us_listen_socket_close(0, impl_->listener);
        impl_->listener = nullptr;
    }
    impl_->listening = false;
    impl_->finish_drain();
}
void HttpTransport::force_close(std::function<void()> completed) {
    if (!completed) throw std::invalid_argument("HTTP forced close requires completion");
    if (reactor_) {
        std::string error;
        if (!reactor_->send_to_reactor(Reactor::ForceClose{std::move(completed)}, error))
            throw std::runtime_error(error);
        return;
    }
    impl_->check_owner();
    if (impl_->stopping) { completed(); return; }
    impl_->stopping = true;
    impl_->drain_complete = {};
    loop_.post([owner = impl_, completed = std::move(completed)]() mutable {
        owner->app->close();
        owner->connections.clear();
        owner->listening = false;
        completed();
    });
}
void HttpTransport::close() {
    if (reactor_) {
        reactor_->active = false;
        reactor_->stop();
        return;
    }
    impl_->check_owner();
    if (impl_->stopping)
        return;
    // Closing sockets can synchronously invoke abort callbacks and reenter close.
    impl_->stopping = true;
    // Defer socket closure until the current callback's corked response has
    // flushed. The owner drains this callback before destroying the loop.
    try {
        loop_.post([weak = std::weak_ptr<Impl>(impl_)] {
            if (auto owner = weak.lock()) {
                owner->app->close();
                owner->connections.clear();
                owner->listening = false;
            }
        });
    } catch (...) {
        // Failure shutdown must still release sockets when defer cannot allocate.
        impl_->app->close();
        impl_->connections.clear();
        impl_->listening = false;
    }
}
}  // namespace vj::engine::cpp
