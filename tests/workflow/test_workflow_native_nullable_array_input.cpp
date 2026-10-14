#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
bool resolve(void*, const char* name, size_t name_length, const char* type,
            size_t type_length, VjWorkflowArgumentSpec* out) {
    if (!out || name_length != 6 || std::memcmp(name, "values", 6) != 0 ||
        type_length != 6 || std::memcmp(type, "[int?]", 6) != 0) return false;
    *out = VjWorkflowArgumentSpec{};
    out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out->string_value = "[41,null,42]";
    out->string_length = 12;
    return true;
}
bool execute(void*, const VjWorkflowOperationSpec* op,
             const VjWorkflowActivitySpec* activity,
             const VjWorkflowArgumentSpec* args, size_t count,
             VjWorkflowArgumentSpec* result) {
    return op && activity && args && !result && count == 1 &&
        op->binding_length == 15 && std::memcmp(op->binding, "consumeNullable", 15) == 0 &&
        activity->parameter_count == 1 &&
        activity->parameter_type_name_lengths[0] == 6 &&
        std::memcmp(activity->parameter_type_names[0], "[int?]", 6) == 0 &&
        args[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && args[0].string_length == 12 &&
        std::memcmp(args[0].string_value, "[41,null,42]", 12) == 0;
}
}

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = resolve;
    callbacks.execute_activity = execute;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
}
