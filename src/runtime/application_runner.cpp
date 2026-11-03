#include "vj/application_runner.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits.h>
#include <string>
#include <unordered_set>
#include <vector>

#include "vj/bytecode.hpp"
#include "vj/event_loop.hpp"
#include "vj/gc_diagnostics.hpp"
#include "vj/js_promise.hpp"
#include "vj/platform.hpp"
#include "vj/runtime/metadata_registry_impl.hpp"
#include "vj/runtime_feedback.hpp"
#include "vj/runtime/js_promise_impl.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/runtime/vj_native_json_impl.hpp"
#include "vj/runtime/vj_native_net_impl.hpp"
#include "vj/runtime_shutdown.hpp"
#include "vj/startup_image.hpp"
#include "vj/startup_state.hpp"
#include "vj/startup_state_impl.hpp"
#include "vj/types.hpp"
#include "vj/value_gc_impl.hpp"
#include "vj/vm.hpp"
#include "vm/vm_context_internal.hpp"
#include "vm/vm_call_value_internal.hpp"
#include "vj/vm_task_impl.hpp"
#include "vj/utils/platform_impl.hpp"
#include "vm/vm_stdlib.hpp"

namespace {

using Clock = std::chrono::steady_clock;

bool artifact_stdlib_capabilities(const BCModule* module, uint64_t* out) {
    if (!module || !out || !module->artifact_manifest ||
        module->artifact_manifest_size == 0) {
        return false;
    }
    const std::string manifest(reinterpret_cast<const char*>(module->artifact_manifest),
                               module->artifact_manifest_size);
    constexpr const char* prefix = "stdlib-capabilities\t";
    const size_t start = manifest.find(prefix);
    if (start == std::string::npos) return false;
    const size_t value_start = start + std::strlen(prefix);
    const size_t value_end = manifest.find('\n', value_start);
    const std::string value = manifest.substr(
        value_start, value_end == std::string::npos
            ? std::string::npos : value_end - value_start);
    if (value.empty() || value.size() > 16) return false;
    char* end = nullptr;
    const unsigned long long parsed = std::strtoull(value.c_str(), &end, 16);
    if (!end || *end != '\0' || parsed == 0) return false;
    *out = static_cast<uint64_t>(parsed);
    return true;
}

bool environment_stdlib_capabilities(uint64_t* out) {
    if (!out) return false;
    const char* value = std::getenv("VJ_STDLIB_CAPABILITIES");
    if (!value || value[0] == '\0') return false;
    char* end = nullptr;
    const unsigned long long parsed = std::strtoull(value, &end, 0);
    if (!end || *end != '\0' || parsed == 0) return false;
    *out = static_cast<uint64_t>(parsed);
    return true;
}

constexpr uint32_t kFeedbackCacheMagic = 0x564A4642; // "VJFB"
// Feedback describes optimizer assumptions, not only program observations.
// Bump this format identity whenever feedback consumers, shape lowering, or
// deoptimization recovery semantics change; retaining an older sidecar would
// make a bytecode-identical artifact execute with stale compiler assumptions.
// Version 3 invalidates sidecars produced before the asynchronous OSR
// publication contract. The bytecode identity alone is insufficient when
// feedback consumers or deoptimization/tiering ownership changes; retaining
// those assumptions can make a bytecode-identical artifact enter an invalid
// optimized path after a runtime upgrade.
constexpr uint16_t kFeedbackCacheVersion = 3;
constexpr size_t kFeedbackCacheHeaderSize = 32;
constexpr size_t kFeedbackCacheMaxSize = 64U * 1024U * 1024U;

uint64_t feedback_cache_hash(const uint8_t* data, size_t size) {
    uint64_t hash = 14695981039346656037ULL;
    for (size_t index = 0; index < size; ++index) {
        hash ^= data[index];
        hash *= 1099511628211ULL;
    }
    return hash;
}

void feedback_cache_hash_bytes(uint64_t* hash, const void* data, size_t size) {
    if (!hash || (!data && size != 0)) return;
    const auto* bytes = static_cast<const uint8_t*>(data);
    for (size_t index = 0; index < size; ++index) {
        *hash ^= bytes[index];
        *hash *= 1099511628211ULL;
    }
}

void feedback_cache_hash_u64(uint64_t* hash, uint64_t value) {
    feedback_cache_hash_bytes(hash, &value, sizeof(value));
}

uint64_t feedback_cache_module_identity(const BCModule* module) {
    if (!module) return 0;
    uint64_t hash = 14695981039346656037ULL;
    feedback_cache_hash_u64(&hash, BC_VERSION_MAJOR);
    feedback_cache_hash_u64(&hash, BC_VERSION_MINOR);
    feedback_cache_hash_u64(&hash, BC_VERSION_PATCH);
    feedback_cache_hash_u64(&hash, module->header.flags);
    feedback_cache_hash_u64(&hash, module->code_size);
    feedback_cache_hash_bytes(&hash, module->code, module->code_size);
    feedback_cache_hash_u64(&hash, module->func_table.count);
    for (size_t index = 0; index < module->func_table.count; ++index) {
        const BCFuncDef& function = module->func_table.functions[index];
        feedback_cache_hash_u64(&hash, function.name_idx);
        feedback_cache_hash_u64(&hash, function.code_offset);
        feedback_cache_hash_u64(&hash, function.code_size);
        feedback_cache_hash_u64(&hash, function.max_stack);
        feedback_cache_hash_u64(&hash, function.max_locals);
        feedback_cache_hash_u64(&hash, function.param_count);
        feedback_cache_hash_u64(&hash, function.return_type);
        feedback_cache_hash_u64(&hash, function.flags);
        feedback_cache_hash_u64(&hash, function.constraint_owner_identity);
    }
    size_t metadata_size = 0;
    const uint8_t* metadata = bc_metadata_data(module, &metadata_size);
    feedback_cache_hash_u64(&hash, metadata_size);
    feedback_cache_hash_bytes(&hash, metadata, metadata_size);
    feedback_cache_hash_u64(&hash, module->artifact_manifest_size);
    feedback_cache_hash_bytes(&hash, module->artifact_manifest,
                              module->artifact_manifest_size);
    return hash == 0 ? 1 : hash;
}

void feedback_cache_put16(uint8_t* data, size_t offset, uint16_t value) {
    data[offset] = static_cast<uint8_t>(value);
    data[offset + 1] = static_cast<uint8_t>(value >> 8U);
}

void feedback_cache_put32(uint8_t* data, size_t offset, uint32_t value) {
    for (size_t byte = 0; byte < 4; ++byte) {
        data[offset + byte] = static_cast<uint8_t>(value >> (byte * 8U));
    }
}

void feedback_cache_put64(uint8_t* data, size_t offset, uint64_t value) {
    for (size_t byte = 0; byte < 8; ++byte) {
        data[offset + byte] = static_cast<uint8_t>(value >> (byte * 8U));
    }
}

uint16_t feedback_cache_get16(const uint8_t* data, size_t offset) {
    return static_cast<uint16_t>(data[offset]) |
           static_cast<uint16_t>(data[offset + 1]) << 8U;
}

uint32_t feedback_cache_get32(const uint8_t* data, size_t offset) {
    uint32_t value = 0;
    for (size_t byte = 0; byte < 4; ++byte) {
        value |= static_cast<uint32_t>(data[offset + byte]) << (byte * 8U);
    }
    return value;
}

uint64_t feedback_cache_get64(const uint8_t* data, size_t offset) {
    uint64_t value = 0;
    for (size_t byte = 0; byte < 8; ++byte) {
        value |= static_cast<uint64_t>(data[offset + byte]) << (byte * 8U);
    }
    return value;
}

std::string feedback_cache_path(const char* artifact_path) {
    return artifact_path ? std::string(artifact_path) + ".vjfb" : std::string{};
}

bool read_feedback_cache(const char* artifact_path, const BCModule* module,
                         std::vector<uint8_t>* payload_out) {
    if (!artifact_path || !module || !payload_out) return false;
    const uint64_t identity = feedback_cache_module_identity(module);
    const std::string path = feedback_cache_path(artifact_path);
    FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) return false;
    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fclose(file);
        return false;
    }
    const long length = std::ftell(file);
    if (length < 0 || static_cast<size_t>(length) > kFeedbackCacheMaxSize) {
        std::fclose(file);
        return false;
    }
    if (std::fseek(file, 0, SEEK_SET) != 0) {
        std::fclose(file);
        return false;
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(length));
    const bool read_ok = bytes.empty() ||
        std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size();
    std::fclose(file);
    if (!read_ok || bytes.size() < kFeedbackCacheHeaderSize) return false;
    if (feedback_cache_get32(bytes.data(), 0) != kFeedbackCacheMagic ||
        feedback_cache_get16(bytes.data(), 4) != kFeedbackCacheVersion ||
        feedback_cache_get16(bytes.data(), 6) != 0 ||
        feedback_cache_get64(bytes.data(), 8) != identity) {
        return false;
    }
    const uint64_t payload_size = feedback_cache_get64(bytes.data(), 16);
    const uint64_t payload_hash = feedback_cache_get64(bytes.data(), 24);
    if (payload_size > kFeedbackCacheMaxSize - kFeedbackCacheHeaderSize ||
        payload_size != bytes.size() - kFeedbackCacheHeaderSize ||
        feedback_cache_hash(bytes.data() + kFeedbackCacheHeaderSize,
                            static_cast<size_t>(payload_size)) != payload_hash) {
        return false;
    }
    payload_out->assign(bytes.begin() + kFeedbackCacheHeaderSize, bytes.end());
    return !payload_out->empty();
}

void write_feedback_cache(const char* artifact_path, const BCModule* module,
                          const VjRuntimeFeedbackManager* manager) {
    if (!artifact_path || !module || !manager) return;
    const uint64_t identity = feedback_cache_module_identity(module);
    uint8_t* payload = nullptr;
    size_t payload_size = 0;
    if (!vj_runtime_feedback_serialize_manager(manager, module, &payload, &payload_size) ||
        !payload || payload_size == 0 ||
        payload_size > kFeedbackCacheMaxSize - kFeedbackCacheHeaderSize) {
        vj_runtime_feedback_free_serialized(payload);
        return;
    }
    std::vector<uint8_t> bytes(kFeedbackCacheHeaderSize + payload_size, 0);
    feedback_cache_put32(bytes.data(), 0, kFeedbackCacheMagic);
    feedback_cache_put16(bytes.data(), 4, kFeedbackCacheVersion);
    feedback_cache_put16(bytes.data(), 6, 0);
    feedback_cache_put64(bytes.data(), 8, identity);
    feedback_cache_put64(bytes.data(), 16, payload_size);
    feedback_cache_put64(bytes.data(), 24, feedback_cache_hash(payload, payload_size));
    std::memcpy(bytes.data() + kFeedbackCacheHeaderSize, payload, payload_size);
    vj_runtime_feedback_free_serialized(payload);

    const std::string path = feedback_cache_path(artifact_path);
    const std::string temporary = path + ".tmp";
    FILE* file = std::fopen(temporary.c_str(), "wb");
    if (!file) return;
    const bool write_ok = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    if (std::fclose(file) != 0 || !write_ok) {
        (void)std::remove(temporary.c_str());
        return;
    }
    if (std::rename(temporary.c_str(), path.c_str()) != 0) {
        (void)std::remove(temporary.c_str());
    }
}

struct FeedbackCacheCheckpointContext {
    const char* artifact_path;
};

void feedback_cache_checkpoint(void* raw_context, const VjVM* vm,
                               const BCModule* module) {
    auto* context = static_cast<FeedbackCacheCheckpointContext*>(raw_context);
    if (!context || !vm || !module || !vm->runtime_profile_manager) return;
    write_feedback_cache(context->artifact_path, module, vm->runtime_profile_manager);
}

