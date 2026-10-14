#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t envelope_count = 0; size_t matrix_count = 0; };

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    constexpr char envelope_name[] = "envelopeResult";
    constexpr char envelope_value[] =
        "{\"payload\":[{\"value\":10},{\"value\":7}],\"label\":\"ready\"}";
    constexpr char matrix_name[] = "matrixResult";
    constexpr char matrix_value[] =
        "[{\"payload\":{\"value\":7}},{\"payload\":{\"value\":20}}]";
    if (host == nullptr || name == nullptr || value == nullptr ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr) return false;
    if (name_length == sizeof(envelope_name) - 1 &&
        std::memcmp(name, envelope_name, sizeof(envelope_name) - 1) == 0 &&
        value->string_length == sizeof(envelope_value) - 1 &&
        std::memcmp(value->string_value, envelope_value, sizeof(envelope_value) - 1) == 0) {
        ++host->envelope_count;
        return true;
    }
    if (name_length == sizeof(matrix_name) - 1 &&
        std::memcmp(name, matrix_name, sizeof(matrix_name) - 1) == 0 &&
        value->string_length == sizeof(matrix_value) - 1 &&
        std::memcmp(value->string_value, matrix_value, sizeof(matrix_value) - 1) == 0) {
        ++host->matrix_count;
        return true;
    }
    return false;
}
} // namespace

int main() {
    constexpr const char* expected_bindings[] = {
        "makeEnvelope", "__vj.workflow.object.member.get", "__vj.workflow.array.index.set",
        "__vj.workflow.object.member.set", "envelopeResult", "makeMatrix",
        "__vj.workflow.array.index.get", "__vj.workflow.object.member.set",
        "__vj.workflow.array.index.set", "matrixResult"};
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == sizeof(expected_bindings) / sizeof(expected_bindings[0]));
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        assert(operation.binding != nullptr &&
               operation.binding_length == std::strlen(expected_bindings[index]) &&
               std::memcmp(operation.binding, expected_bindings[index], operation.binding_length) == 0);
    }
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.emit_output = emit_output;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.envelope_count == 1 && host.matrix_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
