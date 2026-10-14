#ifndef VJ_WORKFLOW_RUNTIME_HPP
#define VJ_WORKFLOW_RUNTIME_HPP

#include "vj/workflow.hpp"

struct VjWorkflowRuntime;
struct VjWorkflowParallelSnapshot;
struct VjWorkflowForEachSnapshot;
struct VjWorkflowRetrySnapshot;
struct VjWorkflowCompensationSnapshot;
struct VjWorkflowChoiceSnapshot;
struct VjWorkflowRaceSnapshot;
struct VjWorkflowRetrySnapshotState {
    VjWorkflowOperationId operation_id;
    uint64_t attempt;
    uint64_t max_attempts;
};

// Deterministic retry delay shared by VM/native durable dispatchers and hosts.
// `attempt` is the failed attempt that is about to be rescheduled (1-based).
#ifdef __cplusplus
extern "C" {
#endif
VJ_API uint64_t vj_workflow_retry_backoff_for_attempt(
    uint64_t base_backoff_ms, VjWorkflowRetryBackoffKind kind, uint64_t attempt);
// Deterministic retry backoff calculation. Jitter uses the supplied stable
// seed and failed-attempt index, so a durable restore computes the same delay
// without persisting an external RNG state.
VJ_API uint64_t vj_workflow_retry_backoff_for_attempt_seeded(
    uint64_t base_backoff_ms, VjWorkflowRetryBackoffKind kind, uint64_t attempt,
    uint64_t seed);
#ifdef __cplusplus
}  // extern "C"
#endif

#ifdef __cplusplus
// Workflow outcome state is a closed public ABI. Keep declaration order and
// discriminants stable; future states append only after a contract update.
enum class VjWorkflowRuntimeStatus : int {
    Created = 0,
    Running,
    Suspended,
    Cancelled,
    Succeeded,
    Failed,
};
inline constexpr VjWorkflowRuntimeStatus VJ_WORKFLOW_RUNTIME_CREATED =
    VjWorkflowRuntimeStatus::Created;
inline constexpr VjWorkflowRuntimeStatus VJ_WORKFLOW_RUNTIME_RUNNING =
    VjWorkflowRuntimeStatus::Running;
inline constexpr VjWorkflowRuntimeStatus VJ_WORKFLOW_RUNTIME_SUSPENDED =
    VjWorkflowRuntimeStatus::Suspended;
inline constexpr VjWorkflowRuntimeStatus VJ_WORKFLOW_RUNTIME_CANCELLED =
    VjWorkflowRuntimeStatus::Cancelled;
inline constexpr VjWorkflowRuntimeStatus VJ_WORKFLOW_RUNTIME_SUCCEEDED =
    VjWorkflowRuntimeStatus::Succeeded;
inline constexpr VjWorkflowRuntimeStatus VJ_WORKFLOW_RUNTIME_FAILED =
    VjWorkflowRuntimeStatus::Failed;
#else
enum VjWorkflowRuntimeStatus {
    VJ_WORKFLOW_RUNTIME_CREATED = 0,
    VJ_WORKFLOW_RUNTIME_RUNNING,
    VJ_WORKFLOW_RUNTIME_SUSPENDED,
    VJ_WORKFLOW_RUNTIME_CANCELLED,
    VJ_WORKFLOW_RUNTIME_SUCCEEDED,
    VJ_WORKFLOW_RUNTIME_FAILED,
};
#endif

enum VjWorkflowSuspensionKind {
    VJ_WORKFLOW_SUSPENSION_NONE = 0,
    VJ_WORKFLOW_SUSPENSION_WAIT,
    VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT,
};

struct VjWorkflowPendingSuspension {
    VjWorkflowSuspensionKind kind;
    VjWorkflowOperationId operation_id;
    uint64_t suspension_id;
};

struct VjWorkflowExecutionContext {
    uint64_t iteration_index;
    bool has_iteration;
};

