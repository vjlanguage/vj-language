#ifndef VJ_WORKFLOW_VM_HPP
#define VJ_WORKFLOW_VM_HPP

#include "vj/vm.hpp"
#include "vj/workflow_runtime.hpp"

struct VjWorkflowVmExecutionResult {
    VjWorkflowRuntimeStatus workflow_status;
    VjResult vm_result;
    VjWorkflowOperationId failed_operation_id;
};

struct VjWorkflowVmInstance;

#ifdef __cplusplus
extern "C" {
#endif

// Creates an in-memory VM Workflow instance. When host callbacks are null,
// suspension operations remain fail-closed as they do in one-shot execution.
VJ_API VjWorkflowVmInstance* vj_workflow_vm_instance_create(
    VjVM* vm, const VjWorkflowIr* workflow, uint64_t max_worker_count,
    const VjWorkflowHostCallbacks* host_callbacks);
VJ_API void vj_workflow_vm_instance_destroy(VjWorkflowVmInstance* instance);
VJ_API VjWorkflowVmExecutionResult vj_workflow_vm_instance_start(
    VjWorkflowVmInstance* instance);
VJ_API VjWorkflowVmExecutionResult vj_workflow_vm_instance_resume_suspension(
    VjWorkflowVmInstance* instance, uint64_t suspension_id);
// Expires an active timeout through the same runtime state machine used by
// the structured runtime. The returned result exposes the resulting terminal
// state to a long-lived VM host.
VJ_API VjWorkflowVmExecutionResult vj_workflow_vm_instance_expire_timeout(
    VjWorkflowVmInstance* instance, VjWorkflowOperationId operation_id);
VJ_API VjWorkflowVmExecutionResult vj_workflow_vm_instance_resume_retry(
    VjWorkflowVmInstance* instance, VjWorkflowOperationId operation_id);
VJ_API VjWorkflowVmExecutionResult vj_workflow_vm_instance_cancel(
    VjWorkflowVmInstance* instance);
VJ_API VjWorkflowRetrySnapshot* vj_workflow_vm_instance_snapshot_retry(
    const VjWorkflowVmInstance* instance);
VJ_API bool vj_workflow_vm_instance_restore_retry(
    VjWorkflowVmInstance* instance, const VjWorkflowRetrySnapshot* snapshot);
VJ_API VjWorkflowTrySnapshot* vj_workflow_vm_instance_snapshot_try(
    const VjWorkflowVmInstance* instance);
VJ_API bool vj_workflow_vm_instance_restore_try(
    VjWorkflowVmInstance* instance, const VjWorkflowTrySnapshot* snapshot);
VJ_API VjWorkflowParallelSnapshot* vj_workflow_vm_instance_snapshot_parallel(
    const VjWorkflowVmInstance* instance);
VJ_API bool vj_workflow_vm_instance_restore_parallel(
    VjWorkflowVmInstance* instance, const VjWorkflowParallelSnapshot* snapshot);
VJ_API VjWorkflowForEachSnapshot* vj_workflow_vm_instance_snapshot_for_each(
    const VjWorkflowVmInstance* instance);
VJ_API bool vj_workflow_vm_instance_restore_for_each(
    VjWorkflowVmInstance* instance, const VjWorkflowForEachSnapshot* snapshot);
VJ_API VjWorkflowMapReduceSnapshot* vj_workflow_vm_instance_snapshot_map_reduce(
    const VjWorkflowVmInstance* instance);
VJ_API bool vj_workflow_vm_instance_request_map_checkpoint(VjWorkflowVmInstance* instance);
VJ_API bool vj_workflow_vm_instance_restore_map_reduce(
    VjWorkflowVmInstance* instance, const VjWorkflowMapReduceSnapshot* snapshot);
// Captures and restores one suspended VM workflow together with its sequential
// compensation stack. The snapshot is opaque and may be persisted through the
// public workflow state-store compensation APIs.
VJ_API VjWorkflowCompensationSnapshot* vj_workflow_vm_instance_snapshot_compensation(
    const VjWorkflowVmInstance* instance);
VJ_API bool vj_workflow_vm_instance_restore_compensation(
    VjWorkflowVmInstance* instance, const VjWorkflowCompensationSnapshot* snapshot);
VJ_API bool vj_workflow_vm_instance_pending_suspension(
    const VjWorkflowVmInstance* instance, VjWorkflowPendingSuspension* out_suspension);
VJ_API size_t vj_workflow_vm_instance_map_result_count(
    const VjWorkflowVmInstance* instance, VjWorkflowOperationId operation_id);
VJ_API bool vj_workflow_vm_instance_map_result_at(
    const VjWorkflowVmInstance* instance, VjWorkflowOperationId operation_id, size_t index,
    VjWorkflowArgumentSpec* out_result);
VJ_API bool vj_workflow_vm_instance_reduce_result(
    const VjWorkflowVmInstance* instance, VjWorkflowOperationId operation_id,
    VjWorkflowArgumentSpec* out_result);

// Runs Workflow IR through the VJ VM task-call boundary. A TASK binding is an
// exact VJ callable name and its versioned literal arguments are materialized
// as VjValue values before dispatch. Scheduling remains owned by
// VjWorkflowRuntime; this adapter only bridges effects through vj_vm_call.
// One VjVM is a single execution lane because its stack and heap are mutable;
// parallel Workflow IR retains fork/join semantics here but executes its VJ
// calls one at a time. Native and worker executors provide isolated parallel
// task execution.
VJ_API VjWorkflowVmExecutionResult vj_workflow_vm_execute(
    VjVM* vm, const VjWorkflowIr* workflow, uint64_t max_worker_count);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif
