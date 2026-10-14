#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t inputs = 0; size_t artifacts = 0; };

bool resolve_input(void* context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(context);
    static const char type[] = "Tree?";
    static const char json[] =
        "{\"value\":41,\"children\":[{\"value\":null,\"children\":null},null]}";
    if (host == nullptr || out_value == nullptr || name == nullptr || type_name == nullptr ||
        name_length != 7 || std::memcmp(name, "payload", 7) != 0 ||
        type_name_length != sizeof(type) - 1 || std::memcmp(type_name, type, sizeof(type) - 1) != 0) return false;
    *out_value = VjWorkflowArgumentSpec{};
    out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out_value->string_value = json;
    out_value->string_length = sizeof(json) - 1;
    ++host->inputs;
    return true;
}

bool emit_artifact(void* context, const char* name, size_t name_length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    static const char expected[] =
        "{\"value\":41,\"children\":[{\"value\":null,\"children\":null},null]}";
    if (host == nullptr || name == nullptr || value == nullptr || name_length != 8 ||
        std::memcmp(name, "packaged", 8) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_value == nullptr || value->string_length != sizeof(expected) - 1 ||
        std::memcmp(value->string_value, expected, sizeof(expected) - 1) != 0) return false;
    ++host->artifacts;
    return true;
}
}

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 1 && program->operations[0].kind == VJ_WORKFLOW_OPERATION_ARTIFACT);
    const auto& argument = program->operations[0].arguments[0];
    assert(argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT && argument.input_type_name_length == 5 &&
           std::memcmp(argument.input_type_name, "Tree?", 5) == 0);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.resolve_input = resolve_input;
    callbacks.emit_artifact = emit_artifact;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.inputs == 1 && host.artifacts == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
