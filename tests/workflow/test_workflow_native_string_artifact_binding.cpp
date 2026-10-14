#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1);
    const auto& artifact = program->operations[0];
    assert(artifact.kind == VJ_WORKFLOW_OPERATION_ARTIFACT && artifact.binding_length == 8 &&
           std::memcmp(artifact.binding, "packaged", 8) == 0 && artifact.argument_count == 1 &&
           artifact.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           artifact.arguments[0].string_length == 7 &&
           std::memcmp(artifact.arguments[0].string_value, "message", 7) == 0);

    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = [](void*, const char* name, size_t name_length,
                                 const char* type, size_t type_length,
                                 VjWorkflowArgumentSpec* out) {
        if (name == nullptr || type == nullptr || out == nullptr || name_length != 7 ||
            std::memcmp(name, "message", 7) != 0 || type_length != 6 ||
            std::memcmp(type, "string", 6) != 0) {
            return false;
        }
        *out = VjWorkflowArgumentSpec{};
        out->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out->string_value = "ready";
        out->string_length = 5;
        return true;
    };
    callbacks.emit_artifact = [](void*, const char* name, size_t length,
                                 const VjWorkflowArgumentSpec* value) {
        return name != nullptr && length == 8 && std::memcmp(name, "packaged", 8) == 0 &&
               value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_STRING &&
               value->string_value != nullptr && value->string_length == 5 &&
               std::memcmp(value->string_value, "ready", 5) == 0;
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
