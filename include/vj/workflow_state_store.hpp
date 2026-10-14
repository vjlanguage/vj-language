#ifndef VJ_WORKFLOW_STATE_STORE_HPP
#define VJ_WORKFLOW_STATE_STORE_HPP

#include "vj/platform.hpp"
#include "vj/workflow_artifact.hpp"
#include "vj/workflow_runtime.hpp"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct VjWorkflowStateStore;
struct VjWorkflowStateStoreAuditBinding;

#ifdef __cplusplus
extern "C" {
#endif

#ifdef __cplusplus
struct VjWorkflowDurableCheckpoint {
#else
typedef struct VjWorkflowDurableCheckpoint {
#endif
    uint64_t generation;
    uint64_t suspension_id;
    VjWorkflowOperationId operation_id;
    VjWorkflowRuntimeStatus status;
#ifdef __cplusplus
};
#else
} VjWorkflowDurableCheckpoint;
#endif

#ifdef __cplusplus
struct VjWorkflowDurableRuntimeSnapshot {
#else
typedef struct VjWorkflowDurableRuntimeSnapshot {
#endif
    uint64_t generation;
    VjWorkflowRuntimeSnapshot snapshot;
#ifdef __cplusplus
};
#else
} VjWorkflowDurableRuntimeSnapshot;
#endif

#ifdef __cplusplus
struct VjWorkflowDurableTimer {
#else
typedef struct VjWorkflowDurableTimer {
#endif
    uint64_t timer_id;
    uint64_t due_unix_ms;
    VjWorkflowOperationId operation_id;
    uint64_t claim_token;
    uint64_t suspension_id;
#ifdef __cplusplus
};
#else
} VjWorkflowDurableTimer;
#endif

#ifdef __cplusplus
struct VjWorkflowDurableEventClaim {
#else
typedef struct VjWorkflowDurableEventClaim {
#endif
    uint64_t event_id;
    uint64_t claim_token;
    VjWorkflowOperationId operation_id;
    uint64_t suspension_id;
#ifdef __cplusplus
};
#else
} VjWorkflowDurableEventClaim;
#endif

#ifdef __cplusplus
struct VjWorkflowDurableRetry {
#else
typedef struct VjWorkflowDurableRetry {
#endif
    VjWorkflowOperationId operation_id;
    uint64_t attempt;
    uint64_t max_attempts;
    uint64_t due_unix_ms;
#ifdef __cplusplus
};
#else
} VjWorkflowDurableRetry;
#endif

#ifdef __cplusplus
enum class VjWorkflowTaskResultOutcome : int {
    Succeeded = 1,
    Failed,
};
inline constexpr VjWorkflowTaskResultOutcome VJ_WORKFLOW_TASK_RESULT_SUCCEEDED =
    VjWorkflowTaskResultOutcome::Succeeded;
inline constexpr VjWorkflowTaskResultOutcome VJ_WORKFLOW_TASK_RESULT_FAILED =
    VjWorkflowTaskResultOutcome::Failed;
#else
enum VjWorkflowTaskResultOutcome {
    VJ_WORKFLOW_TASK_RESULT_SUCCEEDED = 1,
    VJ_WORKFLOW_TASK_RESULT_FAILED,
};
#endif

#ifdef __cplusplus
struct VjWorkflowTaskResultClaim {
#else
typedef struct VjWorkflowTaskResultClaim {
#endif
    uint64_t result_id;
    uint64_t claim_token;
    VjWorkflowOperationId operation_id;
    uint64_t sequence;
    VjWorkflowTaskResultOutcome outcome;
#ifdef __cplusplus
};
#else
} VjWorkflowTaskResultClaim;
#endif

#ifdef __cplusplus
enum class VjWorkflowAuditTransition : int {
    VJ_WORKFLOW_AUDIT_TRANSITION_INVALID = 0,
    VJ_WORKFLOW_AUDIT_COMPENSATION_SNAPSHOT_SAVED = 1,
    VJ_WORKFLOW_AUDIT_COMPENSATION_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_COMPENSATION_EXECUTED,
    VJ_WORKFLOW_AUDIT_SUSPENSION_DELIVERED,
    VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_PARALLEL_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_PARALLEL_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_FOR_EACH_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_FOR_EACH_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_MAP_REDUCE_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_MAP_REDUCE_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_COMPLETED,
    VJ_WORKFLOW_AUDIT_RETRY_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_RETRY_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_RETRY_TIMER_RESCHEDULED,
    VJ_WORKFLOW_AUDIT_RETRY_TIMER_COMPLETED,
    VJ_WORKFLOW_AUDIT_TIMER_CLAIMED,
    VJ_WORKFLOW_AUDIT_TIMER_COMPLETED,
    VJ_WORKFLOW_AUDIT_CHECKPOINT_SAVED,
    VJ_WORKFLOW_AUDIT_CHECKPOINT_RESTORED,
    VJ_WORKFLOW_AUDIT_RETRY_RECORD_SAVED,
    VJ_WORKFLOW_AUDIT_RETRY_RECORD_RESTORED,
    VJ_WORKFLOW_AUDIT_TIMER_SCHEDULED,
    VJ_WORKFLOW_AUDIT_INSTANCE_UPSERTED,
    VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_COMPLETED,
    VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_CLAIMED,
    VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_CLAIMED,
    VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_RESCHEDULED,
    VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_RESCHEDULED,
    VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_COMPLETED,
    VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_CANCELLED,
    VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_CLAIMED,
    VJ_WORKFLOW_AUDIT_EVENT_SUBSCRIPTION_SCHEDULED,
    VJ_WORKFLOW_AUDIT_EVENT_CLAIMED,
    VJ_WORKFLOW_AUDIT_EVENT_COMPLETED,
};
#define VJ_WORKFLOW_AUDIT_VALUE(name) \
    inline constexpr VjWorkflowAuditTransition name = VjWorkflowAuditTransition::name
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_TRANSITION_INVALID);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_COMPENSATION_SNAPSHOT_SAVED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_COMPENSATION_SNAPSHOT_RESTORED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_COMPENSATION_EXECUTED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_SUSPENSION_DELIVERED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_SAVED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_RESTORED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_PARALLEL_SNAPSHOT_SAVED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_PARALLEL_SNAPSHOT_RESTORED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_FOR_EACH_SNAPSHOT_SAVED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_FOR_EACH_SNAPSHOT_RESTORED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_MAP_REDUCE_SNAPSHOT_SAVED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_MAP_REDUCE_SNAPSHOT_RESTORED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_SAVED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_RESTORED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_SAVED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_RESTORED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_COMPLETED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RETRY_SNAPSHOT_SAVED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RETRY_SNAPSHOT_RESTORED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RETRY_TIMER_RESCHEDULED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RETRY_TIMER_COMPLETED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_TIMER_CLAIMED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_TIMER_COMPLETED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_CHECKPOINT_SAVED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_CHECKPOINT_RESTORED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RETRY_RECORD_SAVED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RETRY_RECORD_RESTORED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_TIMER_SCHEDULED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_INSTANCE_UPSERTED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_COMPLETED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_CLAIMED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_CLAIMED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_RESCHEDULED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_RESCHEDULED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_SAVED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_RESTORED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_COMPLETED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_CANCELLED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_CLAIMED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_EVENT_SUBSCRIPTION_SCHEDULED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_EVENT_CLAIMED);
VJ_WORKFLOW_AUDIT_VALUE(VJ_WORKFLOW_AUDIT_EVENT_COMPLETED);
#undef VJ_WORKFLOW_AUDIT_VALUE
#else
enum VjWorkflowAuditTransition {
    VJ_WORKFLOW_AUDIT_TRANSITION_INVALID = 0,
    VJ_WORKFLOW_AUDIT_COMPENSATION_SNAPSHOT_SAVED = 1,
    VJ_WORKFLOW_AUDIT_COMPENSATION_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_COMPENSATION_EXECUTED,
    VJ_WORKFLOW_AUDIT_SUSPENSION_DELIVERED,
    VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_PARALLEL_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_PARALLEL_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_FOR_EACH_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_FOR_EACH_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_MAP_REDUCE_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_MAP_REDUCE_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_COMPLETED,
    VJ_WORKFLOW_AUDIT_RETRY_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_RETRY_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_RETRY_TIMER_RESCHEDULED,
    VJ_WORKFLOW_AUDIT_RETRY_TIMER_COMPLETED,
    VJ_WORKFLOW_AUDIT_TIMER_CLAIMED,
    VJ_WORKFLOW_AUDIT_TIMER_COMPLETED,
    VJ_WORKFLOW_AUDIT_CHECKPOINT_SAVED,
    VJ_WORKFLOW_AUDIT_CHECKPOINT_RESTORED,
    VJ_WORKFLOW_AUDIT_RETRY_RECORD_SAVED,
    VJ_WORKFLOW_AUDIT_RETRY_RECORD_RESTORED,
    VJ_WORKFLOW_AUDIT_TIMER_SCHEDULED,
    VJ_WORKFLOW_AUDIT_INSTANCE_UPSERTED,
    VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_COMPLETED,
    VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_CLAIMED,
    VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_CLAIMED,
    VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_RESCHEDULED,
    VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_RESCHEDULED,
    VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_SAVED,
    VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_RESTORED,
    VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_COMPLETED,
    VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_CANCELLED,
    VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_CLAIMED,
    VJ_WORKFLOW_AUDIT_EVENT_SUBSCRIPTION_SCHEDULED,
    VJ_WORKFLOW_AUDIT_EVENT_CLAIMED,
    VJ_WORKFLOW_AUDIT_EVENT_COMPLETED,
};
#endif

