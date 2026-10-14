#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1);
    const auto& artifact = program->operations[0];
    assert(artifact.kind == VJ_WORKFLOW_OPERATION_ARTIFACT && artifact.binding_length == 8 &&
           std::memcmp(artifact.binding, "packaged", 8) == 0 && artifact.argument_count == 1 &&
           artifact.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           artifact.arguments[0].string_length == 8 &&
           std::memcmp(artifact.arguments[0].string_value, "customer", 8) == 0);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = [](void*, const char* name, size_t name_length,
                                 const char* type, size_t type_length,
                                 VjWorkflowArgumentSpec* out) {
        static const char json[] =
            "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
        if (!name || !type || !out || name_length != 8 || std::memcmp(name, "customer", 8) != 0 ||
            type_length != 8 || std::memcmp(type, "Customer", 8) != 0) return false;
        *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out->string_value = json; out->string_length = sizeof(json) - 1; return true;
    };
    callbacks.emit_artifact = [](void*, const char* name, size_t name_length,
                                 const VjWorkflowArgumentSpec* value) {
        static const char expected[] =
            "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
        return name && name_length == 8 && std::memcmp(name, "packaged", 8) == 0 && value &&
               value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance); return 0;
}
