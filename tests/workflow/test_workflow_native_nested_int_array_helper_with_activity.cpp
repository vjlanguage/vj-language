#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const auto& evaluator = program->operations[0];
    const auto& activity = program->operations[1];
    assert(evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           evaluator.binding_length == 10 && std::memcmp(evaluator.binding, "makeMatrix", 10) == 0 &&
           evaluator.argument_count == 1 && evaluator.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           evaluator.arguments[0].integer_value == 41);
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 &&
           activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec* operation,
                                    const VjWorkflowActivitySpec* spec,
                                    const VjWorkflowArgumentSpec* arguments, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        static constexpr char expected[] = "[[41,42],[43,44]]";
        return operation && spec && arguments && result == nullptr && count == 1 &&
               operation->binding_length == 7 && std::memcmp(operation->binding, "consume", 7) == 0 &&
               spec->parameter_count == 1 && spec->parameter_type_name_lengths[0] == 7 &&
               std::memcmp(spec->parameter_type_names[0], "[[int]]", 7) == 0 &&
               arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && arguments[0].string_value &&
               arguments[0].string_length == sizeof(expected) - 1 &&
               std::memcmp(arguments[0].string_value, expected, sizeof(expected) - 1) == 0;
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