enum VjWorkflowRuntimeTransition {
    VJ_WORKFLOW_RUNTIME_TRANSITION_SUSPENSION_DELIVERED = 1,
    VJ_WORKFLOW_RUNTIME_TRANSITION_COMPENSATION_EXECUTED,
    VJ_WORKFLOW_RUNTIME_TRANSITION_RACE_WINNER_SELECTED,
    VJ_WORKFLOW_RUNTIME_TRANSITION_RACE_CHILD_CANCEL_REQUESTED,
};

#define VJ_WORKFLOW_RUNTIME_SNAPSHOT_ABI_VERSION 1u
#define VJ_WORKFLOW_MAP_REDUCE_SNAPSHOT_ABI_VERSION 2u
#define VJ_WORKFLOW_CHOICE_SNAPSHOT_ABI_VERSION 8u
#define VJ_WORKFLOW_RACE_SNAPSHOT_ABI_VERSION 8u
#define VJ_WORKFLOW_TRY_SNAPSHOT_ABI_VERSION 1u
#define VJ_WORKFLOW_PARALLEL_SNAPSHOT_ABI_VERSION 4u

#ifdef __cplusplus
// Race snapshots evolve by appending sections. Each accepted wire version
// has one owning decoder branch; unknown versions are rejected before any
// allocation. Keep the declaration order aligned with the persisted ABI.
enum class VjWorkflowRaceSnapshotVersion : uint64_t {
    LegacyV2 = 2,
    TryScopesV3 = 3,
    TimeoutScopesV4 = 4,
    RetryScopeV5 = 5,
    RetryNestedScopesV6 = 6,
    RetryParallelScopesV7 = 7,
    Current = VJ_WORKFLOW_RACE_SNAPSHOT_ABI_VERSION,
};

[[nodiscard]] constexpr bool vj_workflow_race_snapshot_version_supported(
    VjWorkflowRaceSnapshotVersion version) noexcept {
    switch (version) {
        case VjWorkflowRaceSnapshotVersion::LegacyV2:
        case VjWorkflowRaceSnapshotVersion::TryScopesV3:
        case VjWorkflowRaceSnapshotVersion::TimeoutScopesV4:
        case VjWorkflowRaceSnapshotVersion::RetryScopeV5:
        case VjWorkflowRaceSnapshotVersion::RetryNestedScopesV6:
        case VjWorkflowRaceSnapshotVersion::RetryParallelScopesV7:
        case VjWorkflowRaceSnapshotVersion::Current:
            return true;
    }
    return false;
}

[[nodiscard]] constexpr bool vj_workflow_race_snapshot_version_at_least(
    VjWorkflowRaceSnapshotVersion actual,
    VjWorkflowRaceSnapshotVersion minimum) noexcept {
    return static_cast<uint64_t>(actual) >= static_cast<uint64_t>(minimum);
}
#endif

// The base durable snapshot shape remains root-compatible. Choice/race ABI v8
// additionally carries an opaque nested-retry extension after the legacy root
// record, preserving ABI-v2..v7 reads while retaining complete nested scope
// ownership and child-frame state for new snapshots.
struct VjWorkflowRuntimeSnapshot {
    uint32_t abi_version;
    VjWorkflowBlockId block_id;
    uint64_t next_operation_index;
    VjWorkflowExecutionContext execution_context;
    VjWorkflowPendingSuspension pending_suspension;
};

