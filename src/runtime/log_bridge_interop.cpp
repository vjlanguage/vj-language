/**
 * @file log_bridge_interop.cpp
 * @brief C ABI bridge for the C++20 std.log bridge.
 */

#include "vj/runtime/log_bridge_impl.hpp"
#include "vj/log_bridge.hpp"

namespace vj::runtime {

void log_bridge_ensure_default(void) {
    log_bridge_ensure_default_impl();
}

bool log_bridge_emit(const char* level, const char* logger_name, const char* message) {
    return log_bridge_emit_impl(level, logger_name, message);
}

bool log_bridge_set_level(const char* level) {
    return log_bridge_set_level_impl(level);
}

const char* log_bridge_get_level(void) {
    return log_bridge_get_level_impl();
}

void log_bridge_flush(void) {
    log_bridge_flush_impl();
}

void log_bridge_use_capture(int enabled) {
    log_bridge_use_capture_impl(enabled);
}

size_t log_bridge_capture_count(void) {
    return log_bridge_capture_count_impl();
}

const char* log_bridge_capture_at(size_t index) {
    return log_bridge_capture_at_impl(index);
}

void log_bridge_capture_clear(void) {
    log_bridge_capture_clear_impl();
}

}  // namespace vj::runtime
