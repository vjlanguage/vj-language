#include "vj/workflow.hpp"
#include "vj/workflow_durable_runtime.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <cstdint>

namespace {

struct Host {
    uint64_t failures = 1;
    uint64_t task_calls = 0;
};

bool execute_task(void* raw, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || operation->id != 2) return false;
    ++host->task_calls;
    if (host->failures == 0) return true;
    --host->failures;
    return false;
}

bool schedule_retry(void*, const VjWorkflowOperationSpec*,
                    const VjWorkflowExecutionContext*, uint64_t attempt) {
    return attempt > 0;
}

VjWorkflowIr* create_workflow() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec retry{
        1, VJ_WORKFLOW_OPERATION_RETRY, {1, 1, 1, 1}, nullptr, 0, 3,
        nullptr, 0, 100, VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL_JITTER};
    const VjWorkflowOperationSpec task{
        2, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "flaky", 5, 0};
    assert(vj_workflow_ir_add_operation(workflow, &retry) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &task) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, task.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, retry.id, VJ_WORKFLOW_CHILD_BODY, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    return workflow;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_task;
    callbacks.schedule_retry = schedule_retry;
    callbacks.context = host;
    callbacks.durable_retry = true;
    return callbacks;
}

}  // namespace

int main() {
    constexpr uint64_t kSeed = 1 ^ 0xA0761D6478BD642FULL;
    constexpr uint64_t kNow = 10000;
    const char* path = "/tmp/vj-workflow-retry-exponential-jitter.sqlite";
    std::remove(path);
    std::remove("/tmp/vj-workflow-retry-exponential-jitter.sqlite-wal");
    std::remove("/tmp/vj-workflow-retry-exponential-jitter.sqlite-shm");
    VjWorkflowIr* workflow = create_workflow();

    const uint64_t first_delay = vj_workflow_retry_backoff_for_attempt_seeded(
        100, VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL_JITTER, 1, kSeed);
    const uint64_t second_delay = vj_workflow_retry_backoff_for_attempt_seeded(
        100, VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL_JITTER, 2, kSeed);
    assert(first_delay >= 1 && first_delay <= 100);
    assert(second_delay >= 1 && second_delay <= 200);
    assert(vj_workflow_retry_backoff_for_attempt_seeded(
               100, VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL_JITTER, 1, kSeed) == first_delay);
    const uint64_t saturated_delay = vj_workflow_retry_backoff_for_attempt_seeded(
        UINT64_MAX, VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL_JITTER, 2, kSeed);
    assert(saturated_delay >= 1 && saturated_delay <= UINT64_MAX);

    Host host;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr && vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.task_calls == 1);
    VjWorkflowRetrySnapshot* snapshot = vj_workflow_runtime_snapshot_retry(runtime);
    assert(snapshot != nullptr);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry retry_record{1, 1, 3, kNow + first_delay};
    assert(vj_workflow_state_store_save_retry_snapshot(
        store, "jitter-instance", 1, &retry_record, snapshot));
    assert(vj_workflow_state_store_upsert_timer(
        store, "jitter-instance", 2, retry_record.due_unix_ms, 1));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    assert(vj_workflow_durable_dispatch_due_retry_timer(
               store, kNow + first_delay - 1, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER);
    assert(vj_workflow_durable_dispatch_due_retry_timer(
               store, kNow + first_delay, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_DELIVERED);
    assert(recovered_host.task_calls == 1);
    VjWorkflowDurableRetry recovered_retry{};
    assert(vj_workflow_state_store_load_retry(store, "jitter-instance", &recovered_retry));
    assert(recovered_retry.attempt == 2 && recovered_retry.due_unix_ms ==
           kNow + first_delay + second_delay);

    recovered_host.failures = 0;
    assert(vj_workflow_durable_dispatch_due_retry_timer(
               store, recovered_retry.due_unix_ms, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_DELIVERED);
    assert(recovered_host.task_calls == 2);
    assert(!vj_workflow_state_store_load_retry(store, "jitter-instance", &recovered_retry));
    vj_workflow_state_store_close(store);
    vj_workflow_ir_destroy(workflow);
    std::remove(path);
    std::remove("/tmp/vj-workflow-retry-exponential-jitter.sqlite-wal");
    std::remove("/tmp/vj-workflow-retry-exponential-jitter.sqlite-shm");
    return 0;
}
