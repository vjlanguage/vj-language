#include "vj/workflow_native.hpp"

#include "doctest/doctest.h"
#include <cstring>
#include <memory>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

TEST_CASE("native Workflow any array static literal with activity") {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    REQUIRE((program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
             program->operation_count == 1 && program->activity_spec_count == 1));
    const VjWorkflowNativeOperation& operation = program->operations[0];
    const char expected[] = "[41,\"ready\",true,null]";
    REQUIRE(
        (operation.kind == VJ_WORKFLOW_OPERATION_TASK && operation.argument_count == 1 &&
         operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
         operation.arguments[0].string_length == std::strlen(expected) &&
         std::memcmp(operation.arguments[0].string_value, expected, std::strlen(expected)) == 0));
    const VjWorkflowNativeActivitySpec& activity = program->activity_specs[0];
    REQUIRE((activity.host_bound && activity.parameter_count == 1 &&
             activity.parameter_type_name_lengths[0] == 5 &&
             std::memcmp(activity.parameter_type_names[0], "[any]", 5) == 0));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec* operation,
                                    const VjWorkflowActivitySpec* activity,
                                    const VjWorkflowArgumentSpec* arguments, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        const char expected_value[] = "[41,\"ready\",true,null]";
        return operation != nullptr && activity != nullptr && arguments != nullptr &&
               result == nullptr && count == 1 && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected_value) &&
               std::memcmp(arguments[0].string_value, expected_value,
                           std::strlen(expected_value)) == 0;
    };
    std::unique_ptr<VjWorkflowNativeInstance, decltype(&vj_workflow_native_instance_destroy)>
        instance(vj_workflow_native_instance_create(program, 1, &callbacks),
                 vj_workflow_native_instance_destroy);
    REQUIRE((instance != nullptr));
    const VjWorkflowNativeExecutionResult execution =
        vj_workflow_native_instance_start(instance.get());
    REQUIRE((execution.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
             execution.failed_operation_id == VJ_WORKFLOW_INVALID_ID));
}
