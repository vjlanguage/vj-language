#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool emit_output(void* raw, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    const char expected[] = "{\"value\":41,\"tags\":[\"ready\"]}";
    if (host == nullptr || name == nullptr || length != 6 ||
        std::memcmp(name, "result", 6) != 0 || value == nullptr ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
        value->string_length != std::strlen(expected) ||
        std::memcmp(value->string_value, expected, value->string_length) != 0) return false;
    ++host->output_count;
    return true;
}

bool check_named(void* raw, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value, const char* expected_name,
                 const char* expected_json) {
    Host* host = static_cast<Host*>(raw);
    return host != nullptr && name != nullptr && expected_name != nullptr &&
           expected_json != nullptr && length == std::strlen(expected_name) &&
           std::memcmp(name, expected_name, length) == 0 && value != nullptr &&
           value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
           value->string_length == std::strlen(expected_json) &&
           std::memcmp(value->string_value, expected_json, value->string_length) == 0;
}

bool emit_publish(void* raw, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    if (!check_named(raw, name, length, value, "published",
                     "{\"value\":42,\"tags\":[\"published\"]}")) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* raw, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    if (!check_named(raw, name, length, value, "packaged",
                     "{\"value\":43,\"tags\":[\"packaged\"]}")) return false;
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 6);
    for (size_t index = 0; index < program->operation_count; index += 2) {
        assert(program->operations[index].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
               program->operations[index].numeric_value == VJ_WORKFLOW_EVALUATE_RESULT_JSON &&
               program->operations[index + 1].arguments[0].kind ==
                   VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
               program->operations[index + 1].arguments[0].integer_value ==
                   static_cast<int64_t>(program->operations[index].id));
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
