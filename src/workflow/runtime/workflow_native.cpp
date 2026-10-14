#include "vj/workflow_native.hpp"

#include <cstdint>
#include <cstring>
#include <mutex>
#include <new>
#include <vector>
#include "vj/json.hpp"
#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "workflow_argument_validation.hpp"

namespace {

struct NativeExecutionContext {
    const VjWorkflowNativeProgram* program;
    const VjWorkflowIr* workflow;
    VjWorkflowRuntime* runtime;
    VjWorkflowOperationId failed_operation_id;
    const VjWorkflowHostCallbacks* host_callbacks;
    uint64_t max_worker_count;
    mutable std::mutex failure_mutex;
};

void record_failed_operation(NativeExecutionContext* context,
                             VjWorkflowOperationId operation_id) {
    if (context == nullptr || operation_id == VJ_WORKFLOW_INVALID_ID) return;
    std::lock_guard<std::mutex> const lock(context->failure_mutex);
    if (context->failed_operation_id == VJ_WORKFLOW_INVALID_ID ||
        operation_id < context->failed_operation_id) {
        context->failed_operation_id = operation_id;
    }
}

bool resolve_native_failure_type(void* /*raw_context*/,
                                const VjWorkflowOperationSpec* /*operation*/,
                                const VjWorkflowExecutionContext* /*execution_context*/,
                                const char** out_type_name, size_t* out_type_name_length) {
    if (out_type_name == nullptr || out_type_name_length == nullptr) return false;
    *out_type_name = "RuntimeError";
    *out_type_name_length = sizeof("RuntimeError") - 1;
    return true;
}

const VjWorkflowNativeActivitySpec* find_activity_spec(
    const VjWorkflowNativeProgram* program, VjWorkflowOperationId operation_id) {
    if (program == nullptr) return nullptr;
    const VjWorkflowNativeActivitySpec* found = nullptr;
    for (size_t index = 0; index < program->activity_spec_count; ++index) {
        const VjWorkflowNativeActivitySpec& candidate = program->activity_specs[index];
        if (candidate.operation_id != operation_id) continue;
        if (found != nullptr) return nullptr;
        found = &candidate;
    }
    return found;
}

bool materialize_native_activity_arguments(
    NativeExecutionContext* context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context,
    const VjWorkflowActivitySpec& activity,
    std::vector<VjWorkflowArgumentSpec>* materialized,
    std::vector<std::string>* member_strings) {
    if (context == nullptr || operation == nullptr || materialized == nullptr ||
        activity.parameter_count != operation->argument_count ||
        (operation->argument_count != 0 && operation->arguments == nullptr)) return false;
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
                context->host_callbacks == nullptr ||
                context->host_callbacks->resolve_for_each_item == nullptr ||
                !context->host_callbacks->resolve_for_each_item(
                    context->host_callbacks->context, operation,
                    execution_context->iteration_index, &value)) return false;
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_INPUT) {
            if (context->host_callbacks == nullptr ||
                context->host_callbacks->resolve_input == nullptr ||
                !context->host_callbacks->resolve_input(
                    context->host_callbacks->context, source.string_value,
                    source.string_length, source.input_type_name,
                    source.input_type_name_length, &value)) return false;
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT) {
            if (member_strings == nullptr || member_strings->size() != operation->argument_count ||
                !vj_workflow_materialize_member_input(
                    context->host_callbacks, source, &value, &(*member_strings)[index])) {
                return false;
            }
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT) {
            if (member_strings == nullptr || member_strings->size() != operation->argument_count ||
                !vj_workflow_materialize_dynamic_member_input(
                    context->host_callbacks, source, &value, &(*member_strings)[index])) {
                return false;
            }
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
            if (member_strings == nullptr || member_strings->size() != operation->argument_count ||
                context->runtime == nullptr ||
                !vj_workflow_materialize_dynamic_member_result(
                    context->runtime, context->host_callbacks, source, &value,
                    &(*member_strings)[index])) {
                return false;
            }
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT) {
            if (member_strings == nullptr || member_strings->size() != operation->argument_count ||
                context->runtime == nullptr ||
                !vj_workflow_materialize_member_result(
                    context->runtime, source, &value, &(*member_strings)[index])) {
                return false;
            }
        } else if (source.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT) {
            if (context->runtime == nullptr ||
                !vj_workflow_runtime_operation_result(
                    context->runtime,
                    static_cast<VjWorkflowOperationId>(source.integer_value), &value)) return false;
        }
        if (!vj_workflow_argument_matches_input_type(
                context->workflow, &value, activity.canonical_parameter_type_names[index],
                activity.canonical_parameter_type_name_lengths[index])) return false;
    }
    return true;
}

bool native_json_argument_valid(const VjWorkflowArgumentSpec& value) {
    if (value.kind != VJ_WORKFLOW_ARGUMENT_JSON) return true;
    if (value.string_value == nullptr) return false;
    VjJsonResult parsed = vj_json_parse_n(value.string_value, value.string_length);
    const bool valid = parsed.value != nullptr;
    vj_json_result_free(&parsed);
    return valid;
}

const VjWorkflowNativeOperation* find_operation(const VjWorkflowNativeProgram* program,
                                                VjWorkflowOperationId id) {
    if (program == nullptr) {
        return nullptr;
    }
    for (size_t index = 0; index < program->operation_count; ++index) {
        if (program->operations[index].id == id) {
            return &program->operations[index];
        }
    }
    return nullptr;
}

bool same_binding(const VjWorkflowNativeOperation& native_operation,
                  const VjWorkflowOperationSpec& operation) {
    const bool binding_match = native_operation.binding_length == operation.binding_length &&
        ((native_operation.binding == nullptr) == (operation.binding == nullptr)) &&
        (operation.binding_length == 0 ||
         (native_operation.binding != nullptr && operation.binding != nullptr &&
          std::memcmp(native_operation.binding, operation.binding, operation.binding_length) == 0));
    const bool arguments_match = native_operation.argument_count == operation.argument_count &&
        (native_operation.argument_count == 0 ||
         (native_operation.arguments != nullptr && operation.arguments != nullptr));
    if (native_operation.id != operation.id || native_operation.kind != operation.kind ||
        !binding_match || !arguments_match) {
        return false;
    }
    for (size_t index = 0; index < operation.argument_count; ++index) {
        const VjWorkflowArgumentSpec& left = native_operation.arguments[index];
        const VjWorkflowArgumentSpec& right = operation.arguments[index];
        const bool string_match = left.string_length == right.string_length &&
            (left.string_length == 0 ||
             (left.string_value != nullptr && right.string_value != nullptr &&
              std::memcmp(left.string_value, right.string_value, left.string_length) == 0));
        const char* left_canonical = left.canonical_input_type_name != nullptr
            ? left.canonical_input_type_name : left.input_type_name;
        const size_t left_canonical_length = left.canonical_input_type_name != nullptr
            ? left.canonical_input_type_name_length : left.input_type_name_length;
        const char* right_canonical = right.canonical_input_type_name != nullptr
            ? right.canonical_input_type_name : right.input_type_name;
        const size_t right_canonical_length = right.canonical_input_type_name != nullptr
            ? right.canonical_input_type_name_length : right.input_type_name_length;
        const bool input_type_match = left_canonical_length == right_canonical_length &&
            (left_canonical_length == 0 ||
             (left_canonical != nullptr && right_canonical != nullptr &&
              std::memcmp(left_canonical, right_canonical, left_canonical_length) == 0));
        if (left.kind != right.kind || left.integer_value != right.integer_value ||
            left.float_value != right.float_value || left.boolean_value != right.boolean_value ||
            !string_match || !input_type_match) {
            return false;
        }
    }
    return true;
}

