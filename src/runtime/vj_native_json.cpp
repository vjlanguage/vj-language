/** @file vj_native_json.cpp */

#include "vj/runtime/vj_native_json_impl.hpp"
#include "vj/runtime/vj_native_runtime_array_impl.hpp"
#include "vj/runtime/vj_native_runtime_object_impl.hpp"
#include "vj/runtime/vj_native_runtime_roots_runtime_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/runtime/vj_native_box_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"
#include "vj/runtime/vj_native_reflect_impl.hpp"
#include "runtime/vj_native_runtime.hpp"

#include "../utils/vj_alloc.hpp"
#include "vj/json.hpp"
#include "vj/json_stdlib_impl.hpp"
#include "vj/value.hpp"
#include "vendor/yyjson/src/yyjson.h"

#include <cstring>
#include <cmath>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>

namespace vj::runtime {

namespace {

struct NativeJsonProfileState {
    std::atomic<uint64_t> calls{0};
    std::atomic<uint64_t> wrapper_fast_path{0};
    std::atomic<uint64_t> deferred_value_slots{0};
    std::atomic<uint64_t> direct_value_builds{0};
    std::atomic<uint64_t> deferred_streams{0};
    std::atomic<uint64_t> conversion_calls{0};
    std::atomic<uint64_t> conversion_ns{0};
    std::atomic<uint64_t> stringify_ns{0};
    std::atomic<uint64_t> bytes{0};
    std::atomic<uint64_t> typed_shape_cache_hits{0};
    std::atomic<uint64_t> typed_shape_cache_misses{0};
    std::atomic<uint64_t> typed_row_layout_fast_paths{0};
    std::atomic<uint64_t> typed_row_sidecar_reserves{0};
    std::atomic<uint64_t> typed_row_sidecar_growths{0};
    std::atomic<uint64_t> typed_row_byte_sidecar_growths{0};
    std::atomic<uint64_t> response_array_handle_fast_paths{0};
    std::atomic<uint64_t> response_array_direct_handle_fast_paths{0};
    std::atomic<uint64_t> typed_db_row_direct_handle_fast_paths{0};
    std::atomic<uint64_t> typed_db_compact_array_allocations{0};
    std::atomic<uint64_t> typed_db_compact_array_promotions{0};
    std::atomic<uint64_t> typed_db_row_ownership_elisions{0};
    std::atomic<uint64_t> typed_db_row_field_slot_elisions{0};
    std::atomic<uint64_t> typed_db_row_descriptor_elisions{0};
    std::atomic<uint64_t> typed_db_compact_sidecar_fast_resets{0};
    std::atomic<uint64_t> typed_array_exact_size_fast_paths{0};
    std::atomic<uint64_t> response_writer_reservations{0};
    std::atomic<uint64_t> response_writer_capacity_growths{0};
    std::atomic<uint64_t> typed_db_row_streams{0};
    std::atomic<uint64_t> typed_db_row_stream_rows{0};
};

NativeJsonProfileState& native_json_profile_state() {
    static NativeJsonProfileState state;
    return state;
}

bool native_json_profile_enabled() {
    static const bool enabled = [] {
        const char* value = std::getenv("VJ_JSON_PROFILE");
        return value && std::strcmp(value, "0") != 0;
    }();
    return enabled;
}

void native_json_profile_report_impl() {
    if (!native_json_profile_enabled()) return;
    NativeJsonProfileState& state = native_json_profile_state();
    const uint64_t calls = state.calls.load(std::memory_order_relaxed);
    const uint64_t conversion_calls = state.conversion_calls.load(std::memory_order_relaxed);
    const uint64_t conversion_ns = state.conversion_ns.load(std::memory_order_relaxed);
    const uint64_t stringify_ns = state.stringify_ns.load(std::memory_order_relaxed);
    const uint64_t bytes = state.bytes.load(std::memory_order_relaxed);
    std::fprintf(stderr,
                 "[VJ_JSON_PROFILE] calls=%llu wrapper_fast_path=%llu "
                 "deferred_value_slots=%llu "
                 "direct_value_builds=%llu "
                 "deferred_streams=%llu "
                 "typed_shape_cache_hits=%llu typed_shape_cache_misses=%llu "
                 "typed_row_layout_fast_paths=%llu typed_row_sidecar_reserves=%llu "
                 "typed_row_sidecar_growths=%llu typed_row_byte_sidecar_growths=%llu "
                 "response_array_handle_fast_paths=%llu "
                 "response_array_direct_handle_fast_paths=%llu "
                 "typed_db_row_direct_handle_fast_paths=%llu "
                 "typed_db_compact_array_allocations=%llu "
                 "typed_db_compact_array_promotions=%llu "
                 "typed_db_row_ownership_elisions=%llu "
                 "typed_db_row_field_slot_elisions=%llu "
                 "typed_db_row_descriptor_elisions=%llu "
                 "typed_db_compact_sidecar_fast_resets=%llu "
                 "typed_array_exact_size_fast_paths=%llu "
                 "response_writer_reservations=%llu "
                 "response_writer_capacity_growths=%llu "
                 "typed_db_row_streams=%llu typed_db_row_stream_rows=%llu "
                 "conversion_calls=%llu conversion_avg_ms=%.6f "
                 "stringify_avg_ms=%.6f bytes_last_total=%llu\n",
                 static_cast<unsigned long long>(calls),
                 static_cast<unsigned long long>(state.wrapper_fast_path.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.deferred_value_slots.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.direct_value_builds.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.deferred_streams.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_shape_cache_hits.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_shape_cache_misses.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_row_layout_fast_paths.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_row_sidecar_reserves.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_row_sidecar_growths.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_row_byte_sidecar_growths.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.response_array_handle_fast_paths.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(
                     state.response_array_direct_handle_fast_paths.load(
                         std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_db_row_direct_handle_fast_paths.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_db_compact_array_allocations.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_db_compact_array_promotions.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_db_row_ownership_elisions.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_db_row_field_slot_elisions.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_db_row_descriptor_elisions.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(
                     state.typed_db_compact_sidecar_fast_resets.load(
                         std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_array_exact_size_fast_paths.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.response_writer_reservations.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.response_writer_capacity_growths.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_db_row_streams.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(state.typed_db_row_stream_rows.load(
                     std::memory_order_relaxed)),
                 static_cast<unsigned long long>(conversion_calls),
                 conversion_calls == 0 ? 0.0
                                       : static_cast<double>(conversion_ns) /
                                             static_cast<double>(conversion_calls) / 1'000'000.0,
                 calls == 0 ? 0.0
                            : static_cast<double>(stringify_ns) /
                                  static_cast<double>(calls) / 1'000'000.0,
                 static_cast<unsigned long long>(bytes));
}

void native_json_profile_note_deferred_value_slot() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().deferred_value_slots.fetch_add(1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_shape_cache_hit_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_shape_cache_hits.fetch_add(1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_shape_cache_miss_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_shape_cache_misses.fetch_add(1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_row_layout_fast_path_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_row_layout_fast_paths.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_row_sidecar_reserve_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_row_sidecar_reserves.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_row_sidecar_growth_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_row_sidecar_growths.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_response_array_handle_fast_path_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().response_array_handle_fast_paths.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_response_array_direct_handle_fast_path_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().response_array_direct_handle_fast_paths.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_db_compact_array_allocation_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_db_compact_array_allocations.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_db_compact_array_promotion_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_db_compact_array_promotions.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_db_row_ownership_elision_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_db_row_ownership_elisions.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_db_row_field_slot_elision_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_db_row_field_slot_elisions.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_db_row_descriptor_elision_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_db_row_descriptor_elisions.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_db_compact_sidecar_fast_reset_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_db_compact_sidecar_fast_resets.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_array_exact_size_fast_path_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_array_exact_size_fast_paths.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_response_writer_reservation_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().response_writer_reservations.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_response_writer_capacity_growth_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().response_writer_capacity_growths.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_db_row_stream_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_db_row_streams.fetch_add(1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_db_row_stream_row_local() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_db_row_stream_rows.fetch_add(1, std::memory_order_relaxed);
}

void native_json_typed_shape_profile_reset_local() {
    NativeJsonProfileState& state = native_json_profile_state();
    state.typed_shape_cache_hits.store(0, std::memory_order_relaxed);
    state.typed_shape_cache_misses.store(0, std::memory_order_relaxed);
    state.typed_row_layout_fast_paths.store(0, std::memory_order_relaxed);
    state.typed_row_sidecar_reserves.store(0, std::memory_order_relaxed);
    state.typed_row_sidecar_growths.store(0, std::memory_order_relaxed);
    state.typed_row_byte_sidecar_growths.store(0, std::memory_order_relaxed);
    state.response_array_handle_fast_paths.store(0, std::memory_order_relaxed);
    state.response_array_direct_handle_fast_paths.store(0, std::memory_order_relaxed);
    state.typed_db_row_direct_handle_fast_paths.store(0, std::memory_order_relaxed);
    state.typed_db_compact_array_allocations.store(0, std::memory_order_relaxed);
    state.typed_db_compact_array_promotions.store(0, std::memory_order_relaxed);
    state.typed_db_row_ownership_elisions.store(0, std::memory_order_relaxed);
    state.typed_db_row_field_slot_elisions.store(0, std::memory_order_relaxed);
    state.typed_db_row_descriptor_elisions.store(0, std::memory_order_relaxed);
    state.typed_db_compact_sidecar_fast_resets.store(0, std::memory_order_relaxed);
    state.typed_array_exact_size_fast_paths.store(0, std::memory_order_relaxed);
    state.response_writer_reservations.store(0, std::memory_order_relaxed);
    state.response_writer_capacity_growths.store(0, std::memory_order_relaxed);
    state.typed_db_row_streams.store(0, std::memory_order_relaxed);
    state.typed_db_row_stream_rows.store(0, std::memory_order_relaxed);
}

NativeJsonTypedShapeProfile native_json_typed_shape_profile_snapshot_local() {
    NativeJsonProfileState& state = native_json_profile_state();
    return {
        state.typed_shape_cache_hits.load(std::memory_order_relaxed),
        state.typed_shape_cache_misses.load(std::memory_order_relaxed),
        state.typed_row_layout_fast_paths.load(std::memory_order_relaxed),
        state.typed_row_sidecar_reserves.load(std::memory_order_relaxed),
        state.typed_row_sidecar_growths.load(std::memory_order_relaxed),
        state.typed_row_byte_sidecar_growths.load(std::memory_order_relaxed),
        state.response_array_handle_fast_paths.load(std::memory_order_relaxed),
        state.response_array_direct_handle_fast_paths.load(std::memory_order_relaxed),
        state.typed_db_row_direct_handle_fast_paths.load(std::memory_order_relaxed),
        state.typed_db_compact_array_allocations.load(std::memory_order_relaxed),
        state.typed_db_compact_array_promotions.load(std::memory_order_relaxed),
        state.typed_db_row_ownership_elisions.load(std::memory_order_relaxed),
        state.typed_db_row_field_slot_elisions.load(std::memory_order_relaxed),
        state.typed_db_row_descriptor_elisions.load(std::memory_order_relaxed),
        state.typed_db_compact_sidecar_fast_resets.load(std::memory_order_relaxed),
        state.typed_array_exact_size_fast_paths.load(std::memory_order_relaxed),
        state.response_writer_reservations.load(std::memory_order_relaxed),
        state.response_writer_capacity_growths.load(std::memory_order_relaxed),
        state.typed_db_row_streams.load(std::memory_order_relaxed),
        state.typed_db_row_stream_rows.load(std::memory_order_relaxed),
    };
}

VjNativeString* empty_string() {
    return native_make_string_cstr_impl("");
}

VjNativeString* text_from_owned_json(char* text) {
    if (!text) return empty_string();
    size_t const length = std::strlen(text);
    VjNativeString* result = native_make_string_impl(text, length);
    vj_heap_free(text);
    return result ? result : empty_string();
}

VjNativeString* text_from_owned_json(char* text, size_t length) {
    if (!text) return empty_string();
    VjNativeString* result = native_make_string_impl(text, length);
    vj_heap_free(text);
    return result ? result : empty_string();
}

VjNativeString* text_from_json_value(const VjJsonValue* value) {
    return value ? text_from_owned_json(vj_json_stringify(value)) : empty_string();
}

VjNativeString* default_text(const char* text) {
    return native_make_string_cstr_impl(text ? text : "");
}

bool native_json_ascii_case_equal(const char* left, size_t left_length,
                                  const char* right, size_t right_length) {
    if (!left || !right || left_length != right_length) return false;
    for (size_t index = 0; index < left_length; ++index) {
        unsigned char left_byte = static_cast<unsigned char>(left[index]);
        unsigned char right_byte = static_cast<unsigned char>(right[index]);
        if (left_byte >= 0x80 || right_byte >= 0x80) return false;
        if (left_byte >= 'A' && left_byte <= 'Z') {
            left_byte = static_cast<unsigned char>(left_byte + ('a' - 'A'));
        }
        if (right_byte >= 'A' && right_byte <= 'Z') {
            right_byte = static_cast<unsigned char>(right_byte + ('a' - 'A'));
        }
        if (left_byte != right_byte) return false;
    }
    return true;
}

VjValue value_from_bits(int64_t bits) {
    VjValue value{};
    value.bits = static_cast<uint64_t>(bits);
    return value;
}

yyjson_doc* read_doc(const VjNativeString* json) {
    return yyjson_read(json ? json->chars : "", json ? static_cast<size_t>(json->length) : 0, 0);
}

VjNativeString* write_doc(yyjson_doc* doc, yyjson_write_flag flags) {
    if (!doc) return empty_string();
    size_t length = 0;
    char* text = yyjson_write(doc, flags, &length);
    yyjson_doc_free(doc);
    if (!text) return empty_string();
    VjNativeString* result = native_make_string_impl(text, length);
    vj_heap_free(text);
    return result ? result : empty_string();
}

}  // namespace

void native_json_profile_register_report() {
    static const bool registered = [] {
        if (native_json_profile_enabled()) std::atexit(native_json_profile_report_impl);
        return true;
    }();
    (void)registered;
}

void native_json_profile_note_typed_shape_cache_hit() {
    native_json_profile_note_typed_shape_cache_hit_local();
}

void native_json_profile_note_typed_shape_cache_miss() {
    native_json_profile_note_typed_shape_cache_miss_local();
}

void native_json_profile_note_typed_row_layout_fast_path() {
    native_json_profile_note_typed_row_layout_fast_path_local();
}

void native_json_profile_note_typed_row_sidecar_reserve() {
    native_json_profile_note_typed_row_sidecar_reserve_local();
}

void native_json_profile_note_typed_row_sidecar_growth() {
    native_json_profile_note_typed_row_sidecar_growth_local();
}

void native_json_profile_note_typed_row_byte_sidecar_growth() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_row_byte_sidecar_growths.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_response_array_handle_fast_path() {
    native_json_profile_note_response_array_handle_fast_path_local();
}

void native_json_profile_note_response_array_direct_handle_fast_path() {
    native_json_profile_note_response_array_direct_handle_fast_path_local();
}

void native_json_profile_note_typed_db_row_direct_handle_fast_path() {
    if (!native_json_profile_enabled()) return;
    native_json_profile_state().typed_db_row_direct_handle_fast_paths.fetch_add(
        1, std::memory_order_relaxed);
}

void native_json_profile_note_typed_db_compact_array_allocation() {
    native_json_profile_note_typed_db_compact_array_allocation_local();
}

void native_json_profile_note_typed_db_compact_array_promotion() {
    native_json_profile_note_typed_db_compact_array_promotion_local();
}

void native_json_profile_note_typed_db_row_ownership_elision() {
    native_json_profile_note_typed_db_row_ownership_elision_local();
}

void native_json_profile_note_typed_db_row_field_slot_elision() {
    native_json_profile_note_typed_db_row_field_slot_elision_local();
}

void native_json_profile_note_typed_db_row_descriptor_elision() {
    native_json_profile_note_typed_db_row_descriptor_elision_local();
}

void native_json_profile_note_typed_db_compact_sidecar_fast_reset() {
    native_json_profile_note_typed_db_compact_sidecar_fast_reset_local();
}

void native_json_profile_note_typed_array_exact_size_fast_path() {
    native_json_profile_note_typed_array_exact_size_fast_path_local();
}

void native_json_profile_note_response_writer_reservation() {
    native_json_profile_note_response_writer_reservation_local();
}

void native_json_profile_note_response_writer_capacity_growth() {
    native_json_profile_note_response_writer_capacity_growth_local();
}

void native_json_profile_note_typed_db_row_stream() {
    native_json_profile_note_typed_db_row_stream_local();
}

void native_json_profile_note_typed_db_row_stream_row() {
    native_json_profile_note_typed_db_row_stream_row_local();
}

void native_json_typed_shape_profile_reset_impl() {
    native_json_typed_shape_profile_reset_local();
}

NativeJsonTypedShapeProfile native_json_typed_shape_profile_snapshot_impl() {
    return native_json_typed_shape_profile_snapshot_local();
}

VjNativeString* native_builtin_json_parse_impl(const VjNativeString* json) {
    return write_doc(read_doc(json), YYJSON_WRITE_NOFLAG);
}

VjNativeString* native_builtin_json_stringify_impl(const VjNativeString* json) {
    return native_builtin_json_parse_impl(json);
}

VjNativeString* native_builtin_json_pretty_impl(const VjNativeString* json) {
    return write_doc(read_doc(json), YYJSON_WRITE_PRETTY);
}

bool native_builtin_json_is_valid_impl(const VjNativeString* json) {
    yyjson_doc* doc = read_doc(json);
    if (!doc) return false;
    yyjson_doc_free(doc);
    return true;
}

VjNativeString* native_builtin_json_keys_impl(const VjNativeString* json) {
    yyjson_doc* doc = read_doc(json);
    if (!doc) return default_text("[]");
    yyjson_val* root = yyjson_doc_get_root(doc);
    if (!root || !yyjson_is_obj(root)) {
        yyjson_doc_free(doc);
        return default_text("[]");
    }
    yyjson_mut_doc* out_doc = yyjson_mut_doc_new(nullptr);
    yyjson_mut_val* out_arr = out_doc ? yyjson_mut_arr(out_doc) : nullptr;
    if (!out_doc || !out_arr) {
        if (out_doc) yyjson_mut_doc_free(out_doc);
        yyjson_doc_free(doc);
        return default_text("[]");
    }
    yyjson_mut_doc_set_root(out_doc, out_arr);
    yyjson_obj_iter iter = yyjson_obj_iter_with(root);
    yyjson_val* key = nullptr;
    while ((key = yyjson_obj_iter_next(&iter))) {
        const char* text = yyjson_get_str(key);
        yyjson_mut_val* copy = yyjson_mut_strncpy(out_doc, text ? text : "", yyjson_get_len(key));
        if (copy) yyjson_mut_arr_append(out_arr, copy);
    }
    size_t length = 0;
    char* text = yyjson_mut_write(out_doc, YYJSON_WRITE_NOFLAG, &length);
    yyjson_mut_doc_free(out_doc);
    yyjson_doc_free(doc);
    if (!text) return default_text("[]");
    VjNativeString* result = native_make_string_impl(text, length);
    vj_heap_free(text);
    return result ? result : default_text("[]");
}

VjNativeString* native_builtin_json_values_impl(const VjNativeString* json) {
    yyjson_doc* doc = read_doc(json);
    if (!doc) return default_text("[]");
    yyjson_val* root = yyjson_doc_get_root(doc);
    if (!root || !yyjson_is_obj(root)) {
        yyjson_doc_free(doc);
        return default_text("[]");
    }
    yyjson_mut_doc* out_doc = yyjson_mut_doc_new(nullptr);
    yyjson_mut_val* out_arr = out_doc ? yyjson_mut_arr(out_doc) : nullptr;
    if (!out_doc || !out_arr) {
        if (out_doc) yyjson_mut_doc_free(out_doc);
        yyjson_doc_free(doc);
        return default_text("[]");
    }
    yyjson_mut_doc_set_root(out_doc, out_arr);
    yyjson_obj_iter iter = yyjson_obj_iter_with(root);
    yyjson_val* key = nullptr;
    while ((key = yyjson_obj_iter_next(&iter))) {
        yyjson_val* value = yyjson_obj_iter_get_val(key);
        yyjson_mut_val* copy = value ? yyjson_val_mut_copy(out_doc, value) : nullptr;
        if (copy) yyjson_mut_arr_append(out_arr, copy);
    }
    size_t length = 0;
    char* text = yyjson_mut_write(out_doc, YYJSON_WRITE_NOFLAG, &length);
    yyjson_mut_doc_free(out_doc);
    yyjson_doc_free(doc);
    if (!text) return default_text("[]");
    VjNativeString* result = native_make_string_impl(text, length);
    vj_heap_free(text);
    return result ? result : default_text("[]");
}

VjNativeString* native_builtin_json_get_impl(const VjNativeString* json,
                                             const VjNativeString* path) {
    VjJsonResult parsed =
        vj_json_parse_n(json ? json->chars : "", json ? static_cast<size_t>(json->length) : 0);
    if (!parsed.value) return empty_string();
    VjJsonValue* child = vj_json_get_path(parsed.value, path ? path->chars : "");
    VjNativeString* result = text_from_json_value(child);
    vj_json_free(child);
    vj_json_result_free(&parsed);
    return result;
}

int64_t native_builtin_json_get_int_impl(const VjNativeString* json,
                                         const VjNativeString* path) {
    VjJsonResult parsed =
        vj_json_parse_n(json ? json->chars : "", json ? static_cast<size_t>(json->length) : 0);
    if (!parsed.value) return 0;
    VjJsonValue* child = vj_json_get_path(parsed.value, path ? path->chars : "");
    int64_t const result =
        (child && vj_json_is_number(child)) ? static_cast<int64_t>(vj_json_get_number(child)) : 0;
    vj_json_free(child);
    vj_json_result_free(&parsed);
    return result;
}

VjNativeString* native_builtin_json_set_impl(const VjNativeString* json,
                                             const VjNativeString* key,
                                             const VjNativeString* value) {
    VjJsonResult parsed =
        vj_json_parse_n(json ? json->chars : "", json ? static_cast<size_t>(json->length) : 0);
    VjJsonValue* root = parsed.value;
    if (!root || !vj_json_is_object(root)) {
        vj_json_result_free(&parsed);
        root = vj_json_object();
    }
    VjJsonResult const value_parsed =
        vj_json_parse_n(value ? value->chars : "", value ? static_cast<size_t>(value->length) : 0);
    VjJsonValue* item = value_parsed.value;
    if (!item) {
        item = vj_json_string_n(value ? value->chars : "", value ? static_cast<size_t>(value->length) : 0);
    }
    if (!root || !item || !vj_json_object_set(root, key ? key->chars : "", item)) {
        vj_json_free(root);
        if (value_parsed.value != item) vj_json_free(item);
        return native_make_string_cstr_impl("{}");
    }
    VjNativeString* result = text_from_owned_json(vj_json_stringify(root));
    vj_json_free(root);
    return result;
}

bool native_builtin_json_has_impl(const VjNativeString* json, const VjNativeString* key) {
    VjJsonResult parsed =
        vj_json_parse_n(json ? json->chars : "", json ? static_cast<size_t>(json->length) : 0);
    if (!parsed.value) return false;
    VjJsonValue* child = vj_json_get_path(parsed.value, key ? key->chars : "");
    bool const result = child != nullptr;
    vj_json_free(child);
    vj_json_result_free(&parsed);
    return result;
}

int64_t native_builtin_json_parse_value_impl(const VjNativeString* json) {
    VjJsonResult parsed =
        vj_json_parse_n(json ? json->chars : "", json ? static_cast<size_t>(json->length) : 0);
    if (!parsed.value) return native_null_bits_impl();
    int64_t const result = native_json_decode_value_impl(parsed.value);
    vj_json_result_free(&parsed);
    return native_json_track_value_impl(result);
}

int64_t native_json_decode_value_impl(const VjJsonValue* value) {
    if (!value || vj_json_is_null(value)) return native_null_bits_impl();
    if (vj_json_is_bool(value)) {
        return native_box_bool_value_impl(vj_json_get_bool(value));
    }
    if (vj_json_is_number(value)) {
        double const number = vj_json_get_number(value);
        double integral = 0.0;
        if (std::modf(number, &integral) == 0.0 &&
            integral >= -(double)(INT64_C(1) << 47) &&
            integral < (double)(INT64_C(1) << 47)) {
            return native_box_int_value_impl(static_cast<int64_t>(integral));
        }
        uint64_t bits = 0;
        std::memcpy(&bits, &number, sizeof(bits));
        return static_cast<int64_t>(bits);
    }
    if (vj_json_is_string(value)) {
        const char* text = vj_json_get_string(value);
        VjNativeString* string = native_make_string_impl(
            text ? text : "", vj_json_get_string_length(value));
        if (!string) return native_null_bits_impl();
        int64_t const result = vj_box_string_value(string);
        vj_heap_free(string);
        return result;
    }
    if (vj_json_is_array(value)) {
        int64_t result = native_array_new_sized_impl(0);
        if (!result) return native_null_bits_impl();
        size_t const length = vj_json_array_length(value);
        for (size_t index = 0; index < length; ++index) {
            VjJsonValue* child = vj_json_array_get(value, index);
            int64_t const child_bits = native_json_decode_value_impl(child);
            vj_json_free(child);
            result = native_array_push_impl(result, child_bits);
            if (!result) {
                return native_null_bits_impl();
            }
        }
        return result;
    }
    if (vj_json_is_object(value)) {
        int64_t const result = vj_builtin_json_object_new_value();
        if (!result) return native_null_bits_impl();
        const VjValue object_value = value_from_bits(result);
        // This wrapper is registered in the native boxed-object registry and
        // is owned by the current native request scope. The VM-facing
        // vj_is_json predicate additionally requires VM GC registration, so
        // using it here rejects a valid freshly decoded native JSON value
        // before it can cross the fixed-frame boundary.
        VjJsonObject* wrapper = nullptr;
        if ((object_value.bits & (QNAN_TAG_MASK | TAG_MASK)) ==
                (QNAN | (static_cast<uint64_t>(VJ_TAG_OBJECT) << TAG_SHIFT))) {
            auto* const candidate = reinterpret_cast<VjJsonObject*>(
                object_value.bits & PAYLOAD_MASK);
            if (candidate && candidate->obj.type == VJ_OBJ_JSON) wrapper = candidate;
        }
        if (!wrapper || !wrapper->json) return native_null_bits_impl();
        VjJsonValue* target = wrapper->json;
        // Preserve recursive VJ-value conversion, but carry each original key
        // together with its child; C-string lookup loses embedded NUL bytes.
        const bool stored = vj::stdlib::vj_json_object_visit_impl(value, target,
            [](void* context, const char* key, size_t key_length, const VjJsonValue* child) {
                const int64_t child_bits = native_json_decode_value_impl(child);
                VjJsonValue* encoded = nullptr;
                if (!native_json_encode_value_impl(child_bits, &encoded) || !encoded) return false;
                return vj::stdlib::vj_json_object_set_key_n_impl(
                    static_cast<VjJsonValue*>(context), key, key_length, encoded);
            });
        if (!stored) return native_null_bits_impl();
        return result;
    }
    return native_null_bits_impl();
}

int64_t native_builtin_json_clone_value_impl(int64_t value_bits) {
    VjJsonValue* json = nullptr;
    if (!native_json_encode_value_impl(value_bits, &json) || !json) {
        return native_null_bits_impl();
    }
    int64_t const result = native_json_decode_value_impl(json);
    vj_json_free(json);
    return native_json_track_value_impl(result);
}

static bool native_json_value_is_aggregate_impl(int64_t value_bits) {
    const VjValue value = value_from_bits(value_bits);
    return native_array_is_handle_impl(value_bits) || vj_is_array(value) ||
           vj_is_object(value) || vj_is_json(value);
}

static bool native_clone_dynamic_value_impl(int64_t value_bits, int64_t* out);

static bool native_clone_json_wrapper_impl(int64_t source_bits, int64_t* out) {
    if (!out) return false;
    VjValue const source_value = value_from_bits(source_bits);
    if (!vj_is_json(source_value)) return false;
    VjJsonObject* const source = vj_as_json(source_value);
    if (!source || !source->json) return false;

    int64_t const clone_bits = native_json_wrap_handle_impl(vj_json_clone(source->json));
    if (!clone_bits) return false;
    VjJsonObject* const clone = vj_as_json(value_from_bits(clone_bits));
    if (!clone) return false;
    for (size_t index = 0; index < source->dynamic_count; ++index) {
        VjString* const key = source->dynamic_keys ? source->dynamic_keys[index] : nullptr;
        if (!key || !source->dynamic_values) return false;
        int64_t const source_field = static_cast<int64_t>(source->dynamic_values[index].bits);
        int64_t cloned_field = source_field;
        if (native_json_value_is_aggregate_impl(source_field) &&
            !native_clone_dynamic_value_impl(source_field, &cloned_field)) {
            return false;
        }
        if (!native_json_set_wrapper_dynamic_field_impl(clone, key->chars, cloned_field)) {
            if (cloned_field != source_field) {
                native_runtime_release_returned_value_impl(cloned_field);
            }
            return false;
        }
        if (cloned_field != source_field) {
            native_runtime_release_returned_value_impl(cloned_field);
        }
    }
    *out = native_json_track_value_impl(clone_bits);
    return true;
}

static bool native_clone_dynamic_array_impl(int64_t source_bits, int64_t* out) {
    if (!out || !native_array_is_handle_impl(source_bits)) return false;
    int64_t const length = native_array_len_impl(source_bits);
    if (length < 0) return false;
    int64_t const clone = native_array_new_sized_impl(0);
    if (!clone) return false;
    for (int64_t index = 0; index < length; ++index) {
        int64_t const source_value = native_array_get_value_impl(source_bits, index);
        int64_t cloned_value = source_value;
        if (native_json_value_is_aggregate_impl(source_value) &&
            !native_clone_dynamic_value_impl(source_value, &cloned_value)) {
            native_runtime_release_returned_value_impl(source_value);
            return false;
        }
        if (native_array_push_impl(clone, cloned_value) != clone) {
            native_runtime_release_returned_value_impl(source_value);
            if (cloned_value != source_value) {
                native_runtime_release_returned_value_impl(cloned_value);
            }
            return false;
        }
        native_runtime_release_returned_value_impl(source_value);
        if (cloned_value != source_value) {
            native_runtime_release_returned_value_impl(cloned_value);
        }
    }
    *out = native_json_track_value_impl(clone);
    return true;
}

static bool native_clone_dynamic_object_impl(int64_t source_bits, int64_t* out) {
    if (!out || !native_json_is_legacy_object_handle_impl(source_bits)) return false;
    int64_t const field_count = native_rt_object_field_count_impl(source_bits);
    int64_t const type_id = native_rt_object_type_id_impl(source_bits);
    if (field_count < 0) return false;
    int64_t const clone = native_rt_object_new_typed_impl(field_count, type_id);
    if (!clone) return false;
    for (int64_t index = 0; index < field_count; ++index) {
        VjNativeString* const name = native_rt_object_get_field_name_impl(source_bits, index);
        if (!name || native_rt_object_set_field_name_impl(clone, index, name->chars) != clone) {
            if (name) vj_heap_free(name);
            return false;
        }
        vj_heap_free(name);

        int64_t const source_value = native_rt_object_get_field_impl(source_bits, index);
        int64_t cloned_value = source_value;
        if (native_json_value_is_aggregate_impl(source_value) &&
            !native_clone_dynamic_value_impl(source_value, &cloned_value)) {
            native_runtime_release_returned_value_impl(source_value);
            return false;
        }
        if (native_rt_object_set_field_impl(clone, index, cloned_value) != clone) {
            native_runtime_release_returned_value_impl(source_value);
            if (cloned_value != source_value) {
                native_runtime_release_returned_value_impl(cloned_value);
            }
            return false;
        }
        native_runtime_release_returned_value_impl(source_value);
        if (cloned_value != source_value) {
            native_runtime_release_returned_value_impl(cloned_value);
        }
    }
    *out = native_json_track_value_impl(clone);
    return true;
}

static bool native_clone_dynamic_value_impl(int64_t value_bits, int64_t* out) {
    if (!out) return false;
    if (native_array_is_handle_impl(value_bits)) {
        return native_clone_dynamic_array_impl(value_bits, out);
    }
    if (native_json_is_legacy_object_handle_impl(value_bits)) {
        return native_clone_dynamic_object_impl(value_bits, out);
    }
    if (vj_is_json(value_from_bits(value_bits))) {
        VjJsonObject* const wrapper = vj_as_json(value_from_bits(value_bits));
        if (wrapper && wrapper->dynamic_count > 0) {
            return native_clone_json_wrapper_impl(value_bits, out);
        }
    }
    return false;
}

static int64_t native_json_clone_returned_value_impl(int64_t value_bits) {
    int64_t dynamic_clone = 0;
    if (native_clone_dynamic_value_impl(value_bits, &dynamic_clone)) {
        return dynamic_clone;
    }
    return native_json_value_is_aggregate_impl(value_bits)
        ? native_builtin_json_clone_value_impl(value_bits)
        : value_bits;
}

int64_t native_builtin_json_merge_value_impl(int64_t base_bits, int64_t override_bits) {
    VjJsonValue* base = nullptr;
    VjJsonValue* override_value = nullptr;
    if (!native_json_encode_value_impl(base_bits, &base) || !base) {
        return native_null_bits_impl();
    }
    if (!native_json_encode_value_impl(override_bits, &override_value) || !override_value) {
        vj_json_free(base);
        return native_null_bits_impl();
    }
    VjJsonValue* merged = vj_json_merge_values(base, override_value);
    vj_json_free(base);
    vj_json_free(override_value);
    if (!merged) return native_null_bits_impl();
    int64_t const result = native_json_decode_value_impl(merged);
    vj_json_free(merged);
    return native_json_track_value_impl(result);
}

void NativeJsonBufferDeleter::operator()(char* data) const noexcept {
    vj_heap_free(data);
}

bool native_builtin_json_stringify_value_owned_impl(int64_t value_bits,
                                                     NativeJsonBuffer* output) {
    if (!output) return false;
    output->bytes.reset();
    output->length = 0;
    native_json_profile_register_report();
    NativeJsonProfileState* profile = native_json_profile_enabled()
        ? &native_json_profile_state()
        : nullptr;
    const auto stringify_started = std::chrono::steady_clock::now();
    if (profile) profile->calls.fetch_add(1, std::memory_order_relaxed);
    // A JSON wrapper with no VJ-side dynamic fields already owns the exact
    // yyjson tree that is being serialized.  Avoid cloning that tree through
    // native_json_encode_value_impl.  A wrapper with deferred typed slots gets
    // a direct same-document reconstruction when its shape is supported;
    // unsupported dynamic shapes retain the general conversion boundary.
    VjValue const value = value_from_bits(value_bits);
    if (vj_is_json(value)) {
        VjJsonObject* wrapped = vj_as_json(value);
        if (wrapped && wrapped->json && wrapped->dynamic_count == 0) {
            if (profile) profile->wrapper_fast_path.fetch_add(1, std::memory_order_relaxed);
            size_t length = 0;
            char* const text = vj_json_stringify_n(wrapped->json, &length);
            if (!text) return false;
            output->bytes.reset(text);
            output->length = length;
            if (profile) {
                profile->stringify_ns.fetch_add(
                    static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                        std::chrono::steady_clock::now() - stringify_started).count()),
                    std::memory_order_relaxed);
                profile->bytes.fetch_add(static_cast<uint64_t>(output->size()),
                                         std::memory_order_relaxed);
            }
            return true;
        }
        if (wrapped && wrapped->json && wrapped->dynamic_count > 0) {
            if (native_json_stream_deferred_wrapper_impl(value_bits, output)) {
                if (profile) profile->deferred_streams.fetch_add(1, std::memory_order_relaxed);
                if (profile) {
                    profile->stringify_ns.fetch_add(
                        static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now() - stringify_started).count()),
                        std::memory_order_relaxed);
                    profile->bytes.fetch_add(static_cast<uint64_t>(output->size()),
                                             std::memory_order_relaxed);
                }
                return true;
            }
            VjJsonValue* direct = nullptr;
            if (native_json_encode_deferred_wrapper_impl(value_bits, &direct) && direct) {
                if (profile) profile->direct_value_builds.fetch_add(1, std::memory_order_relaxed);
                size_t length = 0;
                char* const text = vj_json_stringify_n(direct, &length);
                vj_json_free(direct);
                if (!text) return false;
                output->bytes.reset(text);
                output->length = length;
                if (profile) {
                    profile->stringify_ns.fetch_add(
                        static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now() - stringify_started).count()),
                        std::memory_order_relaxed);
                    profile->bytes.fetch_add(static_cast<uint64_t>(output->size()),
                                             std::memory_order_relaxed);
                }
                return true;
            }
        }
    }

    const auto conversion_started = std::chrono::steady_clock::now();
    VjJsonValue* json = nullptr;
    if (!native_json_encode_value_impl(value_bits, &json) || !json) return false;
    if (profile) {
        profile->conversion_calls.fetch_add(1, std::memory_order_relaxed);
        profile->conversion_ns.fetch_add(
            static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - conversion_started).count()),
            std::memory_order_relaxed);
    }
    size_t length = 0;
    char* const text = vj_json_stringify_n(json, &length);
    if (!text) {
        vj_json_free(json);
        return false;
    }
    output->bytes.reset(text);
    output->length = length;
    vj_json_free(json);
    if (profile) {
        profile->stringify_ns.fetch_add(
            static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - stringify_started).count()),
            std::memory_order_relaxed);
        profile->bytes.fetch_add(static_cast<uint64_t>(output->size()),
                                 std::memory_order_relaxed);
    }
    return true;
}

