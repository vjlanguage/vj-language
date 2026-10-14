# C++ source array execution

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Checked lowering boundary

Arrays lower to typed heap handles. Their checked graph identities resolve through the canonical aggregate layout binding. Complete array literals emit compiler-private construction calls with every source-order operand; checked fixed extents must match the literal size. Indexed reads and lengths emit private array runtime calls after validating receiver, result and index types.

Parameters, local stores, explicit copies and returned arrays use the same aggregate copy boundaries as records, selecting the array runtime owner. This preserves copy-on-write value headers rather than transporting compiler pointers. Record construction and field access require a record type before reading record metadata; only aggregate copy permits either record or array.

## Remaining coverage

Array writes, append, slice, nested array parent writeback and nullable aggregate transport are not completed by this increment. These are execution coverage gaps, not permitted changes to workload semantics. Full application HTTP, async and dynamic value coverage also remain incomplete. No startup or throughput conclusion follows from backend or source correctness checks.

Validation evidence is recorded in `docs/plan/evidence/cpp-source-array-execution-2026-09-30.json`. The source construction fixture exercises integer arrays, source-order calls, typed empty string arrays and arrays inside records. A separate function transport fixture exercises array arguments, return values and local copies.
