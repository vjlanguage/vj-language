#ifndef VJ_CPP_HTTP_TRANSPORT_HPP
#define VJ_CPP_HTTP_TRANSPORT_HPP
#include "vj/host_loop.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
namespace vj::engine::cpp {
struct HttpTransportRequest {
    std::string method, path, query, remote_address;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
};
struct HttpTransportResponse {
    unsigned status = 200;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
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
    ~HttpTransport();
    HttpTransport(const HttpTransport&) = delete;
    HttpTransport& operator=(const HttpTransport&) = delete;
    bool listen(const std::string& host, unsigned port, std::size_t body_limit, std::string& error);
#ifndef _WIN32
    bool open_for_handoff(std::size_t body_limit, std::string& error);
    // Pass a connected TCP descriptor returned by accept(). Ownership
    // transfers only when this call succeeds.
    bool adopt_connection(int descriptor, std::string& error);
#endif
    unsigned port() const noexcept;
    void run();
    bool respond(std::uint64_t request, HttpTransportResponse response, std::string& error);
    // Stop admission and retain admitted requests/output until completion.
    // Completion runs on the owner thread after response corks have flushed.
    void drain(std::function<void()> completed);
    void close();
private:
    struct Impl;
    HostLoop& loop_;
    std::shared_ptr<Impl> impl_;
};
}
#endif
