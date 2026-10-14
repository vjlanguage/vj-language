#include "vj/workflow.hpp"
#include "vj/workflow_durable_runtime.hpp"
#include "vj/workflow_state_store.hpp"
#include "vj/workflow_runtime.hpp"

#include <cstdint>
#include <cstring>
#include <limits>

namespace {
uint64_t retry_backoff_ms_for(const VjWorkflowIr* workflow,
                              VjWorkflowOperationId operation_id,
                              uint64_t attempt,
                              const VjWorkflowRuntimeCallbacks* callbacks) {
    uint64_t base = 0;
    VjWorkflowRetryBackoffKind kind = VJ_WORKFLOW_RETRY_BACKOFF_NONE;
    VjWorkflowOperationSpec operation{};
    if (workflow != nullptr &&
        vj_workflow_ir_get_operation_spec(workflow, operation_id, &operation) == VJ_WORKFLOW_IR_OK &&
        operation.retry_backoff_ms != 0) {
        base = operation.retry_backoff_ms;
        kind = operation.retry_backoff_kind;
    } else if (callbacks != nullptr) {
        base = callbacks->retry_backoff_ms;
    }
    return vj_workflow_retry_backoff_for_attempt_seeded(
        base, kind, attempt, operation_id ^ 0xA0761D6478BD642FULL);
}
}

