/** @file vj_native_socket.cpp */

#include "vj/runtime/vj_native_socket_impl.hpp"
#include "runtime/vj_native_runtime.hpp"
#include "vj/runtime/vj_native_runtime_roots_runtime_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/runtime/vj_native_collections_runtime_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"
#include "../utils/vj_alloc.hpp"

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <new>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {

enum class NativeSocketKind : uint8_t {
    TCP_LISTENER = 1,
    TCP_CONNECTION = 2,
    UDP = 3,
};

struct NativeSocketRecord {
    VjNativeSocketHandle handle = VJ_NATIVE_SOCKET_HANDLE_INVALID;
    NativeSocketKind kind = NativeSocketKind::TCP_LISTENER;
    int fd = -1;
    bool closed = false;
    bool write_shutdown = false;
    int port = -1;
    char host[64] = {};
};

static std::mutex& native_socket_mutex() {
    // The aggregate native-runtime cleanup is an atexit owner. Keep the
    // registry synchronization object alive until that owner has drained it.
    static auto* mutex = new std::mutex();
    return *mutex;
}

static std::vector<NativeSocketRecord*>& native_sockets() {
    // The registry is drained by the same atexit owner; its container must
    // outlive C++ static destruction just like the mutex above.
    static auto* sockets = new std::vector<NativeSocketRecord*>();
    return *sockets;
}

VjNativeSocketHandle g_native_socket_next = 1;

static bool native_parse_ipv4(const char* host, int port, sockaddr_in* out) {
    // NOLINTBEGIN(misc-include-cleaner)
    if (!host || !out || port < 0 || port > 65535) return false;
    std::memset(out, 0, sizeof(*out));
    out->sin_family = AF_INET;
    out->sin_port = htons(static_cast<uint16_t>(port));
    return inet_pton(AF_INET, host, &out->sin_addr) == 1;
}

static int native_set_nonblocking(int fd, bool enabled) {
#ifndef _WIN32
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return -1;
    if (enabled) {
        flags |= O_NONBLOCK;
    } else {
        flags &= ~O_NONBLOCK;
    }
    return fcntl(fd, F_SETFL, flags);
#else
    (void)fd;
    (void)enabled;
    return -1;
#endif
}

static bool native_wait_fd(int fd, short events, int64_t timeout_ms) {
#ifndef _WIN32
    if (timeout_ms < 0) return false;
    pollfd pfd{};
    pfd.fd = fd;
    pfd.events = events;
    int const rc =
        poll(&pfd, 1, timeout_ms > 0x7fffffff ? 0x7fffffff : static_cast<int>(timeout_ms));
    return rc > 0 && (pfd.revents & events) != 0;
#else
    (void)fd;
    (void)events;
    (void)timeout_ms;
    return false;
#endif
}

static int native_bound_port(int fd) {
#ifndef _WIN32
    sockaddr_in addr{};
    socklen_t len = sizeof(addr);
    if (getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &len) != 0) return -1;
    return ntohs(addr.sin_port);
#else
    (void)fd;
    return -1;
#endif
}

static NativeSocketRecord* native_socket_find_locked(VjNativeSocketHandle handle) {
    for (NativeSocketRecord* record : native_sockets()) {
        if (record && record->handle == handle) return record;
    }
    return nullptr;
}

static VjNativeSocketHandle native_socket_register(NativeSocketKind kind, int fd, const char* host,
                                                   int port) {
    auto* record = new (std::nothrow) NativeSocketRecord();
    if (!record) {
#ifndef _WIN32
        ::close(fd);
#endif
        return VJ_NATIVE_SOCKET_HANDLE_INVALID;
    }
    vj::runtime::native_register_runtime_cleanup_impl();
    std::lock_guard<std::mutex> const lock(native_socket_mutex());
    record->handle = g_native_socket_next++;
    if (record->handle == VJ_NATIVE_SOCKET_HANDLE_INVALID) record->handle = g_native_socket_next++;
    record->kind = kind;
    record->fd = fd;
    record->port = port > 0 ? port : native_bound_port(fd);
    if (host && host[0]) std::snprintf(record->host, sizeof(record->host), "%s", host);
    native_sockets().push_back(record);
    return record->handle;
}

