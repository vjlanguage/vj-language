# VJ `run` Startup Rebuild Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-22
Status: Active hard requirement

## Objective

`vj run app.vj` must have a startup path comparable to Node.js for ordinary
source applications. The requirement is not satisfied by a faster benchmark
after manually preparing an image. The default command must make the cheapest
correct decision available from the source and its persistent artifacts.

The target is a VJ-specific combination of proven ideas:

- Node/V8: parse and compile only the module/function needed now; persist code
  cache keyed by source and compiler identity.
- Go: cache independently compiled packages and export/interface data; build
  only the invalidated dependency closure.
- Rust: preserve incremental compilation data and invalidate by precise inputs,
  not by a global build timestamp.
- Java CDS/AppCDS: restore immutable class/module metadata from a relocatable
  archive; do not replay setup work that the archive already represents.
- Lua: allow a precompiled chunk to be loaded directly while keeping source
  and compiled forms semantically interchangeable.
- Zig: keep build/cache identity and allocation/resource costs explicit.

These sources establish the design direction: Node's module cache and V8 code
cache, Go's content-aware build cache, Rust incremental compilation, Java
class-data sharing, and Lua precompiled chunks. They are not permission to
copy incompatible runtime semantics.

## Cross-language implementation evidence (2026-09-23 refresh)

The relevant implementation mechanisms are distinct and must not be collapsed
into a generic "snapshot" feature:

| System | Concrete mechanism | VJ lesson | Primary source |
|---|---|---|---|
| Node.js 26.10 / V8 | Per-module in-memory V8 code cache persisted on process exit; cache entries are runtime-version-specific. Startup snapshots restore a captured heap, but the documented snapshot currently admits a single entrypoint and not additional user-land modules unless bundled. | Keep code-cache and restored-runtime-state as separate artifact classes. Treat first-use source work and prebuilt snapshot admission as distinct paths; do not claim a source graph is snapshotted when only dependencies or interfaces are cached. | [Node module compile cache](https://nodejs.org/api/modules.html); [Node startup snapshots](https://nodejs.org/dist/latest/docs/api/all.html) |
| Go toolchain | Build actions form a dependency graph. Build IDs contain an action/input identity and an output-content identity, so a package can be reused only when its inputs name the same action and its output is known. | VJ cache validity must bind compiler inputs, module API dependencies, and artifact bytes; cache planning and execution should be one action graph rather than two CLI invocations that rediscover and compile the same graph. | [Go build IDs](https://go.dev/src/cmd/go/internal/work/buildid.go); [Go build actions](https://go.dev/src/cmd/go/internal/work/action.go) |
| rustc | Persisted query dependency graph and query results use red-green validation; unchanged queries can remain green, and cache promotion prevents reusable results from disappearing across sessions. | VJ currently has module-level fingerprints, but not a persisted frontend query graph. Module fingerprint reuse does not eliminate repeated entry parse/semantic work across producer subprocesses. | [rustc incremental compilation](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation.html); [incremental cache detail](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation-in-detail.html) |
| HotSpot Java | CDS/AppCDS memory-map runtime-format class metadata as read-only shared archive data across processes. | A prepared VJ artifact should be loadable in its consumption format and avoid rebuilding runtime metadata; do not serialize process-local handles or assume a code cache equals initialized process state. | [Oracle CDS/AppCDS](https://docs.oracle.com/en/java/javase/25/vm/class-data-sharing.html) |
| CPython | `.pyc` cache records source identity using timestamp/size or checked content hash; checked hash mode validates source before accepting bytecode. | Preserve fail-closed source/compiler/ABI validation while making the accepted artifact boundary explicit. Never suppress validation just to avoid a rebuild. | [Python bytecode invalidation](https://docs.python.org/3/library/py_compile.html) |
| Lua | `luac` emits precompiled chunks loadable by the VM; the official manual explicitly distinguishes faster loading from faster execution. Binary formats are version/representation dependent. | VJ bytecode removes frontend work but does not itself prove faster steady-state execution, safe heap restoration, or ABI portability. Report each claim separately. | [Lua compiler](https://www.lua.org/manual/5.3/luac.html); [Lua 5.5 binary chunks](https://www.lua.org/manual/5.5/manual.html) |

These references are primary project documentation/source, not benchmark
claims about VJ. They establish mechanisms and constraints; conclusions about
VJ below are inferences checked against the current producer implementation.

## Confirmed duplicate-work root cause (2026-09-23)

The imported-application producer currently launches `run --prepare-module-cache`
and then `exec`s a fresh `run --prepare-entry-cache` process. The first pass
loads/parses/analyzes the graph and calls
`run_materialize_module_bytecode_cache`. The second process repeats source
loading and semantic analysis, then calls the same materializer again before
linking. In the profile-only lane, `run_materialize_module_bytecode_cache`
deliberately forces every admitted module dirty so the selected startup
function body set is represented in every published module artifact. The
observed VJBlog producer consequently rebuilt the same 51 project modules in
both stages (the second materialization reported 51 rebuilt modules and about
2.78 seconds). This is not cache corruption or an invalidation false positive:
it is two separate producer actions with different output requirements and no
shared compiler session/artifact handoff.

Do not fix this by weakening module artifact validation or by skipping the
second materializer based only on an environment flag. The entry pass still
needs a valid AST/module graph for dependency linking and manifest publication,
and the current module manifest does not attest which profile-selected function
bodies are present. The proper owner-level correction is one producer action
that retains its validated graph, compiles/publishes module artifacts once,
links the entry from those authenticated artifacts, and publishes the final
entry/image manifest in the same process. Its acceptance evidence must show:

1. one source parse/semantic analysis for the producer generation;
2. each dirty module compiled and published at most once;
3. profile-selected body presence verified from the serialized artifact, not
   inferred from a path or a producer flag;
4. entry linking consumes the exact artifact generation written by that pass;
5. source edit, compiler/ABI mismatch, corruption, and concurrent producer
   tests still fail closed;
6. the foreground listener reaches readiness before detached producer work;
7. the following ordinary `vj run app.vj` selects the source-free product and
   records which startup phases were actually skipped.

Until those checks pass, cold startup, producer compilation cost, and warm
source-free startup remain three separate metrics and RUN-REBUILD-009 remains
open. The warm-cache win does not credit the empty-cache or producer path.

## Single-process producer correction and runtime evidence (2026-09-23)

The profile-gated producer now retains the first preparation process's parsed
source, semantic analyzer, and module loader through entry linking. It no longer
execs a second `vj run --prepare-entry-cache` process, which had repeated both
frontend analysis and module-cache materialization. Profile-only mode still
forces the necessary profile-aware module artifact generation once; no cache
validity checks were weakened. The producer keeps its publication lock through
module artifact publication, entry relink, and startup-image/manifest writing.

Evidence on the isolated VJBlog source clone with a ReleaseFast binary:

- The producer log has exactly one source parse, one semantic analysis, one
  module-cache plan, and 51 rebuilt project modules with no duplicate module
  path. It published the entry cache plus linked and prepared startup images.
- A focused imported-source selector test passed the new single-frontend,
  single-plan, unique-rebuild, and following source-free selection assertions.
  The test process later failed in its separate native-control phase because
  the host lacks the target-matched libsodium archive; this is an environment
  limitation, not a pass of that final native gate.
- With a fresh run-cache directory, the source-cold VJBlog trace reached
  `listener.ready` at 419.917 ms and proved the entry performed source parse,
  semantic analysis, IR, and bytecode generation. The first `/health` request
  returned HTTP 200 (37.3 ms measured client-side in one diagnostic request).
- The following ordinary invocation restored the prepared state, reached
  `listener.ready` at 22.759 ms, and emitted no source parse, semantic, IR, or
  bytecode-generation event. `/health` returned HTTP 200 (16.4 ms in one
  diagnostic request).

This is real source-cold versus prepared-startup evidence for one VJBlog graph,
not a Node parity claim: a current same-graph Node control, repeated rounds,
Linux acceptance, and the full server/database/concurrency matrix remain open.
The current source-cold trace also shows that the compiler frontend itself is
not the dominant remaining interval: parse is 0.337 ms, semantic analysis
24.627 ms, IR 0.580 ms, and bytecode 0.068 ms, while listener readiness is
419.917 ms. The next root-cause target is the VM/source-entry work between
`vm.execute.begin` and `listener.ready`, measured without the long-lived
server's shutdown-inclusive top-level duration. The startup trace already
contains the exact event boundary; instrument and optimize that owner rather
than further shrinking lexer or bytecode-emitter timings.

## Reachable semantic type materialization (2026-09-23)

The semantic interface-pack loader now performs a structural boundary/reference
scan before module selection, records each module symbol's type roots, then
materializes only the transitive type closure reachable from the selected
entry/import modules. Unselected type records remain structurally checked for
truncation and out-of-range references, but their `Type` objects and decoded
bodies are not allocated. This preserves fail-closed artifact validation while
avoiding full type-graph hydration when an application pack contains unrelated
modules.

Observed on one ReleaseFast VJBlog source run, the application pack selected 27
of 85 modules and materialized 1,583 of 2,750 type records; the installed
standard-library pack selected all 85 modules, so it did not benefit. This is
evidence of avoided allocations/body hydration, not yet an end-to-end startup
speedup: the semantic aggregate cold/warm/corruption regression has not passed
after the change. Keep this optimization provisional until that gate passes and
a repeated same-graph benchmark demonstrates a meaningful wall-clock gain.

Compiler compatibility now uses an explicit build-profile contract (Debug,
ReleaseFast, ReleaseSafe, or ReleaseSmall) instead of using an absolute
producer path as an accidental build-flavor discriminator. The run-cache ABI
was advanced with this identity change. This should make an unchanged profile
relocatable while keeping different optimization profiles incompatible; it is
not accepted until the aggregate relocation test proves both properties.

## Non-negotiable architecture

### 1. Three products, three contracts

`vj run` must select exactly one of these products:

1. `source-fast`: source entry plus authenticated interface metadata; compile
   only the entry and first-use implementation owners.
2. `bytecode-cache`: authenticated relocatable bytecode/module artifacts;
   restore them without parsing or semantic analysis.
3. `startup-image`: authenticated post-initialization state plus code and
   immutable metadata; restore it without replaying compiler or module setup.

The current implementation must not silently mix these products. A source run
must not wait for a cache producer, and a cache run must not fall back to source
compilation after accepting a valid artifact.

### 2. Separate interface from implementation

Every module has two independently authenticated records:

- interface/export record: names, types, signatures, dependency API hashes;
- implementation record: bytecode, constants, relocation data, lazy-body map,
  debug/source identity, and optional retained IR.

Importing a module requires its interface record. Executing a function requires
its implementation record. An interface-only record must never be compiled as
if it were an implementation, and a missing implementation must produce one
precise owner action instead of reparsing the complete graph.

### 3. Cache identity is content and toolchain based

The cache key must include:

- canonical source identity and content hash;
- direct dependency interface hashes and transitive closure digest;
- language/stdlib ABI;
- compiler/runtime version and target triple;
- bytecode/IR serialization version;
- optimization and debug policy;
- native capability and FFI ABI identity.

Mtime and file size may accelerate probing but cannot prove validity.

### 4. Cold source never performs whole-graph compilation

The first source process may parse and analyze the entry module and imported
interfaces. It must not eagerly compile every implementation module merely to
prepare a future cache. Cache production is a background or explicit build
operation and cannot delay listener readiness.

### 5. First-use compilation is a compiler service, not a fallback parser

When a function owner is missing, the runtime submits one canonical module
compile job. The job reuses the authenticated interface graph, parses the
owner source once, materializes only the requested body set, publishes one
immutable implementation artifact, and wakes all waiters. No compatibility
loader, duplicate source loader, or per-function reparse is allowed.

### 6. Snapshot contents are immutable and relocatable

Startup images may contain immutable metadata, bytecode, constants, and
precomputed dispatch/index tables. They must not contain process-local file
descriptors, sockets, database connections, thread IDs, pointers into an old
heap, or replay-only side effects. Process-local resources are restored through
an explicit handoff after image admission.

## Deletions required

The following are classified as architectural debt, not extension points:

- whole-graph source prehydration on the ordinary `run` path;
- cache producers launched synchronously from listener readiness;
- duplicate semantic/source loaders for the same canonical module;
- serialized JSON transport as a required boundary for typed request/response;
- sentinel and `any` APIs in new canonical standard-library paths;
- per-function source recompilation when the owning module artifact is absent;
- global cache invalidation on unrelated module changes;
- fallback from an accepted artifact to source after partial validation;
- public API aliases that preserve obsolete ownership or error semantics.

Each deletion requires a focused replacement and a negative test proving the
old path is no longer selected.

## Execution order

1. `RUN-REBUILD-001`: inventory every `vj run` artifact-selection branch and
   classify it as source-fast, bytecode-cache, startup-image, or obsolete.
2. `RUN-REBUILD-002`: define one cache manifest and identity verifier shared by
   semantic interfaces, bytecode modules, IR, and startup images.
3. `RUN-REBUILD-003`: implement authenticated package/interface loading with no
   source fallback after successful admission.
4. `RUN-REBUILD-004`: make source-fast compile only the entry and first-use
   owners; move all broad materialization behind `vj prepare`/`vj build`.
5. `RUN-REBUILD-005`: replace duplicate lazy-provider compilation with one
   per-module compiler-service job and waiter table.
6. `RUN-REBUILD-006`: make bytecode artifacts directly mmap/loadable and remove
   redundant metadata scans on the hot startup path.
7. `RUN-REBUILD-007`: make startup-image restore a true state boundary with
   explicit process-local handoff.
8. `RUN-REBUILD-008`: delete obsolete branches, compatibility fallbacks, and
   unreachable cache formats.
9. `RUN-REBUILD-009`: compare default `vj run app.vj` with Node using the same
   cold process, warm process, module graph, first request, memory, and failure
   cases.

## Acceptance gates

- Empty-cache `vj run app.vj` does not compile unrelated modules.
- A valid bytecode cache performs zero source parse and zero semantic analysis.
- A valid startup image performs zero compiler work and zero replay of cached
  module initialization.
- Editing one leaf invalidates only the leaf and its true API dependents.
- Concurrent first-use requests compile an owner once and all receive the same
  published artifact.
- Cache corruption, compiler mismatch, ABI mismatch, and source edits fail
  closed and select the documented source-fast path.
- The default command is benchmarked against Node without a prepared-image
  special flag and without a VJ-only warmup step.

## Current measured evidence (2026-09-23 refresh)

ReleaseFast measurements were collected on the Apple-silicon macOS host with
Node v24.14.1. Workload: one `GET /health`, concurrency 1, fresh server
processes, isolated temporary databases. The normal source lane explicitly
disables adjacent artifacts and run-cache reuse to measure the empty-artifact
source path. Each group has only three rounds, so these are diagnostic medians,
not release-grade distributions. The Node control is a lightweight service
with three routes; VJBlog registers its full API route graph. The ratio is not
an equivalent-application or language-only comparison.

| Lane | Artifact actually evidenced | External time to first health | Listener-ready | RSS |
|---|---|---:|---:|---:|
| VJ source-cold (3 rounds) | source compiler; source phase banner present | 293.6 / 300.4 / 306.6 ms (median 300.4) | 245.0 ms (one traced diagnostic) | 65.6-66.0 MiB |
| Node lightweight control (3 rounds) | Node process | 106.3 / 56.9 / 55.3 ms (median 56.9; first is warm-up) | not instrumented | 67.2 MiB |
| Current-source prepared image (2 rounds) | prepared state restored | 57.4 / 51.0 ms | 22.4 / 21.3 ms | 75.1 / 73.2 MiB |
| VJ no-import source script (3 direct launches) | source compiler; adjacent/run caches disabled | 50 / 20 / 20 ms (median 20) | n/a | not measured |
| Node `-e` no-import control (3 direct launches) | Node process | 20 / 30 / 20 ms (median 20) | n/a | not measured |

The VJ cold source CLI output reports parse 0.31-0.37 ms, semantic-pack load
18.5-19.0 ms for 85 modules, semantic analysis 24.3-24.8 ms, IR 0.61-0.73 ms,
and bytecode emission 0.08-0.09 ms. In a traced round, `vm.top-level.run`
spanned 245.2 ms before listener readiness. A separate mutex-instrumented
function profile attributed about 128 ms inclusive to
`buildBlogApiApplication`, including about 88 ms to read-route registration;
these parent/child timings overlap and profiler overhead means they are owner
clues, not additive or uninstrumented costs. The current source-cold gap is
therefore dominated by work after the frontend, not by tokenization or bytecode
emission.

This is not a universal `vj run` startup deficit. A direct ReleaseFast run of
`examples/demos/hello.vj` with both persistent caches disabled took 50 ms on the
first process and 20 ms on the next two; parse, semantic analysis, IR, and
bytecode were each below 0.6 ms. Three `node -e 'console.log("ok")'` controls
took 20, 30, and 20 ms. This small control is not a statistically paired
language benchmark, but it narrows the problem: the launcher and ordinary
source compiler can already start a small VJ program in Node's process-startup
range. The ~300 ms VJBlog result is application/framework/module-graph work,
not a uniformly slow lexer/parser/compiler. The Node VJBlog control currently
registers only three routes while VJBlog registers its full API graph, so it
cannot identify how much of the remaining gap is VJ runtime versus extra app
work.

The current-source prepared image was built from the working tree in an
isolated benchmark root in two independent runs. Preparation took 10.73 and
12.97 seconds (offline build cost, not included in process readiness). Both run
traces contained
`module.initialize.skipped`, `startup.state.restore` (0.73 ms),
`startup.restore.application`, and `listener.ready`; it contained no source
parse/semantic/IR/bytecode events. This validates the snapshot restore boundary
and demonstrates a 51-57 ms process-to-health path once an image already exists.
It does not solve first-run `vj run app.vj`: ordinary source execution must
still reach readiness before this image can be prepared, and the prepared lane
is not an allowed substitute for empty-cache acceptance.

Previous measurements in this document that claimed 627-758 ms source startup
or 158-159 ms warm-image startup used earlier harness/artifact states and are
superseded by these fresh isolated runs. Separately, earlier prepared-image
labels inferred from `startup.image.prepared.mmap` alone were invalid: that
event can describe a rejected selector probe. The runner now requires a state
restore event to classify prepared admission. Preserve those older results as
history only; do not use them in a current comparison.

The highest-value runtime owner to inspect next is application bootstrap and
route registration: VJ builds the production route graph through multiple VM
batch-registration functions, while the Node control registers only three
routes. First add same-graph Node coverage and uninstrumented route-builder
counters; then compare a single publish/append transaction against the current
per-group persistent route updates. Keep `RUN-REBUILD-009` open until source-cold
startup, first health, memory, and failure behavior are measured on equivalent
application graphs and the default command approaches the Node result without
a prior manual prepare/warmup.

## Research sources

- [Node module caching](https://nodejs.org/api/modules.html)
- [Node module compile cache](https://nodejs.org/download/release/v22.14.0/docs/api/module.html#module-compile-cache)
- [V8 improved code caching](https://v8.dev/blog/improved-code-caching)
- [V8 custom startup snapshots](https://v8.dev/blog/custom-startup-snapshots)
- [Node.js startup snapshot and code-cache behavior in single-executable applications](https://github.com/nodejs/node/blob/main/doc/api/single-executable-applications.md)
- [Node.js built-in startup snapshot bootstrap](https://github.com/nodejs/node/blob/main/lib/internal/bootstrap/node.js)
- [Go build cache](https://go.dev/cmd/go/)
- [Cargo incremental compilation](https://doc.rust-lang.org/cargo/reference/profiles.html)
- [Java CDS/AppCDS](https://docs.oracle.com/en/java/javase/25/vm/class-data-sharing.html)
- [Lua precompiled chunks](https://www.lua.org/manual/5.3/luac.html)

## Fresh direct-source verification — 2026-09-23

### Follow-up source-cold trace and owner split — 2026-09-24

The ReleaseFast source lane was rerun after the current worktree changes with
three untraced `/health` launches, one request each, concurrency 1, and the
same isolated database/runtime setup. All three returned HTTP 200 and exited
cleanly. Spawn-to-first-health was 385.2, 374.8, and 370.6 ms (median 374.8
ms); RSS was 161.9-162.2 MB. Each run selected `source-compiler` with an
authenticated 27-module semantic pack plus 50 source interfaces prepared for
the entry. Those preparation and semantic-analysis stages were stable at
69.45-70.06 ms and 88.20-88.68 ms respectively; source parse was 0.31-0.32 ms,
IR 0.59-0.65 ms, and bytecode 0.08-0.10 ms. The VM reported 262.3-270.9 ms.
This is current-worktree evidence, not a paired before/after or equivalent
Node comparison.

One separately traced run reached listener readiness at 328.3 ms and first
health at 378.1 ms, with 699 trace events. It reported 225 lazy-body
materialization events spanning entry initialization, configuration,
database/schema validation, route/middleware dispatch, and first-request
handling. The app's own markers placed validation at about 44 ms and route
registration at about 113 ms from its local start marker. These are traced,
instrumented diagnostics: per-body event emission serializes through a process
mutex and flushes the trace stream, and event durations overlap. They must not
be summed or treated as normal latency. The trace does establish that a large
number of distinct bodies are genuinely first-used before or during the first
request; it does not establish that every materialization is avoidable.

The source-interface preparation owner was rechecked in `src/main.cpp`.
`run_prepare_source_interfaces_before_entry()` walks and parses 50 project
interfaces in dependency order because the application semantic pack is not
available in this source lane. The current 69-70 ms is therefore a real
producer-boundary gap, not a repeated parse hidden in the earlier admission
probe (that duplicate probe was already removed). It cannot be removed by
turning off interface checks: the entry needs those imported declarations for
semantic analysis. The architectural correction is to make the authenticated
application interface pack the default compiler input when valid and to ensure
the normal `vj run app.vj` artifact path consumes it without a hidden
full-graph source-interface pass.

The trace also sharpens the runtime boundary. CLI frontend and VM construction
reach `vm.execute.begin` at about 100 ms; `vm.create` is 0.62 ms. The remaining
pre-readiness work is not runtime/library registration overhead in general:
it consists of executed VJ config/validation/route-builder code, VM calls and
container operations, plus deferred function-body publication requested by
those real calls. The first request itself begins after `listener.ready`, so
its body materialization must be optimized separately from process readiness.
The next runtime work must attribute time to actual executed bodies/opcode
classes without a mutex-and-flush event per function, then compare identical
route and middleware graphs against Node. Do not eagerly materialize every
body or drop routes/validation as a shortcut.

The untraced and traced lanes are intentionally kept distinct. The key
conclusion is owner-level, not a performance claim: source-interface artifact
admission is the direct compiler-side opportunity; route/bootstrap VM work is
the direct runtime-side opportunity. Both remain open against the hard Node
startup requirement.

### 2026-09-24 follow-up: source path-resolution hypothesis rejected; default lane still needs identity evidence

The current ReleaseFast binary was rebuilt and the source-cold `/health` lane
was rerun for three launches. All returned HTTP 200 and exited cleanly. The
source-interface preparation phase remained 36.53-40.22 ms (median 36.74 ms),
with 50 modules and 112 edges; one-phase semantic analysis was 56.43-60.44 ms,
and listener readiness was 329.18-347.01 ms. This agrees with the earlier
source-cold range and does not establish a faster end-to-end result.

A proposed source-edge optimization that removed a canonical-path probe before
`module_loader_load()` was tested against this profile. It did not reduce the
measured edge-scan/interface time, so that patch was reverted rather than
credited as an optimization. The current profile shows dependency module load
accounting at only 0.025-0.028 ms while edge-scan time is about 35-37 ms; the
remaining cost is not explained by a simple duplicate-resolution claim. The
next investigation must split AST dependency enumeration, path resolution,
source reads/parsing, and semantic-interface publication inside the edge walk
before changing that owner again.

The actual default `vj run` lane was also sampled for three runs. It emitted no
`source.parse` or `semantic.analysis` event, mapped a prepared-image candidate,
and reached its internal `listener.ready` event in 53.98-70.17 ms; all health
responses were HTTP 200. However, the benchmark classified all three as
`unverified`: the trace did not contain the selector's accepted-artifact
identity, and mmap alone is deliberately insufficient because a candidate can
be rejected. The first external-ready measurement was also an outlier at
1163.64 ms while the next two were 164.14 and 161.54 ms, despite internal
listener readiness near 54 ms in all three. Therefore these runs are evidence
of a frontend-free default path, but not yet evidence of which product was
accepted or a reliable external-startup distribution. Add an explicit
post-validation artifact-selection trace at the selector owner and reconcile
the first-request/health-probe timing before using default-lane numbers for a
Node parity claim.

The source-cold trace remains the more actionable product gap: roughly 300 ms
inside VM top-level startup after frontend work, while the frontend-free default
path is much faster. Existing per-function lazy materialization still occurs
on the startup path, and application markers put required route registration
at roughly 124 ms. This narrows the next performance owner to startup
call/body materialization and route graph construction, while retaining the
complete VJBlog route, middleware, and database-readiness semantics. No
Node-parity claim is made from these measurements.

### Seven-round VJBlog readiness control and VJ owner trace — 2026-09-23

Two isolated seven-round ReleaseFast runs used the existing VJBlog baseline
runner, a newly provisioned temporary database per run, one `GET /health`
readiness request, concurrency 1, and startup tracing disabled for the latency
measurements. The VJ source lane disabled adjacent-artifact selection, run-cache
reuse, and automatic image publication. Every child returned HTTP 200 and
exited 0 without forced shutdown.

| Control | Observed execution | Time to first healthy response | Median RSS |
|---|---|---:|---:|
| VJ | `source-compiled`, authenticated 85-module dependency image plus compiled source entry | 284.5, 285.5, 286.1, 286.3, 293.2, 293.8, 296.5 ms (median 286.3 ms) | 65.6 MiB |
| Node | Node process running the checked-in VJBlog Express control | 54.7, 54.7, 59.8, 59.8, 60.5, 61.8, 101.7 ms (median 59.8 ms) | 67.1 MiB |

This is a VJBlog readiness-path comparison, **not** an identical application
graph or language-only benchmark. The Node control currently registers only
the health, metadata, posts, and 404 routes; VJ executes the complete VJBlog
API route graph and its configuration/validation path. The runs share the
isolated database/schema and externally observed health contract, but the
route graph and boot work differ. The first Node round is also a startup
outlier. Do not state a 4.8x language-runtime deficit from this pair.

One separate traced VJ source run completed first health in 296.9 ms. It
reported parse 0.35 ms, semantic-pack load 18.5 ms, semantic analysis 24.4 ms,
IR 0.61 ms, and bytecode generation 0.08 ms. `vm.top-level.run` lasted 249.1 ms;
the runtime reached `listener.ready` at 247.8 ms. The VJ application markers
reported validation completion at 28 ms after validation began, read-route
registration at 83 ms after app construction began, auth routes at 85 ms, and
mutation-route registration at 92 ms. The same trace emitted 225 lazy-body
materialization events through the first health request. Of those, 133 occurred
before `listener.ready` (57.5 ms summed reported duration) and 205 occurred
before `startup.request.first.complete` (68.0 ms summed reported duration).
Those sums are diagnostic only: trace writes and function-level events perturb
the observed path, entries can overlap application work, and they are not
release-performance measurements.

The evidence changes the next owner question. Parsing and bytecode emission
are not the source of the ~250 ms VM interval. The cold process executes
configuration, validation, full route-graph construction, then the first
health handler before readiness; the dynamic source path materializes many
function bodies while doing so. In particular, 133 lazy bodies are compiled or
materialized before the listener-ready event in this trace; the remaining
materialization count includes first-request handler work and must not be
charged to pre-listener startup. The strongest implementation direction is to
make the normal artifact contain authenticated executable bodies and
precomputed immutable route/module metadata, while keeping only process-local
configuration, database validation, and listener handoff on each launch. The
existing prepared-image lane demonstrates a 51-57 ms path after an explicit
image build, but that does not satisfy empty-artifact `vj run`. The next
benchmark must compare Node and VJ with the same route count and equivalent
boot work, then separately establish which part of the VJ route/application
bootstrap is semantically necessary on each process start. Do not remove
validation, cryptographic setup, or routes merely to make the benchmark look
better; cache immutable work at its owner and preserve fresh per-process
security/resource state.

### Uninstrumented versus traced cold-source runs — 2026-09-23

The benchmark runner previously forced startup tracing for every measured
child. Each lazy function materialization then emitted a JSONL event through a
process-global mutex and `fflush`, so trace-mode wall time included diagnostic
I/O in the exact path being measured. The runner now supports
`BENCHMARK_STARTUP_TRACE=0`; phase attribution remains available in a separate
profiled run.

On the current ReleaseFast artifact, five source-cold `/health` launches with
startup tracing disabled returned HTTP 200 in every round. External
spawn-to-first-response times were 313.8, 307.7, 296.3, 289.5, and 293.7 ms
(median 296.3 ms); median RSS was 66.7 MiB. The preceding three-round traced
run returned 200 in every round at 333.2, 303.4, and 311.2 ms (median 311.2
ms). These are sequential, non-randomized small samples; they show why the
untraced lane is needed but do not establish a causal trace-overhead percentage.

The traced cold-source round reported 29.9 ms semantic analysis, 0.8 ms IR,
8.4 ms bytecode emission, and 261.5 ms in `vm.top-level.run`; 226 lazy body
materialization events occurred before/around the first request. This is
diagnostic attribution only: tracing materially changes the observation, and
the count does not mean that the compiler ran 226 independent full source
compilations. It does confirm the leading owner remains first-use execution
and function-body materialization, not source parsing. A follow-up optimization
must reduce actual work on this path and be measured with tracing disabled.

The benchmark's ordinary `default` lane was also exercised with three fresh
server processes. All selected an automatically available prepared startup
image and returned HTTP 200. Listener-ready values were 52.3, 36.4, and 35.9
ms (median 36.4 ms); external first-response values were 1,076.5, 115.9, and
113.3 ms (median 115.9 ms), with the first round an obvious outlier. The image
trace contained `startup.image.prepared.mmap` and no source parse, semantic,
IR, bytecode, or top-level source execution events. This proves the current
warm direct command can skip the frontend on this graph; it does not prove
empty-artifact-state direct startup is solved, and the external outlier needs a
larger paired distribution before any Node comparison.

The source benchmark harness contained a configuration defect. Its comments
said that `BENCHMARK_SOURCE_LAZY_BYTECODE` would preserve the product default,
but it always passed `VJ_RUN_LAZY_BYTECODE=0` unless the override was exactly
`1`. The runtime interprets explicit `0` as the eager/debug lane, so the
benchmark silently disabled the normal lazy source-run policy and hydrated 50
application modules before startup.

The harness now leaves `VJ_RUN_LAZY_BYTECODE` unset by default and forwards an
explicit `BENCHMARK_SOURCE_LAZY_BYTECODE=0` or `1` only when requested. It
rejects other override values and labels the selected policy in the JSON
report. This fixes measurement fidelity; it does not itself optimize VJ.

One cold `/health` sample per lane was rerun with the same benchmark runner,
request count, concurrency, and application. This is diagnostic evidence, not
a stable performance distribution:

| Lane | Policy | Time to first healthy response | Listener ready | RSS |
|---|---|---:|---:|---:|
| VJ source-cold | Runtime-default lazy | 448.9 ms | 384.8 ms | 70.1 MiB |
| VJ source-cold before harness fix | Forced eager by accidental `0` | 1,794.9 ms | 1,563.7 ms | 79.0 MiB |
| Node equivalent | Node process | 160.6 ms | Not instrumented | 70.5 MiB |

The corrected VJ trace attributes approximately 30.1 ms to semantic analysis,
1.0 ms to IR generation, 9.9 ms to bytecode emission, and 383.1 ms to VM
top-level execution before the first response. Source parsing was 0.36 ms.
The trace recorded 226 lazy-bytecode materialization events totaling about
117.8 ms. These findings directly reject parsing as the dominant cause and
show that per-function lazy materialization still charges the application
startup path. The remaining work must reduce that first-execution cost and
semantic-analysis cost without using full-graph eager hydration as a shortcut.

The benchmark script passed `node --check`; `git diff --check` passed. The
source lane returned HTTP 200 and exited cleanly. The samples each used one
request and one round, so repeat cold-start distributions and exact semantic
equivalence remain required before making a product-performance claim.

### Policy override verification and measurement variance

The harness was rerun sequentially with the same one-request workload, once
with no lazy override and once with `BENCHMARK_SOURCE_LAZY_BYTECODE=0`. The
JSON labels were `runtime-default` and `forced-eager`; the former did not log
full-graph hydration, while the latter did. Both returned HTTP 200. These
single-run times were 312.1 ms and 388.4 ms respectively. The earlier
1,794.9 ms eager result and 448.9 ms default result were not a randomized pair;
the difference is too large to attribute to the policy change alone and
demonstrates sensitivity to filesystem/runtime cache state. Do not report that
comparison as a 4x speedup.

In the latest default-policy sample, semantic analysis was 26.5 ms, IR was
0.7 ms, bytecode emission was 7.3 ms, and VM top-level execution was 253.6 ms.
There were 226 lazy-bytecode materialization trace events totaling 71.9 ms.
Application startup markers reached route-read completion at 87 ms and
mutation-route completion at 96 ms. The primary remaining target is therefore
the aggregate first-execution path (including repeated lazy body materialize
and application work), not source tokenization or IR generation. Measure this
with repeated, randomized policy pairs and a minimal direct HTTP control before
choosing an optimization owner.

An invalid value such as `BENCHMARK_SOURCE_LAZY_BYTECODE=maybe` is rejected
before launching a child process. `node --check` and the source benchmark run
passed after the policy/report change.

### Function-level startup profile

The VM execution-profile report's “Top Functions (by time)” section currently
records every function duration as zero: call sites increment call counts by
passing a literal `0` to `vj_exec_profile_record_call`, and no matching return
duration is accumulated. It cannot be used for hotspot attribution. The
separate `VJ_VM_FUNCTION_PROFILE=1` instrumentation does collect inclusive
function time and was used for a one-request source-cold diagnostic; its
instrumented wall time is not a performance result because entry/exit takes a
global mutex.

The diagnostic profile reported these inclusive totals:

| Function | Inclusive time |
|---|---:|
| `main` | 260.6 ms |
| `startApiApplication` | 252.5 ms |
| `buildBlogApiApplication` | 97.8 ms |
| `config.apiRoutes.registerReadApiRoutes` | 66.3 ms |
| `src.api.routes.registerReadApiRoutes` | 46.2 ms |
| `src.api.routes.registerReadRoutes` | 39.1 ms |
| `validateBlogApplication` | 29.9 ms |
| `provisioning.validateBlogApplication` | 23.8 ms |

These values are inclusive and nested; they MUST NOT be summed. They identify
the next source/runtime inspection targets: route registration and validation
work on the launch path, as well as the VM cost of calls and dynamic data
construction within those owners. Before changing their semantics, pair the
same route graph and validation contract against Node Express and determine
whether VJ overhead comes from the work itself, lazy body materialization, or
per-call/container representation. The standalone `VJ_VM_EXEC_PROFILE_FILE`
duration table must be repaired or replaced before it is treated as a
function-time profiler.

### 2026-09-23 refresh: source cold start and async route registration

The current ReleaseFast runner was rebuilt after adding direct async route
batch registration. Three fresh VJ source-cold processes each served
`GET /health` with HTTP 200; process-to-first-health times were 617.9, 613.6,
and 615.8 ms (median 615.8 ms), with RSS around 393.6-394.2 MiB. The matching
Node lightweight-equivalent service measured 112.5, 57.0, and 56.1 ms (median
57.0 ms), with RSS around 70.3-70.5 MiB. The first Node sample is an obvious
warmup/outlier. This three-round diagnostic is not a release-grade
distribution, and the Node service is not an identical module/dependency graph.

VJ source-phase timings were stable in these rounds: parse 0.34-0.35 ms,
semantic analysis 151.5-153.0 ms, IR 7.7-7.9 ms, bytecode 162.1-163.8 ms,
and top-level VM execution 269.3-273.7 ms. Parsing is not the dominant cost.
The workload admits one of one startup owners, yet compiler work and entry
execution still dominate cold source startup.

The async route-batch change removes synchronous placeholder handlers for
async routes and derives route indexes once per batch. The application still
publishes read, auth, and mutation route groups separately, so each group can
rebuild route-derived indexes. The focused contract test passes, but no
matching pre-change ReleaseFast sample exists; therefore no causal performance
gain is claimed for this change. The observed ~10.8x first-health and ~5.6x
RSS ratios against the lightweight Node control are current diagnostic gaps,
not language-only attribution.

Keep ordinary cold `vj run app.vj`, forced source-cold, valid prepared-image,
and explicit bytecode-cache measurements as separate products. A prepared
image can skip compilation and application graph construction; its result
cannot stand in for empty-cache source startup. Next benchmark paired,
randomized equivalent workloads and independently profile source compilation,
top-level VM execution, validation, and route-index construction before
selecting the next root-cause owner.

### 2026-09-23 refresh: ReleaseFast first-health phase attribution

A new isolated ReleaseFast probe ran three VJ source-lane rounds and three
Node-equivalent rounds, one `/health` request at concurrency 1. Every VJ round
returned HTTP 200, exited cleanly, and avoided forced shutdown. VJ time to the
first response was 324.4, 307.3, and 312.2 ms (median 312.2 ms); Node was 99.7,
56.3, and 55.4 ms (median 56.3 ms; the first round is a warm-up outlier).
Process RSS was approximately 65.9-67.2 MiB for both. This is a small
diagnostic, not a statistically complete acceptance run; response status was
checked but the harness did not validate a health response body in this mode.

Artifact classification matters: VJ reported `artifactSelection=source-compiler`
and `executionMode=source-compiled`, but the entry ran with the authenticated
85-module semantic dependency pack (`artifact=source-entry+dependency-image`).
It is therefore a mixed source-entry/dependency-image run, not a full
empty-artifact source-cold result. Do not merge it with the earlier 615.8 ms
source-cold sample or claim a direct before/after speedup; they did not use the
same dependency/artifact state.

The current trace rules out the source frontend as the dominant cost in this
mixed path: parse was 0.32-0.35 ms, semantic analysis 25.5-27.5 ms, IR 0.63 ms
in the representative round, and bytecode generation 0.08-0.10 ms. Runtime
`vm.top-level.run` measured 253.6-271.9 ms, while listener-ready was
260.8-269.8 ms. This is a measured VM-entry/top-level execution cost, not an
explanation by itself and not a license to label all of it "module
initialization." The next root-cause action is to obtain a trustworthy
function/owner breakdown for this exact interval, correlate it with the
route-registration events, and identify repeated VM/native crossings,
container work, or actual executed bodies before changing an owner.

The first Node-equivalent attempt failed during out-of-band schema provisioning
with an unknown child status and no captured output. Running the same migration
under LLDB completed successfully, and an immediate serial retry passed all
three Node rounds. This is not enough evidence to call a migration defect or a
reproducible blocker; retain the event as harness flakiness to watch in future
paired runs.

### Function-level attribution and profiler boundary

One separate diagnostic run enabled `VJ_VM_FUNCTION_PROFILE=1` for the same
source-entry/dependency-image workload. The function profile attributed
inclusive time to `main` (236.5 ms), `startApiApplication` (229.8 ms),
`buildBlogApiApplication` (88.6 ms), `registerReadApiRoutes` (41.9 ms),
`registerReadRoutes` (37.6 ms), `validateBlogApplication` (26.6 ms),
`configForRuntime` (16.4 ms across three calls), and
`registerMutationApiRoutes` (4.1 ms). These values overlap because they are
inclusive parent/child timings; they must not be summed. This gives concrete
owners to investigate, and shows route-table construction is a material part
of startup, but it does not by itself prove an implementation is wasteful or
which operation inside the batch consumes the time.

The existing profiler is a diagnostic only: enabling it adds a process-global
mutex at function entry/exit, time is inclusive, and its registry omitted most
`stdlib/express` route-builder functions in this run (77 rows across 15
modules). The older `VJ_VM_EXEC_PROFILE_FILE` call table is not a function-time
profile: some call sites pass `arg_count` or zero into a `time_ns` parameter.
Do not use that file to rank functions. The next action is to expose the
missing standard-library owner attribution or add targeted internal counters
for route-pattern compilation, route-index insertion, and array growth, then
rerun the same workload before changing the builder. This fixes the measurement
gap instead of assuming route registration is automatically the culprit.

### Prepared-image selection evidence correction — 2026-09-23

The benchmark previously treated `startup.image.prepared.mmap` as proof that
the measured process admitted and restored a prepared image. That event is
also emitted while the CLI selector probes a candidate before validating the
complete source graph. A rejected candidate leaves the mmap event in the same
process trace, after which ordinary source compilation and top-level execution
can still occur. This made some old `prepared-image`/`warm-cache` labels
unsupported by the recorded evidence; do not use those rows as proof of
prepared-state restore or as comparable warm-start data.

The harness now recognizes prepared-state admission only when the execution
trace reaches `startup.state.restore` or `startup.restore.application`; a
candidate mmap alone no longer determines the artifact lane. On an isolated
one-round ReleaseFast `run-cache` reproduction (one `/health` request), the
prepared candidate was rejected because `vjblog/config/app.vj` differed from
the graph identity recorded in the image. The trace still contained
`startup.image.prepared.mmap`, then `module.initialize` and `top-level.run`,
with no prepared restore event. The report now correctly records
`executionMode=unverified`, `artifactSelection=unverified`, and
`cacheMode=unverified` rather than claiming a warm prepared hit. This is a
benchmark classification/root-cause finding, not a runtime snapshot fix.

Next, collect a fresh paired run with explicit, current-source prepared-image
construction and an ordinary default `vj run app.vj` run whose artifact
selection is captured at the final admission boundary. Keep these separate
from old trace-derived prepared rows. In parallel, continue the source cold
startup owner profiling already specified above; this correction does not
resolve source-entry execution cost.

### Background source-hydration switch regression — 2026-09-23

The `VJ_RUN_BACKGROUND_SOURCE_HYDRATION=0` diagnostic switch was parsed after
the second startup-owner admission branch. That branch therefore did not honor
the documented opt-out and still started one background owner admission. Move
the environment parsing to the common VM execution entry so both
application-profile hydration and cold startup-owner admission consume the
same setting. The default behavior is unchanged; this fixes control semantics
and makes the opt-out a valid diagnostic control.

An isolated ReleaseFast A/B used the source-entry/dependency-image lane, five
single-request `/health` rounds per condition, and the same isolated artifact
root. All ten runs returned HTTP 200, exited cleanly, and avoided forced
shutdown. Default runs emitted the startup-owner admission marker in all five
rounds; the opt-out runs emitted it in none. Median time-to-first-response was
475.1 ms with default background admission and 431.6 ms with the opt-out; median
RSS was 376.9 MiB and 316.4 MiB respectively. This small, unpaired diagnostic
sample shows that background admission has a measurable resource cost in this
particular cold source-entry run. It is not a general performance claim, and
disabling the mechanism is not a product optimization: the owner/image design
must preserve required behavior while removing duplicate or startup-critical
work. The run is still mixed source-entry/dependency-image, not a full
empty-artifact source-cold measurement.

### Duplicate imported-graph cache production after image publication — 2026-09-23

An isolated imported vjblog source run reached listener readiness and returned
successful HTTP responses, but SIGTERM-to-exit took about 11.0 seconds. The
shutdown log showed that the deferred source owners were materialized, a
complete linked startup image was atomically published, and a module-cache
producer then completed synchronously. The latter was redundant: imported
entry manifests are intentionally deferred, so `run_entry_cache_published`
remained false even though the stronger source-free linked image had succeeded.
The generic “detached” status line was also inaccurate for this path because
the unprofiled producer waits for its child with `waitpid`.

The first repair passed the imported-graph check, but a fresh instrumented
source-cold rerun exposed the remaining owner: the foreground VM still spent
about 3.0 seconds after SIGTERM linking and serializing the 2,782-function,
13 MB image. The startup trace confirmed `vm.execute.end` included this
post-listener work; the expensive work was not module initialization.

The source path now admits a detached full-graph artifact producer for
imported, lazy source programs. The producer inherits the exact startup-ready
marker and waits until the listener is accepting requests before it compiles
and publishes the complete cache/image chain. The foreground run disables its
own full-graph image publisher when this producer successfully starts. This
removes the duplicate shutdown compile/link/serialization from the serving
process while preserving authenticated source fingerprints and atomic artifact
publication. The focused run-artifact-selection test now requires the producer
admission, no foreground image publication or synchronous wait, and eventual
publication of the complete imported-graph image.

This change is not yet accepted: rebuild and run the updated focused check,
then repeat the isolated source-cold benchmark. Required evidence is a valid
`source-compiler` run with HTTP 200, graceful low-latency exit, proof that the
readiness-gated child completed the image/cache chain, and a following
source-free artifact selection. The earlier complete script stopped at its
native-executable control because this environment lacks the target-matched
libsodium archive; native-control acceptance remains unverified.

### Artifact-selection acceptance and native-control correction — 2026-09-23

The earlier native-control diagnosis was incorrect. The target-matched
libsodium archive exists both in the checkout's release-target vendor set and
in the isolated build's `deps` directory. The focused selector check failed
because its native control launched from the temporary fixture directory;
the current native archive resolver discovers checkout release archives from
the project-root working directory, while this isolated artifact prefix is not
under the conventional `zig-out/targets` namespace. The test now runs only
that native control build and executable from the repository root. The
cache/image/source-selection cases remain isolated in the temporary fixture.

The updated full `check_vj_run_artifact_selection.py` passed on the isolated
ReleaseFast build. It verified automatic linked-image publication, source
fingerprint invalidation, linked and prepared artifact selection, invalid
manifest rejection, source fallback, and native control. In particular, after
source invalidation the ordinary launcher reported an authenticated run-cache
hit for `linked/entry.vjbc.complete`, executed the changed-source output, and
did not emit a source-parse phase. This confirms the launcher fast path runs
the accepted artifact before starting `vj-compiler`; the compiler's historical
cache banner is not a valid assertion for this lane.

This closes the focused artifact-selection test only. It does not establish
that a valid startup image is restored without module initialization, nor does
it replace the required repeated source-cold/prepared/warm/native benchmark or
Node.js parity matrix. The prior 2026-09-23 isolated VJBlog warm-start numbers
remain evidence for their specific prepared lane, not a general startup claim.

### ReleaseFast lazy-materialization and hydration diagnostic — 2026-09-23

The ReleaseFast source lane was measured with an 85-module application semantic
pack already present. It returned HTTP 200 in three uninstrumented rounds at
280.827, 286.045, and 287.183 ms (median 286.045 ms), with RSS around 65.8 MiB.
This is a prepared-interface/source-execution lane, not an empty-project-pack
cold run. A separate traced run reached listener readiness at 277.575 ms and
recorded about 230.126 ms in top-level VM execution, 23.661 ms in semantic
analysis, 17.959 ms loading the semantic pack, 224 lazy-bytecode materialization
events totaling about 60.741 ms, and 9 VM module-load events totaling about
22.477 ms. These are diagnostic event totals from an instrumented run; they
overlap and must not be added as disjoint wall-clock phases.

The `VJ_RUN_BACKGROUND_SOURCE_HYDRATION=0` diagnostic switch produced three
source-lane samples of 268.924, 270.695, and 283.081 ms (median 270.695 ms).
The enabled comparison was not an interleaved randomized A/B set, so this is
only a weak indication of roughly 15 ms contention; it does not justify
changing the default policy. A baseline-tier trace recorded 23 compilation
events totaling 0.361 ms, so baseline compilation itself is not supported as
the explanation for the larger startup interval. The focused baseline-tier
acceptance test passed; its separate source cold-start budget reported
165.175 ms with baseline disabled versus 48.993 ms enabled and 0.047 ms median
main compilation, so baseline remains enabled.

The lazy bytecode provider now keeps a per-`IRModule` name index and a
preselected startup-eager function list, avoiding repeated full IR function
list scans during function-body promotion. This is an algorithmic reduction in
lookup work, not a demonstrated user-visible latency win: the current trace
still reports about 61 ms in lazy materialization, and no strict before/after
latency comparison is available. Keep `RUN-REBUILD-009` open and require a
controlled A/B plus semantic parity coverage before treating this change as a
startup optimization. The current remaining evidence points toward application
top-level VM execution and lazy body/module admission as the next owners to
profile; it does not yet identify a single dominant root cause.

The source-cold/prepared/warm startup lanes, a same-graph Node control, native
parity, and the full concurrency/database/static endpoint matrix remain open.

### 2026-09-23 ordinary source admission recheck

The current source-run owner still recursively walks the semantic import graph
to trim the authenticated installed stdlib aggregate's initializer list. The
walk starts in `run_filter_aggregate_initializers_to_import_closure()` and was
still called by the ordinary split-aggregate source lane, despite the earlier
controlled evidence that retaining the complete registration-only stdlib
initializer table preserved 100/100 API requests at c=1/4/16/64 and removed
about 50 ms from that measured run. The ordinary source lane now keeps the
authenticated aggregate initializer table intact instead of rebuilding the
closure before VM execution. Linked/cache artifact admission retains its own
closure validation until equivalent semantics are proven for those paths.

This change compiled in ReleaseFast. The startup-image clean-process gate
passed; mapped-lazy bytecode tests passed; module system and edge suites passed
60/60 and 36/36. A fresh source-cold VJBlog sample with the normal one-health
request contract reached HTTP 200 and exited cleanly, but it does not show a
reliable end-to-end startup win: untraced readiness samples were 301.330,
350.980, and 283.567 ms, while the preceding non-randomized comparison was
266.008 ms. The trace-enabled run measured source interface preparation at
34.807 ms and `vm.top-level.run` at 193.480 ms; first HTTP readiness arrived
at 285.464 ms. Therefore this owner removal is a validated redundant-work
reduction, not evidence of Node parity or a user-visible win yet.

The full trace further shows repeated VM module admission interleaved with
lazy body materialization from about 65 ms through listener startup. The
application's first health request itself triggered handler, schema/database,
and response-path bodies immediately before readiness. These are the next
owners to split into mandatory application bootstrap state versus first-request
work; do not infer that all lazy materializations can be omitted. The current
benchmark's `source` lane explicitly passes `--no-cache`; it must not be used
as a proxy for a repeated ordinary `vj run app.vj`, whose adjacent image and
cache selectors run before parsing.

The VJBlog development launcher is a separate product path: by default it
invokes `compiler_service.py ensure-prepared-artifact` before starting
`vj-server`. Its prepared-image result cannot be reported as ordinary
`vj run app.vj` latency. A same-command repeated-run proof still needs to
observe the first process's publication and the next process's accepted
source-free artifact without an active producer race.

### First-request feedback capture and source-lane consumption — 2026-09-23

A fresh source-lane run sent four workload requests after readiness. All four
returned HTTP 200. The runtime published an ABI-38 `startup-functions.v2`
profile with 74 records and a `startup-roots.v1` profile with 17 source owners.
The function records include the entry bootstrap, route registration, and
request-path owners; each record includes a source fingerprint. This confirms
that the bounded four-request observation window can capture the real VJBlog
startup/use closure. Its first-listener-ready time was 311.828 ms and external
time to first health was 358.648 ms in this traced, four-request run. These
numbers include a different request and trace workload from the earlier
three-round source samples and are not a direct A/B comparison.

A subsequent source run with linked/run-cache execution disabled consumed that
profile and reported `Startup function profile: selecting 2 eager bodies` for
the entry compilation. A traced single-request follow-up returned HTTP 200,
reached listener readiness at 242.085 ms and first health at 273.138 ms, and
recorded 120 lazy bytecode materialization events totaling 0.928 ms in the
trace's provider-duration field. This proves feedback validation and entry
selection are active, but does not prove a latency improvement: there is no
paired profile-absent run under identical trace, database, and process
conditions, and the profile is generated only after its initial sample window.
It also does not remove the 208.380 ms top-level VM interval in this traced
run. Keep source-cold first-run and feedback-assisted subsequent-source startup
as separate acceptance lanes.

This probe further shows why route registration needs an equivalent control:
VJBlog's source registers read, auth, and mutation route groups and performs
startup-owner work; the current Node benchmark registers only `/health`,
`/api/metadata`, `/api/posts`, and a 404 fallback. Do not attribute their
startup ratio to the language/runtime until a Node control reproduces the
complete route/middleware graph and required database readiness contract.

### Startup-child baseline correctness failure — 2026-09-23

An isolated ReleaseFast experiment tested the opt-in
`VJ_VM_BASELINE_STARTUP_CHILDREN=1` policy. The initial note described its
`VJ_VM_MID_TIER=0` setting as disabling all optimizing compilation; that was
incorrect. Await/OSR paths called `mid_tier_request_continuation()` directly,
bypassing the flag check in `mid_tier_maybe_schedule()`. This experiment must
therefore not be interpreted as a valid mid-tier-off comparison.
The control (`VJ_VM_BASELINE_STARTUP_CHILDREN=0`) used the same source lane,
VJBlog graph, isolated database, and one `/health` request: it reached
listener-ready at 412.981 ms, returned HTTP 200, exited cleanly, and completed
startup at 498.346 ms. No Node timing is compared here because the existing
Node control registers only a small subset of the VJBlog route graph.

With startup-child baseline enabled and default lazy bytecode, the server
listened but readiness never completed. The request trace reached health-route
return bookkeeping at about 459 ms, then the process reported `Unknown opcode:
0xff` in `healthAsync` and `Cannot get field from non-object`. A forced-eager
bytecode attempt also failed: one run eventually returned HTTP 200 but exited
with an unhandled Promise rejection, and a tier-traced repetition reproduced
the invalid opcode. Thus disabling mid-tier or eager materialization does not
establish correctness; startup-child compilation remains opt-in and MUST NOT be
enabled by default.

The tier trace records 218 baseline compilation events and 205 executions in
the failing repetition, including suspension/resume activity for
`healthAsync$asyncBody`; its resumed source body failed at the interpreter
boundary. A separate investigation found and fixed the tier-switch admission
gap at the owning continuation boundary: with `VJ_VM_MID_TIER=0`, direct
await/OSR requests now emit `continuation_admission_rejected` with reason
`mid_tier_disabled`, and no continuation optimizing compilation is published.
This makes future A/B experiments valid, but does not fix or explain the
`Unknown opcode: 0xff` VJBlog failure.

The independent multi-resume fixture
(`tests/misc/testVmAwaitMultiResumeReuse.vj`) currently fails with
`cast failed: expected int` under all three tested combinations: startup
children on with baseline tier on, startup children on with baseline tier off,
and startup children off with baseline tier on. Normal nested-async, plain-value
await, and async-control-flow fixtures pass with baseline tier on and off. The
multi-resume fixture is therefore not evidence that startup-child admission
causes the failure, nor a valid regression gate for the tier-switch fix. Its
failure must be isolated independently.

The VJBlog failure is now reproducible as a baseline-tier interaction. On the
same ReleaseFast source/cold-cache VJBlog health workload, startup children off
with baseline tier on reached health readiness in 444.031 ms; startup children
on with baseline tier off reached readiness in 475.101 ms; startup children on
with baseline tier on took about 10.45 s and exited with an unhandled Promise
rejection. A traced repetition failed to reach health within 30 s and reported
`Bitwise operations require integers` in `healthAsync`; a later untraced run
reported `Unknown opcode: 0xff` in that same handler. Thus the startup-child
baseline path, rather than source semantic analysis, DB work, or the VJBlog
route graph alone, is a necessary trigger in these reproductions. The first
two controls show that either disabling startup-child admission or disabling
baseline compilation avoids the failure.

The interpreter now reports module, function, bytecode offset, and opcode for
unknown opcodes and type errors from bitwise operations. The most recent
`0xff` diagnostic identifies `healthAsync`, but its instruction pointer is
outside the current module code range (`module_offset=unknown`), consistent
with a stale or incorrectly restored instruction pointer. The diagnostic now
also reports raw instruction and module-code addresses to distinguish
code-buffer relocation from continuation-frame restoration. Do not enable
startup-child baseline by default or claim a root fix until the invalid pointer
is traced to its owner, the owning implementation is corrected, and the same
VJBlog A/B plus focused VM/native async tests pass.

This failure is separate from the default `vj run` startup gap: the flag is
currently off by default. It proves that copying the Sparkplug policy name or
admitting first-use children is not itself a valid V8-style optimization. VJ
still needs a cheap baseline compiler whose admission cost, async frame
semantics, and measured source-startup effect are independently verified.

### Trusted stdlib edge-resolution waste removed — 2026-09-24

A source-interface diagnostic split the 50-module preparation interval into
graph parsing, import-edge resolution, module loading, and interface
publication. Before the change, one profiled source-cold VJBlog run reported:

| Interface phase | Before |
|---|---:|
| Graph traversal (`parse_graph_ms`) | 93.243 ms |
| Import edge scan/resolution (`edge_scan_ms`) | 93.083 ms |
| Module loading (`load_ms`) | 0.039 ms |
| Interface publication (`publish_ms`) | 0.208 ms |
| Dependency edges retained for project graph | 112 |

The owner was `run_prepare_source_interface_edges()` in `src/main.cpp`. When
the installed dependency aggregate was already trusted, it still resolved
every raw import to a canonical filesystem path before checking
`module_is_stdlib(raw_path)`. The resolver probes the standard-library source
path to answer that lookup, after which the edge was immediately discarded
because the authenticated aggregate already owns it. This reversed the
intended fast-path ordering and repeated avoidable resolution work on standard
imports.

The source path now classifies recognized logical stdlib names first and skips
their filesystem resolution. Unrecognized aliases still undergo canonical
resolution and are skipped only when the resolved owner is the installed
stdlib. No source/interface check, cache identity, or ownership validation was
removed. The module test now explicitly covers `vj-express/*` and `stdlib/*`
as aggregate-owned names.

After rebuilding ReleaseFast, the same one-run interface diagnostic reported:

| Interface phase | Before | After | Change |
|---|---:|---:|---:|
| Graph traversal | 93.243 ms | 36.596 ms | -60.7% |
| Import edge scan/resolution | 93.083 ms | 36.496 ms | -60.8% |
| Module loading | 0.039 ms | 0.026 ms | diagnostic-scale |
| Interface publication | 0.208 ms | 0.108 ms | diagnostic-scale |

Three untraced cold `/health` processes after the change all returned HTTP 200
and exited 0: 434.152, 381.447, and 376.196 ms (median 381.447 ms). Their
interface-preparation times were 55.00, 36.86, and 35.12 ms (median 36.86 ms).
The preceding three-round sample was 385.234, 374.757, and 370.635 ms (median
374.757 ms), with interface preparation at 69.45-70.06 ms. These small,
non-randomized samples prove a repeatable phase-level reduction but do **not**
prove an end-to-end cold-start speedup: the external median was essentially
unchanged and the first post-change round was an outlier. Keep the compiler
phase win, but do not count it as progress toward Node parity until a larger
paired benchmark confirms it at the process boundary.

The focused module suite passed 60/60 and module edge-case suite passed 36/36;
the source-cold VJBlog readiness rounds all returned 200. The full VM and
same-graph Node startup matrix remain open. The next root owner is the
remaining ~36 ms import-graph edge resolution plus the much larger VM
application-bootstrap interval; split realpath/package probing from AST edge
enumeration, then optimize the dominant owner directly.

### Source-boundary admission root-cause fix — 2026-09-23

A fresh ReleaseFast source-cold trace exposed a 132.4 ms gap in
`semantic.setup.source-boundary`. The stage decided whether to run
parse-before-interface preparation. Its probe reused
`run_prepare_source_interface_edges()`, which called `module_loader_load()` for
each direct import merely to discover the dependency's canonical path and
current semantic readiness. For VJBlog this probe loaded/analyzed enough of the
50-module application graph to make the later parse-only preparation predicate
believe the interfaces were already ready. This was duplicated compiler work
hidden inside semantic-phase setup, not the semantic analyzer's type-check
passes: its separate profile recorded only 0.379 ms of pass work.

The probe now resolves each edge through `module_loader_resolve_canonical_path`
and checks only already-admitted state with
`module_loader_get_semantic_ready_module`. Missing or unresolved interfaces
still select the existing parse-only preparation path; no validation is
skipped and no cache identity rule is weakened. The actual preparation uses
the same 50-module graph and remains the owner of parsing/publishing interfaces.

Evidence on the same ReleaseFast VJBlog source-cold `/health` harness, isolated
database/runtime root, one request, concurrency 1, and no startup trace for the
latency rounds:

| Revision | Time to first healthy response | Semantic phase | Interface preparation |
|---|---:|---:|---:|
| Before probe fix | 443.730, 435.785, 439.000 ms (median 439.000 ms) | 139.7-142.0 ms in these rounds | The probe loaded the source graph; no separate prepare phase was reported |
| After probe fix | 354.187, 359.230, 353.217 ms (median 354.187 ms) | 83.7-85.1 ms | 50 modules, 65.9-67.1 ms |

All six measured source processes returned HTTP 200 and exited 0. The median
time to first healthy response fell by 84.8 ms (19.3%) in this sequential
sample. This is direct evidence for removing the duplicate full-load probe,
not a Node parity claim; the source runs were not randomized A/B pairs and the
current Node VJBlog control still has a smaller route graph.

A separate trace-enabled run after the fix measured listener-ready at
319.440 ms and first healthy response at 370.450 ms. The source-boundary probe
fell to 5.279 ms; the real parse-only interface preparation took 68.083 ms for
50 modules. There were 132 body materializations before listener readiness
(56.1 ms summed provider duration), and 92 after readiness, out of 224 total.
These function bodies were requested by actual boot/first-request execution;
the sum is diagnostic and can overlap other work. The trace also confirmed
that parsing was 0.32 ms and the VM analyzer's instrumented pass work remains
tiny. Roughly 227 ms still separates semantic setup completion from
listener-ready, so the next owner is application bootstrap/VM execution
(configuration, validation, and route registration), not the probe or lexer.

The unconditional pre-execution loop that materialized every loaded async
function body has also been removed. Async bodies retain stable function
identity and materialize on actual first call; validated startup feedback
continues to select exact observed bodies. `testVmAwaitNestedAsync.vj`,
`testAsyncMainDrain.vj`, and `testAsyncRouteBatchMixed.vj` passed after this
change. The VJBlog source-cold workload also passed all six readiness rounds.
This removal is not credited with the 19.3% result: the measured cause of that
reduction is the full-load source-boundary probe described above.

The remaining startup objective is open. Continue by reducing immutable
application bootstrap work without deferring required validation or removing
routes, then create a Node control with the same complete route/middleware and
database-readiness contract. Report source-cold and source-free artifact lanes
separately; neither this optimization nor the prepared-image result establishes
the `vj run app.vj` bottom-line parity requirement.

### 2026-09-23 refresh: Express performance gate and tiered array-read failure

The documented Express performance entrypoint had two independent defects.
`scripts/benchmarks/express_perf.sh` computed the repository root as `scripts/`,
so it searched for the binary and manifest in the wrong directory. The
manifest's default `benchmarks/express/routerProfile.vj` also called private
`_array_len` directly and declared a loop counter immutable before incrementing
it. The script now resolves the repository root two levels above
`scripts/benchmarks`, and the fixture imports `std.array`, uses `array.len`, and
declares the counter mutable. This restores the intended performance gate; it
does not make the runtime pass it.

Running that ReleaseFast gate exposed a tier-sensitive correctness failure
before any timing is valid. With default baseline/mid-tier settings, route
matching reaches `stdlib/express/routerCore.vj::routeDirectHandlerNameAt` and
`std.array.getAt` receives an out-of-range integer (for example,
`9221683186994511881`). Disabling baseline and mid-tier lets all route-count,
parameter-route, nested-router, and middleware-depth phases complete, but the
same process then fails when entering the request-body-size phase with
`Lazy bytecode compilation failed for function 17`. Keeping baseline enabled
while disabling mid-tier also completes the route phases and reaches the same
later lazy-compilation failure. Thus tier-off is not an accepted fix, and the
two failures must not be conflated.

A baseline-tier trace of one default run records `std.array.getAt` with 42
mid-tier executions and one `guard_failure_cmp_lt` deoptimization at bytecode
offset 12 before an invalid-index error. However, the newly added focused
`tests/debug/reproMidTierRouterGetAt.vj` failed once after repeated static-route
construction/matching, then exited successfully in two later invocations, one
with tier tracing and one with `VJ_RUN_CACHE=0`. The documented full matrix also
failed at different points across runs. This is not yet a deterministic
mid-tier root-cause proof: cache/artifact state, adaptive tier admission, or a
runtime lifetime defect may affect reproduction. No startup or Express
performance claim may use a failed run. The next owner action is to make the
reproduction deterministic while holding artifact/cache identity fixed, capture
the exact pre/post-deopt array and index values, and separate baseline,
mid-tier, and inline-array admission. Fix the verified frame/value or lifetime
contract at its owner; do not disable tiering or change the router to avoid the
failing access. Then rerun the full documented performance gate before
collecting route-registration timings or comparing equivalent Node workloads.

The relevant V8 design lesson is specific: Maglev carries abstract interpreter
frame state at nodes that may deoptimize and emits metadata to map optimized
values back to the unoptimized frame. VJ must similarly prove the live value,
argument, local-slot, and resume-offset mapping at each deopt boundary before
calling a tiered result correct. This is not evidence that VJ has the same bug;
it defines the concrete invariant the next experiment must check. See the
[V8 Maglev design](https://v8.dev/blog/maglev) and the
[V8 deoptimization reason/source contract](https://github.com/v8/v8/blob/main/src/deoptimizer/deoptimize-reason.h).

### 2026-09-23 confirmed integer-field deopt replay defect

The router reproduction exposed a deterministic root cause for the
`rMakeAppendedRoute` null-record failure, distinct from the separately observed
`std.array.getAt` out-of-range failure above. ReleaseFast recovery tracing
showed `addRouteFn` deoptimizing at `BC_O_GET` with a two-frame inline recovery
chain. The leaf frame had `stack_count=0`, although replaying `BC_O_GET` requires
its receiver to remain on the operand stack. The source cause was the
integer-result `CHECK_INT64` guard in `build_field_load()`: its eager-deopt
snapshot was captured after the abstract receiver had been popped, rather than
from the pre-`BC_O_GET` frame state. The interpreter therefore replayed the
field instruction without its receiver and later observed a null route record.

The owning fix preserves a separate pre-pop frame snapshot for that integer
guard. The regression test
`mid_tier_integer_field_deopt_replays_receiver` verifies both the graph contract
(`stack_count == 1`) and runtime recovery after the field's observed integer
type changes while its object shape remains stable; the focused test passes.
The ReleaseFast router reproduction then completed 5/5 runs with baseline and
mid-tier both enabled, source-entry forced, and run cache disabled. This closes
the confirmed `BC_O_GET` receiver-loss cause only. A separate earlier trace
observed `std.array.getAt` deoptimizing at `BC_CMP_LT` and subsequently
reporting index 49 out of bounds; its causal relation to this fix is unproven
and it remains an open tier-correctness investigation. The complete `test-vm`
run is not green on this worktree: after the focused regression passes, it
aborts in the existing asynchronous promotion-count assertion in
`vm_installs_and_executes_feedback_mid_tier_with_interpreter_deopt`. The
aggregate `zig build test` also has unrelated compile/link and contract-gate
failures, so neither suite is claimed as passing.

### 2026-09-24 linked-image duplicate admission work removed

The current default VJBlog path exposed a launcher/runtime boundary cost that
was not visible in the runtime-only trace. The `vj` launcher validated an
adjacent image by fully deserializing it, destroyed that module, then `exec`'d
`vj-server`, which reopened and fully scanned/deserialized the same 20 MiB
image. The runtime trace showed a 47.5-49.2 ms linked-image payload scan, while
external time-to-health exceeded the trace's listener-ready time by roughly
100 ms. This was duplicated cache admission, not source parsing or route
execution.

The launcher-owned local-artifact boundary validates source/compiler/runtime
and dependency-graph identity plus the manifest's image size/mtime. The
launcher passes an internal trusted-local-image handoff to `vj-server`; the
server still performs full header, ABI, bounds, and bytecode-structure
validation, but no longer rescans immutable payload bytes a second time after
`exec`. Direct `vj-server image.vjimg` execution continues using strict payload
verification. At this revision point the launcher selector still materialized
and discarded a module before `exec`; the follow-up section below records the
separate fix that removes that duplicate deserialize. The artifact-selection
regression checks automatic selection and strict direct-image behavior.

ReleaseFast default-lane `/health` measurements, all HTTP 200 and exit 0:

| Revision point | Rounds (ms) | Median |
|---|---:|---:|
| Before trusted local-image admission | 212.4, 171.7, 170.0 | 171.7 ms |
| Launcher trust boundary, runtime still strict | 185.5, 132.6, 133.1 | 133.1 ms |
| Trusted single-load handoff | 113.8, 79.0, 71.8, 74.4, 80.9 | 79.0 ms |

These are sequential local samples, not randomized paired trials; the change
is strongly consistent with removing repeated image work but the exact causal
share is not isolated. A separate traced run selected `linked-image`, reported
`startup.image.linked.trusted-no-payload-scan` in 0.001 ms, `artifact.load` in
1.402 ms, listener readiness at 9.532 ms, and first health at 74.640 ms
(trace-enabled diagnostic). The default command is materially faster on this
cached VJBlog graph, but the remaining external-to-runtime gap and the
source-cold path remain open; this is not yet a Node-parity claim. Next, trace
launcher-before-exec time without perturbing the no-trace benchmark, then
reduce the remaining source-cold VJBlog bootstrap/first-use cost at its actual
owner and compare equivalent Node/VJ route graphs.

### 2026-09-23 source-cold owner split and Node-control audit

After the launcher single-deserialize correction, the measured product gap was
rechecked using the benchmark's explicit source lane. Five ReleaseFast
source-compiled, cold-cache `/health` launches returned HTTP 200 and exited 0;
time-to-first-healthy-response was 374.0, 377.1, 386.3, 472.6, and 533.6 ms
(median 386.3 ms). A separate three-run interpreter control with baseline and
mid-tier disabled measured 391.2 ms median (371.4, 391.2, 392.1 ms). These
small sequential samples do not establish that tiering has zero value, but
they provide no evidence that the current tier toggle removes the cold-start
gap.

The `node-equivalent` lane measured 54.3, 55.3, 56.1, 56.6, and 100.0 ms
(median 56.1 ms), with every process serving HTTP 200 and exiting normally.
This is not an accepted apples-to-apples result: the Node fixture
`benchmarks/http/nodeVjblogExpressEquivalentServer.mjs` currently registers
only `/health`, `/api/metadata`, `/api/posts`, and a fallback, while the VJ
profile trace recorded 42 route records (19 exact routes) and startup runs the
full VJBlog route/middleware graph. Keep the result as evidence of a current
startup gap, not as a parity ratio; the Node fixture must first implement the
same route and middleware graph and database readiness contract.

A separate traced source-cold round measured external readiness at 482.8 ms,
internal `listener.ready` at 424.9 ms, and `startup.end` at 489.7 ms. Diagnostic
phase values were 0.36 ms parsing, 39.4 ms source interface preparation,
60.5 ms semantic analysis, 0.65 ms IR, 0.09 ms bytecode, and 397.5 ms in
`vm.top-level.run`. The trace contained 225 lazy-body events whose summed
durations include per-event trace I/O and therefore are not a clean CPU cost.
With `VJ_HTTP_PROFILE` in a separate attribution run, only five source-owned
function bodies invoked semantic/IR/bytecode materialization before the
first-health workload: summed 7.89/6.03/0.24 ms respectively. Most other
materializations came from authenticated mapped bytecode slices. This rules
out the simplistic hypothesis that hundreds of independent source
recompilations account for the entire cold gap. The leading measured owner is
synchronous application/bootstrap execution to listener readiness; a
low-overhead CPU profile and a route-equivalent Node control are still needed
before choosing which startup work can be removed, precomputed, or safely
overlapped.

The directly inspected V8 design evidence gives a bounded borrowing lesson.
V8's preparser does only syntax/scope work for deferred functions; demanded
functions are fully compiled later. Its current `LazyCompileDispatcher` queues
jobs, advances them on idle/main-thread phases, runs eligible parse/compile
work in background threads, finalizes on the main thread, and blocks with
`FinishNow` when execution immediately requires a pending function. V8 also
uses explicit compile hints for startup-critical functions. These mechanisms
do not imply that VJ should asynchronously compile a function after its call
has already arrived: VJ may instead use prior validated startup feedback or
an explicit static startup hint to start body compilation early. However, the
measured source-body compilation share is currently too small to justify
making this the primary cold-start change. Sources: [V8 lazy parsing](https://v8.dev/blog/preparser),
[current V8 lazy compile dispatcher](https://chromium.googlesource.com/v8/v8/%2B/refs/heads/main/src/compiler-dispatcher/lazy-compile-dispatcher.h),
and [V8 explicit compile hints](https://v8.dev/blog/explicit-compile-hints).

The next acceptance work is therefore twofold: make the Node control register
the same VJBlog route/middleware graph, then profile the VJ top-level bootstrap
with sampling that does not emit one flushed event per function. Do not spend
the next optimization on semantic/IR body compilation unless that new evidence
shows it is material. The ordinary source-free lane remains substantially
faster after an artifact exists, but the first source-cold command has not met
the Node-speed requirement.

### 2026-09-24 launcher admission double-deserialize removed

The artifact-selection gate failed with two
`startup.image.prepared.deserialize` events for one prepared-image launch.
Keeping the temporary fixture and inspecting its trace identified both owners:
the launcher selector deserialized the prepared image to decide whether it
could select it, then `exec` handed the same path to `vj-server`, which
deserialized it again. The launcher admission took only 0.399 ms for the small
fixture, so this defect explained duplicated work and a broken single-load
contract, but did not establish that it dominated VJBlog's earlier 79 ms median.

The selector now has an explicit local-admission-only mode. It validates the
prepared/linked manifest, compiler/runtime identity, source and dependency
graph fingerprints, and published image size/mtime, then returns the candidate
path without constructing and discarding a `BCModule`. After `exec`, the
runtime still validates image format, ABI, bounds, and bytecode structure and
performs the single deserialize. The strict explicit-image path remains
unchanged. `check_vj_run_artifact_selection.py` passed, including its prepared
single-deserialize assertion and direct strict-image checksum assertion.

The ReleaseFast `/health` benchmark was rerun after the fix without startup
tracing: five samples were 54.05, 35.23, 33.24, 32.54, and 34.66 ms (median
34.66 ms); all returned HTTP 200 and exited 0. The one-round trace-enabled
control explicitly reported `executionMode=linked-image` and
`artifactSelection=linked-image`, also HTTP 200 and exit 0. These measurements
are not a controlled paired trial against the prior sequence and the benchmark
metadata marks its cache mode unverified, so the lower median is a new baseline,
not a causal speedup claim. The prepared fixture proves the exact duplicate
deserialize was removed. Source-cold startup and equivalently configured Node
route-graph comparison remain open.

### 2026-09-23 source-cold repeated module identity canonicalization removed

A low-overhead source-cold run had previously sampled repeated
`module_cache_key -> module_loader_load` and package-resolver filesystem work
during first-use startup. Source inspection found that the loader already
cached import resolution and canonical module identities, but
`module_loader_load()` bypassed that owner cache for its self-import guard:
`module_paths_share_cache_key()` called `realpath` independently for both the
resolved module and importing module on every load attempt. Lazy global/member
resolution can re-enter this loader many times while the VM initializes the
application, so this duplicated canonicalization was charged to
`vm.top-level.run`, not the parser/IR phases.

The self-import guard now resolves both identities through the existing
loader-lifetime canonical-path cache, retaining direct string equality and a
filesystem canonicalization fallback when the loader resolver cannot resolve
the paths. It changes neither module contents nor source/cache authentication.
The regression fixture repeats a non-canonical `sub/../entry.vj` self-import
and verifies that both attempts still fail with the same self-import error.
The module suite passed 60/60 and module edge-case suite passed 36/36. The
ReleaseFast build completed through `scripts/maintenance/vj_build.sh`.

A sequential five-round A/B used the same ReleaseFast build configuration,
source-compiled `vjblog/api.vj`, isolated runtime roots, cold application
artifact caches, `/health`, one request, and concurrency 1. Only the
self-import identity implementation differed:

| Identity check | Ready time, ms | Median | VM execution, ms (median) |
|---|---|---:|---:|
| Previous direct `module_cache_key`/`realpath` calls | 430.37, 481.25, 492.80, 492.37, 492.03 | 492.37 | 404.92 |
| Loader canonical-path cache | 273.20, 268.83, 266.01, 265.76, 265.49 | 266.01 | 192.17 |

All ten launches returned HTTP 200 and exited 0. The observed median ready-time
difference is 226.36 ms (46.0%); the VM-execution median differs by 212.75 ms,
while semantic/frontend time differs by only about 7 ms. This strongly
supports repeated module identity canonicalization as a major first-use
startup cost in this workload. The runs were sequential, not randomized or
interleaved, and the OS filesystem cache was not reset; the measured
difference is evidence for this workload, not a universal speedup guarantee.
The exact benchmark records are retained outside the checkout at
`/Users/linkworld01/.cache/vj-startup-investigation-20260923/baseline-old.json`
and `/Users/linkworld01/.cache/vj-startup-investigation-20260923/after-new.json`.

This removes one repeated filesystem identity lookup path; it does not close
the whole source-cold gap. The current 266 ms VJBlog sample is still not a
valid Node.js parity claim because the existing Node lane uses a smaller route
and middleware graph. The next optimization must profile the remaining
~192 ms VM/top-level startup with the same route-equivalent workload and
identify the next repeated owner cost before broad architectural replacement.

### 2026-09-23 post-fix startup trace narrows the next owner

One trace-enabled ReleaseFast source-cold `/health` round after the canonical
identity fix returned HTTP 200 and exited 0. It reached listener-ready at
227.98 ms and first healthy response at 271.66 ms. The trace is diagnostic and
adds per-event overhead; the untraced five-round median above remains the
performance measurement. The trace partitions the remaining path as follows:

| Phase | Trace duration |
|---|---:|
| Source interface preparation | 34.17 ms |
| Semantic analysis | 52.70 ms |
| VM top-level execution | 191.83 ms |
| First-use mapped/lazy body materialization events | 224 events, 38.84 ms summed |

The summed body-materialization duration is included within VM execution and
must not be added to it. Event detail also shows route-registration progress
through the read, auth, and mutation route groups before listener readiness.
This narrows the next source-cold owner to actual top-level application and
route-registration execution plus first-use function-body admission; it does
not support spending the next iteration on parser or IR optimization. It also
does not prove that all 224 body admissions are avoidable: some are genuinely
needed to construct the same application graph. Any eager/prepared alternative
must preserve source semantics and be compared against the same route graph.

The complete instrumented event record is retained at
`/Users/linkworld01/.cache/vj-startup-investigation-20260923/trace-current.json`.
The next experiment should split route registration from handler execution and
measure a minimal direct-run fixture alongside the full VJBlog graph, then
verify the Node control implements that same graph before computing a parity
ratio.

### 2026-09-23 fresh source-cold trace and route-builder attribution limit

A fresh ReleaseFast source-cold run used the checked-in benchmark harness with
one `/health` request, concurrency 1, and an isolated runtime/cache root. It
selected `source-compiler`, returned HTTP 200, and exited 0. Spawn-to-ready was
249.19 ms; listener-ready was 218.87 ms. The uninstrumented sibling run reached
ready in 254.67 ms. These are individual diagnostic/control observations, not
a Node parity claim.

The new startup trace attributes 0.33 ms to source parsing, 23.95 ms to
semantic analysis, 18.22 ms to semantic-pack admission, 13.70 ms to dependency
initializers, and 188.66 ms to top-level entry execution. Bytecode module
deserialization took 7.43 ms total through the lazy-slice section: its phase
records expose cumulative `duration_ms` as well as `exclusive_duration_ms`,
so the three records must not each be counted as 7.43 ms. There were 280
lazy-bytecode materialization events in this
trace; their summed 38.84 ms is an inclusive sub-cost, not additional wall
time. The greatest single named event was a source-owned module hydration at
27.59 ms, measured by the application log rather than the phase trace.

The function-level profile again attributed about 72.23 ms inclusive to
`buildBlogApiApplication`, 48.01 ms to `registerReadApiRoutes`, and 31.40 ms to
its nested `registerReadRoutes`. These intervals overlap. The current VJBlog
path registers route batches directly; it does not call `useRouter`, so the
previous suspicion that route mounting repeatedly rescans the accumulated
parent router is not supported for this workload. Existing `rMakeAppendedBatch`
already derives metadata only for the appended suffix, and native array push
uses geometric capacity growth. Neither should be labeled quadratic without
new evidence.

The refreshed evidence changes the next investigation: the major remaining
wall-time owner is application top-level execution, with semantic analysis a
smaller but measurable component. Route registration is a material sub-cost,
but the available function profiler omits most `routerRegisterCore` functions,
uses a process-global mutex, and reports inclusive durations. Do not change
the route data structure based on that profile. The next valid optimization
must either add owner-local attribution for route-batch construction and lazy
body materialization, or demonstrate a specific repeated operation in the
unprofiled call path. Compare only after the Node control represents the same
route and middleware graph. The captured records are
`/tmp/vjblog-startup-trace-current.json`,
`/tmp/vjblog-function-profile-current.json`, and
`/tmp/vjblog-function-profile-current.tsv` on the investigation host; they are
diagnostic scratch files and are not committed artifacts.

### 2026-09-23 continuation: fresh source-cold profile and stale-server cleanup

The previously observed process PID 30657 was revalidated as the fixture
`vj-compiler run tests/express/autoNativeRouteServer.vj`. It had been alive for
over eight hours with only TCP port 39226 in `LISTEN` and no accepted client
socket. The fixture calls the intentionally blocking `run(app, port)` and has
no normal return path. This was an orphaned test server, not an active compiler
or build; sending `SIGTERM` to that exact PID released the port. Future server
fixture invocations used for diagnostics must be supervised by a harness with
a bounded lifetime and verified graceful shutdown.

A fresh current-checkout diagnostic sweep ran three independent ReleaseFast
source-cold VJBlog processes with a temporary runtime/database, one
`GET /health` request per process, and startup tracing enabled. All returned
HTTP 200 and exited 0. Spawn-to-ready was 248.26, 244.13, and 246.42 ms
(median 246.42 ms); listener-ready was 215.55, 213.56, and 216.05 ms. Phase
durations were approximately 0.30-0.34 ms for parsing and 22.82-24.58 ms for
semantic analysis. `vm.top-level.run` took 186.03-190.86 ms. The result
confirms that frontend optimization is not the next material source-cold
target for this application graph.

A separate one-process diagnostic enabled `VJ_VM_FUNCTION_PROFILE` without
startup event tracing. It reached ready in 239.68 ms and exited 0. The
function profiler is lock/timestamp instrumented, so this is attribution data,
not an uninstrumented timing sample. Inclusive totals were:

| Function | Calls | Inclusive time |
|---|---:|---:|
| `vjblog/api.vj::main` | 1 | 182.51 ms |
| `vjblog/api.vj::startApiApplication` | 1 | 179.62 ms |
| `vjblog/src/api/appBootstrap.vj::buildBlogApiApplication` | 1 | 69.29 ms |
| `vjblog/config/apiRoutes.vj::registerReadApiRoutes` | 1 | 46.28 ms |
| `vjblog/src/api/routes.vj::registerReadApiRoutes` | 1 | 32.40 ms |
| `vjblog/src/api/routes.vj::registerReadRoutes` | 1 | 30.22 ms |
| `vjblog/src/api/appBootstrap.vj::validateBlogApplication` | 1 | 18.98 ms |
| `vjblog/src/bootstrap/provisioning.vj::validateBlogApplication` | 1 | 14.24 ms |

These are nested inclusive measurements and MUST NOT be summed. This evidence
narrows the next step to low-overhead sampling/owner attribution inside the
necessary application bootstrap and route construction, followed by a Node
control with the same complete route, middleware, and readiness graph. It does
not justify deleting validation/routes, copying application-specific
workarounds into the language runtime, or claiming a Node parity ratio.

### 2026-09-23 startup-baseline A/B: first-use tiering is not a cold-start fix

The VM contains an opt-in V8/Sparkplug-inspired policy:
`VJ_VM_BASELINE_STARTUP_CHILDREN=1` sets `startup_execution`, causing
first-use managed child functions in the one-shot startup graph to compile to
and execute in the baseline tier instead of remaining in the interpreter.
Ordinary runs leave this option disabled. To test whether bytecode
dispatch/interpreter overhead is the dominant cold-start cost, ten
interleaved source-cold ReleaseFast VJBlog processes were run (five off and
five on), each with a fresh temporary runtime/database, one `/health`
request, no startup event tracing, graceful shutdown, HTTP 200, and exit 0.

| Startup-child baseline | Ready samples (ms) | Median | Mean |
|---|---|---:|---:|
| Off | 243.02, 240.12, 240.51, 241.09, 239.47 | 240.51 | 240.84 |
| On | 242.56, 243.77, 243.61, 243.55, 242.41 | 243.55 | 243.18 |

The five paired differences (on minus off) were -0.46, +3.65, +3.09, +2.45,
and +2.94 ms. This small AB/BA sequence shows no startup benefit; its median
is about 3.03 ms slower with startup-child baseline enabled. It is not a Node
comparison and must not be generalized beyond this graph.

A separate opt-in tier trace confirms the mechanism executed rather than
silently missing admission: 443 baseline functions were compiled, 441 were
executed, and reported compile times summed to 6.09 ms; generated baseline
code was about 1.17 MB across 340 distinct function identities. The trace
contains call-site sampling and tier events and is not a clean timing run.
Combined with the A/B, this evidence rejects "turn on first-use baseline" as
the next cold-start solution. For this workload, bytecode dispatch is not
proven to dominate the 186-191 ms top-level interval. Next measure mutually
exclusive costs of baseline dispatch, native/builtin calls, value/container
operations, and required application work; do not make the baseline policy
default or add more eager baseline compilation without a new positive A/B.

### 2026-09-25 paired cold-source and Node diagnostic

The current benchmark runner was exercised with the populated response
contract, six alternating source/Node process pairs, 300 requests per process,
concurrency 1 and 16, fresh migrated databases, and graceful shutdown required.
The measured workload was `GET /health`, `GET /api/posts`, and
`GET /api/metadata`; all 300 response bodies in every sample passed the same
literal fixture oracle. VJ artifact selection was observed as
`source-compiled` / `source-compiler`; Node was an ordinary Node process. No
startup trace was enabled for these latency and throughput samples.

| Runtime lane | Concurrency | Ready median (range) | Throughput median (range) | RSS median |
|---|---:|---:|---:|---:|
| VJ cold source | 1 | 298.29 ms (292.22-321.38) | 2,277 req/s (1,389-2,410) | 197.5 MiB |
| Node control | 1 | 59.87 ms (54.13-123.72) | 6,543 req/s (5,975-6,626) | 71.7 MiB |
| VJ cold source | 16 | 291.80 ms (286.06-310.25) | 3,246 req/s (3,111-3,323) | 149.4 MiB |
| Node control | 16 | 55.93 ms (53.99-91.20) | 14,352 req/s (12,430-14,839) | 73.2 MiB |

This confirms a large gap for this measured app/control pair, but it is not yet
accepted as language-level parity evidence: the Node control implements the
three exercised endpoints and registers the remaining route surface with
outside-workload handlers, while VJ loads and initializes its full application
module graph. Identical response bodies establish the tested API contract, not
identical startup work or handler implementation. The Node first round also
contains a visible readiness outlier; the six-round medians are reported
alongside ranges rather than dropping that sample.

The CLI's `Semantic analysis` timer is inclusive: it begins before the source
interface/import preparation call and ends after entry analysis. Therefore its
130.43 ms observation overlaps the separately reported 101.95 ms source
interface preparation; these are not additive costs and the 130.43 ms must not
be attributed to the semantic analyzer alone. A separate
`VJ_SEMANTIC_PROFILE=1` diagnostic measured 5.46 ms inside the entry
`semantic_analyze` call (one profiled sample, with instrumentation). The source
interface profiler observed 50 modules and 112 import edges, with 104.96 ms
total: 35.08 ms graph parsing and 69.88 ms publication/interface promotion;
these are profiler subphases, not proof that all applications pay the same
cost. The largest observed promotion was `transport.vj` at 26.30 ms.

The same traced source run reported VM top-level execution at 217.51 ms and
313 lazy-body materialization events summing to 38.60 ms of their individually
reported durations. VM intervals overlap child events and readiness, so they
must not be added together or interpreted as entirely pre-ready work. Parsing
(0.44 ms), IR generation (0.91 ms), and bytecode generation (0.92 ms) are small
in this sample. The next design investigation should first add disjoint,
exclusive timings around graph parsing, interface promotion, entry analysis,
and startup execution, then determine which work is required before readiness
and which belongs to deferred/runtime work. The evidence points to the
semantic/import pipeline and application startup work, rather than parser,
IR, bytecode generation, or more eager tiering.

The next acceptance step is to close the control's startup-work mismatch:
make the Node side exercise the same module/import and route/middleware setup
graph, then repeat randomized cold-source and Node runs with the same fixture
oracle. In parallel, split source-interface preparation and semantic analysis
into mutually exclusive owner costs; identify repeated graph walks and
dependency work before changing the compiler architecture. Keep the present
numbers diagnostic, and do not claim the Node-level target is met.

### 2026-09-24 route-bootstrap and VM call-path attribution

The prior route-batch profile used `time.nowMs()` around each inner batch. Those
inner sections were below its useful display precision, while the outer
`registerReadRoutes` interval remained about 46-48 ms. A gated profile was
added around the public route argument construction so method, path, handler,
and batch work can be separated. With the ReleaseFast compiler and a fresh
source-cache lane, three processes each completed 300 requests at concurrency
16 across `/health`, `/api/posts`, and `/api/metadata`; every run selected
`source-compiler`, validated all 300 response bodies, returned 300/300 HTTP
200, and shut down gracefully. Readiness was 424.28, 396.41, and 402.61 ms.

The diagnostic route profile measured method-array preparation at 0 ms, path
construction at 24-25 ms, handler-value construction at 20-21 ms, and the
final public route batch at 0-1 ms. Admin route batches each measured below
the 1 ms display resolution. This localizes most of the 46-48 ms public-route
interval to evaluating its route arguments; it does not yet identify the
specific VM operation responsible. The profile is opt-in and its millisecond
format rounds these sub-millisecond batches to zero, so the zero values are
upper-bound observations, not exact measurements. These runs are diagnostics,
not an A/B performance claim.

One additional opt-in VM execution profile over a source-cold process and 30
`/health` requests reported 162.4 ms across 8,697 `call_linked` instructions,
64.9 ms across 9,704 `call` instructions, 32.8 ms across 10,511
`load_global` instructions, and 17.1 ms across 2,147 `call_w` instructions.
This execution profile includes both startup and request work and is
instrumented; it cannot be treated as startup-exclusive cost or as a clean
latency comparison. The profile writer now also emits a top-opcodes-by-time
table, because count-only sorting concealed the call dispatch cost.

V8's Ignition implementation likewise separates call bytecodes and consumes
per-function feedback at the call handler; its design uses a register-based
interpreter. This is a mechanism reference for the next VJ call-path audit, not
evidence that copying V8's representation alone will improve this workload.
See [the V8 interpreter call handler](https://chromium.googlesource.com/v8/v8.git/+/master/src/interpreter/interpreter-generator.cc)
and [Ignition overview](https://v8.dev/docs/ignition).

Next: attribute `BC_CALL_LINKED` cost to global binding load, dynamic argument
validation, tier dispatch, and frame entry. Preserve imported-function
mutability and gradual-type checks; change the call path only after proving
which stage dominates, then run focused semantic tests and repeated ordinary
source-cold VJBlog and equivalent Node benchmarks. The profile gate initially
failed because it expected a bare `transform` name while the allocation report
uses a module-qualified function name; the checker now accepts either form.
The gate currently passes, and parses opcode counts only from the
count-ranked table so the additional time-ranked table is not double-counted.
This validates diagnostic output only; no runtime performance gain is
established by this work.

### 2026-09-24 async continuation tier trace refresh

The current `check_vjblog_continuous_mid_tier_region.sh` acceptance was run
against an isolated ReleaseFast linked artifact. It failed before its
performance assertions because `handlePostsListAsync$asyncBody` reported zero
typed field loads against the gate's minimum of four. The failure is a real
gate failure; it is not evidence that the continuation CFG itself failed.

A diagnostic linked-lane run rebuilt the artifact from the current source and
served 120 `/api/posts` requests at concurrency 1 with HTTP 200. The ordinary
mid-tier trace recorded one successful async-body publication for
`handlePostsListAsync$asyncBody`: 42 blocks, 295 nodes, 3 known calls, 20
generic calls, 21 dynamic boundaries, 4 shape guards, 4 field-offset
operations, and zero typed or scalar-replaced field loads. Compilation took
0.71 ms. The run had zero response bodies counted by the benchmark contract,
so it is compiler/tier diagnostic evidence only; it cannot support a request
performance claim.

The prior `schemaHealthStateAsync$asyncBody` tail-NOP observation is not
reproduced by this route's one successful continuation publication, and the
current gate failure points at typed-result specialization. Next trace why
the typed return contract of `publicSummaryPageResultFromRows` does not reach
the four result-field loads in the async handler. Preserve the gate and fix
the contract propagation owner; do not relax its typed-load threshold or
claim a throughput win from this diagnostic run. A body-validating paired
benchmark and the focused acceptance must pass after the implementation
change.

### 2026-09-24 source/default and steady-state evidence: route registration is not the hotspot

The ReleaseFast source lane and Node control were run with the same VJBlog
fixture, `/health,/api/metadata,/api/posts` request mix, 3,000 requests per
round, concurrency 16, keep-alive, response-body validation, and graceful
shutdown. Source-cold VJ selected the source compiler in every round and
measured ready at 415.86, 388.99, and 393.81 ms, with throughput 7,369.9,
7,535.1, and 7,443.3 req/s. The Node control completed all 3,000 validated
responses in every round and measured ready at 99.92, 55.35, and 60.68 ms,
with throughput 21,511.5, 20,598.8, and 20,445.7 req/s. These runs establish a
large source-cold gap for this graph; they do not alone prove complete
application equivalence.

The ordinary default lane was separately observed with startup tracing. Its
first invocation selected the source compiler and reached ready at 559.26 ms;
the next invocation selected a linked image but waited on producer publication
and reached ready at 868.54 ms; a subsequent linked-image invocation reached
ready at 31.95 ms. A later warm-default run reached ready in 31-34 ms, showing
that the authenticated linked artifact is already faster to admit than the
Node control's 56-60 ms warm process. However, its 3,000-request throughput
remained about 6.2-6.5k req/s. The warm ready result and source-cold result are
separate products and must remain separately reported.

A route-batch-local profile on the real source workload reported seven batches
(12, 2, 7, 4, 2, 17, and 6 routes); each source-array and derived-index span
rounded to 0 ms except one derived span at 1 ms. Route registration is therefore
not a material explanation for the measured startup or throughput gap. A
static/DB-backed `/health` comparison at 10,000 requests and concurrency 16
measured VJ warm-default throughput at 6,161-6,196 req/s with p50 about 2.44
ms, versus Node at 33,931-34,739 req/s with p50 about 0.39-0.40 ms. All
responses validated and all processes shut down gracefully. This isolates a
substantial request-execution gap even without the posts response path.

VJ HTTP profiling recorded roughly 0.10 ms in the VM owner dispatch window and
about 0.04-0.06 ms in the post-dispatch task checkpoint on sampled requests.
SQLite worker time was below 0.001 ms in the same samples; completion handoff
callbacks were around 0.001-0.005 ms. Therefore, optimizing SQLite execution
or route registration is not supported by these measurements. A tier trace of
1,000 `/health` requests showed 2,002 dispatch targets and continuation parks,
about 1,000 `healthAsync$asyncBody` continuations not scheduled because
continuation feedback was insufficient, and about 990
`schemaHealthStateAsync$asyncBody` continuation tier compilations rejected.
The mid-tier compiler's old `invalid_fallthrough` reason was found to mask
other failures; reason propagation was corrected, and subsequent traces
identified a no-successor terminal block in that async-body continuation.
This is a concrete compiler/continuation investigation lead, not yet a
performance fix or a proven causal explanation for the whole gap.

The schema-provisioning failure encountered during measurement also exposed a
fallback-state bug: an authenticated stale project semantic pack set an
aggregate-mismatch flag, after which a successful load of the matching
installed semantic pack was still rejected. The source launcher now rejects
only when that fallback has not loaded successfully. The focused
`make check-vj-semantic-aggregate-pack` check passed, and migration plus three
source-cold benchmark rounds completed successfully after the fix. Keep this
correctness repair distinct from the performance result.

Next target: inspect the reachable async-body continuation CFG at the reported
terminal bytecode block, correct the compiler/runtime contract so eligible
continuations can enter the mid tier without weakening feedback or safety
gates, then rerun focused VM continuation parity checks and the same warm
`/health` plus full-route workload against Node. Do not select route-index,
database, or additional eager-tier work without new measurements that make
those owners hot.

### 2026-09-24 full route-graph source-cold comparison and VM owner attribution

The Node VJBlog control now registers the same 42 final method/path routes in
the same order as `vjblog/src/api/routes.vj`, applies the global security and
transport middleware shape, applies bearer middleware to all 17 mutation
routes, validates the database before listening, and shares the VJ benchmark's
rate-limit ceiling. The measured public read handlers (`/health`,
`/api/metadata`, `/api/posts`) use the same isolated populated SQLite fixture
and independent response oracle. This fixes the previous three-route control's
route-graph mismatch. The other 39 Node handlers remain explicit placeholders;
their endpoint behavior and imported module graph are not yet equivalent, so
this is evidence for startup graph construction and the three tested read
paths, not full VJBlog product parity.

Three source-cold ReleaseFast rounds per runtime used 3,000 requests at
concurrency 16, keep-alive, the same three request paths, populated fixture,
and graceful shutdown. All six rounds returned 3,000/3,000 HTTP 200 responses,
validated 3,000/3,000 bodies, and exited without forced shutdown.

| Runtime | Ready samples (ms) | Median ready | Throughput (req/s) | Median RSS |
|---|---|---:|---:|---:|
| VJ `vj run vjblog/api.vj`, source-cold | 393.30, 377.50, 380.56 | 380.56 ms | 7,623, 7,852, 7,756 (median 7,756) | 467.9 MB |
| Node full route-graph control | 62.34, 59.75, 54.20 | 59.75 ms | 21,134, 20,859, 20,665 (median 20,859) | 92.7 MB |

On these runs VJ readiness is 6.4x Node and request throughput is 2.7x lower.
The throughput values are the same decimal order of magnitude, but readiness
and memory are not comparable yet. Since Node's remaining handler/module graph
is not equivalent, do not call this a complete Node parity result or accept it
as final objective evidence. Raw machine-readable runs are
`/tmp/vjblog-parity-source-final.json` and
`/tmp/vjblog-parity-node-final.json` on the measured host.

An opt-in VJ managed-function profile on the same source-cold app attributed
inclusive time to `startApiApplication` (218.3 ms),
`buildBlogApiApplication` (116.7 ms), `config/apiRoutes.registerReadApiRoutes`
(66.5 ms), and nested `src/api/routes.registerReadRoutes` (44.6 ms).
These intervals are nested and were collected with a timestamp and mutex on
each managed activation; they identify the application startup owner but are
not mutually exclusive phase costs and must not be summed or used as timing
samples. Separately, uninstrumented launches continue to report roughly
91-94 ms for 50 source interfaces, 118-123 ms semantic analysis, under 1 ms
parsing, and roughly 350-380 ms of VM execution through readiness and request
completion. The next root-cause step is lower-overhead, mutually exclusive
attribution inside route-batch construction and the top-level VM call path;
then fix the largest required cost and rerun these same paired workloads.
`RUN-REBUILD-009` remains open.

### 2026-09-24 current-tree startup and steady-state rebaseline

The current working-tree candidate was built as macOS ReleaseFast through the
repository entrypoint `scripts/maintenance/vj_build.sh`. A direct `zig build`
first failed because Zig 0.16's bundled libc++ references `INFINITY` without
including its defining header; the repository entrypoint applied the existing
temporary libc++ overlay and completed the build, including stdlib pack
publication. The script's final temporary-cleanup guard incorrectly reported
an active repository build after the build processes had exited. The generated
`vj`, `vj-compiler`, and `vj-server` binaries were present and executable.

**2026-09-25 verification update:** the build graph now prepares and selects the Zig 0.16 libc++ overlay itself in `build.zig::prepareZigLibcxxOverlay`, before build steps are constructed; the script verifies that the offending `INFINITY` token is absent and fails closed if Zig changes the source layout. This is no longer dependent on entering through `scripts/maintenance/vj_build.sh`. Direct `zig build --release=fast --prefix <isolated-prefix>` completed successfully in the current tree, as did direct `zig build test-vm` with the two focused continuation-test filters. The repository has one explicit written incident record for the original direct-build failure; that does not establish the total number of occurrences in chat or older unrecorded runs. If a new direct Zig invocation reports the same error, first inspect whether `prepareZigLibcxxOverlay` ran and whether the pinned Zig source layout changed; do not count the earlier failure as a current blocker.

The artifact selector regression initially stopped at its service/CLI ABI
preflight: `include/vj/run_cache_contract.hpp` had advanced to ABI 39 while
`scripts/product/vjblog/compiler_service.py` still declared 38 and pointed to
the old header location. The service constant/comment were synchronized to
ABI 39 and the shared contract header; `check_vj_run_artifact_selection.py`
then passed its image/cache selection, invalidation, fallback, and native
control cases. `check_vj_semantic_aggregate_pack.py` also passed.

Three ReleaseFast source-cold VJBlog processes used the real public command
`vj run vjblog/api.vj`, disabled adjacent artifacts and source cache, started
with one isolated benchmark runtime root (run-cache selection disabled),
reached `/health`, then handled 30
requests at c1 and shut down gracefully. All returned 30/30 HTTP 200. Their
spawn-to-ready times were 442.47, 415.71, and 433.96 ms (median 433.96 ms).
The source phase reported 50 source interfaces prepared in 100.95-107.19 ms;
parsing was about 0.45 ms, semantic analysis 130.65-137.11 ms, and IR plus
bytecode about 9-13 ms. A 300-request c16 source-cold follow-up produced
2,377-2,417 req/s (median 2,407) and 381.37-401.25 ms readiness, with 300/300
HTTP 200 and graceful shutdown in each round. These are diagnostics from this
worktree on one macOS host, not a parity claim.

The current candidate checks whether source-interface preparation is needed
before entering the graph preparation pass. A direct cold public `vj run`
with adjacent artifacts disabled reported `lane=1 required=1 trusted-image=1`
and still prepared the 50 interfaces. Therefore the ready-interface skip
branch does not remove the measured cold VJBlog preparation cost. Do not credit
this candidate for source-cold startup until a matching workload takes the
`required=0` path and a repeated benchmark shows a causal gain without changing
the application graph or artifact validity rules.

The benchmark's Node-equivalent VJBlog server registers `/health`,
`/api/metadata`, and `/api/posts`, while the VJ app initializes its full API
route graph. With this limitation stated, three Node c16/300 runs measured
14,892-15,544 req/s (median 15,192) and 53.54-80.52 ms to ready. This is a
diagnostic gap only; body validation is not implemented in this harness
(`validatedResponseBodies=0`), and startup setup graphs are not yet equivalent.
An additional c1/30 probe returned 30/30 HTTP 200 on both sides but is too
short for a stable throughput comparison.

The ordinary `vj run` lane with persistent artifacts enabled selected a
`linked-image` in all three traced rounds, proving those rounds were warm and
source-free. Readiness was 31.84-41.75 ms; listener-ready was 9.15-20.83 ms;
startup-end was 78.92-90.12 ms. The first image/artifact load took 9.81 ms and
the next two about 0.41 ms, consistent with filesystem page-cache warming.
The untraced five-round lane returned 300/300 HTTP 200 with 26.34-31.33 ms
readiness and 5,842-5,980 req/s, but the harness marked artifact selection
`unverified`; these values are provisional timing only, not verified cache-hit
performance. Prepared/linked repeat-run data cannot satisfy the ordinary
first-source-run requirement.

Next: preserve RUN-REBUILD-009 as open. First make the Node control execute the
same full route/middleware registration graph and add response-body
verification, then compare randomized repeated empty-cache `vj run` and Node
startup rounds. For VJ, collect mutually exclusive low-overhead costs inside
the 50-module interface decision/preparation and the top-level application
bootstrap; optimize only a necessary measured owner. Current evidence does
not support treating parser speed, startup baseline JIT, or the ready-interface
skip candidate as the principal cold-start fix.

### 2026-09-23 indexed lazy-body lookup: final linked-path verification

The final ReleaseFast compiler includes both binary-search lookup for sorted
body slices and indexed alias handling in the linker. The latter replaces
per-alias scans for an existing function slice and for a source body with a
function-index bitmap plus a code-range-to-slice index. The index helper stays
internal to codegen/runtime and does not expand the public bytecode API.

The ReleaseFast build passed. The bytecode suite passed 62/62. The
`check_vj_startup_lazy_dependency.py` gate passed, covering a prepared image,
first-call dependency-body materialization, native control, and corrupt-image
rejection. The gate had initially failed because it counted the VM publication
event and bytecode-provider event as separate materializations; the assertion
now checks the VM-owned publication boundary and permits the provider's single
paired observation.

Three uninstrumented ReleaseFast source-cold VJBlog smoke runs reached readiness
in 260.80, 255.29, and 253.93 ms (median 255.29 ms); all selected
`source-compiler`, returned HTTP 200, and shut down gracefully. A separate
trace-enabled process reached readiness in 265.02 ms and recorded 280 provider
body-materialization events totaling 40.62 ms. This does not prove an
end-to-end improvement over the prior implementation; this change closes the
quadratic worst-case lookup path, not the measured startup gap. In that trace,
semantic analysis was 26.40 ms, semantic-pack admission 19.92 ms, dependency
initialization 15.77 ms, and route registration reached its final bootstrap
marker about 75 ms after application-builder entry. The body-materialization
sum is inside VM execution, and parent/child phase values overlap. A valid Node
comparison still requires equivalent route, middleware, and startup-validation
workloads.

### 2026-09-23 lazy-body index complexity repair

The authenticated startup-image body-slice table is serialized in ascending
function-index order: the writer visits the function table once in index
order. Deserialization now validates that canonical order rather than merely
checking duplicate indices. The linker also sorts its relocated/alias slice
table by function index before publication. This makes binary search a valid
invariant for every accepted table and every linked in-memory module.

Three repeated operations previously searched the complete slice table for a
single function: startup-image admission checked each lazy function this way,
first-call materialization did it again, and reserializing a linked lazy image
looked up the body in the same way. With F lazy bodies this produced O(F^2)
index comparisons for batch validation/materialization. They now share a
function-index binary-search helper, reducing those batches to O(F log F) and
each first-use lookup to O(log F). Linker input-slice lookup uses the same
helper; slice ownership, checksum verification, lazy publication, and execution
semantics are unchanged.

The focused ReleaseFast bytecode suite passed 62/62, including mapped-body
serialization and first-call materialization. The lookup helper remains an
internal codegen primitive rather than a new public bytecode ABI. The changed
C++ translation units and bytecode tests also passed a direct Clang C++20
syntax check. The full ReleaseFast VJ compiler then
built successfully using the repository's disposable Zig 0.16 libc++ overlay.
A five-process source-cold VJBlog smoke run selected `source-compiler`, served
HTTP 200 in every process, and exited gracefully. Spawn-to-ready samples were
246.79, 250.96, 254.56, 277.77, and 292.58 ms; these noisy samples are a
post-change sanity check only, not a before/after performance claim. The
algorithmic work removal is proven by the implementation; an isolated
before/after startup delta and the remaining top-level bootstrap cost remain
open.

### 2026-09-23 VJBlog prepared-image local-admission contract repaired

The VJBlog compiler service produced a valid prepared image and complete
source graph, but its Python-written manifest omitted `image_size` and
`image_mtime`. The ordinary `vj run` launcher intentionally uses those fields
for constant-time local image admission before `exec`; without them it rejected
the prepared image and continued to a linked-bytecode artifact. This was not a
source-graph mismatch: all 86 recorded graph-source SHA-256 values reproduced
the manifest graph digest, and the image's compiler identity matched the
launcher identity. Explicit `.vjimg` execution restored state successfully.

The service manifest writer now records source and image size/mtime values
alongside graph identity. The clean-launcher regression uses a process-specific
trace and an ordinary direct `vj run`; it requires the accepted artifact to be
`prepared-image`, requires `startup.state.restore` and
`module.initialize.skipped`, and rejects source parse/semantic/IR/bytecode
phases. The ReleaseFast check passed on a clean staged package.

The regular default benchmark lane then ran three VJBlog `/health` launches.
Every run selected `prepared-image`, returned HTTP 200, and exited gracefully.
External spawn-to-ready was 48.52, 33.63, and 33.44 ms (median 33.63 ms);
listener-ready was 26.93, 12.38, and 13.22 ms. This verifies the warm,
source-free direct-run path, not empty-cache first-ever startup or Node parity.
The remaining source-cold owner is still application bootstrap and first-use
work; continue optimizing that path against an equivalent Node route graph.

An attempted macOS `sample` capture with explicit source execution confirmed
the compiler process and listener lifecycle, but captured only the idle
`uv__io_poll`/`kevent` stack after readiness. It provides no startup-hot-stack
evidence and MUST NOT be used to select an optimization. A usable low-overhead
startup sampling window remains open.

### 2026-09-23 root-cause boundary: compile caching is not application-state restore

The current Node.js 26.10 documentation distinguishes three mechanisms that
must not be conflated in the VJ startup comparison:

1. Node's resolved-filename module cache prevents a module from executing more
   than once within one process. A fresh `node app.js` process starts with a
   fresh module cache.
2. Node's on-disk module compile cache stores V8 code cache for subsequently
   loaded modules. It reduces compilation work on later runs; it does not
   suppress execution of application top-level code.
3. V8 startup snapshots can skip the snapshot-builder entrypoint at runtime,
   but Node documents this as an explicit build-time product. The documented
   user-land snapshot flow has a single entrypoint (normally bundled) and a
   deserialize-main function; it is not the semantics of an ordinary first
   `node app.js` invocation.

Express likewise defines method/path/handler routes during application setup;
the handler runs when a request matches. Consequently, a cold-source startup
comparison must either execute equivalent application setup in both systems,
or label the VJ prepared-image result as a separately built snapshot product.
It is incorrect to compare VJBlog's full route graph with a Node process that
registers only `/health`, `/api/metadata`, and `/api/posts`, then attribute the
entire difference to the language runtime.

The current VJ evidence points away from parser/JIT work as the next
optimization: the source-cold VJBlog trace measured parsing near 0.3 ms,
semantic analysis near 23 ms, and roughly 186-191 ms in top-level execution.
Application profiling assigned roughly 69 ms to `buildBlogApiApplication`
and roughly 30-46 ms to read-route registration, with inclusive parent/child
intervals that must not be summed. Enabling startup-child baseline compilation
compiled hundreds of functions but did not improve readiness (five-round
median 243.55 ms enabled versus 240.51 ms disabled). This rejects “turn on
more baseline JIT during startup” as a supported fix for this workload.

Decision: preserve the accepted prepared-image path as the optimized repeat-run
product; do not treat it as ordinary source-cold evidence. For the cold-source
gap, optimize only a measured necessary owner in application bootstrap or
first-use module/body admission, and require a Node control with the same
complete route and middleware graph before claiming a comparative win. Before
replacing route registration structures, add owner-local low-overhead evidence
inside route-batch construction; the existing inclusive VM profiler is not
sufficient to justify such a rewrite.

Primary references:

- [Node.js 26.10 module caching](https://nodejs.org/api/modules.html)
- [Node.js 26.10 module compile cache](https://nodejs.org/api/module.html)
- [Node.js 26.10 startup snapshot](https://nodejs.org/dist/latest/docs/api/all.html)
- [Express routing](https://expressjs.com/en/guide/routing.html)

### 2026-09-23 startup-baseline A/B: first-use tiering is not a cold-start fix

The VM contains an opt-in V8/Sparkplug-inspired policy:
`VJ_VM_BASELINE_STARTUP_CHILDREN=1` sets `startup_execution`, causing
first-use managed child functions in the one-shot startup graph to compile to
and execute in the baseline tier instead of remaining in the interpreter.
Ordinary runs leave this option disabled. To test whether bytecode
dispatch/interpreter overhead is the dominant cold-start cost, ten
interleaved source-cold ReleaseFast VJBlog processes were run (five off and
five on), each with a fresh temporary runtime/database, one `/health`
request, no startup event tracing, graceful shutdown, HTTP 200, and exit 0.

| Startup-child baseline | Ready samples (ms) | Median | Mean |
|---|---|---:|---:|
| Off | 243.02, 240.12, 240.51, 241.09, 239.47 | 240.51 | 240.84 |
| On | 242.56, 243.77, 243.61, 243.55, 242.41 | 243.55 | 243.18 |

The five paired differences (on minus off) were -0.46, +3.65, +3.09, +2.45,
and +2.94 ms. This small AB/BA sequence shows no startup benefit; its median
is about 3.03 ms slower with startup-child baseline enabled. It is not a Node
comparison and must not be generalized beyond this graph.

A separate opt-in tier trace confirms the mechanism executed rather than
silently missing admission: 443 baseline functions were compiled, 441 were
executed, and reported compile times summed to 6.09 ms; generated baseline
code was about 1.17 MB across 340 distinct function identities. The trace
contains call-site sampling and tier events and is not a clean timing run.
Combined with the A/B, this evidence rejects "turn on first-use baseline" as
the next cold-start solution. For this workload, bytecode dispatch is not
proven to dominate the 186-191 ms top-level interval. Next measure mutually
exclusive costs of baseline dispatch, native/builtin calls, value/container
operations, and required application work; do not make the baseline policy
default or add more eager baseline compilation without a new positive A/B.
