/**
 * @file time_lib.h
 * @brief Time and date functions for VJ standard library
 */

#ifndef VJ_TIME_LIB_HPP
#define VJ_TIME_LIB_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vj/value.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjVM;

// ============================================================================
// Time Functions
// ============================================================================

/**
 * time.now() - Get current time in seconds since epoch
 */
VjValue vj_time_now(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.nowMs() - Get current time in milliseconds
 */
VjValue vj_time_nowMs(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.nowNs() - Get current time in nanoseconds (high resolution)
 */
VjValue vj_time_nowNs(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.sleep(seconds) - Sleep for specified seconds
 */
VjValue vj_time_sleep(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.sleepMs(milliseconds) - Sleep for specified milliseconds
 */
VjValue vj_time_sleepMs(VjVM* vm, VjValue* args, int arg_count);

// ============================================================================
// Date Functions
// ============================================================================

/**
 * time.year(timestamp?) - Get year
 */
VjValue vj_time_year(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.month(timestamp?) - Get month (1-12)
 */
VjValue vj_time_month(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.day(timestamp?) - Get day of month (1-31)
 */
VjValue vj_time_day(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.hour(timestamp?) - Get hour (0-23)
 */
VjValue vj_time_hour(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.minute(timestamp?) - Get minute (0-59)
 */
VjValue vj_time_minute(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.second(timestamp?) - Get second (0-59)
 */
VjValue vj_time_second(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.weekday(timestamp?) - Get day of week (0=Sunday, 6=Saturday)
 */
VjValue vj_time_weekday(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.yearday(timestamp?) - Get day of year (1-366)
 */
VjValue vj_time_yearday(VjVM* vm, VjValue* args, int arg_count);

// ============================================================================
// Formatting Functions
// ============================================================================

/**
 * time.format(format, timestamp?) - Format time as string
 */
VjValue vj_time_format(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.parse(string, format) - Parse time from string
 */
VjValue vj_time_parse(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.toIso(timestamp?) - Format as ISO 8601 string
 */
VjValue vj_time_toIso(VjVM* vm, VjValue* args, int arg_count);

// ============================================================================
// Time Zone Functions
// ============================================================================

/**
 * time.timezone() - Get current timezone offset in hours
 */
VjValue vj_time_timezone(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.utc(timestamp?) - Convert to UTC
 */
VjValue vj_time_utc(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.local(timestamp?) - Convert to local time
 */
VjValue vj_time_local(VjVM* vm, VjValue* args, int arg_count);

// ============================================================================
// Timer/Stopwatch
// ============================================================================

/**
 * time.clock() - Get CPU time used by program
 */
VjValue vj_time_clock(VjVM* vm, VjValue* args, int arg_count);

/**
 * time.perf() - Get high-resolution performance counter
 */
VjValue vj_time_perf(VjVM* vm, VjValue* args, int arg_count);

#endif /* VJ_TIME_LIB_H */
