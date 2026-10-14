#include "vj/workflow_native.hpp"

#include <cassert>
#include <cmath>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool emit_output(void*, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    return name != nullptr && name_length == 6 && std::memcmp(name, "result", 6) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
           std::fabs(value->float_value - 2.5) < 1e-12;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1);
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