#ifdef __cplusplus
enum class VjWorkflowSnapshotClaimKind : int {
    Choice = 1,
    Race,
    Runtime,
};
inline constexpr VjWorkflowSnapshotClaimKind VJ_WORKFLOW_SNAPSHOT_CLAIM_CHOICE =
    VjWorkflowSnapshotClaimKind::Choice;
inline constexpr VjWorkflowSnapshotClaimKind VJ_WORKFLOW_SNAPSHOT_CLAIM_RACE =
    VjWorkflowSnapshotClaimKind::Race;
inline constexpr VjWorkflowSnapshotClaimKind VJ_WORKFLOW_SNAPSHOT_CLAIM_RUNTIME =
    VjWorkflowSnapshotClaimKind::Runtime;
#else
enum VjWorkflowSnapshotClaimKind {
    VJ_WORKFLOW_SNAPSHOT_CLAIM_CHOICE = 1,
    VJ_WORKFLOW_SNAPSHOT_CLAIM_RACE,
    VJ_WORKFLOW_SNAPSHOT_CLAIM_RUNTIME,
};
#endif

#ifdef __cplusplus
struct VjWorkflowSnapshotClaim {
#else
typedef struct VjWorkflowSnapshotClaim {
#endif
    uint64_t claim_token;
    uint64_t generation;
    VjWorkflowSnapshotClaimKind kind;
#ifdef __cplusplus
};
#else
} VjWorkflowSnapshotClaim;
#endif

