#ifndef VJ_CPP_HTTP_TRANSPORT_HPP
#define VJ_CPP_HTTP_TRANSPORT_HPP
#include "vj/host_loop.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <utility>
#include <vector>
namespace vj::engine::cpp {
struct HttpTransportRequest {
    std::string method, path, query, remote_address;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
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
// One owner thread runs sockets and dispatches callbacks. Requests and pending
// output own their bytes; no parser or response pointer crosses this boundary.
class HttpTransport final {
public:
    using RequestCallback = std::function<void(std::uint64_t, HttpTransportRequest)>;
    using AbortCallback = std::function<void(std::uint64_t)>;
    HttpTransport(HostLoop& loop, RequestCallback request, AbortCallback aborted);
    static std::unique_ptr<HttpTransport> listen_on_reactor(
        HostLoop& loop, RequestCallback request, AbortCallback aborted,
        std::function<void(std::string)> failure, const std::string& host,
        unsigned port, std::size_t body_limit, std::string& error);
    ~HttpTransport();
    HttpTransport(const HttpTransport&) = delete;
    HttpTransport& operator=(const HttpTransport&) = delete;
    bool listen(const std::string& host, unsigned port, std::size_t body_limit, std::string& error);
    bool listen_exclusive(const std::string& host, unsigned port, std::size_t body_limit,
                          std::string& error);
#ifndef _WIN32
    bool open_for_handoff(std::size_t body_limit, std::string& error);
    // Pass a connected TCP descriptor returned by accept(). Ownership
    // transfers only when this call succeeds.
    bool adopt_connection(int descriptor, std::string& error);
    // The listener has already set the descriptor's socket and process flags.
    bool adopt_configured_connection(int descriptor, std::string& error);
#endif
    unsigned port() const noexcept;
    void run();
    bool respond(std::uint64_t request, HttpTransportResponse response, std::string& error);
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
                std::string& error, bool exclusive_port);
    explicit HttpTransport(HostLoop& loop);
    HostLoop& loop_;
    std::shared_ptr<Impl> impl_;
    std::shared_ptr<Reactor> reactor_;
};
}
#endif
