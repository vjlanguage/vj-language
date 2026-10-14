#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t activity_count = 0; };
bool execute_activity(void* raw, const VjWorkflowOperationSpec* op,
                     const VjWorkflowActivitySpec* activity,
                     const VjWorkflowArgumentSpec* args, size_t count,
                     VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    if (!host || !op || !activity || !args || result != nullptr || op->binding_length != 7 ||
        std::memcmp(op->binding, "consume", 7) != 0 || !activity->host_bound ||
        activity->parameter_count != 1 || activity->parameter_type_name_lengths[0] != 5 ||
        std::memcmp(activity->parameter_type_names[0], "float", 5) != 0 || count != 1 ||
        args[0].kind != VJ_WORKFLOW_ARGUMENT_FLOAT || args[0].float_value != 5.0) return false;
    ++host->activity_count; return true;
}
}

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && program->operation_count == 4);
    const auto& helper = program->operations[0];
    assert(helper.kind == VJ_WORKFLOW_OPERATION_EVALUATE && helper.binding_length == 11 &&
           std::memcmp(helper.binding, "makePayload", 11) == 0 && helper.argument_count == 0);
    const auto& cast = program->operations[1];
    assert(cast.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           cast.binding_length == std::strlen("__vj.workflow.cast.int_to_float") &&
           std::memcmp(cast.binding, "__vj.workflow.cast.int_to_float", cast.binding_length) == 0 &&
           cast.argument_count == 1 && cast.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           cast.arguments[0].integer_value == 2);
    const auto& multiply = program->operations[2];
    assert(multiply.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           multiply.binding_length == std::strlen("__vj.workflow.binary.float.mul") &&
           std::memcmp(multiply.binding, "__vj.workflow.binary.float.mul", multiply.binding_length) == 0 &&
           multiply.argument_count == 2 && multiply.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           multiply.arguments[0].integer_value == static_cast<int64_t>(helper.id) &&
           multiply.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           multiply.arguments[1].integer_value == static_cast<int64_t>(cast.id));
    const auto& activity = program->operations[3];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 &&
           activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           activity.arguments[0].integer_value == static_cast<int64_t>(multiply.id));
    Host host; const VjWorkflowHostCallbacks callbacks{nullptr, nullptr, &host, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, execute_activity};
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.activity_count == 1);
    vj_workflow_native_instance_destroy(instance); return 0;
}
