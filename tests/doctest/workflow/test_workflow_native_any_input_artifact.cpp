#include "vj/workflow_native.hpp"
#include "doctest/doctest.h"
#include <cstring>
#include <memory>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
TEST_CASE("native Workflow any input artifact") {
    const auto* program = vj_workflow_native_generated_program();
    REQUIRE((program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
             program->operation_count == 1));
    const auto& artifact = program->operations[0];
    REQUIRE((artifact.kind == VJ_WORKFLOW_OPERATION_ARTIFACT && artifact.binding_length == 8 &&
             !std::memcmp(artifact.binding, "packaged", 8) && artifact.argument_count == 1 &&
             artifact.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
             artifact.arguments[0].string_length == 7 &&
             !std::memcmp(artifact.arguments[0].string_value, "payload", 7)));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = [](void*, const char* name, size_t nl, const char* type, size_t tl,
                                 VjWorkflowArgumentSpec* out) {
        static const char json[] = "{\"orderId\":41,\"tags\":[\"priority\"]}";
        if (!name || !type || !out || nl != 7 || std::memcmp(name, "payload", 7) || tl != 3 ||
            std::memcmp(type, "any", 3))
            return false;
        *out = VjWorkflowArgumentSpec{};
        out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out->string_value = json;
        out->string_length = sizeof(json) - 1;
        return true;
    };
    callbacks.emit_artifact = [](void*, const char* name, size_t length,
                                 const VjWorkflowArgumentSpec* value) {
        static const char expected[] = "{\"orderId\":41,\"tags\":[\"priority\"]}";
        return name && length == 8 && !std::memcmp(name, "packaged", 8) && value &&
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
