#pragma once

#include "vj/value.hpp"

#include <cstddef>
#include <cstdint>

struct BCModule;
struct VjVM;

inline constexpr std::size_t VJ_RUNTIME_FEEDBACK_MAX_TYPES = 4;
inline constexpr std::size_t VJ_RUNTIME_FEEDBACK_MAX_SHAPES = 4;
inline constexpr std::size_t VJ_RUNTIME_FEEDBACK_MAX_CALL_TARGETS = 4;
inline constexpr std::size_t VJ_RUNTIME_FEEDBACK_MAX_ARGUMENTS = 8;

enum VjRuntimeFeedbackType : std::uint8_t {
    VJ_RUNTIME_FEEDBACK_UNKNOWN = 0,
    VJ_RUNTIME_FEEDBACK_NULL,
    VJ_RUNTIME_FEEDBACK_BOOL,
    VJ_RUNTIME_FEEDBACK_INT,
    VJ_RUNTIME_FEEDBACK_FLOAT,
    VJ_RUNTIME_FEEDBACK_STRING,
    VJ_RUNTIME_FEEDBACK_ARRAY,
    VJ_RUNTIME_FEEDBACK_FUNCTION,
    VJ_RUNTIME_FEEDBACK_CLOSURE,
    VJ_RUNTIME_FEEDBACK_OBJECT,
};

enum VjRuntimeFeedbackState : std::uint8_t {
    VJ_RUNTIME_FEEDBACK_UNINITIALIZED = 0,
    VJ_RUNTIME_FEEDBACK_MONOMORPHIC,
    VJ_RUNTIME_FEEDBACK_POLYMORPHIC,
    VJ_RUNTIME_FEEDBACK_MEGAMORPHIC,
};

/** The bytecode site kind represented by one feedback-vector record. */
enum VjRuntimeFeedbackSiteKind : std::uint8_t {
    VJ_RUNTIME_FEEDBACK_SITE_UNKNOWN = 0,
    VJ_RUNTIME_FEEDBACK_SITE_BINARY,
    VJ_RUNTIME_FEEDBACK_SITE_FIELD_LOAD,
    VJ_RUNTIME_FEEDBACK_SITE_FIELD_STORE,
    VJ_RUNTIME_FEEDBACK_SITE_CALL,
    VJ_RUNTIME_FEEDBACK_SITE_BRANCH,
    VJ_RUNTIME_FEEDBACK_SITE_LOOP_BACKEDGE,
    VJ_RUNTIME_FEEDBACK_SITE_ALLOCATION,
};

struct VjRuntimeTypeFeedbackEntry {
    VjRuntimeFeedbackType type = VJ_RUNTIME_FEEDBACK_UNKNOWN;
    std::uint64_t count = 0;
};

struct VjRuntimeTypeFeedback {
    VjRuntimeTypeFeedbackEntry types[VJ_RUNTIME_FEEDBACK_MAX_TYPES]{};
    std::uint64_t observation_count = 0;
    std::uint8_t type_count = 0;
    VjRuntimeFeedbackState state = VJ_RUNTIME_FEEDBACK_UNINITIALIZED;
};

struct VjRuntimeShapeObservation {
    std::uint32_t shape_id = 0;
    std::uint32_t type_id = 0;
    std::uint32_t field_count = 0;
    bool lazy = false;
    bool valid = false;
};

using VjRuntimeDynamicObjectShapeProvider = bool (*)(
    std::int64_t value_bits, std::uint32_t* shape_id, std::uint32_t* type_id,
    std::uint32_t* field_count);
using VjRuntimeValueOwnershipProvider = bool (*)(std::int64_t value_bits);

struct VjRuntimeShapeFeedbackEntry {
    std::uint32_t shape_id = 0;
    std::uint32_t type_id = 0;
    std::uint32_t field_count = 0;
    bool lazy = false;
    std::uint64_t count = 0;
};

struct VjRuntimeShapeFeedback {
    VjRuntimeShapeFeedbackEntry shapes[VJ_RUNTIME_FEEDBACK_MAX_SHAPES]{};
    std::uint64_t observation_count = 0;
    std::uint8_t shape_count = 0;
    VjRuntimeFeedbackState state = VJ_RUNTIME_FEEDBACK_UNINITIALIZED;
};

enum VjRuntimeCallTargetKind : std::uint8_t {
    VJ_RUNTIME_CALL_TARGET_INVALID = 0,
    VJ_RUNTIME_CALL_TARGET_FUNCTION,
    VJ_RUNTIME_CALL_TARGET_CLOSURE,
    VJ_RUNTIME_CALL_TARGET_NATIVE,
};

