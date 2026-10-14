#include "vj/workflow_native.hpp"

#include <cassert>
#include <cmath>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1 && program->activity_spec_count == 1);
    const VjWorkflowNativeOperation& operation = program->operations[0];
    assert(operation.kind == VJ_WORKFLOW_OPERATION_TASK && operation.argument_count == 1 &&
           operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
           std::fabs(operation.arguments[0].float_value - 2.5) < 1e-12 &&
           operation.binding_length == 7 && std::memcmp(operation.binding, "consume", 7) == 0);
    const VjWorkflowNativeActivitySpec& activity = program->activity_specs[0];
    assert(activity.host_bound && activity.parameter_count == 1 &&
           activity.parameter_type_name_lengths[0] == 5 &&
           std::memcmp(activity.parameter_type_names[0], "float", 5) == 0);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec* op,
                                    const VjWorkflowActivitySpec*,
                                    const VjWorkflowArgumentSpec* arguments,
                                    size_t argument_count,
                                    VjWorkflowArgumentSpec* out_result) {
        return op != nullptr && arguments != nullptr && argument_count == 1 &&
               out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
               std::fabs(arguments[0].float_value - 2.5) < 1e-12;
    };
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
