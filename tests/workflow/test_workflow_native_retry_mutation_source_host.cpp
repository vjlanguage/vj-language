#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    uint64_t attempts = 0;
    bool output_seen = false;
};

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments != nullptr || argument_count != 0 || out_result != nullptr ||
        !activity->host_bound || operation->binding_length != std::strlen("unstable") ||
        std::memcmp(operation->binding, "unstable", std::strlen("unstable")) != 0) {
        return false;
    }
    ++host->attempts;
    return host->attempts >= 2;
}

bool emit_output(void* raw, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    static constexpr char expected[] = "{\"count\":2}";
    if (host == nullptr || name == nullptr || value == nullptr || name_length != 6 ||
        std::memcmp(name, "result", 6) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_value == nullptr || value->string_length != sizeof(expected) - 1 ||
        std::memcmp(value->string_value, expected, sizeof(expected) - 1) != 0) {
        return false;
    }
    host->output_seen = true;
    return true;
}

} // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_output = emit_output;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.attempts == 2 && host.output_seen);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
