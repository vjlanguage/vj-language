#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    return operation != nullptr && activity != nullptr && arguments != nullptr &&
           out_result == nullptr && argument_count == 1 && operation->binding_length == 7 &&
           std::memcmp(operation->binding, "consume", 7) == 0 && activity->host_bound &&
           activity->parameter_count == 1 && activity->parameter_type_name_lengths[0] == 6 &&
           std::memcmp(activity->parameter_type_names[0], "string", 6) == 0 &&
           arguments[0].kind == VJ_WORKFLOW_ARGUMENT_STRING &&
           arguments[0].string_length == 5 &&
           std::memcmp(arguments[0].string_value, "ready", 5) == 0;
}
}  // namespace

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const auto& evaluator = program->operations[0];
    assert(evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           evaluator.binding_length == std::strlen("normalize") &&
           std::memcmp(evaluator.binding, "normalize", evaluator.binding_length) == 0 &&
           evaluator.argument_count == 1 &&
           evaluator.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_STRING &&
           evaluator.arguments[0].string_length == 5 &&
           std::memcmp(evaluator.arguments[0].string_value, "ready", 5) == 0);
    const auto& activity = program->operations[1];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 &&
           activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           activity.arguments[0].integer_value == static_cast<int64_t>(evaluator.id));
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, execute_activity};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
