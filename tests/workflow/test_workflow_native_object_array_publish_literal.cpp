#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1);
    static constexpr char expected[] = "[{\"value\":41},{\"value\":42}]";
    const auto& publish = program->operations[0];
    assert(publish.kind == VJ_WORKFLOW_OPERATION_PUBLISH && publish.binding_length == 9 &&
           std::memcmp(publish.binding, "published", 9) == 0 &&
           publish.argument_count == 1 &&
           publish.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           publish.arguments[0].string_length == sizeof(expected) - 1 &&
           std::memcmp(publish.arguments[0].string_value, expected,
                       sizeof(expected) - 1) == 0);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.emit_publish = [](void*, const char* name, size_t length,
                                const VjWorkflowArgumentSpec* value) {
        static constexpr char expected_value[] = "[{\"value\":41},{\"value\":42}]";
        return name && length == 9 && std::memcmp(name, "published", 9) == 0 && value &&
               value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value &&
               value->string_length == sizeof(expected_value) - 1 &&
               std::memcmp(value->string_value, expected_value,
                           sizeof(expected_value) - 1) == 0;
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
