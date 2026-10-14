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
    std::vector<VjWorkflowOperationId> cancelled_timeouts;
    std::vector<uint64_t> scheduled_attempts;
    VjWorkflowOperationId retry_operation_id = VJ_WORKFLOW_INVALID_ID;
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

void cancel_timeout(void* raw, VjWorkflowOperationId operation_id) {
    auto* host = static_cast<Host*>(raw);
    if (host != nullptr) host->cancelled_timeouts.push_back(operation_id);
}

bool schedule_retry(void* raw, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext*, uint64_t attempt) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || attempt == 0) return false;
    host->retry_operation_id = operation->id;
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
    return host->calls.back() != "explode";
}
}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    const char* state_path = "/tmp/vj-workflow-native-retry-timeout.sqlite";
    std::remove(state_path);

    Host original_host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &original_host;
    callbacks.register_wait = register_wait;
    callbacks.cancel_wait = cancel_wait;
    callbacks.register_timeout = register_timeout;
    callbacks.cancel_timeout = cancel_timeout;
    callbacks.schedule_retry = schedule_retry;
    callbacks.execute_activity = execute_activity;
    callbacks.durable_retry = true;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension first{};
    assert(vj_workflow_native_instance_pending_suspension(instance, &first));
    assert(original_host.waits.size() == 1);
    assert(original_host.timeouts.size() == 1);
    const VjWorkflowOperationId timeout_operation = original_host.timeouts.front();
    VjWorkflowRetrySnapshot* snapshot = vj_workflow_native_instance_snapshot_retry(instance);
    assert(snapshot != nullptr);
    VjWorkflowRetrySnapshotState snapshot_state{};
    assert(vj_workflow_retry_snapshot_state(snapshot, &snapshot_state));
    VjWorkflowStateStore* store = vj_workflow_state_store_open(state_path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry record{
        snapshot_state.operation_id, snapshot_state.attempt, snapshot_state.max_attempts, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(
        store, "native-retry-timeout", 41, &record, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_native_instance_destroy(instance);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(state_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_retry_snapshot(
        store, "native-retry-timeout", &generation);
    assert(snapshot != nullptr && generation == 41);
    Host recovered_host;
    callbacks.context = &recovered_host;
    instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr && vj_workflow_native_instance_restore_retry(instance, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_state_store_close(store);
    assert(vj_workflow_native_instance_expire_timeout(instance, timeout_operation).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(recovered_host.calls == std::vector<std::string>{"explode"});
    assert(recovered_host.scheduled_attempts == std::vector<uint64_t>{1});
    assert(vj_workflow_native_instance_resume_retry(
               instance, recovered_host.retry_operation_id).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(recovered_host.timeouts.size() == 1);
    assert(recovered_host.timeouts.front() == timeout_operation);
    assert(vj_workflow_native_instance_expire_timeout(instance, timeout_operation).status ==
           VJ_WORKFLOW_RUNTIME_FAILED);
    assert((recovered_host.calls == std::vector<std::string>{"explode", "explode"}));
    vj_workflow_native_instance_destroy(instance);

    Host cancelled_host;
    callbacks.context = &cancelled_host;
    instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_native_instance_cancel(instance).status == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancelled_host.cancelled_waits.size() == 1);
    assert(cancelled_host.cancelled_timeouts.size() == 1);
    assert(cancelled_host.scheduled_attempts.empty());
    assert(cancelled_host.calls.empty());
    vj_workflow_native_instance_destroy(instance);
    std::remove(state_path);
    return 0;
}
