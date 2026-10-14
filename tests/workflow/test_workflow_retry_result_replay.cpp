#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

struct Host {
    size_t produced = 0;
    size_t waits = 0;
    size_t side = 0;
};

VjWorkflowOperationSpec operation(VjWorkflowOperationId id, VjWorkflowOperationKind kind,
                                  const char* binding, uint64_t numeric_value = 0) {
    return VjWorkflowOperationSpec{id, kind, VjWorkflowSourceLocation{1, 1, 1, 1}, binding,
                                   std::strlen(binding), numeric_value, nullptr, 0, 0,
                                   VJ_WORKFLOW_RETRY_BACKOFF_NONE};
}

bool register_wait(void* raw_context, const VjWorkflowOperationSpec* operation_spec,
                   const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation_spec == nullptr) return false;
    ++host->waits;
    return true;
}

bool execute_task_with_result(void* raw_context, const VjWorkflowOperationSpec* operation_spec,
                              const VjWorkflowExecutionContext*, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation_spec == nullptr || result == nullptr ||
        operation_spec->kind != VJ_WORKFLOW_OPERATION_TASK ||
        std::string(operation_spec->binding, operation_spec->binding_length) != "produce") {
        return false;
    }
    ++host->produced;
    *result = VjWorkflowArgumentSpec{};
    result->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    result->integer_value = 7;
    return true;
}

bool execute_task(void* raw_context, const VjWorkflowOperationSpec* operation_spec,
                  const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation_spec == nullptr ||
        operation_spec->kind != VJ_WORKFLOW_OPERATION_TASK ||
        std::string(operation_spec->binding, operation_spec->binding_length) != "side") {
        return false;
    }
    ++host->side;
    return true;
}

VjWorkflowIr* create_workflow() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec parallel = operation(1, VJ_WORKFLOW_OPERATION_PARALLEL, "parallel");
    const VjWorkflowOperationSpec retry = operation(2, VJ_WORKFLOW_OPERATION_RETRY, "retry", 2);
    const VjWorkflowOperationSpec produce = operation(3, VJ_WORKFLOW_OPERATION_TASK, "produce");
    const VjWorkflowOperationSpec wait = operation(4, VJ_WORKFLOW_OPERATION_WAIT, "approval");
    const VjWorkflowOperationSpec side = operation(5, VJ_WORKFLOW_OPERATION_TASK, "side");
    assert(vj_workflow_ir_add_operation(workflow, &retry) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &produce) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &parallel) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &side) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowActivitySpec activity{
        "external", 8, "int", 3, nullptr, nullptr, 0, true,
        "int", 3, nullptr, nullptr};
    assert(vj_workflow_ir_set_activity_spec(workflow, produce.id, &activity) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, parallel.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, produce.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, side.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, parallel.id, VJ_WORKFLOW_CHILD_BRANCH, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, parallel.id, VJ_WORKFLOW_CHILD_BRANCH, 4) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, retry.id, VJ_WORKFLOW_CHILD_BODY, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    return workflow;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.context = host;
    callbacks.register_wait = register_wait;
    callbacks.execute_task = execute_task;
    callbacks.execute_task_with_result = execute_task_with_result;
    callbacks.durable_retry = true;
    return callbacks;
}

}  // namespace

int main() {
    const char* path = "/tmp/vj-workflow-retry-result-replay.sqlite";
    std::remove(path);
    VjWorkflowIr* workflow = create_workflow();

    Host original_host;
    VjWorkflowRuntimeCallbacks original_callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(runtime != nullptr);
    const VjWorkflowRuntimeStatus initial_status = vj_workflow_runtime_run(runtime);
    if (initial_status != VJ_WORKFLOW_RUNTIME_SUSPENDED) {
        std::fprintf(stderr, "initial status=%d produced=%zu waits=%zu\n",
                     static_cast<int>(initial_status), original_host.produced,
                     original_host.waits);
    }
    assert(initial_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(original_host.produced == 1 && original_host.waits == 1);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(runtime, &pending));
    VjWorkflowArgumentSpec original_result{};
    assert(vj_workflow_runtime_operation_result(runtime, 3, &original_result) &&
           original_result.kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           original_result.integer_value == 7);

    VjWorkflowRetrySnapshot* snapshot = vj_workflow_runtime_snapshot_retry(runtime);
    assert(snapshot != nullptr);
    VjWorkflowRetrySnapshotState state{};
    assert(vj_workflow_retry_snapshot_state(snapshot, &state));
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry record{state.operation_id, state.attempt, state.max_attempts, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(
        store, "retry-result-replay", 21, &record, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_retry_snapshot(
        store, "retry-result-replay", &generation);
    assert(snapshot != nullptr && generation == 21);
    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    runtime = vj_workflow_runtime_restore_retry(workflow, &recovered_callbacks, snapshot);
    assert(runtime != nullptr);
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_state_store_close(store);

    VjWorkflowArgumentSpec recovered_result{};
    assert(vj_workflow_runtime_operation_result(runtime, 3, &recovered_result) &&
           recovered_result.kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           recovered_result.integer_value == 7);
    assert(recovered_host.produced == 0);
    assert(vj_workflow_runtime_resume_suspension(runtime, pending.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.produced == 0);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_ir_destroy(workflow);
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    return 0;
}
