#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace vj::net {

/** Attach the current VM/native host to its single libuv transport registry. */
bool net_libuv_transport_ensure_current_realm_impl(void);

/** True only for the open transport registry's immutable owner thread. */
bool net_libuv_transport_current_realm_open_impl(void);

using VjNetLibuvTransportHandle = std::uint64_t;
inline constexpr VjNetLibuvTransportHandle VJ_NET_LIBUV_TRANSPORT_INVALID = 0;
enum class VjNetLibuvTransportReadyReason : std::uint8_t {
    read,
    write,
    error,
};
using VjNetLibuvTransportReadyCallback = void (*) (
    void* opaque, VjNetLibuvTransportHandle handle,
    VjNetLibuvTransportReadyReason reason);
using VjNetLibuvWriteHandle = std::uint64_t;
inline constexpr VjNetLibuvWriteHandle VJ_NET_LIBUV_WRITE_INVALID = 0;
using VjNetLibuvUdpSendHandle = std::uint64_t;
inline constexpr VjNetLibuvUdpSendHandle VJ_NET_LIBUV_UDP_SEND_INVALID = 0;
using VjNetLibuvDnsHandle = std::uint64_t;
inline constexpr VjNetLibuvDnsHandle VJ_NET_LIBUV_DNS_INVALID = 0;

/** Owner-only TCP listener lifecycle on the shared realm loop. */
VjNetLibuvTransportHandle net_libuv_transport_listen_tcp_impl(
    const char* host, int port);
int net_libuv_transport_local_port_impl(VjNetLibuvTransportHandle handle);
bool net_libuv_transport_is_tcp_listener_impl(VjNetLibuvTransportHandle handle);
/** Owner-only UDP bind lifecycle on the same shared realm loop. */
VjNetLibuvTransportHandle net_libuv_transport_bind_udp_impl(
    const char* host, int port);
int net_libuv_transport_udp_local_port_impl(VjNetLibuvTransportHandle handle);
bool net_libuv_transport_is_udp_impl(VjNetLibuvTransportHandle handle);
bool net_libuv_transport_close_impl(VjNetLibuvTransportHandle handle);

enum class VjNetLibuvTcpConnectionState : std::uint8_t {
    Invalid,
    Pending,
    Connected,
    Failed,
    Closed,
};

enum class VjNetLibuvTcpReadState : std::uint8_t {
    Invalid,
    Idle,
    Reading,
    Data,
    Eof,
    Failed,
    Closed,
};

enum class VjNetLibuvTcpWriteState : std::uint8_t {
    Invalid,
    Pending,
    Completed,
    Failed,
    Cancelled,
};

struct VjNetLibuvTcpIoState {
    VjNetLibuvTcpReadState read = VjNetLibuvTcpReadState::Invalid;
    VjNetLibuvTcpWriteState write = VjNetLibuvTcpWriteState::Invalid;
};

enum class VjNetLibuvUdpSendState : std::uint8_t {
    Invalid,
    Pending,
    Completed,
    Failed,
    Cancelled,
};

enum class VjNetLibuvUdpReceiveState : std::uint8_t {
    Invalid,
    Idle,
    Receiving,
    Data,
    Failed,
    Closed,
};

enum class VjNetLibuvDnsState : std::uint8_t {
    Invalid,
    Pending,
    Completed,
    Failed,
    Cancelled,
};

/** Owner-only asynchronous TCP connect lifecycle on the shared realm loop. */
VjNetLibuvTransportHandle net_libuv_transport_connect_tcp_impl(
    const char* host, int port);
/** Accept one pending TCP connection into the same opaque connection registry. */
VjNetLibuvTransportHandle net_libuv_transport_accept_tcp_impl(
    VjNetLibuvTransportHandle listener_handle);
/** Return whether the owner loop has an accepted TCP connection pending. */
bool net_libuv_transport_listener_ready_impl(
    VjNetLibuvTransportHandle listener_handle);
VjNetLibuvTcpConnectionState net_libuv_transport_connection_state_impl(
    VjNetLibuvTransportHandle handle);
/** Start one owner-controlled read lifecycle for a connected TCP handle. */
bool net_libuv_transport_start_read_impl(VjNetLibuvTransportHandle handle);
/** Register an owner-local callback for read/write readiness on one TCP handle. */
bool net_libuv_transport_set_ready_callback_impl(
    VjNetLibuvTransportHandle handle, VjNetLibuvTransportReadyCallback callback,
    void* opaque);
/** Mark one owner-local TCP handle ready after its HTTP response is submitted. */
bool net_libuv_transport_mark_ready_impl(VjNetLibuvTransportHandle handle);
VjNetLibuvTcpReadState net_libuv_transport_read_state_impl(
    VjNetLibuvTransportHandle handle);
size_t net_libuv_transport_read_available_impl(
    VjNetLibuvTransportHandle handle);
size_t net_libuv_transport_read_copy_impl(
    VjNetLibuvTransportHandle handle, void* output, size_t capacity);
/** Copy and submit one bounded owner-only TCP write request. */
VjNetLibuvWriteHandle net_libuv_transport_write_tcp_impl(
    VjNetLibuvTransportHandle handle, const void* data, size_t size);
/** Move and submit one already-owned bounded TCP response buffer. */
VjNetLibuvWriteHandle net_libuv_transport_write_tcp_owned_impl(
    VjNetLibuvTransportHandle handle, std::string&& data);
/** Move and submit two already-owned bounded TCP buffers as one write. */
VjNetLibuvWriteHandle net_libuv_transport_write_tcp_owned_parts_impl(
    VjNetLibuvTransportHandle handle, std::string&& first, std::string&& second);
VjNetLibuvTcpWriteState net_libuv_transport_write_state_impl(
    VjNetLibuvWriteHandle write_handle);
/** Read one connection and write one request state under one owner-realm visit. */
bool net_libuv_transport_tcp_io_state_impl(
    VjNetLibuvTransportHandle handle, VjNetLibuvWriteHandle write_handle,
    VjNetLibuvTcpIoState* output);
size_t net_libuv_transport_queued_write_bytes_impl(
    VjNetLibuvTransportHandle handle);
size_t net_libuv_transport_write_high_water_impl(void);
/** Copy and submit one bounded owner-only UDP datagram. */
VjNetLibuvUdpSendHandle net_libuv_transport_send_udp_impl(
    VjNetLibuvTransportHandle handle, const char* host, int port,
    const void* data, size_t size);
VjNetLibuvUdpSendState net_libuv_transport_udp_send_state_impl(
    VjNetLibuvUdpSendHandle send_handle);
size_t net_libuv_transport_udp_queued_send_bytes_impl(
    VjNetLibuvTransportHandle handle);
size_t net_libuv_transport_udp_send_high_water_impl(void);
bool net_libuv_transport_start_udp_receive_impl(
    VjNetLibuvTransportHandle handle);
VjNetLibuvUdpReceiveState net_libuv_transport_udp_receive_state_impl(
    VjNetLibuvTransportHandle handle);
size_t net_libuv_transport_udp_datagram_count_impl(
    VjNetLibuvTransportHandle handle);
size_t net_libuv_transport_udp_queued_receive_bytes_impl(
    VjNetLibuvTransportHandle handle);
size_t net_libuv_transport_udp_next_datagram_size_impl(
    VjNetLibuvTransportHandle handle);
size_t net_libuv_transport_udp_receive_copy_impl(
    VjNetLibuvTransportHandle handle, void* output, size_t capacity,
    char* sender_host, size_t sender_host_capacity, int* sender_port);
size_t net_libuv_transport_udp_receive_high_water_impl(void);
VjNetLibuvDnsHandle net_libuv_transport_resolve_dns_impl(
    const char* hostname);
bool net_libuv_transport_cancel_dns_impl(VjNetLibuvDnsHandle handle);
VjNetLibuvDnsState net_libuv_transport_dns_state_impl(
    VjNetLibuvDnsHandle handle);
int net_libuv_transport_dns_error_impl(VjNetLibuvDnsHandle handle);
size_t net_libuv_transport_dns_address_count_impl(
    VjNetLibuvDnsHandle handle);
size_t net_libuv_transport_dns_address_copy_impl(
    VjNetLibuvDnsHandle handle, size_t index, char* output, size_t capacity);

/** Process diagnostics used by lifecycle acceptance tests. */
size_t net_libuv_transport_realm_count_impl(void);
size_t net_libuv_transport_shutdown_count_impl(void);
size_t net_libuv_transport_listener_count_impl(void);
size_t net_libuv_transport_connection_count_impl(void);
size_t net_libuv_transport_udp_count_impl(void);

} // namespace vj::net
