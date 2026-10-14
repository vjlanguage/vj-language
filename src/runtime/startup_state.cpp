#include "vj/startup_state.hpp"

#include <cstring>
#include <limits>
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <vector>

#include "utils/vj_alloc.hpp"
#include "vj/runtime/vj_native_db_impl.hpp"
#include "vj/runtime/vj_native_socket_impl.hpp"
#include "vj/runtime/vj_native_task_impl.hpp"
#include "vj/runtime/types_impl.hpp"
#include "vj/types.hpp"
#include "vj/json.hpp"
#include "vj/vm_closure_impl.hpp"
#include "vj/vm_stdlib_db_impl.hpp"
#include "vj/runtime_feedback.hpp"
#include "vj/value_objects_impl.hpp"
#include "vj/vm.hpp"

namespace {

constexpr uint32_t kMagic = 0x565A5354; // "VZST"
constexpr uint32_t kCombinedMagic = 0x565A5253; // "VZRS"
constexpr uint16_t kVersion = 4;
constexpr uint16_t kCombinedVersion = 1;
constexpr size_t kHeaderSize = 12;
constexpr size_t kCombinedHeaderSize = 24;
constexpr size_t kMaxStateSize = 64U * 1024U * 1024U;
constexpr size_t kMaxObjectCount = 1U * 1024U * 1024U;

enum ValueKind : uint8_t {
    Null = 0,
    Bool = 1,
    Int = 2,
    Double = 3,
    String = 4,
    Array = 5,
    Object = 6,
    Reference = 7,
    Function = 8,
    Closure = 9,
    Upvalue = 10,
    Json = 11,
};

void put16(std::vector<uint8_t>* out, uint16_t value) {
    out->push_back(static_cast<uint8_t>(value));
    out->push_back(static_cast<uint8_t>(value >> 8U));
}

void put32(std::vector<uint8_t>* out, uint32_t value) {
    for (int i = 0; i < 4; ++i) out->push_back(static_cast<uint8_t>(value >> (i * 8)));
}

void put64(std::vector<uint8_t>* out, uint64_t value) {
    for (int i = 0; i < 8; ++i) out->push_back(static_cast<uint8_t>(value >> (i * 8)));
}

uint16_t get16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | static_cast<uint16_t>(p[1]) << 8U;
}

uint32_t get32(const uint8_t* p) {
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) value |= static_cast<uint32_t>(p[i]) << (i * 8);
    return value;
}

uint64_t get64(const uint8_t* p) {
    uint64_t value = 0;
    for (int i = 0; i < 8; ++i) value |= static_cast<uint64_t>(p[i]) << (i * 8);
    return value;
}

bool fits(size_t cursor, size_t amount, size_t size) {
    return cursor <= size && amount <= size - cursor;
}

bool scan_state_value_for_metadata(const uint8_t* bytes, size_t size, size_t* cursor,
                                   ValueKind kind, std::unordered_set<uint64_t>* identities,
                                   size_t depth);

bool skip_state_string(const uint8_t* bytes, size_t size, size_t* cursor) {
    if (!bytes || !cursor || !fits(*cursor, 4, size)) return false;
    const uint32_t length = get32(bytes + *cursor);
    *cursor += 4;
    if (!fits(*cursor, length, size)) return false;
    *cursor += length;
    return true;
}

bool scan_state_callable(const uint8_t* bytes, size_t size, size_t* cursor,
                         bool closure, std::unordered_set<uint64_t>* identities,
                         size_t depth) {
    if (!fits(*cursor, 4, size)) return false;
    *cursor += 4; // object-table identity
    if (!skip_state_string(bytes, size, cursor) || !fits(*cursor, 8, size)) return false;
    *cursor += 8; // module checksum and function index
    if (!skip_state_string(bytes, size, cursor)) return false;
    if (!closure) return true;
    if (!fits(*cursor, 4, size)) return false;
    const uint32_t upvalue_count = get32(bytes + *cursor);
    *cursor += 4;
    for (uint32_t index = 0; index < upvalue_count; ++index) {
        if (!fits(*cursor, 1, size)) return false;
        const ValueKind kind = static_cast<ValueKind>(bytes[(*cursor)++]);
        if (!scan_state_value_for_metadata(bytes, size, cursor, kind, identities, depth + 1)) {
            return false;
        }
    }
    return true;
}

bool scan_state_value_for_metadata(const uint8_t* bytes, size_t size, size_t* cursor,
                                   ValueKind kind, std::unordered_set<uint64_t>* identities,
                                   size_t depth) {
    if (!bytes || !cursor || !identities || depth > 256) return false;
    switch (kind) {
        case Null:
        case Reference:
            return fits(*cursor, kind == Reference ? 4 : 0, size) &&
                   (*cursor += kind == Reference ? 4 : 0, true);
        case Bool:
            if (!fits(*cursor, 1, size)) return false;
            ++*cursor;
            return true;
        case Int:
        case Double:
            if (!fits(*cursor, 8, size)) return false;
            *cursor += 8;
            return true;
        case String:
            return skip_state_string(bytes, size, cursor);
        case Json: {
            if (!fits(*cursor, 8, size)) return false;
            *cursor += 4; // object-table identity
            const uint32_t json_size = get32(bytes + *cursor);
            *cursor += 4;
            if (!fits(*cursor, json_size, size)) return false;
            *cursor += json_size;
            return true;
        }
        case Array: {
            if (!fits(*cursor, 8, size)) return false;
            *cursor += 4; // object-table identity
            const uint32_t count = get32(bytes + *cursor);
            *cursor += 4;
            for (uint32_t index = 0; index < count; ++index) {
                if (!fits(*cursor, 1, size)) return false;
                const ValueKind child = static_cast<ValueKind>(bytes[(*cursor)++]);
                if (!scan_state_value_for_metadata(bytes, size, cursor, child, identities,
                                                   depth + 1)) return false;
            }
            return true;
        }
        case Object: {
            if (!fits(*cursor, 9, size)) return false;
            *cursor += 4; // object-table identity
            const uint32_t field_count = get32(bytes + *cursor);
            *cursor += 4;
            const uint8_t descriptor_kind = bytes[(*cursor)++];
            if (descriptor_kind > 1) return false;
            if (descriptor_kind == 1) {
                if (!skip_state_string(bytes, size, cursor) || !fits(*cursor, 12, size)) {
                    return false;
                }
                *cursor += 4; // artifact-local type ID
                identities->insert(get64(bytes + *cursor));
                *cursor += 8; // artifact identity
                if (!skip_state_string(bytes, size, cursor)) return false;
            }
            for (uint32_t index = 0; index < field_count; ++index) {
                if (!skip_state_string(bytes, size, cursor) || !fits(*cursor, 1, size)) {
                    return false;
                }
                const ValueKind child = static_cast<ValueKind>(bytes[(*cursor)++]);
                if (!scan_state_value_for_metadata(bytes, size, cursor, child, identities,
                                                   depth + 1)) return false;
            }
            return true;
        }
        case Function:
            return scan_state_callable(bytes, size, cursor, false, identities, depth + 1);
        case Closure:
            return scan_state_callable(bytes, size, cursor, true, identities, depth + 1);
        case Upvalue:
            if (!fits(*cursor, 4, size)) return false;
            *cursor += 4;
            if (!fits(*cursor, 1, size)) return false;
            return scan_state_value_for_metadata(
                bytes, size, cursor, static_cast<ValueKind>(bytes[(*cursor)++]), identities,
                depth + 1);
    }
    return false;
}

