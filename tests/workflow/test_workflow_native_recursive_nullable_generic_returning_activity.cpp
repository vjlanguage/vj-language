#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t activities = 0; };
bool execute(void* raw, const VjWorkflowOperationSpec* op,
            const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* args,
            size_t count, VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(raw);
    if (!host || !op || !args || count != 1) return false;
    static const char json[] = "{\"value\":41,\"children\":null}";
    if (op->binding_length == 7 && std::memcmp(op->binding, "produce", 7) == 0) {
        if (!out || args[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || args[0].integer_value != 41) return false;
        *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON; out->string_value = json; out->string_length = sizeof(json) - 1; ++host->activities; return true;
    }
    if (op->binding_length == 7 && std::memcmp(op->binding, "consume", 7) == 0) {
        return out == nullptr && args[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && args[0].string_length == sizeof(json) - 1 && std::memcmp(args[0].string_value, json, sizeof(json) - 1) == 0;
    }
    return false;
}
}

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->operation_count == 2);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.activities == 1);
    vj_workflow_native_instance_destroy(instance);
}
