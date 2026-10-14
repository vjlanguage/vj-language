#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host { size_t activities = 0; size_t outputs = 0; };

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t count,
                      VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    static const char json[] = "{\"value\":41,\"children\":null}";
    if (host == nullptr || operation == nullptr || activity == nullptr || arguments == nullptr ||
        result == nullptr || count != 1 || operation->binding_length != 7 ||
        std::memcmp(operation->binding, "produce", 7) != 0 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || arguments[0].integer_value != 41 ||
        activity->result_type_name_length != 5 ||
        std::memcmp(activity->result_type_name, "Tree?", 5) != 0) {
        return false;
    }
    *result = VjWorkflowArgumentSpec{};
    result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    result->string_value = json;
    result->string_length = sizeof(json) - 1;
    ++host->activities;
    return true;
}

bool emit_output(void* raw, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    static const char expected[] = "{\"value\":41,\"children\":null}";
    if (host == nullptr || name == nullptr || value == nullptr || length != 8 ||
        std::memcmp(name, "selected", 8) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_value == nullptr || value->string_length != sizeof(expected) - 1 ||
        std::memcmp(value->string_value, expected, sizeof(expected) - 1) != 0) {
        return false;
    }
    ++host->outputs;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2 &&
           program->operations[0].kind == VJ_WORKFLOW_OPERATION_TASK &&
           program->operations[1].kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           program->operations[1].arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           program->operations[1].arguments[0].integer_value ==
               static_cast<int64_t>(program->operations[0].id));
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_output = emit_output;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.activities == 1 &&
           host.outputs == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
