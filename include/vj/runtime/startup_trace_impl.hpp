#pragma once

#include "vj/platform.hpp"
#include <array>
#include <cstdio>
#include <chrono>
#include <cstdint>

namespace vj::runtime {

// Diagnostic output is never a product data sink.  Keep a process-wide hard
// ceiling so an accidental or stale environment setting cannot turn a
// long-lived service into a disk-filling JSONL producer.  Callers may choose
// a smaller limit for a narrower experiment, but cannot raise this bound.
inline constexpr std::uint64_t kStartupTraceDefaultMaxBytes = 16ULL * 1024ULL * 1024ULL;
inline constexpr std::uint64_t kStartupTraceDefaultMaxEvents = 100000ULL;
inline constexpr std::uint64_t kStartupTraceHardMaxBytes = 256ULL * 1024ULL * 1024ULL;
inline constexpr std::uint64_t kStartupTraceHardMaxEvents = 2000000ULL;
inline constexpr std::uint64_t kStartupTraceTruncationReserveBytes = 512ULL;

inline constexpr std::array kStartupTraceDurationPhases = {
    "cpp.component-tier.jit-queue-delay",
    "cpp.component-tier.jit-compile-duration",
    "cpp.component-tier.jit-scheduled-to-published",
    "cpp.scheduler.advance",
    "cpp.component-baseline.compile-lock-wait",
    "cpp.component-runtime.aot-shared-catalog",
    "cpp.component-runtime.aot-worker-catalog",
    "cpp.component-tier.jit-compile-failed-duration",
    "cpp.component-tier.trace-published",
    "cpp.component-trace.compile-duration",
    "source.parse",
    "semantic.interface-pack",
    "cpp.package-discovery",
    "cpp.package-dependency-admission",
    "semantic.analysis",
    "cpp.checked-program-lowering",
    "cpp.checked-program-admission",
};

struct StartupTraceState {
    struct TierPublication {
        std::uint64_t count = 0;
        std::int64_t last_unix_us = 0;
    };
    std::array<TierPublication, 4> tier_publications{};
    struct AggregatedPhase {
        char phase[96] = {};
        std::uint64_t repeats = 0;
        bool active = false;
    };
    struct AggregatedJitFailureFunction {
        char phase[192] = {};
        std::uint64_t repeats = 0;
        bool active = false;
    };
    struct AggregatedTraceNoRegionFunction {
        char phase[192] = {};
        std::uint64_t repeats = 0;
        bool active = false;
    };
    struct AggregatedDuration {
        std::uint64_t samples = 0;
        double total_ms = 0.0;
        double minimum_ms = 0.0;
        double maximum_ms = 0.0;
    };
    struct AggregatedMetric {
        char metric[96] = {};
        std::uint64_t repeats = 0;
        unsigned long long last_value = 0;
        bool active = false;
    };
    FILE* output = nullptr;
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
    StartupTraceState* parent = nullptr;
    bool owns_output = false;
    std::uint64_t max_bytes = kStartupTraceDefaultMaxBytes;
    std::uint64_t max_events = kStartupTraceDefaultMaxEvents;
    std::uint64_t bytes_written = 0;
    std::uint64_t events_written = 0;
    bool truncated = false;
    bool truncation_recorded = false;
    // Runtime diagnostics may observe the same phase repeatedly (for example
    // a hot tier boundary). Keep the trace event stream bounded by coalescing
    // consecutive identical phases and publishing their count at the next
    // phase boundary or close.
    char last_phase[256] = {};
    std::uint64_t repeated_phase_count = 0;
    // Invocation diagnostics are useful for proving admission, but recording
    // one JSON object for every baseline call turns a long-lived service into
    // an unbounded producer when the calls are interleaved with other phases.
    // Keep a small, fixed aggregation table so the first observation remains
    // visible and later observations become one audited count at close.
    AggregatedPhase baseline_invocation_phases[2] = {};
    // Repeated GC/scheduler metrics are aggregated by name so a long-lived
    // worker cannot consume the trace budget once per pump turn.
    AggregatedMetric repeated_metrics[32] = {};
    AggregatedPhase repeated_phases[64] = {};
    // Low-cardinality compiler profile phases must remain observable even
    // when untrusted dynamic identities have filled the aggregation table.
    // Keep their first observation in a fixed table; never allocate or reopen
    // one record per invocation.
    // Keep headroom for the complete bounded priority list. This table must
    // not be smaller than is_priority_profile_phase()'s recognized names,
    // or the last priority phases would silently fall back to the saturated
    // dynamic table and disappear from root-cause traces.
    AggregatedPhase priority_profile_phases[128] = {};
    // Promotion, trace compilation and source-cold phase timings need every
    // sample for cost attribution. Keep bounded summaries instead of one trace
    // record per compiler job or source phase.
    AggregatedDuration duration_profiles[kStartupTraceDurationPhases.size()] = {};
    // Function-level no-profitable-version events are high-cardinality but
    // directly needed to attribute promotion rejection. Keep a separate
    // bounded table so package/lowering phases cannot evict them.
    AggregatedJitFailureFunction jit_failure_function_phases[96] = {};
    std::uint64_t jit_failure_function_overflow_events = 0;
    // No-region trace rejections must retain their owning function even when
    // the generic dynamic phase table is saturated.
    AggregatedTraceNoRegionFunction trace_no_region_function_phases[96] = {};
    std::uint64_t trace_no_region_function_overflow_events = 0;
    // Dynamic phase identities are untrusted input to diagnostics. Once the
    // fixed aggregation table is full, never fall back to one record per
    // observation; retain a bounded count and publish one overflow summary.
    std::uint64_t phase_overflow_events = 0;
    bool phase_overflow_recorded = false;
    // Admission gates are audit-critical even when dynamic diagnostic phase
    // identities exhaust the bounded aggregation table. Keep one record for
    // each reserved compiler boundary without reopening per-event output.
    bool checked_program_lowering_recorded = false;
    bool checked_program_admission_recorded = false;
    bool initializers_complete_recorded = false;
    bool artifact_native_image_decode_recorded = false;
    bool component_runtime_aot_recorded = false;
    bool component_tier_native_optimized_recorded = false;
    bool component_tier_trace_published_recorded = false;
    bool component_tier_promotion_enabled_recorded = false;
    bool component_tier_trace_backedge_threshold_recorded = false;
    bool component_tier_jit_feedback_threshold_recorded = false;
    bool component_tier_trace_feedback_threshold_recorded = false;
    bool component_tier_trace_async_resume_threshold_recorded = false;
    bool component_gc_collect_begin_recorded = false;
    bool component_gc_collect_complete_recorded = false;
    bool startup_begin_recorded = false;
    bool vm_execute_begin_recorded = false;
    bool vm_execute_end_recorded = false;
    bool listener_ready_recorded = false;
    bool startup_end_recorded = false;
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
