/**
 * @file introspection.cpp
 * @brief Read-only value-to-type resolution for the canonical registry.
 */

#include "vj/runtime/introspection_impl.hpp"

#include "vj/introspection.hpp"
#include "vj/types.hpp"
#include "vj/value.hpp"

#include <cstring>
#include <array>


namespace {

static const VjTypeInfo* kind_type(VjTypeKind kind) {
    return vj_type_find_kind(kind);
}

static const VjTypeInfo* object_type(VjObj* object) {
    if (!object) return nullptr;
    if (object->type == VJ_OBJ_OBJECT) {
        VjObject* value = reinterpret_cast<VjObject*>(object);
        if (value->type_id != 0) {
            const VjTypeInfo* descriptor = vj_type_get(value->type_id);
            if (descriptor) return descriptor;
        }
        return kind_type(VJ_TYPE_INSTANCE);
    }
    if (object->type == VJ_OBJ_INTERFACE) return kind_type(VJ_TYPE_INTERFACE);
    return kind_type(VJ_TYPE_OPAQUE);
}

static const VjTypeInfo* public_type(uint32_t type_id) {
    const VjTypeInfo* type = vj_type_get(type_id);
    if (vj_type_is_public(type)) return type;
    // Derived runtime descriptors are reachable through public field and
    // signature edges even though they are not source declarations and do
    // not receive standalone module exports. They are safe to expose as
    // structural graph nodes; named source declarations still require an
    // explicit public export.
    if (type && (type->kind == VJ_TYPE_ARRAY || type->kind == VJ_TYPE_MAP ||
                 type->kind == VJ_TYPE_FUNCTION || type->kind == VJ_TYPE_CLOSURE) &&
        type->fields == nullptr && type->methods == nullptr &&
        type->variants == nullptr) {
        return type;
    }
    return nullptr;
}

static const VjTypeInfo* authorized_type(uint32_t type_id, const char* module_name) {
    const VjTypeInfo* type = vj_type_get(type_id);
    if (public_type(type_id)) return type;
    if (!type || !module_name || !type->module_name) return nullptr;
    return std::strcmp(type->module_name, module_name) == 0 ? type : nullptr;
}

struct ReachableTypes {
    std::array<uint32_t, 256> ids{};
    size_t count = 0;

    void visit(uint32_t type_id) {
        if (type_id == 0 || count == ids.size() || !public_type(type_id)) return;
        for (size_t index = 0; index < count; ++index) {
            if (ids[index] == type_id) return;
        }
        ids[count++] = type_id;
        const VjTypeInfo* type = public_type(type_id);
        if (!type) return;
        visit(type->element ? type->element->id : 0);
        visit(type->key ? type->key->id : 0);
        visit(type->value ? type->value->id : 0);
        for (size_t index = 0; index < type->parent_count; ++index) {
            visit(type->parent_type_ids ? type->parent_type_ids[index] : 0);
        }
        for (size_t index = 0; index < type->field_count; ++index) {
            visit(type->fields ? type->fields[index].type_id : 0);
        }
        for (size_t index = 0; index < type->argument_count; ++index) {
            visit(type->arguments ? type->arguments[index].type_id : 0);
        }
        for (size_t index = 0; index < type->variant_count; ++index) {
            const VjTypeVariantInfo* variant = type->variants ? &type->variants[index] : nullptr;
            if (!variant) continue;
            for (size_t payload = 0; payload < variant->payload_type_count; ++payload) {
                visit(variant->payload_type_ids ? variant->payload_type_ids[payload] : 0);
            }
        }
    }
};

}  // namespace

namespace vj::runtime {

bool introspection_value_impl(VjValue value, VjIntrospectionValue* out) {
    if (!out || !vj_types_init()) return false;

    const VjTypeInfo* descriptor = nullptr;
    if (vj_is_null(value)) descriptor = kind_type(VJ_TYPE_NULL);
    else if (vj_is_bool(value)) descriptor = kind_type(VJ_TYPE_BOOL);
    else if (vj_is_int(value)) descriptor = kind_type(VJ_TYPE_INT);
    else if (vj_is_double(value)) descriptor = kind_type(VJ_TYPE_FLOAT);
    else if (vj_is_string(value)) descriptor = kind_type(VJ_TYPE_STRING);
    else if (vj_is_array(value)) descriptor = kind_type(VJ_TYPE_ARRAY);
    else if (vj_is_function(value)) descriptor = kind_type(VJ_TYPE_FUNCTION);
    else if (vj_is_closure(value)) descriptor = kind_type(VJ_TYPE_CLOSURE);
    else if (vj_is_obj(value)) descriptor = object_type(vj_as_obj(value));

    if (!descriptor) {
        out->kind = VJ_TYPE_INVALID;
        out->type_id = 0;
        out->type = nullptr;
        return false;
    }
    if (!vj_type_is_public(descriptor)) {
        out->kind = VJ_TYPE_INVALID;
        out->type_id = 0;
        out->type = nullptr;
        return false;
    }
    out->kind = descriptor->kind;
    out->type_id = descriptor->id;
    out->type = descriptor;
    return true;
}

const VjTypeInfo* introspection_type_of_impl(VjValue value) {
    VjIntrospectionValue result{};
    return introspection_value_impl(value, &result) ? result.type : nullptr;
}

const char* introspection_value_category_impl(VjValue value) {
    if (vj_is_null(value)) return "null";
    if (vj_is_bool(value)) return "bool";
    if (vj_is_int(value)) return "int";
    if (vj_is_double(value)) return "float";
    if (vj_is_string(value)) return "string";
    if (vj_is_array(value)) return "array";
    if (vj_is_function(value)) return "function";
    if (vj_is_closure(value)) return "closure";
    if (vj_is_obj(value)) {
        switch (vj_as_obj(value)->type) {
            case VJ_OBJ_STRING: return "string";
            case VJ_OBJ_ARRAY: return "array";
            case VJ_OBJ_OBJECT: return "object";
            case VJ_OBJ_FUNCTION: return "function";
            case VJ_OBJ_CLOSURE: return "closure";
            case VJ_OBJ_NATIVE: return "native";
            case VJ_OBJ_UPVALUE: return "upvalue";
            case VJ_OBJ_INTERFACE: return "interface";
            case VJ_OBJ_ITERATOR: return "iterator";
            case VJ_OBJ_JSON: return "json";
            case VJ_OBJ_FILE: return "file";
            case VJ_OBJ_DIR: return "dir";
            case VJ_OBJ_TASK: return "task";
            case VJ_OBJ_JS_PROMISE: return "promise";
            case VJ_OBJ_PROCESS: return "process";
            case VJ_OBJ_SOCKET: return "socket";
            case VJ_OBJ_BYTES: return "bytes";
            default: return "object";
        }
    }
    return "unknown";
}

const VjTypeInfo* introspection_type_of_authorized_impl(
    VjValue value, const char* module_name) {
    if (!vj_types_init()) return nullptr;
    VjIntrospectionValue result{};
    const VjTypeInfo* type = nullptr;
    if (vj_is_null(value)) type = kind_type(VJ_TYPE_NULL);
    else if (vj_is_bool(value)) type = kind_type(VJ_TYPE_BOOL);
    else if (vj_is_int(value)) type = kind_type(VJ_TYPE_INT);
    else if (vj_is_double(value)) type = kind_type(VJ_TYPE_FLOAT);
    else if (vj_is_string(value)) type = kind_type(VJ_TYPE_STRING);
    else if (vj_is_array(value)) type = kind_type(VJ_TYPE_ARRAY);
    else if (vj_is_function(value)) type = kind_type(VJ_TYPE_FUNCTION);
    else if (vj_is_closure(value)) type = kind_type(VJ_TYPE_CLOSURE);
    else if (vj_is_obj(value)) type = object_type(vj_as_obj(value));
    (void)result;
    if (!type || (!vj_type_is_public(type) &&
                  (!type->module_name || !module_name ||
                   std::strcmp(type->module_name, module_name) != 0))) {
        return nullptr;
    }
    return type;
}

const VjTypeInfo* introspection_type_by_id_impl(uint32_t type_id) {
    if (!vj_types_init() || type_id == 0) return nullptr;
    return public_type(type_id);
}

const VjTypeInfo* introspection_type_by_id_authorized_impl(
    uint32_t type_id, const char* module_name) {
    if (!vj_types_init() || type_id == 0) return nullptr;
    return authorized_type(type_id, module_name);
}

uint32_t introspection_type_id_by_name_authorized_impl(
    const char* name, const char* module_name) {
    if (!name || !module_name || !vj_types_init()) return 0;
    // Public source exports are authorized independently of the physical
    // owner path.  Native artifacts retain canonical filesystem ownership
    // (for example, an installed package module), while VJ source addresses the
    // same export through its public import alias (vj-express/request).
    // Keep the module check for private declarations, but use the same public
    // export rule as authorized_type() for named public types.
    // type_find_public() has already resolved builtins and verified a public
    // module export (including aliases) against the current metadata
    // generation. Rechecking through public_type() repeats that export scan
    // on every request-side lookup without adding an authorization boundary.
    const VjTypeInfo* type = vj_type_find_public(name);
    if (type) return type->id;
    type = vj_type_find(name);
    if (!type || !type->module_name || std::strcmp(type->module_name, module_name) != 0) {
        return 0;
    }
    return type->id;
}

const char* introspection_type_name_by_id_impl(uint32_t type_id) {
    const VjTypeInfo* type = introspection_type_by_id_impl(type_id);
    return type && type->name ? type->name : "";
}

const char* introspection_kind_by_type_id_impl(uint32_t type_id) {
    const VjTypeInfo* type = introspection_type_by_id_impl(type_id);
    return type ? vj_type_kind_name(type->kind) : "unknown";
}

uint32_t introspection_type_element_id_impl(uint32_t type_id) {
    const VjTypeInfo* type = introspection_type_by_id_impl(type_id);
    return type && type->element ? type->element->id : 0;
}

uint32_t introspection_type_key_id_impl(uint32_t type_id) {
    const VjTypeInfo* type = introspection_type_by_id_impl(type_id);
    return type && type->key ? type->key->id : 0;
}

uint32_t introspection_type_value_id_impl(uint32_t type_id) {
    const VjTypeInfo* type = introspection_type_by_id_impl(type_id);
    return type && type->value ? type->value->id : 0;
}

uint32_t introspection_type_parent_id_impl(uint32_t type_id) {
    const VjTypeInfo* type = introspection_type_by_id_impl(type_id);
    return type && type->parent ? type->parent->id : 0;
}

size_t introspection_type_parent_count_impl(uint32_t type_id) {
    const VjTypeInfo* type = introspection_type_by_id_impl(type_id);
    return type ? type->parent_count : 0;
}

uint32_t introspection_type_parent_id_at_impl(uint32_t type_id, size_t index) {
    const VjTypeInfo* type = introspection_type_by_id_impl(type_id);
    if (!type || index >= type->parent_count || !type->parent_type_ids) return 0;
    return type->parent_type_ids[index];
}

size_t introspection_type_reachable_count_impl(uint32_t type_id) {
    ReachableTypes reachable;
    reachable.visit(type_id);
    return reachable.count;
}

uint32_t introspection_type_reachable_id_at_impl(uint32_t type_id, size_t index) {
    ReachableTypes reachable;
    reachable.visit(type_id);
    return index < reachable.count ? reachable.ids[index] : 0;
}

size_t introspection_function_candidate_count_impl(const char* name) {
    if (!name || !vj_types_init()) return 0;
    return vj_function_public_candidate_count(name);
}

uint32_t introspection_function_candidate_id_impl(const char* name, size_t index) {
    if (!name || !vj_types_init()) return 0;
    const VjFunctionInfo* function = vj_function_public_candidate(name, index);
    return function ? function->id : 0;
}

VjFunctionSelectionStatus introspection_function_select_impl(
    const char* name, const uint32_t* argument_type_ids, size_t argument_count,
    uint32_t* out_function_id) {
    if (!vj_types_init()) return VJ_FUNCTION_SELECTION_INVALID_ARGUMENTS;
    return vj_function_select_public(name, argument_type_ids, argument_count,
                                     out_function_id);
}

bool introspection_is_impl(VjValue value, uint32_t type_id) {
    VjIntrospectionValue result{};
    return type_id != 0 && introspection_value_impl(value, &result) &&
           result.type_id == type_id;
}

bool introspection_is_assignable_impl(VjValue value, uint32_t target_type_id) {
    if (target_type_id == 0) return false;
    const VjTypeInfo* target = vj_type_get(target_type_id);
    const VjTypeInfo* source = introspection_type_of_impl(value);
    return target && source && vj_type_assignable(target, source);
}

bool introspection_coerce_impl(VjValue value, uint32_t target_type_id,
                                          VjValue* out) {
    if (!out || target_type_id == 0) return false;
    const VjTypeInfo* target = vj_type_get(target_type_id);
    VjIntrospectionValue source{};
    if (!target || !introspection_value_impl(value, &source)) return false;

    if (source.kind == VJ_TYPE_INT && target->kind == VJ_TYPE_FLOAT) {
        *out = vj_value_double(static_cast<double>(vj_as_int(value)));
        return true;
    }
    if (source.kind == target->kind || vj_type_assignable(target, source.type)) {
        *out = value;
        return true;
    }
    return false;
}

size_t introspection_field_count_impl(uint32_t type_id) {
    const VjTypeInfo* type = public_type(type_id);
    return type ? type->field_count : 0;
}

const VjTypeFieldInfo* introspection_field_impl(uint32_t type_id, size_t index) {
    const VjTypeInfo* type = public_type(type_id);
    return vj_type_field(type, index);
}

size_t introspection_authorized_field_count_impl(uint32_t type_id,
                                                            const char* module_name) {
    const VjTypeInfo* type = authorized_type(type_id, module_name);
    return type ? type->field_count : 0;
}

const VjTypeFieldInfo* introspection_authorized_field_impl(
    uint32_t type_id, size_t index, const char* module_name) {
    return vj_type_field(authorized_type(type_id, module_name), index);
}

VjMetadataVisibility introspection_field_visibility_impl(uint32_t type_id,
                                                                     size_t index) {
    const VjTypeFieldInfo* field = introspection_field_impl(type_id, index);
    return field ? field->visibility : VJ_METADATA_PRIVATE;
}

uint32_t introspection_type_artifact_id_impl(uint32_t type_id) {
    const VjTypeInfo* type = public_type(type_id);
    return type ? vj_type_artifact_id(type) : 0;
}

uint64_t introspection_type_artifact_identity_impl(uint32_t type_id) {
    const VjTypeInfo* type = public_type(type_id);
    return type ? vj_type_artifact_identity(type) : 0;
}

const char* introspection_type_documentation_impl(uint32_t type_id) {
    const VjTypeInfo* type = public_type(type_id);
    return type && type->documentation ? type->documentation : "";
}

uint32_t introspection_type_source_start_offset_impl(uint32_t type_id) {
    const VjTypeInfo* type = public_type(type_id);
    return type ? type->source_span.start_offset : 0;
}

uint32_t introspection_type_source_end_offset_impl(uint32_t type_id) {
    const VjTypeInfo* type = public_type(type_id);
    return type ? type->source_span.end_offset : 0;
}

const char* introspection_field_documentation_impl(uint32_t type_id, size_t index) {
    const VjTypeFieldInfo* field = introspection_field_impl(type_id, index);
    return field && field->documentation ? field->documentation : "";
}

VjFieldDefaultKind introspection_field_default_kind_impl(uint32_t type_id,
                                                                     size_t index) {
    const VjTypeFieldInfo* field = introspection_field_impl(type_id, index);
    return field ? field->default_kind : VJ_FIELD_DEFAULT_NONE;
}

uint32_t introspection_field_default_source_line_impl(uint32_t type_id, size_t index) {
    const VjTypeFieldInfo* field = introspection_field_impl(type_id, index);
    return field ? field->default_source_line : 0;
}

uint32_t introspection_field_default_source_column_impl(uint32_t type_id,
                                                                    size_t index) {
    const VjTypeFieldInfo* field = introspection_field_impl(type_id, index);
    return field ? field->default_source_column : 0;
}

uint32_t introspection_field_default_source_offset_impl(uint32_t type_id,
                                                                    size_t index) {
    const VjTypeFieldInfo* field = introspection_field_impl(type_id, index);
    return field ? field->default_source_offset : 0;
}

uint32_t introspection_field_default_source_end_offset_impl(uint32_t type_id,
                                                                       size_t index) {
    const VjTypeFieldInfo* field = introspection_field_impl(type_id, index);
    return field ? field->default_source_end_offset : 0;
}

const char* introspection_method_documentation_impl(uint32_t type_id, size_t index) {
    const VjTypeMethodInfo* method = introspection_method_impl(type_id, index);
    if (!method) return "";
    const VjFunctionInfo* function = introspection_function_impl(method->function_id);
    return function && function->documentation ? function->documentation : "";
}

size_t introspection_method_count_impl(uint32_t type_id) {
    const VjTypeInfo* type = public_type(type_id);
    return type ? type->method_count : 0;
}

const VjTypeMethodInfo* introspection_method_impl(uint32_t type_id, size_t index) {
    const VjTypeInfo* type = public_type(type_id);
    return type ? vj_type_method(type, index) : nullptr;
}

size_t introspection_parameter_count_impl(uint32_t type_id) {
    const VjTypeInfo* type = public_type(type_id);
    return type ? type->parameter_count : 0;
}

const VjTypeParameterInfo* introspection_parameter_impl(uint32_t type_id,
                                                                   size_t index) {
    const VjTypeInfo* type = public_type(type_id);
    return type ? vj_type_parameter(type, index) : nullptr;
}

uint32_t introspection_parameter_constraint_type_id_impl(uint32_t type_id,
                                                                   size_t index) {
    const VjTypeParameterInfo* parameter = introspection_parameter_impl(type_id, index);
    return parameter ? parameter->constraint_type_id : 0;
}

uint32_t introspection_parameter_default_type_id_impl(uint32_t type_id,
                                                                 size_t index) {
    const VjTypeParameterInfo* parameter = introspection_parameter_impl(type_id, index);
    return parameter ? parameter->default_type_id : 0;
}

size_t introspection_argument_count_impl(uint32_t type_id) {
    const VjTypeInfo* type = vj_type_get(type_id);
    return type ? type->argument_count : 0;
}

const VjTypeArgumentInfo* introspection_argument_impl(uint32_t type_id,
                                                                  size_t index) {
    const VjTypeInfo* type = vj_type_get(type_id);
    return type && index < type->argument_count && type->arguments ? &type->arguments[index]
                                                                    : nullptr;
}

uint32_t introspection_argument_type_id_impl(uint32_t type_id, size_t index) {
    const VjTypeArgumentInfo* argument = introspection_argument_impl(type_id, index);
    return argument ? argument->type_id : 0;
}


size_t introspection_variant_count_impl(uint32_t type_id) {
    const VjTypeInfo* type = public_type(type_id);
    return type ? type->variant_count : 0;
}

const VjTypeVariantInfo* introspection_variant_impl(uint32_t type_id,
                                                               size_t index) {
    const VjTypeInfo* type = vj_type_get(type_id);
    return type ? vj_type_variant(type, index) : nullptr;
}

uint32_t introspection_variant_payload_type_id_impl(uint32_t type_id,
                                                               size_t index) {
    const VjTypeVariantInfo* variant = introspection_variant_impl(type_id, index);
    return variant ? variant->payload_type_id : 0;
}

size_t introspection_variant_payload_count_impl(uint32_t type_id,
                                                           size_t variant_index) {
    const VjTypeVariantInfo* variant = introspection_variant_impl(type_id, variant_index);
    return variant ? variant->payload_type_count : 0;
}

uint32_t introspection_variant_payload_type_id_at_impl(
    uint32_t type_id, size_t variant_index, size_t payload_index) {
    const VjTypeVariantInfo* variant = introspection_variant_impl(type_id, variant_index);
    return vj_type_variant_payload_type_id(variant, payload_index);
}

const VjFunctionInfo* introspection_function_impl(uint32_t function_id) {
    const VjFunctionInfo* function = vj_function_get(function_id);
    return vj_function_is_public(function) ? function : nullptr;
}

uint32_t introspection_function_by_name_impl(const char* name) {
    const VjFunctionInfo* function = vj_function_find_public(name);
    return function ? function->id : 0;
}

uint32_t introspection_function_by_runtime_name_impl(const char* name) {
    if (!name || !vj_types_init()) return 0;
    const VjFunctionInfo* function = vj_function_find_public(name);
    if (function) return function->id;
    function = vj_function_find_runtime_name(name);
    if (function) return function->id;
    const char* separator = std::strrchr(name, ':');
    if (separator && separator > name && separator[-1] == ':') {
        function = vj_function_find_runtime_name(separator + 1);
        if (function) return function->id;
    }
    return 0;
}

const char* introspection_function_name_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    if (!function) return "";
    for (uint32_t module_id = 1;; module_id++) {
        const VjModuleInfo* module = vj_module_get(module_id);
        if (!module) break;
        for (size_t index = 0; index < module->export_count; index++) {
            const VjModuleExportInfo* exported = vj_module_export(module, index);
            if (exported && exported->kind == VJ_MODULE_EXPORT_FUNCTION &&
                exported->visibility == VJ_METADATA_PUBLIC &&
                exported->function_id == function_id && exported->name) {
                return exported->name;
            }
        }
    }
    return function->name ? function->name : "";
}

