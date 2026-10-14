#pragma once
/**
 * @file log_bridge_impl.hpp
 * @brief C++20 std.log bridge implementation hooks.
 *
 * Backing implementation in `src/runtime/log_bridge.cpp`; C callers use
 * `log_bridge_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdbool.h>

namespace vj::runtime {

void log_bridge_ensure_default_impl(void);
bool log_bridge_emit_impl(const char* level, const char* logger_name, const char* message);
bool log_bridge_set_level_impl(const char* level);
const char* log_bridge_get_level_impl(void);
void log_bridge_flush_impl(void);
void log_bridge_use_capture_impl(int enabled);
size_t log_bridge_capture_count_impl(void);
const char* log_bridge_capture_at_impl(size_t index);
void log_bridge_capture_clear_impl(void);

}  // namespace vj::runtime
