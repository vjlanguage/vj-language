#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <cerrno>
#include <limits>
#include <mutex>
#include <thread>
#ifndef _WIN32
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#ifdef _WIN32
#include <process.h>
#endif

namespace vj::runtime {
namespace {

constexpr char kVmStartupTraceOwner[] = "VJ_INTERNAL_STARTUP_TRACE_OWNER";

void set_vm_startup_trace_owner(bool owned) {
#ifdef _WIN32
    (void)_putenv_s(kVmStartupTraceOwner, owned ? "1" : "0");
#else
    (void)setenv(kVmStartupTraceOwner, owned ? "1" : "0", 1);
#endif
}

std::mutex& startup_trace_mutex() {
    static std::mutex mutex;
    return mutex;
}

StartupTraceState*& active_startup_trace() {
    static StartupTraceState* state = nullptr;
    return state;
}

StartupTracePhaseHook& active_phase_hook() {
    static StartupTracePhaseHook hook = nullptr;
    return hook;
}

void*& active_phase_hook_opaque() {
    static void* opaque = nullptr;
    return opaque;
}

std::int64_t wall_unix_microseconds() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

std::int64_t& process_entry_unix_microseconds() {
    static std::int64_t observed = 0;
    return observed;
}

long trace_process_id() {
#ifdef _WIN32
    return static_cast<long>(_getpid());
#else
    return static_cast<long>(getpid());
#endif
}

std::uint64_t trace_limit(const char* name, std::uint64_t fallback) {
    const char* value = std::getenv(name);
    if (!value || !value[0]) return fallback;
    char* end = nullptr;
    errno = 0;
    const unsigned long long parsed = std::strtoull(value, &end, 10);
    if (errno != 0 || end == value || *end != '\0' || parsed == 0) return fallback;
    const std::uint64_t requested = static_cast<std::uint64_t>(parsed);
    if (std::strcmp(name, "VJ_STARTUP_TRACE_MAX_BYTES") == 0)
        return std::min(requested, kStartupTraceHardMaxBytes);
    if (std::strcmp(name, "VJ_STARTUP_TRACE_MAX_EVENTS") == 0)
        return std::min(requested, kStartupTraceHardMaxEvents);
    return requested;
}

void initialize_limits(StartupTraceState* state) {
    if (!state) return;
    state->max_bytes = trace_limit("VJ_STARTUP_TRACE_MAX_BYTES", state->max_bytes);
    state->max_events = trace_limit("VJ_STARTUP_TRACE_MAX_EVENTS", state->max_events);
}

bool write_record(StartupTraceState* state, const char* record, std::size_t size) {
    if (!state || !state->output || !record || size == 0 || state->truncated) return false;
#ifndef _WIN32
    const int descriptor = fileno(state->output);
    const bool locked = descriptor >= 0 && flock(descriptor, LOCK_EX) == 0;
    struct stat file_status {};
    if (descriptor >= 0 && fstat(descriptor, &file_status) == 0) {
        // A process can load more than one runtime image. Each image has its
        // own StartupTraceState, so the in-memory byte counter is not a
        // process-wide budget. Re-anchor under the file lock before every
        // record, including owner FILE* writes.
        state->bytes_written = static_cast<std::uint64_t>(file_status.st_size);
    }
#endif
    const auto remaining = state->bytes_written >= state->max_bytes
        ? std::uint64_t{0} : state->max_bytes - state->bytes_written;
    if (state->events_written >= state->max_events ||
        size > remaining ||
        size > remaining - std::min(remaining, kStartupTraceTruncationReserveBytes)) {
        if (!state->truncation_recorded) {
            char marker[512];
            const int marker_size = std::snprintf(
                marker, sizeof(marker),
                "{\"schema\":\"vj.startup.v1\",\"phase\":\"trace.truncated\",\"duration_ms\":0,"
                "\"reason\":\"budget\",\"events_written\":%llu,\"bytes_written\":%llu,"
                "\"max_events\":%llu,\"max_bytes\":%llu,\"trace_pid\":%ld}\n",
                static_cast<unsigned long long>(state->events_written),
                static_cast<unsigned long long>(state->bytes_written),
                static_cast<unsigned long long>(state->max_events),
                static_cast<unsigned long long>(state->max_bytes),
                trace_process_id());
            if (marker_size > 0 && static_cast<std::size_t>(marker_size) <= state->max_bytes &&
                state->bytes_written <= state->max_bytes - static_cast<std::size_t>(marker_size)) {
                std::fwrite(marker, 1, static_cast<std::size_t>(marker_size), state->output);
                state->bytes_written += static_cast<std::size_t>(marker_size);
                state->events_written++;
                state->truncation_recorded = true;
            }
        }
        state->truncated = true;
#ifndef _WIN32
        if (locked) flock(descriptor, LOCK_UN);
#endif
        return false;
    }
    const std::size_t written = std::fwrite(record, 1, size, state->output);
    if (written != size) {
        state->truncated = true;
#ifndef _WIN32
        if (locked) flock(descriptor, LOCK_UN);
#endif
        return false;
    }
    state->bytes_written += written;
    state->events_written++;
    std::fflush(state->output);
#ifndef _WIN32
    if (locked) flock(descriptor, LOCK_UN);
#endif
    return true;
}

StartupTraceState::AggregatedPhase* baseline_invocation_bucket(
    StartupTraceState* state, const char* phase, bool& first);
StartupTraceState::AggregatedPhase* repeated_phase_bucket(
    StartupTraceState* state, const char* phase, bool& first);
void note_phase_overflow(StartupTraceState* state);

StartupTraceState::AggregatedDuration* duration_profile_bucket(
    StartupTraceState* state, const char* phase) {
    if (!state || !phase) return nullptr;
    constexpr char trace_compile_prefix[] = "cpp.component-trace.compile.f";
    const char* profile_phase = phase;
    if (std::strncmp(phase, trace_compile_prefix, sizeof(trace_compile_prefix) - 1) == 0 &&
        phase[sizeof(trace_compile_prefix) - 1] >= '0' &&
        phase[sizeof(trace_compile_prefix) - 1] <= '9') {
        // Keep function-attributed trace compiler timings in one fixed-size
        // profile bucket instead of consuming the dynamic phase table.
        profile_phase = "cpp.component-trace.compile-duration";
    }
    for (std::size_t index = 0; index < kStartupTraceDurationPhases.size(); ++index)
        if (std::strcmp(profile_phase, kStartupTraceDurationPhases[index]) == 0)
            return &state->duration_profiles[index];
    return nullptr;
}

void record_duration_profile(StartupTraceState::AggregatedDuration& bucket, double duration_ms) {
    if (bucket.samples == UINT64_MAX) return;
    if (bucket.samples == 0) {
        bucket.minimum_ms = duration_ms;
        bucket.maximum_ms = duration_ms;
    } else {
        bucket.minimum_ms = std::min(bucket.minimum_ms, duration_ms);
        bucket.maximum_ms = std::max(bucket.maximum_ms, duration_ms);
    }
    bucket.total_ms += duration_ms;
    ++bucket.samples;
}

bool is_jit_failure_function_phase(const char* phase) {
    constexpr char prefix[] =
        "cpp.component-tier.jit-failed.no-profitable-version.function.";
    return phase && std::strncmp(phase, prefix, sizeof(prefix) - 1) == 0 &&
           phase[sizeof(prefix) - 1] != '\0';
}

StartupTraceState::AggregatedJitFailureFunction* jit_failure_function_bucket(
    StartupTraceState* state, const char* phase, bool& first) {
    first = false;
    if (!state || !is_jit_failure_function_phase(phase)) return nullptr;
    const auto size = std::strlen(phase);
    if (size >= sizeof(state->jit_failure_function_phases[0].phase)) {
        if (state->jit_failure_function_overflow_events != UINT64_MAX)
            ++state->jit_failure_function_overflow_events;
        return nullptr;
    }
    for (auto& bucket : state->jit_failure_function_phases) {
        if (bucket.active && std::strcmp(bucket.phase, phase) == 0) return &bucket;
    }
    for (auto& bucket : state->jit_failure_function_phases) {
        if (bucket.active) continue;
        std::memcpy(bucket.phase, phase, size + 1);
        bucket.active = true;
        first = true;
        return &bucket;
    }
    if (state->jit_failure_function_overflow_events != UINT64_MAX)
        ++state->jit_failure_function_overflow_events;
    return nullptr;
}

bool is_trace_no_region_function_phase(const char* phase) {
    constexpr char prefix[] = "cpp.component-tier.trace-rejected.no-region.function.";
    return phase && std::strncmp(phase, prefix, sizeof(prefix) - 1) == 0 &&
           phase[sizeof(prefix) - 1] != '\0';
}

StartupTraceState::AggregatedTraceNoRegionFunction* trace_no_region_function_bucket(
    StartupTraceState* state, const char* phase, bool& first) {
    first = false;
    if (!state || !is_trace_no_region_function_phase(phase)) return nullptr;
    const auto size = std::strlen(phase);
    if (size >= sizeof(state->trace_no_region_function_phases[0].phase)) {
        if (state->trace_no_region_function_overflow_events != UINT64_MAX)
            ++state->trace_no_region_function_overflow_events;
        return nullptr;
    }
    for (auto& bucket : state->trace_no_region_function_phases) {
        if (bucket.active && std::strcmp(bucket.phase, phase) == 0) return &bucket;
    }
    for (auto& bucket : state->trace_no_region_function_phases) {
        if (bucket.active) continue;
        std::memcpy(bucket.phase, phase, size + 1);
        bucket.active = true;
        first = true;
        return &bucket;
    }
    if (state->trace_no_region_function_overflow_events != UINT64_MAX)
        ++state->trace_no_region_function_overflow_events;
    return nullptr;
}

bool is_priority_profile_phase(const char* phase) {
    if (!phase) return false;
    static constexpr const char* phases[] = {
        // Lifecycle ownership events must remain observable even when the
        // bounded repeated-phase table is saturated by package/semantic
        // identities. They are correctness evidence for GC/cleanup gates,
        // not high-cardinality workload diagnostics.
        "cpp.component-gc.collect.begin",
        "cpp.component-gc.collect.complete",
        // Promotion latency is a bounded, low-cardinality diagnostic. Keep
        // queue wait and compiler duration even when package identities fill
        // the ordinary repeated-phase table.
        "cpp.component-tier.jit-queue-delay",
        "cpp.component-tier.jit-compile-duration",
        "cpp.component-tier.jit-task-attempt",
        "cpp.component-tier.jit-ticketless-attempt",
        "cpp.component-tier.jit-ticketless-failed",
        "cpp.component-tier.jit-submit-failed",
        "cpp.component-tier.jit-ticketless-submit-failed",
        "cpp.component-tier.jit-task-retired",
        "cpp.component-tier.jit-ticketless-retired",
        "cpp.component-tier.jit-ticketless-published",
        // Retain the first optimized-code publication timestamp for
        // promotion latency even after dynamic phases saturate the table.
        "cpp.component-tier.jit-published",
        "cpp.component-tier.jit-feedback-threshold.function.total",
        "cpp.component-tier.optimized-feedback-threshold.function.total",
        "cpp.component-tier.trace-feedback-threshold.function.total",
        "cpp.component-tier.trace-backedge-threshold.function.total",
        "cpp.component-tier.trace-async-resume-threshold.function.total",
        "cpp.component-tier.jit-published.function.total",
        "cpp.component-tier.jit-failed.function.total",
        "cpp.component-tier.jit-failed.allocation.function.total",
        "cpp.component-tier.jit-failed.baseline-unavailable.function.total",
        "cpp.component-tier.jit-failed.no-profitable-version.function.total",
        "cpp.component-tier.jit-failed.encoder-rejected.function.total",
        "cpp.component-tier.jit-failed.identity-rejected.function.total",
        "cpp.component-tier.jit-failed.retired-owner.function.total",
        "cpp.component-tier.jit-failed.unknown.function.total",
        "cpp.component-tier.native-optimized-published.function.total",
        "cpp.component-tier.native-promotion.function.total",
        "cpp.component-tier.trace-published.function.total",
        "cpp.component-tier.trace-feedback-threshold.value.128",
        "cpp.component-tier.trace-backedge-threshold.value.64",
        "cpp.component-tier.trace-async-resume-threshold.value.32",
        "cpp.component-tier.trace-schedule-attempt",
        "cpp.component-tier.trace-schedule-existing",
        "cpp.component-tier.trace-schedule-rejected",
        "cpp.component-tier.trace-schedule-busy",
        "cpp.component-tier.trace-schedule-submitted",
        "cpp.component-tier.trace-compile-published",
        "cpp.component-tier.trace-compile-rejected",
        "cpp.component-tier.trace-compile-retryable",
        "cpp.component-tier.trace-compile-cancelled",
        "cpp.component-tier.trace-build-rejected.async-body",
        "cpp.component-tier.trace-build-rejected.no-blocks",
        "cpp.component-tier.trace-build-rejected.no-region",
        "cpp.component-tier.trace-build-rejected.unavailable",
        // Trace-plan construction is distinct from code publication. Retain
        // its bounded timing even when package/function phases saturate the
        // dynamic table so trace compilation cost can be measured directly.
        "cpp.component-trace.plan-built",
        "cpp.lowering.identities",
        "cpp.lowering.discovery-publication",
        "cpp.lowering.body-type-discovery",
        "cpp.lowering.type-capture",
        "cpp.lowering.host-type-binding",
        "cpp.lowering.aggregate-plan",
        "cpp.lowering.runtime-type-maps",
        "cpp.lowering.function-declarations",
        "cpp.lowering.lambda-bodies",
        "cpp.lowering.initializer-bodies",
        "cpp.lowering.program-publication",
        "cpp.admission.initial",
        "cpp.admission.optimized-recheck",
        // Keep the linked-artifact admission owner and its repeated CFG
        // validation costs visible under high-cardinality source traces.
        "cpp.admission.link-closure",
        "cpp.admission.linked-publication",
        "cpp.admission.functions",
        "cpp.admission.cfg-copy-validate",
        "cpp.admission.cfg-dominance-borrow",
        "cpp.lowering.instances.summary-scan-ms",
        "cpp.lowering.instances.call-fact-retention-ms",
        "cpp.lowering.instances.typed-body-materialization-ms",
        "cpp.lowering.instances.body-summary-seal-ms",
        "cpp.lowering.instances.seal-expression-order-ms",
        "cpp.lowering.instances.seal-structure-copy-ms",
        "cpp.checked-program-lowering.external-binding",
        "cpp.lowering.instances.seal-fact-index-ms",
        "cpp.lowering.instances.seal-topology-finalize-ms",
        "cpp.lowering.instances.seal-expression-structure-index-ms",
        "cpp.lowering.instances.seal-statement-structure-index-ms",
        "cpp.lowering.instances.seal-expression-topology-ms",
        "cpp.lowering.instances.seal-statement-topology-ms",
        "cpp.lowering.instances.seal-discovery-index-ms",
        "cpp.lowering.plan.instances",
        "cpp.lowering.plan.catalog",
        "cpp.lowering.plan.units",
        "cpp.checked-program-lowering.plan-admitted-graph",
        "cpp.checked-program-lowering.lower-construction-unit",
        "cpp.checked-program-lowering.bind-semantic-functions",
        "cpp.lowering.dependencies.discover-provider",
        "cpp.lowering.dependencies",
        "cpp.lowering.dependencies.producer-identity",
        "cpp.lowering.dependencies.read-artifact",
        "cpp.lowering.dependencies.compose-metadata",
        "cpp.lowering.dependencies.link-storage",
        "cpp.lowering.dependencies.freeze-component",
        // Artifact validation/decoding is a bounded startup cost. Preserve
        // these owner-level phases when dynamic package identities saturate
        // the ordinary phase table, so source-startup profiling can separate
        // file I/O, integrity validation, table decoding, and unit linking.
        "artifact.file-read",
        "artifact.file-read.io",
        "artifact.file-read.digest",
        "artifact.integrity",
        "artifact.transfer-decode",
        "artifact.layouts-decode",
        "artifact.execution-image-decode",
        "artifact.native-image-decode",
        "artifact.complete-unit-decode",
        "artifact.complete-unit.catalog-decode",
        "artifact.complete-unit.storage-link",
        "artifact.complete-unit.storage-link.owner-selection",
        "artifact.complete-unit.storage-link.metadata",
        "artifact.complete-unit.storage-link.initialization",
        "artifact.complete-unit.storage-link.relocations",
        "artifact.complete-unit.storage-link.publication",
        "artifact.complete-unit.optimized-publish",
        "artifact.optimized.baseline-republish.metadata-host",
        "artifact.optimized.baseline-republish.functions",
        "artifact.optimized.baseline-republish.functions-moved",
        "artifact.optimized.baseline-republish.functions-row-reuse",
        "artifact.optimized.baseline-republish.functions-rebuilt",
        "artifact.optimized.baseline-republish.capture-layout",
        "artifact.optimized.baseline-republish.bodies",
        "artifact.optimized.baseline-republish.anchors",
        "artifact.optimized.baseline-republish.aggregate-host",
        "artifact.optimized.baseline-republish.type-transfer",
        "artifact.linked-metadata-decode",
        "artifact.complete-unit.tables-reencode",
        "artifact.complete-unit.tables-encode",
        "artifact.complete-unit.tables-compare",
        "artifact.tables-decode",
    };
    for (const char* candidate : phases)
        if (std::strcmp(phase, candidate) == 0) return true;
    return false;
}

StartupTraceState::AggregatedPhase* priority_profile_bucket(
    StartupTraceState* state, const char* phase, bool& first) {
    first = false;
    if (!state || !phase || !is_priority_profile_phase(phase)) return nullptr;
    for (auto& bucket : state->priority_profile_phases) {
        if (bucket.active && std::strcmp(bucket.phase, phase) == 0) return &bucket;
    }
    for (auto& bucket : state->priority_profile_phases) {
        if (bucket.active) continue;
        const auto size = std::strlen(phase);
        if (size >= sizeof(bucket.phase)) return nullptr;
        std::memcpy(bucket.phase, phase, size + 1);
        bucket.active = true;
        first = true;
        return &bucket;
    }
    return nullptr;
}

bool is_reserved_admission_phase(const char* phase) {
    if (!phase) return false;
    if (std::strcmp(phase, "startup.begin") == 0 ||
        std::strcmp(phase, "vm.execute.begin") == 0 ||
        std::strcmp(phase, "vm.execute.end") == 0 ||
        std::strcmp(phase, "listener.ready") == 0 ||
        std::strcmp(phase, "startup.end") == 0)
        return true;
    if (std::strcmp(phase, "cpp.component-gc.collect.begin") == 0 ||
        std::strcmp(phase, "cpp.component-gc.collect.complete") == 0 ||
        std::strcmp(phase, "cpp.checked-program-lowering") == 0 ||
                     std::strcmp(phase, "cpp.checked-program-admission") == 0 ||
                     std::strcmp(phase, "cpp.initializers.complete") == 0 ||
                     std::strcmp(phase, "artifact.native-image-decode") == 0 ||
                     std::strcmp(phase, "cpp.component-runtime.aot") == 0 ||
                     std::strcmp(phase, "cpp.component-tier.native-optimized-published") == 0 ||
                     std::strcmp(phase, "cpp.component-tier.trace-published") == 0 ||
                     std::strcmp(phase, "cpp.component-tier.promotion-enabled") == 0 ||
                     std::strcmp(phase, "cpp.component-tier.trace-backedge-threshold") == 0 ||
                     std::strcmp(phase, "cpp.component-tier.jit-feedback-threshold") == 0 ||
                     std::strcmp(phase, "cpp.component-tier.trace-feedback-threshold") == 0 ||
                     std::strcmp(phase, "cpp.component-tier.trace-async-resume-threshold") == 0)
        return true;
    return false;
}

bool reserved_admission_phase_recorded(StartupTraceState* state, const char* phase) {
    if (!state || !phase) return true;
    if (std::strcmp(phase, "startup.begin") == 0) return state->startup_begin_recorded;
    if (std::strcmp(phase, "vm.execute.begin") == 0) return state->vm_execute_begin_recorded;
    if (std::strcmp(phase, "vm.execute.end") == 0) return state->vm_execute_end_recorded;
    if (std::strcmp(phase, "listener.ready") == 0) return state->listener_ready_recorded;
    if (std::strcmp(phase, "startup.end") == 0) return state->startup_end_recorded;
    if (std::strcmp(phase, "cpp.checked-program-lowering") == 0)
        return state->checked_program_lowering_recorded;
    if (std::strcmp(phase, "cpp.checked-program-admission") == 0)
        return state->checked_program_admission_recorded;
    if (std::strcmp(phase, "cpp.initializers.complete") == 0)
        return state->initializers_complete_recorded;
    if (std::strcmp(phase, "artifact.native-image-decode") == 0)
        return state->artifact_native_image_decode_recorded;
    if (std::strcmp(phase, "cpp.component-runtime.aot") == 0)
        return state->component_runtime_aot_recorded;
    if (std::strcmp(phase, "cpp.component-tier.native-optimized-published") == 0)
        return state->component_tier_native_optimized_recorded;
    if (std::strcmp(phase, "cpp.component-tier.trace-published") == 0)
        return state->component_tier_trace_published_recorded;
    if (std::strcmp(phase, "cpp.component-tier.promotion-enabled") == 0)
        return state->component_tier_promotion_enabled_recorded;
    if (std::strcmp(phase, "cpp.component-tier.trace-backedge-threshold") == 0)
        return state->component_tier_trace_backedge_threshold_recorded;
    if (std::strcmp(phase, "cpp.component-tier.jit-feedback-threshold") == 0)
        return state->component_tier_jit_feedback_threshold_recorded;
    if (std::strcmp(phase, "cpp.component-tier.trace-feedback-threshold") == 0)
        return state->component_tier_trace_feedback_threshold_recorded;
    if (std::strcmp(phase, "cpp.component-tier.trace-async-resume-threshold") == 0)
        return state->component_tier_trace_async_resume_threshold_recorded;
    if (std::strcmp(phase, "cpp.component-gc.collect.begin") == 0)
        return state->component_gc_collect_begin_recorded;
    if (std::strcmp(phase, "cpp.component-gc.collect.complete") == 0)
        return state->component_gc_collect_complete_recorded;
    return true;
}

void mark_reserved_admission_phase_recorded(StartupTraceState* state, const char* phase) {
    if (!state || !phase) return;
    if (std::strcmp(phase, "startup.begin") == 0)
        state->startup_begin_recorded = true;
    else if (std::strcmp(phase, "vm.execute.begin") == 0)
        state->vm_execute_begin_recorded = true;
    else if (std::strcmp(phase, "vm.execute.end") == 0)
        state->vm_execute_end_recorded = true;
    else if (std::strcmp(phase, "listener.ready") == 0)
        state->listener_ready_recorded = true;
    else if (std::strcmp(phase, "startup.end") == 0)
        state->startup_end_recorded = true;
    else if (std::strcmp(phase, "cpp.checked-program-lowering") == 0)
        state->checked_program_lowering_recorded = true;
    else if (std::strcmp(phase, "cpp.checked-program-admission") == 0)
        state->checked_program_admission_recorded = true;
    else if (std::strcmp(phase, "cpp.initializers.complete") == 0)
        state->initializers_complete_recorded = true;
    else if (std::strcmp(phase, "artifact.native-image-decode") == 0)
        state->artifact_native_image_decode_recorded = true;
    else if (std::strcmp(phase, "cpp.component-runtime.aot") == 0)
        state->component_runtime_aot_recorded = true;
    else if (std::strcmp(phase, "cpp.component-tier.native-optimized-published") == 0)
        state->component_tier_native_optimized_recorded = true;
    else if (std::strcmp(phase, "cpp.component-tier.trace-published") == 0)
        state->component_tier_trace_published_recorded = true;
    else if (std::strcmp(phase, "cpp.component-tier.promotion-enabled") == 0)
        state->component_tier_promotion_enabled_recorded = true;
    else if (std::strcmp(phase, "cpp.component-tier.trace-backedge-threshold") == 0)
        state->component_tier_trace_backedge_threshold_recorded = true;
    else if (std::strcmp(phase, "cpp.component-tier.jit-feedback-threshold") == 0)
        state->component_tier_jit_feedback_threshold_recorded = true;
    else if (std::strcmp(phase, "cpp.component-tier.trace-feedback-threshold") == 0)
        state->component_tier_trace_feedback_threshold_recorded = true;
    else if (std::strcmp(phase, "cpp.component-tier.trace-async-resume-threshold") == 0)
        state->component_tier_trace_async_resume_threshold_recorded = true;
    else if (std::strcmp(phase, "cpp.component-gc.collect.begin") == 0)
        state->component_gc_collect_begin_recorded = true;
    else if (std::strcmp(phase, "cpp.component-gc.collect.complete") == 0)
        state->component_gc_collect_complete_recorded = true;
}

void write_phase_record(StartupTraceState* state, const char* phase, double duration_ms) {
    if (!state || !phase) return;
    const auto observed = std::chrono::steady_clock::now();
    const double elapsed_ms = std::chrono::duration<double, std::milli>(
        observed - state->started).count();
    char record[2048];
    const int size = std::snprintf(record, sizeof(record),
        "{\"schema\":\"vj.startup.v1\",\"phase\":\"%s\","
        "\"elapsed_ms\":%.3f,\"duration_ms\":%.3f,\"trace_pid\":%ld,"
        "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld,"
        "\"steady_us\":%lld,\"thread_key\":%llu}\n",
        phase, elapsed_ms, duration_ms, trace_process_id(),
        static_cast<long long>(wall_unix_microseconds()),
        static_cast<long long>(process_entry_unix_microseconds()),
        static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(
            observed.time_since_epoch()).count()),
        static_cast<unsigned long long>(std::hash<std::thread::id>{}(std::this_thread::get_id())));
    if (size > 0 && static_cast<std::size_t>(size) < sizeof(record))
        write_record(state, record, static_cast<std::size_t>(size));
}

constexpr std::array tier_publication_phases{
    "cpp.component-tier.native-baseline-published",
    "cpp.component-tier.jit-published",
    "cpp.component-tier.native-optimized-published",
    "cpp.component-tier.trace-published",
};

void flush_tier_publication_boundaries(StartupTraceState* state) {
    for (std::size_t index = 0; index < tier_publication_phases.size(); ++index) {
        const auto& publication = state->tier_publications[index];
        if (publication.count == 0) continue;
        char record[512];
        const int size = std::snprintf(record, sizeof(record),
            "{\"schema\":\"vj.startup.v1\",\"kind\":\"tier-publication-boundary\","
            "\"publication_phase\":\"%s\",\"count\":%llu,\"last_observed_unix_us\":%lld,"
            "\"trace_pid\":%ld,\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
            tier_publication_phases[index], static_cast<unsigned long long>(publication.count),
            static_cast<long long>(publication.last_unix_us), trace_process_id(),
            static_cast<long long>(wall_unix_microseconds()),
            static_cast<long long>(process_entry_unix_microseconds()));
        if (size > 0 && static_cast<std::size_t>(size) < sizeof(record))
            write_record(state, record, static_cast<std::size_t>(size));
    }
}

void write_event(StartupTraceState* state, const char* phase, double duration_ms) {
    if (!state || !state->output || !phase) {
        return;
    }
    if (runtime_diagnostic_config().http_profile_set &&
        (std::strcmp(phase, "cpp.component-gc.collect.begin") == 0 ||
         std::strcmp(phase, "cpp.component-gc.collect.complete") == 0)) {
        write_phase_record(state, phase, duration_ms);
        return;
    }
    for (std::size_t index = 0; index < tier_publication_phases.size(); ++index) {
        if (std::strcmp(phase, tier_publication_phases[index]) == 0) {
            auto* owner = state;
            while (owner->parent && owner->parent->output == state->output)
                owner = owner->parent;
            auto& publication = owner->tier_publications[index];
            if (publication.count != UINT64_MAX) ++publication.count;
            publication.last_unix_us = wall_unix_microseconds();
            break;
        }
    }
    // Collection pauses need individual timestamps for request correlation.
    if (std::strcmp(phase, "cpp.component-gc.collect.complete") == 0) {
        write_phase_record(state, phase, duration_ms);
        return;
    }
    // Semantic provenance records carry identities and encoded paths that
    // cannot fit in the fixed repeated-phase table. Preserve each record
    // under the trace's existing byte and event limits.
    constexpr const char* provenance_prefixes[] = {
        "cpp.component-gc.interval.",
        "cpp.component-tier.trace-longest-safe-run.value.",
        "cpp.component-tier.trace-longest-resume-run.value.",
        "cpp.package.checked-provider.admitted.",
        "cpp.semantic-function.owner.",
        "cpp.semantic-function.declaration.",
        "cpp.semantic-package.location.",
        "cpp.semantic-package.member.",
        "cpp.semantic-package.identity.",
        "cpp.semantic-declaration.owner.",
        "cpp.semantic-declaration.source.",
        "cpp.runtime-function.count.",
        "cpp.runtime-function.owner.",
    };
    for (const char* prefix : provenance_prefixes) {
        if (std::strncmp(phase, prefix, std::strlen(prefix)) == 0) {
            write_phase_record(state, phase, duration_ms);
            return;
        }
    }
    if (auto* bucket = duration_profile_bucket(state, phase)) {
        record_duration_profile(*bucket, duration_ms);
        // Separate timeline observations from the duration accounting phases.
        if (std::strcmp(phase, "cpp.component-tier.jit-compile-duration") == 0) {
            write_phase_record(state, "cpp.component-tier.jit-compile-interval", duration_ms);
        } else if (std::strcmp(phase, "cpp.component-tier.jit-compile-failed-duration") == 0) {
            write_phase_record(state, "cpp.component-tier.jit-compile-failed-interval", duration_ms);
        }
        return;
    }
    bool first_jit_failure_function = false;
    if (is_jit_failure_function_phase(phase)) {
        if (auto* bucket = jit_failure_function_bucket(state, phase, first_jit_failure_function)) {
            if (first_jit_failure_function) {
                write_phase_record(state, phase, duration_ms);
            } else if (bucket->repeats != UINT64_MAX) {
                ++bucket->repeats;
            }
        }
        return;
    }
    bool first_trace_no_region_function = false;
    if (is_trace_no_region_function_phase(phase)) {
        if (auto* bucket = trace_no_region_function_bucket(
                state, phase, first_trace_no_region_function)) {
            if (first_trace_no_region_function) {
                write_phase_record(state, phase, duration_ms);
            } else if (bucket->repeats != UINT64_MAX) {
                ++bucket->repeats;
            }
        }
        return;
    }
    // Preserve the bounded, low-cardinality compiler profile even after
    // dynamic semantic/package identities exhaust the ordinary table. This
    // is an observability priority only; it does not alter admission or
    // execution and still goes through the same hard byte/event budget.
    bool first_priority_profile = false;
    if (priority_profile_bucket(state, phase, first_priority_profile)) {
        if (first_priority_profile) {
            write_phase_record(state, phase, duration_ms);
        } else {
            auto* bucket = priority_profile_bucket(state, phase, first_priority_profile);
            if (bucket && bucket->repeats != UINT64_MAX) ++bucket->repeats;
        }
        return;
    }
    constexpr char trace_publication_owner[] = "cpp.component-tier.trace-published.function.";
    if (std::strncmp(phase, trace_publication_owner, sizeof(trace_publication_owner) - 1) == 0 &&
        std::strcmp(phase + sizeof(trace_publication_owner) - 1, "total") != 0) {
        // A checked function publishes once per generation. Retain its
        // identity under the trace-wide limits even after dynamic phases fill.
        write_phase_record(state, phase, duration_ms);
        return;
    }
    bool first_baseline_invocation = false;
    if (baseline_invocation_bucket(state, phase, first_baseline_invocation) &&
        !first_baseline_invocation) {
        return;
    }
    // Audit-critical lifecycle boundaries must not depend on capacity in the
    // dynamic repeated-phase table. Record their first occurrence directly,
    // then use the dedicated state bit to suppress repeats.
    if (is_reserved_admission_phase(phase) &&
        !reserved_admission_phase_recorded(state, phase)) {
        write_phase_record(state, phase, duration_ms);
        mark_reserved_admission_phase_recorded(state, phase);
        return;
    }
    bool first_repeated_phase = false;
    if (auto* bucket = repeated_phase_bucket(state, phase, first_repeated_phase)) {
        if (!first_repeated_phase) {
            if (bucket->repeats != UINT64_MAX) ++bucket->repeats;
            return;
        }
    } else {
        note_phase_overflow(state);
        return;
    }
    // Do not turn a long-lived service into an unbounded JSONL producer. A
    // repeated phase carries no new startup information; retain its count and
    // flush one authenticated summary when the phase changes or the owner
    // closes. This keeps the existing byte/event budget as a hard upper bound.
    const std::size_t phase_size = std::strlen(phase);
    if (phase_size < sizeof(state->last_phase) &&
        std::strcmp(state->last_phase, phase) == 0) {
        if (state->repeated_phase_count != UINT64_MAX)
            ++state->repeated_phase_count;
        return;
    }
    if (state->repeated_phase_count != 0) {
        char summary[1024];
        const int summary_size = std::snprintf(
            summary, sizeof(summary),
            "{\"schema\":\"vj.startup.v1\",\"kind\":\"repeat\",\"duration_ms\":0,"
            "\"phase\":\"%s\",\"count\":%llu,\"trace_pid\":%ld,"
            "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
            state->last_phase,
            static_cast<unsigned long long>(state->repeated_phase_count),
            trace_process_id(), static_cast<long long>(wall_unix_microseconds()),
            static_cast<long long>(process_entry_unix_microseconds()));
        if (summary_size > 0 && static_cast<std::size_t>(summary_size) < sizeof(summary))
            write_record(state, summary, static_cast<std::size_t>(summary_size));
        state->repeated_phase_count = 0;
    }
    if (phase_size < sizeof(state->last_phase)) {
        std::memcpy(state->last_phase, phase, phase_size + 1);
    } else {
        state->last_phase[0] = '\0';
    }
    write_phase_record(state, phase, duration_ms);
}

void flush_repeated_phase(StartupTraceState* state) {
    if (!state || state->repeated_phase_count == 0 || state->last_phase[0] == '\0') return;
    char summary[1024];
    const int summary_size = std::snprintf(
        summary, sizeof(summary),
        "{\"schema\":\"vj.startup.v1\",\"kind\":\"repeat\",\"duration_ms\":0,"
        "\"phase\":\"%s\",\"count\":%llu,\"trace_pid\":%ld}\n",
        state->last_phase,
        static_cast<unsigned long long>(state->repeated_phase_count),
        trace_process_id());
    if (summary_size > 0 && static_cast<std::size_t>(summary_size) < sizeof(summary))
        write_record(state, summary, static_cast<std::size_t>(summary_size));
    state->repeated_phase_count = 0;
}

StartupTraceState::AggregatedPhase* baseline_invocation_bucket(
    StartupTraceState* state, const char* phase, bool& first) {
    first = false;
    if (!state || !phase) return nullptr;
    constexpr char prefix[] = "cpp.component-baseline.invoke.";
    constexpr std::size_t prefix_size = sizeof(prefix) - 1;
    if (std::strncmp(phase, prefix, prefix_size) != 0) return nullptr;
    const char* kind = phase + prefix_size;
    const char* suffix = std::strstr(kind, ".f");
    if (!suffix || suffix == kind) return nullptr;
    const std::size_t kind_size = static_cast<std::size_t>(suffix - kind);
    if (kind_size >= sizeof(state->baseline_invocation_phases[0].phase)) return nullptr;
    for (auto& bucket : state->baseline_invocation_phases) {
        if (bucket.active && std::strncmp(bucket.phase, kind, kind_size) == 0 &&
            bucket.phase[kind_size] == '\0') {
            if (bucket.repeats != UINT64_MAX) ++bucket.repeats;
            return &bucket;
        }
    }
    for (auto& bucket : state->baseline_invocation_phases) {
        if (!bucket.active) {
            std::memcpy(bucket.phase, kind, kind_size);
            bucket.phase[kind_size] = '\0';
            bucket.repeats = 0;
            bucket.active = true;
            first = true;
            return &bucket;
        }
    }
    return nullptr;
}

void flush_baseline_invocation_buckets(StartupTraceState* state) {
    if (!state) return;
    for (auto& bucket : state->baseline_invocation_phases) {
        if (!bucket.active || bucket.repeats == 0) continue;
        char summary[512];
        const int size = std::snprintf(
            summary, sizeof(summary),
            "{\"schema\":\"vj.startup.v1\",\"kind\":\"repeat\",\"duration_ms\":0,"
            "\"phase\":\"cpp.component-baseline.invoke.%s\",\"count\":%llu,"
            "\"trace_pid\":%ld,\"observed_unix_us\":%lld,"
            "\"process_entry_unix_us\":%lld}\n", bucket.phase,
            static_cast<unsigned long long>(bucket.repeats), trace_process_id(),
            static_cast<long long>(wall_unix_microseconds()),
            static_cast<long long>(process_entry_unix_microseconds()));
        if (size > 0 && static_cast<std::size_t>(size) < sizeof(summary))
            write_record(state, summary, static_cast<std::size_t>(size));
        bucket.repeats = 0;
    }
}

StartupTraceState::AggregatedPhase* repeated_phase_bucket(
    StartupTraceState* state, const char* phase, bool& first) {
    first = false;
    if (!state || !phase) return nullptr;
    const std::size_t size = std::strlen(phase);
    if (size == 0 || size >= sizeof(state->repeated_phases[0].phase)) return nullptr;
    for (auto& bucket : state->repeated_phases) {
        if (bucket.active && std::strcmp(bucket.phase, phase) == 0) return &bucket;
    }
    for (auto& bucket : state->repeated_phases) {
        if (!bucket.active) {
            std::memcpy(bucket.phase, phase, size + 1);
            bucket.active = true;
            first = true;
            return &bucket;
        }
    }
    return nullptr;
}

void note_phase_overflow(StartupTraceState* state) {
    if (!state) return;
    if (state->phase_overflow_events != UINT64_MAX) ++state->phase_overflow_events;
}

void flush_phase_overflow(StartupTraceState* state) {
    if (!state || state->phase_overflow_events == 0 || state->phase_overflow_recorded)
        return;
    char summary[512];
    const int size = std::snprintf(
        summary, sizeof(summary),
        "{\"schema\":\"vj.startup.v1\",\"kind\":\"phase-overflow\",\"duration_ms\":0,"
        "\"count\":%llu,\"trace_pid\":%ld,\"observed_unix_us\":%lld,"
        "\"process_entry_unix_us\":%lld}\n",
        static_cast<unsigned long long>(state->phase_overflow_events), trace_process_id(),
        static_cast<long long>(wall_unix_microseconds()),
        static_cast<long long>(process_entry_unix_microseconds()));
    if (size > 0 && static_cast<std::size_t>(size) < sizeof(summary) &&
        write_record(state, summary, static_cast<std::size_t>(size)))
        state->phase_overflow_recorded = true;
}

void flush_repeated_phase_buckets(StartupTraceState* state) {
    if (!state) return;
    for (auto& bucket : state->repeated_phases) {
        if (!bucket.active || bucket.repeats == 0) continue;
        char summary[768];
        const int size = std::snprintf(
            summary, sizeof(summary),
            "{\"schema\":\"vj.startup.v1\",\"kind\":\"repeat\",\"duration_ms\":0,"
            "\"phase\":\"%s\",\"count\":%llu,\"trace_pid\":%ld,"
            "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
            bucket.phase, static_cast<unsigned long long>(bucket.repeats),
            trace_process_id(), static_cast<long long>(wall_unix_microseconds()),
            static_cast<long long>(process_entry_unix_microseconds()));
        if (size > 0 && static_cast<std::size_t>(size) < sizeof(summary))
            write_record(state, summary, static_cast<std::size_t>(size));
        bucket.repeats = 0;
    }
}

void flush_priority_profile_repeats(StartupTraceState* state) {
    if (!state) return;
    for (auto& bucket : state->priority_profile_phases) {
        if (!bucket.active || bucket.repeats == 0) continue;
        char summary[768];
        const int size = std::snprintf(
            summary, sizeof(summary),
            "{\"schema\":\"vj.startup.v1\",\"kind\":\"repeat\",\"duration_ms\":0,"
            "\"phase\":\"%s\",\"count\":%llu,\"trace_pid\":%ld,"
            "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
            bucket.phase, static_cast<unsigned long long>(bucket.repeats),
            trace_process_id(), static_cast<long long>(wall_unix_microseconds()),
            static_cast<long long>(process_entry_unix_microseconds()));
        if (size > 0 && static_cast<std::size_t>(size) < sizeof(summary))
            write_record(state, summary, static_cast<std::size_t>(size));
        bucket.repeats = 0;
    }
}

void flush_duration_profiles(StartupTraceState* state) {
    if (!state) return;
    for (std::size_t index = 0; index < kStartupTraceDurationPhases.size(); ++index) {
        const auto& bucket = state->duration_profiles[index];
        if (bucket.samples == 0) continue;
        char summary[768];
        const int size = std::snprintf(
            summary, sizeof(summary),
            "{\"schema\":\"vj.startup.v1\",\"kind\":\"duration-summary\","
            "\"phase\":\"%s\",\"duration_ms\":%.6f,\"duration_sum_ms\":%.6f,"
            "\"duration_min_ms\":%.6f,\"duration_max_ms\":%.6f,\"sample_count\":%llu,"
            "\"trace_pid\":%ld,\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
            kStartupTraceDurationPhases[index], bucket.total_ms, bucket.total_ms,
            bucket.minimum_ms, bucket.maximum_ms,
            static_cast<unsigned long long>(bucket.samples), trace_process_id(),
            static_cast<long long>(wall_unix_microseconds()),
            static_cast<long long>(process_entry_unix_microseconds()));
        if (size > 0 && static_cast<std::size_t>(size) < sizeof(summary))
            write_record(state, summary, static_cast<std::size_t>(size));
    }
}

void flush_jit_failure_function_phases(StartupTraceState* state) {
    if (!state) return;
    for (auto& bucket : state->jit_failure_function_phases) {
        if (!bucket.active || bucket.repeats == 0) continue;
        char summary[768];
        const int size = std::snprintf(
            summary, sizeof(summary),
            "{\"schema\":\"vj.startup.v1\",\"kind\":\"repeat\",\"duration_ms\":0,"
            "\"phase\":\"%s\",\"count\":%llu,\"trace_pid\":%ld,"
            "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
            bucket.phase, static_cast<unsigned long long>(bucket.repeats),
            trace_process_id(), static_cast<long long>(wall_unix_microseconds()),
            static_cast<long long>(process_entry_unix_microseconds()));
        if (size > 0 && static_cast<std::size_t>(size) < sizeof(summary))
            write_record(state, summary, static_cast<std::size_t>(size));
        bucket.repeats = 0;
    }
    if (state->jit_failure_function_overflow_events == 0) return;
    char summary[512];
    const int size = std::snprintf(
        summary, sizeof(summary),
        "{\"schema\":\"vj.startup.v1\",\"kind\":\"overflow\",\"duration_ms\":0,"
        "\"phase\":\"cpp.component-tier.jit-failed.no-profitable-version.function\","
        "\"count\":%llu,\"trace_pid\":%ld,\"observed_unix_us\":%lld,"
        "\"process_entry_unix_us\":%lld}\n",
        static_cast<unsigned long long>(state->jit_failure_function_overflow_events),
        trace_process_id(), static_cast<long long>(wall_unix_microseconds()),
        static_cast<long long>(process_entry_unix_microseconds()));
    if (size > 0 && static_cast<std::size_t>(size) < sizeof(summary))
        write_record(state, summary, static_cast<std::size_t>(size));
    state->jit_failure_function_overflow_events = 0;
}

void flush_trace_no_region_function_phases(StartupTraceState* state) {
    if (!state) return;
    for (auto& bucket : state->trace_no_region_function_phases) {
        if (!bucket.active || bucket.repeats == 0) continue;
        char summary[768];
        const int size = std::snprintf(
            summary, sizeof(summary),
            "{\"schema\":\"vj.startup.v1\",\"kind\":\"repeat\",\"duration_ms\":0,"
            "\"phase\":\"%s\",\"count\":%llu,\"trace_pid\":%ld,"
            "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
            bucket.phase, static_cast<unsigned long long>(bucket.repeats),
            trace_process_id(), static_cast<long long>(wall_unix_microseconds()),
            static_cast<long long>(process_entry_unix_microseconds()));
        if (size > 0 && static_cast<std::size_t>(size) < sizeof(summary))
            write_record(state, summary, static_cast<std::size_t>(size));
        bucket.repeats = 0;
    }
    if (state->trace_no_region_function_overflow_events == 0) return;
    char summary[512];
    const int size = std::snprintf(
        summary, sizeof(summary),
        "{\"schema\":\"vj.startup.v1\",\"kind\":\"overflow\",\"duration_ms\":0,"
        "\"phase\":\"cpp.component-tier.trace-rejected.no-region.function\","
        "\"count\":%llu,\"trace_pid\":%ld,\"observed_unix_us\":%lld,"
        "\"process_entry_unix_us\":%lld}\n",
        static_cast<unsigned long long>(state->trace_no_region_function_overflow_events),
        trace_process_id(), static_cast<long long>(wall_unix_microseconds()),
        static_cast<long long>(process_entry_unix_microseconds()));
    if (size > 0 && static_cast<std::size_t>(size) < sizeof(summary))
        write_record(state, summary, static_cast<std::size_t>(size));
    state->trace_no_region_function_overflow_events = 0;
}

StartupTraceState::AggregatedMetric* metric_bucket(
    StartupTraceState* state, const char* metric, bool& first) {
    first = false;
    if (!state || !metric) return nullptr;
    const std::size_t size = std::strlen(metric);
    if (size == 0 || size >= sizeof(state->repeated_metrics[0].metric)) return nullptr;
    for (auto& bucket : state->repeated_metrics) {
        if (bucket.active && std::strcmp(bucket.metric, metric) == 0) return &bucket;
    }
    for (auto& bucket : state->repeated_metrics) {
        if (!bucket.active) {
            std::memcpy(bucket.metric, metric, size + 1);
            bucket.active = true;
            first = true;
            return &bucket;
        }
    }
    return nullptr;
}

void flush_metric_buckets(StartupTraceState* state) {
    if (!state) return;
    for (auto& bucket : state->repeated_metrics) {
        if (!bucket.active || bucket.repeats == 0) continue;
        char summary[768];
        const int size = std::snprintf(
            summary, sizeof(summary),
            "{\"schema\":\"vj.startup.v1\",\"kind\":\"metric-repeat\",\"duration_ms\":0,"
            "\"metric\":\"%s\",\"count\":%llu,\"last_value\":%llu,"
            "\"trace_pid\":%ld,\"observed_unix_us\":%lld,"
            "\"process_entry_unix_us\":%lld}\n", bucket.metric,
            static_cast<unsigned long long>(bucket.repeats), bucket.last_value,
            trace_process_id(), static_cast<long long>(wall_unix_microseconds()),
            static_cast<long long>(process_entry_unix_microseconds()));
        if (size > 0 && static_cast<std::size_t>(size) < sizeof(summary))
            write_record(state, summary, static_cast<std::size_t>(size));
        bucket.repeats = 0;
    }
}

bool refresh_fallback_budget(StartupTraceState* state, FILE* output) {
    if (!state || !output || state->truncated) return false;
    if (std::fseek(output, 0, SEEK_END) != 0) {
        state->truncated = true;
        return false;
    }
    const long offset = std::ftell(output);
    if (offset < 0) {
        state->truncated = true;
        return false;
    }
    // Fallback writers live in separate runtime images, so their counters
    // are not shared. Re-anchor the budget to the actual append file before
    // every record; this makes the cap process-wide even when several images
    // emit diagnostics concurrently.
    state->bytes_written = static_cast<std::uint64_t>(offset);
    if (state->bytes_written >= state->max_bytes) {
        state->truncated = true;
        return false;
    }
    return true;
}

void write_metric(StartupTraceState* state, const char* metric, unsigned long long value) {
    if (!state || !state->output || !metric) return;
    const bool coalescible_metric = std::strncmp(metric, "cpp.component-gc.", 17) == 0;
    if (coalescible_metric) {
        bool first_metric = false;
        if (auto* bucket = metric_bucket(state, metric, first_metric)) {
            if (!first_metric) {
                if (bucket->repeats != UINT64_MAX) ++bucket->repeats;
                bucket->last_value = value;
                return;
            }
        }
    }
    const double elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - state->started).count();
    char record[2048];
    const int size = std::snprintf(record, sizeof(record),
                 "{\"schema\":\"vj.startup.v1\",\"kind\":\"metric\",\"metric\":\"%s\","
                 "\"elapsed_ms\":%.3f,\"value\":%llu,\"trace_pid\":%ld,"
                 "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
                 metric, elapsed_ms, value, trace_process_id(),
                 static_cast<long long>(wall_unix_microseconds()),
                 static_cast<long long>(process_entry_unix_microseconds()));
    if (size > 0 && static_cast<std::size_t>(size) < sizeof(record))
        write_record(state, record, static_cast<std::size_t>(size));
}

void write_phase(StartupTraceState* state, const char* phase,
                 double cumulative_duration_ms, double exclusive_duration_ms,
                 const char* category) {
    if (!state || !state->output || !phase) return;
    bool first_repeated_phase = false;
    if (auto* bucket = repeated_phase_bucket(state, phase, first_repeated_phase)) {
        if (!first_repeated_phase) {
            if (bucket->repeats != UINT64_MAX) ++bucket->repeats;
            return;
        }
    } else {
        note_phase_overflow(state);
        return;
    }
    const double elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - state->started).count();
    char record[3072];
    const int size = std::snprintf(record, sizeof(record),
                 "{\"schema\":\"vj.startup.v1\",\"phase\":\"%s\","
                 "\"elapsed_ms\":%.3f,\"duration_ms\":%.3f,"
                 "\"cumulative_duration_ms\":%.3f,\"exclusive_duration_ms\":%.3f,"
                 "\"category\":\"%s\",\"trace_pid\":%ld,"
                 "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
                 phase, elapsed_ms, cumulative_duration_ms,
                 cumulative_duration_ms, exclusive_duration_ms,
                 category ? category : "", trace_process_id(),
                 static_cast<long long>(wall_unix_microseconds()),
                 static_cast<long long>(process_entry_unix_microseconds()));
    if (size > 0 && static_cast<std::size_t>(size) < sizeof(record))
        write_record(state, record, static_cast<std::size_t>(size));
}

