#pragma once

#include <stdbool.h>
#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

bool log_emit_impl(const VjNativeString* level, const VjNativeString* logger, const VjNativeString* message);
bool log_set_level_impl(const VjNativeString* level);
VjNativeString* log_get_level_impl(void);
bool log_flush_impl(void);
bool log_configure_default_impl(void);
bool log_use_capture_impl(int64_t enabled);
int64_t log_capture_count_impl(void);
VjNativeString* log_capture_at_impl(int64_t index);
bool log_capture_clear_impl(void);

}  // namespace vj::runtime
