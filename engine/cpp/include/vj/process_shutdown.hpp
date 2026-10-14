#pragma once
#include "vj/host_loop.hpp"
#include <atomic>
#include <cerrno>
#include <functional>
#include <stdexcept>
#include <thread>
#ifndef _WIN32
#include <csignal>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace vj::engine::cpp {
// Standalone process policy. Embedders must explicitly opt in. The signal
// handler writes only to a nonblocking pipe; a normal thread wakes HostLoop.
class ProcessShutdown final {
public:
    ProcessShutdown(HostLoop& loop, std::function<void()> pump) : loop_(loop) {
#ifndef _WIN32
        static_assert(std::atomic<int>::is_always_lock_free);
        static_assert(std::atomic<unsigned>::is_always_lock_free);
        if (pipe(pipe_) != 0) throw std::runtime_error("shutdown pipe creation failed");
        for (int fd : pipe_) {
            if (fcntl(fd, F_SETFD, FD_CLOEXEC) < 0) { cleanup_pipe();
                throw std::runtime_error("shutdown pipe close-on-exec failed"); }
        }
        if (fcntl(pipe_[1], F_SETFL, O_NONBLOCK) < 0) { cleanup_pipe();
            throw std::runtime_error("shutdown pipe nonblocking setup failed"); }
        if (owner_active_.exchange(true)) { cleanup_pipe();
            throw std::runtime_error("another standalone shutdown owner is active"); }
        signal_fd_.store(pipe_[1]);
        try {
            struct sigaction action{};
            action.sa_handler = receive;
            sigemptyset(&action.sa_mask);
            sigaddset(&action.sa_mask, SIGINT);
            sigaddset(&action.sa_mask, SIGTERM);
            action.sa_flags = SA_RESTART;
            if (sigaction(SIGINT, &action, &old_int_) != 0)
                throw std::runtime_error("SIGINT shutdown registration failed");
            int_installed_ = true;
            if (sigaction(SIGTERM, &action, &old_term_) != 0)
                throw std::runtime_error("SIGTERM shutdown registration failed");
            term_installed_ = true;
            loop_.watch(this, [this, pump = std::move(pump)] {
                if (requested()) pump();
            });
            watched_ = true;
            reader_ = std::thread([this] {
                while (!stopping_.load(std::memory_order_acquire)) {
                    char bytes[128];
                    const auto count = read(pipe_[0], bytes, sizeof(bytes));
                    if (count < 0 && errno == EINTR) continue;
                    if (stopping_.load(std::memory_order_acquire)) return;
                    if (count <= 0) { reader_failed_.store(true); loop_.wake(); return; }
                    requested_.store(true, std::memory_order_release);
                    loop_.wake();
                }
            });
        } catch (...) { cleanup(); throw; }
#else
        (void)pump;
        throw std::runtime_error("standalone graceful signal shutdown is not implemented on Windows");
#endif
    }
    ~ProcessShutdown() { cleanup(); }
    ProcessShutdown(const ProcessShutdown&) = delete;
    ProcessShutdown& operator=(const ProcessShutdown&) = delete;
    bool requested() const noexcept { return requested_.load(std::memory_order_acquire) || failed(); }
    bool failed() const noexcept { return reader_failed_.load(std::memory_order_acquire); }
private:
#ifndef _WIN32
    static void receive(int) noexcept {
        const int saved_errno = errno;
        handlers_.fetch_add(1);
        const int fd = signal_fd_.load();
        if (fd >= 0) {
            const char byte = 1;
            // EAGAIN means an earlier request remains queued. Retry EINTR.
            while (write(fd, &byte, 1) < 0 && errno == EINTR) {}
        }
        handlers_.fetch_sub(1);
        errno = saved_errno;
    }
    void cleanup_pipe() noexcept {
        for (int& fd : pipe_) { if (fd >= 0) close(fd); fd = -1; }
    }
    void cleanup() noexcept {
        // Withdraw the descriptor before waiting for handlers that may have
        // read it. A late handler observes -1 and cannot touch a reused fd.
        signal_fd_.store(-1);
        if (term_installed_ && sigaction(SIGTERM, &old_term_, nullptr) != 0) std::terminate();
        if (int_installed_ && sigaction(SIGINT, &old_int_, nullptr) != 0) std::terminate();
        while (handlers_.load() != 0) std::this_thread::yield();
        stopping_.store(true, std::memory_order_release);
        // Wake a blocked reader without periodic polling. A full pipe already
        // contains a wakeup; both descriptors stay open until the reader joins.
        const char byte = 0;
        while (write(pipe_[1], &byte, 1) < 0 && errno == EINTR) {}
        if (reader_.joinable()) reader_.join();
        if (watched_) loop_.unwatch(this);
        cleanup_pipe();
        owner_active_.store(false);
    }
    inline static std::atomic<int> signal_fd_{-1};
    inline static std::atomic<unsigned> handlers_{0};
    inline static std::atomic<bool> owner_active_{false};
    int pipe_[2]{-1, -1};
    struct sigaction old_int_{}, old_term_{};
    bool int_installed_ = false, term_installed_ = false, watched_ = false;
#else
    void cleanup() noexcept {}
#endif
    HostLoop& loop_;
    std::thread reader_;
    std::atomic<bool> stopping_{false}, requested_{false}, reader_failed_{false};
};
}
