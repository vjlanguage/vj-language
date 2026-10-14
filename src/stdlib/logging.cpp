/**
 * @file logging.cpp
 * @brief VJ Logging Library Implementation
 *
 * Migrated to C++20 with fmt (T-5 Batch C):
 *   fprintf(out, ...) replaced with fmt::fprintf(out, ...) via <fmt/printf.h>
 *
 * T-6.4: When VJ_USE_SPDLOG is defined, console_handle routes VJ log records
 *   through the unified vj_log_* facade instead of writing directly to FILE*.
 */

#define FMT_HEADER_ONLY
#include <fmt/printf.h>

#ifdef VJ_USE_SPDLOG
#include "vj/vj_logger.hpp"
#endif

#include "../utils/vj_alloc.hpp"
#include "vj/logging.hpp"
#include <stdlib.h>

#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdarg.h>
#include <pthread.h>

#include "vj/logging_impl.hpp"

#define vj_log_handler_console vj_log_handler_console_impl
#define vj_log_handler_file vj_log_handler_file_impl
#define vj_log_handler_rotating_file vj_log_handler_rotating_file_impl
#define vj_log_handler_callback vj_log_handler_callback_impl
#define vj_log_handler_null vj_log_handler_null_impl
#define vj_log_handler_free vj_log_handler_free_impl
#define vj_log_handler_set_level vj_log_handler_set_level_impl
#define vj_log_handler_set_formatter vj_log_handler_set_formatter_impl
#define vj_log_formatter_simple vj_log_formatter_simple_impl
#define vj_log_formatter_detailed vj_log_formatter_detailed_impl
#define vj_log_formatter_json vj_log_formatter_json_impl
#define vj_log_formatter_pattern vj_log_formatter_pattern_impl
#define vj_log_formatter_free vj_log_formatter_free_impl
#define vj_logger_create vj_logger_create_impl
#define vj_logger_free vj_logger_free_impl
#define vj_logger_get_name vj_logger_get_name_impl
#define vj_logger_set_level vj_logger_set_level_impl
#define vj_logger_get_level vj_logger_get_level_impl
#define vj_logger_is_enabled vj_logger_is_enabled_impl
#define vj_logger_add_handler vj_logger_add_handler_impl
#define vj_logger_remove_handler vj_logger_remove_handler_impl
#define vj_logger_handler_count vj_logger_handler_count_impl
#define vj_logger_set_context vj_logger_set_context_impl
#define vj_logger_get_context vj_logger_get_context_impl
#define vj_logger_flush vj_logger_flush_impl
#define vj_log vj_log_impl
#define vj_logger_trace vj_logger_trace_impl
#define vj_logger_debug vj_logger_debug_impl
#define vj_logger_info vj_logger_info_impl
#define vj_logger_warn vj_logger_warn_impl
#define vj_logger_error vj_logger_error_impl
#define vj_logger_fatal vj_logger_fatal_impl
#define vj_logger_root vj_logger_root_impl
#define vj_logger_get vj_logger_get_impl
#define vj_logger_configure_default vj_logger_configure_default_impl
#define vj_logger_shutdown vj_logger_shutdown_impl
#define vj_log_level_name vj_log_level_name_impl
#define vj_log_level_parse vj_log_level_parse_impl
#define vj_log_timestamp vj_log_timestamp_impl
#define vj_log_thread_id vj_log_thread_id_impl


// ============================================================================
// Internal Structures
// ============================================================================

#define VJ_LOGGER_MAX_HANDLERS 16
#define VJ_LOG_BUFFER_SIZE 4096
#define VJ_LOGGER_REGISTRY_SIZE 64

struct VjLogger {
    char* name;
    VjLogLevel level;
    VjLogHandler* handlers[VJ_LOGGER_MAX_HANDLERS];
    int handler_count;
    void* context;
    pthread_mutex_t mutex;
};