bool execute_native_task(void* raw_context, const VjWorkflowOperationSpec* operation,
                         const VjWorkflowExecutionContext* execution_context) {
    // Open-object projections may use a static member path without a dynamic
    // selector; the shared materializer owns that distinction.
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    VjWorkflowActivitySpec activity{};
    if (context != nullptr && context->workflow != nullptr && operation != nullptr &&
        vj_workflow_ir_get_activity_spec(context->workflow, operation->id, &activity) ==
            VJ_WORKFLOW_IR_OK && activity.host_bound) {
        std::vector<VjWorkflowArgumentSpec> materialized;
        std::vector<std::string> member_strings(operation->argument_count);
        if (context->host_callbacks == nullptr ||
            context->host_callbacks->execute_activity == nullptr ||
            !materialize_native_activity_arguments(context, operation, execution_context,
                                                   activity, &materialized, &member_strings) ||
            !context->host_callbacks->execute_activity(
                context->host_callbacks->context, operation, &activity,
                materialized.empty() ? nullptr : materialized.data(),
                materialized.size(), nullptr)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        return true;
    }
    const VjWorkflowNativeOperation* native_operation =
        context && operation ? find_operation(context->program, operation->id) : nullptr;
    if (native_operation != nullptr && !same_binding(*native_operation, *operation)) {
        native_operation = nullptr;
    }
    if (native_operation == nullptr ||
        (operation->argument_count != 0 && native_operation->task_with_inputs == nullptr) ||
        (operation->argument_count == 0 && native_operation->task == nullptr &&
         native_operation->task_with_inputs == nullptr)) {
        if (context && operation) {
            record_failed_operation(context, operation->id);
        }
        return false;
    }
    std::vector<VjWorkflowArgumentSpec> materialized_arguments;
    std::vector<std::string> member_strings(operation->argument_count);
    const VjWorkflowArgumentSpec* arguments = operation->arguments;
    for (size_t index = 0; index < operation->argument_count; ++index) {
        const VjWorkflowArgumentSpec& source = operation->arguments[index];
        const bool is_iteration = source.kind == VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM;
        const bool is_input = source.kind == VJ_WORKFLOW_ARGUMENT_INPUT;
        const bool is_member = source.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT;
        const bool is_dynamic_member_input =
            source.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT;
        const bool is_result = source.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        const bool is_dynamic_result =
            source.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT;
        if (!is_iteration && !is_input && !is_member && !is_dynamic_member_input &&
            !is_result && !is_dynamic_result) continue;
        if (is_iteration && (execution_context == nullptr || !execution_context->has_iteration ||
            context->host_callbacks == nullptr ||
            context->host_callbacks->resolve_for_each_item == nullptr)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (is_input && (context->host_callbacks == nullptr ||
                         context->host_callbacks->resolve_input == nullptr)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (is_member && (context->host_callbacks == nullptr ||
                          context->host_callbacks->resolve_input == nullptr)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (is_dynamic_member_input && (context->host_callbacks == nullptr ||
                                        context->host_callbacks->resolve_input == nullptr)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (is_result && context->runtime == nullptr) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (is_dynamic_result && (context->runtime == nullptr ||
                                  context->host_callbacks == nullptr ||
                                  context->host_callbacks->resolve_input == nullptr)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (materialized_arguments.empty()) {
            materialized_arguments.assign(operation->arguments,
                                          operation->arguments + operation->argument_count);
        }
        VjWorkflowArgumentSpec& item = materialized_arguments[index];
        const bool resolved = is_dynamic_member_input
            ? vj_workflow_materialize_dynamic_member_input(
                context->host_callbacks, source, &item, &member_strings[index])
            : is_member
            ? vj_workflow_materialize_member_input(
                context->host_callbacks, source, &item, &member_strings[index])
            : source.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT
            ? vj_workflow_materialize_member_result(
                context->runtime, source, &item, &member_strings[index])
            : source.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT
            ? vj_workflow_materialize_dynamic_member_result(
                context->runtime, context->host_callbacks, source, &item,
                &member_strings[index])
            : is_result
            ? vj_workflow_runtime_operation_result(
                context->runtime,
                static_cast<VjWorkflowOperationId>(source.integer_value), &item)
            : (is_iteration
                ? context->host_callbacks->resolve_for_each_item(
                    context->host_callbacks->context, operation,
                    execution_context->iteration_index, &item)
                : context->host_callbacks->resolve_input(
                    context->host_callbacks->context, source.string_value,
                    source.string_length, source.input_type_name,
                    source.input_type_name_length, &item));
        if (!resolved || item.kind == VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM ||
            item.kind == VJ_WORKFLOW_ARGUMENT_INPUT ||
            item.input_type_name != nullptr || item.input_type_name_length != 0 ||
            (item.string_length != 0 && item.string_value == nullptr) ||
            !native_json_argument_valid(item) ||
            (is_input && !vj_workflow_argument_matches_input_type(
                context->workflow, &item,
                source.canonical_input_type_name != nullptr
                    ? source.canonical_input_type_name : source.input_type_name,
                source.canonical_input_type_name != nullptr
                    ? source.canonical_input_type_name_length : source.input_type_name_length)) ||
            (is_member && !vj_workflow_argument_matches_input_type(
                context->workflow, &item, source.member_type_name,
                source.member_type_name_length)) ||
            (is_dynamic_member_input &&
             !vj_workflow_argument_matches_input_type(
                 context->workflow, &item, source.member_type_name,
                 source.member_type_name_length))) {
            record_failed_operation(context, operation->id);
            return false;
        }
        arguments = materialized_arguments.data();
    }
    if (native_operation->task_with_inputs != nullptr) {
        native_operation->task_with_inputs(arguments, operation->argument_count);
    } else {
        native_operation->task();
    }
    return true;
}

VjWorkflowRuntimeIdempotencyClaimResult claim_native_idempotency(
    void* raw_context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    if (context == nullptr || context->host_callbacks == nullptr ||
        context->host_callbacks->claim_idempotency == nullptr) {
        return VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_CLAIM_ERROR;
    }
    return context->host_callbacks->claim_idempotency(
        context->host_callbacks->context, operation, execution_context);
}

bool record_native_idempotency_result(
    void* raw_context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context,
    VjWorkflowRuntimeIdempotencyResultOutcome outcome,
    const VjWorkflowArgumentSpec* result) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    if (context == nullptr || context->host_callbacks == nullptr ||
        context->host_callbacks->record_idempotency_result == nullptr) return false;
    return context->host_callbacks->record_idempotency_result(
        context->host_callbacks->context, operation, execution_context, outcome, result);
}

bool load_native_idempotency_result(
    void* raw_context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context,
    VjWorkflowRuntimeIdempotencyResultOutcome* out_outcome,
    VjWorkflowArgumentSpec* out_result) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    if (context == nullptr || context->host_callbacks == nullptr ||
        context->host_callbacks->load_idempotency_result == nullptr) return false;
    return context->host_callbacks->load_idempotency_result(
        context->host_callbacks->context, operation, execution_context, out_outcome, out_result);
}

bool emit_native_data(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowExecutionContext* execution_context,
                      VjWorkflowOutputSink* sink) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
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
        if (context->host_callbacks->resolve_input == nullptr ||
            !context->host_callbacks->resolve_input(
                context->host_callbacks->context, value.string_value, value.string_length,
                value.input_type_name, value.input_type_name_length, &value)) return fail();
        if (!vj_workflow_argument_matches_input_type(
                context->workflow, &value,
                operation->arguments[0].canonical_input_type_name != nullptr
                    ? operation->arguments[0].canonical_input_type_name
                    : operation->arguments[0].input_type_name,
                operation->arguments[0].canonical_input_type_name != nullptr
                    ? operation->arguments[0].canonical_input_type_name_length
                    : operation->arguments[0].input_type_name_length)) return fail();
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
                source.member_type_name_length)) return fail();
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
                context->runtime, source, &value, &member_storage)) {
            return fail();
        }
    } else if (value.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
        if (context->runtime == nullptr ||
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
    if (!native_json_argument_valid(value)) return fail();
    return sink(context->host_callbacks->context, operation->binding,
                operation->binding_length, &value);
}

bool emit_native_output(void* raw_context, const VjWorkflowOperationSpec* operation,
                        const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    return emit_native_data(raw_context, operation, execution_context,
                            context != nullptr && context->host_callbacks != nullptr
                                ? context->host_callbacks->emit_output : nullptr);
}

bool emit_native_publish(void* raw_context, const VjWorkflowOperationSpec* operation,
                         const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    return emit_native_data(raw_context, operation, execution_context,
                            context != nullptr && context->host_callbacks != nullptr
                            ? context->host_callbacks->emit_publish : nullptr);
}

bool emit_native_artifact(void* raw_context, const VjWorkflowOperationSpec* operation,
                          const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    return emit_native_data(raw_context, operation, execution_context,
                            context != nullptr && context->host_callbacks != nullptr
                                ? context->host_callbacks->emit_artifact : nullptr);
}

bool execute_native_task_with_result(void* raw_context, const VjWorkflowOperationSpec* operation,
                                     const VjWorkflowExecutionContext* execution_context,
                                     VjWorkflowArgumentSpec* out_result) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    VjWorkflowActivitySpec activity{};
    if (context != nullptr && context->workflow != nullptr && operation != nullptr &&
        vj_workflow_ir_get_activity_spec(context->workflow, operation->id, &activity) ==
            VJ_WORKFLOW_IR_OK && activity.host_bound) {
        std::vector<VjWorkflowArgumentSpec> materialized;
        std::vector<std::string> member_strings(operation->argument_count);
        const bool returns_void = activity.result_type_name_length == 4 &&
            std::memcmp(activity.result_type_name, "void", 4) == 0;
        if (out_result == nullptr || returns_void || context->host_callbacks == nullptr ||
            context->host_callbacks->execute_activity == nullptr ||
            !materialize_native_activity_arguments(context, operation, execution_context,
                                                   activity, &materialized, &member_strings) ||
            !context->host_callbacks->execute_activity(
                context->host_callbacks->context, operation, &activity,
                materialized.empty() ? nullptr : materialized.data(),
                materialized.size(), out_result) ||
            !vj_workflow_argument_matches_input_type(
                context->workflow, out_result, activity.canonical_result_type_name,
                activity.canonical_result_type_name_length)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        return true;
    }
    const VjWorkflowNativeOperation* native_operation =
        context && operation ? find_operation(context->program, operation->id) : nullptr;
    if (native_operation != nullptr && !same_binding(*native_operation, *operation)) {
        native_operation = nullptr;
    }
    if (native_operation == nullptr || native_operation->task_with_result == nullptr ||
        out_result == nullptr) {
        if (context != nullptr && operation != nullptr) record_failed_operation(context, operation->id);
        return false;
    }
    std::vector<VjWorkflowArgumentSpec> materialized_arguments;
    std::vector<std::string> member_strings(operation->argument_count);
    const VjWorkflowArgumentSpec* arguments = operation->arguments;
    for (size_t index = 0; index < operation->argument_count; ++index) {
        const VjWorkflowArgumentSpec& source = operation->arguments[index];
        const bool is_iteration = source.kind == VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM;
        const bool is_input = source.kind == VJ_WORKFLOW_ARGUMENT_INPUT;
        const bool is_member = source.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT;
        const bool is_dynamic_member_input =
            source.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT;
        const bool is_member_result = source.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT;
        const bool is_dynamic_member_result =
            source.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT;
        const bool is_result = source.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        if (!is_iteration && !is_input && !is_member && !is_dynamic_member_input &&
            !is_member_result && !is_dynamic_member_result && !is_result) continue;
        if (is_iteration && (execution_context == nullptr || !execution_context->has_iteration ||
            context->host_callbacks == nullptr ||
            context->host_callbacks->resolve_for_each_item == nullptr)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (is_input && (context->host_callbacks == nullptr ||
                         context->host_callbacks->resolve_input == nullptr)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (is_member && (context->host_callbacks == nullptr ||
                          context->host_callbacks->resolve_input == nullptr)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (is_dynamic_member_input && (context->host_callbacks == nullptr ||
                                        context->host_callbacks->resolve_input == nullptr)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (is_result && context->runtime == nullptr) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (is_member_result && context->runtime == nullptr) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (is_dynamic_member_result && (context->runtime == nullptr ||
                                         context->host_callbacks == nullptr ||
                                         context->host_callbacks->resolve_input == nullptr)) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (materialized_arguments.empty()) {
            materialized_arguments.assign(operation->arguments,
                                          operation->arguments + operation->argument_count);
        }
        VjWorkflowArgumentSpec& item = materialized_arguments[index];
        const bool resolved = is_dynamic_member_input
            ? vj_workflow_materialize_dynamic_member_input(
                context->host_callbacks, source, &item, &member_strings[index])
            : is_member
            ? vj_workflow_materialize_member_input(
                context->host_callbacks, source, &item, &member_strings[index])
            : is_member_result
            ? vj_workflow_materialize_member_result(
                context->runtime, source, &item, &member_strings[index])
            : is_dynamic_member_result
            ? vj_workflow_materialize_dynamic_member_result(
                context->runtime, context->host_callbacks, source, &item,
                &member_strings[index])
            : is_result
            ? vj_workflow_runtime_operation_result(
                context->runtime,
                static_cast<VjWorkflowOperationId>(source.integer_value), &item)
            : (is_iteration
                ? context->host_callbacks->resolve_for_each_item(
                    context->host_callbacks->context, operation,
                    execution_context->iteration_index, &item)
                : context->host_callbacks->resolve_input(
                    context->host_callbacks->context, source.string_value,
                    source.string_length, source.input_type_name,
                    source.input_type_name_length, &item));
        if (!resolved || item.kind == VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM ||
            item.kind == VJ_WORKFLOW_ARGUMENT_INPUT ||
            item.input_type_name != nullptr || item.input_type_name_length != 0 ||
            (item.string_length != 0 && item.string_value == nullptr) ||
            !native_json_argument_valid(item) ||
            (is_input && !vj_workflow_argument_matches_input_type(
                context->workflow, &item,
                source.canonical_input_type_name != nullptr
                    ? source.canonical_input_type_name : source.input_type_name,
                source.canonical_input_type_name != nullptr
                    ? source.canonical_input_type_name_length : source.input_type_name_length)) ||
            (is_member && !vj_workflow_argument_matches_input_type(
                context->workflow, &item, source.member_type_name,
                source.member_type_name_length)) ||
            (is_member_result && !vj_workflow_argument_matches_input_type(
                context->workflow, &item, source.member_type_name,
                source.member_type_name_length)) ||
            (is_dynamic_member_result && !vj_workflow_argument_matches_input_type(
                context->workflow, &item, source.member_type_name,
                source.member_type_name_length)) ||
            (is_dynamic_member_input && !vj_workflow_argument_matches_input_type(
                context->workflow, &item, source.member_type_name,
                source.member_type_name_length))) {
            record_failed_operation(context, operation->id);
            return false;
        }
        arguments = materialized_arguments.data();
    }
    if (!native_operation->task_with_result(arguments, operation->argument_count, out_result)) {
        record_failed_operation(context, operation->id);
        return false;
    }
    return true;
}

bool execute_native_reducer(void* raw_context, const VjWorkflowOperationSpec* operation,
                            const VjWorkflowReduceSpec* spec,
                            const VjWorkflowArgumentSpec* values, size_t value_count,
                            VjWorkflowArgumentSpec* out_result) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    if (context == nullptr || context->program == nullptr || operation == nullptr || spec == nullptr ||
        out_result == nullptr || (value_count != 0 && values == nullptr)) return false;
    const VjWorkflowNativeReduceSpec* found = nullptr;
    for (size_t index = 0; index < context->program->reduce_spec_count; ++index) {
        const VjWorkflowNativeReduceSpec& candidate = context->program->reduce_specs[index];
        if (candidate.operation_id != operation->id) continue;
        if (candidate.reducer == nullptr || candidate.reducer_binding_length != spec->reducer_binding_length ||
            std::memcmp(candidate.reducer_binding, spec->reducer_binding,
                        spec->reducer_binding_length) != 0) {
            record_failed_operation(context, operation->id);
            return false;
        }
        if (found != nullptr) {
            record_failed_operation(context, operation->id);
            return false;
        }
        found = &candidate;
    }
    if (found == nullptr || !found->reducer(values, value_count, out_result)) {
        record_failed_operation(context, operation->id);
        return false;
    }
    return true;
}

bool evaluate_native_condition(void* raw_context, const VjWorkflowOperationSpec* operation,
                               [[maybe_unused]] const VjWorkflowExecutionContext* execution_context,
                               bool* result) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    const VjWorkflowNativeOperation* native_operation =
        context && operation ? find_operation(context->program, operation->id) : nullptr;
    if (native_operation == nullptr || native_operation->condition == nullptr || result == nullptr) {
        if (context && operation) {
            record_failed_operation(context, operation->id);
        }
        return false;
    }
    *result = native_operation->condition();
    return true;
}

bool evaluate_native_choice_arm(void* raw_context, const VjWorkflowOperationSpec* operation,
                                const VjWorkflowChoiceArm* arm,
                                [[maybe_unused]] const VjWorkflowExecutionContext* execution_context,
                                bool* result) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    if (context == nullptr || context->program == nullptr || operation == nullptr || arm == nullptr ||
        result == nullptr) {
        return false;
    }
    for (size_t index = 0; index < context->program->choice_arm_count; ++index) {
        const VjWorkflowNativeChoiceArm& native_arm = context->program->choice_arms[index];
        if (native_arm.operation_id != operation->id || native_arm.arm_index != arm->arm_index ||
            native_arm.is_else != arm->is_else || native_arm.block_id != arm->block_id ||
            native_arm.condition_operation_id != arm->condition_operation_id ||
            native_arm.binding_length != arm->binding_length ||
            ((native_arm.binding == nullptr) != (arm->binding == nullptr)) ||
            (arm->binding_length != 0 &&
             std::memcmp(native_arm.binding, arm->binding, arm->binding_length) != 0)) {
            continue;
        }
        if (native_arm.is_else) {
            *result = true;
            return true;
        }
        if (native_arm.condition_operation_id != 0) {
            VjWorkflowArgumentSpec value{};
            if (context->runtime == nullptr ||
                !vj_workflow_runtime_operation_result(
                    context->runtime, native_arm.condition_operation_id, &value) ||
                value.kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN) {
                record_failed_operation(context, operation->id);
                return false;
            }
            *result = value.boolean_value;
            return true;
        }
        if (native_arm.condition == nullptr) break;
        *result = native_arm.condition();
        return true;
    }
    record_failed_operation(context, operation->id);
    return false;
}

bool request_native_cancel(void* raw_context,
                           const VjWorkflowOperationSpec* operation,
                           const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    if (context == nullptr || operation == nullptr || operation->binding == nullptr ||
        operation->binding_length == 0) return false;
    if (context->host_callbacks != nullptr && context->host_callbacks->request_cancel != nullptr) {
        return context->host_callbacks->request_cancel(
            context->host_callbacks->context, operation, execution_context);
    }
    return true;
}

bool request_native_child_cancel(void* raw_context,
                                 const VjWorkflowOperationSpec* operation,
                                 [[maybe_unused]] uint32_t child_index,
                                 [[maybe_unused]] const VjWorkflowExecutionContext* execution_context) {
    const auto* context = static_cast<const NativeExecutionContext*>(raw_context);
    return context != nullptr && context->program != nullptr && operation != nullptr &&
           (operation->kind == VJ_WORKFLOW_OPERATION_RACE ||
            operation->kind == VJ_WORKFLOW_OPERATION_JOIN);
}

bool register_native_wait(void* raw_context, const VjWorkflowOperationSpec* operation,
                          const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->register_wait != nullptr &&
           context->host_callbacks->register_wait(context->host_callbacks->context, operation,
                                                  execution_context);
}

bool register_native_event(void* raw_context, const VjWorkflowOperationSpec* operation,
                           const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->register_event != nullptr &&
           context->host_callbacks->register_event(context->host_callbacks->context, operation,
                                                   execution_context);
}

void cancel_native_wait(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    if (context != nullptr && context->host_callbacks != nullptr &&
        context->host_callbacks->cancel_wait != nullptr) {
        context->host_callbacks->cancel_wait(context->host_callbacks->context, operation_id);
    }
}

void cancel_native_event(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    if (context != nullptr && context->host_callbacks != nullptr &&
        context->host_callbacks->cancel_event != nullptr) {
        context->host_callbacks->cancel_event(context->host_callbacks->context, operation_id);
    }
}

bool register_native_event_with_suspension(void* raw_context,
                                           const VjWorkflowOperationSpec* operation,
                                           const VjWorkflowExecutionContext* execution_context,
                                           uint64_t suspension_id) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->register_event_with_suspension != nullptr &&
           context->host_callbacks->register_event_with_suspension(
               context->host_callbacks->context, operation, execution_context, suspension_id);
}

bool register_native_timeout(void* raw_context, const VjWorkflowOperationSpec* operation,
                             const VjWorkflowExecutionContext* execution_context) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->register_timeout != nullptr &&
           context->host_callbacks->register_timeout(context->host_callbacks->context, operation,
                                                     execution_context);
}

