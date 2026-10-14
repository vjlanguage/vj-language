/**
 * @file logging.h
 * @brief VJ Logging Library
 * 
 * A comprehensive logging library for VJ language programs.
 * Supports multiple log levels, formatters, handlers, and async logging.
 * 
 * Usage:
 * @code
 * VjLogger* logger = vj_logger_create("myapp");
 * vj_logger_set_level(logger, VJ_LOG_DEBUG);
 * vj_logger_add_handler(logger, vj_log_handler_console());
 * vj_logger_add_handler(logger, vj_log_handler_file("app.log"));
 * 
 * VJ_LOG_INFO(logger, "Application started");
 * VJ_LOG_ERROR(logger, "Error: %s", error_msg);
 * 
 * vj_logger_free(logger);
 * @endcode
 */

#ifndef VJ_LOGGING_HPP
#define VJ_LOGGING_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjLogger;
struct VjLogHandler;
struct VjLogFormatter;
struct VjLogRecord;

// ============================================================================
// Log Levels
// ============================================================================

enum VjLogLevel {
    VJ_LOG_TRACE = 0,   /**< Finest granularity, for tracing execution */
    VJ_LOG_DEBUG = 1,   /**< Debugging information */
    VJ_LOG_INFO = 2,    /**< General information */
    VJ_LOG_WARN = 3,    /**< Warning conditions */
    VJ_LOG_ERROR = 4,   /**< Error conditions */
    VJ_LOG_FATAL = 5,   /**< Fatal errors, application may terminate */
    VJ_LOG_OFF = 6      /**< Logging disabled */
};

// ============================================================================
// Log Record
// ============================================================================

/**
 * @brief A single log record
 */
struct VjLogRecord {
    VjLogLevel level;           /**< Log level */
    const char* logger_name;    /**< Logger name */
    const char* message;        /**< Log message */
    const char* file;           /**< Source file (or NULL) */
    int line;                   /**< Source line (or 0) */
    const char* function;       /**< Function name (or NULL) */
    struct timespec timestamp;  /**< Timestamp */
    uint64_t thread_id;         /**< Thread ID */
    void* context;              /**< User context */
};

// ============================================================================
// Handler Types
// ============================================================================

/**
 * @brief Handler function type
 * @param handler The handler instance
 * @param record Log record to handle
 */
using VjLogHandlerFunc = void(VjLogHandler* handler, const VjLogRecord* record);

/**
 * @brief Handler cleanup function
 * @param handler Handler to cleanup
 */
using VjLogHandlerFreeFunc = void(VjLogHandler* handler);

/**
 * @brief Handler flush function
 * @param handler Handler to flush
 */
using VjLogHandlerFlushFunc = void(VjLogHandler* handler);

/**
 * @brief Formatter function type
 * @param record Log record to format
 * @param buffer Output buffer
 * @param size Buffer size
 * @return Number of bytes written
 */
using VjLogFormatterFunc = int(const VjLogRecord* record, char* buffer, size_t size);

// ============================================================================
// Log Handler
// ============================================================================

struct VjLogHandler {
    char* name;                     /**< Handler name */
    VjLogLevel level;               /**< Minimum level to handle */
    VjLogHandlerFunc* handle;       /**< Handle function */
    VjLogHandlerFreeFunc* free;     /**< Cleanup function */
    VjLogHandlerFlushFunc* flush;   /**< Flush function */
    VjLogFormatter* formatter;      /**< Formatter to use */
    void* user_data;                /**< User data */
};

/**
 * @brief Create a console handler (stdout/stderr)
 * @param use_colors Use ANSI colors
 * @return New handler
 */
VjLogHandler* vj_log_handler_console(bool use_colors);

/**
 * @brief Create a file handler
 * @param filepath Log file path
 * @param append Append to existing file
 * @return New handler
 */
VjLogHandler* vj_log_handler_file(const char* filepath, bool append);

