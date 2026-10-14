#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t output_count = 0;
};

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr ||
        name_length != std::strlen("result") ||
        std::memcmp(name, "result", name_length) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 42) {
        return false;
    }
    ++host->output_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->operation_count == 3);
    const VjWorkflowNativeOperation& binary = program->operations[1];
    assert(binary.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           binary.binding_length == std::strlen("__vj.workflow.binary.int.add") &&
           std::memcmp(binary.binding, "__vj.workflow.binary.int.add",
                       binary.binding_length) == 0 && binary.argument_count == 2);
    assert(binary.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           binary.arguments[0].integer_value == 1 &&
           binary.arguments[0].member_path_length == std::strlen("value") &&
           std::memcmp(binary.arguments[0].member_path, "value",
                       binary.arguments[0].member_path_length) == 0 &&
           binary.arguments[0].member_type_name_length == std::strlen("int") &&
           binary.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           binary.arguments[1].integer_value == 1);

    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.emit_output = emit_output;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
