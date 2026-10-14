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

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr) return false;
    if (name_length == 6 && std::memcmp(name, "result", 6) == 0 &&
        value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) {
        ++host->output_count;
        return true;
    }
    if (name_length == 10 && std::memcmp(name, "textResult", 10) == 0 &&
        value->kind == VJ_WORKFLOW_ARGUMENT_STRING && value->string_value != nullptr &&
        value->string_length == 5 && std::memcmp(value->string_value, "hello", 5) == 0) {
        ++host->output_count;
        return true;
    }
    return false;
}

bool emit_publish(void* raw_context, const char* name, size_t name_length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr || name_length != 14 ||
        std::memcmp(name, "floatPublished", 14) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_FLOAT || value->float_value != 2.5) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* raw_context, const char* name, size_t name_length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr || name_length != 12 ||
        std::memcmp(name, "boolPackaged", 12) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN || !value->boolean_value) return false;
    ++host->artifact_count;
    return true;
}
} // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 8);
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
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 2 &&
           host.publish_count == 1 && host.artifact_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