#ifdef __cplusplus
extern "C" {
#endif

// Snapshot for a root suspension that follows completed EVALUATE/MAP/REDUCE
// work. Unlike the fixed-size root snapshot, this opaque snapshot owns the
// completed result values required by downstream operations after restore.
struct VjWorkflowMapReduceSnapshot;
struct VjWorkflowTrySnapshot;

using VjWorkflowTaskExecutor = bool(void* context,
                                       const VjWorkflowOperationSpec* operation,
                                       const VjWorkflowExecutionContext* execution_context);
// Resolves the canonical failure type for the most recent failed operation.
// The returned name is borrowed for the duration of the callback invocation.
// A null/empty name means that only an untyped catch can handle the failure.
using VjWorkflowFailureTypeResolver = bool(
    void* context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context,
    const char** out_type_name, size_t* out_type_name_length);
// Result-capable task execution is required by MAP. The callback writes one
// scalar result owned by the caller for the duration of the call; the runtime
// copies it before the callback returns. ITERATION_ITEM is input-only and is
// never a valid task result.
using VjWorkflowTaskResultExecutor = bool(void* context,
                                             const VjWorkflowOperationSpec* operation,
                                             const VjWorkflowExecutionContext* execution_context,
                                             VjWorkflowArgumentSpec* out_result);
using VjWorkflowReducerExecutor = bool(void* context,
                                          const VjWorkflowOperationSpec* operation,
                                          const VjWorkflowReduceSpec* spec,
                                          const VjWorkflowArgumentSpec* values,
                                          size_t value_count,
                                          VjWorkflowArgumentSpec* out_result);
using VjWorkflowConditionEvaluator = bool(void* context,
                                             const VjWorkflowOperationSpec* operation,
                                             const VjWorkflowExecutionContext* execution_context,
                                             bool* result);
using VjWorkflowChoiceArmEvaluator = bool(void* context,
                                             const VjWorkflowOperationSpec* operation,
                                             const VjWorkflowChoiceArm* arm,
                                             const VjWorkflowExecutionContext* execution_context,
                                             bool* result);
using VjWorkflowForEachEnumerator = bool(void* context,
                                            const VjWorkflowOperationSpec* operation,
                                            uint64_t* item_count);
using VjWorkflowForEachItemResolver = bool(void* context,
                                              const VjWorkflowOperationSpec* operation,
                                              uint64_t iteration_index,
                                              VjWorkflowArgumentSpec* out_item);
using VjWorkflowInputResolver = bool(void* context, const char* input_name,
                                        size_t input_name_length, const char* type_name,
                                        size_t type_name_length,
                                        VjWorkflowArgumentSpec* out_value);
// Executes one source-declared, body-less Activity. Arguments are fully
// materialized and borrowed for the duration of the call. out_result is null
// when the source result is discarded or declared void; otherwise the runtime
// validates and copies the returned value before this callback returns.
using VjWorkflowActivityExecutor = bool(void* context,
                                           const VjWorkflowOperationSpec* operation,
                                           const VjWorkflowActivitySpec* activity,
                                           const VjWorkflowArgumentSpec* arguments,
                                           size_t argument_count,
                                           VjWorkflowArgumentSpec* out_result);
using VjWorkflowOutputSink = bool(void* context, const char* output_name,
                                     size_t output_name_length,
                                     const VjWorkflowArgumentSpec* value);
using VjWorkflowOutputEmitter = bool(void* context,
                                        const VjWorkflowOperationSpec* operation,
                                        const VjWorkflowExecutionContext* execution_context);
using VjWorkflowPublishSink = VjWorkflowOutputSink;
using VjWorkflowPublishEmitter = VjWorkflowOutputEmitter;
using VjWorkflowArtifactSink = VjWorkflowOutputSink;
using VjWorkflowArtifactEmitter = VjWorkflowOutputEmitter;
using VjWorkflowSuspensionRegistrar = bool(void* context,
                                              const VjWorkflowOperationSpec* operation,
                                              const VjWorkflowExecutionContext* execution_context);
using VjWorkflowTimerRegistrar = bool(void* context,
                                         const VjWorkflowOperationSpec* operation,
                                         const VjWorkflowExecutionContext* execution_context,
                                         uint64_t suspension_id);
using VjWorkflowEventRegistrar = VjWorkflowTimerRegistrar;
using VjWorkflowSuspensionCanceller = void(void* context,
                                              VjWorkflowOperationId operation_id);
using VjWorkflowRetryScheduler = bool(void* context,
                                         const VjWorkflowOperationSpec* operation,
                                         const VjWorkflowExecutionContext* execution_context,
                                         uint64_t failed_attempt);
enum VjWorkflowRuntimeIdempotencyClaimResult {
    VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_CLAIM_ERROR = 0,
    VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_CLAIMED = 1,
    VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_DUPLICATE = 2,
};
using VjWorkflowIdempotencyClaimer = VjWorkflowRuntimeIdempotencyClaimResult(
    void* context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context);
enum VjWorkflowRuntimeIdempotencyResultOutcome {
    VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_SUCCEEDED = 1,
    VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_FAILED,
};
using VjWorkflowIdempotencyResultRecorder = bool(
    void* context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context,
    VjWorkflowRuntimeIdempotencyResultOutcome outcome,
    const VjWorkflowArgumentSpec* result);
using VjWorkflowIdempotencyResultLoader = bool(
    void* context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* execution_context,
    VjWorkflowRuntimeIdempotencyResultOutcome* out_outcome,
    VjWorkflowArgumentSpec* out_result);
using VjWorkflowCancellationHandler = bool(void* context,
                                              const VjWorkflowOperationSpec* operation,
                                              const VjWorkflowExecutionContext* execution_context);
// Requests cancellation of one direct RACE child. The child index is the
// source-order index in the RACE operation and is therefore stable for hosts
// that persist or audit cancellation requests.
using VjWorkflowChildCancellationHandler = bool(void* context,
                                                   const VjWorkflowOperationSpec* operation,
                                                   uint32_t child_index,
                                                   const VjWorkflowExecutionContext* execution_context);
using VjWorkflowRaceCancellationHandler = VjWorkflowChildCancellationHandler;
using VjWorkflowTransitionAuditSink = void(void* context,
                                               VjWorkflowRuntimeTransition transition,
                                               VjWorkflowOperationId operation_id);
using VjWorkflowRaceTransitionAuditSink = void(void* context,
                                                   VjWorkflowRuntimeTransition transition,
                                                   VjWorkflowOperationId operation_id,
                                                   uint32_t child_index);

struct VjWorkflowRuntimeCallbacks {
    VjWorkflowTaskExecutor* execute_task;
    VjWorkflowConditionEvaluator* evaluate_condition;
    VjWorkflowForEachEnumerator* enumerate_for_each;
    VjWorkflowSuspensionRegistrar* register_wait;
    VjWorkflowSuspensionRegistrar* register_event;
    VjWorkflowSuspensionRegistrar* register_timeout;
    VjWorkflowSuspensionCanceller* cancel_wait;
    VjWorkflowSuspensionCanceller* cancel_event;
    VjWorkflowSuspensionCanceller* cancel_timeout;
    VjWorkflowRetryScheduler* schedule_retry;
    VjWorkflowCancellationHandler* request_cancel;
    uint64_t max_worker_count;
    void* context;
    bool durable_retry;
    uint64_t retry_backoff_ms;
    VjWorkflowIdempotencyClaimer* claim_idempotency;
    VjWorkflowIdempotencyResultRecorder* record_idempotency_result;
    VjWorkflowIdempotencyResultLoader* load_idempotency_result;
    VjWorkflowTransitionAuditSink* audit_transition;
    // Optional durable sink. It receives the same transition as audit_transition
    // but owns its independent context, so persistence never replaces host callbacks.
    VjWorkflowTransitionAuditSink* durable_audit_transition;
    void* durable_audit_context;
    // Required for CHOOSE operations. Unlike IF, the evaluator receives the
    // stable arm identity used for durable audit and future replay.
    VjWorkflowChoiceArmEvaluator* evaluate_choice_arm;
    // Required for RACE firstSuccess. The runtime invokes this once for every
    // non-winning direct child after it records the winner.
    VjWorkflowChildCancellationHandler* request_race_child_cancel;
    // Required for JOIN any. The runtime invokes this once for every
    // non-winning direct child after it records the first terminal child.
    // This is a separate ABI slot because JOIN any has first-terminal
    // semantics and must not be treated as a RACE compatibility path.
    VjWorkflowChildCancellationHandler* request_join_child_cancel;
    // Optional child-indexed audit channel for RACE winner and cancellation events.
    VjWorkflowRaceTransitionAuditSink* audit_race_transition;
    VjWorkflowRaceTransitionAuditSink* durable_audit_race_transition;
    VjWorkflowForEachItemResolver* resolve_for_each_item;
    VjWorkflowTaskResultExecutor* execute_task_with_result;
    VjWorkflowReducerExecutor* execute_reducer;
    VjWorkflowOutputEmitter* emit_output;
    VjWorkflowPublishEmitter* emit_publish;
    VjWorkflowArtifactEmitter* emit_artifact;
    VjWorkflowFailureTypeResolver* resolve_failure_type;
    // Timer controls have an explicit host seam. They must not be routed
    // through structural timeout callbacks because their durable identity and
    // cancellation lifecycle are different.
    VjWorkflowTimerRegistrar* register_timer;
    VjWorkflowSuspensionCanceller* cancel_timer;
    VjWorkflowEventRegistrar* register_event_with_suspension;
};

// Host-owned registrations for an in-memory Workflow instance. Ordinary tasks
// and conditions remain adapter responsibilities; execute_activity is invoked
// only for a source-declared Activity whose IR metadata says host_bound. The
// host context must outlive the instance using it.
struct VjWorkflowHostCallbacks {
    VjWorkflowSuspensionRegistrar* register_wait;
    VjWorkflowSuspensionRegistrar* register_event;
    void* context;
    // Resolves a source-level collection binding for FOR_EACH / parallelFor.
    // The adapter never invents collection cardinality; a missing callback
    // therefore keeps fan-out execution fail-closed.
    VjWorkflowForEachEnumerator* enumerate_for_each;
    VjWorkflowForEachItemResolver* resolve_for_each_item;
    VjWorkflowInputResolver* resolve_input;
    VjWorkflowOutputSink* emit_output;
    VjWorkflowPublishSink* emit_publish;
    VjWorkflowArtifactSink* emit_artifact;
    VjWorkflowActivityExecutor* execute_activity;
    // Host scheduling hooks for source-level timeout controls. These are
    // optional for programs that do not use timeout; a timeout operation is
    // rejected fail-closed when registration is unavailable.
    VjWorkflowSuspensionRegistrar* register_timeout;
    VjWorkflowSuspensionCanceller* cancel_timeout;
    // Retry scheduling and durable-mode policy for long-lived source hosts.
    VjWorkflowRetryScheduler* schedule_retry;
    bool durable_retry;
    uint64_t retry_backoff_ms;
    VjWorkflowIdempotencyClaimer* claim_idempotency;
    VjWorkflowIdempotencyResultRecorder* record_idempotency_result;
    VjWorkflowIdempotencyResultLoader* load_idempotency_result;
    // Optional cancellation hooks for host-owned waits and events. They are
    // invoked when a long-lived instance is cancelled or a timeout tears down
    // an owned suspension.
    VjWorkflowSuspensionCanceller* cancel_wait;
    VjWorkflowSuspensionCanceller* cancel_event;
    // Optional host-owned cancellation routing for a source-level static
    // Activity target. The adapter still applies the runtime scope transition
    // after this handler accepts the request.
    VjWorkflowCancellationHandler* request_cancel;
    // Explicit durable timer registration/cancellation for delay/timer.
    VjWorkflowTimerRegistrar* register_timer;
    VjWorkflowSuspensionCanceller* cancel_timer;
    VjWorkflowEventRegistrar* register_event_with_suspension;
};

VJ_API VjWorkflowRuntime* vj_workflow_runtime_create(const VjWorkflowIr* workflow,
                                                      const VjWorkflowRuntimeCallbacks* callbacks);
VJ_API void vj_workflow_runtime_destroy(VjWorkflowRuntime* runtime);
VJ_API VjWorkflowRuntimeStatus vj_workflow_runtime_run(VjWorkflowRuntime* runtime);
VJ_API VjWorkflowRuntimeStatus vj_workflow_runtime_status(const VjWorkflowRuntime* runtime);
VJ_API bool vj_workflow_runtime_selected_choice(const VjWorkflowRuntime* runtime,
                                                 VjWorkflowOperationId operation_id,
                                                 uint32_t* out_arm_index);
VJ_API bool vj_workflow_runtime_selected_race(const VjWorkflowRuntime* runtime,
                                               VjWorkflowOperationId operation_id,
                                               uint32_t* out_child_index);
// MAP results are retained in source collection order, irrespective of worker
// completion order. Returned strings borrow runtime-owned storage and remain
// valid until the runtime is destroyed.
VJ_API size_t vj_workflow_runtime_map_result_count(const VjWorkflowRuntime* runtime,
                                                    VjWorkflowOperationId operation_id);
VJ_API bool vj_workflow_runtime_map_result_at(const VjWorkflowRuntime* runtime,
                                               VjWorkflowOperationId operation_id,
                                               size_t index,
                                               VjWorkflowArgumentSpec* out_result);
VJ_API bool vj_workflow_runtime_reduce_result(const VjWorkflowRuntime* runtime,
                                              VjWorkflowOperationId operation_id,
                                              VjWorkflowArgumentSpec* out_result);
// Returns the owned result of a completed EVALUATE operation. String and JSON
// storage remains valid until the runtime is destroyed.
VJ_API bool vj_workflow_runtime_operation_result(const VjWorkflowRuntime* runtime,
                                                  VjWorkflowOperationId operation_id,
                                                  VjWorkflowArgumentSpec* out_result);
VJ_API bool vj_workflow_runtime_failed_race(const VjWorkflowRuntime* runtime,
                                             VjWorkflowOperationId operation_id,
                                             uint32_t* out_child_index);
VJ_API bool vj_workflow_runtime_pending_suspension(const VjWorkflowRuntime* runtime,
                                                    VjWorkflowPendingSuspension* suspension);
VJ_API size_t vj_workflow_runtime_pending_suspension_count(const VjWorkflowRuntime* runtime);
VJ_API bool vj_workflow_runtime_pending_suspension_at(const VjWorkflowRuntime* runtime, size_t index,
                                                       VjWorkflowPendingSuspension* suspension);
VJ_API bool vj_workflow_runtime_resume(VjWorkflowRuntime* runtime,
                                        VjWorkflowOperationId operation_id);
VJ_API bool vj_workflow_runtime_resume_suspension(VjWorkflowRuntime* runtime,
                                                   uint64_t suspension_id);
VJ_API bool vj_workflow_runtime_resume_retry(VjWorkflowRuntime* runtime,
                                             VjWorkflowOperationId operation_id);
// All allocated Workflow snapshot APIs below return one caller-owned
// snapshot, and their matching destroy function releases that obligation.
VJ_API VjWorkflowTrySnapshot* vj_workflow_runtime_snapshot_try_suspension(
    const VjWorkflowRuntime* runtime);
VJ_API void vj_workflow_try_snapshot_destroy(VjWorkflowTrySnapshot* snapshot);
VJ_API VjWorkflowRuntime* vj_workflow_runtime_restore_try_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowTrySnapshot* snapshot);
VJ_API size_t vj_workflow_try_snapshot_serialized_size(
    const VjWorkflowTrySnapshot* snapshot);