VjNativeString* native_builtin_json_stringify_value_impl(int64_t value_bits) {
    NativeJsonBuffer output;
    if (!native_builtin_json_stringify_value_owned_impl(value_bits, &output)) {
        return empty_string();
    }
    return native_make_string_impl(output.data(), output.size());
}

VjNativeString* native_builtin_json_text_value_impl(int64_t value_bits) {
    return native_unbox_string_value_impl(value_bits);
}

int64_t native_builtin_json_object_get_object_impl(int64_t object_bits,
                                                   const VjNativeString* key) {
    if (!native_json_is_legacy_object_handle_impl(object_bits)) {
        VjValue const object_value = value_from_bits(object_bits);
        VjJsonObject* wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
        VjJsonValue const* target = wrapper ? wrapper->json : nullptr;
        if (wrapper && target && vj_json_is_object(target)) {
            const char* key_chars = key ? key->chars : "";
            int64_t dynamic_field = 0;
            if (native_json_get_wrapper_dynamic_field_impl(wrapper, key_chars, &dynamic_field)) {
                VjValue const dynamic_value = value_from_bits(dynamic_field);
                if (vj_is_json(dynamic_value)) {
                    VjJsonObject const* dynamic_object = vj_as_json(dynamic_value);
                    if (dynamic_object && dynamic_object->json &&
                        vj_json_is_object(dynamic_object->json)) {
                        return native_track_returned_aggregate_impl(dynamic_field);
                    }
                }
            } else {
                VjJsonValue* child = vj_json_object_get(target, key_chars);
                if (child && vj_json_is_object(child)) {
                    // The child wrapper returned by vj_json_object_get borrows the
                    // parent document. Clone only this nested object so the returned
                    // native wrapper has an independent lifetime without decoding
                    // every field into temporary VJ aggregate values.
                    VjJsonValue* owned = vj_json_clone(child);
                    vj_json_free(child);
                    if (owned) {
                        return native_json_track_value_impl(native_json_wrap_handle_impl(owned));
                    }
                    child = nullptr;
                }
                vj_json_free(child);
            }
        }
    }
    VjValue const value = value_from_bits(
        native_builtin_json_object_get_value_impl(object_bits, key));
    if (vj_is_json(value)) {
        VjJsonObject const* object = vj_as_json(value);
        if (object && object->json && vj_json_is_object(object->json)) return value.bits;
    }
    int64_t const fallback = native_track_returned_aggregate_impl(
        native_builtin_json_object_new_value_impl());
    native_runtime_release_returned_value_impl(value.bits);
    return fallback;
}

