#include "vj/workflow_vm.hpp"

#include <cstdint>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <mutex>
#include <new>
#include <string>
#include <vector>
#include "vj/callframe.hpp"
#include "vj/exceptions.hpp"
#include "vj/json.hpp"
#include "vj/vm.hpp"
#include "../../vm/vm_stdlib.hpp"
#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/value.hpp"
#include "workflow_argument_validation.hpp"
#include "../workflow_input_type.hpp"
#include "../../utils/vj_alloc.hpp"

bool vj_vm_coerce_float_array_elements(VjValue value, size_t array_depth);

namespace {

struct VmExecutionContext {
    VjVM* vm;
    const VjWorkflowIr* workflow;
    VjWorkflowRuntime* runtime;
    VjResult result;
    VjWorkflowOperationId failed_operation_id;
    const VjWorkflowHostCallbacks* host_callbacks;
    std::mutex workflow_result_mutex;
    std::vector<char*> workflow_result_storage;
    mutable std::mutex failure_mutex;

    ~VmExecutionContext() {
        for (char* text : workflow_result_storage) vj_heap_free(text);
    }
};

void record_failed_operation(VmExecutionContext* context,
                             VjWorkflowOperationId operation_id) {
    if (context == nullptr || operation_id == VJ_WORKFLOW_INVALID_ID) return;
    std::lock_guard<std::mutex> const lock(context->failure_mutex);
    if (context->failed_operation_id == VJ_WORKFLOW_INVALID_ID ||
        operation_id < context->failed_operation_id) {
        context->failed_operation_id = operation_id;
    }
}

bool resolve_vm_failure_type(void* raw_context,
                            const VjWorkflowOperationSpec* operation,
                            const VjWorkflowExecutionContext* /*execution_context*/,
                            const char** out_type_name, size_t* out_type_name_length) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    if (out_type_name == nullptr || out_type_name_length == nullptr || context == nullptr) {
        return false;
    }
    const VjRuntimeException* exception = vj_vm_get_exception(context->vm);
    const bool host_activity_failure = operation != nullptr && context->workflow != nullptr &&
        [&]() {
            VjWorkflowActivitySpec activity{};
            return vj_workflow_ir_get_activity_spec(context->workflow, operation->id, &activity) ==
                       VJ_WORKFLOW_IR_OK &&
                activity.host_bound;
        }();
    const char* type_name = host_activity_failure || exception == nullptr
        ? "RuntimeError"
        : vj_exception_type_name(static_cast<VjExceptionType>(exception->type));
    *out_type_name = type_name;
    *out_type_name_length = std::strlen(type_name);
    return true;
}

bool materialize_vm_activity_arguments(
    VmExecutionContext* execution, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context,
    const VjWorkflowActivitySpec& activity,
    std::vector<VjWorkflowArgumentSpec>* materialized,
    std::vector<std::string>* member_strings) {
    if (execution == nullptr || operation == nullptr || materialized == nullptr ||
        activity.parameter_count != operation->argument_count ||
        (operation->argument_count != 0 && operation->arguments == nullptr)) {
        return false;
    }
    materialized->clear();
    if (operation->argument_count != 0) {
        materialized->assign(operation->arguments,
                             operation->arguments + operation->argument_count);
    }
    for (size_t index = 0; index < operation->argument_count; ++index) {
        const VjWorkflowArgumentSpec& source = operation->arguments[index];
        VjWorkflowArgumentSpec& value = (*materialized)[index];
        if (source.kind == VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM) {
            if (execution_context == nullptr || !execution_context->has_iteration ||
                execution->host_callbacks == nullptr ||
                execution->host_callbacks->resolve_for_each_item == nullptr ||
                !execution->host_callbacks->resolve_for_each_item(
                    execution->host_callbacks->context, operation,
                    execution_context->iteration_index, &value)) {
                return false;
            }
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_INPUT) {
            if (execution->host_callbacks == nullptr ||
                execution->host_callbacks->resolve_input == nullptr ||
                !execution->host_callbacks->resolve_input(
                    execution->host_callbacks->context, source.string_value,
                    source.string_length, source.input_type_name,
                    source.input_type_name_length, &value)) {
                return false;
            }
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT) {
            if (member_strings == nullptr || member_strings->size() != operation->argument_count ||
                !vj_workflow_materialize_member_input(
                    execution->host_callbacks, source, &value, &(*member_strings)[index])) {
                return false;
            }
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT) {
            if (member_strings == nullptr || member_strings->size() != operation->argument_count ||
                !vj_workflow_materialize_dynamic_member_input(
                    execution->host_callbacks, source, &value, &(*member_strings)[index])) {
                return false;
            }
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT) {
            const VjWorkflowArgumentSpec member_source = source;
            if (member_strings == nullptr || member_strings->size() != operation->argument_count ||
                execution->runtime == nullptr ||
                !vj_workflow_materialize_member_result(
                    execution->runtime, member_source, &value, &(*member_strings)[index])) {
                return false;
            }
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
            if (member_strings == nullptr || member_strings->size() != operation->argument_count ||
                execution->runtime == nullptr || execution->host_callbacks == nullptr ||
                !vj_workflow_materialize_dynamic_member_result(
                    execution->runtime, execution->host_callbacks, source, &value,
                    &(*member_strings)[index])) {
                return false;
            }
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT) {
            if (execution->runtime == nullptr ||
                !vj_workflow_runtime_operation_result(
                    execution->runtime,
                    static_cast<VjWorkflowOperationId>(source.integer_value), &value)) {
                return false;
            }
        }
        if (!vj_workflow_argument_matches_input_type(
                execution->workflow, &value, activity.canonical_parameter_type_names[index],
                activity.canonical_parameter_type_name_lengths[index])) {
            return false;
        }
    }
    return true;
}

bool vm_json_argument_valid(const VjWorkflowArgumentSpec& value) {
    if (value.kind != VJ_WORKFLOW_ARGUMENT_JSON || value.string_value == nullptr) return false;
    VjJsonResult parsed = vj_json_parse_n(value.string_value, value.string_length);
    const bool valid = parsed.value != nullptr;
    vj_json_result_free(&parsed);
    return valid;
}

bool append_vm_argument(const VjWorkflowArgumentSpec& argument, std::vector<VjValue>* arguments,
                        const char* input_type_name = nullptr,
                        size_t input_type_name_length = 0) {
    if (arguments == nullptr) return false;
    switch (argument.kind) {
        case VJ_WORKFLOW_ARGUMENT_INTEGER:
            arguments->push_back(vj_value_int(argument.integer_value));
            return true;
        case VJ_WORKFLOW_ARGUMENT_FLOAT:
            arguments->push_back(vj_value_double(argument.float_value));
            return true;
        case VJ_WORKFLOW_ARGUMENT_BOOLEAN:
            arguments->push_back(vj_value_bool(argument.boolean_value));
            return true;
        case VJ_WORKFLOW_ARGUMENT_STRING:
            arguments->push_back(vj_value_string(
                vj_string_new(argument.string_value, argument.string_length)));
            return true;
        case VJ_WORKFLOW_ARGUMENT_JSON: {
            VjJsonResult parsed = vj_json_parse_n(argument.string_value, argument.string_length);
            if (parsed.value == nullptr) {
                vj_json_result_free(&parsed);
                return false;
            }
            VjValue value = vj_vm_json_value_to_vj_value(parsed.value);
            vj_json_result_free(&parsed);
            const VjWorkflowInputTypeIdentity input_type =
                vj_workflow_parse_input_type_identity(input_type_name, input_type_name_length);
            if (input_type.leaf == VjWorkflowInputLeafKind::Float &&
                input_type.array_depth != 0 &&
                !vj_vm_coerce_float_array_elements(value, input_type.array_depth)) {
                return false;
            }
            arguments->push_back(value);
            return true;
        }
        case VJ_WORKFLOW_ARGUMENT_NULL:
            arguments->push_back(vj_value_null());
            return true;
        default:
            return false;
    }
}

