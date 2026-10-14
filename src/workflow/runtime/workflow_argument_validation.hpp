#ifndef VJ_WORKFLOW_ARGUMENT_VALIDATION_H
#define VJ_WORKFLOW_ARGUMENT_VALIDATION_H

#include "vj/json.hpp"
#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "../workflow_input_type.hpp"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static inline bool vj_workflow_json_matches_input_leaf(
    const VjJsonValue* value, VjWorkflowInputLeafKind leaf) {
    if (value == nullptr) return false;
    switch (leaf) {
        case VjWorkflowInputLeafKind::Any:
            return true;
        case VjWorkflowInputLeafKind::Integer: {
            if (!vj_json_is_number(value)) return false;
            constexpr double vj_integer_limit = 140737488355328.0;  // 2^47
            const double number = vj_json_get_number(value);
            double integral = 0.0;
            return std::isfinite(number) && std::modf(number, &integral) == 0.0 &&
                   integral >= -vj_integer_limit && integral < vj_integer_limit;
        }
        case VjWorkflowInputLeafKind::Float:
            return vj_json_is_number(value) && std::isfinite(vj_json_get_number(value));
        case VjWorkflowInputLeafKind::Boolean:
            return vj_json_is_bool(value);
        case VjWorkflowInputLeafKind::String:
            return vj_json_is_string(value);
        case VjWorkflowInputLeafKind::Null:
            return vj_json_is_null(value);
        case VjWorkflowInputLeafKind::Object:
            return vj_json_is_object(value);
        case VjWorkflowInputLeafKind::Invalid:
            return false;
    }
    return false;
}

static inline bool vj_workflow_json_matches_registered_type(
    const VjWorkflowIr* workflow, const VjJsonValue* value,
    const char* type_name, size_t type_name_length) {
    const VjWorkflowInputTypeIdentity identity =
        vj_workflow_parse_input_type_identity(type_name, type_name_length);
    if (identity.is_nullable) {
        if (vj_json_is_null(value)) return true;
        if (identity.inner_type == nullptr || identity.inner_type_length == 0) return false;
        return vj_workflow_json_matches_registered_type(
            workflow, value, identity.inner_type, identity.inner_type_length);
    }
    if (identity.is_array) {
        if (!vj_json_is_array(value) || identity.element_type == nullptr ||
            identity.element_type_length == 0) {
            return false;
        }
        const size_t count = vj_json_array_length(value);
        if (identity.outer_array_is_fixed && count != identity.outer_array_size) {
            return false;
        }
        for (size_t index = 0; index < count; ++index) {
            VjJsonValue* element = vj_json_array_get(value, index);
            const bool matches = vj_workflow_json_matches_registered_type(
                workflow, element, identity.element_type, identity.element_type_length);
            vj_json_free(element);
            if (!matches) return false;
        }
        return true;
    }
    if (identity.leaf != VjWorkflowInputLeafKind::Invalid) {
        return vj_workflow_json_matches_input_leaf(value, identity.leaf);
    }
    if (workflow == nullptr || identity.named_leaf == nullptr ||
        identity.named_leaf_length == 0) {
        return false;
    }
    VjWorkflowSchemaSpec schema{};
    if (vj_workflow_ir_find_schema(workflow, identity.named_leaf,
                                   identity.named_leaf_length, &schema) !=
            VJ_WORKFLOW_IR_OK ||
        !vj_json_is_object(value) || vj_json_object_size(value) != schema.field_count) {
        return false;
    }
    for (size_t index = 0; index < schema.field_count; ++index) {
        const VjWorkflowSchemaFieldSpec& field = schema.fields[index];
        std::string field_name(field.name, field.name_length);
        VjJsonValue* field_value = vj_json_object_get(value, field_name.c_str());
        const bool matches = field_value != nullptr &&
            vj_workflow_json_matches_registered_type(
                workflow, field_value, field.type_name, field.type_name_length);
        vj_json_free(field_value);
        if (!matches) return false;
    }
    return true;
}