int64_t native_builtin_json_object_get_array_impl(int64_t object_bits,
                                                  const VjNativeString* key) {
    VjValue const value = value_from_bits(
        native_builtin_json_object_get_value_impl(object_bits, key));
    if (native_array_is_handle_impl(value.bits) || vj_is_array(value)) {
        return value.bits;
    }
    int64_t const fallback = native_track_returned_aggregate_impl(
        native_builtin_json_array_new_value_impl());
    native_runtime_release_returned_value_impl(value.bits);
    return fallback;
}

int64_t native_builtin_json_array_get_object_impl(int64_t array_bits, int64_t index) {
    VjValue const value = value_from_bits(
        native_builtin_json_array_get_value_impl(array_bits, index));
    if (vj_is_json(value)) {
        VjJsonObject const* object = vj_as_json(value);
        if (object && object->json && vj_json_is_object(object->json)) return value.bits;
    }
    int64_t const fallback = native_track_returned_aggregate_impl(
        native_builtin_json_object_new_value_impl());
    native_runtime_release_returned_value_impl(value.bits);
    return fallback;
}

int64_t native_builtin_json_array_get_array_impl(int64_t array_bits, int64_t index) {
    VjValue const value = value_from_bits(
        native_builtin_json_array_get_value_impl(array_bits, index));
    if (native_array_is_handle_impl(value.bits) || vj_is_array(value)) {
        return value.bits;
    }
    int64_t const fallback = native_track_returned_aggregate_impl(
        native_builtin_json_array_new_value_impl());
    native_runtime_release_returned_value_impl(value.bits);
    return fallback;
}

