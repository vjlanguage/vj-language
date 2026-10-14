#pragma once

#include "vj/bytecode.hpp"
#include "vj/value.hpp"

#include <cstddef>
#include <cstdint>

struct VjBaselineCode;
struct VjMidTierFrameStateView;
struct VjVM;

struct VjBaselineCallSiteStats {
    std::uint32_t bytecode_offset;
    std::uint32_t argument_count;
    std::uint32_t function_index;
    const char* target_name;
    std::uint64_t hit_count;
    std::uint64_t miss_count;
    std::uint64_t activation_plan_hit_count;
    std::uint64_t forwarded_native_count;
    bool monomorphic;
    bool polymorphic;
    bool direct;
    bool inlined;
    bool discarded_result;
    bool target_is_native;
};

inline constexpr std::size_t VJ_BASELINE_MAX_SLOTS = 4096;

struct VjBaselineFrame {
    const BCModule* module;
    VjValue* slots;
    std::size_t local_count;
    std::size_t slot_capacity;
    std::size_t stack_top;
    VjValue* result;
    std::uint32_t bytecode_offset;
    VjVM* vm;
    bool call_error;
    // A nested compiled call may park the active task. Propagate that control
    // transfer instead of replaying the call in the interpreter.
    bool await_suspended = false;
    // Set by the baseline backedge safepoint when an optimizing OSR entry
    // completed the current activation. The baseline caller treats this as a
    // normal return from its existing machine entry.
    bool optimizing_osr_completed = false;
    VjClosure* closure;
    VjBaselineFrame* parent;
    const VjBaselineCode* code;
    // A mid-tier allocation helper can keep only its live SSA inputs here.
    // The collector scans this short native spill window while the helper is
    // active, avoiding a full interpreter-frame materialization.
    const VjValue* jit_roots = nullptr;
    // The published root window is normally writable spill storage. Keep a
    // separate mutable alias because the initial borrowed-argument window can
    // be caller-owned and therefore remains const-qualified.
    VjValue* jit_roots_writable = nullptr;
    std::size_t jit_root_count = 0;
    // Published scalar slots retain positional layout but are not managed
    // values. The collector consults this bitmap before scanning them.
    static constexpr std::size_t kJitRootScalarBitmapWords =
        (VJ_BASELINE_MAX_SLOTS + 63U) / 64U;
    std::uint64_t jit_root_scalar_bitmap[kJitRootScalarBitmapWords]{};
    // Explicit safepoint publication, including an empty precise set. A value
    // of 1 means the window contains tagged values; 2 means scalar slots are
    // described by jit_root_scalar_bitmap. Applies only to this frame's local
    // window; other physical stack roots remain.
    std::uint64_t jit_roots_authoritative = 0;
    // Interpreter frames already present when this activation was published.
    // A deeper interpreter stack belongs to a reentrant interpreted child.
    std::size_t interpreter_frame_depth = 0;
    // Optional read-only inputs consumed by mid-tier parameter SSA nodes.
    // Writable locals and deoptimization continue to use slots.
    const VjValue* entry_arguments = nullptr;
    // Published only on an optimizing guard exit; owned by compiled code.
    const VjMidTierFrameStateView* deopt_state = nullptr;
    // Diagnostic identity while a helper runs, not a materialized recovery state.
    const VjMidTierFrameStateView* diagnostic_state = nullptr;
    // Speculative virtual-JSON misses must carry every source across the
    // native spill window's lifetime. The spill window dies with the compiled
    // entry; these frame values remain live until deoptimization has
    // materialized the interpreter frame.
    static constexpr std::size_t kMaxVirtualJsonKeysSources = 32;
    VjValue virtual_json_keys_sources[kMaxVirtualJsonKeysSources]{};
    std::uint32_t virtual_json_keys_source_nodes[kMaxVirtualJsonKeysSources]{};
    std::size_t virtual_json_keys_source_count = 0;
    // Deoptimization roots that were published from a native spill window
    // must outlive the generated function's stack frame. Keep the bounded
    // scalar-replaced field window frame-owned until recovery has rebuilt the
    // interpreter object. Wider recipes stay on the ordinary object path.
    static constexpr std::size_t kMaxVirtualTypedObjectFieldRoots = 64;
    VjValue virtual_typed_object_field_roots[
        kMaxVirtualTypedObjectFieldRoots]{};
    std::size_t virtual_typed_object_field_root_count = 0;
    // Published only around a baseline direct object load. The generated
    // fast path replaces the receiver in its stack slot before it can call
    // the feedback owner, so retain the original receiver at the frame
    // boundary until the load observation has been recorded.
    VjValue feedback_receiver = vj_value_null();
};

/**
 * Compile one bytecode function directly to non-optimizing host machine code.
 * The compiler validates the bytecode control-flow graph, operand-stack shape,
 * and branch targets before emitting non-optimizing machine code. Unsupported
 * bytecodes are rejected so the caller can continue in the interpreter from
 * the original frame state.
 */
VjBaselineCode* vj_baseline_compile(const BCModule* module, const BCFuncDef* function,
                                    const char** rejection_reason,
                                    const VjRuntimeFunctionFeedback* feedback = nullptr);

void vj_baseline_destroy(VjBaselineCode* code);

[[nodiscard]] std::size_t vj_baseline_slot_count(const VjBaselineCode* code);
[[nodiscard]] std::size_t vj_baseline_machine_code_size(const VjBaselineCode* code);
[[nodiscard]] std::size_t vj_baseline_shared_builtin_count(const VjBaselineCode* code);
[[nodiscard]] std::size_t vj_baseline_call_site_count(const VjBaselineCode* code);
bool vj_baseline_call_site_stats(const VjBaselineCode* code, std::size_t index,
                                 VjBaselineCallSiteStats* stats);
using VjBaselineRootVisitor = void (*)(VjObj* object);
void vj_baseline_visit_call_site_roots(const VjBaselineCode* code,
                                       VjBaselineRootVisitor visitor);

/** Execute compiled code against interpreter-compatible VjValue slots. */
bool vj_baseline_execute(const VjBaselineCode* code, VjBaselineFrame* frame);

/** True when compiled code can enter at this absolute bytecode loop header. */
bool vj_baseline_has_osr_entry(const VjBaselineCode* code,
                               std::uint32_t bytecode_offset);

/** Return the interpreter stack height required by an exact OSR entry. */
bool vj_baseline_osr_entry_stack_top(const VjBaselineCode* code,
                                     std::uint32_t bytecode_offset,
                                     std::size_t* stack_top);

/**
 * Enter compiled code at an interpreter-compatible loop header. The frame's
 * locals and operand stack remain the source of truth, so a failed machine
 * guard can resume the interpreter at frame->bytecode_offset.
 */
bool vj_baseline_execute_osr(const VjBaselineCode* code,
                             VjBaselineFrame* frame,
                             std::uint32_t bytecode_offset);

/**
 * Shared call fast paths used by other machine-code tiers. These functions
 * retain baseline's guarded wrapper-forwarding contract while keeping the
 * call-site metadata private to the baseline compiler.
 */
VjNative* vj_baseline_forwarding_native_target_impl(
    VjBaselineFrame* frame, VjClosure* closure, std::uint32_t argument_count,
    bool speculative = false);
VjClosure* vj_baseline_canonical_closure_impl(VjVM* vm, VjFunction* function);
bool vj_baseline_call_synchronous_native_impl(
    VjBaselineFrame* frame, VjNative* native, std::uint32_t argument_count,
    bool consume_callee);
