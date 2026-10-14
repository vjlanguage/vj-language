#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t input_count = 0;
    size_t output_count = 0;
    size_t publish_count = 0;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || out_value == nullptr || name == nullptr || name_length != 7 ||
        std::memcmp(name, "payload", 7) != 0 || type_name == nullptr || type_name_length != 6 ||
        std::memcmp(type_name, "object", 6) != 0) return false;
    ++host->input_count;
    const char* value = "{\"customer\":41,\"profile\":{\"tier\":\"gold\"}}";
    *out_value = VjWorkflowArgumentSpec{};
    out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out_value->string_value = value;
    out_value->string_length = std::strlen(value);
    return true;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr || name == nullptr || name_length != 8 ||
        std::memcmp(name, "customer", 8) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_length != 2 || std::memcmp(value->string_value, "41", 2) != 0) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr || name == nullptr || name_length != 7 ||
        std::memcmp(name, "profile", 7) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_length != 15 ||
        std::memcmp(value->string_value, "{\"tier\":\"gold\"}", 15) != 0) return false;
    ++host->publish_count;
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || activity == nullptr || arguments == nullptr ||
        out_result != nullptr || operation->binding_length != 10 ||
        std::memcmp(operation->binding, "consumeAny", 10) != 0 || !activity->host_bound ||
        activity->parameter_count != 1 || activity->parameter_type_name_lengths[0] != 3 ||
        std::memcmp(activity->parameter_type_names[0], "any", 3) != 0 || argument_count != 1 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON || arguments[0].string_length != 2 ||
        std::memcmp(arguments[0].string_value, "41", 2) != 0) {
        return false;
    }
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 3);
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        assert(operation.argument_count == 1 && operation.arguments != nullptr &&
               operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT &&
               operation.arguments[0].input_type_name_length == 6 &&
               std::memcmp(operation.arguments[0].input_type_name, "object", 6) == 0 &&
               operation.arguments[0].member_type_name_length == 3 &&
               std::memcmp(operation.arguments[0].member_type_name, "any", 3) == 0);
    }
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.resolve_input = resolve_input;
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == 0 &&
           host.input_count == 3 && host.output_count == 1 && host.publish_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
