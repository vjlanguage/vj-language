#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct Host {
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<VjWorkflowOperationId> timeouts;
    std::vector<std::string> tasks;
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

void cancel_timeout(void* /*unused*/, VjWorkflowOperationId /*unused*/) {}

bool execute_task(void* raw, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->tasks.emplace_back(operation->binding, operation->binding_length);
    return true;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.register_wait = register_wait;
    callbacks.register_timeout = register_timeout;
    callbacks.cancel_wait = cancel_wait;
    callbacks.cancel_timeout = cancel_timeout;
    callbacks.execute_task = execute_task;
    callbacks.context = host;
    return callbacks;
}

VjWorkflowOperationSpec operation(VjWorkflowOperationId id, VjWorkflowOperationKind kind,
                                  const char* binding = nullptr, uint64_t numeric_value = 0) {
    return VjWorkflowOperationSpec{id, kind, VjWorkflowSourceLocation{1, 1, 1, 1}, binding,
                                   binding == nullptr ? 0 : std::strlen(binding), numeric_value};
}

void add(VjWorkflowIr* workflow, const VjWorkflowOperationSpec& spec, VjWorkflowBlockId block) {
    assert(vj_workflow_ir_add_operation(workflow, &spec) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, block, spec.id) == VJ_WORKFLOW_IR_OK);
}

} // namespace

int main() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId block = 1; block <= 5; ++block) {
        assert(vj_workflow_ir_add_block(workflow, block) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(workflow, operation(1, VJ_WORKFLOW_OPERATION_PARALLEL), 1);
    add(workflow, operation(2, VJ_WORKFLOW_OPERATION_TASK, "afterJoin"), 1);
    add(workflow, operation(3, VJ_WORKFLOW_OPERATION_TIMEOUT, nullptr, 1000), 2);
    add(workflow, operation(4, VJ_WORKFLOW_OPERATION_WAIT, "timedWait"), 3);
    add(workflow, operation(5, VJ_WORKFLOW_OPERATION_TASK, "timedOut"), 4);
    add(workflow, operation(6, VJ_WORKFLOW_OPERATION_WAIT, "siblingWait"), 5);
    add(workflow, operation(7, VJ_WORKFLOW_OPERATION_TASK, "siblingDone"), 5);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BRANCH, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BRANCH, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 3, VJ_WORKFLOW_CHILD_BODY, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 3, VJ_WORKFLOW_CHILD_TIMEOUT, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host host;
    VjWorkflowRuntimeCallbacks const callbacks = callbacks_for(&host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.timeouts.size() == 1 && host.timeouts[0] == 3);
    VjWorkflowParallelSnapshot* snapshot = vj_workflow_runtime_snapshot_parallel_suspension(runtime);
    assert(snapshot != nullptr);
    const char* path = "/tmp/vj-workflow-child-timeout.sqlite";
    std::remove(path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_save_parallel_snapshot(store, "child-timeout", 31, snapshot));
    vj_workflow_parallel_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_parallel_snapshot(store, "child-timeout", &generation);
    assert(snapshot != nullptr && generation == 31);
    Host recovered_host;
    VjWorkflowRuntimeCallbacks const recovered_callbacks = callbacks_for(&recovered_host);
    runtime = vj_workflow_runtime_restore_parallel_suspension(workflow, &recovered_callbacks, snapshot);
    vj_workflow_parallel_snapshot_destroy(snapshot);
    assert(runtime != nullptr);
    assert(recovered_host.timeouts.empty() && recovered_host.waits.empty());
    assert(vj_workflow_runtime_expire_timeout(runtime, 3));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(recovered_host.cancelled_waits.size() == 1 && recovered_host.cancelled_waits[0] == 4);
    assert(recovered_host.tasks.size() == 1 && recovered_host.tasks[0] == "timedOut");
    VjWorkflowPendingSuspension sibling{};
    assert(vj_workflow_runtime_pending_suspension(runtime, &sibling));
    assert(sibling.operation_id == 6);
    assert(vj_workflow_runtime_resume_suspension(runtime, sibling.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.tasks.size() == 3);
    assert(recovered_host.tasks[1] == "siblingDone");
    assert(recovered_host.tasks[2] == "afterJoin");
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);
    std::remove(path);
    vj_workflow_ir_destroy(workflow);
    return 0;
}
