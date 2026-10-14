#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t first_count = 0; size_t rest_count = 0; };

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr) return false;
    if (name_length == 11 && std::memcmp(name, "firstResult", 11) == 0) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 7) return false;
        ++host->first_count;
        return true;
    }
    if (name_length == 10 && std::memcmp(name, "restResult", 10) == 0) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
            value->string_length != 5 || std::memcmp(value->string_value, "[8,9]", 5) != 0) return false;
        ++host->rest_count;
        return true;
    }
    return false;
}
} // namespace

int main() {
    constexpr const char* expected_bindings[] = {
        "makeValues", "__vj.workflow.array.index.get", "__vj.workflow.array.slice",
        "firstResult", "restResult"};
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
           host.first_count == 1 && host.rest_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
