#include "vj/http_transport.hpp"
#include "vj/http_status_message.hpp"
#include "vj/http_request_body_limit.hpp"
#include "vj/http_request_framing.hpp"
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
#include <ctime>
#include <deque>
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
#include <vector>
#ifndef _WIN32
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/tcp.h>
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
struct FileSlice {
    std::size_t start = 0;
    std::size_t length = 0;
};

std::optional<FileSlice> parseFileContentRange(std::string_view value,
                                              std::size_t fileLength) noexcept {
    const auto first = value.find_first_not_of(" \t");
    if (first == std::string_view::npos)
        return std::nullopt;
    value = value.substr(first, value.find_last_not_of(" \t") - first + 1);
    if (value.size() < 6 || !http_response_header_name_is(value.substr(0, 5), "bytes") ||
        value[5] != ' ')
        return std::nullopt;
    value.remove_prefix(6);
    auto cursor = value.data();
    const auto limit = cursor + value.size();
    const auto readNumber = [&](std::size_t& number, char separator) {
        const auto result = std::from_chars(cursor, limit, number);
        if (result.ec != std::errc{})
            return false;
        cursor = result.ptr;
        if (!separator)
            return cursor == limit;
        return cursor != limit && *cursor++ == separator;
    };
    std::size_t start = 0;
    std::size_t end = 0;
    std::size_t total = 0;
    if (!readNumber(start, '-') || !readNumber(end, '/') || !readNumber(total, '\0') ||
        total != fileLength || start > end || end >= total)
        return std::nullopt;
    return FileSlice{start, end - start + 1};
}

bool connectionRequestsClose(std::string_view value) {
    while (!value.empty()) {
        const auto comma = value.find(',');
        const auto token = value.substr(0, comma);
        const auto start = token.find_first_not_of(" \t");
        if (start != std::string_view::npos &&
            http_response_header_name_is(token.substr(start, token.find_last_not_of(" \t") - start + 1), "close"))
            return true;
        if (comma == std::string_view::npos) break;
        value.remove_prefix(comma + 1);
    }
    return false;
}

bool requestRequestsClose(const HttpTransportRequest& request) {
    return request.close_after_response || request.http_version == "1.0";
}