bool evaluate_workflow_binary_int(const std::string& binding,
                                  const std::vector<VjValue>& arguments,
                                  VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 2 ||
        !vj_is_int(arguments[0]) || !vj_is_int(arguments[1])) return false;
    const int64_t left = vj_as_int(arguments[0]);
    const int64_t right = vj_as_int(arguments[1]);
    if (binding == "__vj.workflow.binary.int.add") {
        *out_value = vj_value_int(static_cast<int64_t>(static_cast<uint64_t>(left) +
                                                       static_cast<uint64_t>(right)));
        if (out_result != nullptr) *out_result = VJ_RESULT_OK;
        return true;
    }
    if (binding == "__vj.workflow.binary.int.sub") {
        *out_value = vj_value_int(static_cast<int64_t>(static_cast<uint64_t>(left) -
                                                       static_cast<uint64_t>(right)));
        if (out_result != nullptr) *out_result = VJ_RESULT_OK;
        return true;
    }
    if (binding == "__vj.workflow.binary.int.mul") {
        *out_value = vj_value_int(static_cast<int64_t>(static_cast<uint64_t>(left) *
                                                       static_cast<uint64_t>(right)));
        if (out_result != nullptr) *out_result = VJ_RESULT_OK;
        return true;
    }
    if (binding == "__vj.workflow.binary.int.lt" ||
        binding == "__vj.workflow.binary.int.le" ||
        binding == "__vj.workflow.binary.int.gt" ||
        binding == "__vj.workflow.binary.int.ge") {
        *out_value = vj_value_bool(
            binding == "__vj.workflow.binary.int.lt" ? left < right :
            binding == "__vj.workflow.binary.int.le" ? left <= right :
            binding == "__vj.workflow.binary.int.gt" ? left > right : left >= right);
        if (out_result != nullptr) *out_result = VJ_RESULT_OK;
        return true;
    }
    if (binding == "__vj.workflow.binary.int.div" ||
        binding == "__vj.workflow.binary.int.mod") {
        if (right == 0) {
            if (out_result != nullptr) *out_result = VJ_RESULT_DIVIDE_BY_ZERO;
            return false;
        }
        if (binding == "__vj.workflow.binary.int.div") {
            const int64_t result =
                left == INT64_MIN && right == -1 ? INT64_MIN : left / right;
            *out_value = vj_value_int(result);
        } else {
            const int64_t result =
                left == INT64_MIN && right == -1 ? 0 : left % right;
            *out_value = vj_value_int(result);
        }
        if (out_result != nullptr) *out_result = VJ_RESULT_OK;
        return true;
    }
    return false;
}

bool evaluate_workflow_binary_float(const std::string& binding,
                                    const std::vector<VjValue>& arguments,
                                    VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 2 ||
        !vj_is_double(arguments[0]) || !vj_is_double(arguments[1])) return false;
    const double left = vj_as_double(arguments[0]);
    const double right = vj_as_double(arguments[1]);
    if ((binding == "__vj.workflow.binary.float.div" ||
         binding == "__vj.workflow.binary.float.mod") && right == 0.0) {
        if (out_result != nullptr) *out_result = VJ_RESULT_DIVIDE_BY_ZERO;
        return false;
    }
    if (binding == "__vj.workflow.binary.float.add") {
        *out_value = vj_value_double(left + right);
    } else if (binding == "__vj.workflow.binary.float.sub") {
        *out_value = vj_value_double(left - right);
    } else if (binding == "__vj.workflow.binary.float.mul") {
        *out_value = vj_value_double(left * right);
    } else if (binding == "__vj.workflow.binary.float.div") {
        *out_value = vj_value_double(left / right);
    } else if (binding == "__vj.workflow.binary.float.mod") {
        *out_value = vj_value_double(std::fmod(left, right));
    } else {
        return false;
    }
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool evaluate_workflow_binary_boolean(const std::string& binding,
                                      const std::vector<VjValue>& arguments,
                                      VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 2 ||
        !vj_is_bool(arguments[0]) || !vj_is_bool(arguments[1])) return false;
    const bool left = vj_as_bool(arguments[0]);
    const bool right = vj_as_bool(arguments[1]);
    if (binding == "__vj.workflow.binary.bool.and") {
        *out_value = vj_value_bool(left && right);
    } else if (binding == "__vj.workflow.binary.bool.or") {
        *out_value = vj_value_bool(left || right);
    } else {
        return false;
    }
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool evaluate_workflow_json_equality(const std::string& binding,
                                     const std::vector<VjValue>& arguments,
                                     VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 2) return false;
    if ((!vj_is_array(arguments[0]) && !vj_is_object(arguments[0]) && !vj_is_json(arguments[0])) ||
        (!vj_is_array(arguments[1]) && !vj_is_object(arguments[1]) && !vj_is_json(arguments[1]))) {
        return false;
    }
    char* left_text = nullptr;
    char* right_text = nullptr;
    size_t left_length = 0;
    size_t right_length = 0;
    const bool serialized = vj_vm_workflow_value_to_json(
                                arguments[0], &left_text, &left_length) &&
                            vj_vm_workflow_value_to_json(
                                arguments[1], &right_text, &right_length);
    bool equal = false;
    if (serialized) {
        VjJsonResult left = vj_json_parse_n(left_text, left_length);
        VjJsonResult right = vj_json_parse_n(right_text, right_length);
        equal = left.value != nullptr && right.value != nullptr &&
                vj_json_equals(left.value, right.value);
        vj_json_result_free(&left);
        vj_json_result_free(&right);
    }
    vj_heap_free(left_text);
    vj_heap_free(right_text);
    if (!serialized) return false;
    if (binding == "__vj.workflow.binary.json.ne") equal = !equal;
    if (binding != "__vj.workflow.binary.json.eq" &&
        binding != "__vj.workflow.binary.json.ne") return false;
    *out_value = vj_value_bool(equal);
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool evaluate_workflow_int_to_float(const std::vector<VjValue>& arguments,
                                    VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 1 || !vj_is_int(arguments[0])) {
        return false;
    }
    *out_value = vj_value_double(static_cast<double>(vj_as_int(arguments[0])));
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool evaluate_workflow_boolean_not(const std::string& binding,
                                   const std::vector<VjValue>& arguments,
                                   VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 1 ||
        !vj_is_bool(arguments[0]) || binding != "__vj.workflow.unary.bool.not") return false;
    *out_value = vj_value_bool(!vj_as_bool(arguments[0]));
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool evaluate_workflow_numeric_negation(const std::string& binding,
                                        const std::vector<VjValue>& arguments,
                                        VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 1) return false;
    if (binding == "__vj.workflow.unary.int.neg" && vj_is_int(arguments[0])) {
        const uint64_t value = static_cast<uint64_t>(vj_as_int(arguments[0]));
        *out_value = vj_value_int(static_cast<int64_t>(0u - value));
    } else if (binding == "__vj.workflow.unary.float.neg" && vj_is_double(arguments[0])) {
        *out_value = vj_value_double(-vj_as_double(arguments[0]));
    } else {
        return false;
    }
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool evaluate_workflow_ternary(const std::string& binding,
                               const std::vector<VjValue>& arguments,
                               VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 3 || !vj_is_bool(arguments[0])) {
        return false;
    }
    const VjValue& selected = vj_as_bool(arguments[0]) ? arguments[1] : arguments[2];
    if (binding == "__vj.workflow.ternary.int" && !vj_is_int(selected)) return false;
    if (binding == "__vj.workflow.ternary.float" && !vj_is_double(selected)) return false;
    if (binding == "__vj.workflow.ternary.bool" && !vj_is_bool(selected)) return false;
    if (binding == "__vj.workflow.ternary.string" && !vj_is_string(selected)) return false;
    if (binding == "__vj.workflow.ternary.null" && !vj_is_null(selected)) return false;
    if (binding != "__vj.workflow.ternary.int" &&
        binding != "__vj.workflow.ternary.float" &&
        binding != "__vj.workflow.ternary.bool" &&
        binding != "__vj.workflow.ternary.string" &&
        binding != "__vj.workflow.ternary.null" &&
        binding != "__vj.workflow.ternary.any") return false;
    *out_value = selected;
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool evaluate_workflow_object_member_get(const std::vector<VjValue>& arguments,
                                         VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 2 || !vj_is_string(arguments[1])) {
        return false;
    }
    const VjString* key = vj_as_string(arguments[1]);
    if (key == nullptr) return false;
    if (vj_is_object(arguments[0])) {
        VjObject* object = vj_as_object(arguments[0]);
        if (object == nullptr || object->field_names == nullptr) return false;
        for (size_t index = 0; index < object->field_count; ++index) {
            if (object->field_names[index] != nullptr &&
                std::strcmp(object->field_names[index]->chars, key->chars) == 0) {
                *out_value = object->fields[index];
                if (out_result != nullptr) *out_result = VJ_RESULT_OK;
                return true;
            }
        }
        return false;
    }
    if (!vj_is_json(arguments[0])) return false;
    VjJsonObject* wrapper = vj_as_json(arguments[0]);
    if (wrapper == nullptr || wrapper->json == nullptr ||
        !vj_json_is_object(wrapper->json)) return false;
    VjJsonValue* member = vj_json_object_get(wrapper->json, key->chars);
    if (member == nullptr) return false;
    *out_value = vj_vm_json_value_to_vj_value(member);
    vj_json_free(member);
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool evaluate_workflow_object_member_set(const std::vector<VjValue>& arguments,
                                         VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 3 || !vj_is_string(arguments[1])) {
        return false;
    }
    const char* key = vj_as_string(arguments[1])->chars;
    if (key == nullptr) return false;

    if (vj_is_object(arguments[0])) {
        VjObject* object = vj_as_object(arguments[0]);
        if (object == nullptr || object->field_names == nullptr) return false;
        for (size_t index = 0; index < object->field_count; ++index) {
            if (object->field_names[index] != nullptr &&
                std::strcmp(object->field_names[index]->chars, key) == 0) {
                object->fields[index] = arguments[2];
                *out_value = arguments[0];
                if (out_result != nullptr) *out_result = VJ_RESULT_OK;
                return true;
            }
        }
        return false;
    }
    if (!vj_is_json(arguments[0])) return false;
    VjJsonObject* wrapper = vj_as_json(arguments[0]);
    if (wrapper == nullptr || wrapper->json == nullptr ||
        !vj_json_is_object(wrapper->json)) return false;

    char* serialized = nullptr;
    size_t serialized_length = 0;
    if (!vj_vm_workflow_value_to_json(arguments[2], &serialized, &serialized_length)) {
        return false;
    }
    VjJsonResult parsed = vj_json_parse_n(serialized, serialized_length);
    std::free(serialized);
    if (parsed.value == nullptr ||
        !vj_json_object_set(wrapper->json, key, parsed.value)) {
        vj_json_result_free(&parsed);
        return false;
    }
    parsed.value = nullptr;
    vj_json_result_free(&parsed);
    *out_value = arguments[0];
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool evaluate_workflow_array_index_set(const std::vector<VjValue>& arguments,
                                       VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 3 || !vj_is_int(arguments[1]) ||
        vj_as_int(arguments[1]) < 0) return false;
    const size_t index = static_cast<size_t>(vj_as_int(arguments[1]));

    if (vj_is_array(arguments[0])) {
        VjArray* array = vj_as_array(arguments[0]);
        if (array == nullptr || index >= array->count) return false;
        vj_array_set(array, index, arguments[2]);
        *out_value = arguments[0];
        if (out_result != nullptr) *out_result = VJ_RESULT_OK;
        return true;
    }
    if (!vj_is_json(arguments[0])) return false;
    VjJsonObject* wrapper = vj_as_json(arguments[0]);
    if (wrapper == nullptr || wrapper->json == nullptr ||
        !vj_json_is_array(wrapper->json)) return false;

    char* serialized = nullptr;
    size_t serialized_length = 0;
    if (!vj_vm_workflow_value_to_json(arguments[2], &serialized, &serialized_length)) {
        return false;
    }
    VjJsonResult parsed = vj_json_parse_n(serialized, serialized_length);
    std::free(serialized);
    if (parsed.value == nullptr ||
        !vj_json_array_set(wrapper->json, index, parsed.value)) {
        vj_json_result_free(&parsed);
        return false;
    }
    parsed.value = nullptr;
    vj_json_result_free(&parsed);
    *out_value = arguments[0];
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool evaluate_workflow_array_index_get(const std::vector<VjValue>& arguments,
                                       VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 2 || !vj_is_int(arguments[1]) ||
        vj_as_int(arguments[1]) < 0) return false;
    const size_t index = static_cast<size_t>(vj_as_int(arguments[1]));
    if (vj_is_array(arguments[0])) {
        VjArray* array = vj_as_array(arguments[0]);
        if (array == nullptr || index >= array->count) return false;
        *out_value = array->elements[index];
        if (out_result != nullptr) *out_result = VJ_RESULT_OK;
        return true;
    }
    if (!vj_is_json(arguments[0])) return false;
    VjJsonObject* wrapper = vj_as_json(arguments[0]);
    if (wrapper == nullptr || wrapper->json == nullptr ||
        !vj_json_is_array(wrapper->json)) return false;
    VjJsonValue* member = vj_json_array_get(wrapper->json, index);
    if (member == nullptr) return false;
    *out_value = vj_vm_json_value_to_vj_value(member);
    vj_json_free(member);
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool evaluate_workflow_array_slice(const std::vector<VjValue>& arguments,
                                   VjValue* out_value, VjResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_RESULT_INVALID_ARGUMENT;
    if (out_value == nullptr || arguments.size() != 3 || !vj_is_int(arguments[1]) ||
        !vj_is_int(arguments[2])) return false;
    int64_t start = vj_as_int(arguments[1]);
    int64_t end = vj_as_int(arguments[2]);
    if (start < 0) start = 0;
    if (end < start) end = start;

    if (vj_is_array(arguments[0])) {
        VjArray* source = vj_as_array(arguments[0]);
        if (source == nullptr) return false;
        const size_t begin = std::min(static_cast<size_t>(start), source->count);
        const size_t finish = std::min(static_cast<size_t>(end), source->count);
        VjArray* result = vj_array_new(finish - begin);
        if (result == nullptr) return false;
        for (size_t index = begin; index < finish; ++index) {
            result->elements[index - begin] = source->elements[index];
        }
        result->count = finish - begin;
        *out_value = vj_value_array(result);
        if (out_result != nullptr) *out_result = VJ_RESULT_OK;
        return true;
    }
    if (!vj_is_json(arguments[0])) return false;
    VjJsonObject* wrapper = vj_as_json(arguments[0]);
    if (wrapper == nullptr || wrapper->json == nullptr ||
        !vj_json_is_array(wrapper->json)) return false;
    const size_t length = vj_json_array_length(wrapper->json);
    const size_t begin = std::min(static_cast<size_t>(start), length);
    const size_t finish = std::min(static_cast<size_t>(end), length);
    VjJsonValue* result = vj_json_array();
    if (result == nullptr) return false;
    for (size_t index = begin; index < finish; ++index) {
        VjJsonValue* element = vj_json_array_get(wrapper->json, index);
        VjJsonValue* clone = element == nullptr ? nullptr : vj_json_clone(element);
        if (element != nullptr) vj_json_free(element);
        if (clone == nullptr || !vj_json_array_push(result, clone)) {
            if (clone != nullptr) vj_json_free(clone);
            vj_json_free(result);
            return false;
        }
    }
    VjJsonObject* result_wrapper = vj_json_wrap_value(result);
    if (result_wrapper == nullptr) return false;
    *out_value = vj_value_obj(reinterpret_cast<VjObj*>(result_wrapper));
    if (out_result != nullptr) *out_result = VJ_RESULT_OK;
    return true;
}

