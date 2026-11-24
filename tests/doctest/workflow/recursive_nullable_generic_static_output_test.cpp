#include <doctest/doctest.h>

#include "vj/workflow_native.hpp"

#include <cstring>
#include <memory>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool output_matches(void*, const char* name, size_t length,
                    const VjWorkflowArgumentSpec* value) {
    static constexpr char expected[] = "{\"value\":41,\"children\":[null]}";
    return name && length == 8 && std::memcmp(name, "selected", 8) == 0 && value &&
           value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_length == sizeof(expected) - 1 &&
           std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
}

}  // namespace

TEST_CASE("recursive nullable generic static output runs natively") {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    REQUIRE(program != nullptr);
    REQUIRE(program->operation_count == 1);

    VjWorkflowHostCallbacks callbacks{};
    callbacks.emit_output = output_matches;
    std::unique_ptr<VjWorkflowNativeInstance, decltype(&vj_workflow_native_instance_destroy)>
        instance(vj_workflow_native_instance_create(program, 1, &callbacks),
                 vj_workflow_native_instance_destroy);
    REQUIRE(instance != nullptr);

    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance.get());
    CHECK(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
}
