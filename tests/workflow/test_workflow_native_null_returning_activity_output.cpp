#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
namespace {
bool execute_activity(void*, const VjWorkflowOperationSpec* op, const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* args, size_t count, VjWorkflowArgumentSpec* result) {
    if (!op || !activity || !args || !result || count != 1 || op->binding_length != 11 ||
        std::memcmp(op->binding, "produceNull", 11) != 0 ||
        args[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || args[0].integer_value != 2 ||
        activity->result_type_name_length != 4 || std::memcmp(activity->result_type_name, "null", 4) != 0) return false;
    *result = VjWorkflowArgumentSpec{}; result->kind = VJ_WORKFLOW_ARGUMENT_NULL; return true;
}
bool emit_output(void*, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    return name && length == 6 && std::memcmp(name, "result", 6) == 0 && value && value->kind == VJ_WORKFLOW_ARGUMENT_NULL;
}
}
int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && program->operation_count == 2);
    const auto& task = program->operations[0]; const auto& output = program->operations[1];
    assert(task.kind == VJ_WORKFLOW_OPERATION_TASK && task.binding_length == 11 &&
           std::memcmp(task.binding, "produceNull", 11) == 0 && task.argument_count == 1 &&
           task.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER && task.arguments[0].integer_value == 2);
    assert(output.kind == VJ_WORKFLOW_OPERATION_OUTPUT && output.binding_length == 6 &&
           std::memcmp(output.binding, "result", 6) == 0 && output.argument_count == 1 &&
           output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           output.arguments[0].integer_value == static_cast<int64_t>(task.id));
    VjWorkflowHostCallbacks callbacks{}; callbacks.execute_activity = execute_activity; callbacks.emit_output = emit_output;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance); return 0;
}
