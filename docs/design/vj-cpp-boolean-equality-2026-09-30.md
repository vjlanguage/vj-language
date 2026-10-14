# C++ Boolean equality contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: ordinary source correctness verified for A-E. Full application performance
is not measured.

## Root cause and decision

The complete application compares Boolean expressions with inequality in
loginConfigIsReady. Lowering routed all non-unary comparisons through an integer
operand check, rejecting semantically valid Boolean inequality. Execution engines
also admitted only integer equality. The repair belongs to the checked instruction
contract across all backends.

`EqualBool` (opcode 22) requires exactly two Boolean value operands and a Boolean
result. Equality compares the canonical Boolean payloads; inequality lowers to
EqualBool followed by NotBool. Integer equality remains strict. Typed-slot/native
program/native baseline/trace validation, execution and CFG liveness recognize the
new operation. LLVM implementations compare typed i1 values, while interpreter
implementations compare validated Boolean slots. No runtime language conversion
or benchmark-specific branch is introduced.

## Evidence and limits

The product/frontend build and three focused B component tests pass. The ordinary
source fixture exercises all four operand combinations for equality and inequality,
including comparisons of computed Boolean expressions. Fresh builds selected by
each A-E build flag return 42. The short fixture does not establish tier promotion,
trace compilation under sustained load or complete application correctness.

[Five-selector evidence](../plan/evidence/cpp-boolean-equality-five-backends-2026-09-30.json)
and [B/application evidence](../plan/evidence/cpp-boolean-equality-source-2026-09-30.json).
Read-only review found no actionable issues in the operation contract. Old exact
error-message assertions were updated only where function-level diagnostics now
include the owning function.

VJBlog advances beyond loginConfigIsReady and rejects an unsupported/duplicate
result in taxonomyMutationRoutes::create. Complete application metrics for A-E
remain Unknown. Rust/Cargo code was neither edited nor built.
