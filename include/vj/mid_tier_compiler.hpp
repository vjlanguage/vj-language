#pragma once

#include "vj/runtime_feedback.hpp"

#include <cstddef>
#include <cstdint>

struct BCModule;
struct VjBaselineFrame;
struct VjObj;
struct VjMidTierCode;
struct VjRuntimeFunctionFeedback;
struct VjMidTierGraph;

using VjMidTierRootVisitor = void (*)(VjObj* object);

struct VjMidTierGraphProfile {
    std::size_t block_count = 0;
    // Live executable SSA nodes. Dead tombstones remain addressable through
    // vj_mid_tier_graph_node() for recovery/remapping but are not optimized
    // region work.
    std::size_t node_count = 0;
    std::size_t known_call_count = 0;
    std::size_t generic_call_count = 0;
    std::size_t direct_call_count = 0;
    std::size_t dynamic_boundary_count = 0;
    std::size_t shape_guard_count = 0;
    std::size_t call_target_guard_count = 0;
    std::size_t field_offset_operation_count = 0;
    std::size_t db_field_read_operation_count = 0;
    std::size_t request_body_length_operation_count = 0;
    std::size_t http_frame_i64_field_operation_count = 0;
    std::size_t http_frame_value_field_operation_count = 0;
    std::size_t response_headers_sent_operation_count = 0;
    std::size_t response_head_request_operation_count = 0;
    std::size_t json_static_object_i64_operation_count = 0;
    std::size_t json_static_object_string_operation_count = 0;
    std::size_t json_static_object_new_init_operation_count = 0;
    std::size_t typed_field_load_operation_count = 0;
    // Field loads removed by a proven typed-object/branched-result
    // projection. These are stronger than an executable field-load opcode
    // and must count as retained specialization during tier replacement.
    std::size_t scalar_replaced_field_load_count = 0;
    std::size_t boxed_value_count = 0;
    std::size_t aggregate_operation_count = 0;
    std::size_t array_length_operation_count = 0;
    // The largest bounded multi-block inline region admitted into this graph.
    // Zero means that no branched callee was spliced.
    std::size_t max_multi_block_inline_cost = 0;
};

enum VjMidTierBuildResult : std::uint8_t {
    VJ_MID_TIER_BUILD_OK = 0,
    VJ_MID_TIER_BUILD_INVALID_ARGUMENT,
    VJ_MID_TIER_BUILD_INVALID_BYTECODE,
    VJ_MID_TIER_BUILD_UNSUPPORTED_BYTECODE,
    VJ_MID_TIER_BUILD_OUT_OF_MEMORY,
};

enum VjMidTierRepresentation : std::uint8_t {
    VJ_MID_TIER_REP_TAGGED = 0,
    VJ_MID_TIER_REP_INT64,
    VJ_MID_TIER_REP_FLOAT64,
    VJ_MID_TIER_REP_BOOLEAN,
    VJ_MID_TIER_REP_OBJECT,
};

enum VjMidTierNodeOpcode : std::uint8_t {
    VJ_MID_TIER_PARAMETER = 0,
    VJ_MID_TIER_NULL_CONSTANT,
    VJ_MID_TIER_BOOLEAN_CONSTANT,
    VJ_MID_TIER_INT64_CONSTANT,
    VJ_MID_TIER_CHECK_INT64,
    VJ_MID_TIER_INT64_ADD,
    VJ_MID_TIER_INT64_SUB,
    VJ_MID_TIER_INT64_MUL,
    VJ_MID_TIER_INT64_MOD,
    VJ_MID_TIER_INT64_DIV,
    VJ_MID_TIER_INT64_NEG,
    VJ_MID_TIER_INT64_COMPARE,
    VJ_MID_TIER_GENERIC_COMPARE,
    VJ_MID_TIER_TYPE_IS,
    VJ_MID_TIER_LOGICAL_NOT,
    VJ_MID_TIER_TAGGED_ADD,
    VJ_MID_TIER_CHECK_OBJECT_SHAPE,
    VJ_MID_TIER_LOAD_FIELD,
    VJ_MID_TIER_STORE_FIELD,
    VJ_MID_TIER_GENERIC_LOAD_FIELD,
    VJ_MID_TIER_GENERIC_STORE_FIELD,
    VJ_MID_TIER_CHECK_CALL_TARGET,
    VJ_MID_TIER_CHECK_CALL_ARGUMENTS,
    VJ_MID_TIER_CALL_KNOWN_TARGET,
    VJ_MID_TIER_CALL_GENERIC,
    VJ_MID_TIER_CALL_DIRECT_TARGET,
    VJ_MID_TIER_BOX_INT64,
    VJ_MID_TIER_LOAD_GLOBAL,
    VJ_MID_TIER_STORE_GLOBAL,
    VJ_MID_TIER_LOAD_CONSTANT,
    VJ_MID_TIER_LOAD_STRING_CONSTANT,
    VJ_MID_TIER_OBJECT_NEW,
    VJ_MID_TIER_CLOSURE_NEW,
    VJ_MID_TIER_STORE_FRAME_LOCAL,
    VJ_MID_TIER_LOAD_FRAME_LOCAL,
    VJ_MID_TIER_LOAD_CAPTURE,
    VJ_MID_TIER_STORE_CAPTURE,
    VJ_MID_TIER_ARRAY_NEW,
    VJ_MID_TIER_ARRAY_GET,
    VJ_MID_TIER_ARRAY_LENGTH,
    VJ_MID_TIER_ARRAY_SET,
    VJ_MID_TIER_ARRAY_PUSH,
    VJ_MID_TIER_ARRAY_PUSH_DB_ROW,
    VJ_MID_TIER_DB_QUERY_PARAMS_I64_PAIR,
    // Direct canonical db.getInt/getStr access. The first input is the
    // existing call-target guard, followed by the result id and column.
    // int64_value is non-zero for getStr and zero for getInt.
    VJ_MID_TIER_DB_GET_FIELD,
    // Read a canonical integer database field with raw INT64 result-id and
    // column arguments; the public VjValue ABI remains the fallback.
    VJ_MID_TIER_DB_GET_FIELD_I64,
    // Read a canonical integer database field and keep the result as a raw
    // INT64 graph value. The public tagged result is reconstructed only at an
    // explicit managed boundary or during deoptimization recovery.
    VJ_MID_TIER_DB_GET_FIELD_RAW_I64,
    // Read a canonical integer database field with a managed result-id and
    // a proven raw INT64 column argument.
    VJ_MID_TIER_DB_GET_FIELD_TAGGED_I64,
    VJ_MID_TIER_STRING_CONCAT_PARTS,
    VJ_MID_TIER_STRING_CONCAT_GUARD,
    VJ_MID_TIER_DEOPT,
    VJ_MID_TIER_PHI,
    VJ_MID_TIER_BRANCH,
    VJ_MID_TIER_JUMP,
    VJ_MID_TIER_RETURN,
    VJ_MID_TIER_LOWERCASE_EQUAL,
    VJ_MID_TIER_JSON_KEYS_COUNT,
    VJ_MID_TIER_JSON_KEYS_GET,
    VJ_MID_TIER_JSON_KEYS_LOWERCASE_EQUAL,
    VJ_MID_TIER_LOAD_GLOBAL_SPECULATIVE,
    // Read and parse a positive integer directly from the owner-local HTTP
    // request query source. The generic Request path remains the recovery
    // contract for values that do not satisfy the function signature.
    VJ_MID_TIER_HTTP_REQUEST_QUERY_POSITIVE_INT,
    // The same owner-local query operation with a proven int64 fallback kept
    // in a typed frame slot instead of first boxing it into a VjValue.
    VJ_MID_TIER_HTTP_REQUEST_QUERY_POSITIVE_INT_I64_FALLBACK,
    // Read a request header through the lazy owner before materializing the
    // public headers object. The ordinary object path remains the fallback.
    VJ_MID_TIER_HTTP_REQUEST_HEADER,
    // Test a request header after ASCII trimming through the lazy owner. This
    // keeps the presence-only predicate allocation-free on the HTTP frame
    // path; ordinary Request values retain the generic fallback.
    VJ_MID_TIER_HTTP_REQUEST_HEADER_HAS_TRIMMED_TEXT,
    // Read the request identity through the lazy owner before materializing
    // headers or transport fields. The ordinary object path remains the
    // fallback.
    VJ_MID_TIER_HTTP_REQUEST_ID,
    // Read the byte length of a lazy HTTP request body directly from its
    // owner-local transport source. The generic Request.body materialization
    // remains the deoptimization path for ordinary objects.
    VJ_MID_TIER_HTTP_REQUEST_BODY_LENGTH,
    VJ_MID_TIER_HTTP_FRAME_I64_FIELD,
    // Load a tagged lazy HTTP Request/Response field through the owner-local
    // lazy source while retaining the ordinary field materializer as the
    // guarded miss path.
    VJ_MID_TIER_HTTP_FRAME_VALUE_FIELD,
    // Test a lazy HTTP response's committed state through its owner-local
    // transport context before materializing serverId/connId fields.
    VJ_MID_TIER_HTTP_RESPONSE_HEADERS_SENT,
    // Test a lazy HTTP response's request method through its owner-local
    // request context before materializing the public req field.
    VJ_MID_TIER_HTTP_RESPONSE_IS_HEAD_REQUEST,
    // Convert a proven i64 through a canonical managed native value entry
    // without first rebuilding the boxed VjValue argument array.
    VJ_MID_TIER_NATIVE_I64_TO_VALUE,
    // Pass a managed receiver and a proven i64 word through a canonical
    // native boundary without boxing the scalar argument.
    VJ_MID_TIER_NATIVE_TAGGED_I64_TO_VALUE,
    // Internal graph tombstone. Dead producer nodes retain their SSA ids so
    // a speculative database pair lowering can publish a recovery value into
    // the original array spill before deoptimization.
    VJ_MID_TIER_DEAD,
    // Typed object initialization with all statically proven field stores
    // supplied in field order. The object is allocated by the preceding
    // OBJECT_NEW node and remains a normal managed object.
    VJ_MID_TIER_OBJECT_INIT_FIELDS,
    // Typed object allocation and initialization with all statically proven
    // field values supplied in field order. This is one managed result and
    // one recovery boundary; it replaces an adjacent OBJECT_NEW plus
    // OBJECT_INIT_FIELDS pair after the complete construction chain is
    // proven not to escape before initialization.
    VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS,
    // Construct a typed object from mixed field words. The node mask marks
    // fields whose spill words are raw INT64; all other fields remain tagged.
    VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS_MIXED,
    // Store a proven INT64 directly into a compiler-generated static JSON
    // object. The integer remains raw in the optimizing spill and is boxed
    // only inside the existing JSON native boundary when required by the
    // source-level contract.
    VJ_MID_TIER_JSON_STATIC_OBJECT_SET_I64,
    // Store a proven tagged string/null value into a compiler-generated
    // static JSON object. The callee target remains guarded and a contract
    // miss resumes the original tagged native call.
    VJ_MID_TIER_JSON_STATIC_OBJECT_SET_STRING,
    // Allocate and initialize a compiler-generated static JSON object from
    // one ordered key/value sequence. The individual setter guards remain in
    // the graph; this node removes only the repeated managed setter boundary.
    VJ_MID_TIER_JSON_STATIC_OBJECT_NEW_INIT_FIELDS,
    // Load a field from a known managed call result after guarding the exact
    // typed-object contract. This is the call-result equivalent of V8's
    // guarded map/field-offset load: a contract miss deoptimizes to the
    // original generic field operation.
    VJ_MID_TIER_TYPED_FIELD_LOAD,
};

enum VjMidTierDeoptKind : std::uint8_t {
    VJ_MID_TIER_DEOPT_NONE = 0,
    VJ_MID_TIER_DEOPT_EAGER,
    VJ_MID_TIER_DEOPT_LAZY,
};

enum VjMidTierFrameValueKind : std::uint8_t {
    VJ_MID_TIER_FRAME_VALUE_NODE = 0,
    VJ_MID_TIER_FRAME_VALUE_NULL,
    // The optimized graph keeps a JSON key snapshot virtual. `node_id` is
    // the source-object node used to rebuild the snapshot on deoptimization;
    // the physical slot is kept null until the VM recovery boundary.
    VJ_MID_TIER_FRAME_VALUE_VIRTUAL_JSON_KEYS,
    // A two-slot integer database parameter array is rebuilt only when an
    // earlier eager guard deoptimizes. `node_id` is the original array SSA
    // id; the auxiliary ids are the two scalar element sources.
    VJ_MID_TIER_FRAME_VALUE_VIRTUAL_DB_PARAMS_I64_PAIR,
    // An inlined child parameter already resides in an outer interpreter
    // slot. `node_id` is the absolute slot index in the root physical slot
    // window; recovery must copy that slot instead of reading a child spill.
    VJ_MID_TIER_FRAME_VALUE_PARENT_SLOT,
    // An inlined child parameter aliases the root compiled entry argument.
    // `node_id` is the zero-based entry-argument index. This remains valid
    // when the invocation uses the borrowed read-only argument window.
    VJ_MID_TIER_FRAME_VALUE_ENTRY_ARGUMENT,
    // A non-escaping typed object was scalar-replaced. `node_id` identifies
    // the recipe source in the owning frame state's virtual-object table.
    // The fields are materialized only on a guard/deoptimization recovery.
    VJ_MID_TIER_FRAME_VALUE_VIRTUAL_TYPED_OBJECT,
};

struct VjMidTierFrameValue {
    std::uint32_t node_id = UINT32_MAX;
    VjMidTierRepresentation representation = VJ_MID_TIER_REP_TAGGED;
    VjMidTierFrameValueKind kind = VJ_MID_TIER_FRAME_VALUE_NULL;
    std::uint32_t aux_node_id = UINT32_MAX;
    std::uint32_t aux_node_id_2 = UINT32_MAX;
};

// A scalar-replaced typed object has no machine spill containing the object
// itself. Its fields remain in SSA values and the interpreter object is
// reconstructed only if a guard deoptimizes into a frame that still observes
// the object. Field root indices are populated at the active safepoint.
struct VjMidTierVirtualObjectRecipe {
    const BCModule* owner_module = nullptr;
    std::uint32_t constant_index = UINT32_MAX;
    std::uint32_t source_node_id = UINT32_MAX;
    const VjMidTierFrameValue* fields = nullptr;
    std::size_t field_count = 0;
    const std::uint32_t* field_root_indices = nullptr;
};

struct VjMidTierVirtualJsonKeysSourceRoot {
    std::uint32_t source_node_id = UINT32_MAX;
    std::uint32_t root_index = UINT32_MAX;
};

/** Interpreter state immediately before the owning bytecode executes. */
struct VjMidTierFrameStateView {
    const BCModule* module = nullptr;
    std::uint32_t function_index = UINT32_MAX;
    std::uint32_t bytecode_offset = 0;
    std::uint32_t resume_bytecode_offset = 0;
    std::uint32_t result_stack_index = UINT32_MAX;
    std::uint32_t result_count = 0;
    const VjMidTierFrameValue* locals = nullptr;
    std::size_t local_count = 0;
    const VjMidTierFrameValue* stack = nullptr;
    std::size_t stack_count = 0;
    // Allows the VM recovery boundary to avoid interpreting ordinary frame
    // descriptors as virtual-materialization recipes.
    bool has_virtual_values = false;
    const VjMidTierVirtualObjectRecipe* virtual_typed_objects = nullptr;
    std::size_t virtual_typed_object_count = 0;
    // When virtual snapshot sources are not part of the bytecode recovery
    // slots, the optimizing safepoint publishes them as precise roots. Each
    // entry maps the source-object SSA node to its published root window slot.
    mutable const VjMidTierVirtualJsonKeysSourceRoot* virtual_json_keys_source_roots = nullptr;
    mutable std::size_t virtual_json_keys_source_root_count = 0;
    // Inline ancestry is ordered leaf-to-root. Slot offsets are relative to
    // the root machine frame; each activation has a disjoint physical window.
    const VjMidTierFrameStateView* parent = nullptr;
    std::size_t slot_offset = 0;
};

