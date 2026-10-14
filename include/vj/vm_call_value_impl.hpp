#pragma once

#include <cstddef>
#include <cstdint>

#include "vj/vm.hpp"

struct VjBaselineFrame;
namespace vj::runtime { class VjHttpResponseSink; }

namespace vj::vm {

// The native networking archive is shared by source-VM and standalone native
// executables.  VM handler-entry acceleration is optional in the latter: a
// native executable has no VjVM and must not acquire the whole VM dispatcher
// merely because the common network callback contains a VM fast path.  The
// native archive supplies an explicit NotHandled provider; the VM build owns
// the strong implementation and overrides that provider at final link.

// Ensure that a callable function has an executable body before any
// interpreter, baseline, or native-tier entry reads its code identity.  The
// source-run lazy boundary publishes function metadata first and materializes
// the body on the first real execution entry.
bool vj_vm_ensure_lazy_function_body_impl(VjVM* vm, VjFunction* function);

enum class VjTierInvokeResult : std::uint8_t {
    NotHandled,
    Success,
    Suspended,
    Error,
};

enum class VjBaselineOsrResult : std::uint8_t {
    NotHandled,
    Completed,
    Deoptimized,
    Error,
};

// Immutable metadata required to enter one already-compiled baseline child.
// A call site prepares this once after validating its target and reuses it
// until the target or installed code changes.
struct VjBaselineChildPlan {
    VjFunction* function;
    const BCModule* module;
    const VjBaselineCode* code;
    std::size_t slot_count;
    std::size_t local_count;
    std::uint32_t code_offset;
};

// A listener-owned monomorphic entry for a stable managed handler. The entry
// retains only VM-owned identity and immutable baseline metadata; request
// values remain per-activation inputs. Code replacement invalidates the plan
// through the same function/module/code checks used by ordinary child calls.
struct VjVmHandlerEntry {
    VjVM* vm = nullptr;
    VjClosure* closure = nullptr;
    VjBaselineChildPlan plan{};
    BCHttpFrameContract http_frame_contract{};
    bool ready = false;
};

// Invoke an installed execution tier. NotHandled allows bytecode entry;
// Error preserves a tier-produced runtime failure without re-entering the
// function from bytecode offset zero.
VjTierInvokeResult vj_vm_invoke_native_tier_impl(VjVM* vm, VjClosure* closure,
                                                 int arg_count, VjValue* args,
                                                 VjValue* result);

// Invoke native-tier code for a direct function target without materializing
// the canonical closure. NotHandled preserves the normal closure/baseline
// fallback when promotion is pending or the installed ABI does not match.
VjTierInvokeResult vj_vm_invoke_native_tier_function_impl(
    VjVM* vm, VjFunction* function, int arg_count, VjValue* args,
    VjValue* result);

// Invoke the native/baseline tier while reusing a validated baseline entry
// plan for the common source-listener handler. A stale plan is rejected by
// the same code/module identity checks as the ordinary baseline child path.
VjTierInvokeResult vj_vm_invoke_native_tier_with_plan_impl(
    VjVM* vm, VjClosure* closure, int arg_count, VjValue* args,
    const VjBaselineChildPlan* plan, VjValue* result);

// Enter an installed baseline entry directly with a validated child plan.
// This is the steady-state source-VM path when native-tier promotion is not
// enabled; it avoids re-running the promotion controller for every request.
VjTierInvokeResult vj_vm_invoke_baseline_tier_with_plan_impl(
    VjVM* vm, VjClosure* closure, int arg_count, VjValue* args,
    const VjBaselineChildPlan* plan, VjValue* result);

// Same entry as the plan-based calls above, but for host callbacks whose
// return value is intentionally discarded. The sink remains private to the
// tier boundary so the public result/GC ownership contract is unchanged.
VjTierInvokeResult vj_vm_invoke_discard_result_tier_with_plan_impl(
    VjVM* vm, VjClosure* closure, int arg_count, VjValue* args,
    const VjBaselineChildPlan* plan, bool native_tier);

// Enter a planned baseline handler from the current VM owner stack. The
// arguments are copied into the existing stack window, so the compiled entry
// does not allocate a second external argument window or a callee slot.
VjTierInvokeResult vj_vm_invoke_discard_result_owner_stack_impl(
    VjVM* vm, VjClosure* closure, int arg_count, const VjValue* args,
    const VjBaselineChildPlan* plan);

// Enter an already-installed baseline function without polling or evaluating
// the higher native-tier promotion controller. This is used only when that
// higher tier is disabled; otherwise the controller must continue collecting
// and installing native-tier feedback.
VjTierInvokeResult vj_vm_invoke_baseline_tier_impl(
    VjVM* vm, VjClosure* closure, int arg_count, VjValue* args,
    VjValue* result);

// Account for one interpreter backedge and, once hot, enter an installed
// baseline loop-header entry using the live interpreter frame in place.
VjBaselineOsrResult vj_vm_try_baseline_osr_impl(
    VjVM* vm, std::uint8_t* loop_header, VjValue* result);

// Try an optimizing suffix at a baseline backedge. A false result means the
// baseline loop must continue; a successful suffix marks the supplied frame
// as completed so the existing baseline return boundary can finish it.
bool vj_vm_try_mid_tier_osr_impl(VjBaselineFrame* frame,
                                 std::uint32_t loop_header_offset);

// Resume the current interpreter frame at an exact parked async bytecode
// offset through an interpreter-compatible baseline entry. NotHandled keeps
// the normal interpreter resume path; Deoptimized leaves an exact interpreter
// PC for the caller to continue from.
VjBaselineOsrResult vj_vm_try_baseline_continuation_impl(
    VjVM* vm, VjFunction* function, std::uint32_t bytecode_offset,
    VjValue* result);

// Complete a frame return produced by a baseline continuation entry using the
// same stack, defer, exception, and stop-depth semantics as the interpreter.
VjResult vj_vm_finish_current_frame_return_impl(VjVM* vm, VjValue result,
                                                bool* execution_finished);

// Enter an installed baseline callee from an active baseline frame. The
// caller publishes exact live-slot ownership, so this path can reuse its VM
// stack range without reconstructing an arbitrary external-call boundary.
VjTierInvokeResult vj_vm_invoke_baseline_child_impl(
    VjBaselineFrame* caller, VjClosure* closure, int arg_count,
    bool callee_on_stack, const VjBaselineChildPlan* plan, VjValue* result);

// Enter an installed baseline callee while the caller's arguments remain in
// a machine-tier spill/root area. Only the argument vector is copied into the
// VM stack; the caller frame itself is not materialized. The caller must have
// published its precise JIT roots before crossing this boundary.
VjTierInvokeResult vj_vm_invoke_baseline_child_values_impl(
    VjBaselineFrame* caller, VjClosure* closure, int arg_count,
    const VjValue* args, VjValue* result);

bool vj_vm_prepare_baseline_child_plan_impl(VjClosure* closure,
                                            VjBaselineChildPlan* plan);
bool vj_vm_prepare_baseline_entry_impl(VjVM* vm, VjClosure* closure,
                                       VjBaselineChildPlan* plan);

// Prepare and invoke a listener-owned managed handler entry. A result of
// NotHandled means that the entry is unavailable or stale and the caller must
// use the normal checked dispatch path.
bool vj_vm_prepare_handler_entry_impl(VjVM* vm, VjValue callable,
                                      VjVmHandlerEntry* entry);
// Prepare a listener-owned handler only when its bytecode body is already
// available. Route-plan publication uses this identity-only admission so
// registration never compiles every cold handler; the first real request uses
// vj_vm_prepare_handler_entry_impl and owns lazy-body materialization.
bool vj_vm_prepare_handler_entry_if_ready_impl(VjVM* vm, VjValue callable,
                                               VjVmHandlerEntry* entry);
VjTierInvokeResult vj_vm_invoke_handler_entry_discard_impl(
    VjVmHandlerEntry* entry, VjValue first, VjValue second);

// Dispatch an async-capable handler through the VM owner call boundary. The
// standalone native archive provides a NotHandled fallback; VM executables
// provide the implementation so await-capable activations enter the normal
// task parking and resume machinery.
VjTierInvokeResult vj_vm_invoke_async_handler_owner_impl(
    VjVM* vm, VjValue callable, VjValue first, VjValue second,
    VjValue* result, vj::runtime::VjHttpResponseSink* response_sink);

// Advance await-capable activations on their VM owner. Standalone native
// executables do not have VM tasks and use the zero-result fallback.
std::size_t vj_vm_pump_owner_tasks_impl(VjVM* vm, std::size_t max_tasks);

// Reconstruct already-materialized optimizing activations without executing
// their entry bytecode. An existing root frame may be reused. Failure leaves
// the caller-owned frame prefix and interpreter position unchanged.
bool vj_vm_restore_mid_tier_frames_impl(VjBaselineFrame* machine_frame,
                                       VjValue* return_slot,
                                       std::size_t caller_depth);

// Run a non-variadic bytecode closure in a child interpreter frame while a
// baseline caller remains live. Dynamic calls use [callee, arguments...];
// direct calls use [arguments...] and select callee_on_stack=false.
// Await-capable activations are deliberately not handled because they require
// task parking, not a synchronous caller-frame bridge.
VjTierInvokeResult vj_vm_invoke_interpreter_closure_impl(
    VjVM* vm, VjClosure* closure, int arg_count, VjValue* args,
    bool callee_on_stack, VjValue* result);

// Synchronous child interpreter entry from a published machine-tier root
// window. The caller remains optimized; only callee arguments are copied.
VjTierInvokeResult vj_vm_invoke_interpreter_child_values_impl(
    VjBaselineFrame* caller, VjClosure* closure, int arg_count,
    const VjValue* args, VjValue* result);

} // namespace vj::vm
