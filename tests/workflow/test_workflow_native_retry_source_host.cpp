#include "vj/workflow_native.hpp"
#include "vj/workflow_runtime_view.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    uint64_t attempts = 0;
    VjWorkflowOperationId retry_operation_id = VJ_WORKFLOW_INVALID_ID;
    uint64_t scheduled_attempts = 0;
    uint64_t retry_backoff_ms = 0;
    VjWorkflowRetryBackoffKind retry_backoff_kind = VJ_WORKFLOW_RETRY_BACKOFF_NONE;
};

bool schedule_retry(void* raw, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext* /*execution*/, uint64_t failed_attempt) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || failed_attempt == 0) return false;
    host->retry_operation_id = operation->id;
    host->retry_backoff_kind = operation->retry_backoff_kind;
    host->retry_backoff_ms = vj_workflow_retry_backoff_for_attempt_seeded(
        operation->retry_backoff_ms, operation->retry_backoff_kind, failed_attempt,
        operation->id ^ 0xA0761D6478BD642FULL);
    ++host->scheduled_attempts;
    return true;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments != nullptr || argument_count != 0 || out_result != nullptr ||
        !activity->host_bound || operation->binding_length != std::strlen("unstable") ||
        std::memcmp(operation->binding, "unstable", operation->binding_length) != 0) {
        return false;
    }
    ++host->attempts;
    return host->attempts >= 2;
}

} // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.attempts == 2);
    vj_workflow_native_instance_destroy(instance);

    Host durable_host;
    VjWorkflowHostCallbacks durable_callbacks{};
    durable_callbacks.context = &durable_host;
    durable_callbacks.execute_activity = execute_activity;
    durable_callbacks.schedule_retry = schedule_retry;
    durable_callbacks.durable_retry = true;
    durable_callbacks.retry_backoff_ms = 25;
    VjWorkflowNativeInstance* durable_instance =
        vj_workflow_native_instance_create(program, 1, &durable_callbacks);
    assert(durable_instance != nullptr);
    assert(vj_workflow_native_instance_start(durable_instance).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(durable_host.attempts == 1 && durable_host.scheduled_attempts == 1 &&
           durable_host.retry_operation_id != VJ_WORKFLOW_INVALID_ID);
    if (durable_host.retry_backoff_kind == VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL) {
        assert(durable_host.retry_backoff_ms == 10);
    } else {
        assert(durable_host.retry_backoff_kind == VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL_JITTER &&
               durable_host.retry_backoff_ms >= 1 && durable_host.retry_backoff_ms <= 10);
    }
    vj::WorkflowRetrySnapshotGuard snapshot(
        vj_workflow_native_instance_snapshot_retry(durable_instance));
    assert(snapshot);
    vj::WorkflowRetrySnapshotGuard moved_snapshot(std::move(snapshot));
    assert(!snapshot && moved_snapshot);
    const size_t snapshot_size = vj_workflow_retry_snapshot_serialized_size(moved_snapshot.raw());
    assert(snapshot_size != 0);
    std::vector<uint8_t> snapshot_bytes(snapshot_size);
    assert(!vj_workflow_retry_snapshot_serialize(
        moved_snapshot.raw(), snapshot_bytes.data(), snapshot_bytes.size() - 1));
    assert(vj_workflow_retry_snapshot_serialize(
        moved_snapshot.raw(), snapshot_bytes.data(), snapshot_bytes.size()));
    vj::WorkflowRetrySnapshotGuard restored_snapshot(
        vj_workflow_retry_snapshot_deserialize(snapshot_bytes.data(), snapshot_bytes.size()));
    assert(restored_snapshot);
    const char* store_path = "/tmp/vj-workflow-source-native-retry.sqlite";
    std::remove(store_path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(store_path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry retry_record{
        durable_host.retry_operation_id, 1, 3, 5000};
    assert(vj_workflow_state_store_save_retry_snapshot(
        store, "source-native-retry", 7, &retry_record, restored_snapshot.raw()));
    vj_workflow_state_store_close(store);
    store = vj_workflow_state_store_open(store_path);
    assert(store != nullptr);
    uint64_t restored_generation = 0;
    restored_snapshot.reset(vj_workflow_state_store_load_retry_snapshot(
        store, "source-native-retry", &restored_generation));
    assert(restored_snapshot && restored_generation == 7);
    vj_workflow_state_store_close(store);
    std::remove(store_path);
    VjWorkflowNativeInstance* recovered_instance =
        vj_workflow_native_instance_create(program, 1, &durable_callbacks);
    assert(recovered_instance != nullptr);
    assert(vj_workflow_native_instance_restore_retry(recovered_instance, restored_snapshot.raw()));
    vj_workflow_native_instance_destroy(durable_instance);
    assert(vj_workflow_native_instance_resume_retry(
               recovered_instance, durable_host.retry_operation_id).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(durable_host.attempts == 2);
    vj_workflow_native_instance_destroy(recovered_instance);

    return 0;
}
