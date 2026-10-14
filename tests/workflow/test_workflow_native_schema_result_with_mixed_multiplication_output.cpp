#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t output_count = 0; };

bool emit_output(void* raw, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || name == nullptr || value == nullptr || name_length != 6 ||
        std::memcmp(name, "result", 6) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_FLOAT ||
        value->float_value != 61.5) return false;
    ++host->output_count;
    return true;
}
}

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 4);
    const auto& helper = program->operations[0];
    assert(helper.kind == VJ_WORKFLOW_OPERATION_EVALUATE && helper.binding_length == 11 &&
           std::memcmp(helper.binding, "makePayload", 11) == 0 && helper.argument_count == 0);
    const auto& cast = program->operations[1];
    assert(cast.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           cast.binding_length == std::strlen("__vj.workflow.cast.int_to_float") &&
           std::memcmp(cast.binding, "__vj.workflow.cast.int_to_float", cast.binding_length) == 0 &&
           cast.argument_count == 1 && cast.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           cast.arguments[0].integer_value == static_cast<int64_t>(helper.id));
    const auto& multiply = program->operations[2];
    assert(multiply.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           multiply.binding_length == std::strlen("__vj.workflow.binary.float.mul") &&
           std::memcmp(multiply.binding, "__vj.workflow.binary.float.mul", multiply.binding_length) == 0 &&
           multiply.argument_count == 2 && multiply.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           multiply.arguments[0].integer_value == static_cast<int64_t>(cast.id) &&
           multiply.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_FLOAT && multiply.arguments[1].float_value == 1.5);
    const auto& output = program->operations[3];
    assert(output.kind == VJ_WORKFLOW_OPERATION_OUTPUT && output.binding_length == 6 &&
           std::memcmp(output.binding, "result", 6) == 0 && output.argument_count == 1 &&
           output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           output.arguments[0].integer_value == static_cast<int64_t>(multiply.id));
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, nullptr, emit_output, nullptr, nullptr,
        nullptr};
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