bool append_value(std::vector<uint8_t>* out, VjValue value,
                  std::vector<const VjObj*>* object_table,
                  std::unordered_map<const VjObj*, uint32_t>* object_index,
                  size_t depth);

bool append_upvalue(std::vector<uint8_t>* out, const VjUpvalue* upvalue,
                    std::vector<const VjObj*>* object_table,
                    std::unordered_map<const VjObj*, uint32_t>* object_index,
                    size_t depth) {
    if (!out || !upvalue || !object_table || !object_index ||
        !upvalue->is_closed || upvalue->location != &upvalue->closed) {
        return false;
    }
    auto existing = object_index->find(&upvalue->obj);
    if (existing != object_index->end()) {
        out->push_back(Reference);
        put32(out, existing->second);
        return true;
    }
    if (object_table->size() >= kMaxObjectCount) return false;
    const uint32_t object_id = static_cast<uint32_t>(object_table->size());
    object_table->push_back(&upvalue->obj);
    object_index->emplace(&upvalue->obj, object_id);
    out->push_back(Upvalue);
    put32(out, object_id);
    return append_value(out, upvalue->closed, object_table, object_index, depth + 1);
}

bool append_function_identity(std::vector<uint8_t>* out, const VjFunction* function) {
    if (!out || !function || !function->module || !function->module->name ||
        !function->name || function->name->length > std::numeric_limits<uint32_t>::max() ||
        function->module->header.checksum == 0) {
        return false;
    }
    const size_t module_length = std::strlen(function->module->name);
    if (module_length > std::numeric_limits<uint32_t>::max()) return false;
    put32(out, static_cast<uint32_t>(module_length));
    out->insert(out->end(), function->module->name,
                function->module->name + module_length);
    put32(out, function->module->header.checksum);
    put32(out, function->func_idx);
    put32(out, function->name->length);
    out->insert(out->end(), function->name->chars,
                function->name->chars + function->name->length);
    return true;
}

bool append_callable(std::vector<uint8_t>* out, VjValue value,
                     std::vector<const VjObj*>* object_table,
                     std::unordered_map<const VjObj*, uint32_t>* object_index,
                     size_t depth) {
    if (!out || !object_table || !object_index) return false;
    VjFunction* function = nullptr;
    VjClosure* closure = nullptr;
    const bool is_function = vj_is_function(value);
    if (is_function) {
        function = vj_as_function(value);
    } else if (vj_is_closure(value)) {
        closure = vj_as_closure(value);
        function = closure ? closure->function : nullptr;
    }
    if (!function || !function->module || !function->name) return false;
    const VjObj* identity_object = is_function
        ? reinterpret_cast<const VjObj*>(function)
        : reinterpret_cast<const VjObj*>(closure);
    auto existing = object_index->find(identity_object);
    if (existing != object_index->end()) {
        out->push_back(Reference);
        put32(out, existing->second);
        return true;
    }
    if (object_table->size() >= kMaxObjectCount) return false;
    const uint32_t object_id = static_cast<uint32_t>(object_table->size());
    object_table->push_back(identity_object);
    object_index->emplace(identity_object, object_id);
    out->push_back(is_function ? Function : Closure);
    put32(out, object_id);
    if (!append_function_identity(out, function)) return false;
    if (is_function) return true;
    if (!closure || closure->upvalue_count > std::numeric_limits<uint32_t>::max() ||
        (closure->upvalue_count > 0 && !closure->upvalues)) {
        return false;
    }
    put32(out, static_cast<uint32_t>(closure->upvalue_count));
    for (size_t index = 0; index < closure->upvalue_count; ++index) {
        if (!append_upvalue(out, closure->upvalues[index], object_table, object_index, depth + 1)) {
            return false;
        }
    }
    return true;
}

bool append_json(std::vector<uint8_t>* out, VjValue value,
                 std::vector<const VjObj*>* object_table,
                 std::unordered_map<const VjObj*, uint32_t>* object_index) {
    if (!out || !vj_is_json(value) || !object_table || !object_index) return false;
    VjJsonObject* json = vj_as_json(value);
    if (!json || json->deferred_static || !json->json) {
        return false;
    }
    auto existing = object_index->find(&json->obj);
    if (existing != object_index->end()) {
        out->push_back(Reference);
        put32(out, existing->second);
        return true;
    }
    size_t length = 0;
    char* text = vj_json_stringify_n(json->json, &length);
    if (!text || length > std::numeric_limits<uint32_t>::max()) {
        vj_heap_free(text);
        return false;
    }
    if (object_table->size() >= kMaxObjectCount) {
        vj_heap_free(text);
        return false;
    }
    const uint32_t object_id = static_cast<uint32_t>(object_table->size());
    object_table->push_back(&json->obj);
    object_index->emplace(&json->obj, object_id);
    out->push_back(Json);
    put32(out, object_id);
    put32(out, static_cast<uint32_t>(length));
    out->insert(out->end(), text, text + length);
    vj_heap_free(text);
    return true;
}