bool execute_vm_task_value(void* context, const VjWorkflowOperationSpec* operation,
                           const VjWorkflowExecutionContext* execution_context,
                           VjValue* out_value) {
    auto* execution = static_cast<VmExecutionContext*>(context);
    if (execution == nullptr || execution->vm == nullptr || operation == nullptr ||
        operation->binding == nullptr || operation->binding_length == 0) {
        return false;
    }
    VjWorkflowActivitySpec activity{};
    if (execution->workflow != nullptr &&
        vj_workflow_ir_get_activity_spec(execution->workflow, operation->id, &activity) ==
            VJ_WORKFLOW_IR_OK && activity.host_bound) {
        std::vector<VjWorkflowArgumentSpec> materialized;
        std::vector<std::string> member_strings(operation->argument_count);
        if (execution->host_callbacks == nullptr ||
            execution->host_callbacks->execute_activity == nullptr ||
            !materialize_vm_activity_arguments(execution, operation, execution_context,
                                               activity, &materialized, &member_strings)) {
            execution->result = VJ_RESULT_INVALID_ARGUMENT;
            record_failed_operation(execution, operation->id);
            return false;
        }
        const bool returns_void = activity.result_type_name_length == 4 &&
            std::memcmp(activity.result_type_name, "void", 4) == 0;
        if (out_value != nullptr && returns_void) {
            execution->result = VJ_RESULT_INVALID_ARGUMENT;
            record_failed_operation(execution, operation->id);
            return false;
        }
        VjWorkflowArgumentSpec result{};
        VjWorkflowArgumentSpec* result_pointer = out_value == nullptr ? nullptr : &result;
        if (!execution->host_callbacks->execute_activity(
                execution->host_callbacks->context, operation, &activity,
                materialized.empty() ? nullptr : materialized.data(), materialized.size(),
                result_pointer) ||
            (result_pointer != nullptr &&
             !vj_workflow_argument_matches_input_type(
                 execution->workflow, result_pointer, activity.canonical_result_type_name,
                 activity.canonical_result_type_name_length))) {
            execution->result = VJ_RESULT_INVALID_ARGUMENT;
            record_failed_operation(execution, operation->id);
            return false;
        }
        if (out_value != nullptr) {
            std::vector<VjValue> values;
            if (!append_vm_argument(result, &values, activity.canonical_result_type_name,
                                    activity.canonical_result_type_name_length) || values.size() != 1) {
                execution->result = VJ_RESULT_INVALID_ARGUMENT;
                record_failed_operation(execution, operation->id);
                return false;
            }
            *out_value = values[0];
        }
        execution->result = VJ_RESULT_OK;
        return true;
    }
    const std::string task_name(operation->binding, operation->binding_length);
    std::vector<VjValue> arguments;
    std::vector<std::string> member_strings(operation->argument_count);
    arguments.reserve(operation->argument_count);
    for (size_t index = 0; index < operation->argument_count; ++index) {
        const VjWorkflowArgumentSpec& argument = operation->arguments[index];
        switch (argument.kind) {
            case VJ_WORKFLOW_ARGUMENT_INTEGER:
            case VJ_WORKFLOW_ARGUMENT_FLOAT:
            case VJ_WORKFLOW_ARGUMENT_BOOLEAN:
            case VJ_WORKFLOW_ARGUMENT_STRING:
            case VJ_WORKFLOW_ARGUMENT_JSON:
            case VJ_WORKFLOW_ARGUMENT_NULL:
                if (!append_vm_argument(argument, &arguments)) {
                    execution->result = VJ_RESULT_INVALID_ARGUMENT;
                    record_failed_operation(execution, operation->id);
                    return false;
                }
                break;
            case VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM: {
                VjWorkflowArgumentSpec item{};
                if (execution_context == nullptr || !execution_context->has_iteration ||
                    execution->host_callbacks == nullptr ||
                    execution->host_callbacks->resolve_for_each_item == nullptr ||
                    !execution->host_callbacks->resolve_for_each_item(
                        execution->host_callbacks->context, operation,
                        execution_context->iteration_index, &item) ||
                    item.kind == VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM) {
                    execution->result = VJ_RESULT_INVALID_ARGUMENT;
                    record_failed_operation(execution, operation->id);
                    return false;
                }
                if (!append_vm_argument(item, &arguments)) {
                    execution->result = VJ_RESULT_INVALID_ARGUMENT;
                    record_failed_operation(execution, operation->id);
                    return false;
                }
                break;
            }
            case VJ_WORKFLOW_ARGUMENT_INPUT: {
                VjWorkflowArgumentSpec value{};
                if (execution->host_callbacks == nullptr ||
                    execution->host_callbacks->resolve_input == nullptr ||
                    !execution->host_callbacks->resolve_input(
                        execution->host_callbacks->context, argument.string_value,
                        argument.string_length, argument.input_type_name,
                        argument.input_type_name_length, &value) ||
                    !vj_workflow_argument_matches_input_type(
                        execution->workflow, &value,
                        argument.canonical_input_type_name != nullptr
                            ? argument.canonical_input_type_name : argument.input_type_name,
                        argument.canonical_input_type_name != nullptr
                            ? argument.canonical_input_type_name_length : argument.input_type_name_length) ||
                    !append_vm_argument(value, &arguments,
                        argument.canonical_input_type_name != nullptr
                            ? argument.canonical_input_type_name : argument.input_type_name,
                        argument.canonical_input_type_name != nullptr
                            ? argument.canonical_input_type_name_length : argument.input_type_name_length)) {
                    execution->result = VJ_RESULT_INVALID_ARGUMENT;
                    record_failed_operation(execution, operation->id);
                    return false;
                }
                break;
            }
            case VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT: {
                VjWorkflowArgumentSpec value{};
                if (!vj_workflow_materialize_member_input(
                        execution->host_callbacks, argument, &value, &member_strings[index]) ||
                    !vj_workflow_argument_matches_input_type(
                        execution->workflow, &value, argument.member_type_name,
                        argument.member_type_name_length) ||
                    !append_vm_argument(value, &arguments,
                                        argument.member_type_name,
                                        argument.member_type_name_length)) {
                    execution->result = VJ_RESULT_INVALID_ARGUMENT;
                    record_failed_operation(execution, operation->id);
                    return false;
                }
                break;
            }
            case VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT: {
                VjWorkflowArgumentSpec value{};
                if (!vj_workflow_materialize_dynamic_member_input(
                        execution->host_callbacks, argument, &value, &member_strings[index]) ||
                    !vj_workflow_argument_matches_input_type(
                        execution->workflow, &value, argument.member_type_name,
                        argument.member_type_name_length) ||
                    !append_vm_argument(value, &arguments, argument.member_type_name,
                                        argument.member_type_name_length)) {
                    execution->result = VJ_RESULT_INVALID_ARGUMENT;
                    record_failed_operation(execution, operation->id);
                    return false;
                }
                break;
            }
            case VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT: {
                VjWorkflowArgumentSpec value{};
                if (execution->runtime == nullptr ||
                    !vj_workflow_runtime_operation_result(
                        execution->runtime,
                        static_cast<VjWorkflowOperationId>(argument.integer_value), &value) ||
                    !append_vm_argument(value, &arguments)) {
                    execution->result = VJ_RESULT_INVALID_ARGUMENT;
                    record_failed_operation(execution, operation->id);
                    return false;
                }
                break;
            }
            case VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT: {
                VjWorkflowArgumentSpec value{};
                const VjWorkflowArgumentSpec member_source = argument;
                if (execution->runtime == nullptr ||
                    !vj_workflow_materialize_member_result(
                        execution->runtime, member_source, &value, &member_strings[index]) ||
                    !append_vm_argument(value, &arguments, argument.member_type_name,
                                        argument.member_type_name_length)) {
                    execution->result = VJ_RESULT_INVALID_ARGUMENT;
                    record_failed_operation(execution, operation->id);
                    return false;
                }
                break;
            }
            case VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT: {
                VjWorkflowArgumentSpec value{};
                if (execution->runtime == nullptr || execution->host_callbacks == nullptr ||
                    !vj_workflow_materialize_dynamic_member_result(
                        execution->runtime, execution->host_callbacks, argument, &value,
                        &member_strings[index]) ||
                    !append_vm_argument(value, &arguments, argument.member_type_name,
                                        argument.member_type_name_length)) {
                    execution->result = VJ_RESULT_INVALID_ARGUMENT;
                    record_failed_operation(execution, operation->id);
                    return false;
                }
                break;
            }
            default:
                execution->result = VJ_RESULT_INVALID_ARGUMENT;
                record_failed_operation(execution, operation->id);
                return false;
        }
    }
    VjValue value{};
    if (task_name.rfind("__vj.workflow.binary.int.", 0) == 0) {
        VjResult binary_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_binary_int(task_name, arguments, &value, &binary_result)) {
            execution->result = binary_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name.rfind("__vj.workflow.binary.float.", 0) == 0) {
        VjResult binary_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_binary_float(task_name, arguments, &value, &binary_result)) {
            execution->result = binary_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name.rfind("__vj.workflow.binary.bool.", 0) == 0) {
        VjResult binary_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_binary_boolean(task_name, arguments, &value, &binary_result)) {
            execution->result = binary_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name.rfind("__vj.workflow.binary.json.", 0) == 0) {
        VjResult equality_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_json_equality(task_name, arguments, &value, &equality_result)) {
            execution->result = equality_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name.rfind("__vj.workflow.unary.bool.", 0) == 0) {
        VjResult unary_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_boolean_not(task_name, arguments, &value, &unary_result)) {
            execution->result = unary_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name.rfind("__vj.workflow.unary.int.", 0) == 0 ||
               task_name.rfind("__vj.workflow.unary.float.", 0) == 0) {
        VjResult unary_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_numeric_negation(task_name, arguments, &value, &unary_result)) {
            execution->result = unary_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name == "__vj.workflow.cast.int_to_float") {
        VjResult cast_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_int_to_float(arguments, &value, &cast_result)) {
            execution->result = cast_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name.rfind("__vj.workflow.ternary.", 0) == 0) {
        VjResult ternary_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_ternary(task_name, arguments, &value, &ternary_result)) {
            execution->result = ternary_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name == "__vj.workflow.object.member.get") {
        VjResult member_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_object_member_get(arguments, &value, &member_result)) {
            execution->result = member_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name == "__vj.workflow.object.member.set") {
        VjResult member_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_object_member_set(arguments, &value, &member_result)) {
            execution->result = member_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name == "__vj.workflow.array.index.get") {
        VjResult index_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_array_index_get(arguments, &value, &index_result)) {
            execution->result = index_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name == "__vj.workflow.array.slice") {
        VjResult slice_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_array_slice(arguments, &value, &slice_result)) {
            execution->result = slice_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else if (task_name == "__vj.workflow.array.index.set") {
        VjResult index_result = VJ_RESULT_INVALID_ARGUMENT;
        if (!evaluate_workflow_array_index_set(arguments, &value, &index_result)) {
            execution->result = index_result;
            record_failed_operation(execution, operation->id);
            return false;
        }
        execution->result = VJ_RESULT_OK;
    } else {
        execution->result = vj_vm_call(execution->vm, task_name.c_str(),
                                       arguments.empty() ? nullptr : arguments.data(),
                                       arguments.size(), &value);
    }
    if (execution->result != VJ_RESULT_OK && execution->result != VJ_RESULT_HALTED) {
        record_failed_operation(execution, operation->id);
        return false;
    }
    if (out_value != nullptr) *out_value = value;
    return true;
}

bool execute_vm_task(void* context, const VjWorkflowOperationSpec* operation,
                     const VjWorkflowExecutionContext* execution_context) {
    return execute_vm_task_value(context, operation, execution_context, nullptr);
}

VjWorkflowRuntimeIdempotencyClaimResult claim_vm_idempotency(
    void* raw_context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context) {
    auto* execution = static_cast<VmExecutionContext*>(raw_context);
    if (execution == nullptr || execution->host_callbacks == nullptr ||
        execution->host_callbacks->claim_idempotency == nullptr) {
        return VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_CLAIM_ERROR;
    }
    return execution->host_callbacks->claim_idempotency(
        execution->host_callbacks->context, operation, execution_context);
}

bool record_vm_idempotency_result(
    void* raw_context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context,
    VjWorkflowRuntimeIdempotencyResultOutcome outcome,
    const VjWorkflowArgumentSpec* result) {
    auto* execution = static_cast<VmExecutionContext*>(raw_context);
    if (execution == nullptr || execution->host_callbacks == nullptr ||
        execution->host_callbacks->record_idempotency_result == nullptr) return false;
    return execution->host_callbacks->record_idempotency_result(
        execution->host_callbacks->context, operation, execution_context, outcome, result);
}

bool load_vm_idempotency_result(
    void* raw_context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context,
    VjWorkflowRuntimeIdempotencyResultOutcome* out_outcome,
    VjWorkflowArgumentSpec* out_result) {
    auto* execution = static_cast<VmExecutionContext*>(raw_context);
    if (execution == nullptr || execution->host_callbacks == nullptr ||
        execution->host_callbacks->load_idempotency_result == nullptr) return false;
    return execution->host_callbacks->load_idempotency_result(
        execution->host_callbacks->context, operation, execution_context, out_outcome, out_result);
}

bool argument_from_vm_value(VmExecutionContext* execution, VjValue value,
                            VjWorkflowArgumentSpec* out_result) {
    if (execution == nullptr) return false;
    if (out_result == nullptr) return false;
    if (vj_is_int(value)) {
        VjWorkflowArgumentSpec result{};
        result.kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        result.integer_value = vj_as_int(value);
        *out_result = result;
        return true;
    }
    if (vj_is_double(value)) {
        VjWorkflowArgumentSpec result{};
        result.kind = VJ_WORKFLOW_ARGUMENT_FLOAT;
        result.float_value = vj_as_double(value);
        *out_result = result;
        return true;
    }
    if (vj_is_bool(value)) {
        VjWorkflowArgumentSpec result{};
        result.kind = VJ_WORKFLOW_ARGUMENT_BOOLEAN;
        result.boolean_value = vj_as_bool(value);
        *out_result = result;
        return true;
    }
    if (vj_is_null(value)) {
        VjWorkflowArgumentSpec result{};
        result.kind = VJ_WORKFLOW_ARGUMENT_NULL;
        *out_result = result;
        return true;
    }
    if (vj_is_string(value)) {
        VjString* string = vj_as_string(value);
        if (string == nullptr) return false;
        VjWorkflowArgumentSpec result{};
        result.kind = VJ_WORKFLOW_ARGUMENT_STRING;
        result.string_value = string->chars;
        result.string_length = string->length;
        *out_result = result;
        return true;
    }
    if (vj_is_array(value) || vj_is_object(value) || vj_is_json(value)) {
        char* serialized = nullptr;
        size_t serialized_length = 0;
        if (!vj_vm_workflow_value_to_json(value, &serialized, &serialized_length) ||
            serialized == nullptr) {
            return false;
        }
        {
            std::lock_guard<std::mutex> const lock(execution->workflow_result_mutex);
            execution->workflow_result_storage.push_back(serialized);
        }
        VjWorkflowArgumentSpec result{};
        result.kind = VJ_WORKFLOW_ARGUMENT_JSON;
        result.string_value = serialized;
        result.string_length = serialized_length;
        *out_result = result;
        return true;
    }
    return false;
}

bool execute_vm_task_with_result(void* context, const VjWorkflowOperationSpec* operation,
                                 const VjWorkflowExecutionContext* execution_context,
                                 VjWorkflowArgumentSpec* out_result) {
    if (out_result == nullptr) return false;
    VjValue value{};
    if (!execute_vm_task_value(context, operation, execution_context, &value)) return false;
    return argument_from_vm_value(static_cast<VmExecutionContext*>(context), value, out_result);
}

bool execute_vm_reducer(void* raw_context, const VjWorkflowOperationSpec* operation,
                        const VjWorkflowReduceSpec* spec,
                        const VjWorkflowArgumentSpec* values, size_t value_count,
                        VjWorkflowArgumentSpec* out_result) {
    auto* execution = static_cast<VmExecutionContext*>(raw_context);
    if (execution == nullptr || execution->vm == nullptr || operation == nullptr || spec == nullptr ||
        spec->reducer_binding == nullptr || spec->reducer_binding_length == 0 || out_result == nullptr ||
        (value_count != 0 && values == nullptr)) return false;
    std::vector<VjValue> arguments;
    arguments.reserve(value_count);
    for (size_t index = 0; index < value_count; ++index) {
        const VjWorkflowArgumentSpec& value = values[index];
        switch (value.kind) {
            case VJ_WORKFLOW_ARGUMENT_INTEGER: arguments.push_back(vj_value_int(value.integer_value)); break;
            case VJ_WORKFLOW_ARGUMENT_FLOAT: arguments.push_back(vj_value_double(value.float_value)); break;
            case VJ_WORKFLOW_ARGUMENT_BOOLEAN: arguments.push_back(vj_value_bool(value.boolean_value)); break;
            case VJ_WORKFLOW_ARGUMENT_STRING:
                arguments.push_back(vj_value_string(vj_string_new(value.string_value, value.string_length)));
                break;
            case VJ_WORKFLOW_ARGUMENT_JSON:
                if (!append_vm_argument(value, &arguments)) return false;
                break;
            case VJ_WORKFLOW_ARGUMENT_NULL: arguments.push_back(vj_value_null()); break;
            default: return false;
        }
    }
    const std::string reducer_name(spec->reducer_binding, spec->reducer_binding_length);
    VjValue result{};
    execution->result = vj_vm_call(execution->vm, reducer_name.c_str(),
                                   arguments.empty() ? nullptr : arguments.data(), arguments.size(), &result);
    if ((execution->result != VJ_RESULT_OK && execution->result != VJ_RESULT_HALTED) ||
        !argument_from_vm_value(execution, result, out_result)) {
        record_failed_operation(execution, operation->id);
        return false;
    }
    return true;
}

bool evaluate_vm_condition(void* context, const VjWorkflowOperationSpec* operation,
                           [[maybe_unused]] const VjWorkflowExecutionContext* execution_context,
                           bool* result) {
    auto* execution = static_cast<VmExecutionContext*>(context);
    if (execution == nullptr || execution->vm == nullptr || operation == nullptr || result == nullptr ||
        operation->binding == nullptr || operation->binding_length == 0) {
        return false;
    }
    const std::string condition_name(operation->binding, operation->binding_length);
    VjValue value{};
    execution->result = vj_vm_call(execution->vm, condition_name.c_str(), nullptr, 0, &value);
    if ((execution->result != VJ_RESULT_OK && execution->result != VJ_RESULT_HALTED) ||
        !vj_is_bool(value)) {
        record_failed_operation(execution, operation->id);
        return false;
    }
    *result = vj_as_bool(value);
    return true;
}

bool evaluate_vm_choice_arm(void* context, const VjWorkflowOperationSpec* operation,
                            const VjWorkflowChoiceArm* arm,
                            [[maybe_unused]] const VjWorkflowExecutionContext* execution_context,
                            bool* result) {
    auto* execution = static_cast<VmExecutionContext*>(context);
    if (execution == nullptr || execution->vm == nullptr || operation == nullptr || arm == nullptr ||
        result == nullptr || arm->is_else) {
        return false;
    }
    if (arm->condition_operation_id != 0) {
        VjWorkflowArgumentSpec value{};
        if (execution->runtime == nullptr ||
            !vj_workflow_runtime_operation_result(
                execution->runtime, arm->condition_operation_id, &value) ||
            value.kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN) {
            record_failed_operation(execution, operation->id);
            return false;
        }
        *result = value.boolean_value;
        return true;
    }
    if (arm->binding == nullptr || arm->binding_length == 0) return false;
    const std::string condition_name(arm->binding, arm->binding_length);
    VjValue value{};
    execution->result = vj_vm_call(execution->vm, condition_name.c_str(), nullptr, 0, &value);
    if ((execution->result != VJ_RESULT_OK && execution->result != VJ_RESULT_HALTED) ||
        !vj_is_bool(value)) {
        record_failed_operation(execution, operation->id);
        return false;
    }
    *result = vj_as_bool(value);
    return true;
}

bool request_vm_cancel(void* raw_context,
                       const VjWorkflowOperationSpec* operation,
                       const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    if (context == nullptr || operation == nullptr || operation->binding == nullptr ||
        operation->binding_length == 0) return false;
    if (context->host_callbacks != nullptr && context->host_callbacks->request_cancel != nullptr) {
        return context->host_callbacks->request_cancel(
            context->host_callbacks->context, operation, execution_context);
    }
    return true;
}

bool request_vm_child_cancel(void* raw_context,
                             const VjWorkflowOperationSpec* operation,
                             [[maybe_unused]] uint32_t child_index,
                             [[maybe_unused]] const VjWorkflowExecutionContext* execution_context) {
    const auto* context = static_cast<const VmExecutionContext*>(raw_context);
    return context != nullptr && context->vm != nullptr && operation != nullptr &&
           (operation->kind == VJ_WORKFLOW_OPERATION_RACE ||
            operation->kind == VJ_WORKFLOW_OPERATION_JOIN);
}

bool register_vm_wait(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->register_wait != nullptr &&
           context->host_callbacks->register_wait(context->host_callbacks->context, operation,
                                                  execution_context);
}

bool register_vm_event(void* raw_context, const VjWorkflowOperationSpec* operation,
                       const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->register_event != nullptr &&
           context->host_callbacks->register_event(context->host_callbacks->context, operation,
                                                   execution_context);
}

void cancel_vm_wait(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    if (context != nullptr && context->host_callbacks != nullptr &&
        context->host_callbacks->cancel_wait != nullptr) {
        context->host_callbacks->cancel_wait(context->host_callbacks->context, operation_id);
    }
}

void cancel_vm_event(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    if (context != nullptr && context->host_callbacks != nullptr &&
        context->host_callbacks->cancel_event != nullptr) {
        context->host_callbacks->cancel_event(context->host_callbacks->context, operation_id);
    }
}

bool register_vm_event_with_suspension(void* raw_context,
                                       const VjWorkflowOperationSpec* operation,
                                       const VjWorkflowExecutionContext* execution_context,
                                       uint64_t suspension_id) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->register_event_with_suspension != nullptr &&
           context->host_callbacks->register_event_with_suspension(
               context->host_callbacks->context, operation, execution_context, suspension_id);
}

