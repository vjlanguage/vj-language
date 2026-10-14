/**
 * @file vj_logger.h
 * @brief VJ Unified Logger C ABI
 *
 * Provides a simple C-callable logging facade. When VJ_USE_SPDLOG is defined
 * (i.e. compiled with -Dspdlog=true), the implementation routes all messages
 * through spdlog::stdout_color_mt("vj"). Otherwise it falls back to a minimal
 * fprintf(stderr, ...) shim so callers compile cleanly in both modes.
 *
 * Log level is controlled at runtime via the VJ_LOG_LEVEL environment variable:
 *   trace | debug | info | warn | error | off   (default: info)
 */

#ifndef VJ_LOGGER_HPP
#define VJ_LOGGER_HPP

void vj_log_trace(const char* msg);
void vj_log_debug(const char* msg);
void vj_log_info(const char* msg);
void vj_log_warn(const char* msg);
void vj_log_error(const char* msg);

/** Initialise logger (reads VJ_LOG_LEVEL env var). Safe to call multiple times. */
void vj_log_init(void);
/** Flush and shut down logger. */
void vj_log_shutdown(void);

#endif /* VJ_LOGGER_H */
