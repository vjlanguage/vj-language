#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/runtime_shutdown.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <algorithm>
#include <mutex>
#ifdef _WIN32
#include <process.h>
#else
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {

constexpr char kVmStartupTraceOwner[] = "VJ_INTERNAL_STARTUP_TRACE_OWNER";

std::mutex& native_startup_trace_mutex() {
    static std::mutex mutex;
    return mutex;
}

FILE*& native_startup_trace_output() {
    static FILE* output = nullptr;
    return output;
}

std::chrono::steady_clock::time_point& native_startup_trace_started() {
    static std::chrono::steady_clock::time_point started;
    return started;
}

bool& native_startup_trace_forwarded() {
    static bool forwarded = false;
    return forwarded;
}

std::uint64_t& native_trace_bytes() { static std::uint64_t value = 0; return value; }
std::uint64_t& native_trace_events() { static std::uint64_t value = 0; return value; }
std::uint64_t& native_trace_max_bytes() { static std::uint64_t value = vj::runtime::kStartupTraceHardMaxBytes; return value; }
std::uint64_t& native_trace_max_events() { static std::uint64_t value = vj::runtime::kStartupTraceHardMaxEvents; return value; }
bool& native_trace_truncated() { static bool value = false; return value; }
bool& native_trace_truncation_recorded() { static bool value = false; return value; }
bool native_startup_trace_write_record(FILE* output, const char* record, std::size_t bytes);
char (&native_trace_last_phase())[256] { static char value[256] = {}; return value; }
std::uint64_t& native_trace_repeated_phase_count() { static std::uint64_t value = 0; return value; }
struct NativePriorityProfilePhase {
    char phase[96] = {};
    bool recorded = false;
};
NativePriorityProfilePhase (&native_priority_profile_phases())[32] {
    static NativePriorityProfilePhase phases[32] = {};
    return phases;
}

bool native_is_priority_profile_phase(const char* phase) {
    if (!phase) return false;
    static constexpr const char* phases[] = {
        // Preserve GC lifecycle ownership events when the bounded native
        // trace table is saturated by semantic/package identities.
        "cpp.component-gc.collect.begin",
        "cpp.component-gc.collect.complete",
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
        "cpp.lowering.instances.summary-scan-ms",
        "cpp.lowering.instances.call-fact-retention-ms",
        "cpp.lowering.instances.typed-body-materialization-ms",
        "cpp.lowering.instances.body-admission-ms",
        "cpp.lowering.instances.body-validation-ms",
        "cpp.lowering.instances.body-construction-ms",
        "cpp.lowering.instances.body-summary-seal-ms",
        "cpp.lowering.instances.seal-expression-order-ms",
        "cpp.lowering.instances.seal-structure-copy-ms",
        "cpp.lowering.instances.seal-statement-index-ms",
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
    };
    for (const char* candidate : phases)
        if (std::strcmp(phase, candidate) == 0) return true;
    return false;
}

bool native_record_priority_profile_phase(const char* phase, double duration_ms) {
    if (!native_is_priority_profile_phase(phase)) return false;
    for (auto& bucket : native_priority_profile_phases()) {
        if (bucket.recorded && std::strcmp(bucket.phase, phase) == 0) return true;
    }
    for (auto& bucket : native_priority_profile_phases()) {
        if (bucket.recorded) continue;
        const auto size = std::strlen(phase);
        if (size >= sizeof(bucket.phase)) return true;
        std::memcpy(bucket.phase, phase, size + 1);
        bucket.recorded = true;
        const double elapsed_ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - native_startup_trace_started()).count();
        char record[1024];
        const int size_written = std::snprintf(record, sizeof(record),
            "{\"schema\":\"vj.startup.v1\",\"phase\":\"%s\","
            "\"elapsed_ms\":%.3f,\"duration_ms\":%.3f,\"trace_pid\":%ld}\n",
            phase, elapsed_ms, duration_ms,
#ifdef _WIN32
            static_cast<long>(_getpid())
#else
            static_cast<long>(getpid())
#endif
        );
        if (size_written > 0 && static_cast<std::size_t>(size_written) < sizeof(record))
            (void)native_startup_trace_write_record(native_startup_trace_output(), record,
                static_cast<std::size_t>(size_written));
        return true;
    }
    return true;
}

