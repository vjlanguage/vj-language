#include "vj/logging_impl.hpp"

#include <cstdarg>

#define VJ_LOG_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }
#define VJ_LOG_VOID_FACADE(name, params, args) \
    void name params { vj::stdlib::name##_impl args; }

VJ_LOG_FACADE(VjLogHandler*, vj_log_handler_console, (bool use_colors), (use_colors))
VJ_LOG_FACADE(VjLogHandler*, vj_log_handler_file,
              (const char* filepath, bool append), (filepath, append))
VJ_LOG_FACADE(VjLogHandler*, vj_log_handler_rotating_file,
              (const char* filepath, size_t max_size, int max_files),
              (filepath, max_size, max_files))
VJ_LOG_FACADE(VjLogHandler*, vj_log_handler_callback,
              (VjLogHandlerFunc* callback, void* user_data), (callback, user_data))
VJ_LOG_FACADE(VjLogHandler*, vj_log_handler_null, (void), ())
VJ_LOG_VOID_FACADE(vj_log_handler_free, (VjLogHandler* handler), (handler))
VJ_LOG_VOID_FACADE(vj_log_handler_set_level,
                   (VjLogHandler* handler, VjLogLevel level), (handler, level))
VJ_LOG_VOID_FACADE(vj_log_handler_set_formatter,
                   (VjLogHandler* handler, VjLogFormatter* formatter), (handler, formatter))

VJ_LOG_FACADE(VjLogFormatter*, vj_log_formatter_simple, (void), ())
VJ_LOG_FACADE(VjLogFormatter*, vj_log_formatter_detailed, (void), ())
VJ_LOG_FACADE(VjLogFormatter*, vj_log_formatter_json, (void), ())
VJ_LOG_FACADE(VjLogFormatter*, vj_log_formatter_pattern,
              (const char* pattern), (pattern))
VJ_LOG_VOID_FACADE(vj_log_formatter_free,
                   (VjLogFormatter* formatter), (formatter))

VJ_LOG_FACADE(VjLogger*, vj_logger_create, (const char* name), (name))
VJ_LOG_VOID_FACADE(vj_logger_free, (VjLogger* logger), (logger))
VJ_LOG_FACADE(const char*, vj_logger_get_name, (VjLogger* logger), (logger))
VJ_LOG_VOID_FACADE(vj_logger_set_level,
                   (VjLogger* logger, VjLogLevel level), (logger, level))
VJ_LOG_FACADE(VjLogLevel, vj_logger_get_level, (VjLogger* logger), (logger))
VJ_LOG_FACADE(bool, vj_logger_is_enabled,
              (VjLogger* logger, VjLogLevel level), (logger, level))
VJ_LOG_VOID_FACADE(vj_logger_add_handler,
                   (VjLogger* logger, VjLogHandler* handler), (logger, handler))
VJ_LOG_VOID_FACADE(vj_logger_remove_handler,
                   (VjLogger* logger, VjLogHandler* handler), (logger, handler))
VJ_LOG_FACADE(int, vj_logger_handler_count, (VjLogger* logger), (logger))
VJ_LOG_VOID_FACADE(vj_logger_set_context,
                   (VjLogger* logger, void* context), (logger, context))
VJ_LOG_FACADE(void*, vj_logger_get_context, (VjLogger* logger), (logger))
VJ_LOG_VOID_FACADE(vj_logger_flush, (VjLogger* logger), (logger))

void vj_log(VjLogger* logger, VjLogLevel level, const char* file, int line,
            const char* func, const char* format, ...) {
    va_list args;
    va_start(args, format);
    vj::stdlib::vj_log_v_impl(logger, level, file, line, func, format, args);
    va_end(args);
}

#define VJ_LOG_LEVEL_FACADE(name, level) \
    void name(VjLogger* logger, const char* format, ...) { \
        va_list args; \
        va_start(args, format); \
        vj::stdlib::vj_log_v_impl(logger, level, nullptr, 0, nullptr, format, args); \
        va_end(args); \
    }

VJ_LOG_LEVEL_FACADE(vj_logger_trace, VJ_LOG_TRACE)
VJ_LOG_LEVEL_FACADE(vj_logger_debug, VJ_LOG_DEBUG)
VJ_LOG_LEVEL_FACADE(vj_logger_info, VJ_LOG_INFO)
VJ_LOG_LEVEL_FACADE(vj_logger_warn, VJ_LOG_WARN)
VJ_LOG_LEVEL_FACADE(vj_logger_error, VJ_LOG_ERROR)
VJ_LOG_LEVEL_FACADE(vj_logger_fatal, VJ_LOG_FATAL)

VJ_LOG_FACADE(VjLogger*, vj_logger_root, (void), ())
VJ_LOG_FACADE(VjLogger*, vj_logger_get, (const char* name), (name))
VJ_LOG_VOID_FACADE(vj_logger_configure_default, (void), ())
VJ_LOG_VOID_FACADE(vj_logger_shutdown, (void), ())

VJ_LOG_FACADE(const char*, vj_log_level_name, (VjLogLevel level), (level))
VJ_LOG_FACADE(VjLogLevel, vj_log_level_parse, (const char* name), (name))
VJ_LOG_VOID_FACADE(vj_log_timestamp, (struct timespec* ts), (ts))
VJ_LOG_FACADE(uint64_t, vj_log_thread_id, (void), ())

#undef VJ_LOG_LEVEL_FACADE
#undef VJ_LOG_FACADE
#undef VJ_LOG_VOID_FACADE