namespace vj::stdlib {

struct VjLogFileData {
    FILE* file;
    char* filepath;
    bool use_colors;
    size_t max_size;
    size_t current_size;
    int max_files;
};

// Global registry
static VjLogger* g_root_logger = nullptr;
static VjLogger* g_logger_registry[VJ_LOGGER_REGISTRY_SIZE];
static int g_logger_count = 0;
static pthread_mutex_t g_registry_mutex = PTHREAD_MUTEX_INITIALIZER;

// ============================================================================
// Utility Functions
// ============================================================================

const char* vj_log_level_name(VjLogLevel level) {
    switch (level) {
        case VJ_LOG_TRACE:
            return "TRACE";
        case VJ_LOG_DEBUG:
            return "DEBUG";
        case VJ_LOG_INFO:
            return "INFO";
        case VJ_LOG_WARN:
            return "WARN";
        case VJ_LOG_ERROR:
            return "ERROR";
        case VJ_LOG_FATAL:
            return "FATAL";
        case VJ_LOG_OFF:
            return "OFF";
        default:
            return "UNKNOWN";
    }
}

VjLogLevel vj_log_level_parse(const char* name) {
    if (!name) {
        return VJ_LOG_INFO;
    }

    if (strcasecmp(name, "TRACE") == 0) {
        return VJ_LOG_TRACE;
    }
    if (strcasecmp(name, "DEBUG") == 0) {
        return VJ_LOG_DEBUG;
    }
    if (strcasecmp(name, "INFO") == 0) {
        return VJ_LOG_INFO;
    }
    if (strcasecmp(name, "WARN") == 0) {
        return VJ_LOG_WARN;
    }
    if (strcasecmp(name, "WARNING") == 0) {
        return VJ_LOG_WARN;
    }
    if (strcasecmp(name, "ERROR") == 0) {
        return VJ_LOG_ERROR;
    }
    if (strcasecmp(name, "FATAL") == 0) {
        return VJ_LOG_FATAL;
    }
    if (strcasecmp(name, "OFF") == 0) {
        return VJ_LOG_OFF;
    }

    return VJ_LOG_INFO;
}

void vj_log_timestamp(struct timespec* ts) {
    if (!ts) {
        return;
    }
    clock_gettime(CLOCK_REALTIME, ts);
}

uint64_t vj_log_thread_id(void) {
    pthread_t tid = pthread_self();
    return (uint64_t)(uintptr_t)tid;
}

static const char* level_color(VjLogLevel level) {
    switch (level) {
        case VJ_LOG_TRACE:
            return "\033[37m";  // White
        case VJ_LOG_DEBUG:
            return "\033[36m";  // Cyan
        case VJ_LOG_INFO:
            return "\033[32m";  // Green
        case VJ_LOG_WARN:
            return "\033[33m";  // Yellow
        case VJ_LOG_ERROR:
            return "\033[31m";  // Red
        case VJ_LOG_FATAL:
            return "\033[35;1m";  // Bold Magenta
        default:
            return "\033[0m";  // Reset
    }
}

// ============================================================================
// Formatter Implementation
// ============================================================================

static int simple_format(const VjLogRecord* record, char* buffer, size_t size) {
    return snprintf(buffer, size, "[%-5s] %s\n", vj_log_level_name(record->level), record->message);
}

static bool local_time(const time_t* timestamp, struct tm* result) {
#if defined(_WIN32)
    return localtime_s(result, timestamp) == 0;
#else
    return localtime_r(timestamp, result) != nullptr;
#endif
}

static int detailed_format(const VjLogRecord* record, char* buffer, size_t size) {
    struct tm tm;
    if (!local_time(&record->timestamp.tv_sec, &tm)) return 0;
    long const ms = record->timestamp.tv_nsec / 1000000;

    if (record->file && record->line > 0) {
        return snprintf(
            buffer, size, "[%04d-%02d-%02d %02d:%02d:%02d.%03ld] [%-5s] [%s] %s:%d - %s\n",
            tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, ms,
            vj_log_level_name(record->level), record->logger_name ? record->logger_name : "root",
            record->file, record->line, record->message);
    }

    return snprintf(buffer, size, "[%04d-%02d-%02d %02d:%02d:%02d.%03ld] [%-5s] [%s] %s\n",
                    tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec,
                    ms, vj_log_level_name(record->level),
                    record->logger_name ? record->logger_name : "root", record->message);
}

static int json_format(const VjLogRecord* record, char* buffer, size_t size) {
    struct tm tm;
    if (!local_time(&record->timestamp.tv_sec, &tm)) return 0;
    long const ms = record->timestamp.tv_nsec / 1000000;

    char timestamp[32];
    snprintf(timestamp, sizeof(timestamp), "%04d-%02d-%02dT%02d:%02d:%02d.%03ldZ",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, ms);

    return snprintf(buffer, size,
                    "{\"timestamp\":\"%s\",\"level\":\"%s\",\"logger\":\"%s\","
                    "\"message\":\"%s\",\"thread\":%llu}\n",
                    timestamp, vj_log_level_name(record->level),
                    record->logger_name ? record->logger_name : "root", record->message,
                    (unsigned long long)record->thread_id);
}

static int pattern_format(const VjLogRecord* record, char* buffer, size_t size) {
    // Default pattern: %d [%l] %m
    struct tm tm;
    if (!local_time(&record->timestamp.tv_sec, &tm)) return 0;

    return snprintf(buffer, size, "%04d-%02d-%02d %02d:%02d:%02d [%-5s] %s\n", tm.tm_year + 1900,
                    tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec,
                    vj_log_level_name(record->level), record->message);
}

VjLogFormatter* vj_log_formatter_simple(void) {
    VjLogFormatter* fmt = static_cast<VjLogFormatter*>(vj_heap_calloc(1, sizeof(VjLogFormatter)));
    if (!fmt) {
        return nullptr;
    }
    fmt->format = simple_format;
    return fmt;
}

VjLogFormatter* vj_log_formatter_detailed(void) {
    VjLogFormatter* fmt = static_cast<VjLogFormatter*>(vj_heap_calloc(1, sizeof(VjLogFormatter)));
    if (!fmt) {
        return nullptr;
    }
    fmt->format = detailed_format;
    return fmt;
}

VjLogFormatter* vj_log_formatter_json(void) {
    VjLogFormatter* fmt = static_cast<VjLogFormatter*>(vj_heap_calloc(1, sizeof(VjLogFormatter)));
    if (!fmt) {
        return nullptr;
    }
    fmt->format = json_format;
    return fmt;
}

VjLogFormatter* vj_log_formatter_pattern(const char* pattern) {
    VjLogFormatter* fmt = static_cast<VjLogFormatter*>(vj_heap_calloc(1, sizeof(VjLogFormatter)));
    if (!fmt) {
        return nullptr;
    }
    fmt->pattern = pattern ? vj_heap_strdup(pattern) : nullptr;
    fmt->format = pattern_format;
    return fmt;
}

void vj_log_formatter_free(VjLogFormatter* formatter) {
    if (!formatter) {
        return;
    }
    vj_heap_free(formatter->pattern);
    vj_heap_free(formatter);
}

// ============================================================================
// Handler Implementation
// ============================================================================

static void console_handle(VjLogHandler* handler, const VjLogRecord* record) {
    if (!handler || !record) {
        return;
    }

    VjLogFileData const* data = (VjLogFileData*)handler->user_data;
    bool const use_colors = data ? data->use_colors : false;

    char buffer[VJ_LOG_BUFFER_SIZE];
    int len = 0;

    if (handler->formatter && handler->formatter->format) {
        len = handler->formatter->format(record, buffer, sizeof(buffer));
    } else {
        len = simple_format(record, buffer, sizeof(buffer));
    }

    FILE* out = (record->level >= VJ_LOG_ERROR) ? stderr : stdout;

    if (use_colors) {
        fmt::fprintf(out, "%s%.*s\033[0m", level_color(record->level), len, buffer);
    } else {
#ifdef VJ_USE_SPDLOG
        // Route through unified spdlog facade
        buffer[len < VJ_LOG_BUFFER_SIZE ? len : VJ_LOG_BUFFER_SIZE - 1] = '\0';
        switch (record->level) {
            case VJ_LOG_TRACE:
                vj_log_trace(buffer);
                break;
            case VJ_LOG_DEBUG:
                vj_log_debug(buffer);
                break;
            case VJ_LOG_INFO:
                vj_log_info(buffer);
                break;
            case VJ_LOG_WARN:
                vj_log_warn(buffer);
                break;
            case VJ_LOG_ERROR:
                vj_log_error(buffer);
                break;
            default:
                vj_log_info(buffer);
                break;
        }
#else
        fwrite(buffer, 1, len, out);
#endif
    }
}

static void console_flush(VjLogHandler* handler) {
    (void)handler;
    fflush(stdout);
    fflush(stderr);
}

static void console_free(VjLogHandler* handler) {
    if (!handler) {
        return;
    }
    vj_heap_free(handler->user_data);
    vj_log_formatter_free(handler->formatter);
    vj_heap_free(handler->name);
    vj_heap_free(handler);
}

VjLogHandler* vj_log_handler_console(bool use_colors) {
    VjLogHandler* handler = static_cast<VjLogHandler*>(vj_heap_calloc(1, sizeof(VjLogHandler)));
    if (!handler) {
        return nullptr;
    }

    VjLogFileData* data = static_cast<VjLogFileData*>(vj_heap_calloc(1, sizeof(VjLogFileData)));
    if (!data) {
        vj_heap_free(handler);
        return nullptr;
    }
    data->use_colors = use_colors;

    handler->name = vj_heap_strdup("console");
    handler->level = VJ_LOG_TRACE;
    handler->handle = console_handle;
    handler->free = console_free;
    handler->flush = console_flush;
    handler->formatter = vj_log_formatter_simple();
    handler->user_data = data;

    return handler;
}

static void file_handle(VjLogHandler* handler, const VjLogRecord* record) {
    if (!handler || !record) {
        return;
    }

    VjLogFileData* data = (VjLogFileData*)handler->user_data;
    if (!data || !data->file) {
        return;
    }

    char buffer[VJ_LOG_BUFFER_SIZE];
    int len = 0;

    if (handler->formatter && handler->formatter->format) {
        len = handler->formatter->format(record, buffer, sizeof(buffer));
    } else {
        len = detailed_format(record, buffer, sizeof(buffer));
    }

    fwrite(buffer, 1, len, data->file);
    data->current_size += len;
}

static void file_flush(VjLogHandler* handler) {
    if (!handler) {
        return;
    }
    VjLogFileData const* data = (VjLogFileData*)handler->user_data;
    if (data && data->file) {
        fflush(data->file);
    }
}

static void file_free(VjLogHandler* handler) {
    if (!handler) {
        return;
    }
    VjLogFileData* data = (VjLogFileData*)handler->user_data;
    if (data) {
        if (data->file) {
            fclose(data->file);
        }
        vj_heap_free(data->filepath);
        vj_heap_free(data);
    }
    vj_log_formatter_free(handler->formatter);
    vj_heap_free(handler->name);
    vj_heap_free(handler);
}

VjLogHandler* vj_log_handler_file(const char* filepath, bool append) {
    if (!filepath) {
        return nullptr;
    }

    VjLogHandler* handler = static_cast<VjLogHandler*>(vj_heap_calloc(1, sizeof(VjLogHandler)));
    if (!handler) {
        return nullptr;
    }

    VjLogFileData* data = static_cast<VjLogFileData*>(vj_heap_calloc(1, sizeof(VjLogFileData)));
    if (!data) {
        vj_heap_free(handler);
        return nullptr;
    }

    data->file = fopen(filepath, append ? "a" : "w");
    if (!data->file) {
        vj_heap_free(data);
        vj_heap_free(handler);
        return nullptr;
    }
    data->filepath = vj_heap_strdup(filepath);

    handler->name = vj_heap_strdup("file");
    handler->level = VJ_LOG_TRACE;
    handler->handle = file_handle;
    handler->free = file_free;
    handler->flush = file_flush;
    handler->formatter = vj_log_formatter_detailed();
    handler->user_data = data;

    return handler;
}

static void rotate_file(VjLogFileData* data) {
    if (!data || !data->filepath) {
        return;
    }

    fclose(data->file);

    // Rotate existing files
    char old_path[512];
    char new_path[512];
    for (int i = data->max_files - 1; i >= 1; i--) {
        snprintf(old_path, sizeof(old_path), "%s.%d", data->filepath, i);
        snprintf(new_path, sizeof(new_path), "%s.%d", data->filepath, i + 1);
        rename(old_path, new_path);
    }

    snprintf(new_path, sizeof(new_path), "%s.1", data->filepath);
    rename(data->filepath, new_path);

    data->file = fopen(data->filepath, "w");
    data->current_size = 0;
}

static void rotating_file_handle(VjLogHandler* handler, const VjLogRecord* record) {
    if (!handler || !record) {
        return;
    }

    VjLogFileData* data = (VjLogFileData*)handler->user_data;
    if (!data || !data->file) {
        return;
    }

    // Check if rotation needed
    if (data->max_size > 0 && data->current_size >= data->max_size) {
        rotate_file(data);
    }

    file_handle(handler, record);
}

VjLogHandler* vj_log_handler_rotating_file(const char* filepath, size_t max_size, int max_files) {
    VjLogHandler* handler = vj_log_handler_file(filepath, true);
    if (!handler) {
        return nullptr;
    }

    VjLogFileData* data = (VjLogFileData*)handler->user_data;
    data->max_size = max_size;
    data->max_files = max_files > 0 ? max_files : 5;

    // Get current file size
    fseek(data->file, 0, SEEK_END);
    data->current_size = ftell(data->file);

    handler->handle = rotating_file_handle;
    vj_heap_free(handler->name);
    handler->name = vj_heap_strdup("rotating_file");

    return handler;
}


VjLogHandler* vj_log_handler_callback(VjLogHandlerFunc* callback, void* user_data) {
    if (!callback) {
        return nullptr;
    }

    VjLogHandler* handler = static_cast<VjLogHandler*>(vj_heap_calloc(1, sizeof(VjLogHandler)));
    if (!handler) {
        return nullptr;
    }

    handler->name = vj_heap_strdup("callback");
    handler->level = VJ_LOG_TRACE;
    handler->handle = callback;
    handler->user_data = user_data;

    return handler;
}

static void null_handle(VjLogHandler* handler, const VjLogRecord* record) {
    (void)handler;
    (void)record;
    // Discard
}

VjLogHandler* vj_log_handler_null(void) {
    VjLogHandler* handler = static_cast<VjLogHandler*>(vj_heap_calloc(1, sizeof(VjLogHandler)));
    if (!handler) {
        return nullptr;
    }

    handler->name = vj_heap_strdup("null");
    handler->level = VJ_LOG_OFF;
    handler->handle = null_handle;

    return handler;
}

void vj_log_handler_free(VjLogHandler* handler) {
    if (!handler) {
        return;
    }
    if (handler->free) {
        handler->free(handler);
    } else {
        vj_log_formatter_free(handler->formatter);
        vj_heap_free(handler->name);
        vj_heap_free(handler);
    }
}

void vj_log_handler_set_level(VjLogHandler* handler, VjLogLevel level) {
    if (handler) {
        handler->level = level;
    }
}

void vj_log_handler_set_formatter(VjLogHandler* handler, VjLogFormatter* formatter) {
    if (!handler) {
        return;
    }
    vj_log_formatter_free(handler->formatter);
    handler->formatter = formatter;
}

// ============================================================================
// Logger Implementation
// ============================================================================

VjLogger* vj_logger_create(const char* name) {
    VjLogger* logger = static_cast<VjLogger*>(vj_heap_calloc(1, sizeof(VjLogger)));
    if (!logger) {
        return nullptr;
    }

    logger->name = name ? vj_heap_strdup(name) : vj_heap_strdup("root");
    logger->level = VJ_LOG_INFO;
    pthread_mutex_init(&logger->mutex, nullptr);

    return logger;
}

void vj_logger_free(VjLogger* logger) {
    if (!logger) {
        return;
    }

    pthread_mutex_lock(&logger->mutex);

    for (int i = 0; i < logger->handler_count; i++) {
        vj_log_handler_free(logger->handlers[i]);
    }

    pthread_mutex_unlock(&logger->mutex);
    pthread_mutex_destroy(&logger->mutex);

    vj_heap_free(logger->name);
    vj_heap_free(logger);
}

const char* vj_logger_get_name(VjLogger* logger) {
    return logger ? logger->name : nullptr;
}

void vj_logger_set_level(VjLogger* logger, VjLogLevel level) {
    if (logger) {
        logger->level = level;
    }
}

VjLogLevel vj_logger_get_level(VjLogger* logger) {
    return logger ? logger->level : VJ_LOG_OFF;
}

bool vj_logger_is_enabled(VjLogger* logger, VjLogLevel level) {
    return (logger != nullptr) && level >= logger->level && level < VJ_LOG_OFF;
}

void vj_logger_add_handler(VjLogger* logger, VjLogHandler* handler) {
    if (!logger || !handler) {
        return;
    }

    pthread_mutex_lock(&logger->mutex);

    if (logger->handler_count < VJ_LOGGER_MAX_HANDLERS) {
        logger->handlers[logger->handler_count++] = handler;
    }

    pthread_mutex_unlock(&logger->mutex);
}

void vj_logger_remove_handler(VjLogger* logger, VjLogHandler* handler) {
    if (!logger || !handler) {
        return;
    }

    pthread_mutex_lock(&logger->mutex);

    for (int i = 0; i < logger->handler_count; i++) {
        if (logger->handlers[i] == handler) {
            // Shift remaining handlers
            for (int j = i; j < logger->handler_count - 1; j++) {
                logger->handlers[j] = logger->handlers[j + 1];
            }
            logger->handler_count--;
            break;
        }
    }

    pthread_mutex_unlock(&logger->mutex);
}

int vj_logger_handler_count(VjLogger* logger) {
    return logger ? logger->handler_count : 0;
}

void vj_logger_set_context(VjLogger* logger, void* context) {
    if (logger) {
        logger->context = context;
    }
}

void* vj_logger_get_context(VjLogger* logger) {
    return logger ? logger->context : nullptr;
}

void vj_logger_flush(VjLogger* logger) {
    if (!logger) {
        return;
    }

    pthread_mutex_lock(&logger->mutex);

    for (int i = 0; i < logger->handler_count; i++) {
        if (logger->handlers[i]->flush) {
            logger->handlers[i]->flush(logger->handlers[i]);
        }
    }

    pthread_mutex_unlock(&logger->mutex);
}

// ============================================================================
// Logging Functions
// ============================================================================

void vj_log_v_impl(VjLogger* logger, VjLogLevel level, const char* file, int line,
                   const char* func, const char* format, va_list args) {
    if (!logger || !vj_logger_is_enabled(logger, level)) {
        return;
    }

    // Format the message
    char message[VJ_LOG_BUFFER_SIZE];
    vsnprintf(message, sizeof(message), format, args);

    // Create record
    VjLogRecord record{};
    record.level = level;
    record.logger_name = logger->name;
    record.message = message;
    record.file = file;
    record.line = line;
    record.function = func;
    vj_log_timestamp(&record.timestamp);
    record.thread_id = vj_log_thread_id();
    record.context = logger->context;

    // Dispatch to handlers
    pthread_mutex_lock(&logger->mutex);

    for (int i = 0; i < logger->handler_count; i++) {
        VjLogHandler* handler = logger->handlers[i];
        if (level >= handler->level && handler->handle) {
            handler->handle(handler, &record);
        }
    }

    pthread_mutex_unlock(&logger->mutex);
}

void vj_log_impl(VjLogger* logger, VjLogLevel level, const char* file, int line,
                 const char* func, const char* format, ...) {
    va_list args;
    va_start(args, format);
    vj_log_v_impl(logger, level, file, line, func, format, args);
    va_end(args);
}

void vj_logger_trace(VjLogger* logger, const char* format, ...) {
    if (!logger || !vj_logger_is_enabled(logger, VJ_LOG_TRACE)) {
        return;
    }

    char message[VJ_LOG_BUFFER_SIZE];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    vj_log(logger, VJ_LOG_TRACE, nullptr, 0, nullptr, "%s", message);
}

void vj_logger_debug(VjLogger* logger, const char* format, ...) {
    if (!logger || !vj_logger_is_enabled(logger, VJ_LOG_DEBUG)) {
        return;
    }

    char message[VJ_LOG_BUFFER_SIZE];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    vj_log(logger, VJ_LOG_DEBUG, nullptr, 0, nullptr, "%s", message);
}

void vj_logger_info(VjLogger* logger, const char* format, ...) {
    if (!logger || !vj_logger_is_enabled(logger, VJ_LOG_INFO)) {
        return;
    }

    char message[VJ_LOG_BUFFER_SIZE];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    vj_log(logger, VJ_LOG_INFO, nullptr, 0, nullptr, "%s", message);
}

void vj_logger_warn(VjLogger* logger, const char* format, ...) {
    if (!logger || !vj_logger_is_enabled(logger, VJ_LOG_WARN)) {
        return;
    }

    char message[VJ_LOG_BUFFER_SIZE];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    vj_log(logger, VJ_LOG_WARN, nullptr, 0, nullptr, "%s", message);
}

void vj_logger_error(VjLogger* logger, const char* format, ...) {
    if (!logger || !vj_logger_is_enabled(logger, VJ_LOG_ERROR)) {
        return;
    }

    char message[VJ_LOG_BUFFER_SIZE];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    vj_log(logger, VJ_LOG_ERROR, nullptr, 0, nullptr, "%s", message);
}

void vj_logger_fatal(VjLogger* logger, const char* format, ...) {
    if (!logger || !vj_logger_is_enabled(logger, VJ_LOG_FATAL)) {
        return;
    }

    char message[VJ_LOG_BUFFER_SIZE];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    vj_log(logger, VJ_LOG_FATAL, nullptr, 0, nullptr, "%s", message);
}

// ============================================================================
// Global Logger Functions
// ============================================================================

VjLogger* vj_logger_root(void) {
    pthread_mutex_lock(&g_registry_mutex);

    if (!g_root_logger) {
        g_root_logger = vj_logger_create("root");
    }

    pthread_mutex_unlock(&g_registry_mutex);
    return g_root_logger;
}

VjLogger* vj_logger_get(const char* name) {
    if (!name) {
        return vj_logger_root();
    }

    pthread_mutex_lock(&g_registry_mutex);

    // Search existing
    for (int i = 0; i < g_logger_count; i++) {
        if (g_logger_registry[i] && strcmp(g_logger_registry[i]->name, name) == 0) {
            pthread_mutex_unlock(&g_registry_mutex);
            return g_logger_registry[i];
        }
    }

    // Create new
    if (g_logger_count < VJ_LOGGER_REGISTRY_SIZE) {
        VjLogger* logger = vj_logger_create(name);
        g_logger_registry[g_logger_count++] = logger;
        pthread_mutex_unlock(&g_registry_mutex);
        return logger;
    }

    pthread_mutex_unlock(&g_registry_mutex);
    return nullptr;
}

void vj_logger_configure_default(void) { // NOLINT(clang-analyzer-unix.Malloc): add_handler takes ownership.
    VjLogger* root = vj_logger_root();
    vj_logger_set_level(root, VJ_LOG_INFO);
    vj_logger_add_handler(root, vj_log_handler_console(true));
} // NOLINT(clang-analyzer-unix.Malloc): handler ownership is transferred to the root logger.

void vj_logger_shutdown(void) {
    pthread_mutex_lock(&g_registry_mutex);

    for (int i = 0; i < g_logger_count; i++) {
        vj_logger_free(g_logger_registry[i]);
        g_logger_registry[i] = nullptr;
    }
    g_logger_count = 0;

    if (g_root_logger) {
        vj_logger_free(g_root_logger);
        g_root_logger = nullptr;
    }

    pthread_mutex_unlock(&g_registry_mutex);
}

} // namespace vj::stdlib