void cancel_native_timeout(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    if (context != nullptr && context->host_callbacks != nullptr &&
        context->host_callbacks->cancel_timeout != nullptr) {
        context->host_callbacks->cancel_timeout(context->host_callbacks->context, operation_id);
    }
}

bool register_native_timer(void* raw_context, const VjWorkflowOperationSpec* operation,
                           const VjWorkflowExecutionContext* execution_context,
                           uint64_t suspension_id) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->register_timer != nullptr &&
           context->host_callbacks->register_timer(context->host_callbacks->context, operation,
                                                   execution_context, suspension_id);
}

void cancel_native_timer(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    if (context != nullptr && context->host_callbacks != nullptr &&
        context->host_callbacks->cancel_timer != nullptr) {
        context->host_callbacks->cancel_timer(context->host_callbacks->context, operation_id);
    }
}

bool schedule_native_retry(void* raw_context, const VjWorkflowOperationSpec* operation,
                           const VjWorkflowExecutionContext* execution_context,
                           uint64_t failed_attempt) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->schedule_retry != nullptr &&
           context->host_callbacks->schedule_retry(context->host_callbacks->context, operation,
                                                   execution_context, failed_attempt);
}

bool enumerate_native_for_each(void* raw_context, const VjWorkflowOperationSpec* operation,
                               uint64_t* item_count) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->enumerate_for_each != nullptr &&
           context->host_callbacks->enumerate_for_each(context->host_callbacks->context, operation,
                                                       item_count);
}

