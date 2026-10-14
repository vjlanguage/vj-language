#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"
#include "vj/workflow_durable_runtime.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
struct Host { uint64_t failures = 2; uint64_t task_calls = 0; std::vector<uint64_t> scheduled; };
bool task(void* raw, const VjWorkflowOperationSpec* /*unused*/,
          const VjWorkflowExecutionContext* /*unused*/) {
    auto* host = static_cast<Host*>(raw); ++host->task_calls;
    if (host->failures == 0) return true;
    --host->failures; return false;
}
bool schedule(void* raw, const VjWorkflowOperationSpec* /*unused*/,
              const VjWorkflowExecutionContext* /*unused*/, uint64_t attempt) {
    static_cast<Host*>(raw)->scheduled.push_back(attempt); return true;
}
}

int main() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec retry{1, VJ_WORKFLOW_OPERATION_RETRY, {1, 1, 1, 1}, nullptr, 0, 3,
                                        nullptr, 0, 250, VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL};
    const VjWorkflowOperationSpec body{2, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "flaky", 5, 0};
    assert(vj_workflow_ir_add_operation(workflow, &retry) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &body) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    Host host;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = task; callbacks.schedule_retry = schedule; callbacks.context = &host;
    callbacks.durable_retry = true;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr && vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.scheduled.size() == 1 && host.scheduled[0] == 1);
    VjWorkflowRetrySnapshot* snapshot = vj_workflow_runtime_snapshot_retry(runtime);
    assert(snapshot != nullptr);
    const char* path = "/tmp/vj-workflow-durable-retry.sqlite";
    std::remove(path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry retry_record{1, 1, 3, 5000};
    assert(vj_workflow_state_store_save_retry_snapshot(store, "retry-instance", 41, &retry_record, snapshot));
    assert(vj_workflow_state_store_audit_record_count(store, "retry-instance") == 1);
    VjWorkflowAuditRecord audit{};
    assert(vj_workflow_state_store_audit_record_at(store, "retry-instance", 0, &audit));
    assert(audit.generation == 41 && audit.transition == VJ_WORKFLOW_AUDIT_RETRY_SNAPSHOT_SAVED &&
           audit.operation_id == 1);
    assert(vj_workflow_state_store_upsert_timer(store, "retry-instance", 51, 5000, 1));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_retry_snapshot(store, "retry-instance", &generation);
    assert(snapshot != nullptr && generation == 41);
    assert(vj_workflow_state_store_audit_record_count(store, "retry-instance") == 3);
    assert(vj_workflow_state_store_audit_record_at(store, "retry-instance", 2, &audit));
    assert(audit.generation == 41 && audit.transition == VJ_WORKFLOW_AUDIT_RETRY_SNAPSHOT_RESTORED &&
           audit.operation_id == 1);
    VjWorkflowDurableRetry recovered_retry{};
    assert(vj_workflow_state_store_load_retry(store, "retry-instance", &recovered_retry));
    assert(recovered_retry.attempt == 1 && recovered_retry.max_attempts == 3);
    assert(vj_workflow_state_store_audit_record_count(store, "retry-instance") == 4);
    assert(vj_workflow_state_store_audit_record_at(store, "retry-instance", 3, &audit));
    assert(audit.generation == 41 && audit.transition == VJ_WORKFLOW_AUDIT_RETRY_RECORD_RESTORED &&
           audit.operation_id == 1);
    Host recovered_host;
    recovered_host.failures = 1;
    VjWorkflowRuntimeCallbacks recovered_callbacks{};
    recovered_callbacks.execute_task = task; recovered_callbacks.schedule_retry = schedule;
    recovered_callbacks.context = &recovered_host; recovered_callbacks.durable_retry = true;
    recovered_callbacks.retry_backoff_ms = 1000;
    vj_workflow_retry_snapshot_destroy(snapshot);
    assert(vj_workflow_durable_dispatch_due_retry_timer(
               store, 4999, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER);
    assert(vj_workflow_durable_dispatch_due_retry_timer(
               store, 5000, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_DELIVERED);
    assert(recovered_host.task_calls == 1);
    assert(vj_workflow_state_store_load_retry(store, "retry-instance", &recovered_retry));
    assert(recovered_retry.attempt == 2 && recovered_retry.due_unix_ms == 5500);
    assert(vj_workflow_state_store_audit_record_count(store, "retry-instance") == 9);
    assert(vj_workflow_state_store_audit_record_at(store, "retry-instance", 7, &audit));
    assert(audit.generation == 42 && audit.transition == VJ_WORKFLOW_AUDIT_RETRY_TIMER_RESCHEDULED &&
           audit.operation_id == 1);
    assert(vj_workflow_state_store_audit_record_at(store, "retry-instance", 8, &audit));
    assert(audit.generation == 42 && audit.transition == VJ_WORKFLOW_AUDIT_RETRY_RECORD_RESTORED &&
           audit.operation_id == 1);
    snapshot = vj_workflow_state_store_load_retry_snapshot(store, "retry-instance", &generation);
    assert(snapshot != nullptr && generation == 42);
    assert(vj_workflow_state_store_audit_record_count(store, "retry-instance") == 10);
    assert(vj_workflow_state_store_audit_record_at(store, "retry-instance", 9, &audit));
    assert(audit.generation == 42 && audit.transition == VJ_WORKFLOW_AUDIT_RETRY_SNAPSHOT_RESTORED &&
           audit.operation_id == 1);
    vj_workflow_retry_snapshot_destroy(snapshot);
    recovered_host.failures = 0;
    assert(vj_workflow_durable_dispatch_due_retry_timer(
        store, 5500, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_DELIVERED);
    assert(recovered_host.task_calls == 2);
    assert(!vj_workflow_state_store_load_retry(store, "retry-instance", &recovered_retry));
    snapshot = vj_workflow_state_store_load_retry_snapshot(store, "retry-instance", &generation);
    assert(snapshot == nullptr);
    assert(vj_workflow_state_store_audit_record_count(store, "retry-instance") == 14);
    assert(vj_workflow_state_store_audit_record_at(store, "retry-instance", 13, &audit));
    assert(audit.generation == 43 && audit.transition == VJ_WORKFLOW_AUDIT_RETRY_TIMER_COMPLETED &&
           audit.operation_id == 1);
    vj_workflow_state_store_close(store); std::remove(path);
    vj_workflow_ir_destroy(workflow);
    return 0;
}