struct VjRuntimeCallTargetObservation {
    VjRuntimeCallTargetKind kind = VJ_RUNTIME_CALL_TARGET_INVALID;
    const void* identity = nullptr;
    VjFunction* function = nullptr;
    VjNative* native = nullptr;
    BCModule* module = nullptr;
    std::uint32_t function_index = UINT32_MAX;
    bool valid = false;
};

struct VjRuntimeCallTargetFeedbackEntry {
    VjRuntimeCallTargetKind kind = VJ_RUNTIME_CALL_TARGET_INVALID;
    const void* identity = nullptr;
    VjFunction* function = nullptr;
    VjNative* native = nullptr;
    BCModule* module = nullptr;
    std::uint32_t function_index = UINT32_MAX;
    std::uint64_t count = 0;
};

struct VjRuntimeCallTargetFeedback {
    VjRuntimeCallTargetFeedbackEntry
        targets[VJ_RUNTIME_FEEDBACK_MAX_CALL_TARGETS]{};
    std::uint64_t observation_count = 0;
    std::uint8_t target_count = 0;
    VjRuntimeFeedbackState state = VJ_RUNTIME_FEEDBACK_UNINITIALIZED;
};

/** Operand and result representations observed at one bytecode operation. */
struct VjRuntimeOperationFeedback {
    std::uint32_t bytecode_offset = 0;
    // The operation offset is also the interpreter resume point used by a
    // guarded tier. Keep it explicit so compilers do not infer deopt state
    // from the operation kind or from a later graph node.
    std::uint32_t deopt_bytecode_offset = 0;
    VjRuntimeFeedbackSiteKind site_kind = VJ_RUNTIME_FEEDBACK_SITE_UNKNOWN;
    std::uint64_t observation_count = 0;
    std::uint64_t miss_count = 0;
    std::uint64_t taken_count = 0;
    std::uint64_t not_taken_count = 0;
    std::uint64_t backedge_count = 0;
    std::uint64_t allocation_count = 0;
    std::uint64_t allocation_slots = 0;
    VjRuntimeTypeFeedback lhs_types{};
    VjRuntimeTypeFeedback rhs_types{};
    VjRuntimeTypeFeedback result_types{};
    std::uint32_t field_index = UINT32_MAX;
    std::uint32_t argument_count = UINT32_MAX;
    // Only [0, argument_type_count) has sampled type evidence. Full arity
    // above remains independent; the unprofiled tail must stay tagged unless
    // a consumer supplies its own proof or runtime guard.
    std::uint8_t argument_type_count = 0;
    VjRuntimeTypeFeedback argument_types[VJ_RUNTIME_FEEDBACK_MAX_ARGUMENTS]{};
    VjRuntimeShapeFeedback receiver_shapes{};
    VjRuntimeShapeFeedback post_store_shapes{};
    VjRuntimeCallTargetFeedback call_targets{};
    // A fixed framework dispatcher has its own native wrapper target, while
    // the first argument carries the managed handler selected by the route
    // table. Keep that nested identity separate so optimizing compilation can
    // specialize the handler without replacing the wrapper guard.
    VjRuntimeCallTargetFeedback dispatch_targets{};
    // A call site must keep one full arity for its generic and known-target
    // lowering paths. Target polymorphism is admissible, but arity drift is
    // not and must remain an independent admission signal.
    bool argument_arity_mismatch = false;
};

/** The first admission predicate that makes one feedback vector unstable. */
enum VjRuntimeFeedbackInstabilityRole : std::uint8_t {
    VJ_RUNTIME_FEEDBACK_INSTABILITY_MISS_RATE = 0,
    VJ_RUNTIME_FEEDBACK_INSTABILITY_LHS_TYPE,
    VJ_RUNTIME_FEEDBACK_INSTABILITY_RHS_TYPE,
    VJ_RUNTIME_FEEDBACK_INSTABILITY_RESULT_TYPE,
    VJ_RUNTIME_FEEDBACK_INSTABILITY_ARGUMENT_TYPE,
    VJ_RUNTIME_FEEDBACK_INSTABILITY_RECEIVER_SHAPE,
    VJ_RUNTIME_FEEDBACK_INSTABILITY_POST_STORE_SHAPE,
    VJ_RUNTIME_FEEDBACK_INSTABILITY_ARGUMENT_ARITY,
};

struct VjRuntimeFeedbackInstability {
    std::uint32_t bytecode_offset = 0;
    std::uint32_t field_index = UINT32_MAX;
    VjRuntimeFeedbackSiteKind site_kind = VJ_RUNTIME_FEEDBACK_SITE_UNKNOWN;
    VjRuntimeFeedbackInstabilityRole role =
        VJ_RUNTIME_FEEDBACK_INSTABILITY_MISS_RATE;
    std::uint8_t argument_index = UINT8_MAX;
    std::uint64_t observation_count = 0;
    std::uint64_t miss_count = 0;
    VjRuntimeFeedbackState state = VJ_RUNTIME_FEEDBACK_UNINITIALIZED;
};

struct VjRuntimeFunctionFeedback;
struct VjRuntimeFeedbackManager;
using VjRuntimeFeedbackRootVisitor = void (*)(VjObj* object);

/** Native runtime allocation sampling scope for the active interpreter call. */
struct VjRuntimeNativeAllocationScope {
    VjRuntimeFunctionFeedback* previous_function = nullptr;
    std::uint32_t previous_bytecode_offset = UINT32_MAX;
    bool previous_active = false;
};

void vj_runtime_feedback_native_allocation_begin(
    VjRuntimeNativeAllocationScope* scope,
    VjRuntimeFunctionFeedback* function,
    std::uint32_t bytecode_offset);
extern "C" void vj_runtime_feedback_record_native_allocation(std::uint64_t slots);
void vj_runtime_feedback_native_allocation_end(
    VjRuntimeNativeAllocationScope* scope);

/** Create one VM-owned, lazily populated feedback-vector manager. */
VjRuntimeFeedbackManager* vj_runtime_feedback_manager_create();
void vj_runtime_feedback_manager_destroy(VjRuntimeFeedbackManager* manager);
VjRuntimeFunctionFeedback* vj_runtime_feedback_clone(
    const VjRuntimeFunctionFeedback* function);
void vj_runtime_feedback_destroy_clone(VjRuntimeFunctionFeedback* function);
// Resolve an inline candidate in the same immutable compilation snapshot.
const VjRuntimeFunctionFeedback* vj_runtime_feedback_related_function(
    const VjRuntimeFunctionFeedback* function, const BCModule* module,
    std::uint32_t function_index);
/** Return whether a caller profile observed a target function or its closure. */
bool vj_runtime_feedback_calls_function(
    const VjRuntimeFunctionFeedback* caller, const VjFunction* callee);
void vj_runtime_feedback_visit_call_target_roots(
    const VjRuntimeFeedbackManager* manager,
    VjRuntimeFeedbackRootVisitor visitor);
void vj_runtime_feedback_visit_profile_call_target_roots(
    const VjRuntimeFunctionFeedback* profile,
    VjRuntimeFeedbackRootVisitor visitor);

/** Return a stable function-feedback identity owned by `manager`. */
VjRuntimeFunctionFeedback* vj_runtime_feedback_get_or_create_function(
    VjRuntimeFeedbackManager* manager, BCModule* module,
    std::uint32_t function_index);

void vj_runtime_feedback_record_invocation(
    VjRuntimeFunctionFeedback* function);

/**
 * Resolve callable global bindings used by this function on the VM owner
 * thread. The result is immutable compile-time metadata for a worker snapshot;
 * the generated graph still guards the loaded value before calling it.
 */
void vj_runtime_feedback_resolve_static_global_targets(
    VjRuntimeFunctionFeedback* function, VjVM* vm);
[[nodiscard]] const VjRuntimeCallTargetFeedbackEntry*
vj_runtime_feedback_static_global_target(
    const VjRuntimeFunctionFeedback* function,
    std::uint32_t global_constant_index);
void vj_runtime_feedback_record_async_suspend(
    VjRuntimeFunctionFeedback* function);
void vj_runtime_feedback_record_async_resume(
    VjRuntimeFunctionFeedback* function, bool failed);
[[nodiscard]] std::uint64_t vj_runtime_feedback_async_suspend_count(
    const VjRuntimeFunctionFeedback* function);
[[nodiscard]] std::uint64_t vj_runtime_feedback_async_resume_count(
    const VjRuntimeFunctionFeedback* function);
[[nodiscard]] std::uint64_t vj_runtime_feedback_async_failed_resume_count(
    const VjRuntimeFunctionFeedback* function);
[[nodiscard]] std::uint64_t vj_runtime_feedback_invocation_count(
    const VjRuntimeFunctionFeedback* function);
[[nodiscard]] std::uint64_t vj_runtime_feedback_allocation_count(
    const VjRuntimeFunctionFeedback* function);
[[nodiscard]] std::uint64_t vj_runtime_feedback_allocation_slots(
    const VjRuntimeFunctionFeedback* function);

/**
 * Return whether the collected feedback is safe for an optimizing tier.
 * Monomorphic and bounded-polymorphic type/shape sites are admissible;
 * megamorphic type/shape or high-miss feedback is not. Field-load results and
 * field-store payloads retain tagged representation and admit bounded type
 * variation independently of type dominance. Call arguments also retain
 * tagged representation while sampled argument types remain available for
 * diagnostics and future consumers. A polymorphic or megamorphic call target
 * uses the existing generic tagged call path and does not block function
 * admission; full arity and miss checks still apply. Unresolved call values
 * are counted as operation misses rather than target identities, so a
 * transient early miss does not poison a later monomorphic target. Other type
 * roles retain their dominance requirement, and receiver-shape checks still
 * apply to every operation.
 */
[[nodiscard]] bool vj_runtime_feedback_is_stable(
    const VjRuntimeFunctionFeedback* function);

/** Return the first failed admission predicate, if the profile is unstable. */
[[nodiscard]] bool vj_runtime_feedback_find_instability(
    const VjRuntimeFunctionFeedback* function,
    VjRuntimeFeedbackInstability* instability);

/** Install the native runtime owner for dynamic-object shape observations. */
extern "C" void vj_runtime_feedback_set_dynamic_object_shape_provider(
    VjRuntimeDynamicObjectShapeProvider provider);

/** Install the native runtime's active-scope value ownership predicate. */
extern "C" void vj_runtime_feedback_set_value_ownership_provider(
    VjRuntimeValueOwnershipProvider provider);
[[nodiscard]] bool vj_runtime_feedback_native_value_is_owned(
    std::int64_t value_bits);

/** Record all representation roles of one completed binary operation. */
void vj_runtime_feedback_record_binary(VjRuntimeFunctionFeedback* function,
                                       std::uint32_t bytecode_offset,
                                       VjValue lhs, VjValue rhs,
                                       VjValue result);

[[nodiscard]] VjRuntimeShapeObservation
vj_runtime_feedback_observe_object_shape(VjValue receiver);
void vj_runtime_feedback_record_object_load(
    VjRuntimeFunctionFeedback* function, std::uint32_t bytecode_offset,
    std::uint32_t field_index, VjRuntimeShapeObservation receiver,
    VjValue result);
void vj_runtime_feedback_record_object_store(
    VjRuntimeFunctionFeedback* function, std::uint32_t bytecode_offset,
    std::uint32_t field_index, VjRuntimeShapeObservation receiver_before,
    VjValue value, VjRuntimeShapeObservation receiver_after);

[[nodiscard]] VjRuntimeCallTargetObservation
vj_runtime_feedback_observe_call_target(VjValue callee);
void vj_runtime_feedback_record_call(
    VjRuntimeFunctionFeedback* function, std::uint32_t bytecode_offset,
    std::uint32_t argument_count, const VjValue* arguments,
    VjRuntimeCallTargetObservation target);
void vj_runtime_feedback_record_dispatch_target(
    VjRuntimeFunctionFeedback* function, std::uint32_t bytecode_offset,
    VjRuntimeCallTargetObservation target);
void vj_runtime_feedback_record_branch(
    VjRuntimeFunctionFeedback* function, std::uint32_t bytecode_offset,
    bool taken, bool backedge);
void vj_runtime_feedback_record_allocation(
    VjRuntimeFunctionFeedback* function, std::uint32_t bytecode_offset,
    std::uint64_t slots);

[[nodiscard]] const VjRuntimeOperationFeedback*
vj_runtime_feedback_get_operation(const VjRuntimeFunctionFeedback* function,
                                  std::uint32_t bytecode_offset);

// Persist only the relocatable portion of one feedback vector. Runtime object
// addresses, native pointers, and callable identities are intentionally
// excluded; callers must rebind those identities after module restore.
bool vj_runtime_feedback_serialize_function(
    const VjRuntimeFunctionFeedback* function, std::uint8_t** data_out,
    std::size_t* size_out);
bool vj_runtime_feedback_restore_function(
    VjRuntimeFeedbackManager* manager, BCModule* module,
    const std::uint8_t* data, std::size_t size);
bool vj_runtime_feedback_serialize_manager(
    const VjRuntimeFeedbackManager* manager, const BCModule* module,
    std::uint8_t** data_out, std::size_t* size_out);
bool vj_runtime_feedback_restore_manager(
    VjRuntimeFeedbackManager* manager, BCModule* module,
    const std::uint8_t* data, std::size_t size);
void vj_runtime_feedback_free_serialized(std::uint8_t* data);
