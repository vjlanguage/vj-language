# Checked F64 transport boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Implemented and verified

The shared C++ checked-IR lowerer now maps F64 to the existing Float slot.
F32 remains rejected because the current ABI represents binary64 values only.
Floating-point constants are explicitly rejected until a typed constant instruction
exists; emitting an integer constant from the floating union member is invalid.

The checked-scalar-lowering regression verifies F64 parameter/return lowering,
F32 rejection, and explicit F64 constant rejection. The B component build and
single selected ctest pass. Review found no actionable issue in this delta.
This proves lowering, not five-backend Float execution.

## Complete source integration

Evidence: `docs/plan/evidence/cpp-f64-transport-source-2026-09-30.json`.
A rebuilt B product checks the 51-module VJBlog source graph and advances past
F64 variant payload registration. It then rejects a store type mismatch in
adminReadRoutes::text. No application readiness or performance result exists.

Investigation found that translate_binding_pattern can fall back to a local
slot selected by spelling even for a new match binding. The function's multiple
arms reuse the spelling value with different payload types. This is a candidate
binding-ownership cause, not yet a verified diagnosis or implemented repair.
The next step is a source reproduction and an audit of match-arm lexical scope
and symbol identity before changing binding allocation.

Trace strategy D still excludes Float in its is_scalar validator. Float
constants, arithmetic, conversions, and all-five execution qualification remain
incomplete. Complete-application performance metrics remain Unknown.