void native_startup_trace_flush_repeat(FILE* output) {
    if (!output || native_trace_repeated_phase_count() == 0 || native_trace_last_phase()[0] == '\0') return;
    char summary[1024];
    const int size = std::snprintf(
        summary, sizeof(summary),
        "{\"schema\":\"vj.startup.v1\",\"kind\":\"repeat\","
        "\"phase\":\"%s\",\"count\":%llu,\"trace_pid\":%ld}\n",
        native_trace_last_phase(),
        static_cast<unsigned long long>(native_trace_repeated_phase_count()),
#ifdef _WIN32
        static_cast<long>(_getpid())
#else
        static_cast<long>(getpid())
#endif
    );
    if (size > 0 && static_cast<std::size_t>(size) < sizeof(summary))
        (void)native_startup_trace_write_record(output, summary, static_cast<std::size_t>(size));
    native_trace_repeated_phase_count() = 0;
}

bool native_startup_trace_write_record(FILE* output, const char* record, std::size_t bytes) {
    if (!output || !record || bytes == 0 || native_trace_truncated()) return false;
#ifndef _WIN32
    const int descriptor = fileno(output);
    const bool locked = descriptor >= 0 && flock(descriptor, LOCK_EX) == 0;
    struct stat file_status {};
    if (descriptor >= 0 && fstat(descriptor, &file_status) == 0) {
        // The VM and native images may hold different FILE* handles for one
        // trace. The file size under the lock is the process-wide budget.
        native_trace_bytes() = static_cast<std::uint64_t>(file_status.st_size);
    }
#endif
    const auto max_bytes = native_trace_max_bytes();
    const auto remaining = native_trace_bytes() >= max_bytes
        ? std::uint64_t{0} : max_bytes - native_trace_bytes();
    if (native_trace_events() >= native_trace_max_events() || bytes > remaining ||
        bytes > remaining - std::min(remaining, vj::runtime::kStartupTraceTruncationReserveBytes)) {
        if (!native_trace_truncation_recorded()) {
            char marker[512];
            const int marker_size = std::snprintf(
                marker, sizeof(marker),
                "{\"schema\":\"vj.startup.v1\",\"phase\":\"trace.truncated\","
                "\"reason\":\"budget\",\"events_written\":%llu,"
                "\"bytes_written\":%llu,\"max_events\":%llu,\"max_bytes\":%llu}\n",
                static_cast<unsigned long long>(native_trace_events()),
                static_cast<unsigned long long>(native_trace_bytes()),
                static_cast<unsigned long long>(native_trace_max_events()),
                static_cast<unsigned long long>(native_trace_max_bytes()));
            if (marker_size > 0 && static_cast<std::size_t>(marker_size) <= remaining &&
                std::fwrite(marker, 1, static_cast<std::size_t>(marker_size), output) ==
                    static_cast<std::size_t>(marker_size)) {
                native_trace_bytes() += static_cast<std::size_t>(marker_size);
                native_trace_events()++;
                std::fflush(output);
                native_trace_truncation_recorded() = true;
            }
        }
        native_trace_truncated() = true;
#ifndef _WIN32
        if (locked) flock(descriptor, LOCK_UN);
#endif
        return false;
    }
    const std::size_t written = std::fwrite(record, 1, bytes, output);
    if (written != bytes) {
        native_trace_truncated() = true;
#ifndef _WIN32
        if (locked) flock(descriptor, LOCK_UN);
#endif
        return false;
    }
    native_trace_bytes() += written;
    native_trace_events()++;
    std::fflush(output);
#ifndef _WIN32
    if (locked) flock(descriptor, LOCK_UN);
#endif
    return true;
}

