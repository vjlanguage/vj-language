#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t count,
                      VjWorkflowArgumentSpec* result) {
    if (operation == nullptr || activity == nullptr || arguments == nullptr ||
        result == nullptr || count != 1 || operation->binding_length != 13 ||
        std::memcmp(operation->binding, "produceString", 13) != 0 ||
        !activity->host_bound || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
        arguments[0].integer_value != 2 || activity->result_type_name_length != 6 ||
        std::memcmp(activity->result_type_name, "string", 6) != 0) {
        return false;
    }
    *result = VjWorkflowArgumentSpec{};
    result->kind = VJ_WORKFLOW_ARGUMENT_STRING;
    result->string_value = "ready";
    result->string_length = 5;
    return true;
}

bool emit_artifact(void*, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    return name != nullptr && length == 8 && std::memcmp(name, "packaged", 8) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_STRING &&
           value->string_value != nullptr && value->string_length == 5 &&
           std::memcmp(value->string_value, "ready", 5) == 0;
}

}  // namespace

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const auto& task = program->operations[0];
    assert(task.kind == VJ_WORKFLOW_OPERATION_TASK && task.binding_length == 13 &&
           std::memcmp(task.binding, "produceString", 13) == 0 &&
           task.argument_count == 1 &&
           task.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           task.arguments[0].integer_value == 2);
    const auto& artifact = program->operations[1];
    assert(artifact.kind == VJ_WORKFLOW_OPERATION_ARTIFACT &&
           artifact.binding_length == 8 && std::memcmp(artifact.binding, "packaged", 8) == 0 &&
           artifact.argument_count == 1 &&
           artifact.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           artifact.arguments[0].integer_value == static_cast<int64_t>(task.id));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = execute_activity;
    callbacks.emit_artifact = emit_artifact;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
