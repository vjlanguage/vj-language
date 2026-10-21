# Complete-body lookup capability

Status: Implemented and scoped verified. Pre-implementation boundaries and red evidence are retained.

## Evidence, root cause and alternatives

The previous shared-local checkpoint made concrete progress: canonical owner admission, global identity-map lifetime and optional artifact frame recovery now pass their scoped gates. The next confirmed defect is `snapshot_function`: `make_shared` copies a lazy table under a noexcept accessor. Component `executable_body`, also noexcept, calls it when no executable body exists. OOM terminates before scheduler error settlement; closure-site admission copies this provisional declaration although it only needs to know whether target code exists. A healthy-workload profile of this lookup alone is unknown; the failure/copy mechanism is confirmed by code and will be reproduced by an always-active regression.

Removing noexcept would preserve unnecessary declaration copying and allow allocating reads through execution seams. Eager declaration snapshots would add per-function cold-start allocations and another retained representation. Reject both. Remove the snapshot API: complete body lookup remains allocation-free and returns null when code is absent. Existing immutable body certificates authenticate the checked declaration.

[V8's compilation pipeline](https://v8.dev/docs/wasm-compilation-pipeline) separates known function declarations from lazily generated executable code. VJ applies the same capability distinction without importing its VM contract. The [C++ Core Guidelines E.12](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#Re-noexcept) restrict noexcept to an intentional nonthrowing boundary; VJ keeps nonallocating body lookup there and leaves compilation allocations inside existing typed-failure gates.

## Invariants and lifetime

A returned executable body always has a complete CFG. Null lookup means no code available, not an unchecked or invalid declaration. Closure creation authenticates its target certificate and validates caller capture identities now; callee capture slots are checked only when its complete frame is demanded, preserving the existing split. Function plan and caller site builders demand complete body before planning. Artifact publication demands every missing body; native and trace entry keep their existing plan prerequisite.

Body publication remains monotonic for one checked generation. Lookups copy shared ownership only, allocate nothing and preserve immutable snapshot identity. Canonical source tables mutate only from lazy to complete under the source mutex. Recheck the published snapshot after observing a nonlazy table so a racing publication cannot return a different pointer identity. No raw lazy table escapes. References keep generation/snapshot lifetime; no GC roots, host effects, tasks or cursors change during lookup. Locks remain source publisher/deferred registry existing order; lookup starts no lowering or effects.

OOM during actual materialization still propagates to existing job and scheduler owners. Missing code does not cache a structural failure, emit a diagnostic or cause fallback replay. Cancellation/shutdown retain their existing owners. No selector, adapter or duplicate runtime is added. This core correction benefits backend closure creation and enables direct agent tests of declared versus executable state.

## Migration and acceptance

Remove snapshot_function; replace the lazy executable alias with null. Move caller planning before body access, use the authenticated target certificate for a lazy closure target, and demand null bodies during artifact publication. Add fail_after=0 lookup coverage while a checked lazy target exists, then materialize it and verify canonical pointer reuse after injected OOM/retry. Retain red failure and source/binary identities. Run always-active Fast/Safe, guarded product build, real source/artifact capture fixture, current owner/compiler-owner/middleware/Blog GA, five source/artifact startups, native/GC oracle and package invalidation. Complete replacement correctness and Node comparisons remain gated. Net startup/throughput/CPU/memory benefit stays unknown until equivalent evidence exists.

## Reproduced failure and implementation

The red always-active Fast run exits via SIGABRT with libc++abi reporting uncaught bad_alloc during budget-zero lazy body lookup. The snapshot API is removed, lazy lookup is null and allocation-free, and complete lookup preserves canonical ownership. Existing target BodyCertificate authenticates lazy closure targets. Caller planning precedes body reads and artifact publication demands every missing body. Green Fast and Safe product gates pass, including retained publication/plan OOM retry checks. Incremental C++ review has no findings; clang-tidy/cppcheck are unavailable. Scheduler/GC suites are added because the changed capability is consumed by async/native/environment/root paths. Product and representative acquisitions are still pending at this checkpoint.

## Final scoped acquisition

Fast/Safe product, affected scheduler/GC Safe suites, guarded product build, final producer owner/compiler-owner/middleware/package invalidation, and Blog GA pass. Five fresh real capture acquisitions pass source, checked artifact, AOT source and AOT checked artifact separately (1,500 asserted iterations per execution lane). The durable shared-capture product check now covers all four lanes. Current Blog oracle validates 325 responses in five rounds; the separate configured GC window validates 2,049 responses with four collection attempts. Both validate status/body/headers/SQL/shutdown. Separate five-round source and checked-artifact internal startup attribution is retained. These do not certify complete replacement correctness, AOT Blog performance, memory acceptance or Node parity. No speed claim follows from deleting the copy; healthy-workload net effects are unknown.

Evidence: `docs/plan/evidence/complete-body-lookup-20261014T175813Z/`, with source/configuration/binary identities, red termination, actual commands and raw results. The earlier unrelated historical anchor failure stays unexplained; this capability correction does not claim its root cause.
