#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
struct Host {
    std::vector<VjWorkflowOperationId> tasks;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    uint64_t waits = 0;
};

bool register_wait(void* raw, const VjWorkflowOperationSpec* /*unused*/,
                   const VjWorkflowExecutionContext* /*unused*/) {
    ++static_cast<Host*>(raw)->waits;
    return true;
}

bool task(void* raw, const VjWorkflowOperationSpec* operation,
          const VjWorkflowExecutionContext* /*unused*/) {
    auto* host = static_cast<Host*>(raw);
    host->tasks.push_back(operation->id);
    return operation->id != 4;
}

void cancel_wait(void* raw, VjWorkflowOperationId operation_id) {
    static_cast<Host*>(raw)->cancelled_waits.push_back(operation_id);
}

void verify_cancellation_and_restore(VjWorkflowIr* workflow, const char* database_path,
                                     uint64_t suspension_id) {
    Host host;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.register_wait = register_wait;
    callbacks.cancel_wait = cancel_wait;
    callbacks.execute_task = task;
    callbacks.durable_retry = true;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr && vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension suspension{};
    assert(vj_workflow_runtime_pending_suspension(runtime, &suspension));
    assert(vj_workflow_runtime_cancel(runtime));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert((host.cancelled_waits == std::vector<VjWorkflowOperationId>{3}));
    assert(!vj_workflow_runtime_cancel(runtime));
    assert(!vj_workflow_runtime_resume_suspension(runtime, suspension.suspension_id));
    vj_workflow_runtime_destroy(runtime);

    Host restored_host;
    VjWorkflowRuntimeCallbacks restored_callbacks{};
    restored_callbacks.context = &restored_host;
    restored_callbacks.register_wait = register_wait;
    restored_callbacks.cancel_wait = cancel_wait;
    restored_callbacks.execute_task = task;
    restored_callbacks.durable_retry = true;
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    VjWorkflowRetrySnapshot* snapshot = vj_workflow_state_store_load_retry_snapshot(
        store, "suspended-try-instance", &generation);
    assert(snapshot != nullptr && generation == 9);
    runtime = vj_workflow_runtime_restore_retry(workflow, &restored_callbacks, snapshot);
    vj_workflow_retry_snapshot_destroy(snapshot);
    assert(runtime != nullptr && restored_host.waits == 0);
    VjWorkflowPendingSuspension restored_suspension{};
    assert(vj_workflow_runtime_pending_suspension(runtime, &restored_suspension));
    assert(restored_suspension.suspension_id == suspension_id);
    assert(vj_workflow_runtime_cancel(runtime));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert((restored_host.cancelled_waits == std::vector<VjWorkflowOperationId>{3}));
    assert(!vj_workflow_runtime_resume_suspension(runtime, restored_suspension.suspension_id));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);
}
}

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry; uncaught exceptions terminate the test process.
int main() {
    const char* database_path = "/tmp/vj-workflow-suspended-try.sqlite";
    std::remove(database_path);
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId block_id = 1; block_id <= 5; ++block_id) {
        assert(vj_workflow_ir_add_block(workflow, block_id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec retry{1, VJ_WORKFLOW_OPERATION_RETRY, {1, 1, 1, 1}, nullptr, 0, 2};
    const VjWorkflowOperationSpec try_operation{2, VJ_WORKFLOW_OPERATION_TRY, {1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec wait{3, VJ_WORKFLOW_OPERATION_WAIT, {1, 1, 1, 1}, "approval", 8, 0};
    const VjWorkflowOperationSpec body_fail{4, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "bodyFail", 5, 0};
    const VjWorkflowOperationSpec caught{5, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "caught", 5, 0};
    const VjWorkflowOperationSpec finally{6, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "finally", 5, 0};
    for (const VjWorkflowOperationSpec* operation : {&retry, &try_operation, &wait, &body_fail, &caught, &finally}) {
        assert(vj_workflow_ir_add_operation(workflow, operation) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(workflow, 1, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, 6) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 2, VJ_WORKFLOW_CHILD_BODY, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 2, VJ_WORKFLOW_CHILD_CATCH, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 2, VJ_WORKFLOW_CHILD_FINALLY, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host host;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.register_wait = register_wait;
    callbacks.execute_task = task;
    callbacks.durable_retry = true;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension suspension{};
    assert(vj_workflow_runtime_pending_suspension(runtime, &suspension));
    assert(host.waits == 1);
    VjWorkflowRetrySnapshot* snapshot = vj_workflow_runtime_snapshot_retry(runtime);
    assert(snapshot != nullptr);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry retry_record{1, 1, 2, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(
        store, "suspended-try-instance", 9, &retry_record, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_retry_snapshot(store, "suspended-try-instance", &generation);
    assert(snapshot != nullptr && generation == 9);
    runtime = vj_workflow_runtime_restore_retry(workflow, &callbacks, snapshot);
    vj_workflow_retry_snapshot_destroy(snapshot);
    assert(runtime != nullptr);
    VjWorkflowPendingSuspension restored{};
    assert(vj_workflow_runtime_pending_suspension(runtime, &restored));
    assert(restored.suspension_id == suspension.suspension_id);
    assert(host.waits == 1);
    assert(vj_workflow_runtime_resume_suspension(runtime, restored.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((host.tasks == std::vector<VjWorkflowOperationId>{4, 5, 6}));
    assert(!vj_workflow_runtime_resume_suspension(runtime, restored.suspension_id));
    assert((host.tasks == std::vector<VjWorkflowOperationId>{4, 5, 6}));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    verify_cancellation_and_restore(workflow, database_path, suspension.suspension_id);
    vj_workflow_ir_destroy(workflow);
    std::remove(database_path);
    return 0;
}
