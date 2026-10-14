#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool emit_publish(void*, const char* name, size_t name_length,
                  const VjWorkflowArgumentSpec* value) {
    return name != nullptr && name_length == 9 && std::memcmp(name, "published", 9) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_STRING &&
           value->string_value != nullptr && value->string_length == 5 &&
           std::memcmp(value->string_value, "ready", 5) == 0;
}

}  // namespace

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1);
    const auto& publish = program->operations[0];
    assert(publish.kind == VJ_WORKFLOW_OPERATION_PUBLISH && publish.binding_length == 9 &&
           std::memcmp(publish.binding, "published", 9) == 0 && publish.argument_count == 1 &&
           publish.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_STRING &&
           publish.arguments[0].string_length == 5 &&
           std::memcmp(publish.arguments[0].string_value, "ready", 5) == 0);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.emit_publish = emit_publish;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
