#include "vj/workflow_native.hpp"
#include "dynamic_result_test_helpers.h"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
namespace {
struct Host { size_t input_count = 0; size_t activity_count = 0; };
bool resolve_input(void* context, const char* name, size_t name_length, const char* type_name, size_t type_length, VjWorkflowArgumentSpec* out) {
    auto* h = static_cast<Host*>(context); if (h == nullptr || out == nullptr || name == nullptr || type_name == nullptr || name_length != 8 || std::memcmp(name, "position", 8) != 0 || type_length != 3 || std::memcmp(type_name, "int", 3) != 0) return false;
    *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_INTEGER; out->integer_value = 0; ++h->input_count; return true;
}
bool execute_activity(void* context, const VjWorkflowOperationSpec* operation, const VjWorkflowActivitySpec* activity, const VjWorkflowArgumentSpec* arguments, size_t argument_count, VjWorkflowArgumentSpec* out_result) {
    auto* h = static_cast<Host*>(context); const char expected[] = "{\"id\":42}";
    if (h == nullptr || operation == nullptr || activity == nullptr || arguments == nullptr || out_result != nullptr || argument_count != 1 || operation->binding_length != 7 || std::memcmp(operation->binding, "consume", 7) != 0 || !activity->host_bound || activity->parameter_count != 1 || activity->parameter_type_name_lengths[0] != 4 || std::memcmp(activity->parameter_type_names[0], "Item", 4) != 0 || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON || arguments[0].string_value == nullptr || arguments[0].string_length != std::strlen(expected) || std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) != 0) return false;
    ++h->activity_count; return true;
}
}  // namespace
int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program(); assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && program->operation_count == 2 && program->schema_count == 2);
    const VjWorkflowNativeOperation& activity = program->operations[1]; const VjWorkflowArgumentSpec& argument = activity.arguments[0];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 && argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT && argument.integer_value == static_cast<int64_t>(program->operations[0].id) && argument.member_path_length == 7 && std::memcmp(argument.member_path, "history", 7) == 0 && argument.member_type_name_length == 4 && std::memcmp(argument.member_type_name, "Item", 4) == 0); assert_dynamic_result_selector(argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position");
    Host host; const VjWorkflowHostCallbacks callbacks{nullptr, nullptr, &host, nullptr, nullptr, resolve_input, nullptr, nullptr, nullptr, execute_activity}; VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance != nullptr); const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance); assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 1 && host.activity_count == 1); vj_workflow_native_instance_destroy(instance); return 0;
}