StartupTraceState& process_fallback_state() {
    static StartupTraceState state;
    static bool initialized = false;
    if (!initialized) {
        initialize_limits(&state);
        initialized = true;
    }
    return state;
}

void write_fallback_event(const char* path, const char* phase, double duration_ms) {
    if (!path || !path[0] || !phase) return;
    StartupTraceState& state = process_fallback_state();
    if (state.truncated) return;
    FILE* output = std::fopen(path, "a");
    if (!output) return;
    state.output = output;
    if (refresh_fallback_budget(&state, output)) {
        write_event(&state, phase, duration_ms);
        // Fallback writers have no owner close hook. Publish the bounded
        // overflow witness while the append handle is open so a short-lived
        // runtime image cannot retain the only audit record in memory.
        flush_phase_overflow(&state);
    }
    std::fclose(output);
    state.output = nullptr;
}

} // namespace

void startup_trace_mark_process_entry() {
    const char* path = std::getenv("VJ_STARTUP_TRACE_FILE");
    if (!path || path[0] == '\0') return;
    const auto observed = wall_unix_microseconds();
    std::lock_guard<std::mutex> lock(startup_trace_mutex());
    if (process_entry_unix_microseconds() == 0)
        process_entry_unix_microseconds() = observed;
}

void startup_trace_init(StartupTraceState* state) {
    if (!state) {
        return;
    }
    startup_trace_claim_process_owner();
    state->started = std::chrono::steady_clock::now();
    initialize_limits(state);
    const char* path = std::getenv("VJ_STARTUP_TRACE_FILE");
    std::lock_guard<std::mutex> lock(startup_trace_mutex());
    StartupTraceState* const parent = active_startup_trace();
    state->parent = parent;
    if (parent && parent->output) {
        // A selector trace can remain alive while the selected execution
        // trace is created. Reuse the single process stream instead of
        // opening the same path a second time with an independent FILE
        // offset. This mirrors V8's single owner publication boundary.
        state->output = parent->output;
        state->started = parent->started;
        state->owns_output = false;
    } else if (path && path[0] != '\0') {
        // A launcher may have recorded authenticated artifact-admission phases
        // before exec. Preserve those only when explicitly requested; normal
        // trace sessions still start with a clean file.
        const char* const preserve = std::getenv("VJ_STARTUP_TRACE_PRESERVE");
        const bool preserve_existing = preserve && preserve[0] != '\0' &&
            std::strcmp(preserve, "0") != 0;
        if (!preserve_existing) {
            FILE* const truncate_output = std::fopen(path, "w");
            if (truncate_output) {
                std::fclose(truncate_output);
            }
        }
        state->output = std::fopen(path, "a");
        state->owns_output = state->output != nullptr;
        if (state->output) {
            set_vm_startup_trace_owner(true);
        }
    }
    active_startup_trace() = state;
    if (state->owns_output) {
        write_event(state, "startup.begin", 0.0);
    }
}

