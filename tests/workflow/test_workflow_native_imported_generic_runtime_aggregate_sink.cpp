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

bool matches(const char* name, size_t length, const char* expected_name,
             const VjWorkflowArgumentSpec* value, const char* expected_json) {
    return name != nullptr && value != nullptr && expected_name != nullptr &&
           expected_json != nullptr && length == std::strlen(expected_name) &&
           std::memcmp(name, expected_name, length) == 0 &&
           value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
           value->string_length == std::strlen(expected_json) &&
           std::memcmp(value->string_value, expected_json, value->string_length) == 0;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr) return false;
    const bool valid =
        matches(name, name_length, "aggregateResult", value, "{\"value\":41}") ||
        matches(name, name_length, "arrayResult", value, "[41,42]") ||
        matches(name, name_length, "namedResult", value, "{\"value\":44}");
    if (!valid) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* raw_context, const char* name, size_t name_length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr ||
        !matches(name, name_length, "aggregatePublished", value, "{\"value\":42}")) {
        return false;
    }
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* raw_context, const char* name, size_t name_length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr ||
        !matches(name, name_length, "aggregatePackaged", value, "{\"value\":43}")) {
        return false;
    }
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 10);
    for (size_t index = 0; index < program->operation_count; index += 2) {
        assert(program->operations[index].kind == VJ_WORKFLOW_OPERATION_EVALUATE);
        assert(program->operations[index + 1].argument_count == 1 &&
               program->operations[index + 1].arguments != nullptr &&
               program->operations[index + 1].arguments[0].kind ==
                   VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
               program->operations[index + 1].arguments[0].integer_value ==
                   static_cast<int64_t>(program->operations[index].id));
    }
    assert(program->operations[1].kind == VJ_WORKFLOW_OPERATION_OUTPUT);
    assert(program->operations[3].kind == VJ_WORKFLOW_OPERATION_PUBLISH);
    assert(program->operations[5].kind == VJ_WORKFLOW_OPERATION_ARTIFACT);
    assert(program->operations[7].kind == VJ_WORKFLOW_OPERATION_OUTPUT);
    assert(program->operations[9].kind == VJ_WORKFLOW_OPERATION_OUTPUT);

    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.output_count == 3 && host.publish_count == 1 && host.artifact_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
