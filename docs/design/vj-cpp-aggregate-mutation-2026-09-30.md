# C++ aggregate mutation and parent writeback

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Invariant

Reading an aggregate element or record field produces an independent copy-on-write header. Mutating that header must be committed into the owning parent for a nested lvalue assignment. Detached local copies and function parameters must retain value isolation.

## Shared lowering

One checked CFG lowering owner follows the receiver's defining field or indexed read. For each parent, it validates the access shape and receiver kind, resolves the checked layout, emits the appropriate record or array write, and proceeds outward. An identity set rejects cycles in malformed access chains. Both record SET and array SET use this shared owner; there is no separate array-only parent traversal.

Array SET requires three defined operands, an array receiver, an integer index, a compatible element type and no result value. Runtime bounds and owner checks remain in the array runtime boundary. Helper failure propagates to product execution. Writes return canonical Null at the runtime ABI boundary.

## Evidence and limits

The mutation fixture combines parameter copy isolation, nested arrays, records inside arrays and arrays inside records. Its expected result is 57891. Existing record nested value semantics (1753) and array function transport (23) provide regression checks. Five strategy builds and backend suites are recorded with exact outputs in `docs/plan/evidence/cpp-source-array-mutation-2026-09-30.json`.

Append, slices, nullable aggregate transport, asynchronous application coverage and full HTTP application benchmarks remain incomplete. These correctness checks do not establish startup or throughput improvement. No Rust code or build configuration is changed.
