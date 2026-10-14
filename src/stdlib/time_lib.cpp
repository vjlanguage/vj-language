/**
 * @file time_lib.cpp
 * @brief Time and date functions implementation
 */

#include "vj/time_lib.hpp"
#include "vj/value.hpp"
#include "vj/time_lib_impl.hpp"

#include <ctime>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <charconv>
#include <cctype>
#include <system_error>
#include <time.h>


#ifdef _WIN32
#include <windows.h>
#else
#include <sys/time.h>
#include <unistd.h>
#endif
#define vj_time_now vj_time_now_impl
#define vj_time_nowMs vj_time_nowMs_impl
#define vj_time_nowNs vj_time_nowNs_impl
#define vj_time_sleep vj_time_sleep_impl
#define vj_time_sleepMs vj_time_sleepMs_impl
#define vj_time_year vj_time_year_impl
#define vj_time_month vj_time_month_impl
#define vj_time_day vj_time_day_impl
#define vj_time_hour vj_time_hour_impl
#define vj_time_minute vj_time_minute_impl
#define vj_time_second vj_time_second_impl
#define vj_time_weekday vj_time_weekday_impl
#define vj_time_yearday vj_time_yearday_impl
#define vj_time_format vj_time_format_impl
#define vj_time_parse vj_time_parse_impl
#define vj_time_toIso vj_time_toIso_impl
#define vj_time_timezone vj_time_timezone_impl
#define vj_time_utc vj_time_utc_impl
#define vj_time_local vj_time_local_impl
#define vj_time_clock vj_time_clock_impl
#define vj_time_perf vj_time_perf_impl

namespace vj::stdlib {


// ============================================================================
// Time Functions
// ============================================================================

VjValue vj_time_now(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    (void)args;
    (void)arg_count;
    
    return vj_number_value((double)time(nullptr));
}

VjValue vj_time_nowMs(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    (void)args;
    (void)arg_count;
    
#ifdef _WIN32
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    uint64_t time = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    // Convert from 100-nanosecond intervals since 1601 to milliseconds since 1970
    time = (time - 116444736000000000ULL) / 10000;
    return vj_number_value((double)time);
#else
    struct timeval tv; // NOLINT(misc-include-cleaner): POSIX timeval type.
    gettimeofday(&tv, nullptr);
    return vj_number_value(((double)tv.tv_sec * 1000.0) + ((double)tv.tv_usec / 1000.0));
#endif
}

VjValue vj_time_nowNs(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    (void)args;
    (void)arg_count;
    
#ifdef _WIN32
    LARGE_INTEGER freq, count;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&count);
    return vj_number_value((double)count.QuadPart * 1000000000.0 / (double)freq.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts); // NOLINT(misc-include-cleaner): POSIX monotonic clock API.
    return vj_number_value(((double)ts.tv_sec * 1000000000.0) + (double)ts.tv_nsec);
#endif
}

VjValue vj_time_sleep(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_null_value();

    double seconds = 0.0;
    if (vj_is_number(args[0])) {
        seconds = vj_as_number(args[0]);
    } else if (vj_is_int(args[0])) {
        seconds = static_cast<double>(vj_as_int(args[0]));
    }

    if (seconds <= 0) return vj_null_value();
    
#ifdef _WIN32
    Sleep((DWORD)(seconds * 1000));
#else
    usleep((useconds_t)(seconds * 1000000)); // NOLINT(misc-include-cleaner): POSIX sleep API.
#endif
    
    return vj_null_value();
}

VjValue vj_time_sleepMs(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_null_value();

    int64_t ms = 0;
    if (vj_is_int(args[0])) {
        ms = vj_as_int(args[0]);
    } else if (vj_is_number(args[0])) {
        ms = static_cast<int64_t>(vj_as_number(args[0]));
    }

    if (ms <= 0) return vj_null_value();
    
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)(ms * 1000)); // NOLINT(misc-include-cleaner): POSIX sleep API.
#endif
    
    return vj_null_value();
}

// ============================================================================
// Date Functions
// ============================================================================

static struct tm* get_time_struct(VjValue* args, int arg_count) {
    time_t t;
    
    if (arg_count >= 1) {
        if (vj_is_number(args[0])) {
            t = (time_t)vj_as_number(args[0]);
        } else if (vj_is_int(args[0])) {
            t = (time_t)vj_as_int(args[0]);
        } else {
            t = time(nullptr);
        }
    } else {
        t = time(nullptr);
    }
    
