#pragma once

#include "vj/logging.hpp"

#include <cstdarg>

namespace vj::stdlib {

void vj_log_v_impl(VjLogger* logger, VjLogLevel level, const char* file, int line,
                   const char* func, const char* format, va_list args);

VjLogFormatter* vj_log_formatter_simple_impl(void);
VjLogFormatter* vj_log_formatter_detailed_impl(void);
VjLogFormatter* vj_log_formatter_json_impl(void);
VjLogFormatter* vj_log_formatter_pattern_impl(const char* pattern);
void vj_log_formatter_free_impl(VjLogFormatter* formatter);

VjLogHandler* vj_log_handler_console_impl(bool use_colors);
VjLogHandler* vj_log_handler_file_impl(const char* filepath, bool append);
VjLogHandler* vj_log_handler_rotating_file_impl(const char* filepath, size_t max_size,
                                                int max_files);
VjLogHandler* vj_log_handler_callback_impl(VjLogHandlerFunc* callback, void* user_data);
VjLogHandler* vj_log_handler_null_impl(void);
void vj_log_handler_free_impl(VjLogHandler* handler);
void vj_log_handler_set_level_impl(VjLogHandler* handler, VjLogLevel level);
void vj_log_handler_set_formatter_impl(VjLogHandler* handler, VjLogFormatter* formatter);

VjLogger* vj_logger_create_impl(const char* name);
void vj_logger_free_impl(VjLogger* logger);
const char* vj_logger_get_name_impl(VjLogger* logger);
void vj_logger_set_level_impl(VjLogger* logger, VjLogLevel level);
VjLogLevel vj_logger_get_level_impl(VjLogger* logger);
bool vj_logger_is_enabled_impl(VjLogger* logger, VjLogLevel level);
void vj_logger_add_handler_impl(VjLogger* logger, VjLogHandler* handler);
void vj_logger_remove_handler_impl(VjLogger* logger, VjLogHandler* handler);
int vj_logger_handler_count_impl(VjLogger* logger);
void vj_logger_set_context_impl(VjLogger* logger, void* context);
void* vj_logger_get_context_impl(VjLogger* logger);
void vj_logger_flush_impl(VjLogger* logger);

VjLogger* vj_logger_root_impl(void);
VjLogger* vj_logger_get_impl(const char* name);
void vj_logger_configure_default_impl(void);
void vj_logger_shutdown_impl(void);

const char* vj_log_level_name_impl(VjLogLevel level);
VjLogLevel vj_log_level_parse_impl(const char* name);
void vj_log_timestamp_impl(struct timespec* ts);
uint64_t vj_log_thread_id_impl(void);

} // namespace vj::stdlib
