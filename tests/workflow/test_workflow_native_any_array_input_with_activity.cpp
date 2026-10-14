#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
int main() {
    const auto* program = vj_workflow_native_generated_program(); assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && program->operation_count == 1 && program->activity_spec_count == 1);
    const auto& operation = program->operations[0]; assert(operation.kind == VJ_WORKFLOW_OPERATION_TASK && operation.argument_count == 1 && operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT && operation.arguments[0].string_length == 5 && !std::memcmp(operation.arguments[0].string_value, "items", 5));
    const auto& activity = program->activity_specs[0]; assert(activity.host_bound && activity.parameter_count == 1 && activity.parameter_type_name_lengths[0] == 5 && !std::memcmp(activity.parameter_type_names[0], "[any]", 5));
    VjWorkflowHostCallbacks callbacks{}; callbacks.resolve_input = [](void*, const char* name, size_t nl, const char* type, size_t tl, VjWorkflowArgumentSpec* out) { if (!name || !type || !out || nl != 5 || std::memcmp(name, "items", 5) || tl != 5 || std::memcmp(type, "[any]", 5)) return false; *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON; out->string_value = "[41,\"ready\",true,null]"; out->string_length = std::strlen(out->string_value); return true; };
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec*, const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* args, size_t count, VjWorkflowArgumentSpec* result) { const char* json = "[41,\"ready\",true,null]"; return args && !result && count == 1 && args[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && args[0].string_length == std::strlen(json) && !std::memcmp(args[0].string_value, json, args[0].string_length); };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance); const auto result = vj_workflow_native_instance_start(instance); assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID); vj_workflow_native_instance_destroy(instance); return 0;
}