int64_t native_builtin_json_array_length_value_impl(int64_t array_bits) {
    if (native_array_is_handle_impl(array_bits)) {
        return native_array_len_impl(array_bits);
    }

    VjValue const root = value_from_bits(array_bits);
    if (vj_is_string(root)) {
        VjString const* string = vj_as_string(root);
        return string ? static_cast<int64_t>(string->length) : 0;
    }
    if (vj_is_array(root)) {
        VjArray const* array = vj_as_array(root);
        return array ? static_cast<int64_t>(array->count) : 0;
    }
    VjJsonValue const* target = native_json_expect_wrapper_impl(array_bits);
    return target && vj_json_is_array(target)
        ? static_cast<int64_t>(vj_json_array_length(target))
        : 0;
}

bool native_builtin_json_array_push_value_impl(int64_t array_bits, int64_t value_bits) {
    if (native_array_is_handle_impl(array_bits)) {
        int64_t const before = native_array_len_impl(array_bits);
        int64_t const result = native_array_push_impl(array_bits, value_bits);
        return native_array_len_impl(result) == before + 1;
    }

    VjJsonValue* target = const_cast<VjJsonValue*>(
        native_json_expect_wrapper_impl(array_bits));
    if (!target || !vj_json_is_array(target)) return false;

    VjJsonValue* item = nullptr;
    if (!native_json_encode_value_impl(value_bits, &item) || !item) return false;
    return vj_json_array_push(target, item);
}

