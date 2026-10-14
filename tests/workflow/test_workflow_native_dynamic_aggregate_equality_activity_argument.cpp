#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

#if defined(VJ_EXPECT_DYNAMIC_AGGREGATE_INEQUALITY)
constexpr const char* kExpectedBinding = "__vj.workflow.binary.json.ne";
constexpr const char* kExpectedSecondBinding = "makeDifferent";
constexpr bool kExpectedBooleanValue = true;
#else
constexpr const char* kExpectedBinding = "__vj.workflow.binary.json.eq";
constexpr const char* kExpectedSecondBinding = "makeSecond";
constexpr bool kExpectedBooleanValue = true;
#endif

struct Host {
    size_t input_count = 0;
    size_t activity_count = 0;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || type_name == nullptr || out_value == nullptr) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 8 && std::memcmp(name, "position", 8) == 0 &&
        type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 5 && std::memcmp(name, "field", 5) == 0 &&
               type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "customer";
        out_value->string_length = 8;
    } else {
        return false;
    }
    ++host->input_count;
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || activity == nullptr || arguments == nullptr ||
        out_result != nullptr || argument_count != 1 || operation->binding_length != 7 ||
        std::memcmp(operation->binding, "consume", 7) != 0 || !activity->host_bound ||
        activity->parameter_count != 1 || activity->parameter_type_name_lengths[0] != 4 ||
        std::memcmp(activity->parameter_type_names[0], "bool", 4) != 0 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN ||
        arguments[0].boolean_value != kExpectedBooleanValue) {
        return false;
    }
    ++host->activity_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 4);
    const VjWorkflowNativeOperation& first = program->operations[0];
    const VjWorkflowNativeOperation& second = program->operations[1];
    const VjWorkflowNativeOperation& equality = program->operations[2];
    assert(first.kind == VJ_WORKFLOW_OPERATION_EVALUATE && first.binding_length == 9 &&
           std::memcmp(first.binding, "makeFirst", 9) == 0);
    assert(second.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           second.binding_length == std::strlen(kExpectedSecondBinding) &&
           std::memcmp(second.binding, kExpectedSecondBinding,
                       second.binding_length) == 0);
    assert(equality.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           equality.binding_length == std::strlen(kExpectedBinding) &&
           std::memcmp(equality.binding, kExpectedBinding,
                       equality.binding_length) == 0 && equality.argument_count == 2 &&
           equality.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           equality.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           equality.arguments[0].integer_value == static_cast<int64_t>(first.id) &&
           equality.arguments[1].integer_value == static_cast<int64_t>(second.id));
    const VjWorkflowNativeOperation& activity = program->operations[3];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.binding_length == 7 &&
           std::memcmp(activity.binding, "consume", 7) == 0 && activity.argument_count == 1 &&
           activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           activity.arguments[0].integer_value == static_cast<int64_t>(equality.id));

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        nullptr, nullptr, nullptr, execute_activity};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 4 &&
           host.activity_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