uint32_t introspection_function_return_type_id_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function ? function->return_type_id : 0;
}

uint32_t introspection_function_flags_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function ? function->flags : 0;
}

const char* introspection_function_source_file_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function && function->source_file ? function->source_file : "";
}

uint32_t introspection_function_source_start_offset_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function ? function->source_span.start_offset : 0;
}

uint32_t introspection_function_source_end_offset_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function ? function->source_span.end_offset : 0;
}

const char* introspection_function_documentation_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function && function->documentation ? function->documentation : "";
}

size_t introspection_function_debug_line_count_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function ? function->debug_line_count : 0;
}

const VjFunctionDebugLineInfo* introspection_function_debug_line_impl(
    uint32_t function_id, size_t index) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    if (!function || index >= function->debug_line_count || !function->debug_lines) return nullptr;
    return &function->debug_lines[index];
}

size_t introspection_function_debug_local_count_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function ? function->debug_local_count : 0;
}

const VjFunctionDebugLocalInfo* introspection_function_debug_local_impl(
    uint32_t function_id, size_t index) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    if (!function || index >= function->debug_local_count || !function->debug_locals) return nullptr;
    return &function->debug_locals[index];
}

size_t introspection_function_capture_count_impl(uint32_t function_id) {
    const VjFunctionInfo* function = vj_function_get(function_id);
    return function ? function->capture_count : 0;
}

