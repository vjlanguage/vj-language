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
    if (host == nullptr || out_value == nullptr || name == nullptr || type_name == nullptr) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 7 && std::memcmp(name, "payload", 7) == 0 && type_name_length == 6 &&
        std::memcmp(type_name, "object", 6) == 0) {
        const char* value = "{\"customer\":41,\"profile\":{\"tier\":\"gold\"}}";
        out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out_value->string_value = value;
        out_value->string_length = std::strlen(value);
        ++host->input_count;
        return true;
    }
    if (name_length == 5 && std::memcmp(name, "field", 5) == 0 && type_name_length == 6 &&
        std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "customer";
        out_value->string_length = 8;
        ++host->input_count;
        return true;
    }
    return false;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr || name == nullptr || name_length != 8 ||
        std::memcmp(name, "selected", 8) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_length != 2 || std::memcmp(value->string_value, "41", 2) != 0) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* raw_context, const char* name, size_t name_length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr || name == nullptr || name_length != 9 ||
        std::memcmp(name, "published", 9) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_length != 2 || std::memcmp(value->string_value, "41", 2) != 0) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* raw_context, const char* name, size_t name_length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr || name == nullptr || name_length != 8 ||
        std::memcmp(name, "packaged", 8) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_length != 2 || std::memcmp(value->string_value, "41", 2) != 0) return false;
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
        assert_dynamic_input_shape(argument, 1);
        assert_dynamic_input_selector(argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
                                      "field", nullptr);
    }
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        emit_output, emit_publish, emit_artifact, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == 0 &&
           host.input_count == 8 && host.output_count == 1 && host.publish_count == 1 &&
           host.artifact_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