bool is_live_process_resource(int64_t handle) {
    if (handle < 0) return false;
    const uint64_t raw_handle = static_cast<uint64_t>(handle);
    return vj::vm::vj_stdlib_db_is_live_handle_impl(handle) ||
           vj::runtime::native_db_is_connection_impl(handle) != 0 ||
           vj::runtime::native_db_is_result_impl(handle) != 0 ||
           vj::runtime::native_db_is_pool_impl(handle) != 0 ||
           vj::runtime::native_db_is_statement_impl(handle) != 0 ||
           vj::runtime::native_socket_is_listener_impl(raw_handle) ||
           vj::runtime::native_socket_is_connection_impl(raw_handle) ||
           vj::runtime::native_socket_is_udp_impl(raw_handle) ||
           vj::runtime::native_task_is_task_impl(raw_handle);
}

bool append_value(std::vector<uint8_t>* out, VjValue value,
                  std::vector<const VjObj*>* object_table,
                  std::unordered_map<const VjObj*, uint32_t>* object_index,
                  size_t depth) {
    // The object table is the V8-style identity boundary: serialized values
    // contain stable table IDs, never process addresses. A new object is
    // entered before its children, so cycles and shared subgraphs can use a
    // reference to an already allocated table slot.
    constexpr size_t kMaxDepth = 256;
    if (!out || !object_table || !object_index || depth > kMaxDepth) return false;
    if (vj_is_function(value) || vj_is_closure(value)) {
        return append_callable(out, value, object_table, object_index, depth);
    }
    if (vj_is_json(value)) {
        return append_json(out, value, object_table, object_index);
    }
    if (vj_is_null(value)) {
        out->push_back(Null);
        return true;
    }
    if (vj_is_bool(value)) {
        out->push_back(Bool);
        out->push_back(vj_as_bool(value) ? 1 : 0);
        return true;
    }
    if (vj_is_int(value)) {
        // vj_is_int also accepts boxed int64 objects. Their pointer is not
        // relocatable, so only the inline 48-bit representation is allowed.
        if ((value.bits & (QNAN_TAG_MASK | TAG_MASK)) !=
            (QNAN | (static_cast<uint64_t>(VJ_TAG_INT) << TAG_SHIFT))) {
            return false;
        }
        // Native resources use integer IDs at the stdlib boundary, but the
        // IDs are process-local and cannot cross a startup-image boundary.
        // Fail closed when an active resource ID is selected instead of
        // serializing it as an apparently relocatable primitive.
        if (is_live_process_resource(vj_as_int(value))) return false;
        out->push_back(Int);
        put64(out, static_cast<uint64_t>(vj_as_int(value)));
        return true;
    }
    if (vj_is_double(value)) {
        out->push_back(Double);
        put64(out, value.bits);
        return true;
    }
    if (vj_is_string(value)) {
        const VjString* string = vj_as_string(value);
        if (!string || string->length > std::numeric_limits<uint32_t>::max()) return false;
        out->push_back(String);
        put32(out, string->length);
        out->insert(out->end(), string->chars, string->chars + string->length);
        return true;
    }
    if (vj_is_array(value)) {
        VjArray* array = vj_as_array(value);
        if (!array || array->count > std::numeric_limits<uint32_t>::max()) return false;
        auto existing = object_index->find(&array->obj);
        if (existing != object_index->end()) {
            out->push_back(Reference);
            put32(out, existing->second);
            return true;
        }
        if (object_table->size() >= kMaxObjectCount) return false;
        const uint32_t object_id = static_cast<uint32_t>(object_table->size());
        object_table->push_back(&array->obj);
        object_index->emplace(&array->obj, object_id);
        out->push_back(Array);
        put32(out, object_id);
        put32(out, static_cast<uint32_t>(array->count));
        for (size_t index = 0; index < array->count; ++index) {
            if (!append_value(out, vj_array_get(array, index), object_table, object_index,
                              depth + 1)) {
                return false;
            }
        }
        return true;
    }
    if (vj_is_object(value)) {
        VjObject* object = vj_as_object(value);
        // Lazy and resource-backed objects still require owner-specific
        // rebinding. Typed objects are admitted only with a stable metadata
        // identity; their process-local shape pointer is never serialized.
        const VjTypeInfo* type = object && object->type_id != 0
            ? vj::runtime::type_get_impl(object->type_id) : nullptr;
        if (!object || object->lazy_loader || object->lazy_loaded ||
            object->field_count > std::numeric_limits<uint32_t>::max() ||
            !object->field_names || !object->fields) {
            return false;
        }
        if (object->type_id != 0 &&
            (!type || !type->module_name || type->module_name[0] == '\0' ||
             !type->name || type->name[0] == '\0' || type->artifact_id == 0 ||
             type->artifact_identity == 0 || type->field_count != object->field_count)) {
            return false;
        }
        auto existing = object_index->find(&object->obj);
        if (existing != object_index->end()) {
            out->push_back(Reference);
            put32(out, existing->second);
            return true;
        }
        if (object_table->size() >= kMaxObjectCount) return false;
        const uint32_t object_id = static_cast<uint32_t>(object_table->size());
        object_table->push_back(&object->obj);
        object_index->emplace(&object->obj, object_id);
        out->push_back(Object);
        put32(out, object_id);
        put32(out, static_cast<uint32_t>(object->field_count));
        out->push_back(object->type_id == 0 ? 0 : 1);
        if (object->type_id != 0) {
            const size_t module_size = std::strlen(type->module_name);
            const size_t type_name_size = std::strlen(type->name);
            if (module_size > std::numeric_limits<uint32_t>::max() ||
                type_name_size > std::numeric_limits<uint32_t>::max()) return false;
            put32(out, static_cast<uint32_t>(module_size));
            out->insert(out->end(), type->module_name, type->module_name + module_size);
            put32(out, type->artifact_id);
            put64(out, type->artifact_identity);
            put32(out, static_cast<uint32_t>(type_name_size));
            out->insert(out->end(), type->name, type->name + type_name_size);
        }
        for (size_t index = 0; index < object->field_count; ++index) {
            VjString* name = object->field_names[index];
            if (!name || name->length > std::numeric_limits<uint32_t>::max()) {
                return false;
            }
            put32(out, name->length);
            out->insert(out->end(), name->chars, name->chars + name->length);
            if (!append_value(out, object->fields[index], object_table, object_index,
                              depth + 1)) {
                return false;
            }
        }
        return true;
    }
    return false;
}

