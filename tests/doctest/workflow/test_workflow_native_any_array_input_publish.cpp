#include "vj/workflow_native.hpp"

#include "doctest/doctest.h"
#include <cstring>
#include <memory>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

TEST_CASE("native Workflow any array input publish") {
    const auto* program = vj_workflow_native_generated_program();
    REQUIRE((program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
             program->operation_count == 1));
    const auto& publish = program->operations[0];
    REQUIRE((publish.kind == VJ_WORKFLOW_OPERATION_PUBLISH && publish.binding_length == 9 &&
             std::memcmp(publish.binding, "published", 9) == 0 && publish.argument_count == 1 &&
             publish.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
             publish.arguments[0].string_length == 5 &&
             std::memcmp(publish.arguments[0].string_value, "items", 5) == 0));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = [](void*, const char* name, size_t name_length, const char* type,
                                 size_t type_length, VjWorkflowArgumentSpec* out) {
        static constexpr char json[] = "[41,\"ready\",true,null]";
        if (!name || !type || !out || name_length != 5 || std::memcmp(name, "items", 5) != 0 ||
            type_length != 5 || std::memcmp(type, "[any]", 5) != 0)
            return false;
        *out = VjWorkflowArgumentSpec{};
        out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out->string_value = json;
        out->string_length = sizeof(json) - 1;
        return true;
    };
    callbacks.emit_publish = [](void*, const char* name, size_t length,
                                const VjWorkflowArgumentSpec* value) {
        static constexpr char expected[] = "[41,\"ready\",true,null]";
        return name && length == 9 && std::memcmp(name, "published", 9) == 0 && value &&
               value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value &&
               value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    };
    std::unique_ptr<VjWorkflowNativeInstance, decltype(&vj_workflow_native_instance_destroy)>
        instance(vj_workflow_native_instance_create(program, 1, &callbacks),
                 vj_workflow_native_instance_destroy);
    REQUIRE((instance));
    const auto result = vj_workflow_native_instance_start(instance.get());
    REQUIRE((result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
             result.failed_operation_id == VJ_WORKFLOW_INVALID_ID));
}