#ifdef __cplusplus
enum class VjWorkflowSnapshotClaimResult : int {
    NoSnapshot = 0,
    Claimed,
    RetryableFailure,
};
inline constexpr VjWorkflowSnapshotClaimResult VJ_WORKFLOW_SNAPSHOT_CLAIM_NO_SNAPSHOT =
    VjWorkflowSnapshotClaimResult::NoSnapshot;
inline constexpr VjWorkflowSnapshotClaimResult VJ_WORKFLOW_SNAPSHOT_CLAIMED =
    VjWorkflowSnapshotClaimResult::Claimed;
inline constexpr VjWorkflowSnapshotClaimResult VJ_WORKFLOW_SNAPSHOT_CLAIM_RETRYABLE_FAILURE =
    VjWorkflowSnapshotClaimResult::RetryableFailure;
#else
enum VjWorkflowSnapshotClaimResult {
    VJ_WORKFLOW_SNAPSHOT_CLAIM_NO_SNAPSHOT = 0,
    VJ_WORKFLOW_SNAPSHOT_CLAIMED,
    VJ_WORKFLOW_SNAPSHOT_CLAIM_RETRYABLE_FAILURE,
};
#endif

#ifdef __cplusplus
struct VjWorkflowAuditRecord {
#else
typedef struct VjWorkflowAuditRecord {
#endif
    uint64_t sequence;
    uint64_t generation;
    VjWorkflowAuditTransition transition;
    VjWorkflowOperationId operation_id;
#ifdef __cplusplus
};
#else
} VjWorkflowAuditRecord;
#endif

