#include "vj/time_lib_impl.hpp"

#define VJ_TIME_INTEROP(name) \
    VjValue name(VjVM* vm, VjValue* args, int arg_count) { \
        return vj::stdlib::name##_impl(vm, args, arg_count); \
    }
VJ_TIME_INTEROP(vj_time_now)
VJ_TIME_INTEROP(vj_time_nowMs)
VJ_TIME_INTEROP(vj_time_nowNs)
VJ_TIME_INTEROP(vj_time_sleep)
VJ_TIME_INTEROP(vj_time_sleepMs)
VJ_TIME_INTEROP(vj_time_year)
VJ_TIME_INTEROP(vj_time_month)
VJ_TIME_INTEROP(vj_time_day)
VJ_TIME_INTEROP(vj_time_hour)
VJ_TIME_INTEROP(vj_time_minute)
VJ_TIME_INTEROP(vj_time_second)
VJ_TIME_INTEROP(vj_time_weekday)
VJ_TIME_INTEROP(vj_time_yearday)
VJ_TIME_INTEROP(vj_time_format)
VJ_TIME_INTEROP(vj_time_parse)
VJ_TIME_INTEROP(vj_time_toIso)
VJ_TIME_INTEROP(vj_time_timezone)
VJ_TIME_INTEROP(vj_time_utc)
VJ_TIME_INTEROP(vj_time_local)
VJ_TIME_INTEROP(vj_time_clock)
VJ_TIME_INTEROP(vj_time_perf)
#undef VJ_TIME_INTEROP
