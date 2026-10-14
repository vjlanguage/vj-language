#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

static constexpr char kJson[] = "{\"id\":41,\"tags\":[\"priority\"]}";

bool is_sink(const VjWorkflowNativeOperation& operation, const char* binding,
             size_t binding_length) {
    return operation.binding_length == binding_length &&
           std::memcmp(operation.binding, binding, binding_length) == 0 &&
           operation.argument_count == 1 &&
           operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           operation.arguments[0].string_length == sizeof(kJson) - 1 &&
           std::memcmp(operation.arguments[0].string_value, kJson, sizeof(kJson) - 1) == 0;
}

bool emit(void*, const char* name, size_t length,
          const VjWorkflowArgumentSpec* value, const char* expected,
          size_t expected_length) {
    return name && length == expected_length && std::memcmp(name, expected, expected_length) == 0 &&
           value && value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value &&
           value->string_length == sizeof(kJson) - 1 &&
           std::memcmp(value->string_value, kJson, sizeof(kJson) - 1) == 0;
}

}  // namespace

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 3);
    assert(program->operations[0].kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           is_sink(program->operations[0], "selected", 8));
    assert(program->operations[1].kind == VJ_WORKFLOW_OPERATION_PUBLISH &&
           is_sink(program->operations[1], "published", 9));
    assert(program->operations[2].kind == VJ_WORKFLOW_OPERATION_ARTIFACT &&
           is_sink(program->operations[2], "packaged", 8));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.emit_output = [](void* context, const char* name, size_t length,
                               const VjWorkflowArgumentSpec* value) {
        return emit(context, name, length, value, "selected", 8);
    };
    callbacks.emit_publish = [](void* context, const char* name, size_t length,
                                const VjWorkflowArgumentSpec* value) {
        return emit(context, name, length, value, "published", 9);
    };
    callbacks.emit_artifact = [](void* context, const char* name, size_t length,
                                 const VjWorkflowArgumentSpec* value) {
        return emit(context, name, length, value, "packaged", 8);
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
