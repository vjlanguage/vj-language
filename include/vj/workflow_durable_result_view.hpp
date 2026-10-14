#pragma once
/**
 * @file workflow_durable_result_view.hpp
 * @brief Scoped C++20 views for durable workflow dispatch results.
 */

#include "vj/workflow_durable_runtime.hpp"

namespace vj {

enum class DurableTimerResult : int {
    NoDueTimer = VJ_WORKFLOW_DURABLE_TIMER_NO_DUE_TIMER,
    Delivered = VJ_WORKFLOW_DURABLE_TIMER_DELIVERED,
    RetryableFailure = VJ_WORKFLOW_DURABLE_TIMER_RETRYABLE_FAILURE,
};

enum class DurableReplayResult : int {
    NoSnapshot = VJ_WORKFLOW_DURABLE_REPLAY_NO_SNAPSHOT,
    Delivered = VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED,
    RetryableFailure = VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE,
};

enum class DurableEventResult : int {
    NoMatch = VJ_WORKFLOW_DURABLE_EVENT_NO_MATCH,
    Delivered = VJ_WORKFLOW_DURABLE_EVENT_DELIVERED,
    RetryableFailure = VJ_WORKFLOW_DURABLE_EVENT_RETRYABLE_FAILURE,
};

[[nodiscard]] constexpr DurableTimerResult durable_timer_result(
    VjWorkflowDurableTimerDispatchResult result) noexcept {
    return static_cast<DurableTimerResult>(result);
}

[[nodiscard]] constexpr DurableReplayResult durable_replay_result(
    VjWorkflowDurableReplayResult result) noexcept {
    return static_cast<DurableReplayResult>(result);
}

[[nodiscard]] constexpr DurableEventResult durable_event_result(
    VjWorkflowDurableEventDispatchResult result) noexcept {
    return static_cast<DurableEventResult>(result);
}

}  // namespace vj
