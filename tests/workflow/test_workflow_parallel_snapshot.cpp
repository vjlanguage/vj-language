#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>

namespace {

struct Host {
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> events;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<VjWorkflowOperationId> cancelled_events;
    std::vector<std::string> tasks;
};

VjWorkflowOperationSpec operation(VjWorkflowOperationId id, VjWorkflowOperationKind kind,
                                  const char* binding = nullptr) {
    return VjWorkflowOperationSpec{id, kind, VjWorkflowSourceLocation{1, 1, 1, 1}, binding,
                                   binding == nullptr ? 0 : std::strlen(binding), 0};
}

void add(VjWorkflowIr* workflow, const VjWorkflowOperationSpec& spec, VjWorkflowBlockId block_id) {
    assert(vj_workflow_ir_add_operation(workflow, &spec) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, block_id, spec.id) == VJ_WORKFLOW_IR_OK);
}

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation_spec,
                   const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->waits.push_back(operation_spec->id);
    return true;
}

bool register_event(void* raw, const VjWorkflowOperationSpec* operation_spec,
                    const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->events.push_back(operation_spec->id);
    return true;
}

void cancel_wait(void* raw, VjWorkflowOperationId operation_id) {
    static_cast<Host*>(raw)->cancelled_waits.push_back(operation_id);
}

void cancel_event(void* raw, VjWorkflowOperationId operation_id) {
    static_cast<Host*>(raw)->cancelled_events.push_back(operation_id);
}

bool execute_task(void* raw, const VjWorkflowOperationSpec* operation_spec,
                  const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->tasks.emplace_back(operation_spec->binding, operation_spec->binding_length);
    return true;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_task;
    callbacks.register_wait = register_wait;
    callbacks.register_event = register_event;
    callbacks.cancel_wait = cancel_wait;
    callbacks.cancel_event = cancel_event;
    callbacks.context = host;
    return callbacks;
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry; uncaught exceptions terminate the test process.
int main() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId block_id = 1; block_id <= 3; ++block_id) {
        assert(vj_workflow_ir_add_block(workflow, block_id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(workflow, operation(1, VJ_WORKFLOW_OPERATION_PARALLEL), 1);
    add(workflow, operation(2, VJ_WORKFLOW_OPERATION_TASK, "afterJoin"), 1);
    add(workflow, operation(3, VJ_WORKFLOW_OPERATION_WAIT, "approval"), 2);
    add(workflow, operation(4, VJ_WORKFLOW_OPERATION_TASK, "afterWait"), 2);
    add(workflow, operation(5, VJ_WORKFLOW_OPERATION_AWAIT_EVENT, "signal"), 3);
    add(workflow, operation(6, VJ_WORKFLOW_OPERATION_TASK, "afterEvent"), 3);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BRANCH, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BRANCH, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks const original_callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_pending_suspension_count(runtime) == 2);
    VjWorkflowPendingSuspension wait{};
    VjWorkflowPendingSuspension event{};
    assert(vj_workflow_runtime_pending_suspension_at(runtime, 0, &wait));
    assert(vj_workflow_runtime_pending_suspension_at(runtime, 1, &event));
    assert(wait.operation_id == 3 && event.operation_id == 5);
    VjWorkflowParallelSnapshot* snapshot = vj_workflow_runtime_snapshot_parallel_suspension(runtime);
    assert(snapshot != nullptr);
    const char* state_path = "/tmp/vj-workflow-parallel-snapshot.sqlite";
    std::remove(state_path);
    VjWorkflowStateStore* state_store = vj_workflow_state_store_open(state_path);
    assert(state_store != nullptr);
    assert(vj_workflow_state_store_save_parallel_snapshot(state_store, "parallel-instance", 23, snapshot));
    assert(vj_workflow_state_store_audit_record_count(state_store, "parallel-instance") == 1);
    VjWorkflowAuditRecord audit{};
    assert(vj_workflow_state_store_audit_record_at(state_store, "parallel-instance", 0, &audit));
    assert(audit.generation == 23 && audit.transition == VJ_WORKFLOW_AUDIT_PARALLEL_SNAPSHOT_SAVED &&
           audit.operation_id == 1);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_parallel_snapshot_destroy(snapshot);
    vj_workflow_state_store_close(state_store);

    state_store = vj_workflow_state_store_open(state_path);
    assert(state_store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_parallel_snapshot(state_store, "parallel-instance", &generation);
    assert(snapshot != nullptr && generation == 23);
    assert(vj_workflow_state_store_audit_record_count(state_store, "parallel-instance") == 2);
    assert(vj_workflow_state_store_audit_record_at(state_store, "parallel-instance", 1, &audit));
    assert(audit.generation == 23 && audit.transition == VJ_WORKFLOW_AUDIT_PARALLEL_SNAPSHOT_RESTORED &&
           audit.operation_id == 1);
    Host recovered_host;
    VjWorkflowRuntimeCallbacks const recovered_callbacks = callbacks_for(&recovered_host);
    runtime = vj_workflow_runtime_restore_parallel_suspension(workflow, &recovered_callbacks, snapshot);
    assert(runtime != nullptr);
    assert(recovered_host.waits.empty() && recovered_host.events.empty());
    assert(vj_workflow_runtime_resume_suspension(runtime, wait.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(recovered_host.tasks.size() == 1 && recovered_host.tasks[0] == "afterWait");
    assert(vj_workflow_runtime_resume_suspension(runtime, event.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.tasks.size() == 3);
    assert(recovered_host.tasks[1] == "afterEvent");
    assert(recovered_host.tasks[2] == "afterJoin");
    vj_workflow_runtime_destroy(runtime);

    Host cancelled_host;
    VjWorkflowRuntimeCallbacks const cancelled_callbacks = callbacks_for(&cancelled_host);
    runtime = vj_workflow_runtime_restore_parallel_suspension(workflow, &cancelled_callbacks, snapshot);
    vj_workflow_parallel_snapshot_destroy(snapshot);
    assert(runtime != nullptr && cancelled_host.waits.empty() && cancelled_host.events.empty());
    assert(vj_workflow_runtime_cancel(runtime));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert((cancelled_host.cancelled_waits == std::vector<VjWorkflowOperationId>{3}));
    assert((cancelled_host.cancelled_events == std::vector<VjWorkflowOperationId>{5}));
    assert(cancelled_host.tasks.empty());
    assert(!vj_workflow_runtime_resume_suspension(runtime, wait.suspension_id));
    assert(!vj_workflow_runtime_resume_suspension(runtime, event.suspension_id));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(state_store);
    std::remove(state_path);
    vj_workflow_ir_destroy(workflow);
    return 0;
}
