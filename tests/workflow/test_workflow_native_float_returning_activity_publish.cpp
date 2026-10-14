#include "vj/workflow_native.hpp"

#include <cassert>
#include <cmath>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const auto& task = program->operations[0];
    const auto& publish = program->operations[1];
    assert(task.kind == VJ_WORKFLOW_OPERATION_TASK && task.binding_length == 7 &&
           std::memcmp(task.binding, "produce", 7) == 0 && task.argument_count == 1 &&
           task.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
           std::fabs(task.arguments[0].float_value - 2.5) < 1e-12);
    assert(publish.kind == VJ_WORKFLOW_OPERATION_PUBLISH &&
           publish.binding_length == 9 &&
           std::memcmp(publish.binding, "published", 9) == 0 &&
           publish.argument_count == 1 &&
           publish.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           publish.arguments[0].integer_value == static_cast<int64_t>(task.id));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec* operation,
                                    const VjWorkflowActivitySpec* activity,
                                    const VjWorkflowArgumentSpec* arguments,
                                    size_t count, VjWorkflowArgumentSpec* result) {
        if (operation == nullptr || activity == nullptr || arguments == nullptr ||
            result == nullptr || count != 1 || operation->binding_length != 7 ||
            std::memcmp(operation->binding, "produce", 7) != 0 ||
            !activity->host_bound || activity->result_type_name_length != 5 ||
            std::memcmp(activity->result_type_name, "float", 5) != 0 ||
            arguments[0].kind != VJ_WORKFLOW_ARGUMENT_FLOAT ||
            std::fabs(arguments[0].float_value - 2.5) > 1e-12) {
            return false;
        }
        *result = VjWorkflowArgumentSpec{};
        result->kind = VJ_WORKFLOW_ARGUMENT_FLOAT;
        result->float_value = 4.0;
        return true;
    };
    callbacks.emit_publish = [](void*, const char* name, size_t length,
                                const VjWorkflowArgumentSpec* value) {
        return name != nullptr && length == 9 &&
               std::memcmp(name, "published", 9) == 0 && value != nullptr &&
               value->kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
               std::fabs(value->float_value - 4.0) < 1e-12;
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
