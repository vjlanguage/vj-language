#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/runtime_shutdown.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#ifdef _WIN32
#include <process.h>
#else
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

void native_startup_trace_write(const char* phase, double duration_ms) {
    if (!native_startup_trace_output() || !phase) return;
    // `native.listener.ready` is forwarded through the shared process-event
    // path, which may append with a separate FILE handle while the native
    // owner stream remains open. Re-anchor the owner stream before every
    // write so a later lifecycle event cannot overwrite that appended record
    // through a stale file offset.
    (void)std::fseek(native_startup_trace_output(), 0, SEEK_END);
    const double elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - native_startup_trace_started()).count();
    std::fprintf(native_startup_trace_output(),
                 "{\"schema\":\"vj.startup.v1\",\"phase\":\"%s\","
                 "\"elapsed_ms\":%.3f,\"duration_ms\":%.3f,\"trace_pid\":%ld}\n",
                 phase, elapsed_ms, duration_ms,
#ifdef _WIN32
                 static_cast<long>(_getpid())
#else
                 static_cast<long>(getpid())
#endif
    );
    std::fflush(native_startup_trace_output());
}

void native_startup_trace_append_process_event(const char* phase, double duration_ms) {
    if (!phase) return;
    const char* const path = std::getenv("VJ_STARTUP_TRACE_FILE");
    if (!path || path[0] == '\0') return;
    static const auto process_started = std::chrono::steady_clock::now();
    FILE* const output = std::fopen(path, "a");
    if (!output) return;
    const double elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - process_started).count();
    std::fprintf(output,
                 "{\"schema\":\"vj.startup.v1\",\"phase\":\"%s\","
                 "\"elapsed_ms\":%.3f,\"duration_ms\":%.3f,\"trace_pid\":%ld}\n",
                 phase, elapsed_ms, duration_ms,
#ifdef _WIN32
                 static_cast<long>(_getpid())
#else
                 static_cast<long>(getpid())
#endif
    );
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
    native_startup_trace_write("native.process.end", 0.0);
    native_startup_trace_write("startup.end", 0.0);
    if (native_startup_trace_output()) {
        std::fclose(native_startup_trace_output());
        native_startup_trace_output() = nullptr;
    }
}
