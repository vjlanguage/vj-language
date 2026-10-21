# Numeric conversion operands during checked leaf inlining

Status: implementation contract, 2026-10-18. Ordinary source and program conversion
controls now pass, but the same grouped expression fails an ordinary --aot build
with a typed CFG operand mismatch. The retained numeric-fast/grouped acquisition
provides exact source, producer, build command and diagnostics.

## Root and decision before implementation

Leaf eligibility accepts IntToFloat. Its cloning pass maps binary and other unary
operands but omits IntToFloat, leaving a callee-local value index in the caller.
That number can designate a floating-point value or another unrelated caller value.
Region inlining and dominance checking already classify conversion as unary; the
leaf relocation boundary is inconsistent with that checked operation contract.

Map IntToFloat's left operand through the existing checked leaf value map, exactly
like other unary operations. Preserve the floating-point result type and type root;
keep the operand's integer definition and dominance. Do not change eligibility,
argument checking, body limits, shared local rules, package identity, or re-admission.
The existing transactional clone returns false before publication when an operand
cannot map. A completed rewrite still passes the common full CFG/type admission.

Disabling leaf inlining for conversions would hide a valid operation from an
otherwise applicable optimization. Changing type admission would permit wrong code.
Adding a second relocation path would duplicate identity ownership. Repair the
existing unary relocation contract without a special selector or wrapper function.
LLVM's sitofp specifies an integer input and floating-point result; changing result
type never changes which SSA definition the input refers to:
https://llvm.org/docs/LangRef.html#sitofp-to-instruction

The transformation runs before immutable generation publication and retains existing
source-generation lifetimes. It adds no root, allocation class, concurrent mutation,
scheduler policy, host effect or cancellation boundary. Failure keeps the original
checked activation boundary or rejects re-admission; it never enters a legacy owner.
Source/product identities change and require fresh qualification.

Acceptance: source-derived checked entry validates5.0 and returns7 before/after optimized
publication; the optimized entry contains a correctly mapped conversion and no
remaining direct leaf call; ordinary grouped/captured/array-child conversion cases
pass source/program/AOT with authenticated artifact-only restores; malformed-tag
controls and Fast/Safe runtime/database regressions remain passing. Re-export and
representative application evidence must be refreshed as applicable. Expected
performance improvement and remaining effort stay unknown. Benefit: backend and
automation AOT packages preserve numeric behavior; placement: core checked optimizer.


The source-derived product fixture must pass through the ordinary complete-unit
capture/link publication and materialize canonical bodies before optimization.
The first direct republish attempt lacked its logical binding layout and is retained
as an invalid fixture acquisition. Use the same capture, root/order retention and
canonical publication sequence as the product artifact writer; do not fabricate
logical bindings merely to make the optimizer test pass.
