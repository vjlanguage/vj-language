#pragma once

#include "vj/platform.hpp"
#include <cstdio>
#include <chrono>

namespace vj::runtime {

struct StartupTraceState {
    FILE* output = nullptr;
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
    StartupTraceState* parent = nullptr;
    bool owns_output = false;
};

using StartupTracePhaseHook = void (*)(const char* phase, void* opaque);

VJ_API void startup_trace_init(StartupTraceState* state);
// Observe compiler-main entry only when tracing is enabled. Unix wall time
// permits bounded cross-process correlation; elapsed phase timing stays steady.
VJ_API void startup_trace_mark_process_entry();
VJ_API void startup_trace_event(StartupTraceState* state, const char* phase, double duration_ms);
VJ_API void startup_trace_metric(StartupTraceState* state, const char* metric, unsigned long long value);
VJ_API void startup_trace_runtime_event(const char* phase, double duration_ms);
// Cheap hot-path guard for process events. It is false when no trace file or
// phase hook is configured, so request dispatch does not acquire the trace
// mutex merely to discard a diagnostic event.
VJ_API bool startup_trace_process_enabled() noexcept;
// Publish an event across independently linked runtime images without
// depending on their process-local StartupTraceState instances.
VJ_API void startup_trace_process_event(const char* phase, double duration_ms);
VJ_API void startup_trace_process_metric(const char* metric, unsigned long long value);
VJ_API void startup_trace_process_phase(const char* phase,
                                        double cumulative_duration_ms,
                                        double exclusive_duration_ms,
                                        const char* category);
VJ_API void startup_trace_set_phase_hook(StartupTracePhaseHook hook, void* opaque);
VJ_API void startup_trace_clear_phase_hook(StartupTracePhaseHook hook, void* opaque);
VJ_API void startup_trace_close(StartupTraceState* state);
VJ_API void startup_trace_claim_process_owner();

} // namespace vj::runtime

// Native artifacts are separate processes and link the private native runtime
// archive instead of libvj_core.  Keep their trace lifecycle behind a small C
// ABI so generated LLVM `main` code does not depend on C++ namespace symbols.
extern "C" void vj_native_startup_trace_begin(void);
extern "C" void vj_native_startup_trace_event(const char* phase, double duration_ms);
extern "C" void vj_native_startup_trace_end(void);
