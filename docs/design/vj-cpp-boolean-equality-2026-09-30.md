# C++ Boolean equality contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.

Status: dated implementation record. Current source equality lowering is present in the checked expression CFG and component scalar operation set. The historical A–E fixture and build claims do not establish current full application performance.

## Root cause and decision

The historical failure occurred in Boolean inequality lowering. Current checked expression CFG lowering selects `EqualBool` for Boolean operands; checked CFG admission validates Boolean operands and result. This is a scoped operation contract, not evidence of current complete-application correctness.

`EqualBool` (opcode 22) requires exactly two Boolean value operands and a Boolean
result. Equality compares the canonical Boolean payloads; inequality lowers to
EqualBool followed by NotBool. Integer equality remains strict. Typed-slot/native
program/native baseline/trace validation, execution and CFG liveness recognize the
new operation. LLVM implementations compare typed i1 values, while interpreter
implementations compare validated Boolean slots. No runtime language conversion
or benchmark-specific branch is introduced.

## Evidence and limits

Current source includes the `EqualBool` opcode in checked CFG transfer, admission, and component execution. The former product/frontend build, focused component test, and A–E fixture results are dated evidence only; their source artifacts are not available here to rerun. They do not establish tier promotion, sustained trace compilation, or complete application correctness.

[Five-selector evidence](../plan/evidence/cpp-boolean-equality-five-backends-2026-09-30.json) (unavailable)
and [B/application evidence](../plan/evidence/cpp-boolean-equality-source-2026-09-30.json) (unavailable).
Read-only review found no actionable issues in the operation contract. Old exact
error-message assertions were updated only where function-level diagnostics now
include the owning function.

VJBlog advances beyond loginConfigIsReady and rejects an unsupported/duplicate
result in taxonomyMutationRoutes::create. Complete application metrics for A-E
remain Unknown. Rust/Cargo code was neither edited nor built.