/**
 * @brief Create a rotating file handler
 * @param filepath Base log file path
 * @param max_size Maximum file size in bytes before rotation
 * @param max_files Maximum number of rotated files to keep
 * @return New handler
 */
VjLogHandler* vj_log_handler_rotating_file(const char* filepath, 
                                            size_t max_size, int max_files);

/**
 * @brief Create a callback handler
 * @param callback Callback function
 * @param user_data User data passed to callback
 * @return New handler
 */
VjLogHandler* vj_log_handler_callback(VjLogHandlerFunc* callback, void* user_data);

/**
 * @brief Create a null handler (discards all logs)
 * @return New handler
 */
VjLogHandler* vj_log_handler_null(void);

/**
 * @brief Free a handler
 * @param handler Handler to free
 */
void vj_log_handler_free(VjLogHandler* handler);

/**
 * @brief Set handler level
 * @param handler Handler
 * @param level Minimum level
 */
void vj_log_handler_set_level(VjLogHandler* handler, VjLogLevel level);

/**
 * @brief Set handler formatter
 * @param handler Handler
 * @param formatter Formatter to use
 */
void vj_log_handler_set_formatter(VjLogHandler* handler, VjLogFormatter* formatter);

// ============================================================================
// Log Formatter
// ============================================================================

struct VjLogFormatter {
    char* pattern;                  /**< Format pattern */
    VjLogFormatterFunc* format;     /**< Format function */
    void* user_data;                /**< User data */
};

/**
 * @brief Create a simple formatter
 * Format: [LEVEL] message
 * @return New formatter
 */
VjLogFormatter* vj_log_formatter_simple(void);

/**
 * @brief Create a detailed formatter
 * Format: [YYYY-MM-DD HH:MM:SS.mmm] [LEVEL] [logger] file:line - message
 * @return New formatter
 */
VjLogFormatter* vj_log_formatter_detailed(void);

/**
 * @brief Create a JSON formatter
 * @return New formatter
 */
VjLogFormatter* vj_log_formatter_json(void);

/**
 * @brief Create a pattern formatter
 * Pattern tokens:
 *   %d - date/time
 *   %l - level
 *   %n - logger name
 *   %m - message
 *   %f - file
 *   %L - line
 *   %F - function
 *   %t - thread id
 *   %% - literal %
 * @param pattern Format pattern
 * @return New formatter
 */
VjLogFormatter* vj_log_formatter_pattern(const char* pattern);

/**
 * @brief Free a formatter
 * @param formatter Formatter to free
 */
void vj_log_formatter_free(VjLogFormatter* formatter);

// ============================================================================
// Logger API
// ============================================================================

/**
 * @brief Create a new logger
 * @param name Logger name
 * @return New logger
 */
VjLogger* vj_logger_create(const char* name);

/**
 * @brief Free a logger
 * @param logger Logger to free
 */
void vj_logger_free(VjLogger* logger);

/**
 * @brief Get the logger name
 * @param logger Logger
 * @return Logger name
 */
const char* vj_logger_get_name(VjLogger* logger);

/**
 * @brief Set logger level
 * @param logger Logger
 * @param level Minimum level to log
 */
void vj_logger_set_level(VjLogger* logger, VjLogLevel level);

/**
 * @brief Get logger level
 * @param logger Logger
 * @return Current level
 */
VjLogLevel vj_logger_get_level(VjLogger* logger);

/**
 * @brief Check if a level is enabled
 * @param logger Logger
 * @param level Level to check
 * @return true if level is enabled
 */
bool vj_logger_is_enabled(VjLogger* logger, VjLogLevel level);

/**
 * @brief Add a handler to the logger
 * @param logger Logger
 * @param handler Handler to add
 */
void vj_logger_add_handler(VjLogger* logger, VjLogHandler* handler);

/**
 * @brief Remove a handler from the logger
 * @param logger Logger
 * @param handler Handler to remove
 */
void vj_logger_remove_handler(VjLogger* logger, VjLogHandler* handler);

/**
 * @brief Get number of handlers
 * @param logger Logger
 * @return Number of handlers
 */
