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
    std::vector<uint64_t> scheduled_attempts;
    VjWorkflowOperationId retry_operation_id = VJ_WORKFLOW_INVALID_ID;
    std::vector<VjWorkflowOperationId> cancelled_waits;
};

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*execution*/) {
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
                    const VjWorkflowExecutionContext* /*execution*/, uint64_t attempt) {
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
    const std::string binding(operation->binding, operation->binding_length);
    host->calls.push_back(binding);
    return binding != "explode";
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
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 2, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension first{};
    assert(vj_workflow_native_instance_pending_suspension(instance, &first));
    assert(host.waits.size() == 1 && host.calls == std::vector<std::string>{"prepare"});
    assert(vj_workflow_native_instance_resume_suspension(instance, first.suspension_id).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.scheduled_attempts == std::vector<uint64_t>{1});
    assert(host.retry_operation_id != VJ_WORKFLOW_INVALID_ID);
    assert(vj_workflow_native_instance_resume_retry(instance, host.retry_operation_id).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension second{};
    assert(vj_workflow_native_instance_pending_suspension(instance, &second));
    assert(second.suspension_id != first.suspension_id);
    assert(vj_workflow_native_instance_resume_suspension(instance, second.suspension_id).status ==
           VJ_WORKFLOW_RUNTIME_FAILED);
    assert(host.scheduled_attempts == std::vector<uint64_t>{1});
    assert((host.calls == std::vector<std::string>{"prepare", "explode", "explode"}));
    vj_workflow_native_instance_destroy(instance);

    const char* state_path = "/tmp/vj-workflow-native-parallel-retry.sqlite";
    std::remove(state_path);
    Host durable_host;
    VjWorkflowHostCallbacks durable_callbacks = callbacks;
    durable_callbacks.context = &durable_host;
    durable_callbacks.durable_retry = true;
    instance = vj_workflow_native_instance_create(program, 2, &durable_callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension durable_first{};
    assert(vj_workflow_native_instance_pending_suspension(instance, &durable_first));
    VjWorkflowRetrySnapshot* snapshot = vj_workflow_native_instance_snapshot_retry(instance);
    assert(snapshot != nullptr);
    VjWorkflowRetrySnapshotState snapshot_state{};
    assert(vj_workflow_retry_snapshot_state(snapshot, &snapshot_state));
    VjWorkflowStateStore* store = vj_workflow_state_store_open(state_path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry retry_record{
        snapshot_state.operation_id, snapshot_state.attempt, snapshot_state.max_attempts, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(
        store, "native-parallel-retry", 17, &retry_record, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_native_instance_destroy(instance);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(state_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_retry_snapshot(
        store, "native-parallel-retry", &generation);
    assert(snapshot != nullptr && generation == 17);
    Host recovered_host;
    VjWorkflowHostCallbacks recovered_callbacks = durable_callbacks;
    recovered_callbacks.context = &recovered_host;
    VjWorkflowNativeInstance* recovered = vj_workflow_native_instance_create(
        program, 2, &recovered_callbacks);
    assert(recovered != nullptr &&
           vj_workflow_native_instance_restore_retry(recovered, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_state_store_close(store);
    assert(vj_workflow_native_instance_resume_suspension(
               recovered, durable_first.suspension_id).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(recovered_host.scheduled_attempts == std::vector<uint64_t>{1});
    assert(vj_workflow_native_instance_resume_retry(
               recovered, recovered_host.retry_operation_id).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension durable_second{};
    assert(vj_workflow_native_instance_pending_suspension(recovered, &durable_second));
    assert(vj_workflow_native_instance_resume_suspension(
               recovered, durable_second.suspension_id).status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((durable_host.calls == std::vector<std::string>{"prepare"}));
    assert((recovered_host.calls == std::vector<std::string>{"explode", "explode"}));
    vj_workflow_native_instance_destroy(recovered);
    std::remove(state_path);

    Host cancelled_host;
    callbacks.context = &cancelled_host;
    VjWorkflowNativeInstance* cancelled = vj_workflow_native_instance_create(program, 2, &callbacks);
    assert(cancelled != nullptr);
    assert(vj_workflow_native_instance_start(cancelled).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_native_instance_cancel(cancelled).status == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancelled_host.cancelled_waits.size() == 1);
    assert((cancelled_host.calls == std::vector<std::string>{"prepare"}));
    vj_workflow_native_instance_destroy(cancelled);
    return 0;
}