bool read_string(const uint8_t* bytes, size_t size, size_t* cursor,
                 std::string* value) {
    if (!bytes || !cursor || !value || !fits(*cursor, 4, size)) return false;
    const uint32_t length = get32(bytes + *cursor);
    *cursor += 4;
    if (!fits(*cursor, length, size)) return false;
    value->assign(reinterpret_cast<const char*>(bytes + *cursor), length);
    *cursor += length;
    return true;
}

bool restore_function_identity(VjVM* vm, const uint8_t* bytes, size_t size,
                               size_t* cursor, VjClosure** canonical_out) {
    if (!vm || !bytes || !cursor || !canonical_out) {
        return false;
    }
    *canonical_out = nullptr;
    std::string module_name;
    std::string function_name;
    if (!read_string(bytes, size, cursor, &module_name) ||
        !fits(*cursor, 4 + 4, size)) {
        return false;
    }
    const uint32_t checksum = get32(bytes + *cursor);
    *cursor += 4;
    const uint32_t function_index = get32(bytes + *cursor);
    *cursor += 4;
    if (!read_string(bytes, size, cursor, &function_name)) {
        return false;
    }

    BCModule* module = nullptr;
    BCModule* checksum_match = nullptr;
    size_t checksum_match_count = 0;
    for (size_t index = 0; index < vm->module_count; ++index) {
        BCModule* candidate = vm->modules[index];
        if (!candidate || candidate->header.checksum != checksum) continue;
        checksum_match = candidate;
        ++checksum_match_count;
        if (candidate->name && module_name == candidate->name) {
            module = candidate;
        }
    }
    // Linked modules are created with the logical name "linked", while the
    // bytecode reader must use a neutral name because the serialized format
    // historically carries no module-name field. The deployment checksum is
    // therefore the authoritative identity; retain the name match only when
    // it is available, and reject ambiguous checksum matches.
    if (!module && checksum_match_count == 1) module = checksum_match;
    if (!module || function_index >= module->func_table.count) {
        return false;
    }
    const BCFuncDef* definition = bc_func_get(module, function_index);
    const BCConstant* name_constant = definition
        ? bc_const_get(module, definition->name_idx) : nullptr;
    const char* definition_name = name_constant && name_constant->type == BC_TYPE_STRING
        ? bc_const_get_string(module, name_constant) : nullptr;
    if (!definition_name || function_name != definition_name) {
        return false;
    }
    VjClosure* canonical = vj::vm::vj_vm_get_module_function_impl(
        vm, module, function_index);
    if (!canonical || !canonical->function) {
        return false;
    }
    *canonical_out = canonical;
    return true;
}

bool restore_value_tree(VjVM* vm, const uint8_t* bytes, size_t size, size_t* cursor,
                   ValueKind kind, VjValue* value_out, size_t depth) {
    constexpr size_t kMaxDepth = 256;
    if (!vm || !bytes || !cursor || !value_out || depth > kMaxDepth) return false;
    switch (kind) {
        case Null: *value_out = vj_value_null(); return true;
        case Bool:
            if (!fits(*cursor, 1, size)) return false;
            *value_out = vj_value_bool(bytes[(*cursor)++] != 0);
            return true;
        case Int:
            if (!fits(*cursor, 8, size)) return false;
            *value_out = vj_value_int(static_cast<int64_t>(get64(bytes + *cursor)));
            *cursor += 8;
            return true;
        case Double:
            if (!fits(*cursor, 8, size)) return false;
            value_out->bits = get64(bytes + *cursor);
            *cursor += 8;
            return true;
        case String: {
            if (!fits(*cursor, 4, size)) return false;
            const uint32_t length = get32(bytes + *cursor);
            *cursor += 4;
            if (!fits(*cursor, length, size)) return false;
            VjString* string = vj_string_new(
                reinterpret_cast<const char*>(bytes + *cursor), length);
            if (!string) return false;
            *value_out = vj_value_string(string);
            *cursor += length;
            return true;
        }
        case Array: {
            if (!fits(*cursor, 4, size)) return false;
            const uint32_t count = get32(bytes + *cursor);
            *cursor += 4;
            if (count > size - *cursor) return false;
            VjArray* array = vj_array_new(0);
            if (!array) return false;
            for (uint32_t index = 0; index < count; ++index) {
                if (!fits(*cursor, 1, size)) return false;
                const ValueKind child_kind = static_cast<ValueKind>(bytes[(*cursor)++]);
                VjValue child = vj_value_null();
                if (!restore_value_tree(vm, bytes, size, cursor, child_kind, &child, depth + 1)) {
                    return false;
                }
                vj_array_push(array, child);
            }
            *value_out = vj_value_array(array);
            return true;
        }
        case Object: {
            if (!fits(*cursor, 4, size)) return false;
            const uint32_t count = get32(bytes + *cursor);
            *cursor += 4;
            VjObject* object = vj_object_new(0, count);
            if (!object) return false;
            for (uint32_t index = 0; index < count; ++index) {
                if (!fits(*cursor, 4, size)) return false;
                const uint32_t name_size = get32(bytes + *cursor);
                *cursor += 4;
                if (!fits(*cursor, name_size, size)) return false;
                VjString* name = vj_string_new(
                    reinterpret_cast<const char*>(bytes + *cursor), name_size);
                if (!name) return false;
                *cursor += name_size;
                if (!fits(*cursor, 1, size)) return false;
                const ValueKind child_kind = static_cast<ValueKind>(bytes[(*cursor)++]);
                VjValue child = vj_value_null();
                if (!restore_value_tree(vm, bytes, size, cursor, child_kind, &child, depth + 1)) {
                    return false;
                }
                vj_object_set_field_name(object, index, name);
                if (!vj::vm::vj_object_set_field_impl(object, index, child)) return false;
            }
            *value_out = vj_value_object(object);
            return true;
        }
        default: return false;
    }
}