double elapsed_ms(const Clock::time_point& start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

bool run_initializers(VjVM* vm, const BCModule* module) {
    size_t initializer_count = 0;
    if (std::getenv("VJ_STARTUP_TRACE_FILE")) {
        vj::runtime::startup_trace_runtime_event(
            "module.initialize.count", static_cast<double>(module->initializer_count));
    }
    for (size_t index = 0; index < module->initializer_count; ++index) {
        const char* initializer = module->initializer_names[index];
        if (!initializer || initializer[0] == '\0') {
            std::fprintf(stderr, "Error: Linked application has an empty module initializer\n");
            return false;
        }
        VjValue ignored{};
        const auto initializer_start = Clock::now();
        // Resolve the public artifact name once at the initializer boundary,
        // then invoke the resulting callable value directly.  The previous
        // path entered vj_vm_call for every initializer, repeating global
        // lookup and the public name-dispatch boundary for a graph that had
        // already been authenticated and ordered by the linker.  This is a
        // startup-only optimization: the name remains the artifact contract,
        // and failure is still reported through the same public result code.
        VjValue callable{};
        VjResult result = VJ_RESULT_OK;
        if (!vj_vm_get_global(vm, initializer, &callable)) {
            vj_vm_runtime_error(vm, VJ_RESULT_UNDEFINED_VAR,
                                "Undefined function '%s'", initializer);
            result = VJ_RESULT_UNDEFINED_VAR;
        } else {
            result = vj::vm::vj_vm_call_value_impl(vm, callable, nullptr, 0, &ignored);
        }
        ++initializer_count;
        const double initializer_ms = elapsed_ms(initializer_start);
        // Keep the coarse phase for existing consumers and add a detailed
        // breakdown only to the opt-in startup trace.  This is deliberately
        // runtime-only instrumentation: it does not add work to the normal
        // path when VJ_STARTUP_TRACE_FILE is unset.
        if (std::getenv("VJ_STARTUP_TRACE_FILE")) {
            std::string phase = "module.initialize.";
            phase += initializer;
            vj::runtime::startup_trace_runtime_event(phase.c_str(), initializer_ms);
        }
        if (result != VJ_RESULT_OK) {
            std::fprintf(stderr, "Error: Failed to initialize linked application (%d)\n", result);
            return false;
        }
    }
    if (std::getenv("VJ_STARTUP_TRACE_FILE")) {
            vj::runtime::startup_trace_runtime_event(
            "module.initialize.count", static_cast<double>(initializer_count));
    }
    return true;
}

void set_script_path(const char* artifact_path) {
    char resolved[PATH_MAX]{};
#ifdef _WIN32
    if (_fullpath(resolved, artifact_path, sizeof(resolved))) {
#else
    if (realpath(artifact_path, resolved)) {
#endif
        vj_stdlib_fs_set_script_path(resolved);
        return;
    }
    vj_stdlib_fs_set_script_path(artifact_path);
}

bool execution_succeeded(VjResult result) {
    return result == VJ_RESULT_OK || result == VJ_RESULT_HALTED;
}

bool is_startup_image_path(const char* path) {
    if (!path) return false;
    const size_t length = std::strlen(path);
    constexpr char suffix[] = ".vjimg";
    constexpr size_t suffix_length = sizeof(suffix) - 1;
    return length >= suffix_length &&
           std::strcmp(path + length - suffix_length, suffix) == 0;
}

void write_vm_stats(VjVM* vm) {
    const char* path = std::getenv("VJ_VM_STATS_FILE");
    if (!vm || !path || path[0] == '\0') return;

    FILE* output = std::fopen(path, "w");
    if (!output) {
        std::fprintf(stderr, "Warning: failed to write VM stats to %s\n", path);
        return;
    }

    struct PromiseLifecycleProbe {
        VjGcDiagnosticSnapshot gc{};
        vj::runtime::JsPromiseDiagnosticSnapshot promises{};
    } probe_before, probe_after;
    const char* const force_gc_probe = std::getenv("VJ_VM_STATS_FORCE_GC");
    const bool run_lifecycle_probe = force_gc_probe &&
        std::strcmp(force_gc_probe, "1") == 0;
    if (run_lifecycle_probe) {
        vj_gc_diagnostics_fill_from_vm(vm, &probe_before.gc);
        vj::runtime::js_promise_diagnostics_for_vm_impl(vm, &probe_before.promises);
        vj_vm_collect_garbage(vm);
        vj_vm_collect_garbage(vm);
        vj_gc_diagnostics_fill_from_vm(vm, &probe_after.gc);
        vj::runtime::js_promise_diagnostics_for_vm_impl(vm, &probe_after.promises);
    }

    VjVMStats vm_stats{};
    VjGcDiagnosticSnapshot gc_stats{};
    vj::vm::VjGCHeapStats gc_heap_stats{};
    (void)vj::vm::vj_gc_heap_stats_impl(vm, &gc_heap_stats);
    static constexpr const char* gc_object_type_names[] = {
        "string", "array", "object", "function", "closure", "native",
        "upvalue", "interface", "iterator", "json", "file", "dir",
        "int64", "task", "js_promise", "process", "socket", "bytes",
        "cancellation_token",
    };
    char gc_live_object_types_json[1536] = {};
    size_t gc_live_object_types_json_size = 0;
    for (size_t index = 0; index < vj::vm::k_vj_gc_heap_object_type_count; ++index) {
        const int written = std::snprintf(
            gc_live_object_types_json + gc_live_object_types_json_size,
            sizeof(gc_live_object_types_json) - gc_live_object_types_json_size,
            "%s\"%s\":{\"count\":%zu,\"bytes\":%zu}",
            index == 0 ? "" : ",", gc_object_type_names[index],
            gc_heap_stats.live_objects_by_type[index],
            gc_heap_stats.live_bytes_by_type[index]);
        if (written < 0 || static_cast<size_t>(written) >=
                               sizeof(gc_live_object_types_json) -
                                   gc_live_object_types_json_size) {
            gc_live_object_types_json[0] = '\0';
            break;
        }
        gc_live_object_types_json_size += static_cast<size_t>(written);
    }
    vj_vm_get_stats(vm, &vm_stats);
    vj_gc_diagnostics_fill_from_vm(vm, &gc_stats);
    vj::vm::VjVMAsyncActivationDiagnostics activation_stats{};
    vj::vm::vj_vm_task_async_diagnostics_impl(vm, &activation_stats);
    size_t stack_promise_roots = 0;
    for (VjValue const* slot = vm->stack.value_stack.values;
         slot < vm->stack.value_stack.top; ++slot) {
        if (vj_is_js_promise(*slot)) ++stack_promise_roots;
    }
    size_t global_promise_roots = 0;
    for (size_t index = 0; index < vm->globals.capacity; ++index) {
        VjGlobal const* const global = &vm->globals.entries[index];
        if (global->name && global->cell && vj_is_js_promise(*global->cell)) {
            ++global_promise_roots;
        }
    }
    size_t returned_promise_roots = 0;
    for (size_t index = 0; index < vm->returned_root_count; ++index) {
        if (vj_is_js_promise(vm->returned_roots[index])) ++returned_promise_roots;
    }
    std::fprintf(output,
                 "{\"schema\":\"vj.vm.stats.v1\",\"instructions_executed\":%zu,"
                 "\"bytes_allocated\":%zu,\"gc_collections\":%zu,"
                 "\"max_stack_depth\":%zu,\"max_call_depth\":%zu,"
                 "\"modules_loaded\":%zu,\"globals_defined\":%zu,"
                 "\"natives_registered\":%zu,\"heap_bytes\":%zu,"
                 "\"peak_heap_bytes\":%zu,\"total_allocated_bytes\":%zu,"
                 "\"total_freed_bytes\":%zu,\"live_objects\":%zu,"
                 "\"process_rss_bytes\":%llu,\"vm_gc_time_us\":%llu,"
                 "\"total_gc_time_us\":%llu,"
                 "\"last_gc_time_us\":%llu,\"allocation_rate_bytes_per_sec\":%zu,"
                 "\"gc_page_count\":%zu,\"gc_reserved_bytes\":%zu,"
                 "\"gc_used_page_bytes\":%zu,\"gc_live_objects_by_type\":{%s},"
                 "\"gc_page_acquisitions\":%llu,\"gc_direct_allocations\":%llu,"
                 "\"gc_sweep_objects_examined_total\":%llu,"
                 "\"gc_sweep_objects_reclaimed_total\":%llu,"
                 "\"gc_sweep_bytes_reclaimed_total\":%llu,"
                 "\"gc_sweep_last_objects_examined\":%llu,"
                 "\"gc_sweep_last_objects_reclaimed\":%llu,"
                 "\"gc_sweep_last_bytes_reclaimed\":%llu,"
                 "\"gc_pause_buckets\":[%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu],"
                 "\"gc_root_scan_diagnostics\":{\"enabled\":%s,"
                 "\"normalized_collections\":%llu,"
                 "\"fallback_collections\":%llu,"
                 "\"physical_slots_classified\":%llu,"
                 "\"windows_normalized\":%llu},"
                 "\"async_activation_diagnostics\":{"
                 "\"submissions\":%llu,\"task_calls_allocated\":%llu,"
                 "\"ready_queue_insertions\":%llu,\"ready_queue_pops\":%llu,"
                 "\"direct_queue_removals\":%llu,\"queue_scan_items\":%llu,"
                 "\"continuation_owner_frame_scan_items\":%llu,"
                 "\"parked_value_slots_copied\":%llu,"
                 "\"restored_value_slots_copied\":%llu,"
                 "\"parked_value_copy_time_ns\":%llu,"
                 "\"restored_value_copy_time_ns\":%llu,"
                 "\"parked_frame_records_copied\":%llu,"
                 "\"restored_frame_records_copied\":%llu,"
                 "\"parked_frame_capture_time_ns\":%llu,"
                 "\"restored_frame_capture_time_ns\":%llu,"
                 "\"parked_value_buffer_growths\":%llu,"
                 "\"parked_value_buffer_bytes_allocated\":%llu,"
                 "\"parked_frame_buffer_growths\":%llu,"
                 "\"parked_frame_buffer_bytes_allocated\":%llu,"
                 "\"roots_installed\":%llu,"
                 "\"native_handles_captured\":%llu,"
                 "\"response_sinks_acquired\":%llu,\"completions\":%llu,"
                 "\"completions_without_suspend\":%llu,"
                 "\"suspend_events\":%llu,\"resume_events\":%llu,"
                 "\"failed_resume_events\":%llu}",
                 vm_stats.instructions_executed, vm_stats.bytes_allocated,
                 vm_stats.gc_collections, vm_stats.max_stack_depth,
                 vm_stats.max_call_depth, vm_stats.modules_loaded,
                 vm_stats.globals_defined, vm_stats.natives_registered,
                 gc_stats.heap_bytes, gc_stats.peak_heap_bytes,
                 gc_stats.total_allocated_bytes, gc_stats.total_freed_bytes,
                 gc_stats.live_objects,
                 static_cast<unsigned long long>(vj_platform_get_current_rss()),
                 static_cast<unsigned long long>(vm_stats.gc_total_time_us),
                 static_cast<unsigned long long>(gc_stats.total_gc_time_us),
                 static_cast<unsigned long long>(gc_stats.last_gc_time_us),
                 gc_stats.allocation_rate_bytes_per_sec,
                 gc_heap_stats.page_count, gc_heap_stats.reserved_bytes,
                 gc_heap_stats.used_page_bytes, gc_live_object_types_json,
                 static_cast<unsigned long long>(gc_heap_stats.page_acquisitions),
                 static_cast<unsigned long long>(gc_heap_stats.direct_allocations),
                 static_cast<unsigned long long>(gc_heap_stats.sweep_objects_examined_total),
                 static_cast<unsigned long long>(gc_heap_stats.sweep_objects_reclaimed_total),
                 static_cast<unsigned long long>(gc_heap_stats.sweep_bytes_reclaimed_total),
                 static_cast<unsigned long long>(gc_heap_stats.last_sweep_objects_examined),
                 static_cast<unsigned long long>(gc_heap_stats.last_sweep_objects_reclaimed),
                 static_cast<unsigned long long>(gc_heap_stats.last_sweep_bytes_reclaimed),
                 vm_stats.gc_pause_buckets[0], vm_stats.gc_pause_buckets[1],
                 vm_stats.gc_pause_buckets[2], vm_stats.gc_pause_buckets[3],
                 vm_stats.gc_pause_buckets[4], vm_stats.gc_pause_buckets[5],
                 vm_stats.gc_pause_buckets[6], vm_stats.gc_pause_buckets[7],
                 vm->gc_root_scan_diagnostics_enabled ? "true" : "false",
                 static_cast<unsigned long long>(vm->gc_root_plan_collections),
                 static_cast<unsigned long long>(vm->gc_root_fallback_collections),
                 static_cast<unsigned long long>(vm->gc_root_slots_classified),
                 static_cast<unsigned long long>(vm->gc_root_windows_normalized),
                 static_cast<unsigned long long>(activation_stats.submissions),
                 static_cast<unsigned long long>(activation_stats.task_calls_allocated),
                 static_cast<unsigned long long>(activation_stats.ready_queue_insertions),
                 static_cast<unsigned long long>(activation_stats.ready_queue_pops),
                 static_cast<unsigned long long>(activation_stats.direct_queue_removals),
                 static_cast<unsigned long long>(activation_stats.queue_scan_items),
                 static_cast<unsigned long long>(activation_stats.continuation_owner_frame_scan_items),
                 static_cast<unsigned long long>(activation_stats.parked_value_slots_copied),
                 static_cast<unsigned long long>(activation_stats.restored_value_slots_copied),
                 static_cast<unsigned long long>(activation_stats.parked_value_copy_time_ns),
                 static_cast<unsigned long long>(activation_stats.restored_value_copy_time_ns),
                 static_cast<unsigned long long>(activation_stats.parked_frame_records_copied),
                 static_cast<unsigned long long>(activation_stats.restored_frame_records_copied),
                 static_cast<unsigned long long>(activation_stats.parked_frame_capture_time_ns),
                 static_cast<unsigned long long>(activation_stats.restored_frame_capture_time_ns),
                 static_cast<unsigned long long>(activation_stats.parked_value_buffer_growths),
                 static_cast<unsigned long long>(activation_stats.parked_value_buffer_bytes_allocated),
                 static_cast<unsigned long long>(activation_stats.parked_frame_buffer_growths),
                 static_cast<unsigned long long>(activation_stats.parked_frame_buffer_bytes_allocated),
                 static_cast<unsigned long long>(activation_stats.roots_installed),
                 static_cast<unsigned long long>(activation_stats.native_handles_captured),
                 static_cast<unsigned long long>(activation_stats.response_sinks_acquired),
                 static_cast<unsigned long long>(activation_stats.completions),
                 static_cast<unsigned long long>(activation_stats.completions_without_suspend),
                 static_cast<unsigned long long>(activation_stats.suspend_events),
                 static_cast<unsigned long long>(activation_stats.resume_events),
                 static_cast<unsigned long long>(activation_stats.failed_resume_events));
    std::fprintf(output,
                 ",\"promise_direct_roots\":{\"stack\":%zu,\"globals\":%zu,"
                 "\"returned_values\":%zu,\"future_results\":%llu,"
                 "\"future_result_returned_root_matches\":%llu,"
                 "\"future_result_values_with_returned_root\":%llu,"
                 "\"duplicate_returned_roots_for_future_results\":%llu,"
                 "\"duplicate_future_result_promise_roots\":%llu,"
                 "\"future_value_release_callbacks\":%llu,"
                 "\"future_value_release_root_matches\":%llu,"
                 "\"future_owner_release_calls\":%llu,"
                 "\"task_future_refcount_one_at_settle\":%llu,"
                 "\"task_future_refcount_two_at_settle\":%llu,"
                 "\"task_future_refcount_other_at_settle\":%llu,"
                 "\"task_future_refcount_three_at_settle\":%llu,"
                 "\"task_future_refcount_four_at_settle\":%llu,"
                 "\"task_future_refcount_five_at_settle\":%llu,"
                 "\"task_future_refcount_six_at_settle\":%llu,"
                 "\"task_future_refcount_seven_plus_at_settle\":%llu,"
                 "\"live_call_values\":%llu,\"parked_values\":%llu,"
                 "\"deferred_releases\":%llu}",
                 stack_promise_roots, global_promise_roots, returned_promise_roots,
                 static_cast<unsigned long long>(activation_stats.future_result_promise_roots),
                 static_cast<unsigned long long>(activation_stats.future_result_returned_root_matches),
                 static_cast<unsigned long long>(activation_stats.future_result_values_with_returned_root),
                 static_cast<unsigned long long>(activation_stats.duplicate_returned_roots_for_future_results),
                 static_cast<unsigned long long>(activation_stats.duplicate_future_result_promise_roots),
                 static_cast<unsigned long long>(activation_stats.future_value_release_callbacks),
                 static_cast<unsigned long long>(activation_stats.future_value_release_root_matches),
                 static_cast<unsigned long long>(activation_stats.future_owner_release_calls),
                 static_cast<unsigned long long>(activation_stats.task_future_refcount_one_at_settle),
                 static_cast<unsigned long long>(activation_stats.task_future_refcount_two_at_settle),
                 static_cast<unsigned long long>(activation_stats.task_future_refcount_other_at_settle),
                 static_cast<unsigned long long>(activation_stats.task_future_refcount_three_at_settle),
                 static_cast<unsigned long long>(activation_stats.task_future_refcount_four_at_settle),
                 static_cast<unsigned long long>(activation_stats.task_future_refcount_five_at_settle),
                 static_cast<unsigned long long>(activation_stats.task_future_refcount_six_at_settle),
                 static_cast<unsigned long long>(activation_stats.task_future_refcount_seven_plus_at_settle),
                 static_cast<unsigned long long>(activation_stats.live_call_promise_values),
                 static_cast<unsigned long long>(activation_stats.parked_promise_values),
                 static_cast<unsigned long long>(activation_stats.deferred_promise_releases));
    const auto write_native_result_counts = [output](
        const VjVM::VjNativeResultDiagnosticCounts& counts) {
        std::fprintf(output,
                     "{\"calls\":%llu,\"promise_returns\":%llu,"
                     "\"promise_returns_with_root_growth\":%llu,"
                     "\"returned_root_growth\":%llu}",
                     static_cast<unsigned long long>(counts.calls),
                     static_cast<unsigned long long>(counts.promise_returns),
                     static_cast<unsigned long long>(
                         counts.promise_returns_with_root_growth),
                     static_cast<unsigned long long>(counts.returned_root_growth));
    };
    std::fprintf(output, ",\"native_result_diagnostics\":{\"by_tier\":{");
    constexpr const char* native_result_tier_names[] = {
        "host_api", "interpreter", "baseline", "mid_tier"};
    for (std::size_t index = 0; index < 4; ++index) {
        if (index != 0) std::fputc(',', output);
        std::fprintf(output, "\"%s\":", native_result_tier_names[index]);
        write_native_result_counts(vm->native_result_diagnostics.by_tier[index]);
    }
    std::fprintf(output, "},\"call_fn2_value_by_tier\":{");
    for (std::size_t index = 0; index < 4; ++index) {
        if (index != 0) std::fputc(',', output);
        std::fprintf(output, "\"%s\":", native_result_tier_names[index]);
        write_native_result_counts(
            vm->native_result_diagnostics.value_dispatch_by_tier[index]);
    }
    std::fputs("}}", output);
    if (run_lifecycle_probe) {
        const auto write_probe_snapshot = [](
            FILE* file, const PromiseLifecycleProbe& snapshot) {
            std::fprintf(file,
                         "{\"heap_bytes\":%zu,\"live_objects\":%zu,"
                         "\"gc_collections\":%zu,\"promise_registry\":{"
                         "\"records\":%zu,\"pending\":%zu,"
                         "\"fulfilled\":%zu,\"rejected\":%zu,"
                         "\"total_refs\":%zu,\"records_ref_1\":%zu,"
                         "\"records_ref_2\":%zu,\"records_ref_3_plus\":%zu,"
                         "\"ownerless_records\":%zu,\"reactions\":%zu,"
                         "\"settle_subscribers\":%zu,"
                         "\"native_future_bound\":%zu,"
                         "\"owned_results\":%zu,"
                         "\"pending_reaction_jobs\":%zu}}",
                         snapshot.gc.heap_bytes, snapshot.gc.live_objects,
                         snapshot.gc.gc_cycles, snapshot.promises.records,
                         snapshot.promises.pending_records,
                         snapshot.promises.fulfilled_records,
                         snapshot.promises.rejected_records,
                         snapshot.promises.total_refs,
                         snapshot.promises.records_with_one_ref,
                         snapshot.promises.records_with_two_refs,
                         snapshot.promises.records_with_many_refs,
                         snapshot.promises.ownerless_records,
                         snapshot.promises.reaction_count,
                         snapshot.promises.settle_subscriber_count,
                         snapshot.promises.native_future_count,
                         snapshot.promises.owned_result_count,
                         snapshot.promises.pending_reaction_jobs);
        };
        std::fprintf(output,
                     ",\"promise_lifecycle_probe\":{"
                     "\"forced_full_collections\":2,\"before\":");
        write_probe_snapshot(output, probe_before);
        std::fprintf(output, ",\"after\":");
        write_probe_snapshot(output, probe_after);
        std::fputc('}', output);
    }
    std::fputs("}\n", output);
    std::fclose(output);
}

} // namespace

static bool register_linked_artifact_metadata_impl(const BCModule* module);

static int run_loaded_artifact_impl(const char* artifact_path, BCModule* module,
                                    bool has_prepared_state, uint8_t* prepared_state,
                                    size_t prepared_state_size,
                                    const VjApplicationRunConfig& config,
                                    double artifact_load_ms,
                                    VjApplicationRunMetrics* metrics);

VjApplicationRunConfig vj_application_run_default_config(void) {
    return VjApplicationRunConfig{
        .native_symbol_resolver = nullptr,
        .native_symbol_resolver_context = nullptr,
        .native_ir_provider = nullptr,
        .native_ir_provider_context = nullptr,
        .wait_for_active_servers = true,
        // Zero means infer the authenticated capability mask from the linked
        // artifact. Explicit all-capabilities mode remains available to tools.
        .stdlib_capabilities = 0,
    };
}

int vj_application_run_linked_artifact(const char* artifact_path,
                                       const VjApplicationRunConfig* supplied_config,
                                       VjApplicationRunMetrics* metrics) {
    if (metrics) {
        *metrics = VjApplicationRunMetrics{};
    }
    if (!artifact_path || artifact_path[0] == '\0') {
        std::fprintf(stderr, "Error: Linked application artifact path is required\n");
        return 1;
    }

    const VjApplicationRunConfig config =
        supplied_config ? *supplied_config : vj_application_run_default_config();
    const auto artifact_start = Clock::now();
    // Select the container by its explicit artifact suffix. The image loader
    // performs the authoritative magic/version/CRC validation in one read;
    // probing the whole file first would double startup I/O and memory traffic.
    const bool is_startup_image = is_startup_image_path(artifact_path);
    VjStartupImageStatus startup_image_status = VJ_STARTUP_IMAGE_OK;
    uint8_t* prepared_state = nullptr;
    size_t prepared_state_size = 0;
    bool has_prepared_state = false;
    BCModule* module = nullptr;
    if (is_startup_image) {
        // A v1 image returns UNSUPPORTED_VERSION from the v2 reader.  That is
        // the only permitted fallback: a recognized v2 image that is corrupt,
        // cross-target, or otherwise invalid must fail closed rather than be
        // reinterpreted as a bytecode-only image.
        module = vj_startup_image_read_prepared(
            artifact_path, &prepared_state, &prepared_state_size, &startup_image_status);
        if (module) {
            has_prepared_state = true;
        } else if (startup_image_status == VJ_STARTUP_IMAGE_UNSUPPORTED_VERSION) {
            module = vj_startup_image_read_module(artifact_path, &startup_image_status);
        }
    } else {
        // Linked artifacts are deployment containers, not compiler scratch
        // buffers. Authenticate the container once and let deserialization
        // borrow its immutable mapping without rescanning every call-type
        // graph. The unverified reader would repeat the full metadata
        // validator for each graph and turned a warm linked startup into a
        // second compilation-shaped cost.
        module = bc_read_file_verified(artifact_path);
    }
    const double artifact_load_ms = elapsed_ms(artifact_start);
    if (!module) {
        if (is_startup_image) {
        std::fprintf(stderr, "Error: Failed to read startup image '%s' (status %u)\n",
                         artifact_path, static_cast<unsigned>(startup_image_status));
        } else {
            const char* reason = bc_bytecode_last_error();
            std::fprintf(stderr, "Error: Failed to read linked application artifact '%s'%s%s\n",
                         artifact_path, reason && reason[0] != '\0' ? ": " : "",
                         reason && reason[0] != '\0' ? reason : "invalid bytecode artifact");
        }
        return 1;
    }

    return run_loaded_artifact_impl(artifact_path, module, has_prepared_state,
                                    prepared_state, prepared_state_size, config,
                                    artifact_load_ms, metrics);
}

int vj_application_run_trusted_local_image(
    const char* artifact_path, const VjApplicationRunConfig* supplied_config,
    VjApplicationRunMetrics* metrics) {
    if (metrics) *metrics = VjApplicationRunMetrics{};
    if (!artifact_path || artifact_path[0] == '\0' ||
        !is_startup_image_path(artifact_path)) {
        std::fprintf(stderr, "Error: A launcher-accepted local startup image is required\n");
        return 1;
    }
    const VjApplicationRunConfig config =
        supplied_config ? *supplied_config : vj_application_run_default_config();
    const auto artifact_start = Clock::now();
    VjStartupImageStatus status = VJ_STARTUP_IMAGE_OK;
    uint8_t* prepared_state = nullptr;
    size_t prepared_state_size = 0;
    BCModule* module = vj_startup_image_read_prepared_trusted(
        artifact_path, &prepared_state, &prepared_state_size, &status);
    const bool has_prepared_state = module != nullptr;
    if (!module && status == VJ_STARTUP_IMAGE_UNSUPPORTED_VERSION) {
        module = vj_startup_image_read_module_trusted(artifact_path, &status);
    }
    const double artifact_load_ms = elapsed_ms(artifact_start);
    if (!module || status != VJ_STARTUP_IMAGE_OK) {
        vj_startup_image_free_state(prepared_state);
        std::fprintf(stderr,
                     "Error: Failed to read launcher-accepted startup image '%s' (status %u)\n",
                     artifact_path, static_cast<unsigned>(status));
        return 1;
    }
    return run_loaded_artifact_impl(artifact_path, module, has_prepared_state,
                                    prepared_state, prepared_state_size, config,
                                    artifact_load_ms, metrics);
}

static int run_loaded_artifact_impl(const char* artifact_path, BCModule* module,
                                    bool has_prepared_state, uint8_t* prepared_state,
                                    size_t prepared_state_size,
                                    const VjApplicationRunConfig& config,
                                    double artifact_load_ms,
                                    VjApplicationRunMetrics* metrics) {
    if (metrics) metrics->artifact_load_ms = artifact_load_ms;
    vj::runtime::startup_trace_runtime_event("artifact.load", artifact_load_ms);
    const bool startup_image = is_startup_image_path(artifact_path);
    const char* accepted_artifact_phase = has_prepared_state
        ? "artifact.accepted.prepared-image"
        : startup_image ? "artifact.accepted.linked-image"
                        : "artifact.accepted.linked-bytecode";
    // This event is emitted only after the container has passed authentication
    // and produced an executable module. The earlier mmap/selector probes are
    // candidate evidence only and cannot prove which artifact actually ran.
    vj::runtime::startup_trace_process_event(accepted_artifact_phase, 0.0);
    // Artifact selection can happen in a CLI runtime image different from
    // this application runner. Publish the execution boundary through the
    // process-wide trace bridge so source-free launches retain the same
    // evidence contract as source/cache launches.
    vj::runtime::startup_trace_process_event("vm.execute.begin", 0.0);
    bool execution_trace_open = true;
    const auto vm_start = Clock::now();
    VjVMConfig vm_config = vj_vm_default_config();
    // A linked image already contains authenticated call contracts in its
    // function table.  Re-parsing every dependency metadata graph at process
    // start defeats the purpose of the image: ordinary reflection metadata is
    // only needed when a public type is actually inspected.  Prepared state is
    // different because its restored objects may require a closed metadata
    // registry before deserialization.
    vm_config.defer_metadata_registration = !has_prepared_state;
    vm_config.native_symbol_resolver = config.native_symbol_resolver;
    vm_config.native_symbol_resolver_context = config.native_symbol_resolver_context;
    vm_config.native_ir_provider = config.native_ir_provider;
    vm_config.native_ir_provider_context = config.native_ir_provider_context;
    uint64_t artifact_capabilities = 0;
    uint64_t environment_capabilities = 0;
    vm_config.stdlib_capabilities =
        environment_stdlib_capabilities(&environment_capabilities)
            ? environment_capabilities
            : (config.stdlib_capabilities != 0
                   ? config.stdlib_capabilities
                   : (artifact_stdlib_capabilities(module, &artifact_capabilities)
                          ? artifact_capabilities : VJ_VM_STDLIB_ALL));
    FeedbackCacheCheckpointContext feedback_checkpoint_context{artifact_path};
    // A long-lived server must not serialize and rewrite the feedback cache
    // from the request owner. V8 keeps feedback in the live isolate and
    // decouples optimization from foreground execution; synchronous cache
    // serialization here turns a tier-up sample into an owner-loop stall.
    // The lifecycle cleanup below still persists the final profile once the
    // server has stopped. Short-lived non-server runs retain checkpointed
    // persistence for warm command-line execution.
    if (!has_prepared_state && !config.wait_for_active_servers) {
        vm_config.feedback_checkpoint = feedback_cache_checkpoint;
        vm_config.feedback_checkpoint_context = &feedback_checkpoint_context;
    }
    if (bc_module_has_mapped_lazy_bodies(module)) {
        vm_config.lazy_bytecode_provider = [](void*, BCModule* target,
                                              uint32_t function_index) {
            const bool materialized = bc_materialize_mapped_function_body(
                target, function_index);
            if (materialized && std::getenv("VJ_STARTUP_TRACE_FILE") && target) {
                const BCFuncDef* definition = bc_func_get(target, function_index);
                const BCConstant* name_constant = definition
                    ? bc_const_get(target, definition->name_idx) : nullptr;
                const char* name = name_constant &&
                        name_constant->type == BC_TYPE_STRING
                    ? bc_const_get_string(target, name_constant) : nullptr;
                std::string trace_name = "lazy-bytecode.materialize.";
                if (name && name[0] != '\0') {
                    for (const unsigned char character : std::string(name)) {
                        if ((character >= 'a' && character <= 'z') ||
                            (character >= 'A' && character <= 'Z') ||
                            (character >= '0' && character <= '9') ||
                            character == '_' || character == ':' || character == '.') {
                            trace_name.push_back(static_cast<char>(character));
                        } else {
                            trace_name.push_back('_');
                        }
                    }
                } else {
                    trace_name += "<unnamed>";
                }
                vj::runtime::startup_trace_runtime_event(trace_name.c_str(), 0.0);
            }
            return materialized;
        };
    }
    // Linked and prepared artifacts already carry immutable function
    // identities. Keep closure publication lazy on restore, matching the
    // V8 SharedFunctionInfo/deferred-object boundary; only entry points,
    // initializers, and first-use function globals should allocate closures.
    vm_config.lazy_function_publication = true;
    if (config.native_symbol_resolver) {
        vm_config.native_argument_scope_begin =
            reinterpret_cast<VjVMNativeArgumentScopeFn>(config.native_symbol_resolver(
                "vj_native_argument_scope_begin", config.native_symbol_resolver_context));
        vm_config.native_argument_scope_end =
            reinterpret_cast<VjVMNativeArgumentScopeFn>(config.native_symbol_resolver(
                "vj_native_argument_scope_end", config.native_symbol_resolver_context));
    }
    VjVM* vm = vj_vm_create_with_config(&vm_config);
    const double vm_create_ms = elapsed_ms(vm_start);
    if (metrics) metrics->vm_create_ms = vm_create_ms;
    vj::runtime::startup_trace_runtime_event("vm.create", vm_create_ms);
    if (!vm) {
        std::fprintf(stderr, "Error: Failed to create VM for linked application\n");
        bc_module_destroy(module);
        vj_startup_image_free_state(prepared_state);
        return 1;
    }
    // Prepared restore may need the host-owned network callbacks before the
    // application calls listen. Install them at the VM boundary instead of
    // waiting for the first listener invocation.
    using InstallNativeNetBackendFn = void (*)(VjVM*);
    const auto install_native_net_backend =
        reinterpret_cast<InstallNativeNetBackendFn>(
            vj::utils::vj_dylib_default_sym_impl(
                "vj_vm_install_native_net_host_backend"));
    if (install_native_net_backend) install_native_net_backend(vm);
    vj::runtime::startup_trace_runtime_event("startup.restore.runtime", 0.0);

    int exit_code = 1;
    bool unhandled_rejection = false;
    // A source-free artifact is stored in a cache-owned directory, but the
    // application must retain the authenticated entry source identity for
    // scriptDir(), relative assets, databases, and package discovery. Using
    // artifact_path here makes a complete cache run behave as if the program
    // lived under .vj-run-cache/linked. The loader restores source_file from
    // the signed module graph; use it and keep the artifact path only for
    // legacy standalone artifacts without an entry identity.
    const char* application_script_path =
        module->source_file && module->source_file[0] != '\0'
            ? module->source_file : artifact_path;
    set_script_path(application_script_path);
    // Publish dependency type descriptors before VM module admission. The
    // VM binds call contracts to stable runtime type IDs during load; late
    // registration would let a restored handler graph shift those IDs after
    // the function table has already been validated.
    const bool startup_trace_enabled = std::getenv("VJ_STARTUP_TRACE_FILE") != nullptr;
    const auto dependency_metadata_start = Clock::now();
    bool dependency_metadata_ready = true;
    std::unordered_set<uint64_t> required_state_metadata;
    if (has_prepared_state) {
        std::vector<uint64_t> identities;
        dependency_metadata_ready = vj_startup_state_collect_type_artifact_identities(
            prepared_state, prepared_state_size, &identities);
        required_state_metadata.insert(identities.begin(), identities.end());
        if (module->metadata_identity != 0) {
            required_state_metadata.erase(module->metadata_identity);
        }
    }
    if (vm_config.defer_metadata_registration && module->metadata_size > 0 &&
        !vj::runtime::metadata_register_artifact_known_identity_impl(
            module->metadata, module->metadata_size, module->metadata_identity)) {
        dependency_metadata_ready = false;
    }
    for (size_t index = 0;
         dependency_metadata_ready && index < module->call_type_graph_count; ++index) {
        const BCCallTypeGraph& graph = module->call_type_graphs[index];
        // Older linked artifacts may carry a 24-byte contract-only record;
        // it is an execution identity, not a metadata artifact. New prepared
        // images retain complete graph payloads because restored typed state
        // needs their descriptors.
        if (graph.size == 24) continue;
        if (vm_config.defer_metadata_registration) {
            vj::runtime::metadata_defer_artifact_impl(
                graph.data, graph.size, graph.identity);
            continue;
        }
        if (has_prepared_state && required_state_metadata.find(graph.identity) ==
                                     required_state_metadata.end()) {
            continue;
        }
        const auto graph_start = Clock::now();
        if (!graph.data || graph.size == 0 ||
            !vj_metadata_register_artifact(graph.data, graph.size)) {
            dependency_metadata_ready = false;
            break;
        }
        required_state_metadata.erase(graph.identity);
        if (startup_trace_enabled) {
            char phase[96] = {};
            std::snprintf(phase, sizeof(phase), "vm.load.call-type-graph.%zu", index);
            vj::runtime::startup_trace_runtime_event(phase, elapsed_ms(graph_start));
        }
    }
    if (startup_trace_enabled) {
        vj::runtime::startup_trace_runtime_event(
            "vm.load.call-type-graphs.total", elapsed_ms(dependency_metadata_start));
    }
    if (has_prepared_state && !required_state_metadata.empty()) {
        dependency_metadata_ready = false;
    }
    const auto module_load_start = Clock::now();
    const VjResult load_result = vj_vm_load_module(vm, module);
    vj::runtime::startup_trace_runtime_event(
        "vm.load.module", elapsed_ms(module_load_start));
    const auto metadata_registry_start = Clock::now();
    // vj_vm_load_module registers the canonical entry metadata exactly once.
    // The complete graph records retained by startup images are authenticated
    // immutable execution/type contracts and are admitted by module loading.
    const bool metadata_ready = dependency_metadata_ready && load_result == VJ_RESULT_OK;
    vj::runtime::startup_trace_runtime_event(
        "vm.load.metadata.registry", elapsed_ms(metadata_registry_start));
    if (!metadata_ready || vj_vm_select_entry_module(vm, module) != VJ_RESULT_OK) {
        std::fprintf(stderr, "Error: Failed to load linked application bytecode (%d)\n", load_result);
        goto cleanup;
    }
    vj::runtime::startup_trace_runtime_event("startup.restore.module", 0.0);

    if (!has_prepared_state) {
        std::vector<uint8_t> feedback_payload;
        if (read_feedback_cache(artifact_path, module, &feedback_payload)) {
            if (!vm->runtime_profile_manager) {
                vm->runtime_profile_manager = vj_runtime_feedback_manager_create();
            }
            if (vm->runtime_profile_manager &&
                vj_runtime_feedback_restore_manager(
                    vm->runtime_profile_manager, module,
                    feedback_payload.data(), feedback_payload.size())) {
                vj::runtime::startup_trace_runtime_event("feedback.cache.restore", 0.0);
            } else {
                if (vm->runtime_profile_manager) {
                    vj_runtime_feedback_manager_destroy(vm->runtime_profile_manager);
                    vm->runtime_profile_manager = nullptr;
                }
                vj::runtime::startup_trace_runtime_event("feedback.cache.reject", 0.0);
            }
        }
    }

    // Prepared applications may enter their long-lived listener from
    // deserialize-main itself. Install the process shutdown boundary before
    // that handoff; installing it after the call would leave the listener
    // exposed to the host's default SIGTERM disposition.
    vj_runtime_clear_shutdown_request();
    vj_runtime_install_shutdown_handlers();

    if (!has_prepared_state) {
        const auto initializer_start = Clock::now();
        if (!run_initializers(vm, module)) goto cleanup;
        const double module_initialize_ms = elapsed_ms(initializer_start);
        if (metrics) metrics->module_initialize_ms = module_initialize_ms;
        vj::runtime::startup_trace_runtime_event("module.initialize", module_initialize_ms);
    } else {
        // A prepared image is the post-initializer state boundary. Replaying
        // the linked module initializer graph here defeats the snapshot
        // contract and re-executes every module before state restoration.
        // vm_load_module has already published the immutable function index
        // and predeclared the global cells; the selected state graph restores
        // the application-owned values, while deserialize-main is the only
        // process-local handoff that may run after this point.
        vj::runtime::startup_trace_runtime_event("module.initialize.skipped", 0.0);
    }

    if (has_prepared_state) {
        const auto restore_start = Clock::now();
        const VjStartupStateStatus restore_status = vj_startup_state_restore_with_feedback(
            vm, prepared_state, prepared_state_size);
        const double restore_ms = elapsed_ms(restore_start);
        vj::runtime::startup_trace_runtime_event("startup.state.restore", restore_ms);
        if (restore_status != VjStartupStateStatus::VJ_STARTUP_STATE_OK) {
            std::fprintf(stderr, "Error: Failed to restore prepared startup state (status %u)\n",
                         static_cast<unsigned>(static_cast<uint32_t>(restore_status)));
            goto cleanup;
        }
        const char* route_plan_env = std::getenv("VJ_NATIVE_ROUTE_PLAN");
        const bool prepare_route_plan =
            !route_plan_env || std::strcmp(route_plan_env, "0") != 0;
        const char* prepared_route_global =
            std::getenv("VJ_PREPARED_ROUTE_APPLICATION_GLOBAL");
        if (!prepared_route_global || prepared_route_global[0] == '\0') {
            prepared_route_global = "startupApplication";
        }
        const auto prepared_route_plan_start = Clock::now();
        const bool prepared_route_plan = prepare_route_plan &&
            vj::runtime::native_net_prepare_restored_route_plan_impl(
                prepared_route_global);
        vj::runtime::startup_trace_runtime_event(
            prepared_route_plan ? "startup.restore.route-plan" :
                                  "startup.restore.route-plan.skip",
            prepare_route_plan ? elapsed_ms(prepared_route_plan_start) : 0.0);
        vj::runtime::startup_trace_runtime_event("startup.restore.application", 0.0);
        vj::runtime::startup_trace_runtime_event("startup.restore.external.begin", 0.0);
        vj::runtime::startup_trace_runtime_event("deserialize-main.begin", 0.0);
        const auto deserialize_start = Clock::now();
        VjValue deserialize_result{};
        const VjResult deserialize_status =
            vj_vm_call(vm, "__vj_deserialize_main", nullptr, 0, &deserialize_result);
        // A long-lived prepared server may park the deserialize-main
        // activation while its listener owns the event loop. This is a
        // successful lifecycle handoff, not a failed restore. Only an actual
        // runtime/uncaught result aborts the prepared process.
        if (deserialize_status != VJ_RESULT_OK &&
            deserialize_status != VJ_RESULT_AWAIT_SUSPENDED &&
            deserialize_status != VJ_RESULT_HALTED) {
            const char* deserialize_error = vj_vm_get_error_message(vm);
            std::fprintf(stderr,
                         "Error: Prepared image deserialize-main failed (result=%d%s%s)\n",
                         static_cast<int>(deserialize_status),
                         deserialize_error && deserialize_error[0] != '\0' ? ": " : "",
                         deserialize_error && deserialize_error[0] != '\0' ? deserialize_error : "");
            goto cleanup;
        }
        // A server deserialize-main normally enters a long-lived listener
        // loop. Keep the historical duration for lifecycle diagnostics, but
        // publish an explicit return marker so startup analysis cannot mistake
        // listener lifetime for restore or readiness latency.
        vj::runtime::startup_trace_runtime_event("deserialize-main.return", 0.0);
        vj::runtime::startup_trace_runtime_event(
            "deserialize-main", elapsed_ms(deserialize_start));
        vj::runtime::startup_trace_runtime_event("startup.restore.external.end", 0.0);
    }

    if (has_prepared_state) {
        vj::runtime::startup_trace_runtime_event("startup.restore.listener", 0.0);
    }
    if (!has_prepared_state) {
        const auto run_start = Clock::now();
        // A server's top-level program can remain active until shutdown. Record
        // entry separately so startup traces do not mistake completion for
        // listener readiness.
        vj::runtime::startup_trace_runtime_event("top-level.begin", 0.0);
        const VjResult run_result = vj_vm_run(vm);
        const double top_level_run_ms = elapsed_ms(run_start);
        if (metrics) metrics->top_level_run_ms = top_level_run_ms;
        vj::runtime::startup_trace_runtime_event("top-level.run", top_level_run_ms);
        if (!execution_succeeded(run_result)) {
            std::fprintf(stderr, "Runtime error (code %d)\n", run_result);
            goto cleanup;
        }
    }

    // The event loop selects its owner queue from the active VM context.
    // vj_vm_run has restored the embedding caller by this point, so establish
    // the application VM as owner for the complete drain/rejection checkpoint.
    {
        vj::vm::VmExecutionScope execution_scope(vm);
        if (!execution_scope) goto cleanup;
        (void)vj_event_loop_drain_until_idle();
        if (has_prepared_state) {
            vj::runtime::startup_trace_runtime_event("startup.restore.service", 0.0);
        }
        unhandled_rejection = vj_js_promise_flush_unhandled_rejections();
    }
    if (unhandled_rejection) {
        std::fprintf(stderr, "Runtime error: unhandled Promise rejection\n");
        goto cleanup;
    }

    if (config.wait_for_active_servers && vj_net_has_active_servers()) {
        const auto listener_start = Clock::now();
        while (vj_net_has_active_servers() && !vj_runtime_shutdown_requested()) {
            (void)vj_net_poll_active_servers(100);
        }
        if (metrics) metrics->listener_lifetime_ms = elapsed_ms(listener_start);
        vj_net_stop_all_servers();
    }
    exit_code = 0;

cleanup:
    if (std::getenv("VJ_NATIVE_LIFECYCLE_TRACE")) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_LIFECYCLE] application-return exit_code=%d "
                     "shutdown=%d signal=%d active_servers=%d wait_for_active=%d\n",
                     exit_code,
                     vj_runtime_shutdown_requested() ? 1 : 0,
                     vj_runtime_shutdown_signal(),
                     vj_net_has_active_servers() ? 1 : 0,
                     config.wait_for_active_servers ? 1 : 0);
        std::fflush(stderr);
    }
    if (execution_trace_open) {
        vj::runtime::startup_trace_process_event("vm.execute.end", 0.0);
        execution_trace_open = false;
    }
    if (std::getenv("VJ_JSON_PROFILE")) {
        vj::runtime::native_json_profile_report();
    }
    if (vj_net_has_active_servers()) vj_net_stop_all_servers();
    // Signal-driven shutdown may bypass an individual listener stop callback.
    // Flush the opt-in HTTP percentile profile once at the owning application
    // boundary; the reporter is idempotent and the normal product path remains
    // allocation-free when VJ_HTTP_PROFILE is disabled.
    vj::runtime::native_net_http_profile_flush_impl();
    write_vm_stats(vm);
    if (exit_code == 0 && !has_prepared_state && vm->runtime_profile_manager) {
        write_feedback_cache(artifact_path, module, vm->runtime_profile_manager);
    }
    const bool lifecycle_trace = std::getenv("VJ_NATIVE_LIFECYCLE_TRACE") != nullptr;
    if (lifecycle_trace) std::fprintf(stderr, "[VJ_NATIVE_LIFECYCLE] vm.destroy.begin\n");
    vj_vm_destroy(vm);
    if (lifecycle_trace) std::fprintf(stderr, "[VJ_NATIVE_LIFECYCLE] vm.destroy.end\n");
    if (lifecycle_trace) std::fprintf(stderr, "[VJ_NATIVE_LIFECYCLE] metadata.clear.begin\n");
    vj::runtime::metadata_clear_deferred_impl();
    if (lifecycle_trace) std::fprintf(stderr, "[VJ_NATIVE_LIFECYCLE] metadata.clear.end\n");
    if (lifecycle_trace) std::fprintf(stderr, "[VJ_NATIVE_LIFECYCLE] module.destroy.begin\n");
    bc_module_destroy(module);
    if (lifecycle_trace) std::fprintf(stderr, "[VJ_NATIVE_LIFECYCLE] module.destroy.end\n");
    if (lifecycle_trace) std::fprintf(stderr, "[VJ_NATIVE_LIFECYCLE] state.free.begin\n");
    vj_startup_image_free_state(prepared_state);
    if (lifecycle_trace) std::fprintf(stderr, "[VJ_NATIVE_LIFECYCLE] state.free.end\n");
    return exit_code;
}

