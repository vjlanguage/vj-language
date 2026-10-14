#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool resolve_input(void*, const char* name, size_t name_length, const char* type,
                  size_t type_length, VjWorkflowArgumentSpec* out) {
    if (name == nullptr || type == nullptr || out == nullptr || name_length != 7 ||
        std::memcmp(name, "enabled", 7) != 0 || type_length != 4 ||
        std::memcmp(type, "bool", 4) != 0) return false;
    *out = VjWorkflowArgumentSpec{};
    out->kind = VJ_WORKFLOW_ARGUMENT_BOOLEAN;
    out->boolean_value = true;
    return true;
}

bool emit_artifact(void*, const char* name, size_t name_length,
                   const VjWorkflowArgumentSpec* value) {
    return name != nullptr && name_length == 8 && std::memcmp(name, "packaged", 8) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN &&
           value->boolean_value;
}

}  // namespace

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1);
    const auto& artifact = program->operations[0];
    assert(artifact.kind == VJ_WORKFLOW_OPERATION_ARTIFACT && artifact.binding_length == 8 &&
           std::memcmp(artifact.binding, "packaged", 8) == 0 && artifact.argument_count == 1 &&
           artifact.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           artifact.arguments[0].string_length == 7 &&
           std::memcmp(artifact.arguments[0].string_value, "enabled", 7) == 0);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = resolve_input;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