bool resolve_native_for_each_item(void* raw_context, const VjWorkflowOperationSpec* operation,
                                  uint64_t iteration_index, VjWorkflowArgumentSpec* out_item) {
    auto* context = static_cast<NativeExecutionContext*>(raw_context);
    return context != nullptr && context->host_callbacks != nullptr &&
           context->host_callbacks->resolve_for_each_item != nullptr &&
           context->host_callbacks->resolve_for_each_item(context->host_callbacks->context, operation,
                                                          iteration_index, out_item);
}

VjWorkflowNativeExecutionResult failed_result(VjWorkflowOperationId operation_id) {
    return VjWorkflowNativeExecutionResult{VJ_WORKFLOW_RUNTIME_FAILED, operation_id};
}

bool workflow_type_registered(const VjWorkflowIr* workflow, const char* type_name,
                              size_t type_name_length) {
    const VjWorkflowInputTypeIdentity identity =
        vj_workflow_parse_input_type_identity(type_name, type_name_length);
    if (identity.leaf != VjWorkflowInputLeafKind::Invalid) return true;
    VjWorkflowSchemaSpec schema{};
    return identity.named_leaf != nullptr && identity.named_leaf_length != 0 &&
        vj_workflow_ir_find_schema(workflow, identity.named_leaf,
                                   identity.named_leaf_length, &schema) == VJ_WORKFLOW_IR_OK;
}

} // namespace

struct VjWorkflowNativeInstance {
    VjWorkflowIr* workflow;
    VjWorkflowRuntime* runtime;
    NativeExecutionContext context;
};