// Serialization borrows only the caller-provided output buffer and does not
// retain it. Restore borrows the snapshot and does not consume or destroy it.
VJ_API bool vj_workflow_try_snapshot_serialize(
    const VjWorkflowTrySnapshot* snapshot, uint8_t* out_data, size_t out_size);
VJ_API VjWorkflowTrySnapshot* vj_workflow_try_snapshot_deserialize(
    const uint8_t* data, size_t size);
VJ_API VjWorkflowRetrySnapshot* vj_workflow_runtime_snapshot_retry(
    const VjWorkflowRuntime* runtime);
VJ_API void vj_workflow_retry_snapshot_destroy(VjWorkflowRetrySnapshot* snapshot);
VJ_API VjWorkflowRuntime* vj_workflow_runtime_restore_retry(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowRetrySnapshot* snapshot);
VJ_API size_t vj_workflow_retry_snapshot_serialized_size(const VjWorkflowRetrySnapshot* snapshot);
VJ_API bool vj_workflow_retry_snapshot_serialize(
    const VjWorkflowRetrySnapshot* snapshot, uint8_t* out_data, size_t out_size);
VJ_API VjWorkflowRetrySnapshot* vj_workflow_retry_snapshot_deserialize(
    const uint8_t* data, size_t size);
VJ_API bool vj_workflow_retry_snapshot_state(
    const VjWorkflowRetrySnapshot* snapshot, VjWorkflowRetrySnapshotState* out_state);