void startup_trace_event(StartupTraceState* state, const char* phase, double duration_ms) {
    std::lock_guard<std::mutex> lock(startup_trace_mutex());
    write_event(state, phase, duration_ms);
}

void startup_trace_metric(StartupTraceState* state, const char* metric, unsigned long long value) {
    std::lock_guard<std::mutex> lock(startup_trace_mutex());
    write_metric(state, metric, value);
}

void startup_trace_runtime_event(const char* phase, double duration_ms) {
    std::lock_guard<std::mutex> lock(startup_trace_mutex());
    write_event(active_startup_trace(), phase, duration_ms);
}

bool startup_trace_process_enabled() noexcept {
    return !runtime_diagnostic_config().startup_trace_file.empty() ||
        active_phase_hook() != nullptr;
}

void startup_trace_process_event(const char* phase, double duration_ms) {
    if (!phase) return;
    const std::string& configured_path = runtime_diagnostic_config().startup_trace_file;
    const char* const path = configured_path.empty() ? nullptr : configured_path.c_str();
    StartupTracePhaseHook hook = nullptr;
    void* hook_opaque = nullptr;
    {
        std::lock_guard<std::mutex> lock(startup_trace_mutex());
        // Process-event producers may cross runtime-image and short-lived
        // owner boundaries. Keep their repetition ledger in the persistent
        // fallback state before dispatching to the current owner.
        const bool coalescible_process_phase =
            std::strcmp(phase, "cpp.plan.entry-gate") == 0 ||
            std::strcmp(phase, "cpp.function-plan.materialize") == 0;
        if (coalescible_process_phase) {
            StartupTraceState& process_aggregate = process_fallback_state();
            bool first_process_phase = false;
            if (auto* bucket = repeated_phase_bucket(&process_aggregate, phase, first_process_phase)) {
                if (!first_process_phase) {
                    if (bucket->repeats != UINT64_MAX) ++bucket->repeats;
                    return;
                }
            }
        }
        // The VM owns the process trace stream while an application is
        // executing. Writing through the same FILE keeps records ordered and
        // prevents an append-only side stream from racing the owner's file
        // offset. This is the runtime equivalent of V8's single isolate
        // snapshot/publication owner.
        StartupTraceState* const owner = active_startup_trace();
        if (owner && owner->output) {
            write_event(owner, phase, duration_ms);
        } else if (path && path[0] != '\0') {
            write_fallback_event(path, phase, duration_ms);
        }
        hook = active_phase_hook();
        hook_opaque = active_phase_hook_opaque();
    }
    if (hook) {
        hook(phase, hook_opaque);
    }
}

