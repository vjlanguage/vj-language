#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <mutex>
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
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

void write_event(StartupTraceState* state, const char* phase, double duration_ms) {
    if (!state || !state->output || !phase) {
        return;
    }
    const double elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - state->started).count();
    std::fprintf(state->output,
                 "{\"schema\":\"vj.startup.v1\",\"phase\":\"%s\","
                 "\"elapsed_ms\":%.3f,\"duration_ms\":%.3f,\"trace_pid\":%ld,"
                 "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
                 phase, elapsed_ms, duration_ms, trace_process_id(),
                 static_cast<long long>(wall_unix_microseconds()),
                 static_cast<long long>(process_entry_unix_microseconds())
    );
    std::fflush(state->output);
}

void write_metric(StartupTraceState* state, const char* metric, unsigned long long value) {
    if (!state || !state->output || !metric) return;
    const double elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - state->started).count();
    std::fprintf(state->output,
                 "{\"schema\":\"vj.startup.v1\",\"kind\":\"metric\",\"metric\":\"%s\","
                 "\"elapsed_ms\":%.3f,\"value\":%llu,\"trace_pid\":%ld,"
                 "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
                 metric, elapsed_ms, value, trace_process_id(),
                 static_cast<long long>(wall_unix_microseconds()),
                 static_cast<long long>(process_entry_unix_microseconds()));
    std::fflush(state->output);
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
        // The VM owns the process trace stream while an application is
        // executing. Writing through the same FILE keeps records ordered and
        // prevents an append-only side stream from racing the owner's file
        // offset. This is the runtime equivalent of V8's single isolate
        // snapshot/publication owner.
        StartupTraceState* const owner = active_startup_trace();
        if (owner && owner->output) {
            write_event(owner, phase, duration_ms);
        } else if (path && path[0] != '\0') {
            FILE* const output = std::fopen(path, "a");
            if (output) {
                static const auto process_started = std::chrono::steady_clock::now();
                const double elapsed_ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - process_started).count();
                std::fprintf(output,
                             "{\"schema\":\"vj.startup.v1\",\"phase\":\"%s\","
                             "\"elapsed_ms\":%.3f,\"duration_ms\":%.3f,\"trace_pid\":%ld,"
                             "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
                             phase, elapsed_ms, duration_ms, trace_process_id(),
                             static_cast<long long>(wall_unix_microseconds()),
                             static_cast<long long>(process_entry_unix_microseconds()));
                std::fclose(output);
            }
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
        FILE* const output = std::fopen(path, "a");
        if (output) {
            static const auto process_started = std::chrono::steady_clock::now();
            const double elapsed_ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - process_started).count();
            std::fprintf(output,
                         "{\"schema\":\"vj.startup.v1\",\"kind\":\"metric\",\"metric\":\"%s\","
                         "\"elapsed_ms\":%.3f,\"value\":%llu,\"trace_pid\":%ld,"
                         "\"observed_unix_us\":%lld,\"process_entry_unix_us\":%lld}\n",
                         metric, elapsed_ms, value, trace_process_id(),
                         static_cast<long long>(wall_unix_microseconds()),
                         static_cast<long long>(process_entry_unix_microseconds()));
            std::fclose(output);
        }
    }
}

void startup_trace_process_phase(const char* phase,
                                 double cumulative_duration_ms,
                                 double exclusive_duration_ms,
                                 const char* category) {
    if (!phase) return;
    const char* const path = std::getenv("VJ_STARTUP_TRACE_FILE");
    std::lock_guard<std::mutex> lock(startup_trace_mutex());
    StartupTraceState* const owner = active_startup_trace();
    const double elapsed_ms = owner
        ? std::chrono::duration<double, std::milli>(
              std::chrono::steady_clock::now() - owner->started).count()
        : 0.0;
    FILE* output = owner && owner->output ? owner->output : nullptr;
    bool close_output = false;
    if (!output && path && path[0] != '\0') {
        output = std::fopen(path, "a");
        close_output = output != nullptr;
    }
    if (output) {
        std::fprintf(output,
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
        std::fflush(output);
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
        write_event(state, "startup.end", 0.0);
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
