#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t output_count = 0; };

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    constexpr const char* names[] = {"firstResult", "secondResult", "thirdResult", "fourthResult"};
    constexpr int64_t expected[] = {7, 8, 9, 10};
    if (host == nullptr || name == nullptr || value == nullptr ||
        value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    for (size_t index = 0; index < 4; ++index) {
        if (name_length == std::strlen(names[index]) &&
            std::memcmp(name, names[index], name_length) == 0) {
            if (value->integer_value != expected[index]) return false;
            ++host->output_count;
            return true;
        }
    }
    return false;
}
} // namespace

int main() {
    constexpr const char* expected_bindings[] = {
        "makeValues", "__vj.workflow.array.index.get", "__vj.workflow.array.index.get",
        "__vj.workflow.array.index.get", "__vj.workflow.array.index.get",
        "__vj.workflow.array.index.get", "__vj.workflow.array.index.get",
        "firstResult", "secondResult", "thirdResult", "fourthResult"};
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
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 4);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