static NativeSocketRecord* native_socket_live(VjNativeSocketHandle handle, NativeSocketKind kind) {
    std::lock_guard<std::mutex> const lock(native_socket_mutex());
    NativeSocketRecord* record = native_socket_find_locked(handle);
    if (!record || record->closed || record->fd < 0 || record->kind != kind) return nullptr;
    return record;
}

static void native_socket_release_record(NativeSocketRecord* record) {
    if (!record || record->closed) return;
#ifndef _WIN32
    if (record->fd >= 0) ::close(record->fd);
#else
    if (record->fd >= 0) closesocket(static_cast<SOCKET>(record->fd));
#endif
    record->fd = -1;
    record->closed = true;
}

}  // namespace
namespace vj::runtime {
// NOLINTEND(misc-include-cleaner)

// NOLINTBEGIN(misc-include-cleaner)
int64_t native_socket_listen_tcp_impl(const VjNativeString* host, int64_t port) {
#ifdef _WIN32
    (void)host;
    (void)port;
    return native_null_bits_impl();
#else
    if (!host || std::strlen(host->chars) != (size_t)host->length || port < 0 || port > 65535) {
        return native_null_bits_impl();
    }
    sockaddr_in addr{};
    if (!native_parse_ipv4(host->chars, static_cast<int>(port), &addr)) {
        return native_null_bits_impl();
    }
    int const fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return native_null_bits_impl();
    int yes = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 || listen(fd, 16) != 0) {
        ::close(fd);
        return native_null_bits_impl();
    }
    VjNativeSocketHandle const handle = native_socket_register(NativeSocketKind::TCP_LISTENER, fd,
                                                               host->chars, static_cast<int>(port));
    return handle == VJ_NATIVE_SOCKET_HANDLE_INVALID ? native_null_bits_impl() : static_cast<int64_t>(handle);
#endif
}

int64_t native_socket_local_port_impl(VjNativeSocketHandle handle) {
    std::lock_guard<std::mutex> const lock(native_socket_mutex());
    NativeSocketRecord const* record = native_socket_find_locked(handle);
    if (!record || record->closed) return -1;
    return record->port;
}

int64_t native_socket_accept_tcp_impl(VjNativeSocketHandle handle, int64_t timeout_ms) {
#ifdef _WIN32
    (void)handle;
    (void)timeout_ms;
    return native_null_bits_impl();
#else
    if (timeout_ms < 0) return native_null_bits_impl();
    NativeSocketRecord const* listener = native_socket_live(handle, NativeSocketKind::TCP_LISTENER);
    if (!listener) return native_null_bits_impl();
    if (!native_wait_fd(listener->fd, POLLIN, timeout_ms)) return native_null_bits_impl();
    sockaddr_in peer{};
    socklen_t len = sizeof(peer);
    int const fd = accept(listener->fd, reinterpret_cast<sockaddr*>(&peer), &len);
    if (fd < 0) return native_null_bits_impl();
    char host[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, &peer.sin_addr, host, sizeof(host));
    VjNativeSocketHandle const accepted =
        native_socket_register(NativeSocketKind::TCP_CONNECTION, fd, host, ntohs(peer.sin_port));
    return accepted == VJ_NATIVE_SOCKET_HANDLE_INVALID ? native_null_bits_impl()
                                                      : static_cast<int64_t>(accepted);
#endif
}

int64_t native_socket_connect_tcp_impl(const VjNativeString* host, int64_t port, int64_t timeout_ms) {
#ifdef _WIN32
    (void)host;
    (void)port;
    (void)timeout_ms;
    return native_null_bits_impl();
#else
    if (!host || std::strlen(host->chars) != (size_t)host->length || port < 0 || port > 65535 ||
        timeout_ms < 0) {
        return native_null_bits_impl();
    }
    sockaddr_in addr{};
    if (!native_parse_ipv4(host->chars, static_cast<int>(port), &addr)) {
        return native_null_bits_impl();
    }
    int const fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return native_null_bits_impl();
    if (native_set_nonblocking(fd, true) != 0) {
        ::close(fd);
        return native_null_bits_impl();
    }
    int const rc = connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if (rc != 0 && errno != EINPROGRESS) {
        ::close(fd);
        return native_null_bits_impl();
    }
    if (rc != 0) {
        if (!native_wait_fd(fd, POLLOUT, timeout_ms)) {
            ::close(fd);
            return native_null_bits_impl();
        }
        int err = 0;
        socklen_t len = sizeof(err);
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) != 0 || err != 0) {
            ::close(fd);
            return native_null_bits_impl();
        }
    }
    (void)native_set_nonblocking(fd, false);
    VjNativeSocketHandle const connected = native_socket_register(
        NativeSocketKind::TCP_CONNECTION, fd, host->chars, static_cast<int>(port));
    return connected == VJ_NATIVE_SOCKET_HANDLE_INVALID ? native_null_bits_impl()
                                                       : static_cast<int64_t>(connected);
