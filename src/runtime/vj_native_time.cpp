/** @file vj_native_time.cpp */

#include "vj/runtime/vj_native_time_impl.hpp"
#include "runtime/vj_native_runtime.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/time.h>
#include <unistd.h>
#endif

namespace vj::runtime {

int64_t native_time_now_impl(void) { return (int64_t)time(nullptr); }
int64_t native_time_epoch_impl(void) { return (int64_t)time(nullptr); }

double native_time_now_ms_impl(void) {
#ifdef _WIN32
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    uint64_t stamp = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    stamp = (stamp - 116444736000000000ULL) / 10000;
    return (double)stamp;
#else
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return ((double)tv.tv_sec * 1000.0) + ((double)tv.tv_usec / 1000.0);
#endif
}

void native_time_sleep_impl(int64_t ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, nullptr);
#endif
}

VjNativeString* native_time_format_impl(int64_t timestamp, const VjNativeString* fmt) {
    time_t const t = (time_t)timestamp;
    struct tm tm_info{};
#ifdef _WIN32
    if (localtime_s(&tm_info, &t) != 0) return native_make_string_impl("", 0);
#else
    if (localtime_r(&t, &tm_info) == nullptr) return native_make_string_impl("", 0);
#endif
    char buf[256];
    const char* format = fmt ? fmt->chars : "%Y-%m-%d %H:%M:%S";
    if (strftime(buf, sizeof(buf), format, &tm_info) == 0) {
        return native_make_string_impl("", 0);
    }
    return native_make_string_cstr_impl(buf);
}

VjNativeString* native_time_format_utc_impl(int64_t timestamp, const VjNativeString* fmt) {
    time_t const t = (time_t)timestamp;
    struct tm tm_info{};
#ifdef _WIN32
    if (gmtime_s(&tm_info, &t) != 0) return native_make_string_impl("", 0);
#else
    if (gmtime_r(&t, &tm_info) == nullptr) return native_make_string_impl("", 0);
#endif
    char buf[256];
    const char* format = fmt ? fmt->chars : "%Y-%m-%d %H:%M:%S";
    if (strftime(buf, sizeof(buf), format, &tm_info) == 0) {
        return native_make_string_impl("", 0);
    }
    return native_make_string_cstr_impl(buf);
}

static int64_t native_time_parse_value_impl(const VjNativeString* value, const VjNativeString* fmt, bool utc_mode) {
    if (!value) return -1;

    const char* str = value->chars;
    const char* format = fmt ? fmt->chars : "%Y-%m-%d %H:%M:%S";

    struct tm tm_info;
    memset(&tm_info, 0, sizeof(tm_info));
    tm_info.tm_isdst = -1;

#ifndef _WIN32
    if (strptime(str, format, &tm_info) == nullptr) {
        return -1;
    }
#else
    int year = 0, month = 0, day = 0, hour = 0, min = 0, sec = 0;
    if (sscanf(str, "%d-%d-%dT%d:%d:%d", &year, &month, &day, &hour, &min, &sec) < 3 &&
        sscanf(str, "%d-%d-%d %d:%d:%d", &year, &month, &day, &hour, &min, &sec) < 3 &&
        sscanf(str, "%d/%d/%d %d:%d:%d", &year, &month, &day, &hour, &min, &sec) < 3) {
        return -1;
    }
    tm_info.tm_year = year - 1900;
    tm_info.tm_mon = month - 1;
    tm_info.tm_mday = day;
    tm_info.tm_hour = hour;
    tm_info.tm_min = min;
    tm_info.tm_sec = sec;
#endif

#ifdef _WIN32
    const time_t parsed = utc_mode ? _mkgmtime(&tm_info) : mktime(&tm_info);
#else
    const time_t parsed = utc_mode ? timegm(&tm_info) : mktime(&tm_info);
#endif
    if (parsed == (time_t)-1) {
        return -1;
    }

    return (int64_t)parsed;
}

int64_t native_time_parse_impl(const VjNativeString* value, const VjNativeString* fmt) {
    return native_time_parse_value_impl(value, fmt, false);
}

int64_t native_time_parse_utc_impl(const VjNativeString* value, const VjNativeString* fmt) {
    return native_time_parse_value_impl(value, fmt, true);
}
// NOLINTEND(misc-include-cleaner)

static struct tm* get_now_tm(void) {
    time_t const t = time(nullptr);
    static thread_local struct tm local_tm{};
#ifdef _WIN32
    return localtime_s(&local_tm, &t) == 0 ? &local_tm : nullptr;
#else
    return localtime_r(&t, &local_tm) != nullptr ? &local_tm : nullptr;
#endif
}

int64_t native_time_year_impl(void)   {
    struct tm const* t = get_now_tm();
    return t ? t->tm_year + 1900 : 0;
}
int64_t native_time_month_impl(void)  {
    struct tm const* t = get_now_tm();
    return t ? t->tm_mon + 1 : 0;
}
int64_t native_time_day_impl(void)    {
    struct tm const* t = get_now_tm();
    return t ? t->tm_mday : 0;
}
int64_t native_time_hour_impl(void)   {
    struct tm const* t = get_now_tm();
    return t ? t->tm_hour : 0;
}
int64_t native_time_minute_impl(void) {
    struct tm const* t = get_now_tm();
    return t ? t->tm_min : 0;
}
int64_t native_time_second_impl(void) {
    struct tm const* t = get_now_tm();
    return t ? t->tm_sec : 0;
}


}  // namespace vj::runtime