VjWorkflowDurableReplayResult vj_workflow_durable_cancel_instance(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        workflow == nullptr || callbacks == nullptr) {
        return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    VjWorkflowSnapshotClaim claim{};
    const VjWorkflowSnapshotClaimResult claim_result =
        vj_workflow_state_store_claim_runtime_snapshot(
            store, instance_id, now_unix_ms, lease_duration_ms, &claim);
    if (claim_result == VJ_WORKFLOW_SNAPSHOT_CLAIM_NO_SNAPSHOT) {
        return VJ_WORKFLOW_DURABLE_REPLAY_NO_SNAPSHOT;
    }
    if (claim_result != VJ_WORKFLOW_SNAPSHOT_CLAIMED ||
        claim.generation == std::numeric_limits<uint64_t>::max()) {
        return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    VjWorkflowDurableRuntimeSnapshot durable_snapshot{};
    if (!vj_workflow_state_store_load_runtime_snapshot(
            store, instance_id, &durable_snapshot) ||
        durable_snapshot.generation != claim.generation) {
        return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    VjWorkflowRuntime* runtime = vj_workflow_runtime_restore_root_suspension(
        workflow, callbacks, &durable_snapshot.snapshot);
    if (runtime == nullptr) return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    const bool cancelled = vj_workflow_runtime_cancel(runtime);
    const VjWorkflowRuntimeStatus status = vj_workflow_runtime_status(runtime);
    vj_workflow_runtime_destroy(runtime);
    if (!cancelled || status != VJ_WORKFLOW_RUNTIME_CANCELLED ||
        !vj_workflow_state_store_complete_runtime_snapshot_cancellation_claim(
            store, instance_id, &claim, durable_snapshot.generation + 1)) {
        return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    return VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED;
}

VjWorkflowDurableReplayResult vj_workflow_durable_resume_race_instance(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        workflow == nullptr || callbacks == nullptr) {
        return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    VjWorkflowSnapshotClaim claim{};
    const VjWorkflowSnapshotClaimResult claim_result =
        vj_workflow_state_store_claim_race_snapshot(
            store, instance_id, now_unix_ms, lease_duration_ms, &claim);
    if (claim_result == VJ_WORKFLOW_SNAPSHOT_CLAIM_NO_SNAPSHOT) {
        return VJ_WORKFLOW_DURABLE_REPLAY_NO_SNAPSHOT;
    }
    if (claim_result != VJ_WORKFLOW_SNAPSHOT_CLAIMED) {
        return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    uint64_t generation = claim.generation;
    VjWorkflowRaceSnapshot* snapshot =
        vj_workflow_state_store_load_race_snapshot(store, instance_id, &generation);
    if (snapshot == nullptr) return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    VjWorkflowRuntime* runtime =
        vj_workflow_runtime_restore_race_suspension(workflow, callbacks, snapshot);
    vj_workflow_race_snapshot_destroy(snapshot);
    if (runtime == nullptr) return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    VjWorkflowPendingSuspension pending{};
    const bool pending_ok = vj_workflow_runtime_pending_suspension(runtime, &pending);
    const bool resumed = pending_ok &&
        vj_workflow_runtime_resume_suspension(runtime, pending.suspension_id);
    const VjWorkflowRuntimeStatus status = vj_workflow_runtime_status(runtime);
    if (resumed && status == VJ_WORKFLOW_RUNTIME_SUSPENDED && generation != UINT64_MAX) {
        VjWorkflowRaceSnapshot* updated =
            vj_workflow_runtime_snapshot_race_suspension(runtime);
        const bool rescheduled = updated != nullptr &&
            vj_workflow_state_store_reschedule_race_snapshot_claim(
                store, instance_id, &claim, generation + 1, updated);
        vj_workflow_race_snapshot_destroy(updated);
        vj_workflow_runtime_destroy(runtime);
        return rescheduled ? VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED
                           : VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    vj_workflow_runtime_destroy(runtime);
    if (!resumed || (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
                     status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
                     status != VJ_WORKFLOW_RUNTIME_FAILED) ||
        generation == UINT64_MAX ||
        !vj_workflow_state_store_complete_race_snapshot_claim(
            store, instance_id, &claim, status, generation + 1)) {
        return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    return VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED;
}

VjWorkflowDurableReplayResult vj_workflow_durable_resume_choice_instance(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        workflow == nullptr || callbacks == nullptr) {
        return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    VjWorkflowSnapshotClaim claim{};
    const VjWorkflowSnapshotClaimResult claim_result =
        vj_workflow_state_store_claim_choice_snapshot(
            store, instance_id, now_unix_ms, lease_duration_ms, &claim);
    if (claim_result == VJ_WORKFLOW_SNAPSHOT_CLAIM_NO_SNAPSHOT) {
        return VJ_WORKFLOW_DURABLE_REPLAY_NO_SNAPSHOT;
    }
    if (claim_result != VJ_WORKFLOW_SNAPSHOT_CLAIMED) {
        return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    uint64_t generation = claim.generation;
    VjWorkflowChoiceSnapshot* snapshot =
        vj_workflow_state_store_load_choice_snapshot(store, instance_id, &generation);
    if (snapshot == nullptr) return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    VjWorkflowRuntime* runtime =
        vj_workflow_runtime_restore_choice_suspension(workflow, callbacks, snapshot);
    vj_workflow_choice_snapshot_destroy(snapshot);
    if (runtime == nullptr) return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    VjWorkflowPendingSuspension pending{};
    const bool pending_ok = vj_workflow_runtime_pending_suspension(runtime, &pending);
    const bool resumed = pending_ok &&
        vj_workflow_runtime_resume_suspension(runtime, pending.suspension_id);
    const VjWorkflowRuntimeStatus status = vj_workflow_runtime_status(runtime);
    if (resumed && status == VJ_WORKFLOW_RUNTIME_SUSPENDED && generation != UINT64_MAX) {
        VjWorkflowChoiceSnapshot* updated =
            vj_workflow_runtime_snapshot_choice_suspension(runtime);
        const bool rescheduled = updated != nullptr &&
            vj_workflow_state_store_reschedule_choice_snapshot_claim(
                store, instance_id, &claim, generation + 1, updated);
        vj_workflow_choice_snapshot_destroy(updated);
        vj_workflow_runtime_destroy(runtime);
        return rescheduled ? VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED
                           : VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    vj_workflow_runtime_destroy(runtime);
    if (!resumed || (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
                     status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
                     status != VJ_WORKFLOW_RUNTIME_FAILED) ||
        generation == UINT64_MAX ||
        !vj_workflow_state_store_complete_choice_snapshot_claim(
            store, instance_id, &claim, status, generation + 1)) {
        return VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE;
    }
    return VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED;
}

VjWorkflowDurableTimerDispatchResult vj_workflow_durable_dispatch_due_timer(
    VjWorkflowStateStore* store, uint64_t now_unix_ms, uint64_t lease_duration_ms,
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks) {
    if (store == nullptr || workflow == nullptr || callbacks == nullptr) {
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    char instance_id[4096]{};
    VjWorkflowDurableTimer timer{};
    if (!vj_workflow_state_store_claim_due_timer(store, now_unix_ms, lease_duration_ms,
                                                 instance_id, sizeof(instance_id), &timer)) {
        return VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER;
    }
    VjWorkflowDurableRuntimeSnapshot durable_snapshot{};
    if (!vj_workflow_state_store_load_runtime_snapshot(store, instance_id, &durable_snapshot) ||
        durable_snapshot.generation == std::numeric_limits<uint64_t>::max() ||
        durable_snapshot.snapshot.pending_suspension.operation_id != timer.operation_id ||
        (timer.suspension_id != 0 &&
         durable_snapshot.snapshot.pending_suspension.suspension_id != timer.suspension_id)) {
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    VjWorkflowOperationSpec operation{};
    if (vj_workflow_ir_get_operation_spec(workflow, timer.operation_id, &operation) != VJ_WORKFLOW_IR_OK ||
        (operation.kind != VJ_WORKFLOW_OPERATION_WAIT &&
         operation.kind != VJ_WORKFLOW_OPERATION_DELAY &&
         operation.kind != VJ_WORKFLOW_OPERATION_TIMER &&
         operation.kind != VJ_WORKFLOW_OPERATION_AWAIT_EVENT)) {
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    const bool event_timeout = operation.kind == VJ_WORKFLOW_OPERATION_AWAIT_EVENT;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_restore_root_suspension(
        workflow, callbacks, &durable_snapshot.snapshot);
    if (runtime == nullptr) {
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    const bool resumed = vj_workflow_runtime_resume_suspension(
        runtime, durable_snapshot.snapshot.pending_suspension.suspension_id);
    const VjWorkflowRuntimeStatus status = vj_workflow_runtime_status(runtime);
    vj_workflow_runtime_destroy(runtime);
    if (!resumed || (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
                     status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
                     status != VJ_WORKFLOW_RUNTIME_FAILED)) {
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    const bool completed = event_timeout
        ? vj_workflow_state_store_complete_event_timeout_claim(
            store, instance_id, &timer, status, durable_snapshot.generation + 1)
        : vj_workflow_state_store_complete_timer_claim_with_instance_status(
            store, instance_id, &timer, status, durable_snapshot.generation + 1);
    if (!completed) {
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    return VJ_WORKFLOW_DURABLE_TIMER_DELIVERED;
}

VjWorkflowDurableEventDispatchResult
vj_workflow_durable_dispatch_event_for_instance(
    VjWorkflowStateStore* store, const char* instance_id, const char* event_key,
    uint64_t now_unix_ms, uint64_t lease_duration_ms, const VjWorkflowIr* workflow,
    const VjWorkflowRuntimeCallbacks* callbacks) {
    if (store == nullptr || instance_id == nullptr || event_key == nullptr ||
        event_key[0] == '\0' || workflow == nullptr || callbacks == nullptr) {
        return VJ_WORKFLOW_DURABLE_EVENT_RETRYABLE_FAILURE;
    }
    VjWorkflowDurableEventClaim claim{};
    if (!vj_workflow_state_store_claim_event_for_instance(
            store, instance_id, event_key, now_unix_ms, lease_duration_ms, &claim)) {
        return VJ_WORKFLOW_DURABLE_EVENT_NO_MATCH;
    }
    VjWorkflowDurableRuntimeSnapshot durable_snapshot{};
    if (!vj_workflow_state_store_load_runtime_snapshot(store, instance_id, &durable_snapshot) ||
        durable_snapshot.generation == std::numeric_limits<uint64_t>::max() ||
        durable_snapshot.snapshot.pending_suspension.operation_id != claim.operation_id ||
        durable_snapshot.snapshot.pending_suspension.suspension_id != claim.suspension_id) {
        return VJ_WORKFLOW_DURABLE_EVENT_RETRYABLE_FAILURE;
    }
    VjWorkflowOperationSpec operation{};
    if (vj_workflow_ir_get_operation_spec(
            workflow, claim.operation_id, &operation) != VJ_WORKFLOW_IR_OK ||
        operation.kind != VJ_WORKFLOW_OPERATION_AWAIT_EVENT || operation.binding == nullptr ||
        operation.binding_length != std::strlen(event_key) ||
        std::memcmp(operation.binding, event_key, operation.binding_length) != 0) {
        return VJ_WORKFLOW_DURABLE_EVENT_RETRYABLE_FAILURE;
    }
    VjWorkflowRuntime* runtime = vj_workflow_runtime_restore_root_suspension(
        workflow, callbacks, &durable_snapshot.snapshot);
    if (runtime == nullptr) return VJ_WORKFLOW_DURABLE_EVENT_RETRYABLE_FAILURE;
    const bool resumed = vj_workflow_runtime_resume_suspension(
        runtime, durable_snapshot.snapshot.pending_suspension.suspension_id);
    const VjWorkflowRuntimeStatus status = vj_workflow_runtime_status(runtime);
    vj_workflow_runtime_destroy(runtime);
    if (!resumed || (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
                     status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
                     status != VJ_WORKFLOW_RUNTIME_FAILED) ||
        durable_snapshot.generation == UINT64_MAX ||
        !vj_workflow_state_store_complete_event_claim(
            store, instance_id, event_key, &claim, status, durable_snapshot.generation + 1)) {
        return VJ_WORKFLOW_DURABLE_EVENT_RETRYABLE_FAILURE;
    }
    return VJ_WORKFLOW_DURABLE_EVENT_DELIVERED;
}

VjWorkflowDurableTimerDispatchResult vj_workflow_durable_dispatch_due_retry_timer(
    VjWorkflowStateStore* store, uint64_t now_unix_ms, uint64_t lease_duration_ms,
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks) {
    if (store == nullptr || workflow == nullptr || callbacks == nullptr || !callbacks->durable_retry) {
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    char instance_id[4096]{};
    VjWorkflowDurableTimer timer{};
    if (!vj_workflow_state_store_claim_due_timer(store, now_unix_ms, lease_duration_ms,
                                                 instance_id, sizeof(instance_id), &timer)) {
        return VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER;
    }
    uint64_t generation = 0;
    VjWorkflowRetrySnapshot* snapshot =
        vj_workflow_state_store_load_retry_snapshot(store, instance_id, &generation);
    VjWorkflowDurableRetry retry{};
    if (snapshot == nullptr || !vj_workflow_state_store_load_retry(store, instance_id, &retry) ||
        retry.operation_id != timer.operation_id) {
        vj_workflow_retry_snapshot_destroy(snapshot);
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    VjWorkflowRuntime* runtime = vj_workflow_runtime_restore_retry(workflow, callbacks, snapshot);
    vj_workflow_retry_snapshot_destroy(snapshot);
    if (runtime == nullptr) return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    const bool resumed = vj_workflow_runtime_resume_retry(runtime, retry.operation_id);
    const VjWorkflowRuntimeStatus status = vj_workflow_runtime_status(runtime);
    VjWorkflowRetrySnapshot* updated_snapshot =
        status == VJ_WORKFLOW_RUNTIME_SUSPENDED ? vj_workflow_runtime_snapshot_retry(runtime) : nullptr;
    vj_workflow_runtime_destroy(runtime);
    if (!resumed) return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    if (status == VJ_WORKFLOW_RUNTIME_SUSPENDED) {
        VjWorkflowRetrySnapshotState state{};
        const bool snapshot_valid = updated_snapshot != nullptr &&
            vj_workflow_retry_snapshot_state(updated_snapshot, &state);
        const uint64_t retry_backoff_ms = snapshot_valid
            ? retry_backoff_ms_for(workflow, timer.operation_id, state.attempt, callbacks) : 0;
        const bool valid = snapshot_valid && retry_backoff_ms != 0 &&
            now_unix_ms <= UINT64_MAX - retry_backoff_ms;
        const VjWorkflowDurableRetry next_retry{state.operation_id, state.attempt, state.max_attempts,
            now_unix_ms + retry_backoff_ms};
        const bool saved = valid && vj_workflow_state_store_reschedule_retry_timer_claim(
            store, instance_id, &timer, generation + 1, &next_retry, updated_snapshot,
            next_retry.due_unix_ms);
        vj_workflow_retry_snapshot_destroy(updated_snapshot);
        return saved ? VJ_WORKFLOW_DURABLE_TIMER_DELIVERED : VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    if ((status != VJ_WORKFLOW_RUNTIME_SUCCEEDED && status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
         status != VJ_WORKFLOW_RUNTIME_FAILED) ||
        !vj_workflow_state_store_complete_timer_claim_with_retry_status(
            store, instance_id, &timer, status, generation + 1)) {
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    return VJ_WORKFLOW_DURABLE_TIMER_DELIVERED;
}

VjWorkflowDurableTimerDispatchResult
vj_workflow_durable_dispatch_retry_timer_for_instance(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t now_unix_ms,
    uint64_t lease_duration_ms, const VjWorkflowIr* workflow,
    const VjWorkflowRuntimeCallbacks* callbacks) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        workflow == nullptr || callbacks == nullptr || !callbacks->durable_retry) {
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    VjWorkflowDurableTimer timer{};
    if (!vj_workflow_state_store_claim_due_timer_for_instance(
            store, instance_id, now_unix_ms, lease_duration_ms, &timer)) {
        return VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER;
    }
    uint64_t generation = 0;
    VjWorkflowRetrySnapshot* snapshot =
        vj_workflow_state_store_load_retry_snapshot(store, instance_id, &generation);
    VjWorkflowDurableRetry retry{};
    if (snapshot == nullptr || !vj_workflow_state_store_load_retry(store, instance_id, &retry) ||
        retry.operation_id != timer.operation_id) {
        vj_workflow_retry_snapshot_destroy(snapshot);
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    VjWorkflowRuntime* runtime = vj_workflow_runtime_restore_retry(workflow, callbacks, snapshot);
    vj_workflow_retry_snapshot_destroy(snapshot);
    if (runtime == nullptr) return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    const bool resumed = vj_workflow_runtime_resume_retry(runtime, retry.operation_id);
    const VjWorkflowRuntimeStatus status = vj_workflow_runtime_status(runtime);
    VjWorkflowRetrySnapshot* updated_snapshot =
        status == VJ_WORKFLOW_RUNTIME_SUSPENDED ? vj_workflow_runtime_snapshot_retry(runtime) : nullptr;
    vj_workflow_runtime_destroy(runtime);
    if (!resumed) return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    if (status == VJ_WORKFLOW_RUNTIME_SUSPENDED) {
        VjWorkflowRetrySnapshotState state{};
        const bool valid = updated_snapshot != nullptr &&
            vj_workflow_retry_snapshot_state(updated_snapshot, &state);
        const uint64_t retry_backoff_ms = valid
            ? retry_backoff_ms_for(workflow, timer.operation_id, state.attempt, callbacks) : 0;
        const bool schedule_valid = valid && retry_backoff_ms != 0 &&
            now_unix_ms <= UINT64_MAX - retry_backoff_ms;
        const VjWorkflowDurableRetry next_retry{
            state.operation_id, state.attempt, state.max_attempts,
            now_unix_ms + retry_backoff_ms};
        const bool saved = schedule_valid && vj_workflow_state_store_reschedule_retry_timer_claim(
            store, instance_id, &timer, generation + 1, &next_retry, updated_snapshot,
            next_retry.due_unix_ms);
        vj_workflow_retry_snapshot_destroy(updated_snapshot);
        return saved ? VJ_WORKFLOW_DURABLE_TIMER_DELIVERED
                     : VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    if ((status != VJ_WORKFLOW_RUNTIME_SUCCEEDED && status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
         status != VJ_WORKFLOW_RUNTIME_FAILED) ||
        !vj_workflow_state_store_complete_timer_claim_with_retry_status(
            store, instance_id, &timer, status, generation + 1)) {
        return VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE;
    }
    return VJ_WORKFLOW_DURABLE_TIMER_DELIVERED;
}
