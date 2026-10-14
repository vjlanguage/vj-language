#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
struct Host {
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> timeouts;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<VjWorkflowOperationId> cancelled_timeouts;
    std::vector<VjWorkflowOperationId> tasks;
};

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->waits.push_back(operation->id);
    return true;
}

bool register_timeout(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->timeouts.push_back(operation->id);
    return true;
}

void cancel_wait(void* raw, VjWorkflowOperationId operation_id) {
    static_cast<Host*>(raw)->cancelled_waits.push_back(operation_id);
}

void cancel_timeout(void* raw, VjWorkflowOperationId operation_id) {
    static_cast<Host*>(raw)->cancelled_timeouts.push_back(operation_id);
}

bool task(void* raw, const VjWorkflowOperationSpec* operation,
          const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->tasks.push_back(operation->id);
    return true;
}
}

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry; uncaught exceptions terminate the test process.
int main() {
    const char* database_path = "/tmp/vj-workflow-suspended-try-timeout.sqlite";
    std::remove(database_path);
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId block_id = 1; block_id <= 6; ++block_id) {
        assert(vj_workflow_ir_add_block(workflow, block_id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec retry{1, VJ_WORKFLOW_OPERATION_RETRY, {1, 1, 1, 1}, nullptr, 0, 2};
    const VjWorkflowOperationSpec try_operation{2, VJ_WORKFLOW_OPERATION_TRY, {1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec timeout{3, VJ_WORKFLOW_OPERATION_TIMEOUT, {1, 1, 1, 1}, nullptr, 0, 100};
    const VjWorkflowOperationSpec wait{4, VJ_WORKFLOW_OPERATION_WAIT, {1, 1, 1, 1}, "approval", 8, 0};
    const VjWorkflowOperationSpec timed_out{5, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "timedOut", 5, 0};
    const VjWorkflowOperationSpec finally{6, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "finally", 5, 0};
    for (const VjWorkflowOperationSpec* operation : {&retry, &try_operation, &timeout, &wait, &timed_out, &finally}) {
        assert(vj_workflow_ir_add_operation(workflow, operation) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(workflow, 1, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 6, 6) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 2, VJ_WORKFLOW_CHILD_BODY, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 2, VJ_WORKFLOW_CHILD_FINALLY, 6) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 3, VJ_WORKFLOW_CHILD_BODY, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 3, VJ_WORKFLOW_CHILD_TIMEOUT, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host host;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.register_wait = register_wait;
    callbacks.register_timeout = register_timeout;
    callbacks.cancel_wait = cancel_wait;
    callbacks.cancel_timeout = cancel_timeout;
    callbacks.execute_task = task;
    callbacks.durable_retry = true;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr && vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert((host.waits == std::vector<VjWorkflowOperationId>{4}));
    assert((host.timeouts == std::vector<VjWorkflowOperationId>{3}));
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(runtime, &pending));
    VjWorkflowRetrySnapshot* snapshot = vj_workflow_runtime_snapshot_retry(runtime);
    assert(snapshot != nullptr);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry retry_record{1, 1, 2, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(
        store, "suspended-try-timeout-instance", 11, &retry_record, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    Host restored_host;
    callbacks.context = &restored_host;
    store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_retry_snapshot(
        store, "suspended-try-timeout-instance", &generation);
    assert(snapshot != nullptr && generation == 11);
    runtime = vj_workflow_runtime_restore_retry(workflow, &callbacks, snapshot);
    assert(runtime != nullptr && restored_host.waits.empty() && restored_host.timeouts.empty());
    assert(vj_workflow_runtime_expire_timeout(runtime, 3));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((restored_host.cancelled_waits == std::vector<VjWorkflowOperationId>{4}));
    assert((restored_host.tasks == std::vector<VjWorkflowOperationId>{5, 6}));
    assert(!vj_workflow_runtime_expire_timeout(runtime, 3));
    vj_workflow_runtime_destroy(runtime);

    Host cancelled_host;
    callbacks.context = &cancelled_host;
    runtime = vj_workflow_runtime_restore_retry(workflow, &callbacks, snapshot);
    vj_workflow_retry_snapshot_destroy(snapshot);
    assert(runtime != nullptr && cancelled_host.waits.empty() && cancelled_host.timeouts.empty());
    assert(vj_workflow_runtime_cancel(runtime));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert((cancelled_host.cancelled_waits == std::vector<VjWorkflowOperationId>{4}));
    assert((cancelled_host.cancelled_timeouts == std::vector<VjWorkflowOperationId>{3}));
    assert(cancelled_host.tasks.empty());
    assert(!vj_workflow_runtime_resume_suspension(runtime, pending.suspension_id));
    assert(!vj_workflow_runtime_expire_timeout(runtime, 3));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);
    vj_workflow_ir_destroy(workflow);
    std::remove(database_path);
    return 0;
}
