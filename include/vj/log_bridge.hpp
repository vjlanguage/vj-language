/**
 * @file log_bridge.h
 * @brief Process-owned bridge from public std.log to the C logging ABI.
 *
 * Keeps sink ownership in include/vj/logging.hpp while exposing a small
 * VJ-facing emit/level/capture surface shared by VM and native.
 */

#ifndef VJ_LOG_BRIDGE_HPP
#define VJ_LOG_BRIDGE_HPP

#include <stddef.h>
#include <stdbool.h>

namespace vj::runtime {

/** Ensure root logger has a console sink (idempotent). */
void log_bridge_ensure_default(void);

/**
 * Emit a record through the named logger (empty/"root" → root).
 * `message` is the sink payload (typically the redacted canonical line).
 */
bool log_bridge_emit(const char* level, const char* logger_name, const char* message);

/** Set root logger threshold. Level names are case-insensitive (trace…off). */
bool log_bridge_set_level(const char* level);

/** Lowercase level name for the root logger (`info`, `error`, …). */
const char* log_bridge_get_level(void);

/** Flush root logger handlers. Idempotent. */
void log_bridge_flush(void);

/** Enable (1) or disable (0) in-process callback capture on the root logger. */
void log_bridge_use_capture(int enabled);

size_t log_bridge_capture_count(void);
const char* log_bridge_capture_at(size_t index);
void log_bridge_capture_clear(void);

}  // namespace vj::runtime

#endif /* VJ_LOG_BRIDGE_H */