// Keep host-input compatibility identical for VM, native tasks, and data
// sinks. Arrays recursively apply the same leaf contract at every nesting
// depth; named leaves resolve through the source-derived Workflow schema table.
static inline bool vj_workflow_argument_matches_input_type(
    const VjWorkflowIr* workflow, const VjWorkflowArgumentSpec* value,
    const char* type_name, size_t type_name_length) {
    if (value == nullptr || type_name == nullptr || type_name_length == 0 ||
        value->kind == VJ_WORKFLOW_ARGUMENT_INVALID ||
        value->kind == VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM ||
        value->kind == VJ_WORKFLOW_ARGUMENT_INPUT ||
        value->kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT ||
        (value->string_length != 0 && value->string_value == nullptr)) {
        return false;
    }
    const VjWorkflowInputTypeIdentity identity =
        vj_workflow_parse_input_type_identity(type_name, type_name_length);
    if (identity.is_nullable && value->kind == VJ_WORKFLOW_ARGUMENT_NULL) return true;
    if (identity.leaf != VjWorkflowInputLeafKind::Invalid && !identity.is_array) {
        switch (identity.leaf) {
            case VjWorkflowInputLeafKind::Any:
                // `any` accepts every materialized Workflow value, including
                // canonical JSON used for dynamic object projections.
                return true;
            case VjWorkflowInputLeafKind::Integer:
                return value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER;
            case VjWorkflowInputLeafKind::Float:
                return value->kind == VJ_WORKFLOW_ARGUMENT_FLOAT;
            case VjWorkflowInputLeafKind::Boolean:
                return value->kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN;
            case VjWorkflowInputLeafKind::String:
                return value->kind == VJ_WORKFLOW_ARGUMENT_STRING;
            case VjWorkflowInputLeafKind::Null:
                return value->kind == VJ_WORKFLOW_ARGUMENT_NULL;
            case VjWorkflowInputLeafKind::Object:
                if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr) {
                    return false;
                }
                {
                    VjJsonResult parsed = vj_json_parse_n(value->string_value, value->string_length);
                    const bool matches = parsed.value != nullptr && vj_json_is_object(parsed.value);
                    vj_json_result_free(&parsed);
                    return matches;
                }
            case VjWorkflowInputLeafKind::Invalid:
                return false;
        }
    }
    if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr) return false;
    VjJsonResult parsed = vj_json_parse_n(value->string_value, value->string_length);
    const char* match_type_name = type_name;
    size_t match_type_name_length = type_name_length;
    if (identity.is_nullable) {
        if (identity.inner_type == nullptr || identity.inner_type_length == 0) {
            vj_json_result_free(&parsed);
            return false;
        }
        match_type_name = identity.inner_type;
        match_type_name_length = identity.inner_type_length;
    }
    const bool matches = parsed.value != nullptr &&
        vj_workflow_json_matches_registered_type(
            workflow, parsed.value, match_type_name, match_type_name_length);
    vj_json_result_free(&parsed);
    return matches;
}

// Resolve the bounded WF-LANG-004 member-read slice. The host still owns the
// complete declared input; the runtime owns extraction and scalar conversion
// so VM and native adapters cannot implement different JSON path semantics.
static inline bool vj_workflow_materialize_member_input(
    const VjWorkflowHostCallbacks* callbacks, const VjWorkflowArgumentSpec& source,
    VjWorkflowArgumentSpec* out_value, std::string* string_storage) {
    if (callbacks == nullptr || callbacks->resolve_input == nullptr ||
        source.kind != VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT || out_value == nullptr ||
        source.string_value == nullptr || source.string_length == 0 ||
        source.input_type_name == nullptr || source.input_type_name_length == 0 ||
        source.member_path == nullptr || source.member_path_length == 0 ||
        source.member_type_name == nullptr || source.member_type_name_length == 0) {
        return false;
    }
    VjWorkflowArgumentSpec input{};
    if (!callbacks->resolve_input(callbacks->context, source.string_value,
                                  source.string_length, source.input_type_name,
                                  source.input_type_name_length, &input) ||
        input.kind != VJ_WORKFLOW_ARGUMENT_JSON || input.string_value == nullptr) {
        return false;
    }
    VjJsonResult parsed = vj_json_parse_n(input.string_value, input.string_length);
    if (parsed.value == nullptr) {
        vj_json_result_free(&parsed);
        return false;
    }
    VjJsonValue* member = vj_json_get_path(parsed.value, source.member_path);
    const VjWorkflowInputTypeIdentity identity = vj_workflow_parse_input_type_identity(
        source.member_type_name, source.member_type_name_length);
    bool success = false;
    *out_value = VjWorkflowArgumentSpec{};
    if (member != nullptr && !identity.is_array) {
        if (identity.is_nullable && vj_json_is_null(member)) {
            out_value->kind = VJ_WORKFLOW_ARGUMENT_NULL;
            success = true;
        } else switch (identity.leaf) {
            case VjWorkflowInputLeafKind::Integer: {
                double integral = 0.0;
                constexpr double vj_integer_limit = 140737488355328.0;
                const double number = vj_json_get_number(member);
                if (vj_json_is_number(member) && std::isfinite(number) &&
                    std::modf(number, &integral) == 0.0 &&
                    integral >= -vj_integer_limit && integral < vj_integer_limit) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
                    out_value->integer_value = static_cast<int64_t>(integral);
                    success = true;
                }
                break;
            }
            case VjWorkflowInputLeafKind::Float:
                if (vj_json_is_number(member) && std::isfinite(vj_json_get_number(member))) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_FLOAT;
                    out_value->float_value = vj_json_get_number(member);
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::Boolean:
                if (vj_json_is_bool(member)) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_BOOLEAN;
                    out_value->boolean_value = vj_json_get_bool(member);
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::String:
                if (vj_json_is_string(member) && string_storage != nullptr) {
                    const char* text = vj_json_get_string(member);
                    const size_t length = vj_json_get_string_length(member);
                    string_storage->assign(text == nullptr ? "" : text, length);
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
                    out_value->string_value = string_storage->c_str();
                    out_value->string_length = string_storage->size();
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::Null:
                if (vj_json_is_null(member)) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_NULL;
                    success = true;
                }
                break;
            default:
                break;
        }
    }
    vj_json_free(member);
    vj_json_result_free(&parsed);
    return success;
}

static inline bool vj_workflow_materialize_dynamic_member_input(
    const VjWorkflowHostCallbacks* callbacks, const VjWorkflowArgumentSpec& source,
    VjWorkflowArgumentSpec* out_value, std::string* string_storage) {
    if (callbacks == nullptr || callbacks->resolve_input == nullptr ||
        source.kind != VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT || out_value == nullptr ||
        source.string_value == nullptr || source.string_length == 0 ||
        source.input_type_name == nullptr || source.input_type_name_length == 0 ||
        source.member_type_name == nullptr || source.member_type_name_length == 0 ||
        (source.member_path == nullptr && source.member_path_length != 0) ||
        (source.dynamic_input_selectors == nullptr &&
         source.dynamic_input_selector_count != 0) ||
        (source.dynamic_input_selectors != nullptr &&
         source.dynamic_input_selector_count == 0) ||
        // A static member path is a valid open-object projection even when it
        // has no dynamic selector; reject only an empty projection.
        (source.dynamic_input_selector_count == 0 && source.member_path_length == 0) ||
        string_storage == nullptr) {
        return false;
    }
    VjWorkflowArgumentSpec input{};
    if (!callbacks->resolve_input(callbacks->context, source.string_value, source.string_length,
                                  source.input_type_name, source.input_type_name_length,
                                  &input) ||
        input.kind != VJ_WORKFLOW_ARGUMENT_JSON || input.string_value == nullptr) {
        return false;
    }
    VjJsonResult parsed = vj_json_parse_n(input.string_value, input.string_length);
    if (parsed.value == nullptr) {
        vj_json_result_free(&parsed);
        return false;
    }
    const VjWorkflowInputTypeIdentity identity = vj_workflow_parse_input_type_identity(
        source.member_type_name, source.member_type_name_length);
    if (identity.is_nullable && vj_json_is_null(parsed.value)) {
        *out_value = VjWorkflowArgumentSpec{};
        out_value->kind = VJ_WORKFLOW_ARGUMENT_NULL;
        vj_json_result_free(&parsed);
        return true;
    }
    std::vector<VjWorkflowArgumentSpec> selector_values(source.dynamic_input_selector_count);
    VjJsonValue* selected_root = source.member_path_length == 0
        ? nullptr : vj_json_get_path(parsed.value, source.member_path);
    VjJsonValue* member = source.member_path_length == 0
        ? vj_json_clone(parsed.value)
        : (selected_root == nullptr ? nullptr : vj_json_clone(selected_root));
    vj_json_free(selected_root);
    if (member == nullptr) {
        vj_json_result_free(&parsed);
        return false;
    }
    bool valid = true;
    for (size_t index = 0; index < source.dynamic_input_selector_count; ++index) {
        const VjWorkflowDynamicSelectorSpec& selector = source.dynamic_input_selectors[index];
        if (selector.input_name == nullptr || selector.input_name_length == 0 ||
            (selector.member_path == nullptr && selector.member_path_length != 0) ||
            !callbacks->resolve_input(
                callbacks->context, selector.input_name, selector.input_name_length,
                selector.kind == VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY ? "string" : "int",
                selector.kind == VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY ? 6 : 3,
                &selector_values[index]) ||
            (selector.kind == VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY &&
             (selector_values[index].kind != VJ_WORKFLOW_ARGUMENT_STRING ||
              selector_values[index].string_value == nullptr)) ||
            (selector.kind == VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER &&
             (selector_values[index].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
              selector_values[index].integer_value < 0))) {
            valid = false;
            break;
        }
        if (selector.member_path_length != 0) {
            VjJsonValue* selected = vj_json_get_path(member, selector.member_path);
            VjJsonValue* next = selected == nullptr ? nullptr : vj_json_clone(selected);
            vj_json_free(selected);
            vj_json_free(member);
            member = next;
            if (member == nullptr) {
                valid = false;
                break;
            }
        }
        VjJsonValue* next = nullptr;
        if (selector.kind == VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY) {
            if (!vj_json_is_object(member)) {
                valid = false;
                break;
            }
            next = vj_json_object_get(member, selector_values[index].string_value);
        } else {
            if (!vj_json_is_array(member)) {
                valid = false;
                break;
            }
            next = vj_json_array_get(
                member, static_cast<size_t>(selector_values[index].integer_value));
        }
        VjJsonValue* owned_next = next == nullptr ? nullptr : vj_json_clone(next);
        vj_json_free(next);
        vj_json_free(member);
        member = owned_next;
        if (member == nullptr) {
            valid = false;
            break;
        }
    }
    if (valid && source.dynamic_member_suffix_path != nullptr &&
        source.dynamic_member_suffix_path_length != 0) {
        VjJsonValue* selected = vj_json_get_path(member, source.dynamic_member_suffix_path);
        VjJsonValue* next = selected == nullptr ? nullptr : vj_json_clone(selected);
        vj_json_free(selected);
        vj_json_free(member);
        member = next;
        valid = member != nullptr;
    }
    *out_value = VjWorkflowArgumentSpec{};
    bool success = false;
    if (valid && member != nullptr && identity.is_nullable && vj_json_is_null(member)) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_NULL;
        success = true;
    } else if (valid && member != nullptr &&
               (identity.is_array || identity.leaf == VjWorkflowInputLeafKind::Any ||
                identity.leaf == VjWorkflowInputLeafKind::Object ||
                identity.named_leaf != nullptr)) {
        char* serialized = vj_json_stringify(member);
        if (serialized != nullptr) {
            string_storage->assign(serialized);
            out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
            out_value->string_value = string_storage->c_str();
            out_value->string_length = string_storage->size();
            success = true;
        }
        std::free(serialized);
    } else if (valid && member != nullptr && !identity.is_array) {
        switch (identity.leaf) {
            case VjWorkflowInputLeafKind::Integer: {
                double integral = 0.0;
                constexpr double vj_integer_limit = 140737488355328.0;
                const double number = vj_json_get_number(member);
                if (vj_json_is_number(member) && std::isfinite(number) &&
                    std::modf(number, &integral) == 0.0 &&
                    integral >= -vj_integer_limit && integral < vj_integer_limit) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
                    out_value->integer_value = static_cast<int64_t>(integral);
                    success = true;
                }
                break;
            }
            case VjWorkflowInputLeafKind::Float:
                if (vj_json_is_number(member) && std::isfinite(vj_json_get_number(member))) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_FLOAT;
                    out_value->float_value = vj_json_get_number(member);
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::Boolean:
                if (vj_json_is_bool(member)) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_BOOLEAN;
                    out_value->boolean_value = vj_json_get_bool(member);
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::String:
                if (vj_json_is_string(member)) {
                    const char* text = vj_json_get_string(member);
                    string_storage->assign(text == nullptr ? "" : text,
                                           vj_json_get_string_length(member));
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
                    out_value->string_value = string_storage->c_str();
                    out_value->string_length = string_storage->size();
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::Null:
                if (vj_json_is_null(member)) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_NULL;
                    success = true;
                }
                break;
            default:
                break;
        }
    }
    vj_json_free(member);
    vj_json_result_free(&parsed);
    return success;
}

static inline bool vj_workflow_materialize_member_result(
    const VjWorkflowRuntime* runtime, const VjWorkflowArgumentSpec& source,
    VjWorkflowArgumentSpec* out_value, std::string* string_storage) {
    if (runtime == nullptr || source.kind != VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT ||
        out_value == nullptr || source.member_path == nullptr || source.member_path_length == 0 ||
        source.member_type_name == nullptr || source.member_type_name_length == 0) {
        return false;
    }
    VjWorkflowArgumentSpec result{};
    const bool result_found = vj_workflow_runtime_operation_result(
        runtime, static_cast<VjWorkflowOperationId>(source.integer_value), &result);
    if (!result_found ||
        result.kind != VJ_WORKFLOW_ARGUMENT_JSON || result.string_value == nullptr) {
        return false;
    }
    VjJsonResult parsed = vj_json_parse_n(result.string_value, result.string_length);
    if (parsed.value == nullptr) {
        vj_json_result_free(&parsed);
        return false;
    }
    VjJsonValue* member = vj_json_get_path(parsed.value, source.member_path);
    const VjWorkflowInputTypeIdentity identity = vj_workflow_parse_input_type_identity(
        source.member_type_name, source.member_type_name_length);
    bool success = false;
    *out_value = VjWorkflowArgumentSpec{};
    if (member != nullptr && identity.is_nullable && vj_json_is_null(member)) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_NULL;
        success = true;
    } else if (member != nullptr && (identity.is_array ||
                              identity.leaf == VjWorkflowInputLeafKind::Any ||
                              identity.leaf == VjWorkflowInputLeafKind::Object ||
                              identity.named_leaf != nullptr)) {
        if (string_storage != nullptr) {
            char* serialized = vj_json_stringify(member);
            if (serialized != nullptr) {
                string_storage->assign(serialized);
                out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
                out_value->string_value = string_storage->c_str();
                out_value->string_length = string_storage->size();
                success = true;
            }
            std::free(serialized);
        }
    } else if (member != nullptr && !identity.is_array) {
        if (identity.is_nullable && vj_json_is_null(member)) {
            out_value->kind = VJ_WORKFLOW_ARGUMENT_NULL;
            success = true;
        } else switch (identity.leaf) {
            case VjWorkflowInputLeafKind::Integer: {
                double integral = 0.0;
                constexpr double vj_integer_limit = 140737488355328.0;
                const double number = vj_json_get_number(member);
                if (vj_json_is_number(member) && std::isfinite(number) &&
                    std::modf(number, &integral) == 0.0 &&
                    integral >= -vj_integer_limit && integral < vj_integer_limit) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
                    out_value->integer_value = static_cast<int64_t>(integral);
                    success = true;
                }
                break;
            }
            case VjWorkflowInputLeafKind::Float:
                if (vj_json_is_number(member) && std::isfinite(vj_json_get_number(member))) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_FLOAT;
                    out_value->float_value = vj_json_get_number(member);
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::Boolean:
                if (vj_json_is_bool(member)) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_BOOLEAN;
                    out_value->boolean_value = vj_json_get_bool(member);
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::String:
                if (vj_json_is_string(member) && string_storage != nullptr) {
                    const char* text = vj_json_get_string(member);
                    const size_t length = vj_json_get_string_length(member);
                    string_storage->assign(text == nullptr ? "" : text, length);
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
                    out_value->string_value = string_storage->c_str();
                    out_value->string_length = string_storage->size();
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::Null:
                if (vj_json_is_null(member)) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_NULL;
                    success = true;
                }
                break;
            default:
                break;
        }
    }
    vj_json_free(member);
    vj_json_result_free(&parsed);
    return success;
}

// Resolve dynamic result projections exclusively through the ordered selector ABI.
static inline bool vj_workflow_materialize_dynamic_member_result(
    const VjWorkflowRuntime* runtime, const VjWorkflowHostCallbacks* callbacks,
    const VjWorkflowArgumentSpec& source, VjWorkflowArgumentSpec* out_value,
    std::string* string_storage) {
    const bool precondition_failed =
        runtime == nullptr || callbacks == nullptr || callbacks->resolve_input == nullptr ||
        source.kind != VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT || out_value == nullptr ||
        (source.member_path == nullptr && source.member_path_length != 0) ||
        source.member_type_name == nullptr || source.member_type_name_length == 0 ||
        (source.dynamic_result_selectors == nullptr) !=
            (source.dynamic_result_selector_count == 0) ||
        source.dynamic_result_selector_count == 0 || string_storage == nullptr;
    if (precondition_failed) {
        return false;
    }
    VjWorkflowArgumentSpec result{};
    if (!vj_workflow_runtime_operation_result(
            runtime, static_cast<VjWorkflowOperationId>(source.integer_value), &result) ||
        result.kind != VJ_WORKFLOW_ARGUMENT_JSON || result.string_value == nullptr) {
        return false;
    }
    VjJsonResult parsed = vj_json_parse_n(result.string_value, result.string_length);
    if (parsed.value == nullptr) {
        vj_json_result_free(&parsed);
        return false;
    }
    VjJsonValue* selected_root = source.member_path_length == 0
        ? vj_json_clone(parsed.value)
        : vj_json_get_path(parsed.value, source.member_path);
    VjJsonValue* member = selected_root == nullptr ? nullptr : vj_json_clone(selected_root);
    vj_json_free(selected_root);
    bool valid = member != nullptr;
    std::vector<VjWorkflowArgumentSpec> selector_values(
        source.dynamic_result_selector_count);
    for (size_t index = 0; valid && index < source.dynamic_result_selector_count; ++index) {
        const VjWorkflowDynamicSelectorSpec& selector = source.dynamic_result_selectors[index];
        if (selector.input_name == nullptr || selector.input_name_length == 0 ||
            (selector.member_path == nullptr && selector.member_path_length != 0) ||
            !callbacks->resolve_input(
                callbacks->context, selector.input_name, selector.input_name_length,
                selector.kind == VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY ? "string" : "int",
                selector.kind == VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY ? 6 : 3,
                &selector_values[index]) ||
            (selector.kind == VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY &&
             (selector_values[index].kind != VJ_WORKFLOW_ARGUMENT_STRING ||
              selector_values[index].string_value == nullptr)) ||
            (selector.kind == VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER &&
             (selector_values[index].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
              selector_values[index].integer_value < 0))) {
            valid = false;
            break;
        }
        if (selector.member_path_length != 0) {
            VjJsonValue* selected = vj_json_get_path(member, selector.member_path);
            VjJsonValue* next = selected == nullptr ? nullptr : vj_json_clone(selected);
            vj_json_free(selected);
            vj_json_free(member);
            member = next;
        }
        if (member == nullptr) {
            valid = false;
            break;
        }
        VjJsonValue* selected = nullptr;
        if (selector.kind == VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY) {
            if (!vj_json_is_object(member)) {
                valid = false;
                break;
            }
            selected = vj_json_object_get(member, selector_values[index].string_value);
        } else {
            if (!vj_json_is_array(member)) {
                valid = false;
                break;
            }
            selected = vj_json_array_get(
                member, static_cast<size_t>(selector_values[index].integer_value));
        }
        VjJsonValue* next = selected == nullptr ? nullptr : vj_json_clone(selected);
        vj_json_free(selected);
        vj_json_free(member);
        member = next;
        valid = member != nullptr;
    }
    if (valid && source.dynamic_member_suffix_path != nullptr &&
        source.dynamic_member_suffix_path_length != 0) {
        VjJsonValue* selected = vj_json_get_path(member, source.dynamic_member_suffix_path);
        VjJsonValue* next = selected == nullptr ? nullptr : vj_json_clone(selected);
        vj_json_free(selected);
        vj_json_free(member);
        member = next;
        valid = member != nullptr;
    }
    const VjWorkflowInputTypeIdentity identity = vj_workflow_parse_input_type_identity(
        source.member_type_name, source.member_type_name_length);
    bool success = false;
    *out_value = VjWorkflowArgumentSpec{};
    if (valid && identity.is_nullable && vj_json_is_null(member)) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_NULL;
        success = true;
    } else if (valid && (identity.is_array || identity.leaf == VjWorkflowInputLeafKind::Any ||
                         identity.leaf == VjWorkflowInputLeafKind::Object ||
                         identity.named_leaf != nullptr)) {
        char* serialized = vj_json_stringify(member);
        if (serialized != nullptr) {
            string_storage->assign(serialized);
            out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
            out_value->string_value = string_storage->c_str();
            out_value->string_length = string_storage->size();
            success = true;
        }
        std::free(serialized);
    } else if (valid && !identity.is_array) {
        switch (identity.leaf) {
            case VjWorkflowInputLeafKind::Integer: {
                double integral = 0.0;
                constexpr double vj_integer_limit = 140737488355328.0;
                const double number = vj_json_get_number(member);
                if (vj_json_is_number(member) && std::isfinite(number) &&
                    std::modf(number, &integral) == 0.0 &&
                    integral >= -vj_integer_limit && integral < vj_integer_limit) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
                    out_value->integer_value = static_cast<int64_t>(integral);
                    success = true;
                }
                break;
            }
            case VjWorkflowInputLeafKind::Float:
                if (vj_json_is_number(member) && std::isfinite(vj_json_get_number(member))) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_FLOAT;
                    out_value->float_value = vj_json_get_number(member);
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::Boolean:
                if (vj_json_is_bool(member)) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_BOOLEAN;
                    out_value->boolean_value = vj_json_get_bool(member);
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::String:
                if (vj_json_is_string(member)) {
                    const char* text = vj_json_get_string(member);
                    const size_t length = vj_json_get_string_length(member);
                    string_storage->assign(text == nullptr ? "" : text, length);
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
                    out_value->string_value = string_storage->c_str();
                    out_value->string_length = string_storage->size();
                    success = true;
                }
                break;
            case VjWorkflowInputLeafKind::Null:
                if (vj_json_is_null(member)) {
                    out_value->kind = VJ_WORKFLOW_ARGUMENT_NULL;
                    success = true;
                }
                break;
            default:
                break;
        }
    }
    vj_json_free(member);
    vj_json_result_free(&parsed);
    return success;
}

#endif
