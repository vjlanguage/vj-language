#include "vj/workflow_native.hpp"

#include "doctest/doctest.h"
#include <cstring>
#include <memory>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t count,
                      VjWorkflowArgumentSpec* result) {
    static constexpr char json[] = "[42,\"ready\",true,null]";
    if (!operation || !activity || !arguments || !result || count != 1 ||
        operation->binding_length != 7 || std::memcmp(operation->binding, "produce", 7) != 0 ||
        !activity->host_bound || activity->result_type_name_length != 5 ||
        std::memcmp(activity->result_type_name, "[any]", 5) != 0 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || arguments[0].integer_value != 41) {
        return false;
    }
    *result = VjWorkflowArgumentSpec{};
    result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    result->string_value = json;
    result->string_length = sizeof(json) - 1;
    return true;
}

bool emit_artifact(void*, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    static constexpr char expected[] = "[42,\"ready\",true,null]";
    return name && length == 8 && std::memcmp(name, "packaged", 8) == 0 && value &&
           value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value &&
           value->string_length == sizeof(expected) - 1 &&
           std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
}

}  // namespace

TEST_CASE("native Workflow any array returning activity artifact") {
    const auto* program = vj_workflow_native_generated_program();
    REQUIRE((program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
             program->operation_count == 2 && program->activity_spec_count == 1));
    const auto& task = program->operations[0];
    const auto& artifact = program->operations[1];
    REQUIRE((task.kind == VJ_WORKFLOW_OPERATION_TASK && task.binding_length == 7 &&
             std::memcmp(task.binding, "produce", 7) == 0 && task.argument_count == 1 &&
             task.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
             task.arguments[0].integer_value == 41));
    REQUIRE((artifact.kind == VJ_WORKFLOW_OPERATION_ARTIFACT && artifact.binding_length == 8 &&
             std::memcmp(artifact.binding, "packaged", 8) == 0 && artifact.argument_count == 1 &&
             artifact.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
             artifact.arguments[0].integer_value == static_cast<int64_t>(task.id)));
    const auto& activity = program->activity_specs[0];
    REQUIRE((activity.host_bound && activity.result_type_name_length == 5 &&
             std::memcmp(activity.result_type_name, "[any]", 5) == 0));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = execute_activity;
    callbacks.emit_artifact = emit_artifact;
    std::unique_ptr<VjWorkflowNativeInstance, decltype(&vj_workflow_native_instance_destroy)>
        instance(vj_workflow_native_instance_create(program, 1, &callbacks),
                 vj_workflow_native_instance_destroy);
    REQUIRE((instance));
    const auto result = vj_workflow_native_instance_start(instance.get());
    REQUIRE((result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
             result.failed_operation_id == VJ_WORKFLOW_INVALID_ID));
}
