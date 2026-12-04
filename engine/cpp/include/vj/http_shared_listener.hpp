#pragma once

#ifndef _WIN32
#include "vj/http_connection_dispatcher.hpp"
#include "App.h"
#include <exception>
#include <sys/socket.h>

namespace vj::engine::cpp {

// uSockets invokes pre-open on the listener's event-loop thread. The hook
// transfers the accepted descriptor before the listener creates HTTP state.
class HttpSharedListener final {
    inline static thread_local HttpSharedListener* active_ = nullptr;
    HostLoop& loop_;
    HttpConnectionDispatcher dispatcher_;
    uWS::App app_;
    us_listen_socket_t* listener_ = nullptr;
    std::exception_ptr dispatch_failure_;

    static int handoff(int descriptor) noexcept {
        auto& listener = *active_;
        try {
            // Linux uSockets accepts with SOCK_NONBLOCK | SOCK_CLOEXEC
            // before invoking pre-open. Other platforms retain descriptor setup.
#if defined(__linux__) && defined(SOCK_NONBLOCK) && defined(SOCK_CLOEXEC)
            (void)listener.dispatcher_.dispatch(descriptor, true);
#else
            (void)listener.dispatcher_.dispatch(descriptor);
#endif
        } catch (...) {
            if (!listener.dispatch_failure_) {
                listener.dispatch_failure_ = std::current_exception();
                listener.loop_.wake();
            }
        }
        return -1;
    }

public:
    HttpSharedListener(HostLoop& loop, HttpConnectionDispatcher dispatcher)
        : loop_(loop), dispatcher_(std::move(dispatcher)) {
        loop_.check_owner();
    }
    HttpSharedListener(const HttpSharedListener&) = delete;
    HttpSharedListener& operator=(const HttpSharedListener&) = delete;
    ~HttpSharedListener() { close(); }

    bool listen(const std::string& host, unsigned port, std::string& error) {
        loop_.check_owner();
        error.clear();
        if (active_ || port > 65535 || host.find('\0') != std::string::npos) {
            error = "shared HTTP listener requires an idle owner and valid endpoint";
            return false;
        }
        app_.preOpen(handoff).listen(host, static_cast<int>(port), LIBUS_LISTEN_EXCLUSIVE_PORT,
            [this](auto* socket) { listener_ = socket; });
        if (!listener_) {
            error = "shared HTTP listener bind failed";
            return false;
        }
        active_ = this;
        return true;
    }

    unsigned port() const {
        loop_.check_owner();
        return listener_ ? static_cast<unsigned>(
            us_socket_local_port(0, reinterpret_cast<us_socket_t*>(listener_))) : 0;
    }

    void close() {
        loop_.check_owner();
        if (!listener_) return;
        us_listen_socket_close(0, std::exchange(listener_, nullptr));
        active_ = nullptr;
    }

    void rethrow_dispatch_failure() const {
        loop_.check_owner();
        if (dispatch_failure_) std::rethrow_exception(dispatch_failure_);
    }
};

} // namespace vj::engine::cpp
#endif