#ifdef __cplusplus
enum class VjWorkflowIdempotencyAuditTransition : int {
    Invalid = 0,
    Claimed = 1,
    DuplicateRejected,
    ResultSaved,
};
inline constexpr VjWorkflowIdempotencyAuditTransition VJ_WORKFLOW_IDEMPOTENCY_AUDIT_TRANSITION_INVALID =
    VjWorkflowIdempotencyAuditTransition::Invalid;
inline constexpr VjWorkflowIdempotencyAuditTransition VJ_WORKFLOW_IDEMPOTENCY_AUDIT_CLAIMED =
    VjWorkflowIdempotencyAuditTransition::Claimed;
inline constexpr VjWorkflowIdempotencyAuditTransition VJ_WORKFLOW_IDEMPOTENCY_AUDIT_DUPLICATE_REJECTED =
    VjWorkflowIdempotencyAuditTransition::DuplicateRejected;
inline constexpr VjWorkflowIdempotencyAuditTransition VJ_WORKFLOW_IDEMPOTENCY_AUDIT_RESULT_SAVED =
    VjWorkflowIdempotencyAuditTransition::ResultSaved;
#else
enum VjWorkflowIdempotencyAuditTransition {
    VJ_WORKFLOW_IDEMPOTENCY_AUDIT_TRANSITION_INVALID = 0,
    VJ_WORKFLOW_IDEMPOTENCY_AUDIT_CLAIMED = 1,
    VJ_WORKFLOW_IDEMPOTENCY_AUDIT_DUPLICATE_REJECTED,
    VJ_WORKFLOW_IDEMPOTENCY_AUDIT_RESULT_SAVED,
};
#endif

#ifdef __cplusplus
struct VjWorkflowIdempotencyAuditRecord {
#else
typedef struct VjWorkflowIdempotencyAuditRecord {
#endif
    uint64_t sequence;
    VjWorkflowIdempotencyAuditTransition transition;
#ifdef __cplusplus
};
#else
} VjWorkflowIdempotencyAuditRecord;
#endif

#ifdef __cplusplus
enum class VjWorkflowIdempotencyClaimResult : int {
    Error = 0,
    Claimed,
    Duplicate,
};
inline constexpr VjWorkflowIdempotencyClaimResult VJ_WORKFLOW_IDEMPOTENCY_CLAIM_ERROR =
    VjWorkflowIdempotencyClaimResult::Error;
inline constexpr VjWorkflowIdempotencyClaimResult VJ_WORKFLOW_IDEMPOTENCY_CLAIMED =
    VjWorkflowIdempotencyClaimResult::Claimed;
inline constexpr VjWorkflowIdempotencyClaimResult VJ_WORKFLOW_IDEMPOTENCY_DUPLICATE =
    VjWorkflowIdempotencyClaimResult::Duplicate;
#else
enum VjWorkflowIdempotencyClaimResult {
    VJ_WORKFLOW_IDEMPOTENCY_CLAIM_ERROR = 0,
    VJ_WORKFLOW_IDEMPOTENCY_CLAIMED,
    VJ_WORKFLOW_IDEMPOTENCY_DUPLICATE,
};
#endif

#ifdef __cplusplus
enum class VjWorkflowIdempotencyResultOutcome : int {
    Succeeded = 1,
    Failed,
};
inline constexpr VjWorkflowIdempotencyResultOutcome VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED =
    VjWorkflowIdempotencyResultOutcome::Succeeded;
inline constexpr VjWorkflowIdempotencyResultOutcome VJ_WORKFLOW_IDEMPOTENCY_RESULT_FAILED =
    VjWorkflowIdempotencyResultOutcome::Failed;
#else
enum VjWorkflowIdempotencyResultOutcome {
    VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED = 1,
    VJ_WORKFLOW_IDEMPOTENCY_RESULT_FAILED,
};
#endif

