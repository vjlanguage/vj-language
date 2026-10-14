#pragma once

#include <cstdlib>
#include <string>

namespace vj::runtime {

// Diagnostic environment variables configure a process before it starts.
// Snapshot the controls used by hot runtime paths once so disabled diagnostics
// do not repeatedly enter libc getenv() during ordinary execution.
struct RuntimeDiagnosticConfig {
    bool struct_debug_set = false;
    bool native_async_trace_set = false;
    bool native_async_trace_enabled = false;
    bool native_lifetime_trace_set = false;
    bool transport_trace_enabled = false;
    bool http_profile_set = false;
    bool http_profile_enabled = false;
    bool http_stage_profile_enabled = false;
    bool vm_stats_file_set = false;
    std::string baseline_tier_trace_file;
    std::string startup_trace_file;
    std::string native_result_root_trace_file;
    std::string js_promise_reference_trace_file;
};

inline const RuntimeDiagnosticConfig& runtime_diagnostic_config() {
    static const RuntimeDiagnosticConfig config = [] {
        RuntimeDiagnosticConfig value;

        value.struct_debug_set = std::getenv("VJ_STRUCT_DEBUG") != nullptr;

        const char* const async_trace = std::getenv("VJ_NATIVE_ASYNC_TRACE");
        value.native_async_trace_set = async_trace != nullptr;
        value.native_async_trace_enabled = async_trace && async_trace[0] != '\0' &&
            async_trace[0] != '0';

        value.native_lifetime_trace_set =
            std::getenv("VJ_NATIVE_LIFETIME_TRACE") != nullptr;

        const char* const transport_trace = std::getenv("VJ_TRANSPORT_TRACE");
        value.transport_trace_enabled = transport_trace &&
            transport_trace[0] != '\0' && transport_trace[0] != '0';

        const char* const http_profile = std::getenv("VJ_HTTP_PROFILE");
        value.http_profile_set = http_profile != nullptr;
        value.http_profile_enabled = http_profile && http_profile[0] != '\0' &&
            http_profile[0] != '0';

        const char* const http_stage_profile = std::getenv("VJ_HTTP_STAGE_PROFILE");
        value.http_stage_profile_enabled = http_stage_profile &&
            http_stage_profile[0] != '\0' && http_stage_profile[0] != '0';

        const char* const vm_stats_file = std::getenv("VJ_VM_STATS_FILE");
        value.vm_stats_file_set = vm_stats_file && vm_stats_file[0] != '\0';

        const char* const tier_trace =
            std::getenv("VJ_VM_BASELINE_TIER_TRACE_FILE");
        if (tier_trace && tier_trace[0] != '\0') {
            value.baseline_tier_trace_file = tier_trace;
        }

        const char* const startup_trace = std::getenv("VJ_STARTUP_TRACE_FILE");
        if (startup_trace && startup_trace[0] != '\0') {
            value.startup_trace_file = startup_trace;
        }

        const char* const native_result_trace =
            std::getenv("VJ_NATIVE_RESULT_ROOT_TRACE_FILE");
        if (native_result_trace && native_result_trace[0] != '\0') {
            value.native_result_root_trace_file = native_result_trace;
        }

        const char* const promise_reference_trace =
            std::getenv("VJ_JS_PROMISE_REFERENCE_TRACE_FILE");
        if (promise_reference_trace && promise_reference_trace[0] != '\0') {
            value.js_promise_reference_trace_file = promise_reference_trace;
        }
        return value;
    }();
    return config;
}

}  // namespace vj::runtime
