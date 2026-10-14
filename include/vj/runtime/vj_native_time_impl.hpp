#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

int64_t native_time_now_impl(void);
int64_t native_time_epoch_impl(void);
double native_time_now_ms_impl(void);
void native_time_sleep_impl(int64_t ms);
VjNativeString* native_time_format_impl(int64_t timestamp, const VjNativeString* fmt);
VjNativeString* native_time_format_utc_impl(int64_t timestamp, const VjNativeString* fmt);
int64_t native_time_parse_impl(const VjNativeString* value, const VjNativeString* fmt);
int64_t native_time_parse_utc_impl(const VjNativeString* value, const VjNativeString* fmt);
int64_t native_time_year_impl(void);
int64_t native_time_month_impl(void);
int64_t native_time_day_impl(void);
int64_t native_time_hour_impl(void);
int64_t native_time_minute_impl(void);
int64_t native_time_second_impl(void);

}  // namespace vj::runtime
