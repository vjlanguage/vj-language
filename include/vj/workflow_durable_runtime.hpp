#ifndef VJ_WORKFLOW_DURABLE_RUNTIME_HPP
#define VJ_WORKFLOW_DURABLE_RUNTIME_HPP

#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

enum VjWorkflowDurableTimerDispatchResult {
    VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER = 0,
    VJ_WORKFLOW_DURABLE_TIMER_DELIVERED,
    VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE,
};

enum VjWorkflowDurableReplayResult {
    VJ_WORKFLOW_DURABLE_REPLAY_NO_SNAPSHOT = 0,
    VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED,
    VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE,
};

enum VjWorkflowDurableEventDispatchResult {
    VJ_WORKFLOW_DURABLE_EVENT_NO_MATCH = 0,
    VJ_WORKFLOW_DURABLE_EVENT_DELIVERED,
    VJ_WORKFLOW_DURABLE_EVENT_RETRYABLE_FAILURE,
};

// Loads one persisted root suspension, invokes normal runtime cancellation
// (including host suspension hooks), and atomically removes its snapshot and
// timer state while recording CANCELLED.
VJ_API VjWorkflowDurableReplayResult vj_workflow_durable_cancel_instance(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks);

// Claims one persisted first-success race snapshot under a bounded lease,
// restores its owned root suspension exactly once at the state-store
// generation boundary, and removes the completed snapshot. A resumed workflow
// that suspends again is re-persisted under the next generation; a failed
// reschedule leaves the claim for expiry/retry.
VJ_API VjWorkflowDurableReplayResult vj_workflow_durable_resume_race_instance(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks);
// Claims one persisted bounded choice snapshot under a bounded lease, restores
// its owned root suspension exactly once at the state-store generation
// boundary, and removes the completed snapshot. A resumed workflow that
// suspends again is re-persisted under the next generation; a failed
// reschedule leaves the claim for expiry/retry.
VJ_API VjWorkflowDurableReplayResult vj_workflow_durable_resume_choice_instance(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks);

// Claims and delivers one due timer for a root-level durable suspension. A
// source-bound timer must match both operation and suspension identity before
// restore; WAIT, DELAY, TIMER, and AWAIT_EVENT suspensions are supported. A
// resumed workflow that suspends again fails closed and keeps its timer claim
// for retry.
VJ_API VjWorkflowDurableTimerDispatchResult vj_workflow_durable_dispatch_due_timer(
    VjWorkflowStateStore* store, uint64_t now_unix_ms, uint64_t lease_duration_ms,
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks);
VJ_API VjWorkflowDurableTimerDispatchResult vj_workflow_durable_dispatch_due_retry_timer(
    VjWorkflowStateStore* store, uint64_t now_unix_ms, uint64_t lease_duration_ms,
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks);
VJ_API VjWorkflowDurableTimerDispatchResult vj_workflow_durable_dispatch_retry_timer_for_instance(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t now_unix_ms,
    uint64_t lease_duration_ms, const VjWorkflowIr* workflow,
    const VjWorkflowRuntimeCallbacks* callbacks);

// Claims one persisted event matching an exact subscription key, restores the
// matching root suspension, and completes the event claim only after terminal
// runtime progress is durable.
VJ_API VjWorkflowDurableEventDispatchResult vj_workflow_durable_dispatch_event_for_instance(
    VjWorkflowStateStore* store, const char* instance_id, const char* event_key,
    uint64_t now_unix_ms, uint64_t lease_duration_ms, const VjWorkflowIr* workflow,
    const VjWorkflowRuntimeCallbacks* callbacks);

#endif
