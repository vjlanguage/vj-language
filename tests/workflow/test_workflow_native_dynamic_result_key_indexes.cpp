#include "vj/workflow_native.hpp"
#include "dynamic_result_test_helpers.h"

#include <cassert>
#include <cstring>
#include <initializer_list>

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
    if (name_length == 5 && std::memcmp(name, "field", 5) == 0 &&
        type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "items";
        out_value->string_length = 5;
    } else if ((name_length == 8 && std::memcmp(name, "position", 8) == 0) ||
               (name_length == 5 && std::memcmp(name, "other", 5) == 0)) {
        if (type_name_length != 3 || std::memcmp(type_name, "int", 3) != 0) return false;
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else {
        return false;
    }
    ++host->input_count;
    return true;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    const char expected[] = "{\"value\":42,\"label\":\"ready\"}";
    if (host == nullptr || value == nullptr || name == nullptr || name_length != 8 ||
        std::memcmp(name, "selected", 8) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_value == nullptr || value->string_length != std::strlen(expected) ||
        std::memcmp(value->string_value, expected, value->string_length) != 0) {
        return false;
    }
    ++host->output_count;
    return true;
}

bool emit_named_sink(void* raw_context, const char* name, size_t name_length,
                     const VjWorkflowArgumentSpec* value, const char* expected_name) {
    auto* host = static_cast<Host*>(raw_context);
    const char expected[] = "{\"value\":42,\"label\":\"ready\"}";
    if (host == nullptr || name == nullptr || value == nullptr || expected_name == nullptr ||
        name_length != std::strlen(expected_name) || std::memcmp(name, expected_name, name_length) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
        value->string_length != std::strlen(expected) ||
        std::memcmp(value->string_value, expected, value->string_length) != 0) {
        return false;
    }
    return true;
}

bool emit_publish(void* raw_context, const char* name, size_t name_length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (!emit_named_sink(raw_context, name, name_length, value, "published")) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* raw_context, const char* name, size_t name_length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (!emit_named_sink(raw_context, name, name_length, value, "packaged")) return false;
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 6);
    const VjWorkflowNativeOperation& output = program->operations[1];
    assert(output.kind == VJ_WORKFLOW_OPERATION_OUTPUT && output.argument_count == 1 &&
           output.arguments != nullptr);
    const VjWorkflowArgumentSpec& argument = output.arguments[0];
    assert(argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           argument.member_path_length == 7 &&
           std::memcmp(argument.member_path, "payload", 7) == 0 &&
           argument.member_type_name_length == 3 &&
           std::memcmp(argument.member_type_name, "any", 3) == 0);
    assert_dynamic_result_selector(argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field");
    assert_dynamic_result_selector(argument, 1, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position");
    assert_dynamic_result_selector(argument, 2, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "other");
    assert(program->operations[3].kind == VJ_WORKFLOW_OPERATION_PUBLISH &&
           program->operations[5].kind == VJ_WORKFLOW_OPERATION_ARTIFACT);
    for (const size_t index : {3U, 5U}) {
        const VjWorkflowNativeOperation& sink = program->operations[index];
        assert(sink.argument_count == 1 && sink.arguments != nullptr);
        const VjWorkflowArgumentSpec& sink_argument = sink.arguments[0];
        assert(sink_argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT);
        assert_dynamic_result_selector(sink_argument, 0,
                                       VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field");
        assert_dynamic_result_selector(sink_argument, 1,
                                       VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position");
        assert_dynamic_result_selector(sink_argument, 2,
                                       VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "other");
    }

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        emit_output, emit_publish, emit_artifact, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 9 &&
           host.output_count == 1 && host.publish_count == 1 && host.artifact_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