bool register_vm_timeout(void* raw_context, const VjWorkflowOperationSpec* operation,
                         const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->register_timeout != nullptr &&
           context->host_callbacks->register_timeout(context->host_callbacks->context, operation,
                                                     execution_context);
}

void cancel_vm_timeout(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    if (context != nullptr && context->host_callbacks != nullptr &&
        context->host_callbacks->cancel_timeout != nullptr) {
        context->host_callbacks->cancel_timeout(context->host_callbacks->context, operation_id);
    }
}

bool register_vm_timer(void* raw_context, const VjWorkflowOperationSpec* operation,
                       const VjWorkflowExecutionContext* execution_context,
                       uint64_t suspension_id) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->register_timer != nullptr &&
           context->host_callbacks->register_timer(context->host_callbacks->context, operation,
                                                   execution_context, suspension_id);
}

void cancel_vm_timer(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    if (context != nullptr && context->host_callbacks != nullptr &&
        context->host_callbacks->cancel_timer != nullptr) {
        context->host_callbacks->cancel_timer(context->host_callbacks->context, operation_id);
    }
}

bool schedule_vm_retry(void* raw_context, const VjWorkflowOperationSpec* operation,
                       const VjWorkflowExecutionContext* execution_context,
                       uint64_t failed_attempt) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->schedule_retry != nullptr &&
           context->host_callbacks->schedule_retry(context->host_callbacks->context, operation,
                                                   execution_context, failed_attempt);
}

