#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool emit_publish(void*, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    return name != nullptr && length == 13 && std::memcmp(name, "textPublished", 13) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_STRING &&
           value->string_value != nullptr && value->string_length == 5 &&
           std::memcmp(value->string_value, "hello", 5) == 0;
}

}  // namespace

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    assert(program->operations[0].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           program->operations[1].kind == VJ_WORKFLOW_OPERATION_PUBLISH &&
           program->operations[1].binding_length == 13 &&
           std::memcmp(program->operations[1].binding, "textPublished", 13) == 0 &&
           program->operations[1].argument_count == 1 &&
           program->operations[1].arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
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