void startup_trace_process_metric(const char* metric, unsigned long long value) {
    if (!metric) return;
    const std::string& configured_path = runtime_diagnostic_config().startup_trace_file;
    const char* const path = configured_path.empty() ? nullptr : configured_path.c_str();
    std::lock_guard<std::mutex> lock(startup_trace_mutex());
    StartupTraceState* const owner = active_startup_trace();
    if (owner && owner->output) {
        write_metric(owner, metric, value);
    } else if (path && path[0] != '\0') {
        StartupTraceState& state = process_fallback_state();
        if (state.truncated) return;
        state.output = std::fopen(path, "a");
        if (state.output && refresh_fallback_budget(&state, state.output)) {
            write_metric(&state, metric, value);
        }
        if (state.output) std::fclose(state.output);
        state.output = nullptr;
    }
}

void startup_trace_process_phase(const char* phase,
                                 double cumulative_duration_ms,
                                 double exclusive_duration_ms,
                                 const char* category) {
    if (!phase) return;
    const char* const path = std::getenv("VJ_STARTUP_TRACE_FILE");
    std::lock_guard<std::mutex> lock(startup_trace_mutex());
    // Process-phase producers may create and close short-lived owner states
    // during artifact deserialization. Keep the repetition ledger in the
    // process fallback state so those state transitions cannot reset the
    // coalescing budget and reintroduce one record per worker turn.
    StartupTraceState& process_aggregate = process_fallback_state();
    bool first_process_phase = false;
    if (auto* bucket = repeated_phase_bucket(&process_aggregate, phase, first_process_phase)) {
        if (!first_process_phase) {
            if (bucket->repeats != UINT64_MAX) ++bucket->repeats;
            return;
        }
    }
    StartupTraceState* const owner = active_startup_trace();
    StartupTraceState& fallback = process_fallback_state();
    if (!owner && fallback.truncated) return;
    FILE* output = owner && owner->output ? owner->output : nullptr;
    bool close_output = false;
    if (!output && path && path[0] != '\0') {
        output = std::fopen(path, "a");
        close_output = output != nullptr;
    }
    if (output) {
        if (owner && owner->output) {
            write_phase(owner, phase, cumulative_duration_ms, exclusive_duration_ms, category);
        } else {
            fallback.output = output;
            if (refresh_fallback_budget(&fallback, output)) {
                write_phase(&fallback, phase, cumulative_duration_ms, exclusive_duration_ms, category);
            }
            fallback.output = nullptr;
        }
    }
    if (close_output) std::fclose(output);
}

