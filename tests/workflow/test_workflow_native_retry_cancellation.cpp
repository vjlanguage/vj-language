#include "vj/workflow_native.hpp"

#include <cassert>
#include <string>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host {
    std::vector<std::string> calls;
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<uint64_t> scheduled_attempts;
};

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
}

void cancel_wait(void* raw, VjWorkflowOperationId operation_id) {
    auto* host = static_cast<Host*>(raw);
    if (host != nullptr) host->cancelled_waits.push_back(operation_id);
}

bool schedule_retry(void* raw, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext*, uint64_t attempt) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || attempt == 0) return false;
    host->scheduled_attempts.push_back(attempt);
    return true;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments != nullptr || argument_count != 0 || out_result != nullptr ||
        !activity->host_bound) return false;
    host->calls.emplace_back(operation->binding, operation->binding_length);
    return true;
}
}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.register_wait = register_wait;
    callbacks.cancel_wait = cancel_wait;
    callbacks.schedule_retry = schedule_retry;
    callbacks.execute_activity = execute_activity;
    callbacks.durable_retry = true;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.waits.size() == 1);
    assert(vj_workflow_native_instance_cancel(instance).status == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(host.cancelled_waits.size() == 1);
    assert(host.scheduled_attempts.empty());
    assert(host.calls.empty());
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
