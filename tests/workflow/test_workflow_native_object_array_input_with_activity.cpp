#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
int main() {
    const auto* program = vj_workflow_native_generated_program(); assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && program->operation_count == 1 && program->activity_spec_count == 1);
    const auto& operation = program->operations[0]; assert(operation.kind == VJ_WORKFLOW_OPERATION_TASK && operation.argument_count == 1 && operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT && operation.arguments[0].string_length == 5 && !std::memcmp(operation.arguments[0].string_value, "items", 5));
    const auto& activity = program->activity_specs[0]; assert(activity.host_bound && activity.parameter_count == 1 && activity.parameter_type_name_lengths[0] == 8 && !std::memcmp(activity.parameter_type_names[0], "[object]", 8));
    VjWorkflowHostCallbacks callbacks{}; callbacks.resolve_input = [](void*, const char* name, size_t nl, const char* type, size_t tl, VjWorkflowArgumentSpec* out) { if (!name || !type || !out || nl != 5 || std::memcmp(name, "items", 5) || tl != 8 || std::memcmp(type, "[object]", 8)) return false; *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON; out->string_value = "[{\"value\":41},{\"value\":42}]"; out->string_length = std::strlen(out->string_value); return true; };
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec*, const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* args, size_t count, VjWorkflowArgumentSpec* result) { const char* json = "[{\"value\":41},{\"value\":42}]"; return args && !result && count == 1 && args[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && args[0].string_length == std::strlen(json) && !std::memcmp(args[0].string_value, json, args[0].string_length); };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance); const auto result = vj_workflow_native_instance_start(instance); assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID); vj_workflow_native_instance_destroy(instance); return 0;
}
