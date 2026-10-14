#pragma once
/**
 * @file debug.hpp
 * @brief C++20 debug/logging implementation hooks.
 *
 * @namespace vj::utils
 * @see debug_interop.cpp
 */

#include "vj/debug.hpp"

namespace vj::utils {

void debug_init_impl();
void debug_shutdown_impl();
VJDebugConfig* debug_get_config_impl();
void debug_set_level_impl(VJLogLevel level);
VJLogLevel debug_get_level_impl();
void debug_set_colors_impl(bool enabled);
void debug_set_timestamp_impl(bool enabled);
void debug_set_location_impl(bool enabled);
void debug_set_output_impl(FILE* stream);
void debug_set_file_impl(const char* filename);
void debug_set_prefix_impl(const char* prefix);
bool debug_is_enabled_impl(VJLogLevel level);
const char* debug_level_name_impl(VJLogLevel level);
void debug_logv_impl(VJLogLevel level, const char* file, int line, const char* func,
                     const char* fmt, va_list args);
void debug_log_impl(VJLogLevel level, const char* file, int line, const char* func, const char* fmt,
                    ...);
void debug_hexdump_impl(VJLogLevel level, const char* file, int line, const char* func,
                        const void* data, size_t size, const char* label);

}  // namespace vj::utils
