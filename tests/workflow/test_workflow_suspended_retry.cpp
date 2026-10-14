#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
struct Host { uint64_t failures = 2; std::vector<uint64_t> scheduled; std::vector<uint64_t> waits; std::vector<uint64_t> compensations; };
bool register_wait(void* raw, const VjWorkflowOperationSpec* /*unused*/,
                   const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->waits.push_back(1); return true;
}
bool task(void* raw, const VjWorkflowOperationSpec* operation,
          const VjWorkflowExecutionContext* /*unused*/) {
    auto* host = static_cast<Host*>(raw);
    if (operation->id == 3) return true;
    if (operation->id == 6) { host->compensations.push_back(operation->id); return true; }
    if (host->failures == 0) return true;
    --host->failures; return false;
}
bool schedule(void* raw, const VjWorkflowOperationSpec* /*unused*/,
              const VjWorkflowExecutionContext* /*unused*/, uint64_t attempt) {
    static_cast<Host*>(raw)->scheduled.push_back(attempt); return true;
}
}

int main() {
    const char* database_path = "/tmp/vj-workflow-suspended-retry.sqlite";
    std::remove(database_path);
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec retry{1, VJ_WORKFLOW_OPERATION_RETRY, {1, 1, 1, 1}, nullptr, 0, 2};
    const VjWorkflowOperationSpec prepare{3, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "prepare", 7, 0};
    const VjWorkflowOperationSpec wait{4, VJ_WORKFLOW_OPERATION_WAIT, {1, 1, 1, 1}, "approval", 8, 0};
    const VjWorkflowOperationSpec body_task{5, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "flaky", 5, 0};
    const VjWorkflowOperationSpec undo{6, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "undo", 4, 0};
    for (const VjWorkflowOperationSpec* operation : {&retry, &prepare, &wait, &body_task, &undo}) {
        assert(vj_workflow_ir_add_operation(workflow, operation) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(workflow, 1, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, 6) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 3, VJ_WORKFLOW_CHILD_COMPENSATION, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    Host host;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.register_wait = register_wait; callbacks.execute_task = task; callbacks.schedule_retry = schedule;
    callbacks.context = &host; callbacks.durable_retry = true;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr && vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension first{};
    assert(vj_workflow_runtime_pending_suspension(runtime, &first));
    VjWorkflowRetrySnapshot* snapshot = vj_workflow_runtime_snapshot_retry(runtime);
    assert(snapshot != nullptr);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry retry_record{1, 1, 2, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(
        store, "suspended-retry-instance", 7, &retry_record, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_retry_snapshot(store, "suspended-retry-instance", &generation);
    assert(snapshot != nullptr && generation == 7);
    runtime = vj_workflow_runtime_restore_retry(workflow, &callbacks, snapshot);
    vj_workflow_retry_snapshot_destroy(snapshot);
    assert(runtime != nullptr);
    VjWorkflowPendingSuspension restored_first{};
    assert(vj_workflow_runtime_pending_suspension(runtime, &restored_first));
    assert(restored_first.suspension_id == first.suspension_id);
    assert(host.waits.size() == 1);
    assert(vj_workflow_runtime_resume_suspension(runtime, restored_first.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.scheduled.size() == 1 && host.scheduled[0] == 1);
    assert(vj_workflow_runtime_resume_retry(runtime, 1));
    VjWorkflowPendingSuspension second{};
    assert(vj_workflow_runtime_pending_suspension(runtime, &second));
    assert(second.suspension_id != first.suspension_id);
    assert(vj_workflow_runtime_resume_suspension(runtime, second.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert(host.waits.size() == 2 && host.compensations.size() == 2);
    vj_workflow_runtime_destroy(runtime); vj_workflow_state_store_close(store);
    vj_workflow_ir_destroy(workflow); std::remove(database_path);
    return 0;
}