// Opens the local durable state store and configures SQLite WAL with FULL
// synchronous commits. The caller owns the parent directory of path.
VJ_API VjWorkflowStateStore* vj_workflow_state_store_open(const char* path);
VJ_API void vj_workflow_state_store_close(VjWorkflowStateStore* store);

// Pins one durable instance to the canonical source artifact used to create
// its Workflow IR. Rebinding succeeds only for the exact same identity and
// entry name, so restart cannot silently substitute different source.
VJ_API bool vj_workflow_state_store_bind_artifact(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowArtifactIdentity* identity, const char* entry_name);

// Executor results are durable input events. A result is claimed with a
// bounded lease before interpretation and completed only after the resulting
// runtime snapshot or terminal state is durable.
VJ_API bool vj_workflow_state_store_record_task_result(
    VjWorkflowStateStore* store, const char* instance_id,
    VjWorkflowOperationId operation_id, uint64_t sequence,
    VjWorkflowTaskResultOutcome outcome);
VJ_API bool vj_workflow_state_store_claim_task_result(
    VjWorkflowStateStore* store, const char* instance_id,
    VjWorkflowOperationId operation_id, uint64_t now_unix_ms,
    uint64_t lease_duration_ms, VjWorkflowTaskResultClaim* out_claim);
VJ_API bool vj_workflow_state_store_complete_task_result_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowTaskResultClaim* claim);

VJ_API bool vj_workflow_state_store_upsert_instance(
    VjWorkflowStateStore* store, const char* instance_id, VjWorkflowRuntimeStatus status,
    uint64_t generation);
VJ_API bool vj_workflow_state_store_save_checkpoint(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableCheckpoint* checkpoint);
VJ_API bool vj_workflow_state_store_load_checkpoint(
    VjWorkflowStateStore* store, const char* instance_id,
    VjWorkflowDurableCheckpoint* out_checkpoint);
VJ_API bool vj_workflow_state_store_save_runtime_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableRuntimeSnapshot* snapshot);
VJ_API bool vj_workflow_state_store_load_runtime_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    VjWorkflowDurableRuntimeSnapshot* out_snapshot);
VJ_API VjWorkflowSnapshotClaimResult vj_workflow_state_store_claim_runtime_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    VjWorkflowSnapshotClaim* out_claim);
// Atomically consumes a claimed root runtime snapshot and all of its timer
// state, then records terminal cancellation at the next generation.
VJ_API bool vj_workflow_state_store_complete_runtime_snapshot_cancellation_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, uint64_t next_generation);
VJ_API bool vj_workflow_state_store_save_try_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowTrySnapshot* snapshot);
// Save borrows the snapshot while copying its serialized payload into the
// store. Load returns a new caller-owned snapshot released by snapshot_destroy.
VJ_API VjWorkflowTrySnapshot* vj_workflow_state_store_load_try_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation);
VJ_API bool vj_workflow_state_store_complete_try_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t expected_generation, VjWorkflowRuntimeStatus status,
    uint64_t next_generation);
VJ_API bool vj_workflow_state_store_save_parallel_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowParallelSnapshot* snapshot);
VJ_API VjWorkflowParallelSnapshot* vj_workflow_state_store_load_parallel_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation);
VJ_API bool vj_workflow_state_store_save_for_each_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowForEachSnapshot* snapshot);
VJ_API VjWorkflowForEachSnapshot* vj_workflow_state_store_load_for_each_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation);
VJ_API bool vj_workflow_state_store_save_map_reduce_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowMapReduceSnapshot* snapshot);
VJ_API VjWorkflowMapReduceSnapshot* vj_workflow_state_store_load_map_reduce_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation);
VJ_API bool vj_workflow_state_store_save_choice_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowChoiceSnapshot* snapshot);
VJ_API VjWorkflowChoiceSnapshot* vj_workflow_state_store_load_choice_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation);
VJ_API bool vj_workflow_state_store_complete_choice_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t expected_generation, VjWorkflowRuntimeStatus status,
    uint64_t next_generation);
VJ_API VjWorkflowSnapshotClaimResult vj_workflow_state_store_claim_choice_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    VjWorkflowSnapshotClaim* out_claim);
VJ_API bool vj_workflow_state_store_complete_choice_snapshot_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, VjWorkflowRuntimeStatus status,
    uint64_t next_generation);
