#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const auto& evaluator = program->operations[0];
    const auto& output = program->operations[1];
    assert(evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           evaluator.binding_length == 12 &&
           std::memcmp(evaluator.binding, "makeCustomer", 12) == 0 &&
           evaluator.argument_count == 1 &&
           evaluator.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           evaluator.arguments[0].integer_value == 41);
    assert(output.kind == VJ_WORKFLOW_OPERATION_OUTPUT && output.binding_length == 6 &&
           std::memcmp(output.binding, "result", 6) == 0 && output.argument_count == 1 &&
           output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           output.arguments[0].integer_value == static_cast<int64_t>(evaluator.id));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.emit_output = [](void*, const char* name, size_t length,
                                const VjWorkflowArgumentSpec* value) {
        static constexpr char expected[] =
            "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"ready\"]}";
        return name != nullptr && length == 6 && std::memcmp(name, "result", 6) == 0 &&
               value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto execution = vj_workflow_native_instance_start(instance);
    assert(execution.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           execution.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
