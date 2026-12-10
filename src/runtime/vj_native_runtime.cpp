/**
 * @file vj_native_runtime.cpp
 * @brief Native runtime for VJ compiled executables
 *
 * Provides C implementations of all VJ builtin functions.
 * Compiled to a static object and linked into native executables.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include "vj/runtime/call_parameter_check.hpp"
#include "vj/runtime/vj_native_closure_runtime_impl.hpp"
#include "vj/runtime/vj_native_dispatch_impl.hpp"
#include "vj/runtime/vj_native_json_impl.hpp"
#include "vj/runtime/vj_native_net_impl.hpp"
#include "vj/json_stdlib_impl.hpp"
#include "vj/runtime/vj_native_string_ops_impl.hpp"
#include "vj/runtime/vj_native_runtime_object_impl.hpp"
#include "vj_native_runtime.hpp"
#include "vj/event_loop.hpp"
#include "vj/async.hpp"
#include "vj/db.hpp"
#include "vj/js_promise.hpp"
#include "vj/exceptions.hpp"
#include "vj/types.hpp"
#include "vj/runtime/types_impl.hpp"
#include "vj/gc_diagnostics.hpp"
#include "vj/platform.hpp"
#include "vj/process_args.hpp"
#include "vj/log_bridge.hpp"
#include "vj/types.hpp"
#include "vj_native_introspection_link.hpp"

namespace vj::runtime {
bool js_promise_bind_native_future_impl(VjJsPromiseHandle handle, VjFuture* future);
}

void vj_function_profile_record_allocation(uint32_t function_id, uint64_t slots);
using VjRuntimeDynamicObjectShapeProvider = bool (*)(
    int64_t value_bits, uint32_t* shape_id, uint32_t* type_id,
    uint32_t* field_count);
using VjRuntimeFeedbackNativeAllocation = void (*)(uint64_t slots);
using VjRuntimeFeedbackShapeProviderInstaller = void (*)(
    VjRuntimeDynamicObjectShapeProvider provider);

namespace vj::runtime {
struct VjNativeClosureEnv;
static bool native_closure_env_is(const void* ptr);
static void* native_callable_storage_pointer(int64_t value);
}  // namespace vj::runtime

using vj::runtime::native_callable_storage_pointer;
using vj::runtime::native_closure_env_is;

// VM-enabled executables provide the real managed-value bridge from the VM
// dispatch unit. Keep a weak no-op in the standalone native runtime archive so
// native-only targets do not acquire a VM link dependency.
extern "C" __attribute__((weak)) int vj_vm_try_native_dispatch_function_value_impl(
    int64_t, int64_t, int64_t) {
    return 0;
}

// Native-only artifacts do not own a VM request window. VM-linked artifacts
// override this hook so generated direct dispatch records the selected call
// edge before entering the handler, matching the interpreter dispatcher.
extern "C" __attribute__((weak)) void
vj_vm_record_request_dispatch_value_impl(int64_t) {}

uint32_t vj_introspection_field_count(uint32_t type_id);
const VjTypeFieldInfo* vj_introspection_field(uint32_t type_id, size_t index);
const char* vj_introspection_type_documentation(uint32_t type_id);
uint32_t vj_introspection_type_source_start_offset(uint32_t type_id);
uint32_t vj_introspection_type_source_end_offset(uint32_t type_id);
const char* vj_introspection_field_documentation(uint32_t type_id, size_t index);
VjFieldDefaultKind vj_introspection_field_default_kind(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_line(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_column(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_offset(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_end_offset(uint32_t type_id, size_t index);
const char* vj_introspection_method_documentation(uint32_t type_id, size_t index);
VjMetadataVisibility vj_introspection_field_visibility(uint32_t type_id, size_t index);
size_t vj_introspection_method_count(uint32_t type_id);
const VjTypeMethodInfo* vj_introspection_method(uint32_t type_id, size_t index);
size_t vj_introspection_parameter_count(uint32_t type_id);
size_t vj_introspection_argument_count(uint32_t type_id);
uint32_t vj_introspection_argument_type_id(uint32_t type_id, size_t index);
const VjTypeParameterInfo* vj_introspection_parameter(uint32_t type_id, size_t index);
uint32_t vj_introspection_parameter_constraint_type_id(uint32_t type_id, size_t index);
uint32_t vj_introspection_parameter_default_type_id(uint32_t type_id, size_t index);
size_t vj_introspection_variant_count(uint32_t type_id);
const VjTypeVariantInfo* vj_introspection_variant(uint32_t type_id, size_t index);
uint32_t vj_introspection_variant_payload_type_id(uint32_t type_id, size_t index);
size_t vj_introspection_variant_payload_count(uint32_t type_id, size_t index);
uint32_t vj_introspection_variant_payload_type_id_at(uint32_t type_id, size_t variant_index,
                                                     size_t payload_index);
uint32_t vj_introspection_type_artifact_id(uint32_t type_id);
uint64_t vj_introspection_type_artifact_identity(uint32_t type_id);
const char* vj_introspection_type_name_by_id(uint32_t type_id);
const char* vj_introspection_kind_by_type_id(uint32_t type_id);
uint32_t vj_introspection_type_element_id(uint32_t type_id);
uint32_t vj_introspection_type_key_id(uint32_t type_id);
uint32_t vj_introspection_type_value_id(uint32_t type_id);
uint32_t vj_introspection_type_parent_id(uint32_t type_id);
size_t vj_introspection_type_parent_count(uint32_t type_id);
uint32_t vj_introspection_type_parent_id_at(uint32_t type_id, size_t index);
size_t vj_introspection_type_reachable_count(uint32_t type_id);
uint32_t vj_introspection_type_reachable_id_at(uint32_t type_id, size_t index);
uint32_t vj_introspection_type_id_by_name_authorized(const char* name,
                                                      const char* module_name);
size_t vj_introspection_authorized_field_count(uint32_t type_id,
                                                const char* module_name);
const VjTypeFieldInfo* vj_introspection_authorized_field(uint32_t type_id, size_t index,
                                                          const char* module_name);
uint32_t vj_introspection_function_by_name(const char* name);
uint32_t vj_introspection_function_by_runtime_name(const char* name);
size_t vj_introspection_function_candidate_count(const char* name);
uint32_t vj_introspection_function_candidate_id(const char* name, size_t index);
VjFunctionSelectionStatus vj_introspection_function_select(
    const char* name, const uint32_t* argument_type_ids, size_t argument_count,
    uint32_t* out_function_id);
const VjFunctionInfo* vj_introspection_function(uint32_t function_id);
const char* vj_introspection_function_name(uint32_t function_id);
uint32_t vj_introspection_function_return_type_id(uint32_t function_id);
uint32_t vj_introspection_function_flags(uint32_t function_id);
const char* vj_introspection_function_source_file(uint32_t function_id);
uint32_t vj_introspection_function_source_start_offset(uint32_t function_id);
uint32_t vj_introspection_function_source_end_offset(uint32_t function_id);
const char* vj_introspection_function_documentation(uint32_t function_id);
size_t vj_introspection_function_debug_line_count(uint32_t function_id);
const VjFunctionDebugLineInfo* vj_introspection_function_debug_line(uint32_t function_id,
                                                                     size_t index);
size_t vj_introspection_function_debug_local_count(uint32_t function_id);
const VjFunctionDebugLocalInfo* vj_introspection_function_debug_local(uint32_t function_id,
                                                                       size_t index);
size_t vj_introspection_function_capture_count(uint32_t function_id);
const VjFunctionCaptureInfo* vj_introspection_function_capture(uint32_t function_id,
                                                                size_t index);
uint32_t vj_introspection_function_artifact_id(uint32_t function_id);
uint64_t vj_introspection_function_artifact_identity(uint32_t function_id);
uint8_t vj_introspection_function_metadata_profile(uint32_t function_id);
uint64_t vj_introspection_function_call_count(uint32_t function_id);
uint64_t vj_introspection_function_total_time_ns(uint32_t function_id);
bool vj_introspection_function_is_callable(uint32_t function_id);
VjMetadataVisibility vj_introspection_function_visibility(uint32_t function_id);
size_t vj_introspection_function_parameter_count(uint32_t function_id);
const VjFunctionParameterInfo* vj_introspection_function_parameter(uint32_t function_id,
                                                                   size_t index);
VjFunctionDefaultKind vj_introspection_function_parameter_default_kind(uint32_t function_id,
                                                                       size_t index);
uint32_t vj_introspection_function_parameter_default_source_line(uint32_t function_id,
                                                                  size_t index);
uint32_t vj_introspection_function_parameter_default_source_column(uint32_t function_id,
                                                                     size_t index);
uint32_t vj_introspection_function_parameter_default_source_offset(uint32_t function_id,
                                                                    size_t index);
uint32_t vj_introspection_function_parameter_default_source_end_offset(uint32_t function_id,
                                                                        size_t index);
uint32_t vj_introspection_module_by_name(const char* name);
uint32_t vj_introspection_module_of_type(uint32_t type_id);
const VjModuleInfo* vj_introspection_module(uint32_t module_id);
uint32_t vj_introspection_module_artifact_id(uint32_t module_id);
uint64_t vj_introspection_module_artifact_identity(uint32_t module_id);
const char* vj_introspection_module_path(uint32_t module_id);
const char* vj_introspection_module_documentation(uint32_t module_id);
size_t vj_introspection_module_source_length(uint32_t module_id);
uint64_t vj_introspection_module_source_identity(uint32_t module_id);
bool vj_introspection_module_source_slice(uint32_t module_id, size_t start, size_t end,
                                          const uint8_t** data, size_t* length);
size_t vj_introspection_module_export_count(uint32_t module_id);
const VjModuleExportInfo* vj_introspection_module_export(uint32_t module_id, size_t index);
const char* vj_introspection_module_export_origin_module(uint32_t module_id, size_t index);
const char* vj_introspection_module_export_origin_name(uint32_t module_id, size_t index);
#include "vj/json.hpp"
#include "vj/crypto.hpp"

#include "vj/json.hpp"
#include "vj/crypto.hpp"

#include <algorithm>
#include <array>
#include "runtime_callbacks.hpp"
#include "vj/runtime/destruction_order.hpp"
#include "vj/runtime/vj_native_fs_runtime_impl.hpp"
#include "vj/runtime/vj_native_socket_impl.hpp"
#include "vj/runtime/vj_native_process_impl.hpp"
#include "vj/runtime/vj_native_db_impl.hpp"
#include "vj/runtime/vj_native_dispatch_runtime_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/runtime/vj_native_promise_runtime_impl.hpp"
#include "vj/runtime/vj_native_l5_budget_impl.hpp"
#include "vj/runtime/vj_native_collections_runtime_impl.hpp"
#include "vj/runtime/vj_native_task_platform_impl.hpp"
#include "vj/runtime/vj_native_task_runtime_impl.hpp"
#include "vj/utils/platform_impl.hpp"

static_assert(vj::runtime::destruction::NativeBackendTeardown::tasks ==
              vj::runtime::destruction::NativeBackendPhase::TaskRecords);
static_assert(vj::runtime::destruction::NativeBackendTeardown::socket_handles ==
              vj::runtime::destruction::NativeBackendPhase::SocketHandles);
static_assert(vj::runtime::destruction::NativeBackendTeardown::process_handles ==
              vj::runtime::destruction::NativeBackendPhase::ProcessHandles);
static_assert(vj::runtime::destruction::NativeBackendTeardown::database_handles ==
              vj::runtime::destruction::NativeBackendPhase::DatabaseHandles);

#include <cstdio>
#include <stdio.h>
#include <cstddef>
#include <cstdint>
#include <stdint.h>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <random>
#include <ctime>
#include <time.h>
#include <cctype>
#include <cstdarg>
#include <charconv>
#include <climits>
#include <cerrno>
#include <bit>
#include <setjmp.h>
#include <vector>
#include <deque>
#include <limits>
#include <mutex>
#include <new>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <filesystem>
#include "fs_error_contract.hpp"
#include "stdlib/task_libuv.hpp"
#include <type_traits>
#include <thread>
#include <chrono>
#include <sys/stat.h>   /* struct stat, stat(), S_ISREG, S_ISDIR */
#include <sys/time.h>
#include <stdlib.h>
#ifndef _WIN32
#include <sys/file.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

#include "vendor/yyjson/src/yyjson.h"

#ifdef VJ_HAS_LIBUV
#include "../vm/net_backend.hpp"
#include <zlib.h>
#endif

#ifdef VJ_USE_UTF8PROC
#include "utf8proc.h"
#endif

// NOLINTNEXTLINE(misc-use-internal-linkage): private state referenced by C ABI entry points.
struct VjNativeJumpFrame {
    void* jump_buffer;
    VjNativeJumpFrame* previous;
    size_t introspection_frame_depth;
    void* closure_cell_scope_mark;
};

struct VjObj;
struct VjDynObject;
struct VjDynArray;
struct VjNativeIterator;
struct VjNativeInterface;

namespace vj::runtime {
int64_t native_rt_object_new_typed_init_fields_impl(
    int64_t field_count, int64_t type_id, const int64_t* values);
int64_t native_box_any_value_bits_impl(int64_t bits);
}  // namespace vj::runtime

static int64_t native_box_interface_dispatch_result(void* callable, int64_t result);
static void* native_lookup_dispatch_symbol(const char* name);

// These process-wide native ABI states are intentionally file-local and are
// shared by the C-linkage entry points below.
// NOLINTBEGIN(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
thread_local VjNativeJumpFrame* g_native_jump_frame = nullptr;
struct VjNativeIntrospectionFrame {
    const char* name;
    const char* module_name;
    std::vector<int64_t> captures;
    std::unordered_map<std::string, int64_t> locals;
    uint32_t profile_function_id;
    uint64_t profile_start_time_ns;
};
static thread_local std::vector<VjNativeIntrospectionFrame> g_native_introspection_frames;
static std::atomic<bool> g_native_feedback_hot{false};
static std::mutex& native_feedback_trace_mutex() {
    static auto* mutex = new std::mutex();
    return *mutex;
}
static FILE*& native_feedback_trace_output() {
    static FILE* output = nullptr;
    return output;
}
constexpr std::uint64_t kNativeFeedbackTraceMaxBytes = 16ULL * 1024ULL * 1024ULL;
constexpr std::uint64_t kNativeFeedbackTraceMaxEvents = 100000ULL;
constexpr std::uint64_t kNativeFeedbackTraceReserveBytes = 512ULL;
static std::uint64_t native_feedback_trace_bytes = 0;
static std::uint64_t native_feedback_trace_events = 0;
static bool native_feedback_trace_truncated = false;
static bool native_feedback_trace_marker_written = false;
static bool native_feedback_trace_open_locked();
static void native_feedback_trace_mark_truncated_locked() {
    if (!native_feedback_trace_open_locked() || native_feedback_trace_marker_written) {
        native_feedback_trace_truncated = true;
        return;
    }
    const std::uint64_t remaining = native_feedback_trace_bytes >= kNativeFeedbackTraceMaxBytes
        ? 0 : kNativeFeedbackTraceMaxBytes - native_feedback_trace_bytes;
    constexpr char marker[] = "{\"event\":\"trace.truncated\",\"reason\":\"budget\"}\n";
    const std::size_t marker_bytes = sizeof(marker) - 1;
    if (remaining >= kNativeFeedbackTraceReserveBytes && marker_bytes <= remaining &&
        std::fwrite(marker, 1, marker_bytes, native_feedback_trace_output()) == marker_bytes &&
        std::fflush(native_feedback_trace_output()) == 0) {
        native_feedback_trace_bytes += marker_bytes;
        ++native_feedback_trace_events;
        native_feedback_trace_marker_written = true;
    }
    native_feedback_trace_truncated = true;
}
static void native_feedback_trace_mark_truncated_with_file_lock() {
    if (!native_feedback_trace_open_locked()) {
        native_feedback_trace_truncated = true;
        return;
    }
#ifndef _WIN32
    const int descriptor = fileno(native_feedback_trace_output());
    if (descriptor < 0 || flock(descriptor, LOCK_EX) != 0) {
        native_feedback_trace_truncated = true;
        return;
    }
    native_feedback_trace_mark_truncated_locked();
    flock(descriptor, LOCK_UN);
#else
    native_feedback_trace_mark_truncated_locked();
#endif
}
static bool native_feedback_trace_enabled() {
    const char* path = std::getenv("VJ_NATIVE_FEEDBACK_FILE");
    return path && path[0] != '\0';
}
static std::string native_feedback_json_escape(const char* input) {
    std::string output;
    if (!input) return output;
    output.reserve(std::min<std::size_t>(std::strlen(input), 512));
    for (const unsigned char* cursor = reinterpret_cast<const unsigned char*>(input); *cursor; ++cursor) {
        switch (*cursor) {
        case '"': output += "\\\""; break;
        case '\\': output += "\\\\"; break;
        case '\n': output += "\\n"; break;
        case '\r': output += "\\r"; break;
        case '\t': output += "\\t"; break;
        default: if (*cursor < 0x20) output += '?'; else output += static_cast<char>(*cursor); break;
        }
        if (output.size() >= 1024) break;
    }
    return output;
}
static bool native_feedback_trace_open_locked() {
    if (!native_feedback_trace_output()) {
        const char* path = std::getenv("VJ_NATIVE_FEEDBACK_FILE");
        native_feedback_trace_output() = std::fopen(path, "a");
        if (!native_feedback_trace_output()) return false;
        std::setvbuf(native_feedback_trace_output(), nullptr, _IOLBF, BUFSIZ);
        if (std::fseek(native_feedback_trace_output(), 0, SEEK_END) == 0) {
            const long offset = std::ftell(native_feedback_trace_output());
            if (offset > 0) native_feedback_trace_bytes = static_cast<std::uint64_t>(offset);
        }
    }
    return true;
}

static bool native_feedback_trace_write_locked(const char* record, std::size_t bytes) {
    if (!native_feedback_trace_open_locked() || !record || bytes == 0 || native_feedback_trace_truncated)
        return false;
#ifndef _WIN32
    const int descriptor = fileno(native_feedback_trace_output());
    const bool locked = descriptor >= 0 && flock(descriptor, LOCK_EX) == 0;
    if (descriptor < 0 || !locked) return false;
    if (std::fflush(native_feedback_trace_output()) != 0) {
        native_feedback_trace_truncated = true;
        flock(descriptor, LOCK_UN);
        return false;
    }
    if (descriptor >= 0) {
        struct stat status {};
        if (fstat(descriptor, &status) != 0) {
            native_feedback_trace_truncated = true;
            flock(descriptor, LOCK_UN);
            return false;
        }
        native_feedback_trace_bytes = static_cast<std::uint64_t>(status.st_size);
    }
#endif
    const std::uint64_t remaining = native_feedback_trace_bytes >= kNativeFeedbackTraceMaxBytes
        ? 0 : kNativeFeedbackTraceMaxBytes - native_feedback_trace_bytes;
    if (native_feedback_trace_events >= kNativeFeedbackTraceMaxEvents ||
        bytes > remaining || bytes > remaining - std::min(remaining, kNativeFeedbackTraceReserveBytes)) {
        native_feedback_trace_mark_truncated_locked();
        #ifndef _WIN32
        if (locked) flock(descriptor, LOCK_UN);
        #endif
        return false;
    }
    if (std::fwrite(record, 1, bytes, native_feedback_trace_output()) != bytes ||
        std::fflush(native_feedback_trace_output()) != 0) {
        native_feedback_trace_truncated = true;
        #ifndef _WIN32
        if (locked) flock(descriptor, LOCK_UN);
        #endif
        return false;
    }
    native_feedback_trace_bytes += bytes;
    ++native_feedback_trace_events;
#ifndef _WIN32
    if (locked) flock(descriptor, LOCK_UN);
#endif
    return true;
}

static bool native_feedback_trace_writef_locked(const char* format, ...) {
    char record[4096];
    va_list args;
    va_start(args, format);
    const int size = std::vsnprintf(record, sizeof(record), format, args);
    va_end(args);
    if (size <= 0 || static_cast<std::size_t>(size) >= sizeof(record)) {
        native_feedback_trace_mark_truncated_with_file_lock();
        return false;
    }
    return native_feedback_trace_write_locked(record, static_cast<std::size_t>(size));
}

static void native_feedback_trace_event(const char* event,
                                        const VjNativeIntrospectionFrame& frame) {
    if (!native_feedback_trace_enabled() || !event) return;
    std::lock_guard<std::mutex> const lock(native_feedback_trace_mutex());
    const uint64_t timestamp_ns = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    const char* phase = g_native_feedback_hot.load(std::memory_order_relaxed)
                            ? "hot"
                            : std::getenv("VJ_NATIVE_FEEDBACK_PHASE");
    const std::string safe_event = native_feedback_json_escape(event);
    const std::string safe_phase = native_feedback_json_escape(phase && phase[0] != '\0' ? phase : "unspecified");
    const std::string safe_name = native_feedback_json_escape(frame.name);
    const std::string safe_module = native_feedback_json_escape(frame.module_name);
    native_feedback_trace_writef_locked(
                 "{\"event\":\"%s\",\"phase\":\"%s\",\"timestampNs\":%llu,\"functionId\":%u,"
                 "\"function\":\"%.1024s\",\"module\":\"%.1024s\"}\n",
                 safe_event.c_str(), safe_phase.c_str(),
                 static_cast<unsigned long long>(timestamp_ns),
                 frame.profile_function_id, safe_name.c_str(), safe_module.c_str());
}

static uint64_t native_feedback_callsite_id(uint32_t function_id,
                                            uint32_t source_line,
                                            const char* callee_name) {
    uint64_t hash = 1469598103934665603ULL;
    hash ^= function_id;
    hash *= 1099511628211ULL;
    hash ^= source_line;
    hash *= 1099511628211ULL;
    for (const unsigned char* cursor = reinterpret_cast<const unsigned char*>(callee_name);
         cursor && *cursor; ++cursor) {
        hash ^= *cursor;
        hash *= 1099511628211ULL;
    }
    return hash;
}

extern "C" void vj_native_feedback_callsite(const char* callee_name,
                                              int64_t source_line_bits) {
    if (g_native_introspection_frames.empty() || !native_feedback_trace_enabled()) return;
    const uint32_t source_line = source_line_bits > 0 && source_line_bits <= UINT32_MAX
                                     ? static_cast<uint32_t>(source_line_bits) : 0;
    const VjNativeIntrospectionFrame& frame = g_native_introspection_frames.back();
    std::lock_guard<std::mutex> const lock(native_feedback_trace_mutex());
    const char* phase = g_native_feedback_hot.load(std::memory_order_relaxed)
                            ? "hot"
                            : std::getenv("VJ_NATIVE_FEEDBACK_PHASE");
    const std::string safe_phase = native_feedback_json_escape(phase && phase[0] != '\0' ? phase : "unspecified");
    const std::string safe_callee = native_feedback_json_escape(callee_name);
    const std::string safe_caller = native_feedback_json_escape(frame.name);
    native_feedback_trace_writef_locked(
                 "{\"event\":\"callsite\",\"phase\":\"%s\",\"callsiteId\":%llu,"
                 "\"sourceLine\":%u,\"callerId\":%u,\"caller\":\"%s\","
                 "\"callee\":\"%.1024s\"}\n",
                 safe_phase.c_str(),
                 static_cast<unsigned long long>(native_feedback_callsite_id(
                     frame.profile_function_id, source_line, callee_name ? callee_name : "")),
                 source_line, frame.profile_function_id, safe_caller.c_str(),
                 safe_callee.c_str());
}

extern "C" void vj_native_feedback_branch(int64_t taken_bits,
                                             int64_t backedge_bits,
                                             int64_t source_line_bits) {
    if (g_native_introspection_frames.empty() || !native_feedback_trace_enabled()) return;
    const VjNativeIntrospectionFrame& frame = g_native_introspection_frames.back();
    std::lock_guard<std::mutex> const lock(native_feedback_trace_mutex());
    const char* phase = g_native_feedback_hot.load(std::memory_order_relaxed)
                            ? "hot"
                            : std::getenv("VJ_NATIVE_FEEDBACK_PHASE");
    const std::string safe_phase = native_feedback_json_escape(phase && phase[0] != '\0' ? phase : "unspecified");
    const std::string safe_name = native_feedback_json_escape(frame.name);
    const uint32_t source_line = source_line_bits > 0 && source_line_bits <= UINT32_MAX
                                     ? static_cast<uint32_t>(source_line_bits)
                                     : 0;
    native_feedback_trace_writef_locked(
                 "{\"event\":\"branch\",\"phase\":\"%s\","
                 "\"sourceLine\":%u,\"functionId\":%u,\"function\":\"%s\","
                 "\"taken\":%s,\"backedge\":%s}\n",
                 safe_phase.c_str(), source_line,
                 frame.profile_function_id, safe_name.c_str(),
                 taken_bits != 0 ? "true" : "false",
                 backedge_bits != 0 ? "true" : "false");
}

extern "C" void vj_native_feedback_boundary(const char* event) {
    if (g_native_introspection_frames.empty()) return;
    native_feedback_trace_event(event, g_native_introspection_frames.back());
}

static void native_feedback_trace_shape(uint32_t type_id, int64_t field_count) {
    if (type_id == 0 || g_native_introspection_frames.empty() ||
        !native_feedback_trace_enabled()) return;
    const VjNativeIntrospectionFrame& frame = g_native_introspection_frames.back();
    std::lock_guard<std::mutex> const lock(native_feedback_trace_mutex());
    const char* phase = g_native_feedback_hot.load(std::memory_order_relaxed)
                            ? "hot" : std::getenv("VJ_NATIVE_FEEDBACK_PHASE");
    const std::string safe_phase = native_feedback_json_escape(phase && phase[0] != '\0' ? phase : "unspecified");
    const std::string safe_name = native_feedback_json_escape(frame.name);
    native_feedback_trace_writef_locked(
                 "{\"event\":\"valueShape\",\"phase\":\"%s\","
                 "\"typeId\":%u,\"fieldCount\":%lld,\"functionId\":%u,"
                 "\"function\":\"%s\"}\n",
                 safe_phase.c_str(), type_id,
                 static_cast<long long>(field_count), frame.profile_function_id,
                 safe_name.c_str());
}

extern "C" void vj_native_feedback_mark_hot(void) {
    if (native_feedback_trace_enabled()) {
        g_native_feedback_hot.store(true, std::memory_order_relaxed);
    }
}
static thread_local int64_t g_native_exception_array = 0;
static thread_local bool g_native_pending_rethrow = false;
static thread_local bool g_native_pending_frame_popped = false;
static std::unordered_set<uintptr_t>& native_dynamic_array_handles() {
    static auto* handles = new std::unordered_set<uintptr_t>();
    return *handles;
}
static std::unordered_set<uintptr_t>& native_dynamic_object_handles() {
    static auto* handles = new std::unordered_set<uintptr_t>();
    return *handles;
}
static std::mutex& native_dynamic_handles_mutex() {
    static auto* mutex = new std::mutex();
    return *mutex;
}
// Request-local handles belong to the current native worker scope. Keep them
// out of the process-global registry until a value actually escapes into a
// persistent root; this is the native analogue of an isolate-local young heap.
static thread_local std::unordered_set<uintptr_t> g_native_request_dynamic_array_handles;
static thread_local std::unordered_set<uintptr_t> g_native_request_dynamic_object_handles;
struct NativeDynamicHandleCacheEntry {
    uintptr_t raw = 0;
    void* object = nullptr;
};
static thread_local NativeDynamicHandleCacheEntry g_native_dynamic_object_cache[8] = {};
static thread_local NativeDynamicHandleCacheEntry g_native_dynamic_array_cache[8] = {};
static thread_local size_t g_native_dynamic_object_cache_next = 0;
static thread_local size_t g_native_dynamic_array_cache_next = 0;
static std::vector<VjObj*>& native_boxed_objects() {
    static auto* objects = new std::vector<VjObj*>();
    return *objects;
}
static std::mutex& native_boxed_objects_mutex() {
    static auto* mutex = new std::mutex();
    return *mutex;
}
// Request-owned boxed values stay on the current native worker until an
// escape boundary promotes them into the process registry.  This is the
// boxed-object counterpart of the request-local dynamic-handle sets above.
static thread_local std::unordered_set<uintptr_t> g_native_request_boxed_object_handles;
static std::vector<VjNativeIterator*>& native_iterators() {
    static auto* iterators = new std::vector<VjNativeIterator*>();
    return *iterators;
}
static std::vector<VjNativeInterface*>& native_interfaces() {
    static auto* interfaces = new std::vector<VjNativeInterface*>();
    return *interfaces;
}
static bool g_native_runtime_cleanup_registered = false;
static std::mutex& native_runtime_cleanup_mutex() {
    static auto* mutex = new std::mutex();
    return *mutex;
}
static thread_local bool g_native_runtime_cleanup_active = false;
struct VjNativeAsyncError {
    uint64_t value_bits;
    size_t refs;
};

static std::vector<VjNativeAsyncError*>& native_async_errors() {
    static auto* errors = new std::vector<VjNativeAsyncError*>();
    return *errors;
}
static std::mutex& native_async_errors_lock() {
    static auto* mutex = new std::mutex();
    return *mutex;
}
// NOLINTEND(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)

#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <mach/mach_init.h>
#include <mach/mach_vm.h>
#include <mach/vm_page_size.h>
#include <mach/vm_region.h>
#endif

template <typename T>
static T* native_pointer_from_bits(uintptr_t bits) {
    return std::bit_cast<T*>(bits);
}

// This block is the native executable's C ABI surface. File-local helpers
// intentionally keep C linkage for compatibility with generated native code.
// NOLINTBEGIN(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)

struct VjValue {
    uint64_t bits;
};
static_assert(sizeof(VjValue) == sizeof(uint64_t), "native VjValue must remain one 64-bit word");

bool vj_introspection_field_set(VjValue receiver, uint32_t type_id, size_t index,
                                VjValue value, const char** error_code);
bool vj_introspection_field_set_authorized(VjValue receiver, uint32_t type_id, size_t index,
                                           VjValue value, const char* module_name,
                                           const char** error_code);

const VjTypeInfo* vj_introspection_type_of_authorized(VjValue value,
                                                       const char* module_name);
const VjTypeInfo* vj_introspection_type_by_id_authorized(uint32_t type_id,
                                                         const char* module_name);

bool vj_introspection_is_assignable(VjValue value, uint32_t target_type_id);
bool vj_introspection_coerce(VjValue value, uint32_t target_type_id, VjValue* out);

static uint32_t native_exception_type_id(VjValue value, int64_t raw_bits,
                                         int64_t type_hint);
static const char* native_vj_value_type_name(VjValue value);

// These C-layout types mirror the generated native ABI and must retain the
// platform C enum width; shrinking them would change VjObj field offsets.
// NOLINTBEGIN(performance-enum-size)
enum VjValueTag {
    VJ_TAG_NULL = 0,
    VJ_TAG_BOOL = 1,
    VJ_TAG_INT = 2,
    VJ_TAG_OBJECT = 3,
    VJ_TAG_STRING = 4,
    VJ_TAG_ARRAY = 5,
    VJ_TAG_FUNCTION = 6,
    VJ_TAG_CLOSURE = 7,
};

enum VjObjType {
    VJ_OBJ_STRING,
    VJ_OBJ_ARRAY,
    VJ_OBJ_OBJECT,
    VJ_OBJ_FUNCTION,
    VJ_OBJ_CLOSURE,
    VJ_OBJ_NATIVE,
    VJ_OBJ_UPVALUE,
    VJ_OBJ_INTERFACE,
    VJ_OBJ_ITERATOR,
    VJ_OBJ_JSON,
    VJ_OBJ_FILE,
    VJ_OBJ_DIR,
    VJ_OBJ_INT64,
    VJ_OBJ_TASK,
    VJ_OBJ_JS_PROMISE,
    VJ_OBJ_PROCESS,
    VJ_OBJ_SOCKET,
    VJ_OBJ_BYTES,
    VJ_OBJ_CANCELLATION_TOKEN,
};

// The native runtime keeps a private ABI mirror of the VM object enum.  A
// numeric drift would make provenance checks accept one resource kind as
// another, so fail at compile time instead of discovering it in production.
static_assert(static_cast<int>(VJ_OBJ_STRING) == static_cast<int>(::VJ_OBJ_STRING));
static_assert(static_cast<int>(VJ_OBJ_ARRAY) == static_cast<int>(::VJ_OBJ_ARRAY));
static_assert(static_cast<int>(VJ_OBJ_OBJECT) == static_cast<int>(::VJ_OBJ_OBJECT));
static_assert(static_cast<int>(VJ_OBJ_INT64) == static_cast<int>(::VJ_OBJ_INT64));
static_assert(static_cast<int>(VJ_OBJ_TASK) == static_cast<int>(::VJ_OBJ_TASK));
static_assert(static_cast<int>(VJ_OBJ_JS_PROMISE) == static_cast<int>(::VJ_OBJ_JS_PROMISE));
static_assert(static_cast<int>(VJ_OBJ_PROCESS) == static_cast<int>(::VJ_OBJ_PROCESS));
static_assert(static_cast<int>(VJ_OBJ_SOCKET) == static_cast<int>(::VJ_OBJ_SOCKET));
static_assert(static_cast<int>(VJ_OBJ_BYTES) == static_cast<int>(::VJ_OBJ_BYTES));
static_assert(static_cast<int>(VJ_OBJ_CANCELLATION_TOKEN) ==
              static_cast<int>(::VJ_OBJ_CANCELLATION_TOKEN));
// NOLINTEND(performance-enum-size)

struct VjObj {
    VjObjType type;
    bool is_marked;
    struct VjObj* next;
    size_t allocation_bytes;
    struct VjValueAllocationMeter* allocation_meter;
};

struct VjBytes {
    VjObj obj;
    uint32_t length;
    uint32_t capacity;
    uint8_t data[1];
};

static_assert(offsetof(VjBytes, data) == offsetof(::VjBytes, data));

struct VjString {
    VjObj obj;
    uint32_t length;
    uint32_t hash;
    char chars[1];
};

struct VjInt64 {
    VjObj obj;
    int64_t value;
};

// Prefix mirror for ordinary VJ object values produced by object literals.
// Keep the fields through `field_names` layout-compatible with VjObject in
// include/vj/value.hpp without importing that header into this ABI mirror TU.
struct VjObject {
    VjObj obj;
    void* shape;
    uint32_t type_id;
    size_t field_count;
    VjValue* fields;
    VjString** field_names;
};

static NativeDynamicValueOwnership g_native_exception_ownership{};

struct NativeAsyncValueRoot {
    uint64_t value_bits;
    NativeDynamicValueOwnership ownership;
};

static std::vector<NativeAsyncValueRoot>& native_async_value_roots() {
    static auto* roots = new std::vector<NativeAsyncValueRoot>();
    return *roots;
}

static std::mutex& native_async_value_roots_lock() {
    static auto* lock = new std::mutex();
    return *lock;
}

struct NativeReturnedValueRoot {
    int64_t value_bits;
    NativeDynamicValueOwnership ownership;
};

static std::vector<NativeReturnedValueRoot>& native_returned_value_roots() {
    static auto* roots = new std::vector<NativeReturnedValueRoot>();
    return *roots;
}

static std::mutex& native_returned_value_roots_lock() {
    static auto* lock = new std::mutex();
    return *lock;
}

static size_t g_native_stored_value_roots = 0;
static size_t g_native_interface_value_roots = 0;
static std::vector<int64_t>& native_stored_value_root_handles() {
    static auto* handles = new std::vector<int64_t>();
    return *handles;
}

static std::unordered_map<int64_t, size_t>& native_stored_value_root_counts() {
    static auto* counts = new std::unordered_map<int64_t, size_t>();
    return *counts;
}

static std::mutex& native_stored_value_roots_lock() {
    static auto* lock = new std::mutex();
    return *lock;
}

static std::unordered_map<uintptr_t, NativeDynamicValueOwnership>& native_global_value_roots() {
    static auto* roots = new std::unordered_map<uintptr_t, NativeDynamicValueOwnership>();
    return *roots;
}

static std::mutex& native_global_value_roots_lock() {
    static auto* lock = new std::mutex();
    return *lock;
}
static thread_local size_t g_native_cleanup_scope_depth = 0;
static thread_local bool g_native_cleanup_pending = false;

static std::vector<int64_t>& native_argument_value_roots() {
    static auto* roots = new std::vector<int64_t>();
    return *roots;
}

static std::mutex& native_argument_value_roots_lock() {
    static auto* lock = new std::mutex();
    return *lock;
}
static size_t g_native_request_scope_end_calls = 0;
static size_t g_native_request_scope_released_roots = 0;
static size_t g_native_request_scope_destroyed_boxed = 0;
static size_t g_native_request_scope_destroyed_arrays = 0;
static size_t g_native_request_scope_destroyed_objects = 0;
static size_t g_native_request_scope_promoted_boxed = 0;
static size_t g_native_request_scope_escaped_arrays = 0;
static size_t g_native_request_scope_escaped_objects = 0;
static size_t g_native_request_scope_recycled_arrays = 0;
static size_t g_native_request_scope_recycled_objects = 0;
static size_t g_native_request_scope_reused_arrays = 0;
static size_t g_native_request_scope_reused_objects = 0;
static size_t g_native_request_scope_direct_array_consumptions = 0;
// The common HTTP request creates many nursery-local values that never cross
// the request boundary.  Keep one monotonic bit for the active outer scope so
// scope teardown can use the bulk reset path; promotion/async retention flips
// it and preserves the precise per-value escape checks below.
static thread_local bool g_native_request_scope_has_escape = false;
struct NativeRequestScopeFrame {
    size_t dynamic_array_start;
    size_t dynamic_object_start;
    size_t boxed_object_start;
};
static thread_local std::vector<NativeRequestScopeFrame> g_native_request_scope_frames;
static thread_local std::vector<uintptr_t> g_native_request_dynamic_arrays;
static thread_local std::vector<uintptr_t> g_native_request_dynamic_objects;
static thread_local std::vector<VjObj*> g_native_request_boxed_objects;

// The generic native middleware path passes one shared zero-capture `next`
// function through the generated VJ call. Keep nested synchronous middleware
// invocations independent in the execution owner instead of allocating a
// closure for every request.
struct NativeMiddlewareContinuationFrame {
    bool called = false;
};
static thread_local std::vector<NativeMiddlewareContinuationFrame>
    g_native_middleware_continuation_frames;

struct NativeMiddlewareErrorContinuationFrame {
    int64_t server_id = -1;
    int64_t conn_id = -1;
};
static thread_local std::vector<NativeMiddlewareErrorContinuationFrame>
    g_native_middleware_error_continuation_frames;

static void native_release_json_dynamic_value(NativeDynamicValueOwnership* ownership);
static void native_release_boxed_string(VjString* string);

struct VjArray {
    VjObj obj;
    size_t count;
    size_t capacity;
    VjValue* elements;
    NativeDynamicValueOwnership* ownership;
    void* storage;
};

struct NativeBoxedArrayStorage {
    std::vector<VjValue> elements;
    std::vector<NativeDynamicValueOwnership> ownership;

    ~NativeBoxedArrayStorage() {
        for (NativeDynamicValueOwnership& value : ownership) {
            native_release_json_dynamic_value(&value);
        }
    }
};

static NativeBoxedArrayStorage* native_boxed_array_storage(VjArray* array) {
    return static_cast<NativeBoxedArrayStorage*>(array->storage);
}

static void sync_native_boxed_array_views(VjArray* array) {
    NativeBoxedArrayStorage* storage = native_boxed_array_storage(array);
    array->elements = storage->elements.data();
    array->ownership = storage->ownership.data();
    array->capacity = storage->elements.size();
}

struct VjDynObject;

struct VjJsonObject {
    VjObj obj;
    VjJsonValue* json;
    size_t dynamic_count;
    size_t dynamic_capacity;
    VjString** dynamic_keys;
    VjValue* dynamic_values;
    NativeDynamicValueOwnership* dynamic_ownership;
    void* dynamic_storage;
};

struct NativeJsonDynamicStorage {
    std::vector<VjString*> keys;
    std::vector<VjValue> values;
    std::vector<NativeDynamicValueOwnership> ownership;

    ~NativeJsonDynamicStorage() {
        for (NativeDynamicValueOwnership& value : ownership) {
            native_release_json_dynamic_value(&value);
        }
        for (VjString* key : keys) {
            native_release_boxed_string(key);
        }
    }
};

static NativeJsonDynamicStorage* native_json_dynamic_storage(VjJsonObject* object) {
    return static_cast<NativeJsonDynamicStorage*>(object->dynamic_storage);
}

static void sync_native_json_dynamic_views(VjJsonObject* object) {
    NativeJsonDynamicStorage* storage = native_json_dynamic_storage(object);
    object->dynamic_keys = storage->keys.data();
    object->dynamic_values = storage->values.data();
    object->dynamic_ownership = storage->ownership.data();
    object->dynamic_capacity = storage->keys.capacity();
}

struct VjFunction {
    VjObj obj;
    VjString* name;
    uint32_t arity;
    uint32_t upvalue_count;
    uint32_t func_idx;
    struct BCModule* module;
    bool is_variadic;
    uint8_t min_arity;
    void* native_entry;
    uint64_t native_invocation_count;
    bool native_promotion_attempted;
    uint64_t native_execution_count;
    uint64_t native_execution_start_ns;
    bool native_steady_trace_emitted;
};

struct VjClosure {
    VjObj obj;
    VjFunction* function;
    void** upvalues;
    size_t upvalue_count;
};

struct VjNative {
    VjObj obj;
    VjString* name;
    int arity;
    void* function;
};

struct VjNativeInterfaceMethod {
    void* callable;
};

struct VjNativeInterface {
    uint32_t interface_id;
    uint32_t method_count;
    size_t refs;
    int64_t data;
    VjNativeInterfaceMethod* methods;
    NativeDynamicValueOwnership concrete_ownership;
    void* method_storage;
};

struct NativeInterfaceMethodStorage {
    std::vector<VjNativeInterfaceMethod> methods;
};

static NativeInterfaceMethodStorage* native_interface_method_storage(
    VjNativeInterface* interface_value) {
    return static_cast<NativeInterfaceMethodStorage*>(interface_value->method_storage);
}

static void sync_native_interface_method_view(VjNativeInterface* interface_value) {
    NativeInterfaceMethodStorage* storage = native_interface_method_storage(interface_value);
    interface_value->methods = storage->methods.data();
    interface_value->method_count = static_cast<uint32_t>(storage->methods.size());
}

static int64_t native_pack_value_bits(VjValue value);
static int64_t native_box_int(int64_t value);
static int64_t native_box_bool(bool value);
static int64_t native_null_bits(void);
static VjString* native_alloc_vj_string(const char* chars, size_t length);
static VjArray* native_alloc_vj_array(size_t initial_capacity);
static bool native_vj_array_push(VjArray* arr, VjValue value, bool retain_stored_root = true);
static size_t native_value_to_string(VjValue value, char* buffer, size_t buffer_size);
static void* native_closure_env_function(void* ptr);
static bool native_dispatch_invoke_words(void* callable, int64_t arg_count, const uint64_t* args,
                                         const char* source_name);
static VjDynObject* obj_ptr(int64_t h);
static VjValue* native_dynamic_object_value(VjJsonObject* object, const char* key);
static VjValue native_json_value_to_value(const VjJsonValue* value);
static void native_release_json_dynamic_value(NativeDynamicValueOwnership* ownership);
static void native_release_boxed_string(VjString* string);
static void native_cleanup_scope_begin(void);
static void native_cleanup_scope_end(void);

class NativeCleanupScopeGuard {
public:
    explicit NativeCleanupScopeGuard(bool cleanup_on_exit = true)
        : cleanup_on_exit_(cleanup_on_exit), pending_before_(g_native_cleanup_pending) {
        native_cleanup_scope_begin();
    }

    ~NativeCleanupScopeGuard() {
        if (cleanup_on_exit_) {
            native_cleanup_scope_end();
            return;
        }
        if (g_native_cleanup_scope_depth > 0) g_native_cleanup_scope_depth--;
        g_native_cleanup_pending = pending_before_;
    }

    NativeCleanupScopeGuard(const NativeCleanupScopeGuard&) = delete;
    NativeCleanupScopeGuard& operator=(const NativeCleanupScopeGuard&) = delete;

private:
    bool cleanup_on_exit_;
    bool pending_before_;
};
static void native_clear_exception_value(void);
static bool native_retain_json_dynamic_value(VjValue value,
                                             NativeDynamicValueOwnership* ownership,
                                             std::vector<int64_t>* aggregate_values = nullptr,
                                             std::vector<VjObj*>* request_boxed_objects = nullptr);
static bool native_retain_stored_json_dynamic_value(VjValue value,
                                                     NativeDynamicValueOwnership* ownership,
                                                     bool parent_stored_root = false,
                                                     bool force_runtime_root = false,
                                                     bool interface_root = false);
static bool native_transfer_returned_value_to_storage(int64_t value_bits);
static bool native_returned_value_is_registered(int64_t value_bits);
static bool native_value_is_aggregate_root_candidate(int64_t value_bits);
static int64_t native_normalize_aggregate_handle_bits(int64_t value_bits);
static bool native_stored_value_is_root(int64_t value_bits);
static void native_track_returned_value(int64_t value_bits);
static int64_t native_track_returned_aggregate(int64_t value_bits);
static bool native_async_value_is_trackable(uint64_t value_bits);
static bool native_async_value_has_root(uint64_t value_bits);

static bool native_argument_value_is_registered(int64_t value_bits);
static bool native_request_value_has_root(int64_t value_bits);
static bool native_request_scope_owns_aggregate(int64_t value_bits);
static bool native_request_scope_can_borrow_stored_value(int64_t parent_bits,
                                                         int64_t value_bits);
static void native_request_scope_begin(void);
static void native_request_scope_end(void);
static bool native_release_returned_root_for_request(int64_t value_bits);
static void native_retain_object_field_value(int64_t value);
static void native_cleanup_if_no_async_roots(void);
static void native_global_value_roots_cleanup(void);

static bool native_remove_dynamic_object_value(VjJsonObject* object, const char* key);
static void native_async_retain_error(void* error, void* user_data);
static void native_async_release_error(void* error, void* user_data);

static VjValue native_async_normalize_value(uint64_t value_bits);
static void native_register_linked_introspection_metadata(void);

#define VJ_QNAN ((uint64_t)0x7FF8000000000000ULL)
#define VJ_QNAN_TAG_MASK (VJ_QNAN | UINT64_C(0x8000000000000000))
#define VJ_TAG_MASK ((uint64_t)0x0007000000000000ULL)
#define VJ_TAG_SHIFT 48
#define VJ_PAYLOAD_MASK ((uint64_t)0x0000FFFFFFFFFFFFULL)

static bool native_dynamic_handle_registered(const std::unordered_set<uintptr_t>& handles,
                                              int64_t bits) {
    uint64_t raw = (uint64_t)bits;
    if ((raw & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
        uint64_t const tag = (raw & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
        if (tag == VJ_TAG_OBJECT || tag == VJ_TAG_ARRAY || tag == VJ_TAG_INT) {
            raw &= VJ_PAYLOAD_MASK;
        }
    }
    if (&handles == &native_dynamic_array_handles() &&
        g_native_request_dynamic_array_handles.contains((uintptr_t)raw)) {
        return true;
    }
    if (&handles == &native_dynamic_object_handles() &&
        g_native_request_dynamic_object_handles.contains((uintptr_t)raw)) {
        return true;
    }
    std::lock_guard<std::mutex> const guard(native_dynamic_handles_mutex());
    return handles.contains((uintptr_t)raw);
}

enum class NativeDynamicHandleKind : uint8_t {
    none,
    array,
    object,
};

static NativeDynamicHandleKind native_dynamic_handle_kind(int64_t bits) {
    uint64_t raw = (uint64_t)bits;
    if ((raw & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
        uint64_t const tag = (raw & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
        if (tag == VJ_TAG_OBJECT || tag == VJ_TAG_ARRAY || tag == VJ_TAG_INT) {
            raw &= VJ_PAYLOAD_MASK;
        }
    }
    if (g_native_request_dynamic_array_handles.contains((uintptr_t)raw)) {
        return NativeDynamicHandleKind::array;
    }
    if (g_native_request_dynamic_object_handles.contains((uintptr_t)raw)) {
        return NativeDynamicHandleKind::object;
    }
    std::lock_guard<std::mutex> const guard(native_dynamic_handles_mutex());
    if (native_dynamic_array_handles().contains((uintptr_t)raw)) {
        return NativeDynamicHandleKind::array;
    }
    if (native_dynamic_object_handles().contains((uintptr_t)raw)) {
        return NativeDynamicHandleKind::object;
    }
    return NativeDynamicHandleKind::none;
}

static bool native_promote_request_dynamic_handle(int64_t value_bits) {
    uint64_t raw = (uint64_t)value_bits;
    if ((raw & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
        uint64_t const tag = (raw & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
        if (tag == VJ_TAG_OBJECT || tag == VJ_TAG_ARRAY || tag == VJ_TAG_INT) {
            raw &= VJ_PAYLOAD_MASK;
        }
    }
    uintptr_t const handle = (uintptr_t)raw;
    bool is_array = g_native_request_dynamic_array_handles.contains(handle);
    bool is_object = g_native_request_dynamic_object_handles.contains(handle);
    if (!is_array && !is_object) return false;
    g_native_request_scope_has_escape = true;
    {
        std::lock_guard<std::mutex> const guard(native_dynamic_handles_mutex());
        if (is_array) {
            native_dynamic_array_handles().insert(handle);
        } else {
            native_dynamic_object_handles().insert(handle);
        }
    }
    if (is_array) {
        g_native_request_dynamic_array_handles.erase(handle);
    } else {
        g_native_request_dynamic_object_handles.erase(handle);
    }
    return true;
}

static int native_boxed_object_type_for_payload(uintptr_t payload) {
    if (g_native_request_boxed_object_handles.contains(payload)) {
        VjObj const* object = native_pointer_from_bits<VjObj>(payload);
        return object ? static_cast<int>(object->type) : -1;
    }
    std::lock_guard<std::mutex> const guard(native_boxed_objects_mutex());
    for (VjObj const* object : native_boxed_objects()) {
        if (object != nullptr && (uintptr_t)object == payload) {
            return static_cast<int>(object->type);
        }
    }
    return -1;
}

// The emitted native runtime does not link the VM's GC registry.  Native
// values have an equivalent ownership registry split between boxed objects
// and dynamic object handles.  Keep the public value predicates backed by
// that registry instead of making the native link archive provide a fake VM
// implementation.  This is also the provenance check that prevents a
// dynamic-object handle from being reinterpreted as a VM VjObj payload.
static bool native_object_payload_registered(uintptr_t payload) {
    if (g_native_request_boxed_object_handles.contains(payload)) return true;
    if (native_dynamic_handle_registered(native_dynamic_object_handles(),
                                         static_cast<int64_t>(payload))) {
        return true;
    }
    std::lock_guard<std::mutex> const guard(native_boxed_objects_mutex());
    for (VjObj const* object : native_boxed_objects()) {
        if (object != nullptr && reinterpret_cast<uintptr_t>(object) == payload) {
            return true;
        }
    }
    return false;
}

#if !defined(VJ_NATIVE_NET_HOST)
bool vj_gc_is_registered_object(const VjObj* object, VjObjType expected_type) {
    if (!object) return false;
    const uintptr_t payload = reinterpret_cast<uintptr_t>(object);
    if (native_dynamic_handle_registered(native_dynamic_object_handles(),
                                         static_cast<int64_t>(payload))) {
        return expected_type == VJ_OBJ_OBJECT;
    }
    return native_boxed_object_type_for_payload(payload) == static_cast<int>(expected_type);
}

bool vj_gc_is_registered_object_any(const VjObj* object) {
    return object != nullptr && native_object_payload_registered(
        reinterpret_cast<uintptr_t>(object));
}
#endif

static bool native_promote_request_boxed_object(VjObj* object) {
    if (!object || !g_native_request_boxed_object_handles.contains(
            reinterpret_cast<uintptr_t>(object))) {
        return false;
    }
    g_native_request_scope_has_escape = true;
    {
        std::lock_guard<std::mutex> const guard(native_boxed_objects_mutex());
        try {
            native_boxed_objects().push_back(object);
        } catch (const std::bad_alloc&) {
            return false;
        }
    }
    g_native_request_boxed_object_handles.erase(reinterpret_cast<uintptr_t>(object));
    return true;
}

static void native_register_runtime_cleanup(void);
static bool native_register_boxed_object(VjObj* object);

static inline VjValue vj_value_null(void) {
    VjValue v;
    v.bits = VJ_QNAN | ((uint64_t)VJ_TAG_NULL << VJ_TAG_SHIFT);
    return v;
}

static inline VjValue vj_value_bool(bool b) {
    VjValue v;
    v.bits = VJ_QNAN | ((uint64_t)VJ_TAG_BOOL << VJ_TAG_SHIFT) | (b ? 1 : 0);
    return v;
}

static inline VjValue vj_value_int(int64_t i) {
    VjValue v;
    v.bits = static_cast<uint64_t>(vj::runtime::native_box_int_value_impl(i));
    return v;
}

static int64_t native_box_int(int64_t value) {
    return vj::runtime::native_box_int_value_impl(value);
}
static int64_t native_box_bool(bool value) {
    return vj::runtime::native_box_bool_value_impl(value);
}
static int64_t native_null_bits(void) {
    return vj::runtime::native_null_bits_impl();
}

static inline VjValue vj_value_double(double d) {
    VjValue v;
    memcpy(&v.bits, &d, sizeof(v.bits));
    constexpr uint64_t exponent_mask = UINT64_C(0x7FF0000000000000);
    constexpr uint64_t fraction_mask = UINT64_C(0x000FFFFFFFFFFFFF);
    if ((v.bits & exponent_mask) == exponent_mask && (v.bits & fraction_mask) != 0) {
        v.bits |= UINT64_C(0x8000000000000000);
    }
    return v;
}

static inline VjValue vj_value_obj(VjObj* obj) {
    VjValue v;
    uint64_t tag = (uint64_t)VJ_TAG_OBJECT;
    if (obj) {
        switch (obj->type) {
            case VJ_OBJ_STRING: tag = (uint64_t)VJ_TAG_STRING; break;
            case VJ_OBJ_ARRAY: tag = (uint64_t)VJ_TAG_ARRAY; break;
            default: break;
        }
    }
    v.bits = VJ_QNAN | (tag << VJ_TAG_SHIFT) | ((uint64_t)obj & VJ_PAYLOAD_MASK);
    return v;
}

static inline bool vj_is_double(VjValue v) {
    return (v.bits & VJ_QNAN_TAG_MASK) != VJ_QNAN;
}
static inline bool vj_is_null(VjValue v) {
    return v.bits == (VJ_QNAN | ((uint64_t)VJ_TAG_NULL << VJ_TAG_SHIFT));
}
static inline bool vj_is_bool(VjValue v) {
    return (v.bits & (VJ_QNAN_TAG_MASK | VJ_TAG_MASK)) == (VJ_QNAN | ((uint64_t)VJ_TAG_BOOL << VJ_TAG_SHIFT));
}
static inline bool vj_is_int(VjValue v) {
    const auto tag = v.bits & (VJ_QNAN_TAG_MASK | VJ_TAG_MASK);
    return tag == (VJ_QNAN | ((uint64_t)VJ_TAG_INT << VJ_TAG_SHIFT)) ||
           (tag == (VJ_QNAN | ((uint64_t)VJ_TAG_OBJECT << VJ_TAG_SHIFT)) &&
            native_boxed_object_type_for_payload(v.bits & VJ_PAYLOAD_MASK) == VJ_OBJ_INT64);
}
static inline bool vj_is_number(VjValue v) { return vj_is_double(v) || vj_is_int(v); }
static inline bool vj_is_obj(VjValue v) {
    uint64_t const tag = (v.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    return (v.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN &&
           (tag == VJ_TAG_OBJECT || tag == VJ_TAG_STRING || tag == VJ_TAG_ARRAY);
}
static inline bool vj_is_string(VjValue v) {
    return (v.bits & (VJ_QNAN_TAG_MASK | VJ_TAG_MASK)) == (VJ_QNAN | ((uint64_t)VJ_TAG_STRING << VJ_TAG_SHIFT));
}
static inline bool vj_is_array(VjValue v) {
    return (v.bits & (VJ_QNAN_TAG_MASK | VJ_TAG_MASK)) == (VJ_QNAN | ((uint64_t)VJ_TAG_ARRAY << VJ_TAG_SHIFT));
}
static inline bool vj_is_json(VjValue v) {
    uint64_t const tag = (v.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if ((v.bits & VJ_QNAN_TAG_MASK) != VJ_QNAN || tag != VJ_TAG_OBJECT) {
        return false;
    }
    VjObj const* obj = native_pointer_from_bits<VjObj>(v.bits & VJ_PAYLOAD_MASK);
    return (obj != nullptr) && obj->type == VJ_OBJ_JSON;
}
static inline bool vj_as_bool(VjValue v) { return (v.bits & 1) != 0; }
static inline int64_t vj_as_int(VjValue v) {
    if ((v.bits & (VJ_QNAN_TAG_MASK | VJ_TAG_MASK)) ==
        (VJ_QNAN | ((uint64_t)VJ_TAG_OBJECT << VJ_TAG_SHIFT))) {
        return native_pointer_from_bits<VjInt64>(v.bits & VJ_PAYLOAD_MASK)->value;
    }
    int64_t payload = (int64_t)(v.bits & VJ_PAYLOAD_MASK);
    if (payload & (1LL << 47)) {
        payload |= static_cast<int64_t>(UINT64_C(0xFFFF000000000000));
    }
    return payload;
}
static inline double vj_as_double(VjValue v) {
    double result;
    memcpy(&result, &v.bits, sizeof(result));
    return result;
}
static inline VjString* vj_as_string(VjValue v) { return native_pointer_from_bits<VjString>(v.bits & VJ_PAYLOAD_MASK); }
static inline VjArray* vj_as_array(VjValue v) { return native_pointer_from_bits<VjArray>(v.bits & VJ_PAYLOAD_MASK); }
static inline VjJsonObject* vj_as_json(VjValue v) { return native_pointer_from_bits<VjJsonObject>(v.bits & VJ_PAYLOAD_MASK); }
static VjValue native_unpack_value_bits(int64_t bits);
static bool native_value_equals_bits(int64_t lhs_bits, int64_t rhs_bits);

struct NativeEqualityContext {
    struct Pair {
        int64_t lhs;
        int64_t rhs;
    };
    std::vector<Pair> active;
};

static bool native_value_equals_with_context(VjValue a, VjValue b,
                                             NativeEqualityContext* context);
static bool native_value_equals_bits_with_context(int64_t lhs_bits, int64_t rhs_bits,
                                                  NativeEqualityContext* context);
static bool native_dynamic_object_equals_with_context(int64_t lhs_bits, int64_t rhs_bits,
                                                      NativeEqualityContext* context);

static bool native_equality_pair_active(const NativeEqualityContext* context,
                                        int64_t lhs, int64_t rhs) {
    if (!context) return false;
    return std::ranges::any_of(context->active, [lhs, rhs](const NativeEqualityContext::Pair& pair) {
        return (pair.lhs == lhs && pair.rhs == rhs) ||
               (pair.lhs == rhs && pair.rhs == lhs);
    });
}

static bool native_value_equals_with_context(VjValue a, VjValue b,
                                             NativeEqualityContext* context) {
    if (a.bits == b.bits) {
        return true;
    }

    if (vj_is_number(a) && vj_is_number(b)) {
        double const left = vj_is_int(a) ? (double)vj_as_int(a) : vj_as_double(a);
        double const right = vj_is_int(b) ? (double)vj_as_int(b) : vj_as_double(b);
        return left == right;
    }

    if (vj_is_string(a) && vj_is_string(b)) {
        VjString const* left = vj_as_string(a);
        VjString const* right = vj_as_string(b);
        if (!left || !right || left->length != right->length) {
            return false;
        }
        return memcmp(left->chars, right->chars, left->length) == 0;
    }

    if (vj_is_array(a) && vj_is_array(b)) {
        VjArray const* left = vj_as_array(a);
        VjArray const* right = vj_as_array(b);
        if (!left || !right || left->count != right->count) return false;
        if (native_equality_pair_active(context, (int64_t)a.bits, (int64_t)b.bits)) {
            return true;
        }
        context->active.push_back({(int64_t)a.bits, (int64_t)b.bits});
        bool equal = true;
        for (size_t i = 0; i < left->count; i++) {
            if (!native_value_equals_bits_with_context((int64_t)left->elements[i].bits,
                                                       (int64_t)right->elements[i].bits,
                                                       context)) {
                equal = false;
                break;
            }
        }
        context->active.pop_back();
        return equal;
    }

    if (vj_is_json(a) && vj_is_json(b)) {
        VjJsonObject const* left = vj_as_json(a);
        VjJsonObject const* right = vj_as_json(b);
        return (left != nullptr) && (right != nullptr) && vj_json_equals(left->json, right->json);
    }

    if (vj_is_obj(a) && vj_is_obj(b)) {
        VjObj const* left = native_pointer_from_bits<VjObj>(a.bits & VJ_PAYLOAD_MASK);
        VjObj const* right = native_pointer_from_bits<VjObj>(b.bits & VJ_PAYLOAD_MASK);
        if (left && right && left->type == VJ_OBJ_BYTES && right->type == VJ_OBJ_BYTES) {
            auto const* left_bytes = reinterpret_cast<const VjBytes*>(left);
            auto const* right_bytes = reinterpret_cast<const VjBytes*>(right);
            return left_bytes->length == right_bytes->length &&
                   std::memcmp(left_bytes->data, right_bytes->data,
                               left_bytes->length) == 0;
        }
    }

    return false;
}


static size_t native_value_to_string(VjValue value, char* buffer, size_t buffer_size) {
    if (buffer_size == 0) {
        return 0;
    }

    int written = 0;
    if (vj_is_null(value)) {
        written = snprintf(buffer, buffer_size, "null");
    } else if (vj_is_bool(value)) {
        written = snprintf(buffer, buffer_size, "%s", vj_as_bool(value) ? "true" : "false");
    } else if (obj_ptr((int64_t)value.bits)) {
        written = snprintf(buffer, buffer_size, "<object>");
    } else if (vj_is_int(value)) {
        written = snprintf(buffer, buffer_size, "%lld", (long long)vj_as_int(value));
    } else if (vj_is_double(value)) {
        written = snprintf(buffer, buffer_size, "%g", vj_as_double(value));
    } else if (vj_is_string(value)) {
        VjString const* s = vj_as_string(value);
        written = snprintf(buffer, buffer_size, "%.*s", s ? (int)s->length : 0, s ? s->chars : "");
    } else if (vj_is_array(value)) {
        VjArray const* arr = vj_as_array(value);
        written = snprintf(buffer, buffer_size, "[Array(%zu)]", arr ? arr->count : 0);
    } else if ((value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
        uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
        if (tag == VJ_TAG_FUNCTION) {
            VjFunction const* fn =
                native_pointer_from_bits<VjFunction>(value.bits & VJ_PAYLOAD_MASK);
            if (fn && fn->name) {
                written = snprintf(buffer, buffer_size, "<fn %.*s>",
                                   (int)fn->name->length, fn->name->chars);
            } else {
                written = snprintf(buffer, buffer_size, "<fn>");
            }
        } else if (tag == VJ_TAG_CLOSURE) {
            VjClosure const* closure =
                native_pointer_from_bits<VjClosure>(value.bits & VJ_PAYLOAD_MASK);
            if (closure && closure->function && closure->function->name) {
                written = snprintf(buffer, buffer_size, "<closure %.*s>",
                                   (int)closure->function->name->length,
                                   closure->function->name->chars);
            } else {
                written = snprintf(buffer, buffer_size, "<closure>");
            }
        } else if (tag >= VJ_TAG_OBJECT) {
            VjObj const* obj = native_pointer_from_bits<VjObj>(value.bits & VJ_PAYLOAD_MASK);
            switch (obj ? obj->type : VJ_OBJ_OBJECT) {
                case VJ_OBJ_NATIVE:
                    written = snprintf(buffer, buffer_size, "<native fn>");
                    break;
                case VJ_OBJ_JSON:
                    written = snprintf(buffer, buffer_size, "<json>");
                    break;
                case VJ_OBJ_BYTES: {
                    auto const* bytes = reinterpret_cast<const VjBytes*>(obj);
                    written = snprintf(buffer, buffer_size, "<bytes %u>", bytes->length);
                    break;
                }
                case VJ_OBJ_FILE:
                    written = snprintf(buffer, buffer_size, "<file>");
                    break;
                default:
                    written = snprintf(buffer, buffer_size, "<object>");
                    break;
            }
        }
    }

    if (written < 0) {
        buffer[0] = '\0';
        return 0;
    }
    if (written == 0) {
        written = snprintf(buffer, buffer_size, "<unknown>");
        if (written < 0) {
            buffer[0] = '\0';
            return 0;
        }
    }
    return ((size_t)written >= buffer_size) ? (buffer_size - 1) : (size_t)written;
}

// NOLINTEND(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)

namespace vj::runtime {


size_t native_value_to_string_from_bits_impl(int64_t value_bits, char* buffer,
                                             size_t buffer_size) {
    VjValue value{};
    value.bits = static_cast<uint64_t>(value_bits);
    return native_value_to_string(value, buffer, buffer_size);
}

}  // namespace vj::runtime

#ifdef _WIN32
/* Windows-specific headers */
#include <windows.h>    /* DWORD, Sleep, MAX_PATH */
#include <direct.h>     /* _getcwd, _chdir, _mkdir */
/* Map POSIX names to their Windows underscore equivalents */
#ifndef getcwd
#define getcwd  _getcwd
#endif
#ifndef chdir
#define chdir   _chdir
#endif
#ifndef rmdir
#define rmdir   _rmdir
#endif
#ifndef mkdir
/* Windows mkdir takes 1 arg (no permission bits) */
#define mkdir(p, ...) _mkdir(p)
#endif
/* PATH_MAX shim (Windows uses MAX_PATH) */
#ifndef PATH_MAX
#define PATH_MAX MAX_PATH
#endif
/* S_ISREG / S_ISDIR may be absent from MSVC-style stat headers */
#ifndef S_ISREG
#define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
#endif
#ifndef S_ISDIR
#define S_ISDIR(m) (((m) & _S_IFMT) == _S_IFDIR)
#endif
#else
/* POSIX-only headers */
#include <dirent.h>     /* opendir, readdir, closedir */
#include <unistd.h>     /* getcwd, chdir, access, getpid, nanosleep */
#include <sys/time.h>   /* gettimeofday */
#endif

// This block is the native executable's C ABI surface. File-local helpers
// intentionally keep C linkage for compatibility with generated native code.
// NOLINTBEGIN(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)


static VjNativeString* make_native_string(const char* data, size_t len) {
    return vj::runtime::native_make_string_impl(data, len);
}

static VjNativeString* make_native_string_cstr(const char* s) {
    return vj::runtime::native_make_string_cstr_impl(s);
}

static bool native_value_bits_is_callable(int64_t value_bits) {
    VjValue const value = native_unpack_value_bits(value_bits);
    if ((value.bits & VJ_QNAN_TAG_MASK) != VJ_QNAN) {
        return false;
    }

    uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if (tag == VJ_TAG_FUNCTION || tag == VJ_TAG_CLOSURE) {
        return true;
    }

    if (tag != VJ_TAG_OBJECT) {
        return false;
    }

    if (native_dynamic_handle_registered(native_dynamic_object_handles(), value_bits)) {
        return false;
    }

    VjObj const* obj = native_pointer_from_bits<VjObj>(value.bits & VJ_PAYLOAD_MASK);
    return (obj != nullptr) && obj->type == VJ_OBJ_NATIVE;
}

struct NativeCallableValidationCacheEntry {
    const void* pointer = nullptr;
    bool valid = false;
};

// Native function addresses are immutable for the lifetime of an executable.
// Keep the platform-specific executable-region/symbol probe off the request
// dispatch hot path after the first observation. This cache is thread-local:
// native dispatch does not share validation state between request threads and
// therefore needs no lock on the steady-state path.
static thread_local NativeCallableValidationCacheEntry g_native_callable_validation_cache[16] = {};
static thread_local size_t g_native_callable_validation_cache_next = 0;

static bool native_cached_callable_validation(const void* pointer, bool* valid) {
    if (!pointer || !valid) return false;
    for (const auto& entry : g_native_callable_validation_cache) {
        if (entry.pointer == pointer) {
            *valid = entry.valid;
            return true;
        }
    }
    return false;
}

static void native_cache_callable_validation(const void* pointer, bool valid) {
    if (!pointer) return;
    g_native_callable_validation_cache[g_native_callable_validation_cache_next] = {
        pointer, valid};
    g_native_callable_validation_cache_next =
        (g_native_callable_validation_cache_next + 1) %
        (sizeof(g_native_callable_validation_cache) /
         sizeof(g_native_callable_validation_cache[0]));
}

// Native LLVM codegen stores first-class functions as bare code pointers in
// arrays and struct fields (ptr-to-int), not NaN-boxed VjValue tags.
static bool native_callable_bits_is_raw_native_pointer(int64_t bits) {
    if (bits == 0) {
        return false;
    }
    VjValue const value = native_unpack_value_bits(bits);
    if ((value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
        uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
        if (tag == VJ_TAG_INT) {
            void const* const payload = native_pointer_from_bits<void>(
                value.bits & VJ_PAYLOAD_MASK);
            if (native_closure_env_is(payload)) {
                native_cache_callable_validation(payload, true);
                return true;
            }
        }
        return false;
    }
    void const* pointer = native_pointer_from_bits<void>((uintptr_t)bits);
    // Closure environments are reclaimed and their addresses can be reused.
    // The executable-address cache is valid for immutable code pointers only;
    // consult the live closure registry before reusing a cached result so a
    // stale negative entry cannot turn a current closure into a JSON number.
    if (native_closure_env_is(pointer)) {
        native_cache_callable_validation(pointer, true);
        return true;
    }
    bool cached_valid = false;
    if (native_cached_callable_validation(pointer, &cached_valid)) {
        return cached_valid;
    }
    if (vj::utils::vj_dylib_address_is_symbol_impl(pointer)) {
        native_cache_callable_validation(pointer, true);
        return true;
    }
#ifdef __linux__
    // `dladdr` may not expose symbols from a non-PIE main executable even
    // though the address is a valid VJ function pointer. Validate that case
    // against the process executable mappings while still rejecting integer
    // handles and arbitrary data addresses.
    FILE* maps = fopen("/proc/self/maps", "r");
    if (!maps) return false;
    char line[512];
    uintptr_t address = (uintptr_t)pointer;
    while (fgets(line, sizeof(line), maps)) {
        unsigned long long start = 0;
        unsigned long long end = 0;
        char permissions[5] = {};
        if (sscanf(line, "%llx-%llx %4s", &start, &end, permissions) == 3 &&
            permissions[2] == 'x' && address >= (uintptr_t)start &&
            address < (uintptr_t)end) {
            fclose(maps);
            native_cache_callable_validation(pointer, true);
            return true;
        }
    }
    fclose(maps);
    native_cache_callable_validation(pointer, false);
#endif
#ifdef __APPLE__
    // The Mach VM SDK exposes these through several transitive headers on the
    // supported SDKs; clang-tidy cannot consistently attribute that ownership.
    // NOLINTBEGIN(misc-include-cleaner)
    // `dladdr` can omit the symbol address for functions in a statically
    // linked main executable. Ask the Mach VM whether the pointer belongs to
    // an executable region before accepting it as a raw VJ callable.
    mach_vm_address_t region = mach_vm_trunc_page((mach_vm_address_t)pointer);
    mach_vm_size_t region_size = 0;
    vm_region_basic_info_data_64_t region_info{};
    mach_msg_type_number_t region_info_count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t region_object = MACH_PORT_NULL;
    kern_return_t const region_result = mach_vm_region(
        mach_task_self(), &region, &region_size, VM_REGION_BASIC_INFO_64,
        reinterpret_cast<vm_region_info_t>(&region_info), &region_info_count, &region_object);
    bool const valid = region_result == KERN_SUCCESS &&
                       (region_info.protection & VM_PROT_EXECUTE) != 0 &&
                       (mach_vm_address_t)(uintptr_t)pointer >= region &&
                       (mach_vm_address_t)(uintptr_t)pointer < region + region_size;
    native_cache_callable_validation(pointer, valid);
    return valid;
    // NOLINTEND(misc-include-cleaner)
#endif
    return false;
}

static bool native_callable_bits_acceptable(int64_t bits) {
    if (bits == 0) {
        return false;
    }
    if (native_value_bits_is_callable(bits)) {
        return true;
    }
    return native_callable_bits_is_raw_native_pointer(bits);
}

static void* native_callable_bits_to_target(int64_t bits) {
    if (bits == 0) {
        return nullptr;
    }

    VjValue const value = native_unpack_value_bits(bits);
    if ((value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
        uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
        if (tag == VJ_TAG_FUNCTION || tag == VJ_TAG_CLOSURE) {
            return native_pointer_from_bits<void>(value.bits & VJ_PAYLOAD_MASK);
        }
        if (tag == VJ_TAG_OBJECT) {
            VjObj* obj = native_pointer_from_bits<VjObj>(value.bits & VJ_PAYLOAD_MASK);
            if (obj && obj->type == VJ_OBJ_NATIVE) {
                return ((VjNative*)obj)->function;
            }
        }
        return nullptr;
    }

    return native_pointer_from_bits<void>((uintptr_t)bits);
}

// va_arg advances the traversal state; the va_list parameter must remain
// mutable for the C variadic ABI.
// NOLINTNEXTLINE(readability-non-const-parameter)
static bool native_dispatch_collect_and_invoke(void* callable, int64_t arg_count,
                                               const char* source_name, va_list args_list);
static bool native_lookup_dispatch_signature(const char* name, int64_t* param_count,
                                             bool* is_variadic, uint64_t* encoded_signature);
namespace vj::runtime {
static int64_t native_dynamic_scalar_mismatch(void* callable, const int64_t* arguments,
                                             int64_t count);
}
static bool native_dispatch_scalar_arguments_valid(void* callable, const int64_t* arguments,
                                                    int64_t count, const char* source_name);

static int64_t native_closure_call_values(void* callable, int64_t user_arg_count,
                                          const int64_t* user_args,
                                          bool user_args_are_packed);

struct NativeDispatchSymbolCacheEntry {
    void* callable = nullptr;
    const char* symbol = "";
};

struct NativeDispatchSignatureCacheEntry {
    void* callable = nullptr;
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    bool found = false;
};

// Most Express routes repeatedly invoke the same handler shape on an owner
// thread. Keep a monomorphic entry in front of the bounded signature cache so
// the common call does not rescan the cache or rediscover the symbol name.
// This is an execution-cache optimization only; all validation and signature
// checks still happen on a miss.
struct NativeDispatchHotEntry {
    void* callable = nullptr;
    const char* symbol = "";
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    bool found = false;
};

struct NativeHandlerAbiV1CacheEntry {
    void* callable = nullptr;
    bool eligible = false;
};

inline constexpr size_t kNativeHandlerAbiV1CacheCapacity = 8;

static thread_local NativeDispatchSymbolCacheEntry g_native_dispatch_symbol_cache[32] = {};
static thread_local size_t g_native_dispatch_symbol_cache_next = 0;
static thread_local NativeDispatchSignatureCacheEntry g_native_dispatch_signature_cache[32] = {};
static thread_local size_t g_native_dispatch_signature_cache_next = 0;
// Keep independent monomorphic entries for the two fixed-arity call sites.
// Express requests commonly invoke a three-argument middleware and then a
// two-argument route handler; sharing one slot makes those calls evict each
// other on every request and turns the hot cache into a miss cache.
static thread_local NativeDispatchHotEntry g_native_dispatch_fn2_hot_entry = {};
static thread_local NativeDispatchHotEntry g_native_dispatch_fn3_hot_entry = {};
// Async route wrappers return a Promise/value rather than void. Keep their
// monomorphic signature metadata separate from the ordinary two-argument
// handler entry so a route wrapper does not evict the synchronous handler
// target from the fixed-arity cache.
static thread_local NativeDispatchHotEntry g_native_dispatch_fn2_value_hot_entry = {};
static thread_local NativeHandlerAbiV1CacheEntry
    g_native_handler_abi_v1_cache[kNativeHandlerAbiV1CacheCapacity] = {};
static thread_local size_t g_native_handler_abi_v1_cache_next = 0;

static void native_dispatch_refresh_generation() {
    static thread_local uint64_t generation = 0;
    uint64_t const current = vj::runtime::native_dispatch_table_generation_impl();
    if (current == generation) return;
    for (auto& entry : g_native_dispatch_signature_cache) entry = {};
    for (auto& entry : g_native_dispatch_symbol_cache) entry = {};
    for (auto& entry : g_native_handler_abi_v1_cache) entry = {};
    g_native_dispatch_fn2_hot_entry = {};
    g_native_dispatch_fn3_hot_entry = {};
    g_native_dispatch_fn2_value_hot_entry = {};
    generation = current;
}

static bool native_handler_abi_v1_signature_matches(int64_t param_count, bool is_variadic,
                                                    uint64_t encoded_signature) {
    if (is_variadic || param_count != VJ_NATIVE_HANDLER_ABI_V1_ARGUMENT_COUNT) {
        return false;
    }
    uint64_t const first_category = (encoded_signature >> 8) & 0x7U;
    uint64_t const second_category = (encoded_signature >> 11) & 0x7U;
    uint64_t const return_category = (encoded_signature >> 60) & 0x7U;
    return first_category == VJ_NATIVE_HANDLER_ABI_V1_AGGREGATE_CATEGORY &&
           second_category == VJ_NATIVE_HANDLER_ABI_V1_AGGREGATE_CATEGORY &&
           return_category == VJ_NATIVE_HANDLER_ABI_V1_VOID_CATEGORY;
}

static bool native_http_frame_handler_abi_v2_signature_matches(
    int64_t param_count, bool is_variadic, uint64_t encoded_signature) {
    if (is_variadic || param_count != 2) {
        return false;
    }
    uint64_t const first_category = (encoded_signature >> 8) & 0x7U;
    uint64_t const second_category = (encoded_signature >> 11) & 0x7U;
    uint64_t const return_category = (encoded_signature >> 60) & 0x7U;
    return first_category == 6U && second_category == 6U && return_category == 5U;
}

static const char* native_dispatch_callable_symbol(void* callable) {
    native_dispatch_refresh_generation();
    if (!callable) {
        return "";
    }
    for (const auto& entry : g_native_dispatch_symbol_cache) {
        if (entry.callable == callable) {
            return entry.symbol;
        }
    }
    const char* symbol = vj::utils::vj_dylib_address_symbol_impl(callable);
    const char* normalized = (!symbol || !symbol[0]) ? "" : (symbol[0] == '_' ? symbol + 1 : symbol);
    g_native_dispatch_symbol_cache[g_native_dispatch_symbol_cache_next] = {callable, normalized};
    g_native_dispatch_symbol_cache_next =
        (g_native_dispatch_symbol_cache_next + 1) %
        (sizeof(g_native_dispatch_symbol_cache) / sizeof(g_native_dispatch_symbol_cache[0]));
    return normalized;
}

static bool native_lookup_dispatch_signature_cached(void* callable, const char* name,
                                                    int64_t* param_count, bool* is_variadic,
                                                    uint64_t* encoded_signature) {
    if (!callable || !param_count || !is_variadic) return false;
    native_dispatch_refresh_generation();
    for (const auto& entry : g_native_dispatch_signature_cache) {
        if (entry.callable == callable) {
            *param_count = entry.param_count;
            *is_variadic = entry.is_variadic;
            if (encoded_signature) *encoded_signature = entry.encoded_signature;
            return entry.found;
        }
    }
    NativeDispatchSignatureCacheEntry entry;
    entry.callable = callable;
    entry.found = vj::runtime::native_dispatch_lookup_target_signature_impl(
        callable, &entry.encoded_signature);
    if (entry.found) {
        entry.param_count = static_cast<int64_t>(entry.encoded_signature & 0xffU);
        entry.is_variadic = ((entry.encoded_signature >> 63) & 1U) != 0;
    } else {
        entry.found = native_lookup_dispatch_signature(name, &entry.param_count,
                                                       &entry.is_variadic, &entry.encoded_signature);
    }
    g_native_dispatch_signature_cache[g_native_dispatch_signature_cache_next] = entry;
    g_native_dispatch_signature_cache_next =
        (g_native_dispatch_signature_cache_next + 1) %
        (sizeof(g_native_dispatch_signature_cache) /
         sizeof(g_native_dispatch_signature_cache[0]));
    *param_count = entry.param_count;
    *is_variadic = entry.is_variadic;
    if (encoded_signature) *encoded_signature = entry.encoded_signature;
    return entry.found;
}

static bool native_dispatch_word_is_boxed_int(uint64_t word) {
    VjValue const value = native_unpack_value_bits((int64_t)word);
    return vj_is_int(value) || vj_is_bool(value);
}

static bool native_dispatch_word_is_boxed_string(uint64_t word) {
    VjValue const value = native_unpack_value_bits((int64_t)word);
    return vj_is_string(value);
}

static bool native_dispatch_word_is_tagged_callable(uint64_t word) {
    VjValue const value = native_unpack_value_bits((int64_t)word);
    if ((value.bits & VJ_QNAN_TAG_MASK) != VJ_QNAN) {
        return false;
    }
    uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    return tag == VJ_TAG_FUNCTION || tag == VJ_TAG_CLOSURE;
}

static uint64_t native_dispatch_word_normalize_pointer(uint64_t word) {
    // First-class native callables are represented as VJ native objects, while
    // ordinary functions/closures use their own NaN-box tags.  Both forms
    // must lower to the bare code pointer when the generated LLVM ABI expects
    // a function pointer.  Leaving a native-object value boxed here feeds the
    // NaN payload to the callee as an address and can fail before the first
    // middleware instruction executes.
    VjValue const value = native_unpack_value_bits(static_cast<int64_t>(word));
    if ((value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
        uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
        // `any` parameters use the pointer ABI in generated native callbacks.
        // A VJ string crossing that boundary is still NaN-boxed; pass the
        // native string object expected by the callee instead of the tagged
        // bits, which would be dereferenced as an invalid pointer.
        if (tag == VJ_TAG_STRING) {
            return (uint64_t)(uintptr_t)vj_unbox_string_value((int64_t)word);
        }
    }
    if (!native_dispatch_word_is_tagged_callable(word) &&
        !native_callable_bits_acceptable(static_cast<int64_t>(word))) {
        return word;
    }
    return (uint64_t)(uintptr_t)native_callable_bits_to_target((int64_t)word);
}

static bool native_dispatch_varargs(void* callable, int64_t arg_count, va_list args_list) {
    if (native_closure_env_is(callable)) {
        if (arg_count < 0) {
            return false;
        }
        std::vector<int64_t> args;
        try {
            args.resize(static_cast<size_t>(arg_count));
        } catch (const std::bad_alloc&) {
            return false;
        }
        for (int64_t i = 0; i < arg_count; i++) {
            args[static_cast<size_t>(i)] = static_cast<int64_t>(va_arg(args_list, uint64_t));
        }
        if (!native_dispatch_scalar_arguments_valid(callable, args.data(), arg_count, "")) {
            return false;
        }
        (void)native_closure_call_values(callable, arg_count, args.data(), false);
        return true;
    }

    return native_dispatch_collect_and_invoke(
        callable, arg_count, native_dispatch_callable_symbol(callable), args_list);
}

static bool native_string_equals(const VjNativeString* a, const VjNativeString* b) {
    return vj_string_equals(a, b);
}

static VjNativeString* native_string_clone(const VjNativeString* s) {
    return vj::runtime::native_clone_string_impl(s);
}

struct NativeDispatchFailureRecord {
    bool has_failure;
    int64_t code;
    int64_t line;
    VjNativeString* kind;
    VjNativeString* code_name;
    VjNativeString* message;
    VjNativeString* file;
};

static NativeDispatchFailureRecord g_native_dispatch_failure = {};

static void native_dispatch_failure_clear_state(void) {
    vj_heap_free(g_native_dispatch_failure.kind);
    vj_heap_free(g_native_dispatch_failure.code_name);
    vj_heap_free(g_native_dispatch_failure.message);
    vj_heap_free(g_native_dispatch_failure.file);
    g_native_dispatch_failure.has_failure = false;
    g_native_dispatch_failure.code = 0;
    g_native_dispatch_failure.line = 0;
    g_native_dispatch_failure.kind = nullptr;
    g_native_dispatch_failure.code_name = nullptr;
    g_native_dispatch_failure.message = nullptr;
    g_native_dispatch_failure.file = nullptr;
}

static void native_dispatch_failure_set(const char* kind, int64_t code, const char* code_name,
                                        const char* message, const char* file, int64_t line) {
    native_dispatch_failure_clear_state();
    g_native_dispatch_failure.has_failure = true;
    g_native_dispatch_failure.code = code;
    g_native_dispatch_failure.line = line;
    g_native_dispatch_failure.kind = make_native_string_cstr(kind ? kind : "");
    g_native_dispatch_failure.code_name = make_native_string_cstr(code_name ? code_name : "");
    g_native_dispatch_failure.message = make_native_string_cstr(message ? message : "");
    g_native_dispatch_failure.file = make_native_string_cstr(file ? file : "");
}

static void native_dispatch_failure_set_handler_exception(const char* source_name) {
    int64_t exception_code = VJ_EXCEPTION_RUNTIME_ERROR;
    char message[256] = "Native handler raised an exception";
    int64_t const exception_array = g_native_exception_array;
    if (exception_array != 0 && vj_array_len(exception_array) >= 2) {
        VjValue const type_value = native_unpack_value_bits(vj_array_get_at(exception_array, 0));
        if (vj_is_int(type_value)) exception_code = vj_as_int(type_value);
        VjValue const payload = native_unpack_value_bits(vj_array_get_at(exception_array, 1));
        if (vj_is_string(payload)) {
            VjString const* const text = vj_as_string(payload);
            if (text && text->length > 0) {
                size_t const length = std::min(static_cast<size_t>(text->length),
                                               sizeof(message) - 1);
                memcpy(message, text->chars, length);
                message[length] = '\0';
            }
        }
    }
    native_dispatch_failure_set("handler_error", exception_code, "HANDLER_EXCEPTION", message,
                                source_name ? source_name : "", 0);
}

using NativeDispatchBoundaryCall = bool (*)(void*);

static bool native_dispatch_invoke_with_exception_boundary(
    NativeDispatchBoundaryCall call, void* context, const char* source_name) {
    if (!call) return false;
    jmp_buf jump_buffer;
    vj_native_try_push(&jump_buffer);
    // NOLINTNEXTLINE(cert-err52-cpp): native VJ exceptions use the runtime's
    // established setjmp/longjmp ABI and are converted at this dispatch boundary.
    int const resumed = setjmp(jump_buffer);
    if (resumed != 0) {
        native_dispatch_failure_set_handler_exception(source_name);
        vj_native_clear_exception();
        vj_native_try_pop();
        return false;
    }
    bool const result = call(context);
    vj_native_try_pop();
    return result;
}

struct NativeFn2DirectBoundaryContext {
    void* target;
    uintptr_t first;
    uintptr_t second;
};

static bool native_invoke_fn2_direct_boundary(void* opaque) {
    auto* const context = static_cast<NativeFn2DirectBoundaryContext*>(opaque);
    using DirectHandler = void (*)(uintptr_t, uintptr_t);
    reinterpret_cast<DirectHandler>(context->target)(context->first, context->second);
    return true;
}

struct NativeFn3DirectBoundaryContext {
    void* target;
    uintptr_t first;
    uintptr_t second;
    uintptr_t third;
};

static bool native_invoke_fn3_direct_boundary(void* opaque) {
    auto* const context = static_cast<NativeFn3DirectBoundaryContext*>(opaque);
    using DirectMiddleware = void (*)(uintptr_t, uintptr_t, uintptr_t);
    reinterpret_cast<DirectMiddleware>(context->target)(context->first, context->second,
                                                        context->third);
    return true;
}

struct NativeFrameHandlerBoundaryContext {
    vj::runtime::VjHttpRequestFrame* request;
    vj::runtime::VjHttpResponseSink* response;
    void* target;
};

static bool native_invoke_frame_handler_boundary(void* opaque) {
    auto* const context = static_cast<NativeFrameHandlerBoundaryContext*>(opaque);
    using HttpFrameHandler = void (*)(vj::runtime::VjHttpRequestFrame*,
                                      vj::runtime::VjHttpResponseSink*);
    reinterpret_cast<HttpFrameHandler>(context->target)(context->request, context->response);
    return true;
}

struct NativeFrameMiddlewareBoundaryContext {
    vj::runtime::VjHttpRequestFrame* request;
    vj::runtime::VjHttpResponseSink* response;
    void* target;
    uint64_t decision = static_cast<uint64_t>(
        vj::runtime::VjHttpMiddlewareDecision::invalid);
};

static bool native_invoke_frame_middleware_boundary(void* opaque) {
    auto* const context = static_cast<NativeFrameMiddlewareBoundaryContext*>(opaque);
    using HttpFrameMiddleware = uint64_t (*)(vj::runtime::VjHttpRequestFrame*,
                                             vj::runtime::VjHttpResponseSink*);
    context->decision = reinterpret_cast<HttpFrameMiddleware>(context->target)(
        context->request, context->response);
    return true;
}

static bool native_dispatch_scalar_arguments_valid(void* callable, const int64_t* arguments,
                                                    int64_t count, const char* source_name) {
    const int64_t mismatch = vj::runtime::native_dynamic_scalar_mismatch(callable, arguments, count);
    if (mismatch == -1) return true;
    char message[128];
    if (mismatch >= 0) {
        snprintf(message, sizeof(message),
                 "Dynamic argument %lld does not satisfy the declared parameter type",
                 static_cast<long long>(mismatch + 1));
    } else {
        snprintf(message, sizeof(message), "Invalid or conflicting native callable contract");
    }
    // These dispatch APIs report status and diagnostics, unlike any-return
    // calls. Keep rejection local, including when the caller owns a vector.
    native_dispatch_failure_set("type_error", VJ_EXCEPTION_TYPE_ERROR,
                                "DISPATCH_ARGUMENT_TYPE_MISMATCH", message,
                                source_name ? source_name : "", 0);
    return false;
}

// ============================================================================
// System / Reflection / Conversion
// ============================================================================

static bool native_coerce_float_array_elements(VjValue value, size_t array_depth) {
    if (array_depth == 0) {
        return vj_is_double(value) && std::isfinite(vj_as_double(value));
    }
    if (!vj_is_array(value)) return false;
    VjArray* array = vj_as_array(value);
    if (array == nullptr) return false;
    for (size_t index = 0; index < array->count; ++index) {
        VjValue element = array->elements[index];
        if (array_depth == 1 && vj_is_int(element)) {
            array->elements[index] = vj_value_double(static_cast<double>(vj_as_int(element)));
        } else if (!native_coerce_float_array_elements(element, array_depth - 1)) {
            return false;
        }
    }
    return true;
}

static int64_t native_box_owned_string(VjNativeString* value) {
    int64_t const boxed = vj_box_string_value(value);
    vj_heap_free(value);
    return boxed;
}

// ============================================================================
// Dynamic Array Functions
// Arrays are heap-allocated structs referenced by int64_t (cast from pointer).
// ============================================================================

struct VjDynArray {
    uint32_t magic;
    int64_t  len;
    int64_t  cap;
    int64_t* data;
    NativeDynamicValueOwnership* ownership;
    void* storage;
};

struct NativeTypedArrayRow {
    uint32_t type_id = 0;
    size_t field_offset = 0;
    size_t field_count = 0;
};

struct NativeTypedRowLayout {
    uint32_t type_id = 0;
    size_t field_count = 0;
    size_t element_count = 0;
    size_t fields_end = 0;
    size_t strings_end = 0;
    bool valid = true;

    void invalidate() {
        valid = false;
    }

    void record(uint32_t row_type_id, size_t row_offset, size_t row_field_count) {
        if (!valid || row_offset > SIZE_MAX - row_field_count) {
            valid = false;
            return;
        }
        if (element_count == 0) {
            type_id = row_type_id;
            field_count = row_field_count;
        } else if (type_id != row_type_id || field_count != row_field_count ||
                   fields_end != row_offset || strings_end != row_offset) {
            valid = false;
            return;
        }
        ++element_count;
        fields_end = row_offset + row_field_count;
        strings_end = row_offset + row_field_count;
    }
};

struct NativeTypedStringView {
    VjNativeString* owner = nullptr;
    size_t byte_offset = SIZE_MAX;
    size_t length = 0;
};

static void native_release_typed_string_view(NativeTypedStringView* view) {
    if (!view) return;
    if (view->owner) vj_heap_free(view->owner);
    *view = NativeTypedStringView{};
}

struct NativeJsonTypedFieldPlan {
    const char* name = nullptr;
    size_t name_length = 0;
    size_t field_index = 0;
    bool string_type = false;
};

struct NativeJsonTypedShapeCacheSlot {
    uint32_t type_id = 0;
    uint64_t metadata_generation = 0;
    std::vector<NativeJsonTypedFieldPlan> fields;
};

static constexpr size_t kNativeJsonTypedShapeCacheSize = 16;

struct NativeDbTypedRowPlanCacheSlot {
    uint32_t requested_type_id = 0;
    uint32_t resolved_type_id = 0;
    uint64_t metadata_generation = 0;
    std::vector<int64_t> field_specs;
    bool valid = false;
};

static constexpr size_t kNativeDbTypedRowPlanCacheSize = 8;

struct NativeDynamicArrayStorage {
    // A typed database-row array starts with only layout metadata and raw
    // string sidecars. Generic value slots and row descriptors are allocated
    // lazily when an operation crosses back into the general dynamic-array
    // ABI.
    bool typed_db_only = false;
    // A proven response-only database array can serialize each cursor row
    // directly into this request-local JSON buffer. This removes the raw
    // field and view sidecars from the producer/consumer hand-off while
    // preserving the database result's borrowed-view lifetime.
    bool typed_db_row_stream_active = false;
    uint32_t typed_db_row_stream_type_id = 0;
    size_t typed_db_row_stream_field_count = 0;
    std::vector<int64_t> typed_db_row_stream_specs;
    std::string typed_db_row_stream_bytes;
    size_t typed_capacity = 0;
    std::vector<int64_t> data;
    std::vector<NativeDynamicValueOwnership> ownership;
    std::vector<NativeTypedArrayRow> typed_rows;
    std::vector<int64_t> typed_fields;
    std::vector<NativeTypedStringView> typed_native_strings;
    std::vector<char> typed_string_bytes;
    std::vector<NativeDynamicValueOwnership> typed_field_ownership;
    NativeTypedRowLayout typed_row_layout;
    // Compact database arrays maintain the exact JSON object-byte total while
    // rows are appended. This avoids rescanning every raw field solely to
    // reserve the response writer's final capacity.
    size_t typed_json_row_bytes = 0;
    bool typed_json_size_valid = false;
    mutable std::array<NativeJsonTypedShapeCacheSlot, kNativeJsonTypedShapeCacheSize>
        typed_json_shape_cache;
    mutable std::array<NativeDbTypedRowPlanCacheSlot, kNativeDbTypedRowPlanCacheSize>
        typed_db_row_plan_cache;

    void reset_for_request_reuse() {
        for (NativeDynamicValueOwnership& value : ownership) {
            native_release_json_dynamic_value(&value);
        }
        if (!typed_db_only) {
            for (NativeDynamicValueOwnership& value : typed_field_ownership) {
                native_release_json_dynamic_value(&value);
            }
            for (NativeTypedStringView& value : typed_native_strings) {
                native_release_typed_string_view(&value);
            }
        } else {
            // Compact database rows store bytes in typed_string_bytes and
            // every view is non-owning by construction. No per-view release
            // scan is needed before the storage returns to the request pool.
            // Promotion flips typed_db_only before any typed field can own a
            // string, so promoted arrays use the branch above.
            vj::runtime::native_json_profile_note_typed_db_compact_sidecar_fast_reset();
        }
        std::fill(data.begin(), data.end(), static_cast<int64_t>(vj_value_null().bits));
        std::fill(ownership.begin(), ownership.end(), NativeDynamicValueOwnership{});
        if (typed_db_only) {
            typed_rows.clear();
        } else {
            std::fill(typed_rows.begin(), typed_rows.end(), NativeTypedArrayRow{});
        }
        // These vectors contain active packed fields, not array-capacity
        // slots. Clear their logical length while retaining capacity so a
        // recycled request starts at offset zero without reallocating.
        typed_fields.clear();
        typed_native_strings.clear();
        typed_string_bytes.clear();
        typed_field_ownership.clear();
        typed_row_layout = NativeTypedRowLayout{};
        typed_json_row_bytes = 0;
        typed_json_size_valid = typed_db_only;
        typed_db_row_stream_active = false;
        typed_db_row_stream_type_id = 0;
        typed_db_row_stream_field_count = 0;
        typed_db_row_stream_specs.clear();
        typed_db_row_stream_bytes.clear();
    }

    ~NativeDynamicArrayStorage() {
        for (NativeDynamicValueOwnership& value : ownership) {
            native_release_json_dynamic_value(&value);
        }
        for (NativeDynamicValueOwnership& value : typed_field_ownership) {
            native_release_json_dynamic_value(&value);
        }
        for (NativeTypedStringView& value : typed_native_strings) {
            native_release_typed_string_view(&value);
        }
    }
};

struct NativeTypedStringData {
    const char* chars = nullptr;
    size_t length = 0;
};

static NativeTypedStringData native_typed_string_data(
    const NativeDynamicArrayStorage* storage, size_t index) {
    if (!storage || index >= storage->typed_native_strings.size()) return {};
    NativeTypedStringView const& view = storage->typed_native_strings[index];
    if (view.owner) {
        return {view.owner->chars, static_cast<size_t>(view.owner->length)};
    }
    if (view.byte_offset > storage->typed_string_bytes.size() ||
        view.length > storage->typed_string_bytes.size() - view.byte_offset) {
        return {};
    }
    if (view.length == 0) return {"", 0};
    return {storage->typed_string_bytes.data() + view.byte_offset, view.length};
}

static NativeDynamicArrayStorage* native_dynamic_array_storage(VjDynArray* array) {
    return static_cast<NativeDynamicArrayStorage*>(array->storage);
}

namespace vj::runtime {
static bool native_json_size_add(size_t* total, size_t amount);
static bool native_json_measure_typed_row(const NativeDynamicArrayStorage* storage,
                                          const NativeTypedArrayRow& row,
                                          const VjTypeInfo* type, size_t* measured);
}  // namespace vj::runtime

static NativeDynamicArrayStorage const* native_dynamic_array_storage(const VjDynArray* array) {
    return static_cast<NativeDynamicArrayStorage const*>(array->storage);
}

static void sync_native_dynamic_array_views(VjDynArray* array) {
    NativeDynamicArrayStorage* storage = native_dynamic_array_storage(array);
    array->data = storage->typed_db_only ? nullptr : storage->data.data();
    array->ownership = storage->typed_db_only ? nullptr : storage->ownership.data();
    array->cap = static_cast<int64_t>(storage->typed_db_only
                                          ? storage->typed_capacity
                                          : storage->data.size());
}

static size_t native_dynamic_array_capacity(const NativeDynamicArrayStorage* storage) {
    if (!storage) return 0;
    return storage->typed_db_only ? storage->typed_capacity : storage->data.size();
}

static bool native_typed_array_row_at(const VjDynArray* array, size_t index,
                                      NativeTypedArrayRow* row) {
    if (!array || !row || array->len < 0 || index >= static_cast<size_t>(array->len)) {
        return false;
    }
    NativeDynamicArrayStorage const* const storage = native_dynamic_array_storage(array);
    if (!storage) return false;
    if (!storage->typed_db_only) {
        if (index >= storage->typed_rows.size()) return false;
        *row = storage->typed_rows[index];
        return true;
    }
    NativeTypedRowLayout const& layout = storage->typed_row_layout;
    if (!layout.valid || layout.element_count != static_cast<size_t>(array->len) ||
        layout.type_id == 0 || layout.field_count == 0 ||
        index > SIZE_MAX / layout.field_count) {
        return false;
    }
    size_t const offset = index * layout.field_count;
    if (offset > storage->typed_native_strings.size() ||
        layout.field_count > storage->typed_native_strings.size() - offset) {
        return false;
    }
    *row = {layout.type_id, offset, layout.field_count};
    return true;
}

static bool native_materialize_typed_array_row(VjDynArray* array, size_t index);

static bool native_promote_typed_db_array(VjDynArray* array) {
    if (!array) return false;
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    if (!storage || !storage->typed_db_only) return true;
    // Stream arrays have no reconstructible row sidecars. Their only valid
    // consumer is the response terminal proven by the compiler; a generic
    // operation must fail instead of silently changing the published data.
    if (storage->typed_db_row_stream_active) return false;
    size_t const capacity = native_dynamic_array_capacity(storage);
    size_t const row_count = array->len < 0 ? 0 : static_cast<size_t>(array->len);
    if (capacity < row_count) return false;
    if (row_count > 0 && storage->typed_rows.empty()) {
        NativeTypedRowLayout const& layout = storage->typed_row_layout;
        if (!layout.valid || layout.element_count != row_count || layout.type_id == 0 ||
            layout.field_count == 0 || row_count > SIZE_MAX / layout.field_count ||
            layout.strings_end != row_count * layout.field_count ||
            storage->typed_native_strings.size() != layout.strings_end) {
            return false;
        }
    }
    if (capacity > SIZE_MAX / sizeof(int64_t) ||
        capacity > SIZE_MAX / sizeof(NativeDynamicValueOwnership) ||
        !vj::runtime::l5_native_allocation_permitted_impl()) {
        return false;
    }
    size_t const field_slot_count = storage->typed_native_strings.size();
    if (field_slot_count > SIZE_MAX / sizeof(int64_t)) return false;
    try {
        storage->data.resize(capacity, static_cast<int64_t>(vj_value_null().bits));
        storage->ownership.resize(capacity);
        storage->typed_fields.resize(field_slot_count,
                                     static_cast<int64_t>(vj_value_null().bits));
        if (storage->typed_rows.empty()) {
            storage->typed_rows.resize(capacity);
            for (size_t index = 0; index < row_count; ++index) {
                NativeTypedArrayRow row{};
                if (!native_typed_array_row_at(array, index, &row)) return false;
                storage->typed_rows[index] = row;
            }
        } else if (storage->typed_rows.size() < capacity) {
            storage->typed_rows.resize(capacity);
        }
    } catch (const std::bad_alloc&) {
        return false;
    }
    storage->typed_capacity = capacity;
    storage->typed_db_only = false;
    storage->typed_json_size_valid = false;
    sync_native_dynamic_array_views(array);
    vj::runtime::native_json_profile_note_typed_db_compact_array_promotion();
    return true;
}

// A typed database row has two raw field-sidecar vectors. Database rows keep
// all columns in the storage-owned raw-string sidecar, so the managed-value
// ownership sidecar is intentionally allocated only when a later operation
// needs generic typed-field storage. The array capacity is already the
// producer's upper bound for rows, so propagate that bound once before the
// first row instead of growing either raw sidecar during every append. The
// byte sidecar remains demand-sized because database string lengths are not
// known until the cursor is read.
static void native_reserve_typed_db_row_sidecars(NativeDynamicArrayStorage* storage,
                                                  const VjDynArray* array,
                                                  size_t field_count) {
    if (!storage || !array || array->cap <= 0 || field_count == 0) return;
    size_t const capacity = static_cast<size_t>(array->cap);
    if (capacity > SIZE_MAX / field_count) return;
    size_t const target = capacity * field_count;
    bool const needs_field_reserve = !storage->typed_db_only &&
                                     storage->typed_fields.capacity() < target;
    bool const needs_reserve = needs_field_reserve ||
                               storage->typed_native_strings.capacity() < target;
    if (!needs_reserve || !vj::runtime::l5_native_allocation_permitted_impl()) return;
    try {
        if (needs_field_reserve) storage->typed_fields.reserve(target);
        storage->typed_native_strings.reserve(target);
    } catch (const std::bad_alloc&) {
        // The append path remains authoritative if speculative capacity
        // reservation cannot be completed.
        return;
    }
    if ((storage->typed_db_only || storage->typed_fields.capacity() >= target) &&
        storage->typed_native_strings.capacity() >= target) {
        vj::runtime::native_json_profile_note_typed_row_sidecar_reserve();
    }
}

static bool native_materialize_typed_array_row(VjDynArray* array, size_t index) {
    if (!array || index >= static_cast<size_t>(array->len)) return false;
    if (!native_promote_typed_db_array(array)) return false;
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    if (!storage || index >= storage->typed_rows.size()) return false;
    storage->typed_json_size_valid = false;
    NativeTypedArrayRow& row = storage->typed_rows[index];
    if (row.type_id == 0) return true;
    storage->typed_row_layout.invalidate();
    if (row.field_offset > storage->typed_fields.size() ||
        row.field_count > storage->typed_fields.size() - row.field_offset ||
        row.field_offset + row.field_count > storage->typed_native_strings.size()) {
        return false;
    }
    for (size_t field = 0; field < row.field_count; ++field) {
        size_t const raw_index = row.field_offset + field;
        NativeTypedStringView& raw = storage->typed_native_strings[raw_index];
        if (!raw.owner && raw.byte_offset == SIZE_MAX) continue;
        NativeTypedStringData const raw_data = native_typed_string_data(storage, raw_index);
        VjNativeString* value = raw.owner;
        if (!value) {
            value = vj_string_from_bytes(raw_data.chars, static_cast<int64_t>(raw_data.length));
        }
        if (!value) return false;
        int64_t const boxed = vj::runtime::native_box_string_value_impl(value);
        vj_heap_free(value);
        if (!boxed) return false;
        raw = NativeTypedStringView{};
        storage->typed_fields[row.field_offset + field] = boxed;
    }
    int64_t const object = vj::runtime::native_rt_object_new_typed_init_fields_impl(
        static_cast<int64_t>(row.field_count), static_cast<int64_t>(row.type_id),
        storage->typed_fields.data() + row.field_offset);
    if (!object) return false;
    NativeDynamicValueOwnership replacement{};
    if (!native_retain_stored_json_dynamic_value(
            native_unpack_value_bits(object), &replacement,
            native_stored_value_is_root(static_cast<int64_t>(reinterpret_cast<uintptr_t>(array))))) {
        return false;
    }
    // The typed-row constructor returns the legacy raw object handle. Store a
    // real managed object value in the generic array slot; leaving the raw
    // pointer untagged makes the NaN-box classifier read it as a double after
    // an async await, so element casts lose the row's struct identity.
    array->data[index] = vj::runtime::native_box_any_value_bits_impl(object);
    native_release_json_dynamic_value(&array->ownership[index]);
    array->ownership[index] = replacement;
    if (row.field_offset <= storage->typed_field_ownership.size() &&
        row.field_count <= storage->typed_field_ownership.size() - row.field_offset) {
        for (size_t field = 0; field < row.field_count; ++field) {
            native_release_json_dynamic_value(
                &storage->typed_field_ownership[row.field_offset + field]);
        }
    }
    for (size_t field = 0; field < row.field_count; ++field) {
        storage->typed_fields[row.field_offset + field] =
            static_cast<int64_t>(vj_value_null().bits);
    }
    row = NativeTypedArrayRow{};
    return true;
}

#define VJ_DYN_ARRAY_MAGIC 0x564A4152u

static int64_t native_unwrap_handle_bits(int64_t h) {
    if (!h) return 0;
    VjValue const value = native_unpack_value_bits(h);
    if ((value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
        if (vj_is_obj(value)) {
            return (int64_t)(value.bits & VJ_PAYLOAD_MASK);
        }
        return vj_is_int(value) ? vj_as_int(value) : 0;
    }
    return h;
}

static VjDynArray* arr_ptr(int64_t h) {
    int64_t const raw = native_unwrap_handle_bits(h);
    if (!raw) return nullptr;
    uintptr_t const raw_pointer = static_cast<uintptr_t>(raw);
    for (const NativeDynamicHandleCacheEntry& entry : g_native_dynamic_array_cache) {
        if (entry.raw != raw_pointer || !entry.object) continue;
        VjDynArray* const array = static_cast<VjDynArray*>(entry.object);
        if (array->magic == VJ_DYN_ARRAY_MAGIC) return array;
    }
    if (!native_dynamic_handle_registered(native_dynamic_array_handles(), raw)) return nullptr;
    VjDynArray* arr = native_pointer_from_bits<VjDynArray>((uintptr_t)raw);
    if (!arr || arr->magic != VJ_DYN_ARRAY_MAGIC) return nullptr;
    g_native_dynamic_array_cache[g_native_dynamic_array_cache_next] = {raw_pointer, arr};
    g_native_dynamic_array_cache_next =
        (g_native_dynamic_array_cache_next + 1) %
        (sizeof(g_native_dynamic_array_cache) / sizeof(g_native_dynamic_array_cache[0]));
    return arr;
}

// Compiler-proven response fields carry the raw array pointer in value_bits.
// Keep this boundary separate from arr_ptr(): the direct path must not consult
// the request/process handle registry, while the magic and compact-storage
// checks still reject stale or non-typed values before any array access.
static VjDynArray* native_direct_typed_array_from_bits(int64_t value_bits) {
    int64_t const raw = native_unwrap_handle_bits(value_bits);
    if (!raw) return nullptr;
    VjDynArray* const array = native_pointer_from_bits<VjDynArray>(
        static_cast<uintptr_t>(raw));
    if (!array || array->magic != VJ_DYN_ARRAY_MAGIC) return nullptr;
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    return storage && storage->typed_db_only ? array : nullptr;
}

// Compiler-proven response fields may carry a raw request-local array pointer
// instead of a tagged handle. Only compact typed arrays and immutable empty
// general arrays qualify for this ABI. A non-empty general array must retain
// the registry-validated path because its element graph can change through
// the ordinary dynamic-array operations.
static VjDynArray* native_direct_response_array_from_bits(int64_t value_bits) {
    int64_t const raw = native_unwrap_handle_bits(value_bits);
    if (!raw) return nullptr;
    VjDynArray* const array = native_pointer_from_bits<VjDynArray>(
        static_cast<uintptr_t>(raw));
    if (!array || array->magic != VJ_DYN_ARRAY_MAGIC) return nullptr;
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    if (!storage) return nullptr;
    if (storage->typed_db_only) return array;
    return array->len == 0 ? array : nullptr;
}

static VjArray* native_vj_array_from_bits(int64_t bits) {
    VjValue const value = native_unpack_value_bits(bits);
    return vj_is_array(value) ? vj_as_array(value) : nullptr;
}

struct VjNativeIterator {
    uint32_t magic;
    int64_t collection;
    NativeDynamicValueOwnership collection_ownership;
    const VjNativeString* string_collection;
    int64_t index;
    int64_t count;
    bool is_string;
    bool exhausted;
};

#define VJ_NATIVE_ITERATOR_MAGIC 0x564A4954u

static VjNativeIterator* native_iterator_from_handle(int64_t handle) {
    if (!handle || (uint64_t)handle < 4096ULL) {
        return nullptr;
    }
    VjNativeIterator* candidate = native_pointer_from_bits<VjNativeIterator>((uintptr_t)handle);
    bool registered = false;
    for (VjNativeIterator const* iterator : native_iterators()) {
        if (iterator == candidate) {
            registered = true;
            break;
        }
    }
    if (!registered) return nullptr;
    VjNativeIterator* iterator = candidate;
    return iterator && iterator->magic == VJ_NATIVE_ITERATOR_MAGIC ? iterator : nullptr;
}

static bool native_value_equals_bits_with_context(int64_t lhs_bits, int64_t rhs_bits,
                                                  NativeEqualityContext* context) {
    if (native_dynamic_handle_registered(native_dynamic_object_handles(), lhs_bits) ||
        native_dynamic_handle_registered(native_dynamic_object_handles(), rhs_bits)) {
        return native_dynamic_object_equals_with_context(lhs_bits, rhs_bits, context);
    }
    VjDynArray const* left_legacy = arr_ptr(lhs_bits);
    VjDynArray const* right_legacy = arr_ptr(rhs_bits);
    if (left_legacy || right_legacy) {
        if (!left_legacy || !right_legacy || left_legacy->len != right_legacy->len) {
            return false;
        }
        if (native_equality_pair_active(context, lhs_bits, rhs_bits)) {
            return true;
        }
        context->active.push_back({lhs_bits, rhs_bits});
        bool equal = true;
        for (int64_t i = 0; i < left_legacy->len; i++) {
            if (!native_materialize_typed_array_row(
                    const_cast<VjDynArray*>(left_legacy), static_cast<size_t>(i)) ||
                !native_materialize_typed_array_row(
                    const_cast<VjDynArray*>(right_legacy), static_cast<size_t>(i))) {
                equal = false;
                break;
            }
            if (!native_value_equals_bits_with_context(left_legacy->data[i], right_legacy->data[i],
                                                      context)) {
                equal = false;
                break;
            }
        }
        context->active.pop_back();
        return equal;
    }
    return native_value_equals_with_context(native_unpack_value_bits(lhs_bits),
                                           native_unpack_value_bits(rhs_bits), context);
}

static bool native_value_equals_bits(int64_t lhs_bits, int64_t rhs_bits) {
    NativeEqualityContext context;
    return native_value_equals_bits_with_context(lhs_bits, rhs_bits, &context);
}

// ============================================================================
// Dynamic Object/Struct Functions
// Objects are heap-allocated structs referenced by int64_t handle.
// Field storage is int64_t to match compiled runtime value ABI.
// ============================================================================

static void native_retain_object_field_value(int64_t value) {
    void* callable = native_callable_storage_pointer(value);
    if (native_closure_env_is(callable)) {
        vj_closure_retain(callable);
    }
}

struct VjDynObject {
    uint32_t magic;
    uint32_t type_id;
    int64_t field_count;
    int64_t capacity;
    int64_t* fields;
    char** field_names;
    uint32_t* field_name_hashes;
    int64_t* field_name_lengths;
    NativeDynamicValueOwnership* field_ownership;
    void* storage;
    VjNativeLazyFieldLoader lazy_loader;
    VjNativeLazyFieldLengthLoader lazy_length_loader;
    VjNativeLazyHeaderLoader lazy_header_loader;
    VjNativeLazyQueryLoader lazy_query_loader;
    VjNativeLazyObjectDestroyer lazy_destroyer;
    void* lazy_context;
    uint8_t* lazy_loaded;
    uint8_t execution_frame_kind;
    uint64_t shape_version;
    uint8_t field_cache_next;

    struct FieldCacheEntry {
        uint64_t shape_version = 0;
        uint32_t hash = 0;
        int64_t length = -1;
        int64_t index = -1;
    } field_cache[4];
};

struct NativeDynamicObjectStorage {
    static constexpr size_t kHttpRequestFrameSlots = 19;
    bool fixed_request_frame = false;
    bool http_request_frame_shape_initialized = false;
    std::array<int64_t, kHttpRequestFrameSlots> fixed_fields{};
    std::array<NativeDynamicValueOwnership, kHttpRequestFrameSlots> fixed_ownership{};
    std::array<uint8_t, kHttpRequestFrameSlots> fixed_lazy_loaded{};
    std::vector<int64_t> fields;
    std::vector<char*> field_names;
    std::vector<uint8_t> field_name_owned;
    std::vector<uint32_t> field_name_hashes;
    std::vector<int64_t> field_name_lengths;
    std::vector<NativeDynamicValueOwnership> field_ownership;
    std::vector<uint8_t> lazy_loaded;
    uint32_t cached_typed_shape_id = 0;

    void reset_for_request_reuse(bool preserve_typed_shape = false) {
        NativeDynamicValueOwnership* const ownership_begin = fixed_request_frame
            ? fixed_ownership.data()
            : field_ownership.data();
        size_t const ownership_count = fixed_request_frame
            ? fixed_ownership.size()
            : field_ownership.size();
        for (size_t index = 0; index < ownership_count; ++index) {
            native_release_json_dynamic_value(&ownership_begin[index]);
        }
        if (!fixed_request_frame) {
            for (size_t index = 0; index < field_names.size(); ++index) {
                if (index < field_name_owned.size() && field_name_owned[index]) {
                    vj_heap_free(field_names[index]);
                }
            }
        }
        fixed_fields.fill(static_cast<int64_t>(vj_value_null().bits));
        fixed_ownership.fill(NativeDynamicValueOwnership{});
        fixed_lazy_loaded.fill(0);
        std::fill(fields.begin(), fields.end(), static_cast<int64_t>(vj_value_null().bits));
        if (!fixed_request_frame && !preserve_typed_shape) {
            std::fill(field_names.begin(), field_names.end(), nullptr);
            std::fill(field_name_owned.begin(), field_name_owned.end(), 0);
            std::fill(field_name_hashes.begin(), field_name_hashes.end(), 0);
            std::fill(field_name_lengths.begin(), field_name_lengths.end(), -1);
            cached_typed_shape_id = 0;
        }
        std::fill(field_ownership.begin(), field_ownership.end(), NativeDynamicValueOwnership{});
        std::fill(lazy_loaded.begin(), lazy_loaded.end(), 0);
    }

    ~NativeDynamicObjectStorage() {
        auto release_value = [](NativeDynamicValueOwnership& value) {
            native_release_json_dynamic_value(&value);
        };
        if (fixed_request_frame) {
            for (NativeDynamicValueOwnership& value : fixed_ownership) release_value(value);
        } else {
            for (NativeDynamicValueOwnership& value : field_ownership) release_value(value);
        }
        for (size_t index = 0; index < field_names.size(); ++index) {
            if (index < field_name_owned.size() && field_name_owned[index]) {
                vj_heap_free(field_names[index]);
            }
        }
    }
};

static NativeDynamicObjectStorage* native_dynamic_object_storage(VjDynObject* object) {
    return static_cast<NativeDynamicObjectStorage*>(object->storage);
}

static void sync_native_dynamic_object_views(VjDynObject* object) {
    NativeDynamicObjectStorage* storage = native_dynamic_object_storage(object);
    object->fields = storage->fixed_request_frame ? storage->fixed_fields.data()
                                                  : storage->fields.data();
    object->field_names = storage->field_names.data();
    object->field_name_hashes = storage->field_name_hashes.data();
    object->field_name_lengths = storage->field_name_lengths.data();
    object->field_ownership = storage->fixed_request_frame ? storage->fixed_ownership.data()
                                                           : storage->field_ownership.data();
    object->lazy_loaded = storage->fixed_request_frame ? storage->fixed_lazy_loaded.data()
                                                       : storage->lazy_loaded.data();
    object->capacity = storage->fixed_request_frame
                           ? static_cast<int64_t>(NativeDynamicObjectStorage::kHttpRequestFrameSlots)
                           : static_cast<int64_t>(storage->fields.size());
}

static bool native_materialize_lazy_field(VjDynObject* object, int64_t field_index) {
    if (!object || !object->lazy_loader || field_index < 0 ||
        field_index >= object->field_count || !object->lazy_loaded ||
        object->lazy_loaded[field_index] != 0) {
        return object != nullptr;
    }
    object->lazy_loaded[field_index] = 1;
    int64_t const value = object->lazy_loader(object->lazy_context, field_index);
    NativeDynamicValueOwnership& ownership = object->field_ownership[field_index];
    native_release_json_dynamic_value(&ownership);
    // Fixed request frames keep their slots in the inline array exposed by
    // object->fields; the dynamic vector is intentionally empty for that
    // representation. Writing through storage->fields corrupts the frame
    // owner and makes the first lazy field access undefined.
    object->fields[field_index] = value;
    (void)native_retain_stored_json_dynamic_value(
        native_unpack_value_bits(value), &ownership, native_stored_value_is_root(
            static_cast<int64_t>(reinterpret_cast<uintptr_t>(object))));
    sync_native_dynamic_object_views(object);
    return true;
}

static void native_retain_frame_field_value(int64_t value) {
    // The active request scope owns the frame and synchronous values
    // materialized from it. Borrowing those values avoids registering a second
    // process-wide root on every field read. Store, async, and other escape
    // boundaries retain values when they actually leave the request scope.
    if (g_native_request_scope_frames.empty()) {
        native_retain_object_field_value(value);
    }
}

static void native_destroy_lazy_object_context(VjDynObject* object) {
    if (!object || !object->lazy_destroyer) return;
    VjNativeLazyObjectDestroyer const destroyer = object->lazy_destroyer;
    void* const context = object->lazy_context;
    object->lazy_loader = nullptr;
    object->lazy_length_loader = nullptr;
    object->lazy_header_loader = nullptr;
    object->lazy_query_loader = nullptr;
    object->lazy_destroyer = nullptr;
    object->lazy_context = nullptr;
    destroyer(context);
}

// A native HTTP request has a strict ownership boundary: non-escaping dynamic
// arrays and objects become unreachable together at request end. Keep a small,
// per-thread nursery of those fully released allocations so the next request
// can reuse their backing vectors without sharing them across workers. Escaped
// values are promoted to the process registry before this point and therefore
// cannot enter this pool.
class NativeRequestAllocationPool {
public:
    static constexpr size_t kMaxArrayEntries = 32;
    static constexpr size_t kMaxObjectEntries = 32;
    static constexpr size_t kMaxArrayCapacity = 256;
    static constexpr size_t kMaxObjectCapacity = 64;

    struct ArrayPair {
        VjDynArray* array = nullptr;
        NativeDynamicArrayStorage* storage = nullptr;
    };

    struct ObjectPair {
        VjDynObject* object = nullptr;
        NativeDynamicObjectStorage* storage = nullptr;
        bool fixed_request_frame = false;
    };

    ~NativeRequestAllocationPool() {
        for (size_t index = 0; index < array_count_; ++index) {
            delete arrays_[index].storage;
            delete arrays_[index].array;
        }
        for (size_t index = 0; index < object_count_; ++index) {
            delete objects_[index].storage;
            delete objects_[index].object;
        }
    }

    ArrayPair take_array(size_t required_capacity, bool typed_db_only) {
        size_t selected = array_count_;
        for (size_t index = 0; index < array_count_; ++index) {
            NativeDynamicArrayStorage const* const storage = arrays_[index].storage;
            size_t const capacity = native_dynamic_array_capacity(storage);
            if (storage->typed_db_only == typed_db_only && capacity >= required_capacity) {
                selected = index;
                break;
            }
        }
        if (selected == array_count_) return {};
        ArrayPair pair = arrays_[selected];
        arrays_[selected] = arrays_[array_count_ - 1];
        arrays_[array_count_ - 1] = {};
        --array_count_;
        return pair;
    }

    ObjectPair take_object(size_t required_capacity, bool fixed_request_frame) {
        size_t selected = object_count_;
        for (size_t index = 0; index < object_count_; ++index) {
            ObjectPair const& candidate = objects_[index];
            size_t const capacity = candidate.fixed_request_frame
                ? NativeDynamicObjectStorage::kHttpRequestFrameSlots
                : candidate.storage->fields.size();
            if (candidate.fixed_request_frame == fixed_request_frame && capacity >= required_capacity) {
                selected = index;
                break;
            }
        }
        if (selected == object_count_) return {};
        ObjectPair pair = objects_[selected];
        objects_[selected] = objects_[object_count_ - 1];
        objects_[object_count_ - 1] = {};
        --object_count_;
        return pair;
    }

    bool recycle_array(VjDynArray* array, NativeDynamicArrayStorage* storage) {
        size_t const capacity = native_dynamic_array_capacity(storage);
        if (!array || !storage || array_count_ == kMaxArrayEntries ||
            capacity > kMaxArrayCapacity) {
            return false;
        }
        storage->reset_for_request_reuse();
        *array = {};
        arrays_[array_count_++] = {array, storage};
        return true;
    }

    bool recycle_object(VjDynObject* object, NativeDynamicObjectStorage* storage) {
        if (!object || !storage || object_count_ == kMaxObjectEntries) return false;
        bool const fixed_request_frame = storage->fixed_request_frame;
        size_t const capacity = fixed_request_frame
            ? NativeDynamicObjectStorage::kHttpRequestFrameSlots
            : storage->fields.size();
        if (capacity > kMaxObjectCapacity) return false;
        storage->reset_for_request_reuse(
            object->type_id != 0 && storage->cached_typed_shape_id == object->type_id);
        *object = {};
        objects_[object_count_++] = {object, storage, fixed_request_frame};
        return true;
    }

private:
    std::array<ArrayPair, kMaxArrayEntries> arrays_{};
    std::array<ObjectPair, kMaxObjectEntries> objects_{};
    size_t array_count_ = 0;
    size_t object_count_ = 0;
};

static thread_local NativeRequestAllocationPool g_native_request_allocation_pool;

static uint32_t native_dynamic_name_hash(const char* data, size_t length) {
    uint32_t hash = 2166136261u;
    for (size_t index = 0; index < length; ++index) {
        hash ^= static_cast<uint8_t>(data[index]);
        hash *= 16777619u;
    }
    return hash;
}

#define VJ_DYN_OBJECT_MAGIC 0x564A4F42u

static VjDynObject* obj_ptr(int64_t h) {
    int64_t const raw = native_unwrap_handle_bits(h);
    if (!raw) return nullptr;
    uintptr_t const raw_pointer = static_cast<uintptr_t>(raw);
    for (const NativeDynamicHandleCacheEntry& entry : g_native_dynamic_object_cache) {
        if (entry.raw != raw_pointer || !entry.object) continue;
        VjDynObject* const object = static_cast<VjDynObject*>(entry.object);
        if (object->magic == VJ_DYN_OBJECT_MAGIC) return object;
    }
    if (!native_dynamic_handle_registered(native_dynamic_object_handles(), raw)) return nullptr;
    VjDynObject* obj = native_pointer_from_bits<VjDynObject>((uintptr_t)raw);
    if (!obj || obj->magic != VJ_DYN_OBJECT_MAGIC) return nullptr;
    g_native_dynamic_object_cache[g_native_dynamic_object_cache_next] = {raw_pointer, obj};
    g_native_dynamic_object_cache_next =
        (g_native_dynamic_object_cache_next + 1) %
        (sizeof(g_native_dynamic_object_cache) / sizeof(g_native_dynamic_object_cache[0]));
    return obj;
}

namespace vj::runtime {

bool native_runtime_dynamic_object_shape_impl(int64_t value_bits,
                                               uint32_t* shape_id,
                                               uint32_t* type_id,
                                               uint32_t* field_count) {
    if (!shape_id || !type_id || !field_count) return false;
    *shape_id = 0;
    *type_id = 0;
    *field_count = 0;
    VjDynObject* const object = ::obj_ptr(value_bits);
    if (!object || object->field_count < 0 || object->shape_version == 0 ||
        object->shape_version > UINT32_MAX ||
        static_cast<uint64_t>(object->field_count) > UINT32_MAX) {
        return false;
    }
    *shape_id = static_cast<uint32_t>(object->shape_version);
    *type_id = object->type_id;
    *field_count = static_cast<uint32_t>(object->field_count);
    return true;
}

}  // namespace vj::runtime

static void native_runtime_register_feedback_provider(void) {
    static VjRuntimeFeedbackShapeProviderInstaller const install =
        reinterpret_cast<VjRuntimeFeedbackShapeProviderInstaller>(
            vj::utils::vj_dylib_default_sym_impl(
                "vj_runtime_feedback_set_dynamic_object_shape_provider"));
    if (install) install(&vj::runtime::native_runtime_dynamic_object_shape_impl);
}

static void native_runtime_record_feedback_allocation(uint64_t slots) {
    static VjRuntimeFeedbackNativeAllocation const record =
        reinterpret_cast<VjRuntimeFeedbackNativeAllocation>(
            vj::utils::vj_dylib_default_sym_impl(
                "vj_runtime_feedback_record_native_allocation"));
    if (record) record(slots);
}

static bool native_dynamic_object_equals_with_context(int64_t lhs_bits, int64_t rhs_bits,
                                                      NativeEqualityContext* context) {
    VjDynObject const* left = obj_ptr(lhs_bits);
    VjDynObject const* right = obj_ptr(rhs_bits);
    if (!left || !right || left->type_id != right->type_id ||
        left->field_count != right->field_count) {
        return false;
    }
    if (native_equality_pair_active(context, lhs_bits, rhs_bits)) {
        return true;
    }

    context->active.push_back({lhs_bits, rhs_bits});
    bool equal = true;
    std::vector<bool> matched_right_fields(static_cast<size_t>(right->field_count), false);
    for (int64_t i = 0; i < left->field_count && equal; ++i) {
        int64_t right_index = -1;
        if (left->field_names && left->field_names[i]) {
            for (int64_t j = 0; j < right->field_count; ++j) {
                if (matched_right_fields[static_cast<size_t>(j)]) continue;
                if (right->field_names && right->field_names[j] &&
                    strcmp(left->field_names[i], right->field_names[j]) == 0) {
                    right_index = j;
                    break;
                }
            }
        } else if (i < right->field_count &&
                   ((right->field_names == nullptr) || (right->field_names[i] == nullptr)) &&
                   !matched_right_fields[static_cast<size_t>(i)]) {
            right_index = i;
        }
        if (right_index < 0 ||
            !native_value_equals_bits_with_context(left->fields[i], right->fields[right_index],
                                                   context)) {
            equal = false;
        } else {
            matched_right_fields[static_cast<size_t>(right_index)] = true;
        }
    }
    context->active.pop_back();
    return equal;
}

struct NativeDynamicValueWalkContext {
    std::vector<const void*> active_arrays;
    std::vector<const void*> active_objects;
    std::vector<void*> retained_closures;
    std::vector<VjNativeInterface*> retained_interfaces;
    std::vector<int64_t> aggregate_values;
    std::vector<VjObj*> request_boxed_objects;
    bool collect_aggregates = false;
};

static void native_record_aggregate(NativeDynamicValueWalkContext& context,
                                     int64_t value_bits) {
    if (!context.collect_aggregates) return;
    for (int64_t const existing : context.aggregate_values) {
        if (existing == value_bits) return;
    }
    context.aggregate_values.push_back(value_bits);
}

static void native_record_request_boxed_object(NativeDynamicValueWalkContext& context,
                                                VjObj* object) {
    if (!context.collect_aggregates || !object ||
        !g_native_request_boxed_object_handles.contains(
            reinterpret_cast<uintptr_t>(object))) {
        return;
    }
    if (std::ranges::find(context.request_boxed_objects, object) ==
        context.request_boxed_objects.end()) {
        context.request_boxed_objects.push_back(object);
    }
}

static bool native_dynamic_value_walk_active(const std::vector<const void*>& values,
                                             const void* value) {
    return std::ranges::any_of(values, [value](const void* active) { return active == value; });
}

static VjNativeInterface* native_interface_from_bits(int64_t value_bits) {
    VjNativeInterface const* candidate =
        native_pointer_from_bits<VjNativeInterface>((uintptr_t)value_bits);
    for (VjNativeInterface* interface_value : native_interfaces()) {
        if (interface_value == candidate) return interface_value;
    }
    return nullptr;
}

static void native_interface_retain(VjNativeInterface* interface_value) {
    if (!interface_value) return;
    ++interface_value->refs;
    std::lock_guard<std::mutex> const guard(native_stored_value_roots_lock());
    ++g_native_interface_value_roots;
}

static void native_walk_dynamic_value(VjValue value, bool retain, // NOLINT(readability-function-size): dynamic value traversal preserves one complete ownership walk.
                                      NativeDynamicValueWalkContext& context) {
    int64_t const bits = (int64_t)value.bits;
    VjNativeInterface* interface_value = native_interface_from_bits(bits);
    if (interface_value) {
        if (retain) {
            native_interface_retain(interface_value);
            context.retained_interfaces.push_back(interface_value);
        }
        return;
    }
    void* callable = native_callable_storage_pointer(bits);
    if (native_closure_env_is(callable)) {
        if (retain) {
            vj_closure_retain(callable);
            context.retained_closures.push_back(callable);
        } else if (!context.collect_aggregates) {
            vj_closure_release(callable);
        }
        return;
    }

    if (vj_is_obj(value)) {
        native_record_request_boxed_object(
            context, native_pointer_from_bits<VjObj>(value.bits & VJ_PAYLOAD_MASK));
    }

    NativeDynamicHandleKind const dynamic_kind = native_dynamic_handle_kind(bits);
    if (dynamic_kind == NativeDynamicHandleKind::array ||
        dynamic_kind == NativeDynamicHandleKind::object) {
        uint64_t raw = (uint64_t)bits;
        if ((raw & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
            uint64_t const tag = (raw & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
            if (tag == VJ_TAG_OBJECT || tag == VJ_TAG_ARRAY || tag == VJ_TAG_INT) {
                raw &= VJ_PAYLOAD_MASK;
            }
        }
        if (dynamic_kind == NativeDynamicHandleKind::array) {
            native_record_aggregate(context, bits);
            VjDynArray* array = native_pointer_from_bits<VjDynArray>((uintptr_t)raw);
            if (array && array->magic == VJ_DYN_ARRAY_MAGIC &&
                !native_dynamic_value_walk_active(context.active_arrays, array)) {
                context.active_arrays.push_back(array);
                for (int64_t i = 0; i < array->len; ++i) {
                    NativeDynamicArrayStorage const* const storage =
                        native_dynamic_array_storage(array);
                    NativeTypedArrayRow row_value{};
                    NativeTypedArrayRow const* const row =
                        native_typed_array_row_at(array, static_cast<size_t>(i), &row_value)
                            ? &row_value : nullptr;
                    if (!row && storage && storage->typed_db_only) continue;
                    if (row && row->type_id != 0) {
                        if (row->field_offset <= storage->typed_fields.size() &&
                            row->field_count <= storage->typed_fields.size() - row->field_offset) {
                            for (size_t field = 0; field < row->field_count; ++field) {
                                native_walk_dynamic_value(
                                    native_unpack_value_bits(
                                        storage->typed_fields[row->field_offset + field]),
                                    retain, context);
                            }
                        } else if (storage->typed_db_only &&
                                   row->field_offset <= storage->typed_native_strings.size() &&
                                   row->field_count <=
                                       storage->typed_native_strings.size() - row->field_offset) {
                            // Raw database strings are owned by the byte sidecar and
                            // contain no dynamic values that need graph traversal.
                        } else {
                            native_walk_dynamic_value(native_unpack_value_bits(array->data[i]),
                                                      retain, context);
                        }
                    } else {
                        native_walk_dynamic_value(native_unpack_value_bits(array->data[i]),
                                                  retain, context);
                    }
                }
                context.active_arrays.pop_back();
            }
            return;
        }
        native_record_aggregate(context, bits);
        VjDynObject* object = native_pointer_from_bits<VjDynObject>((uintptr_t)raw);
        if (object && object->magic == VJ_DYN_OBJECT_MAGIC &&
            !native_dynamic_value_walk_active(context.active_objects, object)) {
            context.active_objects.push_back(object);
            for (int64_t i = 0; i < object->field_count; ++i) {
                native_walk_dynamic_value(native_unpack_value_bits(object->fields[i]), retain,
                                          context);
            }
            context.active_objects.pop_back();
        }
        return;
    }

    if (vj_is_array(value)) {
        native_record_aggregate(context, bits);
        VjArray* array = vj_as_array(value);
        if (!array || native_dynamic_value_walk_active(context.active_arrays, array)) {
            return;
        }
        context.active_arrays.push_back(array);
        for (size_t i = 0; i < array->count; ++i) {
            native_walk_dynamic_value(array->elements[i], retain, context);
        }
        context.active_arrays.pop_back();
        return;
    }

    if (vj_is_int(value)) {
        if (vj_is_obj(value)) native_record_aggregate(context, bits);
        return;
    }

    if (vj_is_json(value)) {
        native_record_aggregate(context, bits);
        VjJsonObject* wrapper = vj_as_json(value);
        if (!wrapper || native_dynamic_value_walk_active(context.active_objects, wrapper)) {
            return;
        }
        context.active_objects.push_back(wrapper);
        for (size_t i = 0; i < wrapper->dynamic_count; ++i) {
            native_walk_dynamic_value(wrapper->dynamic_values[i], retain, context);
        }
        context.active_objects.pop_back();
        return;
    }

}

static void native_release_json_dynamic_value(NativeDynamicValueOwnership* ownership) {
    if (!ownership) return;
    if (ownership->runtime_root) {
        std::lock_guard<std::mutex> const guard(native_stored_value_roots_lock());
        if (ownership->interface_root) {
            if (g_native_interface_value_roots > 0) --g_native_interface_value_roots;
        }
        if (!ownership->inherited_runtime_root) {
            for (size_t i = native_stored_value_root_handles().size(); i > 0; --i) {
                if (native_stored_value_root_handles()[i - 1] !=
                    ownership->runtime_root_value_bits) {
                    continue;
                }
                native_stored_value_root_handles().erase(
                    native_stored_value_root_handles().begin() +
                        static_cast<std::vector<int64_t>::difference_type>(i - 1));
                break;
            }
            if (g_native_stored_value_roots > 0) {
                --g_native_stored_value_roots;
            }
        }
        for (size_t i = 0; i < ownership->runtime_root_value_count; ++i) {
            auto it = native_stored_value_root_counts().find(
                ownership->runtime_root_values[i]);
            if (it == native_stored_value_root_counts().end()) continue;
            if (it->second > 0) --it->second;
            if (it->second == 0) native_stored_value_root_counts().erase(it);
        }
        vj_heap_free(ownership->runtime_root_values);
        ownership->runtime_root = false;
        ownership->inherited_runtime_root = false;
        ownership->interface_root = false;
        ownership->runtime_root_value_bits = 0;
        ownership->runtime_root_values = nullptr;
        ownership->runtime_root_value_count = 0;
    }
    for (size_t i = 0; i < ownership->count; ++i) {
        vj_closure_release(ownership->closures[i]);
    }
    vj_heap_free(ownership->closures);
    ownership->count = 0;
    ownership->closures = nullptr;
    for (size_t i = 0; i < ownership->interface_count; ++i) {
        vj_native_interface_release(ownership->interfaces[i]);
    }
    vj_heap_free(ownership->interfaces);
    ownership->interface_count = 0;
    ownership->interfaces = nullptr;
}

static bool native_retain_json_dynamic_value(VjValue value,
                                             NativeDynamicValueOwnership* ownership,
                                             std::vector<int64_t>* aggregate_values,
                                             std::vector<VjObj*>* request_boxed_objects) {
    if (!ownership) return false;
    ownership->count = 0;
    ownership->closures = nullptr;
    ownership->interface_count = 0;
    ownership->interfaces = nullptr;
    ownership->runtime_root = false;
    ownership->inherited_runtime_root = false;
    ownership->interface_root = false;
    ownership->runtime_root_value_bits = 0;
    ownership->runtime_root_values = nullptr;
    ownership->runtime_root_value_count = 0;
    NativeDynamicValueWalkContext context;
    context.collect_aggregates = aggregate_values != nullptr;
    native_walk_dynamic_value(value, true, context);
    if (!context.retained_closures.empty()) {
        ownership->closures = (void**)vj_heap_alloc(
            context.retained_closures.size() * sizeof(void*));
        if (!ownership->closures) {
            for (void* closure : context.retained_closures) vj_closure_release(closure);
            for (VjNativeInterface* interface_value : context.retained_interfaces) {
                vj_native_interface_release(interface_value);
            }
            return false;
        }
        memcpy(reinterpret_cast<void*>(ownership->closures),
               reinterpret_cast<const void*>(context.retained_closures.data()),
               context.retained_closures.size() * sizeof(void*));
        ownership->count = context.retained_closures.size();
    }
    if (!context.retained_interfaces.empty()) {
        ownership->interfaces = (VjNativeInterface**)vj_heap_alloc(
            context.retained_interfaces.size() * sizeof(VjNativeInterface*));
        if (!ownership->interfaces) {
            for (VjNativeInterface* interface_value : context.retained_interfaces) {
                vj_native_interface_release(interface_value);
            }
            vj_heap_free(ownership->closures);
            ownership->closures = nullptr;
            ownership->count = 0;
            for (void* closure : context.retained_closures) vj_closure_release(closure);
            return false;
        }
        memcpy(reinterpret_cast<void*>(ownership->interfaces),
               reinterpret_cast<const void*>(context.retained_interfaces.data()),
               context.retained_interfaces.size() * sizeof(VjNativeInterface*));
        ownership->interface_count = context.retained_interfaces.size();
    }
    if (aggregate_values) {
        *aggregate_values = std::move(context.aggregate_values);
    }
    if (request_boxed_objects) {
        *request_boxed_objects = std::move(context.request_boxed_objects);
    }
    return true;
}

static bool native_retain_stored_json_dynamic_value(
    VjValue value, NativeDynamicValueOwnership* ownership, bool parent_stored_root,
    bool force_runtime_root, bool interface_root) {
    // A request-local aggregate can stay in the worker-local registry while
    // it is only reachable from the current request. Promote it exactly at
    // the escape boundary; persistent roots continue to use the global index.
    if (parent_stored_root || force_runtime_root || interface_root) {
        (void)native_promote_request_dynamic_handle(native_pack_value_bits(value));
        if (vj_is_obj(value)) {
            (void)native_promote_request_boxed_object(
                native_pointer_from_bits<VjObj>(value.bits & VJ_PAYLOAD_MASK));
        }
    }
    // Primitive values and boxed strings have no nested runtime ownership to
    // retain.  Object-field construction is a hot path (Express creates a
    // Request with many scalar fields); walking the dynamic graph and taking
    // root-index locks for these values only adds work and cannot change the
    // ownership result.  Keep aggregate-like values on the full path below,
    // including integer-encoded dynamic handles.
    if (ownership && !interface_root && !force_runtime_root) {
        bool requires_walk = true;
        int64_t const bits = static_cast<int64_t>(value.bits);
        // Raw native handles share the IEEE-double bit space. Resolve their
        // registered ownership before taking the primitive fast path.
        bool const native_owned = vj_is_double(value) &&
            (native_closure_env_is(native_callable_storage_pointer(bits)) ||
             native_interface_from_bits(bits) != nullptr ||
             native_dynamic_handle_kind(bits) != NativeDynamicHandleKind::none);
        if (native_owned) {
            requires_walk = true;
        } else if (vj_is_string(value) || vj_is_double(value) || vj_is_bool(value) ||
            vj_is_null(value)) {
            requires_walk = false;
        } else if (vj_is_int(value)) {
            requires_walk = native_dynamic_handle_registered(
                native_dynamic_array_handles(), (int64_t)value.bits) ||
                native_dynamic_handle_registered(native_dynamic_object_handles(),
                                                 (int64_t)value.bits);
        }
        if (!requires_walk) {
            *ownership = NativeDynamicValueOwnership{};
            return true;
        }

    }
    std::vector<int64_t> aggregate_values;
    std::vector<VjObj*> request_boxed_objects;
    if (!native_retain_json_dynamic_value(
            value, ownership, &aggregate_values, &request_boxed_objects)) {
        return false;
    }
    if (parent_stored_root || force_runtime_root || interface_root) {
        for (int64_t const aggregate_bits : aggregate_values) {
            (void)native_promote_request_dynamic_handle(aggregate_bits);
        }
        for (VjObj* const object : request_boxed_objects) {
            (void)native_promote_request_boxed_object(object);
            int64_t const object_bits = native_pack_value_bits(vj_value_obj(object));
            if (std::ranges::find(aggregate_values, object_bits) == aggregate_values.end()) {
                aggregate_values.push_back(object_bits);
            }
        }
    }
    const int64_t value_bits = (int64_t)value.bits;
    const bool returned_root = native_returned_value_is_registered(value_bits);
    const bool argument_root = native_argument_value_is_registered(value_bits);
    const bool stored_root = native_stored_value_is_root(value_bits);
    if (interface_root) {
        const size_t aggregate_count = aggregate_values.size();
        int64_t* root_values = nullptr;
        if (aggregate_count != 0) {
            root_values = (int64_t*)vj_heap_alloc(aggregate_count * sizeof(int64_t));
            if (!root_values) {
                native_release_json_dynamic_value(ownership);
                return false;
            }
            memcpy(root_values, aggregate_values.data(),
                   aggregate_count * sizeof(int64_t));
        }
        std::lock_guard<std::mutex> const guard(native_stored_value_roots_lock());
        ++g_native_interface_value_roots;
        ++g_native_stored_value_roots;
        native_stored_value_root_handles().push_back(value_bits);
        for (size_t i = 0; i < aggregate_count; ++i) {
            ++native_stored_value_root_counts()[root_values[i]];
        }
        ownership->runtime_root = true;
        ownership->interface_root = true;
        ownership->runtime_root_value_bits = value_bits;
        ownership->runtime_root_values = root_values;
        ownership->runtime_root_value_count = aggregate_count;
        return true;
    }
    if (force_runtime_root || parent_stored_root || returned_root || argument_root || stored_root) {
        const size_t aggregate_count = aggregate_values.size();
        int64_t* root_values = nullptr;
        if (aggregate_count != 0) {
            root_values = (int64_t*)vj_heap_alloc(aggregate_count * sizeof(int64_t));
            if (!root_values) {
                native_release_json_dynamic_value(ownership);
                return false;
            }
            memcpy(root_values, aggregate_values.data(),
                   aggregate_count * sizeof(int64_t));
        }
        if (returned_root) native_transfer_returned_value_to_storage(value_bits);
        std::lock_guard<std::mutex> const guard(native_stored_value_roots_lock());
        // A rooted parent owns this edge even when the child is already
        // reachable through another edge. Making each shared child an
        // independent root would prevent collection after the parent dies.
        const bool inherited_root = parent_stored_root && !force_runtime_root;
        if (!inherited_root) {
            ++g_native_stored_value_roots;
            native_stored_value_root_handles().push_back(value_bits);
        }
        for (size_t i = 0; i < aggregate_count; ++i) {
            ++native_stored_value_root_counts()[root_values[i]];
        }
        ownership->runtime_root = true;
        ownership->inherited_runtime_root = inherited_root;
        ownership->runtime_root_value_bits = value_bits;
        ownership->runtime_root_values = root_values;
        ownership->runtime_root_value_count = aggregate_count;
    }
    return true;
}

static bool native_transfer_returned_value_to_storage(int64_t value_bits) {
    NativeDynamicValueOwnership ownership{};
    bool found = false;
    {
        std::lock_guard<std::mutex> const guard(native_returned_value_roots_lock());
        for (size_t i = native_returned_value_roots().size(); i > 0; --i) {
            NativeReturnedValueRoot const& root = native_returned_value_roots()[i - 1];
            if (root.value_bits != value_bits) continue;
            ownership = root.ownership;
            native_returned_value_roots().erase(
                native_returned_value_roots().begin() +
                static_cast<std::vector<NativeReturnedValueRoot>::difference_type>(i - 1));
            found = true;
            break;
        }
    }
    if (!found) return false;
    native_release_json_dynamic_value(&ownership);
    return true;
}

static void native_track_returned_value(int64_t value_bits) {
    // A native request scope already owns synchronous aggregate temporaries.
    // Promoting every aggregate returned across an ordinary in-request VJ
    // call turns a local value into a global stored root, which defeats
    // request-local reclamation and is the opposite of a young-generation
    // allocation boundary. Persistent field storage and async registration
    // still promote at their actual escape boundaries below.
    if (!g_native_request_scope_frames.empty() &&
        !native_async_value_has_root(static_cast<uint64_t>(value_bits))) {
        return;
    }
    if (native_value_is_aggregate_root_candidate(value_bits)) {
        NativeDynamicValueOwnership ownership;
        if (!native_retain_stored_json_dynamic_value(
                native_unpack_value_bits(value_bits), &ownership, false, true)) {
            return;
        }
        std::lock_guard<std::mutex> const guard(native_returned_value_roots_lock());
        native_returned_value_roots().push_back({value_bits, ownership});
        return;
    }
    if (native_interface_from_bits(value_bits)) {
        NativeDynamicValueOwnership ownership;
        if (!native_retain_json_dynamic_value(
                native_unpack_value_bits(value_bits), &ownership)) {
            return;
        }
        std::lock_guard<std::mutex> const guard(native_returned_value_roots_lock());
        native_returned_value_roots().push_back({value_bits, ownership});
        return;
    }
    if (!native_async_value_is_trackable((uint64_t)value_bits)) return;

    NativeDynamicValueOwnership ownership;
    if (!native_retain_json_dynamic_value(
            native_async_normalize_value((uint64_t)value_bits), &ownership)) {
        return;
    }

    std::lock_guard<std::mutex> const guard(native_returned_value_roots_lock());
    native_returned_value_roots().push_back({value_bits, ownership});
}

static int64_t native_track_and_return_value(int64_t value_bits) {
    native_track_returned_value(value_bits);
    return value_bits;
}

static int64_t native_normalize_aggregate_handle_bits(int64_t value_bits) {
    if (native_dynamic_handle_registered(native_dynamic_array_handles(), value_bits) ||
        native_dynamic_handle_registered(native_dynamic_object_handles(), value_bits)) {
        return value_bits;
    }
    VjValue const value = native_unpack_value_bits(value_bits);
    if ((value.bits & VJ_QNAN_TAG_MASK) != VJ_QNAN) return value_bits;
    const uint64_t tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if (tag != VJ_TAG_INT && tag != VJ_TAG_OBJECT && tag != VJ_TAG_ARRAY) {
        return value_bits;
    }
    const int64_t payload = (int64_t)(value.bits & VJ_PAYLOAD_MASK);
    if (native_dynamic_handle_registered(native_dynamic_array_handles(), payload) ||
        native_dynamic_handle_registered(native_dynamic_object_handles(), payload)) {
        return payload;
    }
    return value_bits;
}

static bool native_returned_value_is_registered(int64_t value_bits) {
    const int64_t normalized = native_normalize_aggregate_handle_bits(value_bits);
    std::lock_guard<std::mutex> const guard(native_returned_value_roots_lock());
    return std::ranges::any_of(native_returned_value_roots(),
                               [value_bits, normalized](const NativeReturnedValueRoot& root) {
                                   return root.value_bits == value_bits ||
                                          root.value_bits == normalized;
                               });
}

static bool native_stored_value_is_root(int64_t value_bits) {
    // native_stored_value_root_counts() is the incremental index of every
    // aggregate reachable from a stored runtime root. Use it for O(1) checks;
    // re-walking every root on each object/array mutation is O(roots * graph)
    // and makes Express/vjblog route registration appear hung on native.
    const int64_t normalized = native_normalize_aggregate_handle_bits(value_bits);
    std::lock_guard<std::mutex> const guard(native_stored_value_roots_lock());
    auto it = native_stored_value_root_counts().find(value_bits);
    if (it == native_stored_value_root_counts().end() && normalized != value_bits) {
        it = native_stored_value_root_counts().find(normalized);
    }
    if (it != native_stored_value_root_counts().end() && it->second > 0) {
        return true;
    }
    return std::ranges::any_of(native_stored_value_root_handles(),
                               [value_bits, normalized](int64_t const root_bits) {
                                   return root_bits == value_bits || root_bits == normalized;
                               });
}

static bool native_request_value_has_root(int64_t value_bits) {
    return native_stored_value_is_root(value_bits) ||
           native_returned_value_is_registered(value_bits) ||
           native_argument_value_is_registered(value_bits) ||
           native_async_value_has_root(static_cast<uint64_t>(value_bits));
}

static bool native_value_is_aggregate_root_candidate(int64_t value_bits) {
    if (native_dynamic_handle_registered(native_dynamic_array_handles(), value_bits) ||
        native_dynamic_handle_registered(native_dynamic_object_handles(), value_bits)) {
        return true;
    }

    VjValue const value = native_unpack_value_bits(value_bits);
    if ((value.bits & VJ_QNAN_TAG_MASK) != VJ_QNAN) return false;
    uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if (tag == VJ_TAG_INT) {
        uintptr_t const payload = (uintptr_t)(value.bits & VJ_PAYLOAD_MASK);
        return native_dynamic_handle_registered(native_dynamic_array_handles(), payload) ||
               native_dynamic_handle_registered(native_dynamic_object_handles(), payload);
    }
    if (tag != VJ_TAG_OBJECT && tag != VJ_TAG_STRING && tag != VJ_TAG_ARRAY &&
        tag != VJ_TAG_INT) return false;
    uintptr_t const payload = (uintptr_t)(value.bits & VJ_PAYLOAD_MASK);
    const int object_type = native_boxed_object_type_for_payload(payload);
    return object_type == VJ_OBJ_STRING || object_type == VJ_OBJ_ARRAY || object_type == VJ_OBJ_OBJECT ||
           object_type == VJ_OBJ_JSON || object_type == VJ_OBJ_INT64 ||
           object_type == VJ_OBJ_BYTES;
}

static int64_t native_track_returned_aggregate(int64_t value_bits) {
    // Synchronous aggregates created inside the request nursery remain owned
    // by that nursery until the outer callback returns.  The lower-level
    // tracker applies the same rule, but reaching it only after decoding the
    // value and probing every aggregate registry would repeat work for every
    // temporary result.  Async roots are the explicit escape boundary and
    // must retain the normal tracking path.
    if (!g_native_request_scope_frames.empty() &&
        !native_async_value_has_root(static_cast<uint64_t>(value_bits))) {
        return value_bits;
    }
    if (native_value_is_aggregate_root_candidate(value_bits)) {
        native_track_returned_value(value_bits);
    }
    return value_bits;
}

// Integrated HTTP dispatch owns every aggregate allocated while handling a
// request through the thread-local request scope.  Such a value is already
// live until the outer callback returns, so pushing it into the process-wide
// argument-root vector for every nested stdlib call is redundant.  Escapes
// still take their normal stored/returned/async ownership path; this only
// avoids transient roots whose lifetime is strictly contained by the request.
static bool native_request_scope_owns_aggregate(int64_t value_bits) {
    if (g_native_request_scope_frames.empty()) return false;

    uint64_t const raw = static_cast<uint64_t>(value_bits);
    uintptr_t const payload = static_cast<uintptr_t>(raw & VJ_PAYLOAD_MASK);
    if (payload == 0) return false;

    if (g_native_request_boxed_object_handles.contains(payload)) return true;
    return g_native_request_dynamic_array_handles.contains(payload) ||
           g_native_request_dynamic_object_handles.contains(payload);
}

static bool native_request_scope_can_borrow_stored_value(int64_t parent_bits,
                                                         int64_t value_bits) {
    // Both objects are owned by the active request nursery.  The parent can
    // therefore borrow the child without constructing a second ownership
    // graph; an eventual escape re-walks the stored array and promotes the
    // complete reachable graph at that boundary.
    return !g_native_request_scope_frames.empty() &&
           native_request_scope_owns_aggregate(parent_bits) &&
           native_request_scope_owns_aggregate(value_bits);
}

static void native_retain_argument_value(int64_t value_bits) {
    if (!native_value_is_aggregate_root_candidate(value_bits)) return;
    if (native_request_scope_owns_aggregate(value_bits)) return;
    std::lock_guard<std::mutex> const guard(native_argument_value_roots_lock());
    native_argument_value_roots().push_back(value_bits);
}

static void native_release_argument_value(int64_t value_bits) {
    if (native_request_scope_owns_aggregate(value_bits)) return;
    std::lock_guard<std::mutex> const guard(native_argument_value_roots_lock());
    for (size_t i = native_argument_value_roots().size(); i > 0; --i) {
        if (native_argument_value_roots()[i - 1] != value_bits) continue;
        native_argument_value_roots().erase(
            native_argument_value_roots().begin() +
            static_cast<std::vector<int64_t>::difference_type>(i - 1));
        return;
    }
}

static bool native_argument_value_is_registered(int64_t value_bits) {
    if (!native_value_is_aggregate_root_candidate(value_bits)) return false;
    std::lock_guard<std::mutex> const guard(native_argument_value_roots_lock());
    return std::ranges::any_of(native_argument_value_roots(),
                               [value_bits](int64_t const root) { return root == value_bits; });
}

class NativeArgumentValueScope {
public:
    NativeArgumentValueScope(const int64_t* values, int64_t count) : values_(values), count_(count) {
        vj_native_argument_scope_begin(values_, count_);
    }

    ~NativeArgumentValueScope() {
        vj_native_argument_scope_end(values_, count_);
    }

    NativeArgumentValueScope(const NativeArgumentValueScope&) = delete;
    NativeArgumentValueScope& operator=(const NativeArgumentValueScope&) = delete;

private:
    const int64_t* values_;
    int64_t count_;
};

static bool native_async_value_is_trackable(uint64_t value_bits) {
    int64_t const bits = (int64_t)value_bits;
    if (native_dynamic_handle_registered(native_dynamic_array_handles(), bits) ||
        native_dynamic_handle_registered(native_dynamic_object_handles(), bits)) {
        return true;
    }

    VjValue const value = native_unpack_value_bits(bits);
    if (native_closure_env_is(native_pointer_from_bits<void>((uintptr_t)bits))) return true;
    if (!((value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN)) return false;

    uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if (tag != VJ_TAG_OBJECT && tag != VJ_TAG_STRING && tag != VJ_TAG_ARRAY &&
        tag != VJ_TAG_CLOSURE) {
        return false;
    }
    uintptr_t const payload = (uintptr_t)(value.bits & VJ_PAYLOAD_MASK);
    return native_boxed_object_type_for_payload(payload) >= 0;
}

static bool native_async_value_has_root(uint64_t value_bits) {
    std::lock_guard<std::mutex> const guard(native_async_value_roots_lock());
    return std::ranges::any_of(native_async_value_roots(),
                               [value_bits](const NativeAsyncValueRoot& root) {
                                   return root.value_bits == value_bits;
                               });
}

static VjValue native_async_normalize_value(uint64_t value_bits) {
    if (native_dynamic_handle_registered(native_dynamic_array_handles(),
                                         (int64_t)value_bits)) {
        VjValue value;
        value.bits =
            VJ_QNAN | ((uint64_t)VJ_TAG_INT << VJ_TAG_SHIFT) | (value_bits & VJ_PAYLOAD_MASK);
        return value;
    }
    return native_unpack_value_bits((int64_t)value_bits);
}

static void native_async_retain_value(uint64_t value_bits, void* /*unused*/) {
    if (!native_async_value_is_trackable(value_bits)) return;

    if (!g_native_request_scope_frames.empty()) {
        g_native_request_scope_has_escape = true;
    }

    NativeDynamicValueOwnership ownership;
    // A Promise result is an actual async escape boundary. In particular, a
    // VJ_OBJ_JSON wrapper owns its yyjson tree through the request boxed-object
    // registry; a non-rooting graph walk would retain only nested closures and
    // leave the wrapper eligible for request cleanup before continuation
    // resume. Use the stored-value path so the wrapper and every dynamic child
    // receive one runtime root that is released with the future value.
    if (!native_retain_stored_json_dynamic_value(
            native_async_normalize_value(value_bits), &ownership,
            false, true, false)) {
        return;
    }

    std::lock_guard<std::mutex> const guard(native_async_value_roots_lock());
    native_async_value_roots().push_back({value_bits, ownership});
}

static void native_async_release_value(uint64_t value_bits, void* /*unused*/) {
    NativeDynamicValueOwnership ownership{};
    bool found = false;
    {
        std::lock_guard<std::mutex> const guard(native_async_value_roots_lock());
        for (size_t i = native_async_value_roots().size(); i > 0; --i) {
            NativeAsyncValueRoot const& root = native_async_value_roots()[i - 1];
            if (root.value_bits != value_bits) continue;
            ownership = root.ownership;
            native_async_value_roots().erase(
                native_async_value_roots().begin() +
                static_cast<std::vector<NativeAsyncValueRoot>::difference_type>(i - 1));
            found = true;
            break;
        }
    }
    if (!found) return;

    native_release_json_dynamic_value(&ownership);

    native_cleanup_if_no_async_roots();
}

static void native_cleanup_if_no_async_roots(void) {
    if (g_native_cleanup_scope_depth != 0) {
        g_native_cleanup_pending = true;
        return;
    }
    // Never tear down task state while a fiber is on-stack — cleanup would
    // munmap the active stack. Live task records are also roots.
    if (g_native_active_task) return;
    if (vj::runtime::native_task_live_handles_impl() != 0) return;
    // Closure captures register their own stored roots. Counting every live
    // environment here would also keep closures owned solely by an unrooted
    // aggregate alive, preventing that aggregate from ever being reclaimed.
    bool no_async_roots = false;
    {
        std::lock_guard<std::mutex> const guard(native_async_value_roots_lock());
        no_async_roots = native_async_value_roots().empty();
    }
    if (!no_async_roots) return;
    {
        std::lock_guard<std::mutex> const guard(native_returned_value_roots_lock());
        if (!native_returned_value_roots().empty()) return;
    }
    {
        std::lock_guard<std::mutex> const guard(native_stored_value_roots_lock());
        if (g_native_stored_value_roots != 0) return;
        if (g_native_interface_value_roots != 0) return;
    }
    {
        std::lock_guard<std::mutex> const guard(native_argument_value_roots_lock());
        if (!native_argument_value_roots().empty()) return;
    }
    vj_native_runtime_cleanup();
}

static void native_global_value_roots_cleanup(void) {
    std::vector<NativeDynamicValueOwnership> ownerships;
    {
        std::lock_guard<std::mutex> const guard(native_global_value_roots_lock());
        ownerships.reserve(native_global_value_roots().size());
        for (auto& [slot, ownership] : native_global_value_roots()) {
            (void)slot;
            ownerships.push_back(ownership);
        }
        native_global_value_roots().clear();
    }
    for (NativeDynamicValueOwnership& ownership : ownerships) {
        native_release_json_dynamic_value(&ownership);
    }
}

namespace vj::runtime {

void native_cleanup_if_no_async_roots_impl(void) {
    native_cleanup_if_no_async_roots();
}

}  // namespace vj::runtime

static void native_cleanup_scope_begin(void) {
    ++g_native_cleanup_scope_depth;
}

static void native_cleanup_scope_end(void) {
    if (g_native_cleanup_scope_depth == 0) return;
    --g_native_cleanup_scope_depth;
    if (g_native_cleanup_scope_depth == 0 && g_native_cleanup_pending) {
        g_native_cleanup_pending = false;
        native_cleanup_if_no_async_roots();
    }
}

static void native_async_retain_error(void* error, void* /*unused*/) {
    VjNativeAsyncError const* candidate = static_cast<VjNativeAsyncError*>(error);
    if (!candidate) return;
    std::lock_guard<std::mutex> const guard(native_async_errors_lock());
    for (VjNativeAsyncError* registered : native_async_errors()) {
        if (registered != candidate) continue;
        registered->refs += 1;
        return;
    }
}

static void native_async_release_error(void* error, void* /*unused*/) {
    VjNativeAsyncError* candidate = static_cast<VjNativeAsyncError*>(error);
    if (!candidate) return;

    uint64_t value_bits = 0;
    bool release_root = false;
    {
        std::lock_guard<std::mutex> const guard(native_async_errors_lock());
        for (size_t i = 0; i < native_async_errors().size(); ++i) {
            VjNativeAsyncError* registered = native_async_errors()[i];
            if (registered != candidate) continue;
            if (registered->refs > 1) {
                registered->refs -= 1;
                return;
            }
            value_bits = registered->value_bits;
            native_async_errors().erase(
                native_async_errors().begin() +
                static_cast<std::vector<VjNativeAsyncError*>::difference_type>(i));
            release_root = true;
            break;
        }
    }
    if (release_root) {
        native_async_release_value(value_bits, nullptr);
        delete candidate;
    }
}

static bool native_async_error_value(void* error, uint64_t* out_value_bits) {
    if (!error || !out_value_bits) return false;
    std::lock_guard<std::mutex> const guard(native_async_errors_lock());
    return std::ranges::any_of(native_async_errors(), [error, out_value_bits](VjNativeAsyncError* registered) {
        if (registered != error) return false;
        *out_value_bits = registered->value_bits;
        return true;
    });
}

static void native_async_retain_task_arg(void* arg, void* /*unused*/) {
    if (arg) native_async_retain_value(*(const uint64_t*)arg, nullptr);
}

static void native_async_release_task_arg(void* arg, void* /*unused*/) {
    if (arg) native_async_release_value(*(const uint64_t*)arg, nullptr);
}

static void native_register_runtime_cleanup(void) {
    std::lock_guard<std::mutex> const guard(native_runtime_cleanup_mutex());
    if (!g_native_runtime_cleanup_registered) {
        std::atexit(vj_native_runtime_cleanup);
        g_native_runtime_cleanup_registered = true;
    }
}

static bool native_register_boxed_object(VjObj* object) {
    if (!object) return false;
    if (!g_native_runtime_cleanup_registered) {
        native_register_runtime_cleanup();
    }
    try {
        if (!g_native_introspection_frames.empty()) {
            const VjNativeIntrospectionFrame& frame = g_native_introspection_frames.back();
            vj_function_profile_record_allocation(frame.profile_function_id, 1);
            native_feedback_trace_event("allocation", frame);
        }
        if (!g_native_request_scope_frames.empty()) {
            g_native_request_boxed_object_handles.insert(reinterpret_cast<uintptr_t>(object));
            g_native_request_boxed_objects.push_back(object);
            native_runtime_record_feedback_allocation(1);
            return true;
        }
        std::lock_guard<std::mutex> const boxed_guard(native_boxed_objects_mutex());
        native_boxed_objects().push_back(object);
        native_runtime_record_feedback_allocation(1);
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}

namespace vj::runtime {

bool native_register_bytes_object_impl(VjObj* object) {
    if (!object || object->type != VJ_OBJ_BYTES) return false;
    // Bytes and their immutable-length inline storage share one allocation;
    // register only after the native allocation budget permits ownership.
    return native_register_boxed_object(object);
}

bool native_is_registered_bytes_object_impl(const VjObj* object) {
    if (!object || object->type != VJ_OBJ_BYTES) return false;
    uintptr_t const payload = reinterpret_cast<uintptr_t>(object);
    return native_boxed_object_type_for_payload(payload) == VJ_OBJ_BYTES;
}

}  // namespace vj::runtime

static int64_t native_native_callable_new_unscoped(void* function) {
    if (!function) return 0;
    VjNative* const native = new (std::nothrow) VjNative{};
    if (!native) return 0;
    native->obj.type = VJ_OBJ_NATIVE;
    native->obj.is_marked = false;
    native->obj.next = nullptr;
    native->obj.allocation_bytes = sizeof(VjNative);
    native->obj.allocation_meter = nullptr;
    native->name = nullptr;
    native->arity = -1;
    native->function = reinterpret_cast<decltype(native->function)>(function);
    if (!native_register_boxed_object(reinterpret_cast<VjObj*>(native))) {
        delete native;
        return 0;
    }
    constexpr uint64_t object_tag = static_cast<uint64_t>(VJ_TAG_OBJECT);
    return static_cast<int64_t>(VJ_QNAN | (object_tag << VJ_TAG_SHIFT) |
                                (static_cast<uint64_t>(reinterpret_cast<uintptr_t>(native)) &
                                 VJ_PAYLOAD_MASK));
}

namespace vj::runtime {
int64_t native_native_callable_new_impl(void* function) {
    return native_native_callable_new_unscoped(function);
}
}  // namespace vj::runtime

static void native_release_boxed_string(VjString* string) {
    if (!string) return;
    std::lock_guard<std::mutex> const guard(native_boxed_objects_mutex());
    for (size_t i = 0; i < native_boxed_objects().size(); ++i) {
        if (native_boxed_objects()[i] != (VjObj*)string) continue;
        native_boxed_objects()[i] = native_boxed_objects().back();
        native_boxed_objects().pop_back();
        vj_heap_free(string);
        return;
    }
}

static bool native_unregister_boxed_object(VjObj* object) {
    if (!object) return false;
    if (g_native_request_boxed_object_handles.erase(reinterpret_cast<uintptr_t>(object)) != 0) {
        return true;
    }
    std::lock_guard<std::mutex> const guard(native_boxed_objects_mutex());
    for (size_t i = 0; i < native_boxed_objects().size(); ++i) {
        if (native_boxed_objects()[i] != object) continue;
        native_boxed_objects()[i] = native_boxed_objects().back();
        native_boxed_objects().pop_back();
        return true;
    }
    return false;
}

static void native_destroy_request_boxed_object(VjObj* object) {
    if (!object || !native_unregister_boxed_object(object)) return;
    switch (object->type) {
        case VJ_OBJ_ARRAY: {
            VjArray* const array = reinterpret_cast<VjArray*>(object);
            delete native_boxed_array_storage(array);
            delete array;
            break;
        }
        case VJ_OBJ_JSON: {
            VjJsonObject* const json = reinterpret_cast<VjJsonObject*>(object);
            vj_json_free(json->json);
            delete native_json_dynamic_storage(json);
            delete json;
            break;
        }
        case VJ_OBJ_STRING: {
            VjString* const string = reinterpret_cast<VjString*>(object);
            vj_heap_free(string);
            break;
        }
        case VJ_OBJ_BYTES:
            vj_heap_free(object);
            break;
        default:
            vj_heap_free(object);
            break;
    }
}

static void native_destroy_request_dynamic_array(uintptr_t raw) {
    VjDynArray* const array = native_pointer_from_bits<VjDynArray>(raw);
    if (!array || array->magic != VJ_DYN_ARRAY_MAGIC) return;
    bool registered = g_native_request_dynamic_array_handles.erase(raw) != 0;
    if (!registered) {
        std::lock_guard<std::mutex> const guard(native_dynamic_handles_mutex());
        registered = native_dynamic_array_handles().erase(raw) != 0;
    }
    if (!registered) return;
    array->magic = 0;
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    if (g_native_request_allocation_pool.recycle_array(array, storage)) {
        ++g_native_request_scope_recycled_arrays;
        return;
    }
    delete storage;
    delete array;
}

// A direct response field is an authenticated consume boundary: the compiler
// has proved that the request-local array has no later dynamic consumer. Once
// the response body is fully built and committed, remove that array from the
// active request list before returning it to the per-thread pool. Unproven or
// escaped arrays never use this path and remain owned until request end.
static bool native_consume_direct_response_array(uintptr_t raw) {
    if (!raw || g_native_request_scope_frames.empty() ||
        !g_native_request_dynamic_array_handles.contains(raw)) {
        return false;
    }
    size_t active_index = g_native_request_dynamic_arrays.size();
    for (size_t index = g_native_request_dynamic_arrays.size(); index > 0; --index) {
        if (g_native_request_dynamic_arrays[index - 1] == raw) {
            active_index = index - 1;
            break;
        }
    }
    if (active_index == g_native_request_dynamic_arrays.size()) return false;
    g_native_request_dynamic_arrays.erase(
        g_native_request_dynamic_arrays.begin() +
        static_cast<std::vector<uintptr_t>::difference_type>(active_index));
    // Scope boundaries index the same vector. Consuming an ancestor's array
    // shifts every later boundary, including scopes with no local arrays.
    // Equal boundaries stay put: their first local slot was removed.
    for (NativeRequestScopeFrame& frame : g_native_request_scope_frames) {
        if (frame.dynamic_array_start > active_index) --frame.dynamic_array_start;
    }
    native_destroy_request_dynamic_array(raw);
    ++g_native_request_scope_direct_array_consumptions;
    return true;
}

static void native_consume_direct_response_arrays(
    const vj::runtime::NativeJsonResponseField* fields, size_t field_count, size_t depth = 0) {
    if (!fields || depth > 64) return;
    for (size_t index = 0; index < field_count; ++index) {
        vj::runtime::NativeJsonResponseField const& field = fields[index];
        auto const kind = static_cast<vj::runtime::NativeJsonResponseFieldKind>(field.kind);
        if (kind == vj::runtime::NativeJsonResponseFieldKind::direct_array ||
            kind == vj::runtime::NativeJsonResponseFieldKind::direct_typed_array ||
            kind == vj::runtime::NativeJsonResponseFieldKind::direct_db_row_stream) {
            (void)native_consume_direct_response_array(
                static_cast<uintptr_t>(native_unwrap_handle_bits(field.value_bits)));
            continue;
        }
        if (kind != vj::runtime::NativeJsonResponseFieldKind::nested_object) continue;
        auto const* nested = reinterpret_cast<const vj::runtime::NativeJsonResponseObject*>(
            static_cast<uintptr_t>(field.value_bits));
        if (nested) {
            native_consume_direct_response_arrays(
                nested->fields, nested->field_count, depth + 1);
        }
    }
}

static void native_destroy_request_dynamic_object(uintptr_t raw) {
    VjDynObject* const object = native_pointer_from_bits<VjDynObject>(raw);
    if (!object || object->magic != VJ_DYN_OBJECT_MAGIC) return;
    bool registered = g_native_request_dynamic_object_handles.erase(raw) != 0;
    if (!registered) {
        std::lock_guard<std::mutex> const guard(native_dynamic_handles_mutex());
        registered = native_dynamic_object_handles().erase(raw) != 0;
    }
    if (!registered) return;
    object->magic = 0;
    native_destroy_lazy_object_context(object);
    NativeDynamicObjectStorage* const storage = native_dynamic_object_storage(object);
    if (g_native_request_allocation_pool.recycle_object(object, storage)) {
        ++g_native_request_scope_recycled_objects;
        return;
    }
    delete storage;
    delete object;
}

// Native code marks aggregate call results as returned roots while the value
// is between ABI boundaries. A request-local result that was only assigned to
// a temporary must not survive the request merely because no generated
// release call was emitted for that temporary. Remove that transient root
// before the request owner reclaims its allocation; stored/argument/async
// roots are checked separately and therefore remain protected.
static bool native_release_returned_root_for_request(int64_t value_bits) {
    NativeDynamicValueOwnership ownership{};
    bool found = false;
    uint64_t const raw = static_cast<uint64_t>(value_bits);
    uint64_t const payload = raw & VJ_PAYLOAD_MASK;
    uint64_t const candidates[5] = {
        raw,
        payload,
        VJ_QNAN | (static_cast<uint64_t>(VJ_TAG_OBJECT) << VJ_TAG_SHIFT) | payload,
        VJ_QNAN | (static_cast<uint64_t>(VJ_TAG_ARRAY) << VJ_TAG_SHIFT) | payload,
        VJ_QNAN | (static_cast<uint64_t>(VJ_TAG_INT) << VJ_TAG_SHIFT) | payload,
    };
    {
        std::lock_guard<std::mutex> const guard(native_returned_value_roots_lock());
        for (uint64_t candidate : candidates) {
            for (size_t i = native_returned_value_roots().size(); i > 0; --i) {
                NativeReturnedValueRoot const& root = native_returned_value_roots()[i - 1];
                if (static_cast<uint64_t>(root.value_bits) != candidate) continue;
                ownership = root.ownership;
                native_returned_value_roots().erase(
                    native_returned_value_roots().begin() +
                    static_cast<std::vector<NativeReturnedValueRoot>::difference_type>(i - 1));
                found = true;
                break;
            }
            if (found) break;
        }
    }
    if (!found) return false;
    native_release_json_dynamic_value(&ownership);
    return true;
}

static void native_request_scope_begin(void) {
    if (g_native_request_scope_frames.empty()) {
        g_native_request_scope_has_escape = false;
    }
    g_native_request_scope_frames.push_back({
        g_native_request_dynamic_arrays.size(),
        g_native_request_dynamic_objects.size(),
        g_native_request_boxed_objects.size(),
    });
}

static void native_request_scope_end(void) {
    if (g_native_request_scope_frames.empty()) return;
    ++g_native_request_scope_end_calls;
    NativeRequestScopeFrame const frame = g_native_request_scope_frames.back();
    g_native_request_scope_frames.pop_back();
    bool const bulk_reset = !g_native_request_scope_has_escape;

    // Returned roots are transient ABI protection. Release request-local
    // ones before the normal ownership test, otherwise every request leaves
    // its temporary JSON/array result in the global returned-root list and
    // turns the next request into an increasingly expensive linear scan.
    if (!bulk_reset) {
        for (size_t i = g_native_request_boxed_objects.size(); i > frame.boxed_object_start; --i) {
            VjObj* const object = g_native_request_boxed_objects[i - 1];
            if (!object) continue;
            const int64_t bits = native_pack_value_bits(vj_value_obj(object));
            while (native_release_returned_root_for_request(bits)) {
                ++g_native_request_scope_released_roots;
            }
            // Struct construction can return the untagged native pointer directly
            // in AOT code, while field/JSON paths use the tagged VjValue form.
            // Both representations name the same request-owned object.
            const int64_t raw_bits = static_cast<int64_t>(reinterpret_cast<uintptr_t>(object));
            if (raw_bits != bits) {
                while (native_release_returned_root_for_request(raw_bits)) {
                    ++g_native_request_scope_released_roots;
                }
            }
        }
        for (size_t i = g_native_request_dynamic_arrays.size(); i > frame.dynamic_array_start; --i) {
            const int64_t bits = static_cast<int64_t>(g_native_request_dynamic_arrays[i - 1]);
            while (native_release_returned_root_for_request(bits)) {
                ++g_native_request_scope_released_roots;
            }
        }
        for (size_t i = g_native_request_dynamic_objects.size(); i > frame.dynamic_object_start; --i) {
            const int64_t bits = static_cast<int64_t>(g_native_request_dynamic_objects[i - 1]);
            while (native_release_returned_root_for_request(bits)) {
                ++g_native_request_scope_released_roots;
            }
        }
    }

    for (size_t i = g_native_request_boxed_objects.size(); i > frame.boxed_object_start; --i) {
        VjObj* const object = g_native_request_boxed_objects[i - 1];
        if (!object) {
            continue;
        }
        if (!bulk_reset && native_request_value_has_root(native_pack_value_bits(vj_value_obj(object)))) {
            (void)native_promote_request_boxed_object(object);
            ++g_native_request_scope_promoted_boxed;
            continue;
        }
        native_destroy_request_boxed_object(object);
        ++g_native_request_scope_destroyed_boxed;
    }
    g_native_request_boxed_objects.resize(frame.boxed_object_start);

    for (size_t i = g_native_request_dynamic_arrays.size(); i > frame.dynamic_array_start; --i) {
        uintptr_t const raw = g_native_request_dynamic_arrays[i - 1];
        if (bulk_reset || !native_request_value_has_root(static_cast<int64_t>(raw))) {
            native_destroy_request_dynamic_array(raw);
            ++g_native_request_scope_destroyed_arrays;
        } else {
            ++g_native_request_scope_escaped_arrays;
        }
    }
    g_native_request_dynamic_arrays.resize(frame.dynamic_array_start);

    for (size_t i = g_native_request_dynamic_objects.size(); i > frame.dynamic_object_start; --i) {
        uintptr_t const raw = g_native_request_dynamic_objects[i - 1];
        if (bulk_reset || !native_request_value_has_root(static_cast<int64_t>(raw))) {
            native_destroy_request_dynamic_object(raw);
            ++g_native_request_scope_destroyed_objects;
        } else {
            ++g_native_request_scope_escaped_objects;
        }
    }
    g_native_request_dynamic_objects.resize(frame.dynamic_object_start);

    for (NativeDynamicHandleCacheEntry& entry : g_native_dynamic_array_cache) {
        if (entry.object && !native_dynamic_handle_registered(
                native_dynamic_array_handles(), static_cast<int64_t>(entry.raw))) {
            entry = {};
        }
    }
    for (NativeDynamicHandleCacheEntry& entry : g_native_dynamic_object_cache) {
        if (entry.object && !native_dynamic_handle_registered(
                native_dynamic_object_handles(), static_cast<int64_t>(entry.raw))) {
            entry = {};
        }
    }
    if (g_native_request_scope_frames.empty()) {
        g_native_request_scope_has_escape = false;
    }
}

static void native_register_interface(VjNativeInterface* interface_value) {
    if (!interface_value) return;
    native_register_runtime_cleanup();
    native_interfaces().push_back(interface_value);
}

static void native_destroy_interface(VjNativeInterface* interface_value) {
    if (!interface_value) return;
    interface_value->refs = 0;
    for (uint32_t i = 0; i < interface_value->method_count; ++i) {
        vj_closure_release(interface_value->methods[i].callable);
    }
    native_release_json_dynamic_value(&interface_value->concrete_ownership);
    delete native_interface_method_storage(interface_value);
    vj_heap_free(interface_value);
}

namespace vj::runtime {

void native_runtime_cleanup_impl(void) { // NOLINT(readability-function-size): native runtime teardown is one ordered global ownership transaction.
    // The native runtime may be linked as a separate image from the VM host;
    // its JSON counters therefore cannot be reported reliably by the host's
    // application-runner cleanup. Emit them from the owner runtime teardown.
    if (std::getenv("VJ_JSON_PROFILE")) {
        native_json_profile_report();
    }
    // Releasing an ownership record can release a nested closure/interface,
    // which may reach this cleanup entry point again. The old recursive path
    // mutated an unordered_set while its range loop was active and could
    // dereference a corrupted iterator. Serialize cleanup and reject only
    // same-thread re-entry; the outer pass owns the complete teardown.
    if (g_native_runtime_cleanup_active) return;
    std::lock_guard<std::mutex> const cleanup_guard(native_runtime_cleanup_mutex());
    if (g_native_runtime_cleanup_active) return;
    g_native_runtime_cleanup_active = true;
    struct CleanupReset {
        ~CleanupReset() { g_native_runtime_cleanup_active = false; }
    } const cleanup_reset;

    // Complete and detach libuv work before releasing task records or DB
    // pools. A worker may still be using a pool while its owner callback is
    // pending; destroying the task/Future first would leave the completion
    // path with stale owner-visible state. This is the native equivalent of
    // V8's rule that background work publishes through the owner isolate
    // before teardown proceeds.
    vj_task_uv_cleanup();

    // Task futures may themselves own native aggregate results. Release task
    // records before checking the remaining root barriers; otherwise the
    // barrier would observe the task-owned root and return forever before the
    // future had a chance to release it.
    vj::runtime::native_task_runtime_cleanup_impl();
    vj::runtime::native_socket_cleanup_impl();
    vj::runtime::fs_handle_cleanup_impl();
    vj::runtime::process_cleanup_impl();
    vj::runtime::native_db_cleanup_impl();
    native_global_value_roots_cleanup();

    {
        std::lock_guard<std::mutex> const guard(native_async_value_roots_lock());
        if (!native_async_value_roots().empty()) return;
    }
    {
        std::lock_guard<std::mutex> const guard(native_returned_value_roots_lock());
        if (!native_returned_value_roots().empty()) return;
    }
    {
        std::lock_guard<std::mutex> const guard(native_stored_value_roots_lock());
        // An interface wrapper owns a stored root for its concrete aggregate.
        // Those roots must not prevent explicit runtime teardown from reaching
        // native_destroy_interface(), which is the owner that releases them.
        // Independent stored roots still keep their existing cleanup barrier.
        if (g_native_stored_value_roots > g_native_interface_value_roots) return;
    }
    {
        std::lock_guard<std::mutex> const guard(native_argument_value_roots_lock());
        if (!native_argument_value_roots().empty()) return;
    }
    if (g_native_exception_array != 0) return;

    while (!native_interfaces().empty()) {
        VjNativeInterface* interface_value = native_interfaces().back();
        native_interfaces().pop_back();
        native_destroy_interface(interface_value);
    }
    {
        std::lock_guard<std::mutex> const guard(native_stored_value_roots_lock());
        g_native_interface_value_roots = 0;
    }

    while (!native_iterators().empty()) {
        VjNativeIterator* iterator = native_iterators().back();
        native_iterators().pop_back();
        if (!iterator) continue;
        iterator->magic = 0;
        native_release_json_dynamic_value(&iterator->collection_ownership);
        delete iterator;
    }

    std::vector<VjObj*> boxed_objects;
    {
        std::lock_guard<std::mutex> const guard(native_boxed_objects_mutex());
        boxed_objects.swap(native_boxed_objects());
    }
    while (!boxed_objects.empty()) {
        VjObj* object = boxed_objects.back();
        boxed_objects.pop_back();
        if (!object) continue;
        switch (object->type) {
            case VJ_OBJ_STRING:
                vj_heap_free(object);
                break;
            case VJ_OBJ_ARRAY: {
                VjArray* array = (VjArray*)object;
                delete native_boxed_array_storage(array);
                delete array;
                break;
            }
            case VJ_OBJ_JSON: {
                VjJsonObject* json = (VjJsonObject*)object;
                vj_json_free(json->json);
                delete native_json_dynamic_storage(json);
                delete json;
                break;
            }
            case VJ_OBJ_BYTES:
                vj_heap_free(object);
                break;
            default:
                vj_heap_free(object);
                break;
        }
    }

    for (uintptr_t const handle : native_dynamic_array_handles()) {
        VjDynArray* array = native_pointer_from_bits<VjDynArray>((uintptr_t)handle);
        if (!array || array->magic != VJ_DYN_ARRAY_MAGIC) continue;
        array->magic = 0;
        delete native_dynamic_array_storage(array);
        delete array;
    }
    native_dynamic_array_handles().clear();
    for (NativeDynamicHandleCacheEntry& entry : g_native_dynamic_array_cache) {
        entry = {};
    }
    g_native_dynamic_array_cache_next = 0;

    for (uintptr_t const handle : native_dynamic_object_handles()) {
        VjDynObject* object = native_pointer_from_bits<VjDynObject>((uintptr_t)handle);
        if (!object || object->magic != VJ_DYN_OBJECT_MAGIC) continue;
        object->magic = 0;
        native_destroy_lazy_object_context(object);
        delete native_dynamic_object_storage(object);
        delete object;
    }
    native_dynamic_object_handles().clear();
    for (NativeDynamicHandleCacheEntry& entry : g_native_dynamic_object_cache) {
        entry = {};
    }
    g_native_dynamic_object_cache_next = 0;

    g_native_exception_array = 0;
}

}  // namespace vj::runtime

static const VjTypeInfo* native_reflect_type(int64_t value_bits) {
    if (!vj_types_init()) return nullptr;
    VjValue const raw_value = native_unpack_value_bits(value_bits);
    if (vj::runtime::native_typed_map_exists_impl(value_bits) ||
        (vj_is_int(raw_value) && vj::runtime::native_typed_map_exists_impl(vj_as_int(raw_value)))) {
        return vj_type_find_kind(VJ_TYPE_MAP);
    }
    if (vj::runtime::reflect_fs_handle_exists_impl(value_bits) ||
        (vj_is_int(raw_value) && vj::runtime::reflect_fs_handle_exists_impl(vj_as_int(raw_value)))) {
        return vj_type_find_kind(VJ_TYPE_OPAQUE);
    }
    VjDynObject const* native_typed_object = obj_ptr(value_bits);
    if (!native_typed_object) {
        VjValue const boxed = native_unpack_value_bits(value_bits);
        uint64_t const tag = (boxed.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
        if ((boxed.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN && tag == VJ_TAG_OBJECT) {
            uintptr_t const payload = static_cast<uintptr_t>(boxed.bits & VJ_PAYLOAD_MASK);
            if (native_object_payload_registered(payload)) {
                VjDynObject const* candidate =
                    native_pointer_from_bits<VjDynObject>(payload);
                if (candidate && candidate->magic == VJ_DYN_OBJECT_MAGIC) {
                    native_typed_object = candidate;
                }
            }
        }
    }
    if (VjDynObject const* object = native_typed_object) {
        const VjTypeInfo* descriptor = vj_type_get(object->type_id);
        if (descriptor) return descriptor;
    }
    VjValue const value = native_unpack_value_bits(value_bits);
    if (vj_is_null(value)) return vj_type_find_kind(VJ_TYPE_NULL);
    if (vj_is_bool(value)) return vj_type_find_kind(VJ_TYPE_BOOL);
    if (vj_is_int(value)) return vj_type_find_kind(VJ_TYPE_INT);
    if (vj_is_double(value)) return vj_type_find_kind(VJ_TYPE_FLOAT);
    if (vj_is_string(value)) return vj_type_find_kind(VJ_TYPE_STRING);
    if (vj_is_array(value)) return vj_type_find_kind(VJ_TYPE_ARRAY);
    uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if (tag == VJ_TAG_FUNCTION) return vj_type_find_kind(VJ_TYPE_FUNCTION);
    if (tag == VJ_TAG_CLOSURE) return vj_type_find_kind(VJ_TYPE_CLOSURE);
    if (tag == VJ_TAG_OBJECT) return vj_type_find_kind(VJ_TYPE_OPAQUE);
    return nullptr;
}

static void native_register_linked_introspection_metadata(void) {
    static std::once_flag registration_once;
    std::call_once(registration_once, [] {
        if (vj_register_linked_introspection_metadata) {
            vj_register_linked_introspection_metadata();
        }
    });
}

static const VjFunctionInfo* native_reflect_public_function(void* callable) {
    if (!callable) return nullptr;
    const char* symbol = native_dispatch_callable_symbol(callable);
    return vj_function_find_public(symbol);
}

static int64_t native_reflect_error_context(const char* code, const char* message,
                                            int64_t cause_bits = 0,
                                            uint32_t function_id = 0,
                                            int64_t argument_index = -1,
                                            uint32_t expected_type_id = 0,
                                            uint32_t actual_type_id = 0) {
    const VjTypeInfo* type = vj_type_find_public("ReflectError");
    int64_t const object = vj_rt_object_new_typed(7, type ? type->id : 0);
    if (!object) return native_pack_value_bits(vj_value_null());
    const char* const names[] = {"code", "message", "cause", "functionId",
                                 "argumentIndex", "expectedTypeId", "actualTypeId"};
    const char* const values[] = {code ? code : "", message ? message : ""};
    for (size_t index = 0; index < 2; ++index) {
        vj_rt_object_set_field_name(object, static_cast<int64_t>(index), names[index]);
        VjNativeString* value = make_native_string_cstr(values[index]);
        int64_t const boxed = value ? vj_box_string_value(value)
                                    : native_pack_value_bits(vj_value_null());
        vj_rt_object_set_field(object, static_cast<int64_t>(index), boxed);
        vj_heap_free(value);
    }
    vj_rt_object_set_field_name(object, 2, names[2]);
    vj_rt_object_set_field(object, 2, cause_bits != 0 ? cause_bits
                                                       : native_pack_value_bits(vj_value_null()));
    const int64_t numeric_values[] = {static_cast<int64_t>(function_id), argument_index,
                                      static_cast<int64_t>(expected_type_id),
                                      static_cast<int64_t>(actual_type_id)};
    for (size_t index = 0; index < 4; ++index) {
        size_t const field_index = index + 3;
        vj_rt_object_set_field_name(object, static_cast<int64_t>(field_index), names[field_index]);
        vj_rt_object_set_field(object, static_cast<int64_t>(field_index),
                               native_pack_value_bits(vj_value_int(numeric_values[index])));
    }
    int64_t const tagged = static_cast<int64_t>(VJ_QNAN |
        ((uint64_t)VJ_TAG_OBJECT << VJ_TAG_SHIFT) |
        ((uint64_t)object & VJ_PAYLOAD_MASK));
    return native_track_returned_aggregate(tagged);
}

static int64_t native_reflect_error(const char* code, const char* message) {
    return native_reflect_error_context(code, message);
}

static int64_t native_reflect_invocation_error(const char* message, int64_t cause_bits,
                                               uint32_t function_id = 0) {
    return native_reflect_error_context(
        "invocationFailed", message && message[0] != '\0'
                                ? message : "reflected invocation failed",
        cause_bits, function_id);
}

static int64_t native_box_reflect_descriptor_result(const VjFunctionInfo* function,
                                                    int64_t result) {
    if (!function || function->return_type_id == 0) return result;
    const VjTypeInfo* return_type = vj_type_get(function->return_type_id);
    if (!return_type) return result;
    switch (return_type->kind) {
        case VJ_TYPE_INT:
            return native_pack_value_bits(vj_value_int(result));
        case VJ_TYPE_BOOL:
            return native_pack_value_bits(vj_value_bool(result != 0));
        case VJ_TYPE_FLOAT: {
            double value = 0.0;
            uint64_t bits = static_cast<uint64_t>(result);
            memcpy(&value, &bits, sizeof(value));
            return native_pack_value_bits(vj_value_double(value));
        }
        case VJ_TYPE_STRING:
            return vj_box_string_value(
                native_pointer_from_bits<const VjNativeString>(static_cast<uintptr_t>(result)));
        case VJ_TYPE_VOID:
            return native_pack_value_bits(vj_value_null());
        default:
            return result;
    }
}

static int64_t native_reflect_invoke(void* callable, int64_t arg_count,
                                     const int64_t* args, bool* threw,
                                     int64_t* cause_bits) {
    if (threw) *threw = false;
    if (cause_bits) *cause_bits = 0;
    jmp_buf jump_buffer;
    vj_native_try_push(&jump_buffer);
    // NOLINTNEXTLINE(cert-err52-cpp): native VJ exceptions use the runtime's
    // established setjmp/longjmp ABI and are converted at this boundary.
    int const resumed = setjmp(jump_buffer);
    if (resumed != 0) {
        if (threw) *threw = true;
        int64_t const exception_array = vj_native_exception_value();
        if (cause_bits) {
            // Native exceptions are transported as a four-slot array. Slot 1
            // is the original thrown value; exposing the wrapper would break
            // parity with the VM's RuntimeException.value contract.
            *cause_bits = exception_array && vj_array_len(exception_array) >= 2
                              ? vj_array_get_at(exception_array, 1)
                              : 0;
        }
        vj_native_clear_exception();
        vj_native_try_pop();
        return 0;
    }
    int64_t const result = native_closure_call_values(callable, arg_count, args, false);
    vj_native_try_pop();
    return result;
}

static int64_t native_reflect_default_bits(const VjFunctionParameterInfo* parameter,
                                           int64_t* out) {
    if (!parameter || !out) return native_reflect_error("defaultUnavailable", "invalid reflected default");
    switch (parameter->default_kind) {
        case VJ_FUNCTION_DEFAULT_NULL:
            *out = native_pack_value_bits(vj_value_null());
            return 0;
        case VJ_FUNCTION_DEFAULT_BOOL:
            *out = native_pack_value_bits(vj_value_bool(parameter->default_int != 0));
            return 0;
        case VJ_FUNCTION_DEFAULT_INT:
            *out = native_pack_value_bits(vj_value_int(parameter->default_int));
            return 0;
        case VJ_FUNCTION_DEFAULT_FLOAT:
            *out = native_pack_value_bits(vj_value_double(parameter->default_float));
            return 0;
        case VJ_FUNCTION_DEFAULT_STRING: {
            VjNativeString* value = make_native_string_cstr(parameter->default_string);
            if (!value) return native_reflect_error("outOfMemory", "failed to materialize reflected default");
            *out = vj_box_string_value(value);
            vj_heap_free(value);
            return 0;
        }
        default:
            return native_reflect_error("defaultUnavailable",
                                        "reflected default value is not a safe literal");
    }
}

static bool native_reflect_coerce_bits(int64_t value_bits, uint32_t target_type_id,
                                       int64_t* out_bits) {
    if (!out_bits || target_type_id == 0) return false;
    const VjTypeInfo* target = vj_type_get(target_type_id);
    const VjTypeInfo* source = native_reflect_type(value_bits);
    if (!target || !source) return false;
    if (source->kind == VJ_TYPE_INT && target->kind == VJ_TYPE_FLOAT) {
        VjValue const value = native_unpack_value_bits(static_cast<uint64_t>(value_bits));
        if (!vj_is_int(value)) return false;
        *out_bits = native_pack_value_bits(
            vj_value_double(static_cast<double>(vj_as_int(value))));
        return true;
    }
    if (source->id == target->id || source->kind == target->kind ||
        vj_type_assignable(target, source)) {
        *out_bits = value_bits;
        return true;
    }
    return false;
}

static int64_t native_reflect_prepare_call(int64_t callable_bits,
                                           const int64_t* input_args, int64_t input_count,
                                           int64_t** output_args, int64_t* output_count,
                                           const VjFunctionInfo* descriptor_override = nullptr) {
    if (!output_args || !output_count || input_count < 0) {
        return native_reflect_error("invalidArguments", "invalid reflected call arguments");
    }
    *output_args = nullptr;
    *output_count = 0;
    if (!native_callable_bits_acceptable(callable_bits)) {
        return native_reflect_error("notReflectable",
                                    "callable is not a public exported function");
    }
    void* callable = native_callable_bits_to_target(callable_bits);
    const VjFunctionInfo* function = descriptor_override
                                         ? descriptor_override
                                         : native_reflect_public_function(callable);
    if (!function || (function->flags & VJ_FUNCTION_REFLECTABLE) == 0) {
        return native_reflect_error("notReflectable",
                                    "callable is not a public exported function");
    }
    bool const variadic = (function->flags & VJ_FUNCTION_VARIADIC) != 0;
    size_t const fixed_count = variadic && function->parameter_count > 0
                                   ? function->parameter_count - 1
                                   : function->parameter_count;
    if ((!variadic && static_cast<size_t>(input_count) > function->parameter_count)) {
        return native_reflect_error("invalidArity",
                                    "argument count does not match the reflected signature");
    }
    size_t const required_count = variadic ? fixed_count : function->parameter_count;
    size_t const count = std::max(static_cast<size_t>(input_count), required_count);
    if (count > static_cast<size_t>(INT64_MAX)) {
        return native_reflect_error("invalidArguments", "reflected argument list is too large");
    }
    int64_t* args = count > 0
                        ? static_cast<int64_t*>(vj_heap_alloc(count * sizeof(int64_t)))
                        : nullptr;
    if (count > 0 && !args) {
        return native_reflect_error("outOfMemory", "failed to marshal reflected arguments");
    }
    for (size_t index = 0; index < static_cast<size_t>(input_count); ++index) {
        args[index] = input_args[index];
    }
    for (size_t index = static_cast<size_t>(input_count); index < required_count; ++index) {
        const VjFunctionParameterInfo* parameter = vj_introspection_function_parameter(
            function->id, index);
        if (!parameter || (parameter->flags & VJ_FUNCTION_PARAMETER_OPTIONAL) == 0) {
            vj_heap_free(args);
            return native_reflect_error("invalidArity",
                                        "argument count does not match the reflected signature");
        }
        int64_t const error = native_reflect_default_bits(parameter, &args[index]);
        if (error != 0) {
            vj_heap_free(args);
            return error;
        }
    }
    for (size_t index = 0; index < count && index < fixed_count; ++index) {
        const VjFunctionParameterInfo* parameter = vj_introspection_function_parameter(
            function->id, index);
        if (parameter && parameter->type_id != 0) {
            int64_t converted = 0;
            if (!native_reflect_coerce_bits(args[index], parameter->type_id, &converted)) {
                vj_heap_free(args);
                const VjTypeInfo* actual = native_reflect_type(args[index]);
                return native_reflect_error_context(
                    "argumentTypeMismatch", "argument type does not match the reflected signature",
                    0, function->id, static_cast<int64_t>(index), parameter->type_id,
                    actual ? actual->id : 0);
            }
            args[index] = converted;
        }
    }
    *output_args = args;
    *output_count = static_cast<int64_t>(count);
    return 0;
}

static bool native_reflect_source_field(int64_t source_bits, const char* name,
                                        int64_t* out_value) {
    if (!name || !out_value) return false;
    if (obj_ptr(source_bits)) {
        VjNativeString* key = make_native_string_cstr(name);
        int64_t const value = key ? vj_rt_object_get_field_by_name(source_bits, key) : 0;
        vj_heap_free(key);
        if (value == 0) return false;
        *out_value = value;
        return true;
    }
    VjValue const source = native_unpack_value_bits(static_cast<uint64_t>(source_bits));
    if (!vj_is_json(source)) return false;
    VjJsonObject* object = vj_as_json(source);
    VjValue* value = native_dynamic_object_value(object, name);
    if (value) {
        *out_value = native_pack_value_bits(*value);
        return true;
    }
    if (!object || !object->json || !vj_json_is_object(object->json)) return false;
    VjJsonValue* child = vj_json_object_get(object->json, name);
    if (!child) return false;
    VjValue converted = native_json_value_to_value(child);
    vj_json_free(child);
    *out_value = native_pack_value_bits(converted);
    return true;
}

static const char* native_reflect_definition_module(void) {
    for (size_t index = g_native_introspection_frames.size(); index > 0; --index) {
        const VjNativeIntrospectionFrame& frame = g_native_introspection_frames[index - 1];
        if (frame.name && strncmp(frame.name, "stdlib/std/reflect.vj::", 23) == 0) continue;
        if (frame.module_name && frame.module_name[0] != '\0') return frame.module_name;
        const VjFunctionInfo* descriptor = vj_function_find_runtime_name(frame.name);
        return descriptor && descriptor->module_name ? descriptor->module_name : nullptr;
    }
    return nullptr;
}

static void native_introspection_frames_restore(size_t depth) {
    while (g_native_introspection_frames.size() > depth) {
        vj_native_introspection_frame_leave();
    }
}

static const char* native_reflect_frame_name_at(int64_t depth) {
    if (depth < 0) return nullptr;
    size_t visible = 0;
    for (size_t index = g_native_introspection_frames.size(); index > 0; --index) {
        const char* const name = g_native_introspection_frames[index - 1].name;
        // std.reflect is the observation mechanism, not part of the observed
        // application stack. Omitting its wrapper frames keeps depth zero
        // stable across VM and native backends.
        if (name && strncmp(name, "stdlib/std/reflect.vj::", 23) == 0) continue;
        if (visible++ == static_cast<size_t>(depth)) return name;
    }
    return nullptr;
}

static size_t native_reflect_visible_frame_count(void) {
    size_t count = 0;
    for (const VjNativeIntrospectionFrame& frame : g_native_introspection_frames) {
        const char* const name = frame.name;
        if (!name || strncmp(name, "stdlib/std/reflect.vj::", 23) != 0) ++count;
    }
    return count;
}

static bool native_reflect_frames_available(void) {
    native_register_linked_introspection_metadata();
    const char* const current = native_reflect_frame_name_at(0);
    if (!current || current[0] == '\0') return false;
    const uint32_t function_id = vj_introspection_function_by_runtime_name(current);
    return function_id != 0 &&
           vj_introspection_function_metadata_profile(function_id) == 2U;
}

static uint32_t native_reflect_frame_function_id_at(int64_t depth) {
    if (!native_reflect_frames_available()) return 0;
    const char* const name = native_reflect_frame_name_at(depth);
    return name ? vj_introspection_function_by_runtime_name(name) : 0;
}

// ============================================================================
// Network / Express Runtime Helpers
// ============================================================================

// ============================================================================
// JSON Helpers
// ============================================================================

static VjValue native_unpack_value_bits(int64_t bits) {
    VjValue value;
    value.bits = (uint64_t)bits;
    return value;
}
static uint32_t native_exception_type_id(VjValue value, int64_t raw_bits,
                                         int64_t type_hint) {
    uintptr_t const raw_pointer = (uintptr_t)raw_bits;
    uintptr_t const tagged_pointer = (uintptr_t)(value.bits & VJ_PAYLOAD_MASK);
    for (VjNativeInterface const* interface_value : native_interfaces()) {
        uintptr_t const interface_pointer = (uintptr_t)interface_value;
        if (interface_pointer == raw_pointer || interface_pointer == tagged_pointer) {
            return 0x20000000U | interface_value->interface_id;
        }
    }
    switch (type_hint) {
        case VJ_NATIVE_THROW_HINT_STRING: return VJ_THROWN_VALUE_STRING;
        case VJ_NATIVE_THROW_HINT_INT: return VJ_THROWN_VALUE_INT;
        case VJ_NATIVE_THROW_HINT_FLOAT: return VJ_THROWN_VALUE_FLOAT;
        case VJ_NATIVE_THROW_HINT_BOOL: return VJ_THROWN_VALUE_BOOL;
        case VJ_NATIVE_THROW_HINT_ARRAY: return VJ_THROWN_VALUE_ARRAY;
        case VJ_NATIVE_THROW_HINT_NULL: return VJ_THROWN_VALUE_NULL;
        case VJ_NATIVE_THROW_HINT_FUNCTION: return VJ_THROWN_VALUE_FUNCTION;
        case VJ_NATIVE_THROW_HINT_STRUCT: {
            // Struct values are opaque native handles. This probe is safe only
            // because the compiler supplied the struct source-type hint.
            VjDynObject const* object = obj_ptr(raw_bits);
            return object && object->type_id != 0 ? object->type_id
                                                  : VJ_THROWN_VALUE_OBJECT;
        }
        case VJ_NATIVE_THROW_HINT_DYNAMIC:
        default:
            // Dynamic values must be classified from their NaN-box tag. Do
            // not probe arbitrary raw bits as object/array pointers: doubles
            // and legacy scalar handles are valid non-pointer payloads.
            //
            // Exception: VjDynArray handles are intentionally INT-tagged when
            // crossing `any` (they are not VjArray boxed objects; ARRAY-tag
            // would make vj_as_array misinterpret the layout). IR_TYPE_IS must
            // still report them as arrays so runtime-checked `as [T]` matches VM.
            if (native_dynamic_handle_registered(native_dynamic_array_handles(),
                                                 raw_bits)) {
                return VJ_THROWN_VALUE_ARRAY;
            }
            if (native_dynamic_handle_registered(native_dynamic_object_handles(), raw_bits)) {
                VjDynObject const* object = obj_ptr(raw_bits);
                return object && object->type_id != 0 ? object->type_id
                                                       : VJ_THROWN_VALUE_OBJECT;
            }
            if (vj_is_string(value)) return VJ_THROWN_VALUE_STRING;
            if (vj_is_int(value)) {
                // Native dynamic object handles may cross an `any` boundary
                // with the legacy INT tag. Keep them object-shaped for casts;
                // obj_ptr() already unwraps the tagged handle for field access.
                if (obj_ptr(vj_as_int(value))) {
                    return VJ_THROWN_VALUE_OBJECT;
                }
                return VJ_THROWN_VALUE_INT;
            }
            if (vj_is_double(value)) return VJ_THROWN_VALUE_FLOAT;
            if (vj_is_bool(value)) return VJ_THROWN_VALUE_BOOL;
            if (vj_is_array(value)) return VJ_THROWN_VALUE_ARRAY;
            if (vj_is_null(value)) return VJ_THROWN_VALUE_NULL;
            uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
            if (tag == VJ_TAG_FUNCTION || tag == VJ_TAG_CLOSURE) {
                return VJ_THROWN_VALUE_FUNCTION;
            }
            if (tag == VJ_TAG_OBJECT) {
                VjObj const* object_header =
                    native_pointer_from_bits<VjObj>(value.bits & VJ_PAYLOAD_MASK);
                if (object_header && object_header->type == VJ_OBJ_JSON) {
                    VjJsonObject const* json_object =
                        native_pointer_from_bits<VjJsonObject>(value.bits & VJ_PAYLOAD_MASK);
                    if (json_object && json_object->json && vj_json_is_array(json_object->json)) {
                        return VJ_THROWN_VALUE_ARRAY;
                    }
                    return VJ_THROWN_VALUE_OBJECT;
                }
                // A tagged object handle is safe to probe. Preserve typed
                // struct identity for dynamic IR_TYPE_IS checks, matching the
                // VM's VjObject.type_id path.
                VjDynObject const* object = obj_ptr(raw_bits);
                if (object && object->type_id != 0) {
                    return object->type_id;
                }
            }
            return VJ_THROWN_VALUE_OBJECT;
    }
}

static void native_clear_exception_value(void) {
    if (g_native_pending_rethrow) return;
    native_release_json_dynamic_value(&g_native_exception_ownership);
    g_native_exception_array = 0;
    native_cleanup_if_no_async_roots();
}

static int64_t native_pack_value_bits(VjValue value) {
    return (int64_t)value.bits;
}

static VjNativeString* native_json_empty_string(void) {
    return make_native_string("", 0);
}

static VjNativeString* native_json_default_text(const char* text) {
    return make_native_string_cstr(text ? text : "");
}

static VjString* native_alloc_vj_string(const char* chars, size_t length) {
    if (length > UINT32_MAX || length > SIZE_MAX - sizeof(VjString) - 1) {
        return nullptr;
    }
    if (!vj::runtime::l5_native_allocation_permitted_impl()) return nullptr;
    VjString* str = (VjString*)vj_heap_alloc(sizeof(VjString) + length + 1);
    if (!str) {
        return nullptr;
    }
    str->obj.type = VJ_OBJ_STRING;
    str->obj.is_marked = false;
    str->obj.next = nullptr;
    str->length = (uint32_t)length;
    // VjValue equality uses the cached FNV-1a hash as its first string
    // comparison guard. Native strings cross into VM code as ordinary
    // VjString values, so they must carry the same hash contract as strings
    // allocated by the VM; leaving this at zero makes equal native/VM strings
    // compare unequal and breaks route matching and map lookups.
    uint32_t hash = 2166136261U;
    for (size_t index = 0; index < length; ++index) {
        hash ^= static_cast<uint8_t>(chars ? chars[index] : 0);
        hash *= 16777619U;
    }
    str->hash = hash;
    if (length > 0 && chars) {
        memcpy(str->chars, chars, length);
    }
    str->chars[length] = '\0';
    if (!native_register_boxed_object((VjObj*)str)) {
        vj_heap_free(str);
        return nullptr;
    }
    return str;
}

static VjArray* native_alloc_vj_array(size_t initial_capacity) {
    size_t const capacity = initial_capacity > 0 ? initial_capacity : 4;
    if (capacity > SIZE_MAX / sizeof(VjValue) ||
        capacity > SIZE_MAX / sizeof(NativeDynamicValueOwnership)) {
        return nullptr;
    }
    if (!vj::runtime::l5_native_allocation_permitted_impl()) return nullptr;
    VjArray* arr = new (std::nothrow) VjArray{};
    if (!arr) {
        return nullptr;
    }
    arr->obj.type = VJ_OBJ_ARRAY;
    arr->obj.is_marked = false;
    arr->obj.next = nullptr;
    arr->count = 0;
    auto* storage = new (std::nothrow) NativeBoxedArrayStorage{};
    if (!storage) {
        delete arr;
        return nullptr;
    }
    storage->elements.resize(capacity);
    storage->ownership.resize(capacity);
    arr->storage = storage;
    sync_native_boxed_array_views(arr);
    if (!native_register_boxed_object((VjObj*)arr)) {
        delete storage;
        delete arr;
        return nullptr;
    }
    return arr;
}

static bool native_vj_array_push(VjArray* arr, VjValue value, bool retain_stored_root) {
    if (!arr) {
        return false;
    }
    NativeDynamicValueOwnership replacement;
    bool const retained =
        retain_stored_root
            ? native_retain_stored_json_dynamic_value(
                  value, &replacement,
                  native_stored_value_is_root(native_pack_value_bits(vj_value_obj((VjObj*)arr))))
            : native_retain_json_dynamic_value(value, &replacement);
    if (!retained) {
        return false;
    }
    if (arr->count >= arr->capacity) {
        size_t const next_capacity = arr->capacity > 0 ? arr->capacity * 2 : 4;
        if (next_capacity < arr->capacity ||
            next_capacity > SIZE_MAX / sizeof(VjValue) ||
            next_capacity > SIZE_MAX / sizeof(NativeDynamicValueOwnership)) {
            native_release_json_dynamic_value(&replacement);
            return false;
        }

        NativeBoxedArrayStorage* storage = native_boxed_array_storage(arr);
        storage->elements.resize(next_capacity);
        storage->ownership.resize(next_capacity);
        sync_native_boxed_array_views(arr);
    }
        arr->elements[arr->count] = value;
        arr->ownership[arr->count] = replacement;
        arr->count++;
    return true;
}

namespace vj::runtime {

bool native_retain_stored_json_dynamic_value_impl(
    uint64_t value_bits, NativeDynamicValueOwnership* ownership, bool parent_stored_root,
    bool force_runtime_root, bool interface_root) {
    return native_retain_stored_json_dynamic_value(native_unpack_value_bits((int64_t)value_bits), ownership, parent_stored_root,
                                                    force_runtime_root, interface_root);
}

bool native_global_store_impl(int64_t* slot, int64_t value_bits) {
    if (!slot) return false;

    NativeDynamicValueOwnership replacement{};
    if (native_value_is_aggregate_root_candidate(value_bits) &&
        !native_retain_stored_json_dynamic_value(
            native_unpack_value_bits(value_bits), &replacement, false, true, false)) {
        return false;
    }

    NativeDynamicValueOwnership previous{};
    {
        std::lock_guard<std::mutex> const guard(native_global_value_roots_lock());
        auto const found = native_global_value_roots().find(
            reinterpret_cast<uintptr_t>(slot));
        if (found == native_global_value_roots().end()) {
            native_global_value_roots().emplace(
                reinterpret_cast<uintptr_t>(slot), replacement);
        } else {
            previous = found->second;
            found->second = replacement;
        }
        *slot = value_bits;
    }
    native_release_json_dynamic_value(&previous);
    return true;
}

void native_release_json_dynamic_value_impl(NativeDynamicValueOwnership* ownership) {
    native_release_json_dynamic_value(ownership);
}

void native_register_runtime_cleanup_impl(void) {
    native_register_runtime_cleanup();
}

bool native_collection_aggregate_handle_exists_impl(int64_t value_bits) {
    return arr_ptr(value_bits) != nullptr || obj_ptr(value_bits) != nullptr;
}

void* native_collection_array_new_impl(size_t initial_capacity) {
    return native_alloc_vj_array(initial_capacity);
}

bool native_collection_array_push_impl(void* array, int64_t value_bits) {
    return native_vj_array_push(static_cast<VjArray*>(array),
                                native_unpack_value_bits(value_bits));
}

int64_t native_collection_array_return_impl(void* array) {
    if (!array) return native_pack_value_bits(vj_value_null());
    return native_track_returned_aggregate(
        native_pack_value_bits(vj_value_obj(static_cast<VjObj*>(array))));
}

}  // namespace vj::runtime

static VjJsonObject* native_wrap_json_handle(VjJsonValue* json) {
    if (!json) {
        return nullptr;
    }
    VjJsonObject* obj = new (std::nothrow) VjJsonObject{};
    if (!obj) {
        vj_json_free(json);
        return nullptr;
    }
    auto* storage = new (std::nothrow) NativeJsonDynamicStorage{};
    if (!storage) {
        vj_json_free(json);
        delete obj;
        return nullptr;
    }
    obj->obj.type = VJ_OBJ_JSON;
    obj->obj.is_marked = false;
    obj->obj.next = nullptr;
    obj->json = json;
    obj->dynamic_count = 0;
    obj->dynamic_capacity = 0;
    obj->dynamic_storage = storage;
    sync_native_json_dynamic_views(obj);
    if (!native_register_boxed_object((VjObj*)obj)) {
        vj_json_free(json);
        delete storage;
        delete obj;
        return nullptr;
    }
    return obj;
}

static VjValue* native_dynamic_object_value(VjJsonObject* object, const char* key) {
    if (!object || !key) return nullptr;
    for (size_t i = 0; i < object->dynamic_count; i++) {
        if (object->dynamic_keys[i] && strcmp(object->dynamic_keys[i]->chars, key) == 0) {
            return &object->dynamic_values[i];
        }
    }
    return nullptr;
}

static bool native_set_dynamic_object_value(VjJsonObject* object, const char* key,
                                             VjValue value) {
    if (!object || !key) return false;
    VjValue* existing = native_dynamic_object_value(object, key);
    if (existing) {
        if (existing->bits == value.bits) return true;
        size_t const index = (size_t)(existing - object->dynamic_values);
        NativeDynamicValueOwnership replacement;
        if (!native_retain_stored_json_dynamic_value(
                value, &replacement,
                native_stored_value_is_root(
                    native_pack_value_bits(vj_value_obj((VjObj*)object))))) {
            return false;
        }
        bool const released_runtime_root = object->dynamic_ownership[index].runtime_root;
        native_release_json_dynamic_value(&object->dynamic_ownership[index]);
        *existing = value;
        object->dynamic_ownership[index] = replacement;
        if (released_runtime_root) native_cleanup_if_no_async_roots();
        return true;
    }
    if (object->dynamic_count == object->dynamic_capacity) {
        size_t const next = object->dynamic_capacity ? object->dynamic_capacity * 2 : 4;
        if (next < object->dynamic_capacity ||
            next > SIZE_MAX / sizeof(VjString*) ||
            next > SIZE_MAX / sizeof(VjValue) ||
            next > SIZE_MAX / sizeof(NativeDynamicValueOwnership)) {
            return false;
        }
        NativeJsonDynamicStorage* storage = native_json_dynamic_storage(object);
        storage->keys.reserve(next);
        storage->values.reserve(next);
        storage->ownership.reserve(next);
        sync_native_json_dynamic_views(object);
    }
    VjString* string_key = native_alloc_vj_string(key, strlen(key));
    if (!string_key) return false;
    NativeDynamicValueOwnership ownership;
    if (!native_retain_stored_json_dynamic_value(
            value, &ownership,
            native_stored_value_is_root(native_pack_value_bits(vj_value_obj((VjObj*)object))))) {
        native_release_boxed_string(string_key);
        return false;
    }
    NativeJsonDynamicStorage* storage = native_json_dynamic_storage(object);
    storage->keys.push_back(string_key);
    storage->values.push_back(value);
    storage->ownership.push_back(ownership);
    object->dynamic_count++;
    sync_native_json_dynamic_views(object);
    return true;
}

static bool native_remove_dynamic_object_value(VjJsonObject* object, const char* key) {
    if (!object || !key) return false;
    NativeCleanupScopeGuard const cleanup_scope(false);
    for (size_t i = 0; i < object->dynamic_count; ++i) {
        if (!object->dynamic_keys[i] || strcmp(object->dynamic_keys[i]->chars, key) != 0) {
            continue;
        }
        bool const released_runtime_root = object->dynamic_ownership[i].runtime_root;
        native_release_json_dynamic_value(&object->dynamic_ownership[i]);
        native_release_boxed_string(object->dynamic_keys[i]);
        NativeJsonDynamicStorage* storage = native_json_dynamic_storage(object);
        storage->keys.erase(storage->keys.begin() + static_cast<ptrdiff_t>(i));
        storage->values.erase(storage->values.begin() + static_cast<ptrdiff_t>(i));
        storage->ownership.erase(storage->ownership.begin() + static_cast<ptrdiff_t>(i));
        object->dynamic_count--;
        sync_native_json_dynamic_views(object);
        if (released_runtime_root) native_cleanup_if_no_async_roots();
        return true;
    }
    return false;
}

static const char* native_vj_value_type_name(VjValue value) {
    if (vj_is_null(value)) return "null";
    if (vj_is_bool(value)) return "bool";
    if (vj_is_int(value)) return "int";
    if (vj_is_double(value)) return "float";
    if (vj_is_string(value)) return "string";
    if (vj_is_array(value)) return "array";
    // Native collection lowering may carry an array as an integer handle
    // rather than a NaN-boxed array value. Resolve that representation before
    // the integer branch can misclassify it.
    if (arr_ptr((int64_t)value.bits) || (vj_is_int(value) && arr_ptr(vj_as_int(value)))) {
        return "array";
    }
    if (vj_is_json(value)) return "json";
    if (vj_is_obj(value)) return "object";
    return "unknown";
}

namespace vj::runtime {

int64_t native_box_string_value_impl(const VjNativeString* value) {
    VjString* boxed =
        native_alloc_vj_string(value ? value->chars : "", value ? (size_t)value->length : 0);
    return native_pack_value_bits(boxed ? vj_value_obj((VjObj*)boxed) : vj_value_null());
}

int64_t native_box_wide_int_value_impl(int64_t value) {
    if (!l5_native_allocation_permitted_impl()) return native_null_bits_impl();
    auto* boxed = static_cast<VjInt64*>(vj_heap_calloc(1, sizeof(VjInt64)));
    if (!boxed) return native_null_bits_impl();
    boxed->obj.type = VJ_OBJ_INT64;
    boxed->obj.allocation_bytes = sizeof(VjInt64);
    boxed->value = value;
    if (!native_register_boxed_object(&boxed->obj)) {
        vj_heap_free(boxed);
        return native_null_bits_impl();
    }
    return native_pack_value_bits(vj_value_obj(&boxed->obj));
}

}  // namespace vj::runtime

static void* native_lookup_dispatch_symbol(const char* name) {
    return vj::runtime::native_dispatch_lookup_symbol_impl(name);
}

static bool native_lookup_dispatch_signature(const char* name, int64_t* param_count,
                                             bool* is_variadic, uint64_t* encoded_signature) {
    return vj::runtime::native_dispatch_lookup_signature_impl(
        name, param_count, is_variadic, encoded_signature);
}

static int64_t native_box_interface_dispatch_result(void* callable, int64_t result) {
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    if (!vj::runtime::native_closure_env_signature_impl(callable, &encoded_signature)) {
        const char* symbol = native_dispatch_callable_symbol(callable);
        if (!native_lookup_dispatch_signature_cached(callable, symbol, &param_count, &is_variadic,
                                                     &encoded_signature)) {
            return result;
        }
    }
    (void)param_count;
    (void)is_variadic;

    uint64_t const return_category = (encoded_signature >> 60) & 0x7U;
    switch (return_category) {
        case 0:
            return native_pack_value_bits(vj_value_bool(result != 0));
        case 1:
            return native_pack_value_bits(vj_value_int(result));
        case 2: {
            double value = 0.0;
            uint64_t bits = static_cast<uint64_t>(result);
            memcpy(&value, &bits, sizeof(value));
            return native_pack_value_bits(vj_value_double(value));
        }
        case 3:
            return vj_box_string_value(
                native_pointer_from_bits<const VjNativeString>(static_cast<uintptr_t>(result)));
        case 4:
        case 6:
            return vj_box_any_value_bits(result);
        case 5:
            return native_pack_value_bits(vj_value_null());
        case 7:
            // Async wrappers may expose an Any return ABI while their
            // lowered body still returns a raw i1. Preserve already-boxed
            // values, but normalize the only raw scalar representation that
            // can cross this boundary without a tag.
            if ((result == 0 || result == 1) &&
                !vj_is_bool(native_unpack_value_bits(result))) {
                return native_pack_value_bits(vj_value_bool(result != 0));
            }
            return result;
        default:
            return vj_box_any_value_bits(result);
    }
}

static bool native_dispatch_invoke_words(void* callable, int64_t arg_count, const uint64_t* args,
                                         const char* source_name) {
    if (!callable) {
        native_dispatch_failure_set("resolution_error", 1, "UNSUPPORTED_DISPATCH_TARGET",
                                    "Native dispatch target could not be resolved",
                                    source_name ? source_name : "", 0);
        return false;
    }

    switch (arg_count) {
        case 0:
            ((void (*)(void))callable)();
            return true;
        case 1:
            ((void (*)(uintptr_t))callable)((uintptr_t)args[0]);
            return true;
        case 2:
            ((void (*)(uintptr_t, uintptr_t))callable)((uintptr_t)args[0], (uintptr_t)args[1]);
            return true;
        case 3:
            ((void (*)(uintptr_t, uintptr_t, uintptr_t))callable)((uintptr_t)args[0], (uintptr_t)args[1],
                                                                  (uintptr_t)args[2]);
            return true;
        case 4:
            ((void (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t))callable)(
                (uintptr_t)args[0], (uintptr_t)args[1], (uintptr_t)args[2], (uintptr_t)args[3]);
            return true;
        case 5:
            ((void (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t))callable)(
                (uintptr_t)args[0], (uintptr_t)args[1], (uintptr_t)args[2], (uintptr_t)args[3],
                (uintptr_t)args[4]);
            return true;
        case 6:
            ((void (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t))callable)(
                (uintptr_t)args[0], (uintptr_t)args[1], (uintptr_t)args[2], (uintptr_t)args[3],
                (uintptr_t)args[4], (uintptr_t)args[5]);
            return true;
        default:
            native_dispatch_failure_set("resolution_error", 1, "UNSUPPORTED_DISPATCH_ARITY",
                                        "Native dispatch currently supports up to 6 packed arguments",
                                        source_name ? source_name : "", 0);
            return false;
    }
}

static bool native_dispatch_collect_and_invoke(void* callable, int64_t arg_count,
                                               const char* source_name, va_list args_list) { // NOLINT(readability-non-const-parameter)
    if (arg_count < 0) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_DISPATCH_ARG_COUNT",
                                    "Native dispatch received a negative argument count",
                                    source_name ? source_name : "", 0);
        return false;
    }

    uint64_t packed_args[6] = {0, 0, 0, 0, 0, 0};
    int64_t const read_count = arg_count > 6 ? 6 : arg_count;
    for (int64_t i = 0; i < read_count; i++) {
        packed_args[i] = va_arg(args_list, uint64_t);
    }
    for (int64_t i = 6; i < arg_count; i++) {
        (void)va_arg(args_list, uint64_t);
    }
    if (!native_dispatch_scalar_arguments_valid(callable,
            reinterpret_cast<const int64_t*>(packed_args), read_count, source_name)) return false;
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    if (native_lookup_dispatch_signature_cached(callable, source_name, &param_count, &is_variadic,
                                                &encoded_signature)) {
        int64_t const fixed_count = is_variadic && param_count > 0 ? param_count - 1 : param_count;
        for (int64_t i = 0; i < fixed_count && i < read_count; ++i) {
            uint64_t const abi_category = (encoded_signature >> (8 + (i * 3))) & 0x7U;
            if (abi_category == 1 && native_dispatch_word_is_boxed_int(packed_args[i])) {
                packed_args[i] = (uint64_t)vj_unbox_int_value((int64_t)packed_args[i]);
            } else if (abi_category == 3 && native_dispatch_word_is_boxed_string(packed_args[i])) {
                packed_args[i] = (uint64_t)(uintptr_t)
                    vj_unbox_string_value((int64_t)packed_args[i]);
            } else if (abi_category == 4 || abi_category == 6) {
                packed_args[i] = native_dispatch_word_normalize_pointer(packed_args[i]);
            }
        }
    }
    if (is_variadic && param_count > 0) {
        int64_t const fixed_count = param_count - 1;
        if (arg_count < fixed_count || fixed_count >= 6) {
            native_dispatch_failure_set(
                "resolution_error", 1, "INVALID_DISPATCH_ARG_COUNT",
                "Native variadic dispatch does not satisfy the fixed parameter count",
                source_name ? source_name : "", 0);
            return false;
        }
        int64_t packed_array = vj_array_new();
        for (int64_t i = fixed_count; i < read_count; ++i) {
            packed_array = vj_array_push(packed_array, (int64_t)packed_args[i]);
        }
        packed_args[fixed_count] = (uint64_t)packed_array;
        return native_dispatch_invoke_words(callable, param_count, packed_args, source_name);
    }
    return native_dispatch_invoke_words(callable, arg_count, packed_args, source_name);
}

static bool native_dispatch_invoke_fixed_words_with_signature(
    void* callable, int64_t arg_count, uint64_t* packed_args, const char* source_name,
    int64_t param_count, bool is_variadic, uint64_t encoded_signature, bool signature_found) {
    if (!native_dispatch_scalar_arguments_valid(callable,
            reinterpret_cast<const int64_t*>(packed_args), arg_count, source_name)) return false;
    if (signature_found) {
        int64_t const fixed_count = is_variadic && param_count > 0 ? param_count - 1 : param_count;
        for (int64_t i = 0; i < fixed_count && i < arg_count; ++i) {
            uint64_t const abi_category = (encoded_signature >> (8 + (i * 3))) & 0x7U;
            if (abi_category == 1 && native_dispatch_word_is_boxed_int(packed_args[i])) {
                packed_args[i] = (uint64_t)vj_unbox_int_value((int64_t)packed_args[i]);
            } else if (abi_category == 3 && native_dispatch_word_is_boxed_string(packed_args[i])) {
                packed_args[i] = (uint64_t)(uintptr_t)
                    vj_unbox_string_value((int64_t)packed_args[i]);
            } else if (abi_category == 4 || abi_category == 6) {
                packed_args[i] = native_dispatch_word_normalize_pointer(packed_args[i]);
            }
        }
    }
    return native_dispatch_invoke_words(callable, arg_count, packed_args, source_name);
}

static bool native_dispatch_invoke_fixed_words(void* callable, int64_t arg_count,
                                               uint64_t* packed_args,
                                               const char* source_name) {
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    bool const signature_found = native_lookup_dispatch_signature_cached(
        callable, source_name, &param_count, &is_variadic, &encoded_signature);
    return native_dispatch_invoke_fixed_words_with_signature(
        callable, arg_count, packed_args, source_name, param_count, is_variadic,
        encoded_signature, signature_found);
}

namespace vj::runtime {

bool native_task_callable_bits_acceptable_impl(int64_t bits) {
    return native_callable_bits_acceptable(bits);
}

void* native_task_callable_bits_to_target_impl(int64_t bits) {
    return native_callable_bits_to_target(bits);
}

int64_t native_task_box_int_impl(int64_t value) {
    return static_cast<int64_t>(native_pack_value_bits(vj_value_int(value)));
}

int64_t native_task_box_interface_dispatch_result_impl(void* callable, int64_t result) {
    return native_box_interface_dispatch_result(callable, result);
}

bool native_task_async_error_value_impl(void* error, uint64_t* out_value_bits) {
    return native_async_error_value(error, out_value_bits);
}

}  // namespace vj::runtime

namespace vj::runtime {

bool native_call_handler_impl(const VjNativeString* handler_name, int64_t arg_count,
                              va_list args_list) {
    native_dispatch_failure_clear_state();

    const char* handler_chars = handler_name ? handler_name->chars : "";
    void* callable = native_lookup_dispatch_symbol(handler_chars);
    if (!callable) {
        char message[512];
        int const written =
            snprintf(message, sizeof(message), "Handler not found: %s", handler_chars);
        native_dispatch_failure_set("resolution_error", 1, "HANDLER_NOT_FOUND",
                                    (written > 0 && (size_t)written < sizeof(message))
                                        ? message
                                        : "Handler not found",
                                    handler_chars, 0);
        return false;
    }

    bool const ok =
        native_dispatch_collect_and_invoke(callable, arg_count, handler_chars, args_list);
    return ok;
}

}  // namespace vj::runtime

namespace vj::runtime {

static bool native_closure_env_is(const void* ptr) {
    return vj::runtime::native_closure_env_is_impl(ptr);
}

static void* native_callable_storage_pointer(int64_t value) {
    return vj::runtime::native_callable_storage_pointer_impl(value);
}

static void* native_closure_env_function(void* ptr) {
    return vj::runtime::native_closure_env_function_impl(ptr);
}

}  // namespace vj::runtime

namespace vj::runtime {

static bool native_abi_dispatch_signature(void* fn, int64_t arg_count, const uint64_t* args,
                                          uint64_t encoded_signature, uint64_t* out_result);

const char* native_closure_dispatch_callable_symbol_impl(void* callable) {
    return native_dispatch_callable_symbol(callable);
}

bool native_closure_lookup_dispatch_signature_impl(const char* name, int64_t* param_count,
                                                   bool* is_variadic,
                                                   uint64_t* encoded_signature) {
    return native_lookup_dispatch_signature(name, param_count, is_variadic, encoded_signature);
}

bool native_closure_dispatch_word_is_boxed_int_impl(uint64_t word) {
    return native_dispatch_word_is_boxed_int(word);
}

bool native_closure_dispatch_word_is_boxed_string_impl(uint64_t word) {
    return native_dispatch_word_is_boxed_string(word);
}

uint64_t native_closure_dispatch_word_normalize_pointer_impl(uint64_t word) {
    return native_dispatch_word_normalize_pointer(word);
}

bool native_closure_abi_dispatch_signature_impl(void* fn, int64_t arg_count, const uint64_t* args,
                                               uint64_t encoded_signature, uint64_t* out_result) {
    return native_abi_dispatch_signature(fn, arg_count, args, encoded_signature, out_result);
}

int64_t native_closure_track_and_return_value_impl(int64_t value_bits) {
    return native_track_and_return_value(value_bits);
}

void native_closure_argument_scope_begin_impl(const int64_t* values, int64_t count) {
    vj_native_argument_scope_begin(values, count);
}

void native_closure_argument_scope_end_impl(const int64_t* values, int64_t count) {
    vj_native_argument_scope_end(values, count);
}

int64_t native_closure_array_new_impl(void) {
    return vj_array_new();
}

int64_t native_closure_array_push_impl(int64_t array, int64_t value) {
    return vj_array_push(array, value);
}

int64_t native_closure_unbox_int_impl(int64_t value_bits) {
    return vj_unbox_int_value(value_bits);
}

const char* native_closure_unbox_string_impl(int64_t value_bits) {
    return reinterpret_cast<const char*>(vj_unbox_string_value(value_bits));
}


static double native_dispatch_bits_to_double(uint64_t bits) {
    double value = 0.0;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

extern "C++" {

template <typename T>
static T native_abi_argument(uint64_t bits) {
    if constexpr (std::is_same_v<T, double>) {
        return native_dispatch_bits_to_double(bits);
    } else if constexpr (std::is_pointer_v<T>) {
        return native_pointer_from_bits<std::remove_pointer_t<T>>((uintptr_t)bits);
    } else {
        return static_cast<T>(bits);
    }
}

template <typename Ret>
static uint64_t native_abi_return_bits(Ret value) {
    if constexpr (std::is_same_v<Ret, double>) {
        uint64_t bits = 0;
        memcpy(&bits, &value, sizeof(bits));
        return bits;
    } else if constexpr (std::is_pointer_v<Ret>) {
        return (uint64_t)(uintptr_t)value;
    } else {
        return (uint64_t)value;
    }
}

template <typename Ret, typename... Args>
static uint64_t native_abi_call_typed(void* fn, Args... args) {
    using Function = Ret (*)(Args...);
    Function typed_fn = reinterpret_cast<Function>(fn);
    if constexpr (std::is_void_v<Ret>) {
        typed_fn(args...);
        return 0;
    } else {
        Ret result = typed_fn(args...);
        return native_abi_return_bits(result);
    }
}

template <typename Ret>
static uint64_t native_abi_invoke_0(void* fn) {
    return native_abi_call_typed<Ret>(fn);
}

template <typename Ret, typename A0>
static uint64_t native_abi_invoke_1(void* fn, const uint64_t* args) {
    return native_abi_call_typed<Ret, A0>(fn, native_abi_argument<A0>(args[0]));
}

template <typename Ret, typename A0, typename A1>
static uint64_t native_abi_invoke_2(void* fn, const uint64_t* args) {
    return native_abi_call_typed<Ret, A0, A1>(
        fn, native_abi_argument<A0>(args[0]), native_abi_argument<A1>(args[1]));
}

template <typename Ret, typename A0, typename A1, typename A2>
static uint64_t native_abi_invoke_3(void* fn, const uint64_t* args) {
    return native_abi_call_typed<Ret, A0, A1, A2>(
        fn, native_abi_argument<A0>(args[0]), native_abi_argument<A1>(args[1]),
        native_abi_argument<A2>(args[2]));
}

template <typename Ret>
static bool native_abi_dispatch_three(void* fn, const uint64_t* args,
                                      const uint64_t* categories, uint64_t* out_result) {
    auto abi_class = [](uint64_t category) {
        if (category == 2) return 2U;
        if (category == 3 || category == 4 || category == 6) return 3U;
        return 0U;
    };
    uint64_t const key = (abi_class(categories[0]) << 6) |
                         (abi_class(categories[1]) << 3) | abi_class(categories[2]);
#define VJ_NATIVE_ABI_CASE3(C0, C1, C2, T0, T1, T2)                   \
    case ((C0) << 6) | ((C1) << 3) | (C2):                            \
        *out_result = native_abi_invoke_3<Ret, T0, T1, T2>(fn, args); \
        return true
    switch (key) {
        VJ_NATIVE_ABI_CASE3(0, 0, 0, uint64_t, uint64_t, uint64_t);
        VJ_NATIVE_ABI_CASE3(0, 0, 2, uint64_t, uint64_t, double);
        VJ_NATIVE_ABI_CASE3(0, 0, 3, uint64_t, uint64_t, const void*);
        VJ_NATIVE_ABI_CASE3(0, 2, 0, uint64_t, double, uint64_t);
        VJ_NATIVE_ABI_CASE3(0, 2, 2, uint64_t, double, double);
        VJ_NATIVE_ABI_CASE3(0, 2, 3, uint64_t, double, const void*);
        VJ_NATIVE_ABI_CASE3(0, 3, 0, uint64_t, const void*, uint64_t);
        VJ_NATIVE_ABI_CASE3(0, 3, 2, uint64_t, const void*, double);
        VJ_NATIVE_ABI_CASE3(0, 3, 3, uint64_t, const void*, const void*);
        VJ_NATIVE_ABI_CASE3(2, 0, 0, double, uint64_t, uint64_t);
        VJ_NATIVE_ABI_CASE3(2, 0, 2, double, uint64_t, double);
        VJ_NATIVE_ABI_CASE3(2, 0, 3, double, uint64_t, const void*);
        VJ_NATIVE_ABI_CASE3(2, 2, 0, double, double, uint64_t);
        VJ_NATIVE_ABI_CASE3(2, 2, 2, double, double, double);
        VJ_NATIVE_ABI_CASE3(2, 2, 3, double, double, const void*);
        VJ_NATIVE_ABI_CASE3(2, 3, 0, double, const void*, uint64_t);
        VJ_NATIVE_ABI_CASE3(2, 3, 2, double, const void*, double);
        VJ_NATIVE_ABI_CASE3(2, 3, 3, double, const void*, const void*);
        VJ_NATIVE_ABI_CASE3(3, 0, 0, const void*, uint64_t, uint64_t);
        VJ_NATIVE_ABI_CASE3(3, 0, 2, const void*, uint64_t, double);
        VJ_NATIVE_ABI_CASE3(3, 0, 3, const void*, uint64_t, const void*);
        VJ_NATIVE_ABI_CASE3(3, 2, 0, const void*, double, uint64_t);
        VJ_NATIVE_ABI_CASE3(3, 2, 2, const void*, double, double);
        VJ_NATIVE_ABI_CASE3(3, 2, 3, const void*, double, const void*);
        VJ_NATIVE_ABI_CASE3(3, 3, 0, const void*, const void*, uint64_t);
        VJ_NATIVE_ABI_CASE3(3, 3, 2, const void*, const void*, double);
        VJ_NATIVE_ABI_CASE3(3, 3, 3, const void*, const void*, const void*);
        default: return false;
    }
#undef VJ_NATIVE_ABI_CASE3
}

template <typename Ret>
static bool native_abi_dispatch_typed(void* fn, int64_t arg_count, const uint64_t* args,
                                      const uint64_t* categories, uint64_t* out_result) {
    if (arg_count == 0) {
        *out_result = native_abi_invoke_0<Ret>(fn);
        return true;
    }
    if (arg_count == 1) {
        switch (categories[0]) {
            case 2: *out_result = native_abi_invoke_1<Ret, double>(fn, args); return true;
            case 3:
            case 4:
            case 6: *out_result = native_abi_invoke_1<Ret, const void*>(fn, args); return true;
            default: *out_result = native_abi_invoke_1<Ret, uint64_t>(fn, args); return true;
        }
    }
    if (arg_count == 2) {
        switch ((categories[0] << 3) | categories[1]) {
            case (2 << 3) | 2: *out_result = native_abi_invoke_2<Ret, double, double>(fn, args); return true;
            case (2 << 3) | 3:
            case (2 << 3) | 4:
            case (2 << 3) | 6: *out_result = native_abi_invoke_2<Ret, double, const void*>(fn, args); return true;
            case (3 << 3) | 2:
            case (4 << 3) | 2:
            case (6 << 3) | 2: *out_result = native_abi_invoke_2<Ret, const void*, double>(fn, args); return true;
            case (3 << 3) | 3:
            case (3 << 3) | 4:
            case (4 << 3) | 3:
            case (4 << 3) | 4:
            case (3 << 3) | 6:
            case (4 << 3) | 6:
            case (6 << 3) | 3:
            case (6 << 3) | 4:
            case (6 << 3) | 6: *out_result = native_abi_invoke_2<Ret, const void*, const void*>(fn, args); return true;
            case (2 << 3) | 0:
            case (2 << 3) | 1: *out_result = native_abi_invoke_2<Ret, double, uint64_t>(fn, args); return true;
            case (0 << 3) | 2:
            case (1 << 3) | 2: *out_result = native_abi_invoke_2<Ret, uint64_t, double>(fn, args); return true;
            default: *out_result = native_abi_invoke_2<Ret, uint64_t, uint64_t>(fn, args); return true;
        }
    }
    if (arg_count == 3) {
        return native_abi_dispatch_three<Ret>(fn, args, categories, out_result);
    }
    return false;
}

static bool native_abi_dispatch_signature(void* fn, int64_t arg_count, const uint64_t* args,
                                          uint64_t encoded_signature, uint64_t* out_result) {
    if (!fn || !args || !out_result || arg_count < 0 || arg_count > 3) {
        return false;
    }

    uint64_t categories[6] = {0, 0, 0, 0, 0, 0};
    for (int64_t i = 0; i < arg_count; ++i) {
        categories[i] = (encoded_signature >> (8 + (i * 3))) & 0x7U;
    }

    uint64_t normalized[6] = {0, 0, 0, 0, 0, 0};
    for (int64_t i = 0; i < arg_count; ++i) {
        normalized[i] = args[i];
        if (categories[i] == 1 && native_dispatch_word_is_boxed_int(normalized[i])) {
            normalized[i] = (uint64_t)vj_unbox_int_value((int64_t)normalized[i]);
        } else if (categories[i] == 0 &&
                   vj_is_bool(native_unpack_value_bits((int64_t)normalized[i]))) {
            normalized[i] = (uint64_t)(vj_unbox_bool_value((int64_t)normalized[i]) ? 1 : 0);
        } else if (categories[i] == 2) {
            VjValue const value = native_unpack_value_bits((int64_t)normalized[i]);
            if (vj_is_int(value) || vj_is_bool(value)) {
                double numeric = vj_unbox_float_value((int64_t)normalized[i]);
                memcpy(&normalized[i], &numeric, sizeof(numeric));
            }
        } else if (categories[i] == 3 && native_dispatch_word_is_boxed_string(normalized[i])) {
            normalized[i] = (uint64_t)(uintptr_t)
                vj_unbox_string_value((int64_t)normalized[i]);
        } else if (categories[i] == 4 || categories[i] == 6) {
            normalized[i] = native_dispatch_word_normalize_pointer(normalized[i]);
        }
    }

    uint64_t const return_category = (encoded_signature >> 60) & 0x7U;
    switch (return_category) {
        case 0:
            return native_abi_dispatch_typed<bool>(fn, arg_count, normalized, categories,
                                                   out_result);
        case 2:
            return native_abi_dispatch_typed<double>(fn, arg_count, normalized, categories,
                                                     out_result);
        case 3:
        case 4:
        case 6:
            return native_abi_dispatch_typed<const void*>(fn, arg_count, normalized, categories,
                                                          out_result);
        case 5:
            return native_abi_dispatch_typed<void>(fn, arg_count, normalized, categories,
                                                   out_result);
        default:
            return native_abi_dispatch_typed<uint64_t>(fn, arg_count, normalized, categories,
                                                       out_result);
    }
}

}  // extern "C++"



}  // namespace vj::runtime

static int64_t native_closure_call_values(void* callable, int64_t user_arg_count,
                                          const int64_t* user_args, bool include_captures) {
    return vj::runtime::native_closure_call_values_runtime_impl(
        callable, user_arg_count, user_args, include_captures);
}

namespace vj::runtime {
static int64_t native_promise_handle_from_bits(int64_t bits) {
    // Promise values are tagged objects (see vj_js_promise_box_handle).
    return (int64_t)vj_js_promise_unbox_value_bits((uint64_t)bits);
}

static bool native_promise_call_host(void* ctx, uint64_t callable_bits, const uint64_t* args,
                                     int argc, uint64_t* out_bits) {
    (void)ctx;
    if (!out_bits) return false;
    *out_bits = 0;
    if (!native_callable_bits_acceptable((int64_t)callable_bits)) return false;
    void* target = native_callable_bits_to_target((int64_t)callable_bits);
    if (!target) return false;

    int64_t user_args[1] = {0};
    const int64_t* arg_ptr = nullptr;
    int64_t n = 0;
    if (argc > 0 && args) {
        user_args[0] = (int64_t)args[0];
        arg_ptr = user_args;
        n = 1;
    }

    g_native_pending_rethrow = false;
    const int64_t contract_error = native_closure_scalar_arguments_error_impl(target, arg_ptr, n);
    if (contract_error) {
        *out_bits = static_cast<uint64_t>(vj_box_any_value_bits(contract_error));
        return false;
    }
    // Already checked above. Return validation failures to the Promise owner
    // instead of longjmp across scheduler scopes or terminating without a catch.
    int64_t const result = native_closure_call_values_runtime_impl(target, n, arg_ptr, true);
    if (g_native_pending_rethrow) {
        *out_bits = (uint64_t)vj_box_any_value_bits(g_native_exception_array);
        g_native_pending_rethrow = false;
        g_native_pending_frame_popped = false;
        native_clear_exception_value();
        return false;
    }
    *out_bits = (uint64_t)vj_box_any_value_bits(result);
    return true;
}

static size_t native_event_loop_host_pump(size_t max_jobs) {
    // Match the VM host pump: only ready native task fibers. libuv is owned by
    // vj_event_loop_drain_until_idle / drain_once so we do not nest UV here.
    return vj::runtime::native_task_pump_ready_impl(max_jobs);
}

#if defined(__GNUC__) || defined(__clang__)
extern "C" VjVM* vj_vm_current(void) __attribute__((weak));
#else
extern "C" VjVM* vj_vm_current(void);
#endif

static void native_promise_ensure_host(void) {
    // VM-owned requests already have the VM task pump installed. Native
    // Promise creation is also used by VM async handlers; replacing the
    // process-global hook here would make later owner checkpoints pump the
    // standalone native queue instead of the current VM activation queue.
    // Standalone native executables have no current VM and still install the
    // native host pump through this initialization path.
    if (!vj_vm_current || !vj_vm_current()) {
        vj_event_loop_set_host_pump(native_event_loop_host_pump);
    }
    vj_js_promise_set_call_host(native_promise_call_host, nullptr);
}

// Native throw wraps the payload in an exception array; language Promise
// rejection reasons must be the original thrown value (VM / Node parity).
static uint64_t native_promise_reject_reason_bits(uint64_t error_bits) {
    if (error_bits == 0) return error_bits;
    int64_t array = native_unwrap_handle_bits((int64_t)error_bits);
    if (!array) array = (int64_t)error_bits;
    if (vj_array_len(array) < 2) return error_bits;
    VjValue const type_slot = native_unpack_value_bits(vj_array_get_at(array, 0));
    if (!vj_is_int(type_slot)) return error_bits;
    return (uint64_t)vj_array_get_at(array, 1);
}

namespace {

struct NativeTaskToPromiseState {
    VjJsPromiseHandle promise = 0;
};

static void native_on_task_to_promise_complete(void* result, void* error, void* user_data) {
    auto* state = static_cast<NativeTaskToPromiseState*>(user_data);
    if (!state) return;
    if (error) {
        uint64_t reason_bits = 0;
        if (!native_async_error_value(error, &reason_bits) || reason_bits == 0) {
            reason_bits = (uint64_t)vj_box_any_value_bits(0);
        } else {
            reason_bits = native_promise_reject_reason_bits(reason_bits);
        }
        (void)vj_js_promise_reject(state->promise, reason_bits);
    } else if (result) {
        (void)vj_js_promise_resolve(state->promise, *static_cast<uint64_t*>(result));
    } else {
        (void)vj_js_promise_reject(state->promise, 0);
    }
    vj_js_promise_release(state->promise);
    delete state;
}

static VjJsPromiseHandle native_promise_from_task_handle(VjNativeTaskHandle task_handle) {
    VjFuture* const task_future = vj::runtime::native_task_future_impl(task_handle);
    if (!task_future) return 0;

    VjJsPromiseHandle const promise = vj_js_promise_create();
    if (promise <= 0) return 0;

    // Keep the original task future attached to the Promise so native await
    // can suspend directly on it. The completion callback below still settles
    // the public Promise; this association prevents a second await bridge from
    // being allocated for the same task completion.
    if (!vj::runtime::js_promise_bind_native_future_impl(promise, task_future)) {
        vj_js_promise_release(promise);
        return 0;
    }

    if (vj_future_is_complete(task_future)) {
        uint64_t value_bits = 0;
        void* error = nullptr;
        VjFutureWaitResult const wait_result =
            vj_future_wait_for(task_future, 0, &value_bits, &error);
        if (wait_result == VJ_FUTURE_WAIT_RESOLVED) {
            (void)vj_js_promise_resolve(promise, value_bits);
        } else {
            uint64_t reason_bits = 0;
            if (error) {
                (void)native_async_error_value(error, &reason_bits);
                reason_bits = native_promise_reject_reason_bits(reason_bits);
            }
            (void)vj_js_promise_reject(promise, reason_bits);
        }
        return promise;
    }

    auto* state = new (std::nothrow) NativeTaskToPromiseState{};
    if (!state) {
        vj_js_promise_release(promise);
        return 0;
    }
    state->promise = promise;
    vj_js_promise_retain(promise);
    vj_future_on_complete(task_future, native_on_task_to_promise_complete, state);
    return promise;
}


}  // namespace

}  // namespace vj::runtime

namespace vj::runtime {

bool native_http_frame_handler_abi_v2_is_eligible(int64_t callable_bits) {
    if (!native_callable_bits_acceptable(callable_bits)) return false;
    void* const callable = native_callable_bits_to_target(callable_bits);
    if (!callable) return false;
    const char* const symbol = native_dispatch_callable_symbol(callable);
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    return native_lookup_dispatch_signature_cached(
               callable, symbol, &param_count, &is_variadic, &encoded_signature) &&
           native_http_frame_handler_abi_v2_signature_matches(
               param_count, is_variadic, encoded_signature);
}

static bool native_http_frame_closure_signature_matches(int64_t callable_bits,
                                                         void** closure_out) {
    if (!closure_out) return false;
    *closure_out = nullptr;
    VjValue const callable_value = native_unpack_value_bits(callable_bits);
    uint64_t const tag = (callable_value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if ((callable_value.bits & VJ_QNAN_TAG_MASK) != VJ_QNAN || tag != VJ_TAG_CLOSURE) return false;
    void* const closure = native_pointer_from_bits<void>(callable_value.bits & VJ_PAYLOAD_MASK);
    if (!native_closure_env_is(closure)) return false;

    void* target = nullptr;
    const int64_t* captures = nullptr;
    int64_t capture_count = 0;
    uint64_t signature = 0;
    if (!native_closure_env_capture_info_impl(closure, &target, &captures, &capture_count) ||
        !target || capture_count < 0 ||
        !native_closure_env_signature_impl(closure, &signature)) {
        return false;
    }
    uint64_t const parameter_count = signature & 0xffU;
    if (parameter_count != static_cast<uint64_t>(capture_count) + 2U ||
        ((signature >> 60) & 0x7U) != 5U) {
        return false;
    }
    for (uint64_t index = 0; index < 2; ++index) {
        uint64_t const category = (signature >>
                                   (8 + ((capture_count + static_cast<int64_t>(index)) * 3))) &
                                  0x7U;
        if (category != 7U) return false;
    }
    *closure_out = closure;
    return true;
}

bool native_http_frame_closure_abi_v2_is_eligible(int64_t callable_bits) {
    void* closure = nullptr;
    return native_http_frame_closure_signature_matches(callable_bits, &closure);
}

struct NativeFrameClosureHandlerBoundaryContext {
    void* closure;
    vj::runtime::VjHttpRequestFrame* request;
    vj::runtime::VjHttpResponseSink* response;
};

static bool native_invoke_frame_closure_handler_boundary(void* opaque) {
    auto* const context = static_cast<NativeFrameClosureHandlerBoundaryContext*>(opaque);
    if (!context || !context->closure || !context->request || !context->response) return false;
    int64_t const user_args[2] = {
        static_cast<int64_t>(reinterpret_cast<uintptr_t>(context->request) |
                             vj::runtime::VJ_HTTP_DIRECT_REQUEST_TAG),
        static_cast<int64_t>(reinterpret_cast<uintptr_t>(context->response) |
                             vj::runtime::VJ_HTTP_DIRECT_RESPONSE_TAG),
    };
    (void)native_closure_call_values_runtime_impl(context->closure, 2, user_args, true);
    return true;
}

bool native_call_http_frame_closure_impl(
    int64_t callable_bits, vj::runtime::VjHttpRequestFrame* request,
    vj::runtime::VjHttpResponseSink* response) {
    native_dispatch_failure_clear_state();
    if (!request || !response) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_HTTP_HANDLER_ABI",
                                    "HTTP closure handler requires non-null frame and sink",
                                    "", 0);
        return false;
    }
    void* closure = nullptr;
    if (!native_http_frame_closure_signature_matches(callable_bits, &closure)) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_HTTP_HANDLER_ABI",
                                    "HTTP closure handler does not have the frame/sink ABI",
                                    "", 0);
        return false;
    }
    NativeFrameClosureHandlerBoundaryContext context{closure, request, response};
    return native_dispatch_invoke_with_exception_boundary(
        native_invoke_frame_closure_handler_boundary, &context, "vj_http_frame_closure");
}

int64_t native_interface_call_values_impl(void* interface_value, int64_t interface_id,
                                          int64_t method_index, int64_t arg_count,
                                          const int64_t* args) {
    if (!interface_value || interface_id < 0 || method_index < 0 || arg_count < 0 ||
        (arg_count > 0 && !args)) {
        return 0;
    }

    VjNativeInterface const* value = static_cast<VjNativeInterface*>(interface_value);
    if (value->interface_id != (uint32_t)interface_id ||
        (uint64_t)method_index >= value->method_count || !value->methods ||
        !value->methods[method_index].callable) {
        return 0;
    }

    if (arg_count >= INT64_MAX) {
        return 0;
    }
    int64_t const total_count = arg_count + 1;
    std::vector<int64_t> call_args;
    try {
        call_args.resize(static_cast<size_t>(total_count));
    } catch (const std::bad_alloc&) {
        return 0;
    }
    call_args[0] = value->data;
    if (arg_count > 0) {
        std::memcpy(call_args.data() + 1, args, static_cast<size_t>(arg_count) * sizeof(int64_t));
    }
    int64_t const result = native_closure_call_values(value->methods[method_index].callable,
                                                      total_count, call_args.data(), true);
    if (!native_returned_value_is_registered(result)) {
        native_track_returned_aggregate(result);
    }
    return result;
}

int64_t native_interface_call_values_dynamic_impl(void* interface_value, int64_t interface_id,
                                                  int64_t method_index, int64_t arg_count,
                                                  const int64_t* args) {
    int64_t const result = native_interface_call_values_impl(interface_value, interface_id,
                                                             method_index, arg_count, args);
    if (!interface_value || interface_id < 0 || method_index < 0 ||
        method_index >= static_cast<int64_t>(static_cast<VjNativeInterface*>(interface_value)
                                                 ->method_count)) {
        return result;
    }
    VjNativeInterface const* value = static_cast<VjNativeInterface*>(interface_value);
    if (!value->methods || !value->methods[method_index].callable) {
        return result;
    }
    return native_box_interface_dispatch_result(value->methods[method_index].callable, result);
}

void* native_interface_wrap_impl(int64_t concrete, int64_t interface_id, int64_t method_count,
                                 void* const* methods) {
    if (interface_id < 0 || method_count < 0 ||
        (method_count > 0 && !methods) || method_count > UINT32_MAX) {
        return nullptr;
    }
    VjNativeInterface* value = static_cast<VjNativeInterface*>(
        vj_heap_calloc(1, sizeof(VjNativeInterface)));
    if (!value) return nullptr;
    native_register_runtime_cleanup();
    value->interface_id = (uint32_t)interface_id;
    value->method_count = (uint32_t)method_count;
    value->refs = 1;
    value->data = concrete;
    auto* method_storage = new (std::nothrow) NativeInterfaceMethodStorage{};
    if (!method_storage) {
        vj_heap_free(value);
        return nullptr;
    }
    value->method_storage = method_storage;
    if (!native_retain_stored_json_dynamic_value(
            native_unpack_value_bits(concrete), &value->concrete_ownership, false, true, true)) {
        delete method_storage;
        vj_heap_free(value);
        return nullptr;
    }
    if (method_count > 0) {
        method_storage->methods.resize((size_t)method_count);
        sync_native_interface_method_view(value);
        if (!value->methods) {
            native_release_json_dynamic_value(&value->concrete_ownership);
            delete method_storage;
            vj_heap_free(value);
            return nullptr;
        }
        for (int64_t i = 0; i < method_count; ++i) {
            value->methods[i].callable = methods[i];
            vj_closure_retain(methods[i]);
        }
    }
    native_register_interface(value);
    return value;
}

}  // namespace vj::runtime

namespace vj::runtime {

bool native_call_fn_impl(int64_t callable_bits, int64_t arg_count, va_list args_list) {
    native_dispatch_failure_clear_state();

    if (!native_callable_bits_acceptable(callable_bits)) {
        native_dispatch_failure_set("resolution_error", 1, "NON_CALLABLE_DISPATCH_TARGET",
                                    "Dispatch target is not callable", "", 0);
        return false;
    }

    void* callable = native_callable_bits_to_target(callable_bits);
    if (!callable) {
        native_dispatch_failure_set("resolution_error", 1, "NON_CALLABLE_DISPATCH_TARGET",
                                    "Dispatch target is not callable", "", 0);
        return false;
    }

    bool const ok = native_dispatch_varargs(callable, arg_count, args_list);
    return ok;
}

bool native_call_fn2_impl(int64_t callable_bits, int64_t first_bits, int64_t second_bits) {
    native_dispatch_failure_clear_state();

    // The integrated listener can cross from native transport code into a
    // managed VM function value without passing through the VM stdlib
    // dispatch builtin. Keep that boundary in the VM's installed tier when a
    // current VM owns the callable; only raw native targets continue below.
    if (vj_vm_try_native_dispatch_function_value_impl != nullptr) {
        int const vm_dispatch = vj_vm_try_native_dispatch_function_value_impl(
            callable_bits, first_bits, second_bits);
        if (vm_dispatch != 0) return vm_dispatch > 0;
    }

    // A native closure is a closure environment, not a code pointer. The
    // request/response route fallback reaches this generic two-argument call
    // when a handler captures application state (for example, the database
    // URL). Treating the environment payload as an executable address drops
    // the capture and jumps into heap storage. Reuse the closure runtime so it
    // prepends captures, applies the generated ABI signature, and invokes the
    // actual function target.
    VjValue const callable_value = native_unpack_value_bits(callable_bits);
    uint64_t const callable_tag = (callable_value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if ((callable_value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN &&
        callable_tag == VJ_TAG_CLOSURE) {
        void* const closure = native_pointer_from_bits<void>(
            callable_value.bits & VJ_PAYLOAD_MASK);
        if (native_closure_env_is(closure)) {
            int64_t const user_args[2] = {first_bits, second_bits};
            (void)native_closure_call_values_runtime_impl(closure, 2, user_args, true);
            return true;
        }
    }

    if (!native_callable_bits_acceptable(callable_bits)) {
        native_dispatch_failure_set("resolution_error", 1, "NON_CALLABLE_DISPATCH_TARGET",
                                    "Dispatch target is not callable", "", 0);
        return false;
    }
    void* callable = native_callable_bits_to_target(callable_bits);
    if (!callable) {
        native_dispatch_failure_set("resolution_error", 1, "NON_CALLABLE_DISPATCH_TARGET",
                                    "Dispatch target is not callable", "", 0);
        return false;
    }
    uint64_t packed_args[2] = {static_cast<uint64_t>(first_bits),
                               static_cast<uint64_t>(second_bits)};
    NativeDispatchHotEntry& hot = g_native_dispatch_fn2_hot_entry;
    native_dispatch_refresh_generation();
    if (hot.callable == callable) {
        const auto category = [](uint64_t signature, int index) {
            return (signature >> (8 + (index * 3))) & 0x7U;
        };
        if (hot.found && !hot.is_variadic && hot.param_count == 2 &&
            category(hot.encoded_signature, 0) == 6U &&
            category(hot.encoded_signature, 1) == 6U &&
            ((hot.encoded_signature >> 60) & 0x7U) == 5U) {
            using PointerCall = void (*)(uintptr_t, uintptr_t);
            reinterpret_cast<PointerCall>(callable)(
                native_dispatch_word_normalize_pointer(packed_args[0]),
                native_dispatch_word_normalize_pointer(packed_args[1]));
            return true;
        }
        return native_dispatch_invoke_fixed_words_with_signature(
            callable, 2, packed_args, hot.symbol, hot.param_count, hot.is_variadic,
            hot.encoded_signature, hot.found);
    }

    const char* const symbol = native_dispatch_callable_symbol(callable);
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    bool const signature_found = native_lookup_dispatch_signature_cached(
        callable, symbol, &param_count, &is_variadic, &encoded_signature);
    hot = {callable, symbol, param_count, is_variadic, encoded_signature, signature_found};
    return native_dispatch_invoke_fixed_words_with_signature(
        callable, 2, packed_args, symbol, param_count, is_variadic, encoded_signature,
        signature_found);
}

struct NativeFn2ValueBoundaryContext {
    int64_t callable_bits;
    int64_t first_bits;
    int64_t second_bits;
};

static bool native_invoke_fn2_value_boundary(void* opaque) {
    auto* const context = static_cast<NativeFn2ValueBoundaryContext*>(opaque);
    return native_call_fn2_impl(context->callable_bits, context->first_bits,
                                context->second_bits);
}

static bool native_handler_abi_v1_is_eligible(void* callable) {
    native_dispatch_refresh_generation();
    if (!callable) return false;
    for (NativeHandlerAbiV1CacheEntry const& entry : g_native_handler_abi_v1_cache) {
        if (entry.callable == callable) return entry.eligible;
    }

    const char* const symbol = native_dispatch_callable_symbol(callable);
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    bool const signature_found = native_lookup_dispatch_signature_cached(
        callable, symbol, &param_count, &is_variadic, &encoded_signature);
    bool const eligible = signature_found && native_handler_abi_v1_signature_matches(
        param_count, is_variadic, encoded_signature);
    g_native_handler_abi_v1_cache[g_native_handler_abi_v1_cache_next] = {callable, eligible};
    g_native_handler_abi_v1_cache_next =
        (g_native_handler_abi_v1_cache_next + 1) % kNativeHandlerAbiV1CacheCapacity;
    return eligible;
}

static bool native_handler_abi_v1_is_eligible(void* callable);

bool native_call_fn2_direct_impl(int64_t callable_bits, int64_t first_bits, int64_t second_bits) {
    native_dispatch_failure_clear_state();
    VjValue const callable_value = native_unpack_value_bits(callable_bits);
    uint64_t const tag = (callable_value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if ((callable_value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN && tag == VJ_TAG_FUNCTION) {
        void* const callable = native_pointer_from_bits<void>(callable_value.bits & VJ_PAYLOAD_MASK);
        if (callable) {
            vj_vm_record_request_dispatch_value_impl(callable_bits);
            if (native_handler_abi_v1_is_eligible(callable)) {
                NativeFn2DirectBoundaryContext context{
                    callable, static_cast<uintptr_t>(first_bits),
                    static_cast<uintptr_t>(second_bits)};
                return native_dispatch_invoke_with_exception_boundary(
                    native_invoke_fn2_direct_boundary, &context,
                    native_dispatch_callable_symbol(callable));
            }
        }
    }
    // Closures, native functions, and malformed values retain the checked
    // dispatch contract instead of being treated as direct code pointers.
    NativeFn2ValueBoundaryContext context{callable_bits, first_bits, second_bits};
    return native_dispatch_invoke_with_exception_boundary(
        native_invoke_fn2_value_boundary, &context,
        native_callable_bits_acceptable(callable_bits)
            ? native_dispatch_callable_symbol(native_callable_bits_to_target(callable_bits))
            : "");
}

bool native_call_fn2_value_impl(int64_t callable_bits, int64_t first_bits,
                                int64_t second_bits, int64_t* out_result_bits) {
    native_dispatch_failure_clear_state();
    if (!out_result_bits) return false;
    *out_result_bits = 0;
    VjValue const callable_value = native_unpack_value_bits(callable_bits);
    uint64_t const tag = (callable_value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if ((callable_value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN && tag == VJ_TAG_CLOSURE) {
        void* const closure = native_pointer_from_bits<void>(
            callable_value.bits & VJ_PAYLOAD_MASK);
        if (native_closure_env_is(closure)) {
            int64_t const args[2] = {first_bits, second_bits};
            *out_result_bits = native_closure_call_values_runtime_impl(
                closure, 2, args, true);
            return !native_dispatch_error_has_impl();
        }
    }
    if (!native_callable_bits_acceptable(callable_bits)) return false;
    void* const target = native_callable_bits_to_target(callable_bits);
    if (!target) return false;
    NativeDispatchHotEntry& hot = g_native_dispatch_fn2_value_hot_entry;
    native_dispatch_refresh_generation();
    auto const is_async_argument_category = [](uint64_t category) {
        return category == 4U || category == 6U;
    };
    auto const signature_is_async_value_call = [](const NativeDispatchHotEntry& entry) {
        const auto category = [](uint64_t signature, int index) {
            return (signature >> (8 + (index * 3))) & 0x7U;
        };
        return entry.found && !entry.is_variadic && entry.param_count == 2 &&
               (category(entry.encoded_signature, 0) == 4U ||
                category(entry.encoded_signature, 0) == 6U) &&
               (category(entry.encoded_signature, 1) == 4U ||
                category(entry.encoded_signature, 1) == 6U);
    };
    if (hot.callable == target && signature_is_async_value_call(hot)) {
        uint64_t const packed_args[2] = {
            native_dispatch_word_normalize_pointer(static_cast<uint64_t>(first_bits)),
            native_dispatch_word_normalize_pointer(static_cast<uint64_t>(second_bits))};
        uint64_t raw_result = 0;
        if (!native_abi_dispatch_signature(target, 2, packed_args,
                                           hot.encoded_signature, &raw_result)) {
            return false;
        }
        *out_result_bits = native_box_interface_dispatch_result(
            target, static_cast<int64_t>(raw_result));
        return !native_dispatch_error_has_impl();
    }

    const char* const symbol = native_dispatch_callable_symbol(target);
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    bool const signature_found = native_lookup_dispatch_signature_cached(
        target, symbol, &param_count, &is_variadic, &encoded_signature);
    hot = {target, symbol, param_count, is_variadic, encoded_signature, signature_found};
    if (!signature_found ||
        is_variadic || param_count != 2) {
        return false;
    }
    uint64_t const first_category = (encoded_signature >> 8) & 0x7U;
    uint64_t const second_category = (encoded_signature >> 11) & 0x7U;
    if (!is_async_argument_category(first_category) ||
        !is_async_argument_category(second_category)) {
        return false;
    }
    uint64_t packed_args[2] = {
        native_dispatch_word_normalize_pointer(static_cast<uint64_t>(first_bits)),
        native_dispatch_word_normalize_pointer(static_cast<uint64_t>(second_bits))};
    uint64_t raw_result = 0;
    if (!native_abi_dispatch_signature(target, 2, packed_args, encoded_signature,
                                       &raw_result)) {
        return false;
    }
    *out_result_bits = native_box_interface_dispatch_result(
        target, static_cast<int64_t>(raw_result));
    return !native_dispatch_error_has_impl();
}

void* native_http_handler_abi_v1_target_impl(int64_t callable_bits) {
    native_dispatch_failure_clear_state();
    VjValue const callable_value = native_unpack_value_bits(callable_bits);
    uint64_t const tag = (callable_value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if ((callable_value.bits & VJ_QNAN_TAG_MASK) != VJ_QNAN || tag != VJ_TAG_FUNCTION) {
        return nullptr;
    }
    void* const callable = native_pointer_from_bits<void>(callable_value.bits & VJ_PAYLOAD_MASK);
    return native_handler_abi_v1_is_eligible(callable) ? callable : nullptr;
}

bool native_http_handler_abi_v1_target_identity_matches_impl(
    int64_t callable_bits, void* expected_target) {
    if (!expected_target) return false;
    VjValue const callable_value = native_unpack_value_bits(callable_bits);
    uint64_t const tag = (callable_value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if ((callable_value.bits & VJ_QNAN_TAG_MASK) != VJ_QNAN || tag != VJ_TAG_FUNCTION) return false;
    void* const callable = native_pointer_from_bits<void>(callable_value.bits & VJ_PAYLOAD_MASK);
    return callable == expected_target;
}

bool native_call_fn2_direct_target_impl(void* target, int64_t first_bits, int64_t second_bits) {
    native_dispatch_failure_clear_state();
    if (!target) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_HTTP_HANDLER_ABI",
                                    "Validated HTTP handler has no target", "", 0);
        return false;
    }
    NativeFn2DirectBoundaryContext context{
        target, static_cast<uintptr_t>(first_bits), static_cast<uintptr_t>(second_bits)};
    return native_dispatch_invoke_with_exception_boundary(
        native_invoke_fn2_direct_boundary, &context, native_dispatch_callable_symbol(target));
}

void* native_http_middleware_abi_v1_target_impl(int64_t callable_bits) {
    native_dispatch_failure_clear_state();
    if (!native_callable_bits_acceptable(callable_bits)) return nullptr;
    void* const callable = native_callable_bits_to_target(callable_bits);
    if (!callable) return nullptr;
    const char* const symbol = native_dispatch_callable_symbol(callable);
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    if (!native_lookup_dispatch_signature_cached(
            callable, symbol, &param_count, &is_variadic, &encoded_signature) ||
        is_variadic || param_count != 3 ||
        ((encoded_signature >> 8) & 0x7U) != 6U ||
        ((encoded_signature >> 11) & 0x7U) != 6U ||
        ((encoded_signature >> 14) & 0x7U) != 6U ||
        ((encoded_signature >> 60) & 0x7U) != 5U) {
        return nullptr;
    }
    return callable;
}

bool native_call_fn3_direct_impl(int64_t callable_bits, int64_t first_bits,
                                 int64_t second_bits, int64_t third_bits) {
    native_dispatch_failure_clear_state();
    VjValue const callable_value = native_unpack_value_bits(callable_bits);
    uint64_t const tag = (callable_value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if ((callable_value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN && tag == VJ_TAG_FUNCTION) {
        void* const callable = native_pointer_from_bits<void>(
            callable_value.bits & VJ_PAYLOAD_MASK);
        if (callable && native_http_middleware_abi_v1_target_impl(callable_bits) == callable) {
            NativeFn3DirectBoundaryContext context{
                callable,
                native_dispatch_word_normalize_pointer(static_cast<uint64_t>(first_bits)),
                native_dispatch_word_normalize_pointer(static_cast<uint64_t>(second_bits)),
                native_dispatch_word_normalize_pointer(static_cast<uint64_t>(third_bits))};
            return native_dispatch_invoke_with_exception_boundary(
                native_invoke_fn3_direct_boundary, &context,
                native_dispatch_callable_symbol(callable));
        }
    }
    // Closures, native functions, and malformed values retain checked dispatch.
    // A closure payload is an environment, not an executable direct target.
    return native_call_fn3_impl(callable_bits, first_bits, second_bits, third_bits);
}

bool native_call_fn3_direct_target_impl(void* target, int64_t first_bits,
                                        int64_t second_bits, int64_t third_bits) {
    native_dispatch_failure_clear_state();
    if (!target) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_MIDDLEWARE_ABI",
                                    "Validated middleware has no target", "", 0);
        return false;
    }
    NativeFn3DirectBoundaryContext context{
        target,
        native_dispatch_word_normalize_pointer(static_cast<uint64_t>(first_bits)),
        native_dispatch_word_normalize_pointer(static_cast<uint64_t>(second_bits)),
        native_dispatch_word_normalize_pointer(static_cast<uint64_t>(third_bits))};
    return native_dispatch_invoke_with_exception_boundary(
        native_invoke_fn3_direct_boundary, &context, native_dispatch_callable_symbol(target));
}

bool native_call_http_frame_handler_impl(
    int64_t callable_bits, vj::runtime::VjHttpRequestFrame* request,
    vj::runtime::VjHttpResponseSink* response) {
    native_dispatch_failure_clear_state();
    if (!request || !response || !native_callable_bits_acceptable(callable_bits)) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_HTTP_HANDLER_ABI",
                                    "HTTP frame handler requires non-null frame and sink",
                                    "", 0);
        return false;
    }
    void* const callable = native_callable_bits_to_target(callable_bits);
    if (!callable) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_HTTP_HANDLER_ABI",
                                    "HTTP frame handler is not callable", "", 0);
        return false;
    }
    const char* const symbol = native_dispatch_callable_symbol(callable);
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    bool const found = native_lookup_dispatch_signature_cached(
        callable, symbol, &param_count, &is_variadic, &encoded_signature);
    if (!found || !native_http_frame_handler_abi_v2_signature_matches(
                      param_count, is_variadic, encoded_signature)) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_HTTP_HANDLER_ABI",
                                    "HTTP handler does not have the frame/sink ABI",
                                    symbol ? symbol : "", 0);
        return false;
    }
    NativeFrameHandlerBoundaryContext context{request, response, callable};
    return native_dispatch_invoke_with_exception_boundary(
        native_invoke_frame_handler_boundary, &context, symbol);
}

bool native_call_http_frame_handler_fast_impl(
    int64_t callable_bits, vj::runtime::VjHttpRequestFrame* request,
    vj::runtime::VjHttpResponseSink* response) {
    native_dispatch_failure_clear_state();
    if (!request || !response || !native_callable_bits_acceptable(callable_bits)) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_HTTP_HANDLER_ABI",
                                    "validated HTTP frame handler requires non-null arguments",
                                    "", 0);
        return false;
    }
    VjValue const callable_value = native_unpack_value_bits(callable_bits);
    uint64_t const tag = (callable_value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    if ((callable_value.bits & VJ_QNAN_TAG_MASK) != VJ_QNAN || tag != VJ_TAG_FUNCTION) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_HTTP_HANDLER_ABI",
                                    "validated HTTP frame handler is no longer callable",
                                    "", 0);
        return false;
    }
    void* const callable = native_pointer_from_bits<void>(callable_value.bits & VJ_PAYLOAD_MASK);
    if (!callable) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_HTTP_HANDLER_ABI",
                                    "validated HTTP frame handler has no target", "", 0);
        return false;
    }
    NativeFrameHandlerBoundaryContext context{request, response, callable};
    return native_dispatch_invoke_with_exception_boundary(
        native_invoke_frame_handler_boundary, &context,
        native_dispatch_callable_symbol(callable));
}

static bool native_call_fn_fixed_impl(int64_t callable_bits, const int64_t* packed_args,
                                      size_t arg_count) {
    native_dispatch_failure_clear_state();
    if (!native_callable_bits_acceptable(callable_bits)) {
        native_dispatch_failure_set("resolution_error", 1, "NON_CALLABLE_DISPATCH_TARGET",
                                    "Dispatch target is not callable", "", 0);
        return false;
    }
    void* callable = native_callable_bits_to_target(callable_bits);
    if (!callable) {
        native_dispatch_failure_set("resolution_error", 1, "NON_CALLABLE_DISPATCH_TARGET",
                                    "Dispatch target is not callable", "", 0);
        return false;
    }
    uint64_t mutable_args[4];
    for (size_t i = 0; i < arg_count; ++i) {
        mutable_args[i] = static_cast<uint64_t>(packed_args[i]);
    }
    return native_dispatch_invoke_fixed_words(
        callable, static_cast<int64_t>(arg_count), mutable_args,
        native_dispatch_callable_symbol(callable));
}

static bool native_call_fn3_unbounded_impl(int64_t callable_bits, int64_t first_bits,
                                           int64_t second_bits, int64_t third_bits) {
    native_dispatch_failure_clear_state();

    if (!native_callable_bits_acceptable(callable_bits)) {
        native_dispatch_failure_set("resolution_error", 1, "NON_CALLABLE_DISPATCH_TARGET",
                                    "Dispatch target is not callable", "", 0);
        return false;
    }
    void* const callable = native_callable_bits_to_target(callable_bits);
    if (!callable) {
        native_dispatch_failure_set("resolution_error", 1, "NON_CALLABLE_DISPATCH_TARGET",
                                    "Dispatch target is not callable", "", 0);
        return false;
    }

    uint64_t packed_args[3] = {static_cast<uint64_t>(first_bits),
                               static_cast<uint64_t>(second_bits),
                               static_cast<uint64_t>(third_bits)};
    // Middleware is a stable three-argument call site in Express. Keep its
    // monomorphic signature metadata separate from the two-argument route
    // path so the two call shapes cannot evict each other's fast entry.
    NativeDispatchHotEntry& hot = g_native_dispatch_fn3_hot_entry;
    native_dispatch_refresh_generation();
    if (hot.callable == callable) {
        const auto category = [](uint64_t signature, int index) {
            return (signature >> (8 + (index * 3))) & 0x7U;
        };
        if (hot.found && !hot.is_variadic && hot.param_count == 3 &&
            category(hot.encoded_signature, 0) == 6U &&
            category(hot.encoded_signature, 1) == 6U &&
            category(hot.encoded_signature, 2) == 6U &&
            ((hot.encoded_signature >> 60) & 0x7U) == 5U) {
            using PointerCall = void (*)(uintptr_t, uintptr_t, uintptr_t);
            reinterpret_cast<PointerCall>(callable)(
                native_dispatch_word_normalize_pointer(packed_args[0]),
                native_dispatch_word_normalize_pointer(packed_args[1]),
                native_dispatch_word_normalize_pointer(packed_args[2]));
            return true;
        }
        return native_dispatch_invoke_fixed_words_with_signature(
            callable, 3, packed_args, hot.symbol, hot.param_count, hot.is_variadic,
            hot.encoded_signature, hot.found);
    }

    const char* const symbol = native_dispatch_callable_symbol(callable);
    int64_t param_count = 0;
    bool is_variadic = false;
    uint64_t encoded_signature = 0;
    bool const signature_found = native_lookup_dispatch_signature_cached(
        callable, symbol, &param_count, &is_variadic, &encoded_signature);
    hot = {callable, symbol, param_count, is_variadic, encoded_signature, signature_found};
    return native_dispatch_invoke_fixed_words_with_signature(
        callable, 3, packed_args, symbol, param_count, is_variadic, encoded_signature,
        signature_found);
}

struct NativeFn3ValueBoundaryContext {
    int64_t callable_bits;
    int64_t first_bits;
    int64_t second_bits;
    int64_t third_bits;
};

static bool native_invoke_fn3_value_boundary(void* opaque) {
    auto* const context = static_cast<NativeFn3ValueBoundaryContext*>(opaque);
    return native_call_fn3_unbounded_impl(context->callable_bits, context->first_bits,
                                          context->second_bits, context->third_bits);
}

bool native_call_fn3_impl(int64_t callable_bits, int64_t first_bits, int64_t second_bits,
                          int64_t third_bits) {
    NativeFn3ValueBoundaryContext context{
        callable_bits, first_bits, second_bits, third_bits};
    return native_dispatch_invoke_with_exception_boundary(
        native_invoke_fn3_value_boundary, &context,
        native_callable_bits_acceptable(callable_bits)
            ? native_dispatch_callable_symbol(native_callable_bits_to_target(callable_bits))
            : "");
}

bool native_call_http_frame_middleware_direct_target_impl(
    void* target, vj::runtime::VjHttpRequestFrame* request,
    vj::runtime::VjHttpResponseSink* response, uint64_t* decision) {
    native_dispatch_failure_clear_state();
    if (!target || !request || !response || !decision) {
        native_dispatch_failure_set("resolution_error", 1, "INVALID_MIDDLEWARE_ABI",
                                    "Validated HTTP frame middleware requires non-null arguments",
                                    "", 0);
        return false;
    }
    NativeFrameMiddlewareBoundaryContext context{request, response, target};
    bool const invoked = native_dispatch_invoke_with_exception_boundary(
        native_invoke_frame_middleware_boundary, &context,
        native_dispatch_callable_symbol(target));
    if (!invoked) return false;
    *decision = context.decision;
    return true;
}

bool native_call_fn4_impl(int64_t callable_bits, int64_t first_bits, int64_t second_bits,
                          int64_t third_bits, int64_t fourth_bits) {
    int64_t const packed_args[4] = {first_bits, second_bits, third_bits, fourth_bits};
    return native_call_fn_fixed_impl(callable_bits, packed_args, 4);
}

static int64_t native_dynamic_scalar_mismatch(void* callable, const int64_t* arguments,
                                             int64_t count) {
    callable = native_callable_storage_pointer(
        static_cast<int64_t>(reinterpret_cast<uintptr_t>(callable)));
    void* target = callable;
    const int64_t* captures = nullptr;
    int64_t capture_count = 0;
    if (native_closure_env_is(callable) &&
        !vj::runtime::native_closure_env_capture_info_impl(callable, &target, &captures,
                                                          &capture_count)) return -2;
    const VjNativeCallContract* contract = nullptr;
    const auto lookup = vj::runtime::native_dispatch_lookup_target_contract_impl(target, &contract);
    if (lookup == vj::runtime::NativeCallContractLookup::Conflict) return -2;
    if (lookup == vj::runtime::NativeCallContractLookup::Missing) return -1;
    if (count < 0 || (count > 0 && !arguments)) return -2;
    uint64_t signature = 0;
    if (!vj::runtime::native_dispatch_lookup_target_signature_impl(target, &signature) ||
        contract->parameter_count != (signature & 0xffU) || capture_count < 0 ||
        static_cast<uint64_t>(capture_count) > contract->parameter_count) return -2;
    uint64_t fixed = contract->parameter_count;
    if (signature >> 63) {
        if (!fixed || fixed <= static_cast<uint64_t>(capture_count)) return -2;
        --fixed;
    }
    const uint64_t users = fixed - static_cast<uint64_t>(capture_count);
    for (uint64_t index = 0; index < users && index < static_cast<uint64_t>(count); ++index) {
        VjValue value;
        value.bits = static_cast<uint64_t>(arguments[index]);
        const uint32_t kind = contract->parameters[index + capture_count].kind;
        bool mismatch = false;
        switch (kind) {
            case VJ_TYPE_NULL: mismatch = !vj_is_null(value); break;
            case VJ_TYPE_BOOL: mismatch = !vj_is_bool(value); break;
            case VJ_TYPE_INT: mismatch = !vj_is_int(value); break;
            case VJ_TYPE_FLOAT: mismatch = !vj_is_double(value); break;
            case VJ_TYPE_STRING: mismatch = !vj_is_string(value); break;
            default: break;
        }
        if (mismatch)
            return static_cast<int64_t>(index);
    }
    return -1;
}

static int64_t native_make_call_contract_error(int64_t mismatch) {
    char text[128];
    if (mismatch >= 0) {
        snprintf(text, sizeof(text), "Dynamic argument %lld does not satisfy the declared parameter type",
                 static_cast<long long>(mismatch + 1));
    } else {
        snprintf(text, sizeof(text), "Invalid or conflicting native callable contract");
    }
    VjNativeString* message = make_native_string_cstr(text);
    const int64_t message_bits = vj_box_string_value(message);
    vj_heap_free(message);
    const int64_t array = vj_array_new_sized(4);
    VjDynArray const* storage = arr_ptr(array);
    if (!storage) std::_Exit(1);
    storage->data[0] = native_pack_value_bits(vj_value_int(VJ_EXCEPTION_TYPE_ERROR));
    storage->data[1] = message_bits;
    storage->data[2] = native_pack_value_bits(vj_value_null());
    storage->data[3] = native_pack_value_bits(vj_value_null());
    return array;
}

static void native_throw_call_contract_error(int64_t mismatch) {
    // Called only after the argument vector's lifetime has ended. Transferring
    // via longjmp from inside that scope would skip its C++ destructor.
    native_clear_exception_value();
    vj_native_throw_typed(native_make_call_contract_error(mismatch),
                          VJ_NATIVE_THROW_HINT_EXCEPTION_ARRAY);
}

int64_t native_closure_scalar_arguments_error_impl(void* callable, const int64_t* values,
                                                   int64_t count) {
    const int64_t mismatch = native_dynamic_scalar_mismatch(callable, values, count);
    return mismatch == -1 ? 0 : native_make_call_contract_error(mismatch);
}

void native_closure_validate_scalar_arguments_impl(void* callable, const int64_t* values,
                                                   int64_t count) {
    const int64_t mismatch = native_dynamic_scalar_mismatch(callable, values, count);
    if (mismatch != -1) native_throw_call_contract_error(mismatch);
}

int64_t native_call_value_impl(int64_t callable_bits, int64_t arg_count, va_list args_list) {
    native_dispatch_failure_clear_state();

    if (!native_callable_bits_acceptable(callable_bits)) {
        native_dispatch_failure_set("resolution_error", 1, "NON_CALLABLE_DISPATCH_TARGET",
                                    "Dispatch target is not callable", "", 0);
        return 0;
    }
    void* callable = native_callable_bits_to_target(callable_bits);
    if (!callable) {
        native_dispatch_failure_set("resolution_error", 1, "NON_CALLABLE_DISPATCH_TARGET",
                                    "Dispatch target is not callable", "", 0);
        return 0;
    }
    // LLVM lowers `_call_fn2_value` to this C ABI directly. Keep request
    // feedback attached to the canonical selected callable on the same path
    // as the VM dispatcher; otherwise async handlers disappear from the
    // request graph even though their Promise is created successfully.
    vj_vm_record_request_dispatch_value_impl(callable_bits);

    arg_count = std::max<int64_t>(arg_count, 0);
    int64_t mismatch = -1;
    int64_t result = 0;
    {
        std::vector<int64_t> packed_args;
        try {
            packed_args.resize(static_cast<size_t>(arg_count));
        } catch (const std::bad_alloc&) {
            return 0;
        }
        for (int64_t i = 0; i < arg_count; i++) {
            packed_args[static_cast<size_t>(i)] = va_arg(args_list, int64_t);
        }
        mismatch = native_dynamic_scalar_mismatch(callable, packed_args.data(), arg_count);
        if (mismatch == -1) {
            result = native_closure_call_values(callable, arg_count, packed_args.data(), false);
        }
    }
    if (mismatch != -1) {
        native_throw_call_contract_error(mismatch);
        return 0;
    }
    // `_call_value` owns the any-return boundary. The marshaller returns the
    // raw typed ABI result, which must be boxed only after successful entry.
    return native_box_interface_dispatch_result(callable, result);
}

bool native_handler_exists_impl(const VjNativeString* handler_name) {
    const char* handler_chars = handler_name ? handler_name->chars : "";
    return native_lookup_dispatch_symbol(handler_chars) != nullptr;
}

bool native_dispatch_error_has_impl(void) {
    return g_native_dispatch_failure.has_failure;
}

VjNativeString* native_dispatch_error_kind_impl(void) {
    return g_native_dispatch_failure.kind ? native_string_clone(g_native_dispatch_failure.kind)
                                          : make_native_string("", 0);
}

int64_t native_dispatch_error_code_impl(void) {
    return g_native_dispatch_failure.code;
}

VjNativeString* native_dispatch_error_code_name_impl(void) {
    return g_native_dispatch_failure.code_name
               ? native_string_clone(g_native_dispatch_failure.code_name)
               : make_native_string("", 0);
}

VjNativeString* native_dispatch_error_message_impl(void) {
    return g_native_dispatch_failure.message
               ? native_string_clone(g_native_dispatch_failure.message)
               : make_native_string("", 0);
}

VjNativeString* native_dispatch_error_file_impl(void) {
    return g_native_dispatch_failure.file ? native_string_clone(g_native_dispatch_failure.file)
                                          : make_native_string("", 0);
}

int64_t native_dispatch_error_line_impl(void) {
    return g_native_dispatch_failure.line;
}

bool native_dispatch_error_clear_impl(void) {
    native_dispatch_failure_clear_state();
    return true;
}

}  // namespace vj::runtime

namespace vj::runtime {

static VjNativeString* native_json_take_string(char* text) {
    if (!text) {
        return native_json_empty_string();
    }
    size_t const len = strlen(text);
    VjNativeString* out = make_native_string(text, len);
    vj_heap_free(text);
    return out ? out : native_json_empty_string();
}

static VjNativeString* native_json_from_value_text(const VjJsonValue* value) {
    if (!value) {
        return native_json_empty_string();
    }
    if (vj_json_is_string(value)) {
        const char* text = vj_json_get_string(value);
        return make_native_string(text ? text : "", vj_json_get_string_length(value));
    }
    return native_json_take_string(vj_json_stringify(value));
}

static VjValue native_normalize_any_value(VjValue value) {
    if ((value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
        return value;
    }

    // A native closure environment is transported as a raw pointer when an
    // `any` result crosses a native module boundary.  Its address can fall in
    // the same low range used by the legacy unboxed-small-int compatibility
    // path below, so identify callable pointers before interpreting raw bits
    // as numeric values.
    if (native_callable_bits_acceptable((int64_t)value.bits)) {
        return value;
    }

    if (native_dynamic_handle_registered(native_dynamic_array_handles(),
                                        (int64_t)value.bits) ||
        native_dynamic_handle_registered(native_dynamic_object_handles(),
                                         (int64_t)value.bits)) {
        return value;
    }

    // Native builtin calls historically passed small integers to `any` parameters
    // without NaN-boxing, so the payload was misread as an IEEE double.
    uint64_t raw = value.bits;
    if (raw > 0 && raw <= (uint64_t)(1ULL << 48)) {
        double as_double = 0.0;
        memcpy(&as_double, &raw, sizeof(as_double));
        if (as_double > 0.0 && as_double < 1e-300) {
            VjValue boxed;
            boxed.bits = VJ_QNAN | ((uint64_t)VJ_TAG_INT << VJ_TAG_SHIFT) |
                         (raw & VJ_PAYLOAD_MASK);
            return boxed;
        }
    }

    return value;
}

static bool native_json_value_is_callable(VjValue value) {
    value = native_normalize_any_value(value);
    return native_callable_bits_acceptable(static_cast<int64_t>(value.bits));
}

template <size_t InlineCapacity>
class NativeJsonActivePointers {
   public:
    void push_back(const void* pointer) {
        if (inline_size_ < InlineCapacity) {
            inline_pointers_[inline_size_++] = pointer;
            return;
        }
        overflow_pointers_.push_back(pointer);
    }

    void pop_back() {
        if (!overflow_pointers_.empty()) {
            overflow_pointers_.pop_back();
            return;
        }
        if (inline_size_ > 0) --inline_size_;
    }

    [[nodiscard]] bool contains(const void* pointer) const {
        for (size_t index = 0; index < inline_size_; ++index) {
            if (inline_pointers_[index] == pointer) return true;
        }
        return std::ranges::any_of(
            overflow_pointers_, [pointer](const void* active) { return active == pointer; });
    }

   private:
    std::array<const void*, InlineCapacity> inline_pointers_{};
    size_t inline_size_ = 0;
    std::vector<const void*> overflow_pointers_;
};

struct NativeJsonConversionContext {
    // Ordinary server responses are shallow. Keep the cycle guard on the
    // stack for those paths and retain an allocating overflow for arbitrary
    // user-created nesting depth.
    static constexpr size_t kInlineDepth = 8;
    NativeJsonActivePointers<kInlineDepth> active_arrays;
    NativeJsonActivePointers<kInlineDepth> active_objects;
};

static bool native_is_boxed_object(VjValue value) {
    if ((value.bits & (VJ_QNAN_TAG_MASK | VJ_TAG_MASK)) !=
        (VJ_QNAN | (static_cast<uint64_t>(VJ_TAG_OBJECT) << VJ_TAG_SHIFT))) {
        return false;
    }
    VjObj* const object = native_pointer_from_bits<VjObj>(value.bits & VJ_PAYLOAD_MASK);
    return object && object->type == VJ_OBJ_OBJECT;
}

static VjObject* native_as_boxed_object(VjValue value) {
    return native_is_boxed_object(value)
        ? native_pointer_from_bits<VjObject>(value.bits & VJ_PAYLOAD_MASK)
        : nullptr;
}

static bool native_json_conversion_active(const NativeJsonConversionContext& context,
                                          const void* array) {
    return context.active_arrays.contains(array);
}

static bool native_json_object_conversion_active(const NativeJsonConversionContext& context,
                                                 const void* object) {
    return context.active_objects.contains(object);
}

static const NativeJsonTypedShapeCacheSlot* native_json_typed_shape_for_row(
    const NativeDynamicArrayStorage* storage, uint32_t type_id, size_t field_count) {
    if (!storage) return nullptr;
    if (type_id == 0) return nullptr;
    uint64_t const generation = type_metadata_generation_impl();
    NativeJsonTypedShapeCacheSlot& slot =
        storage->typed_json_shape_cache[type_id % kNativeJsonTypedShapeCacheSize];
    if (slot.type_id == type_id && slot.metadata_generation == generation &&
        slot.fields.size() == field_count) {
        native_json_profile_note_typed_shape_cache_hit();
        return &slot;
    }

    const VjTypeInfo* const type = vj_type_get(type_id);
    if (!type || !type->fields || type->field_count != field_count) return nullptr;

    std::vector<NativeJsonTypedFieldPlan> fields;
    try {
        fields.reserve(type->field_count);
        for (size_t index = 0; index < type->field_count; ++index) {
            const VjTypeFieldInfo& field = type->fields[index];
            if (!field.name || field.index >= field_count) return nullptr;
            const VjTypeInfo* const field_type = vj_type_get(field.type_id);
            fields.push_back({field.name, std::strlen(field.name), field.index,
                              field_type && field_type->kind == VJ_TYPE_STRING});
        }
    } catch (const std::bad_alloc&) {
        return nullptr;
    }

    slot.type_id = type_id;
    slot.metadata_generation = generation;
    slot.fields = std::move(fields);
    native_json_profile_note_typed_shape_cache_miss();
    return &slot;
}

static bool native_json_append_scalar_field(VjJsonValue* object, const char* key,
                                            VjValue value, bool* handled) {
    value = native_normalize_any_value(value);
    int64_t const bits = static_cast<int64_t>(value.bits);
    if (arr_ptr(bits) || obj_ptr(bits) || native_callable_bits_acceptable(bits)) {
        if (handled) *handled = false;
        return false;
    }
    if (handled) *handled = true;
    if (vj_is_null(value)) return vj_json_object_add_null(object, key);
    if (vj_is_bool(value)) return vj_json_object_add_bool(object, key, vj_as_bool(value));
    if (vj_is_double(value)) return vj_json_object_add_number(object, key, vj_as_double(value));
    if (vj_is_string(value)) {
        VjString const* string = vj_as_string(value);
        return vj_json_object_add_string_n(
            object, key, string ? string->chars : "", string ? string->length : 0);
    }
    // Dynamic arrays and objects use an integer-tagged handle on the native
    // ABI. They must continue through the recursive aggregate converter.
    if (vj_is_int(value) && !arr_ptr(static_cast<int64_t>(value.bits)) &&
        !obj_ptr(static_cast<int64_t>(value.bits))) {
        return vj_json_object_add_integer(object, key, vj_as_int(value));
    }
    if (handled) *handled = false;
    return false;
}

static bool native_value_to_json_value_with_context(
    VjValue value, VjJsonValue** out, NativeJsonConversionContext& context);

static bool native_typed_array_row_to_json(
    const NativeDynamicArrayStorage* storage, const NativeTypedArrayRow& row,
    VjJsonValue* json_object, NativeJsonConversionContext& context) {
    if (!storage || !json_object || row.type_id == 0 ||
        row.field_offset > storage->typed_native_strings.size() ||
        row.field_count > storage->typed_native_strings.size() - row.field_offset) {
        return false;
    }
    const NativeJsonTypedShapeCacheSlot* const shape = native_json_typed_shape_for_row(
        storage, row.type_id, row.field_count);
    if (!shape) return false;
    for (const NativeJsonTypedFieldPlan& field : shape->fields) {
        size_t const raw_index = row.field_offset + field.field_index;
        NativeTypedStringView const& raw_string = storage->typed_native_strings[raw_index];
        if (raw_string.owner || raw_string.byte_offset != SIZE_MAX) {
            NativeTypedStringData const raw_data = native_typed_string_data(storage, raw_index);
            if (!field.string_type ||
                !vj_json_object_add_string_n(json_object, field.name,
                                             raw_data.chars, raw_data.length)) {
                return false;
            }
            continue;
        }
        if (row.field_offset > storage->typed_fields.size() ||
            field.field_index >= row.field_count ||
            row.field_count > storage->typed_fields.size() - row.field_offset) {
            return false;
        }
        VjValue const value = native_unpack_value_bits(
            storage->typed_fields[row.field_offset + field.field_index]);
        if (native_json_value_is_callable(value)) continue;
        bool scalar_handled = false;
        if (native_json_append_scalar_field(
                json_object, field.name, value, &scalar_handled)) {
            continue;
        }
        if (scalar_handled) return false;
        VjJsonValue* element = nullptr;
        if (!native_value_to_json_value_with_context(value, &element, context) ||
            !vj_json_object_set(json_object, field.name, element)) {
            vj_json_free(element);
            return false;
        }
    }
    return true;
}

static bool native_populate_json_object_with_context(
    VjJsonValue* json_object, VjDynObject* object, NativeJsonConversionContext& context) {
    if (!json_object || !object) return false;
    if (native_json_object_conversion_active(context, object)) return false;
    context.active_objects.push_back(object);
    for (int64_t i = 0; i < object->field_count; ++i) {
        if (!object->field_names || !object->field_names[i]) continue;
        VjValue const value = native_unpack_value_bits(object->fields[i]);
        if (native_json_value_is_callable(value)) continue;
        bool scalar_handled = false;
        if (native_json_append_scalar_field(
                json_object, object->field_names[i], value, &scalar_handled)) {
            continue;
        }
        if (scalar_handled) {
            context.active_objects.pop_back();
            return false;
        }
        VjJsonValue* element = nullptr;
        if (!native_value_to_json_value_with_context(
                value, &element, context) ||
            !vj_json_object_set(json_object, object->field_names[i], element)) {
            vj_json_free(element);
            context.active_objects.pop_back();
            return false;
        }
    }
    context.active_objects.pop_back();
    return true;
}

static bool native_value_to_json_value_with_context(VjValue value, VjJsonValue** out, // NOLINT(readability-function-size): dynamic-to-JSON conversion is one exhaustive value-kind dispatch.
                                                    NativeJsonConversionContext& context) {
    if (!out) {
        return false;
    }
    *out = nullptr;

    value = native_normalize_any_value(value);
    if (native_callable_bits_acceptable((int64_t)value.bits)) {
        return false;
    }
    if (vj_is_null(value)) {
        *out = vj_json_null();
        return *out != nullptr;
    }
    if (vj_is_bool(value)) {
        *out = vj_json_bool(vj_as_bool(value));
        return *out != nullptr;
    }
    if (VjDynObject* object = obj_ptr((int64_t)value.bits)) {
        if (native_json_object_conversion_active(context, object)) {
            return false;
        }
        native_register_linked_introspection_metadata();
        uint32_t const resolved_type_id = vj_type_resolve_legacy_id(object->type_id);
        const VjTypeInfo* type = resolved_type_id != 0 ? vj_type_get(resolved_type_id) : nullptr;
        if (type && type->kind == VJ_TYPE_ENUM) {
            if (object->field_count < 1) return false;
            VjValue const tag = native_unpack_value_bits(object->fields[0]);
            if (!vj_is_int(tag)) return false;
            int64_t const discriminant = vj_as_int(tag);
            const VjTypeVariantInfo* variant = nullptr;
            for (size_t index = 0; index < type->variant_count; ++index) {
                if (type->variants[index].index == static_cast<uint32_t>(discriminant)) {
                    variant = &type->variants[index];
                    break;
                }
            }
            if (!variant || !variant->name ||
                (variant->payload_type_count > 0 && object->field_count < 2)) {
                return false;
            }
            VjJsonValue* json_variant = vj_json_object();
            if (!json_variant || !vj_json_object_add_string(json_variant, "tag", variant->name)) {
                vj_json_free(json_variant);
                return false;
            }
            if (variant->payload_type_count > 0) {
                VjValue const value = native_unpack_value_bits(object->fields[1]);
                if (native_json_value_is_callable(value)) {
                    *out = json_variant;
                    return true;
                }
                VjJsonValue* payload = nullptr;
                if (!native_value_to_json_value_with_context(
                        value, &payload, context) ||
                    !vj_json_object_set(json_variant, "payload", payload)) {
                    vj_json_free(payload);
                    vj_json_free(json_variant);
                    return false;
                }
            }
            *out = json_variant;
            return true;
        }
        VjJsonValue* json_object = vj_json_object();
        if (!json_object || !native_populate_json_object_with_context(json_object, object, context)) {
            vj_json_free(json_object);
            return false;
        }
        *out = json_object;
        return true;
    }
    // JSON wrappers have deferred dynamic fields and must reach the dedicated
    // wrapper conversion below. Treating them as generic boxed objects first
    // serializes a nested wrapper eagerly, losing object identity and its
    // sidecar ownership graph.
    if (native_is_boxed_object(value) && !vj_is_json(value)) {
        VjObject* const object = native_as_boxed_object(value);
        if (!object || native_json_object_conversion_active(context, object)) {
            return false;
        }
        const VjTypeInfo* const type = object->type_id != 0
            ? vj_type_get(object->type_id) : nullptr;
        if (type && type->kind == VJ_TYPE_ENUM) {
            if (object->field_count < 1 || !vj_is_int(object->fields[0])) return false;
            int64_t const discriminant = vj_as_int(object->fields[0]);
            const VjTypeVariantInfo* variant = nullptr;
            for (size_t index = 0; index < type->variant_count; ++index) {
                if (type->variants[index].index == static_cast<uint32_t>(discriminant)) {
                    variant = &type->variants[index];
                    break;
                }
            }
            if (!variant || !variant->name ||
                (variant->payload_type_count > 0 && object->field_count < 2)) {
                return false;
            }
            VjJsonValue* json_variant = vj_json_object();
            if (!json_variant || !vj_json_object_add_string(json_variant, "tag", variant->name)) {
                vj_json_free(json_variant);
                return false;
            }
            if (variant->payload_type_count > 0) {
                VjValue const value = native_normalize_any_value(object->fields[1]);
                if (native_json_value_is_callable(value)) {
                    *out = json_variant;
                    return true;
                }
                VjJsonValue* payload = nullptr;
                if (!native_value_to_json_value_with_context(value, &payload, context) ||
                    !vj_json_object_set(json_variant, "payload", payload)) {
                    vj_json_free(payload);
                    vj_json_free(json_variant);
                    return false;
                }
            }
            *out = json_variant;
            return true;
        }
        context.active_objects.push_back(object);
        VjJsonValue* const json_object = vj_json_object();
        if (!json_object) {
            context.active_objects.pop_back();
            return false;
        }
        for (size_t index = 0; index < object->field_count; ++index) {
            if (!object->field_names || !object->field_names[index]) continue;
            VjValue const field_value = native_normalize_any_value(object->fields[index]);
            if (native_json_value_is_callable(field_value)) continue;
            VjJsonValue* element = nullptr;
            if (!native_value_to_json_value_with_context(
                    field_value, &element, context) ||
                !vj_json_object_set(json_object, object->field_names[index]->chars, element)) {
                vj_json_free(element);
                vj_json_free(json_object);
                context.active_objects.pop_back();
                return false;
            }
        }
        context.active_objects.pop_back();
        *out = json_object;
        return true;
    }
    VjDynArray* const raw_array = arr_ptr(static_cast<int64_t>(value.bits));
    if (raw_array || vj_is_int(value)) {
        VjDynArray* dyn_array = raw_array ? raw_array : arr_ptr(vj_as_int(value));
        if (dyn_array) {
            if (native_json_conversion_active(context, dyn_array)) {
                return false;
            }
            context.active_arrays.push_back(dyn_array);
            VjJsonValue* json_arr = vj_json_array();
            if (!json_arr) {
                context.active_arrays.pop_back();
                return false;
            }
            for (int64_t i = 0; i < dyn_array->len; ++i) {
                NativeDynamicArrayStorage const* const storage =
                    native_dynamic_array_storage(dyn_array);
                NativeTypedArrayRow row{};
                if (storage && native_typed_array_row_at(
                                    dyn_array, static_cast<size_t>(i), &row) &&
                    row.type_id != 0) {
                    VjJsonValue* const json_object = vj_json_array_add_object(json_arr);
                    if (!json_object || !native_typed_array_row_to_json(
                            storage, row, json_object, context)) {
                        vj_json_free(json_object);
                        vj_json_free(json_arr);
                        context.active_arrays.pop_back();
                        return false;
                    }
                    continue;
                }
                if (storage && storage->typed_db_only) {
                    vj_json_free(json_arr);
                    context.active_arrays.pop_back();
                    return false;
                }
                VjValue const element_value =
                    native_unpack_value_bits(dyn_array->data[i]);
                if (native_json_value_is_callable(element_value)) {
                    if (!vj_json_array_push(json_arr, vj_json_null())) {
                        vj_json_free(json_arr);
                        context.active_arrays.pop_back();
                        return false;
                    }
                    continue;
                }
                if (VjDynObject* const object_element = obj_ptr(
                        static_cast<int64_t>(element_value.bits))) {
                    VjJsonValue* const json_object = vj_json_array_add_object(json_arr);
                    if (!json_object ||
                        !native_populate_json_object_with_context(
                            json_object, object_element, context)) {
                        vj_json_free(json_object);
                        vj_json_free(json_arr);
                        context.active_arrays.pop_back();
                        return false;
                    }
                    continue;
                }
                VjJsonValue* element = nullptr;
                if (!native_value_to_json_value_with_context(
                        element_value, &element, context) ||
                    !vj_json_array_push(json_arr, element)) {
                    vj_json_free(element);
                    vj_json_free(json_arr);
                    context.active_arrays.pop_back();
                    return false;
                }
            }
            context.active_arrays.pop_back();
            *out = json_arr;
            return true;
        }
        *out = vj_json_integer(vj_as_int(value));
        return *out != nullptr;
    }
    if (vj_is_double(value)) {
        *out = vj_json_number(vj_as_double(value));
        return *out != nullptr;
    }
    if (vj_is_string(value)) {
        VjString const* str = vj_as_string(value);
        *out = vj_json_string_n(str ? str->chars : "", str ? str->length : 0);
        return *out != nullptr;
    }
    if (vj_is_array(value)) {
        VjArray* arr = vj_as_array(value);
        if (!arr || native_json_conversion_active(context, arr)) {
            return false;
        }
        context.active_arrays.push_back(arr);
        VjJsonValue* json_arr = vj_json_array();
        if (!arr || !json_arr) {
            vj_json_free(json_arr);
            context.active_arrays.pop_back();
            return false;
        }
        for (size_t i = 0; i < arr->count; ++i) {
            if (native_json_value_is_callable(arr->elements[i])) {
                if (!vj_json_array_push(json_arr, vj_json_null())) {
                    vj_json_free(json_arr);
                    context.active_arrays.pop_back();
                    return false;
                }
                continue;
            }
            VjJsonValue* element = nullptr;
            if (!native_value_to_json_value_with_context(arr->elements[i], &element, context) ||
                !vj_json_array_push(json_arr, element)) {
                vj_json_free(element);
                vj_json_free(json_arr);
                context.active_arrays.pop_back();
                return false;
            }
        }
        context.active_arrays.pop_back();
        *out = json_arr;
        return true;
    }
    if (vj_is_json(value)) {
        VjJsonObject* wrapped = vj_as_json(value);
        if (!wrapped || !wrapped->json ||
            native_json_object_conversion_active(context, wrapped) ||
            (wrapped->dynamic_count > 0 && !vj_json_is_object(wrapped->json))) {
            return false;
        }
        context.active_objects.push_back(wrapped);
        VjJsonValue* json_object = vj_json_clone(wrapped->json);
        if (!json_object) {
            context.active_objects.pop_back();
            return false;
        }
        for (size_t i = 0; i < wrapped->dynamic_count; ++i) {
            if (!wrapped->dynamic_keys || !wrapped->dynamic_keys[i]) {
                continue;
            }
            if (native_json_value_is_callable(wrapped->dynamic_values[i])) {
                (void)vj_json_object_remove(
                    json_object, wrapped->dynamic_keys[i]->chars);
                continue;
            }
            VjJsonValue* element = nullptr;
            if (!native_value_to_json_value_with_context(
                    wrapped->dynamic_values[i], &element, context) ||
                !vj_json_object_set(json_object, wrapped->dynamic_keys[i]->chars, element)) {
                vj_json_free(element);
                vj_json_free(json_object);
                context.active_objects.pop_back();
                return false;
            }
        }
        context.active_objects.pop_back();
        *out = json_object;
        return true;
    }

    return false;
}

static VjValue native_json_value_to_value_impl(const VjJsonValue* value);

static bool native_value_to_json_value(VjValue value, VjJsonValue** out) {
    NativeJsonConversionContext context;
    return native_value_to_json_value_with_context(value, out, context);
}

static bool native_append_deferred_typed_array(
    VjJsonValue* json_array, VjValue value, NativeJsonConversionContext& context) {
    if (!json_array) return false;
    value = native_normalize_any_value(value);
    int64_t const bits = static_cast<int64_t>(value.bits);
    VjDynArray* array = arr_ptr(bits);
    if (!array && vj_is_int(value)) array = arr_ptr(vj_as_int(value));
    if (!array) {
        VjArray* const boxed = vj_is_array(value) ? vj_as_array(value) : nullptr;
        if (!boxed || native_json_conversion_active(context, boxed)) return false;
        context.active_arrays.push_back(boxed);
        bool success = true;
        for (size_t index = 0; index < boxed->count; ++index) {
            VjValue const element = native_normalize_any_value(boxed->elements[index]);
            if (native_json_value_is_callable(element)) {
                if (!vj_json_array_push(json_array, vj_json_null())) {
                    success = false;
                    break;
                }
                continue;
            }
            VjJsonValue* json_element = nullptr;
            if (!native_value_to_json_value_with_context(element, &json_element, context) ||
                !vj_json_array_push(json_array, json_element)) {
                vj_json_free(json_element);
                success = false;
                break;
            }
        }
        context.active_arrays.pop_back();
        return success;
    }
    if (array->len < 0) return false;
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    if (!storage) return false;
    if (native_json_conversion_active(context, array)) return false;

    context.active_arrays.push_back(array);
    bool success = true;
    for (size_t index = 0; index < static_cast<size_t>(array->len); ++index) {
        NativeTypedArrayRow row{};
        if (!native_typed_array_row_at(array, index, &row)) {
            success = false;
            break;
        }
        if (row.type_id == 0) {
            VjValue const element = native_normalize_any_value(
                native_unpack_value_bits(array->data[index]));
            if (native_json_value_is_callable(element)) {
                if (!vj_json_array_push(json_array, vj_json_null())) {
                    success = false;
                    break;
                }
                continue;
            }
            VjJsonValue* json_element = nullptr;
            if (!native_value_to_json_value_with_context(element, &json_element, context) ||
                !vj_json_array_push(json_array, json_element)) {
                vj_json_free(json_element);
                success = false;
                break;
            }
            continue;
        }
        VjJsonValue* const json_object = vj_json_array_add_object(json_array);
        if (!json_object || !native_typed_array_row_to_json(storage, row, json_object, context)) {
            success = false;
            break;
        }
    }
    context.active_arrays.pop_back();
    return success;
}

struct NativeJsonTextWriter {
    std::string text;
    bool has_exact_reservation = false;

    void note_capacity_growth(size_t previous_capacity) const {
        if (has_exact_reservation && text.capacity() > previous_capacity) {
            native_json_profile_note_response_writer_capacity_growth();
        }
    }

    bool reserve_exact(size_t required_capacity) {
        try {
            text.reserve(required_capacity);
        } catch (const std::bad_alloc&) {
            return false;
        } catch (const std::length_error&) {
            return false;
        }
        has_exact_reservation = true;
        native_json_profile_note_response_writer_reservation();
        return true;
    }

    bool append(const char* data, size_t length) {
        if (!data && length != 0) return false;
        size_t const previous_capacity = text.capacity();
        try {
            text.append(data ? data : "", length);
        } catch (const std::bad_alloc&) {
            return false;
        }
        note_capacity_growth(previous_capacity);
        return true;
    }

    bool append_char(char value) {
        size_t const previous_capacity = text.capacity();
        try {
            text.push_back(value);
        } catch (const std::bad_alloc&) {
            return false;
        }
        note_capacity_growth(previous_capacity);
        return true;
    }

    bool append_json_string(const char* data, size_t length) {
        if (!data && length != 0) return false;
        static constexpr char hex[] = "0123456789ABCDEF";
        size_t const previous_capacity = text.capacity();
        try {
            text.push_back('"');
            for (size_t index = 0; index < length; ++index) {
                const unsigned char value = static_cast<unsigned char>(data[index]);
                if (value == 0xed && index + 2 < length &&
                    static_cast<unsigned char>(data[index + 1]) >= 0xa0 &&
                    static_cast<unsigned char>(data[index + 1]) <= 0xbf &&
                    (static_cast<unsigned char>(data[index + 2]) & 0xc0) == 0x80) {
                    const auto second = static_cast<unsigned char>(data[index + 1]);
                    const auto third = static_cast<unsigned char>(data[index + 2]);
                    const auto surrogate = static_cast<unsigned char>(
                        ((value & 0x0f) << 4) | ((second & 0x30) >> 2));
                    const auto low = static_cast<unsigned char>(
                        ((second & 0x0f) << 6) | (third & 0x3f));
                    text.append("\\u");
                    text.push_back(hex[surrogate >> 4]);
                    text.push_back(hex[surrogate & 0x0f]);
                    text.push_back(hex[low >> 4]);
                    text.push_back(hex[low & 0x0f]);
                    index += 2;
                    continue;
                }
                switch (value) {
                    case '"': text.append("\\\""); break;
                    case '\\': text.append("\\\\"); break;
                    case '\b': text.append("\\b"); break;
                    case '\f': text.append("\\f"); break;
                    case '\n': text.append("\\n"); break;
                    case '\r': text.append("\\r"); break;
                    case '\t': text.append("\\t"); break;
                    default:
                        if (value < 0x20) {
                            text.append("\\u00");
                            text.push_back(hex[value >> 4]);
                            text.push_back(hex[value & 0x0f]);
                        } else {
                            text.push_back(static_cast<char>(value));
                        }
                        break;
                }
            }
            text.push_back('"');
        } catch (const std::bad_alloc&) {
            return false;
        }
        note_capacity_growth(previous_capacity);
        return true;
    }
};

static bool native_json_size_add(size_t* total, size_t amount) {
    if (!total || amount > SIZE_MAX - *total) return false;
    *total += amount;
    return true;
}

static bool native_json_measure_escaped_string(const char* data, size_t length,
                                               size_t* measured) {
    if (!measured || (!data && length != 0)) return false;
    size_t total = 2;
    for (size_t index = 0; index < length; ++index) {
        unsigned char const value = static_cast<unsigned char>(data[index]);
        size_t encoded_length = 1;
        switch (value) {
            case '"':
            case '\\':
            case '\b':
            case '\f':
            case '\n':
            case '\r':
            case '\t':
                encoded_length = 2;
                break;
            default:
                if (value < 0x20) encoded_length = 6;
                break;
        }
        if (!native_json_size_add(&total, encoded_length)) return false;
    }
    *measured = total;
    return true;
}

static bool native_json_measure_typed_row(const NativeDynamicArrayStorage* storage,
                                          const NativeTypedArrayRow& row,
                                          const VjTypeInfo* type, size_t* measured) {
    if (!storage || !type || !measured || row.type_id == 0 ||
        row.field_count != type->field_count ||
        row.field_offset > storage->typed_native_strings.size() ||
        row.field_count > storage->typed_native_strings.size() - row.field_offset) {
        return false;
    }
    size_t total = 1;
    for (size_t index = 0; index < type->field_count; ++index) {
        VjTypeFieldInfo const& field = type->fields[index];
        if (!field.name || field.index >= row.field_count) return false;
        const VjTypeInfo* const field_type = vj_type_get(field.type_id);
        if (!field_type || field_type->kind != VJ_TYPE_STRING) return false;
        if (index != 0 && !native_json_size_add(&total, 1)) return false;

        size_t key_size = 0;
        if (!native_json_measure_escaped_string(field.name, std::strlen(field.name),
                                                &key_size) ||
            !native_json_size_add(&total, key_size) ||
            !native_json_size_add(&total, 1)) {
            return false;
        }

        size_t const raw_index = row.field_offset + field.index;
        NativeTypedStringView const& raw = storage->typed_native_strings[raw_index];
        if (!raw.owner && raw.byte_offset == SIZE_MAX) return false;
        if (raw.owner && raw.owner->length < 0) return false;
        NativeTypedStringData const raw_data = native_typed_string_data(storage, raw_index);
        size_t value_size = 0;
        if (!native_json_measure_escaped_string(raw_data.chars, raw_data.length,
                                                &value_size) ||
            !native_json_size_add(&total, value_size)) {
            return false;
        }
    }
    if (!native_json_size_add(&total, 1)) return false;
    *measured = total;
    return true;
}

// The exact reservation is intentionally limited to the homogeneous raw-string
// row layout emitted by native database lowering. Any dynamic, mixed, or
// materialized value returns false and keeps the general writer path unchanged.
static bool native_json_measure_typed_array(VjDynArray* array, size_t* measured) {
    if (!array || !measured || array->len < 0) return false;
    if (array->len == 0) {
        *measured = 2;
        return true;
    }
    uint64_t const row_count_u64 = static_cast<uint64_t>(array->len);
    if (row_count_u64 > SIZE_MAX) return false;
    size_t const row_count = static_cast<size_t>(row_count_u64);
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    if (!storage || (!storage->typed_db_only && row_count > storage->typed_rows.size())) {
        return false;
    }
    NativeTypedRowLayout const& layout = storage->typed_row_layout;
    if (!layout.valid || layout.element_count != row_count || layout.type_id == 0 ||
        layout.field_count == 0 ||
        ((!storage->typed_db_only && layout.fields_end != storage->typed_fields.size()) ||
         layout.fields_end != layout.strings_end) ||
        layout.strings_end != storage->typed_native_strings.size()) {
        return false;
    }
    const VjTypeInfo* const type = vj_type_get(layout.type_id);
    if (!type || type->kind != VJ_TYPE_STRUCT || type->field_count != layout.field_count ||
        !type->fields) {
        return false;
    }

    if (storage->typed_json_size_valid) {
        size_t total = 2;
        if (row_count > 0) {
            if (!native_json_size_add(&total, row_count - 1) ||
                !native_json_size_add(&total, storage->typed_json_row_bytes)) {
                return false;
            }
        }
        *measured = total;
        vj::runtime::native_json_profile_note_typed_array_exact_size_fast_path();
        return true;
    }

    size_t total = 1;
    for (size_t index = 0; index < row_count; ++index) {
        NativeTypedArrayRow row{};
        if (!native_typed_array_row_at(array, index, &row) ||
            row.type_id != layout.type_id || row.field_count != layout.field_count) {
            return false;
        }
        size_t row_size = 0;
        if (!native_json_measure_typed_row(storage, row, type, &row_size) ||
            (index != 0 && !native_json_size_add(&total, 1)) ||
            !native_json_size_add(&total, row_size)) {
            return false;
        }
    }
    if (!native_json_size_add(&total, 1)) return false;
    *measured = total;
    return true;
}

static bool native_json_measure_typed_db_row_stream(VjDynArray* array, size_t* measured) {
    if (!array || !measured || array->len < 0) return false;
    NativeDynamicArrayStorage const* const storage = native_dynamic_array_storage(array);
    if (!storage) return false;
    if (!storage->typed_db_row_stream_active) {
        return native_json_measure_typed_array(array, measured);
    }
    if (storage->typed_db_row_stream_bytes.empty() ||
        storage->typed_db_row_stream_bytes.front() != '[') {
        return false;
    }
    if (storage->typed_db_row_stream_bytes.size() == SIZE_MAX) return false;
    *measured = storage->typed_db_row_stream_bytes.size() + 1;
    return true;
}

static bool native_json_measure_response_fields(const NativeJsonResponseField* fields,
                                                size_t field_count, size_t* measured,
                                                size_t depth = 0) {
    if (!measured || (field_count != 0 && !fields)) return false;
    if (depth > 64) return false;
    size_t total = 1;
    for (size_t index = 0; index < field_count; ++index) {
        NativeJsonResponseField const& field = fields[index];
        if (!field.key || field.key->length < 0) return false;
        if (static_cast<NativeJsonResponseFieldKind>(field.kind) ==
                NativeJsonResponseFieldKind::conditional_value) {
            auto const* conditional = reinterpret_cast<const NativeJsonConditionalValue*>(
                static_cast<uintptr_t>(field.value_bits));
            if (!conditional) return false;
            if (conditional->condition_bits == 0) continue;
            // Conditional values may carry arbitrary packed VJ values. Keep
            // exact reservation conservative and use the growing writer path.
            return false;
        }
        if (index != 0 && !native_json_size_add(&total, 1)) return false;

        size_t key_size = 0;
        if (!native_json_measure_escaped_string(
                field.key->chars, static_cast<size_t>(field.key->length), &key_size) ||
            !native_json_size_add(&total, key_size) || !native_json_size_add(&total, 1)) {
            return false;
        }

        size_t value_size = 0;
        switch (static_cast<NativeJsonResponseFieldKind>(field.kind)) {
            case NativeJsonResponseFieldKind::string: {
                auto const* value = reinterpret_cast<const VjNativeString*>(
                    static_cast<uintptr_t>(field.value_bits));
                if (!value) {
                    value_size = 4;
                } else if (value->length < 0 ||
                           !native_json_measure_escaped_string(
                               value->chars, static_cast<size_t>(value->length), &value_size)) {
                    return false;
                }
                break;
            }
            case NativeJsonResponseFieldKind::integer_string: {
                char buffer[32];
                auto const converted = std::to_chars(
                    buffer, buffer + sizeof(buffer), field.value_bits);
                if (converted.ec != std::errc{}) return false;
                value_size = 2 + static_cast<size_t>(converted.ptr - buffer);
                break;
            }
            case NativeJsonResponseFieldKind::array:
                if (!native_json_measure_typed_array(
                        arr_ptr(field.value_bits), &value_size)) {
                    return false;
                }
                break;
            case NativeJsonResponseFieldKind::direct_typed_array:
                if (!native_json_measure_typed_array(
                        native_direct_typed_array_from_bits(field.value_bits), &value_size)) {
                    return false;
                }
                break;
            case NativeJsonResponseFieldKind::direct_array:
                if (!native_json_measure_typed_array(
                        native_direct_response_array_from_bits(field.value_bits), &value_size)) {
                    return false;
                }
                break;
            case NativeJsonResponseFieldKind::direct_db_row_stream:
                if (!native_json_measure_typed_db_row_stream(
                        native_direct_typed_array_from_bits(field.value_bits), &value_size)) {
                    return false;
                }
                break;
            case NativeJsonResponseFieldKind::object:
                // Static objects may contain conditionally published fields,
                // so their exact size is intentionally left to the writer.
                // A measurement failure does not reject the response; the
                // caller uses the general growing buffer path.
                return false;
            case NativeJsonResponseFieldKind::nested_object: {
                auto const* nested = reinterpret_cast<const NativeJsonResponseObject*>(
                    static_cast<uintptr_t>(field.value_bits));
                if (!nested || !native_json_measure_response_fields(
                        nested->fields, nested->field_count, &value_size, depth + 1)) {
                    return false;
                }
                break;
            }
            default:
                return false;
        }
        if (!native_json_size_add(&total, value_size)) return false;
    }
    if (!native_json_size_add(&total, 1)) return false;
    *measured = total;
    return true;
}

static bool native_json_stream_value(NativeJsonTextWriter& writer, VjValue value,
                                     NativeJsonConversionContext& context);

static bool native_json_stream_json_object(NativeJsonTextWriter& writer,
                                           VjJsonObject* wrapper,
                                           NativeJsonConversionContext& context);

static bool native_json_stream_enum(NativeJsonTextWriter& writer,
                                    const VjTypeInfo* type, VjValue tag,
                                    VjValue payload, size_t field_count,
                                    NativeJsonConversionContext& context,
                                    bool* handled) {
    if (handled) *handled = type && type->kind == VJ_TYPE_ENUM;
    if (!type || type->kind != VJ_TYPE_ENUM) return true;
    if (field_count < 1 || !vj_is_int(tag)) return false;
    const VjTypeVariantInfo* variant = nullptr;
    int64_t const discriminant = vj_as_int(tag);
    for (size_t index = 0; index < type->variant_count; ++index) {
        if (type->variants[index].index == static_cast<uint32_t>(discriminant)) {
            variant = &type->variants[index];
            break;
        }
    }
    if (!variant || !variant->name ||
        (variant->payload_type_count > 0 && field_count < 2)) {
        return false;
    }
    bool success = writer.append("{\"tag\":", 7) &&
        writer.append_json_string(variant->name, std::strlen(variant->name));
    if (success && variant->payload_type_count > 0 &&
        !native_json_value_is_callable(payload)) {
        success = writer.append(",\"payload\":", 11) &&
            native_json_stream_value(writer, payload, context);
    }
    if (success) success = writer.append_char('}');
    return success;
}

static bool native_json_stream_scalar(NativeJsonTextWriter& writer, VjValue value) {
    value = native_normalize_any_value(value);
    int64_t const bits = static_cast<int64_t>(value.bits);
    if (arr_ptr(bits) || obj_ptr(bits) || native_callable_bits_acceptable(bits)) return false;
    if (vj_is_null(value)) return writer.append("null", 4);
    if (vj_is_bool(value)) return writer.append(vj_as_bool(value) ? "true" : "false",
                                                vj_as_bool(value) ? 4 : 5);
    if (vj_is_int(value)) {
        char buffer[32];
        auto const converted = std::to_chars(buffer, buffer + sizeof(buffer), vj_as_int(value));
        return converted.ec == std::errc{} &&
               writer.append(buffer, static_cast<size_t>(converted.ptr - buffer));
    }
    if (vj_is_double(value)) {
        VjJsonValue* const number = vj_json_number(vj_as_double(value));
        if (!number) return false;
        size_t length = 0;
        char* const encoded = vj_json_stringify_n(number, &length);
        vj_json_free(number);
        if (!encoded) return false;
        bool const appended = writer.append(encoded, length);
        vj_heap_free(encoded);
        return appended;
    }
    if (vj_is_string(value)) {
        VjString const* const string = vj_as_string(value);
        return string && writer.append_json_string(string->chars, string->length);
    }
    return false;
}

static bool native_json_stream_writer_callback(void* context, const char* data, size_t length) {
    auto* const writer = static_cast<NativeJsonTextWriter*>(context);
    return writer && writer->append(data, length);
}

static bool native_json_stream_static_entry(NativeJsonTextWriter& writer,
                                            const VjJsonValue* object, size_t index) {
    return vj::stdlib::vj_json_object_write_entry_impl(
        object, index, &writer, native_json_stream_writer_callback);
}

static bool native_json_stream_raw_object(NativeJsonTextWriter& writer, VjDynObject* object,
                                          NativeJsonConversionContext& context) {
    if (!object || object->field_count < 0 ||
        native_json_object_conversion_active(context, object)) {
        return false;
    }
    native_register_linked_introspection_metadata();
    const uint32_t resolved_type_id = vj_type_resolve_legacy_id(object->type_id);
    const VjTypeInfo* const type = resolved_type_id != 0 ? vj_type_get(resolved_type_id) : nullptr;
    bool enum_handled = false;
    if (!native_json_stream_enum(writer, type,
            object->field_count > 0 ? native_unpack_value_bits(object->fields[0]) : vj_value_null(),
            object->field_count > 1 ? native_unpack_value_bits(object->fields[1]) : vj_value_null(),
            static_cast<size_t>(object->field_count), context, &enum_handled)) return false;
    if (enum_handled) return true;
    context.active_objects.push_back(object);
    bool success = writer.append_char('{');
    bool first = true;
    for (int64_t index = 0; success && index < object->field_count; ++index) {
        if (!object->field_names || !object->field_names[index]) continue;
        VjValue const value = native_unpack_value_bits(object->fields[index]);
        if (native_json_value_is_callable(value)) continue;
        if (!first) success = writer.append_char(',');
        first = false;
        if (success) success = writer.append_json_string(
            object->field_names[index], std::strlen(object->field_names[index]));
        if (success) success = writer.append_char(':');
        if (success) success = native_json_stream_value(
            writer, value, context);
    }
    if (success) success = writer.append_char('}');
    context.active_objects.pop_back();
    return success;
}

static bool native_json_stream_boxed_object(NativeJsonTextWriter& writer, VjObject* object,
                                            NativeJsonConversionContext& context) {
    if (!object || native_json_object_conversion_active(context, object)) return false;
    const VjTypeInfo* const type = object->type_id != 0
        ? vj_type_get(object->type_id) : nullptr;
    bool enum_handled = false;
    if (!native_json_stream_enum(writer, type,
            object->field_count > 0 ? object->fields[0] : vj_value_null(),
            object->field_count > 1 ? object->fields[1] : vj_value_null(),
            object->field_count, context, &enum_handled)) return false;
    if (enum_handled) return true;
    context.active_objects.push_back(object);
    bool success = writer.append_char('{');
    bool first = true;
    for (size_t index = 0; success && index < object->field_count; ++index) {
        if (!object->field_names || !object->field_names[index]) continue;
        VjValue const value = native_normalize_any_value(object->fields[index]);
        if (native_json_value_is_callable(value)) continue;
        if (!first) success = writer.append_char(',');
        first = false;
        if (success) success = writer.append_json_string(
            object->field_names[index]->chars, object->field_names[index]->length);
        if (success) success = writer.append_char(':');
        if (success) success = native_json_stream_value(writer, value, context);
    }
    if (success) success = writer.append_char('}');
    context.active_objects.pop_back();
    return success;
}

static bool native_json_stream_typed_row_with_shape(
    NativeJsonTextWriter& writer, const NativeDynamicArrayStorage* storage,
    const NativeTypedArrayRow& row, const NativeJsonTypedShapeCacheSlot* shape,
    NativeJsonConversionContext& context, bool validated_layout = false) {
    if (!storage || row.type_id == 0 || !shape) return false;
    if (!validated_layout &&
        (row.field_offset > storage->typed_native_strings.size() ||
         row.field_count > storage->typed_native_strings.size() - row.field_offset)) {
        return false;
    }

    bool success = writer.append_char('{');
    bool first = true;
    for (size_t index = 0; success && index < shape->fields.size(); ++index) {
        const NativeJsonTypedFieldPlan& field = shape->fields[index];
        size_t const raw_index = row.field_offset + field.field_index;
        if (raw_index >= storage->typed_native_strings.size()) return false;
        NativeTypedStringView const& raw = storage->typed_native_strings[raw_index];
        VjValue value{};
        if (!raw.owner && raw.byte_offset == SIZE_MAX) {
            if (row.field_offset > storage->typed_fields.size() ||
                field.field_index >= row.field_count ||
                row.field_count > storage->typed_fields.size() - row.field_offset) {
                return false;
            }
            value = native_unpack_value_bits(storage->typed_fields[
                row.field_offset + field.field_index]);
            if (native_json_value_is_callable(value)) continue;
        }
        if (!first) success = writer.append_char(',');
        first = false;
        if (success) success = writer.append_json_string(field.name, field.name_length);
        if (success) success = writer.append_char(':');
        if (raw.owner || raw.byte_offset != SIZE_MAX) {
            NativeTypedStringData const raw_data = native_typed_string_data(storage, raw_index);
            if (!field.string_type) return false;
            success = writer.append_json_string(raw_data.chars, raw_data.length);
        } else if (success) {
            success = native_json_stream_value(writer, value, context);
        }
    }
    if (success) success = writer.append_char('}');
    return success;
}

static bool native_json_stream_typed_row(NativeJsonTextWriter& writer,
                                         const NativeDynamicArrayStorage* storage,
                                         const NativeTypedArrayRow& row,
                                         NativeJsonConversionContext& context) {
    const NativeJsonTypedShapeCacheSlot* const shape = native_json_typed_shape_for_row(
        storage, row.type_id, row.field_count);
    return native_json_stream_typed_row_with_shape(writer, storage, row, shape, context);
}

// A typed array produced by the native database-row lowering has one stable
// row shape for its entire lifetime. Validate that contract before writing any
// bytes, then reuse the resolved shape for every row. Mixed arrays deliberately
// return false here so the caller can retain the general per-element path.
static bool native_json_stream_homogeneous_typed_array(
    NativeJsonTextWriter& writer, VjDynArray* array,
    NativeDynamicArrayStorage* storage, NativeJsonConversionContext& context,
    bool* applicable) {
    if (applicable) *applicable = false;
    if (!array || !storage || array->len <= 0 ||
        (!storage->typed_db_only &&
         static_cast<size_t>(array->len) > storage->typed_rows.size())) {
        return false;
    }
    NativeTypedRowLayout const& layout = storage->typed_row_layout;
    if (!layout.valid || layout.element_count != static_cast<size_t>(array->len) ||
        layout.type_id == 0 || layout.field_count == 0 ||
        ((!storage->typed_db_only && layout.fields_end != storage->typed_fields.size()) ||
         layout.fields_end != layout.strings_end) ||
        layout.strings_end != storage->typed_native_strings.size()) {
        return false;
    }
    const NativeJsonTypedShapeCacheSlot* const shape = native_json_typed_shape_for_row(
        storage, layout.type_id, layout.field_count);
    if (!shape) return false;
    if (applicable) *applicable = true;
    native_json_profile_note_typed_row_layout_fast_path();

    context.active_arrays.push_back(array);
    bool success = writer.append_char('[');
    for (size_t index = 0; success && index < static_cast<size_t>(array->len); ++index) {
        if (index != 0) success = writer.append_char(',');
        if (success) {
            NativeTypedArrayRow row{};
            if (!native_typed_array_row_at(array, index, &row) ||
                row.type_id != layout.type_id || row.field_count != layout.field_count) {
                success = false;
                break;
            }
            success = native_json_stream_typed_row_with_shape(
                writer, storage, row, shape, context, true);
        }
    }
    if (success) success = writer.append_char(']');
    context.active_arrays.pop_back();
    return success;
}

static bool native_json_stream_dynamic_array(NativeJsonTextWriter& writer, VjDynArray* array,
                                             NativeJsonConversionContext& context) {
    if (!array || array->len < 0 || native_json_conversion_active(context, array)) return false;
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    if (!storage || (!storage->typed_db_only &&
                     static_cast<size_t>(array->len) > storage->typed_rows.size())) {
        return false;
    }
    bool homogeneous_typed = false;
    bool const homogeneous_result = native_json_stream_homogeneous_typed_array(
        writer, array, storage, context, &homogeneous_typed);
    if (homogeneous_typed) return homogeneous_result;
    context.active_arrays.push_back(array);
    bool success = writer.append_char('[');
    for (size_t index = 0; success && index < static_cast<size_t>(array->len); ++index) {
        if (index != 0) success = writer.append_char(',');
        NativeTypedArrayRow row{};
        if (!native_typed_array_row_at(array, index, &row)) {
            success = false;
            break;
        }
        if (row.type_id != 0) {
            success = native_json_stream_typed_row(writer, storage, row, context);
        } else {
            VjValue const value = native_unpack_value_bits(array->data[index]);
            success = native_json_value_is_callable(value)
                ? writer.append("null", 4)
                : native_json_stream_value(writer, value, context);
        }
    }
    if (success) success = writer.append_char(']');
    context.active_arrays.pop_back();
    return success;
}

static bool native_json_stream_array(NativeJsonTextWriter& writer, VjValue value,
                                     NativeJsonConversionContext& context) {
    value = native_normalize_any_value(value);
    int64_t const bits = static_cast<int64_t>(value.bits);
    VjDynArray* array = arr_ptr(bits);
    if (!array && vj_is_int(value)) array = arr_ptr(vj_as_int(value));
    if (array) return native_json_stream_dynamic_array(writer, array, context);

    VjArray* const boxed = vj_is_array(value) ? vj_as_array(value) : nullptr;
    if (!boxed || native_json_conversion_active(context, boxed)) return false;
    context.active_arrays.push_back(boxed);
    bool success = writer.append_char('[');
    for (size_t index = 0; success && index < boxed->count; ++index) {
        if (index != 0) success = writer.append_char(',');
        if (success) {
            success = native_json_value_is_callable(boxed->elements[index])
                ? writer.append("null", 4)
                : native_json_stream_value(writer, boxed->elements[index], context);
        }
    }
    if (success) success = writer.append_char(']');
    context.active_arrays.pop_back();
    return success;
}

static bool native_json_stream_response_array_field(
    NativeJsonTextWriter& writer, int64_t value_bits, NativeJsonConversionContext& context,
    NativeJsonResponseFieldKind kind) {
    if (kind == NativeJsonResponseFieldKind::direct_db_row_stream) {
        VjDynArray* const array = native_direct_typed_array_from_bits(value_bits);
        if (!array) return false;
        NativeDynamicArrayStorage const* const storage = native_dynamic_array_storage(array);
        if (storage && storage->typed_db_row_stream_active &&
            !storage->typed_db_row_stream_bytes.empty() &&
            storage->typed_db_row_stream_bytes.front() == '[') {
            return writer.append(storage->typed_db_row_stream_bytes.data(),
                                 storage->typed_db_row_stream_bytes.size()) &&
                writer.append_char(']');
        }
        // Detached async DB results cannot use the live-cursor byte stream,
        // but they retain the same compiler-proven typed-row shape. Serialize
        // that compact sidecar representation through the typed-array path.
        return native_json_stream_dynamic_array(writer, array, context);
    }
    if (kind == NativeJsonResponseFieldKind::direct_typed_array ||
        kind == NativeJsonResponseFieldKind::direct_array) {
        VjDynArray* const array = kind == NativeJsonResponseFieldKind::direct_typed_array
            ? native_direct_typed_array_from_bits(value_bits)
            : native_direct_response_array_from_bits(value_bits);
        if (!array) return false;
        native_json_profile_note_response_array_direct_handle_fast_path();
        return native_json_stream_dynamic_array(writer, array, context);
    }
    if (VjDynArray* const array = arr_ptr(value_bits)) {
        native_json_profile_note_response_array_handle_fast_path();
        return native_json_stream_dynamic_array(writer, array, context);
    }
    return native_json_stream_array(writer, native_unpack_value_bits(value_bits), context);
}

static bool native_json_stream_value(NativeJsonTextWriter& writer, VjValue value,
                                     NativeJsonConversionContext& context) {
    if (native_json_stream_scalar(writer, value)) return true;
    value = native_normalize_any_value(value);
    int64_t const bits = static_cast<int64_t>(value.bits);

    if (VjDynObject* const object = obj_ptr(bits)) {
        return native_json_stream_raw_object(writer, object, context);
    }
    if (native_is_boxed_object(value)) {
        return native_json_stream_boxed_object(writer, native_as_boxed_object(value), context);
    }
    if (vj_is_json(value)) {
        VjJsonObject* const wrapper = vj_as_json(value);
        if (!wrapper || !wrapper->json) return false;
        if (wrapper->dynamic_count == 0) {
            return vj::stdlib::vj_json_write_value_impl(
                wrapper->json, &writer, native_json_stream_writer_callback);
        }
        if (!vj_json_is_object(wrapper->json) ||
            native_json_object_conversion_active(context, wrapper)) {
            return false;
        }
        context.active_objects.push_back(wrapper);
        bool const success = native_json_stream_json_object(writer, wrapper, context);
        context.active_objects.pop_back();
        return success;
    }
    if (arr_ptr(bits) || (vj_is_int(value) && arr_ptr(vj_as_int(value))) || vj_is_array(value)) {
        return native_json_stream_array(writer, value, context);
    }
    return false;
}

static bool native_json_write_response_fields(const NativeJsonResponseField* fields,
                                              size_t field_count,
                                              NativeJsonTextWriter* writer,
                                              size_t depth = 0) {
    if (!writer || (field_count != 0 && !fields) || depth > 64) return false;
    NativeJsonConversionContext context;
    bool success = writer->append_char('{');
    bool wrote_field = false;
    for (size_t index = 0; success && index < field_count; ++index) {
        NativeJsonResponseField const& field = fields[index];
        if (!field.key || field.key->length < 0) return false;
        NativeJsonResponseFieldKind kind =
            static_cast<NativeJsonResponseFieldKind>(field.kind);
        int64_t value_bits = field.value_bits;
        NativeJsonConditionalValue const* conditional = nullptr;
        if (kind == NativeJsonResponseFieldKind::conditional_value) {
            conditional = reinterpret_cast<const NativeJsonConditionalValue*>(
                static_cast<uintptr_t>(field.value_bits));
            if (!conditional) return false;
            if (conditional->condition_bits == 0) continue;
            kind = static_cast<NativeJsonResponseFieldKind>(conditional->value_kind);
            value_bits = conditional->value_bits;
            if (kind == NativeJsonResponseFieldKind::nested_object ||
                kind == NativeJsonResponseFieldKind::conditional_value) {
                return false;
            }
        }
        if (wrote_field) success = writer->append_char(',');
        if (success) success = writer->append_json_string(
            field.key->chars, static_cast<size_t>(field.key->length));
        if (success) success = writer->append_char(':');
        if (!success) break;
        wrote_field = true;

        switch (kind) {
            case NativeJsonResponseFieldKind::string: {
                auto const* value = reinterpret_cast<const VjNativeString*>(
                    static_cast<uintptr_t>(value_bits));
                if (!value) {
                    success = writer->append("null", 4);
                } else if (value->length < 0) {
                    return false;
                } else {
                    success = writer->append_json_string(
                        value->chars, static_cast<size_t>(value->length));
                }
                break;
            }
            case NativeJsonResponseFieldKind::integer_string: {
                char buffer[32];
                auto const converted = std::to_chars(
                    buffer, buffer + sizeof(buffer), value_bits);
                success = converted.ec == std::errc{} &&
                    writer->append_char('"') &&
                    writer->append(buffer, static_cast<size_t>(converted.ptr - buffer)) &&
                    writer->append_char('"');
                break;
            }
            case NativeJsonResponseFieldKind::array:
                success = native_json_stream_response_array_field(
                    *writer, value_bits, context, NativeJsonResponseFieldKind::array);
                break;
            case NativeJsonResponseFieldKind::direct_typed_array:
                success = native_json_stream_response_array_field(
                    *writer, value_bits, context,
                    NativeJsonResponseFieldKind::direct_typed_array);
                break;
            case NativeJsonResponseFieldKind::direct_array:
                success = native_json_stream_response_array_field(
                    *writer, value_bits, context, NativeJsonResponseFieldKind::direct_array);
                break;
            case NativeJsonResponseFieldKind::direct_db_row_stream:
                success = native_json_stream_response_array_field(
                    *writer, value_bits, context,
                    NativeJsonResponseFieldKind::direct_db_row_stream);
                break;
            case NativeJsonResponseFieldKind::object:
                success = native_json_stream_value(
                    *writer, native_unpack_value_bits(value_bits), context);
                break;
            case NativeJsonResponseFieldKind::nested_object: {
                auto const* nested = reinterpret_cast<const NativeJsonResponseObject*>(
                    static_cast<uintptr_t>(value_bits));
                success = nested && native_json_write_response_fields(
                    nested->fields, nested->field_count, writer, depth + 1);
                break;
            }
            case NativeJsonResponseFieldKind::conditional_value:
                return false;
            default:
                return false;
        }
    }
    if (success) success = writer->append_char('}');
    return success && writer->text.size() < SIZE_MAX;
}

static bool native_json_build_response_fields(const NativeJsonResponseField* fields,
                                              size_t field_count,
                                              NativeJsonTextWriter* writer) {
    if (!writer || (field_count != 0 && !fields)) return false;
    size_t measured_capacity = 0;
    if (native_json_measure_response_fields(fields, field_count, &measured_capacity) &&
        !writer->reserve_exact(measured_capacity)) {
        return false;
    }
    return native_json_write_response_fields(fields, field_count, writer);
}

bool native_json_stream_response_fields_impl(const NativeJsonResponseField* fields,
                                             size_t field_count, NativeJsonBuffer* output) {
    if (!output || (field_count != 0 && !fields)) return false;
    output->bytes.reset();
    output->length = 0;

    NativeJsonTextWriter writer;
    if (!native_json_build_response_fields(fields, field_count, &writer)) return false;
    char* const bytes = static_cast<char*>(vj_heap_alloc(writer.text.size() + 1));
    if (!bytes) return false;
    std::memcpy(bytes, writer.text.data(), writer.text.size());
    bytes[writer.text.size()] = '\0';
    output->bytes.reset(bytes);
    output->length = writer.text.size();
    native_consume_direct_response_arrays(fields, field_count);
    return true;
}

bool native_json_stream_response_fields_callback_impl(
    const NativeJsonResponseField* fields, size_t field_count,
    NativeJsonResponseBodyCallback callback, void* context) {
    native_json_profile_register_report();
    if (!callback || (field_count != 0 && !fields)) return false;

    NativeJsonTextWriter writer;
    if (!native_json_build_response_fields(fields, field_count, &writer)) return false;
    bool const committed = callback(context, writer.text.data(), writer.text.size());
    if (committed) native_consume_direct_response_arrays(fields, field_count);
    return committed;
}

bool native_json_stream_response_fields_owned_callback_impl(
    const NativeJsonResponseField* fields, size_t field_count,
    NativeJsonResponseOwnedBodyCallback callback, void* context) {
    native_json_profile_register_report();
    if (!callback || (field_count != 0 && !fields)) return false;
    NativeJsonTextWriter writer;
    if (!native_json_build_response_fields(fields, field_count, &writer)) return false;
    bool const committed = callback(context, std::move(writer.text));
    if (committed) native_consume_direct_response_arrays(fields, field_count);
    return committed;
}

static bool native_json_stream_json_object(NativeJsonTextWriter& writer,
                                           VjJsonObject* wrapper,
                                           NativeJsonConversionContext& context) {
    if (!wrapper || !wrapper->json || !vj_json_is_object(wrapper->json)) return false;
    size_t const base_count = vj_json_object_size(wrapper->json);
    bool success = writer.append_char('{');
    bool first = true;
    for (size_t index = 0; success && index < base_count; ++index) {
        const char* key = nullptr;
        size_t key_length = 0;
        if (!vj::stdlib::vj_json_object_key_view_impl(
                wrapper->json, index, &key, &key_length) || !key) {
            success = false;
            break;
        }
        VjValue* const dynamic = native_dynamic_object_value(wrapper, key);
        if (dynamic && native_json_value_is_callable(*dynamic)) continue;
        if (!first) success = writer.append_char(',');
        first = false;
        if (success) success = writer.append_json_string(key, key_length);
        if (success) success = writer.append_char(':');
        if (!success) break;
        success = dynamic
            ? native_json_stream_value(writer, *dynamic, context)
            : native_json_stream_static_entry(writer, wrapper->json, index);
    }
    for (size_t index = 0; success && index < wrapper->dynamic_count; ++index) {
        VjString* const key = wrapper->dynamic_keys ? wrapper->dynamic_keys[index] : nullptr;
        if (!key || vj_json_object_has(wrapper->json, key->chars)) continue;
        if (native_json_value_is_callable(wrapper->dynamic_values[index])) continue;
        if (!first) success = writer.append_char(',');
        first = false;
        if (success) success = writer.append_json_string(key->chars, key->length);
        if (success) success = writer.append_char(':');
        if (success) success = native_json_stream_value(
            writer, wrapper->dynamic_values[index], context);
    }
    if (success) success = writer.append_char('}');
    return success;
}

bool native_json_stream_deferred_wrapper_impl(int64_t value_bits, NativeJsonBuffer* output) {
    if (!output) return false;
    output->bytes.reset();
    output->length = 0;
    VjValue const value = native_unpack_value_bits(value_bits);
    if (!vj_is_json(value)) return false;
    VjJsonObject* const wrapper = vj_as_json(value);
    if (!wrapper || !wrapper->json || wrapper->dynamic_count == 0 ||
        !vj_json_is_object(wrapper->json)) {
        return false;
    }

    NativeJsonTextWriter writer;
    NativeJsonConversionContext context;
    context.active_objects.push_back(wrapper);
    bool const success = native_json_stream_json_object(writer, wrapper, context);
    context.active_objects.pop_back();
    if (!success || writer.text.size() == SIZE_MAX) return false;
    char* const bytes = static_cast<char*>(vj_heap_alloc(writer.text.size() + 1));
    if (!bytes) return false;
    std::memcpy(bytes, writer.text.data(), writer.text.size());
    bytes[writer.text.size()] = '\0';
    output->bytes.reset(bytes);
    output->length = writer.text.size();
    return true;
}

static bool native_encode_deferred_wrapper_fields(
    VjJsonValue* target, VjJsonObject* wrapper, NativeJsonConversionContext& context);

static bool native_append_deferred_value_field(
    VjJsonValue* json_object, const char* key, VjValue value,
    NativeJsonConversionContext& context) {
    if (native_json_value_is_callable(value)) return true;
    bool scalar_handled = false;
    if (native_json_append_scalar_field(json_object, key, value, &scalar_handled)) {
        return true;
    }
    if (scalar_handled) return false;

    value = native_normalize_any_value(value);
    int64_t const bits = static_cast<int64_t>(value.bits);
    if (vj_is_json(value)) {
        VjJsonObject* const nested = vj_as_json(value);
        if (!nested || !nested->json || !vj_json_is_object(nested->json) ||
            native_json_object_conversion_active(context, nested)) {
            return false;
        }
        VjJsonValue* const nested_object = vj_json_object_add_object(json_object, key);
        if (!nested_object) return false;
        context.active_objects.push_back(nested);
        bool const success = native_encode_deferred_wrapper_fields(
            nested_object, nested, context);
        context.active_objects.pop_back();
        if (!success) {
            vj_json_object_remove(json_object, key);
        }
        return success;
    }
    VjDynArray* array = arr_ptr(bits);
    if (!array && vj_is_int(value)) array = arr_ptr(vj_as_int(value));
    if (!array && !vj_is_array(value)) {
        return false;
    }
    VjJsonValue* const json_array = vj_json_object_add_array(json_object, key);
    bool const success = json_array && native_append_deferred_typed_array(json_array, value, context);
    return success;
}

static bool native_encode_deferred_wrapper_fields(
    VjJsonValue* target, VjJsonObject* wrapper, NativeJsonConversionContext& context) {
    if (!target || !wrapper || !wrapper->json || !vj_json_is_object(wrapper->json)) return false;

    size_t const base_count = vj_json_object_size(wrapper->json);
    for (size_t index = 0; index < base_count; ++index) {
        const char* key = nullptr;
        size_t key_length = 0;
        if (!vj::stdlib::vj_json_object_key_view_impl(
                wrapper->json, index, &key, &key_length) || !key) {
            return false;
        }
        VjValue const* const dynamic = native_dynamic_object_value(wrapper, key);
        if (dynamic) {
            if (!native_append_deferred_value_field(target, key, *dynamic, context)) {
                return false;
            }
            continue;
        }

        if (!vj::stdlib::vj_json_object_copy_scalar_entry_impl(target, wrapper->json, index)) {
            return false;
        }
    }

    for (size_t index = 0; index < wrapper->dynamic_count; ++index) {
        VjString* const key = wrapper->dynamic_keys ? wrapper->dynamic_keys[index] : nullptr;
        if (!key || vj_json_object_has(wrapper->json, key->chars)) continue;
        if (!native_append_deferred_value_field(
                target, key->chars, wrapper->dynamic_values[index], context)) {
            return false;
        }
    }
    return true;
}

bool native_json_encode_deferred_wrapper_impl(int64_t value_bits, VjJsonValue** out) {
    if (!out) return false;
    *out = nullptr;
    VjValue const value = native_unpack_value_bits(value_bits);
    if (!vj_is_json(value)) return false;
    VjJsonObject* const wrapper = vj_as_json(value);
    if (!wrapper || !wrapper->json || wrapper->dynamic_count == 0) return false;

    VjJsonValue* const target = vj_json_object();
    if (!target) return false;
    NativeJsonConversionContext context;
    context.active_objects.push_back(wrapper);
    bool const success = native_encode_deferred_wrapper_fields(target, wrapper, context);
    context.active_objects.pop_back();
    if (!success) {
        vj_json_free(target);
        return false;
    }
    *out = target;
    return true;
}

bool native_json_encode_value_impl(int64_t value_bits, VjJsonValue** out) {
    return native_value_to_json_value(native_unpack_value_bits(value_bits), out);
}

int64_t native_json_track_value_impl(int64_t value_bits) {
    native_track_returned_value(value_bits);
    return value_bits;
}

static VjValue native_json_value_to_value_impl(const VjJsonValue* value) {
    VjValue result{};
    result.bits = static_cast<uint64_t>(native_json_decode_value_impl(value));
    return result;
}

static VjValue native_json_lookup_path_value(VjValue current, const char* path) { // NOLINT(readability-function-size): JSON path traversal preserves one recursive lookup state machine.
    if (!path || path[0] == '\0') {
        return current;
    }

    const char* cursor = path;
    while (*cursor != '\0') {
        while (*cursor == '.') {
            ++cursor;
        }
        if (*cursor == '\0') {
            break;
        }

        if (*cursor == '[') {
            ++cursor;
            if (*cursor < '0' || *cursor > '9') {
                return vj_value_null();
            }

            size_t index = 0;
            while (*cursor >= '0' && *cursor <= '9') {
                index = (index * 10U) + (size_t)(*cursor - '0');
                ++cursor;
            }
            if (*cursor != ']') {
                return vj_value_null();
            }
            ++cursor;
            bool const final_segment = *cursor == '\0';

            VjDynArray const* legacy = arr_ptr((int64_t)current.bits);
            if (legacy) {
                if (index >= (size_t)legacy->len) {
                    return vj_value_null();
                }
                int64_t const value = legacy->data[index];
                if (final_segment) {
                    native_retain_object_field_value(value);
                }
                current = native_unpack_value_bits(value);
                continue;
            }

            if (vj_is_array(current)) {
                VjArray const* arr = vj_as_array(current);
                if (!arr || index >= arr->count) {
                    return vj_value_null();
                }
                current = arr->elements[index];
                if (final_segment) {
                    native_retain_object_field_value((int64_t)current.bits);
                }
                continue;
            }

            if (vj_is_json(current)) {
                VjJsonObject const* wrapped = vj_as_json(current);
                if (!wrapped || !wrapped->json || !vj_json_is_array(wrapped->json)) {
                    return vj_value_null();
                }
                VjJsonValue* child = vj_json_array_get(wrapped->json, index);
                current = native_json_value_to_value_impl(child);
                vj_json_free(child);
                continue;
            }

            return vj_value_null();
        }

        const char* start = cursor;
        while (*cursor != '\0' && *cursor != '.' && *cursor != '[') {
            ++cursor;
        }
        size_t const key_len = (size_t)(cursor - start);
        if (key_len == 0) {
            return vj_value_null();
        }
        bool const final_segment = *cursor == '\0';

        VjDynObject const* dynamic_object = obj_ptr((int64_t)current.bits);
        VjJsonObject* wrapped = vj_is_json(current) ? vj_as_json(current) : nullptr;
        if (!dynamic_object &&
            (!wrapped || !wrapped->json || !vj_json_is_object(wrapped->json))) {
            return vj_value_null();
        }

        std::string key;
        try {
            key.assign(start, key_len);
        } catch (const std::bad_alloc&) {
            return vj_value_null();
        }

        if (dynamic_object) {
            bool found = false;
            for (int64_t i = 0; i < dynamic_object->field_count; ++i) {
                if (!dynamic_object->field_names || !dynamic_object->field_names[i] ||
                    strlen(dynamic_object->field_names[i]) != key_len ||
                    memcmp(dynamic_object->field_names[i], key.data(), key_len) != 0) {
                    continue;
                }
                current = native_unpack_value_bits(dynamic_object->fields[i]);
                if (final_segment) {
                    native_retain_object_field_value((int64_t)current.bits);
                }
                found = true;
                break;
            }
            if (!found) {
                return vj_value_null();
            }
            continue;
        }

        VjValue const* dynamic = native_dynamic_object_value(wrapped, key.c_str());
        if (dynamic) {
            current = *dynamic;
            if (final_segment) {
                native_retain_object_field_value((int64_t)current.bits);
            }
            continue;
        }

        VjJsonValue* child = vj_json_object_get(wrapped->json, key.c_str());
        current = native_json_value_to_value_impl(child);
        vj_json_free(child);
    }

    return current;
}

static VjJsonValue* native_expect_json_wrapper(int64_t value_bits) {
    VjValue const value = native_unpack_value_bits(value_bits);
    if (!vj_is_json(value)) {
        return nullptr;
    }
    VjJsonObject const* wrapped = vj_as_json(value);
    return wrapped ? wrapped->json : nullptr;
}

static yyjson_doc* native_read_json_doc(const VjNativeString* json) {
    return yyjson_read(json ? json->chars : "", json ? (size_t)json->length : 0, 0);
}

const VjJsonValue* native_json_expect_wrapper_impl(int64_t value_bits) {
    VjValue const value = native_unpack_value_bits(value_bits);
    if (vj_is_json(value)) {
        VjJsonObject const* const wrapper = vj_as_json(value);
        return wrapper ? wrapper->json : nullptr;
    }

    // Native HTTP frames can return JSON wrappers owned by the native runtime
    // request scope. Those wrappers are registered in the native boxed-object
    // registry, not necessarily in the VM GC registry used by vj_is_json().
    // Validate provenance against the owning registry before inspecting the
    // wrapper; never reinterpret an arbitrary object-tag payload as a pointer.
    if ((value.bits & (VJ_QNAN_TAG_MASK | VJ_TAG_MASK)) !=
        (VJ_QNAN | (static_cast<uint64_t>(VJ_TAG_OBJECT) << VJ_TAG_SHIFT))) {
        return nullptr;
    }
    uintptr_t const payload = static_cast<uintptr_t>(value.bits & VJ_PAYLOAD_MASK);
    if (native_boxed_object_type_for_payload(payload) != VJ_OBJ_JSON) {
        return nullptr;
    }
    auto const* const wrapper = reinterpret_cast<const VjJsonObject*>(payload);
    return wrapper->json;
}

int64_t native_json_wrap_handle_impl(VjJsonValue* json) {
    VjJsonObject* wrapped = native_wrap_json_handle(json);
    return native_pack_value_bits(wrapped ? vj_value_obj((VjObj*)wrapped) : vj_value_null());
}

int64_t native_json_empty_boxed_array_impl(void) {
    return native_track_returned_aggregate(
        native_pack_value_bits(vj_value_obj((VjObj*)native_alloc_vj_array(0))));
}

bool native_json_get_legacy_object_field_impl(int64_t object_bits,
                                              const VjNativeString* key,
                                              int64_t* out_value) {
    if (!out_value) return false;
    int64_t const value = vj_rt_object_get_field_by_name(object_bits, key);
    if (value == 0) return false;
    *out_value = native_track_returned_aggregate(value);
    return true;
}

bool native_json_get_wrapper_dynamic_field_impl(void* object, const char* key,
                                                int64_t* out_value) {
    if (!object || !out_value) return false;
    VjValue const* dynamic = native_dynamic_object_value(
        static_cast<VjJsonObject*>(object), key ? key : "");
    if (!dynamic) return false;
    native_retain_object_field_value((int64_t)dynamic->bits);
    *out_value = native_track_returned_aggregate(native_pack_value_bits(*dynamic));
    return true;
}

bool native_json_remove_legacy_object_field_impl(int64_t object_bits,
                                                 const VjNativeString* key) {
    VjDynObject const* object = obj_ptr(object_bits);
    if (!object) return false;
    const char* key_chars = key ? key->chars : "";
    for (int64_t index = 0; index < object->field_count; ++index) {
        if (!object->field_names || !object->field_names[index] ||
            strcmp(object->field_names[index], key_chars) != 0) {
            continue;
        }
        bool const released_runtime_root = object->field_ownership[index].runtime_root;
        NativeCleanupScopeGuard const cleanup_scope(false);
        native_release_json_dynamic_value(&object->field_ownership[index]);
        object->fields[index] = 0;
        if (released_runtime_root) native_cleanup_if_no_async_roots();
        return true;
    }
    return false;
}

bool native_json_legacy_object_has_field_impl(int64_t object_bits,
                                              const VjNativeString* key) {
    VjDynObject const* object = obj_ptr(object_bits);
    if (!object || !key || key->length < 0) return false;
    size_t const length = static_cast<size_t>(key->length);
    for (int64_t index = 0; index < object->field_count; ++index) {
        if (!object->field_names || !object->field_names[index]) continue;
        if (std::strlen(object->field_names[index]) == length &&
            std::memcmp(object->field_names[index], key->chars, length) == 0) {
            return true;
        }
    }
    return false;
}

bool native_json_remove_wrapper_dynamic_field_impl(void* object, const char* key) {
    return native_remove_dynamic_object_value(static_cast<VjJsonObject*>(object), key);
}

bool native_json_set_legacy_object_field_impl(int64_t object_bits,
                                               const VjNativeString* key,
                                               int64_t value_bits) {
    VjDynObject const* object = obj_ptr(object_bits);
    if (!object) return false;
    const char* key_chars = key ? key->chars : "";
    for (int64_t index = 0; index < object->field_count; ++index) {
        if (!object->field_names || !object->field_names[index] ||
            strcmp(object->field_names[index], key_chars) != 0) {
            continue;
        }
        int64_t const previous = object->fields[index];
        if (previous == value_bits) return false;
        NativeDynamicValueOwnership replacement;
        if (!native_retain_stored_json_dynamic_value(
                native_unpack_value_bits(value_bits), &replacement,
                native_stored_value_is_root(object_bits))) {
            return false;
        }
        bool const released_runtime_root = object->field_ownership[index].runtime_root;
        NativeCleanupScopeGuard const cleanup_scope(false);
        native_release_json_dynamic_value(&object->field_ownership[index]);
        object->field_ownership[index] = replacement;
        object->fields[index] = value_bits;
        if (released_runtime_root) native_cleanup_if_no_async_roots();
        return true;
    }
    return false;
}

bool native_json_set_wrapper_dynamic_field_impl(void* object, const char* key,
                                                int64_t value_bits) {
    return native_set_dynamic_object_value(static_cast<VjJsonObject*>(object), key ? key : "",
                                           native_unpack_value_bits(value_bits));
}

bool native_json_is_legacy_object_handle_impl(int64_t value_bits) {
    return obj_ptr(value_bits) != nullptr;
}

int64_t native_json_lookup_value_path_impl(int64_t root_bits, const char* path) {
    VjValue const root = native_unpack_value_bits(root_bits);
    VjValue const out = native_json_lookup_path_value(root, path ? path : "");
    int64_t const out_bits = native_pack_value_bits(out);
    if (out_bits != root_bits && native_value_is_aggregate_root_candidate(out_bits)) {
        native_track_returned_value(out_bits);
    }
    return out_bits;
}

// NOLINTEND(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
}  // namespace vj::runtime

static VjValue native_json_value_to_value(const VjJsonValue* value) {
    return vj::runtime::native_json_value_to_value_impl(value);
}

#include "vj/runtime/vj_native_string_core_impl.hpp"

namespace vj::runtime {

VjNativeString* native_any_to_str_impl(int64_t value_bits) {
    VjValue const value = native_unpack_value_bits(value_bits);
    if (vj_is_json(value)) {
        return vj_builtin_json_stringify_value(value_bits);
    }
    char buffer[4096];
    native_value_to_string(value, buffer, sizeof(buffer));
    return make_native_string_cstr(buffer);
}

VjNativeString* native_unbox_string_value_impl(int64_t value_bits) {
    VjValue const value = native_unpack_value_bits(value_bits);
    if (!vj_is_string(value)) {
        return make_native_string("", 0);
    }
    VjString* str = vj_as_string(value);
    return str ? make_native_string(str->chars, str->length) : make_native_string("", 0);
}

bool native_value_equals_bits_impl(int64_t lhs_bits, int64_t rhs_bits) {
    return native_value_equals_bits(lhs_bits, rhs_bits);
}

int64_t native_array_coerce_float_elements_impl(int64_t value_bits, int64_t array_depth) {
    VjValue value = native_unpack_value_bits(value_bits);
    return array_depth > 0 && native_coerce_float_array_elements(
                                  value, static_cast<size_t>(array_depth))
        ? value_bits
        : static_cast<int64_t>(vj_value_null().bits);
}

bool native_value_truthy_impl(int64_t value_bits) {
    VjValue const value = native_unpack_value_bits(value_bits);
    if ((value.bits & VJ_QNAN_TAG_MASK) != VJ_QNAN) {
        return vj_as_double(value) != 0.0;
    }

    uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
    switch (tag) {
        case VJ_TAG_NULL:
            return false;
        case VJ_TAG_BOOL:
            return (value.bits & VJ_PAYLOAD_MASK) != 0;
        case VJ_TAG_INT:
            return static_cast<int64_t>(value.bits & VJ_PAYLOAD_MASK) != 0;
        case VJ_TAG_STRING: {
            VjObj* object = native_pointer_from_bits<VjObj>(value.bits & VJ_PAYLOAD_MASK);
            return (object != nullptr) && (reinterpret_cast<VjString*>(object)->length > 0);
        }
        default:
            return true;
    }
}

VjNativeString* native_string_callable_name_impl(int64_t value_bits) {
    VjValue const value = native_unpack_value_bits(value_bits);

    if ((value.bits & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
        uint64_t const tag = (value.bits & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
        if (tag == VJ_TAG_FUNCTION) {
            void* callable = native_pointer_from_bits<void>(value.bits & VJ_PAYLOAD_MASK);
            const char* native_name = native_dispatch_callable_symbol(callable);
            if (native_name && native_name[0]) {
                return make_native_string_cstr(native_name);
            }
            // Native AOT function values carry the generated entry address,
            // not a VjFunction heap object.  The old fallback interpreted an
            // unsymbolized code address as VjFunction and dereferenced it;
            // O2/LTO commonly removes the symbol and made callable metadata
            // crash during Express middleware registration.  A native name
            // is optional diagnostic data, so keep the safe sentinel when the
            // platform symbol lookup cannot provide one.
            return make_native_string_cstr("<fn>");
        }
        if (tag == VJ_TAG_CLOSURE) {
            void* callable = native_pointer_from_bits<void>(value.bits & VJ_PAYLOAD_MASK);
            if (native_closure_env_is(callable)) {
                void* function = native_closure_env_function(callable);
                const char* native_name = native_dispatch_callable_symbol(function);
                if (native_name && native_name[0]) {
                    return make_native_string_cstr(native_name);
                }
                return make_native_string_cstr("<closure>");
            }
            VjClosure const* closure = reinterpret_cast<VjClosure*>(callable);
            if (closure && closure->function && closure->function->name) {
                return make_native_string(closure->function->name->chars,
                                          closure->function->name->length);
            }
            return make_native_string_cstr("<closure>");
        }
        if (tag == VJ_TAG_OBJECT) {
            VjObj* obj = native_pointer_from_bits<VjObj>(value.bits & VJ_PAYLOAD_MASK);
            if (obj && obj->type == VJ_OBJ_NATIVE) {
                VjNative const* native_fn = reinterpret_cast<VjNative*>(obj);
                if (native_fn->name) {
                    return make_native_string(native_fn->name->chars, native_fn->name->length);
                }
                return make_native_string_cstr("<native fn>");
            }
        }
    }

    char buffer[256];
    size_t len = native_value_to_string(value, buffer, sizeof(buffer));
    if (len >= sizeof(buffer)) {
        len = sizeof(buffer) - 1;
    }
    return make_native_string(buffer, len);
}

int64_t native_iterator_new_native_impl(int64_t collection) {
    VjNativeIterator* iterator = new (std::nothrow) VjNativeIterator{};
    if (!iterator) {
        return 0;
    }
    iterator->magic = VJ_NATIVE_ITERATOR_MAGIC;
    iterator->collection = collection;
    if (native_value_is_aggregate_root_candidate(collection) &&
        !native_retain_stored_json_dynamic_value(native_unpack_value_bits(collection),
                                                 &iterator->collection_ownership)) {
        delete iterator;
        return 0;
    }
    iterator->string_collection = nullptr;
    iterator->is_string = false;
    VjArray const* boxed = native_vj_array_from_bits(collection);
    VjDynArray const* raw = arr_ptr(collection);
    if (boxed) {
        iterator->count = (int64_t)boxed->count;
    } else {
        iterator->count = raw ? raw->len : 0;
    }
    iterator->exhausted = (boxed == nullptr) && (raw == nullptr);
    native_register_runtime_cleanup();
    native_iterators().push_back(iterator);
    return (int64_t)(uintptr_t)iterator;
}

int64_t native_iterator_new_string_native_impl(const VjNativeString* collection) {
    VjNativeIterator* iterator = new (std::nothrow) VjNativeIterator{};
    if (!iterator) {
        return 0;
    }
    iterator->magic = VJ_NATIVE_ITERATOR_MAGIC;
    iterator->string_collection = collection;
    iterator->count = collection ? collection->length : 0;
    iterator->is_string = true;
    iterator->exhausted = (collection == nullptr);
    native_register_runtime_cleanup();
    native_iterators().push_back(iterator);
    return (int64_t)(uintptr_t)iterator;
}

bool native_iterator_next_native_impl(int64_t iterator, int64_t* out_value) {
    VjNativeIterator* iterator_state = native_iterator_from_handle(iterator);
    if (!iterator_state || !out_value || iterator_state->exhausted ||
        iterator_state->index >= iterator_state->count) {
        if (out_value) {
            *out_value = (int64_t)vj_value_null().bits;
        }
        if (iterator_state) {
            iterator_state->exhausted = true;
        }
        return false;
    }

    if (iterator_state->is_string) {
        const VjNativeString* string = iterator_state->string_collection;
        VjString* character = string
                                  ? native_alloc_vj_string(&string->chars[iterator_state->index], 1)
                                  : nullptr;
        *out_value = native_pack_value_bits(character ? vj_value_obj((VjObj*)character)
                                                      : vj_value_null());
    } else {
        VjArray const* boxed = native_vj_array_from_bits(iterator_state->collection);
        VjDynArray const* raw = arr_ptr(iterator_state->collection);
        if (boxed) {
            VjValue const value = boxed->elements[iterator_state->index];
            native_retain_object_field_value((int64_t)value.bits);
            *out_value = native_pack_value_bits(value);
        } else if (raw) {
            if (!native_materialize_typed_array_row(
                    const_cast<VjDynArray*>(raw), static_cast<size_t>(iterator_state->index))) {
                *out_value = (int64_t)vj_value_null().bits;
                iterator_state->exhausted = true;
                return false;
            }
            int64_t const value = raw->data[iterator_state->index];
            native_retain_object_field_value(value);
            *out_value = value;
        } else {
            *out_value = (int64_t)vj_value_null().bits;
            iterator_state->exhausted = true;
            return false;
        }
    }
    iterator_state->index++;
    return true;
}

void native_iterator_close_native_impl(int64_t iterator) {
    VjNativeIterator* iterator_state = native_iterator_from_handle(iterator);
    if (iterator_state) {
        iterator_state->exhausted = true;
        iterator_state->magic = 0;
        for (auto it = native_iterators().begin(); it != native_iterators().end(); ++it) {
            if (*it == iterator_state) {
                native_iterators().erase(it);
                break;
            }
        }
        native_release_json_dynamic_value(&iterator_state->collection_ownership);
        delete iterator_state;
    }
}

static int64_t native_array_allocate_impl(int64_t size, int64_t requested_capacity,
                                           bool typed_db_only = false) {
    size = std::max<int64_t>(size, 0);
    requested_capacity = std::max<int64_t>(requested_capacity, size);
    int64_t const capacity = requested_capacity > 8 ? requested_capacity : 8;
    if ((uint64_t)capacity >
            (uint64_t)(SIZE_MAX / sizeof(NativeDynamicValueOwnership)) ||
        (!typed_db_only &&
         (uint64_t)capacity > (uint64_t)(SIZE_MAX / sizeof(NativeTypedArrayRow)))) {
        return 0;
    }
    if (!l5_native_allocation_permitted_impl()) {
        return 0;
    }
    VjDynArray* array = nullptr;
    NativeDynamicArrayStorage* storage = nullptr;
    if (!g_native_request_scope_frames.empty()) {
        NativeRequestAllocationPool::ArrayPair const reusable =
            g_native_request_allocation_pool.take_array(static_cast<size_t>(capacity),
                                                        typed_db_only);
        array = reusable.array;
        storage = reusable.storage;
        if (array) ++g_native_request_scope_reused_arrays;
    }
    if (!array) {
        array = new (std::nothrow) VjDynArray{};
        if (!array) return 0;
        storage = new (std::nothrow) NativeDynamicArrayStorage{};
        if (!storage) {
            delete array;
            return 0;
        }
        storage->typed_capacity = static_cast<size_t>(capacity);
        storage->typed_db_only = typed_db_only;
        if (!typed_db_only) {
            storage->data.resize(static_cast<size_t>(capacity),
                                 static_cast<int64_t>(vj_value_null().bits));
            storage->ownership.resize(static_cast<size_t>(capacity));
            storage->typed_rows.resize(static_cast<size_t>(capacity));
        }
    }
    storage->typed_db_only = typed_db_only;
    storage->typed_json_size_valid = typed_db_only;
    if (typed_db_only && storage->typed_capacity < static_cast<size_t>(capacity)) {
        storage->typed_capacity = static_cast<size_t>(capacity);
    }
    array->magic = VJ_DYN_ARRAY_MAGIC;
    array->len = size;
    array->storage = storage;
    sync_native_dynamic_array_views(array);
    if (!storage->typed_db_only && (!array->data || !array->ownership)) {
        delete storage;
        delete array;
        return 0;
    }
    if (storage->typed_db_only) {
        vj::runtime::native_json_profile_note_typed_db_compact_array_allocation();
    }
    native_register_runtime_cleanup();
    if (!g_native_request_scope_frames.empty()) {
        g_native_request_dynamic_array_handles.insert((uintptr_t)array);
        g_native_request_dynamic_arrays.push_back((uintptr_t)array);
    } else {
        std::lock_guard<std::mutex> const guard(native_dynamic_handles_mutex());
        native_dynamic_array_handles().insert((uintptr_t)array);
    }
    return (int64_t)(uintptr_t)array;
}

int64_t native_array_new_sized_impl(int64_t size) {
    return native_array_allocate_impl(size, size);
}

int64_t native_array_new_with_capacity_impl(int64_t capacity) {
    return native_array_allocate_impl(0, capacity);
}

int64_t native_array_new_typed_db_rows_with_capacity_impl(int64_t capacity) {
    return native_array_allocate_impl(0, capacity, true);
}

static bool native_reserve_dynamic_array_impl(VjDynArray* dynamic, int64_t capacity) {
    if (!dynamic || capacity < 0 || capacity <= dynamic->cap) return true;
    if (!l5_native_allocation_permitted_impl() ||
        static_cast<uint64_t>(capacity) >
            static_cast<uint64_t>(SIZE_MAX / sizeof(int64_t)) ||
        static_cast<uint64_t>(capacity) >
            static_cast<uint64_t>(SIZE_MAX / sizeof(NativeDynamicValueOwnership))) {
        return false;
    }
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(dynamic);
    if (!storage) return false;
    try {
        if (storage->typed_db_only) {
            storage->typed_capacity = static_cast<size_t>(capacity);
        } else {
            storage->data.resize(static_cast<size_t>(capacity),
                                 static_cast<int64_t>(vj_value_null().bits));
            storage->ownership.resize(static_cast<size_t>(capacity));
            storage->typed_rows.resize(static_cast<size_t>(capacity));
            storage->typed_capacity = static_cast<size_t>(capacity);
        }
    } catch (const std::bad_alloc&) {
        return false;
    }
    sync_native_dynamic_array_views(dynamic);
    return true;
}

int64_t native_array_reserve_impl(int64_t handle, int64_t capacity) {
    if (capacity < 0) return handle;
    VjDynArray* dynamic = arr_ptr(handle);
    if (dynamic) {
        (void)native_reserve_dynamic_array_impl(dynamic, capacity);
        return handle;
    }
    VjArray* boxed = native_vj_array_from_bits(handle);
    if (!boxed || capacity <= static_cast<int64_t>(boxed->capacity) ||
        static_cast<uint64_t>(capacity) >
            static_cast<uint64_t>(SIZE_MAX / sizeof(VjValue))) {
        return handle;
    }
    VjValue* elements = static_cast<VjValue*>(vj_heap_realloc(
        boxed->elements, static_cast<size_t>(capacity) * sizeof(VjValue)));
    if (!elements) return handle;
    for (size_t index = boxed->capacity; index < static_cast<size_t>(capacity); ++index) {
        elements[index] = vj_value_null();
    }
    boxed->elements = elements;
    boxed->capacity = static_cast<size_t>(capacity);
    return handle;
}

int64_t native_array_new_impl(void) {
    return native_array_new_sized_impl(0);
}

VjNativeString* native_string_concat_parts_impl(int64_t array_bits) {
    const VjDynArray* dynamic = arr_ptr(array_bits);
    const VjArray* boxed = dynamic ? nullptr : native_vj_array_from_bits(array_bits);
    if (!dynamic && !boxed) return nullptr;
    const size_t count = dynamic ? static_cast<size_t>(dynamic->len) : boxed->count;
    auto element = [&](size_t index) {
        return dynamic ? native_unpack_value_bits(dynamic->data[index]) : boxed->elements[index];
    };
    size_t length = 0;
    // Validate before allocation or byte reads. Both array forms contain boxed
    // string values, whose uint32 length is also the VM materializer contract.
    // Do not use array_get_at: reading fragments must not retain returned roots
    // or materialize unrelated typed rows.
    for (size_t i = 0; i < count; ++i) {
        const VjValue value = element(i);
        if (!vj_is_string(value)) return nullptr;
        const auto* part = vj_as_string(value);
        if (part->length > UINT32_MAX - length) return nullptr;
        length += part->length;
    }
    if (length > SIZE_MAX - sizeof(VjNativeString) - 1) return nullptr;
    VjNativeString* result = native_make_string_impl(nullptr, length);
    if (!result) return nullptr;
    size_t offset = 0;
    for (size_t i = 0; i < count; ++i) {
        const auto* part = vj_as_string(element(i));
        std::memcpy(result->chars + offset, part->chars, part->length);
        offset += part->length;
    }
    return result;
}

int64_t native_array_len_impl(int64_t handle) {
    if (!handle) {
        return 0;
    }
    VjDynArray const* dynamic = arr_ptr(handle);
    if (dynamic) {
        return dynamic->len;
    }
    VjArray const* boxed = native_vj_array_from_bits(handle);
    if (boxed) {
        return (int64_t)boxed->count;
    }
    return 0;
}

bool native_array_is_handle_impl(int64_t handle) {
    if (!handle) {
        return false;
    }
    return arr_ptr(handle) != nullptr || native_vj_array_from_bits(handle) != nullptr;
}

int64_t native_array_concat_impl(int64_t left_bits, int64_t right_bits) {
    VjValue const left = native_unpack_value_bits(left_bits);
    VjValue const right = native_unpack_value_bits(right_bits);
    if (!vj_is_array(left) || !vj_is_array(right)) {
        return native_pack_value_bits(vj_value_null());
    }
    VjArray const* left_arr = vj_as_array(left);
    VjArray const* right_arr = vj_as_array(right);
    size_t const total = left_arr->count + right_arr->count;
    VjArray* result = native_alloc_vj_array(total);
    if (!result) {
        return native_pack_value_bits(vj_value_null());
    }
    for (size_t i = 0; i < left_arr->count; i++) {
        if (!native_vj_array_push(result, left_arr->elements[i], false)) {
            return native_track_returned_aggregate(
                native_pack_value_bits(vj_value_obj((VjObj*)result)));
        }
    }
    for (size_t i = 0; i < right_arr->count; i++) {
        if (!native_vj_array_push(result, right_arr->elements[i], false)) {
            return native_track_returned_aggregate(
                native_pack_value_bits(vj_value_obj((VjObj*)result)));
        }
    }
    return native_track_returned_aggregate(
        native_pack_value_bits(vj_value_obj((VjObj*)result)));
}

int64_t native_array_push_impl(int64_t h, int64_t val) {
    if (!h) return native_pack_value_bits(vj_value_null());
    VjDynArray* dynamic = arr_ptr(h);
    if (dynamic) {
        NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(dynamic);
        if (!storage || !native_promote_typed_db_array(dynamic)) return h;
        storage->typed_json_size_valid = false;
        NativeDynamicValueOwnership replacement{};
        bool const borrow_request_local_value =
            native_request_scope_can_borrow_stored_value(h, val);
        if (!borrow_request_local_value &&
            !native_retain_stored_json_dynamic_value(
                native_unpack_value_bits(val), &replacement, native_stored_value_is_root(h))) {
            return h;
        }
        if (dynamic->len >= dynamic->cap) {
            if (dynamic->cap > INT64_MAX / 2) {
                native_release_json_dynamic_value(&replacement);
                return h;
            }
            int64_t const new_cap = dynamic->cap * 2;
            if ((uint64_t)new_cap >
                (uint64_t)(SIZE_MAX / sizeof(NativeDynamicValueOwnership))) {
                native_release_json_dynamic_value(&replacement);
                return h;
            }
            storage->data.resize((size_t)new_cap, (int64_t)vj_value_null().bits);
            storage->ownership.resize((size_t)new_cap);
            storage->typed_rows.resize((size_t)new_cap);
            sync_native_dynamic_array_views(dynamic);
        }
        dynamic->data[dynamic->len] = val;
        storage->typed_rows[static_cast<size_t>(dynamic->len)] = NativeTypedArrayRow{};
        storage->typed_row_layout.invalidate();
        dynamic->ownership[dynamic->len] = replacement;
        dynamic->len++;
        return h;
    }
    VjArray* boxed = native_vj_array_from_bits(h);
    if (boxed) {
        native_vj_array_push(
            boxed, native_unpack_value_bits(val),
            !native_request_scope_can_borrow_stored_value(h, val));
        return h;
    }
    VjDynArray* a = arr_ptr(h);
    NativeDynamicArrayStorage* const storage = a ? native_dynamic_array_storage(a) : nullptr;
    if (storage) storage->typed_json_size_valid = false;
    NativeDynamicValueOwnership replacement{};
    if (!native_retain_stored_json_dynamic_value(
            native_unpack_value_bits(val), &replacement, native_stored_value_is_root(h))) {
        return h;
    }
    if (a->len >= a->cap) {
        if (a->cap > INT64_MAX / 2) {
            native_release_json_dynamic_value(&replacement);
            return h;
        }
        int64_t const new_cap = a->cap * 2;
        if ((uint64_t)new_cap >
            (uint64_t)(SIZE_MAX / sizeof(NativeDynamicValueOwnership))) {
            native_release_json_dynamic_value(&replacement);
            return h;
        }

        storage->data.resize((size_t)new_cap, (int64_t)vj_value_null().bits);
        storage->ownership.resize((size_t)new_cap);
        storage->typed_rows.resize((size_t)new_cap);
        sync_native_dynamic_array_views(a);
    }
    a->data[a->len] = val;
    storage->typed_rows[static_cast<size_t>(a->len)] = NativeTypedArrayRow{};
    storage->typed_row_layout.invalidate();
    a->ownership[a->len] = replacement;
    ++a->len;
    return h;
}

int64_t native_array_push_typed_fields_impl(int64_t handle, int64_t field_count,
                                            int64_t type_id, const int64_t* values) {
    return native_array_push_typed_fields_raw_impl(handle, field_count, type_id, values, nullptr);
}

static int64_t native_push_raw_typed_fields_as_object(
    int64_t handle, int64_t field_count, int64_t type_id, const int64_t* values,
    VjNativeString* const* raw_strings) {
    if (!values || field_count <= 0) return handle;
    try {
        std::vector<int64_t> boxed_values(values, values + field_count);
        for (int64_t index = 0; index < field_count; ++index) {
            VjNativeString* const raw = raw_strings ? raw_strings[index] : nullptr;
            if (!raw) continue;
            boxed_values[static_cast<size_t>(index)] =
                vj::runtime::native_box_string_value_impl(raw);
            vj_heap_free(raw);
            if (!boxed_values[static_cast<size_t>(index)]) {
                return handle;
            }
        }
        int64_t const object = native_rt_object_new_typed_init_fields_impl(
            field_count, type_id, boxed_values.data());
        return object ? native_array_push_impl(handle, object) : handle;
    } catch (const std::bad_alloc&) {
        return handle;
    }
}

int64_t native_array_push_typed_fields_raw_impl(int64_t handle, int64_t field_count,
                                                int64_t type_id, const int64_t* values,
                                                VjNativeString* const* raw_strings) {
    if (!handle || field_count <= 0 || !values) return handle;
    if (type_id <= 0 || type_id > UINT32_MAX) {
        return native_push_raw_typed_fields_as_object(
            handle, field_count, type_id, values, raw_strings);
    }
    native_register_linked_introspection_metadata();
    uint32_t const resolved_type_id = vj_type_resolve_legacy_id(
        static_cast<uint32_t>(type_id));
    if (vj_type_get(resolved_type_id) == nullptr) {
        return native_push_raw_typed_fields_as_object(
            handle, field_count, type_id, values, raw_strings);
    }
    native_feedback_trace_shape(resolved_type_id, field_count);
    VjDynArray* const array = arr_ptr(handle);
    if (!array) {
        return native_push_raw_typed_fields_as_object(
            handle, field_count, type_id, values, raw_strings);
    }
    if (array->len >= array->cap) {
        native_array_reserve_impl(handle, array->cap > INT64_MAX / 2 ? array->cap
                                                                       : array->cap * 2);
        if (array->len >= array->cap) {
            return handle;
        }
    }
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    if (!storage || static_cast<uint64_t>(field_count) >
                        static_cast<uint64_t>(SIZE_MAX / sizeof(int64_t))) {
        return handle;
    }
    if (!native_promote_typed_db_array(array)) return handle;
    storage->typed_json_size_valid = false;
    size_t const offset = storage->typed_fields.size();
    size_t const count = static_cast<size_t>(field_count);
    try {
        storage->typed_fields.insert(storage->typed_fields.end(), values, values + count);
        storage->typed_native_strings.insert(storage->typed_native_strings.end(), count,
                                             NativeTypedStringView{});
        storage->typed_field_ownership.resize(storage->typed_fields.size());
        if (raw_strings) {
            for (size_t index = 0; index < count; ++index) {
                VjNativeString* const raw = raw_strings[index];
                if (raw) {
                    storage->typed_native_strings[offset + index] = {
                        raw, SIZE_MAX, static_cast<size_t>(raw->length)};
                }
            }
        }
        for (size_t index = 0; index < count; ++index) {
            NativeDynamicValueOwnership ownership{};
            if (!native_retain_stored_json_dynamic_value(
                    native_unpack_value_bits(values[index]), &ownership,
                    native_stored_value_is_root(handle))) {
                for (size_t rollback = 0; rollback < index; ++rollback) {
                    native_release_json_dynamic_value(
                        &storage->typed_field_ownership[offset + rollback]);
                }
                storage->typed_fields.resize(offset);
                for (size_t rollback = 0; rollback < count; ++rollback) {
                    native_release_typed_string_view(
                        &storage->typed_native_strings[offset + rollback]);
                }
                storage->typed_native_strings.resize(offset);
                storage->typed_field_ownership.resize(offset);
                return handle;
            }
            storage->typed_field_ownership[offset + index] = ownership;
        }
        storage->typed_rows[static_cast<size_t>(array->len)] = {
            resolved_type_id,
            offset, count};
        storage->typed_row_layout.record(resolved_type_id, offset, count);
        if (!storage->typed_db_only) {
            array->data[array->len] = static_cast<int64_t>(vj_value_null().bits);
            array->ownership[array->len] = NativeDynamicValueOwnership{};
        }
        ++array->len;
    } catch (const std::bad_alloc&) {
        for (size_t index = offset; index < storage->typed_field_ownership.size(); ++index) {
            native_release_json_dynamic_value(&storage->typed_field_ownership[index]);
        }
        for (size_t index = offset; index < storage->typed_native_strings.size(); ++index) {
            native_release_typed_string_view(&storage->typed_native_strings[index]);
        }
        storage->typed_fields.resize(offset);
        storage->typed_native_strings.resize(offset);
        storage->typed_field_ownership.resize(offset);
        return handle;
    }
    return handle;
}

static bool native_prepare_typed_db_row_plan(
    NativeDynamicArrayStorage* storage, uint32_t requested_type_id, size_t field_count,
    const int64_t* field_specs, uint32_t* resolved_type_id_out) {
    if (!storage || !field_specs || !resolved_type_id_out || field_count == 0) return false;

    uint64_t const metadata_generation = type_metadata_generation_impl();
    NativeDbTypedRowPlanCacheSlot& slot =
        storage->typed_db_row_plan_cache[requested_type_id % kNativeDbTypedRowPlanCacheSize];
    if (slot.valid && slot.requested_type_id == requested_type_id &&
        slot.metadata_generation == metadata_generation &&
        slot.field_specs.size() == field_count &&
        std::equal(slot.field_specs.begin(), slot.field_specs.end(), field_specs)) {
        *resolved_type_id_out = slot.resolved_type_id;
        return true;
    }

    uint32_t const resolved_type_id = vj_type_resolve_legacy_id(requested_type_id);
    const VjTypeInfo* const descriptor = vj_type_get(resolved_type_id);
    if (!descriptor || descriptor->kind != VJ_TYPE_STRUCT ||
        descriptor->field_count != field_count || !descriptor->fields) {
        return false;
    }
    for (size_t index = 0; index < descriptor->field_count; ++index) {
        if (descriptor->fields[index].index != index ||
            descriptor->fields[index].type_id != vj_type_string()) {
            return false;
        }
    }

    try {
        slot.field_specs.assign(field_specs, field_specs + field_count);
    } catch (const std::bad_alloc&) {
        return false;
    }
    slot.requested_type_id = requested_type_id;
    slot.resolved_type_id = resolved_type_id;
    slot.metadata_generation = metadata_generation;
    slot.valid = true;
    *resolved_type_id_out = resolved_type_id;
    return true;
}

static bool native_json_append_escaped_text(std::string* output, const char* data,
                                            size_t length) {
    if (!output || (!data && length != 0)) return false;
    static constexpr char hex[] = "0123456789ABCDEF";
    try {
        output->push_back('"');
        for (size_t index = 0; index < length; ++index) {
            unsigned char const value = static_cast<unsigned char>(data[index]);
            switch (value) {
                case '"': output->append("\\\""); break;
                case '\\': output->append("\\\\"); break;
                case '\b': output->append("\\b"); break;
                case '\f': output->append("\\f"); break;
                case '\n': output->append("\\n"); break;
                case '\r': output->append("\\r"); break;
                case '\t': output->append("\\t"); break;
                default:
                    if (value < 0x20) {
                        output->append("\\u00");
                        output->push_back(hex[value >> 4]);
                        output->push_back(hex[value & 0x0f]);
                    } else {
                        output->push_back(static_cast<char>(value));
                    }
                    break;
            }
        }
        output->push_back('"');
    } catch (const std::bad_alloc&) {
        return false;
    }
    return true;
}

static bool native_json_append_typed_db_row_stream(
    std::string* output, VjDbResult* result, const VjTypeInfo* descriptor,
    size_t field_count, const int64_t* field_specs, size_t row_index) {
    if (!output || !result || !descriptor || !descriptor->fields ||
        descriptor->field_count != field_count || !field_specs ||
        output->empty() || output->front() != '[') {
        return false;
    }
    size_t const original_size = output->size();
    auto rollback = [&]() noexcept { output->resize(original_size); };
    try {
        if (row_index != 0) output->push_back(',');
        output->push_back('{');
    } catch (const std::bad_alloc&) {
        rollback();
        return false;
    }
    for (size_t index = 0; index < field_count; ++index) {
        VjTypeFieldInfo const& field = descriptor->fields[index];
        if (field.index != index || !field.name) {
            rollback();
            return false;
        }
        if (index != 0) {
            try {
                output->push_back(',');
            } catch (const std::bad_alloc&) {
                rollback();
                return false;
            }
        }
        if (!native_json_append_escaped_text(output, field.name, std::strlen(field.name))) {
            rollback();
            return false;
        }
        try {
            output->push_back(':');
        } catch (const std::bad_alloc&) {
            rollback();
            return false;
        }

        uint64_t const encoded = static_cast<uint64_t>(field_specs[index]);
        bool const integer_source = (encoded >> 32) != 0;
        int64_t const column = static_cast<int64_t>(static_cast<uint32_t>(encoded));
        if (integer_source) {
            char buffer[64];
            auto const conversion = std::to_chars(
                buffer, buffer + sizeof(buffer), vj_db_get_int(result, static_cast<int>(column)));
            if (conversion.ec != std::errc{} ||
                !native_json_append_escaped_text(
                    output, buffer, static_cast<size_t>(conversion.ptr - buffer))) {
                rollback();
                return false;
            }
            continue;
        }

        size_t length = 0;
        const char* data = vj_db_get_string_view(result, static_cast<int>(column), &length);
        char* owned = nullptr;
        if (!data) {
            owned = vj_db_get_string_n(result, static_cast<int>(column), &length);
            data = owned ? owned : "";
            if (!owned) length = 0;
        }
        bool const appended = native_json_append_escaped_text(output, data, length);
        if (owned) vj_heap_free(owned);
        if (!appended) {
            rollback();
            return false;
        }
    }
    try {
        output->push_back('}');
    } catch (const std::bad_alloc&) {
        rollback();
        return false;
    }
    vj::runtime::native_json_profile_note_typed_db_row_stream_row();
    return true;
}

static bool native_json_append_detached_typed_db_row_stream(
    std::string* output, int64_t result_id, const VjTypeInfo* descriptor,
    size_t field_count, const int64_t* field_specs, size_t row_index) {
    if (!output || result_id < 0 || !descriptor || !descriptor->fields ||
        descriptor->field_count != field_count || !field_specs ||
        output->empty() || output->front() != '[') {
        return false;
    }
    size_t const original_size = output->size();
    auto rollback = [&]() noexcept { output->resize(original_size); };
    try {
        if (row_index != 0) output->push_back(',');
        output->push_back('{');
    } catch (const std::bad_alloc&) {
        rollback();
        return false;
    }
    for (size_t index = 0; index < field_count; ++index) {
        VjTypeFieldInfo const& field = descriptor->fields[index];
        if (field.index != index || !field.name) {
            rollback();
            return false;
        }
        if (index != 0) {
            try {
                output->push_back(',');
            } catch (const std::bad_alloc&) {
                rollback();
                return false;
            }
        }
        if (!native_json_append_escaped_text(output, field.name, std::strlen(field.name))) {
            rollback();
            return false;
        }
        try {
            output->push_back(':');
        } catch (const std::bad_alloc&) {
            rollback();
            return false;
        }

        uint64_t const encoded = static_cast<uint64_t>(field_specs[index]);
        bool const integer_source = (encoded >> 32) != 0;
        int64_t const column = static_cast<int64_t>(static_cast<uint32_t>(encoded));
        if (integer_source) {
            char buffer[64];
            auto const conversion = std::to_chars(
                buffer, buffer + sizeof(buffer), native_db_get_int_impl(result_id, column));
            if (conversion.ec != std::errc{} ||
                !native_json_append_escaped_text(
                    output, buffer, static_cast<size_t>(conversion.ptr - buffer))) {
                rollback();
                return false;
            }
            continue;
        }

        size_t length = 0;
        const char* data = native_db_get_string_view_impl(result_id, column, &length);
        VjNativeString* owned = nullptr;
        if (!data) {
            owned = native_db_get_str_impl(result_id, column);
            data = owned ? native_string_data_impl(owned) : nullptr;
            int64_t const owned_length = owned ? native_string_length_impl(owned) : 0;
            if (owned_length < 0) {
                if (owned) vj_heap_free(owned);
                rollback();
                return false;
            }
            length = static_cast<size_t>(owned_length);
        }
        bool const appended = native_json_append_escaped_text(
            output, data ? data : "", length);
        if (owned) vj_heap_free(owned);
        if (!appended) {
            rollback();
            return false;
        }
    }
    try {
        output->push_back('}');
    } catch (const std::bad_alloc&) {
        rollback();
        return false;
    }
    vj::runtime::native_json_profile_note_typed_db_row_stream_row();
    return true;
}

int64_t native_array_enable_typed_db_row_stream_impl(int64_t handle, int64_t field_count,
                                                     int64_t type_id,
                                                     const int64_t* field_specs) {
    if (!handle || field_count <= 0 || type_id <= 0 || type_id > UINT32_MAX || !field_specs ||
        static_cast<uint64_t>(field_count) > static_cast<uint64_t>(SIZE_MAX / sizeof(int64_t))) {
        return handle;
    }
    int64_t const raw = native_unwrap_handle_bits(handle);
    VjDynArray* const array = native_pointer_from_bits<VjDynArray>(static_cast<uintptr_t>(raw));
    if (!array || array->magic != VJ_DYN_ARRAY_MAGIC) return handle;
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    if (!storage || !storage->typed_db_only) return handle;

    uint32_t resolved_type_id = 0;
    size_t const count = static_cast<size_t>(field_count);
    if (!native_prepare_typed_db_row_plan(
            storage, static_cast<uint32_t>(type_id), count, field_specs, &resolved_type_id)) {
        return handle;
    }
    if (storage->typed_db_row_stream_active) {
        if (storage->typed_db_row_stream_type_id == resolved_type_id &&
            storage->typed_db_row_stream_field_count == count &&
            storage->typed_db_row_stream_specs.size() == count &&
            std::equal(storage->typed_db_row_stream_specs.begin(),
                       storage->typed_db_row_stream_specs.end(), field_specs)) {
            return handle;
        }
        return handle;
    }
    try {
        storage->typed_db_row_stream_specs.assign(field_specs, field_specs + count);
        storage->typed_db_row_stream_bytes.clear();
        storage->typed_db_row_stream_bytes.push_back('[');
    } catch (const std::bad_alloc&) {
        storage->typed_db_row_stream_specs.clear();
        storage->typed_db_row_stream_bytes.clear();
        return handle;
    }
    storage->typed_db_row_stream_type_id = resolved_type_id;
    storage->typed_db_row_stream_field_count = count;
    storage->typed_db_row_stream_active = true;
    vj::runtime::native_json_profile_note_typed_db_row_stream();
    return handle;
}

static int64_t native_array_push_typed_db_row_array_impl(
    VjDynArray* const array, int64_t handle, int64_t result_id, int64_t field_count,
    int64_t type_id, const int64_t* field_specs, bool direct_handle) {
    if (!handle || result_id < 0 || field_count <= 0 || !field_specs) return handle;
    if (type_id <= 0 || type_id > UINT32_MAX ||
        static_cast<uint64_t>(field_count) > static_cast<uint64_t>(SIZE_MAX / sizeof(int64_t))) {
        return handle;
    }
    native_register_linked_introspection_metadata();
    uint32_t resolved_type_id = 0;
    size_t const count = static_cast<size_t>(field_count);
    if (!array) return handle;
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    if (!storage) {
        return handle;
    }
    bool stream_plan_match = false;
    if (storage->typed_db_row_stream_active) {
        uint32_t const stream_type_id = vj_type_resolve_legacy_id(
            static_cast<uint32_t>(type_id));
        stream_plan_match = stream_type_id == storage->typed_db_row_stream_type_id &&
            count == storage->typed_db_row_stream_field_count &&
            storage->typed_db_row_stream_specs.size() == count &&
            std::equal(storage->typed_db_row_stream_specs.begin(),
                       storage->typed_db_row_stream_specs.end(), field_specs);
        if (stream_plan_match) resolved_type_id = stream_type_id;
    }
    if (!stream_plan_match && !native_prepare_typed_db_row_plan(
                                 storage, static_cast<uint32_t>(type_id), count,
                                 field_specs, &resolved_type_id)) {
        return handle;
    }
    VjDbResult* const result = native_db_result_pointer_impl(result_id);
    // Async queries publish detached results. The ordinary DB accessors already
    // understand that representation; use the column-count contract here to
    // recognize it instead of requiring a live VjDbResult pointer.
    bool const detached_result = !result && native_db_col_count_impl(result_id) > 0;
    if (!result && !detached_result) {
        return handle;
    }

    if (storage->typed_db_row_stream_active) {
        if (storage->typed_db_row_stream_type_id != resolved_type_id ||
            storage->typed_db_row_stream_field_count != count ||
            storage->typed_db_row_stream_specs.size() != count ||
            !std::equal(storage->typed_db_row_stream_specs.begin(),
                        storage->typed_db_row_stream_specs.end(), field_specs)) {
            storage->typed_db_row_stream_active = false;
        } else if (array->len >= array->cap) {
            int64_t const next_capacity = array->cap > INT64_MAX / 2 ? array->cap
                                                                       : array->cap * 2;
            (void)native_reserve_dynamic_array_impl(array, next_capacity);
            if (array->len >= array->cap) {
                storage->typed_db_row_stream_active = false;
            }
        } else {
            const VjTypeInfo* const descriptor = vj_type_get(resolved_type_id);
            bool const appended = detached_result
                ? native_json_append_detached_typed_db_row_stream(
                    &storage->typed_db_row_stream_bytes, result_id, descriptor, count,
                    field_specs, static_cast<size_t>(array->len))
                : native_json_append_typed_db_row_stream(
                    &storage->typed_db_row_stream_bytes, result, descriptor, count,
                    field_specs, static_cast<size_t>(array->len));
            if (appended) {
                ++array->len;
                return handle;
            }
            storage->typed_db_row_stream_active = false;
        }
        storage->typed_db_row_stream_type_id = 0;
        storage->typed_db_row_stream_field_count = 0;
        storage->typed_db_row_stream_specs.clear();
        storage->typed_db_row_stream_bytes.clear();
    }

    if (array->len >= array->cap) {
        int64_t const next_capacity = array->cap > INT64_MAX / 2 ? array->cap
                                                                   : array->cap * 2;
        if (direct_handle) {
            (void)native_reserve_dynamic_array_impl(array, next_capacity);
        } else {
            (void)native_array_reserve_impl(handle, next_capacity);
        }
        if (array->len >= array->cap) {
            return handle;
        }
    }
    bool compact_row = storage->typed_db_only;
    if (compact_row && array->len > 0) {
        NativeTypedRowLayout const& layout = storage->typed_row_layout;
        if (!layout.valid || layout.element_count != static_cast<size_t>(array->len) ||
            layout.type_id != resolved_type_id || layout.field_count != count) {
            if (!native_promote_typed_db_array(array)) return handle;
            compact_row = false;
        }
    }
    if (!compact_row) storage->typed_json_size_valid = false;
    native_reserve_typed_db_row_sidecars(storage, array, count);
    size_t const fields_capacity_before = storage->typed_fields.capacity();
    size_t const strings_capacity_before = storage->typed_native_strings.capacity();
    size_t const offset = storage->typed_native_strings.size();
    size_t const fields_offset = storage->typed_fields.size();
    if (!compact_row && fields_offset != offset) return handle;
    size_t const bytes_offset = storage->typed_string_bytes.size();
    struct NativeTypedDbFieldInput {
        const char* data = nullptr;
        size_t length = 0;
        std::array<char, 64> integer_buffer{};
        char* owned = nullptr;
    };
    constexpr size_t kInlineTypedDbFieldInputs = 16;
    std::array<NativeTypedDbFieldInput, kInlineTypedDbFieldInputs> inline_inputs{};
    std::vector<NativeTypedDbFieldInput> extended_inputs;
    NativeTypedDbFieldInput* inputs = inline_inputs.data();
    if (count > kInlineTypedDbFieldInputs) {
        try {
            extended_inputs.resize(count);
        } catch (const std::bad_alloc&) {
            return handle;
        }
        inputs = extended_inputs.data();
    }
    auto release_inputs = [&]() {
        for (size_t index = 0; index < count; ++index) {
            if (inputs[index].owned) {
                vj_heap_free(inputs[index].owned);
                inputs[index].owned = nullptr;
            }
        }
    };
    auto rollback = [&]() {
        for (size_t index = offset; index < storage->typed_native_strings.size(); ++index) {
            native_release_typed_string_view(&storage->typed_native_strings[index]);
        }
        storage->typed_fields.resize(fields_offset);
        storage->typed_native_strings.resize(offset);
        storage->typed_string_bytes.resize(bytes_offset);
    };
    try {
        size_t row_bytes = 0;
        for (size_t index = 0; index < count; ++index) {
            uint64_t const encoded = static_cast<uint64_t>(field_specs[index]);
            bool const integer_source = (encoded >> 32) != 0;
            int64_t const column = static_cast<int64_t>(static_cast<uint32_t>(encoded));
            NativeTypedDbFieldInput& input = inputs[index];
            if (integer_source) {
                auto const conversion = std::to_chars(
                    input.integer_buffer.data(),
                    input.integer_buffer.data() + input.integer_buffer.size(),
                    detached_result ? native_db_get_int_impl(result_id, column)
                                     : vj_db_get_int(result, static_cast<int>(column)));
                if (conversion.ec != std::errc()) {
                    release_inputs();
                    return handle;
                }
                input.data = input.integer_buffer.data();
                input.length = static_cast<size_t>(conversion.ptr - input.data);
            } else if (detached_result) {
                input.data = native_db_get_string_view_impl(
                    result_id, column, &input.length);
                if (!input.data) {
                    VjNativeString* const detached_value = native_db_get_str_impl(
                        result_id, column);
                    if (!detached_value || detached_value->length < 0) {
                        if (detached_value) vj_heap_free(detached_value);
                        release_inputs();
                        return handle;
                    }
                    input.length = static_cast<size_t>(detached_value->length);
                    input.owned = static_cast<char*>(vj_heap_alloc(input.length + 1));
                    if (!input.owned) {
                        vj_heap_free(detached_value);
                        release_inputs();
                        return handle;
                    }
                    if (input.length > 0) {
                        std::memcpy(input.owned, detached_value->chars, input.length);
                    }
                    input.owned[input.length] = '\0';
                    input.data = input.owned;
                    vj_heap_free(detached_value);
                }
            } else {
                input.data = vj_db_get_string_view(
                    result, static_cast<int>(column), &input.length);
                if (!input.data) {
                    input.owned = vj_db_get_string_n(
                        result, static_cast<int>(column), &input.length);
                    if (input.owned) {
                        input.data = input.owned;
                    } else {
                        input.data = "";
                        input.length = 0;
                    }
                }
            }
            if (input.length > SIZE_MAX - row_bytes) {
                release_inputs();
                return handle;
            }
            row_bytes += input.length;
        }
        if (row_bytes > SIZE_MAX - bytes_offset) {
            release_inputs();
            return handle;
        }
        size_t const byte_capacity_before = storage->typed_string_bytes.capacity();
        storage->typed_string_bytes.reserve(bytes_offset + row_bytes);
        if (storage->typed_string_bytes.capacity() > byte_capacity_before) {
            vj::runtime::native_json_profile_note_typed_row_byte_sidecar_growth();
        }
        storage->typed_fields.insert(
            storage->typed_fields.end(), count,
            static_cast<int64_t>(vj_value_null().bits));
        storage->typed_native_strings.insert(storage->typed_native_strings.end(), count,
                                             NativeTypedStringView{});
        for (size_t index = 0; index < count; ++index) {
            NativeTypedDbFieldInput& input = inputs[index];
            size_t const field_offset = storage->typed_string_bytes.size();
            if (input.length > 0) {
                storage->typed_string_bytes.insert(
                    storage->typed_string_bytes.end(), input.data,
                    input.data + input.length);
            }
            if (input.owned) {
                vj_heap_free(input.owned);
                input.owned = nullptr;
            }
            storage->typed_native_strings[offset + index] = {
                nullptr, field_offset, input.length};
        }
        if (compact_row && storage->typed_json_size_valid) {
            NativeTypedArrayRow const row{resolved_type_id, offset, count};
            size_t row_bytes = 0;
            const VjTypeInfo* const descriptor = vj_type_get(resolved_type_id);
            if (!descriptor || !vj::runtime::native_json_measure_typed_row(
                                   storage, row, descriptor, &row_bytes) ||
                !vj::runtime::native_json_size_add(&storage->typed_json_row_bytes, row_bytes)) {
                storage->typed_json_size_valid = false;
            }
        }
        // Database rows keep every column in the storage-owned raw-string
        // sidecar. The typed field slots intentionally remain null until a
        // caller requests object materialization, so there is no managed value
        // to retain for this row. The compact path also omits null typed-field
        // slots; promotion creates them before any generic access. Retaining
        // null placeholders through the generic ownership graph only repeats
        // root checks on the hot path.
        native_feedback_trace_shape(resolved_type_id, field_count);
        vj::runtime::native_json_profile_note_typed_db_row_ownership_elision();
        if (compact_row) {
            vj::runtime::native_json_profile_note_typed_db_row_field_slot_elision();
            vj::runtime::native_json_profile_note_typed_db_row_descriptor_elision();
        }
        if (!compact_row) {
            storage->typed_rows[static_cast<size_t>(array->len)] = {
                resolved_type_id, offset, count};
        }
        storage->typed_row_layout.record(resolved_type_id, offset, count);
        if ((!compact_row && storage->typed_fields.capacity() > fields_capacity_before) ||
            storage->typed_native_strings.capacity() > strings_capacity_before) {
            vj::runtime::native_json_profile_note_typed_row_sidecar_growth();
        }
        if (!storage->typed_db_only) {
            array->data[array->len] = static_cast<int64_t>(vj_value_null().bits);
            array->ownership[array->len] = NativeDynamicValueOwnership{};
        }
        ++array->len;
    } catch (const std::bad_alloc&) {
        release_inputs();
        rollback();
    }
    return handle;
}

int64_t native_array_push_typed_db_row_impl(int64_t handle, int64_t result_id,
                                            int64_t field_count, int64_t type_id,
                                            const int64_t* field_specs) {
    if (std::getenv("VJ_TYPED_DB_TRACE")) {
        std::fprintf(stderr, "[VJ_TYPED_DB] native.push result=%lld fields=%lld direct=0\n",
                     static_cast<long long>(result_id), static_cast<long long>(field_count));
    }
    return native_array_push_typed_db_row_array_impl(
        arr_ptr(handle), handle, result_id, field_count, type_id, field_specs, false);
}

int64_t native_array_push_typed_db_row_direct_impl(int64_t handle, int64_t result_id,
                                                   int64_t field_count, int64_t type_id,
                                                   const int64_t* field_specs) {
    if (std::getenv("VJ_TYPED_DB_TRACE")) {
        std::fprintf(stderr, "[VJ_TYPED_DB] native.push result=%lld fields=%lld direct=1\n",
                     static_cast<long long>(result_id), static_cast<long long>(field_count));
    }
    if (!handle || result_id < 0 || field_count <= 0 || !field_specs ||
        type_id <= 0 || type_id > UINT32_MAX ||
        static_cast<uint64_t>(field_count) > static_cast<uint64_t>(SIZE_MAX / sizeof(int64_t))) {
        return handle;
    }

    // This ABI is emitted only after the compiler proves that the value comes
    // from vj_array_new_typed_db_rows_with_capacity and remains that array's
    // identity through the reserve/push chain. It intentionally skips the
    // generic handle registry lookup; the magic and compact-storage checks
    // still reject an ordinary dynamic array passed by mistake.
    int64_t const raw = native_unwrap_handle_bits(handle);
    if (!raw) return handle;
    VjDynArray* const array = native_pointer_from_bits<VjDynArray>(
        static_cast<uintptr_t>(raw));
    if (!array || array->magic != VJ_DYN_ARRAY_MAGIC) return handle;
    NativeDynamicArrayStorage* const storage = native_dynamic_array_storage(array);
    if (!storage || !storage->typed_db_only) return handle;

    vj::runtime::native_json_profile_note_typed_db_row_direct_handle_fast_path();
    return native_array_push_typed_db_row_array_impl(
        array, handle, result_id, field_count, type_id, field_specs, true);
}

int64_t native_array_pop_impl(int64_t h) {
    if (!h) return native_pack_value_bits(vj_value_null());
    VjArray* boxed = native_vj_array_from_bits(h);
    if (boxed) {
        if (boxed->count == 0) return native_pack_value_bits(vj_value_null());
        size_t const index = boxed->count - 1;
        VjValue const value = boxed->elements[index];
        bool const transfer_runtime_root = boxed->ownership[index].runtime_root;
        native_retain_object_field_value((int64_t)value.bits);
        native_release_json_dynamic_value(&boxed->ownership[index]);
        boxed->elements[index] = vj_value_null();
        boxed->count = index;
        if (transfer_runtime_root) native_track_returned_value((int64_t)value.bits);
        return native_pack_value_bits(value);
    }
    VjDynArray* a = arr_ptr(h);
    if (a->len == 0) return native_pack_value_bits(vj_value_null());
    if (!native_materialize_typed_array_row(a, static_cast<size_t>(a->len - 1))) {
        return native_pack_value_bits(vj_value_null());
    }
    int64_t const index = --a->len;
    int64_t const value = a->data[index];
    bool const transfer_runtime_root = a->ownership[index].runtime_root;
    native_retain_object_field_value(value);
    native_release_json_dynamic_value(&a->ownership[index]);
    a->data[index] = (int64_t)vj_value_null().bits;
    if (transfer_runtime_root) native_track_returned_value(value);
    return value;
}

int64_t native_array_get_at_impl(int64_t h, int64_t idx) {
    if (!h) return native_pack_value_bits(vj_value_null());
    VjArray const* boxed = native_vj_array_from_bits(h);
    if (boxed) {
        if (idx < 0 || (size_t)idx >= boxed->count) return native_pack_value_bits(vj_value_null());
        VjValue const value = boxed->elements[idx];
        native_retain_object_field_value((int64_t)value.bits);
        return native_pack_value_bits(value);
    }
    VjDynArray const* a = arr_ptr(h);
    if (idx < 0 || idx >= a->len) return native_pack_value_bits(vj_value_null());
    if (!native_materialize_typed_array_row(
            const_cast<VjDynArray*>(a), static_cast<size_t>(idx))) {
        return native_pack_value_bits(vj_value_null());
    }
    int64_t const value = a->data[idx];
    native_retain_object_field_value(value);
    return value;
}

int64_t native_array_get_value_impl(int64_t h, int64_t idx) {
    if (!h) return native_pack_value_bits(vj_value_null());
    VjArray const* boxed = native_vj_array_from_bits(h);
    if (boxed) {
        if (idx < 0 || (size_t)idx >= boxed->count) {
            return native_pack_value_bits(vj_value_null());
        }
        VjValue const value = boxed->elements[idx];
        native_retain_object_field_value((int64_t)value.bits);
        return native_track_returned_aggregate(native_pack_value_bits(value));
    }
    VjDynArray const* array = arr_ptr(h);
    if (!array || idx < 0 || idx >= array->len) {
        return native_pack_value_bits(vj_value_null());
    }
    if (!native_materialize_typed_array_row(const_cast<VjDynArray*>(array), static_cast<size_t>(idx))) {
        return native_pack_value_bits(vj_value_null());
    }
    int64_t const value = array->data[idx];
    native_retain_object_field_value(value);
    return native_track_returned_aggregate(value);
}

bool native_array_set_value_impl(int64_t h, int64_t idx, int64_t val) {
    if (!h) return false;
    // Releasing the old element can destroy a closure and request global
    // cleanup. Keep the caller's array alive until replacement is published;
    // mutation itself is not a lifetime boundary for the borrowed handle.
    NativeCleanupScopeGuard const cleanup_scope(false);
    VjArray const* boxed = native_vj_array_from_bits(h);
    if (boxed) {
        if (idx < 0 || (size_t)idx >= boxed->count) return false;
        VjValue const replacement_value = native_unpack_value_bits(val);
        NativeDynamicValueOwnership replacement;
        if (!native_retain_stored_json_dynamic_value(
                replacement_value, &replacement, native_stored_value_is_root(h))) {
            return false;
        }
        bool const released_runtime_root = boxed->ownership[idx].runtime_root;
        native_release_json_dynamic_value(&boxed->ownership[idx]);
        boxed->elements[idx] = replacement_value;
        boxed->ownership[idx] = replacement;
        if (released_runtime_root) native_cleanup_if_no_async_roots();
        return true;
    }
    VjDynArray const* a = arr_ptr(h);
    if (!a || idx < 0 || idx >= a->len) return false;
    if (!native_materialize_typed_array_row(const_cast<VjDynArray*>(a), static_cast<size_t>(idx))) {
        return false;
    }
    NativeDynamicValueOwnership replacement;
    if (!native_retain_stored_json_dynamic_value(
            native_unpack_value_bits(val), &replacement, native_stored_value_is_root(h))) {
        return false;
    }
    bool const released_runtime_root = a->ownership[idx].runtime_root;
    native_release_json_dynamic_value(&a->ownership[idx]);
    a->data[idx] = val;
    a->ownership[idx] = replacement;
    if (released_runtime_root) native_cleanup_if_no_async_roots();
    return true;
}

int64_t native_array_set_impl(int64_t h, int64_t idx, int64_t val) {
    if (!native_array_set_value_impl(h, idx, val)) {
        return h ? h : native_pack_value_bits(vj_value_null());
    }
    return h;
}

int64_t native_array_slice_impl(int64_t h, int64_t start, int64_t end,
                              bool returned_owner) {
    VjArray const* boxed_source = native_vj_array_from_bits(h);
    if (boxed_source) {
        start = std::max<int64_t>(start, 0);
        end = std::max(end, start);
        start = std::min(start, (int64_t)boxed_source->count);
        end = std::min(end, (int64_t)boxed_source->count);

        VjArray* boxed_result = native_alloc_vj_array((size_t)(end - start));
        if (!boxed_result) {
            return native_track_returned_aggregate(native_pack_value_bits(vj_value_null()));
        }
        for (int64_t i = start; i < end; ++i) {
            if (!native_vj_array_push(boxed_result, boxed_source->elements[i], false)) {
                return native_track_returned_aggregate(
                    native_pack_value_bits(vj_value_obj((VjObj*)boxed_result)));
            }
            const NativeDynamicValueOwnership& source_ownership = boxed_source->ownership[i];
            NativeDynamicValueOwnership& target_ownership =
                boxed_result->ownership[boxed_result->count - 1];
            if (source_ownership.count != 0) {
                size_t const total_count = target_ownership.count + source_ownership.count;
                void** closures =
                    (void**)vj_heap_alloc(total_count * sizeof(void*));
                if (!closures) {
                    return native_track_returned_aggregate(
                        native_pack_value_bits(vj_value_obj((VjObj*)boxed_result)));
                }
                if (target_ownership.count != 0) {
                    memcpy(reinterpret_cast<void*>(closures),
                           reinterpret_cast<const void*>(target_ownership.closures),
                           target_ownership.count * sizeof(void*));
                }
                for (size_t j = 0; j < source_ownership.count; ++j) {
                    vj_closure_retain(source_ownership.closures[j]);
                    closures[target_ownership.count + j] = source_ownership.closures[j];
                }
                vj_heap_free(target_ownership.closures);
                target_ownership.closures = closures;
                target_ownership.count = total_count;
            }
        }
        return native_track_returned_aggregate(
            native_pack_value_bits(vj_value_obj((VjObj*)boxed_result)));
    }
    VjDynArray const* source = arr_ptr(h);
    if (!source) return native_array_new_sized_impl(0);
    start = std::max<int64_t>(start, 0);
    end = std::max(end, start);
    start = std::min(start, source->len);
    end = std::min(end, source->len);

    int64_t const result = native_array_new_sized_impl(end - start);
    VjDynArray const* target = arr_ptr(result);
    if (!target) return result;
    if (returned_owner) native_track_returned_aggregate(result);
    if (end > start) {
        for (int64_t i = start; i < end; i++) {
            if (!native_materialize_typed_array_row(
                    const_cast<VjDynArray*>(source), static_cast<size_t>(i))) {
                return result;
            }
            int64_t const target_index = i - start;
            target->data[target_index] = source->data[i];
            if (!native_retain_stored_json_dynamic_value(native_unpack_value_bits(source->data[i]),
                                                         &target->ownership[target_index],
                                                         native_stored_value_is_root(result))) {
                target->data[target_index] = (int64_t)vj_value_null().bits;
            }
        }
    }
    return result;
}

int64_t native_array_contains_impl(int64_t h, int64_t val) {
    if (!h) return 0;
    VjArray const* boxed = native_vj_array_from_bits(h);
    if (boxed) {
        for (size_t i = 0; i < boxed->count; i++) {
            VjValue const item = boxed->elements[i];
            if (native_value_equals_bits((int64_t)item.bits, val)) return 1;
        }
        return 0;
    }
    VjDynArray const* a = arr_ptr(h);
    for (int64_t i = 0; i < a->len; i++) {
        if (!native_materialize_typed_array_row(
                const_cast<VjDynArray*>(a), static_cast<size_t>(i))) {
            return 0;
        }
        if (native_value_equals_bits(a->data[i], val)) return 1;
    }
    return 0;
}

static int array_cmp_runtime_value_bits(const void* x, const void* y) {
    VjValue const a = native_unpack_value_bits(*(const int64_t*)x);
    VjValue const b = native_unpack_value_bits(*(const int64_t*)y);

    if (vj_is_number(a) && vj_is_number(b)) {
        double const left = vj_is_int(a) ? (double)vj_as_int(a) : vj_as_double(a);
        double const right = vj_is_int(b) ? (double)vj_as_int(b) : vj_as_double(b);
        if (left < right) return -1;
        if (left > right) return 1;
        return 0;
    }

    if (vj_is_string(a) && vj_is_string(b)) {
        VjString const* left = vj_as_string(a);
        VjString const* right = vj_as_string(b);
        if (!left || !right) return 0;
        size_t const shared = left->length < right->length ? left->length : right->length;
        int prefix_cmp = 0;
        if (shared > 0) {
            prefix_cmp = memcmp(left->chars, right->chars, shared);
        }
        if (prefix_cmp != 0) return prefix_cmp;
        if (left->length < right->length) return -1;
        if (left->length > right->length) return 1;
        return 0;
    }

    return 0;
}

int64_t native_array_sort_impl(int64_t h) {
    if (!h) return native_pack_value_bits(vj_value_null());
    VjArray const* boxed = native_vj_array_from_bits(h);
    if (boxed) {
        struct NativeBoxedArraySortEntry {
            VjValue value;
            NativeDynamicValueOwnership ownership;
        };
        std::vector<NativeBoxedArraySortEntry> entries;
        try {
            entries.resize(boxed->count);
        } catch (const std::bad_alloc&) {
            return h;
        }
        for (size_t i = 0; i < boxed->count; ++i) {
            entries[i].value = boxed->elements[i];
            entries[i].ownership = boxed->ownership[i];
        }
        std::sort(entries.begin(), entries.end(), [](const NativeBoxedArraySortEntry& lhs,
                                                     const NativeBoxedArraySortEntry& rhs) {
            return array_cmp_runtime_value_bits(&lhs.value.bits, &rhs.value.bits) < 0;
        });
        for (size_t i = 0; i < boxed->count; ++i) {
            boxed->elements[i] = entries[i].value;
            boxed->ownership[i] = entries[i].ownership;
        }
        return h;
    }
    VjDynArray const* a = arr_ptr(h);
    for (int64_t i = 0; i < a->len; ++i) {
        if (!native_materialize_typed_array_row(
                const_cast<VjDynArray*>(a), static_cast<size_t>(i))) {
            return h;
        }
    }
    qsort(a->data, (size_t)a->len, sizeof(int64_t), array_cmp_runtime_value_bits);
    return h;
}

int64_t native_array_reverse_impl(int64_t h) {
    if (!h) return native_pack_value_bits(vj_value_null());
    VjArray const* boxed = native_vj_array_from_bits(h);
    if (boxed) {
        for (size_t left = 0, right = boxed->count; left < right / 2; ++left) {
            size_t const opposite = right - left - 1;
            VjValue const value = boxed->elements[left];
            boxed->elements[left] = boxed->elements[opposite];
            boxed->elements[opposite] = value;
            NativeDynamicValueOwnership const ownership = boxed->ownership[left];
            boxed->ownership[left] = boxed->ownership[opposite];
            boxed->ownership[opposite] = ownership;
        }
        return h;
    }
    VjDynArray const* a = arr_ptr(h);
    for (int64_t i = 0; i < a->len; ++i) {
        if (!native_materialize_typed_array_row(
                const_cast<VjDynArray*>(a), static_cast<size_t>(i))) {
            return h;
        }
    }
    for (int64_t i = 0, j = a->len - 1; i < j; i++, j--) {
        int64_t const tmp = a->data[i];
        a->data[i] = a->data[j];
        a->data[j] = tmp;
        NativeDynamicValueOwnership const ownership = a->ownership[i];
        a->ownership[i] = a->ownership[j];
        a->ownership[j] = ownership;
    }
    return h;
}

static int64_t native_rt_object_allocate_impl(int64_t field_count, int64_t type_id,
                                              bool fixed_request_frame) {
    field_count = std::max<int64_t>(field_count, 0);
    if (fixed_request_frame && field_count != 19) return 0;
    int64_t const capacity = field_count > 0 ? field_count : 1;
    if ((uint64_t)capacity >
        (uint64_t)(SIZE_MAX / sizeof(NativeDynamicValueOwnership))) {
        return 0;
    }

    if (!::vj::runtime::l5_native_allocation_permitted_impl()) return 0;
    VjDynObject* o = nullptr;
    NativeDynamicObjectStorage* storage = nullptr;
    if (!g_native_request_scope_frames.empty()) {
        NativeRequestAllocationPool::ObjectPair const reusable =
            g_native_request_allocation_pool.take_object(static_cast<size_t>(capacity), fixed_request_frame);
        o = reusable.object;
        storage = reusable.storage;
        if (o) ++g_native_request_scope_reused_objects;
    }
    if (!o) {
        o = new (std::nothrow) VjDynObject{};
        if (!o) return 0;
        storage = new (std::nothrow) NativeDynamicObjectStorage{};
        if (!storage) {
            delete o;
            return 0;
        }
    }
    storage->fixed_request_frame = fixed_request_frame;
    if (!fixed_request_frame && storage->fields.empty()) {
        storage->fields.resize((size_t)capacity);
        storage->field_ownership.resize((size_t)capacity);
        storage->lazy_loaded.resize((size_t)capacity, 0);
    }
    if (storage->field_names.empty()) {
        storage->field_names.resize((size_t)capacity);
        storage->field_name_owned.resize((size_t)capacity, 0);
        storage->field_name_hashes.resize((size_t)capacity);
        storage->field_name_lengths.resize((size_t)capacity, -1);
    }

    // Resolve linked type ids only after the executable's introspection table
    // is registered.  The first typed allocation can otherwise retain the
    // emitted hash while later allocations resolve that same hash to the
    // linked canonical id, making values of one enum/struct type unequal.
    if (type_id != 0) native_register_linked_introspection_metadata();
    o->magic = VJ_DYN_OBJECT_MAGIC;
    o->type_id = vj_type_resolve_legacy_id(static_cast<uint32_t>(type_id));
    o->field_count = field_count;
    o->storage = storage;
    o->lazy_loader = nullptr;
    o->lazy_length_loader = nullptr;
    o->lazy_header_loader = nullptr;
    o->lazy_query_loader = nullptr;
    o->lazy_destroyer = nullptr;
    o->lazy_context = nullptr;
    o->shape_version = 1;
    sync_native_dynamic_object_views(o);

    if (!fixed_request_frame && storage->cached_typed_shape_id != o->type_id) {
        std::fill(storage->field_names.begin(), storage->field_names.end(), nullptr);
        std::fill(storage->field_name_owned.begin(), storage->field_name_owned.end(), 0);
        std::fill(storage->field_name_hashes.begin(), storage->field_name_hashes.end(), 0);
        std::fill(storage->field_name_lengths.begin(), storage->field_name_lengths.end(), -1);
        storage->cached_typed_shape_id = 0;
    }

    // Typed objects already have an immutable field layout in the linked
    // introspection metadata. Seed that layout with borrowed field names so
    // generated struct construction does not allocate and register the same
    // names again for every value. Dynamic objects (type_id == 0) and partial
    // metadata retain the explicit field-name registration path below.
    const VjTypeInfo* const descriptor = o->type_id != 0 ? vj_type_get(o->type_id) : nullptr;
    if (descriptor && descriptor->fields && descriptor->field_count > 0) {
        if (storage->cached_typed_shape_id != o->type_id) {
            bool complete_typed_shape = true;
            for (size_t index = 0; index < descriptor->field_count; ++index) {
                const VjTypeFieldInfo& field = descriptor->fields[index];
                if (!field.name || field.index >= static_cast<uint32_t>(capacity) ||
                    field.index >= static_cast<uint32_t>(storage->field_names.size())) {
                    complete_typed_shape = false;
                    continue;
                }
                size_t const field_index = field.index;
                size_t const name_length = std::strlen(field.name);
                o->field_names[field_index] = const_cast<char*>(field.name);
                o->field_name_hashes[field_index] = native_dynamic_name_hash(
                    field.name, name_length);
                o->field_name_lengths[field_index] = static_cast<int64_t>(name_length);
            }
            if (complete_typed_shape) storage->cached_typed_shape_id = o->type_id;
        }
    }

    native_register_runtime_cleanup();
    if (!g_native_request_scope_frames.empty()) {
        g_native_request_dynamic_object_handles.insert((uintptr_t)o);
        g_native_request_dynamic_objects.push_back((uintptr_t)o);
    } else {
        std::lock_guard<std::mutex> const guard(native_dynamic_handles_mutex());
        native_dynamic_object_handles().insert((uintptr_t)o);
    }
    return (int64_t)(uintptr_t)o;
}

int64_t native_rt_object_new_typed_impl(int64_t field_count, int64_t type_id) {
    native_feedback_trace_shape(
        type_id > 0 && type_id <= UINT32_MAX ? static_cast<uint32_t>(type_id) : 0,
        field_count);
    return native_rt_object_allocate_impl(field_count, type_id, false);
}


int64_t native_rt_object_new_typed_init_fields_impl(int64_t field_count, int64_t type_id,
                                                     const int64_t* values) {
    int64_t const handle = native_rt_object_new_typed_impl(field_count, type_id);
    if (!handle) return 0;
    return native_rt_object_init_fields_impl(handle, values, field_count);
}

int64_t native_rt_object_new_lazy_impl(int64_t field_count, int64_t type_id,
                                       VjNativeLazyFieldLoader loader,
                                       VjNativeLazyObjectDestroyer destroyer,
                                       void* context) {
    int64_t const handle = native_rt_object_new_typed_impl(field_count, type_id);
    if (!handle) {
        if (destroyer) destroyer(context);
        return 0;
    }
    VjDynObject* object = obj_ptr(handle);
    if (!object) {
        if (destroyer) destroyer(context);
        return 0;
    }
    object->lazy_loader = loader;
    object->lazy_length_loader = nullptr;
    object->lazy_header_loader = nullptr;
    object->lazy_destroyer = destroyer;
    object->lazy_context = context;
    return handle;
}

bool native_rt_object_get_lazy_context_impl(
    int64_t handle, VjNativeLazyFieldLoader loader, void** context) {
    if (!context) return false;
    *context = nullptr;
    VjDynObject* const object = obj_ptr(handle);
    if (!object || !loader || object->lazy_loader != loader || !object->lazy_context) {
        return false;
    }
    *context = object->lazy_context;
    return true;
}

static void native_initialize_http_request_frame_shape(VjDynObject* object) {
    if (!object || object->field_count != 19 || !object->field_names ||
        !object->field_name_hashes || !object->field_name_lengths) {
        return;
    }
    NativeDynamicObjectStorage* const storage = native_dynamic_object_storage(object);
    if (storage && storage->http_request_frame_shape_initialized) return;
    static const char* const names[] = {
        "method", "path", "query", "queryParams", "body", "bodyValue", "headers",
        "connId", "serverId", "params", "cookies", "ip", "hostname", "protocol",
        "secure", "baseUrl", "routePath", "route", "originalUrl"};
    for (size_t index = 0; index < 19; ++index) {
        size_t const length = std::strlen(names[index]);
        object->field_names[index] = const_cast<char*>(names[index]);
        object->field_name_hashes[index] = native_dynamic_name_hash(names[index], length);
        object->field_name_lengths[index] = static_cast<int64_t>(length);
    }
    if (storage) storage->http_request_frame_shape_initialized = true;
}

int64_t native_rt_http_request_frame_new_impl(int64_t type_id,
                                              VjNativeLazyFieldLoader loader,
                                              VjNativeLazyFieldLengthLoader length_loader,
                                              VjNativeLazyHeaderLoader header_loader,
                                              VjNativeLazyQueryLoader query_loader,
                                              VjNativeLazyObjectDestroyer destroyer,
                                              void* context) {
    native_runtime_register_feedback_provider();
    int64_t const handle = native_rt_object_allocate_impl(19, type_id, true);
    if (!handle) {
        if (destroyer) destroyer(context);
        return 0;
    }
    VjDynObject* object = obj_ptr(handle);
    if (!object) {
        if (destroyer) destroyer(context);
        return 0;
    }
    object->lazy_loader = loader;
    object->lazy_length_loader = length_loader;
    object->lazy_header_loader = header_loader;
    object->lazy_query_loader = query_loader;
    object->lazy_destroyer = destroyer;
    object->lazy_context = context;
    object->execution_frame_kind = 1;
    object->shape_version = static_cast<uint64_t>(type_id > 0 ? type_id : 1);
    native_initialize_http_request_frame_shape(object);
    return handle;
}

int64_t native_rt_object_new_impl(int64_t field_count) {
    return native_rt_object_new_typed_impl(field_count, 0);
}

int64_t native_rt_object_field_count_impl(int64_t h) {
    VjDynObject const* object = obj_ptr(h);
    return object ? object->field_count : -1;
}

int64_t native_rt_object_type_id_impl(int64_t h) {
    VjDynObject const* object = obj_ptr(h);
    return object ? object->type_id : 0;
}

VjNativeString* native_rt_object_get_field_name_impl(int64_t h, int64_t field_idx) {
    VjDynObject const* object = obj_ptr(h);
    if (!object || field_idx < 0 || field_idx >= object->field_count ||
        !object->field_names || !object->field_names[field_idx]) return nullptr;
    const char* name = object->field_names[field_idx];
    return string_from_bytes_impl(name, static_cast<int64_t>(std::strlen(name)));
}

int64_t native_rt_object_set_field_name_impl(int64_t h, int64_t field_idx, const char* name) {
    VjDynObject const* o = obj_ptr(h);
    if (!o || field_idx < 0 || field_idx >= o->field_count || !name) return h;
    size_t const length = strlen(name);
    if (o->field_names && o->field_names[field_idx] && o->field_name_lengths &&
        o->field_name_lengths[field_idx] == static_cast<int64_t>(length) &&
        memcmp(o->field_names[field_idx], name, length) == 0) {
        return h;
    }
    char* copy = (char*)vj_heap_alloc(length + 1);
    if (!copy) return h;
    memcpy(copy, name, length + 1);
    VjDynObject* mutable_object = const_cast<VjDynObject*>(o);
    NativeDynamicObjectStorage* storage = native_dynamic_object_storage(mutable_object);
    if (storage && field_idx < static_cast<int64_t>(storage->field_name_owned.size()) &&
        storage->field_name_owned[static_cast<size_t>(field_idx)]) {
        vj_heap_free(mutable_object->field_names[field_idx]);
    }
    mutable_object->field_names[field_idx] = copy;
    if (storage && field_idx < static_cast<int64_t>(storage->field_name_owned.size())) {
        storage->field_name_owned[static_cast<size_t>(field_idx)] = 1;
    }
    mutable_object->field_name_hashes[field_idx] = native_dynamic_name_hash(name, length);
    mutable_object->field_name_lengths[field_idx] = static_cast<int64_t>(length);
    ++mutable_object->shape_version;
    if (mutable_object->shape_version == 0) mutable_object->shape_version = 1;
    return h;
}

int64_t native_rt_object_set_static_field_name_impl(int64_t h, int64_t field_idx,
                                                    const char* name) {
    VjDynObject* object = obj_ptr(h);
    if (!object || field_idx < 0 || field_idx >= object->field_count || !name) return h;
    NativeDynamicObjectStorage* storage = native_dynamic_object_storage(object);
    if (!storage || field_idx >= static_cast<int64_t>(storage->field_name_owned.size())) return h;
    size_t const index = static_cast<size_t>(field_idx);
    size_t const length = std::strlen(name);
    if (object->field_names && object->field_names[field_idx] &&
        object->field_name_lengths &&
        object->field_name_lengths[field_idx] == static_cast<int64_t>(length) &&
        std::memcmp(object->field_names[field_idx], name, length) == 0) {
        return h;
    }
    if (storage->field_name_owned[index]) {
        vj_heap_free(object->field_names[field_idx]);
        storage->field_name_owned[index] = 0;
    }
    object->field_names[field_idx] = const_cast<char*>(name);
    object->field_name_hashes[field_idx] = native_dynamic_name_hash(name, length);
    object->field_name_lengths[field_idx] = static_cast<int64_t>(length);
    ++object->shape_version;
    if (object->shape_version == 0) object->shape_version = 1;
    return h;
}

int64_t native_rt_object_get_field_by_name_impl(int64_t h, const VjNativeString* name) {
    VjDynObject const* o = obj_ptr(h);
    if (!o || !name) return 0;
    if (name->length < 0) return 0;
    size_t const length = static_cast<size_t>(name->length);
    uint32_t const hash = native_dynamic_name_hash(name->chars, length);
    for (const VjDynObject::FieldCacheEntry& entry : o->field_cache) {
        if (entry.shape_version != o->shape_version || entry.hash != hash ||
            entry.length != name->length || entry.index < 0 || entry.index >= o->field_count ||
            !o->field_names || !o->field_names[entry.index] ||
            std::memcmp(o->field_names[entry.index], name->chars, length) != 0) {
            continue;
        }
        int64_t const value = o->fields[entry.index];
        native_retain_object_field_value(value);
        return value;
    }
    for (int64_t i = 0; i < o->field_count; i++) {
        if (o->field_names && o->field_names[i] &&
            o->field_name_hashes && o->field_name_hashes[i] == hash &&
            o->field_name_lengths && o->field_name_lengths[i] == name->length &&
            std::memcmp(o->field_names[i], name->chars, length) == 0) {
            VjDynObject* mutable_object = const_cast<VjDynObject*>(o);
            auto& entry = mutable_object->field_cache[mutable_object->field_cache_next % 4];
            entry.shape_version = o->shape_version;
            entry.hash = hash;
            entry.length = name->length;
            entry.index = i;
            mutable_object->field_cache_next =
                static_cast<uint8_t>((mutable_object->field_cache_next + 1) % 4);
            native_materialize_lazy_field(mutable_object, i);
            int64_t const value = o->fields[i];
            native_retain_object_field_value(value);
            return value;
        }
    }
    return 0;
}

int64_t native_rt_object_get_field_impl(int64_t h, int64_t field_idx) {
    VjDynObject* o = obj_ptr(h);
    if (!o || field_idx < 0) return 0;
    if (field_idx >= o->field_count) return 0;
    native_materialize_lazy_field(o, field_idx);

    int64_t const value = o->fields[field_idx];
    if (::vj::runtime::runtime_diagnostic_config().native_async_trace_set) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] object.get h=0x%016llx field=%lld value=0x%016llx\n",
                     static_cast<unsigned long long>(h),
                     static_cast<long long>(field_idx),
                     static_cast<unsigned long long>(value));
    }
    native_retain_object_field_value(value);
    return value;
}

int64_t native_rt_object_get_field_typed_impl(int64_t h, int64_t field_idx, int64_t type_id) {
    VjDynObject* object = obj_ptr(h);
    if (!object || field_idx < 0 || field_idx >= object->field_count ||
        (type_id != 0 && object->type_id != static_cast<uint32_t>(type_id))) {
        return 0;
    }
    native_materialize_lazy_field(object, field_idx);

    int64_t const value = object->fields[field_idx];
    native_retain_object_field_value(value);
    return value;
}

int64_t native_rt_object_get_field_shape_guard_impl(int64_t h, int64_t field_idx,
                                                    int64_t type_id) {
    VjDynObject* object = obj_ptr(h);
    if (!object || field_idx < 0 || field_idx >= object->field_count) {
        return 0;
    }
    if (type_id != 0 && object->type_id != static_cast<uint32_t>(type_id)) {
        // An inline-cache miss must preserve generic language semantics.
        return native_rt_object_get_field_impl(h, field_idx);
    }
    native_materialize_lazy_field(object, field_idx);

    int64_t const value = object->fields[field_idx];
    native_retain_object_field_value(value);
    return value;
}

bool native_rt_object_mark_http_request_frame_impl(int64_t h, int64_t shape_id) {
    VjDynObject* object = obj_ptr(h);
    NativeDynamicObjectStorage* storage = object ? native_dynamic_object_storage(object) : nullptr;
    if (!object || !storage || !storage->fixed_request_frame || object->field_count != 19 ||
        object->lazy_loader == nullptr) {
        return false;
    }
    object->execution_frame_kind = 1;
    object->shape_version = shape_id > 0 ? static_cast<uint64_t>(shape_id) : 1;
    return true;
}

bool native_rt_object_mark_http_response_frame_impl(int64_t h, int64_t shape_id) {
    VjDynObject* object = obj_ptr(h);
    if (!object || object->field_count != 6 || object->lazy_loader == nullptr) return false;
    object->execution_frame_kind = 2;
    object->shape_version = shape_id > 0 ? static_cast<uint64_t>(shape_id) : 1;
    return true;
}

int64_t native_rt_http_request_frame_get_field_impl(int64_t h, int64_t field_idx,
                                                    int64_t type_id) {
    if (vj_net_http_direct_request_frame(h) != nullptr) {
        (void)type_id;
        return vj_net_http_direct_request_field(h, field_idx);
    }
    if (native_rt_http_managed_request_token_frame(h) != 0) {
        (void)type_id;
        return native_rt_http_managed_request_field(h, field_idx);
    }
    VjDynObject* object = obj_ptr(h);
    if (!object || object->execution_frame_kind != 1 || field_idx < 0 ||
        field_idx >= object->field_count || (type_id != 0 &&
                                             object->type_id != static_cast<uint32_t>(type_id))) {
        return native_rt_object_get_field_shape_guard_impl(h, field_idx, type_id);
    }

    // Request fields are compiler-assigned slots. This path deliberately does
    // not consult field names, hashes, or the generic shape cache. Lazy values
    // are materialized in the slot on first access and then read directly.
    native_materialize_lazy_field(object, field_idx);
    int64_t const value = object->fields[field_idx];
    native_retain_frame_field_value(value);
    return value;
}

int64_t native_rt_http_request_frame_get_field_length_impl(int64_t h, int64_t field_idx,
                                                           int64_t type_id) {
    if (vj_net_http_direct_request_frame(h) != nullptr) {
        (void)type_id;
        return vj_net_http_direct_request_field_length(h, field_idx);
    }
    if (native_rt_http_managed_request_token_frame(h) != 0) {
        (void)type_id;
        return native_rt_http_managed_request_field_length(h, field_idx);
    }
    VjDynObject* object = obj_ptr(h);
    if (object && object->execution_frame_kind == 1 && field_idx >= 0 &&
        field_idx < object->field_count && (type_id == 0 ||
                                             object->type_id == static_cast<uint32_t>(type_id)) &&
        object->lazy_length_loader) {
        return object->lazy_length_loader(object->lazy_context, field_idx);
    }

    // A shape miss must preserve the ordinary Request semantics. This path
    // is intentionally cold: it materializes the field and reads its length,
    // while the verified frame path above remains allocation-free.
    int64_t const value_bits = native_rt_object_get_field_shape_guard_impl(h, field_idx, type_id);
    VjValue const value = native_unpack_value_bits(value_bits);
    if (!vj_is_string(value)) return -1;
    VjString const* string = vj_as_string(value);
    return string ? static_cast<int64_t>(string->length) : -1;
}

bool native_rt_http_request_frame_get_secure_impl(int64_t h, int64_t type_id) {
    if (VjHttpRequestFrame* const frame = vj_net_http_direct_request_frame(h)) {
        (void)type_id;
        return native_net_http_frame_secure_impl(frame);
    }
    if (int64_t const frame_bits = native_rt_http_managed_request_token_frame(h)) {
        (void)type_id;
        return native_net_http_frame_secure_impl(
            reinterpret_cast<const VjHttpRequestFrame*>(frame_bits));
    }
    int64_t const secure_bits = native_rt_http_request_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpRequestField::secure), type_id);
    return native_unbox_bool_value_impl(secure_bits);
}

static bool native_hostname_is_local(std::string_view hostname) {
    static constexpr std::string_view local_hosts[] = {
        "localhost", "127.0.0.1", "::1", "[::1]"
    };
    for (std::string_view const local_host : local_hosts) {
        if (hostname.size() != local_host.size()) continue;
        bool matches = true;
        for (size_t index = 0; index < hostname.size(); ++index) {
            if (std::tolower(static_cast<unsigned char>(hostname[index])) !=
                std::tolower(static_cast<unsigned char>(local_host[index]))) {
                matches = false;
                break;
            }
        }
        if (matches) return true;
    }
    return false;
}

bool native_rt_http_request_frame_hostname_is_local_impl(int64_t h, int64_t type_id) {
    if (VjHttpRequestFrame* const frame = vj_net_http_direct_request_frame(h)) {
        (void)type_id;
        return native_net_http_frame_hostname_is_local_impl(frame);
    }
    if (int64_t const frame_bits = native_rt_http_managed_request_token_frame(h)) {
        (void)type_id;
        return native_net_http_frame_hostname_is_local_impl(
            reinterpret_cast<const VjHttpRequestFrame*>(frame_bits));
    }
    int64_t const hostname_bits = native_rt_http_request_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpRequestField::hostname), type_id);
    VjNativeString* const hostname = native_unbox_string_value_impl(hostname_bits);
    bool const local = hostname && native_hostname_is_local(
        std::string_view(hostname->chars, static_cast<size_t>(hostname->length)));
    if (hostname) vj_heap_free(hostname);
    return local;
}

static VjNativeString* native_public_request_header(int64_t headers,
                                                   const VjNativeString* name) {
    // Match getHeader's lowercase-first, last-case-insensitive-match contract
    // when the compiler's frame intrinsic receives an ordinary Request.
    VjNativeString* normalized = string_to_lower_impl(name);
    if (!normalized) return make_native_string("", 0);
    int64_t value = native_builtin_json_object_get_value_impl(headers, normalized);
    VjValue decoded = native_unpack_value_bits(value);
    if (vj_is_string(decoded) && vj_as_string(decoded)->length > 0) {
        vj_heap_free(normalized);
        return native_unbox_string_value_impl(value);
    }
    int64_t const keys = native_builtin_json_object_keys_value_impl(headers);
    for (int64_t index = native_array_len_impl(keys); index > 0; --index) {
        VjNativeString* key = native_unbox_string_value_impl(
            native_array_get_at_impl(keys, index - 1));
        VjNativeString* lower = string_to_lower_impl(key);
        bool const matches = lower && string_equals_impl(lower, normalized);
        vj_heap_free(lower);
        if (matches) {
            value = native_builtin_json_object_get_value_impl(headers, key);
            vj_heap_free(key);
            vj_heap_free(normalized);
            decoded = native_unpack_value_bits(value);
            return vj_is_string(decoded) ? native_unbox_string_value_impl(value)
                                        : native_builtin_json_stringify_value_impl(value);
        }
        vj_heap_free(key);
    }
    vj_heap_free(normalized);
    return make_native_string("", 0);
}

static VjNativeString* native_rt_http_request_frame_get_header_with_mode_impl(
    int64_t h, const VjNativeString* name, int64_t type_id) {
    if (vj_net_http_direct_request_frame(h) != nullptr) {
        (void)type_id;
        return vj_net_http_direct_request_header(h, name, false);
    }
    if (native_rt_http_managed_request_token_frame(h) != 0) {
        (void)type_id;
        return native_rt_http_managed_request_header(h, name, false);
    }
    VjDynObject* object = obj_ptr(h);
    if (object && object->execution_frame_kind == 1 && object->lazy_header_loader &&
        (type_id == 0 || object->type_id == static_cast<uint32_t>(type_id))) {
        return object->lazy_header_loader(object->lazy_context, name, false);
    }

    // Shape misses preserve the public Request.headers semantics. This path
    // is cold and may materialize the generic headers object before looking up
    // the requested value.
    int64_t const headers = native_rt_object_get_field_shape_guard_impl(h, 6, type_id);
    return native_public_request_header(headers, name);
}

VjNativeString* native_rt_http_request_frame_get_header_impl(
    int64_t h, const VjNativeString* name, int64_t type_id) {
    return native_rt_http_request_frame_get_header_with_mode_impl(h, name, type_id);
}

VjNativeString* native_rt_http_request_frame_get_header_trimmed_impl(
    int64_t h, const VjNativeString* name, int64_t type_id) {
    if (vj_net_http_direct_request_frame(h) != nullptr) {
        (void)type_id;
        return vj_net_http_direct_request_header(h, name, true);
    }
    if (native_rt_http_managed_request_token_frame(h) != 0) {
        (void)type_id;
        return native_rt_http_managed_request_header(h, name, true);
    }
    VjDynObject* object = obj_ptr(h);
    if (object && object->execution_frame_kind == 1 && object->lazy_header_loader &&
        (type_id == 0 || object->type_id == static_cast<uint32_t>(type_id))) {
        return object->lazy_header_loader(object->lazy_context, name, true);
    }
    int64_t const headers = native_rt_object_get_field_shape_guard_impl(h, 6, type_id);
    VjNativeString* value = native_public_request_header(headers, name);
    VjNativeString* trimmed = string_trim_impl(value);
    vj_heap_free(value);
    return trimmed;
}

bool native_rt_http_request_frame_header_has_trimmed_text_impl(
    int64_t h, const VjNativeString* name, int64_t type_id) {
    if (VjHttpRequestFrame* const frame = vj_net_http_direct_request_frame(h)) {
        (void)type_id;
        return native_net_http_frame_header_has_trimmed_text_impl(frame, name);
    }
    if (int64_t const frame_bits = native_rt_http_managed_request_token_frame(h)) {
        (void)type_id;
        return native_net_http_frame_header_has_trimmed_text_impl(
            reinterpret_cast<const VjHttpRequestFrame*>(frame_bits), name);
    }

    // Preserve the public Request fallback exactly. The direct frame path is
    // the allocation-free case; lazy and ordinary objects still use their
    // established trimmed-header semantics.
    VjNativeString* const trimmed = native_rt_http_request_frame_get_header_trimmed_impl(
        h, name, type_id);
    bool const has_text = trimmed && trimmed->length > 0;
    if (trimmed) vj_heap_free(trimmed);
    return has_text;
}

VjNativeString* native_rt_http_request_frame_get_query_impl(
    int64_t h, const VjNativeString* name, int64_t type_id) {
    if (vj_net_http_direct_request_frame(h) != nullptr) {
        (void)type_id;
        return vj_net_http_direct_request_query(h, name);
    }
    if (native_rt_http_managed_request_token_frame(h) != 0) {
        (void)type_id;
        return native_rt_http_managed_request_query(h, name);
    }
    VjDynObject* object = obj_ptr(h);
    if (object && object->execution_frame_kind == 1 && object->lazy_query_loader &&
        (type_id == 0 || object->type_id == static_cast<uint32_t>(type_id))) {
        return object->lazy_query_loader(object->lazy_context, name);
    }
    const int64_t query_bits = native_rt_object_get_field_shape_guard_impl(h, 3, type_id);
    const int64_t value = native_rt_object_get_field_by_name_impl(query_bits, name);
    VjNativeString* const node_type = native_builtin_json_node_type_impl(value);
    if (node_type && std::strcmp(node_type->chars, "array") == 0) {
        int64_t const count = native_builtin_json_array_length_value_impl(value);
        vj_heap_free(node_type);
        return count > 0 ? native_builtin_json_array_get_string_impl(value, count - 1)
                         : native_make_string_impl("", 0);
    }
    if (node_type) vj_heap_free(node_type);
    return native_unbox_string_value_impl(value);
}

static VjNativeString* native_http_route_param_from_frame(
    const VjHttpRequestFrame* frame, const VjNativeString* name, bool trim) {
    if (!frame || !name || name->length < 0) return native_make_string_impl("", 0);
    size_t const wanted_size = static_cast<size_t>(name->length);
    for (size_t index = frame->route_param_count; index > 0; --index) {
        VjHttpBorrowedRouteParam const& param = frame->route_params[index - 1];
        if (!param.name.data || param.name.size != wanted_size ||
            std::memcmp(param.name.data, name->chars, wanted_size) != 0) {
            continue;
        }
        size_t start = 0;
        size_t end = param.value.size;
        if (trim) {
            while (start < end && std::isspace(
                       static_cast<unsigned char>(param.value.data[start]))) {
                ++start;
            }
            while (end > start && std::isspace(
                       static_cast<unsigned char>(param.value.data[end - 1]))) {
                --end;
            }
        }
        return native_make_string_impl(param.value.data ? param.value.data + start : "",
                                       end - start);
    }
    return native_make_string_impl("", 0);
}

static VjNativeString* native_http_route_param_from_object(
    int64_t handle, const VjNativeString* name, int64_t type_id, bool trim) {
    int64_t const params = native_rt_http_request_frame_get_field_impl(
        handle, static_cast<int64_t>(VjHttpRequestField::params), type_id);
    int64_t const count = native_array_len_impl(params);
    if (!name || name->length < 0) return native_make_string_impl("", 0);
    for (int64_t index = count; index > 0; --index) {
        int64_t const param = native_array_get_at_impl(params, index - 1);
        if (!param) continue;
        VjNativeString* const candidate_name = native_unbox_string_value_impl(
            native_rt_object_get_field_impl(param, 0));
        bool const matches = candidate_name && candidate_name->length == name->length &&
            std::memcmp(candidate_name->chars, name->chars,
                        static_cast<size_t>(name->length)) == 0;
        if (candidate_name) vj_heap_free(candidate_name);
        if (!matches) continue;
        VjNativeString* value = native_unbox_string_value_impl(
            native_rt_object_get_field_impl(param, 1));
        if (!trim || !value) return value ? value : native_make_string_impl("", 0);
        size_t start = 0;
        size_t end = static_cast<size_t>(value->length);
        while (start < end && std::isspace(static_cast<unsigned char>(value->chars[start]))) {
            ++start;
        }
        while (end > start && std::isspace(static_cast<unsigned char>(value->chars[end - 1]))) {
            --end;
        }
        VjNativeString* const trimmed = native_make_string_impl(value->chars + start, end - start);
        vj_heap_free(value);
        return trimmed;
    }
    return native_make_string_impl("", 0);
}

static VjNativeString* native_rt_http_request_frame_get_param_mode_impl(
    int64_t h, const VjNativeString* name, int64_t type_id, bool trim) {
    if (VjHttpRequestFrame* const frame = vj_net_http_direct_request_frame(h)) {
        (void)type_id;
        return native_http_route_param_from_frame(frame, name, trim);
    }
    if (int64_t const frame_bits = native_rt_http_managed_request_token_frame(h)) {
        (void)type_id;
        return native_http_route_param_from_frame(
            reinterpret_cast<const VjHttpRequestFrame*>(frame_bits), name, trim);
    }
    return native_http_route_param_from_object(h, name, type_id, trim);
}

VjNativeString* native_rt_http_request_frame_get_param_impl(
    int64_t h, const VjNativeString* name, int64_t type_id) {
    return native_rt_http_request_frame_get_param_mode_impl(h, name, type_id, false);
}

VjNativeString* native_rt_http_request_frame_get_param_trimmed_impl(
    int64_t h, const VjNativeString* name, int64_t type_id) {
    return native_rt_http_request_frame_get_param_mode_impl(h, name, type_id, true);
}

static int native_query_hex_digit(char value) {
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    if (value >= 'A' && value <= 'F') return value - 'A' + 10;
    return -1;
}

static bool native_query_component_equals(std::string_view encoded,
                                          std::string_view wanted) {
    size_t wanted_index = 0;
    for (size_t index = 0; index < encoded.size(); ++index) {
        unsigned char decoded = static_cast<unsigned char>(encoded[index]);
        if (decoded == '+') {
            decoded = ' ';
        } else if (decoded == '%' && index + 2 < encoded.size()) {
            int const high = native_query_hex_digit(encoded[index + 1]);
            int const low = native_query_hex_digit(encoded[index + 2]);
            if (high >= 0 && low >= 0) {
                decoded = static_cast<unsigned char>((high << 4) | low);
                index += 2;
            }
        }
        if (wanted_index >= wanted.size() ||
            static_cast<unsigned char>(wanted[wanted_index]) != decoded) {
            return false;
        }
        ++wanted_index;
    }
    return wanted_index == wanted.size();
}

static int64_t native_parse_positive_query_component(std::string_view encoded,
                                                     int64_t fallback) {
    int64_t value = 0;
    bool started = false;
    bool trailing_space = false;
    bool invalid = false;
    bool overflow = false;
    auto consume = [&](unsigned char decoded) {
        if (std::isspace(decoded)) {
            if (started) trailing_space = true;
            return;
        }
        if (decoded < '0' || decoded > '9' || trailing_space) {
            invalid = true;
            return;
        }
        started = true;
        int64_t const digit = static_cast<int64_t>(decoded - '0');
        if (value > (std::numeric_limits<int64_t>::max() - digit) / 10) {
            overflow = true;
            return;
        }
        value = value * 10 + digit;
    };
    for (size_t index = 0; index < encoded.size() && !invalid && !overflow; ++index) {
        unsigned char decoded = static_cast<unsigned char>(encoded[index]);
        if (decoded == '+') {
            decoded = ' ';
        } else if (decoded == '%' && index + 2 < encoded.size()) {
            int const high = native_query_hex_digit(encoded[index + 1]);
            int const low = native_query_hex_digit(encoded[index + 2]);
            if (high >= 0 && low >= 0) {
                decoded = static_cast<unsigned char>((high << 4) | low);
                index += 2;
            }
        }
        consume(decoded);
    }
    if (invalid || overflow || !started || value <= 0) return fallback;
    return value;
}

static int64_t native_query_positive_int_from_query(std::string_view query,
                                                    const VjNativeString* name,
                                                    int64_t fallback) {
    if (!name || name->length <= 0) return fallback;
    std::string_view const wanted(name->chars, static_cast<size_t>(name->length));
    size_t value_start = 0;
    size_t value_end = 0;
    bool found = false;
    for (size_t offset = 0; offset <= query.size();) {
        size_t const end = query.find('&', offset);
        size_t const segment_end = end == std::string_view::npos ? query.size() : end;
        std::string_view const segment = query.substr(offset, segment_end - offset);
        size_t const equal = segment.find('=');
        size_t const key_size = equal == std::string_view::npos ? segment.size() : equal;
        if (native_query_component_equals(segment.substr(0, key_size), wanted)) {
            found = true;
            value_start = offset + (equal == std::string_view::npos ? segment.size() : equal + 1);
            value_end = segment_end;
        }
        if (end == std::string_view::npos) break;
        offset = end + 1;
    }
    return found ? native_parse_positive_query_component(
                       query.substr(value_start, value_end - value_start), fallback)
                 : fallback;
}

static int64_t native_query_positive_int_from_frame(const VjHttpRequestFrame* frame,
                                                    const VjNativeString* name,
                                                    int64_t fallback) {
    if (!frame) return fallback;
    return native_query_positive_int_from_query(
        std::string_view(frame->query.data ? frame->query.data : "", frame->query.size),
        name, fallback);
}

int64_t native_rt_http_request_frame_get_query_positive_int_impl(
    int64_t h, const VjNativeString* name, int64_t fallback) {
    if (VjHttpRequestFrame* const frame = vj_net_http_direct_request_frame(h)) {
        return native_query_positive_int_from_frame(frame, name, fallback);
    }
    if (int64_t const frame_bits = native_rt_http_managed_request_token_frame(h)) {
        return native_query_positive_int_from_frame(
            reinterpret_cast<const VjHttpRequestFrame*>(frame_bits), name, fallback);
    }
    // The aggregate fallback reads Request.query, which is the canonical raw
    // query string. Do not route through queryParams: that path is a parsed
    // dynamic object and is not the owning representation for this accessor.
    int64_t const query_bits = native_rt_http_request_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpRequestField::query), 0);
    VjNativeString* const raw = native_unbox_string_value_impl(query_bits);
    int64_t const result = raw && raw->length >= 0
        ? native_query_positive_int_from_query(
              std::string_view(raw->chars, static_cast<size_t>(raw->length)), name, fallback)
        : fallback;
    vj_heap_free(raw);
    return result;
}

VjNativeString* native_rt_http_request_frame_get_request_id_impl(int64_t h, int64_t type_id) {
    if (vj_net_http_direct_request_frame(h) != nullptr) {
        (void)type_id;
        return vj_net_http_direct_request_id(h);
    }
    if (native_rt_http_managed_request_token_frame(h) != 0) {
        (void)type_id;
        return native_rt_http_managed_request_id(h);
    }
    VjDynObject* object = obj_ptr(h);
    if (!object) {
        return native_make_string_impl("", 0);
    }

    // Keep the two proxy-header lookups on the frame loader. The temporary
    // names are stack-owned; only the returned values cross the ABI boundary.
    struct StackName {
        int64_t length;
        char chars[17];
    } request_name{12, "x-request-id"};
    struct StackCorrelationName {
        int64_t length;
        char chars[17];
    } correlation_name{16, "x-correlation-id"};
    VjNativeString* request_id = native_rt_http_request_frame_get_header_impl(
        h, reinterpret_cast<const VjNativeString*>(&request_name), type_id);
    if (request_id && request_id->length > 0) return request_id;
    if (request_id) vj_heap_free(request_id);
    VjNativeString* correlation_id = native_rt_http_request_frame_get_header_impl(
        h, reinterpret_cast<const VjNativeString*>(&correlation_name), type_id);
    if (correlation_id && correlation_id->length > 0) return correlation_id;
    if (correlation_id) vj_heap_free(correlation_id);

    int64_t const connection_id = native_unbox_int_value_impl(
        native_rt_http_request_frame_get_field_impl(h, 7, type_id));
    int64_t const server_id = native_unbox_int_value_impl(
        native_rt_http_request_frame_get_field_impl(h, 8, type_id));
    std::string fallback = "req-" + std::to_string(connection_id) +
        "-" + std::to_string(server_id);
    return native_make_string_impl(fallback.data(), fallback.size());
}

int64_t native_rt_http_response_frame_get_field_impl(int64_t h, int64_t field_idx,
                                                     int64_t type_id) {
    if (vj_net_http_direct_response_sink(h) != nullptr) {
        (void)type_id;
        VjHttpResponseSink* const sink = vj_net_http_direct_response_sink(h);
        if (field_idx == static_cast<int64_t>(VjHttpResponseField::server)) {
            return native_box_int_value_impl(sink->server_id());
        }
        if (field_idx == static_cast<int64_t>(VjHttpResponseField::connection)) {
            return native_box_int_value_impl(static_cast<int64_t>(sink->connection_id()));
        }
        if (field_idx == static_cast<int64_t>(VjHttpResponseField::status)) {
            return native_box_int_value_impl(sink->status());
        }
        if (field_idx == static_cast<int64_t>(VjHttpResponseField::request) &&
            sink->request_frame() != nullptr) {
            return static_cast<int64_t>(
                reinterpret_cast<std::uintptr_t>(sink->request_frame()) |
                VJ_HTTP_DIRECT_REQUEST_TAG);
        }
        return native_null_bits_impl();
    }
    if (native_rt_http_managed_response_token_frame(h) != 0) {
        (void)type_id;
        return native_rt_http_managed_response_field(h, field_idx);
    }
    VjDynObject* object = obj_ptr(h);
    if (!object || object->execution_frame_kind != 2 || field_idx < 0 ||
        field_idx >= object->field_count ||
        (type_id != 0 && object->type_id != static_cast<uint32_t>(type_id))) {
        return native_rt_object_get_field_shape_guard_impl(h, field_idx, type_id);
    }

    // Response fields are compiler-assigned slots just like Request fields.
    // Keep the same lazy materialization and ownership contract, but bypass
    // generic field-name lookup and the four-entry dynamic shape cache.
    native_materialize_lazy_field(object, field_idx);
    int64_t const value = object->fields[field_idx];
    native_retain_frame_field_value(value);
    return value;
}

bool native_rt_http_response_frame_headers_sent_impl(int64_t h) {
    if (VjHttpResponseSink* const sink = vj_net_http_direct_response_sink(h)) {
        return sink->state() == VjHttpResponseState::committed;
    }
    if (native_rt_http_managed_response_token_frame(h) != 0) {
        int64_t const server_id = native_unbox_int_value_impl(
            native_rt_http_managed_response_field(h,
                static_cast<int64_t>(VjHttpResponseField::server)));
        int64_t const connection_id = native_unbox_int_value_impl(
            native_rt_http_managed_response_field(h,
                static_cast<int64_t>(VjHttpResponseField::connection)));
        return vj_net_response_sent(server_id, connection_id);
    }

    // Keep ordinary Response values semantically compatible. The verified
    // frame path above reads the owner-local sink directly; this fallback is
    // only for an unmarked managed aggregate and does not change its ABI.
    VjDynObject* const object = obj_ptr(h);
    if (!object || object->field_count <=
            static_cast<int64_t>(VjHttpResponseField::connection)) {
        return false;
    }
    int64_t const server_bits = native_rt_object_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::server));
    int64_t const connection_bits = native_rt_object_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::connection));
    int64_t const server_id = native_unbox_int_value_impl(server_bits);
    int64_t const connection_id = native_unbox_int_value_impl(connection_bits);
    native_release_argument_value(server_bits);
    native_release_argument_value(connection_bits);
    return vj_net_response_sent(server_id, connection_id);
}

int64_t native_rt_http_response_frame_clone_with_status_impl(int64_t h, int64_t status) {
    if (VjHttpResponseSink* const sink = vj_net_http_direct_response_sink(h)) {
        return sink->set_status(status) ? h : 0;
    }
    if (native_rt_http_managed_response_token_frame(h) != 0) {
        return native_rt_http_managed_response_set_status(h, status);
    }
    VjDynObject* source = obj_ptr(h);
    if (!source || source->field_count != 6) return 0;

    int64_t const clone = native_rt_object_new_typed_impl(
        source->field_count, static_cast<int64_t>(source->type_id));
    if (!clone) return 0;
    for (int64_t index = 0; index < source->field_count; ++index) {
        native_materialize_lazy_field(source, index);
        int64_t value = source->fields[index];
        if (index == 2) {
            value = native_pack_value_bits(vj_value_int(status));
        } else {
            native_retain_object_field_value(value);
        }
        if (native_rt_object_set_field_impl(clone, index, value) != clone) {
            native_release_argument_value(value);
            return 0;
        }
        native_release_argument_value(value);
    }
    return clone;
}

int64_t native_rt_http_response_frame_clone_with_header_impl(
    int64_t h, const VjNativeString* name, const VjNativeString* value) {
    if (VjHttpResponseSink* const sink = vj_net_http_direct_response_sink(h)) {
        if (!name || name->length <= 0 || !value || value->length < 0 ||
            !sink->set_header(name->chars,
                                                 static_cast<size_t>(name->length),
                                                 value->chars,
                                                 static_cast<size_t>(value->length))) {
            return 0;
        }
        return h;
    }
    if (native_rt_http_managed_response_token_frame(h) != 0) {
        return native_rt_http_managed_response_set_header(h, name, value);
    }
    if (!name || name->length < 0 || !value || value->length < 0) return 0;
    VjDynObject* source = obj_ptr(h);
    if (!source || source->field_count != 6) return 0;

    int64_t const clone = native_rt_object_new_typed_impl(
        source->field_count, static_cast<int64_t>(source->type_id));
    if (!clone) return 0;
    for (int64_t index = 0; index < source->field_count; ++index) {
        native_materialize_lazy_field(source, index);
        int64_t field_value = source->fields[index];
        if (index == 3) {
            field_value = native_builtin_json_clone_value_impl(field_value);
            if (!field_value) return 0;
        } else {
            native_retain_object_field_value(field_value);
        }
        if (native_rt_object_set_field_impl(clone, index, field_value) != clone) {
            native_release_argument_value(field_value);
            return 0;
        }
        native_release_argument_value(field_value);
    }

    int64_t const headers = native_rt_object_get_field_impl(clone, 3);
    if (!headers) return 0;
    int64_t const keys = native_builtin_json_object_keys_value_impl(headers);
    if (!keys) return 0;
    int64_t const key_count = native_builtin_json_array_length_value_impl(keys);
    for (int64_t index = 0; index < key_count; ++index) {
        VjNativeString* const key = native_builtin_json_array_get_string_impl(keys, index);
        if (!key) continue;
        bool matches = key->length == name->length;
        for (int64_t offset = 0; matches && offset < key->length; ++offset) {
            unsigned char const actual = static_cast<unsigned char>(key->chars[offset]);
            unsigned char const requested = static_cast<unsigned char>(name->chars[offset]);
            matches = std::tolower(actual) == std::tolower(requested);
        }
        if (matches) (void)native_builtin_json_object_remove_value_impl(headers, key);
        vj_heap_free(key);
    }

    int64_t const boxed_value = native_box_string_value_impl(value);
    if (!native_builtin_json_object_set_value_impl(headers, name, boxed_value)) return 0;
    native_release_argument_value(keys);
    native_release_argument_value(headers);
    return clone;
}

int64_t native_rt_http_response_frame_clone_with_api_headers_impl(int64_t h) {
    // Preserve the connection-owned sink when an integrated listener exposes
    // its lazy public Response aggregate.  A generic heap clone would retain
    // the visible fields but lose the exactly-once transport capability.
    if (int64_t const integrated = vj_net_http_integrated_response_set_api_headers(h)) {
        return integrated;
    }
    if (VjHttpResponseSink* const sink = vj_net_http_direct_response_sink(h)) {
        return sink->set_api_transport_headers() ? h : 0;
    }
    if (native_rt_http_managed_response_token_frame(h) != 0) {
        return native_rt_http_managed_response_set_api_headers(h);
    }
    VjDynObject* source = obj_ptr(h);
    if (!source || source->field_count != 6) return 0;

    int64_t const clone = native_rt_object_new_typed_impl(
        source->field_count, static_cast<int64_t>(source->type_id));
    if (!clone) return 0;
    for (int64_t index = 0; index < source->field_count; ++index) {
        native_materialize_lazy_field(source, index);
        int64_t field_value = source->fields[index];
        if (index == 3) {
            field_value = native_builtin_json_clone_value_impl(field_value);
            if (!field_value) return 0;
        } else {
            native_retain_object_field_value(field_value);
        }
        if (native_rt_object_set_field_impl(clone, index, field_value) != clone) {
            native_release_argument_value(field_value);
            return 0;
        }
        native_release_argument_value(field_value);
    }

    int64_t const headers = native_rt_object_get_field_impl(clone, 3);
    int64_t const request = native_rt_object_get_field_impl(clone, 5);
    if (!headers || !request) return 0;
    VjNativeString* const request_id = native_rt_http_request_frame_get_request_id_impl(request, 0);
    VjNativeString* const request_header = native_make_string_impl("X-Request-ID", 12);
    VjNativeString* const cache_header = native_make_string_impl("Cache-Control", 13);
    VjNativeString* const cache_value = native_make_string_impl(
        "no-store, max-age=0, must-revalidate", 36);
    if (!request_id || !request_header || !cache_header || !cache_value) return 0;

    auto set_header = [headers](const VjNativeString* name, const VjNativeString* value) {
        int64_t const keys = native_builtin_json_object_keys_value_impl(headers);
        if (!keys) return false;
        int64_t const key_count = native_builtin_json_array_length_value_impl(keys);
        for (int64_t index = 0; index < key_count; ++index) {
            VjNativeString* const key = native_builtin_json_array_get_string_impl(keys, index);
            if (!key) continue;
            bool matches = key->length == name->length;
            for (int64_t offset = 0; matches && offset < key->length; ++offset) {
                matches = std::tolower(static_cast<unsigned char>(key->chars[offset])) ==
                    std::tolower(static_cast<unsigned char>(name->chars[offset]));
            }
            if (matches) (void)native_builtin_json_object_remove_value_impl(headers, key);
            vj_heap_free(key);
        }
        int64_t const boxed_value = native_box_string_value_impl(value);
        bool const stored = native_builtin_json_object_set_value_impl(
            headers, name, boxed_value);
        native_release_argument_value(boxed_value);
        native_release_argument_value(keys);
        return stored;
    };

    bool const stored_request = set_header(request_header, request_id);
    bool const stored_cache = stored_request && set_header(cache_header, cache_value);
    vj_heap_free(request_id);
    vj_heap_free(request_header);
    vj_heap_free(cache_header);
    vj_heap_free(cache_value);
    return stored_cache ? clone : 0;
}

int64_t native_rt_value_is_type_impl(int64_t value_bits, int64_t type_id) {
    const uint32_t target_type_id = vj_type_resolve_legacy_id(static_cast<uint32_t>(type_id));
    auto matches_named_type = [target_type_id](const char* name) {
        if (!name) return false;
        if (target_type_id == vj_user_exception_type_id(name, std::strlen(name))) {
            return true;
        }
        const VjTypeInfo* const public_type = vj_type_find_public(name);
        return public_type != nullptr && target_type_id == public_type->id;
    };
    // A borrowed HTTP frame is a runtime representation of the public
    // Request/Response aggregate, not an integer merely because the transport
    // ABI uses the integer-tagged any slot. Let explicit `as Request` /
    // `as Response` checks observe that representation without dereferencing
    // an unvalidated source integer.
    if (vj_net_http_direct_request_frame(value_bits) != nullptr) {
        return matches_named_type("Request") ? 1 : 0;
    }
    if (vj_net_http_direct_response_sink(value_bits) != nullptr) {
        return matches_named_type("Response") ? 1 : 0;
    }
    // Native compiled aggregates use the registered dynamic-object handle
    // representation.  They are still objects at the language boundary, so
    // the generic object probe used by `as Struct` must accept them before the
    // more specific type-id comparison below.
    if (target_type_id == VJ_THROWN_VALUE_OBJECT &&
        native_json_is_legacy_object_handle_impl(value_bits)) {
        return 1;
    }
    VjValue const value = native_unpack_value_bits(value_bits);
    uint32_t const actual =
        native_exception_type_id(value, value_bits, VJ_NATIVE_THROW_HINT_DYNAMIC);
    return actual == target_type_id ? 1 : 0;
}

int64_t native_rt_object_set_field_impl(int64_t h, int64_t field_idx, int64_t value) {
    VjDynObject* o = obj_ptr(h);
    if (!o || field_idx < 0) return h;
    if (field_idx >= o->capacity) {
        int64_t new_cap = o->capacity;
        while (new_cap <= field_idx) {
            if (new_cap > INT64_MAX / 2) {
                return h;
            }
            new_cap *= 2;
        }

        /* Guard: ensure every parallel allocation size fits size_t. */
        if ((uint64_t)new_cap >
            (uint64_t)(SIZE_MAX / sizeof(NativeDynamicValueOwnership))) {
            return h;
        }

        NativeDynamicObjectStorage* storage = native_dynamic_object_storage(o);
        storage->fields.resize((size_t)new_cap);
        storage->field_names.resize((size_t)new_cap);
        storage->field_name_owned.resize((size_t)new_cap, 0);
        storage->field_name_hashes.resize((size_t)new_cap);
        storage->field_name_lengths.resize((size_t)new_cap, -1);
        storage->field_ownership.resize((size_t)new_cap);
        storage->lazy_loaded.resize((size_t)new_cap, 0);
        sync_native_dynamic_object_views(o);
    }

    if (field_idx >= o->field_count) {
        for (int64_t i = o->field_count; i <= field_idx; i++) {
            o->fields[i] = 0;
        }
        o->field_count = field_idx + 1;
    }

    int64_t const previous = o->fields[field_idx];
    if (previous != value) {
        NativeDynamicValueOwnership replacement;
        if (!native_retain_stored_json_dynamic_value(
                native_unpack_value_bits(value), &replacement, native_stored_value_is_root(h))) {
            return h;
        }
        bool const released_runtime_root = o->field_ownership[field_idx].runtime_root;
        native_cleanup_scope_begin();
        native_release_json_dynamic_value(&o->field_ownership[field_idx]);
        o->field_ownership[field_idx] = replacement;
        o->fields[field_idx] = value;
        if (o->lazy_loaded) o->lazy_loaded[field_idx] = 1;
        native_cleanup_scope_end();
        if (released_runtime_root) native_cleanup_if_no_async_roots();
        return h;
    }
    o->fields[field_idx] = value;
    if (o->lazy_loaded) o->lazy_loaded[field_idx] = 1;
    return h;
}

int64_t native_rt_object_init_fields_impl(int64_t h, const int64_t* values,
                                          int64_t field_count) {
    if (field_count < 0 || (field_count > 0 && !values)) return h;
    VjDynObject* const object = obj_ptr(h);
    if (!object) return h;
    int64_t const count = std::min(field_count, object->capacity);
    bool released_runtime_root = false;
    native_cleanup_scope_begin();
    for (int64_t index = 0; index < count; ++index) {
        int64_t const value = values[index];
        int64_t const previous = object->fields[index];
        if (previous == value) {
            object->fields[index] = value;
            if (object->lazy_loaded) object->lazy_loaded[index] = 1;
            continue;
        }
        NativeDynamicValueOwnership replacement;
        if (!native_retain_stored_json_dynamic_value(
                native_unpack_value_bits(value), &replacement, native_stored_value_is_root(h))) {
            continue;
        }
        released_runtime_root = released_runtime_root ||
            object->field_ownership[index].runtime_root;
        native_release_json_dynamic_value(&object->field_ownership[index]);
        object->field_ownership[index] = replacement;
        object->fields[index] = value;
        if (object->lazy_loaded) object->lazy_loaded[index] = 1;
    }
    native_cleanup_scope_end();
    if (released_runtime_root) native_cleanup_if_no_async_roots();
    return h;
}

size_t native_runtime_live_async_roots_impl(void) {
    std::lock_guard<std::mutex> const guard(native_async_value_roots_lock());
    return native_async_value_roots().size();
}

size_t native_runtime_live_returned_roots_impl(void) {
    std::lock_guard<std::mutex> const guard(native_returned_value_roots_lock());
    return native_returned_value_roots().size();
}

size_t native_runtime_request_scope_end_calls_impl(void) {
    return g_native_request_scope_end_calls;
}

size_t native_runtime_request_scope_released_roots_impl(void) {
    return g_native_request_scope_released_roots;
}

size_t native_runtime_request_scope_direct_array_consumptions_impl(void) {
    return g_native_request_scope_direct_array_consumptions;
}

size_t native_runtime_request_scope_destroyed_boxed_impl(void) {
    return g_native_request_scope_destroyed_boxed;
}

size_t native_runtime_request_scope_destroyed_arrays_impl(void) {
    return g_native_request_scope_destroyed_arrays;
}

size_t native_runtime_request_scope_destroyed_objects_impl(void) {
    return g_native_request_scope_destroyed_objects;
}

size_t native_runtime_request_scope_promoted_boxed_impl(void) {
    return g_native_request_scope_promoted_boxed;
}

size_t native_runtime_request_scope_escaped_arrays_impl(void) {
    return g_native_request_scope_escaped_arrays;
}

size_t native_runtime_request_scope_escaped_objects_impl(void) {
    return g_native_request_scope_escaped_objects;
}

size_t native_runtime_request_scope_recycled_arrays_impl(void) {
    return g_native_request_scope_recycled_arrays;
}

size_t native_runtime_request_scope_recycled_objects_impl(void) {
    return g_native_request_scope_recycled_objects;
}

size_t native_runtime_request_scope_reused_arrays_impl(void) {
    return g_native_request_scope_reused_arrays;
}

size_t native_runtime_request_scope_reused_objects_impl(void) {
    return g_native_request_scope_reused_objects;
}

size_t native_runtime_live_async_errors_impl(void) {
    std::lock_guard<std::mutex> const guard(native_async_errors_lock());
    return native_async_errors().size();
}

size_t native_runtime_live_interfaces_impl(void) {
    return native_interfaces().size();
}

size_t native_runtime_live_dynamic_arrays_impl(void) {
    return native_dynamic_array_handles().size();
}

size_t native_runtime_live_dynamic_objects_impl(void) {
    return native_dynamic_object_handles().size();
}

size_t native_runtime_live_boxed_objects_impl(void) {
    std::lock_guard<std::mutex> const guard(native_boxed_objects_mutex());
    return native_boxed_objects().size();
}

size_t native_runtime_live_iterators_impl(void) {
    return native_iterators().size();
}

int64_t native_box_any_value_bits_impl(int64_t bits) {
    uint64_t const raw = (uint64_t)bits;
    // A direct HTTP response is a borrowed capability, not a VJ value. The
    // Response -> any boundary must preserve its raw tagged handle while the
    // current integrated callback owns the matching sink. Without this guard,
    // the generic struct boxer stamps the capability as a boxed integer and
    // the response terminal falls back to cloning a transport pointer as a
    // heap object.
    if (vj_net_http_direct_response_capability_active(bits)) {
        return bits;
    }
    for (VjNativeInterface const* interface_value : native_interfaces()) {
        uintptr_t const interface_pointer = (uintptr_t)interface_value;
        if (interface_pointer == (uintptr_t)raw ||
            interface_pointer == (uintptr_t)(raw & VJ_PAYLOAD_MASK)) {
            // Native interface wrappers are already stable opaque pointers.
            // Preserve them across an any boundary instead of re-tagging them
            // as integers, which would corrupt the wrapper on unboxing.
            native_interface_retain(const_cast<VjNativeInterface*>(interface_value));
            return bits;
        }
    }
    // Classify legacy dynamic handles once.  The old path queried the array
    // and object registries independently in each branch, which could take
    // the global registry mutex twice for every typed array crossing an `any`
    // boundary.
    NativeDynamicHandleKind const dynamic_kind = native_dynamic_handle_kind(bits);
    if ((raw & VJ_QNAN_TAG_MASK) == VJ_QNAN) {
        uint64_t const tag = (raw & VJ_TAG_MASK) >> VJ_TAG_SHIFT;
        if (tag == VJ_TAG_INT) {
            uint64_t const payload = raw & VJ_PAYLOAD_MASK;
            if (dynamic_kind == NativeDynamicHandleKind::array) {
                return (int64_t)(VJ_QNAN | ((uint64_t)VJ_TAG_INT << VJ_TAG_SHIFT) | payload);
            }
            if (dynamic_kind == NativeDynamicHandleKind::object) {
                return (int64_t)(VJ_QNAN | ((uint64_t)VJ_TAG_OBJECT << VJ_TAG_SHIFT) | payload);
            }
            const int object_type = native_boxed_object_type_for_payload((uintptr_t)payload);
            if (object_type >= 0) {
                uint64_t object_tag = (uint64_t)VJ_TAG_OBJECT;
                if (object_type == VJ_OBJ_ARRAY) {
                    object_tag = (uint64_t)VJ_TAG_ARRAY;
                } else if (object_type == VJ_OBJ_STRING) {
                    object_tag = (uint64_t)VJ_TAG_STRING;
                } else if (object_type == VJ_OBJ_INT64) {
                    object_tag = (uint64_t)VJ_TAG_INT;
                }
                return (int64_t)(VJ_QNAN | (object_tag << VJ_TAG_SHIFT) | payload);
            }
        }
        return bits;
    }

    uint64_t const payload = raw & VJ_PAYLOAD_MASK;
    if (dynamic_kind == NativeDynamicHandleKind::array) {
        // Legacy VjDynArray handles are not VjArray boxed objects. Keep their
        // integer tag so native JSON conversion routes them through arr_ptr()
        // instead of interpreting the legacy layout as VjArray.
        return (int64_t)(VJ_QNAN | ((uint64_t)VJ_TAG_INT << VJ_TAG_SHIFT) | payload);
    }
    if (dynamic_kind == NativeDynamicHandleKind::object) {
        return (int64_t)(VJ_QNAN | ((uint64_t)VJ_TAG_OBJECT << VJ_TAG_SHIFT) | payload);
    }

    // VJ object/array/string values use boxed heap objects rather than the
    // legacy raw dynamic-handle registries above. Preserve their concrete tag
    // when a typed value crosses an `any` boundary; otherwise a boxed array
    // pointer is indistinguishable from an integer payload during JSON
    // conversion and clone/merge ownership is lost.
    const int object_type = native_boxed_object_type_for_payload((uintptr_t)raw);
    if (object_type >= 0) {
        uint64_t object_tag = (uint64_t)VJ_TAG_OBJECT;
        if (object_type == VJ_OBJ_ARRAY) {
            object_tag = (uint64_t)VJ_TAG_ARRAY;
        } else if (object_type == VJ_OBJ_STRING) {
            object_tag = (uint64_t)VJ_TAG_STRING;
        } else if (object_type == VJ_OBJ_INT64) {
            object_tag = (uint64_t)VJ_TAG_INT;
        }
        return (int64_t)(VJ_QNAN | (object_tag << VJ_TAG_SHIFT) | payload);
    }

    // First-class native functions and closure environments can cross an
    // `any` boundary as raw pointers. Preserve their callable identity after
    // registered dynamic handles have been classified; otherwise an object or
    // array handle can be mistaken for a callable by address inspection.
    if (native_callable_bits_acceptable(bits)) {
        uint64_t const tag = native_closure_env_is(native_pointer_from_bits<void>((uintptr_t)raw))
                                 ? (uint64_t)VJ_TAG_CLOSURE
                                 : (uint64_t)VJ_TAG_FUNCTION;
        return (int64_t)(VJ_QNAN | (tag << VJ_TAG_SHIFT) | payload);
    }

    return (int64_t)(VJ_QNAN | ((uint64_t)VJ_TAG_INT << VJ_TAG_SHIFT) | payload);
}

VjAsyncOwnership native_async_ownership_impl(void) {
    VjAsyncOwnership ownership = {};
    ownership.retain_value = native_async_retain_value;
    ownership.release_value = native_async_release_value;
    ownership.retain_error = native_async_retain_error;
    ownership.release_error = native_async_release_error;
    return ownership;
}

VjNativeAsyncError* native_async_error_create_impl(uint64_t value_bits) {
    VjNativeAsyncError* error = new (std::nothrow) VjNativeAsyncError{};
    if (!error) return nullptr;
    error->value_bits = value_bits;
    error->refs = 1;
    native_async_retain_value(value_bits, nullptr);
    {
        std::lock_guard<std::mutex> const guard(native_async_errors_lock());
        native_async_errors().push_back(error);
    }
    return error;
}

void native_async_error_release_impl(VjNativeAsyncError* error) {
    native_async_release_error(error, nullptr);
}

VjAsyncTaskArgOwnership native_async_task_arg_ownership_impl(void) {
    VjAsyncTaskArgOwnership ownership = {};
    ownership.retain = native_async_retain_task_arg;
    ownership.release = native_async_release_task_arg;
    return ownership;
}

size_t native_runtime_live_task_handles_impl(void) {
    return native_task_live_handles_impl();
}

void native_track_returned_value_impl(int64_t value_bits) {
    native_track_returned_value(value_bits);
}

int64_t native_track_returned_aggregate_impl(int64_t value_bits) {
    return native_track_returned_aggregate(value_bits);
}

bool native_argument_scope_request_active_impl() {
    return !g_native_request_scope_frames.empty();
}

void native_argument_scope_begin_impl(const int64_t* values, int64_t count) {
    if (!values || count <= 0) return;
    // The request nursery already owns every synchronous aggregate created in
    // the current request. Registering the same arguments in the process-wide
    // argument-root vector only adds locking and duplicate membership checks;
    // persistent and async values retain their own escape roots.
    if (!g_native_request_scope_frames.empty()) return;
    for (int64_t i = 0; i < count; ++i) {
        native_retain_argument_value(values[i]);
    }
}

void native_argument_scope_end_impl(const int64_t* values, int64_t count) {
    if (!values || count <= 0) return;
    if (!g_native_request_scope_frames.empty()) return;
    for (int64_t i = count; i > 0; --i) {
        native_release_argument_value(values[i - 1]);
    }
}

bool native_request_scope_begin_impl(void) {
    native_runtime_register_feedback_provider();
    if (const auto* const host = native_net_host_backend_impl();
        host && host->set_value_ownership_provider) {
        host->set_value_ownership_provider(&native_request_scope_owns_aggregate);
    }
    native_request_scope_begin();
    return true;
}

bool native_request_scope_end_impl(void) {
    native_request_scope_end();
    return true;
}

bool native_middleware_continuation_begin_impl(void) {
    g_native_middleware_continuation_frames.push_back({});
    return true;
}

bool native_middleware_next_impl(void) {
    if (g_native_middleware_continuation_frames.empty()) return false;
    g_native_middleware_continuation_frames.back().called = true;
    return true;
}

bool native_middleware_continuation_was_called_impl(void) {
    return !g_native_middleware_continuation_frames.empty() &&
           g_native_middleware_continuation_frames.back().called;
}

bool native_middleware_continuation_end_impl(void) {
    if (g_native_middleware_continuation_frames.empty()) return false;
    g_native_middleware_continuation_frames.pop_back();
    return true;
}

bool native_middleware_error_continuation_begin_impl(int64_t server_id, int64_t conn_id) {
    g_native_middleware_error_continuation_frames.push_back({server_id, conn_id});
    return true;
}

int64_t native_middleware_error_continuation_server_id_impl(void) {
    if (g_native_middleware_error_continuation_frames.empty()) return -1;
    return g_native_middleware_error_continuation_frames.back().server_id;
}

int64_t native_middleware_error_continuation_conn_id_impl(void) {
    if (g_native_middleware_error_continuation_frames.empty()) return -1;
    return g_native_middleware_error_continuation_frames.back().conn_id;
}

bool native_middleware_error_continuation_end_impl(void) {
    if (g_native_middleware_error_continuation_frames.empty()) return false;
    g_native_middleware_error_continuation_frames.pop_back();
    return true;
}

void native_runtime_release_returned_value_impl(int64_t value_bits) {
    NativeDynamicValueOwnership ownership{};
    bool found = false;
    {
        std::lock_guard<std::mutex> const guard(native_returned_value_roots_lock());
        for (size_t i = native_returned_value_roots().size(); i > 0; --i) {
            NativeReturnedValueRoot const& root = native_returned_value_roots()[i - 1];
            if (root.value_bits != value_bits) continue;
            ownership = root.ownership;
            native_returned_value_roots().erase(
                native_returned_value_roots().begin() +
                static_cast<std::vector<NativeReturnedValueRoot>::difference_type>(i - 1));
            found = true;
            break;
        }
    }
    if (!found) return;
    native_release_json_dynamic_value(&ownership);
    native_cleanup_if_no_async_roots();
}

void native_interface_release_impl(void* interface_value) {
    if (!interface_value) return;
    VjNativeInterface** link = native_interfaces().data();
    VjNativeInterface* const* end = link + native_interfaces().size();
    for (; link < end; ++link) {
        if (*link != interface_value) continue;
        VjNativeInterface* owned = *link;
        if (owned->refs > 1) {
            --owned->refs;
            std::lock_guard<std::mutex> const guard(native_stored_value_roots_lock());
            if (g_native_interface_value_roots > 0) --g_native_interface_value_roots;
            return;
        }
        *link = native_interfaces().back();
        native_interfaces().pop_back();
        native_destroy_interface(owned);
        if (native_interfaces().empty()) native_cleanup_if_no_async_roots();
        return;
    }
}

void native_introspection_frame_enter_impl(const char* function_name, int64_t capture_count,
                                         const int64_t* capture_values) {
    VjNativeIntrospectionFrame frame{};
    frame.name = function_name ? function_name : "";
    if (vj_function_profile_enabled()) {
        const VjFunctionInfo* descriptor = vj_function_find_runtime_name(frame.name);
        if (descriptor) {
            frame.module_name = descriptor->source_file && descriptor->source_file[0] != '\0'
                                    ? descriptor->source_file
                                    : (descriptor->module_name ? descriptor->module_name : "");
            frame.profile_function_id = descriptor->id;
            frame.profile_start_time_ns = vj_function_profile_enter(descriptor->id);
        }
    }
    if (capture_count > 0 && capture_values) {
        frame.captures.assign(capture_values, capture_values + capture_count);
    }
    native_feedback_trace_event("enter", frame);
    g_native_introspection_frames.push_back(std::move(frame));
}

void native_introspection_frame_leave_impl(void) {
    if (!g_native_introspection_frames.empty()) {
        VjNativeIntrospectionFrame const& frame = g_native_introspection_frames.back();
        native_feedback_trace_event("leave", frame);
        vj_function_profile_leave(frame.profile_function_id, frame.profile_start_time_ns);
        g_native_introspection_frames.pop_back();
    }
}

void native_introspection_local_store_impl(const char* local_name, int64_t value_bits) {
    if (g_native_introspection_frames.empty() || !local_name || local_name[0] == '\0') return;
    g_native_introspection_frames.back().locals[local_name] = value_bits;
}

void native_try_push_impl(void* jump_buffer) {
    VjNativeJumpFrame* frame = new (std::nothrow) VjNativeJumpFrame{};
    if (!frame) {
        fputs("Runtime error: failed to allocate native exception frame\n", stderr);
        std::_Exit(1);
    }
    frame->jump_buffer = jump_buffer;
    frame->previous = g_native_jump_frame;
    frame->introspection_frame_depth = g_native_introspection_frames.size();
    frame->closure_cell_scope_mark = vj_closure_cell_scope_mark();
    g_native_jump_frame = frame;
}

void native_try_pop_impl(void) {
    if (!g_native_jump_frame) return;
    VjNativeJumpFrame* frame = g_native_jump_frame;
    g_native_jump_frame = frame->previous;
    delete frame;
}

int64_t native_exception_value_impl(void) {
    return g_native_exception_array;
}

void native_clear_exception_impl(void) {
    native_clear_exception_value();
}

void native_mark_exception_impl(void) {
    g_native_pending_rethrow = true;
    g_native_pending_frame_popped = false;
}

void native_mark_rethrow_after_pop_impl(void) {
    g_native_pending_rethrow = true;
    g_native_pending_frame_popped = true;
}

void native_throw_typed_impl(int64_t value_bits, int64_t type_hint) {
    // A new throw from a finally body replaces the exception that caused the
    // finally to run. Do not let the old pending-rethrow marker fire after the
    // new exception has already transferred control to an outer frame.
    g_native_pending_rethrow = false;
    g_native_pending_frame_popped = false;
    if (type_hint == VJ_NATIVE_THROW_HINT_EXCEPTION_ARRAY) {
        // The landing-pad value may have crossed an `any` boundary and been
        // preserved as a tagged integer carrying the legacy array handle.
        // This hint comes only from compiler-generated exception rethrows, so
        // it is safe to normalize that known handle back to its raw form.
        g_native_exception_array = native_unwrap_handle_bits(value_bits);
        if (!g_native_exception_array) g_native_exception_array = value_bits;
        if (!g_native_exception_ownership.runtime_root) {
            native_retain_stored_json_dynamic_value(
                native_unpack_value_bits(g_native_exception_array),
                &g_native_exception_ownership, false, true);
        }
        if (g_native_jump_frame) {
            vj_closure_cell_scope_restore(g_native_jump_frame->closure_cell_scope_mark);
            native_introspection_frames_restore(g_native_jump_frame->introspection_frame_depth);
            // The C ABI exception landing pad is implemented with setjmp/longjmp.
            // NOLINTNEXTLINE(cert-err52-cpp)
            longjmp(*(jmp_buf*)g_native_jump_frame->jump_buffer, 1);
        }
        fputs("Runtime error: uncaught exception\n", stderr);
        std::_Exit(1);
    }
    VjValue const value = native_unpack_value_bits(value_bits);
    uint32_t const type_id = native_exception_type_id(value, value_bits, type_hint);
    native_release_json_dynamic_value(&g_native_exception_ownership);
    g_native_exception_array = 0;
    int64_t const array = vj_array_new_sized(4);
    if (array) {
        vj_array_set(array, 0, native_pack_value_bits(vj_value_int((int64_t)type_id)));
        vj_array_set(array, 1, value_bits);
        vj_array_set(array, 2, native_pack_value_bits(vj_value_null()));
        vj_array_set(array, 3, value_bits);
        g_native_exception_array = array;
        native_retain_stored_json_dynamic_value(
            native_unpack_value_bits(array), &g_native_exception_ownership, false, true);
    }
    if (g_native_jump_frame) {
        vj_closure_cell_scope_restore(g_native_jump_frame->closure_cell_scope_mark);
        native_introspection_frames_restore(g_native_jump_frame->introspection_frame_depth);
        // The C ABI exception landing pad is implemented with setjmp/longjmp.
        // NOLINTNEXTLINE(cert-err52-cpp)
        longjmp(*(jmp_buf*)g_native_jump_frame->jump_buffer, 1);
    }
    if (vj_is_string(value)) {
        VjString const* message = vj_as_string(value);
        if (message && message->length > 0) {
            fprintf(stderr, "Runtime error: uncaught exception: %.*s\n",
                    (int)message->length, message->chars);
            std::_Exit(1);
        }
    }
    fputs("Runtime error: uncaught exception\n", stderr);
    std::_Exit(1);
}

void native_throw_fs_error_impl(int64_t error_object_handle, const VjNativeString* message) {
    g_native_pending_rethrow = false;
    g_native_pending_frame_popped = false;
    native_release_json_dynamic_value(&g_native_exception_ownership);
    g_native_exception_array = 0;
    int64_t const array = vj_array_new_sized(4);
    if (array) {
        int64_t const message_bits = vj_box_string_value(message);
        VjDynArray const* exception_storage = arr_ptr(array);
        if (!exception_storage) std::_Exit(1);
        exception_storage->data[0] = native_pack_value_bits(vj_value_int(VJ_EXCEPTION_IO_ERROR));
        exception_storage->data[1] = message_bits;
        exception_storage->data[2] = native_pack_value_bits(vj_value_null());
        // Preserve the object tag so a landing-pad value remains an object
        // when it crosses the native `any` boundary. obj_ptr() unwraps this
        // tag back to the registered opaque handle for field access.
        const int64_t tagged_object = (int64_t)(VJ_QNAN |
            ((uint64_t)VJ_TAG_OBJECT << VJ_TAG_SHIFT) |
            ((uint64_t)error_object_handle & VJ_PAYLOAD_MASK));
        exception_storage->data[3] = tagged_object;
        g_native_exception_array = array;
        native_retain_stored_json_dynamic_value(
            native_unpack_value_bits(array), &g_native_exception_ownership, false, true);
    }
    if (g_native_jump_frame) {
        vj_closure_cell_scope_restore(g_native_jump_frame->closure_cell_scope_mark);
        native_introspection_frames_restore(g_native_jump_frame->introspection_frame_depth);
        // The C ABI exception landing pad is implemented with setjmp/longjmp.
        // NOLINTNEXTLINE(cert-err52-cpp)
        longjmp(*(jmp_buf*)g_native_jump_frame->jump_buffer, 1);
    }
    fputs("Runtime error: uncaught filesystem exception\n", stderr);
    std::_Exit(1);
}

void native_throw_db_error_impl(int64_t error_object_handle, const VjNativeString* message) {
    g_native_pending_rethrow = false;
    g_native_pending_frame_popped = false;
    native_release_json_dynamic_value(&g_native_exception_ownership);
    g_native_exception_array = 0;
    int64_t const array = vj_array_new_sized(4);
    if (array) {
        int64_t const message_bits = vj_box_string_value(message);
        VjDynArray const* exception_storage = arr_ptr(array);
        if (!exception_storage) std::_Exit(1);
        exception_storage->data[0] = native_pack_value_bits(vj_value_int(VJ_EXCEPTION_IO_ERROR));
        exception_storage->data[1] = message_bits;
        exception_storage->data[2] = native_pack_value_bits(vj_value_null());
        const int64_t tagged_object = (int64_t)(VJ_QNAN |
            ((uint64_t)VJ_TAG_OBJECT << VJ_TAG_SHIFT) |
            ((uint64_t)error_object_handle & VJ_PAYLOAD_MASK));
        exception_storage->data[3] = tagged_object;
        g_native_exception_array = array;
        native_retain_stored_json_dynamic_value(
            native_unpack_value_bits(array), &g_native_exception_ownership, false, true);
    }
    if (g_native_jump_frame) {
        vj_closure_cell_scope_restore(g_native_jump_frame->closure_cell_scope_mark);
        native_introspection_frames_restore(g_native_jump_frame->introspection_frame_depth);
        // The C ABI exception landing pad is implemented with setjmp/longjmp.
        // NOLINTNEXTLINE(cert-err52-cpp)
        longjmp(*(jmp_buf*)g_native_jump_frame->jump_buffer, 1);
    }
    fputs("Runtime error: uncaught database exception\n", stderr);
    std::_Exit(1);
}

void native_throw_net_error_impl(int64_t error_object_handle, const VjNativeString* message) {
    g_native_pending_rethrow = false;
    g_native_pending_frame_popped = false;
    native_release_json_dynamic_value(&g_native_exception_ownership);
    g_native_exception_array = 0;
    int64_t const array = vj_array_new_sized(4);
    if (array) {
        int64_t const message_bits = vj_box_string_value(message);
        VjDynArray const* exception_storage = arr_ptr(array);
        if (!exception_storage) std::_Exit(1);
        exception_storage->data[0] = native_pack_value_bits(vj_value_int(VJ_EXCEPTION_IO_ERROR));
        exception_storage->data[1] = message_bits;
        exception_storage->data[2] = native_pack_value_bits(vj_value_null());
        const int64_t tagged_object = (int64_t)(VJ_QNAN |
            ((uint64_t)VJ_TAG_OBJECT << VJ_TAG_SHIFT) |
            ((uint64_t)error_object_handle & VJ_PAYLOAD_MASK));
        exception_storage->data[3] = tagged_object;
        g_native_exception_array = array;
        native_retain_stored_json_dynamic_value(
            native_unpack_value_bits(array), &g_native_exception_ownership, false, true);
    }
    if (g_native_jump_frame) {
        vj_closure_cell_scope_restore(g_native_jump_frame->closure_cell_scope_mark);
        native_introspection_frames_restore(g_native_jump_frame->introspection_frame_depth);
        // NOLINTNEXTLINE(cert-err52-cpp)
        longjmp(*(jmp_buf*)g_native_jump_frame->jump_buffer, 1);
    }
    fputs("Runtime error: uncaught network exception\n", stderr);
    std::_Exit(1);
}

void native_throw_impl(int64_t value_bits) {
    native_throw_typed_impl(value_bits, VJ_NATIVE_THROW_HINT_DYNAMIC);
}

void native_rethrow_pending_impl(void) {
    if (!g_native_pending_rethrow) return;
    bool const frame_popped = g_native_pending_frame_popped;
    g_native_pending_rethrow = false;
    g_native_pending_frame_popped = false;
    if (!frame_popped) native_try_pop_impl();
    native_throw_typed_impl(g_native_exception_array, VJ_NATIVE_THROW_HINT_EXCEPTION_ARRAY);
}

VjFuture* native_promise_task_future_impl(uint64_t handle) {
    return native_task_future_impl(handle);
}

void native_register_linked_introspection_metadata_impl(void) {
    native_register_linked_introspection_metadata();
}

int64_t native_reflect_error_impl(const char* code, const char* message) {
    return native_reflect_error(code, message);
}

const char* native_reflect_definition_module_impl(void) {
    return native_reflect_definition_module();
}

bool native_reflect_object_matches_impl(int64_t receiver_bits, uint32_t type_id,
                                        uint32_t field_index) {
    VjDynObject* const object = obj_ptr(receiver_bits);
    return object && object->type_id == type_id && field_index < object->field_count;
}

bool native_reflect_assignable_impl(int64_t value_bits, uint32_t type_id) {
    const VjTypeInfo* target = vj_type_get(type_id);
    const VjTypeInfo* source = native_reflect_type(value_bits);
    return target && source && vj_type_assignable(target, source);
}

int64_t native_reflect_box_bool_impl(bool value) {
    return native_box_bool(value);
}

const VjTypeInfo* native_reflect_type_info_impl(uint32_t type_id) {
    return vj_type_get(type_id);
}

const VjTypeInfo* native_reflect_value_type_info_impl(int64_t value_bits) {
    return native_reflect_type(value_bits);
}

int64_t native_reflect_frame_count_runtime_impl(void) {
    if (!native_reflect_frames_available()) return 0;
    return static_cast<int64_t>(native_reflect_visible_frame_count());
}

int64_t native_reflect_frame_function_id_runtime_impl(int64_t depth) {
    return static_cast<int64_t>(native_reflect_frame_function_id_at(depth));
}

const char* native_reflect_frame_name_runtime_impl(int64_t depth) {
    if (!native_reflect_frames_available()) return "";
    const char* const name = native_reflect_frame_name_at(depth);
    return name ? name : "";
}

const char* native_reflect_frame_source_file_runtime_impl(int64_t depth) {
    if (!native_reflect_frames_available()) return "";
    const uint32_t function_id = native_reflect_frame_function_id_at(depth);
    return function_id ? vj_introspection_function_source_file(function_id) : "";
}

int64_t native_reflect_frame_local_count_runtime_impl(int64_t depth) {
    uint32_t const function_id = native_reflect_frame_function_id_at(depth);
    return function_id ? static_cast<int64_t>(vj_introspection_function_debug_local_count(function_id)) : 0;
}

const char* native_reflect_frame_local_name_runtime_impl(int64_t depth, int64_t index) {
    if (index < 0) return "";
    uint32_t const function_id = native_reflect_frame_function_id_at(depth);
    const VjFunctionDebugLocalInfo* local = function_id
        ? vj_introspection_function_debug_local(function_id, static_cast<size_t>(index)) : nullptr;
    return local && local->name ? local->name : "";
}

int64_t native_reflect_frame_local_value_runtime_impl(int64_t depth, int64_t index) {
    if (depth < 0 || index < 0) return 0;
    size_t visible = 0;
    for (size_t cursor = g_native_introspection_frames.size(); cursor > 0; --cursor) {
        const VjNativeIntrospectionFrame& frame = g_native_introspection_frames[cursor - 1];
        if (frame.name && strncmp(frame.name, "stdlib/std/reflect.vj::", 23) == 0) continue;
        if (visible++ != static_cast<size_t>(depth)) continue;
        uint32_t const function_id = vj_introspection_function_by_runtime_name(frame.name);
        const VjFunctionDebugLocalInfo* local = function_id
            ? vj_introspection_function_debug_local(function_id, static_cast<size_t>(index))
            : nullptr;
        if (!local || !local->name) return 0;
        auto const found = frame.locals.find(local->name);
        return found == frame.locals.end() ? 0 : vj_value_int(found->second).bits;
    }
    return 0;
}

int64_t native_reflect_frame_capture_count_runtime_impl(int64_t depth) {
    uint32_t const function_id = native_reflect_frame_function_id_at(depth);
    return function_id ? static_cast<int64_t>(vj_introspection_function_capture_count(function_id)) : 0;
}

const char* native_reflect_frame_capture_name_runtime_impl(int64_t depth, int64_t index) {
    if (index < 0) return "";
    uint32_t const function_id = native_reflect_frame_function_id_at(depth);
    const VjFunctionCaptureInfo* capture = function_id
        ? vj_introspection_function_capture(function_id, static_cast<size_t>(index)) : nullptr;
    return capture && capture->name ? capture->name : "";
}

int64_t native_reflect_frame_capture_value_runtime_impl(int64_t depth, int64_t index) {
    if (depth < 0 || index < 0) return 0;
    size_t visible = 0;
    for (size_t cursor = g_native_introspection_frames.size(); cursor > 0; --cursor) {
        const VjNativeIntrospectionFrame& frame = g_native_introspection_frames[cursor - 1];
        if (frame.name && strncmp(frame.name, "stdlib/std/reflect.vj::", 23) == 0) continue;
        if (visible++ != static_cast<size_t>(depth)) continue;
        int64_t const value = static_cast<size_t>(index) < frame.captures.size()
                                  ? frame.captures[index]
                                  : 0;
        return vj_value_int(value).bits;
    }
    return 0;
}

void* native_reflect_callable_target_runtime_impl(int64_t callable_bits) {
    return native_callable_bits_to_target(callable_bits);
}

const VjFunctionInfo* native_reflect_public_function_runtime_impl(void* callable) {
    return native_reflect_public_function(callable);
}

int64_t native_reflect_prepare_call_runtime_impl(int64_t callable_bits,
                                                 const int64_t* input_args,
                                                 int64_t input_count,
                                                 int64_t** output_args,
                                                 int64_t* output_count,
                                                 const VjFunctionInfo* descriptor_override) {
    return native_reflect_prepare_call(callable_bits, input_args, input_count,
                                        output_args, output_count, descriptor_override);
}

int64_t native_reflect_invoke_runtime_impl(void* callable, int64_t arg_count,
                                           const int64_t* args, bool* threw,
                                           int64_t* cause_bits) {
    return native_reflect_invoke(callable, arg_count, args, threw, cause_bits);
}

int64_t native_reflect_invocation_error_runtime_impl(const char* message, int64_t cause_bits,
                                                     uint32_t function_id) {
    return native_reflect_invocation_error(message, cause_bits, function_id);
}

int64_t native_reflect_box_interface_result_runtime_impl(void* callable, int64_t result) {
    return native_box_interface_dispatch_result(callable, result);
}

void* native_reflect_lookup_dispatch_symbol_runtime_impl(const char* name) {
    return native_lookup_dispatch_symbol(name);
}

int64_t native_reflect_box_descriptor_result_runtime_impl(const VjFunctionInfo* function,
                                                          int64_t result) {
    return native_box_reflect_descriptor_result(function, result);
}

const char* native_reflect_value_type_name_runtime_impl(int64_t value_bits) {
    return native_vj_value_type_name(native_unpack_value_bits(value_bits));
}

const char* native_reflect_value_category_runtime_impl(int64_t value_bits) {
    if (vj_js_promise_unbox_value_bits(static_cast<uint64_t>(value_bits)) > 0) {
        return "promise";
    }
    if (arr_ptr(value_bits) || (vj_is_int(native_unpack_value_bits(value_bits)) &&
                                arr_ptr(vj_as_int(native_unpack_value_bits(value_bits))))) {
        return "array";
    }
    return native_reflect_value_type_name_runtime_impl(value_bits);
}

bool native_reflect_construct_source_valid_impl(int64_t values_bits) {
    VjValue const source_value = native_unpack_value_bits(static_cast<uint64_t>(values_bits));
    return obj_ptr(values_bits) || vj_is_json(source_value);
}

int64_t native_reflect_construct_new_object_impl(int64_t field_count, int64_t type_id) {
    return vj_rt_object_new_typed(field_count, type_id);
}

void native_reflect_construct_set_field_name_impl(int64_t object, int64_t index,
                                                  const char* name) {
    vj_rt_object_set_field_name(object, index, name);
}

bool native_reflect_construct_source_field_impl(int64_t source_bits, const char* name,
                                                int64_t* out_value_bits) {
    return native_reflect_source_field(source_bits, name, out_value_bits);
}

bool native_reflect_construct_field_assignable_impl(int64_t value_bits, uint32_t type_id) {
    return vj_introspection_is_assignable(native_unpack_value_bits(
                                               static_cast<uint64_t>(value_bits)), type_id);
}

void native_reflect_construct_set_field_impl(int64_t object, int64_t index, int64_t value_bits) {
    vj_rt_object_set_field(object, index, value_bits);
}

int64_t native_reflect_construct_track_object_impl(int64_t object) {
    int64_t const tagged = static_cast<int64_t>(VJ_QNAN |
        ((uint64_t)VJ_TAG_OBJECT << VJ_TAG_SHIFT) |
        ((uint64_t)object & VJ_PAYLOAD_MASK));
    return native_track_returned_aggregate(tagged);
}

int64_t native_promise_from_task_handle_impl(uint64_t handle) {
    return static_cast<int64_t>(vj_js_promise_box_handle(
        native_promise_from_task_handle(handle)));
}

uint64_t native_promise_reject_reason_bits_impl(uint64_t error_bits) {
    return native_promise_reject_reason_bits(error_bits);
}

void native_promise_ensure_host_impl(void) {
    native_promise_ensure_host();
}

int64_t native_promise_handle_from_bits_impl(int64_t bits) {
    return native_promise_handle_from_bits(bits);
}

uint64_t native_promise_callback_bits_impl(int64_t callable_bits) {
    if (callable_bits == 0 || !native_callable_bits_acceptable(callable_bits)) return 0;
    void* const target = native_callable_bits_to_target(callable_bits);
    if (target) vj_closure_retain(target);
    return static_cast<uint64_t>(callable_bits);
}

}  // namespace vj::runtime

extern "C" size_t vj_native_runtime_live_stored_roots(void) {
    std::lock_guard<std::mutex> const guard(native_stored_value_roots_lock());
    return g_native_stored_value_roots;
}

extern "C" bool vj_native_global_store(int64_t* slot, int64_t value_bits) {
    return vj::runtime::native_global_store_impl(slot, value_bits);
}

extern "C" size_t vj_native_runtime_request_scope_end_calls(void) {
    return vj::runtime::native_runtime_request_scope_end_calls_impl();
}

extern "C" size_t vj_native_runtime_request_scope_released_roots(void) {
    return vj::runtime::native_runtime_request_scope_released_roots_impl();
}

extern "C" size_t vj_native_runtime_request_scope_destroyed_boxed(void) {
    return vj::runtime::native_runtime_request_scope_destroyed_boxed_impl();
}

extern "C" size_t vj_native_runtime_request_scope_destroyed_arrays(void) {
    return vj::runtime::native_runtime_request_scope_destroyed_arrays_impl();
}

extern "C" size_t vj_native_runtime_request_scope_destroyed_objects(void) {
    return vj::runtime::native_runtime_request_scope_destroyed_objects_impl();
}

extern "C" size_t vj_native_runtime_request_scope_promoted_boxed(void) {
    return vj::runtime::native_runtime_request_scope_promoted_boxed_impl();
}

extern "C" size_t vj_native_runtime_request_scope_escaped_arrays(void) {
    return vj::runtime::native_runtime_request_scope_escaped_arrays_impl();
}

extern "C" size_t vj_native_runtime_request_scope_escaped_objects(void) {
    return vj::runtime::native_runtime_request_scope_escaped_objects_impl();
}

extern "C" size_t vj_native_runtime_request_scope_recycled_arrays(void) {
    return vj::runtime::native_runtime_request_scope_recycled_arrays_impl();
}

extern "C" size_t vj_native_runtime_request_scope_recycled_objects(void) {
    return vj::runtime::native_runtime_request_scope_recycled_objects_impl();
}

extern "C" size_t vj_native_runtime_request_scope_reused_arrays(void) {
    return vj::runtime::native_runtime_request_scope_reused_arrays_impl();
}

extern "C" size_t vj_native_runtime_request_scope_reused_objects(void) {
    return vj::runtime::native_runtime_request_scope_reused_objects_impl();
}

extern "C" size_t vj_native_runtime_request_scope_direct_array_consumptions(void) {
    return vj::runtime::native_runtime_request_scope_direct_array_consumptions_impl();
}