#endif
}

int64_t native_socket_read_tcp_impl(VjNativeSocketHandle handle, int64_t max_bytes, int64_t timeout_ms) {
#ifdef _WIN32
    (void)handle;
    (void)max_bytes;
    (void)timeout_ms;
    return native_null_bits_impl();
#else
    if (max_bytes <= 0 || max_bytes > INT64_C(1024) * 1024 || timeout_ms < 0) return native_null_bits_impl();
    NativeSocketRecord const* conn = native_socket_live(handle, NativeSocketKind::TCP_CONNECTION);
    if (!conn) return native_null_bits_impl();
    if (!native_wait_fd(conn->fd, POLLIN, timeout_ms)) return native_null_bits_impl();
    std::vector<char> buffer(static_cast<size_t>(max_bytes));
    ssize_t const n = ::read(conn->fd, buffer.data(), buffer.size());
    if (n < 0) return native_null_bits_impl();
    VjNativeString* text = native_make_string_impl(buffer.data(), static_cast<size_t>(n));
    int64_t const boxed = vj_box_string_value(text);
    vj_heap_free(text);
    return boxed;
#endif
}

int64_t native_socket_write_tcp_impl(VjNativeSocketHandle handle, const VjNativeString* data) {
#ifdef _WIN32
    (void)handle;
    (void)data;
    return -1;
#else
    if (!data || std::strlen(data->chars) != (size_t)data->length) return -1;
    NativeSocketRecord const* conn = native_socket_live(handle, NativeSocketKind::TCP_CONNECTION);
    if (!conn || conn->write_shutdown) return -1;
    ssize_t const n = ::write(conn->fd, data->chars, static_cast<size_t>(data->length));
    return n < 0 ? -1 : static_cast<int64_t>(n);
#endif
}

bool native_socket_shutdown_write_impl(VjNativeSocketHandle handle) {
#ifdef _WIN32
    (void)handle;
    return false;
#else
    NativeSocketRecord* conn = native_socket_live(handle, NativeSocketKind::TCP_CONNECTION);
    if (!conn) return false;
    if (conn->write_shutdown) return true;
    if (shutdown(conn->fd, SHUT_WR) != 0) return false;
    conn->write_shutdown = true;
    return true;
#endif
}

bool native_socket_close_impl(VjNativeSocketHandle handle) {
    std::lock_guard<std::mutex> const lock(native_socket_mutex());
    NativeSocketRecord* record = native_socket_find_locked(handle);
    if (!record) return false;
    if (record->closed) return true;
    native_socket_release_record(record);
    return true;
}

void native_socket_cleanup_impl(void) {
    std::lock_guard<std::mutex> const lock(native_socket_mutex());
    for (NativeSocketRecord* record : native_sockets()) {
        native_socket_release_record(record);
        delete record;
    }
    native_sockets().clear();
}

bool native_socket_is_listener_impl(VjNativeSocketHandle handle) {
    std::lock_guard<std::mutex> const lock(native_socket_mutex());
    NativeSocketRecord const* record = native_socket_find_locked(handle);
    return (record != nullptr) && !record->closed && record->kind == NativeSocketKind::TCP_LISTENER;
}

bool native_socket_is_connection_impl(VjNativeSocketHandle handle) {
    std::lock_guard<std::mutex> const lock(native_socket_mutex());
    NativeSocketRecord const* record = native_socket_find_locked(handle);
    return (record != nullptr) && !record->closed &&
           record->kind == NativeSocketKind::TCP_CONNECTION;
}

