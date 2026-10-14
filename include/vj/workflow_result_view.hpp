#pragma once
/**
 * @file workflow_result_view.hpp
 * @brief C++20 views for workflow compile and VM execution results.
 */

#include "vj/vm_result.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"

#include <cstddef>

namespace vj {

enum class WorkflowRuntimeState : int {
    Created = static_cast<int>(VJ_WORKFLOW_RUNTIME_CREATED),
    Running = static_cast<int>(VJ_WORKFLOW_RUNTIME_RUNNING),
    Suspended = static_cast<int>(VJ_WORKFLOW_RUNTIME_SUSPENDED),
    Cancelled = static_cast<int>(VJ_WORKFLOW_RUNTIME_CANCELLED),
    Succeeded = static_cast<int>(VJ_WORKFLOW_RUNTIME_SUCCEEDED),
    Failed = static_cast<int>(VJ_WORKFLOW_RUNTIME_FAILED),
};

enum class WorkflowCompileState : int {
    Ok = VJ_WORKFLOW_COMPILE_OK,
    InvalidArgument = VJ_WORKFLOW_COMPILE_INVALID_ARGUMENT,
    FunctionNotFound = VJ_WORKFLOW_COMPILE_FUNCTION_NOT_FOUND,
    InvalidFunctionBody = VJ_WORKFLOW_COMPILE_INVALID_FUNCTION_BODY,
    UnsupportedStatement = VJ_WORKFLOW_COMPILE_UNSUPPORTED_STATEMENT,
    UnsupportedOperation = VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
    InvalidOperationArguments = VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
    InvalidCompensation = VJ_WORKFLOW_COMPILE_INVALID_COMPENSATION,
    UnpublishedDurableOperation = VJ_WORKFLOW_COMPILE_UNPUBLISHED_DURABLE_OPERATION,
    ConditionMustBeBranch = VJ_WORKFLOW_COMPILE_CONDITION_MUST_BE_BRANCH,
    IrError = VJ_WORKFLOW_COMPILE_IR_ERROR,
};

class WorkflowCompileResultView {
   public:
    explicit WorkflowCompileResultView(const VjWorkflowCompileResult* result) noexcept
        : result_(result) {}

    [[nodiscard]] WorkflowCompileState state() const noexcept {
        return result_ ? static_cast<WorkflowCompileState>(result_->error)
                       : WorkflowCompileState::InvalidArgument;
    }
    [[nodiscard]] bool succeeded() const noexcept {
        return result_ && result_->error == VJ_WORKFLOW_COMPILE_OK;
    }
    [[nodiscard]] bool has_ir_error() const noexcept {
        return result_ && result_->ir_error != VJ_WORKFLOW_IR_OK;
    }
    [[nodiscard]] size_t statement_index() const noexcept {
        return result_ ? result_->statement_index : 0;
    }
    [[nodiscard]] const VjWorkflowCompileResult* raw() const noexcept { return result_; }

   private:
    const VjWorkflowCompileResult* result_;
};

class WorkflowVmExecutionResultView {
   public:
    explicit WorkflowVmExecutionResultView(const VjWorkflowVmExecutionResult& result) noexcept
        : result_(result) {}

    [[nodiscard]] WorkflowRuntimeState workflow_state() const noexcept {
        return static_cast<WorkflowRuntimeState>(result_.workflow_status);
    }
    [[nodiscard]] VmResultView vm_result() const noexcept {
        return VmResultView(result_.vm_result);
    }
    [[nodiscard]] bool succeeded() const noexcept {
        return result_.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED;
    }
    [[nodiscard]] VjWorkflowOperationId failed_operation_id() const noexcept {
        return result_.failed_operation_id;
    }
    [[nodiscard]] const VjWorkflowVmExecutionResult& raw() const noexcept { return result_; }

   private:
    const VjWorkflowVmExecutionResult& result_;
};

}  // namespace vj
