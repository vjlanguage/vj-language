#ifndef VJ_CPP_STARTUP_TRACE_EVENT_H
#define VJ_CPP_STARTUP_TRACE_EVENT_H

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*VjCppStartupTraceEventFn)(void* context, const char* phase, double duration_ms);
typedef void (*VjCppStartupTraceMetricFn)(void* context, const char* metric, unsigned long long value);

#ifdef __cplusplus
}
#endif

#endif
