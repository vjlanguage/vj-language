#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool emit_output(void*, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    constexpr const char expected[] = "ready";
    return name != nullptr && name_length == 6 && std::memcmp(name, "result", 6) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_STRING &&
           value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
           std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
}

}  // namespace

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1);
    const auto& output = program->operations[0];
    assert(output.kind == VJ_WORKFLOW_OPERATION_OUTPUT && output.binding_length == 6 &&
           std::memcmp(output.binding, "result", 6) == 0 && output.argument_count == 1 &&
           output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_STRING &&
           output.arguments[0].string_length == 5 &&
           std::memcmp(output.arguments[0].string_value, "ready", 5) == 0);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.emit_output = emit_output;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