const VjFunctionCaptureInfo* introspection_function_capture_impl(
    uint32_t function_id, size_t index) {
    const VjFunctionInfo* function = vj_function_get(function_id);
    if (!function || index >= function->capture_count || !function->captures) return nullptr;
    return &function->captures[index];
}

uint32_t introspection_function_artifact_id_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function ? vj_function_artifact_id(function) : 0;
}

uint64_t introspection_function_artifact_identity_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function ? vj_function_artifact_identity(function) : 0;
}

uint8_t introspection_function_metadata_profile_impl(uint32_t function_id) {
    const VjFunctionInfo* function = vj_function_get(function_id);
    return function ? function->metadata_profile : 0;
}

bool introspection_function_profile_impl(uint32_t function_id,
                                                   VjFunctionProfileInfo* out) {
    const VjFunctionInfo* function = vj_function_get(function_id);
    if (!function || function->metadata_profile != 2U) return false;
    return vj_function_profile_snapshot(function_id, out);
}

uint64_t introspection_function_call_count_impl(uint32_t function_id) {
    VjFunctionProfileInfo profile{};
    return introspection_function_profile_impl(function_id, &profile) ? profile.call_count : 0;
}

uint64_t introspection_function_total_time_ns_impl(uint32_t function_id) {
    VjFunctionProfileInfo profile{};
    return introspection_function_profile_impl(function_id, &profile) ? profile.total_time_ns : 0;
}

