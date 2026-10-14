#ifndef VJ_WORKFLOW_HPP
#define VJ_WORKFLOW_HPP

#include "vj/platform.hpp"

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#define VJ_WORKFLOW_IR_ABI_VERSION 42u
#define VJ_WORKFLOW_INVALID_ID 0u

using VjWorkflowBlockId = uint64_t;
using VjWorkflowOperationId = uint64_t;
struct VjWorkflowIr;

enum VjWorkflowOperationKind {
    VJ_WORKFLOW_OPERATION_INVALID = 0,
    VJ_WORKFLOW_OPERATION_TASK = 1,
    VJ_WORKFLOW_OPERATION_IF,
    VJ_WORKFLOW_OPERATION_FOR_EACH,
    VJ_WORKFLOW_OPERATION_PARALLEL,
    VJ_WORKFLOW_OPERATION_WAIT,
    VJ_WORKFLOW_OPERATION_AWAIT_EVENT,
    VJ_WORKFLOW_OPERATION_TIMEOUT,
    VJ_WORKFLOW_OPERATION_RETRY,
    VJ_WORKFLOW_OPERATION_TRY,
    VJ_WORKFLOW_OPERATION_CANCEL,
    VJ_WORKFLOW_OPERATION_JOIN,
    VJ_WORKFLOW_OPERATION_CHOOSE,
    VJ_WORKFLOW_OPERATION_RACE,
    VJ_WORKFLOW_OPERATION_MAP,
    VJ_WORKFLOW_OPERATION_REDUCE,
    // Delivers one scalar workflow value to the host output sink.
    VJ_WORKFLOW_OPERATION_OUTPUT,
    // Delivers one named scalar workflow value to the host publish sink.
    VJ_WORKFLOW_OPERATION_PUBLISH,
    // Delivers one named scalar workflow value to the host artifact sink.
    VJ_WORKFLOW_OPERATION_ARTIFACT,
    // Evaluates one ordinary VJ function through the compiler-generated VM or
    // native callable path. Its result may feed a later operation in the same
    // block through VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT.
    VJ_WORKFLOW_OPERATION_EVALUATE,
    // Executes a body only after the host claims its idempotency key.
    VJ_WORKFLOW_OPERATION_ONCE,
    VJ_WORKFLOW_OPERATION_DELAY,
    VJ_WORKFLOW_OPERATION_TIMER,
};

enum VjWorkflowJoinMode {
    VJ_WORKFLOW_JOIN_MODE_NONE = 0,
    VJ_WORKFLOW_JOIN_MODE_ALL = 1,
    VJ_WORKFLOW_JOIN_MODE_ANY = 2,
};

enum VjWorkflowRaceMode {
    VJ_WORKFLOW_RACE_MODE_NONE = 0,
    VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS = 1,
};

enum VjWorkflowRetryBackoffKind {
    VJ_WORKFLOW_RETRY_BACKOFF_NONE = 0,
    VJ_WORKFLOW_RETRY_BACKOFF_FIXED = 1,
    VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL = 2,
    VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL_JITTER = 3,
};

enum VjWorkflowChildBlockRole {
    VJ_WORKFLOW_CHILD_INVALID = 0,
    VJ_WORKFLOW_CHILD_THEN = 1,
    VJ_WORKFLOW_CHILD_ELSE,
    VJ_WORKFLOW_CHILD_BODY,
    VJ_WORKFLOW_CHILD_BRANCH,
    VJ_WORKFLOW_CHILD_CATCH,
    VJ_WORKFLOW_CHILD_FINALLY,
    VJ_WORKFLOW_CHILD_TIMEOUT,
    VJ_WORKFLOW_CHILD_COMPENSATION,
};

enum VjWorkflowIrError {
    VJ_WORKFLOW_IR_OK = 0,
    VJ_WORKFLOW_IR_INVALID_ARGUMENT,
    VJ_WORKFLOW_IR_UNSUPPORTED_ABI,
    VJ_WORKFLOW_IR_DUPLICATE_BLOCK_ID,
    VJ_WORKFLOW_IR_DUPLICATE_OPERATION_ID,
    VJ_WORKFLOW_IR_UNKNOWN_BLOCK,
    VJ_WORKFLOW_IR_UNKNOWN_OPERATION,
    VJ_WORKFLOW_IR_ROOT_NOT_SET,
    VJ_WORKFLOW_IR_OPERATION_ALREADY_OWNED,
    VJ_WORKFLOW_IR_INVALID_OPERATION_KIND,
    VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
    VJ_WORKFLOW_IR_UNREACHABLE_BLOCK,
    VJ_WORKFLOW_IR_UNREACHABLE_OPERATION,
    VJ_WORKFLOW_IR_CYCLIC_BLOCK_REFERENCE,
};

struct VjWorkflowSourceLocation {
    uint32_t line;
    uint32_t column;
    uint32_t end_line;
    uint32_t end_column;
};

enum VjWorkflowArgumentKind {
    VJ_WORKFLOW_ARGUMENT_INVALID = 0,
    VJ_WORKFLOW_ARGUMENT_INTEGER,
    VJ_WORKFLOW_ARGUMENT_FLOAT,
    VJ_WORKFLOW_ARGUMENT_BOOLEAN,
    VJ_WORKFLOW_ARGUMENT_STRING,
    // Canonical JSON serialization of a static VJ object/array literal.
    VJ_WORKFLOW_ARGUMENT_JSON,
    VJ_WORKFLOW_ARGUMENT_NULL,
    // The current fan-out iteration item. It is resolved by the host for each
    // execution context; it is never serialized as a placeholder value.
    VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM,
    // A declared workflow input. It is resolved by the host immediately before
    // Activity invocation and is never substituted with a default value.
    VJ_WORKFLOW_ARGUMENT_INPUT,
    // A scalar member read from a declared named-struct workflow input. The
    // runtime resolves the complete input JSON once, then extracts the
    // source-owned member path before Activity type validation.
    VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT,
    // A JSON member read from a declared object workflow input. The path is
    // static source metadata; runtime extracts and canonicalizes the value.
    VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT,
    // The materialized result of an earlier EVALUATE operation in the same
    // Workflow block. integer_value carries the owning operation ID.
    VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT,
    // A scalar member read from an earlier EVALUATE result whose value is a
    // JSON-backed named schema. integer_value carries the owning operation ID.
    VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT,
    // A scalar array element read from an earlier EVALUATE result. integer_value
    // carries the owning operation ID; string_value/input_type_name identify a
    // declared integer workflow input used as the array index; member_path is
    // the static path to the array and member_type_name is its scalar element
    // type. Runtime adapters resolve and bounds-check the index explicitly.
    VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT,
};

enum VjWorkflowDynamicSelectorKind {
    VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER = 1,
    VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY = 2,
};

struct VjWorkflowDynamicSelectorSpec {
    VjWorkflowDynamicSelectorKind kind;
    const char* input_name;
    size_t input_name_length;
    // Static path applied immediately before this selector. Selector order is
    // represented by the descriptor sequence, never by ordinal ABI fields.
    const char* member_path;
    size_t member_path_length;
};

// EVALUATE operations use numeric_value to preserve the concrete scalar
// result category of an explicitly instantiated generic helper. A zero value
// means that the ordinary IR function signature is authoritative.
enum VjWorkflowEvaluateResultKind {
    VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN = 0,
    VJ_WORKFLOW_EVALUATE_RESULT_INTEGER = 1,
    VJ_WORKFLOW_EVALUATE_RESULT_FLOAT = 2,
    VJ_WORKFLOW_EVALUATE_RESULT_BOOLEAN = 3,
    VJ_WORKFLOW_EVALUATE_RESULT_STRING = 4,
    VJ_WORKFLOW_EVALUATE_RESULT_JSON = 5,
    VJ_WORKFLOW_EVALUATE_RESULT_NULL = 6,
};

struct VjWorkflowArgumentSpec {
    VjWorkflowArgumentKind kind;
    int64_t integer_value;
    double float_value;
    bool boolean_value;
    const char* string_value;
    size_t string_length;
    const char* input_type_name;
    size_t input_type_name_length;
    const char* member_path;
    size_t member_path_length;
    // Optional static member path applied after the declared dynamic result
    // indexes. It is separate from member_path so the prefix remains the
    // schema path used before index resolution.
    const char* dynamic_member_suffix_path;
    size_t dynamic_member_suffix_path_length;
    const char* member_type_name;
    size_t member_type_name_length;
    // Generic ordered metadata for dynamic input and result projections. The
    // sequence is the complete source-derived path contract; its length is
    // not represented by a fixed set of ordinal ABI fields.
    const VjWorkflowDynamicSelectorSpec* dynamic_input_selectors;
    size_t dynamic_input_selector_count;
    const VjWorkflowDynamicSelectorSpec* dynamic_result_selectors;
    size_t dynamic_result_selector_count;
    // Source-facing spelling is carried by input_type_name. This canonical
    // identity is used for schema registration and runtime validation.
    const char* canonical_input_type_name;
    size_t canonical_input_type_name_length;
};

struct VjWorkflowOperationSpec {
    VjWorkflowOperationId id;
    VjWorkflowOperationKind kind;
    VjWorkflowSourceLocation source;
    const char* binding;
    size_t binding_length;
    uint64_t numeric_value;
    const VjWorkflowArgumentSpec* arguments;
    size_t argument_count;
    uint64_t retry_backoff_ms;
    VjWorkflowRetryBackoffKind retry_backoff_kind;
};

struct VjWorkflowChildBlock {
    VjWorkflowChildBlockRole role;
    VjWorkflowBlockId block_id;
    // Ordered catch metadata. These fields are meaningful only when role is
    // VJ_WORKFLOW_CHILD_CATCH; a null type is an untyped fallback handler.
    const char* catch_type_name;
    size_t catch_type_name_length;
};

/* An ordered arm of an exclusive choose operation. A non-else arm owns a
 * deterministic decision binding; the optional terminal else arm has no
 * binding. The selected arm index is stable workflow state. */
struct VjWorkflowChoiceArm {
    uint32_t arm_index;
    bool is_else;
    const char* binding;
    size_t binding_length;
    VjWorkflowBlockId block_id;
    // Non-zero for a bounded deterministic boolean EVALUATE result used by
    // this arm. The result is materialized before CHOOSE and is replay-safe.
    VjWorkflowOperationId condition_operation_id;
};

// MAP keeps its source collection in VjWorkflowOperationSpec::binding. This
// separate record preserves the source-visible result binding without
// overloading Activity arguments or changing the general operation shape.
struct VjWorkflowMapSpec {
    const char* result_binding;
    size_t result_binding_length;
};

// REDUCE keeps its input aggregate in VjWorkflowOperationSpec::binding.
// Reducer reference and destination remain typed side-table metadata.
struct VjWorkflowReduceSpec {
    const char* reducer_binding;
    size_t reducer_binding_length;
    const char* result_binding;
    size_t result_binding_length;
};

// Source-declared Activity identity and signature. This metadata is attached
// to TASK operations lowered from VJ Activity expressions. A host-bound
// Activity has no VJ body and is the only TASK kind eligible for host dispatch.
struct VjWorkflowActivitySpec {
    const char* effect;
    size_t effect_length;
    const char* result_type_name;
    size_t result_type_name_length;
    const char* const* parameter_type_names;
    const size_t* parameter_type_name_lengths;
    size_t parameter_count;
    bool host_bound;
    // Source-facing names preserve the spelling visible to the host. Canonical
    // names identify registered schemas used for runtime validation.
    const char* canonical_result_type_name;
    size_t canonical_result_type_name_length;
    const char* const* canonical_parameter_type_names;
    const size_t* canonical_parameter_type_name_lengths;
};

// A source-owned structural schema used by Workflow inputs and host-bound
// Activity signatures. Field order is declaration order and participates in
// artifact identity; runtimes validate JSON objects by field name and type.
struct VjWorkflowSchemaFieldSpec {
    const char* name;
    size_t name_length;
    const char* type_name;
    size_t type_name_length;
};

struct VjWorkflowSchemaSpec {
    const char* name;
    size_t name_length;
    const VjWorkflowSchemaFieldSpec* fields;
    size_t field_count;
};

struct VjWorkflowValidationResult {
    VjWorkflowIrError error;
    VjWorkflowBlockId related_block_id;
    VjWorkflowOperationId related_operation_id;
};

#ifdef __cplusplus
extern "C" {
#endif

VJ_API uint32_t vj_workflow_ir_abi_version(void);
VJ_API VjWorkflowIr* vj_workflow_ir_create(uint32_t abi_version);
VJ_API void vj_workflow_ir_destroy(VjWorkflowIr* workflow);
VJ_API VjWorkflowIrError vj_workflow_ir_add_block(VjWorkflowIr* workflow,
                                                   VjWorkflowBlockId block_id);
VJ_API VjWorkflowIrError vj_workflow_ir_set_root_block(VjWorkflowIr* workflow,
                                                        VjWorkflowBlockId block_id);
VJ_API VjWorkflowIrError vj_workflow_ir_add_operation(VjWorkflowIr* workflow,
                                                       const VjWorkflowOperationSpec* operation);
VJ_API VjWorkflowIrError vj_workflow_ir_append_operation(VjWorkflowIr* workflow,
                                                          VjWorkflowBlockId block_id,
                                                          VjWorkflowOperationId operation_id);
VJ_API VjWorkflowIrError vj_workflow_ir_add_child_block(VjWorkflowIr* workflow,
                                                         VjWorkflowOperationId operation_id,
                                                         VjWorkflowChildBlockRole role,
                                                         VjWorkflowBlockId block_id);
// Assigns the source catch type to the zero-based catch child in insertion
// order. An empty type name denotes an untyped fallback catch.
VJ_API VjWorkflowIrError vj_workflow_ir_set_catch_type(
    VjWorkflowIr* workflow, VjWorkflowOperationId operation_id,
    size_t catch_index, const char* type_name, size_t type_name_length);
VJ_API VjWorkflowIrError vj_workflow_ir_add_choice_arm(VjWorkflowIr* workflow,
                                                        VjWorkflowOperationId operation_id,
                                                        const VjWorkflowChoiceArm* arm);
VJ_API VjWorkflowIrError vj_workflow_ir_set_map_spec(VjWorkflowIr* workflow,
                                                      VjWorkflowOperationId operation_id,
                                                      const VjWorkflowMapSpec* spec);
VJ_API VjWorkflowIrError vj_workflow_ir_get_map_spec(const VjWorkflowIr* workflow,
                                                      VjWorkflowOperationId operation_id,
                                                      VjWorkflowMapSpec* out_spec);
VJ_API VjWorkflowIrError vj_workflow_ir_set_reduce_spec(VjWorkflowIr* workflow,
                                                         VjWorkflowOperationId operation_id,
                                                         const VjWorkflowReduceSpec* spec);
VJ_API VjWorkflowIrError vj_workflow_ir_get_reduce_spec(const VjWorkflowIr* workflow,
                                                         VjWorkflowOperationId operation_id,
                                                         VjWorkflowReduceSpec* out_spec);
VJ_API VjWorkflowIrError vj_workflow_ir_set_activity_spec(
    VjWorkflowIr* workflow, VjWorkflowOperationId operation_id,
    const VjWorkflowActivitySpec* spec);
VJ_API VjWorkflowIrError vj_workflow_ir_get_activity_spec(
    const VjWorkflowIr* workflow, VjWorkflowOperationId operation_id,
    VjWorkflowActivitySpec* out_spec);
VJ_API VjWorkflowIrError vj_workflow_ir_add_schema(
    VjWorkflowIr* workflow, const VjWorkflowSchemaSpec* schema);
VJ_API size_t vj_workflow_ir_schema_count(const VjWorkflowIr* workflow);
VJ_API VjWorkflowIrError vj_workflow_ir_schema_at(
    const VjWorkflowIr* workflow, size_t index, VjWorkflowSchemaSpec* out_schema);
VJ_API VjWorkflowIrError vj_workflow_ir_find_schema(
    const VjWorkflowIr* workflow, const char* name, size_t name_length,
    VjWorkflowSchemaSpec* out_schema);
VJ_API VjWorkflowValidationResult vj_workflow_ir_validate(const VjWorkflowIr* workflow);
VJ_API VjWorkflowBlockId vj_workflow_ir_root_block(const VjWorkflowIr* workflow);
VJ_API size_t vj_workflow_ir_block_operation_count(const VjWorkflowIr* workflow,
                                                    VjWorkflowBlockId block_id);
VJ_API VjWorkflowOperationId vj_workflow_ir_block_operation_at(const VjWorkflowIr* workflow,
                                                                VjWorkflowBlockId block_id,
                                                                size_t index);
VJ_API VjWorkflowIrError vj_workflow_ir_get_operation_spec(const VjWorkflowIr* workflow,
                                                            VjWorkflowOperationId operation_id,
                                                            VjWorkflowOperationSpec* out_spec);
VJ_API size_t vj_workflow_ir_operation_child_count(const VjWorkflowIr* workflow,
                                                    VjWorkflowOperationId operation_id);
VJ_API VjWorkflowIrError vj_workflow_ir_operation_child_at(const VjWorkflowIr* workflow,
                                                            VjWorkflowOperationId operation_id,
                                                            size_t index,
                                                            VjWorkflowChildBlock* out_child);
VJ_API size_t vj_workflow_ir_choice_arm_count(const VjWorkflowIr* workflow,
                                              VjWorkflowOperationId operation_id);
VJ_API VjWorkflowIrError vj_workflow_ir_choice_arm_at(const VjWorkflowIr* workflow,
                                                       VjWorkflowOperationId operation_id,
                                                       size_t index,
                                                       VjWorkflowChoiceArm* out_arm);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif
