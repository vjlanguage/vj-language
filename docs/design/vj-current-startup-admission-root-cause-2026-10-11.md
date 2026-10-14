# Current Startup Admission Root Cause

Status: baseline publication change implemented and diagnostically remeasured.
No product performance gain is claimed yet.

## Confirmed current path

An ordinary source launch of `vjblog/api.vj` uses the C++ component product
owner with adjacent artifacts disabled. The retained startup trace reports:

| Phase | Wall time | Evidence status |
| --- | ---: | --- |
| Semantic analysis | 144.643 ms | Diagnostic interval |
| Checked-program lowering | 110.164 ms | Diagnostic interval |
| Checked-program admission | 128.386 ms | Diagnostic interval |
| Native baseline catalog | 79.862 ms | Diagnostic interval |
| Component-session admission | 168.279 ms | Encompassing interval |

The intervals are nested. They must not be summed, and the run is excluded from
performance scores because it was stopped before `listener.ready` and before a
validated HTTP response. The complete raw trace and command identity are in
[`component-startup-attribution-20261011`](../plan/evidence/component-startup-attribution-20261011/summary.json).

## Root-cause boundary

The current product does not spend its startup budget on one obsolete generic
IR stage. It performs three distinct kinds of work:

1. complete semantic admission of the transitive static graph;
2. construction of executable checked tables, frame layouts, operation plans,
   captures, call targets, and root maps for the admitted closure;
3. eager native emission and publication for the entire executable catalog.

The first category is required by the selected language contract, including
validation of uncalled bodies. The second and third categories are executable
materialization policy. Treating all three as one compiler phase prevents a
causal decision and encourages optimizations that either weaken validation or
move the same work behind a benchmark boundary.

The source shows that `publish_tables` first admits every body, then may rerun
the full admission after forwarding-call folding and again after leaf inlining.
The replacement design must measure these passes separately before deciding
whether the rewrites belong in ordinary source startup, artifact production,
or a later tier.

That measurement is now available. Before the change, the VJBlog trace showed
58.414 ms for initial admission, 2.062 ms for forwarding rewrite, and 60.942
ms for forwarding re-admission. After the change, ordinary baseline
publication reports 55.900 ms for initial admission and 2.478 ms for layout
capture, with no rewrite or re-admission phases. The encompassing checked
program admission fell from 127.178 ms to 59.882 ms in these two diagnostic
runs. This is a causal startup attribution, not a Node.js parity result: both
runs were stopped before `listener.ready` and before a validated HTTP response.

## Design decision

Keep complete static checking as the publication gate. Split executable
materialization into an explicit, immutable package phase and a runtime
promotion phase:

- semantic facts and rejection remain eager and complete;
- checked tables retain the authoritative source-to-runtime identities;
- baseline code is materialized only for a declared tier set;
- unmaterialized functions use the same checked execution owner and may be
  promoted later;
- code publication, fallback, invalidation, GC roots, cancellation, and
  shutdown share one program generation and one ownership protocol.

The ordinary product now uses `PublicationTier::Baseline`; forwarding and leaf
rewrites remain available only through the explicit `Optimized` tier. This
removes repeated admission from the normal source/artifact path without
weakening static validation or changing the checked CFG contract.

No lazy baseline implementation is accepted until it proves that these rules
preserve direct calls, indirect calls, closures, global initializers, host
effects, task suspension, collection, and failure propagation.

## Next measurement

Instrument the admission owner without changing semantics and report separate
durations for:

1. first structural/type admission;
2. forwarding-call rewrite and re-admission;
3. leaf-inline rewrite and re-admission;
4. `CheckedComponentProgram::freeze` layout/operation publication;
5. native catalog emission and executable-memory admission.

Only the largest exclusive interval becomes the next implementation target.
The baseline change is validated by the component database contract, product
owner, and VJBlog host-effect checks. It still requires the full ordinary
Express/VJBlog correctness gate and an equivalent fresh startup/runtime
benchmark before it can be counted toward the main performance goal.

## Freeze attribution

The next diagnostic split measured the same ordinary VJBlog source path after
the baseline publication change:

| Freeze owner | Wall time |
| --- | ---: |
| Value layouts | 0.962 ms |
| Shared-local classification | 0.335 ms |
| Function layouts | 75.474 ms |
| Closure sites | 0.555 ms |
| Direct call sites | 3.944 ms |
| Indirect call sites | 0.277 ms |
| Native baseline catalog | 76.475 ms |

`Function layouts` is the dominant exclusive freeze interval. It currently
combines frame layout freezing, block/phi plans, call-target freezing, root
liveness construction, and one `ComponentOperationPlan` for every admitted
instruction. These are useful execution facts, but they are not the semantic
checks themselves. The next redesign must make this bundle an explicit
materialization owner with a stable per-function publication boundary. It may
not move validation behind first request or create a second value/ownership
model.

The raw diagnostic acquisition is retained in
[`component-freeze-breakdown-20261011`](../plan/evidence/component-freeze-breakdown-20261011/summary.json).

## Current Full-Application Diagnostic

The ordinary VJBlog application was measured again after lazy native-baseline
ownership was enabled. This is a VJ-only diagnostic: Node.js was not started,
and no cross-runtime ratio is claimed. Each lane used the normal product
process, the populated `/health` contract, one request, and three independent
ReleaseFast rounds.

| Lane | Mean launch to ready | Mean qualified response boundary | Mean RSS |
| --- | ---: | ---: | ---: |
| `vj run vjblog/api.vj` source-cold | 51.263 ms | 51.469 ms | 41.6 MiB |
| `vj run api.vjp` checked program | 26.628 ms | 26.829 ms | 27.1 MiB |

All six rounds returned the exact populated health response, validated headers,
and exited with code zero. The raw records are
[`full-source-summary.json`](../plan/evidence/vjblog-startup-lazy-20261011/full-source-summary.json)
and
[`full-program-summary.json`](../plan/evidence/vjblog-startup-lazy-20261011/full-program-summary.json).
The result confirms that source compilation and admission remain the primary
startup boundary. It does not establish Node.js parity or sustained-throughput
parity.

The corresponding startup trace attributes the current source-cold interval to
semantic analysis (21.292 ms), checked-program lowering (8.425 ms), and checked
program admission (6.156 ms). Freeze publication is 1.276 ms; the remaining
time is product/session setup and request lifecycle. The trace also shows that
native baseline compilation begins only after the listener is ready, so it is
not the source of the pre-listener compiler gap. The full trace is retained in
[`full-source-trace-summary.json`](../plan/evidence/vjblog-startup-lazy-20261011/full-source-trace-summary.json).

