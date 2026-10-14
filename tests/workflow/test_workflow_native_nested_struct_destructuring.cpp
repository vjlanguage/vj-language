#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t output_count = 0; };

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr) return false;
    if (name_length == 11 && std::memcmp(name, "countResult", 11) == 0) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 7) return false;
    } else if (name_length == 11 && std::memcmp(name, "labelResult", 11) == 0) {
        const bool is_string = value->kind == VJ_WORKFLOW_ARGUMENT_STRING &&
            value->string_value != nullptr && value->string_length == 5 &&
            std::memcmp(value->string_value, "ready", 5) == 0;
        const bool is_json = value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
            value->string_value != nullptr && value->string_length == 7 &&
            std::memcmp(value->string_value, "\"ready\"", 7) == 0;
        if (!is_string && !is_json) {
            return false;
        }
    } else {
        return false;
    }
    ++host->output_count;
    return true;
}
} // namespace

int main() {
    constexpr const char* expected_bindings[] = {
        "makeObject", "__vj.workflow.object.member.get",
        "__vj.workflow.object.member.get", "__vj.workflow.object.member.get",
        "countResult", "labelResult"};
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
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 2);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
