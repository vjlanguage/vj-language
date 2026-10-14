/**
 * vjlanguage Debug Logging Utilities
 * 
 * Provides compile-time and runtime configurable debug logging
 * with support for log levels, source location tracking, and colored output.
 * 
 * Usage:
 *   #define VJ_DEBUG_ENABLED  // Enable debug output (before including)
 *   #include "vj/debug.hpp"
 * 
 *   VJ_DEBUG("Processing %d items", count);
 *   VJ_INFO("Server started on port %d", port);
 *   VJ_WARN("Deprecated function called");
 *   VJ_ERROR("Failed to open file: %s", filename);
 */

#ifndef VJ_DEBUG_HPP
#define VJ_DEBUG_HPP

#include <stdio.h>
#include <stdbool.h>
#include <stdarg.h>

// ============================================================================
// Log Levels
// ============================================================================

enum VJLogLevel {
    VJ_LOG_TRACE = 0,   // Very detailed debugging
    VJ_LOG_DEBUG = 1,   // Debug information
    VJ_LOG_INFO  = 2,   // Informational messages
    VJ_LOG_WARN  = 3,   // Warning messages
    VJ_LOG_ERROR = 4,   // Error messages
    VJ_LOG_FATAL = 5,   // Fatal errors (program will exit)
    VJ_LOG_OFF   = 6    // Disable all logging
};

// ============================================================================
// Configuration
// ============================================================================

struct VJDebugConfig {
    VJLogLevel min_level;       // Minimum log level to output
    bool show_timestamp;        // Include timestamp in output
    bool show_level;            // Include level name in output
    bool show_location;         // Include file:line in output
    bool show_function;         // Include function name in output
    bool use_colors;            // Use ANSI colors
    FILE* output;               // Output stream (default: stderr)
    FILE* file_output;          // Optional file output
    const char* prefix;         // Optional prefix for all messages
};

// ============================================================================
// Global State Functions
// ============================================================================

/**
 * Initialize debug system with default configuration
 */
void vj_debug_init(void);

/**
 * Shutdown debug system and flush outputs
 */
void vj_debug_shutdown(void);

/**
 * Get current debug configuration
 */
VJDebugConfig* vj_debug_get_config(void);

/**
 * Set minimum log level
 */
void vj_debug_set_level(VJLogLevel level);

/**
 * Get current minimum log level
 */
VJLogLevel vj_debug_get_level(void);

/**
 * Enable/disable colored output
 */
void vj_debug_set_colors(bool enabled);

/**
 * Enable/disable timestamp in output
 */
void vj_debug_set_timestamp(bool enabled);

/**
 * Enable/disable source location in output
 */
void vj_debug_set_location(bool enabled);

/**
 * Set output stream (default: stderr)
 */
void vj_debug_set_output(FILE* stream);

/**
 * Set file output (in addition to stream)
 * Pass NULL to disable file output
 */
void vj_debug_set_file(const char* filename);

/**
 * Set message prefix
 */
void vj_debug_set_prefix(const char* prefix);

// ============================================================================
// Core Logging Function
// ============================================================================

/**
 * Log a message (internal - use macros instead)
 */
void vj_debug_log(VJLogLevel level, const char* file, int line, 
                  const char* func, const char* fmt, ...);

/**
 * Log a message with va_list (internal)
 */
void vj_debug_logv(VJLogLevel level, const char* file, int line,
                   const char* func, const char* fmt, va_list args);

/**
 * Check if a log level is enabled
 */
bool vj_debug_is_enabled(VJLogLevel level);

/**
 * Get log level name as string
 */
const char* vj_debug_level_name(VJLogLevel level);

// ============================================================================
// Logging Macros
// ============================================================================

// Compile-time debug enable/disable
#ifndef VJ_DEBUG_ENABLED
    #ifdef NDEBUG
        #define VJ_DEBUG_ENABLED 0
    #else
        #define VJ_DEBUG_ENABLED 1
    #endif
#endif

// Core logging macro
#define VJ_LOG(level, ...) \
    do { \
        if (vj_debug_is_enabled(level)) { \
            vj_debug_log(level, __FILE__, __LINE__, __func__, __VA_ARGS__); \
        } \
    } while (0)

// Level-specific macros
#if VJ_DEBUG_ENABLED
    #define VJ_TRACE(...) VJ_LOG(VJ_LOG_TRACE, __VA_ARGS__)
    #define VJ_DEBUG(...) VJ_LOG(VJ_LOG_DEBUG, __VA_ARGS__)
#else
    #define VJ_TRACE(...) ((void)0)
    #define VJ_DEBUG(...) ((void)0)
#endif

#define VJ_INFO(...)  VJ_LOG(VJ_LOG_INFO,  __VA_ARGS__)
#define VJ_WARN(...)  VJ_LOG(VJ_LOG_WARN,  __VA_ARGS__)
#define VJ_ERROR(...) VJ_LOG(VJ_LOG_ERROR, __VA_ARGS__)
#define VJ_FATAL(...) VJ_LOG(VJ_LOG_FATAL, __VA_ARGS__)

// Conditional logging
#define VJ_LOG_IF(cond, level, ...) \
    do { if (cond) VJ_LOG(level, __VA_ARGS__); } while (0)

#define VJ_DEBUG_IF(cond, ...) \
    do { if (cond) VJ_DEBUG(__VA_ARGS__); } while (0)

// Assert with logging
#define VJ_ASSERT(cond, ...) \
    do { \
        if (!(cond)) { \
            VJ_FATAL("Assertion failed: " #cond); \
            VJ_FATAL(__VA_ARGS__); \
        } \
    } while (0)

// Debug-only assert (disabled in release)
#if VJ_DEBUG_ENABLED
    #define VJ_DASSERT(cond, ...) VJ_ASSERT(cond, __VA_ARGS__)
#else
    #define VJ_DASSERT(cond, ...) ((void)0)
#endif

// ============================================================================
// Utility Macros
// ============================================================================

// Log entry/exit of functions
#define VJ_TRACE_ENTER() VJ_TRACE("Entering %s", __func__)
#define VJ_TRACE_EXIT()  VJ_TRACE("Exiting %s", __func__)

// Log with hex dump
void vj_debug_hexdump(VJLogLevel level, const char* file, int line,
                      const char* func, const void* data, size_t size,
                      const char* label);

#define VJ_HEXDUMP(level, data, size, label) \
    vj_debug_hexdump(level, __FILE__, __LINE__, __func__, data, size, label)

// Timing helpers
#define VJ_TIME_START(name) \
    struct timespec _vj_time_##name##_start; \
    clock_gettime(CLOCK_MONOTONIC, &_vj_time_##name##_start)

#define VJ_TIME_END(name) \
    do { \
        struct timespec _vj_time_end; \
        clock_gettime(CLOCK_MONOTONIC, &_vj_time_end); \
        double _elapsed = (_vj_time_end.tv_sec - _vj_time_##name##_start.tv_sec) * 1000.0 + \
                         (_vj_time_end.tv_nsec - _vj_time_##name##_start.tv_nsec) / 1000000.0; \
        VJ_DEBUG(#name " took %.3f ms", _elapsed); \
    } while (0)

#endif // VJ_DEBUG_H
