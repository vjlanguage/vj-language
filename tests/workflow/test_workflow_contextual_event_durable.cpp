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
    std::vector<uint64_t> subscriptions;
    std::vector<std::string> tasks;
};

bool register_event_with_suspension(void* raw_context,
                                    const VjWorkflowOperationSpec* operation,
                                    const VjWorkflowExecutionContext* /*execution_context*/,
                                    uint64_t suspension_id) {
    Host* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || host->store == nullptr ||
        host->instance_id == nullptr || operation->binding == nullptr) return false;
    host->subscriptions.push_back(suspension_id);
    return vj_workflow_state_store_upsert_event_subscription_with_timer(
        host->store, host->instance_id,
        std::string(operation->binding, operation->binding_length).c_str(),
        operation->id, suspension_id, 91, 3000);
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
    callbacks.register_event_with_suspension = register_event_with_suspension;
    callbacks.execute_task = execute_task;
    callbacks.context = host;
    return callbacks;
}

VjWorkflowIr* create_workflow() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec await_event{
        61, VJ_WORKFLOW_OPERATION_AWAIT_EVENT, VjWorkflowSourceLocation{1, 1, 1, 1},
        "order.approved", 14, 3000};
    const VjWorkflowOperationSpec after_event{
        62, VJ_WORKFLOW_OPERATION_TASK, VjWorkflowSourceLocation{1, 2, 1, 2},
        "afterEvent", 10, 0};
    assert(vj_workflow_ir_add_operation(workflow, &await_event) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &after_event) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, await_event.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, after_event.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    return workflow;
}

} // namespace

