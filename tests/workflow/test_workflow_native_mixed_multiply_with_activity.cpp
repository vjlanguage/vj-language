#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t input_count = 0; size_t activity_count = 0; };

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || type_name == nullptr || out_value == nullptr ||
        name_length != 7 || std::memcmp(name, "orderId", 7) != 0 ||
        type_name_length != 3 || std::memcmp(type_name, "int", 3) != 0) return false;
    *out_value = VjWorkflowArgumentSpec{};
    out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    out_value->integer_value = 28;
    ++host->input_count;
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || activity == nullptr || arguments == nullptr ||
        out_result != nullptr || operation->binding_length != 7 ||
        std::memcmp(operation->binding, "consume", 7) != 0 || !activity->host_bound ||
        activity->parameter_count != 1 || activity->parameter_type_name_lengths[0] != 5 ||
        std::memcmp(activity->parameter_type_names[0], "float", 5) != 0 || argument_count != 1 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_FLOAT || arguments[0].float_value != 42.0) return false;
    ++host->activity_count;
    return true;
}
}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 3);
    const VjWorkflowNativeOperation& cast = program->operations[0];
    assert(cast.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           cast.binding_length == std::strlen("__vj.workflow.cast.int_to_float") &&
           std::memcmp(cast.binding, "__vj.workflow.cast.int_to_float", cast.binding_length) == 0 &&
           cast.argument_count == 1 && cast.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT);
    const VjWorkflowNativeOperation& multiply = program->operations[1];
    assert(multiply.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           multiply.binding_length == std::strlen("__vj.workflow.binary.float.mul") &&
           std::memcmp(multiply.binding, "__vj.workflow.binary.float.mul", multiply.binding_length) == 0 &&
           multiply.argument_count == 2 &&
           multiply.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           multiply.arguments[0].integer_value == static_cast<int64_t>(cast.id) &&
           multiply.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
           multiply.arguments[1].float_value == 1.5);
    const VjWorkflowNativeOperation& activity = program->operations[2];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 &&
           activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           activity.arguments[0].integer_value == static_cast<int64_t>(multiply.id));
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        nullptr, nullptr, nullptr, execute_activity};
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 1 &&
           host.activity_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
