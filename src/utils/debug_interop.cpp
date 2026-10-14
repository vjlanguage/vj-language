// Stage 9 ownership warning: this is a non-canonical C ABI bridge. Check the
// VJ Language C++ source-layer root cause in the owning C++ debug implementation first;
// only edit this file when the exported bridge contract itself is broken.
// Compatibility-maintained only: keep this bridge synchronized with the
// canonical owner when ABI forwarding changes, but do not land primary
// behavior fixes here.

#include "vj/utils/debug.hpp"
#include "vj/debug.hpp"
#include <cstdarg>
#include <cstddef>
#include <cstdio>

void vj_debug_init(void) {
    vj::utils::debug_init_impl();
}

void vj_debug_shutdown(void) {
    vj::utils::debug_shutdown_impl();
}

VJDebugConfig* vj_debug_get_config(void) {
    return vj::utils::debug_get_config_impl();
}

void vj_debug_set_level(VJLogLevel level) {
    vj::utils::debug_set_level_impl(level);
}

VJLogLevel vj_debug_get_level(void) {
    return vj::utils::debug_get_level_impl();
}

void vj_debug_set_colors(bool enabled) {
    vj::utils::debug_set_colors_impl(enabled);
}

void vj_debug_set_timestamp(bool enabled) {
    vj::utils::debug_set_timestamp_impl(enabled);
}

void vj_debug_set_location(bool enabled) {
    vj::utils::debug_set_location_impl(enabled);
}

void vj_debug_set_output(FILE* stream) {
    vj::utils::debug_set_output_impl(stream);
}

void vj_debug_set_file(const char* filename) {
    vj::utils::debug_set_file_impl(filename);
}

void vj_debug_set_prefix(const char* prefix) {
    vj::utils::debug_set_prefix_impl(prefix);
}

bool vj_debug_is_enabled(VJLogLevel level) {
    return vj::utils::debug_is_enabled_impl(level);
}

const char* vj_debug_level_name(VJLogLevel level) {
    return vj::utils::debug_level_name_impl(level);
}

void vj_debug_logv(VJLogLevel level, const char* file, int line, const char* func, const char* fmt,
                   va_list args) {
    vj::utils::debug_logv_impl(level, file, line, func, fmt, args);
}

void vj_debug_log(VJLogLevel level, const char* file, int line, const char* func, const char* fmt,
                  ...) {
    va_list args;
    va_start(args, fmt);
    vj::utils::debug_logv_impl(level, file, line, func, fmt, args);
    va_end(args);
}

void vj_debug_hexdump(VJLogLevel level, const char* file, int line, const char* func,
                      const void* data, size_t size, const char* label) {
    vj::utils::debug_hexdump_impl(level, file, line, func, data, size, label);
}