This changes the next implementation target: replacing the recursive source
semantic owner with a body-complete package producer/loader is higher impact
than further native-code tuning. The package must preserve complete static
checking while making the ordinary runtime consume one authenticated checked
image.

## Semantic Cost Attribution

An uninstrumented-equivalent source run with semantic detail enabled confirms
that the cost is distributed across the transitive application graph rather
than concentrated in path lookup. The largest module checks were
`mediaMutationRoutes.vj` (0.492 ms), `postMutationRoutes.vj` (0.464 ms),
`replacementMarkdown.vj` (0.453 ms), and `authLoginRoutes.vj` (0.396 ms).
Their type-resolution work dominates each module's local check. The standard
library contribution is also repeated per imported module; `std.httpRouter`
was 0.107 ms and `std.json` 0.102 ms in the same run.

These values are nested module diagnostics, not additive startup phases. They
show why replacing filesystem lookup or native code generation will not remove
the source cost: the current owner still performs complete module-local type
resolution for every source launch. The retained detail log is
[`semantic-detail.stderr.log`](../plan/evidence/vjblog-startup-lazy-20261011/semantic-detail.stderr.log).

## Root-liveness worklist intervention

`ComponentRootLiveness::build` previously rescanned every block in reverse
order until the complete graph reached a fixed point. The same equations are
now evaluated with a predecessor worklist: a block is revisited only after one
of its successors changes. Phi edge transfer, simultaneous phi kills, and the
published per-instruction live sets are unchanged.

The VJBlog diagnostic attribution moved root-liveness construction from
74.727 ms to 60.923 ms and the complete function-layout interval from 87.358
ms to 73.096 ms. This is an 18.5% reduction for that sub-owner and a 16.3%
reduction for function-layout construction in this diagnostic pair. It is not
a product performance score. The component database, product-owner, and
VJBlog HTTP correctness gates pass after the change.

Evidence: [`component-root-worklist-20261011`](../plan/evidence/component-root-worklist-20261011/summary.json).

An experiment that embedded one-word `RootLiveSet` values was rejected. The
same diagnostic path measured 62.144 ms for root liveness, which does not
improve on the worklist result and is within run-to-run noise. The change was
removed; its retained failure evidence is
[`component-root-inline-set-20261011`](../plan/evidence/component-root-inline-set-20261011/summary.json).

A second experiment reused scratch sets and copied their full-width words into
the final points. It regressed root-liveness construction to 76.210 ms, so it
was also removed. The retained diagnostic is
[`component-root-scratch-reuse-20261011`](../plan/evidence/component-root-scratch-reuse-20261011/summary.json).

## Root-map storage redesign checkpoint

The next implementation replaced per-set `std::vector` storage with a stable
arena owned by `ComponentRootLiveness`. The temporary dataflow sets and the
published per-instruction sets now borrow fixed-width spans, while copy and
move operations retain safe value semantics for callers that need ownership.
Instruction facts are visited directly into the destination sets instead of
constructing two full-width temporary sets for every instruction. A conservative
fast path publishes all slots as live for functions with no calls, host effects,
closures, allocation primitives, or suspension points; it does not change the
collector contract.

The component scheduler and component product semantic gates pass with this
layout. The ordinary VJBlog diagnostic measured root liveness at 61.061 ms and
the complete function-layout interval at 73.245 ms. This is statistically the
same as the predecessor worklist checkpoint (60.923 ms and 73.096 ms), so the
change is retained as a storage and ownership simplification, not as a measured
startup improvement. The acquisition stopped before `listener.ready` and a
validated HTTP response and is excluded from performance scores:
[`component-root-leaf-fast-20261011`](../plan/evidence/component-root-leaf-fast-20261011/summary.json).

The result narrows the root cause: allocator traffic and per-instruction fact
materialization are not the dominant cost. The remaining confirmed owner is
the fixed-point liveness computation and its catalog-wide eager execution.
The next design decision must compare lazy per-function materialization against
an improved fixed-point representation without weakening complete static
admission or changing the frame root contract.

## Incoming-edge representation checkpoint

The liveness result previously stored each block's incoming edge maps in an
`unordered_map`. CFG predecessors are immutable, bounded, and usually few, so
the hash table added node and bucket allocations without providing a useful
lookup advantage. Incoming root maps now use a contiguous predecessor/root
vector; runtime lookup preserves the same predecessor identity check.

Component scheduler and component product semantic gates pass after this
change. The ordinary VJBlog diagnostic measured root liveness at 60.958 ms and
function layouts at 73.134 ms, unchanged from the preceding run. The change is
therefore an allocation and ownership correction, not a measured startup gain.
Evidence: [`component-root-vector-20261011`](../plan/evidence/component-root-vector-20261011/summary.json).

## Lazy root-map materialization

The catalog-wide liveness cost was then moved behind an explicit per-function
root-map owner. `CheckedComponentProgram::freeze` still validates and freezes
every checked function's frame, call target, operation plan, and call-site
identity, but it no longer builds root maps for every function. The immutable
program caches each exact map on the first collection request under a per-
function mutex. Runtime collection uses the same map and failure contract, so
the cost is deferred rather than removed or hidden behind a benchmark path.

After rebuilding the ordinary product executable, the same `vj run
vjblog/api.vj` source trace measured:

| Freeze owner | Before lazy maps | After lazy maps |
| --- | ---: | ---: |
| Function layouts | 72.686 ms | 11.949 ms |
| Root-liveness sub-owner | 60.552 ms | 0 ms |

The trace reached `startup.end` at 460.054 ms and was stopped before
`listener.ready` and a validated HTTP response. It is diagnostic evidence, not
a performance score. Scheduler and component-product semantic gates pass,
including collection paths that force lazy root-map construction. Evidence:
[`component-root-lazy-final-20261011`](../plan/evidence/component-root-lazy-final-20261011/summary.json).

This is the first change that directly removes the confirmed catalog-wide eager
owner from ordinary startup. The remaining acceptance work is to measure first
collection/first valid request separately, verify memory retention under the
same workload, and ensure all five execution tiers request the same lazy root
owner rather than introducing another GC model.

## First valid request lifecycle check