bool enumerate_vm_for_each(void* raw_context, const VjWorkflowOperationSpec* operation,
                           uint64_t* item_count) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->enumerate_for_each != nullptr &&
           context->host_callbacks->enumerate_for_each(context->host_callbacks->context, operation,
                                                       item_count);
}

bool emit_vm_data(void* raw_context, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext* execution_context,
                  VjWorkflowOutputSink* sink) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    auto fail = [&]() {
        if (context != nullptr && operation != nullptr) {
            record_failed_operation(context, operation->id);
        }
        return false;
    };
    if (context == nullptr || operation == nullptr || operation->binding == nullptr ||
        operation->binding_length == 0 || operation->argument_count != 1 ||
        operation->arguments == nullptr || context->host_callbacks == nullptr || sink == nullptr) return fail();
    VjWorkflowArgumentSpec value = operation->arguments[0];
    std::string member_storage;
    if (value.kind == VJ_WORKFLOW_ARGUMENT_INPUT) {
        const bool resolved = context->host_callbacks->resolve_input != nullptr &&
            context->host_callbacks->resolve_input(
                context->host_callbacks->context, value.string_value, value.string_length,
                value.input_type_name, value.input_type_name_length, &value);
        const bool matched = resolved && vj_workflow_argument_matches_input_type(
                context->workflow, &value,
                operation->arguments[0].canonical_input_type_name != nullptr
                    ? operation->arguments[0].canonical_input_type_name
                    : operation->arguments[0].input_type_name,
                operation->arguments[0].canonical_input_type_name != nullptr
                    ? operation->arguments[0].canonical_input_type_name_length
                    : operation->arguments[0].input_type_name_length);
        if (!matched) return fail();
    } else if (value.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT) {
        if (!vj_workflow_materialize_member_input(
                context->host_callbacks, value, &value, &member_storage) ||
            !vj_workflow_argument_matches_input_type(
                context->workflow, &value, operation->arguments[0].member_type_name,
                operation->arguments[0].member_type_name_length)) return fail();
    } else if (value.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT) {
        const VjWorkflowArgumentSpec source = value;
        if (!vj_workflow_materialize_dynamic_member_input(
                context->host_callbacks, source, &value, &member_storage) ||
            !vj_workflow_argument_matches_input_type(
                context->workflow, &value, source.member_type_name,
                source.member_type_name_length)) {
            return fail();
        }
    } else if (value.kind == VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM) {
        if (execution_context == nullptr || !execution_context->has_iteration ||
            context->host_callbacks->resolve_for_each_item == nullptr ||
            !context->host_callbacks->resolve_for_each_item(
                context->host_callbacks->context, operation, execution_context->iteration_index,
                &value)) return fail();
    } else if (value.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT) {
        if (context->runtime == nullptr ||
            !vj_workflow_runtime_operation_result(
                context->runtime,
                static_cast<VjWorkflowOperationId>(value.integer_value), &value)) return fail();
    } else if (value.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT) {
        const VjWorkflowArgumentSpec source = value;
        if (context->runtime == nullptr ||
            !vj_workflow_materialize_member_result(
                context->runtime, source, &value, &member_storage)) return fail();
    } else if (value.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
        if (context->runtime == nullptr || context->host_callbacks == nullptr ||
            !vj_workflow_materialize_dynamic_member_result(
                context->runtime, context->host_callbacks, value, &value, &member_storage)) {
            return fail();
        }
    }
    if (operation->arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
        value.canonical_input_type_name != nullptr &&
        !vj_workflow_argument_matches_input_type(
            context->workflow, &value, value.canonical_input_type_name,
            value.canonical_input_type_name_length)) return fail();
    if (value.kind != VJ_WORKFLOW_ARGUMENT_INTEGER &&
        value.kind != VJ_WORKFLOW_ARGUMENT_FLOAT &&
        value.kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN &&
        value.kind != VJ_WORKFLOW_ARGUMENT_STRING &&
        value.kind != VJ_WORKFLOW_ARGUMENT_JSON &&
        value.kind != VJ_WORKFLOW_ARGUMENT_NULL) return fail();
    if (value.kind == VJ_WORKFLOW_ARGUMENT_JSON && !vm_json_argument_valid(value)) return fail();
    return sink(context->host_callbacks->context, operation->binding, operation->binding_length, &value);
}

