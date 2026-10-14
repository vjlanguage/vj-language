#pragma once
#include "vj/startup_trace_event.h"
#include <chrono>
#include <cstring>
#include <string_view>

namespace vj::engine::cpp::product_detail {
inline void set_error(char* buffer, std::size_t size, std::string_view message) noexcept {
    if (buffer == nullptr || size == 0) return;
    const auto count = message.size() < size - 1 ? message.size() : size - 1;
    if (count != 0) std::memcpy(buffer, message.data(), count);
    buffer[count] = '\0';
}

class StartupPhaseTimer final {
public:
    StartupPhaseTimer(VjCppStartupTraceEventFn callback, void* context,
        const char* phase) noexcept
        : callback_(callback), context_(context), phase_(phase),
          started_(callback == nullptr ? Clock::time_point{} : Clock::now()) {}

    ~StartupPhaseTimer() { finish(); }

    void finish() noexcept {
        if (callback_ == nullptr) return;
        const auto duration = std::chrono::duration<double, std::milli>(
            Clock::now() - started_).count();
        callback_(context_, phase_, duration);
        callback_ = nullptr;
    }

private:
    using Clock = std::chrono::steady_clock;
    VjCppStartupTraceEventFn callback_;
    void* context_;
    const char* phase_;
    Clock::time_point started_;
};

} // namespace vj::engine::cpp::product_detail