bool introspection_function_is_callable_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function && (function->flags & VJ_FUNCTION_REFLECTABLE) != 0;
}

VjMetadataVisibility introspection_function_visibility_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function ? function->visibility : VJ_METADATA_PRIVATE;
}

size_t introspection_function_parameter_count_impl(uint32_t function_id) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return function ? function->parameter_count : 0;
}

const VjFunctionParameterInfo* introspection_function_parameter_impl(
    uint32_t function_id, size_t index) {
    const VjFunctionInfo* function = introspection_function_impl(function_id);
    return vj_function_parameter(function, index);
}

VjFunctionDefaultKind introspection_function_parameter_default_kind_impl(
    uint32_t function_id, size_t index) {
    const VjFunctionParameterInfo* parameter =
        introspection_function_parameter_impl(function_id, index);
    return parameter ? parameter->default_kind : VJ_FUNCTION_DEFAULT_NONE;
}

uint32_t introspection_function_parameter_default_source_line_impl(
    uint32_t function_id, size_t index) {
    const VjFunctionParameterInfo* parameter =
        introspection_function_parameter_impl(function_id, index);
    return parameter ? parameter->default_source_line : 0;
}

uint32_t introspection_function_parameter_default_source_column_impl(
    uint32_t function_id, size_t index) {
    const VjFunctionParameterInfo* parameter =
        introspection_function_parameter_impl(function_id, index);
    return parameter ? parameter->default_source_column : 0;
}

