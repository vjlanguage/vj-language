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
    if (!operation || !activity || !arguments || !result || count != 1 ||
        operation->binding_length != 7 || std::memcmp(operation->binding, "produce", 7) ||
        !activity->host_bound || activity->result_type_name_length != 3 ||
        std::memcmp(activity->result_type_name, "any", 3) ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || arguments[0].integer_value != 41)
        return false;
    static const char json[] = "{\"value\":41,\"tags\":[true,null]}";
    *result = VjWorkflowArgumentSpec{};
    result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    result->string_value = json;
    result->string_length = sizeof(json) - 1;
    return true;
}
bool emit_publish(void*, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    static const char expected[] = "{\"value\":41,\"tags\":[true,null]}";
    return name && length == 9 && !std::memcmp(name, "published", 9) && value &&
           value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_length == sizeof(expected) - 1 &&
           !std::memcmp(value->string_value, expected, sizeof(expected) - 1);
}
}  // namespace
TEST_CASE("native Workflow any returning activity publish") {
    const auto* program = vj_workflow_native_generated_program();
    REQUIRE((program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
             program->operation_count == 2));
    const auto& task = program->operations[0];
    const auto& publish = program->operations[1];
    REQUIRE((task.kind == VJ_WORKFLOW_OPERATION_TASK && task.binding_length == 7 &&
             !std::memcmp(task.binding, "produce", 7) && task.argument_count == 1 &&
             task.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
             task.arguments[0].integer_value == 41));
    REQUIRE((publish.kind == VJ_WORKFLOW_OPERATION_PUBLISH && publish.binding_length == 9 &&
             !std::memcmp(publish.binding, "published", 9) && publish.argument_count == 1 &&
             publish.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
             publish.arguments[0].integer_value == static_cast<int64_t>(task.id)));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = execute_activity;
    callbacks.emit_publish = emit_publish;
    std::unique_ptr<VjWorkflowNativeInstance, decltype(&vj_workflow_native_instance_destroy)>
        instance(vj_workflow_native_instance_create(program, 1, &callbacks),
                 vj_workflow_native_instance_destroy);
    REQUIRE((instance));
    auto result = vj_workflow_native_instance_start(instance.get());
    REQUIRE((result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
             result.failed_operation_id == VJ_WORKFLOW_INVALID_ID));
}
