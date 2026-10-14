#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1 && program->activity_spec_count == 1);
    const auto& operation = program->operations[0];
    assert(operation.kind == VJ_WORKFLOW_OPERATION_TASK && operation.argument_count == 1 &&
           operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           operation.arguments[0].string_length == 7 &&
           !std::memcmp(operation.arguments[0].string_value, "payload", 7));
    const auto& activity = program->activity_specs[0];
    assert(activity.host_bound && activity.parameter_count == 1 &&
           activity.parameter_type_name_lengths[0] == 3 &&
           !std::memcmp(activity.parameter_type_names[0], "any", 3));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = [](void*, const char* name, size_t name_length, const char* type,
                                 size_t type_length, VjWorkflowArgumentSpec* out) {
        if (!name || !type || !out || name_length != 7 || std::memcmp(name, "payload", 7) ||
            type_length != 3 || std::memcmp(type, "any", 3)) return false;
        *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out->string_value = "{\"orderId\":41,\"tags\":[\"priority\"]}";
        out->string_length = std::strlen(out->string_value); return true;
    };
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec*,
                                    const VjWorkflowActivitySpec* activity,
                                    const VjWorkflowArgumentSpec* args, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        return activity && args && !result && count == 1 && args[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               activity->parameter_type_name_lengths[0] == 3 &&
               !std::memcmp(activity->parameter_type_names[0], "any", 3);
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance); return 0;
}