VJ_API bool vj_workflow_state_store_reschedule_choice_snapshot_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, uint64_t next_generation,
    const VjWorkflowChoiceSnapshot* snapshot);
VJ_API bool vj_workflow_state_store_save_race_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowRaceSnapshot* snapshot);
VJ_API VjWorkflowRaceSnapshot* vj_workflow_state_store_load_race_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation);
VJ_API bool vj_workflow_state_store_complete_race_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t expected_generation, VjWorkflowRuntimeStatus status,
    uint64_t next_generation);
VJ_API VjWorkflowSnapshotClaimResult vj_workflow_state_store_claim_race_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    VjWorkflowSnapshotClaim* out_claim);
VJ_API bool vj_workflow_state_store_complete_race_snapshot_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, VjWorkflowRuntimeStatus status,
    uint64_t next_generation);
VJ_API bool vj_workflow_state_store_reschedule_race_snapshot_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, uint64_t next_generation,
    const VjWorkflowRaceSnapshot* snapshot);
VJ_API bool vj_workflow_state_store_save_compensation_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowCompensationSnapshot* snapshot);
VJ_API VjWorkflowCompensationSnapshot* vj_workflow_state_store_load_compensation_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation);
VJ_API bool vj_workflow_state_store_complete_compensation_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t expected_generation, VjWorkflowRuntimeStatus status,
    uint64_t next_generation);
VJ_API size_t vj_workflow_state_store_audit_record_count(
    VjWorkflowStateStore* store, const char* instance_id);
VJ_API bool vj_workflow_state_store_audit_record_at(
    VjWorkflowStateStore* store, const char* instance_id, size_t index,
    VjWorkflowAuditRecord* out_record);
// The binding owns a copy of instance_id and remains valid until destroyed.
// Keep the state store open for the entire lifetime of the binding.
VJ_API VjWorkflowStateStoreAuditBinding*
vj_workflow_state_store_create_runtime_audit_binding(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation);
VJ_API void vj_workflow_state_store_destroy_runtime_audit_binding(
    VjWorkflowStateStoreAuditBinding* binding);
VJ_API void vj_workflow_state_store_record_runtime_audit_transition(
    void* context, VjWorkflowRuntimeTransition transition,
    VjWorkflowOperationId operation_id);
VJ_API bool vj_workflow_state_store_runtime_audit_binding_succeeded(
    const VjWorkflowStateStoreAuditBinding* binding);
VJ_API bool vj_workflow_state_store_save_retry(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableRetry* retry);
VJ_API bool vj_workflow_state_store_load_retry(
    VjWorkflowStateStore* store, const char* instance_id,
    VjWorkflowDurableRetry* out_retry);
VJ_API bool vj_workflow_state_store_save_retry_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowDurableRetry* retry, const VjWorkflowRetrySnapshot* snapshot);
VJ_API VjWorkflowRetrySnapshot* vj_workflow_state_store_load_retry_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation);

// Returns true only for the first durable claim of (scope, key).
VJ_API bool vj_workflow_state_store_claim_idempotency(
    VjWorkflowStateStore* store, const char* scope, const char* key);
VJ_API VjWorkflowIdempotencyClaimResult
vj_workflow_state_store_claim_idempotency_result(
    VjWorkflowStateStore* store, const char* scope, const char* key);
VJ_API size_t vj_workflow_state_store_idempotency_audit_record_count(
    VjWorkflowStateStore* store, const char* scope, const char* key);
VJ_API bool vj_workflow_state_store_idempotency_audit_record_at(
    VjWorkflowStateStore* store, const char* scope, const char* key, size_t index,
    VjWorkflowIdempotencyAuditRecord* out_record);
// Stores an immutable opaque result for a previously claimed idempotency key.
// A second save for the same (scope, key) is rejected; the caller must keep
// the payload stable for deterministic replay.
VJ_API bool vj_workflow_state_store_save_idempotency_result(
    VjWorkflowStateStore* store, const char* scope, const char* key,
    VjWorkflowIdempotencyResultOutcome outcome, const uint8_t* payload,
    size_t payload_size);
