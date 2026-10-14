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

bool emit_publish(void*, const char* name, size_t name_length,
                  const VjWorkflowArgumentSpec* value) {
    return name != nullptr && name_length == 9 && std::memcmp(name, "published", 9) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN &&
           value->boolean_value;
}

}  // namespace

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1);
    const auto& publish = program->operations[0];
    assert(publish.kind == VJ_WORKFLOW_OPERATION_PUBLISH && publish.binding_length == 9 &&
           std::memcmp(publish.binding, "published", 9) == 0 && publish.argument_count == 1 &&
           publish.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           publish.arguments[0].string_length == 7 &&
           std::memcmp(publish.arguments[0].string_value, "enabled", 7) == 0);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = resolve_input;
    callbacks.emit_publish = emit_publish;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
