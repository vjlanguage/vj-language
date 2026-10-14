#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

int64_t native_socket_listen_tcp_impl(const VjNativeString* host, int64_t port);
int64_t native_socket_local_port_impl(uint64_t handle);
int64_t native_socket_accept_tcp_impl(uint64_t handle, int64_t timeout_ms);
int64_t native_socket_connect_tcp_impl(const VjNativeString* host, int64_t port,
                                       int64_t timeout_ms);
int64_t native_socket_read_tcp_impl(uint64_t handle, int64_t max_bytes, int64_t timeout_ms);
int64_t native_socket_write_tcp_impl(uint64_t handle, const VjNativeString* data);
bool native_socket_shutdown_write_impl(uint64_t handle);
bool native_socket_close_impl(uint64_t handle);
void native_socket_cleanup_impl(void);
bool native_socket_is_listener_impl(uint64_t handle);
bool native_socket_is_connection_impl(uint64_t handle);
bool native_socket_is_udp_impl(uint64_t handle);
int64_t native_socket_bind_udp_impl(const VjNativeString* host, int64_t port);
int64_t native_socket_send_to_impl(uint64_t handle, const VjNativeString* data,
                                   const VjNativeString* host, int64_t port);
int64_t native_socket_recv_from_impl(uint64_t handle, int64_t max_bytes, int64_t timeout_ms);

}  // namespace vj::runtime
