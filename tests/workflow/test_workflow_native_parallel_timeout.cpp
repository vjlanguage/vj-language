#include "vj/workflow_native.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host {
    std::vector<std::string> calls;
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<VjWorkflowOperationId> timeouts;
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

bool register_timeout(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr) return false;
    host->timeouts.push_back(operation->id);
    return true;
}

void cancel_timeout(void*, VjWorkflowOperationId) {}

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
    callbacks.register_timeout = register_timeout;
    callbacks.cancel_timeout = cancel_timeout;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.timeouts.size() == 1);
    assert(host.waits.size() == 2);
    const VjWorkflowOperationId timeout_id = host.timeouts.front();
    VjWorkflowParallelSnapshot* snapshot =
        vj_workflow_native_instance_snapshot_parallel(instance);
    assert(snapshot != nullptr);
    const char* state_path = "/tmp/vj-workflow-native-parallel-timeout.sqlite";
    std::remove(state_path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(state_path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_save_parallel_snapshot(
        store, "native-parallel-timeout", 47, snapshot));
    vj_workflow_parallel_snapshot_destroy(snapshot);
    vj_workflow_native_instance_destroy(instance);
    vj_workflow_state_store_close(store);
    store = vj_workflow_state_store_open(state_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_parallel_snapshot(
        store, "native-parallel-timeout", &generation);
    assert(snapshot != nullptr && generation == 47);
    Host recovered_host;
    callbacks.context = &recovered_host;
    instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr &&
           vj_workflow_native_instance_restore_parallel(instance, snapshot));
    vj_workflow_parallel_snapshot_destroy(snapshot);
    vj_workflow_state_store_close(store);
    assert(vj_workflow_native_instance_expire_timeout(instance, timeout_id).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(recovered_host.cancelled_waits.size() == 1);
    assert((recovered_host.calls == std::vector<std::string>{"timedOut"}));
    VjWorkflowPendingSuspension sibling{};
    assert(vj_workflow_native_instance_pending_suspension(instance, &sibling));
    assert(vj_workflow_native_instance_resume_suspension(instance, sibling.suspension_id).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((recovered_host.calls == std::vector<std::string>{"timedOut", "siblingDone"}));
    vj_workflow_native_instance_destroy(instance);
    std::remove(state_path);
    return 0;
}
