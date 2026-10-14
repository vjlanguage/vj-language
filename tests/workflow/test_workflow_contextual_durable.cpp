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
    VjWorkflowStateStore* store = nullptr;
    const char* instance_id = nullptr;
    std::vector<VjWorkflowOperationId> registered_timers;
    std::vector<uint64_t> registered_suspensions;
    std::vector<std::string> tasks;
};

bool register_timer(void* raw_context, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext* /*execution_context*/,
                    uint64_t suspension_id) {
    Host* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || host->store == nullptr ||
        host->instance_id == nullptr) return false;
    host->registered_timers.push_back(operation->id);
    host->registered_suspensions.push_back(suspension_id);
    return vj_workflow_state_store_upsert_timer_for_suspension(
        host->store, host->instance_id, suspension_id, 1000, operation->id, suspension_id);
}

bool execute_task(void* raw_context, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext* /*execution_context*/) {
    Host* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->tasks.emplace_back(operation->binding, operation->binding_length);
    return true;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.register_timer = register_timer;
    callbacks.execute_task = execute_task;
    callbacks.context = host;
    return callbacks;
}

VjWorkflowIr* create_workflow() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec delay{
        51, VJ_WORKFLOW_OPERATION_DELAY, VjWorkflowSourceLocation{1, 1, 1, 1},
        nullptr, 0, 250};
    const VjWorkflowOperationSpec after_delay{
        52, VJ_WORKFLOW_OPERATION_TASK, VjWorkflowSourceLocation{1, 2, 1, 2},
        "afterDelay", 10, 0};
    assert(vj_workflow_ir_add_operation(workflow, &delay) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &after_delay) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, delay.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, after_delay.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    return workflow;
}

} // namespace

int main() {
    const char* path = "/tmp/vj-workflow-contextual-durable.sqlite";
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());

    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_upsert_instance(
        store, "contextual-instance", VJ_WORKFLOW_RUNTIME_CREATED, 0));
    VjWorkflowIr* workflow = create_workflow();

    Host initial_host{store, "contextual-instance"};
    const VjWorkflowRuntimeCallbacks initial_callbacks = callbacks_for(&initial_host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &initial_callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(initial_host.registered_timers.size() == 1 &&
           initial_host.registered_timers[0] == 51);
    assert(initial_host.registered_suspensions.size() == 1 &&
           initial_host.registered_suspensions[0] == 1);

    VjWorkflowRuntimeSnapshot snapshot{};
    assert(vj_workflow_runtime_snapshot_root_suspension(runtime, &snapshot));
    assert(snapshot.pending_suspension.operation_id == 51 &&
           snapshot.pending_suspension.suspension_id == 1);
    const VjWorkflowDurableRuntimeSnapshot durable_snapshot{7, snapshot};
    assert(vj_workflow_state_store_save_runtime_snapshot(
        store, "contextual-instance", &durable_snapshot));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    Host recovered_host{nullptr, "contextual-instance"};
    const VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 999, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER);
    // The timer row was created by the source runtime's timer seam. The
    // recovery dispatcher must deliver it only after the due instant.
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 1000, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_DELIVERED);
    assert(recovered_host.tasks.size() == 1 && recovered_host.tasks[0] == "afterDelay");
    assert(recovered_host.registered_timers.empty());
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 1000, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER);

    vj_workflow_ir_destroy(workflow);
    vj_workflow_state_store_close(store);
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    return 0;
}
