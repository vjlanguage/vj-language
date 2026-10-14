#include "vj/workflow_native.hpp"
#include "dynamic_result_test_helpers.h"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t input_count = 0;
    size_t activity_count = 0;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || out_value == nullptr || name == nullptr || type_name == nullptr ||
        type_name_length != 6 || std::memcmp(type_name, "string", 6) != 0) return false;
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 5 && std::memcmp(name, "first", 5) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "groups";
        out_value->string_length = 6;
    } else if (name_length == 6 && std::memcmp(name, "second", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "ready";
        out_value->string_length = 5;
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
    const char expected[] = "{\"value\":42,\"label\":\"ready\"}";
    if (host == nullptr || operation == nullptr || activity == nullptr || arguments == nullptr ||
        out_result != nullptr || argument_count != 1 || operation->binding_length != 7 ||
        std::memcmp(operation->binding, "consume", 7) != 0 || !activity->host_bound ||
        activity->parameter_count != 1 || activity->parameter_type_name_lengths[0] != 3 ||
        std::memcmp(activity->parameter_type_names[0], "any", 3) != 0 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON || arguments[0].string_value == nullptr ||
        arguments[0].string_length != std::strlen(expected) ||
        std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) != 0) {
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
    assert(evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE && evaluator.binding_length == 12 &&
           std::memcmp(evaluator.binding, "makeEnvelope", 12) == 0 &&
           evaluator.argument_count == 0);
    const VjWorkflowNativeOperation& activity = program->operations[1];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.binding_length == 7 &&
           std::memcmp(activity.binding, "consume", 7) == 0 && activity.argument_count == 1 &&
           activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           activity.arguments[0].integer_value == static_cast<int64_t>(evaluator.id) &&
           activity.arguments[0].member_path_length == 7 &&
           std::memcmp(activity.arguments[0].member_path, "payload", 7) == 0);
    assert_dynamic_result_selector(activity.arguments[0], 0,
                                   VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "first");
    assert_dynamic_result_selector(activity.arguments[0], 1,
                                   VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "second");

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        nullptr, nullptr, nullptr, execute_activity};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 2 &&
           host.activity_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
