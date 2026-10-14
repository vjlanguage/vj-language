#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool resolve_input(void*, const char* name, size_t name_length, const char* type,
                  size_t type_length, VjWorkflowArgumentSpec* out) {
    if (out == nullptr || name == nullptr || type == nullptr || name_length != 5 ||
        std::memcmp(name, "value", 5) != 0 || type_length != 4 ||
        std::memcmp(type, "null", 4) != 0) {
        return false;
    }
    *out = VjWorkflowArgumentSpec{};
    out->kind = VJ_WORKFLOW_ARGUMENT_NULL;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1 && program->activity_spec_count == 1);

    const VjWorkflowNativeOperation& operation = program->operations[0];
    assert(operation.kind == VJ_WORKFLOW_OPERATION_TASK && operation.argument_count == 1 &&
           operation.arguments != nullptr &&
           operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           operation.arguments[0].input_type_name_length == 4 &&
           std::memcmp(operation.arguments[0].input_type_name, "null", 4) == 0);

    const VjWorkflowNativeActivitySpec& activity = program->activity_specs[0];
    assert(!activity.host_bound && activity.parameter_count == 1 &&
           activity.parameter_type_name_lengths[0] == 4 &&
           std::memcmp(activity.parameter_type_names[0], "null", 4) == 0);

    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = resolve_input;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
