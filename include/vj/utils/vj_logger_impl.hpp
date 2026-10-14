#pragma once
/**
 * @file vj_logger_impl.hpp
 * @brief C++20 unified logger facade implementation hooks.
 *
 * Backing implementation in `src/utils/vj_logger.cpp`; C callers use
 * `vj_logger_interop.cpp`.
 *
 * @namespace vj::utils
 * @see vj_logger_interop.cpp
 */

namespace vj::utils {

void vj_log_init_impl(void);
void vj_log_shutdown_impl(void);
void vj_log_trace_impl(const char* msg);
void vj_log_debug_impl(const char* msg);
void vj_log_info_impl(const char* msg);
void vj_log_warn_impl(const char* msg);
void vj_log_error_impl(const char* msg);

}  // namespace vj::utils
