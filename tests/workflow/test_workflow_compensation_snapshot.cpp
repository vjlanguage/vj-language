#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <vector>

namespace {
struct Host {
    std::vector<VjWorkflowOperationId> calls;
    std::vector<VjWorkflowOperationId> deliveries;
    std::vector<VjWorkflowOperationId> compensations;
    uint64_t waits = 0;
};
bool wait(void* raw, const VjWorkflowOperationSpec* /*unused*/,
          const VjWorkflowExecutionContext* /*unused*/) {
    ++static_cast<Host*>(raw)->waits; return true;
}
bool task(void* raw, const VjWorkflowOperationSpec* operation,
          const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->calls.push_back(operation->id); return operation->id != 3;
}
void audit_transition(void* raw, VjWorkflowRuntimeTransition transition,
                      VjWorkflowOperationId operation_id) {
    if (transition == VJ_WORKFLOW_RUNTIME_TRANSITION_SUSPENSION_DELIVERED) {
        static_cast<Host*>(raw)->deliveries.push_back(operation_id);
    } else if (transition == VJ_WORKFLOW_RUNTIME_TRANSITION_COMPENSATION_EXECUTED) {
        static_cast<Host*>(raw)->compensations.push_back(operation_id);
    }
}

VjWorkflowIr* create_compensation_workflow() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId block = 1; block <= 2; ++block) {
        assert(vj_workflow_ir_add_block(workflow, block) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    static const VjWorkflowOperationSpec forward{
        1, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "forward", 7, 0};
    static const VjWorkflowOperationSpec pause{
        2, VJ_WORKFLOW_OPERATION_WAIT, {1, 1, 1, 1}, "approval", 8, 0};
    static const VjWorkflowOperationSpec failure{
        3, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "failure", 7, 0};
    static const VjWorkflowOperationSpec compensate{
        4, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "undo", 4, 0};
    for (const VjWorkflowOperationSpec* spec :
         {&forward, &pause, &failure, &compensate}) {
        assert(vj_workflow_ir_add_operation(workflow, spec) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(workflow, 1, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(
        workflow, 1, VJ_WORKFLOW_CHILD_COMPENSATION, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    return workflow;
}
}

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry; uncaught exceptions terminate the test process.
int main() {
    const char* database_path = "/tmp/vj-workflow-compensation-snapshot.sqlite";
    std::remove(database_path);
    VjWorkflowIr* workflow = create_compensation_workflow();
    Host first;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.context = &first; callbacks.register_wait = wait; callbacks.execute_task = task;
    callbacks.audit_transition = audit_transition;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr && vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert((first.calls == std::vector<VjWorkflowOperationId>{1}) && first.waits == 1);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(runtime, &pending));
    VjWorkflowCompensationSnapshot* snapshot = vj_workflow_runtime_snapshot_compensation(runtime);
    assert(snapshot != nullptr);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_save_compensation_snapshot(
        store, "compensation-instance", 13, snapshot));
    assert(vj_workflow_state_store_audit_record_count(store, "compensation-instance") == 1);
    VjWorkflowAuditRecord audit{};
    assert(vj_workflow_state_store_audit_record_at(store, "compensation-instance", 0, &audit));
    assert(audit.sequence != 0 && audit.generation == 13 &&
           audit.transition == VJ_WORKFLOW_AUDIT_COMPENSATION_SNAPSHOT_SAVED &&
           audit.operation_id == VJ_WORKFLOW_INVALID_ID);
    const uint64_t saved_audit_sequence = audit.sequence;
    vj_workflow_compensation_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);
    store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_compensation_snapshot(
        store, "compensation-instance", &generation);
    assert(snapshot != nullptr && generation == 13);
    assert(vj_workflow_state_store_audit_record_count(store, "compensation-instance") == 2);
    assert(vj_workflow_state_store_audit_record_at(store, "compensation-instance", 1, &audit));
    assert(audit.sequence > saved_audit_sequence && audit.generation == 13 &&
           audit.transition == VJ_WORKFLOW_AUDIT_COMPENSATION_SNAPSHOT_RESTORED &&
           audit.operation_id == VJ_WORKFLOW_INVALID_ID);
    const size_t snapshot_size = vj_workflow_compensation_snapshot_serialized_size(snapshot);
    std::vector<uint8_t> serialized_snapshot(snapshot_size);
    assert(vj_workflow_compensation_snapshot_serialize(
        snapshot, serialized_snapshot.data(), serialized_snapshot.size()));
    constexpr size_t header_size = (2 * sizeof(uint32_t)) + (8 * sizeof(uint64_t));
    std::vector<uint8_t> legacy_snapshot(serialized_snapshot.size() - sizeof(uint64_t));
    std::memcpy(legacy_snapshot.data(), serialized_snapshot.data(),
                header_size + (3 * sizeof(uint64_t)));
    const uint32_t legacy_version = 1;
    std::memcpy(legacy_snapshot.data(), &legacy_version, sizeof(legacy_version));
    VjWorkflowCompensationSnapshot* legacy = vj_workflow_compensation_snapshot_deserialize(
        legacy_snapshot.data(), legacy_snapshot.size());
    assert(legacy != nullptr);
    VjWorkflowStateStoreAuditBinding* durable_audit =
        vj_workflow_state_store_create_runtime_audit_binding(
            store, "compensation-instance", generation);
    assert(durable_audit != nullptr);
    Host recovered;
    callbacks.context = &recovered;
    callbacks.durable_audit_transition =
        vj_workflow_state_store_record_runtime_audit_transition;
    callbacks.durable_audit_context = durable_audit;
    runtime = vj_workflow_runtime_restore_compensation(workflow, &callbacks, snapshot);
    vj_workflow_compensation_snapshot_destroy(snapshot);
    assert(runtime != nullptr && recovered.waits == 0);
    assert(vj_workflow_runtime_resume_suspension(runtime, pending.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((recovered.calls == std::vector<VjWorkflowOperationId>{3, 4}));
    assert((recovered.deliveries == std::vector<VjWorkflowOperationId>{2}));
    assert((recovered.compensations == std::vector<VjWorkflowOperationId>{1}));
    assert(vj_workflow_state_store_runtime_audit_binding_succeeded(durable_audit));
    assert(vj_workflow_state_store_audit_record_count(store, "compensation-instance") == 4);
    assert(vj_workflow_state_store_audit_record_at(store, "compensation-instance", 2, &audit));
    assert(audit.generation == 13 && audit.transition == VJ_WORKFLOW_AUDIT_SUSPENSION_DELIVERED &&
           audit.operation_id == 2);
    assert(vj_workflow_state_store_audit_record_at(store, "compensation-instance", 3, &audit));
    assert(audit.generation == 13 && audit.transition == VJ_WORKFLOW_AUDIT_COMPENSATION_EXECUTED &&
           audit.operation_id == 1);
    assert(!vj_workflow_runtime_resume_suspension(runtime, pending.suspension_id));
    assert((recovered.deliveries == std::vector<VjWorkflowOperationId>{2}));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_destroy_runtime_audit_binding(durable_audit);
    callbacks.durable_audit_transition = nullptr;
    callbacks.durable_audit_context = nullptr;

    Host legacy_recovered;
    callbacks.context = &legacy_recovered;
    runtime = vj_workflow_runtime_restore_compensation(workflow, &callbacks, legacy);
    vj_workflow_compensation_snapshot_destroy(legacy);
    assert(runtime != nullptr && legacy_recovered.waits == 0);
    assert(vj_workflow_runtime_resume_suspension(runtime, pending.suspension_id));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((legacy_recovered.calls == std::vector<VjWorkflowOperationId>{3, 4}));
    assert((legacy_recovered.deliveries == std::vector<VjWorkflowOperationId>{2}));
    assert(legacy_recovered.compensations.empty());
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);
    vj_workflow_ir_destroy(workflow);
    std::remove(database_path);
    return 0;
}