bool emit_vm_output(void* raw_context, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    return emit_vm_data(raw_context, operation, execution_context,
                        context != nullptr && context->host_callbacks != nullptr
                            ? context->host_callbacks->emit_output : nullptr);
}

bool emit_vm_publish(void* raw_context, const VjWorkflowOperationSpec* operation,
                     const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    return emit_vm_data(raw_context, operation, execution_context,
                        context != nullptr && context->host_callbacks != nullptr
                            ? context->host_callbacks->emit_publish : nullptr);
}

bool emit_vm_artifact(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    return emit_vm_data(raw_context, operation, execution_context,
                        context != nullptr && context->host_callbacks != nullptr
                            ? context->host_callbacks->emit_artifact : nullptr);
}

bool resolve_vm_for_each_item(void* raw_context, const VjWorkflowOperationSpec* operation,
                              uint64_t iteration_index, VjWorkflowArgumentSpec* out_item) {
    auto* context = static_cast<VmExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->resolve_for_each_item != nullptr &&
           context->host_callbacks->resolve_for_each_item(context->host_callbacks->context, operation,
                                                          iteration_index, out_item);
}

} // namespace

struct VjWorkflowVmInstance {
    VmExecutionContext context;
    VjWorkflowRuntime* runtime;
};

static VjWorkflowVmExecutionResult vm_instance_result(const VjWorkflowVmInstance* instance) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return VjWorkflowVmExecutionResult{VJ_WORKFLOW_RUNTIME_FAILED, VJ_RESULT_RUNTIME_ERROR,
                                           VJ_WORKFLOW_INVALID_ID};
    }
    VjWorkflowOperationId failed_operation_id = VJ_WORKFLOW_INVALID_ID;
    {
        std::lock_guard<std::mutex> const lock(instance->context.failure_mutex);
        failed_operation_id = instance->context.failed_operation_id;
    }
    return VjWorkflowVmExecutionResult{vj_workflow_runtime_status(instance->runtime),
                                       instance->context.result,
                                       failed_operation_id};
}

VjWorkflowVmInstance* vj_workflow_vm_instance_create(
    VjVM* vm, const VjWorkflowIr* workflow, [[maybe_unused]] uint64_t flags,
    const VjWorkflowHostCallbacks* host_callbacks) {
    if (vm == nullptr || workflow == nullptr) return nullptr;
    if (vm == nullptr || workflow == nullptr) {
        return nullptr;
    }
    auto* instance = new (std::nothrow) VjWorkflowVmInstance{
        VmExecutionContext{vm, workflow, nullptr, VJ_RESULT_OK, VJ_WORKFLOW_INVALID_ID,
                           host_callbacks, {}, {}, {}}, nullptr};
    if (instance == nullptr) {
        return nullptr;
    }
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_vm_task;
    callbacks.resolve_failure_type = resolve_vm_failure_type;
    callbacks.execute_task_with_result = execute_vm_task_with_result;
    callbacks.execute_reducer = execute_vm_reducer;
    callbacks.evaluate_condition = evaluate_vm_condition;
    callbacks.evaluate_choice_arm = evaluate_vm_choice_arm;
    callbacks.request_cancel = request_vm_cancel;
    callbacks.request_race_child_cancel = request_vm_child_cancel;
    callbacks.request_join_child_cancel = request_vm_child_cancel;
    callbacks.register_wait = register_vm_wait;
    callbacks.register_event = register_vm_event;
    callbacks.register_event_with_suspension = register_vm_event_with_suspension;
    callbacks.cancel_wait = cancel_vm_wait;
    callbacks.cancel_event = cancel_vm_event;
    callbacks.register_timeout = register_vm_timeout;
    callbacks.cancel_timeout = cancel_vm_timeout;
    callbacks.register_timer = register_vm_timer;
    callbacks.cancel_timer = cancel_vm_timer;
    callbacks.register_timer = register_vm_timer;
    callbacks.cancel_timer = cancel_vm_timer;
    callbacks.schedule_retry = host_callbacks != nullptr && host_callbacks->schedule_retry != nullptr
        ? schedule_vm_retry : nullptr;
    callbacks.durable_retry = host_callbacks != nullptr && host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = host_callbacks != nullptr ? host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = host_callbacks != nullptr &&
                                 host_callbacks->claim_idempotency != nullptr
        ? claim_vm_idempotency : nullptr;
    callbacks.record_idempotency_result = host_callbacks != nullptr &&
                                          host_callbacks->record_idempotency_result != nullptr
        ? record_vm_idempotency_result : nullptr;
    callbacks.load_idempotency_result = host_callbacks != nullptr &&
                                        host_callbacks->load_idempotency_result != nullptr
        ? load_vm_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_vm_for_each;
    callbacks.resolve_for_each_item = resolve_vm_for_each_item;
    callbacks.emit_output = emit_vm_output;
    callbacks.emit_publish = emit_vm_publish;
    callbacks.emit_artifact = emit_vm_artifact;
    // VjVM owns one mutable stack and process-global heap state, so concurrent
    // vj_vm_call invocations are invalid. The bytecode adapter is deliberately
    // one execution lane; the structured runtime still preserves parallel
    // fork/join ordering, while native and worker executors provide parallel
    // task execution with isolated execution contexts.
    callbacks.max_worker_count = 1;
    callbacks.context = &instance->context;
    instance->runtime = vj_workflow_runtime_create(workflow, &callbacks);
    if (instance->runtime == nullptr) {
        delete instance;
        return nullptr;
    }
    instance->context.runtime = instance->runtime;
    return instance;
}

void vj_workflow_vm_instance_destroy(VjWorkflowVmInstance* instance) {
    if (instance == nullptr) {
        return;
    }
    vj_workflow_runtime_destroy(instance->runtime);
    delete instance;
}

VjWorkflowVmExecutionResult vj_workflow_vm_instance_start(
    VjWorkflowVmInstance* instance) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return vm_instance_result(nullptr);
    }
    (void)vj_workflow_runtime_run(instance->runtime);
    return vm_instance_result(instance);
}

VjWorkflowVmExecutionResult vj_workflow_vm_instance_resume_suspension(
    VjWorkflowVmInstance* instance, uint64_t suspension_id) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return vm_instance_result(nullptr);
    }
    (void)vj_workflow_runtime_resume_suspension(instance->runtime, suspension_id);
    return vm_instance_result(instance);
}

VjWorkflowVmExecutionResult vj_workflow_vm_instance_expire_timeout(
    VjWorkflowVmInstance* instance, VjWorkflowOperationId operation_id) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return vm_instance_result(nullptr);
    }
    (void)vj_workflow_runtime_expire_timeout(instance->runtime, operation_id);
    return vm_instance_result(instance);
}

VjWorkflowVmExecutionResult vj_workflow_vm_instance_resume_retry(
    VjWorkflowVmInstance* instance, VjWorkflowOperationId operation_id) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return vm_instance_result(nullptr);
    }
    (void)vj_workflow_runtime_resume_retry(instance->runtime, operation_id);
    return vm_instance_result(instance);
}

VjWorkflowVmExecutionResult vj_workflow_vm_instance_cancel(
    VjWorkflowVmInstance* instance) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return vm_instance_result(nullptr);
    }
    (void)vj_workflow_runtime_cancel(instance->runtime);
    return vm_instance_result(instance);
}

VjWorkflowRetrySnapshot* vj_workflow_vm_instance_snapshot_retry(
    const VjWorkflowVmInstance* instance) {
    return instance == nullptr ? nullptr : vj_workflow_runtime_snapshot_retry(instance->runtime);
}

