#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
bool emit_output(void*, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    static const char expected[] =
        "{\"value\":41,\"children\":null}";
    return name != nullptr && length == 8 && std::memcmp(name, "selected", 8) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
           std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
}
}

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2 &&
           program->operations[0].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           program->operations[1].kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           program->operations[1].arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           program->operations[1].arguments[0].integer_value ==
               static_cast<int64_t>(program->operations[0].id));
    const VjWorkflowHostCallbacks callbacks{nullptr, nullptr, nullptr, nullptr, nullptr,
                                            nullptr, emit_output, nullptr, nullptr, nullptr};
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