bool native_socket_is_udp_impl(VjNativeSocketHandle handle) {
    std::lock_guard<std::mutex> const lock(native_socket_mutex());
    NativeSocketRecord const* record = native_socket_find_locked(handle);
    return (record != nullptr) && !record->closed && record->kind == NativeSocketKind::UDP;
}

int64_t native_socket_bind_udp_impl(const VjNativeString* host, int64_t port) {
#ifdef _WIN32
    (void)host;
    (void)port;
    return native_null_bits_impl();
#else
    if (!host || std::strlen(host->chars) != (size_t)host->length || port < 0 || port > 65535) {
        return native_null_bits_impl();
    }
    sockaddr_in addr{};
    if (!native_parse_ipv4(host->chars, static_cast<int>(port), &addr)) {
        return native_null_bits_impl();
    }
    int const fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return native_null_bits_impl();
    int yes = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        ::close(fd);
        return native_null_bits_impl();
    }
    VjNativeSocketHandle const handle =
        native_socket_register(NativeSocketKind::UDP, fd, host->chars, static_cast<int>(port));
    return handle == VJ_NATIVE_SOCKET_HANDLE_INVALID ? native_null_bits_impl() : static_cast<int64_t>(handle);
#endif
}

int64_t native_socket_send_to_impl(VjNativeSocketHandle handle, const VjNativeString* data,
                          const VjNativeString* host, int64_t port) {
#ifdef _WIN32
    (void)handle;
    (void)data;
    (void)host;
    (void)port;
    return -1;
#else
    if (!data || !host || std::strlen(data->chars) != (size_t)data->length ||
        std::strlen(host->chars) != (size_t)host->length || port < 0 || port > 65535) {
        return -1;
    }
    NativeSocketRecord const* socket = native_socket_live(handle, NativeSocketKind::UDP);
    if (!socket) return -1;
    sockaddr_in addr{};
    if (!native_parse_ipv4(host->chars, static_cast<int>(port), &addr)) return -1;
    ssize_t const n = sendto(socket->fd, data->chars, static_cast<size_t>(data->length), 0,
                             reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    return n < 0 ? -1 : static_cast<int64_t>(n);
#endif
}

int64_t native_socket_recv_from_impl(VjNativeSocketHandle handle, int64_t max_bytes, int64_t timeout_ms) {
#ifdef _WIN32
    (void)handle;
    (void)max_bytes;
    (void)timeout_ms;
    return native_null_bits_impl();
#else
    if (max_bytes <= 0 || max_bytes > INT64_C(1024) * 1024 || timeout_ms < 0) return native_null_bits_impl();
    NativeSocketRecord const* socket = native_socket_live(handle, NativeSocketKind::UDP);
    if (!socket) return native_null_bits_impl();
    if (!native_wait_fd(socket->fd, POLLIN, timeout_ms)) return native_null_bits_impl();
    std::vector<char> buffer(static_cast<size_t>(max_bytes));
    sockaddr_in peer{};
    socklen_t len = sizeof(peer);
    ssize_t const n = recvfrom(socket->fd, buffer.data(), buffer.size(), 0,
                               reinterpret_cast<sockaddr*>(&peer), &len);
    if (n < 0) return native_null_bits_impl();
    char host[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, &peer.sin_addr, host, sizeof(host));
    int64_t const object = vj_rt_object_new(3);
    if (!object) return native_null_bits_impl();
    const char* const names[] = {"data", "host", "port"};
    VjNativeString* data = native_make_string_impl(buffer.data(), static_cast<size_t>(n));
    VjNativeString* host_str = native_make_string_cstr_impl(host);
    vj_rt_object_set_field_name(object, 0, names[0]);
    vj_rt_object_set_field(object, 0, vj_box_string_value(data));
    vj_heap_free(data);
    vj_rt_object_set_field_name(object, 1, names[1]);
    vj_rt_object_set_field(object, 1, vj_box_string_value(host_str));
    vj_heap_free(host_str);
    vj_rt_object_set_field_name(object, 2, names[2]);
    vj_rt_object_set_field(object, 2, native_box_int_value_impl(ntohs(peer.sin_port)));
    return native_track_returned_aggregate_impl(native_box_object_bits_impl(object));
#endif
}

// NOLINTEND(misc-include-cleaner)


}  // namespace vj::runtime
