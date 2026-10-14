# C++ Product Builtin Environment Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented; [controlled performance and five-strategy result](vj-cpp-product-builtin-owner-result-2026-10-02.md). The expectations below describe the pre-implementation decision.

The ordinary C++ frontend previously registered the legacy VM builtin function table in every module. This includes VM Promise, task pool, legacy networking, and filesystem entry points. C++ execution authenticates host operations through compiler_host_contract.hpp and intrinsic modules, published by semantic_publish_compiler_hosts after canonical nominal dependencies are available. The legacy table has no such C++ capability identities. Maintaining both tables advertises operations outside the selected execution contract and repeats construction.

## Contract

The C++ product builtin registration owns language type and existing source-level builtin declarations: existing primitive names, Bytes, and existing generic Map/Set type declarations, plus existing public unprefixed builtin function signatures. This change does not choose or implement Map/Set runtime operations. Compiler host functions remain owned by the existing typed intrinsic contract publisher, with canonical nominal dependency readiness, private ownership checks, and authenticated identity. Private VM entry points remain compiled only for the legacy product flag. User-defined declarations may use former global function names; source spelling alone never grants a host capability.

The complete transitive static checking rule remains. Imported invalid and uncalled function bodies must fail before main or effects. No cache, lazy semantic checking, benchmark selector, changed workload, or global shared mutable symbol/type pointers are introduced. Per-module language type construction remains; this is not the proposed immutable session-wide universe implementation.

[Go compiler universe initialization](https://go.dev/src/cmd/compile/internal/types/universe.go) provides an example of explicit ownership of predefined language types. VJ adopts the ownership distinction, not Go runtime semantics or a claim of Go performance.

## Expected effect and validation

Prior complete-session diagnostics sum about seven milliseconds of builtin registration over 51 modules. Removing the legacy function registration should reduce this component; it cannot explain the entire startup or sustained runtime difference. Diagnostic intervals are not a predicted end-to-end saving. Sustained execution improvement is not expected from deleting compiler declarations.

Validate builtin table ownership, source shadowing, actual HTTP intrinsic publication, contextual lambdas, imports, closures, generic types, and static error timing. Build all five C++ flags, compare the same 19-path cold-source workload to Node, and run an alternating retained-before/current-after typed-slot comparison. Keep each metric independent and retain source and binary identities. Do not enter Rust or claim goal completion from this change.
