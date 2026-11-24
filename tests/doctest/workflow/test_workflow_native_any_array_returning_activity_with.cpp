#include "vj/workflow_native.hpp"
#include "doctest/doctest.h"
#include <cstring>
#include <memory>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

TEST_CASE("native Workflow any array returning activity with") {
    const auto* program = vj_workflow_native_generated_program();
    REQUIRE((program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
             program->operation_count == 2));
    const auto& produce = program->operations[0];
    const auto& consume = program->operations[1];
    REQUIRE((produce.kind == VJ_WORKFLOW_OPERATION_TASK && produce.binding_length == 7 &&
             !std::memcmp(produce.binding, "produce", 7) && produce.argument_count == 1 &&
             produce.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
             produce.arguments[0].integer_value == 41));
    REQUIRE((consume.kind == VJ_WORKFLOW_OPERATION_TASK && consume.binding_length == 7 &&
             !std::memcmp(consume.binding, "consume", 7) && consume.argument_count == 1 &&
             consume.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
             consume.arguments[0].integer_value == static_cast<int64_t>(produce.id)));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec* operation,
                                    const VjWorkflowActivitySpec* activity,
                                    const VjWorkflowArgumentSpec* arguments, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        static constexpr char json[] = "[42,\"ready\",true,null]";
        if (!operation || !activity || !arguments || count != 1)
            return false;
        if (operation->binding_length == 7 && std::memcmp(operation->binding, "produce", 7) == 0) {
            const bool valid = result && activity->result_type_name_length == 5 &&
                               !std::memcmp(activity->result_type_name, "[any]", 5);
            CHECK(valid);
            if (!valid)
                return false;
            result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
            result->string_value = json;
            result->string_length = sizeof(json) - 1;
            return true;
        }
        return result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == sizeof(json) - 1 &&
               std::memcmp(arguments[0].string_value, json, sizeof(json) - 1) == 0;
    };
    std::unique_ptr<VjWorkflowNativeInstance, decltype(&vj_workflow_native_instance_destroy)>
        instance(vj_workflow_native_instance_create(program, 1, &callbacks),
                 vj_workflow_native_instance_destroy);
    REQUIRE((instance));
    const auto result = vj_workflow_native_instance_start(instance.get());
    REQUIRE((result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
             result.failed_operation_id == VJ_WORKFLOW_INVALID_ID));
}
