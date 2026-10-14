#pragma once
/**
 * @file workflow_vm_view.hpp
 * @brief C++20 ownership guard for the Workflow VM instance ABI.
 */

#include "vj/workflow_runtime_view.hpp"
#include "vj/workflow_vm.hpp"

namespace vj {

class WorkflowVmInstanceGuard {
   public:
    explicit WorkflowVmInstanceGuard(VjWorkflowVmInstance* instance = nullptr) noexcept
        : instance_(instance) {}
    ~WorkflowVmInstanceGuard() noexcept { reset(); }

    WorkflowVmInstanceGuard(const WorkflowVmInstanceGuard&) = delete;
    WorkflowVmInstanceGuard& operator=(const WorkflowVmInstanceGuard&) = delete;
    WorkflowVmInstanceGuard(WorkflowVmInstanceGuard&& other) noexcept
        : instance_(other.release()) {}
    WorkflowVmInstanceGuard& operator=(WorkflowVmInstanceGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return instance_ != nullptr; }
    [[nodiscard]] VjWorkflowVmInstance* raw() const noexcept { return instance_; }
    [[nodiscard]] VjWorkflowVmInstance* release() noexcept {
        VjWorkflowVmInstance* result = instance_;
        instance_ = nullptr;
        return result;
    }
    void reset(VjWorkflowVmInstance* instance = nullptr) noexcept {
        if (instance_) vj_workflow_vm_instance_destroy(instance_);
        instance_ = instance;
    }

   private:
    VjWorkflowVmInstance* instance_;
};

static_assert(!std::is_copy_constructible_v<WorkflowVmInstanceGuard>);
static_assert(std::is_move_constructible_v<WorkflowVmInstanceGuard>);

}  // namespace vj