    static thread_local struct tm local_time;
#ifdef _WIN32
    return localtime_s(&local_time, &t) == 0 ? &local_time : nullptr;
#else
    return localtime_r(&t, &local_time);
#endif
}

VjValue vj_time_year(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    struct tm const* tm = get_time_struct(args, arg_count);
    return vj_int_value(tm ? tm->tm_year + 1900 : 0);
}

VjValue vj_time_month(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    struct tm const* tm = get_time_struct(args, arg_count);
    return vj_int_value(tm ? tm->tm_mon + 1 : 0);  // 1-12
}

VjValue vj_time_day(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    struct tm const* tm = get_time_struct(args, arg_count);
    return vj_int_value(tm ? tm->tm_mday : 0);
}

VjValue vj_time_hour(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    struct tm const* tm = get_time_struct(args, arg_count);
    return vj_int_value(tm ? tm->tm_hour : 0);
}

VjValue vj_time_minute(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    struct tm const* tm = get_time_struct(args, arg_count);
    return vj_int_value(tm ? tm->tm_min : 0);
}

VjValue vj_time_second(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    struct tm const* tm = get_time_struct(args, arg_count);
    return vj_int_value(tm ? tm->tm_sec : 0);
}

VjValue vj_time_weekday(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    struct tm const* tm = get_time_struct(args, arg_count);
    return vj_int_value(tm ? tm->tm_wday : 0);  // 0=Sunday
}

VjValue vj_time_yearday(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    struct tm const* tm = get_time_struct(args, arg_count);
    return vj_int_value(tm ? tm->tm_yday + 1 : 0);  // 1-366
}

// ============================================================================
// Formatting Functions
// ============================================================================

VjValue vj_time_format(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_string_value("");
    }
    
    VjString* format_str = vj_as_string(args[0]);
    const char* format = format_str ? format_str->chars : nullptr;
    struct tm const* tm = get_time_struct(args + 1, arg_count - 1);

    char buffer[256];
    if (!tm || strftime(buffer, sizeof(buffer), format, tm) == 0) {
        return vj_string_value("");
    }
    
    return vj_string_value(buffer);
}

#if defined(_WIN32) || defined(__APPLE__)
static bool parse_time_integer(const char*& cursor, int& value) {
    if (!cursor || !std::isdigit(static_cast<unsigned char>(*cursor))) {
        return false;
    }
    const char* const end = cursor + strlen(cursor);
    auto const parsed = std::from_chars(cursor, end, value);
    if (parsed.ec != std::errc{} || parsed.ptr == cursor) {
        return false;
    }
    cursor = parsed.ptr;
    return true;
}

static bool parse_manual_datetime(const char* input, char date_separator, bool month_first,
                                  struct tm* result) {
    if (!input || !result) return false;

    const char* cursor = input;
    int first = 0;
    int second = 0;
    int third = 0;
    if (!parse_time_integer(cursor, first) || *cursor != date_separator) {
        return false;
    }
    ++cursor;
    if (!parse_time_integer(cursor, second) || *cursor != date_separator) {
        return false;
    }
    ++cursor;
    if (!parse_time_integer(cursor, third)) {
        return false;
    }

    int const year = month_first ? third : first;
    int const month = month_first ? first : second;
    int const day = month_first ? second : third;
    if (year < 1900 || month < 1 || month > 12 || day < 1 || day > 31) {
        return false;
    }

    int hour = 0;
    int minute = 0;
    int second_value = 0;
    if (*cursor != '\0') {
        if (*cursor != ' ' && *cursor != 'T') return false;
        ++cursor;
        if (!parse_time_integer(cursor, hour) || *cursor != ':') {
            return false;
        }
        ++cursor;
        if (!parse_time_integer(cursor, minute) || *cursor != ':') {
            return false;
        }
        ++cursor;
        if (!parse_time_integer(cursor, second_value) || *cursor != '\0') {
            return false;
        }
        if (hour > 23 || minute > 59 || second_value > 60) return false;
    }

    result->tm_year = year - 1900;
    result->tm_mon = month - 1;
    result->tm_mday = day;
    result->tm_hour = hour;
    result->tm_min = minute;
    result->tm_sec = second_value;
    return true;
}
#endif

VjValue vj_time_parse(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_number_value(0.0);
    }
    
    const char* str = vj_as_cstring(args[0]);
    const char* format = (arg_count >= 2 && vj_is_string(args[1])) 
        ? vj_as_cstring(args[1]) : "%Y-%m-%d %H:%M:%S";
    
    struct tm tm;
    memset(&tm, 0, sizeof(tm));
    tm.tm_isdst = -1;  // Let mktime determine DST
    
    // Try strptime if available (POSIX), otherwise manual parse
#if !defined(_WIN32) && !defined(__APPLE__)
    // strptime is available on Linux/BSD
    char* result = strptime(str, format, &tm);
    if (!result) {
        return vj_number_value(0.0);
    }
#else
    // Manual parsing for common formats on Windows/macOS
    // Support: %Y-%m-%d, %Y-%m-%dT%H:%M:%S, %Y/%m/%d, etc.
    if (!parse_manual_datetime(str, '-', false, &tm) &&
        !parse_manual_datetime(str, '/', false, &tm) &&
        !parse_manual_datetime(str, '/', true, &tm)) {
        // Couldn't parse
        return vj_number_value(0.0);
    }
    
    (void)format;  // Format hint not used in fallback parser
#endif

    time_t const timestamp = mktime(&tm);
    if (timestamp == (time_t)-1) {
        return vj_number_value(0.0);
    }
    
    return vj_number_value((double)timestamp);
}

VjValue vj_time_toIso(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    struct tm const* tm = get_time_struct(args, arg_count);

    char buffer[64];
    if (!tm) return vj_string_value("");
    
    snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02d",
             tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
             tm->tm_hour, tm->tm_min, tm->tm_sec);
    
    return vj_string_value(buffer);
}

// ============================================================================
// Time Zone Functions
// ============================================================================

VjValue vj_time_timezone(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    (void)args;
    (void)arg_count;

    time_t const now = time(nullptr);
    struct tm local_storage{};
    struct tm utc_storage{};
#ifdef _WIN32
    struct tm* local = localtime_s(&local_storage, &now) == 0 ? &local_storage : nullptr;
    struct tm* utc = gmtime_s(&utc_storage, &now) == 0 ? &utc_storage : nullptr;
#else
    struct tm const* local = localtime_r(&now, &local_storage);
    struct tm const* utc = gmtime_r(&now, &utc_storage);
#endif
    
    if (!local || !utc) return vj_number_value(0.0);

    int const diff = (local->tm_hour - utc->tm_hour) + ((local->tm_mday - utc->tm_mday) * 24);

    return vj_number_value((double)diff);
}

VjValue vj_time_utc(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    time_t t;
    if (arg_count >= 1) {
        if (vj_is_number(args[0])) {
            t = (time_t)vj_as_number(args[0]);
        } else if (vj_is_int(args[0])) {
            t = (time_t)vj_as_int(args[0]);
        } else {
            t = time(nullptr);
        }
    } else {
        t = time(nullptr);
    }
    
    // For now, just return the timestamp
    // Full UTC conversion would return a date object
    return vj_number_value((double)t);
}

VjValue vj_time_local(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    (void)args;
    (void)arg_count;
    
    // For now, just return current time
    return vj_number_value((double)time(nullptr));
}

// ============================================================================
// Timer/Stopwatch
// ============================================================================

VjValue vj_time_clock(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    (void)args;
    (void)arg_count;
    
    return vj_number_value((double)clock() / (double)CLOCKS_PER_SEC);
}

VjValue vj_time_perf(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    (void)args;
    (void)arg_count;
    
#ifdef _WIN32
    LARGE_INTEGER freq, count;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&count);
    return vj_number_value((double)count.QuadPart / (double)freq.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return vj_number_value((double)ts.tv_sec + ((double)ts.tv_nsec / 1000000000.0));
#endif
}

} // namespace vj::stdlib

#undef vj_time_now
#undef vj_time_nowMs
#undef vj_time_nowNs
#undef vj_time_sleep
#undef vj_time_sleepMs
#undef vj_time_year
#undef vj_time_month
#undef vj_time_day
#undef vj_time_hour
#undef vj_time_minute
#undef vj_time_second
#undef vj_time_weekday
#undef vj_time_yearday
#undef vj_time_format
#undef vj_time_parse
#undef vj_time_toIso
#undef vj_time_timezone
#undef vj_time_utc
#undef vj_time_local
#undef vj_time_clock
#undef vj_time_perf
