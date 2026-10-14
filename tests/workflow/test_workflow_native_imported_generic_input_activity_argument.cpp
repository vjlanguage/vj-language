#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
namespace {
bool resolve_input(void*, const char* name, size_t name_length, const char* type_name, size_t type_name_length, VjWorkflowArgumentSpec* out_value) {
    const char type[] = "Envelope<Order>";
    static const char json[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
    if (name == nullptr || type_name == nullptr || out_value == nullptr || name_length != 7 || std::memcmp(name, "payload", 7) != 0 || type_name_length != std::strlen(type) || std::memcmp(type_name, type, type_name_length) != 0) return false;
    *out_value = VjWorkflowArgumentSpec{}; out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON; out_value->string_value = json; out_value->string_length = std::strlen(json); return true;
}
bool execute_activity(void*, const VjWorkflowOperationSpec* operation, const VjWorkflowActivitySpec* activity, const VjWorkflowArgumentSpec* arguments, size_t count, VjWorkflowArgumentSpec* result) {
    const char expected[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
    return operation != nullptr && activity != nullptr && arguments != nullptr && result == nullptr && count == 1 && operation->binding_length == 7 && std::memcmp(operation->binding, "consume", 7) == 0 && activity->host_bound && activity->parameter_count == 1 && activity->parameter_type_name_lengths[0] == std::strlen("ImportedEnvelope<Order>") && std::memcmp(activity->parameter_type_names[0], "ImportedEnvelope<Order>", activity->parameter_type_name_lengths[0]) == 0 && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && arguments[0].string_value != nullptr && arguments[0].string_length == std::strlen(expected) && std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0;
}
}
int main() { const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program(); assert(program != nullptr && program->operation_count == 1 && program->operations[0].kind == VJ_WORKFLOW_OPERATION_TASK && program->operations[0].argument_count == 1 && program->operations[0].arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT); VjWorkflowHostCallbacks callbacks{}; callbacks.resolve_input = resolve_input; callbacks.execute_activity = execute_activity; VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance != nullptr); const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance); assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID); vj_workflow_native_instance_destroy(instance); return 0; }
