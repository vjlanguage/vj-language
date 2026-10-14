#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>
#include <initializer_list>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t activity_count = 0;
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool emit_named_sink(void* raw_context, const char* name, size_t name_length,
                     const VjWorkflowArgumentSpec* value, const char* expected_name) {
    auto* host = static_cast<Host*>(raw_context);
    const char expected[] = "[42,\"ready\",[true]]";
    if (host == nullptr || value == nullptr || name == nullptr || expected_name == nullptr ||
        name_length != std::strlen(expected_name) || std::memcmp(name, expected_name, name_length) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
        value->string_length != std::strlen(expected) ||
        std::memcmp(value->string_value, expected, value->string_length) != 0) return false;
    return true;
}

bool emit_output(void* context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!emit_named_sink(context, name, length, value, "tupleResult")) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!emit_named_sink(context, name, length, value, "tuplePublished")) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!emit_named_sink(context, name, length, value, "tuplePackaged")) return false;
    ++host->artifact_count;
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    const char expected[] = "[42,\"ready\",[true]]";
    auto* host = static_cast<Host*>(raw_context);
    const bool valid = operation != nullptr && activity != nullptr && arguments != nullptr &&
           out_result == nullptr && argument_count == 1 && operation->binding_length == 7 &&
           std::memcmp(operation->binding, "consume", 7) == 0 && activity->host_bound &&
           activity->parameter_count == 1 && activity->parameter_type_name_lengths[0] == 3 &&
           std::memcmp(activity->parameter_type_names[0], "any", 3) == 0 &&
           arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           arguments[0].string_value != nullptr &&
           arguments[0].string_length == std::strlen(expected) &&
           std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0;
    if (valid && host != nullptr) ++host->activity_count;
    return valid;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 4);
    const VjWorkflowNativeOperation& activity = program->operations[0];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 &&
           activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON);
    assert(program->operations[1].kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           program->operations[2].kind == VJ_WORKFLOW_OPERATION_PUBLISH &&
           program->operations[3].kind == VJ_WORKFLOW_OPERATION_ARTIFACT);
    for (const size_t index : {1U, 2U, 3U}) {
        assert(program->operations[index].argument_count == 1 &&
               program->operations[index].arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON);
    }
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, nullptr,
        emit_output, emit_publish, emit_artifact, execute_activity};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.activity_count == 1 &&
           host.output_count == 1 && host.publish_count == 1 && host.artifact_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
