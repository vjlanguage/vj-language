#pragma once

/** C++20 ownership wrapper for the debug server handle. */

#include "vj/debug_server.hpp"

#include <type_traits>

namespace vj {

class DebugServerGuard final {
   public:
    explicit DebugServerGuard(::VjDebugServer* server = nullptr) noexcept : server_(server) {}
    ~DebugServerGuard() noexcept { reset(); }

    DebugServerGuard(const DebugServerGuard&) = delete;
    DebugServerGuard& operator=(const DebugServerGuard&) = delete;
    DebugServerGuard(DebugServerGuard&& other) noexcept : server_(other.release()) {}
    DebugServerGuard& operator=(DebugServerGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::VjDebugServer* raw() const noexcept { return server_; }
    [[nodiscard]] ::VjDebugServer* release() noexcept {
        ::VjDebugServer* result = server_;
        server_ = nullptr;
        return result;
    }
    void reset(::VjDebugServer* server = nullptr) noexcept {
        if (server_) vj_debug_server_destroy(server_);
        server_ = server;
    }

   private:
    ::VjDebugServer* server_ = nullptr;
};

static_assert(!std::is_copy_constructible_v<DebugServerGuard>);
static_assert(std::is_move_constructible_v<DebugServerGuard>);

}  // namespace vj
