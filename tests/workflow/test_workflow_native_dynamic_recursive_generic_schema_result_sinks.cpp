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
    if (host == nullptr || name == nullptr || out_value == nullptr || name_length != 8 ||
        std::memcmp(name, "position", 8) != 0 || type_name == nullptr ||
        type_name_length != 3 || std::memcmp(type_name, "int", 3) != 0) return false;
    *out_value = VjWorkflowArgumentSpec{};
    out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    out_value->integer_value = 0;
    ++host->input_count;
    return true;
}

bool emit_value(void* raw_context, const char* name, size_t name_length,
                const VjWorkflowArgumentSpec* value, const char* expected_name) {
    auto* host = static_cast<Host*>(raw_context);
    const char expected[] = "{\"value\":40,\"children\":[]}";
    if (host == nullptr || name == nullptr || value == nullptr || expected_name == nullptr ||
        name_length != std::strlen(expected_name) || std::memcmp(name, expected_name, name_length) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
        value->string_length != std::strlen(expected) ||
        std::memcmp(value->string_value, expected, value->string_length) != 0) return false;
    return true;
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
           program->operation_count == 6 && program->schema_count == 1);
    for (const size_t index : {1U, 3U, 5U}) {
        assert(program->operations[index - 1].kind == VJ_WORKFLOW_OPERATION_EVALUATE);
        const VjWorkflowNativeOperation& sink = program->operations[index];
        assert(sink.argument_count == 1 && sink.arguments != nullptr);
        const VjWorkflowArgumentSpec& argument = sink.arguments[0];
        assert(argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
               argument.integer_value == static_cast<int64_t>(program->operations[index - 1].id) &&
               argument.member_path_length == 8 &&
               std::memcmp(argument.member_path, "children", 8) == 0 &&
               argument.member_type_name_length == std::strlen("Tree<int>") &&
               std::memcmp(argument.member_type_name, "Tree<int>", argument.member_type_name_length) == 0);
        assert_dynamic_result_selector(argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position");
    }

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        emit_output, emit_publish, emit_artifact, nullptr};
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 3 &&
           host.output_count == 1 && host.publish_count == 1 && host.artifact_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
