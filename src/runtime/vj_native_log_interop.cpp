/** @file vj_native_log_interop.cpp */
#include "vj/runtime/vj_native_log_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
bool vj_log_emit(const VjNativeString* level, const VjNativeString* logger,
                 const VjNativeString* message) {
    return vj::runtime::log_emit_impl(level, logger, message);
}

bool vj_log_set_level(const VjNativeString* level) {
    return vj::runtime::log_set_level_impl(level);
}

VjNativeString* vj_log_get_level(void) {
    return vj::runtime::log_get_level_impl();
}

bool vj_log_flush(void) {
    return vj::runtime::log_flush_impl();
}

bool vj_log_configure_default(void) {
    return vj::runtime::log_configure_default_impl();
}

bool vj_log_use_capture(int64_t enabled) {
    return vj::runtime::log_use_capture_impl(enabled);
}

int64_t vj_log_capture_count(void) {
    return vj::runtime::log_capture_count_impl();
}

VjNativeString* vj_log_capture_at(int64_t index) {
    return vj::runtime::log_capture_at_impl(index);
}

bool vj_log_capture_clear(void) {
    return vj::runtime::log_capture_clear_impl();
}
}