bool restore_value_graph(VjVM* vm, const uint8_t* bytes, size_t size, size_t* cursor,
                         ValueKind kind, VjValue* value_out,
                         std::vector<VjValue>* object_table, size_t depth,
                         bool has_type_descriptors) {
    constexpr size_t kMaxDepth = 256;
    if (!vm || !bytes || !cursor || !value_out || !object_table || depth > kMaxDepth) return false;
    switch (kind) {
        case Reference: {
            if (!fits(*cursor, 4, size)) return false;
            const uint32_t object_id = get32(bytes + *cursor);
            *cursor += 4;
            if (object_id >= object_table->size()) return false;
            *value_out = (*object_table)[object_id];
            return true;
        }
        case Function: {
            if (!fits(*cursor, 4, size)) return false;
            const uint32_t object_id = get32(bytes + *cursor);
            *cursor += 4;
            if (object_id != object_table->size() || object_id >= kMaxObjectCount) {
                return false;
            }
            VjClosure* canonical = nullptr;
            if (!restore_function_identity(vm, bytes, size, cursor, &canonical)) return false;
            *value_out = vj_value_function(canonical->function);
            object_table->push_back(*value_out);
            return true;
        }
        case Closure: {
            if (!fits(*cursor, 4, size)) return false;
            const uint32_t object_id = get32(bytes + *cursor);
            *cursor += 4;
            if (object_id != object_table->size() || object_id >= kMaxObjectCount) {
                return false;
            }
            VjClosure* canonical = nullptr;
            if (!restore_function_identity(vm, bytes, size, cursor, &canonical) ||
                !fits(*cursor, 4, size)) return false;
            const uint32_t capture_count = get32(bytes + *cursor);
            *cursor += 4;
            if (canonical->function->upvalue_count != 0 &&
                canonical->function->upvalue_count != capture_count) return false;
            if (capture_count == 0) {
                *value_out = vj_value_closure(canonical);
                object_table->push_back(*value_out);
                return true;
            }
            canonical->function->upvalue_count = capture_count;
            VjClosure* closure = vj_closure_new(canonical->function);
            if (!closure || !closure->upvalues) return false;
            *value_out = vj_value_closure(closure);
            object_table->push_back(*value_out);
            for (uint32_t index = 0; index < capture_count; ++index) {
                if (!fits(*cursor, 1, size)) return false;
                const ValueKind child_kind = static_cast<ValueKind>(bytes[(*cursor)++]);
                VjValue child = vj_value_null();
                if (!restore_value_graph(vm, bytes, size, cursor, child_kind, &child,
                                         object_table, depth + 1, has_type_descriptors) ||
                    !vj_is_obj(child) || vj_as_obj(child)->type != VJ_OBJ_UPVALUE) {
                    return false;
                }
                closure->upvalues[index] = reinterpret_cast<VjUpvalue*>(vj_as_obj(child));
            }
            return true;
        }
        case Upvalue: {
            if (!fits(*cursor, 4, size)) return false;
            const uint32_t object_id = get32(bytes + *cursor);
            *cursor += 4;
            if (object_id != object_table->size() || object_id >= kMaxObjectCount) {
                return false;
            }
            VjUpvalue* upvalue = vj_upvalue_new(nullptr);
            if (!upvalue) return false;
            *value_out = vj_value_obj(&upvalue->obj);
            object_table->push_back(*value_out);
            if (!fits(*cursor, 1, size)) return false;
            const ValueKind child_kind = static_cast<ValueKind>(bytes[(*cursor)++]);
            VjValue child = vj_value_null();
            if (!restore_value_graph(vm, bytes, size, cursor, child_kind, &child,
                                     object_table, depth + 1, has_type_descriptors)) {
                return false;
            }
            upvalue->closed = child;
            upvalue->location = &upvalue->closed;
            upvalue->is_closed = true;
            return true;
        }
        case Json: {
            if (!fits(*cursor, 8, size)) return false;
            const uint32_t object_id = get32(bytes + *cursor);
            const uint32_t length = get32(bytes + *cursor + 4);
            *cursor += 8;
            if (object_id != object_table->size() || object_id >= kMaxObjectCount ||
                !fits(*cursor, length, size)) return false;
            VjJsonResult parsed = vj_json_parse_n(
                reinterpret_cast<const char*>(bytes + *cursor), length);
            *cursor += length;
            if (!parsed.value || parsed.error) {
                vj_json_result_free(&parsed);
                return false;
            }
            VjJsonObject* wrapper = vj_json_wrap_value(parsed.value);
            parsed.value = nullptr;
            vj_json_result_free(&parsed);
            if (!wrapper) return false;
            *value_out = vj_value_obj(&wrapper->obj);
            object_table->push_back(*value_out);
            return true;
        }
        case Array: {
            if (!fits(*cursor, 8, size)) return false;
            const uint32_t object_id = get32(bytes + *cursor);
            const uint32_t count = get32(bytes + *cursor + 4);
            *cursor += 8;
            if (object_id != object_table->size() || object_id >= kMaxObjectCount) return false;
            if (count > size - *cursor) return false;
            VjArray* array = vj_array_new(0);
            if (!array) return false;
            VjValue array_value = vj_value_array(array);
            object_table->push_back(array_value);
            for (uint32_t index = 0; index < count; ++index) {
                if (!fits(*cursor, 1, size)) return false;
                const ValueKind child_kind = static_cast<ValueKind>(bytes[(*cursor)++]);
                VjValue child = vj_value_null();
                if (!restore_value_graph(vm, bytes, size, cursor, child_kind, &child,
                                         object_table, depth + 1, has_type_descriptors)) return false;
                vj_array_push(array, child);
            }
            *value_out = array_value;
            return true;
        }
        case Object: {
            if (!fits(*cursor, 8, size)) return false;
            const uint32_t object_id = get32(bytes + *cursor);
            const uint32_t count = get32(bytes + *cursor + 4);
            *cursor += 8;
            if (object_id != object_table->size() || object_id >= kMaxObjectCount) return false;
            uint32_t type_id = 0;
            if (has_type_descriptors) {
                if (!fits(*cursor, 1, size)) return false;
                const uint8_t descriptor_kind = bytes[(*cursor)++];
                if (descriptor_kind > 1) return false;
                if (descriptor_kind == 1) {
                    if (!fits(*cursor, 4, size)) return false;
                    const uint32_t module_size = get32(bytes + *cursor);
                    *cursor += 4;
                    if (!fits(*cursor, static_cast<size_t>(module_size) + 4 + 8 + 4, size)) {
                        return false;
                    }
                    const std::string module_name(
                        reinterpret_cast<const char*>(bytes + *cursor), module_size);
                    *cursor += module_size;
                    const uint32_t artifact_id = get32(bytes + *cursor);
                    *cursor += 4;
                    const uint64_t artifact_identity = get64(bytes + *cursor);
                    *cursor += 8;
                    const uint32_t type_name_size = get32(bytes + *cursor);
                    *cursor += 4;
                    if (!fits(*cursor, static_cast<size_t>(type_name_size), size)) return false;
                    const std::string type_name(
                        reinterpret_cast<const char*>(bytes + *cursor), type_name_size);
                    *cursor += type_name_size;
                    const VjTypeInfo* type =
                        vj::runtime::type_find_by_module_artifact_impl(
                            module_name.c_str(), artifact_identity, artifact_id);
                    if (!type || type->artifact_identity != artifact_identity ||
                        !type->name || type_name != type->name ||
                        type->field_count != count) {
                        return false;
                    }
                    type_id = type->id;
                }
            }
            VjObject* object = vj_object_new(type_id, count);
            if (!object) return false;
            VjValue object_value = vj_value_object(object);
            object_table->push_back(object_value);
            for (uint32_t index = 0; index < count; ++index) {
                if (!fits(*cursor, 4, size)) return false;
                const uint32_t name_size = get32(bytes + *cursor);
                *cursor += 4;
                if (!fits(*cursor, static_cast<size_t>(name_size) + 1, size)) return false;
                VjString* name = vj_string_new(
                    reinterpret_cast<const char*>(bytes + *cursor), name_size);
                if (!name) return false;
                *cursor += name_size;
                if (!fits(*cursor, 1, size)) return false;
                const ValueKind child_kind = static_cast<ValueKind>(bytes[(*cursor)++]);
                VjValue child = vj_value_null();
                if (!restore_value_graph(vm, bytes, size, cursor, child_kind, &child,
                                         object_table, depth + 1, has_type_descriptors)) return false;
                vj_object_set_field_name(object, index, name);
                if (!vj::vm::vj_object_set_field_impl(object, index, child)) return false;
            }
            *value_out = object_value;
            return true;
        }
        case Null:
            *value_out = vj_value_null(); return true;
        case Bool:
            if (!fits(*cursor, 1, size)) return false;
            *value_out = vj_value_bool(bytes[(*cursor)++] != 0); return true;
        case Int:
            if (!fits(*cursor, 8, size)) return false;
            *value_out = vj_value_int(static_cast<int64_t>(get64(bytes + *cursor)));
            *cursor += 8; return true;
        case Double:
            if (!fits(*cursor, 8, size)) return false;
            value_out->bits = get64(bytes + *cursor); *cursor += 8; return true;
        case String: {
            if (!fits(*cursor, 4, size)) return false;
            const uint32_t length = get32(bytes + *cursor); *cursor += 4;
            if (!fits(*cursor, length, size)) return false;
            VjString* string = vj_string_new(
                reinterpret_cast<const char*>(bytes + *cursor), length);
            if (!string) return false;
            *value_out = vj_value_string(string); *cursor += length; return true;
        }
        default: return false;
    }
}

} // namespace

