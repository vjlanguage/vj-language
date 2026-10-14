#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1 && program->activity_spec_count == 1);
    const VjWorkflowNativeOperation& operation = program->operations[0];
    const char expected[] =
        "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
    assert(operation.kind == VJ_WORKFLOW_OPERATION_TASK && operation.argument_count == 1 &&
           operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           operation.arguments[0].string_length == std::strlen(expected) &&
           std::memcmp(operation.arguments[0].string_value, expected, std::strlen(expected)) == 0);
    const VjWorkflowNativeActivitySpec& activity = program->activity_specs[0];
    assert(activity.host_bound && activity.parameter_count == 1 &&
           activity.parameter_type_name_lengths[0] == std::strlen("Customer") &&
           std::memcmp(activity.parameter_type_names[0], "Customer", 8) == 0);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec* operation,
                                    const VjWorkflowActivitySpec* activity,
                                    const VjWorkflowArgumentSpec* arguments, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        const char expected_value[] =
            "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
        return operation != nullptr && activity != nullptr && arguments != nullptr &&
               result == nullptr && count == 1 && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected_value) &&
               std::memcmp(arguments[0].string_value, expected_value, std::strlen(expected_value)) == 0;
    };
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult execution = vj_workflow_native_instance_start(instance);
    assert(execution.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           execution.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