The ordinary product lifecycle was exercised through migration, source launch,
and `GET /health` with a request id. The response was validated as HTTP 200
with the expected JSON status, content type, request id, cache policy, security
headers, and SQLite readiness fields. The trace reported `listener.ready` at
442.772 ms, `startup.end` at 486.039 ms, and the first validated health
response at 556.591 ms from process spawn. Root-map startup cost remained zero.
This is lifecycle correctness evidence, not a Node.js comparison or sustained
performance result:
[`component-root-lazy-health-20261011`](../plan/evidence/component-root-lazy-health-20261011/summary.json).

## Lazy materialization accounting

The lazy owner now records the elapsed time of each function's first root-map
materialization and keeps that value stable on subsequent reads. The product
session regression gate exercises this contract: a map is absent immediately
after freeze, is built on the first request, and is reused without rebuilding.
This closes the measurement gap between zero startup cost and deferred first
collection cost. It does not claim a runtime improvement; a representative
collection or request workload must still attribute that deferred interval.

## VJ-only sustained health diagnostic

The ordinary source path was exercised after migration with three fresh
processes. Each round validated 128 `GET /health` responses at concurrency 8,
including HTTP status, JSON status, and `content-type`, then shut the process
down with `SIGTERM` and required exit code 0. The fixed Debug component product
reported 527.077--580.499 ms to the first valid response, 234.536--265.478
responses/second, 30.592--44.810 ms p95 latency, 3.915--4.463 ms process CPU
per response, and 87.8 MB peak RSS.

This is a VJ-only diagnostic on the ordinary product path. It is not a Node.js
comparison, does not qualify the production workload matrix, and does not
establish the performance gate. The complete raw summary and binary identity
are retained in
[`vj-only-health-load-20261011-rerun`](../plan/evidence/vj-only-health-load-20261011-rerun/summary.json).

## Deferred native baseline owner

The baseline emitter already compiled individual functions lazily, but its
`DirectCodeMemory` owner was still created while `ComponentJobRuntime` was
being admitted. That allocation was included in the startup interval even
when the first product activation never used native code. Runtime construction
now publishes the typed-slot tier without allocating direct-code memory. After
the first result has been published, the product enables promotion; before a
later synchronous submission or HTTP request, the shared tier owner prepares
the native baseline exactly once. Preparation failure leaves the typed-slot
tier active and does not change program semantics.

The guarded ReleaseFast build, component product gate, VJBlog source check, and
`git diff --check` pass after this change. A fresh uninstrumented startup
acquisition is still required to quantify the exclusive reduction; no Node.js
performance claim is made here. The real VJBlog source/program lifecycle gate
retained 39 startup records, reached `listener.ready`, reported zero
`cpp.component-runtime.baseline` phases, and recorded three later per-function
baseline compilation phases. The raw trace and authenticated summary are in
[`vjblog-lazy-native-20261011`](../plan/evidence/vjblog-lazy-native-20261011/summary.json).

## Current startup owner after root-map removal

The next source-cold trace assigns 151.550 ms to semantic analysis, 48.392 ms
to function-body lowering, 74.937 ms to native-baseline publication, and
579.114 ms to the first valid health response from process launch. The lazy
root-map owner remains at 0 ms during freeze. Evidence:
[`vj-only-startup-trace-20261011`](../plan/evidence/vj-only-startup-trace-20261011/summary.json).

Module-load profiling changes the diagnosis further. The standard-library
modules are individually small; the largest standard module in this run,
`std.httpRouter`, took 8.085 ms including parsing and semantic checking. The
dominant owner is recursive application-module loading during declaration
collection: `applicationRoutes.vj` took 106.796 ms, while its largest imported
modules took 24.240 ms (`publicApplicationRoutes`), 18.516 ms
(`pageMutationRoutes`), and 15.681 ms (`authLoginRoutes`). The import binding
lookups themselves were below 0.02 ms; the cost is loading and checking each
body-bearing dependency in the source process.

This rules out the earlier hypothesis that standard-library parsing alone is
the dominant source-cold cost. The architectural fix must provide an
authenticated body-complete checked package for the transitive application
graph, or an equivalent one-time compiler owner. A declaration-only interface
pack is insufficient because the current full static-checking contract still
requires every body to be checked before execution. Attribution evidence:
[`vj-module-load-profile-20261011`](../plan/evidence/vj-module-load-profile-20261011/attribution.json).

## Checked artifact admission checkpoint

The existing checked-program artifact path was exercised through the normal
`vj build --emit program` and `vj run <program.vjp>` commands. The artifact is
2,091,599 bytes and the HTTP response was validated as `200` with the expected
health payload. The current trace measured:

| Artifact startup owner | Duration |
| --- | ---: |
| Checked artifact load, producer validation, integrity validation, and table decode | 311.289 ms |
| Function layout freeze | 11.912 ms |
| Native baseline publication | 73.973 ms |
| Component session admission | 99.780 ms |
| First valid health response from process spawn | 520.744 ms |

The artifact path removes source semantic analysis and source lowering, but it
does not yet provide a fast startup path. Artifact admission itself is now the
largest measured owner. The current loader hashes the approximately 72 MB
executable on every process start and then reconstructs the checked tables and
runtime metadata from the 2 MB file. This is a product-path cost, not a
benchmark-only artifact. The next design must replace repeated executable
hashing with an authenticated build identity and define package invalidation,
then reduce table reconstruction by using a body-complete runtime package with
validated immutable sections. No Node.js comparison is claimed from this
checkpoint. Evidence: [`vj-artifact-startup-20261011`](../plan/evidence/vj-artifact-startup-20261011/summary-final.json),
[`startup-final.jsonl`](../plan/evidence/vj-artifact-startup-20261011/startup-final.jsonl).

## Mach-O producer identity replacement

The producer identity boundary was then changed to use the linked Mach-O
`LC_UUID` build ID. The loader reads only the executable header and load-command
region on macOS; non-Mach-O targets retain the full-file hash fallback. The
artifact body digest and producer equality check remain unchanged, so a package
from the previous producer is rejected rather than silently reused.

The old artifact was rejected after rebuilding the CLI, while a newly emitted
artifact passed the same VJBlog health contract. The new trace measured:

| Artifact startup owner | Previous producer hash | Mach-O build ID |
| --- | ---: | ---: |
| Artifact load and table admission | 311.289 ms | 181.114 ms |
| Native baseline publication | 73.973 ms | 74.186 ms |
| Component session admission | 99.780 ms | 100.146 ms |
| First valid health response | 520.744 ms | 393.209 ms |

This removes the repeated 72 MB executable scan and improves first-response time
by 127.535 ms in this VJ-only acquisition. Artifact load remains the largest
owner; checked table decoding and runtime metadata reconstruction are now the
next boundary. The result is not a Node.js comparison. Evidence:
[`summary-macho.json`](../plan/evidence/vj-artifact-startup-20261011/summary-macho.json),
[`startup-macho.jsonl`](../plan/evidence/vj-artifact-startup-20261011/startup-macho.jsonl),
[`old-artifact.stderr`](../plan/evidence/vj-artifact-startup-20261011/old-artifact.stderr).

The parser-hardening follow-up keeps the same result: malformed or unsupported
Mach-O command regions fall back to the full-file identity path, while valid
`ncmds`/`cmdsize`-bounded UUID parsing has no unaligned reads. The final rebuilt
artifact returned HTTP 200 with a validated health body, measured 182.337 ms
artifact load, and reached the first valid response at 389.847 ms. Evidence:
[`summary-final-macho.json`](../plan/evidence/vj-artifact-startup-20261011/summary-final-macho.json),
[`startup-final-macho.jsonl`](../plan/evidence/vj-artifact-startup-20261011/startup-final-macho.jsonl).

## Duplicate admission removal

The next trace split the remaining artifact admission into file I/O, envelope
integrity, table preflight, table materialization, CFG admission, function
publication, and layout capture. It found that `CheckedProgramTablesCodec::decode`
performed complete CFG admission and `CheckedSourceProgram::publish_tables`
immediately performed the same function admission again. The codec now owns
bounded wire and type validation only; semantic CFG admission remains at the
single publication boundary, before an execution-admitted program can escape.

Three ordinary artifact launches of the same VJBlog package all returned HTTP
200 with the expected health payload and exited cleanly. Artifact load was
110.497--129.651 ms (median 113.233 ms), compared with 182.337 ms in the prior
Mach-O trace and 311.289 ms before the producer identity change. The current
median trace attributed 10.551 ms to table preflight, 25.140 ms to table
materialization, 56.933 ms to publication admission, and 2.499 ms to layout
capture. File read and integrity verification were 3.166 ms and 3.606 ms in
the representative round. This removes one full CFG admission pass while
preserving the complete static checks at publication. It is VJ-only evidence;
no Node.js ratio or acceptance score is claimed.

Evidence:
[`summary-profile.json`](../plan/evidence/vj-artifact-startup-20261011/summary-profile.json),
[`startup-profile-r1.jsonl`](../plan/evidence/vj-artifact-startup-20261011/startup-profile-r1.jsonl),
[`startup-profile-r2.jsonl`](../plan/evidence/vj-artifact-startup-20261011/startup-profile-r2.jsonl),
[`startup-profile-r3.jsonl`](../plan/evidence/vj-artifact-startup-20261011/startup-profile-r3.jsonl).


## Safe artifact preflight decision

A single-pass table and nested type decoder was evaluated after the duplicate CFG
admission removal. Although it reduced one diagnostic run to 100.597 ms of
artifact load, review found that it reserves vectors from untrusted wire counts
before the entire input is structurally validated. The configured limits still
allow large transient allocations, so this design is not accepted for ordinary
artifact files. The nonallocating table and type preflight passes remain in the
product path. The 100.597 ms run is retained as rejected design evidence, not
as a performance result. The accepted path continues to use the safe
112.672 ms median from the final three-round profile after duplicate admission
removal and layout-plan reuse.

Evidence: [`summary-safe-final.json`](../plan/evidence/vj-artifact-startup-20261011/summary-safe-final.json).

## CFG admission attribution

The next diagnostic build split per-function CFG admission into structural
copy/local validation and dominance/borrow validation. This change only adds
optional tracing; it does not alter admission or execution behavior. On the
same ordinary VJBlog artifact path, 458 functions were observed. The traced
artifact load was 117.834 ms and the health response was HTTP 200 with a
validated body; the process exited with status 0.

| CFG admission owner | Calls | Sum |
| --- | ---: | ---: |
| Structural copy and local validation | 458 | 16.812 ms |
| Dominance and aggregate-borrow validation | 458 | 9.453 ms |
| Complete function admission phase | 1 | 30.131 ms |
| Type-transfer admission | 1 | 16.842 ms |

The per-function split shows that graph validation is not the sole cause of
the admission cost. Structural copying and local validation are larger than
dominance/borrow checks, while type transfer remains a separate material cost.
The next redesign investigation therefore targets shared immutable table
storage and one-time derived type facts, rather than deleting an individual
validation check. This trace is diagnostic evidence only; tracing overhead is
not used as an optimization result and no Node.js ratio is claimed.

Evidence: [`startup-admission-profile.jsonl`](../plan/evidence/vj-artifact-startup-20261011/startup-admission-profile.jsonl),
[`api-admission-profile.vjp`](../plan/evidence/vj-artifact-startup-20261011/api-admission-profile.vjp).

## Admission allocation reduction

The next implementation change reserves validated CFG capacities before
materializing nested vectors. Parameter, block-instruction, call-argument,
phi-input, and closure-capture capacities are now reserved from counts whose
wire ranges have already passed admission. This changes allocation behavior
only; it does not weaken validation or alter the checked program model.

Three traced launches of the rebuilt artifact all returned a valid health
response and exited cleanly:

| Round | Artifact load | Function admission | Type transfer |
| ---: | ---: | ---: | ---: |
| 1 | 108.799 ms | 24.511 ms | 16.114 ms |
| 2 | 107.942 ms | 24.955 ms | 15.949 ms |
| 3 | 109.161 ms | 24.618 ms | 16.203 ms |

The artifact-load median was 108.799 ms, compared with 112.672 ms in the
previous three-round diagnostic profile. This comparison is limited to the
same traced artifact-load measurement; it is not a Node.js result. The three
ordinary untraced launches returned HTTP 200 and exited cleanly, but their
first-response times were 357.948--364.065 ms, so no product-level startup
improvement is claimed.

