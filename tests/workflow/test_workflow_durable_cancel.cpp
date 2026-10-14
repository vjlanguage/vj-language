#include "vj/workflow.hpp"
#include "vj/workflow_durable_runtime.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct Host {
    std::vector<VjWorkflowOperationId> registered_waits;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<std::string> executed_tasks;
};

bool register_wait(void* raw_context, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*execution_context*/) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->registered_waits.push_back(operation->id);
    return true;
}

void cancel_wait(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* host = static_cast<Host*>(raw_context);
    if (host != nullptr) host->cancelled_waits.push_back(operation_id);
}

bool execute_task(void* raw_context, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext* /*execution_context*/) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->executed_tasks.emplace_back(operation->binding, operation->binding_length);
    return true;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.register_wait = register_wait;
    callbacks.cancel_wait = cancel_wait;
    callbacks.execute_task = execute_task;
    callbacks.context = host;
    return callbacks;
}

VjWorkflowIr* create_workflow() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    static const VjWorkflowOperationSpec wait{
        31, VJ_WORKFLOW_OPERATION_WAIT,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "approval", 8, 0};
    static const VjWorkflowOperationSpec after_wait{
        32, VJ_WORKFLOW_OPERATION_TASK,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "afterWait", 9, 0};
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &after_wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, after_wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    return workflow;
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry.
int main() {
    const char* path = "/tmp/vj-workflow-durable-cancel.sqlite";
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());

    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    VjWorkflowIr* workflow = create_workflow();
    Host original_host;
    VjWorkflowRuntimeCallbacks original_callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);

    VjWorkflowRuntimeSnapshot snapshot{};
    assert(vj_workflow_runtime_snapshot_root_suspension(runtime, &snapshot));
    const VjWorkflowDurableRuntimeSnapshot durable_snapshot{11, snapshot};
    assert(vj_workflow_state_store_save_runtime_snapshot(
        store, "cancel-instance", &durable_snapshot));
    assert(vj_workflow_state_store_upsert_timer(store, "cancel-instance", 17, 200000, 31));
    vj_workflow_runtime_destroy(runtime);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowSnapshotClaim held_claim{};
    assert(vj_workflow_state_store_claim_runtime_snapshot(
               store, "cancel-instance", 100, 1000, &held_claim) ==
           VJ_WORKFLOW_SNAPSHOT_CLAIMED);
    assert(held_claim.kind == VJ_WORKFLOW_SNAPSHOT_CLAIM_RUNTIME);
    assert(vj_workflow_durable_cancel_instance(
               store, "cancel-instance", 100, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE);
    assert(vj_workflow_durable_cancel_instance(
               store, "cancel-instance", 1101, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED);
    assert(recovered_host.cancelled_waits.size() == 1);
    assert(recovered_host.cancelled_waits.front() == 31);
    assert(recovered_host.executed_tasks.empty());

    VjWorkflowDurableRuntimeSnapshot remaining{};
    assert(!vj_workflow_state_store_load_runtime_snapshot(
        store, "cancel-instance", &remaining));
    char timer_instance_id[64]{};
    VjWorkflowDurableTimer timer{};
    assert(!vj_workflow_state_store_claim_due_timer(
        store, 200000, 1000, timer_instance_id, sizeof(timer_instance_id), &timer));
    VjWorkflowAuditRecord audit{};
    assert(vj_workflow_state_store_audit_record_count(store, "cancel-instance") == 6);
    assert(vj_workflow_state_store_audit_record_at(store, "cancel-instance", 5, &audit));
    assert(audit.generation == 12 &&
           audit.transition == VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_CANCELLED);
    assert(vj_workflow_durable_cancel_instance(
               store, "cancel-instance", 100, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_NO_SNAPSHOT);

    vj_workflow_state_store_close(store);
    vj_workflow_ir_destroy(workflow);
    return 0;
}
