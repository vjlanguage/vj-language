#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"
#include "vj/workflow_durable_runtime.hpp"

#include <cassert>
#include <cstdint>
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
                   const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw_context)->waits.push_back(operation->id);
    return true;
}

bool execute_task(void* raw_context, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw_context)->tasks.emplace_back(operation->binding, operation->binding_length);
    return true;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.register_wait = register_wait;
    callbacks.execute_task = execute_task;
    callbacks.context = host;
    return callbacks;
}

VjWorkflowIr* create_state_store_workflow() {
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

} // namespace

static void seed_state_store(VjWorkflowStateStore* store,
                             VjWorkflowDurableCheckpoint* checkpoint,
                             VjWorkflowDurableRetry* retry) {
    assert(vj_workflow_state_store_upsert_instance(
        store, "instance-metadata", VJ_WORKFLOW_RUNTIME_CREATED, 3));
    assert(vj_workflow_state_store_audit_record_count(store, "instance-metadata") == 1);
    VjWorkflowAuditRecord metadata_audit{};
    assert(vj_workflow_state_store_audit_record_at(
        store, "instance-metadata", 0, &metadata_audit));
    assert(metadata_audit.generation == 3 &&
           metadata_audit.transition == VJ_WORKFLOW_AUDIT_INSTANCE_UPSERTED &&
           metadata_audit.operation_id == VJ_WORKFLOW_INVALID_ID);

    *checkpoint = {7, 41, 12, VJ_WORKFLOW_RUNTIME_SUSPENDED};
    assert(vj_workflow_state_store_save_checkpoint(store, "instance-a", checkpoint));
    assert(vj_workflow_state_store_audit_record_count(store, "instance-a") == 1);
    VjWorkflowAuditRecord checkpoint_audit{};
    assert(vj_workflow_state_store_audit_record_at(store, "instance-a", 0, &checkpoint_audit));
    assert(checkpoint_audit.generation == 7 &&
           checkpoint_audit.transition == VJ_WORKFLOW_AUDIT_CHECKPOINT_SAVED &&
           checkpoint_audit.operation_id == 12);

    assert(vj_workflow_state_store_claim_idempotency_result(
               store, "external-payment", "publish:42") == VJ_WORKFLOW_IDEMPOTENCY_CLAIMED);
    assert(vj_workflow_state_store_claim_idempotency_result(
               store, "external-payment", "publish:42") == VJ_WORKFLOW_IDEMPOTENCY_DUPLICATE);
    assert(!vj_workflow_state_store_claim_idempotency(store, "external-payment", "publish:42"));
    assert(vj_workflow_state_store_idempotency_audit_record_count(
               store, "external-payment", "publish:42") == 3);
    VjWorkflowIdempotencyAuditRecord idempotency_audit{};
    assert(vj_workflow_state_store_idempotency_audit_record_at(
        store, "external-payment", "publish:42", 0, &idempotency_audit));
    assert(idempotency_audit.sequence != 0 &&
           idempotency_audit.transition == VJ_WORKFLOW_IDEMPOTENCY_AUDIT_CLAIMED);
    assert(vj_workflow_state_store_idempotency_audit_record_at(
        store, "external-payment", "publish:42", 1, &idempotency_audit));
    assert(idempotency_audit.transition == VJ_WORKFLOW_IDEMPOTENCY_AUDIT_DUPLICATE_REJECTED);
    assert(vj_workflow_state_store_upsert_timer(store, "instance-a", 9, 123456, 12));
    *retry = {77, 2, 5, 456789};
    assert(vj_workflow_state_store_save_retry(store, "instance-a", retry));
    assert(vj_workflow_state_store_audit_record_count(store, "instance-a") == 3);
}

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry; uncaught exceptions terminate the test process.
int main() {
    const char* path = "/tmp/vj-workflow-state-store-test.sqlite";
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    VjWorkflowArtifactIdentity artifact_identity{};
    artifact_identity.artifact_abi_version = VJ_WORKFLOW_ARTIFACT_ABI_VERSION;
    artifact_identity.workflow_profile_version = VJ_WORKFLOW_PROFILE_VERSION;
    artifact_identity.workflow_ir_abi_version = VJ_WORKFLOW_IR_ABI_VERSION;
    artifact_identity.bytecode_version_major = 1;
    artifact_identity.bytecode_version_minor = 2;
    artifact_identity.bytecode_version_patch = 3;
    for (size_t index = 0; index < VJ_WORKFLOW_ARTIFACT_SOURCE_HASH_SIZE; ++index) {
        artifact_identity.source_hash[index] = static_cast<uint8_t>(index + 1);
        artifact_identity.ir_hash[index] = static_cast<uint8_t>(0xa0 + index);
    }
    assert(vj_workflow_state_store_bind_artifact(
        store, "instance-artifact", &artifact_identity, "release"));
    vj_workflow_state_store_close(store);
    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_bind_artifact(
        store, "instance-artifact", &artifact_identity, "release"));
    artifact_identity.ir_hash[0] ^= 0xff;
    assert(!vj_workflow_state_store_bind_artifact(
        store, "instance-artifact", &artifact_identity, "release"));
    artifact_identity.ir_hash[0] ^= 0xff;
    VjWorkflowDurableCheckpoint checkpoint{};
    VjWorkflowDurableRetry retry{};
    seed_state_store(store, &checkpoint, &retry);
    VjWorkflowAuditRecord checkpoint_audit{};
    assert(vj_workflow_state_store_audit_record_at(store, "instance-a", 0, &checkpoint_audit));
    assert(checkpoint_audit.generation == 7 &&
           checkpoint_audit.transition == VJ_WORKFLOW_AUDIT_CHECKPOINT_SAVED &&
           checkpoint_audit.operation_id == 12);
    assert(vj_workflow_state_store_audit_record_at(store, "instance-a", 1, &checkpoint_audit));
    assert(checkpoint_audit.generation == 7 &&
           checkpoint_audit.transition == VJ_WORKFLOW_AUDIT_TIMER_SCHEDULED &&
           checkpoint_audit.operation_id == 12);
    assert(vj_workflow_state_store_audit_record_at(store, "instance-a", 2, &checkpoint_audit));
    assert(checkpoint_audit.generation == 7 &&
           checkpoint_audit.transition == VJ_WORKFLOW_AUDIT_RETRY_RECORD_SAVED &&
           checkpoint_audit.operation_id == 77);

    VjWorkflowIr* workflow = create_state_store_workflow();
    const VjWorkflowOperationId wait_id = 31;
    Host original_host;
    VjWorkflowRuntimeCallbacks const original_callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowRuntimeSnapshot runtime_snapshot{};
    assert(vj_workflow_runtime_snapshot_root_suspension(runtime, &runtime_snapshot));
    const VjWorkflowDurableRuntimeSnapshot durable_snapshot{11, runtime_snapshot};
    assert(vj_workflow_state_store_save_runtime_snapshot(store, "instance-recovery", &durable_snapshot));
    assert(vj_workflow_state_store_audit_record_count(store, "instance-recovery") == 1);
    VjWorkflowAuditRecord audit{};
    assert(vj_workflow_state_store_audit_record_at(store, "instance-recovery", 0, &audit));
    assert(audit.generation == 11 && audit.transition == VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_SAVED &&
           audit.operation_id == wait_id);
    assert(vj_workflow_state_store_upsert_timer(store, "instance-recovery", 17, 200000, wait_id));
    assert(vj_workflow_state_store_audit_record_count(store, "instance-recovery") == 2);
    assert(vj_workflow_state_store_audit_record_at(store, "instance-recovery", 1, &audit));
    assert(audit.generation == 11 && audit.transition == VJ_WORKFLOW_AUDIT_TIMER_SCHEDULED &&
           audit.operation_id == wait_id);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    VjWorkflowDurableCheckpoint loaded{};
    assert(vj_workflow_state_store_load_checkpoint(store, "instance-a", &loaded));
    assert(loaded.generation == checkpoint.generation);
    assert(loaded.suspension_id == checkpoint.suspension_id);
    assert(loaded.operation_id == checkpoint.operation_id);
    assert(loaded.status == checkpoint.status);
    assert(vj_workflow_state_store_audit_record_count(store, "instance-a") == 4);
    assert(vj_workflow_state_store_audit_record_at(store, "instance-a", 3, &checkpoint_audit));
    assert(checkpoint_audit.generation == 7 &&
           checkpoint_audit.transition == VJ_WORKFLOW_AUDIT_CHECKPOINT_RESTORED &&
           checkpoint_audit.operation_id == 12);
    VjWorkflowDurableRetry loaded_retry{};
    assert(vj_workflow_state_store_load_retry(store, "instance-a", &loaded_retry));
    assert(loaded_retry.operation_id == retry.operation_id && loaded_retry.attempt == retry.attempt &&
           loaded_retry.max_attempts == retry.max_attempts && loaded_retry.due_unix_ms == retry.due_unix_ms);
    assert(vj_workflow_state_store_audit_record_count(store, "instance-a") == 5);
    assert(vj_workflow_state_store_audit_record_at(store, "instance-a", 4, &checkpoint_audit));
    assert(checkpoint_audit.generation == 7 &&
           checkpoint_audit.transition == VJ_WORKFLOW_AUDIT_RETRY_RECORD_RESTORED &&
           checkpoint_audit.operation_id == 77);
    char timer_instance_id[64]{};
    VjWorkflowDurableTimer claimed_timer{};
    assert(!vj_workflow_state_store_claim_due_timer(
        store, 123455, 1000, timer_instance_id, sizeof(timer_instance_id), &claimed_timer));
    assert(vj_workflow_state_store_claim_due_timer(
        store, 123456, 1000, timer_instance_id, sizeof(timer_instance_id), &claimed_timer));
    assert(std::string(timer_instance_id) == "instance-a");
    assert(claimed_timer.timer_id == 9 && claimed_timer.operation_id == 12);
    assert(vj_workflow_state_store_audit_record_count(store, "instance-a") == 6);
    assert(vj_workflow_state_store_audit_record_at(store, "instance-a", 5, &audit));
    assert(audit.generation == 7 && audit.transition == VJ_WORKFLOW_AUDIT_TIMER_CLAIMED &&
           audit.operation_id == 12);
    const uint64_t first_claim_token = claimed_timer.claim_token;
    assert(!vj_workflow_state_store_claim_due_timer(
        store, 123456, 1000, timer_instance_id, sizeof(timer_instance_id), &claimed_timer));
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    assert(!vj_workflow_state_store_claim_due_timer(
        store, 124455, 1000, timer_instance_id, sizeof(timer_instance_id), &claimed_timer));
    assert(vj_workflow_state_store_claim_due_timer(
        store, 124456, 1000, timer_instance_id, sizeof(timer_instance_id), &claimed_timer));
    assert(claimed_timer.claim_token != first_claim_token);
    assert(vj_workflow_state_store_complete_timer_claim(store, timer_instance_id, &claimed_timer));
    assert(vj_workflow_state_store_audit_record_count(store, "instance-a") == 8);
    assert(vj_workflow_state_store_audit_record_at(store, "instance-a", 7, &audit));
    assert(audit.generation == 7 && audit.transition == VJ_WORKFLOW_AUDIT_TIMER_COMPLETED &&
           audit.operation_id == 12);
    assert(!vj_workflow_state_store_claim_due_timer(
        store, UINT64_MAX - 1, 1, timer_instance_id, sizeof(timer_instance_id), &claimed_timer));
    Host recovered_host;
    VjWorkflowRuntimeCallbacks const recovered_callbacks = callbacks_for(&recovered_host);
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 199999, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER);
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 200000, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_DELIVERED);
    assert(recovered_host.waits.empty());
    assert(recovered_host.tasks.size() == 1 && recovered_host.tasks[0] == "afterWait");
    assert(vj_workflow_state_store_audit_record_count(store, "instance-recovery") == 5);
    assert(vj_workflow_state_store_audit_record_at(store, "instance-recovery", 2, &audit));
    assert(audit.generation == 11 && audit.transition == VJ_WORKFLOW_AUDIT_TIMER_CLAIMED &&
           audit.operation_id == wait_id);
    assert(vj_workflow_state_store_audit_record_at(store, "instance-recovery", 3, &audit));
    assert(audit.generation == 11 && audit.transition == VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_RESTORED &&
           audit.operation_id == wait_id);
    assert(vj_workflow_state_store_audit_record_at(store, "instance-recovery", 4, &audit));
    assert(audit.generation == 12 && audit.transition == VJ_WORKFLOW_AUDIT_TIMER_COMPLETED &&
           audit.operation_id == wait_id);
    VjWorkflowDurableRuntimeSnapshot restored_snapshot{};
    assert(!vj_workflow_state_store_load_runtime_snapshot(store, "instance-recovery", &restored_snapshot));
    assert(vj_workflow_durable_dispatch_due_timer(
               store, 200000, 1000, workflow, &recovered_callbacks) ==
           VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER);
    vj_workflow_ir_destroy(workflow);
    vj_workflow_state_store_close(store);
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    return 0;
}