Evidence: [`summary-reserve-traced.json`](../plan/evidence/vj-artifact-startup-20261011/summary-reserve-traced.json),
[`summary-reserve.json`](../plan/evidence/vj-artifact-startup-20261011/summary-reserve.json),
[`api-reserve-profile.vjp`](../plan/evidence/vj-artifact-startup-20261011/api-reserve-profile.vjp).

## Rejected type-transfer reservation experiment

The same reservation approach was applied to the type-transfer work queues and
hash tables. It did not improve the measured owner: three traced launches
measured 112.641--116.821 ms for artifact load and 16.895--17.532 ms for type
transfer, versus 108.799 ms and 15.949--16.203 ms in the preceding allocation
profile. The change was reverted. This rules out generic container reservation
as the next type-transfer solution; the remaining design question is whether
the derived transfer facts should be produced once in the package and loaded
as a verified immutable section.

Evidence: [`summary-transfer-reserve-traced.json`](../plan/evidence/vj-artifact-startup-20261011/summary-transfer-reserve-traced.json).

## Rejected derived-type artifact certificate

An artifact v4 experiment serialized the type-transfer result and reduced the
traced type-transfer phase to about 4 ms, with artifact-load measurements of
100.382--102.491 ms across three launches. The experiment was reverted after
review: checking dimensions, canonical identities, and scalar storage does not
revalidate indirect-call signatures, Phi joins, local operations, closure
captures, aggregate operations, optional/variant rules, or host-call bindings.
Those constraints are part of the semantic transfer proof. A future package
certificate may replace the transfer pass only after an independent verifier
covers every one of those constraints; the current artifact path retains the
complete deterministic transfer validation.

The v4 artifact is retained as rejected design evidence only. It is not a
supported format and no performance result from it is included in the
scoreboard.

Evidence: [`summary-derived-types-v2.json`](../plan/evidence/vj-artifact-startup-20261011/summary-derived-types-v2.json),
[`api-derived-types-v2.vjp`](../plan/evidence/vj-artifact-startup-20261011/api-derived-types-v2.vjp).

## Rejected fully anchored transfer fast path

The transfer implementation was instrumented with a strict direct-anchor path
that could avoid union-find construction only when every value and local slot
already carried a nonzero canonical type identity. The representative VJ Blog
artifact did not satisfy that invariant (`direct_anchors: false`), so the path
was unreachable for the real product workload and was removed. Its diagnostic
run measured 108.562 ms artifact load and 16.384 ms type transfer with a valid
health response and clean exit; it did not improve the accepted path.

The remaining type-transfer instrumentation is diagnostic only and does not
change behavior when tracing is disabled. The next optimization must address
the 7.356 ms constraint phase or a higher-level producer of missing anchors,
with a design that is valid for the actual package format.

Evidence: [`summary-anchored-fast-path-v2.json`](../plan/evidence/vj-artifact-startup-20261011/summary-anchored-fast-path-v2.json),
[`startup-anchored-fast-path-v2.jsonl`](../plan/evidence/vj-artifact-startup-20261011/startup-anchored-fast-path-v2.jsonl).

## Typed cold start and native promotion gate

The component baseline initially compiled function zero during runtime creation
and compiled every other function on its first execution. That made the
listener earlier, but it still allowed native compilation to occur on the
first request path. The execution-tier contract now keeps the first eight
invocations of each function on the typed-slot interpreter. A function is
promoted to the native baseline only after its per-function hotness counter
reaches the threshold; the decision is retained for the lifetime of the
execution frame, and the counter saturates instead of wrapping.

This is the required tier boundary for a mature-runtime style cold path. It
preserves the shared checked program, value layout, scheduler, ownership, and
fallback contract. Allocation failure while creating the promotion counters is
reported through the existing runtime-construction error path.

A rebuilt one-round checked-artifact diagnostic passed the populated health
contract and graceful shutdown. It measured 186.784 ms to the internal
listener boundary, 277.265 ms to the first qualified health response, and
231.564 ms to the runtime startup-end event. The trace still showed 138
function compilations before shutdown, including some before listener
publication, so this gate is a correctness and tiering checkpoint rather than
an accepted startup improvement. The next investigation is the producer of
those repeated pre-listener calls and the remaining first-response cost.

Evidence: [`summary-promotion-threshold8.json`](../plan/evidence/vj-artifact-startup-20261011/summary-promotion-threshold8.json).

## Typed startup boundary after first validated response

The follow-up change removes the eager function-zero compilation from baseline
owner creation. The owner now allocates executable storage only; `run()` emits
one function on demand. Native promotion is enabled only after the HTTP
coordinator has completed a validated response, rather than immediately after
listener admission. This keeps source initialization, route registration,
listener admission, and the first typed-slot response on the interpreter tier.

The rebuilt ordinary checked-artifact diagnostic returned HTTP 200 with the
complete health body and required headers, then exited with code 0. Its trace
reported 155.447 ms to the internal listener boundary, 255.763 ms to the
qualified health response, and 199.672 ms to the startup-end event. It recorded
13 native compilation events, all after the listener boundary; no eager
function-zero compilation event was present. This is a verified startup-path
boundary change, not a Node.js parity result or an accepted overall speedup.

Evidence: [`summary-promotion-post-first-response-v2.json`](../plan/evidence/vj-artifact-startup-20261011/summary-promotion-post-first-response-v2.json).

## Source-cold root cause checkpoint

The ordinary source lane was measured separately after the tier boundary change.
It passed the populated health contract and exited cleanly, but remained much
slower than the artifact lane: 444.253 ms to the qualified response and
362.070 ms to listener readiness. The trace attributes 145.123 ms to the
legacy whole-graph semantic analyzer, 110.112 ms to checked-program lowering,
and 57.764 ms to initial checked-program admission.

This confirms that native baseline compilation was not the dominant source-cold
cause. VJ is still performing runtime compilation on every source launch. The
artifact lane also stores raw checked tables and repeats admission. The complete
root-cause analysis and the replacement image boundary are recorded in
[`vj-source-startup-root-cause-2026-10-11.md`](vj-source-startup-root-cause-2026-10-11.md).

## Checked Package Cutover

The first ordinary product cutover is now implemented. `vj build --emit
program` writes a body-complete checked program together with a
`<artifact>.manifest` containing the canonical entry and SHA-256 fingerprints
for every regular source module present in the loader's reachable cache.
`vj run app.vj` checks that manifest before source compilation. When every
fingerprint matches, it loads the checked program through the same artifact
loader and component runtime. A missing, malformed, stale, or incompatible
manifest falls back to the complete source path; it never executes an
unchecked package.

