/** @file vj_native_socket_interop.cpp */
#include "vj/runtime/vj_native_socket_impl.hpp"

extern "C" {
int64_t vj_native_socket_listen_tcp(const VjNativeString* host, int64_t port) {
    return vj::runtime::native_socket_listen_tcp_impl(host, port);
}
int64_t vj_native_socket_local_port(uint64_t handle) {
    return vj::runtime::native_socket_local_port_impl(handle);
}
int64_t vj_native_socket_accept_tcp(uint64_t handle, int64_t timeout_ms) {
    return vj::runtime::native_socket_accept_tcp_impl(handle, timeout_ms);
}
int64_t vj_native_socket_connect_tcp(const VjNativeString* host, int64_t port,
                                     int64_t timeout_ms) {
    return vj::runtime::native_socket_connect_tcp_impl(host, port, timeout_ms);
}
int64_t vj_native_socket_read_tcp(uint64_t handle, int64_t max_bytes, int64_t timeout_ms) {
    return vj::runtime::native_socket_read_tcp_impl(handle, max_bytes, timeout_ms);
}
int64_t vj_native_socket_write_tcp(uint64_t handle, const VjNativeString* data) {
    return vj::runtime::native_socket_write_tcp_impl(handle, data);
}
bool vj_native_socket_shutdown_write(uint64_t handle) {
    return vj::runtime::native_socket_shutdown_write_impl(handle);
}
bool vj_native_socket_close(uint64_t handle) {
    return vj::runtime::native_socket_close_impl(handle);
}
bool vj_native_socket_is_listener(uint64_t handle) {
    return vj::runtime::native_socket_is_listener_impl(handle);
}
bool vj_native_socket_is_connection(uint64_t handle) {
    return vj::runtime::native_socket_is_connection_impl(handle);
}
bool vj_native_socket_is_udp(uint64_t handle) {
    return vj::runtime::native_socket_is_udp_impl(handle);
}
int64_t vj_native_socket_bind_udp(const VjNativeString* host, int64_t port) {
    return vj::runtime::native_socket_bind_udp_impl(host, port);
}
int64_t vj_native_socket_send_to(uint64_t handle, const VjNativeString* data,
                                 const VjNativeString* host, int64_t port) {
    return vj::runtime::native_socket_send_to_impl(handle, data, host, port);
}
int64_t vj_native_socket_recv_from(uint64_t handle, int64_t max_bytes, int64_t timeout_ms) {
    return vj::runtime::native_socket_recv_from_impl(handle, max_bytes, timeout_ms);
}
}
