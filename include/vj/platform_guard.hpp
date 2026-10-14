#pragma once
/**
 * @file platform_guard.hpp
 * @brief RAII helpers for platform mutex, dylib, and socket handles.
 *
 * @namespace vj
 * @see platform.h
 */

#include "vj/platform.hpp"
#include "vj/runtime/ownership.hpp"

#include <utility>

namespace vj {

/** Locks an initialized mutex for the guard's lifetime. */
class MutexLockGuard {
   public:
    explicit MutexLockGuard(VjPlatformMutex* mutex) : mutex_(mutex) {
        if (mutex_) {
            vj_mutex_lock(mutex_);
        }
    }

    ~MutexLockGuard() {
        if (mutex_) {
            vj_mutex_unlock(mutex_);
        }
    }

    MutexLockGuard(const MutexLockGuard&) = delete;
    MutexLockGuard& operator=(const MutexLockGuard&) = delete;

   private:
    VjPlatformMutex* mutex_;
};

/** Opens a dynamic library and closes it on scope exit. */
class DylibGuard {
   public:
    static_assert(runtime::ownership::ResourceHandleOwnership::os_handle ==
                  runtime::ownership::HandleTransfer::MoveOnly);

    explicit DylibGuard(const char* path) : lib_(vj_dylib_open(path)) {}

    ~DylibGuard() {
        if (lib_) {
            vj_dylib_close(lib_);
        }
    }

    DylibGuard(DylibGuard&& other) noexcept : lib_(std::exchange(other.lib_, nullptr)) {}

    DylibGuard& operator=(DylibGuard&& other) noexcept {
        if (this != &other) {
            if (lib_) {
                vj_dylib_close(lib_);
            }
            lib_ = std::exchange(other.lib_, nullptr);
        }
        return *this;
    }

    DylibGuard(const DylibGuard&) = delete;
    DylibGuard& operator=(const DylibGuard&) = delete;

    [[nodiscard]] VjDylib get() const noexcept {
        return lib_;
    }

    explicit operator bool() const noexcept {
        return lib_ != nullptr;
    }

    [[nodiscard]] VjDylib release() noexcept {
        return std::exchange(lib_, nullptr);
    }

   private:
    VjDylib lib_ = nullptr;
};

/** Closes a platform socket on scope exit. */
class SocketGuard {
   public:
    explicit SocketGuard(VjSocket socket) : socket_(socket) {}

    ~SocketGuard() {
        if (socket_ != VJ_INVALID_SOCKET) {
            vj_socket_close(socket_);
        }
    }

    SocketGuard(SocketGuard&& other) noexcept : socket_(std::exchange(other.socket_, VJ_INVALID_SOCKET)) {}

    SocketGuard& operator=(SocketGuard&& other) noexcept {
        if (this != &other) {
            if (socket_ != VJ_INVALID_SOCKET) {
                vj_socket_close(socket_);
            }
            socket_ = std::exchange(other.socket_, VJ_INVALID_SOCKET);
        }
        return *this;
    }

    SocketGuard(const SocketGuard&) = delete;
    SocketGuard& operator=(const SocketGuard&) = delete;

    [[nodiscard]] VjSocket get() const noexcept {
        return socket_;
    }

    [[nodiscard]] VjSocket release() noexcept {
        return std::exchange(socket_, VJ_INVALID_SOCKET);
    }

   private:
    VjSocket socket_ = VJ_INVALID_SOCKET;
};

}  // namespace vj