The cutover was verified with the async HTTP product fixture: a fresh adjacent
package selected the checked-package path, returned the validated `/health`
response, and exited cleanly; after appending one byte to the source, the same
command rejected the package and executed the source path instead. The
ReleaseFast build and full test suite passed after the cutover.

This is the package/runtime integration boundary, not a Node.js performance
claim. The package still uses the canonical checked CFG and component runtime;
native promotion remains an optional later tier over that owner.

## Checked-artifact startup trace checkpoint

The first full VJ Blog checked-program trace after package cutover completed
with the populated health contract and a clean exit. It reached listener
readiness in 14.363 ms, reached the qualified health response in 28.034 ms,
and reported 27.676 ms from process launch to the readiness response. The
process RSS sample was 27.3 MiB.

The exclusive startup trace identifies artifact integrity verification as the
largest measured artifact phase at 6.647 ms. File read took 0.691 ms; table
decode took 1.317 ms; initial checked admission took 1.205 ms; and the largest
individual freeze operation, function-layout construction, took 0.458 ms.
Native baseline compilation began after listener publication, so it is not the
current pre-listener blocker in this trace. The duplicated
`artifact.tables-decode` record is nested instrumentation of the same decode,
not two decodes.

This evidence narrows the next investigation to the integrity path and its
package representation. It does not justify removing verification: the current
artifact digest remains a fail-closed integrity check. Before changing it, the
next measurement must record artifact byte size and repeated integrity cost;
then compare a single-pass, zero-copy or memory-mapped implementation against
the current path while preserving rejection behavior for every corrupted
section.

Evidence: [`full-program-trace-summary.json`](../plan/evidence/vjblog-startup-lazy-20261011/full-program-trace-summary.json).

## Platform hashing root-cause fix

The repeated measurement isolated the integrity cost to the hash
implementation rather than to artifact size or file I/O. The retained 3.67
MiB artifact measured five times with the vendored libsodium SHA-256 path at
6.752 ms on average (0.124 ms standard deviation). The same bytes measured in
an isolated harness with macOS CommonCrypto averaged 1.147 ms, while the
vendored implementation averaged 6.684 ms. The platform implementation is
therefore about 5.8 times faster for this startup workload.

`CheckedProgramArtifact::content_digest` now uses CommonCrypto on Apple targets
and keeps libsodium as the portable implementation for other platforms. The
digest input, header exclusion, and fail-closed comparison are unchanged; this
is an implementation replacement at the owning hashing boundary, not a
weakened integrity check.

After the change, five ordinary checked-artifact rounds measured integrity at
1.242 ms on average (0.061 ms standard deviation), artifact load at 6.011 ms,
and qualified readiness at 19.007 ms. The pre-change means were 6.752 ms,
11.588 ms, and 25.135 ms respectively. Every round returned the populated
health contract and exited cleanly. The full repository suite passed with 130
tests and 260 assertions, with zero failures.

Evidence: [`full-program-trace-5round.json`](../plan/evidence/vjblog-startup-lazy-20261011/full-program-trace-5round.json), [`full-program-trace-commoncrypto-5round.json`](../plan/evidence/vjblog-startup-lazy-20261011/full-program-trace-commoncrypto-5round.json).

The same platform replacement now covers the adjacent-package manifest path in
`src/main.cpp`. Ordinary `vj run app.vj` no longer hashes each source module
with the portable implementation before selecting its checked package. A
product-path trace on the async HTTP fixture recorded 0.124 ms for manifest
validation and then selected the checked artifact; this small fixture result is
diagnostic only, while the five-round artifact measurements above are the
controlled performance evidence.

## Duplicate graph-discovery removal — 2026-10-11

The ordinary source launcher no longer constructs `PackageCompilationSession`.
That prototype created an isolated parse-only loader for the reachable import
graph, then the formal module loader parsed the same modules again during
semantic admission. It therefore added compiler work without publishing the
checked declaration owner required by the runtime image. The formal module
loader is now the only source graph owner on the ordinary path. The retained
package-index implementation is not selected until it can publish a
body-complete checked image atomically.

The guarded build, full Debug test suite, semantic-pack source-promotion check,
and representative HTTP cutover gate pass after this removal. This is a causal
architecture correction; no startup or Node.js performance improvement is
claimed until a fresh source-cold trace proves the exclusive change.

## Fresh source-cold trace after graph-owner correction

A fresh ordinary source run of
`vjblog/tests/integration/testAsyncRouteHttpServer.vj` with adjacent artifacts
and run cache disabled reached `listener.ready` and shut down cleanly. The
retained trace is [`duplicate-discovery-removal-20261011`](../plan/evidence/duplicate-discovery-removal-20261011/summary.json).
It contains no `package.discovery` phase because the duplicate prototype loader
is no longer on the product path. The measured compiler intervals were
`source.parse` 14.835 ms, `semantic.analysis` 23.767 ms,
`cpp.checked-program-lowering` 18.637 ms, and
`cpp.checked-program-admission` 6.361 ms; listener readiness occurred at
82.361 ms elapsed. These values are a new VJ-only diagnostic for this fixture,
not a before/after performance score and not Node.js parity evidence.

## Semantic-pack host-contract correction — 2026-10-11

The first full HTTP semantic-pack attempt exposed two concrete interface defects.
Packed struct and enum declarations were synthesized without the source byte
offset required by the canonical nominal contract. Re-exported nominal exports
also retained the type graph but lost the declaration owned by their origin
module. The loader now restores declaration offsets and reconnects forwarding
exports to the decoded origin owner after the complete pack has been decoded.

The focused HTTP run now authenticates the packed nominal host types and reaches
source promotion of `std.httpRouter`; this removes the earlier
`Compiler host contract requires finalized canonical types` and `Undefined
return type` failures. The run still stops before `listener.ready` because the
intrinsic `serveHttp` execution instance has a function signature mismatch
between the packed checked use and the promoted source owner. This is the next
owning boundary: preserve one canonical function signature across interface
hydration, intrinsic host binding, and body promotion. No Node comparison or
performance claim is made from this failed run.

## Nominal signature identity correction — 2026-10-11

The checked type comparison originally treated two materializations of the same
authenticated nominal declaration as different whenever their field graphs were
allocated in different arenas. The type identity rule now stops at the
canonical owner path and declaration offset, matching nominal type systems used
by mature language implementations. Existing component, HTTP, and semantic-pack
promotion gates remain green.

The full HTTP pack path now reaches a narrower failure: the intrinsic
`decodePathSegment` execution instance has a nullable return in one signature
and a non-nullable return in the checked use. This confirms the remaining issue
is host-intrinsic signature ownership across pack hydration and source
promotion. The ordinary source path remains the fallback; no performance or
Node.js parity claim is made until this boundary is correct.

## 2026-10-11 packed intrinsic nullability boundary

The latest ordinary semantic-pack run isolates the remaining failure to the compiler-owned `intrinsic.url.decodePathSegment` signature. The source path publishes `(string) -> string?`; the authenticated packed path still materializes `(string) -> string` before checked execution-instance admission. The failure is reproducible at source offset `3512` and occurs before `listener.ready`. Nullable flags are now preserved when type graphs are converted back to AST nodes, and primitive string annotations with a trailing `?` are accepted by package signature reconstruction. Those changes do not yet repair the packed intrinsic snapshot, so the next fix belongs in intrinsic interface hydration and its canonical owner publication. No Node.js comparison or performance claim is made.

## 2026-10-11 interface-pack generation finding

A focused diagnostic showed that the packed `std/url` interface already reports
`decodePathSegment` as `(string) -> string` before checked execution-instance
creation. The ordinary source owner reports `(string) -> string?`. Therefore the
remaining defect is created while producing or hydrating the interface symbol
snapshot, rather than by the C++ execution engine. The next owning boundary is
the source declaration to semantic-symbol publication used by pack production;
the runtime must not weaken exact signature checking to hide this discrepancy.

## 2026-10-11 primitive modifier restoration result

The semantic-pack reader previously reused primitive singleton objects without
restoring serialized flags. That discarded nullable qualifiers during hydration.
The reader now materializes a private primitive node whenever serialized flags
differ from the canonical singleton, preserving nullability without mutating
global primitive state. The focused run moved past the previous nullable
signature mismatch; it now exposes a separate incomplete `TYPE_UNKNOWN` node in
the promoted checked graph. The remaining failure is therefore a second
interface completeness defect, not evidence that nullable compatibility should
be relaxed.

## 2026-10-11 packed imported-signature finding

After primitive nullable flags were restored during semantic-pack decoding, the
HTTP reproduction moved past the earlier `std/url.decodePathSegment` mismatch.
The next failure is a checked type graph admission error for `TYPE_UNKNOWN`
(kind 16, builtin flags 64). Focused discovery places the first unknown values
in the local identifiers of `port()` in
`vjblog/tests/integration/testAsyncRouteHttpServer.vj`; the packed path has
therefore allowed an incomplete imported function result to reach local type
inference. The source fallback does not produce this unknown graph.

The owning boundary is imported signature publication. A packed interface
function is reusable only when its complete parameter and return graph is
present. The importer now rejects a function-shaped but incomplete snapshot
and asks the authenticated owner reconstruction path to rebuild it. The
reproduction still fails after this change, which means a second publication
site remains to be corrected; the checked graph is intentionally still fail
closed rather than accepting `unknown` as an executable type.

The current evidence is recorded in
`docs/plan/evidence/semantic-pack-host-contract-20261011/latest-run.json` and
`summary.json`. No Node.js comparison or performance claim is made while this
correctness gate is red.

## 2026-10-11 stale inferred metadata and packed nominal ownership

The `TYPE_UNKNOWN` failure was traced to deferred body discovery reading stale
`ASTExpr::inferred_type` metadata after semantic checking had published a
concrete local binding type. `CheckedInstanceTypeView::expression()` now
prefers the checked binding type for identifier, member, and scope expressions.
The focused HTTP run moved past type-graph capture.

The next failure exposed a separate ownership defect: packed nominal values such
as `Request` carried reconstructed declarations whose addresses were not the
canonical declarations admitted from the promoted source owner. Pack hydration
now attaches reconstructed struct and enum declarations to their hydrated
nominal types. Admission also supports authenticated identity lookup by module
path, declaration name, and source offset when a packed declaration pointer is
not the promoted pointer. The run now reaches a function-signature identity
boundary for `serve`; it still fails before listener readiness. This is a
correctness blocker, not performance evidence.

## 2026-10-11 stable nominal identity result

The checked type graph now derives nominal declaration identity from the
canonical module path, declaration offset, and declaration name instead of AST
pointer identity. This removes the false split between packed and promoted
materializations of the same record. The focused HTTP run moved past the
`serve` execution-instance conflict and now fails at the next formal-parameter
admission for `serveHttp`. The remaining defect is a second type-view boundary
where a packed/promoted aggregate has equivalent runtime shape but does not yet
share the checked source identity used by direct CFG parameter admission.

## 2026-10-11 packed HTTP correctness gate passed

The remaining `serveHttp` failure was caused by an alias chain rather than a
runtime mismatch: `Handler` resolves to a function whose result is `Task<Response>`.
Direct CFG formal admission now compares resolved function, Task, and nominal
components using the authenticated source identity. The ordinary packed HTTP
path reaches listener readiness. Validated requests returned:

- `/health`: HTTP 200 with `{"status":"ok"}`;
- `/api/runtime/async`: HTTP 200 with the expected route and path;
- `/api/runtime/async-reject`: HTTP 500 with the expected error body;
- `/api/runtime/async-abort`: HTTP 200 with the expected committed response.

This proves the focused packed HTTP correctness and lifecycle gate. It does not
establish Node.js performance parity; source-cold, artifact startup, throughput,
p95, CPU, and memory measurements remain pending.

## 2026-10-11 product-path correctness gate

The ordinary product path now passes representative HTTP correctness checks for
both Express-shaped workloads and the VJ Blog API. The Express-shaped server
and middleware server returned the expected health, parameterized JSON, and JSON
echo responses. VJ Blog completed runtime directory setup, JWT initialization,
SQLite open, schema validation, route-table construction, and HTTP admission;
`GET /health` returned HTTP 200 with connected database and ready schema state.
All runs used `vj run` with the C++ component runtime and disabled run caches.
Node.js comparison and performance metrics remain intentionally unmeasured until
this product correctness gate is recorded as stable.

## Real VJ Blog source-lane baseline

After the representative product-path correctness gate passed, the ordinary VJ
Blog API source lane was measured against the Node control on 2026-10-11. The
workload used the populated read-only response fixture and validated every
response status, body, security/request/cache/JSON headers, and keep-alive
request contract for `GET /health`, `GET /api/posts`, and `GET /api/metadata`.
It used two alternating VJ/Node pairs at concurrency 1, 4, and 16. The result
is diagnostic because the requested pair count is below the ten-pair scoring
gate; it is not a completion claim.

The paired median VJ/Node ratios were:

| Concurrency | Ready time | Throughput | p95 latency | End RSS |
| --- | ---: | ---: | ---: | ---: |
| 1 | 0.808x | 0.809x | 1.295x | 0.760x |
| 4 | 0.839x | 0.932x | 0.782x | 0.758x |
| 16 | 0.865x | 1.055x | 0.853x | 0.761x |

These values are measured evidence for this workload only. CPU per validated
response is unknown because the observer's rounded process CPU samples did not
provide a stable non-zero pair metric. Full cross-runtime differential parity
is also not established; the harness records sampled-route equivalence, not
complete route-set equivalence. The evidence artifact is
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-source-baseline-20261011.json`.

## Checked-program artifact baseline

The explicit checked-program lane was also measured through ordinary
`vj run <artifact>` after building the program with `vj build --emit program`.
It used the same populated public-read workload, two alternating pairs, and
concurrency 1, 4, and 16. The diagnostic median ratios were:

| Concurrency | Ready time | Throughput | p95 latency | End RSS |
| --- | ---: | ---: | ---: | ---: |
| 1 | 0.337x | 0.809x | 1.435x | 0.385x |
| 4 | 0.348x | 0.959x | 0.769x | 0.387x |
| 16 | 0.339x | 1.051x | 0.849x | 0.393x |

This is a separate artifact cohort and must not be merged with the source
cohort. It is below the ten-pair scoring gate and CPU per response remains
unknown. The raw artifact is
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-program-baseline-20261011.json`.

## CPU-accounted VJ Blog source baseline

The source lane was repeated with the Darwin task-accounting observer so CPU
cost is measured from high-resolution task ticks instead of rounded `ps` time.
The two-pair diagnostic medians were:

| Concurrency | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.810x | 0.825x | 1.376x | 0.817x | 0.759x |
| 4 | 0.877x | 0.975x | 0.786x | 0.881x | 0.758x |
| 16 | 0.867x | 1.042x | 0.856x | 0.854x | 0.763x |

CPU is now known and below the Node control in this sampled workload. The
sample count remains below the ten-pair scoring gate, and full route-set
cross-runtime equivalence remains incomplete. Raw task-accounting evidence is
stored in `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-source-observed-20261011.json`.

## Ten-pair source-lane acceptance cohort

The source lane now has ten qualified alternating VJ/Node pairs at each
concurrency, with high-resolution CPU accounting. All measured metrics are
within the initial two-times Node threshold:

| Concurrency | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.876x | 0.852x | 1.179x | 0.801x | 0.760x |
| 4 | 0.875x | 1.050x | 0.714x | 0.817x | 0.758x |
| 16 | 0.873x | 1.076x | 0.823x | 0.799x | 0.762x |

This passes the per-metric threshold for this source-lane workload. It does
not complete the overall VJ goal: full route-set differential equivalence,
all coordinated execution tiers, promotion/fallback/invalidation, lifecycle
coverage, and the independent artifact cohort still require acceptance.
Evidence: `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-source-scored-20261011.json`.

## Ten-pair checked-program artifact acceptance cohort

The explicit checked-program artifact lane also has ten qualified alternating
pairs at each concurrency. It passes every initial threshold:

| Concurrency | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.341x | 0.844x | 1.152x | 0.811x | 0.388x |
| 4 | 0.343x | 0.984x | 0.768x | 0.862x | 0.390x |
| 16 | 0.345x | 1.057x | 0.836x | 0.808x | 0.390x |

This independently passes the initial performance thresholds for the
checked-program workload. It does not imply that all five execution tiers,
full route equivalence, promotion/invalidation, or lifecycle gates are
complete. Evidence: `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-program-scored-20261011.json`.

## Full public-read route evidence

A ten-pair source-lane comparison covered 17 public routes: health, posts,
metadata, archive variants, feed, search, categories, tags, page detail and
missing cases, and post detail/visibility cases. All responses passed exact
status, body, and required-header validation. Median VJ/Node ratios were 0.873x
ready time, 0.934x throughput, 1.081x p95, 0.768x CPU per response, and 0.757x
RSS at concurrency 1; at concurrency 4 they were 0.892x, 1.223x, 0.537x,
0.756x, and 0.759x. Authenticated mutation and background-work cohorts remain
separate.

## Authenticated mutation evidence

The source lane was also measured on the populated category-edit workload through the ordinary `vj run app.vj` path. Ten alternating pairs qualified at concurrency 1, including login, authenticated PATCH requests, exact response and header validation, and database persistence before and after shutdown. The VJ/Node medians were 0.894x ready time, 0.937x throughput, 1.053x p95, 0.929x CPU per validated response, and 0.746x end RSS. Lifecycle and longer promotion evidence remain open. See `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-category-edit-scored-20261011.json`.

## Express-shaped current path

The maintained Express-shaped fixture was measured through Node Express, ordinary
`vj run` source, and checked-program artifact lanes. Five alternating rounds at
concurrency 1, 4, and 16 passed all response, header, keep-alive, and shutdown
checks. Source startup ratios were 0.947x, 0.973x, and 0.977x; source throughput
ratios were 1.263x, 1.825x, and 1.883x. The corresponding source p95 ratios
were 0.672x, 0.439x, and 0.594x. This rules out a universal HTTP transport
startup or dispatch deficit on this fixture. The remaining root-cause work is
therefore concentrated on broader language coverage, promoted-tier proof, and
full application lifecycle breadth rather than another transport-only patch.

## Tier observability root cause and repair

The previous promoted-runtime diagnostic produced no usable tier records because
`VJ_VM_BASELINE_TIER_TRACE_FILE` belonged to the retired VM trace owner while the
current component runtime only received the process startup callback. The
component tier owner now publishes baseline, optimized, trace, native-promotion,
promotion-enabled, and asynchronous JIT events through that shared callback.
Three ordinary source rounds recorded the complete event set with all responses
validated and clean shutdown. This repairs evidence ownership; it does not
change timing results because the trace remains opt-in.
