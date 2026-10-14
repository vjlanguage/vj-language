#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t output_count = 0;
    bool equal = false;
    bool different = false;
};

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr ||
        value->kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN) return false;
    if (name_length == 5 && std::memcmp(name, "equal", 5) == 0) {
        host->equal = value->boolean_value;
    } else if (name_length == 9 && std::memcmp(name, "different", 9) == 0) {
        host->different = value->boolean_value;
    } else {
        return false;
    }
    ++host->output_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 8);
    size_t equality_count = 0;
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        if (operation.kind != VJ_WORKFLOW_OPERATION_EVALUATE ||
            operation.binding == nullptr) continue;
        const bool is_equality =
            (operation.binding_length == std::strlen("__vj.workflow.binary.json.eq") &&
             std::memcmp(operation.binding, "__vj.workflow.binary.json.eq",
                         operation.binding_length) == 0) ||
            (operation.binding_length == std::strlen("__vj.workflow.binary.json.ne") &&
             std::memcmp(operation.binding, "__vj.workflow.binary.json.ne",
                         operation.binding_length) == 0);
        if (!is_equality) continue;
        assert(operation.argument_count == 2 &&
               operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
               operation.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
        ++equality_count;
    }
    assert(equality_count == 2);
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, nullptr,
        emit_output, nullptr, nullptr, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.output_count == 2 && host.equal && host.different);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
