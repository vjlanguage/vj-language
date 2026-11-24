#include "vj/workflow_native.hpp"
#include "doctest/doctest.h"
#include <cstring>
#include <memory>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
TEST_CASE("native Workflow any helper output") {
    const auto* program = vj_workflow_native_generated_program();
    REQUIRE((program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
             program->operation_count == 2));
    const auto& evaluator = program->operations[0];
    const auto& output = program->operations[1];
    REQUIRE((evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE && evaluator.binding_length == 7 &&
             !std::memcmp(evaluator.binding, "makeAny", 7) && evaluator.argument_count == 1 &&
             evaluator.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
             evaluator.arguments[0].integer_value == 42));
    REQUIRE((output.kind == VJ_WORKFLOW_OPERATION_OUTPUT && output.binding_length == 8 &&
             !std::memcmp(output.binding, "selected", 8) && output.argument_count == 1 &&
             output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
             output.arguments[0].integer_value == static_cast<int64_t>(evaluator.id)));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.emit_output = [](void*, const char* name, size_t length,
                               const VjWorkflowArgumentSpec* value) {
        static const char expected[] = "{\"value\":42,\"tags\":[true,null]}";
        return name && length == 8 && !std::memcmp(name, "selected", 8) && value &&
               value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_length == sizeof(expected) - 1 &&
               !std::memcmp(value->string_value, expected, sizeof(expected) - 1);
    };
    std::unique_ptr<VjWorkflowNativeInstance, decltype(&vj_workflow_native_instance_destroy)>
        instance(vj_workflow_native_instance_create(program, 1, &callbacks),
                 vj_workflow_native_instance_destroy);
    REQUIRE((instance));
    auto result = vj_workflow_native_instance_start(instance.get());
    REQUIRE((result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
             result.failed_operation_id == VJ_WORKFLOW_INVALID_ID));
}
