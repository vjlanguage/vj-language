#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
namespace {
struct Host { size_t inputs = 0, activities = 0; };
bool resolve(void* context, const char* name, size_t name_length, const char* type,
             size_t type_length, VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(context); static const char json[] = "{\"value\":{\"id\":41}}";
    if (!host || !out || !name || !type || name_length != 7 || std::memcmp(name, "payload", 7) != 0 ||
        type_length != std::strlen("Envelope<Order>") || std::memcmp(type, "Envelope<Order>", type_length) != 0) return false;
    *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out->string_value = json; out->string_length = std::strlen(json); ++host->inputs; return true;
}
bool execute(void* context, const VjWorkflowOperationSpec* operation, const VjWorkflowActivitySpec* activity,
             const VjWorkflowArgumentSpec* arguments, size_t count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(context);
    if (!host || !operation || !activity || !arguments || result || count != 1 ||
        operation->binding_length != 7 || std::memcmp(operation->binding, "consume", 7) != 0 ||
        activity->parameter_count != 1 || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
        arguments[0].integer_value != 41) return false;
    ++host->activities; return true;
}
}
int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->operation_count == 1 && program->operations[0].kind == VJ_WORKFLOW_OPERATION_TASK);
    const auto& argument = program->operations[0].arguments[0];
    assert(argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT && argument.member_path_length == 8 &&
           std::memcmp(argument.member_path, "value.id", 8) == 0 && argument.member_type_name_length == 3 &&
           std::memcmp(argument.member_type_name, "int", 3) == 0);
    Host host; VjWorkflowHostCallbacks callbacks{}; callbacks.context = &host;
    callbacks.resolve_input = resolve; callbacks.execute_activity = execute;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.inputs == 1 && host.activities == 1);
    vj_workflow_native_instance_destroy(instance); return 0;
}