int vj_logger_handler_count(VjLogger* logger);

/**
 * @brief Set user context
 * @param logger Logger
 * @param context User context
 */
void vj_logger_set_context(VjLogger* logger, void* context);

/**
 * @brief Get user context
 * @param logger Logger
 * @return User context
 */
void* vj_logger_get_context(VjLogger* logger);

/**
 * @brief Flush all handlers
 * @param logger Logger
 */
void vj_logger_flush(VjLogger* logger);

// ============================================================================
// Logging Functions
// ============================================================================

/**
 * @brief Log a message
 * @param logger Logger
 * @param level Log level
 * @param file Source file (or NULL)
 * @param line Source line (or 0)
 * @param func Function name (or NULL)
 * @param format Printf-style format
 * @param ... Format arguments
 */
void vj_log(VjLogger* logger, VjLogLevel level,
            const char* file, int line, const char* func,
            const char* format, ...);

/**
 * @brief Log at TRACE level
 */
void vj_logger_trace(VjLogger* logger, const char* format, ...);

/**
 * @brief Log at DEBUG level
 */
void vj_logger_debug(VjLogger* logger, const char* format, ...);

/**
 * @brief Log at INFO level
 */
void vj_logger_info(VjLogger* logger, const char* format, ...);

/**
 * @brief Log at WARN level
 */
void vj_logger_warn(VjLogger* logger, const char* format, ...);

/**
 * @brief Log at ERROR level
 */
void vj_logger_error(VjLogger* logger, const char* format, ...);

/**
 * @brief Log at FATAL level
 */
void vj_logger_fatal(VjLogger* logger, const char* format, ...);

// ============================================================================
// Convenience Macros
// ============================================================================

/**
 * @brief Log with file/line info
 */
#define VJ_LOG(logger, level, ...) \
    vj_log(logger, level, __FILE__, __LINE__, __func__, __VA_ARGS__)

#define VJ_LOG_TRACE(logger, ...) \
    VJ_LOG(logger, VJ_LOG_TRACE, __VA_ARGS__)

#define VJ_LOG_DEBUG(logger, ...) \
    VJ_LOG(logger, VJ_LOG_DEBUG, __VA_ARGS__)

#define VJ_LOG_INFO(logger, ...) \
    VJ_LOG(logger, VJ_LOG_INFO, __VA_ARGS__)

#define VJ_LOG_WARN(logger, ...) \
    VJ_LOG(logger, VJ_LOG_WARN, __VA_ARGS__)

#define VJ_LOG_ERROR(logger, ...) \
    VJ_LOG(logger, VJ_LOG_ERROR, __VA_ARGS__)

#define VJ_LOG_FATAL(logger, ...) \
    VJ_LOG(logger, VJ_LOG_FATAL, __VA_ARGS__)

// ============================================================================
// Global Logger
// ============================================================================

/**
 * @brief Get the root logger
 * @return Root logger (lazily initialized)
 */
VjLogger* vj_logger_root(void);

/**
 * @brief Get or create a named logger
 * @param name Logger name
 * @return Logger instance
 */
VjLogger* vj_logger_get(const char* name);

/**
 * @brief Configure the root logger with default handlers
 */
void vj_logger_configure_default(void);

/**
 * @brief Shutdown all loggers and free resources
 */
void vj_logger_shutdown(void);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Convert level to string
 * @param level Log level
 * @return Level name
 */
const char* vj_log_level_name(VjLogLevel level);

/**
 * @brief Parse level from string
 * @param name Level name
 * @return Log level (VJ_LOG_INFO if unknown)
 */
VjLogLevel vj_log_level_parse(const char* name);

/**
 * @brief Get current timestamp
 * @param ts Output timestamp
 */
void vj_log_timestamp(struct timespec* ts);

/**
 * @brief Get current thread ID
 * @return Thread ID
 */
uint64_t vj_log_thread_id(void);

#endif /* VJ_LOGGING_H */
