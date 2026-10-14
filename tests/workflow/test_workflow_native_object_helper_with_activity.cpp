#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const auto& evaluator = program->operations[0];
    assert(evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           evaluator.binding_length == std::strlen("makeObject") &&
           std::memcmp(evaluator.binding, "makeObject", evaluator.binding_length) == 0);
    const auto& activity = program->operations[1];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 &&
           activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           activity.arguments[0].integer_value == static_cast<int64_t>(evaluator.id));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec* operation,
                                    const VjWorkflowActivitySpec* activity,
                                    const VjWorkflowArgumentSpec* arguments, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        const char expected[] = "{\"value\":42,\"tags\":[true,null]}";
        return operation != nullptr && activity != nullptr && arguments != nullptr &&
               result == nullptr && count == 1 && activity->host_bound &&
               activity->parameter_count == 1 && activity->parameter_type_name_lengths[0] == 6 &&
               std::memcmp(activity->parameter_type_names[0], "object", 6) == 0 &&
               arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && arguments[0].string_value != nullptr &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0;
    };
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
