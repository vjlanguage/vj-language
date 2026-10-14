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
           std::memcmp(operation.arguments[0].string_value, "payload", 7) == 0);
    const auto& activity = program->activity_specs[0];
    static const char type[] = "EnvelopeAlias<Order>";
    assert(activity.host_bound && activity.parameter_count == 1 &&
           activity.parameter_type_name_lengths[0] == sizeof(type) - 1 &&
           std::memcmp(activity.parameter_type_names[0], type, sizeof(type) - 1) == 0);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = [](void*, const char* name, size_t nl, const char* type_name, size_t tl, VjWorkflowArgumentSpec* out) {
        static const char json[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
        static const char type[] = "EnvelopeAlias<Order>";
        if (!name || !type_name || !out || nl != 7 || std::memcmp(name, "payload", 7) != 0 ||
            tl != sizeof(type) - 1 || std::memcmp(type_name, type, tl) != 0) return false;
        *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out->string_value = json; out->string_length = sizeof(json) - 1; return true;
    };
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec*, const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* args, size_t count, VjWorkflowArgumentSpec* result) {
        static const char expected[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
        return args && !result && count == 1 && args[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               args[0].string_length == sizeof(expected) - 1 && std::memcmp(args[0].string_value, expected, sizeof(expected) - 1) == 0;
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance); return 0;
}