uint32_t introspection_function_parameter_default_source_offset_impl(
    uint32_t function_id, size_t index) {
    const VjFunctionParameterInfo* parameter =
        introspection_function_parameter_impl(function_id, index);
    return parameter ? parameter->default_source_offset : 0;
}

uint32_t introspection_function_parameter_default_source_end_offset_impl(
    uint32_t function_id, size_t index) {
    const VjFunctionParameterInfo* parameter =
        introspection_function_parameter_impl(function_id, index);
    return parameter ? parameter->default_source_end_offset : 0;
}

VjValue introspection_field_get_impl(VjValue receiver, uint32_t type_id,
                                                size_t index, const char** error_code) {
    if (error_code) *error_code = nullptr;
    const VjTypeInfo* type = public_type(type_id);
    if (!type) {
        if (error_code) *error_code = "invalidType";
        return vj_value_null();
    }
    const VjTypeFieldInfo* field = vj_type_field(type, index);
    if (!field || field->visibility != VJ_METADATA_PUBLIC ||
        (field->flags & VJ_TYPEFIELD_READABLE) == 0) {
        if (error_code) *error_code = "inaccessibleField";
        return vj_value_null();
    }
    if (!introspection_is_assignable_impl(receiver, type_id) || !vj_is_obj(receiver)) {
        if (error_code) *error_code = "invalidReceiver";
        return vj_value_null();
    }
    VjObj* object = vj_as_obj(receiver);
    if (!object || object->type != VJ_OBJ_OBJECT) {
        if (error_code) *error_code = "invalidReceiver";
        return vj_value_null();
    }
    VjObject* instance = reinterpret_cast<VjObject*>(object);
    if (field->index >= instance->field_count || !instance->fields) {
        if (error_code) *error_code = "invalidReceiver";
        return vj_value_null();
    }
    return instance->fields[field->index];
}

