/** @file vj_native_time_interop.cpp */
#include "vj/runtime/vj_native_time_impl.hpp"

extern "C" {
int64_t vj_time_now(void) { return vj::runtime::native_time_now_impl(); }
int64_t vj_time_epoch(void) { return vj::runtime::native_time_epoch_impl(); }
double vj_time_nowMs(void) { return vj::runtime::native_time_now_ms_impl(); }
void vj_time_sleep(int64_t ms) { vj::runtime::native_time_sleep_impl(ms); }
VjNativeString* vj_time_format(int64_t timestamp, const VjNativeString* fmt) {
    return vj::runtime::native_time_format_impl(timestamp, fmt);
}
VjNativeString* vj_time_format_utc(int64_t timestamp, const VjNativeString* fmt) {
    return vj::runtime::native_time_format_utc_impl(timestamp, fmt);
}
int64_t vj_time_parse(const VjNativeString* value, const VjNativeString* fmt) {
    return vj::runtime::native_time_parse_impl(value, fmt);
}
int64_t vj_time_parse_utc(const VjNativeString* value, const VjNativeString* fmt) {
    return vj::runtime::native_time_parse_utc_impl(value, fmt);
}
int64_t vj_time_year(void) { return vj::runtime::native_time_year_impl(); }
int64_t vj_time_month(void) { return vj::runtime::native_time_month_impl(); }
int64_t vj_time_day(void) { return vj::runtime::native_time_day_impl(); }
int64_t vj_time_hour(void) { return vj::runtime::native_time_hour_impl(); }
int64_t vj_time_minute(void) { return vj::runtime::native_time_minute_impl(); }
int64_t vj_time_second(void) { return vj::runtime::native_time_second_impl(); }
}
