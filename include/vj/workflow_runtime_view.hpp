#pragma once
/**
 * @file workflow_runtime_view.hpp
 * @brief C++20 ownership guards for Workflow runtime handles and snapshots.
 */

#include "vj/workflow_runtime.hpp"
#include "vj/runtime/ownership.hpp"

#include <type_traits>

namespace vj {

template <typename Handle, void (*Destroy)(Handle*)>
class WorkflowHandleGuard {
   public:
    explicit WorkflowHandleGuard(Handle* handle = nullptr) noexcept : handle_(handle) {}
    ~WorkflowHandleGuard() noexcept { reset(); }

    WorkflowHandleGuard(const WorkflowHandleGuard&) = delete;
    WorkflowHandleGuard& operator=(const WorkflowHandleGuard&) = delete;
    WorkflowHandleGuard(WorkflowHandleGuard&& other) noexcept : handle_(other.release()) {}
    WorkflowHandleGuard& operator=(WorkflowHandleGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return handle_ != nullptr; }
    [[nodiscard]] Handle* raw() const noexcept { return handle_; }
    [[nodiscard]] Handle* release() noexcept {
        Handle* result = handle_;
        handle_ = nullptr;
        return result;
    }
    void reset(Handle* handle = nullptr) noexcept {
        if (handle_) Destroy(handle_);
        handle_ = handle;
    }

   private:
    Handle* handle_;
};

using WorkflowRuntimeGuard =
    WorkflowHandleGuard<VjWorkflowRuntime, &vj_workflow_runtime_destroy>;
using WorkflowTrySnapshotGuard =
    WorkflowHandleGuard<VjWorkflowTrySnapshot, &vj_workflow_try_snapshot_destroy>;
using WorkflowRetrySnapshotGuard =
    WorkflowHandleGuard<VjWorkflowRetrySnapshot, &vj_workflow_retry_snapshot_destroy>;
using WorkflowChoiceSnapshotGuard =
    WorkflowHandleGuard<VjWorkflowChoiceSnapshot, &vj_workflow_choice_snapshot_destroy>;
using WorkflowRaceSnapshotGuard =
    WorkflowHandleGuard<VjWorkflowRaceSnapshot, &vj_workflow_race_snapshot_destroy>;
using WorkflowMapReduceSnapshotGuard =
    WorkflowHandleGuard<VjWorkflowMapReduceSnapshot, &vj_workflow_map_reduce_snapshot_destroy>;
using WorkflowCompensationSnapshotGuard =
    WorkflowHandleGuard<VjWorkflowCompensationSnapshot,
                        &vj_workflow_compensation_snapshot_destroy>;
using WorkflowParallelSnapshotGuard =
    WorkflowHandleGuard<VjWorkflowParallelSnapshot, &vj_workflow_parallel_snapshot_destroy>;
using WorkflowForEachSnapshotGuard =
    WorkflowHandleGuard<VjWorkflowForEachSnapshot, &vj_workflow_for_each_snapshot_destroy>;

static_assert(!std::is_copy_constructible_v<WorkflowRuntimeGuard>);
static_assert(std::is_move_constructible_v<WorkflowRuntimeGuard>);
static_assert(!std::is_copy_constructible_v<WorkflowParallelSnapshotGuard>);
static_assert(runtime::ownership::WorkflowSnapshotOwnership::snapshot ==
              runtime::ownership::HandleTransfer::MoveOnly);
static_assert(runtime::ownership::WorkflowSnapshotOwnership::serialized_buffer ==
              runtime::ownership::HandleTransfer::BorrowedView);
static_assert(runtime::ownership::WorkflowSnapshotOwnership::restore_input ==
              runtime::ownership::HandleTransfer::BorrowedView);
static_assert(runtime::ownership::WorkflowSnapshotOwnership::store_copies_serialized_payload);

}  // namespace vj
