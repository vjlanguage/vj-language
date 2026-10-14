#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>
#include <initializer_list>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool is_named(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool is_tree_list(const VjWorkflowArgumentSpec* value) {
    const char expected[] = "[{\"value\":40,\"children\":[]}]";
    return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == std::strlen(expected) &&
           std::memcmp(value->string_value, expected, value->string_length) == 0;
}

bool emit_output(void* context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || !is_named(name, length, "children") || !is_tree_list(value)) {
        return false;
    }
    ++host->output_count;
    return true;
}

bool emit_publish(void* context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || !is_named(name, length, "published") || !is_tree_list(value)) {
        return false;
    }
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || !is_named(name, length, "packaged") || !is_tree_list(value)) {
        return false;
    }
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
        assert(sink.argument_count == 1 && sink.arguments != nullptr &&
               sink.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
               sink.arguments[0].member_path_length == std::strlen("children") &&
               std::memcmp(sink.arguments[0].member_path, "children", 8) == 0 &&
               sink.arguments[0].member_type_name_length == std::strlen("[Tree]") &&
               std::memcmp(sink.arguments[0].member_type_name, "[Tree]", 6) == 0);
    }

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, nullptr,
        emit_output, emit_publish, emit_artifact, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 1 &&
           host.publish_count == 1 && host.artifact_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
