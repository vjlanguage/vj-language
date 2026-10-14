#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t input_count = 0;
    size_t output_count = 0;
};

bool resolve_input(void* raw_context, const char* input_name, size_t input_name_length,
                   const char* type_name, size_t type_name_length,
                   VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    static constexpr const char input[] = "payload";
    static constexpr const char type[] = "Envelope<int>";
    static constexpr const char value[] = "{\"payload\":{\"value\":41}}";
    if (host == nullptr || out_value == nullptr || input_name == nullptr || type_name == nullptr ||
        input_name_length != sizeof(input) - 1 || std::memcmp(input_name, input, sizeof(input) - 1) != 0 ||
        type_name_length != sizeof(type) - 1 || std::memcmp(type_name, type, sizeof(type) - 1) != 0) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{
        VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, sizeof(value) - 1};
    ++host->input_count;
    return true;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr || name_length != 12 ||
        std::memcmp(name, "memberResult", 12) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 41) return false;
    ++host->output_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const VjWorkflowNativeOperation& output = program->operations[1];
    assert(output.kind == VJ_WORKFLOW_OPERATION_OUTPUT && output.argument_count == 1 &&
           output.arguments != nullptr && output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           output.arguments[0].member_path_length == 13 &&
           std::memcmp(output.arguments[0].member_path, "payload.value", 13) == 0);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.resolve_input = resolve_input;
    callbacks.emit_output = emit_output;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.input_count == 1 && host.output_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