static VjWorkflowIr* native_workflow_from_program(const VjWorkflowNativeProgram* program) {
    if (program == nullptr || program->abi_version != VJ_WORKFLOW_NATIVE_ABI_VERSION ||
        program->operations == nullptr || program->blocks == nullptr || program->block_count == 0 ||
        program->root_block_id == VJ_WORKFLOW_INVALID_ID ||
        (program->child_block_count != 0 && program->child_blocks == nullptr) ||
        (program->choice_arm_count != 0 && program->choice_arms == nullptr) ||
        (program->map_spec_count != 0 && program->map_specs == nullptr) ||
        (program->reduce_spec_count != 0 && program->reduce_specs == nullptr) ||
        (program->activity_spec_count != 0 && program->activity_specs == nullptr) ||
        (program->schema_count != 0 && program->schemas == nullptr)) {
        return nullptr;
    }

    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    if (workflow == nullptr) {
        return nullptr;
    }

    for (size_t index = 0; index < program->schema_count; ++index) {
        if (vj_workflow_ir_add_schema(workflow, &program->schemas[index]) != VJ_WORKFLOW_IR_OK) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
    }
    for (size_t index = 0; index < program->schema_count; ++index) {
        VjWorkflowSchemaSpec schema{};
        if (vj_workflow_ir_schema_at(workflow, index, &schema) != VJ_WORKFLOW_IR_OK) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
        for (size_t field_index = 0; field_index < schema.field_count; ++field_index) {
            if (!workflow_type_registered(workflow, schema.fields[field_index].type_name,
                                          schema.fields[field_index].type_name_length)) {
                vj_workflow_ir_destroy(workflow);
                return nullptr;
            }
        }
    }

    for (size_t index = 0; index < program->block_count; ++index) {
        const VjWorkflowNativeBlock& block = program->blocks[index];
        if (block.id == VJ_WORKFLOW_INVALID_ID ||
            (block.operation_count != 0 && block.operation_ids == nullptr) ||
            vj_workflow_ir_add_block(workflow, block.id) != VJ_WORKFLOW_IR_OK) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
    }
    if (vj_workflow_ir_set_root_block(workflow, program->root_block_id) != VJ_WORKFLOW_IR_OK) {
        vj_workflow_ir_destroy(workflow);
        return nullptr;
    }

    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& source = program->operations[index];
        const VjWorkflowNativeActivitySpec* activity =
            find_activity_spec(program, source.id);
        const bool host_bound_activity = activity != nullptr && activity->host_bound;
        const bool requires_binding = source.kind == VJ_WORKFLOW_OPERATION_TASK ||
                                      source.kind == VJ_WORKFLOW_OPERATION_WAIT ||
                                      source.kind == VJ_WORKFLOW_OPERATION_IF ||
                                      source.kind == VJ_WORKFLOW_OPERATION_CANCEL ||
                                      source.kind == VJ_WORKFLOW_OPERATION_FOR_EACH ||
                                      source.kind == VJ_WORKFLOW_OPERATION_MAP ||
                                      source.kind == VJ_WORKFLOW_OPERATION_REDUCE ||
                                      source.kind == VJ_WORKFLOW_OPERATION_OUTPUT ||
                                      source.kind == VJ_WORKFLOW_OPERATION_PUBLISH ||
                                      source.kind == VJ_WORKFLOW_OPERATION_ARTIFACT ||
                                      source.kind == VJ_WORKFLOW_OPERATION_EVALUATE ||
                                      source.kind == VJ_WORKFLOW_OPERATION_ONCE;
        if (source.id == VJ_WORKFLOW_INVALID_ID ||
            (requires_binding && (source.binding == nullptr || source.binding_length == 0)) ||
            (source.kind != VJ_WORKFLOW_OPERATION_TASK && source.kind != VJ_WORKFLOW_OPERATION_WAIT &&
             source.kind != VJ_WORKFLOW_OPERATION_AWAIT_EVENT &&
             source.kind != VJ_WORKFLOW_OPERATION_DELAY &&
             source.kind != VJ_WORKFLOW_OPERATION_TIMER &&
             source.kind != VJ_WORKFLOW_OPERATION_IF &&
             source.kind != VJ_WORKFLOW_OPERATION_PARALLEL &&
             source.kind != VJ_WORKFLOW_OPERATION_JOIN &&
             source.kind != VJ_WORKFLOW_OPERATION_RETRY &&
             source.kind != VJ_WORKFLOW_OPERATION_TIMEOUT &&
             source.kind != VJ_WORKFLOW_OPERATION_TRY &&
             source.kind != VJ_WORKFLOW_OPERATION_CANCEL &&
             source.kind != VJ_WORKFLOW_OPERATION_CHOOSE &&
             source.kind != VJ_WORKFLOW_OPERATION_RACE &&
             source.kind != VJ_WORKFLOW_OPERATION_FOR_EACH &&
             source.kind != VJ_WORKFLOW_OPERATION_MAP &&
             source.kind != VJ_WORKFLOW_OPERATION_REDUCE &&
             source.kind != VJ_WORKFLOW_OPERATION_OUTPUT &&
             source.kind != VJ_WORKFLOW_OPERATION_PUBLISH &&
             source.kind != VJ_WORKFLOW_OPERATION_ARTIFACT &&
             source.kind != VJ_WORKFLOW_OPERATION_EVALUATE &&
             source.kind != VJ_WORKFLOW_OPERATION_ONCE) ||
            (source.kind == VJ_WORKFLOW_OPERATION_TASK && source.task == nullptr &&
             source.task_with_inputs == nullptr && source.task_with_result == nullptr &&
             !host_bound_activity) ||
            (source.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
             source.task_with_result == nullptr) ||
            (source.kind != VJ_WORKFLOW_OPERATION_TASK &&
             source.kind != VJ_WORKFLOW_OPERATION_OUTPUT &&
             source.kind != VJ_WORKFLOW_OPERATION_PUBLISH &&
             source.kind != VJ_WORKFLOW_OPERATION_ARTIFACT &&
             source.kind != VJ_WORKFLOW_OPERATION_EVALUATE &&
             source.kind != VJ_WORKFLOW_OPERATION_ONCE &&
             source.argument_count != 0) ||
            (source.kind == VJ_WORKFLOW_OPERATION_IF && source.condition == nullptr)) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
        if ((source.arguments == nullptr) != (source.argument_count == 0) ||
            (source.kind != VJ_WORKFLOW_OPERATION_OUTPUT &&
             source.kind != VJ_WORKFLOW_OPERATION_PUBLISH &&
             source.kind != VJ_WORKFLOW_OPERATION_ARTIFACT && source.argument_count != 0 &&
             source.task_with_inputs == nullptr &&
             source.task_with_result == nullptr && !host_bound_activity)) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
        const VjWorkflowOperationSpec operation{
            source.id, source.kind, VjWorkflowSourceLocation{0, 0, 0, 0}, source.binding,
            source.binding_length, source.numeric_value, source.arguments, source.argument_count,
            source.retry_backoff_ms, source.retry_backoff_kind};
        if (vj_workflow_ir_add_operation(workflow, &operation) != VJ_WORKFLOW_IR_OK) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
    }

    for (size_t index = 0; index < program->activity_spec_count; ++index) {
        const VjWorkflowNativeActivitySpec& source = program->activity_specs[index];
        if ((source.effect == nullptr) != (source.effect_length == 0) ||
            source.result_type_name == nullptr || source.result_type_name_length == 0 ||
            (source.parameter_count == 0) != (source.parameter_type_names == nullptr) ||
            (source.parameter_count == 0) !=
                (source.parameter_type_name_lengths == nullptr)) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
        const VjWorkflowNativeOperation* owner = find_operation(program, source.operation_id);
        if (owner == nullptr || owner->kind != VJ_WORKFLOW_OPERATION_TASK ||
            (source.host_bound && (owner->task != nullptr || owner->task_with_inputs != nullptr ||
                                   owner->task_with_result != nullptr))) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
        for (size_t duplicate = 0; duplicate < index; ++duplicate) {
            if (program->activity_specs[duplicate].operation_id == source.operation_id) {
                vj_workflow_ir_destroy(workflow);
                return nullptr;
            }
        }
        for (size_t parameter_index = 0; parameter_index < source.parameter_count;
             ++parameter_index) {
            if (source.parameter_type_names[parameter_index] == nullptr ||
                source.parameter_type_name_lengths[parameter_index] == 0 ||
                (source.host_bound && !workflow_type_registered(
                    workflow,
                    source.canonical_parameter_type_names != nullptr
                        ? source.canonical_parameter_type_names[parameter_index]
                        : source.parameter_type_names[parameter_index],
                    source.canonical_parameter_type_name_lengths != nullptr
                        ? source.canonical_parameter_type_name_lengths[parameter_index]
                        : source.parameter_type_name_lengths[parameter_index]))) {
                vj_workflow_ir_destroy(workflow);
                return nullptr;
            }
        }
        if (source.host_bound &&
            !(source.result_type_name_length == 4 &&
              std::memcmp(source.result_type_name, "void", 4) == 0) &&
            !workflow_type_registered(
                workflow,
                source.canonical_result_type_name != nullptr
                    ? source.canonical_result_type_name : source.result_type_name,
                source.canonical_result_type_name != nullptr
                    ? source.canonical_result_type_name_length : source.result_type_name_length)) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
        const VjWorkflowActivitySpec spec{
            source.effect, source.effect_length, source.result_type_name,
            source.result_type_name_length, source.parameter_type_names,
            source.parameter_type_name_lengths, source.parameter_count,
            source.host_bound,
            source.canonical_result_type_name != nullptr
                ? source.canonical_result_type_name : source.result_type_name,
            source.canonical_result_type_name != nullptr
                ? source.canonical_result_type_name_length : source.result_type_name_length,
            source.canonical_parameter_type_names != nullptr
                ? source.canonical_parameter_type_names : source.parameter_type_names,
            source.canonical_parameter_type_name_lengths != nullptr
                ? source.canonical_parameter_type_name_lengths
                : source.parameter_type_name_lengths};
        if (vj_workflow_ir_set_activity_spec(workflow, source.operation_id, &spec) !=
            VJ_WORKFLOW_IR_OK) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
    }

    for (size_t index = 0; index < program->block_count; ++index) {
        const VjWorkflowNativeBlock& block = program->blocks[index];
        for (size_t operation_index = 0; operation_index < block.operation_count; ++operation_index) {
            if (vj_workflow_ir_append_operation(workflow, block.id, block.operation_ids[operation_index]) !=
                VJ_WORKFLOW_IR_OK) {
                vj_workflow_ir_destroy(workflow);
                return nullptr;
            }
        }
    }
    for (size_t index = 0; index < program->child_block_count; ++index) {
        const VjWorkflowNativeChildBlock& child = program->child_blocks[index];
        if (vj_workflow_ir_add_child_block(workflow, child.operation_id, child.role, child.block_id) !=
            VJ_WORKFLOW_IR_OK) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
        if (child.role == VJ_WORKFLOW_CHILD_CATCH) {
            size_t catch_index = 0;
            for (size_t prior = 0; prior < index; ++prior) {
                const VjWorkflowNativeChildBlock& previous = program->child_blocks[prior];
                if (previous.operation_id == child.operation_id &&
                    previous.role == VJ_WORKFLOW_CHILD_CATCH) {
                    ++catch_index;
                }
            }
            if (vj_workflow_ir_set_catch_type(
                    workflow, child.operation_id, catch_index,
                    child.catch_type_name, child.catch_type_name_length) != VJ_WORKFLOW_IR_OK) {
                vj_workflow_ir_destroy(workflow);
                return nullptr;
            }
        }
    }
    for (size_t index = 0; index < program->choice_arm_count; ++index) {
        const VjWorkflowNativeChoiceArm& source = program->choice_arms[index];
        const VjWorkflowChoiceArm arm{source.arm_index, source.is_else, source.binding,
                                      source.binding_length, source.block_id,
                                      source.condition_operation_id};
        if ((source.is_else && (source.binding != nullptr || source.binding_length != 0 ||
                                source.condition != nullptr ||
                                source.condition_operation_id != 0)) ||
            (!source.is_else &&
             (((source.binding == nullptr || source.binding_length == 0) &&
               source.condition_operation_id == 0) ||
              (source.binding_length != 0 && source.condition_operation_id != 0) ||
              (source.condition_operation_id == 0 && source.condition == nullptr))) ||
            vj_workflow_ir_add_choice_arm(workflow, source.operation_id, &arm) !=
                VJ_WORKFLOW_IR_OK) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
    }
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        if (operation.kind != VJ_WORKFLOW_OPERATION_MAP) continue;
        const VjWorkflowNativeMapSpec* found = nullptr;
        for (size_t map_index = 0; map_index < program->map_spec_count; ++map_index) {
            const VjWorkflowNativeMapSpec& candidate = program->map_specs[map_index];
            if (candidate.operation_id != operation.id) continue;
            if (found != nullptr || candidate.result_binding == nullptr ||
                candidate.result_binding_length == 0) {
                vj_workflow_ir_destroy(workflow);
                return nullptr;
            }
            found = &candidate;
        }
        const VjWorkflowMapSpec spec{found == nullptr ? nullptr : found->result_binding,
                                     found == nullptr ? 0 : found->result_binding_length};
        if (found == nullptr ||
            vj_workflow_ir_set_map_spec(workflow, operation.id, &spec) != VJ_WORKFLOW_IR_OK) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
    }
    for (size_t map_index = 0; map_index < program->map_spec_count; ++map_index) {
        const VjWorkflowNativeMapSpec& spec = program->map_specs[map_index];
        bool owns_map = false;
        for (size_t operation_index = 0; operation_index < program->operation_count; ++operation_index) {
            const VjWorkflowNativeOperation& operation = program->operations[operation_index];
            if (operation.id == spec.operation_id && operation.kind == VJ_WORKFLOW_OPERATION_MAP) {
                owns_map = true;
                break;
            }
        }
        if (!owns_map) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
    }
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        if (operation.kind != VJ_WORKFLOW_OPERATION_REDUCE) continue;
        const VjWorkflowNativeReduceSpec* found = nullptr;
        for (size_t reduce_index = 0; reduce_index < program->reduce_spec_count; ++reduce_index) {
            const VjWorkflowNativeReduceSpec& candidate = program->reduce_specs[reduce_index];
            if (candidate.operation_id != operation.id) continue;
            if (found != nullptr || candidate.reducer_binding == nullptr ||
                candidate.reducer_binding_length == 0 || candidate.result_binding == nullptr ||
                candidate.result_binding_length == 0 || candidate.reducer == nullptr) {
                vj_workflow_ir_destroy(workflow);
                return nullptr;
            }
            found = &candidate;
        }
        const VjWorkflowReduceSpec spec{found == nullptr ? nullptr : found->reducer_binding,
                                        found == nullptr ? 0 : found->reducer_binding_length,
                                        found == nullptr ? nullptr : found->result_binding,
                                        found == nullptr ? 0 : found->result_binding_length};
        if (found == nullptr ||
            vj_workflow_ir_set_reduce_spec(workflow, operation.id, &spec) != VJ_WORKFLOW_IR_OK) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
    }
    for (size_t reduce_index = 0; reduce_index < program->reduce_spec_count; ++reduce_index) {
        const VjWorkflowNativeReduceSpec& spec = program->reduce_specs[reduce_index];
        bool owns_reduce = false;
        for (size_t operation_index = 0; operation_index < program->operation_count; ++operation_index) {
            const VjWorkflowNativeOperation& operation = program->operations[operation_index];
            if (operation.id == spec.operation_id && operation.kind == VJ_WORKFLOW_OPERATION_REDUCE) {
                owns_reduce = true;
                break;
            }
        }
        if (!owns_reduce) {
            vj_workflow_ir_destroy(workflow);
            return nullptr;
        }
    }

    if (vj_workflow_ir_validate(workflow).error != VJ_WORKFLOW_IR_OK) {
        vj_workflow_ir_destroy(workflow);
        return nullptr;
    }

    return workflow;
}

