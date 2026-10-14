/**
 * @file vj_logger_interop.cpp
 * @brief C ABI bridge for the C++20 unified logger facade.
 */

#include "vj/utils/vj_logger_impl.hpp"
#include "vj/vj_logger.hpp"

void vj_log_init(void) {
    vj::utils::vj_log_init_impl();
}

void vj_log_shutdown(void) {
    vj::utils::vj_log_shutdown_impl();
}

void vj_log_trace(const char* msg) {
    vj::utils::vj_log_trace_impl(msg);
}

void vj_log_debug(const char* msg) {
    vj::utils::vj_log_debug_impl(msg);
}

void vj_log_info(const char* msg) {
    vj::utils::vj_log_info_impl(msg);
}

void vj_log_warn(const char* msg) {
    vj::utils::vj_log_warn_impl(msg);
}

void vj_log_error(const char* msg) {
    vj::utils::vj_log_error_impl(msg);
}
