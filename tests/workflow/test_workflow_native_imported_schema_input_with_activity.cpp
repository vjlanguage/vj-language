#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1 && program->activity_spec_count == 1);
    const VjWorkflowNativeOperation& operation = program->operations[0];
    assert(operation.kind == VJ_WORKFLOW_OPERATION_TASK && operation.argument_count == 1 &&
           operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           operation.arguments[0].string_length == 8 &&
           std::memcmp(operation.arguments[0].string_value, "customer", 8) == 0);
    const VjWorkflowNativeActivitySpec& activity = program->activity_specs[0];
    assert(activity.host_bound && activity.parameter_count == 1 &&
           activity.parameter_type_name_lengths[0] == 8 &&
           std::memcmp(activity.parameter_type_names[0], "Customer", 8) == 0);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = [](void*, const char* name, size_t name_length,
                                 const char* type, size_t type_length,
                                 VjWorkflowArgumentSpec* out) {
        static const char value[] =
            "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
        if (!name || !type || !out || name_length != 8 || std::memcmp(name, "customer", 8) != 0 ||
            type_length != 8 || std::memcmp(type, "Customer", 8) != 0) return false;
        *out = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, sizeof(value) - 1};
        return true;
    };
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec*,
                                    const VjWorkflowActivitySpec*,
                                    const VjWorkflowArgumentSpec* arguments, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        const char expected[] =
            "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
        return arguments != nullptr && result == nullptr && count == 1 &&
               arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == sizeof(expected) - 1 &&
               std::memcmp(arguments[0].string_value, expected, sizeof(expected) - 1) == 0;
    };
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult execution = vj_workflow_native_instance_start(instance);
    assert(execution.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           execution.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