bool vj_startup_state_collect_type_artifact_identities(
    const uint8_t* bytes, size_t size, std::vector<uint64_t>* identities) {
    if (!bytes || !identities) return false;
    identities->clear();
    const uint8_t* primitive_bytes = bytes;
    size_t primitive_size = size;
    if (size >= kCombinedHeaderSize && get32(bytes) == kCombinedMagic) {
        if (get16(bytes + 4) != kCombinedVersion || get16(bytes + 6) != 0) return false;
        const uint64_t encoded_size = get64(bytes + 8);
        const uint64_t feedback_size = get64(bytes + 16);
        if (encoded_size > size - kCombinedHeaderSize ||
            feedback_size > size - kCombinedHeaderSize - encoded_size ||
            encoded_size + feedback_size != size - kCombinedHeaderSize) {
            return false;
        }
        primitive_bytes = bytes + kCombinedHeaderSize;
        primitive_size = static_cast<size_t>(encoded_size);
    }
    if (primitive_size < kHeaderSize || primitive_size > kMaxStateSize ||
        get32(primitive_bytes) != kMagic) return false;
    const uint16_t version = get16(primitive_bytes + 4);
    if (version != 1 && version != 2 && version != 3 && version != kVersion) return false;
    const uint32_t global_count = get32(primitive_bytes + 8);
    size_t cursor = kHeaderSize;
    std::unordered_set<uint64_t> unique;
    for (uint32_t index = 0; index < global_count; ++index) {
        if (!skip_state_string(primitive_bytes, primitive_size, &cursor) ||
            !fits(cursor, 1, primitive_size)) return false;
        const ValueKind kind = static_cast<ValueKind>(primitive_bytes[cursor++]);
        if (!scan_state_value_for_metadata(primitive_bytes, primitive_size, &cursor, kind,
                                           &unique, 0)) return false;
    }
    if (cursor != primitive_size) return false;
    identities->assign(unique.begin(), unique.end());
    return true;
}

