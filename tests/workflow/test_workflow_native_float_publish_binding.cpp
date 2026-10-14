#include "vj/workflow_native.hpp"

#include <cassert>
#include <cmath>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1);
    const auto& publish = program->operations[0];
    assert(publish.kind == VJ_WORKFLOW_OPERATION_PUBLISH &&
           publish.binding_length == 9 &&
           std::memcmp(publish.binding, "published", 9) == 0 &&
           publish.argument_count == 1 &&
           publish.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           publish.arguments[0].string_length == 5 &&
           std::memcmp(publish.arguments[0].string_value, "ratio", 5) == 0);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = [](void*, const char* name, size_t name_length,
                                 const char* type, size_t type_length,
                                 VjWorkflowArgumentSpec* out) {
        if (name == nullptr || type == nullptr || out == nullptr || name_length != 5 ||
            std::memcmp(name, "ratio", 5) != 0 || type_length != 5 ||
            std::memcmp(type, "float", 5) != 0) {
            return false;
        }
        *out = VjWorkflowArgumentSpec{};
        out->kind = VJ_WORKFLOW_ARGUMENT_FLOAT;
        out->float_value = 2.5;
        return true;
    };
    callbacks.emit_publish = [](void*, const char* name, size_t name_length,
                                const VjWorkflowArgumentSpec* value) {
        return name != nullptr && name_length == 9 &&
               std::memcmp(name, "published", 9) == 0 && value != nullptr &&
               value->kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
               std::fabs(value->float_value - 2.5) < 1e-12;
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
