#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

namespace {

struct Host {
    std::vector<VjWorkflowOperationId> waits;
    std::vector<std::string> tasks;
};

bool register_wait(void* raw_context, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
}

bool execute_task(void* raw_context, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->tasks.emplace_back(operation->binding, operation->binding_length);
    return std::string(operation->binding, operation->binding_length) != "explode";
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.context = host;
    callbacks.register_wait = register_wait;
    callbacks.execute_task = execute_task;
    callbacks.durable_retry = true;
    return callbacks;
}

VjWorkflowIr* create_workflow() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId block = 1; block <= 5; ++block) {
        assert(vj_workflow_ir_add_block(workflow, block) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowSourceLocation location{1, 1, 1, 1};
    const VjWorkflowOperationSpec retry{
        1, VJ_WORKFLOW_OPERATION_RETRY, location, nullptr, 0, 2, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec parallel{
        2, VJ_WORKFLOW_OPERATION_PARALLEL, location, nullptr, 0, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec explode{
        3, VJ_WORKFLOW_OPERATION_TASK, location, "explode", 7, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec prepare{
        4, VJ_WORKFLOW_OPERATION_TASK, location, "prepare", 7, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec approval{
        5, VJ_WORKFLOW_OPERATION_WAIT, location, "approval", 8, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec signal{
        6, VJ_WORKFLOW_OPERATION_WAIT, location, "signal", 6, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec undo{
        7, VJ_WORKFLOW_OPERATION_TASK, location, "undo", 4, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    for (const VjWorkflowOperationSpec* operation :
         {&retry, &parallel, &explode, &prepare, &approval, &signal, &undo}) {
        assert(vj_workflow_ir_add_operation(workflow, operation) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(workflow, 1, retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, parallel.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, explode.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, prepare.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, approval.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, signal.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, undo.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, retry.id, VJ_WORKFLOW_CHILD_BODY, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, parallel.id, VJ_WORKFLOW_CHILD_BRANCH, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, parallel.id, VJ_WORKFLOW_CHILD_BRANCH, 4) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, prepare.id, VJ_WORKFLOW_CHILD_COMPENSATION, 5) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    return workflow;
}

}  // namespace

int main() {
    const char* path = "/tmp/vj-workflow-retry-parallel-compensation.sqlite";
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    VjWorkflowIr* workflow = create_workflow();

    Host original_host;
    VjWorkflowRuntimeCallbacks original_callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(runtime != nullptr &&
           vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(original_host.tasks == std::vector<std::string>{"prepare"});
    assert(original_host.waits.size() == 2);
    VjWorkflowPendingSuspension first{};
    VjWorkflowPendingSuspension second{};
    assert(vj_workflow_runtime_pending_suspension_at(runtime, 0, &first));
    assert(vj_workflow_runtime_pending_suspension_at(runtime, 1, &second));

    VjWorkflowRetrySnapshot* snapshot = vj_workflow_runtime_snapshot_retry(runtime);
    assert(snapshot != nullptr);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    VjWorkflowRetrySnapshotState state{};
    assert(vj_workflow_retry_snapshot_state(snapshot, &state));
    const VjWorkflowDurableRetry record{state.operation_id, state.attempt, state.max_attempts, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(store, "retry-parallel-compensation", 19,
                                                       &record, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_retry_snapshot(
        store, "retry-parallel-compensation", &generation);
    if (snapshot == nullptr || generation != 19) {
        std::fprintf(stderr, "retry snapshot load failed: snapshot=%p generation=%llu\n",
                     static_cast<void*>(snapshot), static_cast<unsigned long long>(generation));
    }
    assert(snapshot != nullptr && generation == 19);
    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    runtime = vj_workflow_runtime_restore_retry(workflow, &recovered_callbacks, snapshot);
    assert(runtime != nullptr);
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_state_store_close(store);

    assert(vj_workflow_runtime_resume_suspension(runtime, first.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_resume_suspension(runtime, second.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((recovered_host.tasks == std::vector<std::string>{"explode", "undo"}));
    vj_workflow_runtime_destroy(runtime);

    vj_workflow_ir_destroy(workflow);
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    return 0;
}