struct VjMidTierNodeView {
    std::uint32_t id = 0;
    std::uint32_t block_id = 0;
    VjMidTierNodeOpcode opcode = VJ_MID_TIER_PARAMETER;
    VjMidTierRepresentation representation = VJ_MID_TIER_REP_TAGGED;
    VjMidTierDeoptKind deopt_kind = VJ_MID_TIER_DEOPT_NONE;
    std::uint32_t bytecode_offset = 0;
    std::int64_t int64_value = 0;
    std::uint32_t shape_id = 0;
    std::uint32_t field_index = UINT32_MAX;
    std::uint32_t global_constant_index = UINT32_MAX;
    std::uint32_t constant_index = UINT32_MAX;
    std::uint32_t db_row_type_index = UINT32_MAX;
    std::uint32_t db_row_spec_index = UINT32_MAX;
    // Original two-slot parameter array spill used by the database pair
    // lowering when the observed native target or value types miss.
    std::uint32_t db_params_fallback_array_node = UINT32_MAX;
    // BC_O_NEW resolves its descriptor in the module that emitted the node.
    // This differs from the caller frame when a cross-module graph is spliced.
    const BCModule* owner_module = nullptr;
    // A known managed call can carry a typed-object return contract without
    // importing its whole multi-block body. The emitter guards these values
    // directly on VjObject and falls back through the node frame on mismatch.
    std::uint32_t typed_result_type_id = 0;
    std::uint32_t typed_result_field_count = 0;
    VjRuntimeCallTargetKind call_target_kind =
        VJ_RUNTIME_CALL_TARGET_INVALID;
    const void* call_target_identity = nullptr;
    VjFunction* call_target_function = nullptr;
    BCModule* call_target_module = nullptr;
    std::uint32_t call_target_function_index = UINT32_MAX;
    std::uint32_t argument_count = UINT32_MAX;
    const std::uint32_t* inputs = nullptr;
    std::size_t input_count = 0;
    const VjMidTierFrameStateView* frame_state = nullptr;
};

struct VjMidTierBlockView {
    std::uint32_t id = 0;
    std::uint32_t bytecode_start = 0;
    std::uint32_t bytecode_end = 0;
    bool is_loop_header = false;
    bool is_synthetic = false;
    std::uint32_t loop_depth = 0;
    const std::uint32_t* predecessors = nullptr;
    std::size_t predecessor_count = 0;
    const std::uint32_t* successors = nullptr;
    std::size_t successor_count = 0;
    // For a conditional block, this is the successor with the highest
    // observed branch count. It is a layout hint only; successor ordering
    // remains semantic (fallthrough/true edge first, jump-target/false edge
    // second for the current bytecode contract).
    std::uint8_t hot_successor = 0;
    const std::uint32_t* nodes = nullptr;
    std::size_t node_count = 0;
    const std::uint16_t* live_in_locals = nullptr;
    std::size_t live_in_local_count = 0;
    const std::uint16_t* live_out_locals = nullptr;
    std::size_t live_out_local_count = 0;
};

/**
 * Build a feedback-consuming SSA graph. The initial accepted surface is a
 * control-flow graph; unsupported bytecode is rejected instead of
 * silently falling back to a pattern-specific graph.
 */
VjMidTierBuildResult vj_mid_tier_build_graph(
    const BCModule* module, std::uint32_t function_index,
    const VjRuntimeFunctionFeedback* feedback, VjMidTierGraph** out_graph);

/**
 * Compile a feedback-derived SSA graph into W^X host machine code. Unsupported
 * graph nodes reject compilation; they never silently execute through a
 * semantic helper. Guard failures materialize the graph's exact interpreter
 * frame state and return false so the owning VM can resume bytecode execution.
 */
