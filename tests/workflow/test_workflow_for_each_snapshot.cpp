#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

struct Host {
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<uint64_t> task_iterations;
};

bool enumerate(void* /*unused*/, const VjWorkflowOperationSpec* /*unused*/, uint64_t* count) {
    *count = 3;
    return true;
}

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->waits.push_back(operation->id);
    return true;
}

void cancel_wait(void* raw, VjWorkflowOperationId operation_id) {
    static_cast<Host*>(raw)->cancelled_waits.push_back(operation_id);
}

bool execute_task(void* raw, const VjWorkflowOperationSpec* /*unused*/,
                  const VjWorkflowExecutionContext* context) {
    static_cast<Host*>(raw)->task_iterations.push_back(context->iteration_index);
    return true;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.enumerate_for_each = enumerate;
    callbacks.register_wait = register_wait;
    callbacks.cancel_wait = cancel_wait;
    callbacks.execute_task = execute_task;
    callbacks.context = host;
    return callbacks;
}

void add(VjWorkflowIr* workflow, const VjWorkflowOperationSpec& operation, VjWorkflowBlockId block) {
    assert(vj_workflow_ir_add_operation(workflow, &operation) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, block, operation.id) == VJ_WORKFLOW_IR_OK);
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry; uncaught exceptions terminate the test process.
int main() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec for_each{1, VJ_WORKFLOW_OPERATION_FOR_EACH,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "items", 5, 2};
    const VjWorkflowOperationSpec wait{2, VJ_WORKFLOW_OPERATION_WAIT,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "approval", 8, 0};
    const VjWorkflowOperationSpec task{3, VJ_WORKFLOW_OPERATION_TASK,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "afterWait", 9, 0};
    add(workflow, for_each, 1);
    add(workflow, wait, 2);
    add(workflow, task, 2);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks const original_callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension first{};
    VjWorkflowPendingSuspension second{};
    assert(vj_workflow_runtime_pending_suspension_at(runtime, 0, &first));
    assert(vj_workflow_runtime_pending_suspension_at(runtime, 1, &second));
    VjWorkflowForEachSnapshot* snapshot = vj_workflow_runtime_snapshot_for_each_suspension(runtime);
    assert(snapshot != nullptr);
    const char* path = "/tmp/vj-workflow-for-each-snapshot.sqlite";
    std::remove(path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_save_for_each_snapshot(store, "for-each-instance", 29, snapshot));
    assert(vj_workflow_state_store_audit_record_count(store, "for-each-instance") == 1);
    VjWorkflowAuditRecord audit{};
    assert(vj_workflow_state_store_audit_record_at(store, "for-each-instance", 0, &audit));
    assert(audit.generation == 29 && audit.transition == VJ_WORKFLOW_AUDIT_FOR_EACH_SNAPSHOT_SAVED &&
           audit.operation_id == 1);
    vj_workflow_for_each_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_for_each_snapshot(store, "for-each-instance", &generation);
    assert(snapshot != nullptr && generation == 29);
    assert(vj_workflow_state_store_audit_record_count(store, "for-each-instance") == 2);
    assert(vj_workflow_state_store_audit_record_at(store, "for-each-instance", 1, &audit));
    assert(audit.generation == 29 && audit.transition == VJ_WORKFLOW_AUDIT_FOR_EACH_SNAPSHOT_RESTORED &&
           audit.operation_id == 1);
    Host recovered_host;
    VjWorkflowRuntimeCallbacks const recovered_callbacks = callbacks_for(&recovered_host);
    runtime = vj_workflow_runtime_restore_for_each_suspension(workflow, &recovered_callbacks, snapshot);
    assert(runtime != nullptr && recovered_host.waits.empty());
    assert(vj_workflow_runtime_resume_suspension(runtime, first.suspension_id));
    assert(recovered_host.task_iterations.size() == 1 && recovered_host.task_iterations[0] == 0);
    assert(vj_workflow_runtime_pending_suspension_count(runtime) == 2);
    VjWorkflowPendingSuspension pending{};
    uint64_t third_id = 0;
    for (size_t index = 0; index < 2; ++index) {
        assert(vj_workflow_runtime_pending_suspension_at(runtime, index, &pending));
        if (pending.suspension_id != second.suspension_id) third_id = pending.suspension_id;
    }
    assert(third_id != 0);
    assert(vj_workflow_runtime_resume_suspension(runtime, second.suspension_id));
    assert(vj_workflow_runtime_resume_suspension(runtime, third_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.task_iterations.size() == 3);
    assert(recovered_host.task_iterations[0] == 0);
    assert(recovered_host.task_iterations[1] == 1);
    assert(recovered_host.task_iterations[2] == 2);
    vj_workflow_runtime_destroy(runtime);

    Host cancelled_host;
    VjWorkflowRuntimeCallbacks const cancelled_callbacks = callbacks_for(&cancelled_host);
    runtime = vj_workflow_runtime_restore_for_each_suspension(workflow, &cancelled_callbacks, snapshot);
    vj_workflow_for_each_snapshot_destroy(snapshot);
    assert(runtime != nullptr && cancelled_host.waits.empty());
    assert(vj_workflow_runtime_cancel(runtime));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert((cancelled_host.cancelled_waits == std::vector<VjWorkflowOperationId>{2, 2}));
    assert(cancelled_host.task_iterations.empty());
    assert(!vj_workflow_runtime_resume_suspension(runtime, first.suspension_id));
    assert(!vj_workflow_runtime_resume_suspension(runtime, second.suspension_id));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);
    std::remove(path);
    vj_workflow_ir_destroy(workflow);
    return 0;
}