VjStartupStateStatus vj_startup_state_serialize_selected_primitives(
    const VjVM* vm,
    VjStartupStateGlobalSelector selector,
    void* selector_context,
    uint8_t** bytes_out,
    size_t* size_out) {
    if (!vm || !bytes_out || !size_out)
        return VjStartupStateStatus::VJ_STARTUP_STATE_INVALID_ARGUMENT;
    *bytes_out = nullptr;
    *size_out = 0;
    if (vm->globals.count > std::numeric_limits<uint32_t>::max()) {
        return VjStartupStateStatus::VJ_STARTUP_STATE_UNSUPPORTED_VALUE;
    }

    std::vector<uint8_t> encoded;
    encoded.reserve(kHeaderSize + vm->globals.count * 24);
    put32(&encoded, kMagic);
    put16(&encoded, kVersion);
    put16(&encoded, 0);
    put32(&encoded, static_cast<uint32_t>(vm->globals.count));
    uint32_t selected_count = 0;
    std::vector<const VjObj*> object_table;
    std::unordered_map<const VjObj*, uint32_t> object_index;
    for (size_t i = 0; i < vm->globals.capacity; ++i) {
        const VjGlobal& global = vm->globals.entries[i];
        if (!global.name || !global.cell) continue;
        if (selector && !selector(global.name->chars, *global.cell, selector_context)) continue;
        ++selected_count;
        put32(&encoded, global.name->length);
        encoded.insert(encoded.end(), global.name->chars,
                       global.name->chars + global.name->length);
        if (!append_value(&encoded, *global.cell, &object_table, &object_index, 0)) {
            return VjStartupStateStatus::VJ_STARTUP_STATE_UNSUPPORTED_VALUE;
        }
        if (encoded.size() > kMaxStateSize)
            return VjStartupStateStatus::VJ_STARTUP_STATE_UNSUPPORTED_VALUE;
    }
    for (int i = 0; i < 4; ++i) {
        encoded[8 + i] = static_cast<uint8_t>(selected_count >> (i * 8));
    }
    if (selector && selected_count == 0)
        return VjStartupStateStatus::VJ_STARTUP_STATE_GLOBAL_RESTORE_FAILED;

    uint8_t* result = static_cast<uint8_t*>(vj_heap_alloc(encoded.size()));
    if (!result) return VjStartupStateStatus::VJ_STARTUP_STATE_OUT_OF_MEMORY;
    std::memcpy(result, encoded.data(), encoded.size());
    *bytes_out = result;
    *size_out = encoded.size();
    return VjStartupStateStatus::VJ_STARTUP_STATE_OK;
}

VjStartupStateStatus vj_startup_state_serialize_primitives(const VjVM* vm,
                                                            uint8_t** bytes_out,
                                                            size_t* size_out) {
    return vj_startup_state_serialize_selected_primitives(
        vm, nullptr, nullptr, bytes_out, size_out);
}

VjStartupStateStatus vj_startup_state_serialize_selected_with_feedback(
    const VjVM* vm,
    VjStartupStateGlobalSelector selector,
    void* selector_context,
    uint8_t** bytes_out,
    size_t* size_out) {
    if (!vm || !bytes_out || !size_out) {
        return VjStartupStateStatus::VJ_STARTUP_STATE_INVALID_ARGUMENT;
    }
    *bytes_out = nullptr;
    *size_out = 0;
    uint8_t* primitive_bytes = nullptr;
    size_t primitive_size = 0;
    const auto primitive_status = vj_startup_state_serialize_selected_primitives(
        vm, selector, selector_context, &primitive_bytes, &primitive_size);
    if (primitive_status != VjStartupStateStatus::VJ_STARTUP_STATE_OK) return primitive_status;

    uint8_t* feedback_bytes = nullptr;
    size_t feedback_size = 0;
    if (vm->runtime_profile_manager &&
        !vj_runtime_feedback_serialize_manager(
            vm->runtime_profile_manager, vm->current_module,
            &feedback_bytes, &feedback_size)) {
        vj_startup_state_free(primitive_bytes);
        return VjStartupStateStatus::VJ_STARTUP_STATE_OUT_OF_MEMORY;
    }
    if (feedback_size > kMaxStateSize - kCombinedHeaderSize ||
        primitive_size > kMaxStateSize - kCombinedHeaderSize - feedback_size) {
        vj_startup_state_free(primitive_bytes);
        vj_runtime_feedback_free_serialized(feedback_bytes);
        return VjStartupStateStatus::VJ_STARTUP_STATE_UNSUPPORTED_VALUE;
    }
    std::vector<uint8_t> combined;
    combined.reserve(kCombinedHeaderSize + primitive_size + feedback_size);
    put32(&combined, kCombinedMagic);
    put16(&combined, kCombinedVersion);
    put16(&combined, 0);
    put64(&combined, primitive_size);
    put64(&combined, feedback_size);
    combined.insert(combined.end(), primitive_bytes, primitive_bytes + primitive_size);
    if (feedback_size != 0) {
        combined.insert(combined.end(), feedback_bytes, feedback_bytes + feedback_size);
    }
    vj_startup_state_free(primitive_bytes);
    vj_runtime_feedback_free_serialized(feedback_bytes);
    auto* result = static_cast<uint8_t*>(vj_heap_alloc(combined.size()));
    if (!result) return VjStartupStateStatus::VJ_STARTUP_STATE_OUT_OF_MEMORY;
    std::memcpy(result, combined.data(), combined.size());
    *bytes_out = result;
    *size_out = combined.size();
    return VjStartupStateStatus::VJ_STARTUP_STATE_OK;
}