VJ_API bool vj_workflow_runtime_expire_timeout(VjWorkflowRuntime* runtime,
                                                VjWorkflowOperationId operation_id);
VJ_API bool vj_workflow_runtime_cancel(VjWorkflowRuntime* runtime);
VJ_API bool vj_workflow_runtime_snapshot_root_suspension(
    const VjWorkflowRuntime* runtime, VjWorkflowRuntimeSnapshot* out_snapshot);
VJ_API VjWorkflowRuntime* vj_workflow_runtime_restore_root_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowRuntimeSnapshot* snapshot);

// Captures a root suspension inside a selected choose arm. The independent
// snapshot owns the complete root frame stack and selected-arm decisions so
// restore resumes the chosen arm without evaluating the decision again.
VJ_API VjWorkflowChoiceSnapshot* vj_workflow_runtime_snapshot_choice_suspension(
    const VjWorkflowRuntime* runtime);
VJ_API void vj_workflow_choice_snapshot_destroy(VjWorkflowChoiceSnapshot* snapshot);
VJ_API VjWorkflowRuntime* vj_workflow_runtime_restore_choice_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowChoiceSnapshot* snapshot);
VJ_API size_t vj_workflow_choice_snapshot_serialized_size(
    const VjWorkflowChoiceSnapshot* snapshot);
VJ_API bool vj_workflow_choice_snapshot_serialize(
    const VjWorkflowChoiceSnapshot* snapshot, uint8_t* out_data, size_t out_size);
VJ_API VjWorkflowChoiceSnapshot* vj_workflow_choice_snapshot_deserialize(
    const uint8_t* data, size_t size);

// Captures a root suspension after a bounded first-success race has selected
// and cancelled its loser branches. Restore preserves the winner decision.
VJ_API VjWorkflowRaceSnapshot* vj_workflow_runtime_snapshot_race_suspension(
    const VjWorkflowRuntime* runtime);
VJ_API void vj_workflow_race_snapshot_destroy(VjWorkflowRaceSnapshot* snapshot);
VJ_API VjWorkflowRuntime* vj_workflow_runtime_restore_race_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowRaceSnapshot* snapshot);
VJ_API size_t vj_workflow_race_snapshot_serialized_size(
    const VjWorkflowRaceSnapshot* snapshot);
VJ_API bool vj_workflow_race_snapshot_serialize(
    const VjWorkflowRaceSnapshot* snapshot, uint8_t* out_data, size_t out_size);
VJ_API VjWorkflowRaceSnapshot* vj_workflow_race_snapshot_deserialize(
    const uint8_t* data, size_t size);

VJ_API VjWorkflowMapReduceSnapshot* vj_workflow_runtime_snapshot_map_reduce_suspension(
    const VjWorkflowRuntime* runtime);
// Requests a safe checkpoint at the next completed MAP batch. The runtime
// remains running until that batch finishes, then enters SUSPENDED so the
// map/reduce snapshot can be captured without interrupting an Activity call.
VJ_API bool vj_workflow_runtime_request_map_checkpoint(VjWorkflowRuntime* runtime);
VJ_API void vj_workflow_map_reduce_snapshot_destroy(
    VjWorkflowMapReduceSnapshot* snapshot);
VJ_API VjWorkflowRuntime* vj_workflow_runtime_restore_map_reduce_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowMapReduceSnapshot* snapshot);
VJ_API size_t vj_workflow_map_reduce_snapshot_serialized_size(
    const VjWorkflowMapReduceSnapshot* snapshot);
VJ_API bool vj_workflow_map_reduce_snapshot_serialize(
    const VjWorkflowMapReduceSnapshot* snapshot, uint8_t* out_data, size_t out_size);
VJ_API VjWorkflowMapReduceSnapshot* vj_workflow_map_reduce_snapshot_deserialize(
    const uint8_t* data, size_t size);

// Captures one root suspension together with the sequential compensation stack
// registered before that suspension. This is intentionally separate from the
// fixed-size root snapshot ABI.
VJ_API VjWorkflowCompensationSnapshot* vj_workflow_runtime_snapshot_compensation(
    const VjWorkflowRuntime* runtime);
VJ_API void vj_workflow_compensation_snapshot_destroy(VjWorkflowCompensationSnapshot* snapshot);
VJ_API VjWorkflowRuntime* vj_workflow_runtime_restore_compensation(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowCompensationSnapshot* snapshot);
VJ_API size_t vj_workflow_compensation_snapshot_serialized_size(
    const VjWorkflowCompensationSnapshot* snapshot);
VJ_API bool vj_workflow_compensation_snapshot_serialize(
    const VjWorkflowCompensationSnapshot* snapshot, uint8_t* out_data, size_t out_size);
VJ_API VjWorkflowCompensationSnapshot* vj_workflow_compensation_snapshot_deserialize(
    const uint8_t* data, size_t size);

// Captures one suspended parallel scope, including all child frame stacks,
// pending suspension ownership, and the parent join position. Timeout and
// forEach ownership are deliberately rejected by this first parallel contract.
VJ_API VjWorkflowParallelSnapshot* vj_workflow_runtime_snapshot_parallel_suspension(
    const VjWorkflowRuntime* runtime);
VJ_API void vj_workflow_parallel_snapshot_destroy(VjWorkflowParallelSnapshot* snapshot);
VJ_API bool vj_workflow_parallel_snapshot_operation_id(
    const VjWorkflowParallelSnapshot* snapshot, VjWorkflowOperationId* out_operation_id);
VJ_API bool vj_workflow_parallel_snapshot_join_mode(
    const VjWorkflowParallelSnapshot* snapshot, VjWorkflowJoinMode* out_join_mode);
VJ_API bool vj_workflow_parallel_snapshot_terminal_state(
    const VjWorkflowParallelSnapshot* snapshot, bool* out_terminal,
    bool* out_success, uint32_t* out_child_index);
VJ_API VjWorkflowRuntime* vj_workflow_runtime_restore_parallel_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowParallelSnapshot* snapshot);
VJ_API size_t vj_workflow_parallel_snapshot_serialized_size(
    const VjWorkflowParallelSnapshot* snapshot);
VJ_API bool vj_workflow_parallel_snapshot_serialize(
    const VjWorkflowParallelSnapshot* snapshot, uint8_t* out_data, size_t out_size);
VJ_API VjWorkflowParallelSnapshot* vj_workflow_parallel_snapshot_deserialize(
    const uint8_t* data, size_t size);

VJ_API VjWorkflowForEachSnapshot* vj_workflow_runtime_snapshot_for_each_suspension(
    const VjWorkflowRuntime* runtime);
VJ_API void vj_workflow_for_each_snapshot_destroy(VjWorkflowForEachSnapshot* snapshot);
VJ_API bool vj_workflow_for_each_snapshot_operation_id(
    const VjWorkflowForEachSnapshot* snapshot, VjWorkflowOperationId* out_operation_id);
VJ_API VjWorkflowRuntime* vj_workflow_runtime_restore_for_each_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowForEachSnapshot* snapshot);
VJ_API size_t vj_workflow_for_each_snapshot_serialized_size(
    const VjWorkflowForEachSnapshot* snapshot);
VJ_API bool vj_workflow_for_each_snapshot_serialize(
    const VjWorkflowForEachSnapshot* snapshot, uint8_t* out_data, size_t out_size);
VJ_API VjWorkflowForEachSnapshot* vj_workflow_for_each_snapshot_deserialize(
    const uint8_t* data, size_t size);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif
