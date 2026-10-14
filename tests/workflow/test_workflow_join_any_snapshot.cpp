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
    std::vector<uint32_t> cancelled_children;
};

VjWorkflowOperationSpec operation(VjWorkflowOperationId id,
                                  VjWorkflowOperationKind kind,
                                  uint64_t numeric_value = 0,
                                  const char* binding = nullptr) {
    return VjWorkflowOperationSpec{id, kind, VjWorkflowSourceLocation{1, 1, 1, 1},
                                   binding, binding == nullptr ? 0 : std::strlen(binding),
                                   numeric_value, nullptr, 0, 0,
                                   VJ_WORKFLOW_RETRY_BACKOFF_NONE};
}

void add(VjWorkflowIr* workflow, const VjWorkflowOperationSpec& spec,
         VjWorkflowBlockId block_id) {
    assert(vj_workflow_ir_add_operation(workflow, &spec) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, block_id, spec.id) == VJ_WORKFLOW_IR_OK);
}

bool register_wait(void* raw, const VjWorkflowOperationSpec* spec,
                   const VjWorkflowExecutionContext*) {
    static_cast<Host*>(raw)->waits.push_back(spec->id);
    return true;
}

bool cancel_join_child(void* raw, const VjWorkflowOperationSpec*, uint32_t child_index,
                       const VjWorkflowExecutionContext*) {
    static_cast<Host*>(raw)->cancelled_children.push_back(child_index);
    return true;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.register_wait = register_wait;
    callbacks.request_join_child_cancel = cancel_join_child;
    callbacks.context = host;
    return callbacks;
}

} // namespace

int main() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(workflow, operation(1, VJ_WORKFLOW_OPERATION_JOIN, VJ_WORKFLOW_JOIN_MODE_ANY), 1);
    add(workflow, operation(2, VJ_WORKFLOW_OPERATION_WAIT, 0, "first"), 2);
    add(workflow, operation(3, VJ_WORKFLOW_OPERATION_WAIT, 0, "second"), 3);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BRANCH, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BRANCH, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks original_callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(original_host.waits.size() == 2);
    VjWorkflowPendingSuspension first{};
    assert(vj_workflow_runtime_pending_suspension_at(runtime, 0, &first));

    VjWorkflowParallelSnapshot* snapshot =
        vj_workflow_runtime_snapshot_parallel_suspension(runtime);
    assert(snapshot != nullptr);
    VjWorkflowJoinMode mode = VJ_WORKFLOW_JOIN_MODE_NONE;
    assert(vj_workflow_parallel_snapshot_join_mode(snapshot, &mode));
    assert(mode == VJ_WORKFLOW_JOIN_MODE_ANY);
    bool terminal = true;
    bool success = true;
    uint32_t terminal_child = 99;
    assert(vj_workflow_parallel_snapshot_terminal_state(
        snapshot, &terminal, &success, &terminal_child));
    assert(!terminal && !success && terminal_child == 0);

    const char* database_path = "/tmp/vj-workflow-join-any-snapshot.sqlite";
    std::remove(database_path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_save_parallel_snapshot(store, "join-any", 41, snapshot));
    vj_workflow_parallel_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_parallel_snapshot(store, "join-any", &generation);
    assert(snapshot != nullptr && generation == 41);
    mode = VJ_WORKFLOW_JOIN_MODE_NONE;
    assert(vj_workflow_parallel_snapshot_join_mode(snapshot, &mode));
    assert(mode == VJ_WORKFLOW_JOIN_MODE_ANY);

    Host restored_host;
    VjWorkflowRuntimeCallbacks restored_callbacks = callbacks_for(&restored_host);
    runtime = vj_workflow_runtime_restore_parallel_suspension(
        workflow, &restored_callbacks, snapshot);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_resume_suspension(runtime, first.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((restored_host.cancelled_children == std::vector<uint32_t>{1}));
    assert(!vj_workflow_runtime_resume_suspension(runtime, first.suspension_id));

    vj_workflow_runtime_destroy(runtime);
    vj_workflow_parallel_snapshot_destroy(snapshot);
    vj_workflow_state_store_close(store);
    std::remove(database_path);
    vj_workflow_ir_destroy(workflow);
    return 0;
}
