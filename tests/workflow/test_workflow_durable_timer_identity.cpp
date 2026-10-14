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
    std::vector<VjWorkflowOperationId> waits;
    std::vector<std::string> tasks;
};

bool register_wait(void* raw_context, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*execution_context*/) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
}

bool execute_task(void* raw_context, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext* /*execution_context*/) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->tasks.emplace_back(operation->binding, operation->binding_length);
    return true;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.register_wait = register_wait;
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
                    VjWorkflowIr* workflow, uint64_t generation,
                    VjWorkflowRuntimeSnapshot* out_snapshot) {
    Host host;
    const VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    if (runtime == nullptr || vj_workflow_runtime_run(runtime) != VJ_WORKFLOW_RUNTIME_SUSPENDED ||
        !vj_workflow_runtime_snapshot_root_suspension(runtime, out_snapshot)) {
        vj_workflow_runtime_destroy(runtime);
        return false;
    }
    const VjWorkflowDurableRuntimeSnapshot durable{generation, *out_snapshot};
    const bool saved = vj_workflow_state_store_save_runtime_snapshot(
        store, instance_id, &durable);
    vj_workflow_runtime_destroy(runtime);
    return saved;
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry.
int main() {
    const char* path = "/tmp/vj-workflow-durable-timer-identity.sqlite";
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    VjWorkflowIr* workflow = create_workflow();

    VjWorkflowRuntimeSnapshot mismatched_snapshot{};
    assert(save_suspended(store, "mismatched", workflow, 11, &mismatched_snapshot));
    assert(vj_workflow_state_store_upsert_timer_for_suspension(
        store, "mismatched", 17, 200000, 31,
        mismatched_snapshot.pending_suspension.suspension_id + 1));
    Host mismatched_host;
    const VjWorkflowRuntimeCallbacks mismatched_callbacks = callbacks_for(&mismatched_host);
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 200000, 1000, workflow, &mismatched_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE);
    assert(mismatched_host.tasks.empty());

    VjWorkflowRuntimeSnapshot matching_snapshot{};
    assert(save_suspended(store, "matching", workflow, 21, &matching_snapshot));
    assert(vj_workflow_state_store_upsert_timer_for_suspension(
        store, "matching", 27, 200000, 31,
        matching_snapshot.pending_suspension.suspension_id));
    Host matching_host;
    const VjWorkflowRuntimeCallbacks matching_callbacks = callbacks_for(&matching_host);
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 200000, 1000, workflow, &matching_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_DELIVERED);
    assert(matching_host.tasks.size() == 1 && matching_host.tasks.front() == "afterWait");
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 200000, 1000, workflow, &matching_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER);

    vj_workflow_ir_destroy(workflow);
    vj_workflow_state_store_close(store);
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    return 0;
}
