#include "vj/workflow.hpp"
#include "vj/workflow_durable_runtime.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

namespace {

struct Host {
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<std::string> executed_tasks;
};

bool register_wait(void*, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*) {
    return true;
}

void cancel_wait(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* host = static_cast<Host*>(raw_context);
    if (host != nullptr) host->cancelled_waits.push_back(operation_id);
}

bool execute_task(void* raw_context, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext*) {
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

bool save_suspended(VjWorkflowStateStore* store, const char* instance_id,
                    VjWorkflowIr* workflow) {
    Host host;
    const VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    if (runtime == nullptr || vj_workflow_runtime_run(runtime) != VJ_WORKFLOW_RUNTIME_SUSPENDED) {
        vj_workflow_runtime_destroy(runtime);
        return false;
    }
    VjWorkflowRuntimeSnapshot snapshot{};
    const bool captured = vj_workflow_runtime_snapshot_root_suspension(runtime, &snapshot);
    const VjWorkflowDurableRuntimeSnapshot durable_snapshot{11, snapshot};
    const bool saved = captured && vj_workflow_state_store_save_runtime_snapshot(
        store, instance_id, &durable_snapshot);
    vj_workflow_runtime_destroy(runtime);
    return saved;
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry.
int main() {
    const char* path = "/tmp/vj-workflow-durable-cancel-after-timer-claim.sqlite";
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());

    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    VjWorkflowIr* workflow = create_workflow();
    assert(save_suspended(store, "cancel-after-timer-claim", workflow));
    assert(vj_workflow_state_store_upsert_timer_for_suspension(
        store, "cancel-after-timer-claim", 17, 200000, 31, 0));

    Host host;
    const VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&host);
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 200000, 1000, workflow, &callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_DELIVERED);
    // The timer was valid and consumed, so this is not the M14 boundary.
    assert(host.executed_tasks.size() == 1 && host.cancelled_waits.empty());

    assert(save_suspended(store, "cancel-after-failed-timer", workflow));
    assert(vj_workflow_state_store_upsert_timer_for_suspension(
        store, "cancel-after-failed-timer", 27, 300000, 31, 999999));
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 300000, 1000, workflow, &callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE);
    assert(vj_workflow_durable_cancel_instance(
               store, "cancel-after-failed-timer", 300000, 1000, workflow, &callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE);
    assert(host.cancelled_waits.empty());

    assert(vj_workflow_durable_cancel_instance(
               store, "cancel-after-failed-timer", 301001, 1000, workflow, &callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED);
    assert(host.cancelled_waits.size() == 1 && host.cancelled_waits.front() == 31);
    assert(host.executed_tasks.size() == 1);
    VjWorkflowDurableRuntimeSnapshot remaining{};
    assert(!vj_workflow_state_store_load_runtime_snapshot(
        store, "cancel-after-failed-timer", &remaining));
    char timer_instance_id[128]{};
    VjWorkflowDurableTimer timer{};
    assert(!vj_workflow_state_store_claim_due_timer(
        store, 301001, 1000, timer_instance_id, sizeof(timer_instance_id), &timer));
    assert(vj_workflow_durable_cancel_instance(
               store, "cancel-after-failed-timer", 301001, 1000, workflow, &callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_NO_SNAPSHOT);

    vj_workflow_ir_destroy(workflow);
    vj_workflow_state_store_close(store);
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    return 0;
}
