#include "vj/workflow_native.hpp"
#include "dynamic_input_test_helpers.h"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t input_count = 0;
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || type_name == nullptr || out_value == nullptr) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 7 && std::memcmp(name, "payload", 7) == 0 &&
        type_name_length == 6 && std::memcmp(type_name, "object", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out_value->string_value = "{\"history\":[{\"value\":43}]}";
        out_value->string_length = std::strlen(out_value->string_value);
    } else if (name_length == 8 && std::memcmp(name, "position", 8) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else {
        return false;
    }
    ++host->input_count;
    return true;
}

bool emit_value(void* raw_context, const char* name, size_t name_length,
                const VjWorkflowArgumentSpec* value, const char* expected_name) {
    auto* host = static_cast<Host*>(raw_context);
    return host != nullptr && name != nullptr && value != nullptr && expected_name != nullptr &&
           name_length == std::strlen(expected_name) &&
           std::memcmp(name, expected_name, name_length) == 0 &&
           value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
           value->string_length == 2 && std::memcmp(value->string_value, "43", 2) == 0;
}

bool emit_output(void* context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!emit_value(context, name, length, value, "selected")) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!emit_value(context, name, length, value, "published")) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!emit_value(context, name, length, value, "packaged")) return false;
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 4);
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowArgumentSpec& argument = program->operations[index].arguments[0];
        assert_dynamic_input_shape(argument, 1, "history", "value");
        assert_dynamic_input_selector(argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                                      "position", nullptr);
    }
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        emit_output, emit_publish, emit_artifact, nullptr};
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 8 &&
           host.output_count == 1 && host.publish_count == 1 && host.artifact_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
