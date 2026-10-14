#pragma once

#include "vj/net_http_protocol_impl.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct VjFuture;

namespace vj::net {

inline constexpr size_t VJ_NET_LIBUV_HTTP_CLIENT_MAX_URL_BYTES = 16 * 1024;
inline constexpr size_t VJ_NET_LIBUV_HTTP_CLIENT_MAX_HOST_BYTES = 253;

enum class VjNetLibuvHttpClientError : std::uint8_t {
    None,
    InvalidArgument,
    InvalidMethod,
    InvalidUrl,
    UnsupportedScheme,
    InvalidPort,
    InvalidHeaders,
    BodyTooLarge,
    SerializationFailed,
    DnsFailed,
    ConnectFailed,
    WriteFailed,
    WriteTooLarge,
    ReadFailed,
    ResponseMalformed,
    ResponseEof,
    ResponseBodyMalformed,
    ResponseBodyTooLarge,
    ResponseBodyEof,
    TlsUnavailable,
    TlsTrustUnavailable,
    TlsInitFailed,
    TlsCertificateFailed,
    TlsHandshakeFailed,
    TlsHandshakeEof,
    TlsApplicationWriteFailed,
    TlsApplicationReadFailed,
    DeadlineInitFailed,
    Timeout,
    RedirectMissingLocation,
    RedirectInvalidLocation,
    RedirectCrossScheme,
    RedirectLimitExceeded,
    Cancelled,
    ShuttingDown,
};

enum class VjNetLibuvHttpClientRedirectDecision : std::uint8_t {
    NotRedirect,
    Follow,
    Rejected,
};

using VjNetLibuvHttpClientHandle = std::uint64_t;
inline constexpr VjNetLibuvHttpClientHandle VJ_NET_LIBUV_HTTP_CLIENT_INVALID = 0;
inline constexpr std::uint32_t VJ_NET_LIBUV_HTTP_CLIENT_DEFAULT_REDIRECT_LIMIT = 5;

enum class VjNetLibuvHttpClientConnectState : std::uint8_t {
    Invalid,
    Resolving,
    Connecting,
    TlsHandshaking,
    Connected,
    Writing,
    Written,
    Reading,
    ResponseHeadComplete,
    ReadingBody,
    ResponseBodyComplete,
    Failed,
    Cancelled,
    Closed,
};

struct VjNetLibuvHttpClientRequest {
    std::string method;
    std::string scheme;
    std::string host;
    int port = 0;
    std::string target;
    std::vector<VjHttpProtocolHeader> headers;
    std::string body;
    std::string wire;
    bool tls = false;
    // Zero keeps the private request connection alive until it completes;
    // positive values are one owner-realm deadline for the whole lifecycle.
    std::int64_t timeout_ms = 0;
    // Borrowed while synchronous owner-loop execution is in progress. The
    // public token object owns this future reference.
    VjFuture* cancellation_future = nullptr;
    std::uint32_t redirect_count = 0;
    std::uint32_t redirect_limit = VJ_NET_LIBUV_HTTP_CLIENT_DEFAULT_REDIRECT_LIMIT;
};

struct VjNetLibuvHttpClientResult {
    bool complete = false;
    bool transport_failed = false;
    int status_code = 0;
    std::string status_text;
    std::vector<VjHttpProtocolHeader> headers;
    std::string body;
    VjNetLibuvHttpClientError error = VjNetLibuvHttpClientError::None;
};

/**
 * Validate and copy one public HTTP client request into the project-owned
 * protocol model. No transport handle is created by this preparation step.
 */
bool net_libuv_http_client_prepare_impl(
    std::string_view method, std::string_view url,
    std::string_view raw_headers, std::string_view body,
    VjNetLibuvHttpClientRequest* output,
    VjNetLibuvHttpClientError* error);
/**
 * Apply the bounded redirect policy to one completed response. A follow
 * decision returns a fully serialized successor request; no transport or
 * event-loop operation is admitted by this pure policy seam.
 */
VjNetLibuvHttpClientRedirectDecision net_libuv_http_client_redirect_impl(
    const VjNetLibuvHttpClientRequest& request,
    const VjHttpResponseHead& response,
    VjNetLibuvHttpClientRequest* successor,
    VjNetLibuvHttpClientError* error);

/** Start the plaintext DNS-to-TCP phase for one prepared request. */
VjNetLibuvHttpClientHandle net_libuv_http_client_start_connect_impl(
    const VjNetLibuvHttpClientRequest& request);
/** Advance one owner-thread state observation; no loop is nested here. */
VjNetLibuvHttpClientConnectState net_libuv_http_client_process_connect_impl(
    VjNetLibuvHttpClientHandle handle);
/** Submit the prepared wire image through the bounded B02 TCP write seam. */
bool net_libuv_http_client_start_write_impl(
    VjNetLibuvHttpClientHandle handle);
/** Advance the owner-thread write observation; no loop is nested here. */
VjNetLibuvHttpClientConnectState net_libuv_http_client_process_write_impl(
    VjNetLibuvHttpClientHandle handle);
/** Start response-head reads on the already written private TCP connection. */
bool net_libuv_http_client_start_response_read_impl(
    VjNetLibuvHttpClientHandle handle);
/** Feed copied TCP bytes into the B03 response-head parser. */
VjNetLibuvHttpClientConnectState net_libuv_http_client_process_response_read_impl(
    VjNetLibuvHttpClientHandle handle);
/** Start bounded B03 response-body decoding after the head is complete. */
bool net_libuv_http_client_start_response_body_impl(
    VjNetLibuvHttpClientHandle handle);
/** Advance response-body decoding from copied B02 TCP bytes. */
VjNetLibuvHttpClientConnectState net_libuv_http_client_process_response_body_impl(
    VjNetLibuvHttpClientHandle handle);
bool net_libuv_http_client_copy_response_head_impl(
    VjNetLibuvHttpClientHandle handle, VjHttpResponseHead* output);
size_t net_libuv_http_client_response_remainder_copy_impl(
    VjNetLibuvHttpClientHandle handle, void* output, size_t capacity);
size_t net_libuv_http_client_response_body_copy_impl(
    VjNetLibuvHttpClientHandle handle, void* output, size_t capacity);
size_t net_libuv_http_client_response_body_remainder_copy_impl(
    VjNetLibuvHttpClientHandle handle, void* output, size_t capacity);
bool net_libuv_http_client_result_impl(
    VjNetLibuvHttpClientHandle handle, VjNetLibuvHttpClientResult* output);
/** Execute one prepared request on the current owner realm and publish its result. */
bool net_libuv_http_client_execute_impl(
    const VjNetLibuvHttpClientRequest& request,
    VjNetLibuvHttpClientResult* output);
/** Close one terminal client record and release its private transport. */
bool net_libuv_http_client_close_impl(VjNetLibuvHttpClientHandle handle);
VjNetLibuvHttpClientConnectState net_libuv_http_client_connect_state_impl(
    VjNetLibuvHttpClientHandle handle);
VjNetLibuvHttpClientError net_libuv_http_client_connect_error_impl(
    VjNetLibuvHttpClientHandle handle);
/** Cancel DNS or close the private TCP connection exactly once. */
bool net_libuv_http_client_cancel_connect_impl(
    VjNetLibuvHttpClientHandle handle);
size_t net_libuv_http_client_count_impl(void);

} // namespace vj::net