static VjWorkflowNativeExecutionResult native_instance_result(
    const VjWorkflowNativeInstance* instance) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return failed_result(VJ_WORKFLOW_INVALID_ID);
    }
    VjWorkflowOperationId failed_operation_id = VJ_WORKFLOW_INVALID_ID;
    {
        std::lock_guard<std::mutex> const lock(instance->context.failure_mutex);
        failed_operation_id = instance->context.failed_operation_id;
    }
    return VjWorkflowNativeExecutionResult{vj_workflow_runtime_status(instance->runtime),
                                           failed_operation_id};
}

VjWorkflowNativeInstance* vj_workflow_native_instance_create(
    const VjWorkflowNativeProgram* program, uint64_t max_worker_count,
    const VjWorkflowHostCallbacks* host_callbacks) {
    const VjWorkflowNativeExecutionOptions options{host_callbacks};
    return vj_workflow_native_instance_create_with_options(program, max_worker_count, &options);
}

VjWorkflowNativeInstance* vj_workflow_native_instance_create_with_options(
    const VjWorkflowNativeProgram* program, uint64_t max_worker_count,
    const VjWorkflowNativeExecutionOptions* options) {
    VjWorkflowIr* workflow = native_workflow_from_program(program);
    if (workflow == nullptr) {
        vj_workflow_ir_destroy(workflow);
        return nullptr;
    }
    const VjWorkflowNativeExecutionOptions empty_options{};
    const VjWorkflowNativeExecutionOptions& execution_options = options == nullptr ? empty_options : *options;
    auto* instance = new (std::nothrow) VjWorkflowNativeInstance{
        workflow, nullptr, NativeExecutionContext{program, workflow, nullptr,
            VJ_WORKFLOW_INVALID_ID, execution_options.host_callbacks, max_worker_count,
            {}}};
    if (instance == nullptr) {
        vj_workflow_ir_destroy(workflow);
        return nullptr;
    }

    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_native_task;
    callbacks.resolve_failure_type = resolve_native_failure_type;
    callbacks.execute_task_with_result = execute_native_task_with_result;
    callbacks.execute_reducer = execute_native_reducer;
    callbacks.evaluate_condition = evaluate_native_condition;
    callbacks.evaluate_choice_arm = evaluate_native_choice_arm;
    callbacks.request_cancel = request_native_cancel;
    callbacks.request_race_child_cancel = request_native_child_cancel;
    callbacks.request_join_child_cancel = request_native_child_cancel;
    callbacks.register_wait = register_native_wait;
    callbacks.register_event = register_native_event;
    callbacks.register_event_with_suspension = register_native_event_with_suspension;
    callbacks.cancel_wait = cancel_native_wait;
    callbacks.cancel_event = cancel_native_event;
    callbacks.register_timeout = register_native_timeout;
    callbacks.cancel_timeout = cancel_native_timeout;
    callbacks.register_timer = register_native_timer;
    callbacks.cancel_timer = cancel_native_timer;
    callbacks.register_timer = register_native_timer;
    callbacks.cancel_timer = cancel_native_timer;
    callbacks.schedule_retry = execution_options.host_callbacks != nullptr &&
                              execution_options.host_callbacks->schedule_retry != nullptr
        ? schedule_native_retry : nullptr;
    callbacks.durable_retry = execution_options.host_callbacks != nullptr &&
                              execution_options.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = execution_options.host_callbacks != nullptr
        ? execution_options.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = execution_options.host_callbacks != nullptr &&
                                  execution_options.host_callbacks->claim_idempotency != nullptr
        ? claim_native_idempotency : nullptr;
    callbacks.record_idempotency_result = execution_options.host_callbacks != nullptr &&
                                          execution_options.host_callbacks->record_idempotency_result != nullptr
        ? record_native_idempotency_result : nullptr;
    callbacks.load_idempotency_result = execution_options.host_callbacks != nullptr &&
                                        execution_options.host_callbacks->load_idempotency_result != nullptr
        ? load_native_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_native_for_each;
    callbacks.resolve_for_each_item = resolve_native_for_each_item;
    callbacks.emit_output = emit_native_output;
    callbacks.emit_publish = emit_native_publish;
    callbacks.emit_artifact = emit_native_artifact;
    callbacks.max_worker_count = max_worker_count;
    callbacks.context = &instance->context;
    instance->runtime = vj_workflow_runtime_create(workflow, &callbacks);
    if (instance->runtime == nullptr) {
        vj_workflow_ir_destroy(workflow);
        delete instance;
        return nullptr;
    }
    instance->context.runtime = instance->runtime;
    return instance;
}

void vj_workflow_native_instance_destroy(VjWorkflowNativeInstance* instance) {
    if (instance == nullptr) {
        return;
    }
    vj_workflow_runtime_destroy(instance->runtime);
    vj_workflow_ir_destroy(instance->workflow);
    delete instance;
}

VjWorkflowNativeExecutionResult vj_workflow_native_instance_start(
    VjWorkflowNativeInstance* instance) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return native_instance_result(nullptr);
    }
    (void)vj_workflow_runtime_run(instance->runtime);
    return native_instance_result(instance);
}

VjWorkflowNativeExecutionResult vj_workflow_native_instance_resume_suspension(
    VjWorkflowNativeInstance* instance, uint64_t suspension_id) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return native_instance_result(nullptr);
    }
    (void)vj_workflow_runtime_resume_suspension(instance->runtime, suspension_id);
    return native_instance_result(instance);
}

VjWorkflowNativeExecutionResult vj_workflow_native_instance_expire_timeout(
    VjWorkflowNativeInstance* instance, VjWorkflowOperationId operation_id) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return native_instance_result(nullptr);
    }
    (void)vj_workflow_runtime_expire_timeout(instance->runtime, operation_id);
    return native_instance_result(instance);
}

VjWorkflowNativeExecutionResult vj_workflow_native_instance_resume_retry(
    VjWorkflowNativeInstance* instance, VjWorkflowOperationId operation_id) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return native_instance_result(nullptr);
    }
    (void)vj_workflow_runtime_resume_retry(instance->runtime, operation_id);
    return native_instance_result(instance);
}

VjWorkflowNativeExecutionResult vj_workflow_native_instance_cancel(
    VjWorkflowNativeInstance* instance) {
    if (instance == nullptr || instance->runtime == nullptr) {
        return native_instance_result(nullptr);
    }
    (void)vj_workflow_runtime_cancel(instance->runtime);
    return native_instance_result(instance);
}

