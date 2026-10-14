#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t output_count = 0; };

bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec*, size_t,
                      VjWorkflowArgumentSpec* out_result) {
    if (operation == nullptr || out_result == nullptr || operation->binding == nullptr) return false;
    const bool recognized = (operation->binding_length == 8 &&
                             std::memcmp(operation->binding, "approved", 8) == 0) ||
                            (operation->binding_length == 8 &&
                             std::memcmp(operation->binding, "fallback", 8) == 0);
    if (!recognized) return false;
    static constexpr char value[] = "{\"count\":0}";
    *out_result = VjWorkflowArgumentSpec{};
    out_result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out_result->string_value = value;
    out_result->string_length = sizeof(value) - 1;
    return true;
}

bool emit_output(void* context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    constexpr char expected_name[] = "result";
    constexpr char branch_name[] = "branchResult";
    constexpr char expected_value[] = "{\"count\":0}";
    const bool is_result = name != nullptr && name_length == sizeof(expected_name) - 1 &&
        std::memcmp(name, expected_name, sizeof(expected_name) - 1) == 0;
    const bool is_branch = name != nullptr && name_length == sizeof(branch_name) - 1 &&
        std::memcmp(name, branch_name, sizeof(branch_name) - 1) == 0;
    if (host == nullptr || name == nullptr || value == nullptr || (!is_result && !is_branch) ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
        value->string_length != sizeof(expected_value) - 1 ||
        std::memcmp(value->string_value, expected_value, sizeof(expected_value) - 1) != 0) return false;
    if (is_result) ++host->output_count;
    return true;
}
} // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    bool found_choose_result = false;
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        if (operation.kind == VJ_WORKFLOW_OPERATION_CHOOSE) {
            assert(operation.binding != nullptr && operation.binding_length == 8 &&
                   std::memcmp(operation.binding, "selected", 8) == 0);
            found_choose_result = true;
        }
    }
    assert(found_choose_result);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_output = emit_output;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