std::string current_http_date() {
    const auto now = std::time(nullptr);
    std::tm utc{};
#if defined(_WIN32)
    if (gmtime_s(&utc, &now) != 0)
        return {};
#else
    if (!gmtime_r(&now, &utc))
        return {};
#endif
    std::array<char, 30> buffer{};
    const auto length = std::strftime(buffer.data(), buffer.size(),
        "%a, %d %b %Y %H:%M:%S GMT", &utc);
    return length == 29 ? std::string(buffer.data(), length) : std::string();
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

void HttpTransportRequestBodyStream::receive(std::string_view bytes, bool last) {
    {
        std::lock_guard lock(mutex_);
        if (complete_ || aborted_) return;
        if (!bytes.empty()) chunks_.emplace_back(bytes);
        complete_ = last;
        waiting_for_input_ = false;
    }
    if (wake_) wake_();
}

void HttpTransportRequestBodyStream::abort(std::shared_ptr<NativeResource> rejection_value) noexcept {
    {
        std::lock_guard lock(mutex_);
        if (complete_) return;
        if (aborted_) {
            if (!rejection_value_ && rejection_value)
                rejection_value_ = std::move(rejection_value);
            return;
        }
        rejection_value_ = std::move(rejection_value);
        aborted_ = true;
        waiting_for_input_ = false;
    }
    try {
        if (wake_) wake_();
    } catch (...) {
    }
}

HttpTransportRequestBodyStream::ReadState HttpTransportRequestBodyStream::read(
    std::string& bytes, std::string& reason,
    std::shared_ptr<NativeResource>* rejection_value) {
    bool notify_input_demand = false;
    {
        std::lock_guard lock(mutex_);
        if (!chunks_.empty()) {
            bytes = std::move(chunks_.front());
            chunks_.pop_front();
            waiting_for_input_ = false;
            return ReadState::Chunk;
        }
        if (aborted_) {
            waiting_for_input_ = false;
            if (rejection_value) *rejection_value = rejection_value_;
            if (!rejection_value_) reason = "HTTP request was aborted";
            return ReadState::Aborted;
        }
        if (complete_) {
            waiting_for_input_ = false;
            return ReadState::End;
        }
        notify_input_demand = !waiting_for_input_;
        waiting_for_input_ = true;
    }
    if (notify_input_demand && input_demand_) input_demand_();
    return ReadState::Pending;
}

bool HttpTransportRequestBodyStream::has_buffered_data() const {
    std::lock_guard lock(mutex_);
    return !chunks_.empty();
}

bool HttpTransportRequestBodyStream::needs_input() const {
    std::lock_guard lock(mutex_);
    return waiting_for_input_ && chunks_.empty() && !complete_ && !aborted_;
}

bool HttpTransportRequestBodyStream::set_trailers(
    const std::vector<std::pair<std::string, std::string>>& trailers) noexcept {
    try {
        std::lock_guard lock(mutex_);
        trailers_ = trailers;
        return true;
    } catch (...) {
        return false;
    }
}

std::vector<std::pair<std::string, std::string>>
HttpTransportRequestBodyStream::trailers() const {
    std::lock_guard lock(mutex_);
    return trailers_;
}

struct HttpTransport::Impl : std::enable_shared_from_this<Impl> {
    using Socket = uWS::HttpResponse<false>;
    using Clock = std::chrono::steady_clock;
    enum class Phase { Headers, Body, Processing, Idle };
    enum class SocketOutput { Open, Ending, Closing, Finished };
    struct SocketState {
        Impl* owner;
        Socket* socket;
        std::uint64_t id;
        us_timer_t* timer = nullptr;
        Phase phase = Phase::Headers;
        SocketOutput output = SocketOutput::Open;
        std::size_t queued_write_bytes = 0;
        bool need_drain = false;
        bool capture_data = false;
        bool parse_http = true;
        bool data_pending = false;
        Clock::time_point started = Clock::now();
        Clock::time_point activity = started;
        std::uint64_t idle_ms = 0;
        bool timeout_set = false;
        bool keep_alive_timer = false;
        bool timeout_listener = false;
        bool paused = false;
        bool opening = false;
        bool timeout_fired = false;
        bool response_started = false;
        SocketState(Impl* owner, Socket* socket, std::uint64_t id)
            : owner(owner), socket(socket), id(id) {}
    };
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
    struct Stream {
        ResponseCompletion completed;
        FileCompletion fileCompleted;
        std::vector<HttpTransport::InformationCompletion> informationCompletions;
        std::vector<std::function<void(bool)>> drainCompletions;
        std::deque<HttpTransportText> chunks;
        std::string trailer_wire;
        std::size_t chunkOffset = 0;
        std::size_t submittedBytes = 0;
        std::optional<std::size_t> fixedLength;
        std::optional<std::size_t> bodylessLength;
        bool headersSent = false;
        bool suppressBody = false;
        bool ending = false;
        bool waitingWritable = false;
    };
    struct Connection {
        std::uint64_t id;
        uWS::HttpResponse<false>* response;
        HttpTransportRequest request;
        std::shared_ptr<HttpTransportRequestBodyStream> request_body_stream;
        HttpTransportText output;
        std::unique_ptr<std::ifstream> file;
        std::unique_ptr<Stream> stream;
        FileSlice fileSlice;
        std::uint64_t profile_request_id_hash = 0;
        std::chrono::steady_clock::time_point started{};
        std::chrono::steady_clock::time_point dispatched_at{};
        std::chrono::steady_clock::time_point response_ready_at{};
        std::size_t received_body_bytes = 0;
        bool head = false;
        bool dispatched = false;
        bool writing = false;
        bool response_completed = false;
        bool profile_recorded = false;
        bool closeAfterResponse = false;
    };
    std::thread::id owner = std::this_thread::get_id();
    std::unique_ptr<uWS::App> app;
    HostLoop* loop = nullptr;
    us_listen_socket_t* listener = nullptr;
    std::function<void()> drain_complete;
    std::function<void()> request_body_wake;
    bool draining = false;
    bool drain_queued = false;
    bool drain_post_handler = false;
    std::size_t pendingStreamCallbacks = 0;
    RequestCallback request_callback;
    AbortCallback abort_callback;
    std::unordered_map<std::uint64_t, std::shared_ptr<Connection>> connections;
    HttpKeepAliveTimeouts keepAlivePolicy;
    std::unordered_map<Socket*, SocketState> sockets;
    std::unordered_map<std::uint64_t, SocketState*> sockets_by_id;
    struct ClosedSocket {
        std::uint64_t timeout;
        std::uint64_t bytes_read;
        std::uint64_t bytes_written;
        SocketOutput output;
        bool reset;
        bool timeout_set;
    };
    std::unordered_map<std::uint64_t, ClosedSocket> closed_sockets;
    std::unordered_map<std::uint64_t, std::deque<std::string>> socket_input;
    std::vector<std::uint64_t> deferred_output;
    bool output_post_handler = false;
    ServerEventCallback server_event;
    std::uint64_t next_socket = 1;
    std::uint64_t timeout_ms = 0;
    Clock::time_point check_epoch = Clock::now();
    std::uint64_t checking_interval_ms = 30000;
    std::uint64_t request_timeout_ms = 0;
    std::uint64_t headers_timeout_ms = 0;
    bool timeout_listener = false;
    bool node_timeouts = false;
    std::uint64_t next = 1;
    std::size_t limit = 0;
    unsigned bound_port = 0;
    std::string bound_address;
    std::string bound_family;
    bool stopping = false;
    bool listening = false;
    bool stream_request_body = false;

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
    void post_stream_callback(std::function<void()> callback) {
        loop->retain_work();
        ++pendingStreamCallbacks;
        try {
            loop->post([owner = shared_from_this(), callback = std::move(callback)] {
                --owner->pendingStreamCallbacks;
                owner->loop->release_work();
                callback();
            });
        } catch (...) {
            --pendingStreamCallbacks;
            loop->release_work();
            throw;
        }
    }
    void complete_drain() {
        if (!draining || stopping || !connections.empty() || pendingStreamCallbacks)
            return;
        // The loop invokes persistent sources after socket callbacks uncork.
        // Native open/close filters establish the lifetime of every pointer.
        for (const auto& [socket, state] : sockets)
            if (socket->pendingOutputBytes() != 0)
                return;
        stopping = true;
        close_socket_timers();
        app->close();
        auto completed = std::move(drain_complete);
        if (completed)
            completed();
    }
    void watch_output() {
        if (!output_post_handler) {
            app->getLoop()->addPostHandler(&deferred_output, [this](auto*) {
                std::erase_if(deferred_output, [this](std::uint64_t pending) {
                    const auto found = sockets_by_id.find(pending);
                    if (found == sockets_by_id.end()) return true;
                    auto& state = *found->second;
                    if (state.socket->pendingOutputBytes()) return false;
                    state.queued_write_bytes = 0;
                    const bool drained = std::exchange(state.need_drain, false);
                    if (state.output == SocketOutput::Ending || state.output == SocketOutput::Closing) {
                        const bool close = state.output == SocketOutput::Closing;
                        state.output = SocketOutput::Finished;
                        // Retain read polling so peer FIN still reaches the end callback.
                        if (!close) {
                            const auto fd = reinterpret_cast<std::intptr_t>(state.socket->getNativeHandle());
                            ::shutdown(static_cast<int>(fd), SHUT_WR);
                        }
                        if (server_event) server_event("finish", pending);
                        if (close) state.socket->close();
                    } else if (drained && server_event) {
                        server_event("drain", pending);
                    }
                    return true;
                });
            });
            output_post_handler = true;
        }
    }
    void destroy_soon(SocketState& state) {
        if (state.output == SocketOutput::Finished) {
            state.socket->close();
            return;
        }
        watch_output();
        if (state.output == SocketOutput::Open && !state.queued_write_bytes)
            deferred_output.push_back(state.id);
        state.output = SocketOutput::Closing;
        loop->wake();
    }
    void close_socket_timers() noexcept {
        for (auto& [socket, state] : sockets)
            if (state.timer) us_timer_close(std::exchange(state.timer, nullptr));
    }
    static Clock::time_point deadline(Clock::time_point start, std::uint64_t milliseconds) {
        const auto max_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::time_point::max() - start).count();
        if (!milliseconds || milliseconds >= static_cast<std::uint64_t>(max_ms))
            return Clock::time_point::max();
        return start + std::chrono::milliseconds(milliseconds);
    }
    Clock::time_point request_deadline(const SocketState& state) const {
        if (state.phase != Phase::Headers && state.phase != Phase::Body)
            return Clock::time_point::max();
        const auto request = deadline(state.started, request_timeout_ms);
        const auto expiry = state.phase == Phase::Headers
            ? std::min(request, deadline(state.started, headers_timeout_ms)) : request;
        if (expiry == Clock::time_point::max()) return expiry;
        // Node checks all HTTP deadlines on a shared cadence. Align socket
        // timers to its ticks without scanning inactive sockets on every tick.
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            expiry - check_epoch).count();
        if (elapsed < 0) return check_epoch;
        const auto tick = static_cast<std::uint64_t>(elapsed) / checking_interval_ms + 1;
        return deadline(check_epoch, tick * checking_interval_ms);
    }
    void schedule(SocketState& state) noexcept {
        const auto idle = state.timeout_fired ? Clock::time_point::max() : deadline(state.activity, state.idle_ms);
        const auto next_deadline = std::min(request_deadline(state), idle);
        if (next_deadline == Clock::time_point::max() || stopping) {
            if (state.timer) us_timer_close(std::exchange(state.timer, nullptr));
            return;
        }
        if (!state.timer) {
            state.timer = us_create_timer(reinterpret_cast<us_loop_t*>(app->getLoop()), 0,
                                          sizeof(SocketState*));
            if (!state.timer) {
                state.socket->close();
                return;
            }
            *static_cast<SocketState**>(us_timer_ext(state.timer)) = &state;
        }
        const auto ms = std::chrono::ceil<std::chrono::milliseconds>(next_deadline - Clock::now());
        us_timer_set(state.timer, socket_expired,
            static_cast<int>(std::clamp<std::int64_t>(ms.count(), 1, std::numeric_limits<int>::max())), 0);
    }
    static void socket_expired(us_timer_t* timer) noexcept {
        auto& state = **static_cast<SocketState**>(us_timer_ext(timer));
        auto* owner = state.owner;
        const auto now = Clock::now();
        if (owner->request_deadline(state) <= now) {
            if (!state.response_started) {
                constexpr std::string_view message =
                    "HTTP/1.1 408 Request Timeout\r\nConnection: close\r\n\r\n";
                auto* socket = reinterpret_cast<us_socket_t*>(state.socket);
                state.socket->writeTerminalError(message);
                us_socket_shutdown(0, socket);
            }
            state.socket->close();
            return;
        }
        if (!state.timeout_fired && deadline(state.activity, state.idle_ms) <= now) {
            if ((!owner->timeout_listener && !state.timeout_listener) || !owner->server_event) {
                state.socket->close();
                return;
            }
            state.timeout_fired = true;
            owner->schedule(state);
            try {
                owner->server_event("timeout", state.id);
            } catch (...) {
                state.socket->close();
            }
            return;
        }
        owner->schedule(state);
    }
    void publish_data(SocketState& state) noexcept {
        if (!std::exchange(state.data_pending, false)) return;
        try {
            server_event("data", state.id);
        } catch (const std::exception& failure) {
            std::fprintf(stderr, "HTTP socket data notification failed: %s\n", failure.what());
        }
    }
    bool data_activity(Socket* socket, std::string_view bytes) noexcept {
        const auto found = sockets.find(socket);
        if (found == sockets.end()) return true;
        auto& state = found->second;
        if (bytes.empty()) { publish_data(state); return true; }
        if (state.capture_data && server_event) {
            try {
                socket_input[state.id].emplace_back(bytes);
                state.data_pending = true;
            } catch (const std::exception& failure) {
                std::fprintf(stderr, "HTTP socket data capture failed: %s\n", failure.what());
            }
        }
        state.activity = Clock::now();
        state.timeout_fired = false;
        if (state.phase == Phase::Idle) {
            state.phase = Phase::Headers;
            // A partial next header refreshes the idle deadline until parsing completes.
            state.started = state.activity;
            state.response_started = false;
        }
        schedule(state);
        if (!state.parse_http) publish_data(state);
        return state.parse_http;
    }
    void request_phase(Socket* socket, Phase phase) noexcept {
        const auto found = sockets.find(socket);
        if (found == sockets.end()) return;
        auto& state = found->second;
        if (state.phase == Phase::Idle) state.started = Clock::now();
        state.phase = phase;
        if (std::exchange(state.keep_alive_timer, false)) state.idle_ms = timeout_ms;
        state.timeout_fired = false;
        schedule(state);
    }
    void response_activity(Socket* socket) noexcept {
        if (!node_timeouts) return;
        const auto found = sockets.find(socket);
        if (found == sockets.end()) return;
        auto& state = found->second;
        state.response_started = true;
        state.activity = Clock::now();
        state.timeout_fired = false;
        if (state.idle_ms) schedule(state);
    }
    void discard(const std::shared_ptr<Connection>& connection) {
        if (connection->response_completed && !connection->closeAfterResponse && !draining) {
            if (auto found = sockets.find(connection->response); found != sockets.end()) {
                auto& state = found->second;
                state.phase = Phase::Idle;
                state.activity = Clock::now();
                state.timeout_fired = false;
                state.keep_alive_timer = keepAlivePolicy.timeout_ms != 0;
                if (state.keep_alive_timer) state.idle_ms = keepAlivePolicy.deadline_ms();
                schedule(state);
            }
        }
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
        if (connection->stream) {
            auto& stream = *connection->stream;
            const bool complete = connection->response_completed;
            notify_information(*connection, false);
            notify_file(*connection, {complete ? HttpTransportFileResult::State::completed
                                              : HttpTransportFileResult::State::aborted,
                                     0, {}, stream.headersSent});
            auto drainCompletions = std::exchange(stream.drainCompletions, {});
            for (auto& callback : drainCompletions)
                post_stream_callback([callback = std::move(callback)] { callback(false); });
            if (auto callback = std::exchange(stream.completed, {})) {
                const auto result = complete ? HttpTransportTerminal::completed
                                             : HttpTransportTerminal::aborted;
                post_stream_callback([callback = std::move(callback), result] { callback(result); });
            }
        }
        finish_drain();
    }
    void notify_file(Connection& connection, HttpTransportFileResult result) {
        if (auto callback = std::exchange(connection.stream->fileCompleted, {})) {
            post_stream_callback([callback = std::move(callback), result = std::move(result)]() mutable {
                callback(std::move(result));
            });
        }
    }
    void notify_information(Connection& connection, bool written) {
        if (!connection.stream || connection.stream->informationCompletions.empty())
            return;
        auto callbacks = std::move(connection.stream->informationCompletions);
        connection.stream->informationCompletions.clear();
        post_stream_callback([callbacks = std::move(callbacks), written]() mutable {
            for (auto& callback : callbacks)
                if (callback) callback(written);
        });
    }
    std::shared_ptr<Connection> find_stream(std::uint64_t id, std::string& error) {
        check_owner();
        error.clear();
        const auto found = connections.find(id);
        if (stopping || found == connections.end() || !found->second->dispatched ||
            !found->second->stream || found->second->stream->ending) {
            error = "HTTP exchange is no longer writable";
            return {};
        }
        return found->second;
    }
    static bool is_transfer_encoding(std::string_view name) {
        return http_response_header_name_is(name, "transfer-encoding");
    }
    bool validate_head(HttpTransportResponseHead& head, bool headRequest, std::string& error) {
        for (auto it = head.headers.begin(); it != head.headers.end(); ++it) {
            if (!http_response_header_name_is(it->first, "content-length"))
                continue;
            auto value = it->second.view();
            const auto start = value.find_first_not_of(" \t");
            if (start != std::string_view::npos)
                value = value.substr(start, value.find_last_not_of(" \t") - start + 1);
            std::size_t length = 0;
            const auto parsed = std::from_chars(value.data(), value.data() + value.size(), length);
            if (head.content_length || parsed.ec != std::errc{} ||
                parsed.ptr != value.data() + value.size()) {
                error = "invalid HTTP Content-Length";
                return false;
            }
            head.content_length = length;
            break;
        }
        if (!validHttpFinalStatus(head.status) || !validate_http_response_headers(head.headers, true, true).valid) {
            error = "invalid HTTP response status or headers";
            return false;
        }
        const bool declaredTrailer = std::any_of(head.headers.begin(), head.headers.end(),
            [](const auto& field) { return http_response_header_name_is(field.first, "trailer"); });
        const bool explicitTransferEncoding = std::any_of(head.headers.begin(), head.headers.end(),
            [](const auto& field) { return is_transfer_encoding(field.first); });
        const bool noContentStatus = head.status == 204 || head.status == 304;
        if (declaredTrailer && (head.content_length || noContentStatus ||
                                (headRequest && !explicitTransferEncoding))) {
            error = "HTTP Trailer header requires chunked transfer encoding";
            return false;
        }
        for (auto& [name, field] : head.headers) {
            const auto value = field.view();
            if (is_transfer_encoding(name)) {
                const auto first = value.find_first_not_of(" \t");
                if (head.content_length || first == std::string_view::npos ||
                    !http_response_header_name_is(
                        value.substr(first, value.find_last_not_of(" \t") - first + 1), "chunked")) {
                    error = "invalid HTTP Transfer-Encoding";
                    return false;
                }
            }
            if (std::all_of(value.begin(), value.end(), [](unsigned char byte) { return byte < 128; }))
                continue;
            std::string latin1;
            latin1.reserve(value.size());
            for (std::size_t index = 0; index < value.size();) {
                std::int32_t scalar = 0;
                const auto length = utf8proc_iterate(
                    reinterpret_cast<const utf8proc_uint8_t*>(value.data() + index),
                    static_cast<utf8proc_ssize_t>(std::min<std::size_t>(value.size() - index, 4)), &scalar);
                if (length <= 0 || scalar > 255) {
                    error = "HTTP response header value exceeds Latin-1";
                    return false;
                }
                latin1.push_back(static_cast<char>(scalar));
                index += static_cast<std::size_t>(length);
            }
            field = std::move(latin1);
        }
        return true;
    }
    void commit_head(Connection& connection, const HttpTransportResponseHead& head,
                     std::optional<std::size_t> representationLength) {
        auto& stream = *connection.stream;
        const bool explicitTransferEncoding = std::any_of(head.headers.begin(), head.headers.end(),
            [](const auto& field) { return is_transfer_encoding(field.first); });
        const bool declaredTrailer = std::any_of(head.headers.begin(), head.headers.end(),
            [](const auto& field) { return http_response_header_name_is(field.first, "trailer"); });
        const bool automaticDate = std::none_of(head.headers.begin(), head.headers.end(),
            [](const auto& field) { return http_response_header_name_is(field.first, "date"); });
        if (explicitTransferEncoding || (declaredTrailer && !head.content_length))
            representationLength = std::nullopt;
        else if (head.content_length)
            representationLength = head.content_length;
        const auto policy = http_response_body_policy(
            head.status, connection.head, representationLength.value_or(0));
        stream.suppressBody = policy.suppress_body;
        stream.fixedLength = policy.suppress_body ? std::nullopt : representationLength;
        stream.bodylessLength = connection.head && !representationLength &&
            head.status != 205 ? std::nullopt : policy.content_length;
        const bool requestClose = requestRequestsClose(connection.request);
        connection.closeAfterResponse = requestClose || std::any_of(head.headers.begin(), head.headers.end(),
            [](const auto& field) {
                return http_response_header_name_is(field.first, "connection") &&
                    connectionRequestsClose(field.second);
            });
        if (profile)
            connection.response_ready_at = std::chrono::steady_clock::now();
        auto* response = connection.response;
        response_activity(response);
        response->writeStatus(std::to_string(head.status) + " " + std::string(http_status_message(head.status)));
        const bool responseHasConnection = std::any_of(head.headers.begin(), head.headers.end(),
            [](const auto& field) { return http_response_header_name_is(field.first, "connection"); });
        const bool responseHasKeepAlive = std::any_of(head.headers.begin(), head.headers.end(),
            [](const auto& field) { return http_response_header_name_is(field.first, "keep-alive"); });
        for (const auto& [name, value] : head.headers) {
            if (connection.closeAfterResponse && http_response_header_name_is(name, "connection"))
                continue;
            if (is_transfer_encoding(name) && (head.status == 204 || head.status == 304))
                continue;
            response->writeHeader(name, value);
        }
        if (automaticDate) {
            const auto date = current_http_date();
            if (!date.empty()) response->writeHeader("Date", date);
        }
        if (connection.closeAfterResponse)
            response->writeHeader("Connection", "close");
        if (!connection.closeAfterResponse) {
            if (!responseHasConnection)
                response->writeHeader("Connection", "keep-alive");
            if (!responseHasKeepAlive && keepAlivePolicy.timeout_ms != 0)
                response->writeHeader("Keep-Alive", "timeout=" +
                    std::to_string(keepAlivePolicy.timeout_ms / 1000));
        }
        if (stream.suppressBody) {
            response->overrideWriteOffset(stream.bodylessLength.value_or(0));
            response->beginFixed(head.content_length ? std::nullopt : stream.bodylessLength,
                                 connection.closeAfterResponse, false);
        }
        else if (representationLength)
            response->beginFixed(head.content_length ? std::nullopt : representationLength,
                                 connection.closeAfterResponse, false);
        else
            response->beginChunked(connection.closeAfterResponse, false, !explicitTransferEncoding);
        stream.headersSent = true;
    }
    void complete_stream(const std::shared_ptr<Connection>& connection) {
        connection->response_completed = true;
        discard(connection);
    }
    bool pump_chunks(const std::shared_ptr<Connection>& connection) {
        auto& stream = *connection->stream;
        auto* response = connection->response;
        response_activity(response);
        if (!response->flushPendingOutput())
            return false;
        while (!stream.chunks.empty()) {
            constexpr std::size_t maxChunk = 64 * 1024;
            auto chunk = stream.chunks.front().view().substr(stream.chunkOffset, maxChunk);
            bool writable = true;
            if (stream.fixedLength) {
                const auto offset = response->getWriteOffset();
                // Reserve the last byte for end() so uWS cannot retire the
                // request or parse its successor before the handler ends it.
                const auto remaining = *stream.fixedLength - offset;
                if (!stream.ending && remaining <= chunk.size()) {
                    if (remaining == 1)
                        return true;
                    chunk = chunk.substr(0, remaining - 1);
                }
                const auto [accepted, done] = response->tryEnd(chunk, *stream.fixedLength);
                if (done) {
                    complete_stream(connection);
                    return accepted;
                }
                stream.chunkOffset += response->getWriteOffset() - offset;
                writable = accepted;
            } else {
                writable = response->write(chunk);
                stream.chunkOffset += chunk.size();
            }
            if (stream.chunkOffset == stream.chunks.front().view().size()) {
                stream.chunks.pop_front();
                stream.chunkOffset = 0;
            }
            if (!writable)
                return false;
        }
        if (stream.ending) {
            if (stream.trailer_wire.empty())
                response->end();
            else
                response->endWithTrailers({}, stream.trailer_wire, connection->closeAfterResponse);
            complete_stream(connection);
        }
        return true;
    }
    bool queue_chunk(const std::shared_ptr<Connection>& connection, HttpTransportText chunk,
                     bool end) {
        auto& stream = *connection->stream;
        if (stream.fixedLength)
            stream.submittedBytes += chunk.view().size();
        if (!chunk.view().empty() && !stream.suppressBody)
            stream.chunks.push_back(std::move(chunk));
        stream.ending = end;
        if (stream.waitingWritable)
            return false;
        if (pump_chunks(connection))
            return true;
        wait_stream_writable(connection);
        return false;
    }
    void wait_stream_writable(const std::shared_ptr<Connection>& connection) {
        if (connection->stream->waitingWritable)
            return;
        connection->stream->waitingWritable = true;
        connection->response->onWritable([this, connection](std::uint64_t offset) {
            if (!connection->response->flushPendingOutput())
                return false;
            connection->response->onWritable(nullptr);
            auto informationCompletions =
                std::move(connection->stream->informationCompletions);
            connection->stream->informationCompletions.clear();
            // End or close may retire the native socket. Do it after uWS's
            // writable trampoline has released its response state.
            loop->post([this, connection, offset,
                        informationCompletions = std::move(informationCompletions)]() mutable {
                for (auto& callback : informationCompletions)
                    if (callback) callback(true);
                if (!connection->response)
                    return;
                connection->stream->waitingWritable = false;
                bool accepted = false;
                connection->response->cork([&] {
                    accepted = connection->file || connection->writing
                        ? write(connection, offset) : pump_chunks(connection);
                });
                if (accepted) {
                    auto drainCompletions = std::exchange(connection->stream->drainCompletions, {});
                    const bool drained = !connection->response_completed;
                    for (auto& callback : drainCompletions)
                        if (callback) callback(drained);
                } else if (connection->response) {
                    wait_stream_writable(connection);
                }
            });
            return true;
        });
    }
    bool write(const std::shared_ptr<Connection>& connection, std::uint64_t offset) {
        if (!connection->response)
            return false;
        response_activity(connection->response);
        if (connection->file)
            return write_file(connection, offset);
        if (offset > connection->output.view().size()) {
            connection->response->close();
            return false;
        }
        const auto [accepted, complete] = connection->response->tryEnd(
            connection->output.view().substr(static_cast<std::size_t>(offset)),
            connection->output.view().size(), connection->closeAfterResponse);
        if (complete) {
            connection->response_completed = true;
            discard(connection);
        }
        return accepted;
    }
    bool write_file(const std::shared_ptr<Connection>& connection, std::uint64_t offset) {
        const auto [start, length] = connection->fileSlice;
        const bool chunked = connection->stream && !connection->stream->fixedLength;
        if (chunked)
            offset = connection->stream->submittedBytes;
        if (offset > length) {
            connection->response->close();
            return false;
        }
        std::array<char, 65536> chunk;
        auto& file = *connection->file;
        file.seekg(static_cast<std::streamoff>(start + static_cast<std::size_t>(offset)));
        for (;;) {
            const auto size =
                std::min(chunk.size(), length - static_cast<std::size_t>(offset));
            if (!file ||
                (size != 0 && !file.read(chunk.data(), static_cast<std::streamsize>(size)))) {
                if (connection->stream)
                    notify_file(*connection, {HttpTransportFileResult::State::failed, 500,
                                              "HTTP file read failed", true});
                connection->response->close();
                return false;
            }
            if (chunked) {
                if (!size) {
                    connection->response->end();
                    connection->response_completed = true;
                    discard(connection);
                    return true;
                }
                const bool accepted = connection->response->write(std::string_view(chunk.data(), size));
                offset += size;
                connection->stream->submittedBytes = static_cast<std::size_t>(offset);
                if (!accepted)
                    return false;
                continue;
            }
            const auto [accepted, complete] = connection->response->tryEnd(
                std::string_view(chunk.data(), size), length, connection->closeAfterResponse);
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
HttpTransport::HttpTransport(HostLoop& loop, RequestCallback request, AbortCallback aborted,
                             HttpRequestTargetMode targetMode, bool streamRequestBody,
                             std::function<void()> requestBodyWake)
    : loop_(loop) {
    loop_.check_owner();
    if (!request)
        throw std::invalid_argument("HTTP transport requires a request callback");
    auto impl = std::make_shared<Impl>();
    impl->loop = &loop_;
    impl->request_callback = std::move(request);
    impl->abort_callback = std::move(aborted);
    impl->stream_request_body = streamRequestBody;
    if (streamRequestBody)
        impl->request_body_wake = requestBodyWake ? std::move(requestBodyWake) : [&loop] { loop.wake(); };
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
    owner->node_timeouts = targetMode == HttpRequestTargetMode::nodeOriginForm;
    if (owner->node_timeouts) {
        owner->request_timeout_ms = 300000;
        owner->headers_timeout_ms = 60000;
    }
    owner->app->filter([owner](auto* socket, int change) {
        if (change == 0) {
            const auto found = owner->sockets.find(socket);
            if (found != owner->sockets.end() && owner->server_event) {
                owner->server_event("end", found->second.id);
                if (found->second.output != Impl::SocketOutput::Finished) {
                    found->second.output = Impl::SocketOutput::Finished;
                    owner->server_event("finish", found->second.id);
                }
            }
        } else if (change < 0) {
            if (auto found = owner->sockets.find(socket); found != owner->sockets.end()) {
                owner->publish_data(found->second);
                const auto id = found->second.id;
                if (found->second.timer) us_timer_close(found->second.timer);
                owner->sockets_by_id.erase(id);
                const auto timeout = found->second.idle_ms;
                const auto timeout_set = found->second.timeout_set;
                const auto output = found->second.output;
                owner->sockets.erase(found);
                if (owner->server_event) {
                    try {
                        owner->closed_sockets.emplace(id, Impl::ClosedSocket{
                            timeout, socket->bytesRead(), socket->bytesWritten(), output, change == -2, timeout_set});
                        owner->server_event("close", id);
                    } catch (const std::exception& failure) {
                        owner->closed_sockets.erase(id);
                        std::fprintf(stderr, "HTTP socket close notification failed: %s\n", failure.what());
                    }
                }
            }
            owner->finish_drain();
        } else {
            try {
                auto& state = owner->sockets.try_emplace(socket, owner, socket, owner->next_socket++).first->second;
                if (owner->node_timeouts) {
                    owner->sockets_by_id.emplace(state.id, &state);
                    // The per-socket timer owns these deadlines, including values above uWS's 10s idle limit.
                    auto* raw = reinterpret_cast<us_socket_t*>(socket);
                    us_socket_context_on_timeout(0, us_socket_context(0, raw), [](us_socket_t* s) { return s; });
                    state.idle_ms = owner->timeout_ms;
                    owner->schedule(state);
                }
                if (owner->server_event) {
                    // The connection listener selects data capture and may pause or
                    // destroy the socket before the HTTP parser receives its first byte.
                    state.opening = true;
                    auto* raw = reinterpret_cast<us_socket_t*>(socket);
                    auto* poll = reinterpret_cast<us_poll_t*>(raw);
                    us_poll_change(poll, us_socket_context_loop(0, us_socket_context(0, raw)),
                                   us_poll_events(poll) & ~UV_READABLE);
                    owner->server_event("connection", state.id);
                }
            } catch (...) {
                socket->close();
            }
        }
    });
    owner->app->onDataActivity([owner](auto* response, std::string_view bytes) {
        return owner->data_activity(response, bytes);
    });
    owner->app->any("/*", [owner, targetMode](auto* response, auto* request) {
        owner->request_phase(response, Impl::Phase::Body);
        std::shared_ptr<Impl::Connection> connection;
        try {
            if (owner->stopping || owner->draining ||
                owner->next == std::numeric_limits<std::uint64_t>::max()) {
                response->writeStatus("503 Service Unavailable")->end("", true);
                return;
            }
            const auto method = request->getCaseSensitiveMethod();
            const auto request_target = parse_http_request_target(request->getFullUrl(), targetMode, method);
            if (!request_target) {
                response->writeStatus("400 Bad Request")
                    ->writeHeader("Connection", "close")
                    ->end("invalid request target", true);
                return;
            }
            const auto framing_error = validate_http_request_framing(*request, !request->isAncient());
            if (framing_error != HttpRequestFramingError::none) {
                response->writeStatus("400 Bad Request")
                    ->writeHeader("Connection", "close")
                    ->end("invalid request framing", true);
                return;
            }
            connection = std::make_shared<Impl::Connection>();
            connection->id = owner->next++;
            connection->response = response;
            if (owner->server_event) {
                const auto socket = owner->sockets.find(response);
                if (socket != owner->sockets.end()) connection->request.socket_id = socket->second.id;
            }
            connection->request_body_stream = std::make_shared<HttpTransportRequestBodyStream>(
                owner->request_body_wake);
            connection->request.body_stream = connection->request_body_stream;
            if (owner->profile)
                connection->started = std::chrono::steady_clock::now();
            if (vj::runtime::startup_trace_process_enabled())
                vj::runtime::startup_trace_process_metric("cpp.http.transport.request-started",
                                                          connection->id);
            response->onAborted([owner, connection] {
                const auto id = connection->id;
                const bool active = connection->response != nullptr;
                if (connection->request_body_stream)
                    connection->request_body_stream->abort();
                if (vj::runtime::startup_trace_process_enabled())
                    vj::runtime::startup_trace_process_metric("cpp.http.abort.callback", id);
                owner->discard(connection);
                if (active)
                    owner->notify_abort(id);
            });
            connection->head = request->getCaseSensitiveMethod() == "HEAD";
            connection->request.method = method;
            const bool http10 = request->isAncient();
            connection->request.http_version = http10 ? "1.0" : "1.1";
            connection->request.http_version_minor = http10 ? 0 : 1;
            connection->request.close_after_response =
                http10 || connectionRequestsClose(request->getHeader("connection"));
            connection->request.path = request_target->path;
            connection->request.query = request_target->query;
            connection->request.url = request->getFullUrl();
            connection->request.remote_address =
                http_remote_address_text(response->getRemoteAddress());
            for (auto header = request->begin(); header != request->end(); ++header) {
                const auto [name, value] = *header;
                if (targetMode == HttpRequestTargetMode::strict && request_target->absolute_form && name == "host") {
                    connection->request.headers.emplace_back(name, request_target->authority);
                } else {
                    connection->request.headers.emplace_back(name, value);
                }
                connection->request.raw_headers.emplace_back(header.rawKey(), value);
            }
            std::stable_sort(
                connection->request.headers.begin(), connection->request.headers.end(),
                [](const auto& left, const auto& right) { return left.first < right.first; });
            auto content_type = std::string_view(request->getHeader("content-type"));
            auto media_type = content_type.substr(0, content_type.find(';'));
            const auto media_start = media_type.find_first_not_of(" \t");
            if (media_start == std::string_view::npos) media_type = {};
            else media_type = media_type.substr(
                media_start, media_type.find_last_not_of(" \t") - media_start + 1);
            // Live handlers normally dispatch at the header boundary and let
            // consumers pull the body stream. Multipart decoding needs the
            // complete entity before the typed Request can be constructed.
            const bool buffer_multipart_body =
                http_response_header_name_is(media_type, "multipart/form-data");
            owner->connections.emplace(connection->id, connection);
            response->onData([owner, connection, buffer_multipart_body](std::string_view bytes, bool last) {
                if (!connection->response)
                    return;
                if (bytes.size() > owner->limit - connection->received_body_bytes) {
                    if (connection->request_body_stream)
                        connection->request_body_stream->abort();
                    connection->response->writeStatus("413 Payload Too Large");
                    if (connection->head)
                        finish_bodyless_response(connection->response, 27, true);
                    else
                        connection->response->end("request body limit exceeded", true);
                    owner->discard(connection);
                    return;
                }
                try {
                    connection->received_body_bytes += bytes.size();
                    if (connection->request_body_stream)
                        connection->request_body_stream->receive(bytes, last);
                    if ((!owner->stream_request_body || buffer_multipart_body) && !connection->dispatched)
                        connection->request.body.append(bytes);
                    if (last) {
                        owner->request_phase(connection->response, Impl::Phase::Processing);
                        owner->dispatch(connection);
                    }
                } catch (...) {
                    if (connection->response)
                        connection->response->close();
                }
            });
            response->onTrailers([connection](const auto& trailers) {
                if (!connection->request_body_stream ||
                    !connection->request_body_stream->set_trailers(trailers)) {
                    if (connection->response)
                        connection->response->close();
                    return;
                }
                try {
                    connection->request.raw_trailers = trailers;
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
                if (connection->request_body_stream)
                    connection->request_body_stream->receive({}, true);
                owner->request_phase(response, Impl::Phase::Processing);
                owner->dispatch(connection);
            } else if (owner->stream_request_body && !buffer_multipart_body) {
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
    struct BodyWake {};
    struct Response { std::uint64_t id; HttpTransportResponse value; };
    using Completion = std::function<void()>;
    using StreamCommand = std::function<void(HttpTransport&)>;
    using Inbound = std::variant<Request, Abort, BodyWake, Completion>;
    struct ForceClose { Completion completed; };
    using Outbound = std::variant<Response, Completion, ForceClose, StreamCommand>;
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
    std::string address;
    std::string family;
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
            else if (std::holds_alternative<BodyWake>(message))
                worker.wake();
            else
                std::get<Completion>(message)();
        }
    }

    bool send_to_reactor(Outbound message, std::string& error) {
        std::lock_guard lock(mutex);
        if (!loop || !active || stopping.load(std::memory_order_relaxed)) {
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

    template<class Operation>
    bool stream_command(Operation operation, std::string& error) {
        worker.check_owner();
        using Result = std::pair<bool, std::string>;
        auto task = std::make_shared<std::packaged_task<Result(HttpTransport&)>>(
            [operation = std::move(operation)](HttpTransport& transport) mutable {
                Result result;
                result.first = operation(transport, result.second);
                return result;
            });
        auto result = task->get_future();
        if (!send_to_reactor(StreamCommand([task](HttpTransport& transport) {
                (*task)(transport);
            }), error))
            return false;
        task.reset();
        try {
            auto [accepted, detail] = result.get();
            error = std::move(detail);
            return accepted;
        } catch (const std::exception& failure) {
            error = failure.what();
            return false;
        }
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
                } else if (auto* command = std::get_if<StreamCommand>(&message)) {
                    (*command)(target);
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
    unsigned port, std::size_t body_limit, std::string& error, HttpRequestTargetMode targetMode,
    HttpKeepAliveTimeouts keepAlive, bool streamRequestBody) {
    auto owner = std::unique_ptr<HttpTransport>(new HttpTransport(loop));
    auto reactor = std::make_shared<Reactor>(loop, std::move(request), std::move(aborted));
    struct BoundAddress {
        unsigned port;
        std::string address;
        std::string family;
    };
    std::promise<BoundAddress> ready;
    auto opened = ready.get_future();
    auto* state = reactor.get();
    reactor->thread = std::thread(
        [state, ready = std::move(ready), host, port, body_limit, targetMode, keepAlive,
         streamRequestBody]() mutable {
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
                    }, targetMode, streamRequestBody, [state] {
                        try {
                            state->send_to_worker(Reactor::BodyWake{});
                        } catch (const std::exception& failure) {
                            state->report_failure(failure.what());
                        } catch (...) {
                            state->report_failure("HTTP body stream wake failed");
                        }
                    });
                std::string error;
                if (!transport.listen(host, port, body_limit, error, keepAlive))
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
                        state.outbound.clear();
                        loop.unwatch(&state);
                    }
                } detach{*state, reactor_loop};
                {
                    std::lock_guard lock(state->mutex);
                    state->loop = &reactor_loop;
                }
                ready.set_value({transport.port(), std::string(transport.address()),
                                 std::string(transport.family())});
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
        auto bound = opened.get();
        reactor->port = bound.port;
        reactor->address = std::move(bound.address);
        reactor->family = std::move(bound.family);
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
    if (impl_->drain_post_handler)
        impl_->app->getLoop()->removePostHandler(impl_.get());
    if (impl_->output_post_handler)
        impl_->app->getLoop()->removePostHandler(&impl_->deferred_output);
    impl_->stopping = true;
    impl_->close_socket_timers();
    impl_->app->close();
    impl_->connections.clear();
    impl_->app.reset();
    if (impl_->profile)
        impl_->profile->report();
    impl_.reset();
    loop_.detach_service();
}
bool HttpTransport::listen(const std::string& host, unsigned port, std::size_t body_limit,
                           std::string& error, HttpKeepAliveTimeouts keepAlive) {
    return listen(host, port, body_limit, error, false, keepAlive);
}
bool HttpTransport::listen_exclusive(const std::string& host, unsigned port,
                                     std::size_t body_limit, std::string& error,
                                     HttpKeepAliveTimeouts keepAlive) {
    return listen(host, port, body_limit, error, true, keepAlive);
}
bool HttpTransport::listen(const std::string& host, unsigned port, std::size_t body_limit,
                           std::string& error, bool exclusive_port,
                           HttpKeepAliveTimeouts keepAlive) {
    impl_->check_owner();
    error.clear();
    if (impl_->listening || impl_->draining || impl_->stopping || port > 65535 ||
        host.find('\0') != std::string::npos) {
        error = "HTTP listen configuration or lifecycle is invalid";
        return false;
    }
    if (!valid_http_request_body_limit(body_limit)) {
        error = "HTTP maxRequestBodyBytes must be in the range 1..4296015872";
        return false;
    }
    impl_->limit = body_limit;
    impl_->keepAlivePolicy = keepAlive;
    impl_->app->listen(host, static_cast<int>(port),
                       exclusive_port ? LIBUS_LISTEN_EXCLUSIVE_PORT : 0, [this](auto* socket) {
        if (socket) {
            impl_->listener = socket;
            impl_->bound_port = static_cast<unsigned>(
                us_socket_local_port(0, reinterpret_cast<us_socket_t*>(socket)));
            std::array<char, 16> bytes{};
            int length = static_cast<int>(bytes.size());
            us_socket_local_address(0, reinterpret_cast<us_socket_t*>(socket), bytes.data(), &length);
            if (length == 4 || length == 16) {
                impl_->bound_address = http_remote_address_text(std::string_view(bytes.data(), length));
                impl_->bound_family = length == 4 ? "IPv4" : "IPv6";
                impl_->listening = !impl_->bound_address.empty();
            }
        }
    });
    if (!impl_->listening) {
        error = "HTTP listener bind failed (host=" + host + ", port=" +
            std::to_string(port) + ", errno=" + std::to_string(errno) + ")" +
            (errno == EADDRINUSE ? " EADDRINUSE" : errno == EACCES ? " EACCES" :
             errno == EADDRNOTAVAIL ? " EADDRNOTAVAIL" : "");
        if (impl_->listener) {
            us_listen_socket_close(0, std::exchange(impl_->listener, nullptr));
            impl_->bound_port = 0;
        }
    } else
        vj::runtime::startup_trace_process_event("listener.ready", 0.0);
    return impl_->listening;
}
#ifndef _WIN32
bool HttpTransport::open_for_handoff(std::size_t body_limit, std::string& error,
                                     HttpKeepAliveTimeouts keepAlive) {
    impl_->check_owner();
    error.clear();
    if (impl_->listening || impl_->draining || impl_->stopping ||
        !valid_http_request_body_limit(body_limit)) {
        error = "HTTP handoff configuration or lifecycle is invalid";
        return false;
    }
    impl_->limit = body_limit;
    impl_->keepAlivePolicy = keepAlive;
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
std::string_view HttpTransport::address() const noexcept {
    if (reactor_) return reactor_->address;
    return impl_->bound_address;
}
std::string_view HttpTransport::family() const noexcept {
    if (reactor_) return reactor_->family;
    return impl_->bound_family;
}
bool HttpTransport::socket_read(std::uint64_t id, std::string& bytes, std::string& error) {
    if (reactor_) {
        return reactor_->stream_command([id, &bytes](HttpTransport& target, std::string& detail) {
            return target.socket_read(id, bytes, detail);
        }, error);
    }
    impl_->check_owner();
    error.clear();
    auto found = impl_->socket_input.find(id);
    if (found == impl_->socket_input.end() || found->second.empty()) {
        error = "Socket data event has no pending input";
        return false;
    }
    bytes = std::move(found->second.front());
    found->second.pop_front();
    if (found->second.empty()) impl_->socket_input.erase(found);
    return true;
}

bool HttpTransport::socket_write(std::uint64_t id, std::string_view bytes, bool end,
                                 bool& writable, std::string& error) {
    if (reactor_) {
        return reactor_->stream_command([id, bytes, end, &writable](HttpTransport& target, std::string& detail) {
            return target.socket_write(id, bytes, end, writable, detail);
        }, error);
    }
    impl_->check_owner();
    error.clear();
    writable = false;
    const auto found = impl_->sockets_by_id.find(id);
    if (found == impl_->sockets_by_id.end()) return true;
    auto& state = *found->second;
    if (state.output != Impl::SocketOutput::Open) return true;
    if (bytes.size() > static_cast<std::size_t>(INT32_MAX)) {
        error = "Socket write exceeds transport capacity";
        return false;
    }
    const bool pending = state.queued_write_bytes != 0;
    // AsyncSocket owns any unwritten tail. Node counts the full accepted write
    // until its asynchronous completion, including bytes already in the kernel.
    if (!bytes.empty()) {
        const bool flushed = state.socket->writeInformation(bytes);
        if (!flushed || pending) state.queued_write_bytes += bytes.size();
    }
    constexpr std::size_t high_water_mark = 64 * 1024;
    writable = state.queued_write_bytes < high_water_mark;
    if (!writable) state.need_drain = true;
    if (end) state.output = Impl::SocketOutput::Ending;
    if (!pending && (end || state.queued_write_bytes)) {
        impl_->watch_output();
        impl_->deferred_output.push_back(id);
        impl_->loop->wake();
    }
    impl_->response_activity(state.socket);
    return true;
}

bool HttpTransport::disconnect_sockets(std::int64_t target, std::string& error) {
    if (reactor_) {
        return reactor_->stream_command([target](HttpTransport& transport, std::string& detail) {
            return transport.disconnect_sockets(target, detail);
        }, error);
    }
    impl_->check_owner();
    error.clear();
    // Closing a socket synchronously erases its state through onDisconnection.
    std::vector<Impl::Socket*> selected;
    for (auto& [socket, state] : impl_->sockets) {
        if (target == -1 || (target == 0 && state.phase == Impl::Phase::Idle) ||
            (target > 0 && state.id == static_cast<std::uint64_t>(target)))
            selected.push_back(socket);
    }
    for (auto* socket : selected)
        if (impl_->sockets.contains(socket)) socket->close();
    return true;
}

bool HttpTransport::socket_control(std::uint64_t id, unsigned key, std::int64_t value,
                                   std::int64_t& result, std::string& error) {
    if (reactor_) {
        return reactor_->stream_command([id, key, value, &result](HttpTransport& target, std::string& detail) {
            return target.socket_control(id, key, value, result, detail);
        }, error);
    }
    impl_->check_owner();
    error.clear();
    if (key == 19) {
        impl_->socket_input.erase(id);
        result = impl_->closed_sockets.erase(id);
        return true;
    }
    const auto found = impl_->sockets_by_id.find(id);
    if (found == impl_->sockets_by_id.end()) {
        result = key == 0;
        if (const auto closed = impl_->closed_sockets.find(id); closed != impl_->closed_sockets.end()) {
            switch (key) {
            case 8: result = closed->second.timeout || closed->second.timeout_set ?
                static_cast<std::int64_t>(closed->second.timeout) : -1; break;
            case 24: result = closed->second.reset; break;
            case 9: result = closed->second.bytes_read; break;
            case 10: result = closed->second.bytes_written; break;
            case 22: result = closed->second.output != Impl::SocketOutput::Open; break;
            case 23: result = closed->second.output == Impl::SocketOutput::Finished; break;
            }
        }
        return true;
    }
    auto& state = *found->second;
    auto* socket = reinterpret_cast<us_socket_t*>(state.socket);
    const auto fd = static_cast<int>(reinterpret_cast<std::intptr_t>(state.socket->getNativeHandle()));
    result = 1;
    switch (key) {
    case 0: result = 0; break;
    case 1:
        if (value < 0) { error = "Socket timeout must be nonnegative"; return false; }
        state.idle_ms = value;
        state.timeout_set = true;
        state.activity = Impl::Clock::now();
        state.timeout_fired = false;
        impl_->schedule(state);
        break;
    case 2: {
        const int enabled = value != 0;
        result = setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &enabled, sizeof(enabled)) == 0;
        break;
    }
    case 3: {
        const int enabled = value >= 0;
        result = setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &enabled, sizeof(enabled)) == 0;
        if (result && enabled && value >= 1000) {
#ifdef TCP_KEEPIDLE
            constexpr int idle_option = TCP_KEEPIDLE;
#else
            constexpr int idle_option = TCP_KEEPALIVE;
#endif
            const int seconds = static_cast<int>(std::clamp<std::int64_t>(value / 1000, 1, INT32_MAX));
            const int interval = 1, count = 10;
            result = setsockopt(fd, IPPROTO_TCP, idle_option, &seconds, sizeof(seconds)) == 0 &&
                     setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof(interval)) == 0 &&
                     setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof(count)) == 0;
        }
        break;
    }
    case 4: result = us_socket_remote_port(0, socket); break;
    case 5: result = us_socket_local_port(0, socket); break;
    case 6: case 7: case 15: case 16: {
        std::array<char, 16> bytes{};
        int length = bytes.size();
        if (key == 6 || key == 15) us_socket_remote_address(0, socket, bytes.data(), &length);
        else us_socket_local_address(0, socket, bytes.data(), &length);
        const std::string_view binary(bytes.data(), length);
        const auto text = key >= 15 ? http_remote_address_text(binary) : std::string{};
        const std::string_view address = key >= 15 ? std::string_view(text) : binary;
        result = value == -1 ? address.size() : static_cast<std::uint64_t>(value) < address.size()
            ? static_cast<unsigned char>(address[value]) : 0;
        break;
    }
    case 8: result = state.idle_ms || state.timeout_set ? static_cast<std::int64_t>(state.idle_ms) : -1; break;
    case 9: result = state.socket->bytesRead(); break;
    case 10: result = state.socket->bytesWritten(); break;
    case 11: state.timeout_listener = value != 0; break;
    case 12:
    case 25: {
        auto* poll = reinterpret_cast<us_poll_t*>(socket);
        auto* loop = us_socket_context_loop(0, us_socket_context(0, socket));
        const auto events = us_poll_events(poll);
        if (key == 25) {
            state.capture_data = value != 0;
            state.opening = false;
        } else {
            state.paused = value != 0;
        }
        us_poll_change(poll, loop, state.paused || state.opening ? events & ~UV_READABLE : events | UV_READABLE);
        break;
    }
    case 13: result = state.paused; break;
    case 14: result = state.queued_write_bytes ? state.queued_write_bytes : state.socket->pendingOutputBytes(); break;
    case 17: {
        const linger reset{1, 0};
        if (setsockopt(fd, SOL_SOCKET, SO_LINGER, &reset, sizeof(reset)) != 0) {
            error = std::strerror(errno);
            return false;
        }
        state.socket->close();
        break;
    }
    case 18: impl_->destroy_soon(state); break;
    case 26: state.parse_http = value != 0; break;
    case 20: state.capture_data = value != 0; break;
    case 21: result = state.need_drain && state.output == Impl::SocketOutput::Open; break;
    case 22: result = state.output != Impl::SocketOutput::Open; break;
    case 23: result = state.output == Impl::SocketOutput::Finished; break;
    default: error = "Unknown socket control"; return false;
    }
    return true;
}

bool HttpTransport::set_server_timeout(unsigned key, std::int64_t milliseconds, std::string& error) {
    if (reactor_) {
        return reactor_->stream_command([key, milliseconds](HttpTransport& target, std::string& detail) {
            return target.set_server_timeout(key, milliseconds, detail);
        }, error);
    }
    impl_->check_owner();
    error.clear();
    if (milliseconds < 0) {
        error = "Server timeout must be nonnegative";
        return false;
    }
    switch (key) {
    case 0: impl_->timeout_ms = milliseconds; return true;
    case 1: impl_->request_timeout_ms = milliseconds; break;
    case 2: impl_->headers_timeout_ms = milliseconds; break;
    case 3: impl_->keepAlivePolicy.timeout_ms = milliseconds; return true;
    case 4: impl_->keepAlivePolicy.buffer_ms = milliseconds; return true;
    case 5: impl_->timeout_listener = milliseconds != 0; return true;
    case 6:
        impl_->checking_interval_ms = milliseconds > 0 && milliseconds <= INT32_MAX ? milliseconds : 1;
        break;
    default: error = "Unknown HTTP server timeout option"; return false;
    }
    for (auto& [socket, state] : impl_->sockets)
        impl_->schedule(state);
    return true;
}
bool HttpTransport::on_server_event(ServerEventCallback callback, std::string& error) {
    if (reactor_) {
        auto* state = reactor_.get();
        return reactor_->stream_command([state, callback = std::move(callback)](
                HttpTransport& target, std::string& detail) {
            return target.on_server_event([state, callback](std::string_view event, std::uint64_t id) {
                try {
                    state->send_to_worker(Reactor::Completion([callback, event, id] { callback(event, id); }));
                } catch (const std::exception& failure) {
                    state->report_failure(failure.what());
                }
            }, detail);
        }, error);
    }
    impl_->check_owner();
    error.clear();
    impl_->server_event = std::move(callback);
    return true;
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
        found->second->stream ||
        impl_->stopping) {
        error = "HTTP response refers to an absent or completed request";
        return false;
    }
    auto connection = found->second;
    bool rejected_application_response = false;
    const auto reject_application_response = [&](const char* reason) {
        rejected_application_response = true;
        std::fprintf(stderr, "[http-transport] invalid application response (%s); sending 500\n",
                     reason);
        response = HttpTransportResponse{
            500, {{"content-type", "application/json"}}, "{\"error\":\"internal_error\"}"};
        error.clear();
    };
    if (!validHttpFinalStatus(response.status))
        reject_application_response("status");
    const auto header_validation = validate_http_response_headers(response.headers, false, connection->head);
    if (!header_validation.valid) {
        reject_application_response("headers");
    }
    std::optional<std::size_t> declared_head_length;
    if (connection->head && !rejected_application_response) {
        std::size_t content_length_headers = 0;
        for (const auto& [name, value] : response.headers) {
            if (!http_response_header_name_is(name.view(), "content-length"))
                continue;
            ++content_length_headers;
            auto text = value.view();
            const auto start = text.find_first_not_of(" \t");
            if (start != std::string_view::npos)
                text = text.substr(start, text.find_last_not_of(" \t") - start + 1);
            std::size_t length = 0;
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), length);
            if (content_length_headers != 1 || text.empty() || parsed.ec != std::errc{} ||
                parsed.ptr != text.data() + text.size()) {
                reject_application_response("head-content-length");
                break;
            }
            declared_head_length = length;
        }
        if (rejected_application_response)
            declared_head_length.reset();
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
                        const auto fileLength = static_cast<std::size_t>(length);
                        std::optional<FileSlice> slice = FileSlice{0, fileLength};
                        if (response.status == 206) {
                            const auto range_count = std::count_if(
                                response.headers.begin(), response.headers.end(), [](const auto& header) {
                                    return http_response_header_name_is(header.first, "content-range");
                                });
                            const auto range = std::find_if(
                                response.headers.begin(), response.headers.end(), [](const auto& header) {
                                    return http_response_header_name_is(header.first, "content-range");
                                });
                            slice = range_count != 1 ? std::nullopt
                                : parseFileContentRange(range->second, fileLength);
                        }
                        if (!slice) {
                            reject_application_response("file-content-range");
                        } else if (!response_content_suppressed && response.remove_file_after_open &&
                            !std::filesystem::remove(path, file_error)) {
                            reject_application_response("file-cleanup");
                        } else {
                            connection->fileSlice = *slice;
                            connection->file = std::move(file);
                        }
                    }
                }
            }
            if (response.file_path.empty()) {
                connection->file.reset();
                connection->fileSlice = {};
            } else if (!connection->file && !response_content_suppressed &&
                       !rejected_application_response) {
                response.status = 404;
                response.headers = {{"content-type", "text/plain; charset=utf-8"}};
                response.body = "not found";
            }
        }
    }
    const bool requestClose = requestRequestsClose(connection->request);
    connection->closeAfterResponse = requestClose || std::any_of(response.headers.begin(), response.headers.end(),
        [](const auto& field) {
            return http_response_header_name_is(field.first, "connection") &&
                connectionRequestsClose(field.second);
        });
    connection->output = std::move(response.body);
    connection->writing = true;
    auto policy = http_response_body_policy(
        response.status, connection->head,
        connection->file ? connection->fileSlice.length : connection->output.view().size());
    if (declared_head_length) {
        if (response.status == 204 ||
            (connection->file && *declared_head_length != connection->fileSlice.length) ||
            (!connection->file && !connection->output.view().empty() &&
             *declared_head_length != connection->output.view().size())) {
            reject_application_response("head-content-length");
            connection->file.reset();
            connection->fileSlice = {};
            declared_head_length.reset();
            policy = http_response_body_policy(response.status, connection->head, response.body.view().size());
        } else {
            policy.content_length = declared_head_length;
        }
    }
    connection->response->cork([&] {
        const auto status_line = std::to_string(response.status) + " " + std::string(http_status_message(response.status));
        impl_->response_activity(connection->response);
        connection->response->writeStatus(status_line);
        for (const auto& [name, value] : response.headers) {
            if (connection->head && http_response_header_name_is(name.view(), "content-length"))
                continue;
            if (connection->closeAfterResponse && http_response_header_name_is(name, "connection"))
                continue; // uWS emits Connection: close when finishing the response.
            connection->response->writeHeader(name, value);
        }
        if (requestClose)
            connection->response->writeHeader("Connection", "close");
        if (policy.suppress_body) {
            finish_bodyless_response(connection->response, policy.content_length, connection->closeAfterResponse);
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
bool HttpTransport::on_response_complete(std::uint64_t id, ResponseCompletion callback) {
    std::string error;
    if (reactor_) {
        return reactor_->stream_command(
            [state = reactor_.get(), id, callback = std::move(callback)](
                HttpTransport& target, std::string&) mutable {
                return target.on_response_complete(id, [state, callback = std::move(callback)](
                    HttpTransportTerminal result) mutable {
                    try {
                        state->send_to_worker(Reactor::Completion(
                            [callback = std::move(callback), result] { callback(result); }));
                    } catch (const std::exception& failure) { state->report_failure(failure.what()); }
                });
            }, error);
    }
    impl_->check_owner();
    const auto found = impl_->connections.find(id);
    if (!callback || impl_->stopping || found == impl_->connections.end() ||
        !found->second->dispatched || found->second->writing || found->second->stream)
        return false;
    auto& stream = found->second->stream;
    stream = std::make_unique<Impl::Stream>();
    stream->completed = std::move(callback);
    return true;
}
bool HttpTransport::headers_sent(std::uint64_t id) const {
    if (reactor_) {
        std::string error;
        return reactor_->stream_command([id](HttpTransport& target, std::string&) {
            return target.headers_sent(id);
        }, error);
    }
    impl_->check_owner();
    const auto found = impl_->connections.find(id);
    return found != impl_->connections.end() && found->second->stream &&
        found->second->stream->headersSent;
}
bool HttpTransport::write_information(
    std::uint64_t id, std::int64_t status,
    std::vector<std::pair<HttpTransportText, HttpTransportText>> headers,
    std::string& error, InformationCompletion callback) {
    if (reactor_) {
        return reactor_->stream_command([state = reactor_.get(), id, status,
            headers = std::move(headers), callback = std::move(callback)](
            HttpTransport& target, std::string& detail) mutable {
            InformationCompletion routed;
            if (callback) {
                routed = [state, callback = std::move(callback)](bool written) mutable {
                    try {
                        state->send_to_worker(Reactor::Completion(
                            [callback = std::move(callback), written]() mutable { callback(written); }));
                    } catch (const std::exception& failure) { state->report_failure(failure.what()); }
                };
            }
            return target.write_information(id, status, std::move(headers), detail,
                                            std::move(routed));
        }, error);
    }
    auto connection = impl_->find_stream(id, error);
    if (!connection)
        return false;
    if (connection->stream->headersSent) {
        error = "HTTP response headers have already been sent";
        return false;
    }
    if (status < 100 || status > 199 || status == 101) {
        error = "HTTP informational status must be in the range 100..199 except 101";
        return false;
    }

    std::string message = "HTTP/1.1 " + std::to_string(status) + " " +
        std::string(http_status_message(static_cast<unsigned>(status))) + "\r\n";
    for (const auto& [name, value] : headers) {
        const auto text = value.view();
        if (!valid_http_response_information_header(name.view(), text)) {
            error = "invalid HTTP informational response header";
            return false;
        }
        std::string encoded;
        encoded.reserve(text.size());
        for (std::size_t index = 0; index < text.size();) {
            const auto byte = static_cast<unsigned char>(text[index]);
            if (byte < 128) {
                encoded.push_back(static_cast<char>(byte));
                ++index;
                continue;
            }
            std::int32_t scalar = 0;
            const auto length = utf8proc_iterate(
                reinterpret_cast<const utf8proc_uint8_t*>(text.data() + index),
                static_cast<utf8proc_ssize_t>(std::min<std::size_t>(text.size() - index, 4)),
                &scalar);
            if (length <= 0 || scalar > 255) {
                error = "HTTP informational response header value exceeds Latin-1";
                return false;
            }
            encoded.push_back(static_cast<char>(scalar));
            index += static_cast<std::size_t>(length);
        }
        message.append(name.view());
        message.append(": ");
        message.append(encoded);
        message.append("\r\n");
    }
    message.append("\r\n");
    bool accepted = false;
    connection->response->cork([&] { accepted = connection->response->writeInformation(message); });
    if (callback) {
        if (connection->stream->waitingWritable) {
            connection->stream->informationCompletions.push_back(std::move(callback));
        } else if (accepted) {
            impl_->post_stream_callback([callback = std::move(callback)]() mutable { callback(true); });
        } else {
            connection->stream->informationCompletions.push_back(std::move(callback));
            impl_->wait_stream_writable(connection);
        }
    }
    return accepted;
}
bool HttpTransport::add_trailers(
    std::uint64_t id,
    std::vector<std::pair<HttpTransportText, HttpTransportText>> headers,
    std::string& error) {
    if (reactor_) {
        return reactor_->stream_command([id, headers = std::move(headers)](
            HttpTransport& target, std::string& detail) mutable {
            return target.add_trailers(id, std::move(headers), detail);
        }, error);
    }
    auto connection = impl_->find_stream(id, error);
    if (!connection)
        return false;

    std::string trailer_wire;
    for (const auto& [name, value] : headers) {
        const auto name_text = name.view();
        const auto value_text = value.view();
        if (!valid_http_response_information_header(name_text, value_text)) {
            error = "invalid HTTP response trailer";
            return false;
        }
        std::string encoded;
        encoded.reserve(value_text.size());
        for (std::size_t index = 0; index < value_text.size();) {
            const auto byte = static_cast<unsigned char>(value_text[index]);
            if (byte < 128) {
                encoded.push_back(static_cast<char>(byte));
                ++index;
                continue;
            }
            std::int32_t scalar = 0;
            const auto length = utf8proc_iterate(
                reinterpret_cast<const utf8proc_uint8_t*>(value_text.data() + index),
                static_cast<utf8proc_ssize_t>(std::min<std::size_t>(value_text.size() - index, 4)),
                &scalar);
            if (length <= 0 || scalar > 255) {
                error = "HTTP response trailer value exceeds Latin-1";
                return false;
            }
            encoded.push_back(static_cast<char>(scalar));
            index += static_cast<std::size_t>(length);
        }
        trailer_wire.append(name_text);
        trailer_wire.append(": ");
        trailer_wire.append(encoded);
        trailer_wire.append("\r\n");
    }
    connection->stream->trailer_wire = std::move(trailer_wire);
    return true;
}
bool HttpTransport::write_head(std::uint64_t id, HttpTransportResponseHead head,
                               std::string& error) {
    if (reactor_) {
        return reactor_->stream_command([id, head = std::move(head)](
            HttpTransport& target, std::string& detail) mutable {
            return target.write_head(id, std::move(head), detail);
        }, error);
    }
    auto connection = impl_->find_stream(id, error);
    if (!connection)
        return false;
    if (connection->stream->headersSent) {
        error = "HTTP response headers have already been sent";
        return false;
    }
    if (!impl_->validate_head(head, connection->head, error))
        return false;
    connection->response->cork([&] { impl_->commit_head(*connection, head, std::nullopt); });
    return true;
}
bool HttpTransport::write(std::uint64_t id, HttpTransportResponseHead head,
                          HttpTransportText chunk, std::string& error) {
    if (reactor_) {
        return reactor_->stream_command([id, head = std::move(head), chunk = std::move(chunk)](
            HttpTransport& target, std::string& detail) mutable {
            return target.write(id, std::move(head), std::move(chunk), detail);
        }, error);
    }
    auto connection = impl_->find_stream(id, error);
    if (!connection)
        return false;
    if (chunk.view().empty())
        return true;
    if (!connection->stream->headersSent && !impl_->validate_head(head, connection->head, error))
        return false;
    const auto& stream = *connection->stream;
    const auto length = stream.headersSent ? stream.fixedLength : head.content_length;
    const bool suppress = stream.headersSent ? stream.suppressBody :
        http_response_body_policy(head.status, connection->head, 0).suppress_body;
    if (!suppress && length && chunk.view().size() > *length - stream.submittedBytes) {
        error = "HTTP body exceeds Content-Length";
        if (stream.headersSent)
            connection->response->close();
        return false;
    }
    bool writable = false;
    connection->response->cork([&] {
        if (!connection->stream->headersSent)
            impl_->commit_head(*connection, head, std::nullopt);
        writable = impl_->queue_chunk(connection, std::move(chunk), false);
    });
    return writable;
}
bool HttpTransport::wait_writable(std::uint64_t id, std::function<void(bool)> callback,
                                  std::string& error) {
    if (reactor_) {
        return reactor_->stream_command(
            [state = reactor_.get(), id, callback = std::move(callback)](
                HttpTransport& target, std::string& detail) mutable {
                return target.wait_writable(id,
                    [state, callback = std::move(callback)](bool drained) mutable {
                        try {
                            state->send_to_worker(Reactor::Completion(
                                [callback = std::move(callback), drained]() mutable {
                                    if (callback) callback(drained);
                                }));
                        } catch (const std::exception& failure) {
                            state->report_failure(failure.what());
                        }
                    }, detail);
            }, error);
    }
    if (!callback) {
        error = "HTTP writable completion requires a callback";
        return false;
    }
    auto connection = impl_->find_stream(id, error);
    if (!connection)
        return false;
    if (connection->stream->waitingWritable)
        connection->stream->drainCompletions.push_back(std::move(callback));
    else
        callback(true);
    return true;
}
bool HttpTransport::end(std::uint64_t id, HttpTransportResponseHead head,
                        HttpTransportText chunk, std::string& error) {
    if (reactor_) {
        return reactor_->stream_command([id, head = std::move(head), chunk = std::move(chunk)](
            HttpTransport& target, std::string& detail) mutable {
            return target.end(id, std::move(head), std::move(chunk), detail);
        }, error);
    }
    auto connection = impl_->find_stream(id, error);
    if (!connection)
        return false;
    auto& stream = *connection->stream;
    const bool direct = !stream.headersSent;
    if (direct && !impl_->validate_head(head, connection->head, error))
        return false;
    const auto length = direct ? head.content_length : stream.fixedLength;
    const bool suppress = direct ? http_response_body_policy(head.status, connection->head, 0).suppress_body
                                 : stream.suppressBody;
    if (!suppress && length && chunk.view().size() != *length - stream.submittedBytes) {
        error = "HTTP body does not match Content-Length";
        if (!direct)
            connection->response->close();
        return false;
    }
    connection->response->cork([&] {
        if (direct)
            impl_->commit_head(*connection, head, chunk.view().size());
        if (stream.suppressBody) {
            stream.ending = true;
            finish_bodyless_response(connection->response, stream.bodylessLength,
                                     connection->closeAfterResponse);
            impl_->complete_stream(connection);
        } else if (direct && stream.fixedLength) {
            stream.ending = true;
            connection->writing = true;
            connection->output = std::move(chunk);
            if (!impl_->write(connection, 0) && connection->response)
                impl_->wait_stream_writable(connection);
        } else {
            impl_->queue_chunk(connection, std::move(chunk), true);
        }
    });
    return true;
}
bool HttpTransport::destroy(std::uint64_t id) {
    if (reactor_) {
        std::string error;
        return reactor_->stream_command([id](HttpTransport& target, std::string&) {
            return target.destroy(id);
        }, error);
    }
    impl_->check_owner();
    const auto found = impl_->connections.find(id);
    if (found == impl_->connections.end() || !found->second->stream)
        return false;
    found->second->response->close();
    return true;
}
bool HttpTransport::send_file(std::uint64_t id, HttpTransportResponseHead head, std::string path,
                              FileCompletion callback, std::string& error,
                              bool removeFileAfterOpen, bool* committed) {
    if (committed)
        *committed = false;
    if (reactor_) {
        auto result = std::make_shared<bool>(false);
        const bool accepted = reactor_->stream_command(
            [state = reactor_.get(), id, head = std::move(head),
             path = std::move(path), callback = std::move(callback), removeFileAfterOpen, result](
            HttpTransport& target, std::string& detail) mutable {
            if (!callback) {
                detail = "HTTP file transfer requires a completion callback";
                return false;
            }
            return target.send_file(id, std::move(head), std::move(path),
                [state, callback = std::move(callback)](HttpTransportFileResult result) mutable {
                    try {
                        state->send_to_worker(Reactor::Completion(
                            [callback = std::move(callback), result = std::move(result)]() mutable {
                                callback(std::move(result));
                            }));
                    } catch (const std::exception& failure) { state->report_failure(failure.what()); }
                }, detail, removeFileAfterOpen, result.get());
        }, error);
        if (committed)
            *committed = *result;
        return accepted;
    }
    auto connection = impl_->find_stream(id, error);
    if (!connection)
        return false;
    auto& stream = *connection->stream;
    if (!callback || stream.headersSent) {
        error = "HTTP file transfer requires an uncommitted response and completion callback";
        return false;
    }
    if (!impl_->validate_head(head, connection->head, error))
        return false;
    stream.fileCompleted = std::move(callback);
    const auto fail = [&](unsigned status, const char* message) {
        impl_->notify_file(*connection, {HttpTransportFileResult::State::failed, status, message, false});
        return true;
    };
    if (path.empty() || path.find('\0') != std::string::npos)
        return fail(400, "invalid HTTP file path");
    std::error_code fileError;
    if (!std::filesystem::is_regular_file(path, fileError)) {
        if (!fileError || fileError == std::errc::no_such_file_or_directory ||
            fileError == std::errc::permission_denied || fileError == std::errc::not_a_directory)
            return fail(404, "HTTP file not found");
        return fail(500, "HTTP file inspection failed");
    }
    errno = 0;
    auto file = std::make_unique<std::ifstream>(path, std::ios::binary | std::ios::ate);
    if (!*file) {
        if (errno == ENOENT || errno == EACCES || errno == EPERM || errno == ENOTDIR)
            return fail(404, "HTTP file not found");
        return fail(500, "HTTP file open failed");
    }
    const auto size = file->tellg();
    if (size < 0 || static_cast<std::uintmax_t>(size) > SIZE_MAX || !file->seekg(0))
        return fail(500, "HTTP file inspection failed");
    const auto length = static_cast<std::size_t>(size);
    FileSlice slice{0, length};
    if (head.status == 206) {
        const auto range = std::find_if(head.headers.begin(), head.headers.end(), [](const auto& field) {
            return http_response_header_name_is(field.first, "content-range");
        });
        const auto parsed = range == head.headers.end() ? std::nullopt
            : parseFileContentRange(range->second, length);
        if (!parsed)
            return fail(500, "invalid HTTP file content range");
        slice = *parsed;
    }
    if (head.content_length && *head.content_length != slice.length)
        return fail(500, "HTTP file size does not match Content-Length");
    if (removeFileAfterOpen && !http_response_body_policy(head.status, connection->head, length).suppress_body &&
        !std::filesystem::remove(path, fileError))
        return fail(500, "HTTP file cleanup failed");
    stream.ending = true;
    connection->file = std::move(file);
    connection->fileSlice = slice;
    connection->response->cork([&] {
        impl_->commit_head(*connection, head, slice.length);
        if (committed)
            *committed = true;
        if (stream.suppressBody) {
            finish_bodyless_response(connection->response, stream.bodylessLength,
                                     connection->closeAfterResponse);
            impl_->complete_stream(connection);
        } else if (!impl_->write_file(connection, 0) && connection->response) {
            impl_->wait_stream_writable(connection);
        }
    });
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
    // Once the last request ends, uWS may still own uncorked output. A
    // writable event can drain it without calling any request callback.
    impl_->app->getLoop()->addPostHandler(impl_.get(), [owner = impl_.get()](auto*) {
        owner->complete_drain();
    });
    impl_->drain_post_handler = true;
    if (impl_->listener) {
        us_listen_socket_close(0, impl_->listener);
        impl_->listener = nullptr;
    }
    impl_->listening = false;
    if (impl_->node_timeouts) {
        std::string error;
        disconnect_sockets(0, error);
    }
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
        owner->close_socket_timers();
        owner->app->close();
        owner->connections.clear();
        owner->listening = false;
        owner->post_stream_callback(std::move(completed));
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
                owner->close_socket_timers();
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
