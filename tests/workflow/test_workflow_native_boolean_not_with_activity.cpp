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
        name_length != 7 || std::memcmp(name, "enabled", 7) != 0 ||
        type_name_length != 4 || std::memcmp(type_name, "bool", 4) != 0) return false;
    *out_value = VjWorkflowArgumentSpec{};
    out_value->kind = VJ_WORKFLOW_ARGUMENT_BOOLEAN;
    out_value->boolean_value = false;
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
        activity->parameter_count != 1 || activity->parameter_type_name_lengths[0] != 4 ||
        std::memcmp(activity->parameter_type_names[0], "bool", 4) != 0 || argument_count != 1 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN || !arguments[0].boolean_value) return false;
    ++host->activity_count;
    return true;
}
}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 3);
    const VjWorkflowNativeOperation& unary = program->operations[0];
    assert(unary.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           unary.binding_length == std::strlen("__vj.workflow.unary.bool.not") &&
           std::memcmp(unary.binding, "__vj.workflow.unary.bool.not", unary.binding_length) == 0 &&
           unary.argument_count == 1 && unary.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT);
    const VjWorkflowNativeOperation& logical = program->operations[1];
    assert(logical.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           logical.binding_length == std::strlen("__vj.workflow.binary.bool.or") &&
           std::memcmp(logical.binding, "__vj.workflow.binary.bool.or", logical.binding_length) == 0 &&
           logical.argument_count == 2 &&
           logical.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           logical.arguments[0].integer_value == static_cast<int64_t>(unary.id) &&
           logical.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN);
    const VjWorkflowNativeOperation& activity = program->operations[2];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 &&
           activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           activity.arguments[0].integer_value == static_cast<int64_t>(logical.id));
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
