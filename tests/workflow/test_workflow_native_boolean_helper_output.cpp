#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool emit_output(void*, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    return name != nullptr && name_length == 6 && std::memcmp(name, "result", 6) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN &&
           value->boolean_value;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const auto& helper = program->operations[0];
    assert(helper.kind == VJ_WORKFLOW_OPERATION_EVALUATE && helper.binding_length == 7 &&
           std::memcmp(helper.binding, "isReady", 7) == 0 && helper.argument_count == 1 &&
           helper.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           helper.arguments[0].integer_value == 41);
    const auto& output = program->operations[1];
    assert(output.kind == VJ_WORKFLOW_OPERATION_OUTPUT && output.binding_length == 6 &&
           std::memcmp(output.binding, "result", 6) == 0 && output.argument_count == 1 &&
           output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           output.arguments[0].integer_value == static_cast<int64_t>(helper.id));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.emit_output = emit_output;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