VJ_API size_t vj_workflow_state_store_idempotency_result_size(
    VjWorkflowStateStore* store, const char* scope, const char* key,
    VjWorkflowIdempotencyResultOutcome* out_outcome);
VJ_API bool vj_workflow_state_store_load_idempotency_result(
    VjWorkflowStateStore* store, const char* scope, const char* key,
    VjWorkflowIdempotencyResultOutcome* out_outcome, uint8_t* out_payload,
    size_t payload_capacity);

// Stores one durable timer record. Timer dispatch/recovery is owned by the
// orchestrator layer and is intentionally not implemented by this store API.
VJ_API bool vj_workflow_state_store_upsert_timer(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t timer_id,
    uint64_t due_unix_ms, VjWorkflowOperationId operation_id);
// Stores a timer bound to the exact pending suspension that produced it.
// Delivery rejects a mismatched suspension identity before runtime restore.
VJ_API bool vj_workflow_state_store_upsert_timer_for_suspension(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t timer_id,
    uint64_t due_unix_ms, VjWorkflowOperationId operation_id, uint64_t suspension_id);

// Claims one due timer for a bounded lease. If the process exits before
// completion, a later caller can reclaim it after the lease expires.
VJ_API bool vj_workflow_state_store_claim_due_timer(
    VjWorkflowStateStore* store, uint64_t now_unix_ms, uint64_t lease_duration_ms,
    char* out_instance_id, size_t out_instance_id_capacity,
    VjWorkflowDurableTimer* out_timer);
VJ_API bool vj_workflow_state_store_claim_due_timer_for_instance(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t now_unix_ms,
    uint64_t lease_duration_ms, VjWorkflowDurableTimer* out_timer);
VJ_API bool vj_workflow_state_store_complete_timer_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableTimer* timer);
VJ_API bool vj_workflow_state_store_complete_timer_claim_with_instance_status(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableTimer* timer, VjWorkflowRuntimeStatus status,
    uint64_t generation);
// Completes the timeout branch of an awaitEvent suspension. The event
// subscription and timeout timer are removed in the same generation-CAS
// transaction; a concurrent event completion therefore cannot also win.
VJ_API bool vj_workflow_state_store_complete_event_timeout_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableTimer* timer, VjWorkflowRuntimeStatus status,
    uint64_t generation);
VJ_API bool vj_workflow_state_store_complete_timer_claim_with_retry_status(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableTimer* timer, VjWorkflowRuntimeStatus status,
    uint64_t generation);
VJ_API bool vj_workflow_state_store_reschedule_retry_timer_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableTimer* claimed_timer, uint64_t generation,
    const VjWorkflowDurableRetry* retry, const VjWorkflowRetrySnapshot* snapshot,
    uint64_t next_due_unix_ms);

// Persists the exact event selector and pending suspension identity. An
// external event is recorded separately and can be claimed only when its key
// matches this subscription.
VJ_API bool vj_workflow_state_store_upsert_event_subscription(
    VjWorkflowStateStore* store, const char* instance_id, const char* event_key,
    VjWorkflowOperationId operation_id, uint64_t suspension_id);
VJ_API bool vj_workflow_state_store_upsert_event_subscription_with_timer(
    VjWorkflowStateStore* store, const char* instance_id, const char* event_key,
    VjWorkflowOperationId operation_id, uint64_t suspension_id, uint64_t timer_id,
    uint64_t due_unix_ms);
VJ_API bool vj_workflow_state_store_record_event(
    VjWorkflowStateStore* store, uint64_t event_id, const char* instance_id,
    const char* event_key, const uint8_t* payload, size_t payload_size);
VJ_API bool vj_workflow_state_store_claim_event_for_instance(
    VjWorkflowStateStore* store, const char* instance_id, const char* event_key,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    VjWorkflowDurableEventClaim* out_claim);
VJ_API bool vj_workflow_state_store_complete_event_claim(
    VjWorkflowStateStore* store, const char* instance_id, const char* event_key,
    const VjWorkflowDurableEventClaim* claim, VjWorkflowRuntimeStatus status,
    uint64_t generation);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif
