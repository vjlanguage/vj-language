#ifndef VJ_CPP_HTTP_TRANSPORT_HPP
#define VJ_CPP_HTTP_TRANSPORT_HPP
#include "vj/host_loop.hpp"
#include "vj/http_keep_alive_timeout.hpp"
#include "vj/http_request_target.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <utility>
#include <vector>
namespace vj::engine::cpp {
class NativeResource;

class HttpTransportRequestBodyStream final {
public:
    enum class ReadState { Chunk, End, Aborted, Pending };
    explicit HttpTransportRequestBodyStream(std::function<void()> wake = {},
        std::function<void()> input_demand = {})
        : wake_(std::move(wake)), input_demand_(std::move(input_demand)) {}

    void receive(std::string_view bytes, bool last);
    void abort(std::shared_ptr<NativeResource> rejection_value = {}) noexcept;
    ReadState read(std::string& bytes, std::string& reason,
        std::shared_ptr<NativeResource>* rejection_value = nullptr);
    bool has_buffered_data() const;
    bool needs_input() const;
    bool set_trailers(const std::vector<std::pair<std::string, std::string>>& trailers) noexcept;
    std::vector<std::pair<std::string, std::string>> trailers() const;

private:
    mutable std::mutex mutex_;
    std::deque<std::string> chunks_;
    std::vector<std::pair<std::string, std::string>> trailers_;
    std::shared_ptr<NativeResource> rejection_value_;
    std::function<void()> wake_;
    std::function<void()> input_demand_;
    bool complete_ = false;
    bool aborted_ = false;
    bool waiting_for_input_ = false;
};

struct HttpTransportRequest {
    std::string method, path, query, remote_address, url;
    std::string http_version = "1.1";
    int http_version_major = 1;
    int http_version_minor = 1;
    std::vector<std::pair<std::string, std::string>> headers;
    std::vector<std::pair<std::string, std::string>> raw_headers;
    std::vector<std::pair<std::string, std::string>> raw_trailers;
    std::string body;
    std::shared_ptr<HttpTransportRequestBodyStream> body_stream;
    bool close_after_response = false;
    std::uint64_t socket_id = 0;
};
// The socket owns either the supplied bytes or an immutable backing lease.
class HttpTransportText final {
    struct Shared {
        std::shared_ptr<const char> data;
        std::size_t size;
    };
    std::variant<std::string, Shared> storage_;
public:
    HttpTransportText() = default;
    HttpTransportText(const char* text) : storage_(std::string(text)) {}
    HttpTransportText(std::string text) : storage_(std::move(text)) {}
    explicit HttpTransportText(std::string_view text) : storage_(std::string(text)) {}
    HttpTransportText(std::shared_ptr<const char> data, std::size_t size)
        : storage_(Shared{std::move(data), size}) {}

    std::string_view view() const noexcept {
        if (const auto* shared = std::get_if<Shared>(&storage_)) {
            if (!shared->data) return {};
            return {shared->data.get(), shared->size};
        }
        return std::get<std::string>(storage_);
    }
    operator std::string_view() const noexcept { return view(); }
    bool operator==(std::string_view other) const noexcept { return view() == other; }
};
struct HttpTransportResponse {
    unsigned status = 200;
    std::vector<std::pair<HttpTransportText, HttpTransportText>> headers;
    HttpTransportText body;
    std::string file_path;
    bool remove_file_after_open = false;
};
struct HttpTransportResponseHead {
    unsigned status = 200;
    std::vector<std::pair<HttpTransportText, HttpTransportText>> headers;
    std::optional<std::size_t> content_length = std::nullopt;
};
enum class HttpTransportTerminal { completed, aborted };
struct HttpTransportFileResult {
    enum class State { completed, failed, aborted };
    State state;
    unsigned status;
    std::string error;
    bool headers_sent;
};
// One owner thread runs sockets and dispatches callbacks. Requests and pending
// output own their bytes; no parser or response pointer crosses this boundary.
class HttpTransport final {
public:
    using RequestCallback = std::function<void(std::uint64_t, HttpTransportRequest)>;
    using AbortCallback = std::function<void(std::uint64_t)>;
    using ServerEventCallback = std::function<void(std::string_view, std::uint64_t)>;
    using ResponseCompletion = std::function<void(HttpTransportTerminal)>;
    using FileCompletion = std::function<void(HttpTransportFileResult)>;
    using InformationCompletion = std::function<void(bool)>;
    HttpTransport(HostLoop& loop, RequestCallback request, AbortCallback aborted,
                  HttpRequestTargetMode targetMode = HttpRequestTargetMode::strict,
                  bool streamRequestBody = false,
                  std::function<void()> requestBodyWake = {});
    static std::unique_ptr<HttpTransport> listen_on_reactor(
        HostLoop& loop, RequestCallback request, AbortCallback aborted,
        std::function<void(std::string)> failure, const std::string& host,
        unsigned port, std::size_t body_limit, std::string& error, HttpRequestTargetMode targetMode,
        HttpKeepAliveTimeouts keepAlive = {}, bool streamRequestBody = false);
    ~HttpTransport();
    HttpTransport(const HttpTransport&) = delete;
    HttpTransport& operator=(const HttpTransport&) = delete;
    bool listen(const std::string& host, unsigned port, std::size_t body_limit, std::string& error,
                HttpKeepAliveTimeouts keepAlive = {});
    bool listen_exclusive(const std::string& host, unsigned port, std::size_t body_limit,
                          std::string& error, HttpKeepAliveTimeouts keepAlive = {});
#ifndef _WIN32
    bool open_for_handoff(std::size_t body_limit, std::string& error,
                          HttpKeepAliveTimeouts keepAlive = {});
    // Pass a connected TCP descriptor returned by accept(). Ownership
    // transfers only when this call succeeds.
    bool adopt_connection(int descriptor, std::string& error);
    // The listener has already set the descriptor's socket and process flags.
    bool adopt_configured_connection(int descriptor, std::string& error);
#endif
    unsigned port() const noexcept;
    std::string_view address() const noexcept;
    std::string_view family() const noexcept;
    bool disconnect_sockets(std::int64_t target, std::string& error);
    bool socket_write(std::uint64_t id, std::string_view bytes, bool end,
                      bool& writable, std::string& error);
    bool socket_read(std::uint64_t id, std::string& bytes, std::string& error);
    bool socket_control(std::uint64_t id, unsigned key, std::int64_t value,
                        std::int64_t& result, std::string& error);
    bool set_server_timeout(unsigned key, std::int64_t milliseconds, std::string& error);
    bool on_server_event(ServerEventCallback callback, std::string& error);
    void run();
    bool respond(std::uint64_t request, HttpTransportResponse response, std::string& error);
    // Select live response operations before writing. Completion runs on the caller's owner loop.
    bool on_response_complete(std::uint64_t request, ResponseCompletion callback);
    bool write_head(std::uint64_t request, HttpTransportResponseHead head, std::string& error);
    // False with an empty error means the chunk was accepted under backpressure.
    bool write(std::uint64_t request, HttpTransportResponseHead head, HttpTransportText chunk,
               std::string& error);
    // Complete when a previously backpressured response can accept more output.
    bool wait_writable(std::uint64_t request, std::function<void(bool)> callback,
                       std::string& error);
    bool end(std::uint64_t request, HttpTransportResponseHead head, HttpTransportText chunk,
             std::string& error);
    bool write_information(std::uint64_t request, std::int64_t status,
                           std::vector<std::pair<HttpTransportText, HttpTransportText>> headers,
                           std::string& error, InformationCompletion callback = {});
    bool add_trailers(std::uint64_t request,
                      std::vector<std::pair<HttpTransportText, HttpTransportText>> headers,
                      std::string& error);
    bool headers_sent(std::uint64_t request) const;
    bool destroy(std::uint64_t request);
    // An admitted transfer invokes the callback once, including precommit file errors.
    bool send_file(std::uint64_t request, HttpTransportResponseHead head, std::string path,
                   FileCompletion callback, std::string& error, bool removeFileAfterOpen = false,
                   bool* committed = nullptr);
    // Stop admission and retain admitted requests/output until completion.
    // Completion runs on the owner thread after response corks have flushed.
    void drain(std::function<void()> completed);
    void force_close(std::function<void()> completed);
    void close();
private:
    struct Impl;
    struct Reactor;
#ifndef _WIN32
    bool adopt_connection(int descriptor, std::string& error, bool configured);
#endif
    bool listen(const std::string& host, unsigned port, std::size_t body_limit,
                std::string& error, bool exclusive_port, HttpKeepAliveTimeouts keepAlive);
    explicit HttpTransport(HostLoop& loop);
    HostLoop& loop_;
    std::shared_ptr<Impl> impl_;
    std::shared_ptr<Reactor> reactor_;
};
}
#endif