bool native_builtin_json_array_set_value_impl(int64_t array_bits, int64_t index,
                                              int64_t value_bits) {
    if (native_array_is_handle_impl(array_bits)) {
        return native_array_set_value_impl(array_bits, index, value_bits);
    }

    VjJsonValue* target = const_cast<VjJsonValue*>(
        native_json_expect_wrapper_impl(array_bits));
    if (!target || !vj_json_is_array(target) || index < 0) return false;

    VjJsonValue* item = nullptr;
    if (!native_json_encode_value_impl(value_bits, &item) || !item) return false;
    return vj_json_array_set(target, static_cast<size_t>(index), item);
}

int64_t native_builtin_json_array_get_value_impl(int64_t array_bits, int64_t index) {
    if (native_array_is_handle_impl(array_bits)) {
        return native_array_get_value_impl(array_bits, index);
    }

    VjJsonValue const* target = native_json_expect_wrapper_impl(array_bits);
    if (!target || !vj_json_is_array(target) || index < 0) {
        return native_null_bits_impl();
    }
    VjJsonValue* child = vj_json_array_get(target, static_cast<size_t>(index));
    int64_t const result = native_json_decode_value_impl(child);
    vj_json_free(child);
    return native_track_returned_aggregate_impl(result);
}

int64_t native_builtin_json_array_slice_value_impl(int64_t array_bits, int64_t start,
                                                   int64_t end) {
    if (native_array_is_handle_impl(array_bits)) {
        return native_array_slice_impl(array_bits, start, end, true);
    }
    return native_track_returned_aggregate_impl(native_json_empty_boxed_array_impl());
}

int64_t native_builtin_json_object_get_value_impl(int64_t object_bits,
                                                  const VjNativeString* key) {
    int64_t dynamic_field = 0;
    if (native_json_get_legacy_object_field_impl(object_bits, key, &dynamic_field)) {
        return native_json_clone_returned_value_impl(dynamic_field);
    }

    VjJsonValue const* target = native_json_expect_wrapper_impl(object_bits);
    VjJsonObject* wrapper = target
        ? reinterpret_cast<VjJsonObject*>(static_cast<uintptr_t>(
              static_cast<uint64_t>(object_bits) & PAYLOAD_MASK))
        : nullptr;
    if (!wrapper || !target || !vj_json_is_object(target)) {
        return native_null_bits_impl();
    }

    if (native_json_get_wrapper_dynamic_field_impl(wrapper, key ? key->chars : "",
                                                   &dynamic_field)) {
        // Dynamic sidecar fields are VJ object properties, not serialized JSON
        // snapshots. Return the retained field identity so nested wrappers keep
        // their object identity and closure ownership graph across extraction.
        return dynamic_field;
    }

    VjJsonValue* child = vj_json_object_get(target, key ? key->chars : "");
    int64_t const result = native_json_decode_value_impl(child);
    vj_json_free(child);
    return native_track_returned_aggregate_impl(result);
}

namespace {

bool native_json_int_pair_key_matches(const char* candidate, size_t candidate_length,
                                      const VjNativeString* first,
                                      const VjNativeString* second) {
    if (!candidate || !first || !second || first->length < 0 || second->length < 0) {
        return false;
    }
    size_t const first_length = static_cast<size_t>(first->length);
    size_t const second_length = static_cast<size_t>(second->length);
    if (candidate_length != first_length + 1 + second_length) return false;
    return std::memcmp(candidate, first->chars, first_length) == 0 &&
           candidate[first_length] == ' ' &&
           std::memcmp(candidate + first_length + 1, second->chars, second_length) == 0;
}

struct NativeJsonIntPairLookup {
    const VjNativeString* first = nullptr;
    const VjNativeString* second = nullptr;
    const char* key = nullptr;
};

int64_t native_json_number_to_int_or_default(const VjJsonValue* value, int64_t default_value) {
    if (!value || !vj_json_is_number(value)) return default_value;
    double const number = vj_json_get_number(value);
    double integral = 0.0;
    if (std::modf(number, &integral) != 0.0 ||
        integral < -(double)(INT64_C(1) << 47) ||
        integral >= (double)(INT64_C(1) << 47)) {
        return default_value;
    }
    return static_cast<int64_t>(integral);
}

}  // namespace

int64_t native_builtin_json_object_get_int_pair_default_impl(
    int64_t object_bits, const VjNativeString* first, const VjNativeString* second,
    int64_t default_value) {
    if (!first || !second || first->length < 0 || second->length < 0) return default_value;

    VjValue const object_value = value_from_bits(object_bits);
    VjJsonObject* wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
    VjJsonValue const* target = wrapper ? wrapper->json : nullptr;
    if (wrapper && target && vj_json_is_object(target)) {
        for (size_t index = 0; index < wrapper->dynamic_count; ++index) {
            VjString* const field = wrapper->dynamic_keys[index];
            if (!field || !native_json_int_pair_key_matches(
                    field->chars, field->length, first, second)) {
                continue;
            }
            VjValue const value = wrapper->dynamic_values[index];
            if (vj_is_int(value)) return vj_as_int(value);
            if (vj_is_double(value)) return static_cast<int64_t>(vj_as_double(value));
            return default_value;
        }

        NativeJsonIntPairLookup lookup{first, second, nullptr};
        vj::stdlib::vj_json_object_visit_impl(target, &lookup,
            [](void* context, const char* key, size_t key_length, const VjJsonValue*) {
                auto& state = *static_cast<NativeJsonIntPairLookup*>(context);
                if (native_json_int_pair_key_matches(
                        key, key_length, state.first, state.second)) {
                    state.key = key;
                    return false;
                }
                return true;
            });
        if (lookup.key) {
            VjJsonValue* child = vj_json_object_get(target, lookup.key);
            int64_t const result = native_json_number_to_int_or_default(child, default_value);
            vj_json_free(child);
            return result;
        }
        return default_value;
    }

    // Legacy VJ object handles are not used by the route-plan owner, but keep
    // the public JSON contract correct for them without changing the hot
    // wrapper path above.
    size_t const composite_length = static_cast<size_t>(first->length) + 1 +
                                    static_cast<size_t>(second->length);
    VjNativeString* composite = native_make_string_impl(nullptr, composite_length);
    if (!composite) return default_value;
    std::memcpy(composite->chars, first->chars, static_cast<size_t>(first->length));
    composite->chars[first->length] = ' ';
    std::memcpy(composite->chars + first->length + 1, second->chars,
                static_cast<size_t>(second->length));
    composite->chars[composite_length] = '\0';

    int64_t field_bits = 0;
    bool const found = native_json_get_legacy_object_field_impl(
        object_bits, composite, &field_bits);
    vj_heap_free(composite);
    if (!found) return default_value;
    VjValue const value = value_from_bits(field_bits);
    if (vj_is_int(value)) return vj_as_int(value);
    if (vj_is_double(value)) return static_cast<int64_t>(vj_as_double(value));
    return default_value;
}

