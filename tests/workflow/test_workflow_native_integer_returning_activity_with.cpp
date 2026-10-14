#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const VjWorkflowNativeOperation& produce = program->operations[0];
    const VjWorkflowNativeOperation& consume = program->operations[1];
    assert(produce.kind == VJ_WORKFLOW_OPERATION_TASK && produce.binding_length == 7 &&
           std::memcmp(produce.binding, "produce", 7) == 0 && produce.argument_count == 1 &&
           produce.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           produce.arguments[0].integer_value == 41);
    assert(consume.kind == VJ_WORKFLOW_OPERATION_TASK && consume.binding_length == 7 &&
           std::memcmp(consume.binding, "consume", 7) == 0 && consume.argument_count == 1 &&
           consume.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           consume.arguments[0].integer_value == static_cast<int64_t>(produce.id));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec* operation,
                                    const VjWorkflowActivitySpec* activity,
                                    const VjWorkflowArgumentSpec* arguments, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        if (!operation || !activity || !arguments || count != 1) return false;
        if (std::memcmp(operation->binding, "produce", operation->binding_length) == 0) {
            assert(result != nullptr && arguments[0].integer_value == 41);
            result->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
            result->integer_value = 42;
            return true;
        }
        return result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
               arguments[0].integer_value == 42;
    };
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
