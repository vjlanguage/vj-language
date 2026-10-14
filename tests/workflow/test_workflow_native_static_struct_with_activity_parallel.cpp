#include "vj/workflow_native.hpp"

#include <atomic>
#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct HostState {
    std::atomic<size_t> calls{0};
    std::atomic<bool> valid{true};
};

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t count,
                      VjWorkflowArgumentSpec* result) {
    auto* state = static_cast<HostState*>(raw);
    if (state == nullptr || operation == nullptr || activity == nullptr || result != nullptr ||
        !activity->host_bound) {
        if (state != nullptr) state->valid.store(false);
        return false;
    }
    if (operation->binding_length == 7 && std::memcmp(operation->binding, "consume", 7) == 0) {
        const char expected[] = "{\"id\":41,\"tags\":[\"priority\"]}";
        if (count != 1 || arguments == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            arguments[0].string_value == nullptr ||
            arguments[0].string_length != std::strlen(expected) ||
            std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) != 0) {
            state->valid.store(false);
            return false;
        }
    } else if (operation->binding_length != 6 || std::memcmp(operation->binding, "finish", 6) != 0 ||
               count != 0 || arguments != nullptr) {
        state->valid.store(false);
        return false;
    }
    state->calls.fetch_add(1);
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    VjWorkflowHostCallbacks callbacks{};
    HostState state;
    callbacks.context = &state;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && state.valid.load() &&
           state.calls.load() == 2);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
