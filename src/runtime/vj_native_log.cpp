/** @file vj_native_log.cpp */
#include "vj/runtime/vj_native_log_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"

#include <cstring>

#include "vj/log_bridge.hpp"

#include "runtime/vj_native_runtime.hpp"

namespace vj::runtime {

namespace {

const char* cstr(const VjNativeString* value) {
    return value ? value->chars : "";
}

}  // namespace

bool log_emit_impl(const VjNativeString* level, const VjNativeString* logger,
                   const VjNativeString* message) {
    return log_bridge_emit(cstr(level), cstr(logger), cstr(message));
}

bool log_set_level_impl(const VjNativeString* level) {
    return log_bridge_set_level(cstr(level));
}

VjNativeString* log_get_level_impl(void) {
    const char* level = log_bridge_get_level();
    if (!level) {
        level = "info";
    }
    return native_make_string_impl(level, std::strlen(level));
}

bool log_flush_impl(void) {
    log_bridge_flush();
    return true;
}

bool log_configure_default_impl(void) {
    log_bridge_ensure_default();
    return true;
}

bool log_use_capture_impl(int64_t enabled) {
    log_bridge_use_capture(static_cast<int>(enabled));
    return true;
}

int64_t log_capture_count_impl(void) {
    return static_cast<int64_t>(log_bridge_capture_count());
}

VjNativeString* log_capture_at_impl(int64_t index) {
    if (index < 0) {
        return native_make_string_impl("", 0);
    }
    const char* line = log_bridge_capture_at(static_cast<size_t>(index));
    if (!line) {
        line = "";
    }
    return native_make_string_impl(line, std::strlen(line));
}

bool log_capture_clear_impl(void) {
    log_bridge_capture_clear();
    return true;
}

}  // namespace vj::runtime