std::uint64_t native_trace_limit(const char* name, std::uint64_t fallback) {
    const char* value = std::getenv(name);
    if (!value || !value[0]) return fallback;
    char* end = nullptr;
    const unsigned long long parsed = std::strtoull(value, &end, 10);
    if (end == value || !end || *end != '\0' || parsed == 0) return fallback;
    const std::uint64_t requested = static_cast<std::uint64_t>(parsed);
    if (std::strcmp(name, "VJ_STARTUP_TRACE_MAX_BYTES") == 0)
        return std::min(requested, vj::runtime::kStartupTraceHardMaxBytes);
    if (std::strcmp(name, "VJ_STARTUP_TRACE_MAX_EVENTS") == 0)
        return std::min(requested, vj::runtime::kStartupTraceHardMaxEvents);
    return requested;
}

void native_startup_trace_write(const char* phase, double duration_ms) {
    if (!native_startup_trace_output() || !phase || native_trace_truncated()) return;
    if (native_record_priority_profile_phase(phase, duration_ms)) return;
    const std::size_t phase_size = std::strlen(phase);
    if (phase_size < sizeof(native_trace_last_phase()) &&
        std::strcmp(native_trace_last_phase(), phase) == 0) {
        if (native_trace_repeated_phase_count() != UINT64_MAX)
            ++native_trace_repeated_phase_count();
        return;
    }
    native_startup_trace_flush_repeat(native_startup_trace_output());
    if (phase_size < sizeof(native_trace_last_phase()))
        std::memcpy(native_trace_last_phase(), phase, phase_size + 1);
    else
        native_trace_last_phase()[0] = '\0';
    const double elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - native_startup_trace_started()).count();
    char record[1024];
    const int size = std::snprintf(record, sizeof(record),
                 "{\"schema\":\"vj.startup.v1\",\"phase\":\"%s\","
                 "\"elapsed_ms\":%.3f,\"duration_ms\":%.3f,\"trace_pid\":%ld}\n",
                 phase, elapsed_ms, duration_ms,
#ifdef _WIN32
                 static_cast<long>(_getpid())
#else
                 static_cast<long>(getpid())
#endif
    );
    if (size <= 0) return;
    const auto bytes = static_cast<std::size_t>(size);
    (void)native_startup_trace_write_record(native_startup_trace_output(), record, bytes);
}

void native_startup_trace_append_process_event(const char* phase, double duration_ms) {
    if (!phase || native_trace_truncated()) return;
    const char* const path = std::getenv("VJ_STARTUP_TRACE_FILE");
    if (!path || path[0] == '\0') return;
    // Process-event forwarding used to bypass the owner stream's phase
    // coalescing and mutex. A long-lived worker could therefore emit one
    // record per request even though the owner stream was bounded. Keep this
    // path on the same sequence and budget contract as native_startup_trace_write.
    std::lock_guard<std::mutex> lock(native_startup_trace_mutex());
    static const auto process_started = std::chrono::steady_clock::now();
    FILE* const output = std::fopen(path, "a");
    if (!output) return;
    const std::size_t phase_size = std::strlen(phase);
    if (phase_size < sizeof(native_trace_last_phase()) &&
        std::strcmp(native_trace_last_phase(), phase) == 0) {
        if (native_trace_repeated_phase_count() != UINT64_MAX)
            ++native_trace_repeated_phase_count();
        std::fclose(output);
        return;
    }
    native_startup_trace_flush_repeat(output);
    if (phase_size < sizeof(native_trace_last_phase()))
        std::memcpy(native_trace_last_phase(), phase, phase_size + 1);
    else
        native_trace_last_phase()[0] = '\0';
    const double elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - process_started).count();
    char record[1024];
    const int size = std::snprintf(record, sizeof(record),
                 "{\"schema\":\"vj.startup.v1\",\"phase\":\"%s\","
                 "\"elapsed_ms\":%.3f,\"duration_ms\":%.3f,\"trace_pid\":%ld}\n",
                 phase, elapsed_ms, duration_ms,
#ifdef _WIN32
                 static_cast<long>(_getpid())
#else
                 static_cast<long>(getpid())
#endif
    );
    const auto bytes = size > 0 ? static_cast<std::size_t>(size) : 0;
    if (bytes == 0 || bytes >= sizeof(record) ||
        !native_startup_trace_write_record(output, record, bytes)) {
        std::fclose(output);
        return;
    }
    std::fclose(output);
}

} // namespace

