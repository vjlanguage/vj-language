/** @file vj_process_channel.cpp */

#include "vj/runtime/vj_process_channel.hpp"

#include <chrono>
#include <cerrno>
#include <climits>
#include <cstring>

#ifndef _WIN32
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace vj::runtime {

#ifndef _WIN32
namespace {

bool wait_for_channel(int fd, short events,
                      std::chrono::steady_clock::time_point deadline) noexcept {
    while (true) {
        auto const remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now());
        if (remaining.count() < 0) return false;
        int const timeout = remaining.count() > INT_MAX
            ? INT_MAX
            : static_cast<int>(remaining.count());
        pollfd descriptor{fd, static_cast<short>(events | POLLHUP | POLLERR), 0};
        int const ready = poll(&descriptor, 1, timeout);
        if (ready > 0) return (descriptor.revents & (events | POLLHUP | POLLERR)) != 0;
        if (ready == 0) return false;
        if (errno != EINTR) return false;
    }
}

bool write_exact(int fd, const char* data, std::size_t size,
                 std::chrono::steady_clock::time_point deadline) noexcept {
    std::size_t offset = 0;
    while (offset < size) {
        if (!wait_for_channel(fd, POLLOUT, deadline)) return false;
#ifdef MSG_NOSIGNAL
        ssize_t const written = send(fd, data + offset, size - offset, MSG_NOSIGNAL);
#else
        ssize_t const written = send(fd, data + offset, size - offset, 0);
#endif
        if (written > 0) {
            offset += static_cast<std::size_t>(written);
            continue;
        }
        if (written < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) {
            continue;
        }
        return false;
    }
    return true;
}

bool read_exact(int fd, char* data, std::size_t size,
                std::chrono::steady_clock::time_point deadline) noexcept {
    std::size_t offset = 0;
    while (offset < size) {
        if (!wait_for_channel(fd, POLLIN, deadline)) return false;
        ssize_t const received = read(fd, data + offset, size - offset);
        if (received > 0) {
            offset += static_cast<std::size_t>(received);
            continue;
        }
        if (received < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) {
            continue;
        }
        return false;
    }
    return true;
}

}  // namespace
#endif

bool process_channel_set_nonblocking(int fd) noexcept {
#ifdef _WIN32
    (void)fd;
    return false;
#else
    int const flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

bool process_channel_send_frame_fd(int fd, const char* data, std::size_t size,
                                   std::int64_t timeout_ms) noexcept {
#ifdef _WIN32
    (void)fd;
    (void)data;
    (void)size;
    (void)timeout_ms;
    return false;
#else
    if (fd < 0 || (!data && size != 0) || size > kProcessChannelMaxFrame || timeout_ms < 0) {
        return false;
    }
    std::uint32_t const length = static_cast<std::uint32_t>(size);
    char header[4] = {
        static_cast<char>((length >> 24) & 0xffU),
        static_cast<char>((length >> 16) & 0xffU),
        static_cast<char>((length >> 8) & 0xffU),
        static_cast<char>(length & 0xffU),
    };
    auto const deadline = std::chrono::steady_clock::now() +
        std::chrono::milliseconds(timeout_ms);
    return write_exact(fd, header, sizeof(header), deadline) &&
           write_exact(fd, data, size, deadline);
#endif
}

bool process_channel_receive_frame_fd(int fd, std::int64_t timeout_ms,
                                      std::int64_t max_bytes, std::string& out) noexcept {
#ifdef _WIN32
    (void)fd;
    (void)timeout_ms;
    (void)max_bytes;
    (void)out;
    return false;
#else
    if (fd < 0 || timeout_ms < 0 || max_bytes <= 0 ||
        max_bytes > static_cast<std::int64_t>(kProcessChannelMaxFrame)) return false;
    auto const deadline = std::chrono::steady_clock::now() +
        std::chrono::milliseconds(timeout_ms);
    char header[4] = {};
    if (!read_exact(fd, header, sizeof(header), deadline)) return false;
    std::uint32_t const length =
        (static_cast<std::uint32_t>(static_cast<unsigned char>(header[0])) << 24) |
        (static_cast<std::uint32_t>(static_cast<unsigned char>(header[1])) << 16) |
        (static_cast<std::uint32_t>(static_cast<unsigned char>(header[2])) << 8) |
        static_cast<std::uint32_t>(static_cast<unsigned char>(header[3]));
    if (length > static_cast<std::uint32_t>(max_bytes)) return false;
    out.assign(static_cast<std::size_t>(length), '\0');
    return length == 0 || read_exact(fd, out.data(), out.size(), deadline);
#endif
}

}  // namespace vj::runtime
