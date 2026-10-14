# Native Synchronous Call Fusion

## Problem

The native baseline currently stops at every ordinary `CALL_DIRECT`. The
scheduler then creates a managed activation, transfers arguments, runs the
callee, validates the return, and resumes the caller. This is semantically
correct, but it turns a synchronous language call into a scheduler boundary.
The current diagnostic profile attributes most native handoffs to this opcode.

## Decision

Add a checked admission rewrite that fuses a bounded class of synchronous
single-block functions into their authenticated callers. The rewrite runs
before frame layout and operation-plan construction, so the fused body receives
the caller's canonical value storage and operation ownership. The original
function declaration and callable identity remain available for first-class
calls; only authenticated direct callsites are rewritten.

The first fusion class has these invariants:

- the callee is synchronous, has one block, and returns its final instruction;
- the callee has no phi, direct or indirect call, closure creation, suspension,
  host-function identity, or local store;
- every local read names a formal parameter;
- every operand and call argument is remapped to an admitted caller value;
- the rewrite has bounded code growth and never fuses a recursive edge;
- the callee result keeps the caller callsite's result value and type;
- cloned instructions are re-admitted in the caller, so operation plans and
  frame layouts are rebuilt by the normal checked-program owner.

This is the same boundary used by mature optimizing compilers for a small
inlining candidate: semantic admission precedes lowering, and unsupported or
too-large bodies retain the normal call path. It is not a benchmark-only path.

## Ownership and failure model

The checked program owns the rewritten immutable tables. No native frame or
runtime callback is retained by the rewrite. If any mapping, size, or type
invariant fails, admission leaves the callsite unchanged and reports no
partial mutation. Async calls, allocating effects, recursion, and unsupported
control flow continue through the existing scheduler/deoptimization boundary.

## Acceptance

1. Existing checked-program and product correctness gates pass.
2. Admission tests prove successful fusion, bounded refusal, recursion refusal,
   parameter remapping, and unchanged unsupported calls.
3. A fresh ordinary product qualification binds the resulting source and
   artifact identities before any new performance comparison.
4. The diagnostic profile shows fewer synchronous direct-call handoffs; only a
   fresh equivalent acquisition may be used for performance scoring.