VjValue introspection_field_get_authorized_impl(
    VjValue receiver, uint32_t type_id, size_t index, const char* module_name,
    const char** error_code) {
    if (error_code) *error_code = nullptr;
    const VjTypeInfo* type = authorized_type(type_id, module_name);
    if (!type) {
        if (error_code) *error_code = "invalidType";
        return vj_value_null();
    }
    const VjTypeFieldInfo* field = vj_type_field(type, index);
    if (!field || (field->flags & VJ_TYPEFIELD_READABLE) == 0) {
        if (error_code) *error_code = "inaccessibleField";
        return vj_value_null();
    }
    if (!vj_is_obj(receiver)) {
        if (error_code) *error_code = "invalidReceiver";
        return vj_value_null();
    }
    VjObj* object = vj_as_obj(receiver);
    if (!object || object->type != VJ_OBJ_OBJECT) {
        if (error_code) *error_code = "invalidReceiver";
        return vj_value_null();
    }
    VjObject* instance = reinterpret_cast<VjObject*>(object);
    const VjTypeInfo* receiver_type = object_type(object);
    if (!receiver_type || (receiver_type->id != type_id &&
                           !vj_type_assignable(type, receiver_type))) {
        if (error_code) *error_code = "invalidReceiver";
        return vj_value_null();
    }
    if (field->index >= instance->field_count || !instance->fields) {
        if (error_code) *error_code = "invalidReceiver";
        return vj_value_null();
    }
    return instance->fields[field->index];
}

static bool introspection_field_set_state(VjValue receiver, uint32_t type_id, size_t index,
                                         VjValue value, const VjTypeInfo* type,
                                         const char** error_code) {
    if (!type) {
        if (error_code) *error_code = "invalidType";
        return false;
    }
    const VjTypeFieldInfo* field = vj_type_field(type, index);
    if (!field || (field->flags & VJ_TYPEFIELD_WRITABLE) == 0) {
        if (error_code) *error_code = "inaccessibleField";
        return false;
    }
    if (!vj_is_obj(receiver)) {
        if (error_code) *error_code = "invalidReceiver";
        return false;
    }
    if (field->type_id != 0 && !introspection_is_assignable_impl(value, field->type_id)) {
        if (error_code) *error_code = "argumentTypeMismatch";
        return false;
    }
    VjObj* object = vj_as_obj(receiver);
    if (!object || object->type != VJ_OBJ_OBJECT) {
        if (error_code) *error_code = "invalidReceiver";
        return false;
    }
    VjObject* instance = reinterpret_cast<VjObject*>(object);
    const VjTypeInfo* receiver_type = object_type(object);
    if (!receiver_type || (receiver_type->id != type_id &&
                           !vj_type_assignable(type, receiver_type))) {
        if (error_code) *error_code = "invalidReceiver";
        return false;
    }
    if (field->index >= instance->field_count || !instance->fields) {
        if (error_code) *error_code = "invalidReceiver";
        return false;
    }
    instance->fields[field->index] = value;
    return true;
}

bool introspection_field_set_impl(VjValue receiver, uint32_t type_id, size_t index,
                                             VjValue value, const char** error_code) {
    if (error_code) *error_code = nullptr;
    const VjTypeInfo* type = public_type(type_id);
    const VjTypeFieldInfo* field = type ? vj_type_field(type, index) : nullptr;
    if (!field || field->visibility != VJ_METADATA_PUBLIC) {
        if (error_code) *error_code = "inaccessibleField";
        return false;
    }
    return introspection_field_set_state(receiver, type_id, index, value, type, error_code);
}

bool introspection_field_set_authorized_impl(
    VjValue receiver, uint32_t type_id, size_t index, VjValue value, const char* module_name,
    const char** error_code) {
    if (error_code) *error_code = nullptr;
    const VjTypeInfo* type = authorized_type(type_id, module_name);
    return introspection_field_set_state(receiver, type_id, index, value, type, error_code);
}

uint32_t introspection_module_by_name_impl(const char* name) {
    const VjModuleInfo* module = name ? vj_module_find(name) : nullptr;
    if (!module) return 0;
    for (size_t index = 0; index < module->export_count; index++) {
        const VjModuleExportInfo* exported = vj_module_export(module, index);
        if (exported && exported->visibility == VJ_METADATA_PUBLIC) return module->id;
    }
    return 0;
}

uint32_t introspection_module_of_type_impl(uint32_t type_id) {
    const VjTypeInfo* type = public_type(type_id);
    const VjModuleInfo* module = type && type->module_name
                                     ? vj_module_find(type->module_name)
                                     : nullptr;
    return module ? module->id : 0;
}

const VjModuleInfo* introspection_module_impl(uint32_t module_id) {
    const VjModuleInfo* module = module_id == 0 ? nullptr : vj_module_get(module_id);
    if (!module) return nullptr;
    for (size_t index = 0; index < module->export_count; index++) {
        const VjModuleExportInfo* exported = vj_module_export(module, index);
        if (exported && exported->visibility == VJ_METADATA_PUBLIC) return module;
    }
    return nullptr;
}

const char* introspection_module_path_impl(uint32_t module_id) {
    const VjModuleInfo* module = introspection_module_impl(module_id);
    return module && module->path ? module->path : "";
}

const char* introspection_module_documentation_impl(uint32_t module_id) {
    const VjModuleInfo* module = introspection_module_impl(module_id);
    return module && module->documentation ? module->documentation : "";
}

size_t introspection_module_source_length_impl(uint32_t module_id) {
    const VjModuleInfo* module = introspection_module_impl(module_id);
    return module && module->metadata_version >= VJ_TYPE_METADATA_VERSION &&
                   module->source_snapshot
               ? module->source_snapshot_size
               : 0;
}

uint64_t introspection_module_source_identity_impl(uint32_t module_id) {
    const VjModuleInfo* module = introspection_module_impl(module_id);
    return module && module->source_snapshot ? module->source_snapshot_identity : 0;
}

bool introspection_module_source_slice_impl(uint32_t module_id, size_t start,
                                                       size_t end, const uint8_t** data,
                                                       size_t* length) {
    if (data) *data = nullptr;
    if (length) *length = 0;
    const VjModuleInfo* module = introspection_module_impl(module_id);
    if (!module || !module->source_snapshot || !data || !length || start > end ||
        end > module->source_snapshot_size) {
        return false;
    }
    *data = module->source_snapshot + start;
    *length = end - start;
    return true;
}

uint32_t introspection_module_artifact_id_impl(uint32_t module_id) {
    const VjModuleInfo* module = introspection_module_impl(module_id);
    return module ? vj_module_artifact_id(module) : 0;
}

uint64_t introspection_module_artifact_identity_impl(uint32_t module_id) {
    const VjModuleInfo* module = introspection_module_impl(module_id);
    return module ? vj_module_artifact_identity(module) : 0;
}

size_t introspection_module_export_count_impl(uint32_t module_id) {
    const VjModuleInfo* module = introspection_module_impl(module_id);
    return module ? module->export_count : 0;
}

const VjModuleExportInfo* introspection_module_export_impl(
    uint32_t module_id, size_t index) {
    const VjModuleInfo* module = introspection_module_impl(module_id);
    return vj_module_export(module, index);
}

const char* introspection_module_export_origin_module_impl(
    uint32_t module_id, size_t index) {
    const VjModuleExportInfo* entry = introspection_module_export_impl(module_id, index);
    return entry && entry->origin_module_name ? entry->origin_module_name : "";
}

const char* introspection_module_export_origin_name_impl(
    uint32_t module_id, size_t index) {
    const VjModuleExportInfo* entry = introspection_module_export_impl(module_id, index);
    return entry && entry->origin_name ? entry->origin_name : "";
}

}  // namespace vj::runtime
