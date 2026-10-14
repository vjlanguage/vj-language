#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const auto& evaluator = program->operations[0];
    const auto& output = program->operations[1];
    assert(evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           evaluator.binding_length == 9 &&
           std::memcmp(evaluator.binding, "makeArray", 9) == 0 &&
           evaluator.argument_count == 1 &&
           evaluator.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_STRING &&
           evaluator.arguments[0].string_length == 5 &&
           std::memcmp(evaluator.arguments[0].string_value, "ready", 5) == 0);
    assert(output.kind == VJ_WORKFLOW_OPERATION_OUTPUT && output.binding_length == 8 &&
           std::memcmp(output.binding, "selected", 8) == 0 && output.argument_count == 1 &&
           output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           output.arguments[0].integer_value == static_cast<int64_t>(evaluator.id));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.emit_output = [](void*, const char* name, size_t length,
                               const VjWorkflowArgumentSpec* value) {
        static constexpr char expected[] = "[\"ready\",\"done\"]";
        return name && length == 8 && std::memcmp(name, "selected", 8) == 0 && value &&
               value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value &&
               value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected,
                           sizeof(expected) - 1) == 0;
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
