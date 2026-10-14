# Checked array iteration in C++ execution

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented and checked across all five C++ strategies.

## Language boundary

Array `.length` is a readonly integer property. Assignment to it is rejected during complete static checking, including unused function bodies. Reading evaluates its receiver exactly once and emits typed `IR_ARRAY_LEN`.

A checked array for-in evaluates its collection once and captures a copy-on-write value snapshot at loop entry. It visits indices from zero to the captured length in source order. Mutating the original collection does not change membership or element values in this traversal; detached iteration values follow existing aggregate copy semantics. This is the selected array iteration contract. General dynamic/user-defined iterator semantics remain unimplemented in the C++ product.

## CFG ownership

The source frontend lowers checked arrays directly into a copied array handle, an integer index local, length comparison, indexed read, body and increment blocks. Continue targets the increment; break targets the end. Nested loops restore their outer targets and defer depths. No heap iterator handle or generic iterator protocol is needed for a statically known builtin array.

Snapshot storage remains rooted by the ordinary CFG value-liveness mechanism. Existing array read/runtime bounds checks, aggregate copy boundaries and backend CFG validation remain applicable in every execution strategy. This is normal source lowering, not a prepared or benchmark-only path.

## Acceptance

Validate record-element iteration, empty arrays, nested loops, break/continue, receiver evaluation order and iteration snapshot isolation during mutation. Validate `.length` and rejection of length assignment in unused bodies. Run equivalent source fixtures in all five strategies. Full application service imports and asynchronous HTTP coverage remain separate incomplete requirements; these checks make no application performance claim.

## Allocation and failure ownership

Review identified unchecked allocations in the shared arithmetic, comparison, load, local-allocation, store and branch builders. Their owning implementations now check instruction/result allocation, attach value instructions before later result allocation, free unattached primitive/pointer types on instruction failure and report failures through the builder. The loop retains its index type and registers constant ownership. Loop scope/target restoration uses a local RAII guard. Allocation fault injection was not performed in this increment.

Evidence: `docs/plan/evidence/cpp-checked-array-iteration-2026-09-30.json`. The mutation-control fixture expects 34409; record-element iteration expects 210. Full application still stops on unimplemented intrinsic service imports and the missing HTTP router resource.
