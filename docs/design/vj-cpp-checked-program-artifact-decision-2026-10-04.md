# C++ Checked Program Ownership and Ordinary Run Artifacts

Status: selected implementation direction; no artifact codec, ordinary loader,
or warm-start performance result is implemented by this document.

## Problem and evidence boundary

The completed five-policy/two-profile application comparison passes the initial
performance floor for cold source execution, sustained reads, and persisted
writes. Cold first-health median paired ratios are 0.718032–0.840011. This does
not qualify valid-artifact startup. The C++ runner still requires a fully checked
`SemanticAnalyzer` and constructs a `CheckedSourceProgram` on every invocation.
The repository default build still selects `legacy`; neither a cache nor this
design changes that integration boundary.

The missing artifact capability is a product lifecycle gap. It is not evidence
that it explains the remaining request CPU difference, and it cannot improve an
empty-cache measurement by relabeling a warm run. See the [accepted comparison](vj-cpp-storage-profile-comparison-results-2026-10-04.md)
and [source-path audit](vj-cpp-startup-next-owner-investigation-2026-10-04.md).

## Current owner findings

The current on-disk owners were captured with hashes in
`../plan/evidence/cpp-checked-artifact-design-2026-10-04/vj-source-identities.json`.
CodeGraph returned archived copies of some owners rather than the requested
production source; these observations use the named production files directly.

| Owner | Current behavior | Required change |
|---|---|---|
| `CheckedCompilationGraph` | Borrows checked semantic sessions and import declarations; validates all imported bodies before lowering | Capture a separate input/dependency identity manifest while the compilation session is live |
| `CheckedSourceProgram` | Owns function tables, type graph, roots, layout bindings, and a process-local `ValueStore` | Separate immutable checked program data from process-local execution resources |
| `CheckedExpressionCfg` string lowering | Allocates a string in `ValueStore` and stores its handle payload in the instruction immediate | Produce a literal-table identity, then bind it to a fresh store at runtime admission |
| `CheckedAggregateLayouts` | Assigns layout identities to one store and checks its arena identity | Reconstruct bindings from checked types in each fresh execution owner |
| `CheckedTypeGraph` | Owns cyclic type nodes and derived canonical representatives | Validate decoded nodes and recompute representatives through the same owner used by source capture |
| `CheckedFunctionTables` and CFG views | Own numeric vectors but expose borrowed pointer-bearing ABI views | Preserve numeric data; construct views only after final storage placement |
| `cpp_product_runner.cpp` | Lowers source and then binds hosts, execution policy, scheduler, and resources | Accept one admitted immutable program regardless of its source producer |

In particular, copying `VjCppScalarCfgProgramViewV2`, a `VjValue` payload, or a
layout owner's arena identity to disk is invalid. Those records are not a wire
format. Globals are initialized by execution; their final application values
must not become the next process's initial state.

## Mature mechanisms and selection

The research sources are pinned by commit and SHA-256 in
`../plan/evidence/cpp-checked-artifact-design-2026-10-04/official-source-identities.json`.

| Mechanism | Problem solved and cost | VJ decision |
|---|---|---|
| [Go action/output cache](https://github.com/golang/go/blob/6f5c275ebdc454197fff5f1496521c8f81e20eef/src/cmd/go/internal/cache/cache.go) | Separates the identity of a repeatable computation from the digest of its output; input hashing and disk storage cost work | Use distinct input and payload digests; do not use mtime as proof of unchanged source |
| [Go build action identity](https://github.com/golang/go/blob/6f5c275ebdc454197fff5f1496521c8f81e20eef/src/cmd/go/internal/work/exec.go) | Includes toolchain, compilation settings, input files, and dependency build identities; conservative changes miss the cache | Include the compiler/checker and host contract plus the complete static graph and resolution inputs |
| [V8 serialized code validation](https://github.com/v8/v8/blob/25f453581b58b3fe13111b2ac148b66ef360b27c/src/snapshot/code-serializer.cc) | Checks version, flags, source identity, snapshot compatibility, payload length, and configured checksum before deserialization | Validate the header and compatibility before decoding; require payload digest checking unconditionally |
| [Node module compile cache](https://nodejs.org/api/module.html#module-compile-cache) | Reuses compilation between processes; creation can slow the first load and reuse is version constrained | Measure empty-cache publication overhead and valid-artifact admission separately; disclose the pinned Node version and enabled mechanism |

Select a checked-program artifact with a shared execution admission owner.
Do not serialize AST/semantic pointer graphs or machine code in the first format.
AST serialization retains frontend coupling; machine-code serialization adds
target features, relocations, code-memory ownership, and per-policy differences.
Neither is required to establish correct ordinary checked-program reuse. The
selected format still pays runtime binding and policy-specific compilation on
every process. Revisit that cost only after measuring it.

## Ownership and data flow

The intended source path is:

`source snapshot -> complete static checks -> immutable CheckedProgramData -> execution admission -> selected C++ policy`.

The intended artifact path is:

`current input snapshot + artifact -> identity/format/program validation -> immutable CheckedProgramData -> the same execution admission -> selected C++ policy`.

`CheckedProgramData` owns numeric function tables, initialization ordering,
global storage declarations, closure capture tables, function names and
signatures, type nodes and roots, host identity mappings, and literal bytes.
Its IDs are internal to one program and are not addresses or process handles.
Both producers finish validation before publishing this immutable object.

`ExecutionProgram` owns a fresh value store, rooted literals, type/layout
bindings, execution-facing tables, and their borrowed ABI views. Runtime binding
translates literal IDs into fresh handles once, preserving current hot instruction
semantics without a new constant-table lookup per execution. The source producer
must emit literal IDs too; retaining handle-bearing source tables as a second
permanent representation would defeat the ownership replacement.

The runtime, scheduler, host services, and compiled code borrow from this stable
execution owner. They are destroyed before it. Its storage does not move after
views or callbacks are published. No task, listener, connection, native resource,
process environment value, mutable global value, or GC state is persisted.
Initializers execute exactly once per new program invocation in the admitted
dependency order, before the entry point.

## Complete checking and input identity

An artifact is eligible only when its producer completed static checking of the
entire transitive static-import graph, including functions excluded from the
executable closure. The manifest includes every checked module, not only emitted
functions. Reuse preserves that result for identical inputs; it does not defer
errors until an uncalled body executes.

The first implementation is a local compiler-managed cache, not an arbitrary
source-free executable distribution interface. Checksums detect corruption; they
are not cryptographic proof that an arbitrary file was produced by the checker.
Use the ordinary local compiler trust boundary, validate decoded program data,
and never describe a boolean `checked` marker as independent semantic proof.

The input digest covers exact module contents, canonical identities, resolved
static edges, entry selection, package/dependency/export manifests, resolver
roots and configuration, language/checker flags, compiler identity, checked-CFG
schema, and host/type contract identity. Current absolute source roots are part
of identity; portable relocation is not selected. The initial producer identity
may conservatively include the entire executable digest, which prevents sharing
between different builds even if their program schemas match. Shared ownership
does not require cross-build cache compatibility.

Import resolution must be replayed against current resolver inputs, including
candidate precedence and shadowing. Hashing just the previously resolved file
list is insufficient: a newly created higher-priority candidate can change an
unchanged importing module's meaning. Missing files, changed manifests, changed
resolution, and changed unchecked bodies invalidate reuse. Exact source hashes
must be taken from the bytes used by compilation, not a second later read.

Before admission, verify that all recorded inputs still match the compilation
snapshot; if they changed during acquisition, discard that attempt and retry
through the same source owner with a bounded retry limit. Exhaustion reports an
unstable-input error before user effects. This defines a snapshot boundary; it
does not promise atomic snapshots across concurrently modified arbitrary files.

## Format and admission invariants

Use explicit fixed-width integers and byte lengths with a defined byte order,
not `sizeof`/`memcpy` dumps of C++ structs. A versioned header identifies schema,
producer/semantic/runtime contract, input digest, payload size, and payload digest.
Sections encode module identity metadata, literal bytes, type nodes/roots,
functions and signatures, globals, initializers, captures, and host mappings.
Reserved fields have defined zero values. Unknown versions or opcodes are rejected.

Validate before allocating according to decoded counts: checked arithmetic,
section bounds, nonoverlap, representable counts, total allocation budget, and
all cross-section indices. Derive explicit limits from the production admission
owner and include them in compatibility identity. Do not invent a permissive
artifact-only limit or use native recursive decoding for cyclic types.

The common program verifier checks CFG structure, block and SSA identities,
operand/result/storage types, phi predecessor coverage, dominance, function and
host call signatures, capture ranges/modes, globals and initializer references,
literal references, type graph shape, and nominal identity consistency. It must
validate source-produced data too. Reconstruct canonical type equivalence,
layout mappings, liveness including edge-specific phi uses and suspension spills,
and safepoint/root metadata through their existing owning algorithms. Persisting
derived liveness as an unchecked assertion is not selected.

Decode into unpublished owners. On any rejection, destroy them before starting
hosts or application initializers. A missing, stale, incompatible, malformed,
or unreadable optional cache entry returns to normal source compilation. An
actual source/checking/runtime failure remains an error and is not hidden by a
cache retry. Publication failure leaves the correctly compiled application usable
and reports an optional-cache failure through the defined diagnostic owner.

## Publication and concurrency

Publish only after complete checking, lowering, common verification, and input
identity validation. Write a unique temporary payload in the destination
directory, close it, then atomically publish the immutable content-addressed
payload before its input-to-output entry. Readers verify bytes rather than trust
file size or status markers. Interrupted publication is a cache miss, never a
partially admitted program.

Concurrent producers may duplicate compilation; they may not mutate a published
payload or replace another process's open owner. Cleanup cannot remove a reader's
live in-memory data. Start with local-filesystem support and explicit rejection
or disabled caching where publication guarantees cannot be established. Do not
add detached publication workers or reuse the legacy prepared-image machinery.

## Replacement order and required gates

1. Introduce immutable checked program data and one common validator. Replace
   source string-handle lowering with literal IDs and runtime binding. Preserve
   the ordinary source behavior and all five strategy flags. This stage owns no
   file cache and cannot claim warm performance.
2. Split the runner into source production and shared execution admission. Source
   and future decoding use the same types, layouts, globals, initializer order,
   host binding, liveness, and resource teardown. Delete replaced private owner
   fields and constructors after their callers migrate.
3. Implement strict encode/decode and complete input identity with no application
   effects. Verify exact round trips, recursive types, aliases, closures, strings
   with embedded NUL/non-ASCII bytes, initializers, host identities, and errors.
   Cover corruption, oversized/overlapping sections, integer overflow, invalid
   references, incomplete type graphs, and invalid CFGs.
4. Integrate selection and atomic publication into ordinary `vj run app.vj` for
   every C++ build strategy. `--no-cache` bypasses both read and publication;
   read-only mode does not create files. Gate changed uncalled bodies, transitive
   imports, shadowing, manifests, compiler/host identity, deleted inputs,
   interrupted writes, concurrent producers/readers, and unstable source capture.
5. Rebuild all five products and run ordinary semantic/lifecycle/application
   gates. Compare cold source, empty-cache publication, and valid-artifact startup
   separately against the pinned Node version's normal supported modes. Retain
   first valid response, complete readiness, CPU, RSS, throughput, p95, all rounds,
   and exact artifact/input identities. Include production-path diagnostic proof
   of reuse separately from uninstrumented scored runs.

The desired benefit is avoiding repeated frontend checking/lowering for identical
inputs. Source validation, decoding, canonicalization, binding, policy compilation,
and publication can offset that benefit. No latency reduction is estimated or
claimed until the equivalent matrix measures those owners. Cold-source regression
and request-performance regression are independent rejection conditions. Default
build/installation and broader workload qualification remain separate gates.

Rust sources, Cargo manifests, and Rust FFI are outside this implementation.

## Post-literal source audit: aggregate identity remains process-bound

Status: source inspection of the current literal-owner generation during its
fixed three-profile comparison. The following replacement boundary is not yet
implemented and has no warm-start score.

`CheckedSourceProgram::lower_impl` still constructs a program with a fresh ValueStore,
binds `CheckedAggregateLayouts`, and feeds the resulting numeric layout IDs into
`CheckedExpressionCfg` before lowering functions. `CheckedAggregateLayouts::bind`
assigns IDs starting at `values.aggregate_layout_count()` and stores the arena
identity; its lookup rejects another arena. A deterministic fresh empty store
may happen to reproduce the same numbers, but that is not an explicit portable
program identity contract.

The IDs reach more than one execution-facing field:

- Record and array primitive instructions carry a bound layout in `local_slot`.
- Variant and other aggregate host operations carry their completion identity in
  `host_result_type_index`, whose meaning depends on the host operation.
- Optional-array identities are currently encoded as the bound layout plus six;
  primitive optional identities use their separate reserved numeric values.
- Host completion for array, nominal and enum contracts also uses bound layouts.

A blanket integer rewrite would corrupt ordinary local slots, host result types,
or primitive optional identities. Literal ownership replacement alone therefore
does not make the current function tables directly serializable. The current
public views still borrow table and instruction pointers; they are execution
views, not artifact payloads.

The common immutable program owner must express these references in program-local
namespaces and validate their opcode/host-contract roles. Aggregate references
must resolve through checked graph nodes or a validated program layout table;
primitive optional identities must remain distinguishable from aggregate
references. Source lowering and artifact decoding must publish the same admitted
representation. Do not introduce a second persistent handle-bearing source lane.

The fresh execution owner binds checked types and aggregate descriptors to its
ValueStore, then constructs execution instructions with translated layout and
literal references before publishing ABI views. Combine this binding with the
existing literal admission boundary rather than adding per-request layout
lookups or scattered backend-specific relocation switches. Runtime binding must
cover record/array primitives, variants, optional arrays, and aggregate host
completion; unknown reference roles reject before hosts or initializers start.
Views borrow only stable final storage and die before that storage and ValueStore.

Required checks include fresh stores with different arena IDs and preexisting
layout counts, recursive arrays/records and canonical array equivalence, nullable
arrays and variant payloads, aggregate host completions, malformed reference IDs,
and byte-identical immutable data across source and decoded admission. These are
future replacement acceptance conditions, not tests executed by this audit.
The expected capability is correct ordinary checked-program reuse; its startup
benefit remains unknown until empty-cache and valid-artifact paths are measured
separately on all five C++ policies. Rust remains outside this work.
