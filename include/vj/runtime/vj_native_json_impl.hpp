#pragma once

#include <stdint.h>

#include <memory>
#include <string>

struct VjNativeString;
struct VjJsonValue;

namespace vj::runtime {

// Emit the process-local native JSON/typed-row counters when profiling is
// enabled. Application runners call this at their explicit shutdown boundary;
// relying only on atexit is insufficient for long-lived server processes that
// terminate through the runtime shutdown protocol.
void native_json_profile_report();

struct NativeJsonBufferDeleter {
    void operator()(char* data) const noexcept;
};

struct NativeJsonBuffer {
    std::unique_ptr<char, NativeJsonBufferDeleter> bytes;
    size_t length = 0;
    const char* data() const noexcept { return bytes.get(); }
    size_t size() const noexcept { return length; }
};

enum class NativeJsonResponseFieldKind : int64_t {
    string = 1,
    integer_string = 2,
    array = 3,
    // The value_bits member contains a raw VjDynArray pointer only when the
    // compiler has proven the value is a live compact typed database array.
    direct_typed_array = 4,
    // The value_bits member contains a boxed JSON object handle produced by a
    // compiler-proven static-object builder. The writer consumes it without
    // materializing the enclosing response object.
    object = 5,
    // The value_bits member contains a borrowed NativeJsonResponseObject
    // descriptor. Its child descriptors are consumed synchronously and never
    // retained by the response writer.
    nested_object = 6,
    // The value_bits member contains a raw VjDynArray pointer when the
    // compiler has proven that every producer is request-local and the
    // response writer is its only dynamic consumer. Empty general arrays and
    // compact typed database arrays are both admitted; non-empty general
    // arrays remain on the registry-validated array kind. After a successful
    // response commit, a request-local direct array is returned to the
    // request pool because the direct response boundary consumes it.
    direct_array = 7,
    // The value_bits member contains a borrowed NativeJsonConditionalValue
    // descriptor. The wrapped value is written only when condition_bits is
    // non-zero; otherwise the complete field is omitted from the object.
    conditional_value = 8,
    // The value_bits member contains a raw VjDynArray pointer whose compact
    // database rows have already been serialized while the database cursor
    // was live. The response writer appends the owned row-array bytes and
    // does not inspect row sidecars.
    direct_db_row_stream = 9,
};

// Borrowed field descriptors for the compiler-owned direct JSON response
// boundary. The response writer consumes the descriptors synchronously and
// does not retain the key or value pointers. A successful response commit also
// consumes request-local direct arrays named by these descriptors.
struct NativeJsonResponseField {
    const VjNativeString* key = nullptr;
    int64_t kind = 0;
    int64_t value_bits = 0;
};

// Borrowed response-header descriptors for the compiler-owned direct response
// boundary. The response writer consumes the descriptors synchronously and
// does not retain either string pointer.
struct NativeHttpResponseHeader {
    const VjNativeString* name = nullptr;
    const VjNativeString* value = nullptr;
};

// A compiler-owned nested JSON object descriptor. Both the descriptor and
// its child field array are borrowed for the duration of one response write.
struct NativeJsonResponseObject {
    const NativeJsonResponseField* fields = nullptr;
    size_t field_count = 0;
};

// A borrowed conditional value descriptor. It is used for source objects
// whose shape publishes a field only on one control-flow arm while the
// surrounding response remains a direct typed region. The original field
// kind is retained because the value bits use the same representation as the
// corresponding ordinary response field kind.
struct NativeJsonConditionalValue {
    int64_t condition_bits = 0;
    int64_t value_kind = 0;
    int64_t value_bits = 0;
};

using NativeJsonResponseBodyCallback = bool (*)(void* context, const char* data,
                                                size_t length);
using NativeJsonResponseOwnedBodyCallback = bool (*)(void* context,
                                                      std::string&& body);

// Register the process-exit reporter for direct response writers. The
// registration is idempotent and keeps direct frame serialization observable
// even when it bypasses value-oriented stringify entry points.
void native_json_profile_register_report();

struct NativeJsonTypedShapeProfile {
    uint64_t cache_hits;
    uint64_t cache_misses;
    uint64_t typed_row_layout_fast_paths;
    uint64_t typed_row_sidecar_reserves;
    uint64_t typed_row_sidecar_growths;
    uint64_t typed_row_byte_sidecar_growths;
    uint64_t response_array_handle_fast_paths;
    uint64_t response_array_direct_handle_fast_paths;
    uint64_t typed_db_row_direct_handle_fast_paths;
    uint64_t typed_db_compact_array_allocations;
    uint64_t typed_db_compact_array_promotions;
    uint64_t typed_db_row_ownership_elisions;
    uint64_t typed_db_row_field_slot_elisions;
    uint64_t typed_db_row_descriptor_elisions;
    uint64_t typed_db_compact_sidecar_fast_resets;
    uint64_t typed_array_exact_size_fast_paths;
    uint64_t response_writer_reservations;
    uint64_t response_writer_capacity_growths;
    uint64_t typed_db_row_streams;
    uint64_t typed_db_row_stream_rows;
};

void native_json_profile_note_typed_shape_cache_hit();
void native_json_profile_note_typed_shape_cache_miss();
void native_json_profile_note_typed_row_layout_fast_path();
void native_json_profile_note_typed_row_sidecar_reserve();
void native_json_profile_note_typed_row_sidecar_growth();
void native_json_profile_note_typed_row_byte_sidecar_growth();
void native_json_profile_note_response_array_handle_fast_path();
void native_json_profile_note_response_array_direct_handle_fast_path();
void native_json_profile_note_typed_db_row_direct_handle_fast_path();
void native_json_profile_note_typed_db_compact_array_allocation();
void native_json_profile_note_typed_db_compact_array_promotion();
void native_json_profile_note_typed_db_row_ownership_elision();
void native_json_profile_note_typed_db_row_field_slot_elision();
void native_json_profile_note_typed_db_row_descriptor_elision();
void native_json_profile_note_typed_db_compact_sidecar_fast_reset();
void native_json_profile_note_typed_array_exact_size_fast_path();
void native_json_profile_note_response_writer_reservation();
void native_json_profile_note_response_writer_capacity_growth();
void native_json_profile_note_typed_db_row_stream();
void native_json_profile_note_typed_db_row_stream_row();
void native_json_typed_shape_profile_reset_impl();
NativeJsonTypedShapeProfile native_json_typed_shape_profile_snapshot_impl();

bool native_json_encode_value_impl(int64_t value_bits, VjJsonValue** out);
int64_t native_json_decode_value_impl(const VjJsonValue* value);
int64_t native_json_track_value_impl(int64_t value_bits);

int64_t native_builtin_json_object_get_value_impl(int64_t object_bits,
                                                   const VjNativeString* key);
int64_t native_builtin_json_object_get_int_pair_default_impl(
    int64_t object_bits, const VjNativeString* first, const VjNativeString* second,
    int64_t default_value);
int64_t native_builtin_json_array_get_value_impl(int64_t array_bits, int64_t index);
int64_t native_builtin_json_get_value_path_impl(int64_t root_bits,
                                                 const VjNativeString* path);
const VjJsonValue* native_json_expect_wrapper_impl(int64_t value_bits);
int64_t native_json_wrap_handle_impl(VjJsonValue* json);
int64_t native_json_empty_boxed_array_impl(void);
bool native_json_get_legacy_object_field_impl(int64_t object_bits,
                                              const VjNativeString* key,
                                              int64_t* out_value);
bool native_json_legacy_object_has_field_impl(int64_t object_bits,
                                              const VjNativeString* key);
bool native_json_get_wrapper_dynamic_field_impl(void* object, const char* key,
                                                int64_t* out_value);
bool native_json_remove_legacy_object_field_impl(int64_t object_bits,
                                                 const VjNativeString* key);
bool native_json_remove_wrapper_dynamic_field_impl(void* object, const char* key);
bool native_json_set_legacy_object_field_impl(int64_t object_bits,
                                               const VjNativeString* key,
                                               int64_t value_bits);
bool native_json_set_wrapper_dynamic_field_impl(void* object, const char* key,
                                                int64_t value_bits);
bool native_json_encode_deferred_wrapper_impl(int64_t value_bits, VjJsonValue** out);
bool native_json_stream_deferred_wrapper_impl(int64_t value_bits, NativeJsonBuffer* output);
bool native_json_stream_response_fields_impl(const NativeJsonResponseField* fields,
                                             size_t field_count, NativeJsonBuffer* output);
bool native_json_stream_response_fields_callback_impl(
    const NativeJsonResponseField* fields, size_t field_count,
    NativeJsonResponseBodyCallback callback, void* context);
bool native_json_stream_response_fields_owned_callback_impl(
    const NativeJsonResponseField* fields, size_t field_count,
    NativeJsonResponseOwnedBodyCallback callback, void* context);
bool native_json_is_legacy_object_handle_impl(int64_t value_bits);
int64_t native_json_lookup_value_path_impl(int64_t root_bits, const char* path);

VjNativeString* native_builtin_json_parse_impl(const VjNativeString* json);
VjNativeString* native_builtin_json_stringify_impl(const VjNativeString* json);
VjNativeString* native_builtin_json_pretty_impl(const VjNativeString* json);
bool native_builtin_json_is_valid_impl(const VjNativeString* json);
VjNativeString* native_builtin_json_get_impl(const VjNativeString* json,
                                             const VjNativeString* path);
int64_t native_builtin_json_get_int_impl(const VjNativeString* json, const VjNativeString* path);
VjNativeString* native_builtin_json_set_impl(const VjNativeString* json, const VjNativeString* key,
                                             const VjNativeString* value);
bool native_builtin_json_has_impl(const VjNativeString* json, const VjNativeString* key);
VjNativeString* native_builtin_json_keys_impl(const VjNativeString* json);
VjNativeString* native_builtin_json_values_impl(const VjNativeString* json);
VjNativeString* native_builtin_json_remove_impl(const VjNativeString* json,
                                                const VjNativeString* key);
int64_t native_builtin_json_length_impl(const VjNativeString* json);
VjNativeString* native_builtin_json_type_impl(const VjNativeString* json);
VjNativeString* native_builtin_json_merge_impl(const VjNativeString* a, const VjNativeString* b);
VjNativeString* native_builtin_json_array_get_impl(const VjNativeString* arr, int64_t index);
VjNativeString* native_builtin_json_array_push_impl(const VjNativeString* arr,
                                                    const VjNativeString* value);
VjNativeString* native_builtin_json_array_set_impl(const VjNativeString* arr, int64_t index,
                                                   const VjNativeString* value);
int64_t native_builtin_json_parse_value_impl(const VjNativeString* json);
int64_t native_builtin_json_clone_value_impl(int64_t value_bits);
int64_t native_builtin_json_merge_value_impl(int64_t base_bits, int64_t override_bits);
VjNativeString* native_builtin_json_stringify_value_impl(int64_t value_bits);
bool native_builtin_json_stringify_value_owned_impl(int64_t value_bits,
                                                     NativeJsonBuffer* output);
int64_t native_builtin_json_object_new_value_impl(void);
int64_t native_builtin_json_static_object_new_impl(void);
int64_t native_builtin_json_as_object_impl(int64_t value_bits);
int64_t native_builtin_json_array_new_value_impl(void);
VjNativeString* native_builtin_json_value_type_impl(int64_t value_bits);
VjNativeString* native_builtin_json_node_type_impl(int64_t value_bits);
VjNativeString* native_builtin_json_text_value_impl(int64_t value_bits);
bool native_builtin_json_object_set_value_impl(int64_t obj_bits, const VjNativeString* key,
                                               int64_t value_bits);
bool native_builtin_json_static_object_set_impl(int64_t obj_bits, const VjNativeString* key,
                                                int64_t value_bits);
bool native_builtin_json_static_object_set_string_impl(int64_t obj_bits,
                                                       const VjNativeString* key,
                                                       const VjNativeString* value);
bool native_builtin_json_static_object_set_int_string_impl(int64_t obj_bits,
                                                           const VjNativeString* key,
                                                           int64_t value);
bool native_builtin_json_static_object_set_array_impl(int64_t obj_bits,
                                                      const VjNativeString* key,
                                                      int64_t array_bits);
int64_t native_builtin_json_object_get_value_impl(int64_t obj_bits, const VjNativeString* key);
VjNativeString* native_builtin_json_object_get_string_impl(int64_t obj_bits,
                                                           const VjNativeString* key);
VjNativeString* native_builtin_json_object_get_text_impl(int64_t obj_bits,
                                                         const VjNativeString* key);
VjNativeString* native_builtin_json_object_get_text_insensitive_impl(
    int64_t obj_bits, const VjNativeString* key);
VjNativeString* native_builtin_json_object_get_string_default_impl(
    int64_t obj_bits, const VjNativeString* key, const VjNativeString* fallback);
int64_t native_builtin_json_object_get_int_impl(int64_t obj_bits, const VjNativeString* key);
bool native_builtin_json_object_get_bool_impl(int64_t obj_bits, const VjNativeString* key);
int64_t native_builtin_json_object_get_object_impl(int64_t obj_bits, const VjNativeString* key);
int64_t native_builtin_json_object_get_array_impl(int64_t obj_bits, const VjNativeString* key);
int64_t native_builtin_json_object_keys_value_impl(int64_t obj_bits);
int64_t native_builtin_json_object_key_count_impl(int64_t obj_bits);
bool native_builtin_json_object_has_value_impl(int64_t obj_bits, const VjNativeString* key);
bool native_builtin_json_object_remove_value_impl(int64_t obj_bits, const VjNativeString* key);
bool native_builtin_json_array_push_value_impl(int64_t arr_bits, int64_t value_bits);
int64_t native_builtin_json_array_get_value_impl(int64_t arr_bits, int64_t index);
VjNativeString* native_builtin_json_array_get_string_impl(int64_t arr_bits, int64_t index);
int64_t native_builtin_json_array_get_int_impl(int64_t arr_bits, int64_t index);
bool native_builtin_json_array_get_bool_impl(int64_t arr_bits, int64_t index);
int64_t native_builtin_json_array_get_object_impl(int64_t arr_bits, int64_t index);
int64_t native_builtin_json_array_get_array_impl(int64_t arr_bits, int64_t index);
bool native_builtin_json_array_set_value_impl(int64_t arr_bits, int64_t index, int64_t value_bits);
int64_t native_builtin_json_array_length_value_impl(int64_t arr_bits);
int64_t native_builtin_json_array_slice_value_impl(int64_t arr_bits, int64_t start, int64_t end);
int64_t native_builtin_json_get_value_path_impl(int64_t root_bits, const VjNativeString* path);
VjNativeString* native_builtin_json_get_string_path_impl(int64_t root_bits,
                                                         const VjNativeString* path);
int64_t native_builtin_json_get_int_path_impl(int64_t root_bits, const VjNativeString* path);
bool native_builtin_json_get_bool_path_impl(int64_t root_bits, const VjNativeString* path);
int64_t native_builtin_json_get_object_path_impl(int64_t root_bits, const VjNativeString* path);
int64_t native_builtin_json_get_array_path_impl(int64_t root_bits, const VjNativeString* path);

}  // namespace vj::runtime
