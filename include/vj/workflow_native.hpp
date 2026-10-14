#ifndef VJ_WORKFLOW_NATIVE_HPP
#define VJ_WORKFLOW_NATIVE_HPP

#include "vj/workflow_runtime.hpp"

#include <stddef.h>
#include <stdint.h>

#define VJ_WORKFLOW_NATIVE_ABI_VERSION 41u

// Native static task functions may be zero-argument void functions or use the
// explicit input-aware callback below. Literal Activity Inputs are carried by
// Workflow IR v4 and must never be silently discarded.
using VjWorkflowNativeTask = void(void);
using VjWorkflowNativeTaskWithInputs = void(const VjWorkflowArgumentSpec* arguments,
                                            size_t argument_count);
using VjWorkflowNativeTaskWithResult = bool(const VjWorkflowArgumentSpec* arguments,
                                            size_t argument_count,
                                            VjWorkflowArgumentSpec* out_result);
using VjWorkflowNativeReducer = bool(const VjWorkflowArgumentSpec* values, size_t value_count,
                                     VjWorkflowArgumentSpec* out_result);
using VjWorkflowNativeCondition = bool(void);

struct VjWorkflowNativeOperation {
    VjWorkflowOperationId id;
    VjWorkflowOperationKind kind;
    const char* binding;
    size_t binding_length;
    VjWorkflowNativeTask* task;
    VjWorkflowNativeCondition* condition;
    uint64_t numeric_value;
    VjWorkflowNativeTaskWithInputs* task_with_inputs;
    const VjWorkflowArgumentSpec* arguments;
    size_t argument_count;
    VjWorkflowNativeTaskWithResult* task_with_result;
    uint64_t retry_backoff_ms;
    VjWorkflowRetryBackoffKind retry_backoff_kind;
};

struct VjWorkflowNativeBlock {
    VjWorkflowBlockId id;
    const VjWorkflowOperationId* operation_ids;
    size_t operation_count;
};

struct VjWorkflowNativeChildBlock {
    VjWorkflowOperationId operation_id;
    VjWorkflowChildBlockRole role;
    VjWorkflowBlockId block_id;
    const char* catch_type_name;
    size_t catch_type_name_length;
};

// A generated arm table for one exclusive CHOOSE operation. Conditions are
// per-arm rather than per-operation so ordered choice cannot be collapsed into
// an IF callback.
struct VjWorkflowNativeChoiceArm {
    VjWorkflowOperationId operation_id;
    uint32_t arm_index;
    bool is_else;
    const char* binding;
    size_t binding_length;
    VjWorkflowBlockId block_id;
    VjWorkflowNativeCondition* condition;
    VjWorkflowOperationId condition_operation_id;
};

// MAP keeps the source collection binding in its native operation. The result
// binding remains distinct metadata, matching the Workflow IR side-table.
struct VjWorkflowNativeMapSpec {
    VjWorkflowOperationId operation_id;
    const char* result_binding;
    size_t result_binding_length;
};

struct VjWorkflowNativeReduceSpec {
    VjWorkflowOperationId operation_id;
    const char* reducer_binding;
    size_t reducer_binding_length;
    const char* result_binding;
    size_t result_binding_length;
    VjWorkflowNativeReducer* reducer;
};

struct VjWorkflowNativeActivitySpec {
    VjWorkflowOperationId operation_id;
    const char* effect;
    size_t effect_length;
    const char* result_type_name;
    size_t result_type_name_length;
    const char* const* parameter_type_names;
    const size_t* parameter_type_name_lengths;
    size_t parameter_count;
    bool host_bound;
    const char* canonical_result_type_name;
    size_t canonical_result_type_name_length;
    const char* const* canonical_parameter_type_names;
    const size_t* canonical_parameter_type_name_lengths;
};

struct VjWorkflowNativeProgram {
    uint32_t abi_version;
    const VjWorkflowNativeOperation* operations;
    size_t operation_count;
    const VjWorkflowNativeBlock* blocks;
    size_t block_count;
    const VjWorkflowNativeChildBlock* child_blocks;
    size_t child_block_count;
    VjWorkflowBlockId root_block_id;
    const VjWorkflowNativeChoiceArm* choice_arms;
    size_t choice_arm_count;
    const VjWorkflowNativeMapSpec* map_specs;
    size_t map_spec_count;
    const VjWorkflowNativeReduceSpec* reduce_specs;
    size_t reduce_spec_count;
    const VjWorkflowNativeActivitySpec* activity_specs;
    size_t activity_spec_count;
    const VjWorkflowSchemaSpec* schemas;
    size_t schema_count;
};

struct VjWorkflowNativeExecutionOptions {
    const VjWorkflowHostCallbacks* host_callbacks;
};

struct VjWorkflowNativeExecutionResult {
    VjWorkflowRuntimeStatus status;
    VjWorkflowOperationId failed_operation_id;
};

struct VjWorkflowNativeInstance;

#ifdef __cplusplus
extern "C" {
#endif

// Creates an in-memory native Workflow instance. Local task and condition
// dispatch remain derived from the immutable program table. Only Activity
// entries explicitly marked host_bound use the host Activity executor. The
// program and host callback context must outlive the instance.
VJ_API VjWorkflowNativeInstance* vj_workflow_native_instance_create(
    const VjWorkflowNativeProgram* program, uint64_t max_worker_count,
    const VjWorkflowHostCallbacks* host_callbacks);
VJ_API VjWorkflowNativeInstance* vj_workflow_native_instance_create_with_options(
    const VjWorkflowNativeProgram* program, uint64_t max_worker_count,
    const VjWorkflowNativeExecutionOptions* options);
VJ_API void vj_workflow_native_instance_destroy(VjWorkflowNativeInstance* instance);
VJ_API VjWorkflowNativeExecutionResult vj_workflow_native_instance_start(
    VjWorkflowNativeInstance* instance);
VJ_API VjWorkflowNativeExecutionResult vj_workflow_native_instance_resume_suspension(
    VjWorkflowNativeInstance* instance, uint64_t suspension_id);
// Expires an active timeout through the same runtime state machine used by
// the structured runtime. The returned result exposes the resulting terminal
// state to a long-lived native host.
VJ_API VjWorkflowNativeExecutionResult vj_workflow_native_instance_expire_timeout(
    VjWorkflowNativeInstance* instance, VjWorkflowOperationId operation_id);
VJ_API VjWorkflowNativeExecutionResult vj_workflow_native_instance_resume_retry(
    VjWorkflowNativeInstance* instance, VjWorkflowOperationId operation_id);
VJ_API VjWorkflowNativeExecutionResult vj_workflow_native_instance_cancel(
    VjWorkflowNativeInstance* instance);
VJ_API VjWorkflowRetrySnapshot* vj_workflow_native_instance_snapshot_retry(
    const VjWorkflowNativeInstance* instance);
VJ_API bool vj_workflow_native_instance_restore_retry(
    VjWorkflowNativeInstance* instance, const VjWorkflowRetrySnapshot* snapshot);
VJ_API VjWorkflowTrySnapshot* vj_workflow_native_instance_snapshot_try(
    const VjWorkflowNativeInstance* instance);
VJ_API bool vj_workflow_native_instance_restore_try(
    VjWorkflowNativeInstance* instance, const VjWorkflowTrySnapshot* snapshot);
VJ_API VjWorkflowParallelSnapshot* vj_workflow_native_instance_snapshot_parallel(
    const VjWorkflowNativeInstance* instance);
VJ_API bool vj_workflow_native_instance_restore_parallel(
    VjWorkflowNativeInstance* instance, const VjWorkflowParallelSnapshot* snapshot);
VJ_API VjWorkflowForEachSnapshot* vj_workflow_native_instance_snapshot_for_each(
    const VjWorkflowNativeInstance* instance);
VJ_API bool vj_workflow_native_instance_restore_for_each(
    VjWorkflowNativeInstance* instance, const VjWorkflowForEachSnapshot* snapshot);
VJ_API VjWorkflowMapReduceSnapshot* vj_workflow_native_instance_snapshot_map_reduce(
    const VjWorkflowNativeInstance* instance);
VJ_API bool vj_workflow_native_instance_request_map_checkpoint(
    VjWorkflowNativeInstance* instance);
VJ_API bool vj_workflow_native_instance_restore_map_reduce(
    VjWorkflowNativeInstance* instance, const VjWorkflowMapReduceSnapshot* snapshot);
VJ_API VjWorkflowChoiceSnapshot* vj_workflow_native_instance_snapshot_choice(
    const VjWorkflowNativeInstance* instance);
VJ_API bool vj_workflow_native_instance_restore_choice(
    VjWorkflowNativeInstance* instance, const VjWorkflowChoiceSnapshot* snapshot);
VJ_API VjWorkflowRaceSnapshot* vj_workflow_native_instance_snapshot_race(
    const VjWorkflowNativeInstance* instance);
VJ_API bool vj_workflow_native_instance_restore_race(
    VjWorkflowNativeInstance* instance, const VjWorkflowRaceSnapshot* snapshot);
// Captures and restores one suspended native workflow together with its
// sequential compensation stack. The snapshot is opaque and may be persisted
// through the public workflow state-store compensation APIs.
VJ_API VjWorkflowCompensationSnapshot* vj_workflow_native_instance_snapshot_compensation(
    const VjWorkflowNativeInstance* instance);
VJ_API bool vj_workflow_native_instance_restore_compensation(
    VjWorkflowNativeInstance* instance, const VjWorkflowCompensationSnapshot* snapshot);
VJ_API bool vj_workflow_native_instance_pending_suspension(
    const VjWorkflowNativeInstance* instance, VjWorkflowPendingSuspension* out_suspension);
VJ_API size_t vj_workflow_native_instance_map_result_count(
    const VjWorkflowNativeInstance* instance, VjWorkflowOperationId operation_id);
VJ_API bool vj_workflow_native_instance_map_result_at(
    const VjWorkflowNativeInstance* instance, VjWorkflowOperationId operation_id, size_t index,
    VjWorkflowArgumentSpec* out_result);
VJ_API bool vj_workflow_native_instance_reduce_result(
    const VjWorkflowNativeInstance* instance, VjWorkflowOperationId operation_id,
    VjWorkflowArgumentSpec* out_result);

// Executes an immutable static workflow table through the same structured
// Workflow Runtime ABI used by the VM adapter. The caller owns all operation
// memory and task code for the duration of this call.
VJ_API VjWorkflowNativeExecutionResult vj_workflow_native_execute(
    const VjWorkflowNativeProgram* program, uint64_t max_worker_count);
VJ_API VjWorkflowNativeExecutionResult vj_workflow_native_execute_with_options(
    const VjWorkflowNativeProgram* program, uint64_t max_worker_count,
    const VjWorkflowNativeExecutionOptions* options);

// ABI-stable scalar form for generated LLVM entry thunks. Returns the
// VjWorkflowRuntimeStatus value and writes the failed operation when provided.
VJ_API int32_t vj_workflow_native_execute_status(const VjWorkflowNativeProgram* program,
                                                 uint64_t max_worker_count,
                                                 VjWorkflowOperationId* out_failed_operation_id);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif
