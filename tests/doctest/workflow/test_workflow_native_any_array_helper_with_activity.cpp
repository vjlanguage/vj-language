#include "vj/workflow_native.hpp"

#include "doctest/doctest.h"
#include <cstring>
#include <memory>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

TEST_CASE("native Workflow any array helper with activity") {
    const auto* program = vj_workflow_native_generated_program();
    REQUIRE((program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
             program->operation_count == 2));
    const auto& evaluator = program->operations[0];
    REQUIRE((evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
             evaluator.binding_length == std::strlen("makeArray") &&
             std::memcmp(evaluator.binding, "makeArray", evaluator.binding_length) == 0));
    const auto& activity = program->operations[1];
    REQUIRE((activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 &&
             activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec*,
                                    const VjWorkflowActivitySpec* activity,
                                    const VjWorkflowArgumentSpec* arguments, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        const char expected[] = "[42,\"ready\",true,null]";
        return activity != nullptr && arguments != nullptr && result == nullptr && count == 1 &&
               activity->parameter_type_name_lengths[0] == 5 &&
               std::memcmp(activity->parameter_type_names[0], "[any]", 5) == 0 &&
               arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_value != nullptr &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0;
    };
    std::unique_ptr<VjWorkflowNativeInstance, decltype(&vj_workflow_native_instance_destroy)>
        instance(vj_workflow_native_instance_create(program, 1, &callbacks),
                 vj_workflow_native_instance_destroy);
    REQUIRE((instance != nullptr));
    const auto execution = vj_workflow_native_instance_start(instance.get());
    REQUIRE((execution.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
             execution.failed_operation_id == VJ_WORKFLOW_INVALID_ID));
}