VjStartupStateStatus vj_startup_state_restore_primitives(VjVM* vm,
                                                          const uint8_t* bytes,
                                                          size_t size) {
    if (!vm || !bytes) return VjStartupStateStatus::VJ_STARTUP_STATE_INVALID_ARGUMENT;
    const uint16_t version = size >= 6 ? get16(bytes + 4) : 0;
    if (size < kHeaderSize || size > kMaxStateSize || get32(bytes) != kMagic ||
        (version != 1 && version != 2 && version != 3 && version != kVersion)) {
        return VjStartupStateStatus::VJ_STARTUP_STATE_MALFORMED;
    }
    const uint32_t count = get32(bytes + 8);
    size_t cursor = kHeaderSize;
    std::vector<VjValue> object_table;
    for (uint32_t index = 0; index < count; ++index) {
        if (!fits(cursor, 4, size)) return VjStartupStateStatus::VJ_STARTUP_STATE_MALFORMED;
        const uint32_t name_size = get32(bytes + cursor);
        cursor += 4;
        if (!fits(cursor, static_cast<size_t>(name_size) + 1, size)) {
            return VjStartupStateStatus::VJ_STARTUP_STATE_MALFORMED;
        }
        const char* name = reinterpret_cast<const char*>(bytes + cursor);
        cursor += name_size;
        const ValueKind kind = static_cast<ValueKind>(bytes[cursor++]);
        VjValue value = vj_value_null();
        const bool restored = version == kVersion
            ? restore_value_graph(vm, bytes, size, &cursor, kind, &value, &object_table, 0, true)
            : version == 3
            ? restore_value_graph(vm, bytes, size, &cursor, kind, &value, &object_table, 0, false)
            : restore_value_tree(vm, bytes, size, &cursor, kind, &value, 0);
        if (!restored) {
            return VjStartupStateStatus::VJ_STARTUP_STATE_MALFORMED;
        }
        std::string name_copy(name, name_size);
        VjValue existing = vj_value_null();
        bool global_present = vj_vm_get_global(vm, name_copy.c_str(), &existing);
        if (!global_present && vm->config.lazy_module_provider &&
            name_copy.find("::") != std::string::npos) {
            // A prepared state can select a global owned by a dependency that
            // was intentionally omitted from the eager module set. Restore
            // must publish that module before checking the global cell; the
            // same authenticated provider used by lazy function lookup owns
            // this logical-to-canonical module transition.
            vm->config.lazy_module_provider(
                vm->config.lazy_module_provider_context, vm, name_copy.c_str());
            global_present = vj_vm_get_global(vm, name_copy.c_str(), &existing);
        }
        if (!global_present) {
            // Restore is not a module-definition mechanism. The canonical
            // loader must publish the binding first, otherwise an image could
            // inject an arbitrary global into the current application.
            return VjStartupStateStatus::VJ_STARTUP_STATE_GLOBAL_RESTORE_FAILED;
        }
        if (!vj_vm_set_global(vm, name_copy.c_str(), value)) {
            return VjStartupStateStatus::VJ_STARTUP_STATE_GLOBAL_RESTORE_FAILED;
        }
    }
    return cursor == size ? VjStartupStateStatus::VJ_STARTUP_STATE_OK
                          : VjStartupStateStatus::VJ_STARTUP_STATE_MALFORMED;
}

VjStartupStateStatus vj_startup_state_restore_with_feedback(
    VjVM* vm, const uint8_t* bytes, size_t size) {
    if (!vm || !bytes) return VjStartupStateStatus::VJ_STARTUP_STATE_INVALID_ARGUMENT;
    if (size < kCombinedHeaderSize || get32(bytes) != kCombinedMagic) {
        return vj_startup_state_restore_primitives(vm, bytes, size);
    }
    if (get16(bytes + 4) != kCombinedVersion || get16(bytes + 6) != 0) {
        return VjStartupStateStatus::VJ_STARTUP_STATE_MALFORMED;
    }
    const uint64_t primitive_size = get64(bytes + 8);
    const uint64_t feedback_size = get64(bytes + 16);
    if (primitive_size > size - kCombinedHeaderSize ||
        feedback_size > size - kCombinedHeaderSize - primitive_size ||
        primitive_size + feedback_size != size - kCombinedHeaderSize) {
        return VjStartupStateStatus::VJ_STARTUP_STATE_MALFORMED;
    }
    const auto primitive_status = vj_startup_state_restore_primitives(
        vm, bytes + kCombinedHeaderSize, static_cast<size_t>(primitive_size));
    if (primitive_status != VjStartupStateStatus::VJ_STARTUP_STATE_OK) {
        return primitive_status;
    }
    if (feedback_size == 0) return VjStartupStateStatus::VJ_STARTUP_STATE_OK;
    if (!vm->current_module) return VjStartupStateStatus::VJ_STARTUP_STATE_MALFORMED;
    if (!vm->runtime_profile_manager) {
        vm->runtime_profile_manager = vj_runtime_feedback_manager_create();
        if (!vm->runtime_profile_manager) {
            return VjStartupStateStatus::VJ_STARTUP_STATE_OUT_OF_MEMORY;
        }
    }
    if (!vj_runtime_feedback_restore_manager(
            vm->runtime_profile_manager, vm->current_module,
            bytes + kCombinedHeaderSize + primitive_size,
            static_cast<size_t>(feedback_size))) {
        return VjStartupStateStatus::VJ_STARTUP_STATE_MALFORMED;
    }
    return VjStartupStateStatus::VJ_STARTUP_STATE_OK;
}

void vj_startup_state_free(uint8_t* bytes) {
    vj_heap_free(bytes);
}