bool native_builtin_json_object_set_value_impl(int64_t object_bits,
                                               const VjNativeString* key,
                                               int64_t value_bits) {
    if (native_json_set_legacy_object_field_impl(object_bits, key, value_bits)) return true;

    VjValue const object_value = value_from_bits(object_bits);
    VjJsonObject* wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
    VjJsonValue* target = wrapper ? wrapper->json : nullptr;
    if (!wrapper || !target || !vj_json_is_object(target)) return false;

    VjJsonValue* item = nullptr;
    if (!native_json_encode_value_impl(value_bits, &item) || !item) {
        return native_json_set_wrapper_dynamic_field_impl(
            wrapper, key ? key->chars : "", value_bits);
    }
    if (!vj_json_object_set(target, key ? key->chars : "", item)) return false;
    native_json_remove_wrapper_dynamic_field_impl(wrapper, key ? key->chars : "");
    return true;
}

bool native_builtin_json_static_object_set_impl(int64_t object_bits,
                                                const VjNativeString* key,
                                                int64_t value_bits) {
    if (native_json_set_legacy_object_field_impl(object_bits, key, value_bits)) return true;

    VjValue const object_value = value_from_bits(object_bits);
    VjJsonObject* wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
    VjJsonValue* target = wrapper ? wrapper->json : nullptr;
    if (!wrapper || !target || !vj_json_is_object(target)) return false;

    const char* field_name = key ? key->chars : "";
    VjValue const value = value_from_bits(value_bits);
    bool stored = false;
    if (vj_is_string(value)) {
        VjString const* string_value = vj_as_string(value);
        stored = string_value && vj_json_object_add_string(target, field_name, string_value->chars);
    } else if (vj_is_int(value) && !native_array_is_handle_impl(value_bits)) {
        stored = vj_json_object_add_integer(target, field_name, vj_as_int(value));
    } else if (vj_is_bool(value)) {
        stored = vj_json_object_add_bool(target, field_name, vj_as_bool(value));
    }
    if (stored) {
        native_json_remove_wrapper_dynamic_field_impl(wrapper, field_name);
        return true;
    }

    // Compiler-generated object literals use this setter for their final
    // response shape.  Keep aggregate values in the wrapper's owned value
    // slots instead of eagerly converting the whole aggregate to a temporary
    // yyjson tree and copying it into the parent.  The serializer already
    // walks these slots with the same cycle and ownership rules, so the
    // aggregate is converted exactly once at the terminal JSON boundary.
    if (native_json_set_wrapper_dynamic_field_impl(wrapper, field_name, value_bits)) {
        // Keep the field's insertion position in the owned JSON document. The
        // terminal converter replaces this placeholder with the deferred
        // value, so mixed scalar/aggregate object literals retain the same
        // wire ordering as eager construction.
        if (vj_json_object_add_null(target, field_name)) {
            native_json_profile_note_deferred_value_slot();
            return true;
        }
        native_json_remove_wrapper_dynamic_field_impl(wrapper, field_name);
    }

    return native_builtin_json_object_set_value_impl(object_bits, key, value_bits);
}

bool native_builtin_json_static_object_set_string_impl(int64_t object_bits,
                                                       const VjNativeString* key,
                                                       const VjNativeString* value) {
    if (native_json_is_legacy_object_handle_impl(object_bits)) {
        return native_json_set_legacy_object_field_impl(
            object_bits, key,
            value ? native_box_string_value_impl(value) : native_null_bits_impl());
    }

    VjValue const object_value = value_from_bits(object_bits);
    VjJsonObject* wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
    VjJsonValue* target = wrapper ? wrapper->json : nullptr;
    if (!wrapper || !target || !vj_json_is_object(target)) return false;

    const char* field_name = key ? key->chars : "";
    bool const stored = value
                            ? vj_json_object_add_string_n(target, field_name, value->chars,
                                                          value->length)
                            : vj_json_object_add_null(target, field_name);
    if (!stored) return false;
    native_json_remove_wrapper_dynamic_field_impl(wrapper, field_name);
    return true;
}

bool native_builtin_json_static_object_set_int_string_impl(int64_t object_bits,
                                                           const VjNativeString* key,
                                                           int64_t value) {
    char buffer[32];
    auto const converted = std::to_chars(buffer, buffer + sizeof(buffer), value);
    if (converted.ec != std::errc{}) return false;

    if (native_json_is_legacy_object_handle_impl(object_bits)) {
        VjNativeString* const string_value = vj_string_from_bytes(
            buffer, static_cast<int64_t>(converted.ptr - buffer));
        if (!string_value) return false;
        bool const stored = native_builtin_json_static_object_set_string_impl(
            object_bits, key, string_value);
        vj_heap_free(string_value);
        return stored;
    }

    VjValue const object_value = value_from_bits(object_bits);
    VjJsonObject* const wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
    VjJsonValue* const target = wrapper ? wrapper->json : nullptr;
    if (!wrapper || !target || !vj_json_is_object(target)) return false;

    const char* const field_name = key ? key->chars : "";
    size_t const length = static_cast<size_t>(converted.ptr - buffer);
    if (!vj_json_object_add_string_n(target, field_name, buffer, length)) return false;
    native_json_remove_wrapper_dynamic_field_impl(wrapper, field_name);
    return true;
}

bool native_builtin_json_static_object_set_array_impl(int64_t object_bits,
                                                      const VjNativeString* key,
                                                      int64_t array_bits) {
    if (!native_array_is_handle_impl(array_bits)) return false;
    if (native_json_set_legacy_object_field_impl(object_bits, key, array_bits)) return true;

    VjValue const object_value = value_from_bits(object_bits);
    VjJsonObject* wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
    VjJsonValue* target = wrapper ? wrapper->json : nullptr;
    if (!wrapper || !target || !vj_json_is_object(target)) return false;

    const char* field_name = key ? key->chars : "";
    if (!native_json_set_wrapper_dynamic_field_impl(wrapper, field_name, array_bits)) {
        return false;
    }
    if (vj_json_object_add_null(target, field_name)) {
        native_json_profile_note_deferred_value_slot();
        return true;
    }
    native_json_remove_wrapper_dynamic_field_impl(wrapper, field_name);
    return false;
}

int64_t native_builtin_json_as_object_impl(int64_t value_bits) {
    VjValue const value = value_from_bits(value_bits);
    if (native_json_is_legacy_object_handle_impl(value_bits) || vj_is_object(value)) {
        return native_track_returned_aggregate_impl(value_bits);
    }
    if (vj_is_json(value)) {
        VjJsonObject const* object = vj_as_json(value);
        if (object && object->json && vj_json_is_object(object->json)) {
            return native_track_returned_aggregate_impl(value_bits);
        }
    }
    return native_track_returned_aggregate_impl(native_builtin_json_object_new_value_impl());
}

int64_t native_builtin_json_get_value_path_impl(int64_t root_bits,
                                                const VjNativeString* path) {
    return native_json_lookup_value_path_impl(root_bits, path ? path->chars : "");
}

int64_t native_builtin_json_get_object_path_impl(int64_t root_bits,
                                                 const VjNativeString* path) {
    VjValue const value = value_from_bits(
        native_builtin_json_get_value_path_impl(root_bits, path));
    if (vj_is_json(value)) {
        VjJsonObject const* object = vj_as_json(value);
        if (object && object->json && vj_json_is_object(object->json)) return value.bits;
    }
    return native_track_returned_aggregate_impl(native_builtin_json_object_new_value_impl());
}

int64_t native_builtin_json_get_array_path_impl(int64_t root_bits,
                                                const VjNativeString* path) {
    VjValue const value = value_from_bits(
        native_builtin_json_get_value_path_impl(root_bits, path));
    if (native_array_is_handle_impl(value.bits) || vj_is_array(value)) {
        return native_track_returned_aggregate_impl(value.bits);
    }
    return native_track_returned_aggregate_impl(native_builtin_json_array_new_value_impl());
}

VjNativeString* native_builtin_json_value_type_impl(int64_t value_bits) {
    return default_text(native_reflect_value_type_name_runtime_impl(value_bits));
}

VjNativeString* native_builtin_json_node_type_impl(int64_t value_bits) {
    VjValue const value = value_from_bits(value_bits);
    const char* type_name = "invalid";

    if (vj_is_null(value)) {
        type_name = "null";
    } else if (native_json_is_legacy_object_handle_impl(value_bits)) {
        // Native compiled objects use a raw handle representation. Check
        // handles before scalar tags because an unboxed pointer is otherwise
        // indistinguishable from an IEEE number by its bit pattern.
        type_name = "object";
    } else if (native_array_is_handle_impl(value_bits)) {
        // Dynamic arrays cross the native ABI as raw or INT-tagged handles;
        // classify them before the scalar branch for the same reason.
        type_name = "array";
    } else if (vj_is_bool(value)) {
        type_name = "boolean";
    } else if (vj_is_int(value) || vj_is_double(value)) {
        type_name = "number";
    } else if (vj_is_string(value)) {
        type_name = "string";
    } else if (vj_is_array(value)) {
        type_name = "array";
    } else if (VjJsonValue const* const json =
                   native_json_expect_wrapper_impl(value_bits)) {
        if (json && vj_json_is_object(json)) {
            type_name = "object";
        } else if (json && vj_json_is_array(json)) {
            type_name = "array";
        } else if (json && vj_json_is_string(json)) {
            type_name = "string";
        } else if (json && vj_json_is_number(json)) {
            type_name = "number";
        } else if (json && vj_json_is_bool(json)) {
            type_name = "boolean";
        } else if (json && vj_json_is_null(json)) {
            type_name = "null";
        }
    }

    return default_text(type_name);
}

int64_t native_builtin_json_object_keys_value_impl(int64_t object_bits) {
    VjJsonValue const* target = native_json_expect_wrapper_impl(object_bits);
    int64_t entries = native_array_new_impl();
    if (!entries || !target || !vj_json_is_object(target)) {
        return native_track_returned_aggregate_impl(entries);
    }

    vj::stdlib::vj_json_object_visit_impl(target, &entries,
        [](void* context, const char* key, size_t length, const VjJsonValue*) {
            VjNativeString* boxed = native_make_string_impl(key, length);
            if (!boxed) return false;
            int64_t const boxed_bits = vj_box_string_value(boxed);
            vj_heap_free(boxed);
            auto* output = static_cast<int64_t*>(context);
            *output = native_array_push_impl(*output, boxed_bits);
            return true;
        });
    return native_track_returned_aggregate_impl(entries);
}

int64_t native_builtin_json_object_key_count_impl(int64_t object_bits) {
    VjJsonValue const* target = native_json_expect_wrapper_impl(object_bits);
    return target && vj_json_is_object(target)
        ? static_cast<int64_t>(vj_json_object_size(target))
        : 0;
}

int64_t native_builtin_json_object_new_value_impl(void) {
    return native_json_wrap_handle_impl(vj_json_object());
}

int64_t native_builtin_json_static_object_new_impl(void) {
    return native_builtin_json_object_new_value_impl();
}

int64_t native_builtin_json_array_new_value_impl(void) {
    return native_json_wrap_handle_impl(vj_json_array());
}

bool native_builtin_json_object_has_value_impl(int64_t object_bits,
                                               const VjNativeString* key) {
    if (native_json_is_legacy_object_handle_impl(object_bits)) {
        return native_json_legacy_object_has_field_impl(object_bits, key);
    }
    VjJsonValue const* target = native_json_expect_wrapper_impl(object_bits);
    return target && vj_json_is_object(target) &&
           vj_json_object_has(target, key ? key->chars : "");
}

bool native_builtin_json_object_remove_value_impl(int64_t object_bits,
                                                  const VjNativeString* key) {
    if (native_json_remove_legacy_object_field_impl(object_bits, key)) return true;

    VjValue const object_value = value_from_bits(object_bits);
    VjJsonObject* wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
    VjJsonValue* target = wrapper ? wrapper->json : nullptr;
    if (!wrapper || !target || !vj_json_is_object(target)) return false;

    const char* key_chars = key ? key->chars : "";
    bool const removed_dynamic = native_json_remove_wrapper_dynamic_field_impl(wrapper, key_chars);
    bool const removed_json = vj_json_object_remove(target, key_chars);
    return removed_dynamic || removed_json;
}

VjNativeString* native_builtin_json_object_get_string_impl(int64_t object_bits,
                                                           const VjNativeString* key) {
    if (!native_json_is_legacy_object_handle_impl(object_bits)) {
        // The object may be native-scope-owned and therefore absent from the
        // VM GC registry. Resolve it through the native registry-aware helper
        // instead of the VM-facing vj_is_json predicate.
        VjJsonValue const* target = native_json_expect_wrapper_impl(object_bits);
        if (target && vj_json_is_object(target)) {
            const char* key_chars = key ? key->chars : "";
            const char* text = vj_json_object_get_string(target, key_chars);
            if (!text) return default_text("");
            return native_make_string_impl(
                text, vj_json_object_get_string_length(target, key_chars));
        }
    }
    VjValue const value = value_from_bits(
        native_builtin_json_object_get_value_impl(object_bits, key));
    if (!vj_is_string(value)) {
        return default_text("");
    }
    VjString* string = vj_as_string(value);
    return string ? native_make_string_impl(string->chars, string->length) : default_text("");
}

namespace {

VjNativeString* native_json_object_value_text_impl(int64_t value_bits) {
    VjValue const value = value_from_bits(value_bits);
    if (vj_is_string(value)) {
        return native_unbox_string_value_impl(value_bits);
    }
    if (vj_is_json(value)) {
        VjJsonObject const* wrapper = vj_as_json(value);
        VjJsonValue const* json = wrapper ? wrapper->json : nullptr;
        if (json && vj_json_is_string(json)) {
            const char* text = vj_json_get_string(json);
            return native_make_string_impl(text ? text : "", vj_json_get_string_length(json));
        }
    }
    return native_builtin_json_stringify_value_impl(value_bits);
}

}  // namespace

VjNativeString* native_builtin_json_object_get_text_impl(int64_t object_bits,
                                                         const VjNativeString* key) {
    int64_t dynamic_field = 0;
    if (native_json_get_legacy_object_field_impl(object_bits, key, &dynamic_field)) {
        return native_json_object_value_text_impl(dynamic_field);
    }

    VjValue const object_value = value_from_bits(object_bits);
    VjJsonObject* wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
    VjJsonValue const* target = wrapper ? wrapper->json : nullptr;
    if (!wrapper || !target || !vj_json_is_object(target)) return empty_string();

    const char* key_chars = key ? key->chars : "";
    if (native_json_get_wrapper_dynamic_field_impl(wrapper, key_chars, &dynamic_field)) {
        return native_json_object_value_text_impl(dynamic_field);
    }

    VjJsonValue* child = vj_json_object_get(target, key_chars);
    if (!child) return empty_string();

    VjNativeString* result = nullptr;
    if (vj_json_is_string(child)) {
        const char* text = vj_json_get_string(child);
        result = native_make_string_impl(text ? text : "", vj_json_get_string_length(child));
    } else {
        result = text_from_json_value(child);
    }
    vj_json_free(child);
    return result ? result : empty_string();
}

VjNativeString* native_builtin_json_object_get_text_insensitive_impl(
    int64_t object_bits, const VjNativeString* key) {
    int64_t dynamic_field = 0;
    if (native_json_get_legacy_object_field_impl(object_bits, key, &dynamic_field)) {
        return native_json_object_value_text_impl(dynamic_field);
    }

    VjValue const object_value = value_from_bits(object_bits);
    VjJsonObject* const wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
    VjJsonValue const* const target = wrapper ? wrapper->json : nullptr;
    if (!wrapper || !target || !vj_json_is_object(target)) return empty_string();

    const char* const requested = key ? key->chars : "";
    size_t const requested_length = key && key->length >= 0
        ? static_cast<size_t>(key->length) : 0;
    if (native_json_get_wrapper_dynamic_field_impl(wrapper, requested, &dynamic_field)) {
        return native_json_object_value_text_impl(dynamic_field);
    }

    auto text_from_child = [](VjJsonValue* child) {
        if (!child) return empty_string();
        VjNativeString* result = nullptr;
        if (vj_json_is_string(child)) {
            const char* text = vj_json_get_string(child);
            result = native_make_string_impl(text ? text : "", vj_json_get_string_length(child));
        } else {
            result = text_from_json_value(child);
        }
        vj_json_free(child);
        return result ? result : empty_string();
    };

    if (vj_json_object_has(target, requested)) {
        return text_from_child(vj_json_object_get(target, requested));
    }

    struct Match {
        const char* requested;
        size_t requested_length;
        const char* key = nullptr;
    } match{requested, requested_length};
    vj::stdlib::vj_json_object_visit_impl(target, &match,
        [](void* context, const char* candidate, size_t candidate_length,
           const VjJsonValue*) {
            auto& state = *static_cast<Match*>(context);
            if (native_json_ascii_case_equal(candidate, candidate_length,
                                              state.requested, state.requested_length)) {
                state.key = candidate;
            }
            return true;
        });
    return match.key ? text_from_child(vj_json_object_get(target, match.key)) : empty_string();
}

VjNativeString* native_builtin_json_object_get_string_default_impl(
    int64_t object_bits, const VjNativeString* key, const VjNativeString* fallback) {
    auto fallback_result = [fallback]() {
        return fallback ? native_clone_string_impl(fallback) : default_text("");
    };

    if (!native_json_is_legacy_object_handle_impl(object_bits)) {
        VjValue const object_value = value_from_bits(object_bits);
        VjJsonObject* wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
        VjJsonValue const* target = wrapper ? wrapper->json : nullptr;
        if (wrapper && target && vj_json_is_object(target)) {
            const char* key_chars = key ? key->chars : "";
            int64_t dynamic_field = 0;
            if (native_json_get_wrapper_dynamic_field_impl(wrapper, key_chars, &dynamic_field)) {
                VjValue const dynamic_value = value_from_bits(dynamic_field);
                return vj_is_string(dynamic_value)
                    ? native_unbox_string_value_impl(dynamic_field)
                    : fallback_result();
            }

            const char* text = vj_json_object_get_string(target, key_chars);
            if (!text) return fallback_result();
            VjNativeString* result = native_make_string_impl(
                text, vj_json_object_get_string_length(target, key_chars));
            return result ? result : fallback_result();
        }
    }

    VjValue const value = value_from_bits(
        native_builtin_json_object_get_value_impl(object_bits, key));
    if (!vj_is_string(value)) return fallback_result();
    VjString* string = vj_as_string(value);
    if (!string) return fallback_result();
    VjNativeString* result = native_make_string_impl(string->chars, string->length);
    return result ? result : fallback_result();
}

int64_t native_builtin_json_object_get_int_impl(int64_t object_bits,
                                                const VjNativeString* key) {
    if (!native_json_is_legacy_object_handle_impl(object_bits)) {
        VjValue const object_value = value_from_bits(object_bits);
        VjJsonObject* wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
        VjJsonValue const* target = wrapper ? wrapper->json : nullptr;
        if (wrapper && target && vj_json_is_object(target)) {
            const char* key_chars = key ? key->chars : "";
            int64_t dynamic_field = 0;
            if (!native_json_get_wrapper_dynamic_field_impl(wrapper, key_chars, &dynamic_field)) {
                VjJsonValue const* value = vj_json_object_get(target, key_chars);
                if (value && vj_json_is_number(value)) {
                    double const number = vj_json_get_number(value);
                    double integral = 0.0;
                    if (std::modf(number, &integral) == 0.0 &&
                        integral >= -(double)(INT64_C(1) << 47) &&
                        integral < (double)(INT64_C(1) << 47)) {
                        return static_cast<int64_t>(integral);
                    }
                }
                return 0;
            }
        }
    }
    VjValue const value = value_from_bits(
        native_builtin_json_object_get_value_impl(object_bits, key));
    if (vj_is_int(value)) {
        return vj_as_int(value);
    }
    if (vj_is_double(value)) {
        return static_cast<int64_t>(vj_as_double(value));
    }
    return 0;
}

bool native_builtin_json_object_get_bool_impl(int64_t object_bits, const VjNativeString* key) {
    if (!native_json_is_legacy_object_handle_impl(object_bits)) {
        VjValue const object_value = value_from_bits(object_bits);
        VjJsonObject* wrapper = vj_is_json(object_value) ? vj_as_json(object_value) : nullptr;
        VjJsonValue const* target = wrapper ? wrapper->json : nullptr;
        if (wrapper && target && vj_json_is_object(target)) {
            const char* key_chars = key ? key->chars : "";
            int64_t dynamic_field = 0;
            if (!native_json_get_wrapper_dynamic_field_impl(wrapper, key_chars, &dynamic_field)) {
                VjJsonValue const* value = vj_json_object_get(target, key_chars);
                return value && vj_json_is_bool(value) && vj_json_get_bool(value);
            }
        }
    }
    VjValue const value = value_from_bits(
        native_builtin_json_object_get_value_impl(object_bits, key));
    return vj_is_bool(value) ? vj_as_bool(value) : false;
}

VjNativeString* native_builtin_json_array_get_string_impl(int64_t array_bits, int64_t index) {
    VjValue const value = value_from_bits(
        native_builtin_json_array_get_value_impl(array_bits, index));
    if (!vj_is_string(value)) {
        return default_text("");
    }
    VjString* string = vj_as_string(value);
    return string ? native_make_string_impl(string->chars, string->length) : default_text("");
}

int64_t native_builtin_json_array_get_int_impl(int64_t array_bits, int64_t index) {
    VjValue const value = value_from_bits(
        native_builtin_json_array_get_value_impl(array_bits, index));
    if (vj_is_int(value)) {
        return vj_as_int(value);
    }
    if (vj_is_double(value)) {
        return static_cast<int64_t>(vj_as_double(value));
    }
    return 0;
}

bool native_builtin_json_array_get_bool_impl(int64_t array_bits, int64_t index) {
    VjValue const value = value_from_bits(
        native_builtin_json_array_get_value_impl(array_bits, index));
    return vj_is_bool(value) ? vj_as_bool(value) : false;
}

VjNativeString* native_builtin_json_get_string_path_impl(int64_t root_bits,
                                                         const VjNativeString* path) {
    VjValue const value = value_from_bits(
        native_builtin_json_get_value_path_impl(root_bits, path));
    if (!vj_is_string(value)) {
        return default_text("");
    }
    VjString* string = vj_as_string(value);
    return string ? native_make_string_impl(string->chars, string->length) : default_text("");
}

int64_t native_builtin_json_get_int_path_impl(int64_t root_bits, const VjNativeString* path) {
    VjValue const value = value_from_bits(
        native_builtin_json_get_value_path_impl(root_bits, path));
    if (vj_is_int(value)) {
        return vj_as_int(value);
    }
    if (vj_is_double(value)) {
        return static_cast<int64_t>(vj_as_double(value));
    }
    return 0;
}

bool native_builtin_json_get_bool_path_impl(int64_t root_bits, const VjNativeString* path) {
    VjValue const value = value_from_bits(
        native_builtin_json_get_value_path_impl(root_bits, path));
    return vj_is_bool(value) ? vj_as_bool(value) : false;
}

VjNativeString* native_builtin_json_remove_impl(const VjNativeString* json,
                                                const VjNativeString* key) {
    VjJsonResult parsed =
        vj_json_parse_n(json ? json->chars : "", json ? static_cast<size_t>(json->length) : 0);
    if (!parsed.value || !vj_json_is_object(parsed.value)) {
        vj_json_result_free(&parsed);
        return default_text("{}");
    }
    vj_json_object_remove(parsed.value, key ? key->chars : "");
    VjNativeString* result = text_from_owned_json(vj_json_stringify(parsed.value));
    vj_json_result_free(&parsed);
    return result;
}

int64_t native_builtin_json_length_impl(const VjNativeString* json) {
    VjJsonResult parsed =
        vj_json_parse_n(json ? json->chars : "", json ? static_cast<size_t>(json->length) : 0);
    if (!parsed.value) return 0;
    int64_t result = 0;
    if (vj_json_is_array(parsed.value)) {
        result = static_cast<int64_t>(vj_json_array_length(parsed.value));
    } else if (vj_json_is_object(parsed.value)) {
        result = static_cast<int64_t>(vj_json_object_size(parsed.value));
    }
    vj_json_result_free(&parsed);
    return result;
}

VjNativeString* native_builtin_json_type_impl(const VjNativeString* json) {
    VjJsonResult parsed =
        vj_json_parse_n(json ? json->chars : "", json ? static_cast<size_t>(json->length) : 0);
    if (!parsed.value) return default_text("invalid");
    const char* type_name = "invalid";
    switch (vj_json_type(parsed.value)) {
        case VJ_JSON_NULL: type_name = "null"; break;
        case VJ_JSON_BOOL: type_name = "boolean"; break;
        case VJ_JSON_NUMBER: type_name = "number"; break;
        case VJ_JSON_STRING: type_name = "string"; break;
        case VJ_JSON_ARRAY: type_name = "array"; break;
        case VJ_JSON_OBJECT: type_name = "object"; break;
        default: break;
    }
    vj_json_result_free(&parsed);
    return default_text(type_name);
}

VjNativeString* native_builtin_json_merge_impl(const VjNativeString* a,
                                               const VjNativeString* b) {
    VjJsonResult parsed_a =
        vj_json_parse_n(a ? a->chars : "", a ? static_cast<size_t>(a->length) : 0);
    VjJsonResult parsed_b =
        vj_json_parse_n(b ? b->chars : "", b ? static_cast<size_t>(b->length) : 0);
    if (!parsed_a.value || !parsed_b.value) {
        vj_json_result_free(&parsed_a);
        vj_json_result_free(&parsed_b);
        return default_text("{}");
    }
    VjJsonValue* merged = vj_json_merge_values(parsed_a.value, parsed_b.value);
    vj_json_result_free(&parsed_a);
    vj_json_result_free(&parsed_b);
    return merged ? text_from_owned_json(vj_json_stringify(merged)) : default_text("{}");
}

VjNativeString* native_builtin_json_array_get_impl(const VjNativeString* array, int64_t index) {
    if (index < 0) return empty_string();
    VjJsonResult parsed =
        vj_json_parse_n(array ? array->chars : "", array ? static_cast<size_t>(array->length) : 0);
    if (!parsed.value || !vj_json_is_array(parsed.value)) {
        vj_json_result_free(&parsed);
        return empty_string();
    }
    VjJsonValue* child = vj_json_array_get(parsed.value, static_cast<size_t>(index));
    VjNativeString* result = text_from_json_value(child);
    vj_json_free(child);
    vj_json_result_free(&parsed);
    return result;
}

VjNativeString* native_builtin_json_array_push_impl(const VjNativeString* array,
                                                    const VjNativeString* value) {
    VjJsonResult parsed =
        vj_json_parse_n(array ? array->chars : "", array ? static_cast<size_t>(array->length) : 0);
    VjJsonValue* root = parsed.value;
    if (!root || !vj_json_is_array(root)) {
        vj_json_result_free(&parsed);
        root = vj_json_array();
    }
    VjJsonResult const item_parsed =
        vj_json_parse_n(value ? value->chars : "", value ? static_cast<size_t>(value->length) : 0);
    VjJsonValue* item = item_parsed.value;
    if (!item) item = vj_json_string_n(value ? value->chars : "", value ? static_cast<size_t>(value->length) : 0);
    if (!root || !item || !vj_json_array_push(root, item)) {
        vj_json_free(root);
        if (item_parsed.value != item) vj_json_free(item);
        return default_text("[]");
    }
    VjNativeString* result = text_from_owned_json(vj_json_stringify(root));
    vj_json_free(root);
    return result;
}

VjNativeString* native_builtin_json_array_set_impl(const VjNativeString* array, int64_t index,
                                                   const VjNativeString* value) {
    if (index < 0) return default_text("[]");
    VjJsonResult parsed =
        vj_json_parse_n(array ? array->chars : "", array ? static_cast<size_t>(array->length) : 0);
    VjJsonValue* root = parsed.value;
    if (!root || !vj_json_is_array(root)) {
        vj_json_result_free(&parsed);
        root = vj_json_array();
    }
    VjJsonResult const item_parsed =
        vj_json_parse_n(value ? value->chars : "", value ? static_cast<size_t>(value->length) : 0);
    VjJsonValue* item = item_parsed.value;
    if (!item) item = vj_json_string_n(value ? value->chars : "", value ? static_cast<size_t>(value->length) : 0);
    if (!root || !item || !vj_json_array_set(root, static_cast<size_t>(index), item)) {
        vj_json_free(root);
        if (item_parsed.value != item) vj_json_free(item);
        return default_text("[]");
    }
    VjNativeString* result = text_from_owned_json(vj_json_stringify(root));
    vj_json_free(root);
    return result;
}

void native_json_profile_report() {
    native_json_profile_report_impl();
}

}  // namespace vj::runtime