extern "C" void vj_native_startup_trace_begin(void) {
    vj_runtime_clear_shutdown_request();
    vj_runtime_install_shutdown_handlers();
    std::lock_guard<std::mutex> lock(native_startup_trace_mutex());
    native_startup_trace_forwarded() = false;
    const char* const vm_trace_owner = std::getenv(kVmStartupTraceOwner);
    if (vm_trace_owner && std::strcmp(vm_trace_owner, "1") == 0) {
        native_startup_trace_forwarded() = true;
        return;
    }
    native_startup_trace_started() = std::chrono::steady_clock::now();
    native_trace_max_bytes() = native_trace_limit("VJ_STARTUP_TRACE_MAX_BYTES", native_trace_max_bytes());
    native_trace_max_events() = native_trace_limit("VJ_STARTUP_TRACE_MAX_EVENTS", native_trace_max_events());
    native_trace_bytes() = 0;
    native_trace_events() = 0;
    native_trace_truncated() = false;
    native_trace_truncation_recorded() = false;
    native_trace_last_phase()[0] = '\0';
    native_trace_repeated_phase_count() = 0;
    for (auto& phase : native_priority_profile_phases()) phase = {};
    const char* path = std::getenv("VJ_STARTUP_TRACE_FILE");
    if (path && path[0] != '\0') {
        // The VM ownership marker is the process-local handoff contract. A
        // standalone native process owns a fresh trace even when the path is
        // left by an earlier process; probing file existence would confuse a
        // stale file with a live VM owner and silently discard native events.
        // Unbuffered writes keep each JSONL record visible at the boundary.
        native_startup_trace_output() = std::fopen(path, "w");
        if (native_startup_trace_output()) {
            (void)std::setvbuf(native_startup_trace_output(), nullptr, _IONBF, 0);
        }
    }
    native_startup_trace_write("startup.begin", 0.0);
    native_startup_trace_write("native.process.begin", 0.0);
    native_startup_trace_write("native.runtime.init", 0.0);
}

extern "C" void vj_native_startup_trace_event(const char* phase, double duration_ms) {
    if (phase && std::strcmp(phase, "native.listener.ready") == 0) {
        const char* const ready_marker = std::getenv("VJ_STARTUP_PROFILE_READY_FILE");
        if (ready_marker && ready_marker[0] != '\0') {
            FILE* const marker = std::fopen(ready_marker, "w");
            if (marker) {
                std::fputs("listener.ready\n", marker);
                std::fclose(marker);
            }
        }
        // Preserve the native ownership event for standalone native
        // diagnostics, then publish the shared logical readiness event used
        // by VM and native startup consumers. When a VM already owns the
        // process trace, its stream receives the shared event below and the
        // native side must not create a second native record.
        {
            std::lock_guard<std::mutex> lock(native_startup_trace_mutex());
            if (!native_startup_trace_forwarded()) {
                native_startup_trace_write(phase, duration_ms);
            }
        }
        // Native and VM listener implementations share one logical readiness
        // boundary. Always route it through the runtime dispatcher so the VM
        // startup profile hook can stop sampling before request traffic.
        vj::runtime::startup_trace_process_event("listener.ready", duration_ms);
        return;
    }
    if (native_startup_trace_forwarded()) {
        // A native linked image shares the VM-owned trace file for all other
        // native events; readiness was handled by the common path above.
        return;
    }
    std::lock_guard<std::mutex> lock(native_startup_trace_mutex());
    native_startup_trace_write(phase, duration_ms);
}

extern "C" void vj_native_startup_trace_end(void) {
    if (native_startup_trace_forwarded()) {
        native_startup_trace_forwarded() = false;
        return;
    }
    std::lock_guard<std::mutex> lock(native_startup_trace_mutex());
    native_startup_trace_flush_repeat(native_startup_trace_output());
    native_startup_trace_write("native.process.end", 0.0);
    native_startup_trace_write("startup.end", 0.0);
    if (native_startup_trace_output()) {
        std::fclose(native_startup_trace_output());
        native_startup_trace_output() = nullptr;
    }
}
