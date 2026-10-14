#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const auto& evaluator = program->operations[0];
    assert(evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           evaluator.binding_length == std::strlen("makeObject") &&
           !std::memcmp(evaluator.binding, "makeObject", evaluator.binding_length));
    const auto& activity = program->operations[1];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 &&
           activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec*,
                                    const VjWorkflowActivitySpec* activity,
                                    const VjWorkflowArgumentSpec* arguments, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        const char expected[] = "{\"value\":42}";
        return activity && arguments && !result && count == 1 &&
               activity->parameter_type_name_lengths[0] == 7 &&
               !std::memcmp(activity->parameter_type_names[0], "object?", 7) &&
               arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && arguments[0].string_value &&
               arguments[0].string_length == std::strlen(expected) &&
               !std::memcmp(arguments[0].string_value, expected, arguments[0].string_length);
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance);
    auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance); return 0;
}
