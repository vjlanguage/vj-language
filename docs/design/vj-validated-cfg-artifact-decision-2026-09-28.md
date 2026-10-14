# Validated CFG Artifact Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Replacement-engine artifact path implemented; product-launcher integration and performance qualification incomplete
Scope: Reusing a fully checked VJ program across ordinary process launches

## Problem

The Rust source driver currently loads and parses the package graph, checks all reachable declarations and function bodies, lowers typed HIR, and creates typed CFG on every process launch. The Rust `vj` executable is not yet the repository launcher, and the replacement has no qualified application benchmark. This document selects a correctness contract for its future warm-artifact path; it does not claim a startup improvement.

## Decision

The ordinary replacement command `vj run app.vj` will use one validated, whole-program CFG artifact when the artifact exactly matches the current inputs. On a cache miss or rejection, the same command performs full source compilation, publishes a new artifact, then executes it. There is no separate prepared-run command or benchmark-only executor.

The artifact stores the lowered typed CFG, its canonical type graph, source buffers needed for runtime spans, module initialization order, enum metadata, and linked host declarations. It does not store process pointers, heap handles, task IDs, active tasks, globals, or initialized module state. Each process creates a fresh interpreter and fresh runtime state after loading the artifact.

## Artifact identity and validation

An artifact is reusable only when all of these match:

- artifact format version and compiler semantic/CFG ABI version;
- canonical entry identity and package-resolution configuration, including workspace dependency declarations, exports, standard-library identity, and selected host module specifications;
- the explicit prelude names and callable signatures used by whole-program checking;
- the canonical path and content digest of every reachable VJ source module;
- the source graph and module ordering represented by the artifact;
- every required host module name, ABI version, function name, and signature.

Source content digests and aggregate input identities use BLAKE3 with
length-delimited fields and platform-native canonical path bytes. The compiler
ABI version must be incremented whenever a change can alter accepted program
semantics, typed CFG layout, or artifact decoding compatibility. The current
artifact codec is a bounded, checksummed JSON representation; its startup cost
has not yet been compared with source compilation or a compact binary codec.

The artifact records the complete source inventory discovered during the successful source build. On an ordinary run, the launcher validates those inputs before using the CFG. A changed entry or importing module invalidates the artifact; a changed dependency module invalidates it directly. Missing files, canonical-path changes, package-configuration changes, unknown formats, invalid digests, or host ABI mismatches reject it. Rejection causes source compilation; it never executes stale or partially decoded CFG.

The initial cache unit is one whole package graph. This gives a simple sound invalidation rule while VJ has no measured evidence that a finer incremental query cache would repay its dependency-tracking and persistence costs. Fine-grained reuse remains a later profile-driven design choice, not a second permanent compilation path.

## Identity and ownership

Compiler IDs are not persistent identities. Module, declaration, and local binding ordinals are interpreted only with the matching validated graph and source inventory embedded in the artifact. Type IDs must be remapped into a fresh process-local type arena during artifact loading; loading two artifacts must never make their types compare as belonging to one arena. All runtime objects, closures, cells, and tasks are created by the new interpreter after loading.

The package resolver owns configuration identity. The artifact codec owns structural validation and type-ID remapping. The driver owns cache lookup, source fallback, and execution selection. The runtime receives one validated CFG and does not know whether it came from source compilation or the artifact.

## Publication and failure behavior

- Write a complete artifact to a unique temporary file in the cache directory, flush it, and atomically publish it under a canonical-entry key. The file carries the complete content identity and an integrity digest.
- Concurrent runs may compile the same graph independently; they must never observe a partial artifact. Duplicate work is acceptable until profiling demonstrates that per-key coordination is needed.
- If any source input changes while compilation is in progress, do not publish the compiled snapshot as current. Retry source loading or report the ordinary source-change failure.
- A missing, truncated, malformed, incompatible, or structurally invalid artifact is a cache miss. It must not change language diagnostics or runtime behavior.
- Cache I/O failure must not turn a valid source program into an execution failure. The launcher can compile and run without publishing the artifact.
- Cache records are disposable derived data, outside the source package. The artifact format has an explicit version and bounded decoding limits.

## Startup measurement contract

Cold-source measurement uses the ordinary command with no reusable valid artifact. Warm-artifact measurement uses the same ordinary command after normal artifact production. Artifact production, validation, decoding, type-ID remapping, and load costs are recorded separately. Cold and warm observations are separate groups and each must independently meet the paired-sample gate. The benchmark must confirm which path the launcher actually selected.

The artifact must be compared against source compilation on the fixed, behaviorally equivalent application before any performance status changes. There is no accepted speedup estimate until that comparison supplies paired startup, first-result, resource, and steady-state measurements.

## Mature implementation evidence

Node/V8 code cache is tied to source and runtime compatibility; Node exposes whether cached data was rejected and exposes a version tag derived from V8, flags, and CPU features. VJ adopts explicit compatibility validation and fallback, but its typed CFG is a VJ compiler artifact rather than V8 machine code. See the official [Node `vm.Script` code-cache documentation](https://nodejs.org/api/vm.html#class-vmscript) and [V8 cached-data version tag](https://nodejs.org/api/v8.html#v8cacheddataversiontag).

Go build artifacts use action identities derived from inputs and content identities for outputs, allowing an exact action result to be reused. VJ adopts content-addressed identity and atomic publication at the whole-program boundary, while initially validating the complete source inventory on every run. See the official [Go build ID implementation](https://go.dev/src/cmd/go/internal/work/buildid.go) and [action cache lookup](https://go.dev/src/cmd/go/internal/work/action.go).

Rust incremental compilation persists query results and a dependency graph, using fingerprints to determine which computations remain valid. VJ does not adopt query-level reuse before profiling: the first artifact is one complete checked program, which is easier to validate and cannot mix partially updated semantic results. See the official [rustc incremental compilation guide](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation-in-detail.html).

## Acceptance gates

1. Serialize and deserialize every selected CFG form without changing its semantics; remapped type identities belong to a fresh arena.
2. Reject each stale or malformed input case before user module initialization or host effects.
3. Race concurrent cache misses and prove no reader can load a partial artifact; interrupted writes remain disposable.
4. Run source and artifact paths through the same interpreter and compare output, exit status, errors, host effects, module initialization order, and closure/task behavior for the checked language corpus.
5. Integrate the artifact owner into ordinary `vj run`; do not preserve a permanent alternate or test-only execution path.
6. On fixed VJBlog and additional representative applications, collect at least ten interleaved VJ/Node pairs per cold and warm path. Report artifact production cost and all required performance metrics independently.

## Implementation sequence

1. Implemented deterministic source, package, host ABI, prelude, and compiler-input identity.
2. Implemented CFG artifact encoding and fresh type-arena restoration.
3. Implemented integrity, input, host ABI, and structural validation; broader adversarial CFG validation remains incomplete.
4. Implemented atomic cache publication and source fallback in the Rust driver.
5. Verified replacement-engine CLI cold-to-warm path selection, host output, stale-source invalidation, truncated-artifact fallback, and concurrent first runs. Wider malformed-artifact cases remain unverified.
6. The Rust replacement engine CLI now uses the artifact path. The repository's top-level `vj` launcher has not been switched, and VJBlog has not yet been integrated through the complete replacement host/runtime contract.

Until the acceptance gates and equivalent benchmarks pass, the artifact path is incomplete and every replacement performance metric remains `Unknown`.