int main() {
    const char* path = "/tmp/vj-workflow-contextual-event-durable.sqlite";
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_upsert_instance(
        store, "event-instance", VJ_WORKFLOW_RUNTIME_CREATED, 0));
    VjWorkflowIr* workflow = create_workflow();

    Host initial_host{store, "event-instance"};
    const VjWorkflowRuntimeCallbacks initial_callbacks = callbacks_for(&initial_host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &initial_callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(initial_host.subscriptions.size() == 1 && initial_host.subscriptions[0] == 1);
    VjWorkflowRuntimeSnapshot snapshot{};
    assert(vj_workflow_runtime_snapshot_root_suspension(runtime, &snapshot));
    assert(snapshot.pending_suspension.operation_id == 61 &&
           snapshot.pending_suspension.suspension_id == 1);
    const VjWorkflowDurableRuntimeSnapshot durable_snapshot{4, snapshot};
    assert(vj_workflow_state_store_save_runtime_snapshot(
        store, "event-instance", &durable_snapshot));
    vj_workflow_runtime_destroy(runtime);
    assert(vj_workflow_state_store_record_event(
        store, 77, "event-instance", "order.approved",
        reinterpret_cast<const uint8_t*>("ok"), 2));
    assert(vj_workflow_state_store_record_event(
        store, 77, "event-instance", "order.approved",
        reinterpret_cast<const uint8_t*>("ok"), 2));
    assert(!vj_workflow_state_store_record_event(
        store, 77, "event-instance", "order.approved",
        reinterpret_cast<const uint8_t*>("changed"), 7));
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_upsert_instance(
        store, "other-instance", VJ_WORKFLOW_RUNTIME_CREATED, 0));
    assert(vj_workflow_state_store_record_event(
        store, 78, "other-instance", "order.approved",
        reinterpret_cast<const uint8_t*>("wrong"), 5));
    Host recovered_host{store, "event-instance"};
    const VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    assert(vj_workflow_durable_dispatch_event_for_instance(
               store, "event-instance", "wrong.key", 100, 1000, workflow,
               &recovered_callbacks) == VJ_WORKFLOW_DURABLE_EVENT_NO_MATCH);
    assert(vj_workflow_durable_dispatch_event_for_instance(
               store, "event-instance", "order.approved", 100, 1000, workflow,
               &recovered_callbacks) == VJ_WORKFLOW_DURABLE_EVENT_DELIVERED);
    assert(vj_workflow_state_store_record_event(
        store, 77, "event-instance", "order.approved",
        reinterpret_cast<const uint8_t*>("ok"), 2));
    assert(recovered_host.tasks.size() == 1 && recovered_host.tasks[0] == "afterEvent");
    assert(vj_workflow_durable_dispatch_event_for_instance(
               store, "event-instance", "order.approved", 100, 1000, workflow,
               &recovered_callbacks) == VJ_WORKFLOW_DURABLE_EVENT_NO_MATCH);
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 3000, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER);

    // Timeout winner: make both the event and timeout eligible, then let the
    // due-timer transaction win. It must remove the subscription, timer, and
    // queued event atomically; the late event cannot resume the workflow.
    assert(vj_workflow_state_store_upsert_instance(
        store, "timeout-instance", VJ_WORKFLOW_RUNTIME_CREATED, 0));
    Host timeout_host{store, "timeout-instance"};
    const VjWorkflowRuntimeCallbacks timeout_callbacks = callbacks_for(&timeout_host);
    VjWorkflowRuntime* timeout_runtime = vj_workflow_runtime_create(workflow, &timeout_callbacks);
    assert(timeout_runtime != nullptr);
    assert(vj_workflow_runtime_run(timeout_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowRuntimeSnapshot timeout_snapshot{};
    assert(vj_workflow_runtime_snapshot_root_suspension(timeout_runtime, &timeout_snapshot));
    const VjWorkflowDurableRuntimeSnapshot timeout_durable_snapshot{4, timeout_snapshot};
    assert(vj_workflow_state_store_save_runtime_snapshot(
        store, "timeout-instance", &timeout_durable_snapshot));
    vj_workflow_runtime_destroy(timeout_runtime);
    assert(vj_workflow_state_store_record_event(
        store, 88, "timeout-instance", "order.approved",
        reinterpret_cast<const uint8_t*>("late"), 4));
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 3000, 1000, workflow, &timeout_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_DELIVERED);
    assert(timeout_host.tasks.size() == 1 && timeout_host.tasks[0] == "afterEvent");
    assert(vj_workflow_durable_dispatch_event_for_instance(
               store, "timeout-instance", "order.approved", 3000, 1000, workflow,
               &timeout_callbacks) == VJ_WORKFLOW_DURABLE_EVENT_NO_MATCH);
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 3000, 1000, workflow, &timeout_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER);

    assert(vj_workflow_state_store_upsert_instance(
        store, "cancel-instance", VJ_WORKFLOW_RUNTIME_CREATED, 0));
    Host cancel_host{store, "cancel-instance"};
    const VjWorkflowRuntimeCallbacks cancel_callbacks = callbacks_for(&cancel_host);
    VjWorkflowRuntime* cancel_runtime = vj_workflow_runtime_create(workflow, &cancel_callbacks);
    assert(cancel_runtime != nullptr);
    assert(vj_workflow_runtime_run(cancel_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowRuntimeSnapshot cancel_snapshot{};
    assert(vj_workflow_runtime_snapshot_root_suspension(cancel_runtime, &cancel_snapshot));
    const VjWorkflowDurableRuntimeSnapshot cancel_durable_snapshot{4, cancel_snapshot};
    assert(vj_workflow_state_store_save_runtime_snapshot(
        store, "cancel-instance", &cancel_durable_snapshot));
    vj_workflow_runtime_destroy(cancel_runtime);
    assert(vj_workflow_state_store_record_event(
        store, 99, "cancel-instance", "order.approved",
        reinterpret_cast<const uint8_t*>("cancel"), 6));
    assert(vj_workflow_durable_cancel_instance(
               store, "cancel-instance", 100, 1000, workflow, &cancel_callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED);
    assert(vj_workflow_durable_dispatch_event_for_instance(
               store, "cancel-instance", "order.approved", 3000, 1000, workflow,
               &cancel_callbacks) == VJ_WORKFLOW_DURABLE_EVENT_NO_MATCH);
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 3000, 1000, workflow, &cancel_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER);

    vj_workflow_ir_destroy(workflow);
    vj_workflow_state_store_close(store);
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    return 0;
}
