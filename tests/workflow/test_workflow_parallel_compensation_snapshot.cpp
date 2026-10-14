#include "vj/workflow.hpp"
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
    std::vector<VjWorkflowOperationId> compensations;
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
    callbacks.register_wait = register_wait;
    callbacks.execute_task = execute_task;
    callbacks.context = host;
    return callbacks;
}

VjWorkflowIr* create_workflow() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId block = 1; block <= 4; ++block) {
        assert(vj_workflow_ir_add_block(workflow, block) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowSourceLocation location{1, 1, 1, 1};
    const VjWorkflowOperationSpec parallel{
        1, VJ_WORKFLOW_OPERATION_PARALLEL, location, nullptr, 0, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec after_join{
        2, VJ_WORKFLOW_OPERATION_TASK, location, "explode", 7, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec prepare{
        3, VJ_WORKFLOW_OPERATION_TASK, location, "prepare", 7, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec wait_a{
        4, VJ_WORKFLOW_OPERATION_WAIT, location, "approval", 8, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec wait_b{
        5, VJ_WORKFLOW_OPERATION_WAIT, location, "signal", 6, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec undo{
        6, VJ_WORKFLOW_OPERATION_TASK, location, "undo", 4, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    for (const VjWorkflowOperationSpec* operation :
         {&parallel, &after_join, &prepare, &wait_a, &wait_b, &undo}) {
        assert(vj_workflow_ir_add_operation(workflow, operation) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(workflow, 1, parallel.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, after_join.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, prepare.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, wait_a.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, wait_b.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, undo.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, parallel.id, VJ_WORKFLOW_CHILD_BRANCH, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, parallel.id, VJ_WORKFLOW_CHILD_BRANCH, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, prepare.id, VJ_WORKFLOW_CHILD_COMPENSATION, 4) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    return workflow;
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry.
int main() {
    const char* path = "/tmp/vj-workflow-parallel-compensation-snapshot.sqlite";
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    VjWorkflowIr* workflow = create_workflow();

    Host original_host;
    VjWorkflowRuntimeCallbacks original_callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(runtime != nullptr &&
           vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    const std::vector<std::string> expected_prepare{"prepare"};
    assert(original_host.tasks == expected_prepare);
    VjWorkflowPendingSuspension first{};
    VjWorkflowPendingSuspension second{};
    assert(vj_workflow_runtime_pending_suspension_at(runtime, 0, &first));
    assert(vj_workflow_runtime_pending_suspension_at(runtime, 1, &second));
    VjWorkflowParallelSnapshot* snapshot =
        vj_workflow_runtime_snapshot_parallel_suspension(runtime);
    assert(snapshot != nullptr);
    const size_t serialized_size = vj_workflow_parallel_snapshot_serialized_size(snapshot);
    assert(serialized_size != 0);
    std::vector<uint8_t> serialized(serialized_size);
    assert(vj_workflow_parallel_snapshot_serialize(
        snapshot, serialized.data(), serialized.size()));
    VjWorkflowParallelSnapshot* decoded =
        vj_workflow_parallel_snapshot_deserialize(serialized.data(), serialized.size());
    assert(decoded != nullptr);
    assert(vj_workflow_state_store_save_parallel_snapshot(store, "parallel-compensation", 11, decoded));
    vj_workflow_parallel_snapshot_destroy(decoded);
    vj_workflow_parallel_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    uint64_t generation = 0;
    VjWorkflowParallelSnapshot* restored_snapshot =
        vj_workflow_state_store_load_parallel_snapshot(store, "parallel-compensation", &generation);
    assert(restored_snapshot != nullptr && generation == 11);
    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    runtime = vj_workflow_runtime_restore_parallel_suspension(
        workflow, &recovered_callbacks, restored_snapshot);
    assert(runtime != nullptr);
    vj_workflow_parallel_snapshot_destroy(restored_snapshot);
    assert(vj_workflow_runtime_resume_suspension(runtime, first.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_resume_suspension(runtime, second.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    const std::vector<std::string> expected_recovery{"explode", "undo"};
    assert(recovered_host.tasks == expected_recovery);
    vj_workflow_runtime_destroy(runtime);

    vj_workflow_ir_destroy(workflow);
    vj_workflow_state_store_close(store);
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    return 0;
}
