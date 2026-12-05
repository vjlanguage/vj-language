# Validated CFG Artifact Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.

Date: 2026-09-28
Status: Rust replacement CLI validates and reuses whole-program CFG artifacts; product-launcher integration and performance qualification remain incomplete
Scope: Reusing a fully checked VJ program across ordinary process launches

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

## Current verification boundary

The Rust artifact codec, package identity, driver and CLI fixtures own these
checks: fresh type-arena restoration; stale source and truncated artifact
rejection; invalid envelope digest and length rejection; source/artifact
execution equivalence; and concurrent first-run publication. `cfg_artifact.rs`,
`driver.rs`, and `engine/tests/cli.rs` are the executable owners. The 256 MiB
artifact cap and exact input identity are implementation contracts.

The selected repository launcher remains Zig/C++; the Rust replacement artifact
path is not product qualification. No comparative performance result is claimed.

## Scope

Whole-program artifact serialization, validation, source fallback, and ordinary
Rust CLI use are implemented. The root product launcher and product benchmark
remain separate.
