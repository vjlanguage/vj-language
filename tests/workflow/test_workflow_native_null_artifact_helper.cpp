#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

bool emit_artifact(void*, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    return name != nullptr && length == 8 && std::memcmp(name, "packaged", 8) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_NULL;
}

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const auto& evaluator = program->operations[0];
    const auto& artifact = program->operations[1];
    assert(evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           evaluator.binding_length == 8 && std::memcmp(evaluator.binding, "makeNull", 8) == 0 &&
           evaluator.argument_count == 1 &&
           evaluator.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           evaluator.arguments[0].integer_value == 41);
    assert(artifact.kind == VJ_WORKFLOW_OPERATION_ARTIFACT &&
           artifact.binding_length == 8 && std::memcmp(artifact.binding, "packaged", 8) == 0 &&
           artifact.argument_count == 1 &&
           artifact.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           artifact.arguments[0].integer_value == static_cast<int64_t>(evaluator.id));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.emit_artifact = emit_artifact;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
