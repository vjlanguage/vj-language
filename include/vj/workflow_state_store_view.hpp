#pragma once

/**
 * @file workflow_state_store_view.hpp
 * @brief C++20 ownership guard for workflow state-store handles.
 */

#include "vj/workflow_state_store.hpp"

#include <type_traits>

namespace vj {

/** Move-only owner for a workflow state store opened by the public API. */
class WorkflowStateStoreGuard final {
   public:
    explicit WorkflowStateStoreGuard(VjWorkflowStateStore* store = nullptr) noexcept
        : store_(store) {}
    ~WorkflowStateStoreGuard() noexcept { reset(); }

    WorkflowStateStoreGuard(const WorkflowStateStoreGuard&) = delete;
    WorkflowStateStoreGuard& operator=(const WorkflowStateStoreGuard&) = delete;
    WorkflowStateStoreGuard(WorkflowStateStoreGuard&& other) noexcept : store_(other.release()) {}
    WorkflowStateStoreGuard& operator=(WorkflowStateStoreGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] VjWorkflowStateStore* raw() const noexcept { return store_; }
    [[nodiscard]] VjWorkflowStateStore* release() noexcept {
        VjWorkflowStateStore* result = store_;
        store_ = nullptr;
        return result;
    }
    void reset(VjWorkflowStateStore* store = nullptr) noexcept {
        if (store_) vj_workflow_state_store_close(store_);
        store_ = store;
    }

   private:
    VjWorkflowStateStore* store_;
};

/** Move-only owner for a runtime audit binding. */
class WorkflowStateStoreAuditBindingGuard final {
   public:
    explicit WorkflowStateStoreAuditBindingGuard(
        VjWorkflowStateStoreAuditBinding* binding = nullptr) noexcept
        : binding_(binding) {}
    ~WorkflowStateStoreAuditBindingGuard() noexcept { reset(); }

    WorkflowStateStoreAuditBindingGuard(const WorkflowStateStoreAuditBindingGuard&) = delete;
    WorkflowStateStoreAuditBindingGuard& operator=(
        const WorkflowStateStoreAuditBindingGuard&) = delete;
    WorkflowStateStoreAuditBindingGuard(WorkflowStateStoreAuditBindingGuard&& other) noexcept
        : binding_(other.release()) {}
    WorkflowStateStoreAuditBindingGuard& operator=(
        WorkflowStateStoreAuditBindingGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] VjWorkflowStateStoreAuditBinding* raw() const noexcept { return binding_; }
    [[nodiscard]] VjWorkflowStateStoreAuditBinding* release() noexcept {
        VjWorkflowStateStoreAuditBinding* result = binding_;
        binding_ = nullptr;
        return result;
    }
    void reset(VjWorkflowStateStoreAuditBinding* binding = nullptr) noexcept {
        if (binding_) vj_workflow_state_store_destroy_runtime_audit_binding(binding_);
        binding_ = binding;
    }

   private:
    VjWorkflowStateStoreAuditBinding* binding_;
};

static_assert(!std::is_copy_constructible_v<WorkflowStateStoreGuard>);
static_assert(std::is_move_constructible_v<WorkflowStateStoreGuard>);
static_assert(!std::is_copy_constructible_v<WorkflowStateStoreAuditBindingGuard>);
static_assert(std::is_move_constructible_v<WorkflowStateStoreAuditBindingGuard>);

}  // namespace vj