bool vj_workflow_vm_instance_restore_retry(
    VjWorkflowVmInstance* instance, const VjWorkflowRetrySnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_vm_task;
    callbacks.resolve_failure_type = resolve_vm_failure_type;
    callbacks.execute_task_with_result = execute_vm_task_with_result;
    callbacks.execute_reducer = execute_vm_reducer;
    callbacks.evaluate_condition = evaluate_vm_condition;
    callbacks.evaluate_choice_arm = evaluate_vm_choice_arm;
    callbacks.request_cancel = request_vm_cancel;
    callbacks.request_race_child_cancel = request_vm_child_cancel;
    callbacks.request_join_child_cancel = request_vm_child_cancel;
    callbacks.register_wait = register_vm_wait;
    callbacks.register_event = register_vm_event;
    callbacks.register_event_with_suspension = register_vm_event_with_suspension;
    callbacks.cancel_wait = cancel_vm_wait;
    callbacks.cancel_event = cancel_vm_event;
    callbacks.register_timeout = register_vm_timeout;
    callbacks.cancel_timeout = cancel_vm_timeout;
    callbacks.register_timer = register_vm_timer;
    callbacks.cancel_timer = cancel_vm_timer;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_vm_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                             instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                  instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_vm_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_vm_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_vm_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_vm_for_each;
    callbacks.resolve_for_each_item = resolve_vm_for_each_item;
    callbacks.emit_output = emit_vm_output;
    callbacks.emit_publish = emit_vm_publish;
    callbacks.emit_artifact = emit_vm_artifact;
    callbacks.max_worker_count = 1;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_retry(
        instance->context.workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

VjWorkflowTrySnapshot* vj_workflow_vm_instance_snapshot_try(
    const VjWorkflowVmInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_try_suspension(instance->runtime);
}

bool vj_workflow_vm_instance_restore_try(
    VjWorkflowVmInstance* instance, const VjWorkflowTrySnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_vm_task;
    callbacks.resolve_failure_type = resolve_vm_failure_type;
    callbacks.execute_task_with_result = execute_vm_task_with_result;
    callbacks.execute_reducer = execute_vm_reducer;
    callbacks.evaluate_condition = evaluate_vm_condition;
    callbacks.evaluate_choice_arm = evaluate_vm_choice_arm;
    callbacks.request_cancel = request_vm_cancel;
    callbacks.request_race_child_cancel = request_vm_child_cancel;
    callbacks.request_join_child_cancel = request_vm_child_cancel;
    callbacks.register_wait = register_vm_wait;
    callbacks.register_event = register_vm_event;
    callbacks.register_event_with_suspension = register_vm_event_with_suspension;
    callbacks.cancel_wait = cancel_vm_wait;
    callbacks.cancel_event = cancel_vm_event;
    callbacks.register_timeout = register_vm_timeout;
    callbacks.cancel_timeout = cancel_vm_timeout;
    callbacks.register_timer = register_vm_timer;
    callbacks.cancel_timer = cancel_vm_timer;
    callbacks.enumerate_for_each = enumerate_vm_for_each;
    callbacks.resolve_for_each_item = resolve_vm_for_each_item;
    callbacks.emit_output = emit_vm_output;
    callbacks.emit_publish = emit_vm_publish;
    callbacks.emit_artifact = emit_vm_artifact;
    callbacks.max_worker_count = 1;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_try_suspension(
        instance->context.workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

VjWorkflowForEachSnapshot* vj_workflow_vm_instance_snapshot_for_each(
    const VjWorkflowVmInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_for_each_suspension(instance->runtime);
}

VjWorkflowParallelSnapshot* vj_workflow_vm_instance_snapshot_parallel(
    const VjWorkflowVmInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_parallel_suspension(instance->runtime);
}

bool vj_workflow_vm_instance_restore_parallel(
    VjWorkflowVmInstance* instance, const VjWorkflowParallelSnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_vm_task;
    callbacks.resolve_failure_type = resolve_vm_failure_type;
    callbacks.execute_task_with_result = execute_vm_task_with_result;
    callbacks.execute_reducer = execute_vm_reducer;
    callbacks.evaluate_condition = evaluate_vm_condition;
    callbacks.evaluate_choice_arm = evaluate_vm_choice_arm;
    callbacks.request_cancel = request_vm_cancel;
    callbacks.request_race_child_cancel = request_vm_child_cancel;
    callbacks.request_join_child_cancel = request_vm_child_cancel;
    callbacks.register_wait = register_vm_wait;
    callbacks.register_event = register_vm_event;
    callbacks.register_event_with_suspension = register_vm_event_with_suspension;
    callbacks.cancel_wait = cancel_vm_wait;
    callbacks.cancel_event = cancel_vm_event;
    callbacks.register_timeout = register_vm_timeout;
    callbacks.cancel_timeout = cancel_vm_timeout;
    callbacks.register_timer = register_vm_timer;
    callbacks.cancel_timer = cancel_vm_timer;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_vm_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                             instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                 instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_vm_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_vm_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_vm_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_vm_for_each;
    callbacks.resolve_for_each_item = resolve_vm_for_each_item;
    callbacks.emit_output = emit_vm_output;
    callbacks.emit_publish = emit_vm_publish;
    callbacks.emit_artifact = emit_vm_artifact;
    callbacks.max_worker_count = 1;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_parallel_suspension(
        instance->context.workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

bool vj_workflow_vm_instance_restore_for_each(
    VjWorkflowVmInstance* instance, const VjWorkflowForEachSnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_vm_task;
    callbacks.resolve_failure_type = resolve_vm_failure_type;
    callbacks.execute_task_with_result = execute_vm_task_with_result;
    callbacks.execute_reducer = execute_vm_reducer;
    callbacks.evaluate_condition = evaluate_vm_condition;
    callbacks.evaluate_choice_arm = evaluate_vm_choice_arm;
    callbacks.request_cancel = request_vm_cancel;
    callbacks.request_race_child_cancel = request_vm_child_cancel;
    callbacks.request_join_child_cancel = request_vm_child_cancel;
    callbacks.register_wait = register_vm_wait;
    callbacks.register_event = register_vm_event;
    callbacks.register_event_with_suspension = register_vm_event_with_suspension;
    callbacks.cancel_wait = cancel_vm_wait;
    callbacks.cancel_event = cancel_vm_event;
    callbacks.register_timeout = register_vm_timeout;
    callbacks.cancel_timeout = cancel_vm_timeout;
    callbacks.register_timer = register_vm_timer;
    callbacks.cancel_timer = cancel_vm_timer;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_vm_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                             instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                  instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_vm_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_vm_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_vm_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_vm_for_each;
    callbacks.resolve_for_each_item = resolve_vm_for_each_item;
    callbacks.emit_output = emit_vm_output;
    callbacks.emit_publish = emit_vm_publish;
    callbacks.emit_artifact = emit_vm_artifact;
    callbacks.max_worker_count = 1;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_for_each_suspension(
        instance->context.workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

VjWorkflowMapReduceSnapshot* vj_workflow_vm_instance_snapshot_map_reduce(
    const VjWorkflowVmInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_map_reduce_suspension(instance->runtime);
}

bool vj_workflow_vm_instance_request_map_checkpoint(
    VjWorkflowVmInstance* instance) {
    return instance != nullptr && instance->runtime != nullptr &&
           vj_workflow_runtime_request_map_checkpoint(instance->runtime);
}

bool vj_workflow_vm_instance_restore_map_reduce(
    VjWorkflowVmInstance* instance, const VjWorkflowMapReduceSnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_vm_task;
    callbacks.resolve_failure_type = resolve_vm_failure_type;
    callbacks.execute_task_with_result = execute_vm_task_with_result;
    callbacks.execute_reducer = execute_vm_reducer;
    callbacks.evaluate_condition = evaluate_vm_condition;
    callbacks.evaluate_choice_arm = evaluate_vm_choice_arm;
    callbacks.request_cancel = request_vm_cancel;
    callbacks.request_race_child_cancel = request_vm_child_cancel;
    callbacks.request_join_child_cancel = request_vm_child_cancel;
    callbacks.register_wait = register_vm_wait;
    callbacks.register_event = register_vm_event;
    callbacks.register_event_with_suspension = register_vm_event_with_suspension;
    callbacks.cancel_wait = cancel_vm_wait;
    callbacks.cancel_event = cancel_vm_event;
    callbacks.register_timeout = register_vm_timeout;
    callbacks.cancel_timeout = cancel_vm_timeout;
    callbacks.register_timer = register_vm_timer;
    callbacks.cancel_timer = cancel_vm_timer;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_vm_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                             instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                  instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_vm_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_vm_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_vm_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_vm_for_each;
    callbacks.resolve_for_each_item = resolve_vm_for_each_item;
    callbacks.emit_output = emit_vm_output;
    callbacks.emit_publish = emit_vm_publish;
    callbacks.emit_artifact = emit_vm_artifact;
    callbacks.max_worker_count = 1;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_map_reduce_suspension(
        instance->context.workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

VjWorkflowCompensationSnapshot*
vj_workflow_vm_instance_snapshot_compensation(
    const VjWorkflowVmInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_compensation(instance->runtime);
}

bool vj_workflow_vm_instance_restore_compensation(
    VjWorkflowVmInstance* instance, const VjWorkflowCompensationSnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_vm_task;
    callbacks.resolve_failure_type = resolve_vm_failure_type;
    callbacks.execute_task_with_result = execute_vm_task_with_result;
    callbacks.execute_reducer = execute_vm_reducer;
    callbacks.evaluate_condition = evaluate_vm_condition;
    callbacks.evaluate_choice_arm = evaluate_vm_choice_arm;
    callbacks.request_cancel = request_vm_cancel;
    callbacks.request_race_child_cancel = request_vm_child_cancel;
    callbacks.request_join_child_cancel = request_vm_child_cancel;
    callbacks.register_wait = register_vm_wait;
    callbacks.register_event = register_vm_event;
    callbacks.register_event_with_suspension = register_vm_event_with_suspension;
    callbacks.cancel_wait = cancel_vm_wait;
    callbacks.cancel_event = cancel_vm_event;
    callbacks.register_timeout = register_vm_timeout;
    callbacks.cancel_timeout = cancel_vm_timeout;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_vm_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                             instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                  instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_vm_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_vm_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_vm_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_vm_for_each;
    callbacks.resolve_for_each_item = resolve_vm_for_each_item;
    callbacks.emit_output = emit_vm_output;
    callbacks.emit_publish = emit_vm_publish;
    callbacks.emit_artifact = emit_vm_artifact;
    callbacks.max_worker_count = 1;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_compensation(
        instance->context.workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

bool vj_workflow_vm_instance_pending_suspension(
    const VjWorkflowVmInstance* instance, VjWorkflowPendingSuspension* out_suspension) {
    return instance != nullptr && instance->runtime != nullptr &&
           vj_workflow_runtime_pending_suspension(instance->runtime, out_suspension);
}

size_t vj_workflow_vm_instance_map_result_count(
    const VjWorkflowVmInstance* instance, VjWorkflowOperationId operation_id) {
    return instance == nullptr || instance->runtime == nullptr
        ? 0
        : vj_workflow_runtime_map_result_count(instance->runtime, operation_id);
}

bool vj_workflow_vm_instance_map_result_at(
    const VjWorkflowVmInstance* instance, VjWorkflowOperationId operation_id, size_t index,
    VjWorkflowArgumentSpec* out_result) {
    return instance != nullptr && instance->runtime != nullptr &&
        vj_workflow_runtime_map_result_at(instance->runtime, operation_id, index, out_result);
}

bool vj_workflow_vm_instance_reduce_result(
    const VjWorkflowVmInstance* instance, VjWorkflowOperationId operation_id,
    VjWorkflowArgumentSpec* out_result) {
    return instance != nullptr && instance->runtime != nullptr &&
        vj_workflow_runtime_reduce_result(instance->runtime, operation_id, out_result);
}

VjWorkflowVmExecutionResult vj_workflow_vm_execute(
    VjVM* vm, const VjWorkflowIr* workflow, uint64_t max_worker_count) {
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(
        vm, workflow, max_worker_count, nullptr);
    if (instance == nullptr) {
        return VjWorkflowVmExecutionResult{VJ_WORKFLOW_RUNTIME_FAILED, VJ_RESULT_RUNTIME_ERROR,
                                           VJ_WORKFLOW_INVALID_ID};
    }
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    vj_workflow_vm_instance_destroy(instance);
    return result;
}