int vj_application_run_loaded_artifact(const char* artifact_path,
                                       BCModule* module,
                                       bool has_prepared_state,
                                       uint8_t* prepared_state,
                                       size_t prepared_state_size,
                                       const VjApplicationRunConfig* supplied_config,
                                       VjApplicationRunMetrics* metrics) {
    if (metrics) {
        *metrics = VjApplicationRunMetrics{};
    }
    if (!artifact_path || artifact_path[0] == '\0' || !module) {
        std::fprintf(stderr, "Error: A loaded application artifact is required\n");
        if (module) bc_module_destroy(module);
        vj_startup_image_free_state(prepared_state);
        return 1;
    }
    const VjApplicationRunConfig config =
        supplied_config ? *supplied_config : vj_application_run_default_config();
    return run_loaded_artifact_impl(artifact_path, module, has_prepared_state,
                                    prepared_state, prepared_state_size, config, 0.0,
                                    metrics);
}

static bool register_linked_artifact_metadata_impl(const BCModule* module) {
    if (!module) return false;
    const auto metadata_start = Clock::now();
    if (module->metadata_size > 0 &&
        !vj::runtime::metadata_register_artifact_known_identity_impl(
            module->metadata, module->metadata_size, module->metadata_identity)) {
        return false;
    }
    // Prepared state may contain typed objects owned by dependency modules.
    // Their descriptors are carried in the linked call-type graph table and
    // must be registered before state restoration resolves those objects.
    for (size_t index = 0; index < module->call_type_graph_count; ++index) {
        const BCCallTypeGraph& graph = module->call_type_graphs[index];
        if (graph.size == 24) continue;
        if (!graph.data || graph.size == 0 ||
            !vj::runtime::metadata_register_artifact_known_identity_impl(
                graph.data, graph.size, graph.identity)) {
            return false;
        }
    }
    vj::runtime::startup_trace_runtime_event(
        "vm.load.metadata.registry", elapsed_ms(metadata_start));
    return true;
}

static bool defer_linked_artifact_metadata_impl(const BCModule* module) {
    if (!module) return false;
    if (module->metadata_size > 0) {
        vj::runtime::metadata_defer_artifact_impl(
            module->metadata, module->metadata_size, module->metadata_identity);
    }
    for (size_t index = 0; index < module->call_type_graph_count; ++index) {
        const BCCallTypeGraph& graph = module->call_type_graphs[index];
        if (graph.size == 24) continue;
        if (!graph.data || graph.size == 0 || graph.identity == 0) return false;
        vj::runtime::metadata_defer_artifact_impl(graph.data, graph.size, graph.identity);
    }
    return true;
}

bool vj_application_register_linked_artifact_metadata(const BCModule* module) {
    return register_linked_artifact_metadata_impl(module);
}

bool vj_application_defer_linked_artifact_metadata(const BCModule* module) {
    return defer_linked_artifact_metadata_impl(module);
}
