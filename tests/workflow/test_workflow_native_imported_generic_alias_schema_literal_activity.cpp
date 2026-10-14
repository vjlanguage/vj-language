#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    const char expected[] =
        "{\"value\":{\"id\":41},\"history\":[{\"id\":42},{\"id\":43}]}";
    return operation != nullptr && activity != nullptr && arguments != nullptr &&
           out_result == nullptr && argument_count == 1 && operation->binding_length == 7 &&
           std::memcmp(operation->binding, "consume", 7) == 0 && activity->host_bound &&
           activity->parameter_count == 1 &&
           activity->parameter_type_name_lengths[0] == std::strlen("EnvelopeAlias<Order, Order>") &&
           std::memcmp(activity->parameter_type_names[0], "EnvelopeAlias<Order, Order>",
                       activity->parameter_type_name_lengths[0]) == 0 &&
           arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           arguments[0].string_value != nullptr &&
           arguments[0].string_length == std::strlen(expected) &&
           std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1 && program->schema_count == 2);
    const VjWorkflowNativeOperation& operation = program->operations[0];
    assert(operation.kind == VJ_WORKFLOW_OPERATION_TASK && operation.argument_count == 1 &&
           operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           operation.arguments[0].string_length == std::strlen(
               "{\"value\":{\"id\":41},\"history\":[{\"id\":42},{\"id\":43}]}") );
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, execute_activity};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
