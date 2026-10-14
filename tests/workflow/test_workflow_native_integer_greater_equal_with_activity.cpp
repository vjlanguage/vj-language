#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t activity_count = 0; };

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                     const VjWorkflowActivitySpec* activity,
                     const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                     VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments == nullptr || result != nullptr || operation->binding_length != 7 ||
        std::memcmp(operation->binding, "consume", 7) != 0 || !activity->host_bound ||
        activity->parameter_count != 1 || activity->parameter_type_name_lengths[0] != 4 ||
        std::memcmp(activity->parameter_type_names[0], "bool", 4) != 0 ||
        argument_count != 1 || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN ||
        !arguments[0].boolean_value) return false;
    ++host->activity_count;
    return true;
}
}

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 3);
    const auto& helper = program->operations[0];
    assert(helper.kind == VJ_WORKFLOW_OPERATION_EVALUATE && helper.binding_length == 11 &&
           std::memcmp(helper.binding, "makePayload", 11) == 0 && helper.argument_count == 0);
    const auto& greater_equal = program->operations[1];
    assert(greater_equal.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           greater_equal.binding_length == std::strlen("__vj.workflow.binary.int.ge") &&
           std::memcmp(greater_equal.binding, "__vj.workflow.binary.int.ge",
                       greater_equal.binding_length) == 0 && greater_equal.argument_count == 2 &&
           greater_equal.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           greater_equal.arguments[0].integer_value == static_cast<int64_t>(helper.id) &&
           greater_equal.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           greater_equal.arguments[1].integer_value == 3);
    const auto& activity = program->operations[2];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 &&
           activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           activity.arguments[0].integer_value == static_cast<int64_t>(greater_equal.id));
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        execute_activity};
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.activity_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
