#include "vj/workflow_native.hpp"

#include <cassert>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> timeouts;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<VjWorkflowOperationId> cancelled_timeouts;
};

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*execution*/) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
}

bool register_timeout(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowExecutionContext* /*execution*/) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr) return false;
    host->timeouts.push_back(operation->id);
    return true;
}

void cancel_timeout(void* raw, VjWorkflowOperationId operation_id) {
    auto* host = static_cast<Host*>(raw);
    if (host != nullptr) host->cancelled_timeouts.push_back(operation_id);
}

void cancel_wait(void* raw, VjWorkflowOperationId operation_id) {
    auto* host = static_cast<Host*>(raw);
    if (host != nullptr) host->cancelled_waits.push_back(operation_id);
}

} // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.register_wait = register_wait;
    callbacks.register_timeout = register_timeout;
    callbacks.cancel_timeout = cancel_timeout;
    callbacks.context = &host;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.waits.size() == 1);
    assert(host.timeouts.size() == 1);
    assert(vj_workflow_native_instance_expire_timeout(instance, 999).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_native_instance_expire_timeout(instance, host.timeouts.front()).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.cancelled_timeouts.empty());
    vj_workflow_native_instance_destroy(instance);
    Host cancel_host;
    VjWorkflowHostCallbacks cancel_callbacks = callbacks;
    cancel_callbacks.context = &cancel_host;
    cancel_callbacks.cancel_wait = cancel_wait;
    VjWorkflowNativeInstance* cancel_instance =
        vj_workflow_native_instance_create(program, 1, &cancel_callbacks);
    assert(cancel_instance != nullptr);
    assert(vj_workflow_native_instance_start(cancel_instance).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_native_instance_cancel(cancel_instance).status ==
           VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancel_host.cancelled_waits.size() == 1 &&
           cancel_host.cancelled_timeouts.size() == 1);
    vj_workflow_native_instance_destroy(cancel_instance);
    return 0;
}
