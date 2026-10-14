#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t activities = 0; size_t artifacts = 0; };

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* args,
                      size_t count, VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(raw);
    static const char json[] = "{\"value\":41,\"children\":null}";
    if (host == nullptr || operation == nullptr || args == nullptr || count != 1 || out == nullptr ||
        operation->binding_length != 7 || std::memcmp(operation->binding, "produce", 7) != 0 ||
        args[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || args[0].integer_value != 41) return false;
    *out = VjWorkflowArgumentSpec{};
    out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out->string_value = json;
    out->string_length = sizeof(json) - 1;
    ++host->activities;
    return true;
}

bool emit_artifact(void* raw, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    static const char json[] = "{\"value\":41,\"children\":null}";
    if (host == nullptr || name == nullptr || value == nullptr || length != 8 ||
        std::memcmp(name, "packaged", 8) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_value == nullptr || value->string_length != sizeof(json) - 1 ||
        std::memcmp(value->string_value, json, sizeof(json) - 1) != 0) return false;
    ++host->artifacts;
    return true;
}
}

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2 && program->operations[0].kind == VJ_WORKFLOW_OPERATION_TASK &&
           program->operations[1].kind == VJ_WORKFLOW_OPERATION_ARTIFACT);
    const auto& artifact = program->operations[1];
    assert(artifact.binding_length == 8 && std::memcmp(artifact.binding, "packaged", 8) == 0 &&
           artifact.argument_count == 1 && artifact.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           artifact.arguments[0].integer_value == static_cast<int64_t>(program->operations[0].id));
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_artifact = emit_artifact;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.activities == 1 && host.artifacts == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