#undef vj_log_handler_console
#undef vj_log_handler_file
#undef vj_log_handler_rotating_file
#undef vj_log_handler_callback
#undef vj_log_handler_null
#undef vj_log_handler_free
#undef vj_log_handler_set_level
#undef vj_log_handler_set_formatter
#undef vj_log_formatter_simple
#undef vj_log_formatter_detailed
#undef vj_log_formatter_json
#undef vj_log_formatter_pattern
#undef vj_log_formatter_free
#undef vj_logger_create
#undef vj_logger_free
#undef vj_logger_get_name
#undef vj_logger_set_level
#undef vj_logger_get_level
#undef vj_logger_is_enabled
#undef vj_logger_add_handler
#undef vj_logger_remove_handler
#undef vj_logger_handler_count
#undef vj_logger_set_context
#undef vj_logger_get_context
#undef vj_logger_flush
#undef vj_log
#undef vj_logger_trace
#undef vj_logger_debug
#undef vj_logger_info
#undef vj_logger_warn
#undef vj_logger_error
#undef vj_logger_fatal
#undef vj_logger_root
#undef vj_logger_get
#undef vj_logger_configure_default
#undef vj_logger_shutdown
#undef vj_log_level_name
#undef vj_log_level_parse
#undef vj_log_timestamp
#undef vj_log_thread_id