VjWorkflowRetrySnapshot* vj_workflow_native_instance_snapshot_retry(
    const VjWorkflowNativeInstance* instance) {
    return instance == nullptr ? nullptr : vj_workflow_runtime_snapshot_retry(instance->runtime);
}

bool vj_workflow_native_instance_restore_retry(
    VjWorkflowNativeInstance* instance, const VjWorkflowRetrySnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_native_task;
    callbacks.resolve_failure_type = resolve_native_failure_type;
    callbacks.execute_task_with_result = execute_native_task_with_result;
    callbacks.execute_reducer = execute_native_reducer;
    callbacks.evaluate_condition = evaluate_native_condition;
    callbacks.evaluate_choice_arm = evaluate_native_choice_arm;
    callbacks.request_cancel = request_native_cancel;
    callbacks.request_race_child_cancel = request_native_child_cancel;
    callbacks.request_join_child_cancel = request_native_child_cancel;
    callbacks.register_wait = register_native_wait;
    callbacks.register_event = register_native_event;
    callbacks.register_event_with_suspension = register_native_event_with_suspension;
    callbacks.cancel_wait = cancel_native_wait;
    callbacks.cancel_event = cancel_native_event;
    callbacks.register_timeout = register_native_timeout;
    callbacks.cancel_timeout = cancel_native_timeout;
    callbacks.register_timer = register_native_timer;
    callbacks.cancel_timer = cancel_native_timer;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_native_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                             instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                  instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_native_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_native_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_native_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_native_for_each;
    callbacks.resolve_for_each_item = resolve_native_for_each_item;
    callbacks.emit_output = emit_native_output;
    callbacks.emit_publish = emit_native_publish;
    callbacks.emit_artifact = emit_native_artifact;
    callbacks.max_worker_count = instance->context.max_worker_count;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_retry(
        instance->workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

VjWorkflowTrySnapshot* vj_workflow_native_instance_snapshot_try(
    const VjWorkflowNativeInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_try_suspension(instance->runtime);
}

bool vj_workflow_native_instance_restore_try(
    VjWorkflowNativeInstance* instance, const VjWorkflowTrySnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_native_task;
    callbacks.resolve_failure_type = resolve_native_failure_type;
    callbacks.execute_task_with_result = execute_native_task_with_result;
    callbacks.execute_reducer = execute_native_reducer;
    callbacks.evaluate_condition = evaluate_native_condition;
    callbacks.evaluate_choice_arm = evaluate_native_choice_arm;
    callbacks.request_cancel = request_native_cancel;
    callbacks.request_race_child_cancel = request_native_child_cancel;
    callbacks.request_join_child_cancel = request_native_child_cancel;
    callbacks.register_wait = register_native_wait;
    callbacks.register_event = register_native_event;
    callbacks.register_event_with_suspension = register_native_event_with_suspension;
    callbacks.cancel_wait = cancel_native_wait;
    callbacks.cancel_event = cancel_native_event;
    callbacks.register_timeout = register_native_timeout;
    callbacks.cancel_timeout = cancel_native_timeout;
    callbacks.register_timer = register_native_timer;
    callbacks.cancel_timer = cancel_native_timer;
    callbacks.enumerate_for_each = enumerate_native_for_each;
    callbacks.resolve_for_each_item = resolve_native_for_each_item;
    callbacks.emit_output = emit_native_output;
    callbacks.emit_publish = emit_native_publish;
    callbacks.emit_artifact = emit_native_artifact;
    callbacks.max_worker_count = instance->context.max_worker_count;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_try_suspension(
        instance->workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

VjWorkflowForEachSnapshot* vj_workflow_native_instance_snapshot_for_each(
    const VjWorkflowNativeInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_for_each_suspension(instance->runtime);
}

VjWorkflowParallelSnapshot* vj_workflow_native_instance_snapshot_parallel(
    const VjWorkflowNativeInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_parallel_suspension(instance->runtime);
}

bool vj_workflow_native_instance_restore_parallel(
    VjWorkflowNativeInstance* instance, const VjWorkflowParallelSnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_native_task;
    callbacks.resolve_failure_type = resolve_native_failure_type;
    callbacks.execute_task_with_result = execute_native_task_with_result;
    callbacks.execute_reducer = execute_native_reducer;
    callbacks.evaluate_condition = evaluate_native_condition;
    callbacks.evaluate_choice_arm = evaluate_native_choice_arm;
    callbacks.request_cancel = request_native_cancel;
    callbacks.request_race_child_cancel = request_native_child_cancel;
    callbacks.request_join_child_cancel = request_native_child_cancel;
    callbacks.register_wait = register_native_wait;
    callbacks.register_event = register_native_event;
    callbacks.register_event_with_suspension = register_native_event_with_suspension;
    callbacks.cancel_wait = cancel_native_wait;
    callbacks.cancel_event = cancel_native_event;
    callbacks.register_timeout = register_native_timeout;
    callbacks.cancel_timeout = cancel_native_timeout;
    callbacks.register_timer = register_native_timer;
    callbacks.cancel_timer = cancel_native_timer;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_native_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                  instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_native_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_native_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_native_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_native_for_each;
    callbacks.resolve_for_each_item = resolve_native_for_each_item;
    callbacks.emit_output = emit_native_output;
    callbacks.emit_publish = emit_native_publish;
    callbacks.emit_artifact = emit_native_artifact;
    callbacks.max_worker_count = instance->context.max_worker_count;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_parallel_suspension(
        instance->workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

bool vj_workflow_native_instance_restore_for_each(
    VjWorkflowNativeInstance* instance, const VjWorkflowForEachSnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_native_task;
    callbacks.resolve_failure_type = resolve_native_failure_type;
    callbacks.execute_task_with_result = execute_native_task_with_result;
    callbacks.execute_reducer = execute_native_reducer;
    callbacks.evaluate_condition = evaluate_native_condition;
    callbacks.evaluate_choice_arm = evaluate_native_choice_arm;
    callbacks.request_cancel = request_native_cancel;
    callbacks.request_race_child_cancel = request_native_child_cancel;
    callbacks.request_join_child_cancel = request_native_child_cancel;
    callbacks.register_wait = register_native_wait;
    callbacks.register_event = register_native_event;
    callbacks.register_event_with_suspension = register_native_event_with_suspension;
    callbacks.cancel_wait = cancel_native_wait;
    callbacks.cancel_event = cancel_native_event;
    callbacks.register_timeout = register_native_timeout;
    callbacks.cancel_timeout = cancel_native_timeout;
    callbacks.register_timer = register_native_timer;
    callbacks.cancel_timer = cancel_native_timer;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_native_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                  instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_native_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_native_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_native_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_native_for_each;
    callbacks.resolve_for_each_item = resolve_native_for_each_item;
    callbacks.emit_output = emit_native_output;
    callbacks.emit_publish = emit_native_publish;
    callbacks.emit_artifact = emit_native_artifact;
    callbacks.max_worker_count = instance->context.max_worker_count;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_for_each_suspension(
        instance->workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

VjWorkflowMapReduceSnapshot*
vj_workflow_native_instance_snapshot_map_reduce(
    const VjWorkflowNativeInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_map_reduce_suspension(instance->runtime);
}

bool vj_workflow_native_instance_request_map_checkpoint(
    VjWorkflowNativeInstance* instance) {
    return instance != nullptr && instance->runtime != nullptr &&
           vj_workflow_runtime_request_map_checkpoint(instance->runtime);
}

bool vj_workflow_native_instance_restore_map_reduce(
    VjWorkflowNativeInstance* instance, const VjWorkflowMapReduceSnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_native_task;
    callbacks.resolve_failure_type = resolve_native_failure_type;
    callbacks.execute_task_with_result = execute_native_task_with_result;
    callbacks.execute_reducer = execute_native_reducer;
    callbacks.evaluate_condition = evaluate_native_condition;
    callbacks.evaluate_choice_arm = evaluate_native_choice_arm;
    callbacks.request_cancel = request_native_cancel;
    callbacks.request_race_child_cancel = request_native_child_cancel;
    callbacks.request_join_child_cancel = request_native_child_cancel;
    callbacks.register_wait = register_native_wait;
    callbacks.register_event = register_native_event;
    callbacks.register_event_with_suspension = register_native_event_with_suspension;
    callbacks.cancel_wait = cancel_native_wait;
    callbacks.cancel_event = cancel_native_event;
    callbacks.register_timeout = register_native_timeout;
    callbacks.cancel_timeout = cancel_native_timeout;
    callbacks.register_timer = register_native_timer;
    callbacks.cancel_timer = cancel_native_timer;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_native_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                  instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_native_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_native_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_native_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_native_for_each;
    callbacks.resolve_for_each_item = resolve_native_for_each_item;
    callbacks.emit_output = emit_native_output;
    callbacks.emit_publish = emit_native_publish;
    callbacks.emit_artifact = emit_native_artifact;
    callbacks.max_worker_count = instance->context.max_worker_count;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_map_reduce_suspension(
        instance->workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

VjWorkflowChoiceSnapshot* vj_workflow_native_instance_snapshot_choice(
    const VjWorkflowNativeInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_choice_suspension(instance->runtime);
}

bool vj_workflow_native_instance_restore_choice(
    VjWorkflowNativeInstance* instance, const VjWorkflowChoiceSnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_native_task;
    callbacks.resolve_failure_type = resolve_native_failure_type;
    callbacks.execute_task_with_result = execute_native_task_with_result;
    callbacks.execute_reducer = execute_native_reducer;
    callbacks.evaluate_condition = evaluate_native_condition;
    callbacks.evaluate_choice_arm = evaluate_native_choice_arm;
    callbacks.request_cancel = request_native_cancel;
    callbacks.request_race_child_cancel = request_native_child_cancel;
    callbacks.request_join_child_cancel = request_native_child_cancel;
    callbacks.register_wait = register_native_wait;
    callbacks.register_event = register_native_event;
    callbacks.register_event_with_suspension = register_native_event_with_suspension;
    callbacks.cancel_wait = cancel_native_wait;
    callbacks.cancel_event = cancel_native_event;
    callbacks.register_timeout = register_native_timeout;
    callbacks.cancel_timeout = cancel_native_timeout;
    callbacks.register_timer = register_native_timer;
    callbacks.cancel_timer = cancel_native_timer;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_native_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                  instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_native_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_native_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_native_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_native_for_each;
    callbacks.resolve_for_each_item = resolve_native_for_each_item;
    callbacks.emit_output = emit_native_output;
    callbacks.emit_publish = emit_native_publish;
    callbacks.emit_artifact = emit_native_artifact;
    callbacks.max_worker_count = instance->context.max_worker_count;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_choice_suspension(
        instance->workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

VjWorkflowRaceSnapshot* vj_workflow_native_instance_snapshot_race(
    const VjWorkflowNativeInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_race_suspension(instance->runtime);
}

bool vj_workflow_native_instance_restore_race(
    VjWorkflowNativeInstance* instance, const VjWorkflowRaceSnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_native_task;
    callbacks.resolve_failure_type = resolve_native_failure_type;
    callbacks.execute_task_with_result = execute_native_task_with_result;
    callbacks.execute_reducer = execute_native_reducer;
    callbacks.evaluate_condition = evaluate_native_condition;
    callbacks.evaluate_choice_arm = evaluate_native_choice_arm;
    callbacks.request_cancel = request_native_cancel;
    callbacks.request_race_child_cancel = request_native_child_cancel;
    callbacks.request_join_child_cancel = request_native_child_cancel;
    callbacks.register_wait = register_native_wait;
    callbacks.register_event = register_native_event;
    callbacks.register_event_with_suspension = register_native_event_with_suspension;
    callbacks.cancel_wait = cancel_native_wait;
    callbacks.cancel_event = cancel_native_event;
    callbacks.register_timeout = register_native_timeout;
    callbacks.cancel_timeout = cancel_native_timeout;
    callbacks.register_timer = register_native_timer;
    callbacks.cancel_timer = cancel_native_timer;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_native_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                             instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                  instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_native_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_native_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_native_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_native_for_each;
    callbacks.resolve_for_each_item = resolve_native_for_each_item;
    callbacks.emit_output = emit_native_output;
    callbacks.emit_publish = emit_native_publish;
    callbacks.emit_artifact = emit_native_artifact;
    callbacks.max_worker_count = instance->context.max_worker_count;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_race_suspension(
        instance->workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

VjWorkflowCompensationSnapshot*
vj_workflow_native_instance_snapshot_compensation(
    const VjWorkflowNativeInstance* instance) {
    return instance == nullptr ? nullptr :
        vj_workflow_runtime_snapshot_compensation(instance->runtime);
}

bool vj_workflow_native_instance_restore_compensation(
    VjWorkflowNativeInstance* instance, const VjWorkflowCompensationSnapshot* snapshot) {
    if (instance == nullptr || instance->runtime == nullptr || snapshot == nullptr) return false;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_native_task;
    callbacks.resolve_failure_type = resolve_native_failure_type;
    callbacks.execute_task_with_result = execute_native_task_with_result;
    callbacks.execute_reducer = execute_native_reducer;
    callbacks.evaluate_condition = evaluate_native_condition;
    callbacks.evaluate_choice_arm = evaluate_native_choice_arm;
    callbacks.request_cancel = request_native_cancel;
    callbacks.request_race_child_cancel = request_native_child_cancel;
    callbacks.request_join_child_cancel = request_native_child_cancel;
    callbacks.register_wait = register_native_wait;
    callbacks.register_event = register_native_event;
    callbacks.register_event_with_suspension = register_native_event_with_suspension;
    callbacks.cancel_wait = cancel_native_wait;
    callbacks.cancel_event = cancel_native_event;
    callbacks.register_timeout = register_native_timeout;
    callbacks.cancel_timeout = cancel_native_timeout;
    callbacks.schedule_retry = instance->context.host_callbacks != nullptr &&
                              instance->context.host_callbacks->schedule_retry != nullptr
        ? schedule_native_retry : nullptr;
    callbacks.durable_retry = instance->context.host_callbacks != nullptr &&
                             instance->context.host_callbacks->durable_retry;
    callbacks.retry_backoff_ms = instance->context.host_callbacks != nullptr
        ? instance->context.host_callbacks->retry_backoff_ms : 0;
    callbacks.claim_idempotency = instance->context.host_callbacks != nullptr &&
                                  instance->context.host_callbacks->claim_idempotency != nullptr
        ? claim_native_idempotency : nullptr;
    callbacks.record_idempotency_result = instance->context.host_callbacks != nullptr &&
                                          instance->context.host_callbacks->record_idempotency_result != nullptr
        ? record_native_idempotency_result : nullptr;
    callbacks.load_idempotency_result = instance->context.host_callbacks != nullptr &&
                                        instance->context.host_callbacks->load_idempotency_result != nullptr
        ? load_native_idempotency_result : nullptr;
    callbacks.enumerate_for_each = enumerate_native_for_each;
    callbacks.resolve_for_each_item = resolve_native_for_each_item;
    callbacks.emit_output = emit_native_output;
    callbacks.emit_publish = emit_native_publish;
    callbacks.emit_artifact = emit_native_artifact;
    callbacks.max_worker_count = instance->context.max_worker_count;
    callbacks.context = &instance->context;
    VjWorkflowRuntime* restored = vj_workflow_runtime_restore_compensation(
        instance->workflow, &callbacks, snapshot);
    if (restored == nullptr) return false;
    vj_workflow_runtime_destroy(instance->runtime);
    instance->runtime = restored;
    instance->context.runtime = restored;
    return true;
}

bool vj_workflow_native_instance_pending_suspension(
    const VjWorkflowNativeInstance* instance, VjWorkflowPendingSuspension* out_suspension) {
    return instance != nullptr && instance->runtime != nullptr &&
           vj_workflow_runtime_pending_suspension(instance->runtime, out_suspension);
}

size_t vj_workflow_native_instance_map_result_count(
    const VjWorkflowNativeInstance* instance, VjWorkflowOperationId operation_id) {
    return instance == nullptr || instance->runtime == nullptr
        ? 0
        : vj_workflow_runtime_map_result_count(instance->runtime, operation_id);
}

bool vj_workflow_native_instance_map_result_at(
    const VjWorkflowNativeInstance* instance, VjWorkflowOperationId operation_id, size_t index,
    VjWorkflowArgumentSpec* out_result) {
    return instance != nullptr && instance->runtime != nullptr &&
        vj_workflow_runtime_map_result_at(instance->runtime, operation_id, index, out_result);
}

bool vj_workflow_native_instance_reduce_result(
    const VjWorkflowNativeInstance* instance, VjWorkflowOperationId operation_id,
    VjWorkflowArgumentSpec* out_result) {
    return instance != nullptr && instance->runtime != nullptr &&
        vj_workflow_runtime_reduce_result(instance->runtime, operation_id, out_result);
}

VjWorkflowNativeExecutionResult vj_workflow_native_execute(
    const VjWorkflowNativeProgram* program, uint64_t max_worker_count) {
    return vj_workflow_native_execute_with_options(program, max_worker_count, nullptr);
}

VjWorkflowNativeExecutionResult vj_workflow_native_execute_with_options(
    const VjWorkflowNativeProgram* program, uint64_t max_worker_count,
    const VjWorkflowNativeExecutionOptions* options) {
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create_with_options(program, max_worker_count, options);
    if (instance == nullptr) {
        return failed_result(VJ_WORKFLOW_INVALID_ID);
    }
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    vj_workflow_native_instance_destroy(instance);
    return result;
}

int32_t vj_workflow_native_execute_status(
    const VjWorkflowNativeProgram* program, uint64_t max_worker_count,
    VjWorkflowOperationId* out_failed_operation_id) {
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_execute(program, max_worker_count);
    if (out_failed_operation_id) {
        *out_failed_operation_id = result.failed_operation_id;
    }
    return static_cast<int32_t>(result.status);
}