void startup_trace_set_phase_hook(StartupTracePhaseHook hook, void* opaque) {
    std::lock_guard<std::mutex> lock(startup_trace_mutex());
    active_phase_hook() = hook;
    active_phase_hook_opaque() = opaque;
}

void startup_trace_clear_phase_hook(StartupTracePhaseHook hook, void* opaque) {
    std::lock_guard<std::mutex> lock(startup_trace_mutex());
    if (active_phase_hook() == hook && active_phase_hook_opaque() == opaque) {
        active_phase_hook() = nullptr;
        active_phase_hook_opaque() = nullptr;
    }
}

void startup_trace_close(StartupTraceState* state) {
    if (!state) {
        return;
    }
    std::lock_guard<std::mutex> lock(startup_trace_mutex());
    if (active_startup_trace() == state) {
        active_startup_trace() = state->parent;
    }
    if (state->owns_output && state->output) {
        flush_repeated_phase(state);
        flush_baseline_invocation_buckets(state);
        flush_metric_buckets(state);
        flush_repeated_phase_buckets(state);
        flush_priority_profile_repeats(state);
        flush_duration_profiles(state);
        flush_jit_failure_function_phases(state);
        flush_trace_no_region_function_phases(state);
        flush_phase_overflow(state);
        write_event(state, "startup.end", 0.0);
        flush_tier_publication_boundaries(state);
        std::fclose(state->output);
    }
    state->output = nullptr;
    state->parent = nullptr;
    state->owns_output = false;
}

void startup_trace_claim_process_owner() {
    const char* const path = std::getenv("VJ_STARTUP_TRACE_FILE");
    if (path && path[0] != '\0') {
        // Native runtime copies can be loaded before the VM trace object is
        // constructed. Materialize the path at the process boundary so every
        // copy observes the same ownership fact without depending on shared
        // C++ state or environment propagation timing.
        FILE* const marker = std::fopen(path, "a");
        if (marker) {
            std::fclose(marker);
        }
        set_vm_startup_trace_owner(true);
    }
}

} // namespace vj::runtime
