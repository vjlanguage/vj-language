#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t activity_count = 0;
};

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments == nullptr || out_result != nullptr || argument_count != 1 ||
        !activity->host_bound || activity->parameter_count != 1 ||
        activity->parameter_type_name_lengths[0] != 3 ||
        std::memcmp(activity->parameter_type_names[0], "int", 3) != 0 ||
        operation->binding_length != 7 ||
        std::memcmp(operation->binding, "consume", 7) != 0 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
        arguments[0].integer_value != 41) {
        return false;
    }
    ++host->activity_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const VjWorkflowNativeOperation& evaluator = program->operations[0];
    assert(evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           evaluator.binding_length >= std::strlen("::makeImportedEnvelope") &&
           std::memcmp(evaluator.binding + evaluator.binding_length -
                           std::strlen("::makeImportedEnvelope"),
                       "::makeImportedEnvelope", std::strlen("::makeImportedEnvelope")) == 0);
    const VjWorkflowNativeOperation& task = program->operations[1];
    assert(task.kind == VJ_WORKFLOW_OPERATION_TASK && task.argument_count == 1 &&
           task.arguments != nullptr);
    const VjWorkflowArgumentSpec& argument = task.arguments[0];
    assert(argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           argument.integer_value == 1 &&
           argument.member_path_length == 5 &&
           std::memcmp(argument.member_path, "value", 5) == 0 &&
           argument.member_type_name_length == 3 &&
           std::memcmp(argument.member_type_name, "int", 3) == 0);
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        execute_activity};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == 0 && host.activity_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