VjMidTierCode* vj_mid_tier_compile(
    const BCModule* module, std::uint32_t function_index,
    const VjRuntimeFunctionFeedback* feedback, const char** rejection_reason);
VjMidTierCode* vj_mid_tier_compile_with_runtime_module(
    const BCModule* compiler_module, std::uint32_t function_index,
    const VjRuntimeFunctionFeedback* feedback, const BCModule* runtime_module,
    std::uint64_t runtime_module_identity,
    const char** rejection_reason,
    std::size_t multi_block_inline_cost_limit = 0,
    std::uint32_t continuation_bytecode_offset = UINT32_MAX,
    std::size_t continuation_stack_depth = 0,
    const std::uint64_t* continuation_int64_mask = nullptr,
    std::size_t continuation_int64_mask_words = 0);

/** Compile an optimizing suffix for one exact parked async continuation. */
VjMidTierCode* vj_mid_tier_compile_continuation_with_runtime_module(
    const BCModule* compiler_module, std::uint32_t function_index,
    const VjRuntimeFunctionFeedback* feedback, const BCModule* runtime_module,
    std::uint64_t runtime_module_identity,
    std::uint32_t continuation_bytecode_offset,
    std::size_t continuation_stack_depth,
    const char** rejection_reason,
    std::size_t multi_block_inline_cost_limit = 0,
    const std::uint64_t* continuation_int64_mask = nullptr,
    std::size_t continuation_int64_mask_words = 0);
/** Return the feedback-directed multi-block region budget for a function. */
[[nodiscard]] std::size_t
vj_mid_tier_multi_block_inline_cost_for_invocations(
    std::uint64_t invocations);
/** Return the feedback-directed single-block inline budget for a function. */
[[nodiscard]] std::size_t
vj_mid_tier_inline_cost_for_invocations(std::uint64_t invocations);
void vj_mid_tier_destroy(VjMidTierCode* code);
[[nodiscard]] std::size_t
vj_mid_tier_machine_code_size(const VjMidTierCode* code);
[[nodiscard]] std::size_t vj_mid_tier_slot_count(const VjMidTierCode* code);
bool vj_mid_tier_execute(const VjMidTierCode* code, VjBaselineFrame* frame);
bool vj_mid_tier_continuation_entry_matches(
    const VjMidTierCode* code, const std::uint64_t* int64_mask,
    std::size_t int64_mask_words);

void vj_mid_tier_graph_destroy(VjMidTierGraph* graph);
[[nodiscard]] std::size_t
vj_mid_tier_graph_block_count(const VjMidTierGraph* graph);
[[nodiscard]] const VjMidTierBlockView*
vj_mid_tier_graph_block(const VjMidTierGraph* graph, std::size_t index);
[[nodiscard]] const VjMidTierBlockView*
vj_mid_tier_graph_find_block(const VjMidTierGraph* graph,
                             std::uint32_t bytecode_offset);
[[nodiscard]] std::size_t
vj_mid_tier_graph_node_count(const VjMidTierGraph* graph);
[[nodiscard]] const VjMidTierNodeView*
vj_mid_tier_graph_node(const VjMidTierGraph* graph, std::size_t index);
[[nodiscard]] const VjMidTierNodeView* vj_mid_tier_graph_find_first_node(
    const VjMidTierGraph* graph, VjMidTierNodeOpcode opcode);
bool vj_mid_tier_graph_profile(const VjMidTierGraph* graph,
                               VjMidTierGraphProfile* profile);
bool vj_mid_tier_code_profile(const VjMidTierCode* code,
                              VjMidTierGraphProfile* profile);
void vj_mid_tier_visit_embedded_roots(const VjMidTierCode* code,
                                      VjMidTierRootVisitor visitor);

/**
 * Return whether an installed optimizing body still contains a residual call
 * to the specified function. Calls that were already inlined are not
 * dependencies and must not invalidate the installed body when the callee
 * later publishes a tier.
 */
bool vj_mid_tier_code_has_function_dependency(const VjMidTierCode* code,
                                              const BCModule* module,
                                              std::uint32_t function_index);
