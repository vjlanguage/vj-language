#pragma once

#include "vj/net_http_protocol_impl.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace vj::net {

using VjNetLibuvHttpServerHandle = std::uint64_t;
inline constexpr VjNetLibuvHttpServerHandle VJ_NET_LIBUV_HTTP_SERVER_INVALID = 0;
using VjNetLibuvHttpReplyHandle = std::uint64_t;
inline constexpr VjNetLibuvHttpReplyHandle VJ_NET_LIBUV_HTTP_REPLY_INVALID = 0;
// Pending requests are owner-loop work, not active connections. A single
// transport-ready turn can publish one request per connection before the VM
// owner gets a chance to pop them. Keep this bounded, but leave enough room
// for the configured connection fan-in plus control-plane overlap; rejecting
// an otherwise valid request here closes its TCP connection.
inline constexpr size_t VJ_NET_LIBUV_HTTP_MAX_PENDING_REQUESTS = 4096;
// The owner queue admits up to MAX_PENDING_REQUESTS requests. Keep the
// connection admission ceiling at the same capacity so a slow consumer can
// actually reach the documented high-water state instead of being rejected
// by an unrelated, smaller listener limit first.
inline constexpr size_t VJ_NET_LIBUV_HTTP_MAX_CONNECTIONS =
    VJ_NET_LIBUV_HTTP_MAX_PENDING_REQUESTS + 1;
inline constexpr size_t VJ_NET_LIBUV_HTTP_MAX_SERVERS = 16;

struct VjNetLibuvHttpRequest {
    std::uint64_t connection = 0;
    std::string method;
    std::string target;
    // Request-owned, independently terminated fields for callback borrowing.
    std::string uri;
    std::string query;
    std::vector<VjHttpProtocolHeader> headers;
    std::string body;
    bool keep_alive = false;
};

using VjNetLibuvHttpRequestCallback = void (*)(
    void* opaque, const VjNetLibuvHttpRequest* request);
using VjNetLibuvHttpCallbackCleanup = void (*)(void* opaque);

enum class VjNetLibuvHttpReplyState : std::uint8_t {
    Invalid,
    Pending,
    Completed,
    Failed,
    Aborted,
};

VjNetLibuvHttpServerHandle net_libuv_http_server_listen_impl(
    const char* host, int port);
int net_libuv_http_server_local_port_impl(VjNetLibuvHttpServerHandle server);
/** Consume only readiness already delivered by the shared owner loop. */
int net_libuv_http_server_process_ready_impl(VjNetLibuvHttpServerHandle server);
/** True when listener or connection readiness is queued for this server. */
bool net_libuv_http_server_has_ready_work_impl(
    VjNetLibuvHttpServerHandle server);
size_t net_libuv_http_server_pending_count_impl(VjNetLibuvHttpServerHandle server);
size_t net_libuv_http_server_pending_high_water_impl(void);
bool net_libuv_http_server_pop_request_impl(
    VjNetLibuvHttpServerHandle server, VjNetLibuvHttpRequest* output);
bool net_libuv_http_server_set_request_callback_impl(
    VjNetLibuvHttpServerHandle server, VjNetLibuvHttpRequestCallback callback,
    void* opaque, VjNetLibuvHttpCallbackCleanup cleanup);
bool net_libuv_http_server_get_header_impl(
    VjNetLibuvHttpServerHandle server, std::uint64_t connection,
    std::string_view name, std::string* output);
VjNetLibuvHttpReplyHandle net_libuv_http_server_reply_impl(
    VjNetLibuvHttpServerHandle server, std::uint64_t connection, int status,
    const std::vector<VjHttpProtocolHeader>& headers,
    const void* body, size_t body_size);
VjNetLibuvHttpReplyHandle net_libuv_http_server_reply_owned_impl(
    VjNetLibuvHttpServerHandle server, std::uint64_t connection, int status,
    const std::vector<VjHttpProtocolHeader>& headers, std::string&& body);
VjNetLibuvHttpReplyHandle net_libuv_http_server_reply_owned_raw_impl(
    VjNetLibuvHttpServerHandle server, std::uint64_t connection, int status,
    std::string_view headers, std::string&& body);
VjNetLibuvHttpReplyState net_libuv_http_server_reply_state_impl(
    VjNetLibuvHttpServerHandle server, VjNetLibuvHttpReplyHandle reply);
bool net_libuv_http_server_close_impl(VjNetLibuvHttpServerHandle server);
size_t net_libuv_http_server_count_impl(void);
size_t net_libuv_http_server_realm_count_impl(void);

} // namespace vj::net
