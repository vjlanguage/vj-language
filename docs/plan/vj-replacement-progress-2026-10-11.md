
## 2026-10-11 semantic interface boundary follow-up

The duplicate package graph discovery was removed from the ordinary launcher,
and the next source-cold profile identified recursive module-local semantic
analysis as the remaining startup cost. A full HTTP semantic-pack experiment
then found and fixed two interface correctness defects: restored nominal
declarations now retain declaration offsets, and re-exported nominal symbols
are reconnected to their authenticated origin declarations after pack decode.
The pack path now passes nominal host-type publication and promotes
`std.httpRouter` source. It still fails before listener readiness at the
intrinsic `serveHttp` execution-instance signature check, so the semantic pack
is not yet a valid full-product HTTP startup path. Node parity remains unknown.


## 2026-10-11 nominal signature identity follow-up

Nominal types with the same authenticated owner path and declaration offset now
compare by declaration identity even when packed and promoted source graphs are
materialized in different arenas. The semantic-pack, component-tier, and HTTP
contract gates pass after this change. The complete HTTP pack path still stops
before listener readiness because `intrinsic.url.decodePathSegment` carries a
nullable return in one checked signature and a non-nullable return in the other.
This is the next measured ownership boundary; Node.js parity remains unknown.

### Current blocker: packed intrinsic nullability

The full ordinary HTTP path with an authenticated semantic pack remains blocked before listener readiness. `intrinsic.url.decodePathSegment` is `(string) -> string?` on source fallback but `(string) -> string` in the packed checked use. The mismatch is reproducible at source offset `3512`. Nominal declaration identity, re-export ownership, and checked component gates pass; the remaining work is to make intrinsic interface hydration publish the same canonical nullable signature as the source owner. Node parity is not measured until this correctness gate passes.

### Root-cause refinement: interface snapshot is already wrong

A focused diagnostic confirms the packed `std/url` symbol is already
`(string) -> string` before execution-instance admission. The source fallback is
`(string) -> string?`. The defect therefore belongs to source declaration to
interface-symbol publication or pack hydration. Exact signature checking stays
strict; no compatibility relaxation or Node comparison is justified.

### Latest semantic-pack result

Primitive singleton hydration now preserves serialized nullable flags. The
previous `(string) -> string` versus `(string) -> string?` mismatch is no longer
the first failure. The same ordinary HTTP pack path now reaches a separate
incomplete `TYPE_UNKNOWN` node during checked type-graph capture and still does
not reach `listener.ready`. The next task is to identify which packed or
promoted declaration publishes that unknown type and repair its owner boundary.

### 2026-10-11 imported-signature publication blocker

Primitive nullable hydration is fixed, but the ordinary packed HTTP path now
fails closed on `TYPE_UNKNOWN` (kind 16, flags 64). The unknown values arise
from local identifiers in `port()` after an incomplete imported function result
enters packed source type inference. The importer was tightened so a
function-shaped snapshot is reused only when its full signature is concrete;
otherwise it requests owner reconstruction. The focused reproduction remains
red, indicating another publication site still emits the incomplete snapshot.
The type graph continues to reject the node rather than weakening execution
semantics. Node comparison remains intentionally absent until the correctness
gate passes.

## 2026-10-11 current correctness gate

The deferred-body stale inferred-type defect is fixed in checked instance view;
the packed HTTP reproduction moved past `TYPE_UNKNOWN`. Pack hydration now
attaches reconstructed nominal declarations and owner admission can authenticate
an equivalent packed declaration by canonical module path, name, and offset.
The same run still fails before listener readiness at the `serve` execution
signature/identity boundary. The C++ build passes. Node.js parity and all
performance metrics remain unknown until the ordinary packed HTTP path passes
correctness.

## 2026-10-11 stable nominal identity result

Nominal graph IDs now use authenticated source identity rather than AST pointer
identity, and the focused HTTP path moved past the `serve` execution-instance
conflict. It now fails at `serveHttp` formal parameter admission. Build remains
green; the ordinary packed HTTP correctness gate is still red and all Node.js
performance metrics remain unknown.

## 2026-10-11 focused packed HTTP gate passed

The packed `testAsyncRouteHttpServer.vj` path now reaches listener readiness.
Validated health, async success, rejection, and abort routes returned the
expected status and bodies. The fix covers stable nominal identity and recursive
alias/function/Task formal admission. This is a correctness milestone only;
Node.js comparison and quantitative performance evidence remain unknown.

## 2026-10-11 product-path correctness gate

Express-shaped HTTP, Express-shaped middleware, and the VJ Blog API now execute
through the ordinary `vj run` C++ component-runtime path. The first two passed
health, parameterized JSON, and echo checks. VJ Blog passed directory setup,
JWT initialization, SQLite/schema validation, route construction, and a real
`GET /health` response. This establishes product-path correctness evidence;
Node.js performance ratios remain unknown until the full fixed workload baseline
is collected.

## VJ Blog source-lane measurement (diagnostic)

The representative VJ Blog public-read workload now has a real ordinary source
lane comparison after the product correctness gate. Two alternating VJ/Node
pairs were run at concurrency 1, 4, and 16 against the populated response
fixture, with exact response/header validation and keep-alive reuse. The
scoring gate is intentionally incomplete (`n=2` pairs), so these numbers are
not a parity declaration.

| Concurrency | Ready VJ/Node | Throughput VJ/Node | p95 VJ/Node | End RSS VJ/Node |
| --- | ---: | ---: | ---: | ---: |
| 1 | 0.808x | 0.809x | 1.295x | 0.760x |
| 4 | 0.839x | 0.932x | 0.782x | 0.758x |
| 16 | 0.865x | 1.055x | 0.853x | 0.761x |

CPU per response remains unknown because rounded process CPU samples did not
produce a stable pair metric. Complete cross-runtime route parity remains
unverified. Preserve the raw evidence and migration wrapper under
`docs/plan/evidence/semantic-pack-host-contract-20261011/`.

## VJ Blog checked-program artifact lane (diagnostic)

The explicit `vj build --emit program` plus ordinary `vj run <artifact>` lane
also passed the same sampled-route response and header checks. With two
alternating pairs at each concurrency, its median ratios were:

| Concurrency | Ready VJ/Node | Throughput VJ/Node | p95 VJ/Node | End RSS VJ/Node |
| --- | ---: | ---: | ---: | ---: |
| 1 | 0.337x | 0.809x | 1.435x | 0.385x |
| 4 | 0.348x | 0.959x | 0.769x | 0.387x |
| 16 | 0.339x | 1.051x | 0.849x | 0.393x |

This cohort is below the ten-pair scoring gate and does not establish the
product goal. It remains separate from source startup evidence. CPU per
response is unknown.

## CPU-accounted source evidence

The VJ Blog source lane was repeated with the high-resolution Darwin task
observer. This removes the previous unknown CPU metric caused by rounded `ps`
time. Diagnostic median ratios are:

| Concurrency | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.810x | 0.825x | 1.376x | 0.817x | 0.759x |
| 4 | 0.877x | 0.975x | 0.786x | 0.881x | 0.758x |
| 16 | 0.867x | 1.042x | 0.856x | 0.854x | 0.763x |

This is still a two-pair diagnostic cohort, not the final acceptance result.
The observer source, binary, and raw run are retained with the other evidence.

## Ten-pair source-lane result

Ten alternating qualified VJ/Node pairs were collected at each concurrency
with high-resolution Darwin task accounting. The source lane passes every
initial threshold for this workload:

| Concurrency | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.876x | 0.852x | 1.179x | 0.801x | 0.760x |
| 4 | 0.875x | 1.050x | 0.714x | 0.817x | 0.758x |
| 16 | 0.873x | 1.076x | 0.823x | 0.799x | 0.762x |

This is a source-lane acceptance result only. The overall goal remains open
until artifact, tier coordination, lifecycle, and complete route-set evidence
are independently accepted.

## Ten-pair checked-program result

The checked-program artifact cohort passed the same ten-pair scoring gate and
all initial performance thresholds:

| Concurrency | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.341x | 0.844x | 1.152x | 0.811x | 0.388x |
| 4 | 0.343x | 0.984x | 0.768x | 0.862x | 0.390x |
| 16 | 0.345x | 1.057x | 0.836x | 0.808x | 0.390x |

Source and artifact cohorts remain separate. The overall goal is still open
for full semantic, tier, lifecycle, and route-set acceptance.

## Component runtime test gate

The guarded `scripts/maintenance/vj_build.sh test` completed successfully on
2026-10-11. The component execution tests exercised typed product sessions,
interleaved roots, terminal failure retention, allocation-failure rollback,
job closure promotion, copied captures, and the component scheduler/runtime
boundaries. The structural component product-owner check also passed.

## Explicit AOT tier identity

The unified tier owner now distinguishes `AotPackage` from ordinary optimized
promotion while retaining one checked program, value model, frame layout, and
runtime owner. `ComponentJobRuntime` passes the artifact-mode decision into the
owner, and the component product test verifies the AOT identity together with
baseline, optimized, JIT, trace, and typed-slot tiers. The guarded build and
full test suite pass after this change.

## Full public-read route cohort

The VJ Blog public-read comparison now covers 17 registered public routes,
including archives, feed, search, taxonomy, detail, and expected missing or
hidden resources. Ten alternating qualified VJ/Node pairs passed at
concurrency 1 and 4 with exact response and header validation:

| Concurrency | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.873x | 0.934x | 1.081x | 0.768x | 0.757x |
| 4 | 0.892x | 1.223x | 0.537x | 0.756x | 0.759x |

This closes the public-read route-set evidence gap for the measured fixture.
Authenticated mutations, background work, and longer promoted-runtime
lifecycle coverage remain separate acceptance work. Evidence:
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-public-routes-scored-20261011.json`.

## Ten-pair authenticated mutation cohort

The ordinary source lane now includes the populated-fixture category-edit workload. Each round performs login, authenticated category updates, exact response and header validation, and database persistence checks before and after shutdown. Ten alternating VJ/Node pairs qualified at concurrency 1:

| Ready | Throughput | p95 | CPU/response | End RSS |
| ---: | ---: | ---: | ---: | ---: |
| 0.894x | 0.937x | 1.053x | 0.929x | 0.746x |

All initial thresholds passed. This is separate from public-read evidence and does not close background-work, cancellation/GC, or longer promotion and invalidation acceptance. Evidence: `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-category-edit-scored-20261011.json`.

## Native managed-call boundary design

The remaining execution-cost investigation attributes repeated native re-entry
to ordinary synchronous `CALL_DIRECT` targets. A direct native-call ABI
prototype was removed after intermittent HTTP 500 responses; it did not prove
child-frame ownership, root freezing, or return validation. The replacement
contract is now specified in
`docs/design/vj-native-managed-call-contract-2026-10-11.md`.

The contract keeps child frames, scheduler slots, root leases, collection,
return validation, cancellation, and shutdown under their existing owners. The
first implementation scope is a scheduler-owned typed request for proven
nonallocating synchronous targets. No managed-call ABI has been enabled in the
ordinary product path, and no new performance claim is attached to this design.
The guarded ReleaseFast C++ build passes after the prototype rollback.

## Native direct-call boundary replay removal

Native code now publishes the existing `ManagedCall` or asynchronous `Effect`
boundary immediately when its checked handoff is an ordinary `CALL_DIRECT`.
This removes one interpreter turn that previously rediscovered the same call
instruction. Child-frame construction, argument transfer, root ownership,
collection, return validation, and cancellation remain in the scheduler path.
The guarded full test gate passes, including indirect-entry rollback and retry,
closure promotion with copied captures, allocation-failure positions, typed
product sessions, interleaved roots, terminal failure, and retained managed
results. This is a boundary-cost change only; no new Node.js comparison has
been published.

## Typed managed-call request transport

The direct boundary now carries an authenticated typed request containing the
checked direct-site index and target function. The scheduler validates both
against the caller cursor and checked program before resolving the call site;
malformed or stale requests fail through the normal producer settlement path.
The interpreter and native handoff create the same request shape, while child
creation and all ownership transitions remain scheduler-owned. ReleaseFast and
the full guarded test gate pass with this transport enabled. No allocating
managed-call ABI or new performance comparison is enabled yet.

## Managed-call ownership audit fixes

The ownership audit found and fixed three correctness defects at the same
boundary. Native indirect callables are now rejected by the direct child-frame
API and remain on the scheduler host-effect path. Async preparation rejects a
native or empty target before dereferencing it. Scheduler `finish` now retires
the slot when synchronous result validation or producer completion fails,
preventing a failed job from retaining capacity. The full guarded test gate
passes after these fixes.

## Long steady-state diagnostic: current goal remains open

The initial short-batch source and checked-artifact cohorts do not predict
long-running behavior. A 5,000-request `/health` run at concurrency 16 found
the sustained VJ lane at roughly `0.32x` Node throughput, `1.92x` Node p95,
and `3.02x` Node CPU per validated response. This is diagnostic evidence with
five qualified pairs, below the ten-pair scoring gate, and is not an
acceptance result. It does establish that the remaining dominant gap is in
steady-state request execution rather than startup.

Function-turn attribution recorded `healthResponse` and the middleware lambda
as the largest VJ CPU owners, with about 25 host calls and 257 boundary steps
per request. An inline-read experiment reduced await count but did not improve
throughput or p95, so worker-await count is not the complete root cause. The
next implementation target is the generic checked-frame, host-boundary, and
prepared-continuation cost shared by ordinary routes. Evidence and the
rejected inline-read comparison are archived under
`docs/plan/evidence/semantic-pack-host-contract-20261011/`.

## Lifecycle and host-effect gates

The current VJ Blog source/program contracts passed publish-worker scheduling,
future-task retention, idempotent replay, reconnect, long-lived worker-loop
SIGTERM cancellation, clean exit, asynchronous filesystem and crypto effects,
and cleanup. The complete VJ Blog GA gate also passed, including real HTTP,
JWT, schema lifecycle, package invalidation, client, and container checks.
These are correctness and lifecycle gates; they do not replace the remaining
longer promoted-runtime performance and Express evidence.

## Express-shaped component-runtime comparison

The current Express-shaped HTTP fixture was measured through the ordinary Node
Express control, `vj run` source, and checked-program artifact lanes with five
rounds at concurrency 1, 4, and 16. Every request, body, header, keep-alive,
and graceful-shutdown assertion passed. Median VJ/Node ratios were:

| Lane | Concurrency | Ready | Throughput | p95 | CPU/response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| source | 1 | 0.947x | 1.263x | 0.672x | 0.333x | 0.209x |
| source | 4 | 0.973x | 1.825x | 0.439x | 0.333x | 0.209x |
| source | 16 | 0.977x | 1.883x | 0.594x | 0.333x | 0.209x |
| program | 1 | 0.937x | 1.241x | 0.680x | 0.333x | 0.128x |
| program | 4 | 0.974x | 1.818x | 0.457x | 0.333x | 0.128x |
| program | 16 | 0.979x | 1.856x | 0.597x | 0.333x | 0.128x |

This is current component-runtime evidence, not a claim that all language
features or all five tiers have full workload coverage. Raw report:
`docs/plan/evidence/semantic-pack-host-contract-20261011/vj-express-component-20261011.json`.

## Promoted-runtime lifecycle diagnostic

A source-lane run kept the service alive for a 250 ms promotion drain after
100 validated public-read requests in each of three rounds. All rounds passed
response, header, and clean-shutdown validation. The run is retained as a
lifecycle diagnostic; no tier trace was emitted, so it is not counted as proof
of runtime promotion. Evidence:
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-promoted-drain-20261011.json`.

## Promoted-tier product trace

The component runtime now emits tier publication and promotion events through the
existing process startup trace owner instead of the retired VM-only trace file.
A three-round ordinary VJ Blog source run with 100 validated public-read
requests per round recorded the same event set in every round:

- 1 native baseline publication;
- 1 native optimized publication;
- 59 native promotion decisions;
- 59 asynchronous JIT publications;
- 271 trace publications;
- 104 promotion-enabled boundaries;
- 517 compiled function events.

All 300 responses per round cohort passed body/header validation and every
process shut down cleanly. This is tier lifecycle evidence, not a performance
comparison; the trace-enabled run is kept separate from timing medians.
Evidence: `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-promoted-tier-trace-20261011.json`.

## Rejected String-boundary optimization

A guarded inline implementation for allocating String host operations removed
those String host calls from the diagnostic profile, but the ordinary
5,000-request `/health` cohort at concurrency 16 stayed at approximately
`0.32x` Node throughput, `1.91x` p95 latency, and `3.01x` CPU per validated
response. It is not counted as progress and has been removed from the product
path. Evidence:

- `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-inline-string-health-c16-20261011.json`
- `docs/plan/evidence/semantic-pack-host-contract-20261011/vj-component-cost-inline-string-20261011.json`

The active root-cause target remains the shared checked-frame, host-boundary,
and continuation cost across ordinary routes.

## Async-child coalescing attribution

Three 3,000-request `/health` rounds at concurrency 16 were run with the
existing scheduler coalescing policy enabled and disabled. Enabled throughput
was `5,717–5,743` requests/second with p95 `2.84–3.09 ms`; disabled throughput
was `5,761–5,798` requests/second with p95 `2.83–3.02 ms`. CPU per validated
response was `0.203 ms` versus `0.200 ms`. The difference is within run
variation, so child-slot coalescing is not the dominant root cause. The
maintained product remains coalescing-enabled. Evidence:

- `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-coalesce-on-health-20261011.json`
- `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-coalesce-off-health-20261011.json`

## Rejected native host completion experiment

An experiment routed every admitted direct host call through the active native
frame. It regressed the unchanged `/health` source workload: three rounds at
concurrency 16 measured `4,177`, `5,588`, and `5,571` requests/second, with
`0.253`, `0.213`, and `0.210 ms` CPU per validated response. The maintained
baseline is approximately `5,720–5,800` requests/second and `0.20–0.207 ms`.
The code was removed. The result confirms that host handoff is not solved by
moving allocation and task publication into native; a typed continuation or a
strictly admitted non-suspending host stub is required.

## Source admission call-boundary reduction

Ordinary source publication now uses the existing proof-based forwarding and
scalar-leaf rewrites. The unchanged `/health` source cohort at concurrency 16
measured `5,861`, `5,998`, and `6,185` requests/second across three rounds,
with `0.203`, `0.200`, and `0.193 ms` CPU per validated response. This is an
initial diagnostic improvement over the prior roughly `5,720–5,800` requests/s
and `0.200–0.207 ms` CPU baseline. It reduces transparent call boundaries
before execution; artifact and broader workload validation are still pending.

## Checked-artifact admission alignment

Checked artifact loading now uses the same proof-based forwarding and scalar
leaf rewrites as source publication. Three artifact `/health` rounds at
concurrency 16 measured `6,099`, `6,044`, and `6,225` requests/second, with
`0.193`, `0.197`, and `0.187 ms` CPU per validated response and `23.9–28.2 ms`
readiness. Correctness and shutdown checks passed. This is diagnostic evidence
for the call-boundary reduction; broader workloads and Node ratios remain open.

A mixed source workload covering `/health`, `/api/posts`, and `/api/metadata`
passed response and shutdown validation in two rounds. Aggregate throughput was
`7,606` and `7,865` requests/second; aggregate p95 was `3.25` and `3.04 ms`;
CPU was `0.170` and `0.160 ms` per validated response. The runner does not
split this acquisition by route, so it remains supporting evidence rather than
an independent route acceptance result.

A JSON-only native allocating stub was tested and rejected. It did not improve
throughput or p95 on the unchanged source `/health` cohort and was removed.
JSON remains part of the generic host continuation problem.

## Handoff profile after admission rewrites

The fresh source profile recorded `48,737` direct-call handoffs and `101,582`
host-call handoffs over 1,000 `/health` requests. The previous profile recorded
`94,557` direct-call handoffs, so admission rewrites removed about half of that
category. Host calls are now the largest confirmed handoff class and define the
next architecture target: a GC-safe typed continuation that preserves host
ownership and collection boundaries.

## Typed runtime-kernel admission

The host identity breakdown showed that the largest handoffs were checked
language-runtime operations: variant copy, variant construction, string
equality, and string concatenation. The first three classes of non-allocating
operations now execute through the existing typed job kernel while the native
frame remains borrowed. The source `/health` diagnostic cohort measured
`6,161` requests/second, p95 `2.72 ms`, and `0.200 ms` CPU per validated
response. Host handoffs fell from `101,582` to `27,820`; native host
completions rose to `121,568`. Correctness and clean shutdown passed.

This is a boundary reduction, not a Node parity claim. The remaining handoffs
are concentrated in allocating string operations and external database or
filesystem effects. The next design work must provide one GC-safe typed
allocation/continuation contract for those categories instead of adding more
identity-specific exceptions. Evidence:
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-source-runtime-kernel-health-c16-20261011.json`.

## Direct-call handoff attribution

The native handoff target profile confirms a second major root cause: repeated
managed calls to `pathMatches`, `jsonField`, `integer`, `countFrom`, and
`stringField` account for most direct-call exits in the `/health` path. The
baseline native tier has no same-runtime managed-call ABI, so it repeatedly
returns to the scheduler and re-enters native code around these calls.

A temporary activation-wide deoptimization removed most repeated native
entries but reduced throughput from `6,161` to `5,801` requests/second. It was
removed. The required design is a typed native managed-call contract or a
broader checked inliner that preserves allocation, GC roots, asynchronous
effects, and return ownership. Evidence:
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-source-runtime-kernel-targets-health-c16-20261011.json`.

The first direct managed-call ABI prototype was removed after a repeated
product request run produced an intermittent HTTP 500. It is not part of the
maintained runtime or any performance score. The failure log is retained at
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-native-managed-call-failure-20261011.log`.

## Product HTTP correctness regression after ownership fixes

The rebuilt ReleaseFast ordinary `vj run` path passed the VJ Blog public HTTP
integration: readiness, request IDs, required headers, directory failure and
recovery, CORS, error routes, and method handling. The JWT HTTP integration
also passed login, token mutation rejection, origin checks, authenticated reads
and mutations, refresh rotation and replay rejection, logout, CORS, telemetry
redaction, and production localhost policy. These are correctness results;
Node.js comparison evidence remains unchanged.

## Startup trace measurement correction

An ordinary source run of `vjblog/tests/integration/testAsyncRouteHttpServer.vj`
with `VJ_RUN_CACHE=0` exposed a diagnostic-contract defect. The type-transfer
trace encoded missing value/local anchor counts in the `duration_ms` field,
which made a count of `580.13` look like compiler time. The same trace's real
elapsed phases put source parsing at `0.225 ms`, semantic analysis at `4.539 ms`,
checked-program lowering at `1.459 ms`, checked-program admission at `0.857 ms`,
and component-session admission at `0.180 ms`; listener readiness occurred at
`8.219 ms` in the first diagnostic run. After rebuilding ReleaseFast, the
corrected trace recorded `9.393 ms` to listener readiness and no
`missing-*` count events. The count payload was removed from the timing
callback, and the full guarded test suite passed (`260/260`). The retained
corrected trace and summary are
`docs/plan/evidence/vj-only-managed-call-trace-20261011-r3/startup.jsonl` and
`docs/plan/evidence/vj-only-managed-call-trace-20261011-r3/summary.json`.

This corrects evidence attribution; it is not a performance improvement claim.
The next bottleneck decision must use measured elapsed phases and request-level
CPU attribution, not the former count-as-duration values.

## Filesystem working-directory root cause

The VJ-only component profile and macOS sample identified `fs.absolutePath` as
one of the repeated host effects on the ordinary Blog `/health` path. The host
executor previously called `std::filesystem::current_path()` for every
filesystem operation, even though `std.fs.currentDirectory()` is defined as a
process-start snapshot. The sample showed this reaching `__getcwd` and related
filesystem syscalls from the scheduler path.

The owning boundary now captures the process working directory once while the
component host is bound and reuses that immutable value for filesystem host
calls. Entry-directory resolution uses the same captured value. This removes a
per-request operating-system lookup without changing the VJ filesystem
contract. The host review found no high-severity correctness or ownership issue;
it required capture at bind time and a focused regression test as follow-up
coverage.

The current ReleaseFast runtime and ordinary VJ Blog artifact were rebuilt after
the change. A VJ-only `/health` correctness run completed `500/500` valid
responses with identical `484`-byte bodies. Its component profile is retained
at `docs/plan/evidence/vj-only-component-cost-20261011-r5/`; it still records
the semantic `FsAbsolutePath` host identity, as expected, while the operating
system working-directory lookup is now owned by host binding rather than each
request. This diagnostic run is not a throughput or Node.js parity claim.

## Product-level absolute-path elimination

The previous component profile still showed one `FsAbsolutePath` host handoff
per `/health` request. Source inspection established that this was redundant:
`runtimeConfig()` already resolves `rootDir` before routes are registered, so
`healthResponse()` was resolving the same absolute path again on every request.
The health route now reuses the startup-resolved value and keeps the existing
directory checks and database work unchanged.

After rebuilding the ordinary ReleaseFast artifact, the same VJ-only 500-request
correctness run again produced `500/500` valid responses with identical
`484`-byte bodies. The component profile changed from `492` sampled
`FsAbsolutePath` handoffs in r5 to `0` in r6 (`hostCalls` changed from `502` to
`1`, attributable to startup), and total native host handoffs fell from
`14,284` to `13,792`. This is a measured removal of redundant product work;
it is not a Node.js parity or throughput claim. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r6/`.

The route-construction boundary was then tightened to preserve the public
function's historical behavior for direct callers that provide a relative
root. `publicHealthRoutes()` now normalizes that input once and captures the
normalized value in the route closure. The review passed this revision with no
correctness or lifetime issue. A final ReleaseFast artifact and VJ-only run
again produced `500/500` valid, identical responses; the profile remains at
`13,792` native host handoffs with no per-request `FsAbsolutePath` identity.
The final validation is retained at
`docs/plan/evidence/vj-only-component-cost-20261011-r7/`.

The maintained public API HTTP integration also passed after this revision,
including readiness, request IDs, directory failure and recovery, collection
and error routes, method handling, and CORS behavior. A direct relative-root
focused test remains useful future coverage, but the production entry and
ordinary artifact path are now both verified.

## Startup-owned health path construction

The remaining `/health` profile showed six fixed string concatenations per
request: four directory paths and the SQLite URL. These values depend only on
the normalized application root and do not vary with request input. The route
constructor now builds a `HealthPaths` value once and the handler reuses it for
directory checks, the response root, and the database URL.

The rebuilt artifact again passed the public API HTTP integration and a VJ-only
500-request correctness run (`500/500`, identical `484`-byte bodies). The
component profile removed all request-time `StringHostConcat` handoffs: r7 had
`2,952` and r8 has `0`; total native host handoffs fell from `13,792` to
`10,840`. This is a measured removal of fixed product work, not a Node.js
parity or throughput claim. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r8/`.

## Request-policy environment normalization

The remaining lower-case profile included one invariant operation per request:
the API policy middleware lowercased the process environment before checking
whether it was production. Environment configuration is immutable after
middleware construction, so `apiPolicies()` now normalizes it once and passes
the normalized value through the captured middleware closure.

The rebuilt ordinary artifact passed the public API HTTP integration again. The
VJ-only 500-request run remained `500/500` with identical `484`-byte bodies;
`StringHostToLower` handoffs fell from `2,460` to `1,968`, and total native host
handoffs fell from `10,840` to `10,348`. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r9/`.

## HTTP header canonicalization at ingress

The remaining lower-case operations were traced to request header names being
copied with wire casing into VJ values, forcing each middleware to normalize
the same names again. HTTP field names are case-insensitive, and the mature
boundary contract already treats them as normalized request metadata. The HTTP
decoder now lowercases field names once before VJ request construction. Product
middleware, authentication, and media content-type checks use the canonical
stored name directly; header values and duplicate order remain unchanged.

After rebuilding the C++ runtime and ordinary Blog artifact, both public API
and JWT HTTP integrations passed. The VJ-only correctness run remained
`500/500` with identical `484`-byte bodies. `StringHostToLower` handoffs fell
from `1,968` to `492`, and total native host handoffs fell from `10,348` to
`8,872`. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r10/`.

The remaining `492` lower-case operations are response-header policy checks;
they are deliberately retained until response-header canonicalization can be
changed without weakening case-insensitive user response semantics. A focused
decoder test for mixed-case names and duplicate ordering remains follow-up
coverage; current public and JWT integrations exercise mixed-case request
headers through the real listener.

## Remaining response-header normalization boundary

The final `492` `StringHostToLower` handoffs in the r10 component profile are
one per validated `/health` response. Source inspection shows that the current
Blog response constructors publish `content-type` in lowercase, while
`withPolicies()` still lowers every response header before checking the fixed
policy set. The cost is therefore a policy-boundary normalization gap, not a
requirement of HTTP output. The correct replacement is a response-header
contract that carries a canonical case-insensitive name from response
construction through policy filtering and transport serialization. Any fallback
for externally supplied header names must preserve case-insensitive filtering;
a product-only lowercase shortcut is not sufficient evidence of a general
runtime fix. No implementation change or new Node.js comparison is claimed in
this entry.

The first implementation now gives canonical `content-type` the same
allocation-free fast path while preserving the generic fallback for arbitrary
caller-supplied casing. Public and JWT HTTP integrations still pass. A fresh
source-cold run provisions its own database, validates `500/500` health
responses, and records a single `596`-byte body shape. Its component profile
shows the response-policy `StringHostToLower` identity removed (`6:14` is
absent), while total native host handoffs fall from `8,872` to `8,380`.
Evidence is retained at
`docs/plan/evidence/vj-only-component-cost-20261011-r14/`. This remains a
VJ-only component-cost result and does not establish Node.js parity.

## Request-time SQL construction removal

Function-level component CPU attribution showed `healthResponse` rebuilding two
immutable SQL statements on every request. The source used eight runtime string
concatenations for the table-presence query and another fixed concatenation chain
for the readiness-count query. These statements are now module-level constants,
so the request path passes stable strings directly to the database service.

The rebuilt source-cold diagnostic preserved `500/500` valid responses. Fixed
SQL concatenation handoffs fell from `4,428` to zero; total native host handoffs
fell from `8,380` to `3,952`. Function-level `healthResponse` CPU fell from
`582,488,337 ns` to `540,382,119 ns` on the same 500-request diagnostic,
approximately 7.2 percent. Database phase CPU remained in the same range
(`38.4 ms` to `35.1 ms`), so the measured change belongs to request-side
construction overhead rather than a database shortcut. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r16/`.

The public HTTP integration and full guarded test suite (`260/260`) pass after
this change. This is VJ-only diagnostic evidence and does not establish a
Node.js comparison.

## Request-path route segment reuse

Function-level profiling isolated the remaining `StringHostSplit` calls in the
shared HTTP router. `dispatch()` split each request path once for route
matching and again for parameter extraction (or method/path-miss detection).
The router now owns one request-local path-segment array and passes it through
all three operations. This follows the normal router boundary: parse once,
reuse the immutable segment view for matching and extraction.

The source-cold health diagnostic preserved `500/500` valid responses and
reduced `StringHostSplit` handoffs from `992` to `492` for 500 requests. The
remaining one split is the required request-path parse. The public HTTP
integration and full guarded suite (`260/260`) pass. Function CPU varied across
source-cold runs, so no CPU improvement claim is made from this change alone.
Evidence: `docs/plan/evidence/vj-only-component-cost-20261011-r17/`.

## Static-route dispatch fast path

The shared router now retains each compiled route's full pattern and exactness
at compile time. Dispatch checks exact method-plus-pattern routes before
allocating request path segments; exact method misses return the same 405
contract without parsing. Dynamic routes retain the one-segmentation path from
r17. This is a general static-route tier, not a workload-specific shortcut.

On the same 500-request source-cold health diagnostic, `StringHostSplit` is now
absent from the request path and native host handoffs fall from `3,452` to
`2,960`. Dispatch phase CPU falls from `1,273,239,068 ns` to `793,577,672 ns`.
The response set remains `500/500` valid. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r18/`.

The public HTTP integration and full guarded suite (`260/260`) pass after the
router change. This remains VJ-only diagnostic evidence and is not a Node.js
parity result.

## Public list query construction removal

A representative `/api/posts` diagnostic showed the same request-side fixed-work
pattern as `/health`: `listSql()` rebuilt a constant SQL statement by appending
the immutable public-post predicate on every request. The list query and its
out-of-range count query now use module-level SQL constants.

The source-cold 500-request `/api/posts` run preserved `500/500` valid responses
with the same body shape. Fixed SQL concat handoffs fell from `984` to zero and
native host handoffs fell from `7,402` to `6,418`. Function-level `handlePosts`
CPU was `390,330,288 ns` before and `385,234,002 ns` after; this small change is
reported as removal of confirmed construction work, not as a standalone CPU
claim. Evidence: `docs/plan/evidence/vj-only-component-cost-20261011-r20/`.

The public HTTP integration and full guarded suite (`260/260`) pass. No Node.js
comparison is inferred from this VJ-only result.

## Bounded integer-string allocation in the native baseline

The `/api/posts` profile isolated `StringHostIntegerToString` as the dominant
remaining string handoff. The operation was allocating exactly one managed
String, but the native emitter classified every allocating host call as a
scheduler host boundary. That classification was architectural overhead: the
operation already had an exact checked signature, a fixed allocation demand,
and no asynchronous effect.

Integer formatting is now admitted as a baseline-safe scalar string kernel. The
kernel reports its one-entry demand, checks actual remaining heap capacity while
the native frame is borrowed, and defers collection to a quiescent scheduler
boundary. It never performs collection or reentry while the frame is borrowed;
if capacity is unavailable, it still returns to the scheduler. The baseline
emitter routes this exact operation through the synchronous checked kernel
instead of the generic host callback. The public string result remains a VJ
managed String, so the API contract is unchanged.

The equivalent source-cold `/api/posts` diagnostic preserved `500/500` valid
responses and `equivalenceValidated: true`. In the final run, integer-to-string
host calls fell from `4,008` to `34` in the profiled execution, and the
`6:22` integer-formatting handoff identity disappeared from the native handoff
set. Total native host handoffs fell from `7,433` to `3,459`; dispatch CPU was
`992,561,974 ns` in the final run. The CPU result is not claimed as a standalone
improvement because the diagnostic is source-cold and includes scheduler and
fixture variance. Evidence: `docs/plan/evidence/vj-only-component-cost-20261011-r24/`.

The guarded build and full test suite pass (`260/260`), and the real public HTTP
integration passes. This is a VJ-only component-cost result and does not
establish Node.js parity.

## Bounded URL query allocation in the native baseline

The next remaining repeated native handoff was `UrlParseQueryPairs` (identity
`7:23`). The operation already had a checked synchronous implementation, but
the native host admission gate did not recognize the URL module, so every query
parse crossed the scheduler boundary. The inline admission path now counts
nonempty query pairs, preflights the exact bounded demand (three entries per
pair plus the outer result array), and reuses the existing checked URL decode
and construction path. It falls back to the scheduler only when the current
heap cannot admit that demand; it does not collect or re-enter while the native
frame is borrowed.

On the equivalent source-cold `/api/posts` workload (500 requests,
concurrency 16), URL query host calls remain semantically identical while
`7:23` native handoffs fall from `994` to zero. Total native host handoffs fall
from `3,459` in r24 to `2,465`; `500/500` response bodies and headers validate,
with `equivalenceValidated: true`. The r26 run reports `547.54 ms` to ready,
`370.68 requests/s`, `3.12 ms` CPU per validated response, p50 `41.78 ms`, and
p95 `51.43 ms`. These measurements are VJ-only component-cost evidence and do
not establish Node.js parity. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r26/`.

The guarded build, full test suite (`260/260`), and real public HTTP integration
all pass after this change.

## Bounded String trim allocation in the native baseline

The remaining string handoff profile identified `StringHostTrim` (identity
`6:13`) as another synchronous scalar operation with a fixed one-entry result.
Its checked implementation already performs Unicode-aware trimming and publishes
one managed String; the native admission contract was simply too conservative.
Trim is now classified as baseline-safe, uses the existing one-entry capacity
preflight, and executes through the typed synchronous kernel. It does not collect
or re-enter while the borrowed native frame is active.

On the equivalent source-cold `/api/posts` workload, the `6:13` handoff count
falls from `493` to zero and total native host handoffs fall from `2,465` in r26
to `1,972` in r27. Responses remain `500/500` valid with
`equivalenceValidated: true`. The r27 run reports `554.37 ms` to ready,
`370.00 requests/s`, `3.12 ms` CPU per validated response, p50 `42.13 ms`, and
p95 `50.75 ms`. The throughput and CPU values are within source-cold run noise;
no standalone end-to-end improvement is claimed. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r27/`.

The guarded build, full test suite (`260/260`), and real public HTTP integration
all pass after this change. Remaining identity-level handoffs are `10:32`,
`13:47`, `14:64`, and `16:77`; these require separate effect and allocation
analysis before any admission change.

## Bounded UUID allocation in the native baseline

The remaining identity `14:64` was `CryptoUuid`. Its implementation is a
synchronous fixed-size operation: 16 random bytes are formatted into a 36-byte
UUID String and published as one managed entry. The native admission path now
recognizes this exact zero-argument signature, preflights one heap entry, and
runs the existing checked UUID implementation inline. It does not collect or
re-enter while the native frame is borrowed; capacity failure returns to the
scheduler.

On the equivalent source-cold `/api/posts` workload, the `14:64` handoff count
falls from `493` to zero and total native host handoffs fall from `1,972` in r27
to `1,479` in r28. Responses remain `500/500` valid with
`equivalenceValidated: true`. The r28 run reports `561.27 ms` to ready,
`368.96 requests/s`, `3.12 ms` CPU per validated response, p50 `41.94 ms`, and
p95 `50.55 ms`. Source-cold variation prevents claiming a standalone
end-to-end CPU or throughput improvement. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r28/`.

The guarded build, full test suite (`260/260`), and real public HTTP integration
all pass after this change. Remaining identity-level handoffs are `10:32`,
`13:47`, and `16:77`; these represent rate-limit state, database query, and
JSON value serialization boundaries and need separate ownership and allocation
analysis.

## Bounded JSON value serialization in the native baseline

The remaining identity `16:77` was `JsonStringifyValue`. The existing checked
`ComponentJson::stringify` walks the validated JsonValue graph synchronously,
uses temporary serialization storage outside the managed heap, and publishes
one final managed String. The native admission path now recognizes only this
exact JSON identity, validates its unary signature, preflights one managed heap
entry, and reuses that checked serializer inline. JSON parsing remains a
scheduler boundary because its result graph has input-dependent managed
allocation.

On the equivalent source-cold `/api/posts` workload, the `16:77` handoff count
falls from `493` to zero and total native host handoffs fall from `1,479` in r28
to `986` in r29. Responses remain `500/500` valid with
`equivalenceValidated: true`. The r29 run reports `550.22 ms` to ready,
`374.40 requests/s`, `3.08 ms` CPU per validated response, p50 `42.01 ms`, and
p95 `48.75 ms`. This is component-cost evidence; source-cold variance means no
standalone end-to-end improvement is claimed. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r29/`.

The guarded build, full test suite (`260/260`), and real public HTTP integration
all pass after this change. Remaining identity-level handoffs are `10:32`
(rate-limit state) and `13:47` (database query); both retain their existing
stateful or asynchronous ownership boundaries.

## Synchronous rate-limit admission in the native baseline

The last non-database handoff was `HttpRateLimitConsume` (identity `10:32`).
Its owner is explicitly single scheduler-thread, and its `prepare_consume` /
`commit` pair provides transactional state mutation: map allocation and state
changes occur before commit, while the managed result is a fixed three-field
record with no managed child allocation. The native admission path now checks
the exact four-argument contract and reuses this owner-bound synchronous
operation inline. Database and other asynchronous effects remain outside this
path.

On the equivalent source-cold `/api/posts` workload, the `10:32` handoff count
falls from `493` to zero and total native host handoffs fall from `986` in r29
to `493` in r30. Responses remain `500/500` valid with
`equivalenceValidated: true`. The r30 run reports `553.71 ms` to ready,
`375.85 requests/s`, `3.04 ms` CPU per validated response, p50 `41.61 ms`, and
p95 `49.29 ms`. These remain VJ-only component-cost measurements; source-cold
variation prevents a standalone end-to-end performance claim. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r30/`.

The guarded build, full test suite (`260/260`), and real public HTTP integration
all pass after this change. The remaining identity-level native handoff is
`13:47`, the database query boundary. It remains asynchronous and retains
input-dependent result allocation, so it requires a separate completion-path
redesign rather than a fixed-entry inline admission.

## Database read-dispatch experiment rejected

The database service already exposes `InlineReadQueries`, so a controlled
product-path experiment temporarily enabled it for the existing `/api/posts`
read workload. This did not remove the `13:47` native handoff because the
outer native host admission still routed database operations through the
scheduler. It also moved SQLite work onto the execution owner: r31 database
phase CPU rose to `219,812,530 ns`, p95 rose to `80.92 ms`, and throughput fell
to `343.56 requests/s`, compared with r30's WorkerOnly result of
`24,630,865 ns`, `53.999 ms`, and `363.69 requests/s`.

The product binding was reverted to `WorkerOnly`. The restored r32 source-cold
run confirms the original boundary (`13:47`: `493` handoffs) with
`500/500` valid responses. This experiment is rejected as an optimization; the
next database change must address the native Task admission and completion
contract without moving the worker-owned SQLite query onto the request
execution owner. Evidence: `docs/plan/evidence/vj-only-component-cost-20261011-r31/`
and `docs/plan/evidence/vj-only-component-cost-20261011-r32/`.

## Database Task admission in the native baseline

The database handoff was caused by the native admission layer, not by the
SQLite worker itself. `ComponentDatabaseService::submit` creates the checked
Task publication on the execution owner and then submits SQLite work to its
existing worker queue; the prior native path nevertheless forced every
`DbQuery` through an additional scheduler handoff before calling that method.
The native admission layer now recognizes only the exact `DbQuery` signature.
This is Task admission only: SQLite remains worker-owned, wake/drain remains the
completion path, and capacity or submission failure still returns to the
scheduler. Other database identities are unchanged.

On the equivalent source-cold `/api/posts` workload, database identity `13:47`
falls from `493` native handoffs to zero, and total native host handoffs fall
from `493` in r32 to zero in r33. The database profile falls from `506` calls
and `24,630,865 ns` in r32 to `3` calls and `280,082 ns` in r33 because the
request-side admission no longer traverses the scheduler boundary. Responses
remain `500/500` valid with `equivalenceValidated: true`. The r33 run reports
`548.17 ms` to ready, `378.42 requests/s`, `3.04 ms` CPU per validated response,
p50 `41.58 ms`, and p95 `48.62 ms`. These are VJ-only measurements; no Node.js
parity claim is made. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r33/`.

The guarded build, full test suite (`260/260`), and real public HTTP integration
all pass after this change. All previously identified identity-level native
host handoffs are now zero for this workload; the remaining cost is in dispatch,
JSON parse, host effects, and the startup compilation path, which require fresh
profiles rather than further fixed-operation admission guesses.

## Startup trace lifecycle correction and repeated promotion work

The r34 startup trace was inspected by event phase rather than by the benchmark
summary. It reports `listener.ready` at `461.514 ms`, after source parsing
(`4.536 ms`), semantic analysis (`156.203 ms`), checked-program lowering
(`119.320 ms`), and checked-program admission (`128.967 ms`). These phases sum
to the dominant source-cold startup path: the product constructs and validates
the complete checked graph before admitting the listener.

The trace's `startup.end` at `1919.611 ms` is not a startup boundary. The
runtime writes that event when the trace owner closes during process shutdown,
after the measured workload and promotion drain. It must not be used as an
application-startup metric; `listener.ready`, first valid response, and the
separately measured process lifecycle remain the meaningful boundaries.

The same trace contains `502` zero-duration
`cpp.component-tier.promotion-enabled` events from `471.420 ms` through
`1904.680 ms`. The owning API was called after every response and repeatedly
stored the already-enabled state. `prepare_traces()` likewise rescanned every
function after every response. The execution-tier owner now makes both
transitions idempotent: only the first enable reports the event, and trace
preparation runs once. This removes repeated lifecycle work and trace I/O from
the request path without changing tier selection or the checked-program
contract.

The guarded build passes after this correction. A fresh ordinary source-cold
benchmark is required before attributing any end-to-end change; r34 remains
diagnostic evidence only because per-event trace flushing perturbs short
startup measurements. Evidence: `docs/plan/evidence/vj-only-component-cost-20261011-r34/`.

## Source-cold baseline publication removes duplicate admission

The source product path previously selected optimized publication, which ran
the complete checked-function admission once, rewrote forwarding/leaf calls,
and admitted the complete graph again. The source path now publishes the
validated baseline once; optimized publication remains available to the
checked-artifact path and later tiers.

A release-built source-cold trace confirms the intended boundary:

- `cpp.checked-program-lowering`: `9.287 ms`;
- `cpp.admission.initial`: `6.917 ms`;
- `cpp.checked-program-admission`: `6.921 ms`;
- forwarding and leaf recheck events: zero;
- listener ready: `45.616 ms`;
- all responses: `500/500` valid in the ordinary source lane;
- source-lane result: `50.830 ms` to readiness, `13,528.61 requests/s`,
  `0.12 ms` CPU per validated response, p95 `1.90 ms`.

The r35 result is a new ReleaseFast source-lane measurement and must not be
compared directly with earlier Debug measurements. It is VJ-only evidence, not
Node.js parity evidence. The trace's `startup.end` remains a shutdown marker;
the benchmark now reports it separately as `timeToShutdownMarkerMs` and leaves
`timeToStartupEndMs` unset. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r35/`.

The guarded build, full test suite (`260/260`), and real public HTTP
integration pass after this change. The next startup investigation target is
semantic analysis itself; baseline publication is no longer paying the known
duplicate optimization admission cost.

## Semantic analysis cost attribution

The first ReleaseFast semantic profile after the publication change separates
the remaining frontend cost. On the same source-cold product path,
`semantic.analysis` is `32.309 ms`; its pass events attribute `31.981 ms` to
`DeclCollection`, `0.090 ms` to `TypeResolution`, and `0.184 ms` to
`Validation`. The frontend is therefore not spending this time in type
resolution or final validation. It is spending it building the declaration and
symbol environment for the imported application graph.

This changes the next design question: reducing checked CFG admission further
cannot address the largest remaining frontend phase. The next investigation
must inspect declaration collection and module-owner loading as one boundary,
with complete static checking preserved. No cache-only shortcut or deferred
semantic error path is acceptable. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r36/benchmark.json`.

## Canonical package export lookup was measured before product activation

Named package imports in declaration collection and semantic owner admission
were resolving the same module path once for every imported symbol. The
package session exposes a canonical-path export lookup, so an active package
owner can resolve its module identity once and perform direct indexed export
lookups for remaining specifiers. The r39 measurement below predates the
product cutover: the session was not attached to ordinary `vj run`, so that
measurement is a failed experiment rather than product performance evidence.

The guarded build, full test suite (`260/260`), and real public HTTP
integration pass after the change. A fresh ReleaseFast source-cold product
run with 500 validated requests at concurrency 16 measured `52.738 ms` to
readiness, `13,012.33 requests/s`, `0.12 ms` CPU per validated response, and
p95 latency `2.087 ms`; all `500/500` responses passed status, body, header,
and equivalence validation. Compared with r35, readiness moved from
`50.830 ms` to `52.738 ms` and throughput from `13,528.61` to `13,012.33
requests/s`, so this change is performance-neutral within run variance and is
not claimed as an end-to-end improvement. It remains a structural reduction
of repeated frontend work; the next measurement must profile declaration
collection by module and operation before further changes. Evidence:
`docs/plan/evidence/vj-only-component-cost-20261011-r39/benchmark.json`.

## Package graph edge reuse was rejected as an inactive optimization

The attempted edge-reuse change was implemented only in
`PackageCompilationSession`. Source inspection confirms that ordinary
`vj run` does not construct or attach that session; the formal
`VJModuleLoader` remains the sole source-graph owner. The change therefore had
no product execution coverage and no valid performance claim. It has been
removed from the prototype. The r45 result is retained as a failed experiment,
not as evidence that path resolution was optimized.

The next root-cause target is the active loader boundary: every reachable
source module creates its own `TypeContext`, `SemanticAnalyzer`, symbol table,
and semantic ownership records. That is the measured architecture on the
ordinary source path and the boundary that must be redesigned before another
micro-optimization is considered. Evidence from the inactive experiment:
`docs/plan/evidence/vj-only-component-cost-20261011-r45/benchmark.json`.

## Active root cause: recursive module-local semantic ownership

The ordinary source path still treats every reachable module as an independent
semantic compilation. `module_loader_load_source` and
`module_loader_analyze_parsed_source` each allocate a fresh `TypeContext` and
`SemanticAnalyzer`, register builtins, and run `semantic_analyze` before the
importer can finish. Loader caching avoids file reads but does not remove the
compiler ownership, symbol-table construction, or recursive checking.

The startup trace supports this boundary: five source-cold rounds put semantic
analysis at roughly `20.3–22.0 ms`, ahead of checked lowering at roughly
`7.7–8.9 ms` and admission at roughly `4.8–5.2 ms`. The resolver-only
diagnostic window measured `0.364 ms` for its observed entries, so another
path-lookup optimization cannot explain the gap.

The next implementation must finish the loader-owned package compilation
session on the real product path: discover and parse each reachable module
once, replace the temporary loader-owned analyzers with one package body
checker, and lower only the frozen checked result. The current seam now
provides one package type identity space, but module-local analyzers still own
semantic passes. Until those analyzers are retired from ordinary source
execution, no intrinsic-registry optimization or Node.js comparison is valid.

## Package owner is now connected to the ordinary source product path

The loader now accepts an active `PackageCompilationSession`. The CLI source
frontend creates that session against the existing product loader, discovers
reachable application modules into the existing cache, attaches the session
before semantic analysis, and restores the loader's body-checking policy before
owner admission. Standard-library and intrinsic providers remain their
authenticated host or semantic-pack owners; package discovery does not replace
them with source copies.

The application package now uses an interface-first semantic boundary. During
root admission, application dependencies defer ordinary function bodies while
publishing their declaration/type owners. After root declaration admission,
`PackageCompilationSession::materialize_deferred_bodies()` completes those
owners in package order and clears both module and analyzer deferred state
before checked-graph publication. Standard-library and intrinsic modules are
explicitly excluded from this deferral and retain complete owners.

Package admission no longer calls the general `module_loader_load()` path for
already discovered application edges. It resolves the canonical owner from
the package session and invokes an explicit parsed-module admission operation;
the importer/spelling canonical map makes the semantic lookup a direct table
operation. Re-export source edges use the same map, while path probing and
source loading remain confined to discovery.

The admitted-owner cache now belongs to `PackageCompilationSession`, not to an
individual `SemanticAnalyzer`. Multiple analyzers therefore cannot publish the
same canonical module owner through separate local admission maps.

Dependency modules admitted from the parse-only cache now receive the current
loader body policy before semantic checking. This fixed a real ownership bug
where discovery's temporary deferred flag leaked into checked owners and caused
the checked compilation graph to reject them.

Validation completed after this cutover:

- ReleaseFast build succeeded;
- VJ Blog API and migration checked artifacts both built through the ordinary
  CLI path;
- real HTTP integration passed every readiness, status, body, header, CORS,
  error, and recovery contract check;
- full repository test suite passed: `130` tests and `260` assertions.

The follow-up interface-first/body-completion change also passed the same
ReleaseFast build, both checked artifact builds, the real HTTP integration, and
the full `130`-test/`260`-assertion suite. No performance measurement was
started; the change is being accepted first as a semantic ownership gate.

This is an architecture and correctness milestone, not a performance result.
The five-tier runtime contract is not complete, and no Node.js comparison is
claimed. The next work is to measure the same source-cold path after the
package-owner cutover and then remove remaining module-local semantic owners in
the active application graph.

## Package preparation is now an explicit phase

The ordinary source path now separates package preparation from entry analysis.
After discovery, `PackageCompilationSession::admit_dependencies()` finalizes
all retained application dependency interfaces before the entry analyzer runs.
Entry declaration collection then publishes defining owners and checked edges;
body completion remains a separate package phase. This removes dependency
semantic admission from the entry pass and prevents recursive loader re-entry
from becoming an implicit compiler phase.

Validation after this sequencing change:

- ReleaseFast build succeeded;
- VJ Blog API and migration artifacts built through the ordinary CLI path;
- real public HTTP integration passed all status, body, header, CORS, error,
  and recovery checks;
- full repository test suite passed: `130` tests and `260` assertions.

This remains a correctness and ownership change. No new Node.js comparison or
performance claim is attached. The remaining architectural work is to replace
module-local semantic analyzers with a package-level interface/body checker so
the source path no longer constructs one semantic owner per reachable module.

## Dependency body deferral policy is now applied at the correct boundary

The first explicit package-preparation sequencing pass set the loader's body
deferral policy after dependency admission. That was a real ordering defect:
dependency interfaces were still checking complete bodies. The policy is now
installed immediately after package attachment and before dependency admission.

The focused ReleaseFast profile confirms the intended change for
`applicationRoutes.vj`: semantic analysis fell from `13.990 ms` to `7.790 ms`,
with validation falling from `7.375 ms` to `0.009 ms`. The body is still
materialized and checked later before artifact publication, so this is an
interface/body boundary correction, not a skipped static check.

The API and migration artifacts build successfully, real HTTP integration
passes, and the full suite remains green at `130` tests and `260` assertions.

## AOT eager-publication control was rejected

The source-lane startup trace still showed approximately `468` baseline native
function compilations. A temporary control changed the product runtime's AOT
owner from eager publication to lazy publication. It did not reduce the work:
the same workload still compiled approximately `468` functions during startup,
while listener readiness moved from approximately `46 ms` to approximately
`91 ms`. The control was reverted. This identifies the remaining issue as the
startup execution graph touching the complete admitted function set, rather
than a simple native-code publication flag. The retained diagnostic is in
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/`.

The next design task is to separate startup registration identities and
initializers from request-handler body materialization, preserving full static
checking while preventing startup registration from executing or compiling
unneeded handler bodies.

## Optimized promotion now materializes lazily

The HTTP coordinator was calling `prepare_native_optimized()` after promotion
was enabled. That method eagerly emitted native code for every admitted
function, so a small request sequence caused approximately `470` baseline
compile events. A no-listener initialization probe produced zero such events,
which isolates the cost to the HTTP promotion path.

Ordinary source and artifact runs now publish the optimized tier without
materializing its complete code catalog. Individual functions are emitted when
feedback crosses the promotion threshold. Explicit AOT package mode retains
whole-program eager publication. Three ordinary source-lane rounds reported
eight to nine compile events per round, approximately `0.12–0.15 ms` of
baseline compilation, listener readiness of approximately `37.5–46.5 ms`, and valid HTTP
responses. The full repository suite passed with `130` tests and `260`
assertions after the change.

This is a confirmed runtime-tier root-cause fix, not a Node.js parity result.
The remaining startup cost is the source compiler and checked-program
admission/lowering path; the next high-impact owner is package-level executable
body preparation rather than request-triggered whole-program promotion.

A separate three-round VJ-only steady workload (`30` validated requests per
round at concurrency `1` and `16`) also passed response and header validation.
The retained report is
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/source-optimized-tier-steady.json`.
These values are diagnostic runtime evidence and are not compared with Node.js.

## Dependency body checking no longer repeats semantic passes

The source path previously analyzed application dependencies with deferred
function bodies and then called `materialize_deferred_bodies()`, which reran
type resolution and validation before lowering. The active policy now performs
one complete semantic analysis per dependency during admission. Full static
checking remains required and unchanged; the duplicate pass is removed.

A controlled three-round source run passed the ordinary HTTP correctness
contract. Listener readiness was `37.6–37.9 ms` and qualified readiness was
`45.9–50.0 ms`, compared with `37.5–46.5 ms` and `48.1–56.0 ms` under the
previous deferred-body policy. The retained report is
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/source-direct-body-check.json`.
This is VJ-only diagnostic evidence, not a Node.js parity claim.

The next confirmed owner is still executable lowering/admission and runtime
registration. The package semantic duplicate pass has been removed without
changing the static-checking contract.

## Package admission is required graph work

Startup tracing now separates package discovery, dependency admission, root
semantic analysis, and executable lowering. In three source-cold rounds,
discovery cost `6.2–6.5 ms`, dependency admission `13.7–14.4 ms`, root semantic
analysis `0.46–0.50 ms`, and checked-program lowering `7.8–8.8 ms`.

A control that skipped `PackageCompilationSession::admit_dependencies()` failed
with `compilation graph import has no checked edge`. This proves that the phase
publishes authenticated import edges and is not removable as duplicate work.
The next redesign target is the package admission algorithm itself: preserve
one complete static-check generation while reducing its sequential module and
type-resolution cost.

Evidence: `docs/plan/evidence/2026-10-11-package-admission-lazy-aot/source-package-phase-trace.json`.

## Type-checker root cause is call and generic resolution, not comparison cache

Focused profiling of `applicationRoutes.vj` found one declaration responsible
for approximately `7.03 ms`: the `applicationRoutes` function body with 93
expressions and 24 statements. The type-comparison cache recorded zero checks,
hits, and misses for that body. A cache-size tweak would therefore not address
the confirmed cost. The next implementation target is call resolution,
generic specialization, and array method typing on the route assembly calls.

## Imported signature reuse was rejected as the dominant bottleneck

A temporary control reused a completed source module's published function
signature instead of rechecking its declaration against the AST at each
imported call. The control preserved the authenticated owner and fallback
checks, but the three-round VJ-only source acquisition measured listener
readiness `40.5–43.7 ms`, dependency admission `14.5–17.0 ms`, and qualified
readiness `51.1–57.4 ms`. The existing source phase range remained lower or
overlapping, so the control was removed. This rules out repeated imported
signature comparison as the main cost for this workload. The retained evidence
is `docs/plan/evidence/2026-10-11-package-admission-lazy-aot/source-import-interface-authority.json`
and its three-round companion.

## Module-level semantic cost is concentrated in route-call typing

The ReleaseFast source-lane diagnostic `docs/plan/evidence/2026-10-11-package-admission-lazy-aot/source-module-semantic-profile.json` profiled the complete application graph on the ordinary product path. `applicationRoutes.vj` spent `14.49 ms` in semantic analysis: `3.21 ms` in type resolution and `7.80 ms` in validation. Its single route-assembly body contains `93` expressions and `24` statements; body validation consumed `7.78 ms`. The type-comparison cache recorded zero checks, hits, and misses. Module setup and publication were below `0.02 ms`, so they are not the owner of this cost.

The confirmed next target is the type-checker call path for imported route functions, generic argument specialization, and array `append` method typing. No shortcut has been retained. The replacement must keep complete body checking while introducing a canonical typed-signature path that avoids repeated structural inference. This is VJ-only diagnostic evidence and does not establish Node.js parity.

## Design direction from mature package compilers

The next design is explicit: VJ needs a package export artifact containing
canonical typed declarations and deep dependency summaries, plus demand-driven
body-check and executable-lowering queries keyed by package identity and source
fingerprint. This follows Go's deep export data boundary and Rustc's query
system, while preserving VJ's full static-checking requirement. The current
source path does not yet implement this artifact/query boundary; it remains the
highest-impact architecture task after the measured call-typing root cause.

References: https://go.dev/src/cmd/compile/README,
https://rustc-dev-guide.rust-lang.org/query.html, and
https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation.html.

## Imported function-type cache control did not move the root cost

An analyzer-local cache now reuses an authenticated imported function signature
within one semantic query generation. ReleaseFast and the full product suite
passed, and the source-lane correctness probe passed. The retained diagnostic
`source-imported-type-cache.json` measured `53.92 ms` qualified readiness and
`14.60 ms` for `applicationRoutes.vj` semantic analysis, including `7.49 ms`
of validation. This is within the existing diagnostic range, so the cache is
not counted as a performance improvement. The confirmed owner remains route
call typing; the next implementation must publish canonical typed call facts
into checked HIR instead of reconstructing them during body validation.

## Call and closure attribution

The retained call-level control recorded `337` calls and `2.104 ms` total
inside the profiled application body; `mediaMutationRoutes` was the largest
single call at `1.670 ms`. The closure control recorded `45` route-handler
lambdas totaling `0.065 ms`. Lambda checking is therefore not the dominant
owner. The next design target is structural expression typing for route
construction and checked call arguments, with canonical typed HIR facts as the
replacement boundary.

## Canonical checked-function query control rejected

A temporary fast path consumed the completed defining module's
`checked_module_function` signature directly for qualified calls. Five
uninstrumented source-lane rounds measured a `47.3 ms` median, versus `47.0 ms`
for the same-build control without the fast path. All rounds passed response,
header, body, and clean-exit validation. The change was removed because it did
not move the measured cost.

The expression control confirms that call/grouping evaluation owns the visible
cost in `applicationRoutes.vj`; array and struct literal checking is not the
main owner. The next acquisition must measure the uninstrumented canonical
query path and then either retain or revise this boundary based on repeated
rounds.

## Module-owner resolution attribution

Qualified-member profiling attributed most lookup time to
`module_loader_resolve_symbol_owner`, rather than imported signature building.
An authenticated namespace owner cache was added while preserving interface-view
promotion. Five source rounds measured a `46.8 ms` median, versus `47.0 ms` for
the same-build control. All rounds passed response, header, body, and clean-exit
validation. This is retained for canonical ownership semantics but is not
counted as a material performance improvement. The application route body still
spends `7.569 ms` in validation, so the next root-cause target is call argument
and expected-type propagation.
## 2026-10-11: body-validation coupling identified

The expression-level diagnostic for `applicationRoutes` confirms that the remaining semantic cost is structural. Its 7.172 ms validation phase recursively checks dependency function bodies while resolving call results; the same run observed `publicApplicationRoutes` (2.435 ms) and `createPage` (1.021 ms) as nested body checks. The source function itself has only 93 expressions. This couples package body validation to call-site result inference.

The next design change is therefore package-level query ownership: publish canonical declarations and signatures first, complete inferred function results once at their owning module, and make call checking consume the memoized result. No additional local lookup cache or benchmark-specific shortcut is accepted as the fix. The temporary profiler was removed; the evidence artifact is `docs/plan/evidence/2026-10-11-package-admission-lazy-aot/application-routes-detail/type-expr-profile/source.json`.

The first implementation of that boundary now assigns canonical owner identity to dependency function symbols, reuses a concrete owner signature for qualified calls, and prevents cross-module result completion from reopening an already-ready owner. The build passes and three ordinary source-cold diagnostic rounds remain semantically valid. Startup and validation ranges overlap the prior control, so this is recorded as an ownership correctness improvement rather than a material performance result. The remaining cost must be profiled inside the caller's call/type-compatibility work before another optimization is selected.

## 2026-10-11: qualified namespace resolution is the next root boundary

A temporary phase profile split the ordinary `applicationRoutes.vj` call path
into constrained-receiver probing, qualified namespace lookup, callee typing,
generic work, argument checking, and publication. Seven route calls attributed
`0.29–2.69 ms` each to qualified namespace resolution; argument checking and
publication were below the diagnostic threshold. The raw diagnostic is
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/call-phase-profile/source.json`.

This confirms that imported signature construction is not the current owner.
The next design boundary is package admission: publish canonical import-alias
identity and typed exports once, then make call checking query that package
interface without re-resolving import spelling through the global symbol/module
loader path. The profiler was removed, and no performance gain is claimed from
this acquisition.

## Validation after call-path audit

The final ReleaseFast build completed successfully. The full repository suite
reported 130 tests, 260 passed assertions, and 0 failures. A normal source
invocation of `vj run vjblog/api.vj` then returned a validated `GET /health`
response with HTTP 200 and JSON status `ok`; the child exited cleanly after the
probe. These checks establish correctness for this change only. They do not
establish Node.js parity or a startup performance improvement.

## 2026-10-11: canonical admitted import identity crosses the query boundary

Package admission now publishes the canonical owner module directly on each
admitted `VJImportDecl`. Qualified call lookup consumes that identity before
falling back to global symbol and module-loader resolution, and an already
ready namespace symbol reuses its owner module directly. This makes the
package admission result the owner of the qualified namespace query instead of
reconstructing identity at every call site.

The ReleaseFast build and full repository suite completed successfully. The
full suite reported 130 tests, 260 passed assertions, and 0 failures. Five
ordinary source probes of `vj run vjblog/api.vj` all returned HTTP 200 with
validated `status: "ok"` bodies and clean child shutdown; readiness was
46.098–50.248 ms with a 47.107 ms median. These values overlap the retained
controls, so this change is recorded as a canonical ownership and query-boundary
correction, not as a material startup improvement. The evidence is
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/admitted-import-identity/source.json`.

The remaining root-cause target is the package interface query itself: direct
export declaration lookup and typed call facts still need to become a checked
package artifact so callers do not enter body-oriented type checking. No new
Node.js comparison is authorized until the complete replacement correctness gate
passes.

## 2026-10-11: direct package export query is semantically valid but not yet a measured win

The type checker now receives the package compilation session at every semantic
checker boundary and queries `lookup_export_canonical` for an admitted
qualified function before consulting loader-owned symbol tables. This is the
first caller-side use of the package interface index rather than a second
symbol-table reconstruction. The interop wrapper was added at the owning type
checker boundary; no Rust code or compatibility adapter was introduced.

ReleaseFast succeeded and the full suite again reported 130 tests, 260 passed
assertions, and 0 failures. Five new ordinary source probes all returned a
validated health response and clean exit, with readiness 46.299–52.182 ms and
median 46.983 ms. The range overlaps the previous 46.098–50.248 ms acquisition,
so the direct export query is not accepted as a material startup improvement.
The retained evidence is
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/admitted-import-identity/source-after-direct-export-query.json`.

The result narrows the next action: package interface lookup is now on the
product path, but the dominant cost is still outside this single lookup. The
next diagnostic must separate package interface admission, function-result
publication, and entry-program body validation in one uninstrumented source
trace before another code change is chosen.

## 2026-10-11: dependency body admission now follows the package interface boundary

The release source trace identified package dependency admission as the largest
remaining front-end phase: 14.860 ms in the previous control, while package
discovery took 7.034 ms. The cause was architectural: `vj run` forced every
package dependency through complete body analysis before the entry program could
consume its declarations.

The package path now publishes dependency interfaces first. Loader-owned
package dependencies keep function bodies deferred, including transformed async
bodies; the entry consumes their authenticated declaration signatures, and the
package session materializes those bodies once before lowering. The C++ type
checker accepts declaration-derived signatures only while a package session is
active; non-package imported paths keep the fail-closed checked-owner rule.

After the change, the diagnostic release trace measured package dependency
admission at 9.336 ms and explicit body materialization at 3.436 ms. The prior
control had 14.860 ms admission and no materialization event. This moved work
out of the eager admission boundary and reduced that phase by 5.524 ms; the
trace is diagnostic and not a standalone startup score. The trace and phase
summary are retained at
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/deferred-async-interface/phase-summary.json`.

Correctness gates passed: ReleaseFast build, full suite (130 tests, 260 passed
assertions, 0 failures), and five ordinary source probes. All five probes
returned HTTP 200 with validated health bodies and clean exits; readiness was
45.151–64.380 ms with a 46.312 ms median. The raw probe is
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/deferred-async-interface/source-5round.json`.
The first round is a cold outlier, so no whole-process speedup is claimed yet.
The next root target is reducing package discovery and checked-program lowering
without reintroducing eager body validation.

## 2026-10-11: package export indexing now has linear declaration/export ownership lookup

Package discovery previously checked every declaration against every explicit
export in the same module. It now builds one AST-declaration identity set and
uses constant-time membership checks while indexing declarations. This removes
the quadratic data-structure path without changing export semantics.

ReleaseFast and the full suite passed again (130 tests, 260 passed assertions,
0 failures). The ordinary traced product probe returned HTTP 200 with a valid
health body and clean exit. A single diagnostic trace measured package
 discovery at 9.949 ms, compared with 6.355 ms in the previous trace; the
variance is too large to call a speedup. The change is retained for its
asymptotic behavior, not counted as a benchmark gain. Evidence:
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/export-index-linear/result.json`.

The confirmed measured phase owners remain dependency admission, checked
program lowering, and checked program admission. The next investigation must
avoid local container tweaks and determine whether lowering can consume the
already checked package graph without repeating AST-wide body discovery.

## 2026-10-11: reachable-function discovery is now owned by instance collection

The checked source path had two independent reachability mechanisms. The
session layer walked every candidate function body to build an entry closure,
then `CheckedExecutionInstances::collect` walked the same bodies again to
authenticate calls, expand generic instances, and include global initializers.
The first walk was removed. The complete declaration catalogue now supplies
the candidate set, while instance collection is the single owner of executable
root closure discovery and callable validation. Unreachable declarations remain
available as checked candidates but are not lowered.

ReleaseFast and the full suite passed (130 tests, 260 passed assertions, 0
failures). Five ordinary source-cold `vj run vjblog/api.vj` rounds all returned
HTTP 200 with validated health bodies and required headers, and all children
exited cleanly. Readiness was `44.609–54.827 ms`, median `45.912 ms`; resident
memory was `42.0–42.3 MiB`, median `42.2 MiB`. The range overlaps the previous
source acquisition, so this is not claimed as a whole-process speedup.

The diagnostic trace does show the intended structural effect: binding
discovery fell from `1.688 ms` to `0.784 ms`, and checked-program lowering fell
from `7.948 ms` to `7.168 ms` on the corresponding ReleaseFast trace. Package
discovery, dependency admission, and program admission remain the larger
owners. Evidence is retained at
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/closure-unification/`.
The next root target is the remaining body-type discovery pass: it still walks
each reachable body separately before CFG lowering and should become part of a
single checked-HIR/lowering input contract rather than another AST-wide pass.

## 2026-10-11: body metadata is produced during instance collection

The remaining `CheckedBodyDiscovery` pass was merged into the same traversal
that authenticates callable uses and expands execution instances. Each checked
function instance now retains its discovered type roots, host signatures, and
lambda bodies; global initializers retain the same metadata. Lowering consumes
these facts directly, so it no longer performs a second AST walk solely to
assemble its type graph and lambda table.

ReleaseFast and the full suite passed again (130 tests, 260 passed assertions,
0 failures). Five ordinary source-cold rounds returned validated HTTP 200
health responses with required headers and clean exits; readiness was
`44.807–62.517 ms`, median `46.174 ms`, and resident memory was
`42.1–42.4 MiB`, median `42.4 MiB`. The overlapping range is not claimed as a
whole-process speedup.

The focused trace verifies the structural change: `cpp.lowering.body-type-
discovery` fell from `0.939 ms` to `0.047 ms`. Total checked-program lowering
was `7.289 ms` in this trace, overlapping the preceding trace, so only the
removed duplicate pass is credited. Evidence is retained at
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/body-discovery-unification/`.
The next root target is the remaining `cpp.checked-program-admission` and
dependency admission work; no further AST-walk optimization will be claimed
until those owners are decomposed.

## 2026-10-11: authenticated standard-library pack reaches VJ Blog

The standard-library semantic-pack path now reaches the ordinary VJ Blog HTTP
product path. The fix establishes one checked owner across promoted modules,
recovers host nominal identities when semantic arenas differ, preserves enum
identity across promotion, and recovers native resource policy for promoted
database shapes. The component database service and capability owner continue
to use the same checked value model and runtime owner.

`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/stdlib-pack-product-r3/pack-debug20.result.json`
records a validated `GET /health` response with SQLite connection, schema
readiness, required tables, and response-header validation. This was a
one-round diagnostic acquisition: readiness was 49.65 ms, RSS was 44 MiB, and
validated throughput was 1,046 requests/second. It is not an acceptance or
Node.js comparison result.

The guarded full test suite remains green: 130 parser tests, 260 assertions,
and the component execution, scheduler, ownership, and allocation-failure
tests passed. Remaining work is the full semantic-pack correctness cohort,
retirement of any historical ordinary-path owners, and independent five-tier
lifecycle and performance acceptance.

## 2026-10-11: five-round semantic-pack and checked-artifact correctness cohorts

The authenticated standard-library pack and the explicit checked-program
artifact were exercised separately through the ordinary VJ Blog product path.
Each cohort ran five rounds at concurrency 1 and 4, for ten child processes,
with the populated fixture and fourteen warmup routes plus two measured
requests per round. The route contract covered seventeen public paths,
including expected 404 responses. Every measured response passed status,
body, and required-header validation; every child exited cleanly without a
forced shutdown.

Pack evidence:
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/stdlib-pack-product-r3/pack-correctness-5round.json`

Artifact evidence:
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/stdlib-pack-product-r3/artifact-correctness-5round.json`

Both cohorts recorded `10/10` clean exits, `10/10` equivalence-validated
results, and `10/10` graceful shutdowns. This closes the current source-pack
and checked-artifact public-read correctness gap. It does not yet establish
full authenticated mutation, background-work, cancellation/GC, invalidation,
or five-tier lifecycle acceptance; no new Node.js comparison is claimed.

## 2026-10-11: semantic-pack authenticated mutation correctness

A VJ-only five-round category-edit cohort now exercises the ordinary source
lane with the authenticated login, repeated category updates, exact mutation
response and header validation, public readback, persistence before and after
shutdown, and graceful process termination. All five runs validated the
response contract, persisted the expected state, exited with code 0, and
completed without forced shutdown. Observed readiness was 43.648--56.542 ms;
this diagnostic cohort does not publish a Node comparison or a performance
qualification. Evidence:
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/stdlib-pack-product-r3/pack-category-edit-5round.json`.

Background work, cancellation and GC behavior, invalidation, and complete
five-tier lifecycle acceptance remain open replacement gates.

## 2026-10-11: lifecycle and invalidation product gates

The replacement product paths now pass the following VJ-only checks on the
ReleaseFast component binary: source/program host effects with cleanup,
publish-worker scheduling and reconnect, schema bootstrap/idempotence and
transaction recovery, worker-loop timer effects with SIGTERM cancellation and
clean shutdown, and checked-package invalidation after dependency mutation.
These checks do not compare Node.js and do not qualify performance. The older
standalone GC fixture scripts still assume the retired `std.gc` package layout
and fail during package discovery before execution; they are not evidence of a
runtime GC failure and must be replaced or re-bound to the current package
contract before the lifecycle gate can close.

## 2026-10-11: GC module ownership correction in progress

The current product standard-library tree now includes `engine/stdlib/std/gc.vj`
under the same checked host contract as the other `std.*` modules. The old GC
fixtures still cannot run because the authenticated installed standard-library
pack used by the current product does not yet contain `std.gc`; adding the
source file alone does not silently make it executable. The next required step
is to regenerate and authenticate the installed pack with this module, then
run the GC fixture through the ordinary source and checked-artifact lanes.
No GC acceptance claim is made yet.

## 2026-10-11: current component host owns the GC contract

The GC contract is now registered in the current C++ component product rather
than only in the retired semantic fixture path. `std.gc` is included in the
maintained `engine/stdlib/std` tree, the release-content manifest, the
intrinsic source provider, the compiler host catalogue, and the component host
binding table. ReleaseFast rebuilt successfully after these changes.

A current product source smoke route reached the component engine and produced
the expected invalid-metric result (`-1`), valid zero-valued native metrics,
and a non-empty `vj.gc.diagnostic.v1` report containing the diagnostic schema
fields. This is a focused source-path contract check, not a VM/native parity
or performance result. The old GC scripts still target the retired `stdlib/`
layout and global assertion/build conventions, so they remain unqualified
until rewritten against the authenticated current package and artifact
interfaces.

## 2026-10-11: authenticated GC source and checked-artifact contract

An independent r4 standard-library pack now includes `std.gc`. A focused
product fixture was run through both ordinary source execution and the normal
checked-program artifact route. Both exits were clean and both produced the
same validated markers: invalid metric `-1`, valid native metric `0`, a
446-byte diagnostic report, and `GC_PRODUCT_OK`.

Evidence, inputs, outputs, and SHA-256 identities are retained at
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/stdlib-pack-product-r4/gc-contract-evidence.json`.
This closes the focused GC package and artifact contract check. It does not
close the full lifecycle gate or establish any Node.js performance result.

The reusable current-path check is
`scripts/checks/language/check_vj_gc_component_contract.sh`. It generates an
authenticated temporary pack from `engine/stdlib`, runs the maintained GC
fixture through source execution, builds a checked program with `--emit
program`, and runs that artifact through the same component engine. The check
passed with exit code 0 for both routes. Its contract record is retained at
`docs/plan/evidence/2026-10-11-package-admission-lazy-aot/stdlib-pack-product-r4/gc-component-check.json`.

## 2026-10-11: unified tier owner observed on the ordinary product path

The complete maintained test entry passed again after the GC host integration:
130 parser tests, 260 assertions, and the component scheduler, product
session, ownership, allocation-failure, and GC tests. The component product
owner check and release-content tests also passed.

An ordinary `vj run` hot-function fixture reached the unified component tier
owner and emitted `promotion-enabled` plus five `trace-published` events while
returning the validated result `HOT_TIER_TOTAL=528`. The evidence is retained
at `docs/plan/evidence/component-tier-product-20261011/tier-product-evidence.json`.
This proves product-path tier-owner observation and trace publication; it does
not claim that native baseline, optimized, or JIT publication happened in this
single synchronous process.

The same maintained Express-shaped HTTP server was then exercised with one
readiness request and 24 validated `GET /health` requests. Its startup trace
recorded promotion enablement, native-baseline publication, optimized-native
publication, JIT publication, and native promotion events in one process,
followed by SIGTERM and a clean wait. The retained evidence is
`docs/plan/evidence/component-tier-product-20261011/http-health-24/tier-http-evidence.json`.
This is tier/lifecycle evidence only; it does not qualify throughput or any
Node.js ratio.

The checked-program HTTP lane now has equivalent AOT evidence. Running the
artifact emitted `artifact.load` and `cpp.component-runtime.aot`, then reused
the shared tier owner for trace publication, optimized publication, JIT
publication, native promotion, and clean shutdown after 24 validated health
requests. The AOT phase measured `0.465 ms` in this diagnostic trace; it is not
a performance qualification. Evidence is retained at
`docs/plan/evidence/component-tier-product-20261011/http-artifact-24/tier-artifact-evidence.json`.

The maintained Express-shaped source/program HTTP contract also passed its
status, body, JSON error, route error, and clean shutdown checks. No new
Node.js comparison was acquired in this turn.

## 2026-10-11: repeated checked-package invalidation contract

The checked-package product check now covers two dependency mutations instead
of a single stale-package case. It verifies that the first adjacent package is
accepted for value `1`, a mutation to `2` rejects that package and falls back
to source execution, a newly built artifact executes with `2`, a second
mutation to `3` again rejects the old adjacent package and executes the source,
and the rebuilt artifact remains immutable at `2` after the source changes.

The check passed on the ReleaseFast component binary. Evidence is retained at
`docs/plan/evidence/component-tier-product-20261011/package-invalidation-2cycles/invalidation-evidence.json`.
This is package correctness evidence only; it does not qualify startup,
throughput, or any Node.js ratio.

## 2026-10-11: VJ Blog lifecycle correctness cohort

The current VJ Blog product paths now pass four lifecycle checks in both the
ordinary source lane and the checked-program artifact lane: host filesystem and
crypto effects with cleanup; publish-worker scheduling, future retention,
idempotence, and reconnect; the long-running publish-worker loop with database
and timer effects, SIGTERM cancellation, and clean shutdown; and schema
bootstrap, idempotence, transaction recovery, and reconnect.

All four checks passed on the ReleaseFast C++ component product. The retained
evidence is
`docs/plan/evidence/component-tier-product-20261011/vjblog-lifecycle-cohort/lifecycle-cohort-evidence.json`.
This closes these VJ-only lifecycle correctness cases, but it is not a
performance qualification or a Node.js comparison.

The current GC source/artifact contract was rerun against the same ReleaseFast
binary and passed, and the component product-owner check passed. Together with
the lifecycle cohort above, this supplies current evidence for the focused GC,
host-effect, cancellation, and shutdown boundaries. Full language-wide
correctness and the independent startup/steady-state performance gates remain
open.

## Post-admission VJ Blog GA revalidation (2026-10-16)

After moving native eligibility publication to the final owner-complete
admission boundary, `make check-vjblog-ga` was rerun against a fresh
ReleaseFast build and passed. The gate covered package invalidation and cycle
rejection, clean-machine startup, checked-artifact startup, schema lifecycle
and recovery, publish-worker scheduling and SIGTERM cancellation, asynchronous
host effects, real HTTP routes, JWT authentication and mutation/security
flows, and the Linux container client hash match. No new Node.js comparison is
claimed; the remaining acceptance work is the broader language matrix and
current multi-workload performance evidence.

## 2026-10-11: semantic-pack promotion and relocation gate

The current semantic-pack promotion check passed on the ReleaseFast component
product. It verifies ordinary source fallback without a pack, authenticated
promotion with checked execution, and relocation of an installed standard
library tree where the copied pack is authenticated by logical module identity
and content hash. Evidence is retained at
`docs/plan/evidence/component-tier-product-20261011/semantic-pack-promotion/semantic-pack-promotion-evidence.json`.
Complete release staging and clean-machine package validation remain separate
gates; this result is correctness evidence, not a startup or Node.js result.

## 2026-10-11: release standard-library manifest alignment

The formal release staging manifest was missing `std/gc.vj` even though the
maintained C++ release-content contract already required it. The manifest now
includes the GC module, and the release-content inspection passes against the
current ReleaseFast artifact with all 23 maintained standard-library files,
including `gc.vj`. Evidence is retained at
`docs/plan/evidence/component-tier-product-20261011/release-stdlib-contract/release-stdlib-evidence.json`.
The release staging and clean-machine execution gates remain separate from
this content-alignment check.

## 2026-10-11: staged runtime source and artifact smoke

A fresh macOS arm64 installed runtime stage was created from the current
ReleaseFast component artifact and passed the relocation integrity check. The
staged `bin/vj` then executed `examples/demos/hello.vj` through the ordinary
source path, built a checked program, and executed that artifact from the same
staged runtime. Both runs reported the `component-runtime` owner and validated
the expected program output. Evidence is retained at
`docs/plan/evidence/component-tier-product-20261011/release-staged-smoke/staged-runtime-evidence.json`.
This is a staged-package correctness smoke, not a clean-machine release
qualification or a Node.js performance result.

## 2026-10-11: Express-shaped HTTP cutover aggregate

The complete maintained Express-shaped HTTP cutover check passed on the same
ReleaseFast component binary. It verified the absence of retired imports,
source/program HTTP response and error contracts, asynchronous route
settlement and rejection, the negative async handler type contract, captured
middleware dispatch, and clean shutdown. Evidence is retained at
`docs/plan/evidence/component-tier-product-20261011/http-cutover-gate/http-cutover-evidence.json`.
This closes the representative HTTP correctness gate; it is not a Node.js
performance comparison.

## 2026-10-11: complete VJ Blog GA correctness gate

The complete current VJ Blog GA gate passed on the guarded component product.
It includes the native build and release boundary, checked-package invalidation
and cycle rejection, React client contract/build, clean-machine onboarding,
schema lifecycle, publish-worker scheduling and long-running cancellation,
host effects, real HTTP API behavior, JWT migration and security, and the
Linux container substitute. The retained output and result inventory are at
`docs/plan/evidence/component-tier-product-20261011/vjblog-ga-gate/ga-gate-evidence.json`.
This closes the current VJ Blog representative correctness gate. It is not a
Node.js comparison or performance qualification.

## 2026-10-11: current telemetry qualification and first measured bottleneck

The first current-generation sustained acquisition exposed a product-path
measurement failure rather than a valid performance result. The component HTTP
coordinator wrote one access-log line for every response. A 15-second lane
produced more than 1 MB of output, causing bounded log custody to report
omitted bytes and adding synchronous output work to the request path. The
coordinator now keeps access logging off by default and accepts the explicit
`VJ_HTTP_ACCESS_LOG=1` switch for diagnostics. ReleaseFast was rebuilt after
this owning-boundary change. Source and checked-artifact qualification still
passed all 26 cases after the rebuild, and a short three-lane run completed
with no omitted logs.

A valid 10-round, three-lane sustained acquisition then completed with ordinary
source, checked artifact, and Node paths. It used the fixed telemetry contract,
15-second lanes, identical closed-loop concurrency 1, validated status/body/
header responses, authenticated process resource snapshots, and clean process
and log-reader retirement. Independent replay verified all 30 lane archives and
all derived latency, throughput, CPU, and RSS values. Evidence is retained at
`docs/plan/evidence/telemetry-sustained-1791723470624709000/`; the metric
summary is `performance-summary.json`.

This is the first scoreable current-generation Node comparison, not an
acceptance pass. Median startup to first valid business response is 22.590 ms
(source), 15.942 ms (artifact), and 43.187 ms (Node), so both startup lanes
are within 2x. Median sustained throughput is 2,419, 4,237, and 12,836
responses/s respectively: source is 0.188x Node and artifact is 0.330x, below
the 0.5x floor. Median p95 latency is 0.413, 0.245, and 0.072 ms: source is
5.73x and artifact is 3.41x Node. Median CPU per valid response is 0.327,
0.185, and 0.033 ms: source is 9.87x and artifact is 5.58x Node. Median RSS
is 19.7, 16.3, and 79.6 MB, within the 2x memory limit. These metrics are
independent gates; the goal remains open.

The measured logging defect is fixed, but it does not explain the remaining
5.6-9.9x CPU and 3.0-5.3x throughput gap. The next root-cause work must profile
ordinary request execution and value/JSON processing on this exact workload;
no further performance claim is made until that attribution is captured.

## 2026-10-11: request execution cost attribution

A separate diagnostic acquisition sampled the same telemetry source and checked
artifact paths for five seconds at concurrency 1. It is explicitly excluded
from performance scoring because the component profiler adds clock and file
work. The retained profile is
`docs/plan/evidence/telemetry-diagnostic-20261011/component-cost-profile.jsonl`.

The profile does not show a database, filesystem, crypto, or timer workload.
The dominant structural counters are execution-boundary work: the source lane
recorded about 15.4 million native runs, 15.4 million native handoffs, 7.8
million checked instructions, and 5.6 million native host calls in the short
window. The artifact lane recorded about 6.4 million native runs, 6.4 million
native handoffs, 3.4 million checked instructions, and 9.5 million native host
calls. Most native handoffs are opcode `CALL_DIRECT` (opcode 12); the profile
also records repeated host-call completions. Function scope counts identify the
aggregate, summary, JSON parse, response, and string header helpers as the hot
call graph.

This is the first evidence connecting the product gap to a shared execution
algorithm: the native baseline stops at ordinary direct calls and re-enters the
scheduler/managed-call protocol instead of executing an authenticated
synchronous call graph in one native continuation. The next design must compare
whole-call-graph native fusion or an equivalent checked continuation mechanism
against the current boundary protocol, while preserving async calls, GC roots,
ownership, cancellation, deoptimization, and failure semantics. No benchmark
shortcut or workload-specific selector is authorized by this finding.

The scored acquisition is bound to binary SHA-256
`52dcf63747b45fa4183e0aab2178837355dee9e01db2002a06032756ce8d20cd` recorded
in its product stage. A later focused ReleaseFast test rebuild produced binary
SHA-256 `3e8f3721009fb0213098248f0089d6562827ebe558c705531aac1dbfe597b09e`.
The latter has not been claimed as a performance generation; a fresh qualified
acquisition is required before treating that rebuilt binary as current scored
evidence.

## 2026-10-11: first checked synchronous call-fusion implementation

The confirmed direct-call boundary now has an owning design and a first
implemented admission rewrite. `docs/design/vj-native-synchronous-call-fusion-2026-10-11.md`
defines the boundary, value/operation ownership, refusal conditions, and
acceptance checks. `checked_leaf_inlining.hpp` now fuses authenticated,
synchronous, single-block bodies containing bounded value operations, host or
aggregate operations, and parameter-only local reads. It refuses async/task
results, calls, branches/phi, mutable locals, globals, closures, and
suspension. The rewrite is transactional: caller arguments, instructions,
value roots, blocks, and operation plans are committed only after every mapping
check succeeds. Normal checked admission rebuilds the caller frame and
operation plans after the rewrite.

The implementation passed the focused structural inliner test, ReleaseFast
build, C++ release-content checks, and a fresh 26-case source/artifact/Node
qualification. The complete v3 acquisition was correctly rejected and retained
because its source pin changed after a transactional fix; it is not a score.

The v4 generation is the first valid score after this implementation:
`docs/plan/evidence/telemetry-sustained-1791724956604190000/`. Ten 15-second
rounds at concurrency 1 passed all response and retirement checks, and
independent replay passed all 30 archives. Median source/artifact/Node values
are first valid business 18.595/18.071/42.658 ms, throughput
2,439/4,460/13,168 responses/s, p95 0.406/0.217/0.070 ms, CPU per valid
response 0.325/0.177/0.032 ms, and RSS 18.8/15.6/75.9 MB. Ratios are
startup 0.436x/0.424x, throughput 0.185x/0.339x, p95 5.78x/3.08x, CPU
10.03x/5.46x, and memory 0.247x/0.205x. Startup and memory pass; throughput,
p95, and CPU still fail independently. The rewrite removes shallow wrapper
targets (diagnostic target count 26 to 11 on the artifact path), but
`CALL_DIRECT` remains the dominant handoff. The next implementation must fuse
the remaining authenticated synchronous call graph or introduce an equivalent
single native continuation; this first layer is not a goal-level acceptance.

## 2026-10-11: native call-graph continuation design

The next boundary is specified in
`docs/design/vj-native-call-graph-continuation-2026-10-11.md`. It replaces
the vague goal of “more inlining” with an authenticated package-owned
`DirectCallPlan`: bounded acyclic synchronous regions may execute in the
caller frame and return through one native continuation, while loops,
allocation, suspension, effects, shared-local mutation, recursion, and
invalidated tiers retain the scheduler fallback. The design fixes ownership,
root lease, cancellation, shutdown, failure, and deoptimization rules before
implementation. No new performance score is claimed from this design.

## 2026-10-11: bounded CFG continuation generation

The first `DirectCallPlan` implementation is now represented by
`checked_region_inlining.hpp`. It admits only authenticated, synchronous,
acyclic regions with bounded blocks and instructions, parameter-only local
reads, one checked return carrier, and no allocation, mutation, closure,
indirect call, suspension, or failure boundary. Unsupported calls remain on
the scheduler path. Structural tests passed, the ReleaseFast component build
passed, and the ordinary telemetry qualification passed 26/26 cases for
source, artifact, and Node lanes.

The fresh ten-round acquisition and independent replay are retained at
`docs/plan/evidence/telemetry-sustained-1791725856468470000/`. The v5 medians
are source/artifact/Node startup 22.526/16.100/42.701 ms, throughput
2,425/4,383/12,882 responses/s, p95 0.415/0.233/0.073 ms, CPU per valid
response 0.328/0.180/0.033 ms, and RSS 19.0/15.6/75.9 MB. Ratios are startup
0.528x/0.377x, throughput 0.188x/0.340x, p95 5.66x/3.17x, CPU 9.87x/5.42x,
and memory 0.251x/0.206x. Startup and memory pass; throughput, p95, and CPU
still fail independently. The result remains `MEASURED_NOT_ACCEPTED`.

The current diagnostic profile is explicitly excluded from scoring and is
retained at `docs/plan/evidence/telemetry-diagnostic-20261011-v5/`. It records
`CALL_DIRECT` handoffs at 14.10 million (source) and 6.07 million (artifact),
still the dominant native exit. The bounded CFG rewrite therefore removes
only a small fraction of the real cost; the next implementation must cover
the remaining synchronous call graph or replace the boundary with a true
native continuation.

## 2026-10-11: transactional rewrite repair and v6 qualification

The region rewriter was corrected so cloned call arguments are accumulated
locally and committed only after every CFG, value, type, and block mapping
check succeeds. This restores the required no-partial-mutation invariant on
rejected rewrites. The focused region test, `git diff --check`, ReleaseFast
build, and a fresh 26/26 source/artifact/Node qualification passed for v6.
The v5 performance acquisition remains retained historical evidence for the
pre-repair binary; no current performance score is claimed until v6 receives
its own complete equivalent acquisition and replay.

The v6 acquisition and replay are now complete at
`docs/plan/evidence/telemetry-sustained-1791726500374941000/`. All 30 lanes
were valid and independently replayed. Current medians are source/artifact/
Node startup 22.571/16.535/42.009 ms, throughput 2,414/4,403/12,903
responses/s, p95 0.416/0.231/0.073 ms, CPU 0.329/0.179/0.033 ms per valid
response, and RSS 19.0/15.6/76.0 MB. Ratios are startup 0.537x/0.394x,
throughput 0.187x/0.341x, p95 5.67x/3.14x, CPU 9.91x/5.40x, and memory
0.250x/0.205x. The conclusion is unchanged: startup and memory pass, while
throughput, p95, and CPU remain outside the target.

## 2026-10-11: transitive synchronous call-graph rewrite

The bounded region rewriter now handles authenticated nested synchronous
`CALL_DIRECT` edges instead of stopping at a callee that contains another
call. It copies authenticated `FUNCTION_ID` values and call arguments through
the cloned CFG, repeats the rewrite to a bounded fixed point, and rejects
recursive edges, asynchronous or invalid descendants, allocation and other
effect boundaries. Rejected rewrites remain transactional and use the normal
scheduler boundary. This is an implementation change, not a performance
claim: no new Node comparison is attributed to it yet.

The focused transitive-call structural test passed, the ReleaseFast product
build passed, `hello.vj` ran through the component engine, and the release
content and staging checks passed. The next acceptance step is a fresh
product qualification followed by a new diagnostic acquisition that measures
whether direct-call handoffs actually decrease before any performance score is
published.

## 2026-10-11: admission evidence for the missing call-graph candidates

A VJ-only ordinary artifact diagnostic showed why the transitive rewrite did
not change the handoff count. The telemetry package contains 33 functions and
19 direct calls, but only 20 functions satisfy the current bounded region
contract. Fourteen direct-call targets have no admissible plan; the detailed
record attributes the rejected bodies to asynchronous functions, size limits,
Task-valued operations, and multiple-return/control-flow contracts. The
rewrite count is zero, so the v6 handoff count is unchanged. Evidence:
`docs/plan/evidence/call-graph-census-20261011-v17/region-inline-admission.jsonl`.

Private non-shared locals are now represented in the region design by
caller-local remapping, while shared locals remain refused. A checked-CFG
single-return normalization helper and structural test were added, but its
product integration exposed an invalid cloned terminator-value type and was
removed from the product path. No performance claim is made from that failed
integration. The next implementation must make return and failure-value
mapping type-safe before re-enabling normalization.

## 2026-10-11 synchronous-call architecture decision

The current `CALL_DIRECT` path still enters `ComponentJobFrames::enter_call_impl`,
allocates a child frame, transfers arguments, links the parent, and relies on the
scheduler to run and retire that child. This is the confirmed architectural
source of the repeated handoff cost; region inlining has not changed the census.

The replacement direction is now explicit: ordinary synchronous calls will use a
canonical typed `SyncStack` frame ABI. `ComponentJobScheduler` will own only
resumable jobs and will be entered at async, host-effect, blocking, cancellation,
shutdown, or deoptimization boundaries. Inlining remains optional. The design
contract is documented in `docs/design/vj-synchronous-stack-and-boundary-architecture-2026-10-11.md`.

The next implementation gate is VJ-only: prove that a synchronous direct call
creates one stack frame and zero scheduler child-job publications or handoffs,
while async and host-effect boundaries retain their existing lifecycle and root
invariants. No Node.js comparison is valid until this gate passes.

## 2026-10-11 static direct-call admission change

The native handoff census was refined: `nativeHandoffs` records native-tier
exits, and the native emitter intentionally exits on every `CALL_DIRECT` before
checked execution enters the call frame. The leaf inliner also required a
materialized preceding `FUNCTION_ID`, which excluded statically resolved direct
edges even though the checked direct-site catalog had already authenticated
their target.

The optimized publication path now treats an admitted `CALL_DIRECT` as the
static proof for leaf inlining. Indirect calls remain outside this pass;
recursive calls, async calls, mutable captures, control-flow exits, and other
unsupported bodies remain refused by the existing plan. A structural test now
covers a direct call without a materialized function value.

Validation:

- ReleaseFast C++ component build passed.
- `checked_leaf_inlining_test` compiled and passed, including the new static-edge case.
- Ordinary source execution of `examples/demos/hello.vj` passed.
- No Node.js comparison or performance claim was made; the next VJ-only check is
  the optimized publication rewrite count and native handoff census.

## 2026-10-11 native synchronous-call boundary

The baseline native ABI now has an authenticated direct-call callback. For a
finite synchronous call graph whose instructions are all supported by the
baseline emitter, the callback executes the callee on the current job's frame
stack and returns through the caller without publishing a scheduler child job.
The callback rejects async functions, effects, indirect calls, shared mutable
locals, cycles, suspension, and failure edges; those cases retain the checked
fallback boundary.

The native emitter excludes `CALL_DIRECT` from operation batching so the call
cannot be hidden inside a generic helper batch. Its control budget is refreshed
from the nested execution after the direct call returns.

Validation:

- ReleaseFast C++ component build passed after the ABI change.
- Ordinary source HTTP product path passed `/health`, `/api/items/42`, and
  `/api/echo` response checks.
- Artifact HTTP product path passed the same three response checks.
- Cost profiles for these routes reported no native runs because the current
  product admission did not promote these handlers to the native tier; this is
  evidence about tier selection, not a performance result.
- No Node.js comparison was run.

## 2026-10-11 product tier publication and native-stack blocker

The HTTP product coordinator previously enabled native promotion after the first
validated response but never prepared the native baseline artifact. The policy
bit was therefore true while `native_baseline` remained empty. The coordinator
now prepares the baseline at that post-response quiescent boundary.

VJ-only evidence after the cutover:

- 12 real `/health` requests on the maintained HTTP product path passed.
- `nativeRuns` changed from `0` to `30`.
- `nativeDirectCalls` recorded `6`; all six were asynchronous handler edges and
  correctly fell back to the scheduler boundary.
- No Node.js comparison was run.

A temporary HTTP fixture added a synchronous `healthStatus` helper to exercise
the new native direct-call callback. Its eligibility proof passed, but entering
that nested call failed because the outer native execution holds the job storage
borrow while `push_impl` tries to allocate a child frame. This is the next
confirmed root cause: the job-owned storage borrow is incompatible with a
reentrant native call stack. The callback is retained as a guarded fallback;
product behavior remains correct. The next design change must provide a stable,
pre-reserved native call stack or stack-local frame representation so nested
native calls never grow or reallocate borrowed scheduler storage.

## 2026-10-11 stable nested native frame storage

The storage boundary was redesigned around the invariant used by mature
language runtimes: a synchronous call does not become a scheduler task merely
because it is nested. The job-owned frame store now supports nested borrows,
reserves frame metadata before execution, and prepares a second stable word
segment before entering a native direct call. A nested call can push and pop an
existing frame segment while the outer execution still holds its borrow;
allocation of new storage while borrowed remains rejected and causes a guarded
fallback instead of an unsafe reallocation.

The frame executor also reserves its frame vector and decides the tier before
borrowing words, so the native call boundary does not perform scheduler or
container growth work in the borrowed region.

Validation:

- ReleaseFast C++ component build passed.
- Ordinary source execution of `examples/demos/hello.vj` passed.
- A temporary HTTP product fixture served ten real `/health` requests
  successfully. The direct-call census was for the existing route-layer
  targets (`dispatch` and `matchExactRoute`); it did not prove that a new
  synchronous business helper had entered the native tier.
- Its cost profile recorded `nativeRuns=11`, `nativeDirectCalls=3`,
  `nativeDirectCompletions=1`, and `nativeDirectFallbacks=2`. The completion
  proves one synchronous direct call returned through the native caller frame;
  one fallback was the expected asynchronous edge, while the other was a
  synchronous route-layer target rejected by the current conservative
  whole-body eligibility scan. That second fallback is an identified
  follow-up, not a successful optimization.
- The temporary fixture was removed after the run. No Node.js comparison or
  product-level performance claim was made.

This is a VJ-only correctness and boundary result, not yet a throughput result.
The next gate is to eliminate remaining direct-call fallback reasons on valid
synchronous graphs, then measure whether the reduced boundary count explains a
material share of request CPU time before touching unrelated optimizations.

## 2026-10-11 reachable-CFG direct-call admission

The native direct-call proof no longer scans every instruction in a function.
It now walks only blocks reachable from the function entry, follows both arms
of reachable conditional branches, rejects reachable suspension/failure
terminators, and recursively authenticates reachable direct-call targets.
Unreachable blocks therefore cannot force a scheduler boundary, while recursive
call graphs, indirect calls, shared locals, and unsupported reachable
operations remain conservative rejections. Ordinary intra-function back edges
are admitted as synchronous loops.

Validation:

- ReleaseFast C++ component build passed after the admission change.
- The maintained HTTP product path served twelve real `/health` requests with
  valid responses.
- Its profile recorded `nativeRuns=30`, `nativeDirectCalls=6`,
  `nativeDirectCompletions=0`, and `nativeDirectFallbacks=6`; the route-layer
  targets remained outside the admitted synchronous subset. This confirms the
  change preserved product behavior but did not yet expand the production
  route set into native direct completion.
- No Node.js comparison or performance claim was made.

The remaining route boundary has a more fundamental cause than the call-frame
allocator. `std.httpRouter.matchExactRoute` is synchronous source code, but its
checked entry still performs a value-semantic aggregate parameter copy before
the route loop. The native baseline cannot safely treat that body as a direct
call leaf while the copy has not been proven immutable. This points to the next
architectural work: typed ownership and borrow specialization at the value
representation boundary, analogous to mature runtimes' reference passing and
specialized field/element operations. Widening the direct-call allow list
without that ownership proof would only hide the same scheduler cost.

## 2026-10-11 aggregate parameter-copy root cause

The route target was traced one level further. `matchExactRoute` is rejected
because its checked entry contains an `ArrayCopy` generated while normalizing a
value-semantic aggregate parameter. The function is synchronous and its route
array is only read, but the current lowering still deep-copies that array before
the loop starts. This is the ownership boundary preventing direct execution;
it is not a missing scheduler special case.

A temporary runtime-only shallow-copy path was evaluated and removed. It did
not improve the real HTTP path because the caller still encountered the copy
boundary before entering the target, and it changed native handoff shapes
without producing a direct completion. The maintained source is back to the
previous behavior after this negative result.

The correct replacement is a compiler-level immutable borrow or move proof for
aggregate parameters: only a function proven not to mutate or retain the
argument may receive its one-word managed handle without deep copying. The
proof must be represented in the call contract and consumed by frame transfer;
it must not be inferred by a runtime-only flag. Until that ownership contract
exists, `nativeDirectCompletions=0` on the maintained HTTP route remains the
authoritative result. No Node.js comparison or performance claim was made.

## 2026-10-11 compiler-side read-only aggregate proof

The first compiler-side form of that proof is now implemented in the checked
CFG lowering. It records non-nullable array and record parameters as aggregate
ownership candidates, recognizes the exact parameter-normalization sequence,
and rewrites the generated `LOAD_LOCAL -> ArrayCopy/RecordCopy -> STORE_LOCAL`
sequence to preserve the parameter slot while eliminating the deep-copy
operation, only when the complete lowered body stays in a read-only,
synchronous subset. Aggregate writes, local stores, closure/global escapes,
indirect calls, host operations that may allocate, and suspension retain the
copy. This makes the decision at the typed lowering boundary instead of
adding a runtime shallow-copy switch.

Validation:

- ReleaseFast C++ component build passed after the compiler change.
- Ordinary source execution of `examples/demos/hello.vj` passed with the C++
  component engine.
- The maintained HTTP product path was rerun after the proof was integrated;
  the detailed boundary and correctness evidence is recorded below.
- No Node.js comparison was run.

The ordinary HTTP contract was then rerun on the maintained component path.
Both source startup and checked-program startup passed the representative
contract for `/health`, routed JSON, valid and invalid JSON bodies, unknown
routes, method errors, and graceful shutdown. A separate 20-request source
run with `VJ_COMPONENT_COST_PROFILE_FILE` recorded:

- `nativeDirectCalls=105`;
- `nativeDirectCompletions=60`;
- `nativeDirectFallbacks=45`;
- `nativeRuns=225`.

The direct handoff target map still included function `30`, which the same
profile identifies as `matchExactRoute`. `nativeDirectHandoffTargets` counts
targets that still returned a handoff, so this is evidence that the route
boundary remains unresolved. The `nativeDirectCompletions=60` result proves
that other synchronous calls completed directly, but it must not be attributed
to `matchExactRoute`.

Archived evidence: `docs/plan/evidence/vj-aggregate-borrow-proof-20261011T153000Z/`.

## 2026-10-11 aggregate borrow and CFG-phi integration

The first borrow rewrite exposed two correctness requirements that are now
addressed. The parameter slot must remain initialized, so the lowering keeps
the original value numbering and rewrites only the aggregate copy operation to
an equivalent `LOAD_LOCAL`; deleting the whole load/copy/store sequence caused
an undefined typed-slot failure. The native admission proof also now accepts
`PHI` because the native emitter resolves PHI inputs at block entry; treating
that opcode as a scheduler boundary was an admission bug, not an ownership
requirement.

Validation after both fixes:

- ReleaseFast C++ build passed.
- The ordinary representative HTTP contract passed for source and checked
  program startup, routed JSON, invalid JSON, route errors, and shutdown.
- A 20-request profiled source run recorded `nativeDirectCalls=109`,
  `nativeDirectCompletions=81`, `nativeDirectFallbacks=28`, and
  `checkedInstructions=6811`.
- The previous profile still had `nativeDirectCompletions=60`,
  `nativeDirectFallbacks=45`, and `checkedInstructions=6938`; these are
  diagnostic cohorts with the same small source workload, not performance
  scores.
- The `matchExactRoute` target (`30`) no longer appears in the direct-handoff
  target map; its aggregate copy and loop PHI no longer force a scheduler
  fallback.
- The remaining handoff targets are `stringifyJsonValue` (`17`), `dispatch`
  (`21`), `split` (`32`), `matchCompiledRoute` (`33`), and
  `routeParameters` (`34`). Their causes are not yet classified as expected
  asynchronous/allocation boundaries versus avoidable boundaries.

This establishes a real boundary reduction while profiling is enabled. It
does not establish Node.js parity or a final request-speed improvement.

The unprofiled follow-up completed with two ordinary source rounds of 100
requests at concurrency 1. It recorded mean throughput `268.53 requests/s`
(round range `261.32–275.75`), mean p50 latency `3.832 ms`, mean p95 latency
`5.234 ms`, mean p99 latency `13.362 ms`, and mean application readiness
`91.913 ms`. These are current VJ-only measurements; they are not compared
with Node.js and do not close the mainstream-language acceptance gate.

The remaining 28 direct-call fallbacks require a fresh profile attribution
before another admission rule is changed.

## 2026-10-11 typed allocation kernel at the direct-call boundary

The remaining direct-call admission was narrowed to a mature-runtime rule: a
managed allocation is not automatically a scheduler boundary when its operation
has a checked bounded demand and the heap can satisfy that demand immediately.
`ComponentJobFrames::complete_allocating_kernel` now executes those typed array
and string kernels while the nested native frame is borrowed. It advances the
child only after publishing the result. If capacity is insufficient, it leaves
the pending effect intact and returns to the normal scheduler, where collection
runs at a quiescent boundary. External effects and asynchronous operations remain
outside this path.

Validation:

- ReleaseFast C++ build passed.
- The ordinary representative HTTP source/program contract passed, including
  valid and invalid JSON, route errors, and shutdown.
- The ordinary VJBlog source lane completed 20 validated requests with the
  benchmark's diagnostic profile enabled. The application record reported
  `nativeDirectCalls=696`, `nativeDirectCompletions=377`,
  `nativeDirectFallbacks=319`, `nativeRuns=1876`, and
  `checkedInstructions=28606`. Handoff targets were attributed to
  `dispatch`, `applyApiPolicies`, `isDirectory`, `uuid`, `requestMetadata`,
  `rateLimitConsume`, `queryDatabase`, `stringifyJsonValue`, `safeRequestId`,
  `getAll`, `parseQuery`, `parseQueryPairs`, and `text`.
- The profile is diagnostic only and excludes performance scoring. It is not a
  Node.js comparison and does not establish the final parity gate.

Archived evidence: `docs/plan/evidence/vj-allocation-kernel-20261011T150500Z/`.

## 2026-10-11 type-identity proof hardening

A review of the direct-CFG ownership prerequisite found three unsound cases in
`same_checked_type`: recursive function/array/task types had no visited-pair
termination, nullable wrappers were not compared, and aggregate equivalence
could fall back to an unqualified display name. The comparison now uses a
visited pair set, compares nullable and non-inferred flags explicitly, and
requires canonical aggregate identity or an authenticated declaration owner.
It no longer treats equal printed names as sufficient evidence.

Validation:

- ReleaseFast C++ build passed after the comparison redesign.
- The ordinary representative HTTP source/program contract passed again.
- Recursive JSON-shaped types remain accepted through the normal VJBlog source
  path, while the direct-CFG proof cannot cross an unverified nominal boundary.

The hardened type comparison was re-run on the same ordinary 20-request
VJBlog source workload. It preserved `nativeDirectCalls=696`,
`nativeDirectCompletions=377`, `nativeDirectFallbacks=319`, and
`nativeRuns=1876`, with all 20 responses validated. The identical diagnostic
counts show that the safety correction did not silently disable the current
fast path. This remains diagnostic evidence rather than a performance result.

Archived evidence: `docs/plan/evidence/vj-type-identity-hardening-20261011T150800Z/`.

The allocation admission was also hardened against malformed future string
plans: its fixed operand span now rejects more than three operands before any
write. ReleaseFast rebuild and the representative HTTP contract passed after
that change.

## 2026-10-11 typed array read support in the native emitter

The native emitter previously admitted nonallocating array reads and lengths in
its eligibility predicate but did not encode those operation-plan kinds. That
mismatch forced a compile-time fallback for otherwise safe typed aggregate
accesses. The emitter now dispatches `ArrayRead` and `ArrayLength` through the
same checked synchronous operation owner used by other noncollecting kernels.

ReleaseFast build, checked-program construction, and the representative
source/program HTTP contract passed. The current VJBlog public-read diagnostic
cohort did not exercise these exact operation kinds often enough to change its
aggregate direct-call counts; this change is therefore recorded as a correctness
of admission boundary, not as a measured throughput improvement.

The post-change diagnostic profile remained `nativeDirectCalls=696`,
`nativeDirectCompletions=377`, `nativeDirectFallbacks=319`, and
`nativeRuns=1876`, with 20 validated responses. This workload does not make
array projection a dominant path, so no throughput claim is attached to the
emitter change.

Archived evidence: `docs/plan/evidence/vj-array-read-emitter-20261011T151000Z/`.

## 2026-10-11 scheduler-shaped direct calls identified as the next architectural root cause

The current direct path still enters a child `ComponentJobFrames` record for every
synchronous managed call. It transfers arguments through the checked frame,
repeatedly polls `advance`, and retires the child through `finish_call`. This is
a scheduler boundary representation being used for an ordinary function call.
The resulting cost is independent of whether the engine is implemented in C++ or
Rust: frame ownership, cursor publication, boundary polling, and result transfer
are paid before the callee's useful work begins.

The replacement decision is recorded in
`docs/design/vj-native-call-boundary-redesign-2026-10-11.md`: compile-time inline
regions for small pure calls, a typed internal native ABI with caller-owned
activation storage for larger synchronous calls, and scheduler frames only for
async, host, indirect, throwing, or unsatisfied allocation boundaries. The five
execution strategies remain coordinated lowering products over this shared
contract; they do not retain separate direct-call schedulers.

No new benchmark or Node.js comparison is claimed from this design record. The
next implementation gate is to add checked effect/allocation/ownership summaries
and replace one proven synchronous call chain with an inline region, then rerun
semantic and lifecycle contracts before expanding the change.

## 2026-10-11 rejected baseline pre-admission inline experiment

A prototype attempted to apply the existing leaf and region inliners before the
first typed CFG admission on the ordinary source path. The representative HTTP
contract alone passed, but the VJBlog migration path failed with
`typed-slot CFG terminator value has an invalid type`. The prototype was
removed and the normal baseline path was rebuilt. This is a measurement and
proof boundary finding: raw lowered tables are not sufficient evidence for a
baseline rewrite. Future inlining must either happen after complete typed
admission or introduce a new proof-preserving pre-admission transform.

The failed command and diagnostic record are archived under
`docs/plan/evidence/vj-baseline-inline-admission-20261011T160000Z/`. No
performance improvement is claimed.

## 2026-10-11 pure scalar leaf direct-call prototype

The first runtime call class from the redesign is now implemented in
`ComponentJobFrames`: a synchronous one-block leaf containing only scalar
parameters, constants, and integer/boolean arithmetic can execute in the
caller's native frame. It publishes the checked result directly and consumes a
bounded native budget. It does not create a child `ComponentJobFrames` record.
Any string, aggregate, host, allocation, branch, nested call, unsupported
floating-point operation, or insufficient budget returns to the existing
checked child-frame path.

Validation:

- ReleaseFast C++ build passed after the implementation.
- The representative source/program HTTP contract passed, including valid and
  invalid JSON, route errors, and shutdown.
- A standalone parser fixture was not accepted as a product execution
  workload, so it is not counted as acceptance evidence.
- No throughput or Node.js comparison is claimed. The next diagnostic step is
  to expose the call-class counts and confirm that representative product
  traffic exercises this new class before broadening it.

## 2026-10-11 scalar leaf coverage result

The call-class profile is now explicit rather than inferred from the generic
direct completion counter. The ordinary VJ Blog source workload completed 20
validated requests with `nativeDirectCalls=696`,
`nativeDirectCompletions=377`, `nativeDirectFallbacks=319`, and
`nativeScalarLeafCompletions=0`. The migration record had no native execution;
the API record had `nativeRuns=1876` and `checkedInstructions=28606`.

This confirms that the scalar leaf prototype is not the explanation for the
steady-state gap: representative traffic does not reach it. The remaining
calls are string, aggregate, host, database, and route-composition functions;
the next implementation must use a typed native region or caller-owned native
frame that can preserve those values and effects without manufacturing a
scheduler child job. This profile is diagnostic evidence only and contains no
Node.js comparison.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261011T163000Z/`.

## 2026-10-11 caller-owned linear native frame prototype

The next call class is now implemented after complete typed admission. A
single-block synchronous function with no shared locals, nested call, branch,
allocation, or external effect executes in a temporary activation owned by the
current `ComponentJobFrames` storage. Arguments are transferred through the
authenticated call-site map; nonallocating typed operation plans run against
the callee activation; the result is published directly to the caller. No
`Incoming` edge, scheduler phase, execution cursor, or Task is created for
this class. Unsupported or failed cases fall back to the existing managed-call
boundary.

The ReleaseFast build and representative HTTP source/program contract passed.
The ordinary VJ Blog source workload then completed 20 validated responses.
Its API profile reported `nativeLinearFrameCompletions=96`,
`nativeScalarLeafCompletions=0`, `nativeDirectCompletions=205`, and
`nativeDirectFallbacks=489` from `nativeDirectCalls=694`. The run validated
all 20 response bodies and headers, with `equivalenceValidated=true`.

These counts prove that the new call class is exercised by real product
traffic, but they do not prove a speedup. The fallback count increased because
the prototype deliberately attempts only the narrow linear proof; the next
step is to classify those fallbacks and extend the same caller-owned contract
to typed regions with branches and bounded allocation. Evidence:
`docs/plan/evidence/vj-native-call-class-profile-20261011T164500Z/`.

## 2026-10-11 recursive caller-owned native calls

The linear native frame path now recursively executes eligible nested
`CALL_DIRECT` bodies in caller-owned typed activations. This applies the mature
language principle that ordinary synchronous calls use a typed internal calling
convention, while the scheduler remains an asynchronous and effect boundary.
A depth limit of 32 is enforced before expansion; recursive or deeper call
cycles fall back to the managed boundary because post-return budget charging
cannot protect an unbounded expansion.

The ReleaseFast build and representative HTTP source/program contract passed.
The same VJ Blog source workload completed 20 validated responses after this
change. Compared with the immediately preceding profile, `CALL_DIRECT` native
handoffs fell from 489 to 433, while `nativeLinearFrameCompletions` rose from
96 to 152. The run reported `nativeDirectCalls=694`,
`nativeDirectCompletions=261`, `nativeDirectFallbacks=433`,
`nativeRuns=1836`, and `checkedInstructions=28454`; all 20 response bodies and
headers were validated and `equivalenceValidated=true`.

This is evidence that nested synchronous calls are leaving the scheduler path
for real product traffic. It is not a throughput or startup claim: the profile
uses one diagnostic cohort and has no equal Node.js pair. The next design step
is to classify the remaining 433 fallback sites and add only typed branch and
bounded-allocation regions that preserve the same ownership, effect, and failure
proofs.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261011T173000Z/`.

## 2026-10-11 branch and bounded-string regions

The caller-owned native executor now walks admitted CFG branches, applies
authenticated PHI transfers at successor entry, and executes baseline-safe
bounded string allocation in the current activation. Allocation remains
subject to the existing heap-capacity contract; a capacity handoff or an
unsupported operation returns to the managed boundary. Loop execution charges
each step against the native budget and has a hard safety ceiling.

ReleaseFast build and the representative HTTP contract passed. On the same
20-request VJ Blog source workload, all 20 response bodies and headers were
validated and `equivalenceValidated=true`. The profile changed from the
previous recursive profile as follows: `nativeDirectCalls=649`,
`nativeDirectCompletions=332`, `nativeDirectFallbacks=317`, and
`nativeLinearFrameCompletions=268`; `nativeLinearRejects` contained only 109
unsupported-region rejections. The run recorded 170 ms process CPU time and
74.98 requests/s for this single diagnostic cohort.

The lower fallback count is evidence that typed branches and bounded string
operations are now using the native activation. It is not a Node.js parity
claim: this is not a paired Node run and the workload is intentionally a
diagnostic cohort. The remaining 317 fallbacks must be classified before any
broader optimization or completion claim.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261011T210000Z/`.

## 2026-10-11 native-region budget transaction hardening

The branch-capable executor now treats native budget as a local transaction.
Each instruction and terminator consumes local budget, nested native calls use
that same local budget, and the outer scheduler quantum is updated only after
the entire region succeeds. A failed proof or capacity handoff therefore
cannot underflow or partially consume the caller's scheduler budget.

ReleaseFast build and the representative HTTP contract passed after this
hardening. The follow-up 20-request VJ Blog source run again validated all 20
response bodies and headers with `equivalenceValidated=true`, and retained
`nativeDirectFallbacks=317` and `nativeLinearFrameCompletions=268`. The run
reported 100 ms process CPU time and 186.03 requests/s for this diagnostic
cohort. These are same-lane measurements only and do not establish Node.js
parity.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261011T220000Z/`.

## 2026-10-11 synchronous inline-host regions

The native-region proof now admits host operations that have an established
inline-host contract. These operations execute synchronously against the
caller-owned activation; unsupported or failed inline results still fall back
to the managed boundary. This prevents a synchronous intrinsic from forcing
the entire enclosing function through a scheduler child frame.

ReleaseFast build and the representative HTTP contract passed. The follow-up
20-request VJ Blog source run validated all response bodies and headers with
`equivalenceValidated=true`. Its profile reported `nativeDirectCalls=634`,
`nativeDirectCompletions=454`, `nativeDirectFallbacks=180`, and
`nativeLinearFrameCompletions=313`; the profile retained only four child-frame
allocation failures plus unsupported-region rejections. This is a real
product-path change in call classification, not a Node.js performance claim.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261011T230000Z/`.

## 2026-10-12 direct-call admission evidence

The native direct-call admission path now records one rejection reason per
top-level admission attempt. Nested proof failures no longer inflate the
histogram through repeated propagation. The reason data is diagnostic only and
does not alter execution or fallback behavior.

The representative HTTP source/program contract passed after a ReleaseFast
build. Its source lane recorded four direct calls and four managed fallbacks,
with no direct-admission rejection. This fixture therefore points away from
the admission predicate as the immediate cause of those fallbacks; the next
instrumentation target is the caller-owned activation handoff inside
`run_native_direct_call`, where a proven call can still decline native
execution before a linear-region completion is recorded.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261012T023000Z/`.

## 2026-10-12 representation-safe scalar ABI admission

The direct-call diagnostic identified a concrete boundary defect. The scalar
leaf path admitted a scalar-result function before proving that every argument
was a one-word scalar representation. A string argument therefore entered the
scalar reader, failed, and returned to the managed boundary before the typed
linear region could run.

The admission rule now checks each call argument against the caller's admitted
shape layout before selecting the scalar ABI. Non-scalar arguments skip the
scalar path and continue to the typed linear region. This follows the mature
runtime rule that an internal ABI is selected from an exact representation
proof, not from the callee's result type alone.

After the ReleaseFast rebuild, the representative HTTP source lane passed all
JSON, error, header, and shutdown checks. Its four direct calls changed from
four scalar-path failures and four managed fallbacks to four linear-region
completions, with zero direct fallbacks. This is a verified root-cause fix for
that call class; it is not a product-wide throughput or Node.js parity claim.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261012T040000Z/`.

The scalar admission fix was then tightened to authenticate the exact checked
`DirectSite` and honor its formal-to-caller argument mapping. This prevents a
reordered call site from being evaluated with swapped arguments. The same
representative contract remained green, with four linear completions and zero
direct fallbacks after the mapping change.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261012T050000Z/`.

## 2026-10-12 typed global loads in linear regions

The native-region proof and executor now admit synchronous `LOAD_GLOBAL` only
when a module owner is bound. The linear region reads the global through the
module state owner; writes and effectful global operations remain outside this
path. Scalar-leaf execution still rejects global loads and falls through to the
typed linear path. This follows the mature-language separation between a
caller-owned internal activation and an explicitly owned module environment: a
proved read can stay inside the typed call, while an unproved or effectful
operation retains the managed boundary.

The ReleaseFast build and representative HTTP contract passed. The 20-request
VJ Blog source run validated all 20 response bodies and headers with
`equivalenceValidated=true`. Compared with the previous diagnostic cohort,
`nativeDirectCompletions` increased from 478 to 523, `nativeDirectFallbacks`
decreased from 156 to 111, and the `LOAD_GLOBAL` eligibility rejection bucket
disappeared. Remaining direct rejection counts were 107 eligibility/target
rejections and four child-frame entry failures; aggregate record/array
operations remain the next typed representation boundary. The run measured
46.25 ms to readiness, 203.65 requests/s, 5 ms CPU per validated response,
and p95 latency 17.25 ms in this single source-lane cohort. These values are
diagnostic only and do not establish Node.js parity.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261012T110000Z/`.

## 2026-10-12 typed aggregate copies in linear regions

The remaining aggregate admission bucket was traced to `RecordCopy` and
`ArrayCopy`, not to general record or array computation. These operations do
not allocate: they copy an already checked value between exact frame slots.
The previous plan classified them as boundary work, while the aggregate
executor intentionally rejected them because copying belongs to the canonical
frame transfer owner. That combination forced a managed `CALL_DIRECT` boundary.

The design now treats aggregate copies as caller-owned typed transfers. Their
operation plans are nonallocating, and `ComponentJobOperations` dispatches an
exact one-source copy through `ComponentValueAccess::copy`, retaining shape,
initialization, reference, and frame-owner checks. The fast path also
authenticates the exact checked operation object before dispatch. No heap
allocation or generic aggregate conversion is introduced.

ReleaseFast build and the representative HTTP contract passed. The 20-request
VJ Blog source run validated every response body and header with
`equivalenceValidated=true`. Compared with the preceding cohort,
`nativeDirectCompletions` increased from 523 to 581, `nativeDirectFallbacks`
decreased from 111 to 38, and aggregate opcode rejection counts fell from
77 to zero. Remaining direct rejections were 30 asynchronous or otherwise
non-inline targets and eight managed child-frame entry failures. The cohort
measured 44.69 ms to readiness, 204.88 requests/s, 5 ms CPU per validated
response, and 16.61 ms p95 latency. These are source-lane diagnostic results,
not Node.js parity evidence.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261012T120000Z/`.

## 2026-10-12 native handoff capacity admission

The remaining eight direct-call entry failures were traced to storage ownership,
not to a bad call signature. The native caller holds a borrowed word segment;
the old fallback attempted to create a managed child frame after that borrow
had begun. `ComponentJobStorage` correctly rejected metadata growth and the
failure was only discovered inside `enter_call_impl`.

The fallback now preflights the target frame against the segment already
reserved for nested native calls. A frame that fits still uses the synchronous
managed child path in the same native turn. A frame that cannot fit hands off
before child creation, leaving scheduler ownership and the borrowed activation
separate. This follows mature tiering and ownership rules: a tier may decline
without mutating the lower-tier frame, and storage growth occurs only at an
owned scheduler boundary.

The ReleaseFast build and representative HTTP contract passed. The 20-request
VJ Blog source run validated all response bodies and headers with
`equivalenceValidated=true`. It retained 581 native direct completions and 38
fallbacks, while the direct rejection histogram changed from eight `enter_call`
failures to eight explicit linear/capacity handoffs. Readiness was 44.65 ms,
throughput 215.20 requests/s, CPU 4.5 ms per validated response, and p95
latency 15.72 ms in this source-lane cohort. These are diagnostic results, not
Node.js parity evidence.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261012T160000Z/`.

## 2026-10-12 native handoff admission hardening

The capacity preflight was tightened to include both available word space and
reserved record metadata capacity. This matches `ComponentJobStorage::push`
under a borrowed segment: neither segment allocation nor record-vector growth
may occur inside the native activation.

A fresh ReleaseFast build, VJBlog source run, and representative HTTP contract
all passed. The run retained 581 direct completions and 38 fallbacks, with the
eight capacity cases classified as explicit reason-5 handoffs and no recorded
child-entry failure. All 20 response bodies and headers remained valid.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261012T170000Z/`.

## 2026-10-12 segmented native stack reservation

The last capacity handoffs were caused by a segmented-storage design flaw. The
old nested reservation put all remaining words into one spare segment. Once the
active native stack moved into that segment, a later child could not obtain a
third segment while the caller words were borrowed, even when the global word
limit still had capacity.

Nested reservation now accepts the maximum direct target frame size visible in
the current checked body and allocates bounded spare segments as needed. It
keeps record metadata reserved before the borrow and never grows storage from
inside the native activation.

Two identical 20-request VJBlog source cohorts and the representative HTTP
contract passed. Direct completions were 574/634, with 60 explicit fallbacks;
the previous target-specific capacity handoffs for functions 360 and 393 no
longer appeared. The cohorts measured 48.83 ms / 47.78 ms readiness,
2702.99 / 2636.81 requests/s, 0.5 ms CPU per validated response, and p95
latency 0.525 / 0.570 ms. All 20 bodies and headers were validated in both
cohorts. This is a reproducible same-lane improvement, but it is not a Node.js
comparison or a product parity claim.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261012T190000Z/`
and `docs/plan/evidence/vj-native-call-class-profile-20261012T193000Z/`.

## 2026-10-12 frozen call transfer and eligibility certificate cache

The native direct-call path had two different kinds of repeated work. Argument
transfer was re-entering the general staging protocol even though the checked
call site already fixes the formal map and the callee frame is freshly empty.
More significantly, every `CALL_DIRECT` rebuilt the native eligibility proof:
it allocated a per-call state vector and revisited the target's blocks and
transitive direct-call graph. That is a runtime design error. Mature runtimes
make representation and call-graph decisions at admission or tier promotion,
then execute a compact call-site certificate.

The replacement path now copies admitted parameter ranges directly into the
fresh callee frame while retaining owner, shape, initialization, and shared-cell
checks. The job owner also caches the eligibility result once per target after
pre-start module and host bindings are fixed. Subsequent direct calls perform a
bounded byte lookup instead of a graph traversal and allocator activity. The
managed fallback remains unchanged for targets whose certificate rejects
asynchronous, effectful, or unsupported execution.

ReleaseFast build and the representative HTTP contract passed. A three-round,
20-request VJ Blog source cohort validated every response body and header:
`equivalenceValidated=true` for all rounds. The call distribution was stable at
634 native direct calls, 574 completions, 60 fallbacks, and 406 linear-frame
completions per round. The dispatch diagnostic phase measured 3.62--3.81 ms
per API process in the three profiled rounds, compared with 4.09 ms in the
immediately preceding cohort. Throughput was 2749.74--3264.40 requests/s,
p95 latency 0.448--0.547 ms, and CPU 0.5 ms per validated response. These are
same-lane diagnostic results; no Node.js ratio or product parity claim is made.

Evidence: `docs/plan/evidence/vj-native-call-class-profile-20261012T230000Z/`
(and the single-run transfer/cache comparison at
`docs/plan/evidence/vj-native-call-class-profile-20261012T220000Z/`).
## 2026-10-12 reusable native activation boundary

The baseline native call path now has a reusable activation segment indexed by
nested native depth. Certificate-admitted synchronous calls copy arguments into
that segment and execute without publishing a scheduler-visible child frame or
calling `ComponentJobStorage::push`/`pop`. The managed path remains the fallback
for unsupported control flow and effects.

The activation is intentionally outside the collector root map. Therefore the
native path rejects allocating helpers before they execute; allocation resumes
through the managed frame path, where roots and cancellation are visible to the
scheduler. This is a correctness invariant, not a benchmark shortcut.

Build and semantic evidence:

- ReleaseFast C++ component build passed with the guarded repository build.
- The representative HTTP contract passed for source/program JSON, invalid
  input, route errors, response headers, response bodies, and shutdown.
- Three source-cold rounds used 20 validated requests per round. All rounds
  validated 20/20 bodies and headers and reported semantic equivalence.
- Readiness was 41.72--54.01 ms, throughput 2990.62--3189.77 requests/s, p95
  latency 0.499--0.581 ms, and CPU 0.5 ms per validated response.
- Native dispatch profiles recorded 1217 native runs, 649 direct calls, 589
  direct completions, 60 managed fallbacks, and 436 reusable linear activation
  completions per API round. Dispatch CPU was 3.65--4.04 ms.

This is an implementation and same-lane evidence result. It is not a Node.js
ratio or product-level completion claim. The remaining architectural work is to
publish the activation certificate and body entry once, then remove the generic
direct-call path after Express and VJ Blog have migrated to the same contract.

## 2026-10-12 publication-time native activation certificate

`CheckedComponentProgram::DirectSite` now records the immutable structural
certificate for reusable synchronous activation: synchronous target, nonempty
body, no shared locals, matching operation-plan width, and bounded formal
mapping. `run_native_linear_body_call` consumes this certificate instead of
rechecking those facts on every direct call. Dynamic instruction budget,
operation results, and managed fallback remain runtime decisions.

The ReleaseFast build, representative HTTP contract, and three source-cold
rounds passed after the certificate change. Each round validated 20/20 response
bodies and headers. Readiness was 48.81--50.15 ms, throughput
2961.17--3397.68 requests/s, and p95 latency 0.469--0.510 ms. Native profiles
recorded 1217 native runs, 649 direct calls, 589 direct completions, 60 managed
fallbacks, and 436 reusable activation completions per round; dispatch CPU was
3.68--3.74 ms. CPU samples remain coarse at this request count and are retained
as observed rather than interpolated.

These results remain same-lane diagnostic evidence. Node.js ratios, artifact
startup, and the complete five-tier product gate remain unknown.

## 2026-10-12 immutable parameter-move certificate

Each eligible direct site now publishes source value, destination value, word
offsets, and aggregate width once. The reusable activation copies these fixed
ranges directly and retains only initialization and shared-cell checks. The
certificate is derived from the frozen caller and callee layouts, so no
runtime shape lookup or generic transfer construction is needed.

The ReleaseFast build and representative HTTP semantic contract passed. Three
source-cold rounds validated 20/20 response bodies and headers. Readiness was
44.77--52.34 ms, throughput 2830.51--2846.79 requests/s, p95 latency
0.512--0.556 ms, and dispatch CPU 3.76--4.17 ms. Native counts stayed at 1217
runs, 649 direct calls, 589 direct completions, 60 managed fallbacks, and 436
activation completions per round.

The move certificate is therefore a verified architectural simplification but
has not shown a material performance improvement at this request count. The
next decision must come from a larger stable sample or a deeper profile of the
activation interpreter; this result is not a Node.js parity claim.

## 2026-10-12 published block-index lookup

The native activation interpreter no longer scans every target block to resolve
an admitted block ID. It now uses the publication-time `FunctionLayout`
`block_indices` table, with bounds checks for malformed artifacts. This changes
branch target lookup from linear search over blocks to direct indexed lookup.

The build and HTTP semantic contract passed. Three source-cold rounds again
validated all 20 response bodies and headers per round. Readiness was
45.08--50.45 ms, throughput 2604.04--3067.09 requests/s, p95 latency
0.434--0.980 ms, and dispatch CPU 3.62--4.09 ms. Native counts remained
1217/649/436 for runs/direct calls/linear completions. The sample is noisy and
does not establish a statistically material end-to-end gain; the algorithmic
improvement is nevertheless now part of the published execution path.


## 2026-10-12 admitted typed-slot access

The reusable activation path now uses admitted `ValueRange` access for scalar
reads, scalar writes, and local copies. These operations retain initialization,
shared-cell, shape-width, and boolean-payload checks, while avoiding repeated
general range discovery and recursive publication logic. The checked path and
managed fallback remain unchanged.

The ReleaseFast build and HTTP semantic contract passed. Three source-cold
rounds validated 20/20 bodies and headers. Readiness was 44.52--51.23 ms,
throughput 2810.81--3296.52 requests/s, p95 latency 0.470--0.618 ms, and
dispatch CPU 3.65--4.01 ms. Native execution counts stayed unchanged at 1217
runs, 649 direct calls, and 436 linear activation completions per round.

This preserves the intended typed-slot design but does not yet show a stable
end-to-end gain. The remaining cost is likely in aggregate publication and the
per-instruction native interpreter loop; larger repeated samples are required
before selecting the next optimization.

## 2026-10-12 admitted aggregate-copy path

The native linear interpreter now handles a certified single-source `RecordCopy`
or `ArrayCopy` through the admitted typed-slot copy operation. The operation plan
already freezes the destination and source shapes; the runtime still checks
initialisation, shared-cell ownership, shape identity, and word width before
copying. Other aggregate operations retain the managed operation owner and its
allocation boundary.

The guarded `ReleaseFast` build and the ordinary `vjblog` API artifact rebuild
passed. The representative HTTP contract passed for source/program JSON, invalid
input, route errors, and graceful shutdown. Three source-cold rounds used the
ordinary `vj run vjblog/api.vj` path, 20 validated responses per round, and no
Node comparison. Readiness was 51.311583, 41.611875, and 46.963333 ms; throughput
was 2836.1087, 3238.8884, and 3056.0988 responses/s; p95 latency was 0.532542,
0.576084, and 0.518041 ms. Every round validated 20 response bodies and 20
response header sets. The evidence is
`docs/plan/evidence/vj-native-call-class-profile-20261012Taggregate-copy/`.

This change does not establish a stable end-to-end improvement: the measured
spread overlaps the preceding activation and typed-slot rounds, and the profile
still attributes the dominant native work to dispatch rather than aggregate
helpers. The result rejects aggregate-copy publication as the dominant
`CALL_DIRECT` root cause for this workload. The next root-cause target is the
per-instruction native interpreter/dispatch loop and its repeated boundary
classification; keep the allocation and GC-root safety rejection unchanged.

## 2026-10-12 publication-time native dispatch classes

The checked program now publishes an immutable `NativeInstruction` class for
each instruction in the native synchronous tier. The class distinguishes direct
calls, local loads/stores, scalar and float operations, aggregate copies,
nonallocating operation plans, inline-safe strings, and scheduler boundaries.
The runtime authenticates the class vector against the checked function layout
and falls back on invalid or allocating classes. Admitted scalar and copy
accessors also accept the publication-time binding index, removing repeated
binding-index lookup from the native path while retaining shared-cell checks.

The guarded `ReleaseFast` build, API artifact rebuild, and representative HTTP
contract all passed. Three source-cold rounds used ordinary `vj run
vjblog/api.vj`, 20 validated responses per round, and no Node comparison.
Readiness was 51.044875, 41.784167, and 46.086500 ms; throughput was
2746.4982, 3088.9624, and 3256.5334 responses/s; p95 latency was 0.570375,
0.575458, and 0.537666 ms. All 60 responses passed body and header validation.
The evidence is
`docs/plan/evidence/vj-native-call-class-profile-20261012Tslot-bindings/`.

This is a structural VM change, but it does not yet prove a stable end-to-end
speedup: native dispatch CPU was 3.817034, 3.594162, and 3.691259 ms, within
the preceding measurement spread. Therefore the repeated plan classification
was not the sole dominant cost. The remaining root-cause candidate is the
per-instruction typed access and control-flow loop itself, including repeated
initialisation/ownership checks and managed fallback admission. The next change
must measure and reduce that loop as one design, rather than add another
individual opcode shortcut.

## 2026-10-12 frozen native slots and call attribution

The native instruction descriptors now carry frozen operand slots: value id,
shape, word offset, word width, shared binding index, and scalar/Boolean kind.
Native scalar reads/writes and local or aggregate copies consume these
 descriptors directly. The runtime still verifies initialisation, shared-cell
 ownership, shape identity, and Boolean payloads. Scalar and float arithmetic
now dispatch on the frozen binary class rather than re-decoding the raw opcode.

The guarded `ReleaseFast` build, API rebuild, and representative HTTP contract
passed. Three source-cold rounds used ordinary `vj run vjblog/api.vj`, 20
validated responses per round, and no Node comparison. Readiness was 50.726625,
46.160542, and 48.147542 ms; throughput was 2660.2969, 2940.9421, and
3183.3827 responses/s; p95 latency was 0.622666, 0.539833, and 0.538750 ms.
All responses passed body and header validation. Evidence:
`docs/plan/evidence/vj-native-call-class-profile-20261012Tbinary-dispatch/`.

Diagnostic phase attribution was enabled separately for this run. Native
`CALL_DIRECT` preparation and body execution consumed 0.415058, 0.421631, and
0.404282 ms of thread CPU across each 20-request round, while total native
dispatch consumed 3.440322, 3.464864, and 3.334055 ms. This rules out activation
setup as the dominant cost for this workload. The frozen-slot and binary
specialisation changes also did not produce a stable end-to-end gain, so this
line is no longer the primary optimisation target.

The next root-cause investigation returns to startup and the full dispatch
owner: identify which compiler/checked-program publication phases dominate
source-cold startup, then remove unnecessary whole-program work using a mature
package boundary. The five-tier goal remains unchanged; no Node comparison is
published from these diagnostic lanes.

## 2026-10-12 source-cold startup ownership trace

An instrumented source-cold run was used to separate compiler admission from
runtime execution. This is diagnostic evidence only and is excluded from
performance scoring. The ordinary `vj run vjblog/api.vj` path reached the
listener at 39.195 ms and completed startup at 52.846 ms. Source parsing took
0.368 ms, package discovery 6.934 ms, dependency admission 10.547 ms, semantic
analysis 0.545 ms, deferred body materialization 3.539 ms, checked-program
lowering 7.129 ms, checked-program admission 5.418 ms, and component-session
admission 1.708 ms. Native tier publication continued after the listener was
ready and ended at 47.968 ms; the remaining startup tail was execution and
shutdown coordination, not `CALL_DIRECT` preparation.

This trace changes the design decision. The principal structural problem is not
the implementation language or one opcode handler. VJ still constructs and
publishes a complete executable graph at every source launch, then performs
runtime tier publication around that graph. Mature runtimes keep a stable,
authenticated package/code boundary and make calls cheap inside that boundary:
Go reuses growable per-goroutine stacks instead of allocating a scheduler frame
for each ordinary call ([runtime stack design](https://go.dev/src/runtime/stack.go));
V8 uses a small CFG-based tier before expensive optimization
([Maglev](https://v8.dev/blog/maglev)); JVMs use stable call-site metadata and
inline monomorphic calls rather than repeatedly re-resolving a call target.

The replacement design is therefore a **published direct-call ABI**: package
publication must freeze function identity, frame layout, operand locations, and
call targets once; ordinary synchronous calls must execute in the caller's
activation or a reusable contiguous call segment; scheduler frames are created
only at async/effect boundaries. The compiler must emit one authenticated
source/package image for this ABI, and the runtime must not reclassify or
re-admit the same call on every request. This is the next architecture task;
further per-opcode `CALL_DIRECT` patches are suspended until the ABI owner is
implemented and measured.

The native inline-string path also now checks that its operation owner exists
before dispatch and falls back safely when it does not. The guarded build passed
after this correctness fix.

## 2026-10-12 feedback-driven tier publication

The product path no longer prepares the optimized tier or all trace plans from
the HTTP request submission path. Native baseline publication is now triggered
after the first validated response, and subsequent native/trace selection is
triggered by the per-function hot threshold. Ordinary source startup therefore
starts on the typed-slot correctness tier; tier artifacts are published only
when feedback justifies them. AOT packages retain explicit optimized-tier
materialization because that mode declares whole-program code publication.

The guarded `ReleaseFast` build, API artifact rebuild, and representative HTTP
contract passed. Three source-cold rounds used ordinary `vj run vjblog/api.vj`,
20 validated responses per round, and no Node comparison. Readiness was
53.080542, 49.489916, and 48.007917 ms; throughput was 2109.9366, 2851.7957,
and 2845.338 responses/s; p95 latency was 0.804292, 0.674125, and 0.639625 ms.
All 60 responses passed body and header validation. Evidence:
`docs/plan/evidence/vj-source-tier-lazy-20261012T3/`.

A separate diagnostic run confirmed that the tier remains usable after the
first response: the first diagnostic generation had zero native runs, while the
steady generation recorded 1,217 native runs, 589 direct completions, and 436
linear-frame completions. This is a tiering-behavior check, not a Node parity
claim. The change removes an eager whole-program tier action from the request
critical path; its end-to-end benefit remains unproven until the full
source-cold and artifact acceptance matrix is rerun.

## 2026-10-12 asynchronous baseline publication

The first feedback-driven change still performed baseline compilation on the
owner thread after the first response. That remained part of the event-loop
turn and could extend first-response completion. Baseline publication now uses
an owned asynchronous task over the immutable checked program and installs the
result with an atomic shared-pointer publication. The interpreter remains the
fallback while the task is pending or fails. Native and trace tiers are
selected only after the artifact is actually published; optimized whole-program
publication remains restricted to declared AOT package mode.

The guarded `ReleaseFast` build, API artifact rebuild, and representative HTTP
contract passed. A diagnostic source run showed the first generation remained
on the typed-slot tier; a later generation recorded 1,217 native runs, 589
direct completions, and 436 linear-frame completions. Evidence:
`docs/plan/evidence/vj-source-tier-async-20261012Tprofile/`. This confirms the
new asynchronous boundary preserves tier functionality, but it is not yet a
Node comparison or proof that source-cold startup meets the final threshold.

## 2026-10-12 artifact baseline admission

Artifact admission was still selecting `PublicationTier::Optimized`, causing
every normal `.vjp` start to repeat forwarding, leaf, and region rewrites and
their rechecks. The normal artifact loader now publishes the authenticated
baseline tables directly. Optimized rewrites remain an explicit later tier and
are no longer part of normal artifact startup.

The guarded `ReleaseFast` build, API artifact rebuild, and representative HTTP
contract passed. A one-round checked-program artifact diagnostic reached the
listener in 15.059 ms and application readiness in 27.700042 ms. Artifact load
fell from 24.115 ms to 5.623 ms in the paired diagnostic generation; the
previous 18 ms rewrite/recheck sequence disappeared. The remaining component
session admission was 7.516 ms, including approximately 0.674 ms of function
layout freezing and 0.341 ms of operation-plan construction. Evidence:
`docs/plan/evidence/vj-artifact-admission-baseline-20261012T1/`.

This is a verified root-level improvement for the artifact-start path, not a
Node-relative acceptance result. The next image-owner task is to serialize the
derived runtime baseline metadata so even the remaining freeze/admission work
does not rebuild value layouts, frame layouts, call sites, and operation plans
for every process.

Three additional artifact-start rounds with 20 validated responses each reached
readiness in 29.663250, 25.184417, and 23.727542 ms; throughput was 2793.4912,
3066.7791, and 3112.7799 responses/s; p95 latency was 0.626667, 0.521625, and
0.780917 ms. All 60 responses passed body and header validation. These remain
same-lane diagnostics and do not establish the Node.js ratio gate.

## 2026-10-12 ordinary run no longer enters AOT admission

The normal artifact and source-product entry points were passing `aot_package =
true` into the C++ product runner. That flag is reserved for an explicitly
published AOT package, but ordinary `vj run` was therefore constructing the
runtime AOT admission path on every launch. This was another product-level
boundary error, not a language or allocator limitation.

The ordinary entry points now pass `false`; only an explicit AOT owner may
request optimized whole-program publication. The guarded `ReleaseFast` build,
API artifact rebuild, representative HTTP contract, and VJBlog artifact
startup contract passed. A traced artifact launch recorded `artifact.load` at
5.701 ms and `cpp.component-session-admission` at 1.531 ms, with no
`cpp.component-runtime.aot` phase. Evidence:
`docs/plan/evidence/vj-ordinary-no-aot-20261012T1/`.

This removes an unconditional optional tier from the ordinary startup path.
It is a same-lane root-cause result, not a Node.js comparison. The remaining
startup owner is the baseline runtime/session metadata that is still rebuilt
from the checked package; the next change must serialize and hydrate that
metadata at the package boundary.

## 2026-10-12 value-layout hydration at the package boundary

The checked artifact now carries a versioned `VLY1` baseline representation
section. It contains only canonical value-layout data; the decoded checked type
graph remains the authority for identities and edges. Artifact publication
builds and authenticates this section, and artifact loading validates it before
`CheckedComponentProgram` binds the runtime owner. Source launches continue to
derive the same layouts from the checked graph, while normal artifacts hydrate
them without repeating the layout traversal.

The guarded `ReleaseFast` build, API artifact rebuild, VJBlog artifact startup
contract, and representative HTTP contract passed. The artifact trace recorded
`cpp.freeze.value-layouts` at 0.038 ms and contained no AOT phase. Evidence:
`docs/plan/evidence/vj-artifact-layout-hydration-20261012T1/`.

This is the first runtime baseline metadata moved into the authenticated
package contract. It removes one repeated admission computation while
preserving the source/artifact convergence and validation boundary. Frame
layouts, call targets, operation plans, and call-site plans remain to be moved
into the same package-owned baseline section; no Node.js comparison is claimed.

## 2026-10-12 frame baseline hydration

The authenticated baseline section now also carries `FRM1` frame metadata:
canonical value words and shared-local flags for every admitted function. The
source owner derives this metadata once during package publication. Artifact
loading validates the function count, word bounds, and shared-local bounds,
then the component owner uses the published frame baseline instead of
reclassifying closure captures and rebuilding the function word vectors.

The guarded `ReleaseFast` build, API artifact rebuild, VJBlog artifact startup
contract, and representative HTTP contract passed. The artifact trace recorded
`cpp.freeze.value-layouts` at 0.026 ms and
`cpp.freeze.shared-local-classification` at 0.008 ms. Evidence:
`docs/plan/evidence/vj-artifact-frame-hydration-20261012T2/`. The first
hydration attempt exposed an incorrect fixed-size decoder guard; it was fixed
before this accepted rerun, and the failed acquisition remains separate from
the passing evidence.

The remaining function-freeze cost is now primarily call-target construction,
operation-plan construction, and call-site binding. Those structures are the
next metadata owners to move into the authenticated baseline package.

## 2026-10-12 single-pass call-site publication

The component freeze previously scanned every admitted instruction in separate
closure-site, direct-site, and indirect-site passes. These are one mutually
exclusive instruction classification problem, so the implementation now uses
one pass and publishes a single `cpp.freeze.call-sites` diagnostic phase. The
individual validation and ownership checks are unchanged; only the traversal
boundary was unified.

The guarded `ReleaseFast` build, API artifact rebuild, VJBlog artifact startup
contract, and representative HTTP contract passed. Three traced artifact
starts measured call-site construction at 0.278, 0.281, and 0.317 ms. The
previous three phase sum in the comparable artifact trace was approximately
0.320 ms. Evidence:
`docs/plan/evidence/vj-call-site-single-pass-20261012T2-round1/`,
`docs/plan/evidence/vj-call-site-single-pass-20261012T2-round2/`, and
`docs/plan/evidence/vj-call-site-single-pass-20261012T2-round3/`.

This is a small measured reduction and an architectural simplification, not a
claim of Node.js parity. Operation-plan construction remains the largest
freeze subphase and is still intentionally unchanged after its earlier
serialization experiment showed no net gain.

## 2026-10-12 execution-image root cause decision

The remaining startup cost is architectural. The pre-v6 VJCP artifact was an
authenticated checked-program transport, not an execution-ready package. The
new v6 section is only the first executable-metadata slice and does not yet
change the product owner.
Startup still decodes the checked tables and calls `CheckedComponentProgram::freeze`
to reconstruct function frames, operation plans, native instruction classes,
and call-site indexes. The latest three artifact traces measured artifact load
at 5.866--5.887 ms and component-session admission at 1.543--1.790 ms. These
figures are same-lane evidence; they do not establish a Node.js ratio.

The replacement boundary is therefore a complete immutable execution image.
The build step will publish checked semantic data together with the runtime
metadata required by the typed-slot tier: frame layouts, operation plans,
native instruction classifications, call-site indexes, and validated tier
compatibility data. Ordinary artifact startup will authenticate the image,
bind process-local host capabilities, and publish it without rerunning the
freeze traversal. The old artifact-to-freeze reconstruction path is retired
after the image passes semantic, lifecycle, and representative HTTP gates.

This follows the mature runtime pattern of publishing reusable startup state
instead of rebuilding it per process: V8 startup snapshots deserialize a
prepared heap, and JVM CDS memory-maps prepared class metadata. VJ must apply
the same principle to its own checked execution state while keeping process-
local resources and scheduler ownership outside the image. Evidence and
acceptance remain separate for source-cold compilation, image startup, tier
promotion, and steady state.

The current source audit identifies the remaining restore ownership edge:
artifact decode still constructs the component owner from the authenticated
image through the dedicated `CheckedComponentProgram::restore` boundary. The product runner no longer calls `CheckedComponentProgram::freeze`
for artifact owners; it receives the restored component directly. Source-cold
execution still uses freeze during source publication, as expected.

## 2026-10-12 execution-image v6 first section

The artifact builder now freezes the checked program once at publication time
and emits a version-6 `EXI1` section containing pointer-free operation plans
and native instruction metadata. Artifact loading validates and restores that
section; the component owner keeps the restored operand storage alive so plan
spans cannot dangle. The old opcode-to-operation resolution is no longer used
for v6 operation records.

The guarded `ReleaseFast` build, VJBlog API artifact build, VJBlog startup
contract, and representative HTTP contract passed. A traced v6 migration
artifact run completed successfully with `artifact.load` at 0.523 ms,
`cpp.freeze.function-operation-plans` at 0.026 ms, and
`cpp.component-session-admission` at 0.269 ms. This is same-lane evidence for
the small migration artifact, not a Node.js comparison and not full image
acceptance.

The image is deliberately incomplete: call-site objects, block maps, and
process-local capability binding are still reconstructed by the image
loader's restore owner. The product API now retains the restored
`CheckedComponentProgram` from artifact decode and passes that owner directly
to the runtime session.

The native instruction records are now also restored and checked against the
hydrated frame ranges. The product contracts still pass after this change. No
performance improvement is claimed from the v6 section yet: image decode
still performs the remaining call-site and block restoration, and the full
execution image has not replaced that restore owner.

The post-cutover API trace confirms the ownership change: `cpp.freeze.*` now
occurs inside `artifact.load`, while the product runner's session admission
contains only runtime binding. The accepted trace is in
`docs/plan/evidence/vj-execution-image-v6-api-cutover-20261012T1/`. This is a
structural cutover, not a claim that freeze work has been eliminated; the next
step is to replace the loader's restore implementation with direct image
hydration.

The v7 restore path also changed operation operand ownership from one heap
allocation per instruction to one reserved contiguous arena per function.
Restored plans borrow stable spans into that arena for the lifetime of the
component owner. This addresses allocation fragmentation in the known
operation-hydration phase; it is an implementation change without a measured
end-to-end performance claim yet. The guarded build and the two product
correctness contracts passed after the change.

## 2026-10-12 block-plan hydration

The version-7 execution image now carries pointer-free block metadata: the
first non-PHI instruction and the complete incoming transfer map for every
checked block. Artifact restoration validates the block count and hydrates the
runtime block plans directly from those records. It no longer scans PHI
instructions or rebuilds the incoming map on the artifact startup path.

This removes one identified reconstruction class from the loader, but the
restore boundary still delegates other owner construction to the shared
freeze implementation. Call-site metadata and process-local capability binding
remain the next required slices before the old reconstruction implementation
can be deleted. The guarded build and both product contracts passed after the
format change; no Node.js performance claim is made.

The v7 `EXI1` section also serializes authenticated direct, indirect, and
closure call-site identities, arguments, flags, and capture metadata. The
loader validates and retains these records as part of the image. Runtime
call-site object hydration still uses the existing owner path; replacing that
scan with direct record hydration is the next implementation step.

The call-site records now include their argument value identities and are
persisted in the v7 image rather than being diagnostic-only metadata. Artifact
build, startup, and HTTP correctness checks pass with the expanded section.
The runtime still constructs `ComponentCallSite` objects through the existing
owner code, so this is a prerequisite for cutover rather than a completed
startup optimization.

Artifact restoration now uses the serialized call-site identities to build the
call-site worklist. It validates each record against the admitted instruction
opcode and traverses only recorded call instructions; it no longer scans every
instruction in every function to discover direct, indirect, or closure sites.
Source publication retains the complete scan because it is the producer of the
authenticated records. Build, artifact startup, and representative HTTP
correctness checks passed after this cutover. Call-site object construction
still uses the existing validated factories; replacing those factories with
direct pointer-free hydration remains separate work.

Direct call sites now use an authenticated hydration constructor during image
restore, avoiding the repeated general-purpose argument shape walk. Indirect
calls retain the validating factory because their target is selected at runtime;
closure capture hydration remains the next image-specific slice. The guarded
build, artifact startup, and representative HTTP contracts pass.

Indirect call sites now use an authenticated unbound hydration path. It binds
the caller frame, canonical function signature, arguments, and receiver while
leaving the target unresolved for runtime dynamic dispatch. This removes the
startup-time argument shape walk for indirect calls without changing their
runtime target resolution semantics. Closure capture hydration remains open.

Closure restoration now authenticates and consumes the serialized capture
records, including source/target locals, canonical type, shared-cell mode,
offset, and width. Any mismatch with the admitted closure rejects the image.
The capture table is still consulted for the final runtime owner object, so
this removes duplicate discovery work but does not yet eliminate all source
table reads.

Closure restoration now uses the serialized capture values as the primary
runtime metadata and checks them against the admitted local/type facts. The
remaining source capture lookup is retained only as an authentication check;
the image supplies the offsets and widths used to build the runtime closure
site. All product correctness gates remain green.

The component owner now receives an explicit `BuildMode`: source publication
and image hydration are separate entry contracts rather than an implicit branch
based on image-pointer presence. Image hydration rejects missing authenticated
metadata before constructing any owner. This keeps the migration boundary
auditable while the remaining shared builder internals are split.

Authenticated function targets now hydrate through a dedicated image-restore
constructor. It retains the canonical signature, frame owner, asynchronous
completion shape, and parameter-cardinality checks without re-entering the
source-publication factory's formal binding traversal. Source publication
remains on the full validating `freeze` path. The guarded ReleaseFast build,
API regeneration, native artifact startup contract, and representative HTTP
contract all passed after this change. The internal component builder is still
shared between the two modes; deleting that remaining migration seam is the
next architectural step. No Node.js performance claim is made.

The v7 execution image now also carries authenticated frame ranges, payload
word count, and binding indices. Image hydration validates these records and
constructs `ComponentFrameLayout` directly, avoiding the source-oriented
`frame_from_type_words` traversal. Source publication still derives frames from
admitted type words. The guarded build, API regeneration, native artifact
startup contract, and representative HTTP contract pass with the new image
format. This is a concrete removal of one shared reconstruction cost; the
component builder itself still needs to be split into independent source and
image owners.

Image call-site hydration now builds an authenticated identity index once and
uses constant-time lookup for closure metadata. The previous restore loop
searched the entire serialized call-site list for each closure, multiplying
startup work with the number of call sites. Duplicate identities now fail
closed. Source publication retains its validating discovery path. ReleaseFast,
API generation, artifact startup, and representative HTTP correctness checks
pass after this change; no end-to-end performance claim is made.

Image hydration no longer requires the legacy serialized `FrameBaseline` type
word table. It derives shared-local bindings and frame state counts from the
execution image's authenticated frame records, then restores ranges directly.
The baseline remains a source-publication input only. ReleaseFast, API
regeneration, artifact startup, and representative HTTP correctness checks
pass after this boundary change.

The image path no longer carries the producer-side frame baseline into restore.
It authenticates frame ranges and binding indices directly from the execution
image, while source publication alone derives the baseline from admitted type
words. This removes a remaining source-oriented restore input without changing
semantic validation. ReleaseFast, API generation, artifact startup, and the
representative HTTP correctness contract remain green.

Source publication and image hydration now instantiate separate compile-time
builder specializations instead of passing a runtime `BuildMode` through the
owner construction function. The two entry contracts therefore produce
separate optimized code paths; image restore cannot accidentally dispatch into
source publication at runtime. The remaining shared implementation body is a
migration seam to remove next. ReleaseFast, API generation, artifact startup,
and representative HTTP correctness checks pass.

The compile-time builder split now removes the source/image operation-plan
branches from the opposite specialization: source publication compiles only
its resolver path, while image hydration compiles only authenticated metadata
restoration. Native instruction hydration follows the same compile-time
boundary. This makes the two startup contracts distinct code paths while the
remaining shared owner assembly is still scheduled for extraction. ReleaseFast,
API generation, artifact startup, and representative HTTP correctness checks
pass.

The compile-time split now also excludes the opposite call-site factory from
both specializations: image hydration compiles authenticated direct and
indirect restoration, while source publication compiles validating factories.
Operation plans and native instructions follow the same `if constexpr` owner
boundary. This is an implementation step toward independent builders, not a
performance result. ReleaseFast, API generation, artifact startup, and
representative HTTP correctness checks pass.

Call-site discovery and closure metadata lookup are now compile-time separated
as well. Image hydration compiles only the authenticated image index path;
source publication compiles only source instruction discovery. This removes the
last runtime call-site mode switch from the builder specialization. ReleaseFast,
API generation, artifact startup, and representative HTTP correctness checks
pass.

The remaining call-site mode branch has been removed from the compile-time
specializations. Image restoration now builds its authenticated identity index
only in the image specialization, while source publication retains only source
instruction discovery. The guarded build and product correctness gates remain
green.

Execution-image operation records now retain the authenticated host module
alongside the host identity. Runtime String-plan validation uses that published
module metadata instead of rereading the source instruction for module
ownership; exact signature and shape validation remain intact. ReleaseFast, API
generation, artifact startup, and representative HTTP correctness checks pass.

The operation metadata layout changed to carry host module ownership, so the
checked artifact format was advanced from v7 to v8. The decoder rejects the
old layout instead of interpreting it under the new offsets. ReleaseFast, API
generation, artifact startup, and representative HTTP correctness checks pass
with freshly regenerated v8 artifacts.

String operation startup validation now derives host contract facts once per
identity and reuses them across all operations. Per-operation frame ownership,
operand bounds, canonical shapes, and result validation remain active; only
repeated source signature and primitive-shape derivation was removed. The
artifact module metadata continues to supply module ownership. ReleaseFast,
API generation, artifact startup, and representative HTTP correctness checks
pass after the cache was added.

A single ordinary VJ Blog artifact startup trace after the v8 and compile-time
builder changes measured these remaining restore phases: artifact integrity
2.252 ms, artifact tables decode 1.353 ms, restore function layouts 1.364 ms,
restore frame/block work 0.687 ms, restore operation plans 0.605 ms, restore
call sites 0.305 ms, and total artifact load 10.058 ms. Runtime owner creation
was 0.221 ms for operations and 0.211 ms for host binding. This is VJ-only
internal evidence, not a Node comparison or a performance acceptance result.
The next root-cause focus is serialized table/integrity and function-layout
hydration, not runtime scheduler construction.

Artifact file loading now obtains the bounded file size before allocation and reads directly into one pre-sized buffer. The previous loop repeatedly appended fixed-size chunks with `vector::insert`, which could grow and copy the artifact buffer during every ordinary artifact startup. The replacement preserves the size limit, seek/read failure handling, truncation detection, and the existing decoder contract; it targets the measured `artifact.file-read` phase without adding a prepared or benchmark-only path. ReleaseFast, API generation, native artifact startup, and the representative HTTP correctness contract pass after this change. No Node comparison is claimed until the complete replacement gate is satisfied.

Artifact integrity hashing now runs while the ordinary file reader fills the
pre-sized buffer, and the decoder reuses that authenticated digest instead of
scanning the payload a second time. The current 7.57 MB VJ Blog artifact trace
measured the combined read-plus-integrity phase at 3.268 ms; the preceding
separate phases measured 1.410 ms for file read and 2.252 ms for integrity
(3.662 ms combined). This is a phase-level reduction of about 0.394 ms in the
same startup path. Total artifact-load time is not treated as comparable here
because the artifact was regenerated and the remaining restore phases varied.
ReleaseFast, API regeneration, native artifact startup, and representative HTTP
correctness checks pass. No Node comparison or overall parity claim follows from
this internal phase measurement.

The artifact publication boundary no longer deep-copies authenticated function
certificates or type-transfer facts after structural validation. The verifier
runs while the package-owned vectors are still mutable, then ownership moves
into the immutable checked program. This preserves certificate validation and
prevents a second allocation/copy of the same admitted graph during ordinary
artifact startup. On a regenerated VJ Blog artifact, the internal trace changed
`cpp.admission.functions` from 0.762 ms to 0.316 ms and total `artifact.load`
from 12.347 ms to 9.589 ms in the compared single runs; these are diagnostic
phase observations, not Node parity evidence. ReleaseFast, API regeneration,
native artifact startup, representative HTTP correctness, and `git diff --check`
pass.

Image artifacts advanced from v8 to v9 to remove a duplicated frame-baseline
section. The v8 image already carried authenticated frame ranges and binding
indices inside `EXI1`, and image hydration used those records directly; decoding
`FRM1` added no execution guarantee. v9 writes the frame section length as zero,
keeps frame ranges in `EXI1`, and rejects malformed section arithmetic while
retaining v5-v8 decoding for historical artifacts. The regenerated VJ Blog API
artifact shrank from 7,574,144 to 7,494,182 bytes. Native artifact startup and
the representative HTTP contract pass after the format change. A single v9
trace measured 9.629 ms total artifact load; this is comparable to the prior
single-run diagnostic only as a sanity check, not as a performance claim.

After v9 image hydration succeeds, the one-shot serialized execution image is
now released from the shared checked source owner. The hydrated component keeps
its immutable frame, operation, native, and call-site owners; no runtime path
reads the serialized image after `CheckedComponentProgram::restore` returns.
This prevents the package metadata graph from remaining resident beside its
runtime representation. The release is part of the loader publication
transaction and occurs only after successful hydration. ReleaseFast, API
regeneration, native artifact startup, representative HTTP correctness, and
`git diff --check` pass.

The full VJ Blog GA gate initially exposed a contract setup defect: the JWT
integration asserted committed access-log records while starting the server
without enabling its explicit `VJ_HTTP_ACCESS_LOG` switch. The test now declares
that required observability configuration for both artifact and source launch
lanes; product defaults are unchanged. The JWT security gate then passed, and a
fresh complete `check_vjblog_ga.sh` passed all release-boundary, package
invalidation, client, clean-runtime, schema, publish-worker, HTTP, JWT, and
container checks. This establishes a current product correctness gate; it does
not establish Node.js performance parity.

Source publication and image hydration now enter separate compile-time admission
modes. Image mode requires both authenticated function and type certificates,
validates them, and moves their ownership; source mode alone constructs CFG
functions, capture layouts, bodies, and type transfers. The old per-loop runtime
checks for whether precomputed certificates existed are gone. The public source
wrapper remains for source publication and the artifact path selects the image
mode once at the publication boundary. ReleaseFast, API regeneration, native
artifact startup, representative HTTP correctness, and `git diff --check` pass.
A diagnostic v9 artifact trace measured 0.305 ms for certificate admission and
9.475 ms total artifact load; this is internal evidence, not Node parity.

A fresh complete VJ Blog GA gate after the compile-time admission split passed:
release boundary, package invalidation and cycle rejection, client checks/build,
clean-machine runtime, schema lifecycle, publish-worker paths, real HTTP API,
JWT security, and Linux container client parity. This confirms the split did not
change source-cold or artifact product semantics. Performance comparison with
Node.js remains intentionally deferred until the replacement correctness gate
and tier coverage are complete.

Component owner construction now selects value-layout hydration at compile time:
image mode restores the serialized value layouts, while source mode builds them
from checked type ownership and host resources. The previous runtime optional
selection was removed from the shared build body, so image startup cannot fall
back into source layout construction. ReleaseFast, API generation, native
artifact startup, representative HTTP correctness, and `git diff --check` pass.

Frame and block hydration now use compile-time source/image boundaries as well.
Image mode reads authenticated block records and frame ranges; source mode alone
runs Phi/block derivation from checked bodies. The image fallback for a missing
serialized block record remains explicitly validated, while source code no longer
compiles the image branch. ReleaseFast, API generation, native artifact startup,
representative HTTP correctness, and `git diff --check` pass.

A fresh complete VJ Blog GA gate after the frame/block split passed all current
product checks, including release-boundary validation, package invalidation and
cycle rejection, client build, clean runtime, schema lifecycle, publish worker,
real HTTP API, JWT security, and Linux container client parity. This is a
correctness result for the replacement path; Node.js parity remains unmeasured.

The tier feedback loop had a real admission bug: frame startup only called the
native promotion counter when a Native Baseline artifact already existed, while
that artifact was scheduled only after the counter crossed its threshold. The
ordinary interpreter path therefore could never reach baseline, JIT, or trace
promotion. The frame now records every admitted invocation and lets the tier
owner schedule baseline publication at the threshold; the interpreter remains
the fallback until the immutable native artifact is published. ReleaseFast,
artifact startup, representative HTTP correctness, and a complete VJ Blog GA
gate pass after this change. This validates tier admission semantics, not yet
Node.js performance parity.

A real VJ Blog artifact listener run then served 24 validated `GET /api/posts`
responses through the ordinary HTTP path. The trace recorded promotion enable,
native-baseline publication, JIT publication, trace publication, and native
promotion events in the same process; the access log recorded all 24 responses.
This is direct evidence that coordinated tier transitions are reachable in the
product runtime, while it is not a throughput or Node.js comparison.

Archived evidence: `docs/plan/evidence/cpp-tier-feedback-http-20261012T174349Z/`.

A fresh ten-pair VJ Blog public-read acquisition on the current ReleaseFast
component runtime passed the initial twofold metric gates for both source-cold
and explicit checked-program artifact lanes. Median VJ/Node ratios were,
respectively: source `0.721x`/artifact `0.364x` first valid readiness,
`0.694x`/`0.701x` throughput, `1.299x`/`1.280x` p95 latency,
`1.182x`/`1.087x` CPU per validated response, and `0.571x`/`0.468x` end RSS.
The benchmark metadata marks this diagnostic because complete application route
parity and broader workload coverage are not yet established. Evidence is in
`docs/plan/evidence/vjblog-node-current-20261012/`.

The same current binary passed a separate ten-round Express-shaped HTTP
acquisition at concurrency 1: source throughput was `1.152x` Node and checked
program throughput `1.120x`; p95 ratios were `0.734x` and `0.751x`; application
readiness ratios were `0.983x` and `0.949x`. The harness reports CPU
utilization instead of CPU time per validated response, so CPU efficiency is
unknown for this workload. Higher concurrency and full-route parity remain
open. Evidence is in `docs/plan/evidence/express-current-20261012/`.

The middleware workload was then repeated for ten rounds at concurrency 1 and
4. Source/program throughput ratios were `1.217x`/`1.207x` at concurrency 1
and `1.214x`/`1.189x` at concurrency 4. p95 ratios were
`0.645x`/`0.647x` and `0.649x`/`0.909x`; readiness ratios were
`0.957x`/`0.905x` and `0.997x`/`0.966x`. CPU per response remains unknown for
this harness. Evidence is in
`docs/plan/evidence/express-middleware-current-20261012/`.

The Express benchmark harness now reports cumulative CPU per validated response.
The v2 middleware rerun measured source/program CPU ratios of `0.480x`/`0.520x`
at concurrency 1 and `0.492x`/`0.492x` at concurrency 4; throughput, p95 and
readiness remained within the initial gates. The measurement implementation and
raw reports are retained under
`docs/plan/evidence/express-middleware-current-20261012/v2/`.

The authenticated VJ Blog category-edit workload also passed a ten-pair source
acquisition at concurrency 1 and 1,000 validated PATCH requests per round.
VJ/Node ratios were `0.707x` readiness, `0.690x` throughput, `1.317x` p95,
`1.422x` CPU per response, and `0.564x` end RSS. Authentication, persistence,
shutdown, and public read-back were validated. The benchmark initially
restricted mutation to the source lane; that restriction was then removed and
the same workload was qualified through the checked-program
artifact lane: `0.403x` readiness, `0.664x` throughput, `1.282x` p95, `1.493x`
CPU per response, and `0.468x` end RSS versus Node. Evidence is in
`docs/plan/evidence/vjblog-mutation-current-20261012/`.

VJ Blog public-read was then qualified at concurrency 4 and 16 with ten pairs
and 1,000 validated requests per round. Source/program throughput ratios were
`0.762x`/`0.749x` at concurrency 4 and `0.780x`/`0.775x` at concurrency 16;
p95 ratios were `0.976x`/`1.014x` and `1.211x`/`1.189x`; CPU ratios were
`1.241x`/`1.300x` and `1.300x`/`1.300x`. All pass the initial twofold gate.
Evidence is in `docs/plan/evidence/vjblog-public-concurrency-20261012/`.

At concurrency 64, ten-pair public-read runs still passed the initial gate, but
p95 approached the boundary: source/artifact ratios were `1.915x`/`1.886x`;
throughput `0.670x`/`0.691x`; CPU per response `1.500x`/`1.400x`. This is now
the highest-priority tail-latency risk and needs longer-duration investigation.


## 2026-10-12 sustained c64 root-cause boundary

The current product passes all correctness checks in a three-pair, 100,000-request
concurrency-64 acquisition, but it does not pass the sustained performance
gates. Source measured 0.5035x Node throughput, 2.8014x p95 latency, and 2.3968x
CPU per validated response. The checked-program artifact measured 0.5026x,
2.8005x, and 2.3922x respectively. End RSS remained below Node in both lanes.
The cohort is incomplete for formal scoring because it has three rather than ten
pairs, but the same failure in both lanes is a high-confidence design signal.

This separates the problems: published artifacts address startup admission,
while the sustained gap is in the request execution protocol. VJ still rebuilds
per-request work through checked frames, host-value construction, and scheduler
continuations where the equivalent Node path retains prepared closures and direct
in-process operations. The database worker-only effect is a contributor, not a
complete explanation; the earlier inline-read experiment did not restore
throughput. The next implementation must replace the generic per-request
continuation path with a prepared, typed operation plan whose ownership,
cancellation, collection, and shutdown invariants are explicit, then retire the
old path only after `/health`, `/api/posts`, and `/api/metadata` pass the same
correctness and sustained-load gates.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/long-source/`,
`long-program/`, and `diagnostic/`.

## 2026-10-12 authoritative balanced sustained source result

The ten-pair concurrency-64 acquisition with 100,000 requests per pair is now
complete on ordinary `vj run app.vj` source execution. All 20 runs validated
body and header equivalence and shut down cleanly. Medians were 9,312.35 VJ
responses/s versus 18,449.38 Node responses/s (0.5058x), 10.885 ms versus
3.895 ms p95 (2.7968x), and 0.1332 versus 0.0562 ms CPU per validated response
(2.3644x). Ready time remained faster at 0.7088x. The sustained p95 and CPU
gates fail; the goal remains open.

This balanced result confirms a runtime execution gap after startup, rather
than a three-pair ordering artifact. The leading design target remains the
per-request checked frame, host-value construction, and continuation protocol.
The next root-cause acquisition must attribute those costs on the same 100k
workload before any replacement is declared complete.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/long-balanced-source/`.

## 2026-10-12 c64 function attribution

A diagnostic source run with 5,000 valid requests at concurrency 64 recorded
23,378 dispatches, 364,244 checked calls, 299,437 direct-call attempts, 36,580
direct-call fallbacks, and 1,673 await boundaries. Function CPU owners were the
anonymous middleware lambda (241.868 ms), `handlePosts` (101.855 ms),
`healthResponse` (90.614 ms), and `applyApiPolicies` (83.492 ms). Phase totals
recorded 400.506 ms in dispatch and 152.004 ms in checked call handling; SQLite
phase CPU was 0.051 ms and other host CPU was 11.452 ms. These totals overlap and
are diagnostic, but they identify the per-request checked dispatch/call protocol
as the primary owner. Database awaits contribute to health but are not the whole
2x CPU gap.

The next redesign must replace the generic per-request frame and direct-call
fallback protocol with a stable typed operation plan for admitted route
closures. Non-suspending operations should run without generic scheduler
re-entry; database, cancellation, collection, and shutdown effects must retain
explicit suspension paths. Evidence:
`docs/plan/evidence/vjblog-public-concurrency-20261012/root-cause-c64/`.


## 2026-10-12 rejected async-eligibility widening

A controlled ReleaseFast diagnostic widened native direct-call admission for
functions declared asynchronous when their body appeared to have no suspend
terminator. The c64, 5,000-request diagnostic still recorded 36,580 native
direct fallbacks and 1,673 await boundaries, exactly matching the maintained
control. CPU rose from 0.168 ms to 0.182 ms per validated response in the
instrumented run. The change was removed. This confirms that relaxing the
async declaration check is not the replacement: the missing capability is a
real resumable activation, not a broader synchronous eligibility predicate.
Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/root-cause-c64/`
and `root-cause-c64-v2/`.

## 2026-10-12 activation ownership migration

The first implementation step for the replacement activation is complete. The
async producer is now owned by its `ComponentJobFrames::Record` rather than by
one job-wide field. Scheduler commit checks use the producer belonging to the
prepared root record, and root cleanup enumerates frame-owned producers. This
preserves current execution behavior while removing the one-producer-per-job
invariant that prevented parent and child activation from sharing one owner.

The ReleaseFast product build and the complete VJ Blog GA gate passed after the
change. No performance claim is attached to this preparatory migration. The
next step is to make the scheduler activation carry the prepared operation and
its resumable producer in that same frame owner, then retire the second generic
child-frame path after correctness gates pass.

## 2026-10-12 bounded activation pool result

The scheduler now reuses a bounded pool of empty `ComponentJobFrames` owners.
The pool retains at most 128 arenas and releases excess owners immediately;
this bound is part of the memory contract because retaining one arena per
historical request caused an observed 2 GB RSS failure in a 10,000-request
experiment. The bounded implementation passed the complete VJ Blog GA gate.

A three-pair, 10,000-request, concurrency-64 source comparison validated all
responses and headers. VJ medians were 8,852.81 responses/s, 11.309 ms p95,
0.142 ms CPU per response, and 149,356,544 bytes RSS, versus Node medians of
16,453.13 responses/s, 4.368 ms p95, 0.070 ms CPU, and 105,218,048 bytes RSS.
The resulting ratios were 0.5406x throughput, 2.5892x p95, 2.0286x CPU, and
1.4195x RSS. This is diagnostic evidence only (three pairs); the sustained
performance gate remains open. The improvement confirms that repeated job-owner
construction was a real contributor, but the remaining checked dispatch and
continuation protocol is still the dominant runtime gap.

Evidence:
`docs/plan/evidence/vjblog-public-concurrency-20261012/frame-pool-bounded-10k-3round.json`.

## 2026-10-12 canonical HTTP result contract and frozen callable plan

The HTTP coordinator no longer derives the response value layout from the
`Task<Response>` child node. The compiler-authenticated `HttpResponse` nominal
contract is now the sole runtime response layout authority. The same request
path prepares one admitted callable plan per handler and reuses that plan for
submissions; closure-site admission and target-body execution identity remain
separate contracts, and submission occurs after the environment borrow ends.

The complete VJ Blog GA gate passed after this change, including real HTTP,
database and worker lifecycle, host effects, JWT, client, and Linux-container
checks. A ReleaseFast source-lane comparison used three rounds of 10,000
validated requests at each concurrency. It is diagnostic because the sample
count is three pairs. Median VJ/Node ratios were:

| Concurrency | Ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.708x | 0.530x | 1.814x | 2.083x | 1.517x |
| 4 | 0.693x | 0.564x | 1.538x | 1.910x | 1.446x |
| 16 | 0.710x | 0.592x | 1.481x | 1.866x | 1.461x |

The response contract failure is fixed, but the runtime gate is still open:
p95 and CPU remain above the 2x threshold at concurrency 1, and the evidence
sample is not large enough for a final claim. The remaining confirmed target is
the generic per-request checked dispatch and continuation protocol.

Evidence:
`docs/plan/evidence/vjblog-public-concurrency-20261012/callable-plan-canonical-response-10k.json`.

## 2026-10-12 bounded native nested storage

The native execution path no longer scans a function's transitive call graph or
preallocates the largest child frame for every job. It reserves only the small
reusable segment. A direct call that cannot fit that segment is rejected before
entering the caller-owned native activation and uses the managed fallback.
This keeps allocation and GC semantics correct while preventing the retained
job pool from multiplying a large worst-case frame into process-sized memory.

Validation: `scripts/maintenance/vj_build.sh --release=fast` passed; `bash scripts/checks/product/vjblog/check_vjblog_ga.sh` passed. No benchmark claim is made until the equivalent source-lane benchmark is rerun after the change.

## 2026-10-12 native capability admission diagnostic

Native direct-call eligibility now rejects allocating operation plans before entering a caller-owned activation. The previous path could execute part of a body in an unrooted activation and only then fall back when allocation was reached, repeating work in a managed frame. The new boundary is conservative and preserves allocation, GC, and error semantics in the managed path.

Validation passed: ReleaseFast build and the complete VJBlog GA gate. The three-pair ordinary source-lane diagnostic also passed response equivalence. Compared with the preceding three-pair diagnostic, median ratios were:

| Concurrency | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 0.589x | 1.623x | 1.819x | 2.212x |
| 4 | 0.616x | 1.417x | 1.776x | 2.202x |
| 16 | 0.648x | 1.349x | 1.761x | 2.223x |

This is diagnostic only: three pairs do not satisfy the ten-pair acceptance cohort. CPU, p95, and throughput moved toward the target, while RSS regressed above the 2.0x limit. The next design problem is managed-frame allocation and reuse after conservative native rejection; no final performance claim is made.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/capability-gate-native-rejection-10k.json`.

## 2026-10-12 lazy activation metadata

The scheduler no longer reserves the configured 65,536 frame-record limit for every job. `ComponentJobFrames` starts with a small metadata capacity, and `ComponentJobStorage` grows its record vector only when a real nested frame is pushed. The hard limit remains an admission/safety ceiling. This removes per-job capacity multiplied by the reusable-job pool from the ordinary request path.

The complete VJBlog GA gate passed after the change. The three-pair ordinary source-lane diagnostic passed response equivalence; medians were throughput 0.592x/0.624x/0.664x, p95 1.643x/1.387x/1.339x, CPU 1.819x/1.761x/1.716x, and RSS 2.117x/2.118x/2.113x for concurrency 1/4/16. This remains diagnostic-only; the 10-pair cohort is still required, and RSS remains above the 2.0x threshold.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/lazy-frame-metadata-10k.json`.

## 2026-10-12 formal ten-pair source-cold cohort

The ten-pair, 100,000-request, concurrency-64 source-lane cohort completed.
All 20 runs returned the required status, body, and response-header contract,
so the correctness gate passed for this workload. The harness did not emit a
paired summary because its scorer did not recognize this completed result
shape; the raw result records are retained and the ratios below are calculated
from the ten VJ and ten Node observations in that file.

| Metric | VJ median | Node equivalent median | VJ/Node |
|---|---:|---:|---:|
| Time to all paths ready | 46.95 ms | 79.50 ms | 0.59x |
| Throughput | 8,625 req/s | 18,686 req/s | 0.46x |
| p95 latency | 12.56 ms | 3.83 ms | 3.28x |
| CPU per validated response | 0.1437 ms | 0.0557 ms | 2.58x |
| RSS | 1,377 MiB | 127.6 MiB | 10.79x |

VJ RSS ranged from 771 MiB to 1,421 MiB, while Node stayed between 123 and
129 MiB. This is not an acceptance result: throughput, p95 latency, CPU, and
memory fail the current same-order gate even though readiness and response
correctness pass. The retained memory is now the highest-priority lifecycle
investigation. Before further execution micro-optimisation, inspect ownership
and release of per-job storage, activation metadata, compiled package state,
and reusable scheduler capacity on the ordinary product path.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/lazy-frame-metadata-c64-10x100k.json`.

## 2026-10-12 bounded native nested storage diagnostic

After rebuilding the VJ Blog API and migration artifacts against the new
executable, a three-pair, 10,000-request, concurrency-64 source comparison
passed response equivalence on every pair. Removing transitive maximum-frame
preallocation changed the diagnostic medians as follows:

| Metric | VJ/Node ratio |
|---|---:|
| Time to all paths ready | 0.737x |
| Throughput | 0.663x |
| p95 latency | 2.145x |
| CPU per validated response | 1.746x |
| RSS | 0.607x |

VJ RSS was 60.1--61.5 MiB across the three runs, compared with 100.3--100.6
MiB for Node. This confirms that retained transitive frame storage was a real
root cause of the previous multi-gigabyte footprint. The sample remains
diagnostic only: p95 is still above the 2.0x limit and ten qualified pairs are
required for an acceptance claim.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/bounded-nested-storage-10k.json`.

The follow-up sampled cost profile identifies the remaining runtime cost rather
than a database bottleneck. Across the three 10,000-request runs, the ordinary
source path recorded 899,739 native runs and 609,395 direct-call attempts, but
286,388 of those attempts fell back at native eligibility reason 3 because the
target was not admitted for the caller-owned native activation. Dispatch had
46,711 calls and the checked call phase had 406,206 calls. This confirms that
the next bottleneck is the allocation-capability boundary and repeated managed
call protocol, not the removed nested-storage reservation.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/bounded-nested-cost.jsonl`.

## 2026-10-12 admission and emitter capability alignment

Native admission now rejects invalid and boundary native instructions before
the linear emitter starts. This prevents a supported prefix from executing and
then being repeated in a managed child frame. ReleaseFast compilation passed.

The change is a correctness boundary, not a performance win yet. The
three-pair diagnostic measured throughput `0.633x`, p95 `2.269x`, CPU `1.794x`,
and RSS `0.633x`; a one-round sampled profile recorded 416,273 direct
fallbacks. Keep the conservative boundary while replacing the generic managed
fallback protocol with a capability-aware call route. Do not publish this
change as an overall performance improvement.

Evidence:
`docs/plan/evidence/vjblog-public-concurrency-20261012/admission-emitter-alignment-10k.json`;
`docs/plan/evidence/vjblog-public-concurrency-20261012/admission-emitter-cost.jsonl`.

## 2026-10-12 admitted call-plan boundary diagnostic

The ordinary managed-call path now receives the already authenticated target
from the checked direct site. It retains dynamic caller and phase checks but no
longer repeats immutable caller-layout, signature, target-owner, and target
selection validation. The same route is used by native direct fallback.

ReleaseFast and the complete VJBlog GA gate passed. A three-pair, 10,000-request
source comparison passed response equivalence but did not materially change the
runtime gap: throughput `0.621x`, p95 `2.205x`, CPU `1.838x`, and RSS `0.586x`.
This rules out repeated static target validation as the dominant bottleneck.
The remaining cost is inside frame publication, value transfer, and the
checked scheduler turn itself; the admitted call plan remains the correct
boundary for the next redesign but is not sufficient by itself.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/admitted-call-plan-10k.json`.

## 2026-10-12 admitted argument transfer path

Managed direct calls now use the frozen call site's admitted parameter map for
value transfer. The generic transfer routine remains available for public and
cross-owner transfers, but the ordinary direct-call boundary no longer rebuilds
its mapping and staging protocol on every invocation. The complete VJBlog GA
gate passed after the change.

The three-pair source diagnostic passed response equivalence. Median ratios were
throughput `0.642x`, p95 `2.166x`, CPU `1.765x`, and RSS `0.571x`. This is a
measurable but diagnostic-only improvement; the ten-pair acceptance cohort is
still required, and p95 remains above the 2.0x limit.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/admitted-transfer-plan-10k.json`.

The post-transfer sampled profile shows the remaining cost moved out of call
argument transfer: the checked call phase fell to about 73 ms of sampled CPU,
while dispatch remained about 823 ms. The run executed 1,149,514 native turns,
665,978 direct-call attempts, and 416,273 managed fallbacks. This makes the
next root cause the per-instruction native dispatch/host handoff loop itself,
not call-site lookup or parameter copying.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/admitted-transfer-cost.jsonl`.

## 2026-10-12 authenticated native helper boundary

The internal native helper ABI no longer repeats immutable operation-pointer
identity checks on every host and synchronous operation. The checked program
and native emitter already establish that identity; dynamic bounds, operation
results, allocation status, and errors remain checked. ReleaseFast and the
complete VJBlog GA gate passed.

A three-pair source diagnostic showed no reliable aggregate improvement:
throughput `0.629x`, p95 `2.255x`, CPU `1.794x`, and RSS `0.616x`. The change is
therefore retained as architectural cleanup but is not counted as a measured
performance gain. Dispatch remains the dominant layer; the next investigation
must reduce the number of native turns and host handoffs rather than remove
more metadata checks.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/native-helper-authenticated-10k.json`.

The retained sampled profile attributes the dispatch gap to execution volume:
`1,149,514` native runs and `1,149,514` native handoffs in one 10,000-request
run. The largest handoff classes were opcode `12` (`416,273`), opcode `24`
(`159,831`), and opcode `1` (`153,335`); direct-call eligibility rejected
`416,273` attempts. The product quantum is already 4096, so increasing the
outer scheduler quantum would only hide the same work behind a larger turn.
The next design change must fuse these admitted operations or provide a single
compiled route for their host/direct boundaries.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/admitted-transfer-cost.jsonl`.

The helper-boundary change was validated again after the admitted transfer path
was active. The complete VJBlog GA gate passed. The three-pair source
diagnostic remained within the same range: throughput `0.629x`, p95 `2.255x`,
CPU `1.794x`, and RSS `0.616x`. It does not explain the dispatch gap, so no
additional helper-level checks will be removed. The next work must change the
execution granularity (fewer native turns and host handoffs), not continue
micro-optimising validation branches.

## 2026-10-12 capability-aware inline managed direct calls

Synchronous direct calls whose targets allocate or otherwise cannot run inside
the native activation no longer immediately return to the outer scheduler. The
native helper now enters the already admitted managed child inline when the
target is synchronous and its frame fits the current bounded job segment. The
caller remains rooted in the job storage, argument transfer uses the frozen
admitted map, and the child is advanced until its return or a real effect
boundary. Asynchronous targets and insufficient storage still use the existing
fallback boundary.

ReleaseFast and the complete VJBlog GA gate passed. The three-pair source
diagnostic passed response equivalence and improved the median ratios to
throughput `0.708x`, p95 `2.014x`, CPU `1.647x`, and RSS `0.585x` (previous
admitted-transfer diagnostic: `0.642x`, `2.166x`, `1.765x`, and `0.571x`).
This is still diagnostic-only and p95 remains just above the 2.0x initial
threshold; ten qualified pairs are required for an acceptance claim.

The paired cost profile shows the mechanism changed the execution volume rather
than merely moving time between phases: native runs fell from `1,149,514` to
`796,508`, native direct fallbacks from `416,273` to `63,265`, and direct
completions reached `602,715`. The remaining direct rejects are dominated by
frame-capacity rejection (`29,968`) and capability reasons `4`, `9`, and `10`;
the next root-cause work must address those owning boundaries or fuse the
remaining admitted operations. It must not add another dispatch special case.

Evidence:
`docs/plan/evidence/vjblog-public-concurrency-20261012/inline-managed-direct-allocation-10k.json`;
`docs/plan/evidence/vjblog-public-concurrency-20261012/inline-managed-direct-cost.jsonl`.

## 2026-10-12 rejected direct-child segment preallocation

An experiment reserved the largest frame among the current function's direct
call targets before entering the native borrow. This was intended to reduce
the remaining frame-capacity fallback without restoring transitive call-graph
reservation. It was rejected: the three-pair diagnostic regressed throughput
to `0.621x`, p95 to `2.316x`, and CPU to `1.866x`; RSS rose to about `208 MiB`
(`1.969x` Node) from the prior approximately `60--64 MiB`. The direct-child
frame can still be very large, so one-edge planning is not a sufficient memory
bound. The change was removed. Capacity recovery must use an owned overflow
activation or a different call representation, not larger retained job
segments.

Evidence:
`docs/plan/evidence/vjblog-public-concurrency-20261012/direct-child-segment-10k.json`.

## 2026-10-12 owned overflow activation diagnostic

The frame-capacity fallback now uses an owned overflow activation when a
synchronous admitted child cannot fit the reusable segment while the caller
activation is borrowed. The overflow storage is bounded by the job limit and
keeps the caller segment stable; it does not restore transitive frame
preallocation.

ReleaseFast and the complete VJBlog GA gate passed before the diagnostic. Three
qualified source pairs show a small improvement over the preceding inline
managed-direct diagnostic: throughput `0.719x` (from `0.708x`), p95 `2.011x`
(from `2.014x`), CPU `1.618x` (from `1.647x`), and RSS `0.602x` (from
`0.585x`). The sample is diagnostic-only, and p95 remains above the initial
2.0x threshold; ten qualified pairs are required for acceptance. The result
supports removing the capacity fallback as a dispatch source, but it does not
solve the remaining host handoffs or establish product parity.

Evidence: `docs/plan/evidence/vjblog-public-concurrency-20261012/owned-overflow-activation-10k.json`.

## 2026-10-12 source admission owner audit

The current source-cold path still has a legacy ownership boundary.
`Frontend::check` creates one `PackageCompilationSession`, but
`PackageCompilationSession::admit_dependencies` calls
`module_loader_admit_parsed_module` once for every retained dependency. Each
admission creates a separate `SemanticAnalyzer` and runs the full semantic
pass pipeline with deferred bodies. The package declaration index is therefore
not yet the package semantic owner; it is only an index layered over per-module
owners.

This is the confirmed source-startup reconstruction root. The replacement
requires one package semantic owner that publishes module interfaces and checks
all bodies through one package graph, followed by a pointer-free execution image.
Until that owner exists, further CALL_DIRECT or frame-capacity tuning is not
considered an architectural solution.

Evidence: `src/main.cpp:190-218`,
`src/module/package_compilation.cpp:228-259`, and
`src/module/module.cpp:2660-2740`.

Design authority: `docs/design/vj-package-semantic-owner-2026-10-12.md`.

## 2026-10-12 package-owned definition owner publication

Dependency definition-owner lookup is now published and cached by the active
package compilation session. Semantic package admission resolves namespace and
named-import owners through that package-owned index instead of returning to the
generic module loader for every import edge. This makes the package session the
authoritative owner boundary for already-admitted dependencies.

This change does not yet remove per-module semantic analyzers; it is the first
production seam required before replacing them. Release/debug builds and the
complete VJBlog GA gate passed. No Node.js comparison was rerun because the
package semantic owner replacement is not complete.

Evidence: `include/vj/package_compilation.hpp`,
`src/module/package_compilation.cpp`, and
`src/semantic/semantic_analyzer.cpp`.

The remaining semantic type-owner helper was also moved to the package-owned
definition index. It no longer re-enters `module_loader_admit_parsed_module`
when resolving a re-exported type. The complete VJBlog GA gate passed after this
change. Per-module analyzer construction still remains in the initial package
admission function and is the next replacement boundary.

The package owner index is now sealed after dependency admission. Import-owner
reads return no owner before the admission transaction commits, and repeated
admission is idempotent. This establishes the immutable publication boundary
needed by the replacement owner; it does not yet remove the legacy analyzer
construction inside the transaction. Build and the complete VJBlog GA gate
passed after sealing.

## 2026-10-12 package semantic profiling: analyzer construction is not the cost

The first package-source profile separates setup from semantic work for the
19-module VJBlog API graph. Analyzer construction across the graph is only
`0.036 ms` in total and builtin registration is `0.814 ms`; semantic admission
is `56.942 ms` and total module admission is `58.195 ms`. The largest module is
`applicationRoutes.vj` at `27.544 ms` semantic time, including `11.317 ms` in
type resolution. Its declarations are mostly imports, so reducing analyzer
object allocation cannot explain or remove the startup gap.

The remaining root candidate is `resolve_type_from_module_context`: imported
named types still walk module symbol tables and transitive imports from each
semantic context. This is repeated type-graph traversal, not a host-language
implementation cost. A package-level function-signature cache was tested and
did not change `applicationRoutes.vj` type-resolution time; that change was
removed. The next design must publish canonical package type identities and
resolved interface types once, then make importers consume those identities
without recursive module-context lookup.

Evidence: `docs/plan/evidence/vj-source-package-owner-20261012/summary.json`,
`check.stderr`, and the rejected local cache experiment. No new Node.js
comparison is authorized until the package semantic owner and replacement
correctness gate are complete.

## 2026-10-12 dependency-first package admission

The package admission transaction now analyzes retained modules in dependency
postorder. A dependency owner is published as soon as its checked interface is
available, and package import binding can consume that owner while the
transaction is still open. The transaction is sealed only after every retained
module has been admitted. Importing a concrete package type therefore no
longer falls back to the generic loader's transitive module walk.

This removed the confirmed startup root for the representative case. In the
same Debug LLVM build and the same `vj check vjblog/api.vj` source path,
`ApplicationServices.loginConfig` type resolution fell from `12.084 ms` to
`0.004 ms`; `applicationRoutes.vj` type resolution fell from `11.317 ms` to
`0.282 ms`, and its semantic admission fell from `27.544 ms` to `0.504 ms`.
The result is a package-graph change, not a benchmark-only shortcut. The
complete VJBlog GA gate passed after the change.

Evidence:
`docs/plan/evidence/vj-source-package-owner-20261012/postorder-commit/`.
The next work is to remove the remaining per-module analyzer ownership while
preserving this dependency-first interface publication contract. No new
Node.js comparison was run.

## 2026-10-12 standard-library interface boundary

After the application-package owner fix, the remaining source-admission cost is
concentrated in compiler-provided standard-library source modules. A module
load profile for the same VJBlog source path recorded 33 standard/intrinsic
loads with `38.224 ms` summed semantic work and `52.101 ms` summed load time
(nested records are diagnostic attribution, not an additive startup score).
The largest owners are `std.httpRouter` (`6.683 ms` semantic), `std.db`
(`3.509 ms`), `std.fs` (`3.063 ms`), `std.crypto` (`2.108 ms`), `std.string`
(`2.094 ms`), and `std.json` (`2.057 ms`).

This confirms the next architectural boundary: standard-library and intrinsic
facilities need authenticated, body-complete checked interfaces or a shared
compiler-owned package. Re-running their source semantic pipeline for each
ordinary application process is the same class of ownership error that was
just removed from application imports. An interface-only cache is insufficient
because body checking and host identity must remain authenticated.

Evidence:
`docs/plan/evidence/vj-source-package-owner-20261012/stdlib-profile/summary.json`.
## 2026-10-12: compiled package boundary decision

The remaining startup cost is now assigned to the package ownership boundary,
not to the host implementation language. The installed semantic pack currently
contains declarations and types only; the aggregate is fingerprinted but is
not the checked graph's executable owner. The ordinary path therefore promotes
packed stdlib interfaces back to source modules and rebuilds analyzers.

The replacement decision is recorded in
`docs/design/vj-compiled-package-boundary-2026-10-12.md`: publish one
body-complete, authenticated package image; load package owners directly; and
make the five execution strategies policies over that one image. Source
promotion becomes a compiler fallback only, never a runtime path. No new Node
comparison is claimed until this replacement path passes the VJ Blog and
Express correctness gates.

The maintained checked-package invalidation gate now also asserts the runtime
boundary: when `vj run entry.vj` selects a valid adjacent `.vjp`, startup must
not emit `cpp.checked-graph-admission`, `cpp.checked-program-lowering`, or
`cpp.checked-program-admission`. The gate passed after the repository LLVM
build, together with the component product owner check. This proves the
artifact path is no longer rebuilding the checked graph; it does not yet prove
that source-cold compilation has been replaced by a body-complete dependency
package.

Codegraph tracing narrowed the next implementation boundary further: every
`intrinsic.*` module is represented by embedded VJ wrapper source even though
its exported operations already have compiler-owned host identities and stable
ABI contracts. The first body-complete dependency owner will therefore be the
compiler-owned intrinsic package described in
`docs/design/vj-intrinsic-package-owner-2026-10-12.md`. This avoids attempting
to make ordinary `std.*` application wrappers executable without their checked
language bodies.

The intrinsic provider now records explicit exported-name to
`VJCompilerHostIdentity` mappings for the environment, string, bytes, URL,
HTTP, router, JSON, clock, crypto, database, filesystem, and markdown
facilities. The repository build passes with this metadata-only change; the
loader still uses wrapper source until the compiler-owned intrinsic package
publisher and checked-graph owner are implemented.

## 2026-10-12 Intrinsic owner migration boundary

Implemented a compiler-owned intrinsic publication path in `src/module/module.cpp` and the semantic host contract surface. The path parses intrinsic wrapper syntax for source identity, then publishes the checked host contract as the semantic owner and removes the wrapper body from execution lowering. Host identities are now retained in module export metadata and copied through ordinary and package imports.

The publication path is intentionally migration-gated until package alias and namespace re-export bindings carry host identity transitively. Enabling it before that invariant is complete fails the checked execution-instance ownership gate for aliases such as `std.io.writeStdout` and `std.string.intrinsicTrim`. The normal product path therefore remains fail-closed and correct; this is not yet a product performance result.

Validation after the gate was left closed:

- `scripts/maintenance/vj_build.sh` — passed.
- `bash scripts/checks/product/vjblog/check_vjblog_ga.sh` — passed.
- The gate covered package invalidation, dependency cycles, clean-machine runtime, schema lifecycle, worker lifecycle, real HTTP behavior, JWT security, and client builds.

Next owning boundary: carry compiler host identity through package declarations, aliases, namespace members, and re-exports, then enable intrinsic publication only after the checked execution-instance graph accepts the complete application path.

## 2026-10-12 Intrinsic owner cutover completed

The intrinsic owner boundary is now enabled on the ordinary product path. The
root cause was identity loss at the module export boundary: host identities
were present in the compiler-owned contract symbol but were discarded when the
module export table and interface clones were materialized. Imported aliases
then looked like executable VJ callables, so checked execution rebuilt and
admitted wrapper bodies.

The fix makes the export-table synchronization copy host identity from the
canonical semantic symbol, and recovers it from the authenticated intrinsic
provider registry when an interface clone is the active owner. This covers
ordinary imports, package bindings, aliases, namespace members, and re-exports.
No environment gate remains in the product path.

Validation:

- `scripts/maintenance/vj_build.sh` — passed.
- `bash scripts/checks/product/vjblog/check_vjblog_ga.sh` — passed with no
  migration environment variable. This includes clean-machine startup,
  schema/worker lifecycle, real HTTP API behavior, JWT security, package
  invalidation and cycle rejection, and client builds.

The correctness boundary is closed for the intrinsic owner migration. The next
measurement must profile source-cold startup with the completed owner package
and compare only after equivalent workload correctness is preserved.

## 2026-10-12 source-cold follow-up boundary

The intrinsic owner publication is complete for intrinsic modules whose host
contracts have no source imports. Intrinsics whose signatures depend on
canonical stdlib nominals remain on the source semantic lane. An attempted
extension that re-ran semantic analysis to discover those nominal dependencies
was rejected because it increased attributed source-cold semantic cost and
introduced checked-edge duplication. The correct next owner is a body-complete
stdlib package image with authenticated nominal/type dependencies; no second
analysis pass or compatibility edge repair will be retained.

The latest ordinary source profile recorded 33 module-load records with
`36.070 ms` summed semantic time and `60.221 ms` summed load time. These are
nested attribution values, not an additive startup measurement. They are
profiling evidence only; no Node.js comparison was run.
## 2026-10-12 ordinary-run package publication boundary

The ordinary `vj run app.vj` path no longer transfers the live source owner
directly into the product runtime. After source checking, it publishes an
authenticated `.vjp` package and its source manifest, re-admits that package,
and executes only the admitted component. A valid adjacent package is still
admitted before source parsing. The previous source-owner execution handoff is
therefore removed from the ordinary product command; `vj check` and `vj build`
remain the explicit source/build commands.

Evidence:

- `scripts/maintenance/vj_build.sh` completed successfully.
- `bash scripts/checks/product/vjblog/check_vjblog_ga.sh` passed.
- `VJ_ARTIFACT_ROOT=... bash scripts/checks/product/check_vj_checked_package_invalidation.sh`
  passed after the generation publication change.
- Artifact startup trace and command identity are retained in
  `docs/plan/evidence/vj-ordinary-package-publication-20261012/`.

The executable graph admission boundary now rejects declaration-only semantic
interfaces instead of invoking `module_loader_promote_source_interface`. This
removes the last source-reparse fallback from checked executable admission.
Such interfaces remain usable for declaration checking, but they cannot be
treated as executable owners until a body-complete package is available.

`bash scripts/checks/product/vjblog/check_vjblog_ga.sh` still passes after this
strict boundary change. No Node.js comparison was run.
- The same GA gate passed again after physically deleting the retired source
  promotion and rebind implementation from `src/module/module.cpp` and its
  declarations from `include/vj/module.hpp`.
- A source run with `VJ_RUN_USE_ADJACENT_ARTIFACT=0` produced and re-admitted
  `hello.vjp`, executed the same output, and returned zero.
- `git diff --check -- src/main.cpp` passed.
- Publication uses a generation-specific artifact and manifest before the
  shared adjacent names are replaced, so concurrent launches cannot execute a
  different generation from the one they admitted.
- Manifest admission requires exactly one explicit `entry=` record and keeps
  that metadata independent from the source fingerprint records.

This removes the direct source-owner runtime path, but it does not yet prove
source-cold Node.js parity. Source checking still constructs the complete
semantic graph once before publication. The remaining architecture work is a
body-complete dependency package owner for standard-library modules, so that
source checking does not reanalyze their implementation bodies on every cold
launch.

## 2026-10-12 IR source-hydration removal

The last IR-side interface fallback was removed. `ir_builder` no longer calls
`module_loader_reload` to turn a declaration-only interface into a temporary
source implementation. A declaration-only module now fails closed at the IR
boundary with an explicit body-complete-package-owner error. This keeps the
package contract consistent across semantic graph admission and executable
lowering; it does not claim that the standard-library body package is already
implemented.

Validation:

- `scripts/maintenance/vj_build.sh` — passed.
- `bash scripts/checks/product/vjblog/check_vjblog_ga.sh` — passed after the
  removal.
- `rg -n "ir_hydrate_interface_module_for_source|module_loader_reload\\(" \
  src/ir/ir_builder.cpp` — no matches.

The next implementation boundary remains the authenticated body-complete
standard-library package and its executable aggregate owner.

Historical correction: earlier entries in this file describe semantic-pack
source promotion as an implementation result. That path is now retired and
must be read as historical evidence only. The ordinary product path no longer
accepts source promotion; only a body-complete package owner may cross checked
executable lowering.

The installed dependency pack writer and reader now also require an executable
aggregate reference to have the checked `VJCP` package envelope. A file that is
only fingerprinted, without a checked package image, is rejected at pack
production and admission. A direct negative check with a non-package aggregate
was rejected as expected. This is an ownership guard, not a body-complete
package implementation; the real standard-library executable package remains
the next work item.


## 2026-10-12 source-owner execution API retired

The final dead ordinary-product source-owner execution entry was removed from
`engine/cpp/src/cpp_product_compile.cpp` and
`engine/cpp/include/vj/cpp_product_runner.h`. The CLI no longer has a fallback
that can transfer a live semantic frontend directly into runtime; valid
execution ends at the authenticated checked package/component boundary.

Validation:

- `scripts/maintenance/vj_build.sh` passed after removing the API and its
  implementation.
- A source launch and a second adjacent-package launch of
  `examples/demos/hello.vj` both returned zero and produced identical output.
- Repository search found no remaining `vj_cpp_product_run_source`,
  `module_loader_promote_source_interface`, `module_loader_reload`, or IR source
  hydration call sites in the maintained source and C++ engine.

This is a deletion of the obsolete execution owner, not the completion of the
body-complete standard-library package. Source-cold launches still compile the
reachable source graph once when no valid application package exists.

## 2026-10-12 compiler-owned direct standard-library wrapper

The first concrete standard-library package-owner slice is now implemented for
direct wrappers under the configured standard-library root. A wrapper is
accepted only when every exported function forwards its parameters unchanged to
an authenticated compiler host contract with the same arity. The owner removes
the wrapper import declarations from the executable graph, publishes the host
identity and checked signature, and leaves all modules containing real VJ logic
on the normal package path.

Validation:

- `scripts/maintenance/vj_build.sh` — passed.
- A temporary real source program importing `std.bytes` and returning
  `bytes.len(bytes.fromString("a"))` executed through the authenticated checked
  package and returned zero.
- A larger `std.bytes` fixture reached an existing direct-CFG boolean-condition
  limitation in the application body; this is recorded as a separate checked
  lowering limitation, not counted as standard-library-owner success.
- No Node.js comparison was run; the replacement correctness gate is still
  incomplete.

This slice proves the ownership mechanism for one wrapper class. It does not
yet claim that every standard-library module has a body-complete package owner
or that cold startup has reached the target.

## 2026-10-12 checked CFG optional binding

The unified checked CFG now lowers the language's existing `if (let value =
optional) { ... }` form. It evaluates the optional expression once, emits the
canonical `HasValue` operation, unwraps only on the then edge, and binds the
non-nullable checked symbol only in that branch. The outer local environment is
restored for the else edge and after the merge, matching Rust/Swift-style
refutable binding scope.

Validation:

- `scripts/maintenance/vj_build.sh` — passed.
- `tests/fixtures/cppBytesSource.vj` — passed through the authenticated checked
  package and C++ component engine, including `bytes.at` if-let narrowing.
- An empty-bytes `bytes.at` if-let program — passed through the absent branch;
  no eager unwrap occurred.
- `git diff --check` — passed.

This removes one real checked-lowering blocker exposed by the standard-library
owner migration. It is not a performance result and does not change the
remaining package/runtime or Node.js acceptance gaps.

## 2026-10-12 one-pass dependency admission

The ordinary source package session no longer publishes declaration-only
application dependency owners and then reopens their bodies after entry
analysis. Discovery retains the graph, dependency admission checks complete
bodies in the same package session, and the retired
`materialize_deferred_bodies()` owner was removed from the public session API
and implementation. This makes the package boundary explicit and prevents a
second source-body validation loop from remaining in the ordinary path.

Validation:

- `scripts/maintenance/vj_build.sh` — passed.
- Source-cold `examples/demos/hello.vj` — passed through package publication
  and the C++ component engine.
- The full `bash scripts/checks/product/vjblog/check_vjblog_ga.sh` gate passed
  after this final dead-owner deletion, including clean-machine startup, HTTP,
  lifecycle, authentication, and shutdown checks.

This is an architectural deletion and correctness step. It does not establish
Node.js parity or prove that all standard-library modules are body-complete
package owners.

## 2026-10-12 package invalidation no longer hashes every source on startup

The adjacent checked-package path previously parsed a sidecar manifest and recomputed SHA-256 for every reachable source file on every `vj run app.vj` launch. That made source validation a full dependency-tree scan even when the package was unchanged. The manifest is now version 2 and records each source path, byte size, modification timestamp, and publication digest. Startup first compares the recorded file identity metadata; unchanged files are accepted without reopening and hashing their contents, while any metadata change invalidates the package and returns to ordinary source compilation and publication. This follows the normal package-cache design used by mature toolchains: cheap identity checks on the hot path, full reconstruction after invalidation.

Validation:

- `scripts/maintenance/vj_build.sh` passed.
- A source-cold `vj run examples/demos/hello.vj` published a v2 manifest with metadata records.
- A following ordinary launch accepted the adjacent package; the startup trace recorded `package.manifest-validate` at 0.070 ms in that run and proceeded directly to artifact admission.
- This is a startup-path correction, not a Node parity claim. The artifact format still needs a self-contained package certificate before the sidecar manifest can be retired entirely.

## 2026-10-12 source-cold cost attribution after package-path repair

A bounded source-cold trace of `vjblog/api.vj` was captured after the one-pass dependency admission change. The server was started in the background and stopped after the compiler reached the listening phase; the trace was read before termination. The largest measured phases were:

| Phase | Duration |
| --- | ---: |
| checked-program lowering | 86.630 ms |
| package dependency admission | 80.580 ms |
| package discovery | 59.751 ms |
| checked-program admission | 52.112 ms |
| lowering function bodies | 46.901 ms |
| function layout restoration | 37.803 ms |
| artifact file read during the same source publication | 37.166 ms |

Semantic validation itself was only 1.396 ms in the same run. Module-load profiling also showed repeated source parsing and semantic ownership for standard-library wrappers, including `std.httpRouter` (8.743 ms), `std.fs` (3.941 ms), `std.json` (3.702 ms), and `std.db` (4.720 ms), plus their intrinsic owners. This changes the next design decision: the remaining source-cold bottleneck is package construction and standard-library source hydration, not the host implementation language. The correct mature-language direction is a build-produced, authenticated standard-library package owner; adding more CALL_DIRECT or backend-specific shortcuts would leave the repeated package construction intact.

No Node comparison was run. This is phase attribution evidence only.

## 2026-10-12 semantic-package experiment exposed a hydration defect

An application semantic-interface pack was produced from `vjblog/api.vj` and loaded through the explicit package path. The loader authenticated and selected 39 modules; package admission fell from the source-cold dependency path to approximately 0.058 ms. The experiment then failed during entry checking because the restored `std.env` export `get` had no usable semantic type. The failure is reproducible as `Cannot determine type of 'get' in module 'env'`.

This is a package hydration correctness defect, not evidence that semantic packs are unsuitable. The source owner has a valid type; the packed owner restores a synthesized declaration and the qualified-member checker still assumes that declaration can be re-resolved through its source intrinsic imports. The replacement contract must make the authenticated serialized type graph authoritative and must restore host/intrinsic owner links without source re-analysis. Until that gate passes, the pack remains an experiment and no package-path performance claim is accepted.


## 2026-10-12 semantic-package hydration root cause removed

The semantic-interface pack failure was traced to the producer boundary. Public
source declarations in package-indexed modules carry both `BUILTIN` and
`PACKAGE_INDEXED` flags because the package binder seeds their namespace. The
pack writer treated every `BUILTIN` symbol as intrinsic-only and filtered those
exports, so the serialized `std/env.vj` record contained zero symbols. The
consumer then created an empty module and fell back to source declaration
resolution, recreating the startup work the package boundary was meant to
remove.

The writer now filters imported symbols and intrinsic-only builtins, while
retaining package-indexed source declarations. The authenticated type graph is
therefore restored as the owner of `std.env` exports instead of reopening their
source bodies.

Validation:

- Explicit application semantic pack generation — passed.
- `VJ_STDLIB_SEMANTIC_PACK=<pack> vj check vjblog/api.vj` — passed with no
  `std.env` diagnostics.
- `scripts/maintenance/vj_build.sh` — passed.
- `bash scripts/checks/product/vjblog/check_vjblog_ga.sh` — passed.
- `git diff --check` — passed.

The pack path is now correct for this representative application. The next
work is to promote the authenticated package owner into the normal product
startup path and measure source-cold versus published-package startup without
using a special benchmark path. No Node.js comparison is claimed by this
correction.


## 2026-10-12 installed aggregate header and executable-owner gate

The installed semantic-pack producer was also rejecting valid checked artifacts
because its aggregate-header probe read the payload length at byte offset 8.
The checked artifact format stores that field at offset 16 in its 88-byte
header. The probe now reads the actual format and accepts a valid aggregate.

A complete standard-library semantic pack can now be produced against a
checked aggregate. Static checking through that pack succeeds, including
`std.env` and `std.io`. A runtime `vj run` with the same pack still fails closed
with `compilation graph requires a body-complete package owner`. This is the
correct remaining boundary: the pack contains authenticated interfaces and
identifies the aggregate, but the current checked graph does not yet import
executable bodies from that aggregate. It must be solved by connecting the
aggregate's body owner to package admission, not by re-enabling source
promotion.

Validation:

- Checked aggregate plus installed semantic-pack production — passed.
- Explicit semantic-pack static check using `std.env` and `std.io` — passed.
- Runtime attempt rejected declaration-only execution — passed fail-closed gate.
- `scripts/maintenance/vj_build.sh` and `git diff --check` — passed.


The GC component contract now reproduces this package boundary: it publishes a
checked standard-library aggregate, produces the installed semantic pack,
checks the fixture through the pack, then runs source and artifact contracts
with the body-complete product path. `VJ_ARTIFACT_ROOT=<debug-root>
scripts/checks/language/check_vj_gc_component_contract.sh` passes.


## 2026-10-12: executable package boundary design

The remaining startup/runtime root cause is now specified as a missing executable package linker. The semantic pack is correctly static-only; its declarations cannot own runtime bodies. The current component runtime still uses one local function-index space and requires caller/callee frame layouts to share one `CheckedComponentProgram` owner. This is why authenticating an aggregate file alone cannot remove source admission.

The replacement design is recorded in `docs/design/vj-cross-package-executable-linking-2026-10-12.md`. It introduces stable package/type/function identities, authenticated body stores, relocation records, and one `CheckedLinkedProgram` owner shared by all execution tiers. The five strategies remain tiers over that image rather than separate package graphs.

This is a design boundary, not a performance result. No new Node.js comparison is claimed. The next implementation gate is a one-root/one-body-complete-dependency linker with direct-call relocation and owner-lifetime/GC validation.


The first implementation seam now exists in `engine/cpp/include/vj/checked_linked_program.hpp`. It introduces authenticated package/function identities and publication-time relocation validation without changing the old runtime owner. The header rejects duplicate package/body identities and any call relocation whose caller or target lacks a body owner. This is intentionally an identity/validation seam; product execution is not claimed until the linker materializes frame, root-map, and operation tables from it.


The ordinary checked execution artifact now publishes version 10 linked metadata. Its section records a stable package identity, every local executable function identity, and authenticated direct-call relocations; the decoder validates the section before source tables are admitted. The semantic-pack aggregate owner check accepts this new artifact version. The GC source/artifact contract passed after the change. This is the first artifact-level owner record, not yet the cross-package linker: the scheduler still consumes the legacy single-component owner until linked frame/type tables are introduced.


The artifact boundary now carries and authenticates the first linked metadata section (VJCP version 10). The package identity is derived from the stable checked-table section; the decoder rejects metadata whose package identity does not match those sections. Function owners and direct-call relocations are validated before table admission. The semantic-pack owner guard was updated to recognize version 10. Full build, linked metadata identity regression, and `check_vj_gc_component_contract.sh` all pass.


The authenticated linked metadata is now retained by `CheckedComponentProgram` during artifact restoration instead of being discarded after decode. This establishes the owner lifetime needed for the future cross-package scheduler path while preserving compatibility for older artifacts. Full guarded build and the GC source/artifact contract pass after the owner injection.


Direct-call publication and execution now carry stable `CheckedFunctionId` fields alongside the local index. Artifact-backed direct sites are rejected if caller or target is absent from the authenticated linked metadata, and scheduler/frame handoff validates through `resolve_direct_target()` before entering a callee. The local index remains an internal lookup only. Build and GC artifact contract passed after this change.


Pending managed-call boundaries now retain the authenticated target `FunctionId`. Scheduler and frame handoff validate that identity before entering a callee, including the suspend/resume path. This prevents a stale or foreign local index from being accepted after a call boundary. Full guarded build and GC source/artifact contract pass.


Indirect and closure execution now validate authenticated body ownership when selecting a plain function value or borrowing a closure target. Static indirect/closure sites retain caller/target identity fields, and selection rejects a function value that is only a local index without a linked body owner. Full guarded build and GC component contract pass.


A multi-package `CheckedLinkedProgram` closure owner now validates and freezes package/function identity sets transactionally. It accepts multiple authenticated metadata sections, rejects duplicate package or function identities, validates relocations against the complete closure, and exposes stable body lookup. This is an identity closure only; it deliberately does not claim executable table merging until type/function relocation is implemented.


The first executable-table prerequisite is now implemented in `checked_type_graph_linker.hpp`. It rebases package-local type words, child edges, nominal arguments, and roots into one owned graph and returns explicit per-package remaps. Invalid edges and roots fail before publication. The relocation regression passed. Nominal unification remains intentionally explicit rather than guessing that same-shaped package types are equal.

The next executable-table prerequisite is now implemented in
`checked_program_tables_linker.hpp`. It relocates function identities and
direct/closure targets, global and capture ranges, initializer and entry
indices, canonical type words, host-anchor node indices, and literal pools
into one catalogue. Duplicate host anchors are accepted only when the linked
graph proves them equivalent; conflicting anchors fail closed. The standalone
program-table relocation check passed, and the guarded C++ build passed. This
is still a linker seam, not product integration: the scheduler remains on the
single-component owner until the linked catalogue is adopted by publication.

The type linker now also rebases package-local nominal declaration IDs before
graph admission. Without this rebase, independently compiled packages could
reuse the same local declaration number and be silently treated as one nominal
type. A cross-package nominal-isolation check passed after the fix.

The table linker now rejects incomplete package catalogues before copying any
rows, including mismatched function, global, capture, name, and entry counts.
This keeps linking a publication gate rather than a best-effort merge.

Stable call relocations now include the caller instruction identity. The
metadata codec writes version 2 records while retaining version 1 decoding for
existing artifacts. `CheckedProgramTablesLinker::link_closure` maps package
function identities to the concatenated function table and patches verified
cross-package direct calls only when opcode, argument count, and signature
match. A cross-package relocation check passed; product scheduler adoption is
still the remaining integration gate.

Artifact loading now retains the immutable linked metadata in both the loaded
artifact result and the component owner through shared ownership. This keeps
the authenticated package identity available for a later linker or tier
promotion instead of losing it at the restore boundary. The guarded build and
GC source/artifact contract passed after the ownership fix.

Artifact component restoration now freezes a `CheckedLinkedProgram` closure
owner from that metadata. The component exposes the immutable closure for
future scheduler/linker integration, and restoration fails if package/body
identity validation cannot be frozen. This is the first runtime-owner use of
the linked package contract; the scheduler still needs to consume the closure
directly for full product migration.

The component runtime now consumes that frozen closure for direct-call target
resolution, indirect function selection, closure borrowing, and managed-call
handoff validation. These paths no longer authorize a local index from the
metadata object alone. The guarded build and GC source/artifact contract pass;
cross-package table publication remains the next integration step.

Relocation admission now rejects duplicate `(caller package, caller symbol,
caller instruction)` identities both within one artifact and while merging a
closure. A later record can no longer silently overwrite an earlier target.
The guarded build and GC source/artifact contract still pass after this
fail-closed change.

The frozen closure now binds every stable `CheckedFunctionId` to its linked
function-table index before freezing. Runtime target resolution returns that
authenticated mapping instead of trusting a local index supplied by a call
site. The guarded build and GC source/artifact contract pass after this
change.

The closure index owner rejects unbound bodies, duplicate identity bindings,
and conflicting index assignments. A standalone closure-index validation
passed, and the product build/GC contract remain green.

An ordinary adjacent-package `vj run examples/demos/hello.vj` smoke run also
completed successfully after the closure-index binding change, exercising
artifact restore and the component scheduler through the normal product path.

`CheckedSourceProgram::publish_linked_packages` is now the canonical high-level
publication API for independent package tables. It performs closure
authentication, type/function relocation, and semantic publication as one
transaction, so future product callers cannot expose a partially linked table
or create a second publication path. The existing single-package product path
continues to pass the build and GC component contract.

The linked metadata is now retained on the published `CheckedSourceProgram` and
automatically inherited by `CheckedComponentProgram::freeze`. The high-level
linked publication path therefore carries the authenticated closure all the
way into runtime restoration instead of dropping it between semantic
publication and component construction. Build, GC contract, and ordinary hello
application smoke execution passed after this change.

Runtime package selection now comes from the frozen `CheckedLinkedProgram`
itself. Metadata is used only while decoding and constructing the owner; direct
calls, indirect calls, and closure validation no longer query a second package
identity source. The guarded build and GC component contract pass after this
cleanup.

The component no longer retains a second metadata owner after closure
construction. Metadata is consumed at the publication boundary and the frozen
`CheckedLinkedProgram` is the sole runtime identity owner. Build and GC
component contract validation pass after this removal.
## 2026-10-12 — Single-Package Identity Is Now Persisted at Publication

The source publication path now creates authenticated linked metadata before a
checked program becomes executable. The metadata contains a deterministic
package identity derived from the canonical entry path, one stable body
identity for every published function, and one validated relocation for every
direct call. It is passed through the publication transaction and therefore is
retained by the checked artifact and the frozen component owner.

This closes a previously incomplete boundary: the linker and component runtime
already understood stable identities, but ordinary source publication could
omit them and leave the component without an authenticated package owner. The
runtime now receives the same ownership proof for source-published and
artifact-restored programs. Cross-package identities remain an explicit future
linking input; the current product path is intentionally a verified single
package until that input is wired into product publication.

Validation completed after the change:

- `scripts/maintenance/vj_build.sh` passed.
- `scripts/checks/product/check_vj_checked_package_invalidation.sh` passed.
- `scripts/checks/language/check_vj_gc_component_contract.sh` passed.
- `git diff --check` passed.

This is an ownership and correctness milestone, not a Node.js performance
claim. Product-level five-tier coordination and source-cold startup evidence
remain open.

## 2026-10-12 — Static Direct Calls No Longer Re-read Dynamic Function Values

The component execution loop previously loaded the `FUNCTION_ID` value at
every `CALL_DIRECT`, compared it with the statically admitted target, and only
then selected the already-frozen direct call site. That duplicated a dynamic
call check on a static edge. Direct-call admission now authenticates the target,
signature, argument shape, and site index once; execution checks only the
bounded frozen site index and enters the managed/native call path. `FUNCTION_ID`
remains available for closures and indirect calls, where it is semantically
required.

The guarded build, checked-package invalidation contract, GC/component contract,
and `git diff --check` all pass after this change. No throughput or latency
improvement is claimed until an equivalent product workload is measured after
the complete replacement correctness gate.

## 2026-10-12 — Startup Attribution After the Package Cutover

A fresh source-cold `hello.vj` run now attributes its work without a hidden
cache path: parsing took 2.578 ms, semantic analysis 6.521 ms, checked lowering
2.521 ms, and checked-program admission 0.782 ms. The run then published and
executed its authenticated package successfully.

The next launch used the adjacent checked package and emitted no source parse,
semantic analysis, graph admission, or lowering phases. Its measured trace was
4.848 ms to startup end. Artifact file read was 0.390 ms, table decoding was
0.435 ms, function-layout restoration was 0.406 ms, and component runtime
construction remained below 0.2 ms per phase. These are attribution results
for the small hello workload, not Node.js parity evidence or a representative
HTTP claim.

The source-cold path is therefore dominated by semantic analysis, while the
warm path is dominated by artifact restoration rather than execution-graph
reconstruction. The next architectural task is to apply this same published
package boundary to the real Express-shaped and VJ Blog package workloads
before any new cross-language benchmark is issued.

## 2026-10-12 — Express-Shaped Startup Attribution

The maintained `benchmarks/http/vjExpressBenchmarkServer.vj` was run through
the ordinary source path until its real listener became ready. Source-cold
startup reached `listener.ready` at 74.976 ms and `startup.end` at 99.584 ms.
The largest attributed phase was semantic analysis at 20.554 ms, followed by
checked lowering at 7.471 ms and checked-program admission at 3.262 ms. Package
discovery and dependency admission were below 0.1 ms and are not the current
root cause.

The next launch used the adjacent checked package and reached `listener.ready`
at 14.488 ms and `startup.end` at 37.138 ms. It performed no source parsing,
semantic analysis, graph admission, or lowering. Artifact file read took
1.748 ms, table decoding 2.058 ms, function-layout restoration 1.439 ms, and
host/runtime binding stayed below 0.4 ms per phase.

This confirms the same architectural split on a real HTTP workload: source
cold is dominated by semantic compilation; artifact startup is dominated by
transport and runtime restoration. These measurements are VJ-only attribution
evidence. They do not establish Node.js parity or throughput acceptance.

## 2026-10-12 — Semantic Cost Belongs to Repeated Standard-Library Checking

Semantic detail profiling on the same source-cold Express-shaped run shows that
the application file itself is not the main semantic cost. The checked source
owners for `std.string`, `std.url`, and `std.httpRouter` were all rechecked in
the same invocation; their validation records covered 50/34, 163/77, and
370/137 expressions/statements respectively. The application owner covered
130/35 expressions/statements. The aggregate semantic phase was 20.683 ms,
while package discovery and dependency admission together stayed below 0.1 ms.

An explicit semantic-interface pack reduced the observed semantic phase to
1.861 ms, but publication correctly rejected the result because an
interface-only owner cannot cross the executable package boundary. This is
useful root-cause evidence: the mature-language solution is a body-complete,
published standard-library package or linked executable package, not a
declaration-only shortcut. The next design work must make that package
boundary executable and authenticated before it can replace source checking.

## 2026-10-12 — External Package Linking Is the Required Next Boundary

An authenticated standard-library aggregate was built and paired with its
semantic pack. Allowing its declaration-only modules to pass graph admission
was intentionally rejected after validation exposed the missing contract:
the application checked CFG still needs the dependency package's stable
function identities, nominal declaration ownership, checked enum constructor
signatures, and executable function tables. Without those tables, the first
cross-package call (`std.httpRouter.serve`) has no valid program identity
owner. This is the exact failure mode of a partial adapter and is not a
candidate implementation.

The semantic-pack format now persists checked enum constructor signatures
(version 13), so closed nominal types such as `JsonValue` retain complete
checked metadata after relocation. The production boundary remains fail
closed until a linker imports that metadata together with the aggregate's
checked execution tables. No performance claim is made from this experiment.

## 2026-10-12 — Package Identity Is Stable Across Source and Artifact Publication

The source compiler publishes a package identity from the canonical package
owner. Artifact encoding previously replaced that identity with a hash of the
serialized tables, while artifact decoding expected the replacement hash.
That made a source package and its artifact different package owners and would
prevent authenticated dependency relocation. Artifact publication now carries
the already-published linked package identity; table serialization remains an
integrity input, not a second package identity. A hello checked artifact was
written, decoded, and executed successfully after the change.

Cross-package function and type table linking is still incomplete. The next
implementation must attach dependency tables to the same linked closure and
rewrite external call sites through stable function identities before the
ordinary source path can accept an installed standard-library package.

The lowering boundary now has an explicit external-function identity input.
When a dependency package is linked, its stable function indices can be
provided to checked execution-instance discovery and CFG lowering; local and
external calls then share one identity map instead of using a second dynamic
lookup path. The current product does not populate this input yet, so the
standard-library aggregate remains fail-closed until its tables and
relocations are attached in the same transaction.


## 2026-10-12: Product Package Linking Boundary

The product compiler now accepts an explicitly configured published dependency
artifact through `VJ_STDLIB_BYTECODE_AGGREGATE`. When present, it loads the
authenticated dependency package, maps imported function symbols to stable
package-local identities, lowers only the application-owned graph, and links
application and dependency tables through `CheckedProgramTablesLinker`.
Cross-package call relocations are authenticated by caller identity, target
identity, signature, argument count, and async shape. Missing, duplicate, or
incompatible package metadata fails closed; there is no source-owner fallback.

This is the first product-level connection for the stable package boundary. It
was initially opt-in while the aggregate owner was being proven; the native
install now produces the package from the installed CLI and standard-library
source tree. The normal source path remains fail-closed when no compatible
package is present. The next implementation gate is to exercise
Express-shaped imports through this linker.

### Follow-up boundary findings

The first linked aggregate build exposed two linker defects and one remaining
ownership gap. Package-local signature words must be checked against the target
package before comparing relocated linked type identities; the linker now does
that. Source lowering also needs a fixed external identity range while body
discovery is in progress; external references now publish into that range and
are translated during package metadata construction. Standard-library bodies
are excluded from the application lowering candidate set when an authenticated
aggregate is configured.

A current aggregate built with `VJ_PACKAGE_ALL_FUNCTIONS=1` now passes package
construction and reaches application lowering. A hello application still
fails closed on the imported `print` owner, proving that host/intrinsic callable
ownership is the next required boundary. This is useful root-cause evidence:
the remaining failure is not repeated IR construction in the application; it is
an unowned callable contract between host functions and the published package.

The aggregate integration is not yet promoted to the default product path. The
current representative hello build still rejects an imported `objectGetString`
identity during CFG lowering even though the dependency package contains the
body. This identifies a remaining symbol-identity mismatch (the imported
binding and the aggregate declaration are not represented by the same source
pointer); the correct fix is declaration-level package symbol resolution, not
another call-site special case. Until that owner map is implemented, the
aggregate path remains explicitly configured and fail-closed.

### Multi-package artifact closure verified

The linked product path now survives artifact publication and reload. A current
stdlib aggregate plus `examples/demos/hello.vj` was compiled into one linked
program, serialized with multi-package owner metadata, reloaded through the
ordinary artifact reader, and executed successfully with the expected complete
output. The linker now relocates both direct calls and function-value identities;
the component owner binds package-local bodies to the final concatenated table
and authenticates call sites by their resolved package identities.

This proves the package boundary for the current two-package product shape. It
does not yet prove Express or VJ Blog coverage, nor does it establish the
performance gate. The remaining work is standard aggregate discovery and
coverage of all host/intrinsic callable owners before making this path the only
ordinary source launch path.

### Standard aggregate discovery

The C++ product compiler now discovers the authenticated standard-library
execution aggregate from the normal artifact root/install layout, while still
accepting explicit build output paths for controlled package production. It
tries `VJ_ARTIFACT_ROOT/stdlib.vjp`, `VJ_ARTIFACT_ROOT/stdlib/stdlib.vjp`, and
the installed `stdlib/stdlib.vjp` locations. Every candidate is still checked
against the current producer identity and artifact integrity before it can
participate in lowering or linking.

This removes the requirement for a product invocation to carry a special
linking selector when the release bundle contains the standard aggregate. If
no valid aggregate is present, the compiler remains fail-closed and does not
silently treat a declaration-only semantic pack as executable code.

### Native install package production

The guarded native install now invokes the installed `vj` image to produce
`stdlib/stdlib.vjp` and `stdlib/stdlib.vjsi` from the same standard-library
source tree. Stale files from an older executable are removed before
production. Release staging accepts only these two exact package names at the
stdlib root and copies them when the target CLI could be executed during the
build. This ties package compatibility to the producer executable instead of
rebuilding imported standard-library bodies during every ordinary source run.

### Product-path closure and dynamic call ownership

The standard aggregate now contains the modules required by the VJ Blog API
and migration programs (`env`, `io`, `json`, `jsonValue`, `httpRouter`,
`clock`, `httpRouterTypes`, `httpTypes`, `string`, `http`, `fs`, `db`, and
`crypto`). Both production artifacts build through the linked package path.

The compiler-free native artifact startup check now passes for VJ Blog, including
readiness and graceful shutdown. The fixes removed three old single-package
assumptions from the product boundary: closure ownership now uses the published
function identity, indirect calls no longer require the static target pointer,
and HTTP config/task signatures are compared by authenticated structure across
package-local type graphs. These are boundary fixes, not benchmark-only paths.

The remaining performance gate is intentionally still open. We have not run a
new Node comparison because the replacement correctness gate has only now
closed for the representative VJ Blog native startup path; Express coverage,
steady request correctness, and the ordinary source launch matrix still require
their own evidence.

### Stable cross-package nominal identity

Cross-package Express execution exposed a deeper identity defect. The linker
was rebasing every package's declaration-local nominal IDs, so the same
authenticated declaration could become two runtime types after package
composition. This was visible with `JsonValue`: callable signatures and result
metadata described the same source declaration but carried different linked
identities after artifact reload.

The linker now assigns authenticated declarations a deterministic identity
derived from defining module, declaration name, and declaration offset before
relocation. Package-local IDs remain a fallback only for records without
authenticated source provenance. This keeps the identity stable through link,
serialization, reload, and re-admission, including recursive declarations.

The guarded build passes, VJ Blog API artifacts build, and compiler-free VJ
Blog native startup still passes. The Express source path now reaches the
listener and the JSON echo route passes; the dynamic `/api/items/:id` route
still fails its response contract, so the complete replacement correctness gate
is not closed. No new Node comparison has been run.

### Linked literal relocation

The remaining Express failure was traced with a focused ordinary `vj run`
program. Array elements from `std.string.split` were correct, but a string
literal from the application package was resolved against the dependency
package's literal pool. The linker concatenated literal pools without
relocating `STRING_CONSTANT` immediates, so `"\\n"` became a previous-package
literal. This is a package-link relocation defect, not a route algorithm or
runtime-language defect.

The linker now authenticates each literal index against its source package and
adds that package's literal base while composing the linked program. The
representative HTTP contract now passes for both source and checked-program
lanes, including dynamic parameters, JSON success and error responses, method
errors, headers, and shutdown. VJ Blog API build/startup, GC component
contract, middleware contract, and package-cycle rejection also pass. No Node
comparison has been run; the performance gate remains open until the broader
replacement correctness matrix is complete.

### Non-HTTP worker lifecycle ownership

The VJ Blog publish worker exposed a product-boundary lifecycle bug. The
component session conservatively selected the HTTP coordinator whenever the
linked program contained any HTTP host literal, including unreachable stdlib
HTTP bodies. A worker with no HTTP effect therefore entered a `New` coordinator
state and SIGTERM attempted an HTTP drain before a listener existed.

The product boundary now follows the entry function's reachable direct-call
graph when deciding whether to create an HTTP coordinator. Non-HTTP async
workers use the standalone scheduler cancellation path, while a shutdown that
arrives before an HTTP listener opens follows the ordinary close contract.
The VJ Blog publish-worker loop now passes source and checked-program lanes,
including due-post publication, timer cancellation, and clean SIGTERM exit.

The full VJ Blog GA gate now passes after this lifecycle correction. It covers
native build, package invalidation and cycle rejection, clean-machine runtime,
schema recovery, worker source/program lanes, host effects, real public API
HTTP behavior, JWT security, client build parity, and the Linux container
substitute. This closes the current VJ Blog correctness matrix for the unified
package/runtime path. It is still not a performance result and does not permit
new Node comparisons until the progress table has current equivalent workload
measurements.
## 2026-10-12: Installed aggregate owners cross the checked graph

The checked compilation graph now represents an authenticated installed
aggregate as an external executable owner. Its semantic interface remains
available for name and type binding, but it does not create a source
`SemanticAnalyzer`, enter the source initialization list, or trigger source
body hydration. Calls continue through the aggregate loaded by the C++ product
compiler and its authenticated relocation table.

Evidence from the current Debug component build:

- `scripts/maintenance/vj_build.sh` passed.
- `vj run examples/demos/hello.vj` passed through the authenticated checked
  package and component engine.
- `scripts/checks/runtime/check_vj_http_representative_contract.sh` passed for
  source and checked-program execution, invalid JSON, route errors, headers,
  and shutdown.
- The full VJ Blog GA gate passed after the owner change.

This closes the graph admission failure for installed aggregate interfaces. It
does not yet prove the final Node.js startup or steady-state performance
threshold; those measurements remain pending until the complete correctness
matrix and current artifact identities are archived.

## 2026-10-12: Package invalidation authenticates content

Adjacent checked-package reuse now validates the recorded SHA-256 for every
source entry in addition to size and modification time. A matching timestamp
or file length can no longer make changed source appear compatible with an old
published package. A producer-identity mismatch remains a hard failure for
direct artifact launches; rebuilding the VJ Blog API and migration artifacts
with the current executable restored the native artifact startup gate.

Evidence:

- `npm --prefix vjblog run build:api` rebuilt both checked artifacts.
- `scripts/checks/product/vjblog/check_vjblog_native_artifact_startup.sh` passed
  with compiler-free startup and graceful shutdown.
- `scripts/checks/runtime/check_vj_http_representative_contract.sh` passed.

The package publication path is now content-authenticated, but the complete
source-cold versus artifact startup and Node.js performance comparison remains
open.
## 2026-10-12: Stable aggregate publication boundary verified

Standard-library aggregate production now refuses to consume an installed
aggregate while producing the replacement. This prevents stale executable
owners and nominal identities from crossing generations. Installed aggregate
nominal declarations are authenticated from their persisted semantic symbol
table, so application signatures can use types such as `std.httpTypes.Request`
without rehydrating the retired source owner.

The canonical HTTP benchmark completed with two rounds at concurrencies 1, 4,
and 16, using the ordinary source and checked-program lanes plus the Node.js
control. All responses passed status, body, and keep-alive validation. The raw
report is retained at
`docs/plan/evidence/2026-10-12-stable-package-boundary/http-benchmark-releasefast.json`.
This is validation of the package-boundary repair from before the hot-tier
change; the post-change report below supersedes it for current performance.

## 2026-10-12: Hot trace preparation moved off the execution thread

The unified component tier owner previously built a trace plan synchronously
when a function crossed the promotion threshold. That made request execution
pay optional compiler work and could start one trace build for every hot
function in the same request cohort. Trace promotion now schedules immutable
plan construction in the tier owner and publishes it atomically; the
typed-slot interpreter or native baseline remains the valid fallback while the
plan is pending. Explicit trace preparation remains synchronous for deliberate
AOT/test preparation.

ReleaseFast rebuilt successfully. A VJ-only HTTP source run passed response,
header, keep-alive, and shutdown validation after the change. The tier trace
recorded asynchronous publication; no new Node comparison is used for this
change. Background tier work is now admission-limited to two concurrent jobs,
so a hot request cohort cannot create an unbounded compiler thread burst.

The post-change HTTP comparison is archived separately at
`docs/plan/evidence/2026-10-12-hot-tier-background/http-benchmark-releasefast.json`.
It covers two rounds at concurrency 1, 4, and 16 with 400 validated requests
per round. Express-shaped source and checked-program lanes remain within the
initial two-times startup, p95, CPU, and throughput thresholds for this
workload. This qualifies only the current Express-shaped HTTP workload;
VJ Blog, mixed writes, installation, memory, and full language acceptance are
still open or unknown.

## 2026-10-12: D14K evidence separates request execution from source admission

A one-round diagnostic run of the pinned D14K/v1 VJBlog read workload completed through the ordinary product entry point. The run validated 620 responses for each control, including status, body, headers, database immutability, and process-group cleanup. Evidence is archived at `docs/plan/evidence/2026-10-12-vjblog-d14k-diagnostic-v3/`.

| Control | Ready and first valid response | Throughput | p95 | CPU per response | Peak RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| VJ source | 35.068 ms | 228.597 req/s | 157.602 ms | 8.891 ms | 76,333,056 B |
| Node worker control | 82.694 ms | 229.994 req/s | 163.274 ms | 8.720 ms | 130,727,936 B |
| Node synchronous control | 67.357 ms | 124.934 req/s | 237.568 ms | 7.941 ms | 98,025,472 B |

This is diagnostic evidence, not final goal acceptance: it is one round, read-only, and source-cold. It shows that the former CALL_DIRECT and host-language implementation hypotheses do not explain this workload's request gap. The remaining architecture work is to make the immutable package boundary the normal lifecycle, measure artifact-hot startup separately, and add the representative write and mixed workload before making a product-level claim.

The D14K harness now excludes its own evidence directory, Git metadata, and CodeGraph lock files from input identities. Missing inputs are reported as an invalid experiment instead of crashing during finalization.

## 2026-10-12: D14K mixed lifecycle evidence

A reduced but real D14K/post-lifecycle diagnostic completed through the ordinary
source and explicit checked-program artifact paths. Each lane validated ten
writer lifecycles, 280 lifecycle/read responses, persistence and revision
invariants, graceful shutdown, and process-group cleanup. Evidence is archived
at `docs/plan/evidence/2026-10-12-vjblog-mixed-diagnostic/`.

| Control | Ready and first valid response | Throughput | all-request p95 | CPU per response | Peak RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| VJ source | 30.480 ms | 726.083 req/s | 18.605 ms | 1.977 ms | 55,640,064 B |
| VJ checked artifact | 35.725 ms | 668.639 req/s | 19.775 ms | 2.232 ms | 56,082,432 B |
| Node worker control | 84.089 ms | 602.922 req/s | 22.880 ms | 2.129 ms | 114,982,912 B |
| Node synchronous control | 76.310 ms | 538.338 req/s | 29.602 ms | 1.814 ms | 84,951,040 B |

This is diagnostic evidence, not final acceptance: one round, reduced writer
and reader counts, and no long-run variance estimate. It does establish that
writes, background lifecycle work, artifact loading, and shutdown are using the
same product contract and are not showing the earlier multi-fold request gap.
The remaining acceptance work is the full multi-round matrix, ordinary package
installation, and independent verification of all five coordinated tiers.

## 2026-10-12: Three-round full D14K mixed matrix

The full configured mixed matrix ran for three rounds with four writers, 100
lifecycle cycles per writer, twelve readers, and 100 repetitions per reader.
All four controls passed 168,000 validated responses in total, including
lifecycle state transitions, revision rows, public reads, database invariants,
and graceful process-group shutdown. Evidence is archived at
`docs/plan/evidence/2026-10-12-vjblog-mixed-r3/`, including an input archive for
the deterministic D14K dataset and the Darwin observer.

| Control | Mean ready/first valid | Mean throughput | Mean all-request p95 | Mean CPU/response | Mean peak RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| VJ source | 33.074 ms | 786.400 req/s | 53.746 ms | 1.877 ms | 57,802,752 B |
| VJ checked artifact | 29.851 ms | 785.099 req/s | 53.317 ms | 1.869 ms | 57,436,843 B |
| Node worker control | 86.986 ms | 652.784 req/s | 64.645 ms | 1.770 ms | 144,474,112 B |
| Node synchronous control | 75.865 ms | 627.219 req/s | 55.986 ms | 1.572 ms | 102,722,219 B |

The first acquisition exposed an evidence-lifecycle defect: temporary external
inputs were deleted after execution, so the original final identity check could
not prove reproducibility. The deterministic inputs were regenerated, archived
inside the evidence directory, and the final report now records `passed` and
`inputsUnchanged`. The benchmark scripts also exclude evidence, Git metadata,
and CodeGraph locks from their input sets and report missing inputs cleanly.

This closes a three-round mixed-workload diagnostic, not the overall goal. The
remaining gates are longer variance runs, independent five-tier product traces,
installation/release validation, and the complete language/platform matrix.

## 2026-10-12: Five-tier evidence audit

The retained ordinary HTTP tier trace at
`docs/plan/evidence/cpp-tier-feedback-http-20261012T174349Z/tier-trace.jsonl`
shows one typed-slot fallback (the default execution tier), one native-baseline
publication, 34 feedback-driven JIT publications, and 19 asynchronous trace
publications on the same immutable checked program. This is direct product-path
evidence for the first four coordinated mechanisms and their fallback behavior.

The same trace contains zero `cpp.component-tier.native-optimized-published` and
zero `cpp.component-runtime.aot` events. Native optimized publication and the
whole-program AOT package mode therefore remain explicitly unverified; their
interfaces and internal tests do not count as completion evidence. The next
implementation target is a real product-level AOT package contract that stores
or admits its prepared representation without recompiling the whole program at
ordinary artifact startup.

## 2026-10-12: Authenticated AOT package mode

AOT is no longer an unobservable internal boolean. Checked program artifacts now
carry an authenticated mode flag in version 11 of the component image. The
loader returns that mode, the CLI accepts `--aot`, and ordinary source and
artifact launches pass the authenticated selection into the component runtime.
A normal artifact remains non-AOT and does not enter the AOT preparation phase.

ReleaseFast and three product checks passed:

- `vj build --aot --emit program ...` followed by `vj run artifact` emitted
  `cpp.component-runtime.aot` and completed successfully.
- A normal checked artifact completed without `cpp.component-runtime.aot`.
- `vj run --aot source.vj` published, re-admitted, and executed an authenticated
  AOT package.

Evidence is archived at
`docs/plan/evidence/2026-10-12-aot-package-mode/`. This closes the package-mode
selection and authentication gap, but not the final AOT performance claim:
the current runtime still eagerly emits native code at AOT admission; native
machine code is not yet persisted in the artifact. That is the next AOT design
boundary, along with a real native-optimized publication trace.

## 2026-10-12: AOT publishes the optimized tier without duplicate compilation

A whole-program AOT admission now publishes its already compiled immutable
native catalog as `NativeOptimized` in the same tier owner. This avoids a second
compile and preserves one checked-program identity and one code lifetime for
baseline fallback, optimized execution, and AOT mode.

A fresh ReleaseFast AOT artifact run emitted both
`cpp.component-runtime.aot` and `cpp.component-tier.native-optimized-published`,
then completed the ordinary product execution. Evidence is retained in
`docs/plan/evidence/2026-10-12-aot-package-mode/`. The remaining AOT limitation
is unchanged: machine code is generated at admission and is not yet persisted
inside the package.


## 2026-10-12: Ordinary CLI HTTP comparison for the AOT package

The maintained Node/VJ HTTP benchmark now includes an `aot` lane. It builds the
AOT package once with the public `vj build --aot --emit program` command and
starts each round with ordinary `vj run <artifact>`. The lane validates the same
HTTP status, response bodies, JSON handling, keep-alive behavior, and process
lifecycle as the source and checked-artifact controls. It is not a benchmark-only
entry point.

The two-round, 400-request matrix at concurrencies 1, 4, and 16 passed every
validated request. Evidence is archived at
`docs/plan/evidence/2026-10-12-aot-http/report-full.json`.

| Runtime | Concurrency | Ready/first valid | Throughput | p95 | CPU/response |
| --- | ---: | ---: | ---: | ---: | ---: |
| Node Express | 1 | 93.476 ms | 8,077.5 req/s | 0.194 ms | 0.100 ms |
| VJ source | 1 | 93.753 ms | 10,422.6 req/s | 0.143 ms | 0.038 ms |
| VJ checked artifact | 1 | 89.763 ms | 11,814.4 req/s | 0.133 ms | 0.025 ms |
| VJ AOT artifact | 1 | 92.928 ms | 11,540.5 req/s | 0.142 ms | 0.050 ms |
| Node Express | 4 | 94.626 ms | 18,492.6 req/s | 0.389 ms | 0.075 ms |
| VJ source | 4 | 90.787 ms | 35,656.8 req/s | 0.228 ms | 0.025 ms |
| VJ checked artifact | 4 | 88.740 ms | 28,463.7 req/s | 0.290 ms | 0.025 ms |
| VJ AOT artifact | 4 | 93.004 ms | 34,360.5 req/s | 0.245 ms | 0.025 ms |
| Node Express | 16 | 100.370 ms | 18,775.8 req/s | 1.333 ms | 0.088 ms |
| VJ source | 16 | 90.569 ms | 35,593.0 req/s | 1.053 ms | 0.025 ms |
| VJ checked artifact | 16 | 89.743 ms | 34,217.7 req/s | 1.125 ms | 0.025 ms |
| VJ AOT artifact | 16 | 89.212 ms | 35,278.9 req/s | 0.946 ms | 0.025 ms |

The result confirms that the authenticated package boundary removes the repeated
source compilation from ordinary artifact startup. AOT startup remains within
the same process-spawn band as Node and the checked artifact; its trace records
about 3.4--3.8 ms to listener readiness, including the current AOT admission
step. This is evidence for the package boundary, not a claim that persistent
native code storage is complete. The next design target remains serializing and
validating the prepared native representation so AOT startup does not regenerate
machine code in every process.


## 2026-10-12: Serialized-code loading foundation

The direct-code owner now has a byte-oriented `admit_serialized` path. It
validates relative function ranges and AArch64 patch bounds, copies immutable
code bytes into a fresh executable allocation, applies fixed-width pointer
patches while the mapping is writable, registers unwind metadata, and publishes
entries only after the allocation is complete. ReleaseFast built successfully,
and an AOT HTTP smoke run still passed its authenticated AOT and optimized-tier
trace checks.

This is the loader foundation only. The artifact encoder and emitter still need
to produce typed relocation records and a native image section; until that is
implemented, AOT admission continues to generate code with asmjit.


## 2026-10-12: Native image persisted and loaded without asmjit

The AOT package now contains a version-12 authenticated native image. The
emitter records operation, operation-batch, and CFG-transfer relocation sites;
no process address is serialized. Ordinary artifact admission resolves those
semantic indexes against the loaded checked program, applies patches through
`DirectCodeMemory::admit_serialized`, registers unwind metadata, and publishes
the optimized tier. A fresh hello artifact run recorded zero
`cpp.component-baseline.compile.*` events.

Evidence is archived at
`docs/plan/evidence/2026-10-12-persistent-native-image/summary.json` and
`native-image.trace.jsonl`. The artifact was version 12 with AOT flag 1, the
native image relocation phase completed, optimized publication completed, and
the program output contract passed.

A two-round, 400-request ordinary HTTP matrix at concurrency 1, 4, and 16 also
passed all response checks for Node, VJ source, VJ checked artifact, and VJ AOT
artifact. The raw report is
`docs/plan/evidence/2026-10-12-persistent-native-image/http-report.json`.

| Runtime | Concurrency | Ready/first valid | Throughput | p95 | CPU/response |
| --- | ---: | ---: | ---: | ---: | ---: |
| Node Express | 1 | 94.131 ms | 7,866.3 req/s | 0.194 ms | 0.100 ms |
| VJ checked artifact | 1 | 89.260 ms | 9,991.0 req/s | 0.133 ms | 0.038 ms |
| VJ AOT artifact | 1 | 89.370 ms | 11,502.8 req/s | 0.146 ms | 0.038 ms |
| Node Express | 4 | 93.993 ms | 18,887.4 req/s | 0.365 ms | 0.075 ms |
| VJ checked artifact | 4 | 90.436 ms | 33,617.0 req/s | 0.266 ms | 0.025 ms |
| VJ AOT artifact | 4 | 92.393 ms | 32,697.3 req/s | 0.248 ms | 0.025 ms |
| Node Express | 16 | 98.603 ms | 19,195.6 req/s | 1.344 ms | 0.088 ms |
| VJ checked artifact | 16 | 90.730 ms | 34,843.0 req/s | 1.165 ms | 0.025 ms |
| VJ AOT artifact | 16 | 90.895 ms | 36,179.6 req/s | 0.955 ms | 0.025 ms |

The attempted post-change D14K mixed rerun is not accepted as performance evidence: VJ source, VJ artifact, and Node synchronous controls passed, but the Node worker control failed during startup with `OperationalError('unable to open database file')`. The failure is retained at `docs/plan/evidence/2026-10-12-persistent-native-image/d14k-rerun-failure.json`; the partial matrix was not published as a passing result.

This closes the repeated native-code generation gap for the AOT package. It
does not close the complete language goal: VJ Blog multi-round acceptance, all
platforms, and the remaining semantic and standard-library coverage still need
current evidence.

## 2026-10-12: Ordinary checked packages hydrate the native baseline

The native image is now a property of every version-12 checked package, not an
AOT-only section. AOT still controls optimized-tier publication, while an
ordinary package publishes the same hydrated image as its native baseline.
This separates package reuse from tier policy and removes baseline code
generation from ordinary artifact startup.

The ordinary package smoke evidence is archived at
`docs/plan/evidence/2026-10-12-ordinary-native-package/`. It used the public
`vj build --emit program` and `vj run <artifact>` commands. The non-AOT package
was version 12 with flag 0, completed native-image relocation, produced the
required program output, and recorded zero baseline compilation events during
artifact admission.

The same boundary now passes a VJ Blog product smoke using the public
`npm run build:api`, migration artifact, and ordinary `vj run <api.vjp>` path.
The health response was validated as HTTP 200 with the expected `status: ok`
body. The API trace recorded native-image relocation and zero baseline compile
events; no AOT mode was enabled. Evidence is archived at
`docs/plan/evidence/2026-10-12-vjblog-native-package/summary.json`.

The product startup gate also passed with the same artifacts: ready health,
compiler-free startup, and graceful SIGTERM shutdown. Its command and result
are retained beside the API evidence as `startup-check-command.txt` and
`startup-check-result.txt`.

The VJ-only tier gate then drove the same API package through a real health
request. Its trace recorded native-image admission, promotion enablement, 21
native promotions, 21 JIT publications, and 11 trace publications. The AOT
optimized publication is covered by the independent native-image trace. The
combined result is retained as `tier-summary.json`; this is tier integration
evidence, not a Node.js performance comparison.

The source-cold VJ Blog HTTP correctness gate also passed with adjacent-package
reuse explicitly disabled. It validated health readiness and recovery, public
post reads, request IDs, security headers, 404/400/405 errors, and CORS
preflight behavior through the real listener. The command and result are
retained as `source-http-check-command.txt` and `source-http-check-result.txt`.

Additional VJ Blog correctness gates passed with adjacent-package reuse
disabled: real-listener JWT authentication and mutation coverage, schema
lifecycle bootstrap/idempotence/recovery, and asynchronous filesystem/crypto
host effects. The machine-readable gate record is
`docs/plan/evidence/2026-10-12-vjblog-native-package/correctness-gates.json`.
The same record now includes publish-worker scheduling/idempotence and the
database/timer/SIGTERM cancellation loop gate.

## 2026-10-12: database effect boundary replaces Task-shaped read path

The confirmed remaining database cost was not the C++ or Rust implementation
language. Read-only health probes were represented as `Task` values even when
the current owner could safely execute them synchronously. That forced task
allocation, pending-state registration, wake and drain, and frame resumption
for each query.

The replacement adds the explicit `queryDatabaseSync` host contract and
`std.db.querySync`. It performs owner, capability, read-only admission, and
rooted row publication in one synchronous boundary. Writes, transactions, and
the existing `query` API remain asynchronous. VJ Blog `/health` now uses the
sync contract. ReleaseFast rebuilt the compiler and runtime, and the real
`check-vjblog-api-http` gate passed after rebuilding the ordinary API artifact.

This validates the boundary and product semantics; it is not a Node.js
performance claim. The next root-cause step is to apply the same effect split
to representative public read handlers only after their individual correctness
contracts pass, then capture a fresh equivalent profile.

## 2026-10-12: synchronous managed calls complete inline host effects

The native direct-call profile showed that some synchronous helpers were still
falling back solely because their body contained an allocating but
owner-synchronous host operation. A new non-destructive frame probe lets the
same-owner managed-call path complete an admitted inline host effect without
creating another scheduler boundary. Unsupported effects still fall back;
asynchronous functions and external effects retain their suspension contract.

ReleaseFast rebuilt successfully. The rebuilt VJ Blog ordinary artifact passed
the real public HTTP correctness gate, including readiness recovery, response
contracts, errors, headers, and CORS. No Node.js comparison or performance
claim was made from this change.

A 100-request diagnostic profile then recorded 5,413 native direct calls and
274 fallbacks. All 274 fallbacks were asynchronous targets (reject reason 3);
no synchronous managed-call fallback appeared in that sample. This confirms the
new boundary split for the sampled workload. It is diagnostic evidence only,
not a Node.js performance result. The remaining direct-call design work is the
explicit async continuation contract, not more synchronous-call special cases.

## 2026-10-12: async fusion prototype rejected by the task-shape contract

A direct async-call fusion prototype was tested against the real migration
path. It failed with `call result shape differs` because an async call's
published result is a producer-owned `Task`, whereas a callee frame returns
its underlying value. The prototype was removed rather than weakening the
shape check or adding an adapter. ReleaseFast and the real VJ Blog HTTP gate
were rerun successfully after restoration. The next async redesign must
introduce an explicit producer/continuation representation before changing
frame ownership; this experiment is not a performance result.

## 2026-10-12: fused continuation contract

The async boundary is now specified as a producer contract rather than a
synchronous frame transfer. `result_shape` remains the published `Task<T>`;
`completion_shape` remains the fulfilled `T`. The planned owner-local fusion
will publish the Task and advance the caller first, execute the child frame in
the same job owner, settle the producer on child return, and retire only the
child frame. It will not call `finish_call` or copy a completion value into a
Task-shaped receiver. Admission is limited to a checked direct call followed
only by its Await; other async calls retain the existing scheduler path until
this contract is implemented and verified.

## 2026-10-12: owner-local async continuation implemented

Checked direct async calls marked for continuation fusion now keep their child
frame and producer in the existing job owner. The caller publishes the
Task-shaped result and advances before the child runs. Child settlement uses
`completion_shape`; the previous root-only producer restriction now accepts the
actual deepest producer frame. The rejected synchronous `finish_call` shortcut
is not used.

ReleaseFast passed. The rebuilt migration, representative public API HTTP gate,
async route dispatch/contract checks, and VJ Blog async route success,
rejection, and abort cleanup gate passed. No performance result is claimed from
these correctness gates.

## 2026-10-12: indirect async continuation coverage

Authenticated indirect async calls with an immediately consumed Task now use the
same owner-local producer representation, including explicit closure capture
installation. Native indirect callables and other indirect shapes retain their
normal host or scheduler boundaries. ReleaseFast, the public API HTTP gate,
and the async route success/rejection/abort gate passed after this change.

## 2026-10-12: async boundary accounting

Component diagnostics now distinguish fused owner-local continuations from
independent scheduler children. Six ordinary route-boundary samples recorded
252 fused entries/completions and 60 scheduler children. The raw profile,
summary, and commands are archived in
`docs/plan/evidence/2026-10-12-async-owner-fusion/`. This identifies the next
investigation population without making a performance claim.

The target-attributed sample narrowed the remaining scheduler children to
`httpPolicies::applyApiPolicies` (58), `publicHealthRoutes::healthResponse`
(59), `publicPostListRoutes::handlePosts` (67), and `httpRouter::dispatch`
(377). The target profile is archived beside the boundary profile. The next
step is to inspect why these indirect handler calls do not satisfy the exact
Task-receiver/suspend-terminator admission rule.

## 2026-10-12: tail async return fusion

The remaining scheduler children were traced to middleware and route wrappers
that directly returned an async child Task. Their terminator was `RETURN`, so
the earlier `SUSPEND`-only admission rule excluded them. Fusion now accepts
both direct await and direct tail return. The owner-local producer settles the
child before the parent returns its published Task.

The fresh diagnostic profile recorded 52 fused entries and completions with
zero independent scheduler children, including functions 58, 59, 67, and 377.
ReleaseFast, the public API HTTP gate, async route success/rejection/abort, and
async route dispatch/contract checks all passed. This remains diagnostic and
correctness evidence, not a Node.js performance result.

## 2026-10-12 concurrent database admission finding

The retained HTTP workload exposed a separate product-level root cause. The `/health` route used two `db.querySync` calls per request while the runtime opened a fixed two-connection SQLite pool. Under concurrency four, synchronous admission returned `SQLite pool has no available connection`; the HTTP coordinator converted that execution failure into a generic 500 response. Mature server runtimes queue database work behind the pool instead of rejecting an otherwise valid request. The route now uses the existing asynchronous `await db.query` path, so database admission is queued and completion remains scheduler-owned.

A focused concurrency-four run with 20 validated requests passed after this change. A longer run then exposed a SIGSEGV in `ComponentValueAccess::publish_reference`: the execution frame vector reallocated during a nested native direct call while a borrow retained a reference to a frame-owned layout. The frame stack now uses `std::deque<Record>` for stable record addresses, and `ComponentValueAccess` owns snapshots of the admitted layout/reference domains instead of referencing mutable frame members. A retained concurrency-four run with 100 requests completed with 100 validated HTTP responses and no crash.


The post-fix Node comparison is retained at `docs/plan/evidence/2026-10-12-tail-fusion-baseline/vjblog-node-comparison-deque-domain.json`. It contains three validated pairs at concurrency 1 and three at concurrency 4. The sample gate remains incomplete because it requires ten qualified pairs; the data is diagnostic only. At concurrency 4, median VJ throughput was 10,961.8 requests/second versus Node 8,191.5 (1.304x VJ/Node), while median startup was 103.7 ms versus 67.2 ms (1.544x). At concurrency 1, median throughput was 3,852.0 versus 4,630.1 (0.889x), and median startup was 106.5 ms versus 66.9 ms (1.605x). These figures do not close the product goal.

## 2026-10-12: authenticated package boundary

The ordinary launch path now has a stable product boundary. A valid adjacent
`.vjp` package is admitted by its complete source manifest and executed without
source parsing, semantic admission, or program lowering. If any reachable
source changes, manifest validation fails closed and the source compiler
rebuilds and republishes a new generation atomically. The product check
`check_vj_checked_package_invalidation.sh` passed two dependency mutations and
confirmed that an explicitly run old `.vjp` remains immutable.

The checked-program VJ Blog lane was measured separately from the deliberate
source-cold lane. Three validated pairs per concurrency produced median startup
ratios of 0.457x Node at concurrency 1 and 0.456x at concurrency 4. Throughput
ratios were 0.876x and 1.160x respectively. The sample count is below the ten
qualified-pair acceptance gate, so the values are diagnostic only. This closes
the earlier ambiguity about whether the benchmark was paying source compilation
for a packaged launch; it does not close the mainstream-language goal.

## 2026-10-12: ordinary source command package gate

The formal acquisition used the real `vj run vjblog/api.vj` command with
adjacent package discovery enabled. Every qualified VJ round selected
`Checked package`; no explicit `.vjp` command was substituted. Ten interleaved
pairs at concurrency 1 and ten at concurrency 4 passed response, header,
lifecycle, and execution-path validation.

The concurrency-one medians were 27.3 ms startup, 4,580.4 requests/second,
0.349 ms p95 latency, and 48.4 MB RSS against Node's 64.7 ms, 5,328.9
requests/second, 0.295 ms, and 77.0 MB. The concurrency-four medians were
26.8 ms, 11,078.9 requests/second, 0.694 ms, and 48.1 MB against Node's 59.9
ms, 9,555.8 requests/second, 0.868 ms, and 77.0 MB. The medians satisfy the
initial two-times threshold. One concurrency-one VJ outlier reached 52.2 ms
startup and 2,055 requests/second; stability and additional representative
workloads remain open. Evidence: `docs/plan/evidence/2026-10-12-ordinary-packaged-run/`.

## 2026-10-12: source-cold duplicate-owner removal

Source-cold tracing showed that the fallback compiled and admitted one owner,
then serialized and immediately restored a second owner before execution. The
CLI now freezes the compiled source once, executes that in-memory component,
and publishes the reusable package concurrently. This removes the duplicate
artifact read/restore path from first launch while preserving authenticated
package reuse for later launches.

The formal source-cold acquisition passed ten pairs at each concurrency. Median
startup ratios are 0.949x Node at concurrency 1 and 0.963x at concurrency 4;
throughput ratios are 0.856x and 1.190x; p95 ratios are 1.215x and 0.803x; RSS
ratios are 1.209x and 1.209x. CPU-per-response remains marked unstable because
the current 0.1 ms measurement granularity produces median ratios of 1.75x and
1.5x with maxima of 3x. This is the next measurement-quality and runtime-cost
boundary; the overall VJ goal remains open until CPU stability and additional
representative workloads are qualified.

## 2026-10-12: ten-round checked-artifact D14K acquisition

After rebuilding `vjblog/api.vjp` with the current ReleaseFast executable, the
ordinary checked-artifact lane completed ten interleaved rounds at concurrency
16 with 1,550 validated responses per round and unchanged database inputs.
The first attempt was rejected and retained because the old artifact was
produced by an incompatible executable; it was not included in the result.

Evidence: `docs/plan/evidence/2026-10-12-vjblog-d14k-artifact-r3/`.

| Metric | VJ artifact median | Node sync median | VJ/Node | VJ range |
|---|---:|---:|---:|---:|
| Ready and first valid response | 30.191 ms | 83.174 ms | 0.363x | 29.365--51.183 ms |
| Throughput | 117.750 req/s | 121.119 req/s | 0.972x | 90.274--121.163 req/s |
| p95 latency | 253.497 ms | 241.610 ms | 1.049x | 246.096--375.316 ms |
| CPU per validated response | 8.326 ms | 8.133 ms | 1.024x | 8.137--9.647 ms |
| Peak RSS | 74.5 MiB | 94.7 MiB | 0.787x | 69.1--76.5 MiB |

All ten VJ and ten Node rounds passed response, header, lifecycle, process,
and database invariants. This closes the ten-round artifact lane for this
workload at the initial threshold; it does not close the full production
matrix or the overall goal.

## 2026-10-12: package-closure caller authentication guard

The unified package closure is now fail-closed when authenticating direct
relocations. If a package-local target is present while the direct site lacks a
caller package/function identity, resolution rejects the site instead of
skipping both closure validation and the legacy validator. `make release` and
the complete `scripts/checks/product/vjblog/check_vjblog_ga.sh` gate passed
after the change. This is a correctness repair; it does not change the
Node.js performance scoreboard.

## 2026-10-12: non-async mature-runtime mechanism map

The replacement design now assigns each non-async subsystem to a mature
mechanism instead of treating V8 as the model for the whole language. Go export
data and Rust fingerprints define lazy package interfaces and invalidation;
LLVM ThinLTO summaries define scalable cross-package linking; Rust and Swift
ownership rules define borrow and copy boundaries; HotSpot and LuaJIT define
tier promotion and deoptimization; V8, JVM, and Go collection strategies
define root and reclamation contracts; Rust `Result` and Go `context` define
typed host failure and cancellation. The design records the mechanism, the VJ
rule, and the evidence required for each boundary in
`docs/design/vj-tiered-package-runtime-2026-10-11.md`.

This is an architecture decision, not a performance result. The next
implementation gate is to apply the package-interface and ownership rules to
the ordinary Express-shaped and VJ Blog product path, then verify invalidation,
GC roots, and tier fallback before acquiring new cross-language measurements.

## 2026-10-12: package invalidation now always authenticates source content

The ordinary adjacent-package path previously treated source size and
nanosecond modification time as sufficient and reserved SHA-256 validation for
an environment-controlled strict mode. That left a correctness hole for a
same-size edit with a preserved timestamp and exposed a benchmark-only fast
path. Package reuse now verifies every recorded source digest on every launch;
the artifact decoder also computes its own content digest instead of trusting a
manifest-provided shortcut. The strict environment switch and its associated
measurement branch are no longer part of the product path.

Validation:

- `make release` passed.
- `VJ_BIN=<current ReleaseFast binary> bash scripts/checks/product/check_vj_checked_package_invalidation.sh` passed.
- The invalidation gate rejected two dependency mutations and preserved the
  rebuilt artifact identity.

This strengthens package correctness and may add measurable startup work. The
next performance measurement must quantify that cost in the ordinary source
command rather than reintroducing an unauthenticated shortcut.

## 2026-10-12: startup trace duration semantics corrected

The checked value-layout restore trace was publishing node, resource, and child
offset counts through the duration field. A small artifact therefore appeared
to spend 485 ms and 81 ms in layout restoration even though those values were
counts. The invalid events were removed; duration fields now contain elapsed
time only.

A fresh ReleaseFast trace of the ordinary hello path reports:

| Lane | Startup elapsed | Package manifest validation | Artifact digest |
| --- | ---: | ---: | ---: |
| Source-cold | 15.427 ms | not applicable | not applicable |
| Adjacent checked package | 3.259 ms | 0.095 ms | 0.444 ms |

This makes subsequent startup attribution trustworthy. The values are a small
workload trace, not Node.js parity evidence.

## 2026-10-12: post-authentication VJ Blog correctness gate

The complete `scripts/checks/product/vjblog/check_vjblog_ga.sh` gate was rerun
after mandatory source and artifact digest validation and the trace correction.
It passed the native build, release boundary, package invalidation, package
cycle rejection, clean runtime, schema lifecycle, publish worker and loop,
host effects, real HTTP API, JWT security, and Linux container checks.

This confirms that content-authenticated package reuse and truthful startup
telemetry did not regress the ordinary VJ Blog product path. It does not close
the five-tier or Node.js performance gates.

## 2026-10-12: coordinated tier lifecycle gate

The focused `make check-vj-component-tiers` gate passed after the package and
trace changes. It exercised one immutable checked program through the typed-slot
fallback, native baseline, AOT publication, native optimized publication,
feedback promotion, trace preparation, asynchronous JIT publication, product
session execution, interleaved roots, terminal failure, and retained managed
results. The test passed without creating a second checked-program owner.

This proves the shared-owner lifecycle contract at the component test boundary.
It does not yet prove that every tier is selected by the ordinary Express and
VJ Blog workloads under production feedback, so product-level tier selection
evidence remains open.

## 2026-10-12: Express-shaped product tier selection

A diagnostic run used the ordinary `vj run benchmarks/http/vjExpressBenchmarkServer.vj`
source path with 30 validated HTTP requests, one connection, and no Node.js
control. The retained trace is
`docs/plan/evidence/2026-10-12-express-tier-selection/`.

After `listener.ready`, the real product session emitted
`cpp.component-tier.promotion-enabled`, 20 native-promotion events, 20
asynchronous JIT publications, and 9 trace publications. Per-function native
baseline compilation events followed the feedback threshold, and all 30
responses passed the existing status, body, header, and keep-alive checks.

This closes the previous gap between tier lifecycle unit coverage and an
Express-shaped product path for source execution. It is diagnostic evidence,
not a Node.js comparison or a claim that all VJ Blog routes have identical tier
coverage.

## 2026-10-12: VJ Blog database-backed tier selection

The same diagnostic was repeated against the ordinary source launch of
`vjblog/api.vj`, using a copied database and the real `/health` HTTP route. All
30 validated responses returned HTTP 200, the server shut down through the
normal signal path, and stderr remained empty. The retained trace is
`docs/plan/evidence/2026-10-12-vjblog-tier-selection/`.

The VJ Blog product path emitted one promotion-enable event, 21 native
promotions, 21 asynchronous JIT publications, and 11 trace publications after
startup. This demonstrates tier selection across a database-backed application
with the same scheduler, host effects, and checked package owner used by the
real product. It is still diagnostic evidence: the full route matrix,
long-run variance, and Node.js comparison remain separate gates.

## 2026-10-12: VJ Blog D14K read-path tier coverage

The pinned D14K/v1 public-read workload was replayed through the ordinary
source launch of `vjblog/api.vj` without a Node.js control. Three passes over
all 31 independent oracle cases produced 93 validated responses, including
successful, invalid-input, and not-found cases. Every response matched the
oracle body and required headers; the database remained unchanged and the
server shut down cleanly.

The retained trace is
`docs/plan/evidence/2026-10-12-vjblog-d14k-tier-selection/`. It recorded one
promotion-enable event, 69 native promotions, 72 asynchronous JIT
publications, and 31 trace publications. This extends tier evidence from
`/health` to the real read/query and error-handling paths. It remains diagnostic
and does not replace the full multi-round Node.js performance acquisition.

## 2026-10-12: non-async mature-runtime rules made explicit

The replacement design now records the non-async mechanisms required alongside
the V8/Node-style resumable async contract: Rust/Go-style semantic
fingerprints, stable nominal identities, one LLVM-like canonical CFG, HotSpot
and V8-style promotion with baseline deoptimization, Rust/Swift ownership and
borrowing, precise GC roots, typed failure propagation, bounded I/O admission,
content-authenticated package loading, and truthful phase telemetry. Each rule
has one owner, one invalidation boundary, and one acceptance obligation; a
second runtime, value model, frame layout, or selector is not an acceptable
optimization. This is a design constraint, not a performance result.

## 2026-10-12: current staged VJ Blog installation boundary

The clean-machine onboarding check had a harness defect: it passed an externally
staged candidate binary while retaining the checkout's canonical artifact root.
That mixed two package generations and produced a false closure-relocation
failure. The check now accepts an explicit staged root and uses it consistently
for the candidate binary and standard-library/package lookup; the normal
canonical-root path remains guarded by `require_root.sh`.

The current ReleaseFast component-runtime package was staged outside the build
root and the current VJ Blog package was copied into a clean temporary project.
Ordinary `vj run` migration and API initialization passed, including schema
creation and runtime directory setup. Evidence is archived at
`docs/plan/evidence/2026-10-12-current-installed-vjblog/`.

This closes the current macOS ARM64 clean-machine onboarding correctness gap
for the staged package. It does not close installed performance, public
request-scoped cancellation, other platforms, or formal release acceptance.

## 2026-10-12: staged installation performance diagnostic

The current producer was staged immediately before a ten-pair VJ Blog source
comparison against the Node control, using 300 validated requests at
concurrency 1 and 4. Every response passed the ordinary status, body, header,
database, and shutdown contracts.

At concurrency 1, startup, p95, CPU, memory, and throughput were within the
initial thresholds (median VJ/Node ratios: startup `0.809x`, throughput
`0.616x`, p95 `1.454x`, CPU `1.690x`, RSS `1.230x`). At concurrency 4, startup
and RSS passed, while throughput, p95, and CPU were marked unstable (median
ratios `0.577x`, `1.474x`, and `1.917x`). The staged installation therefore
has valid diagnostic evidence but does not yet qualify installed performance.
The exact report is
`docs/plan/evidence/2026-10-12-current-installed-vjblog/vjblog-installed-fresh-source-node-r10-300.json`.

## 2026-10-12: installed concurrency-4 cost attribution

A paired diagnostic run used the current staged component-runtime package and
the Node equivalent with 300 validated requests at concurrency 4. VJ and Node
load-generator CPU were similar, while VJ server CPU was about 100--110 ms per
round versus 50--60 ms for Node. The excess therefore belongs to server-side
execution rather than the HTTP client or its event loop.

The VJ trace recorded about 37 native promotions, 37 JIT publications, and 17
trace publications in each measured round while requests were active. This is
the next causal experiment boundary: promotion work is a confirmed concurrent
cost candidate, but the trace alone does not prove it is the sole cause. The
request-level summary is archived at
`docs/plan/evidence/2026-10-12-current-installed-vjblog/install-c4-diagnostic/root-cause-summary.json`.
No performance score is claimed from this diagnostic.

The causal controls then separated admission from steady execution. Turning
off the existing HTTP feedback controller left VJ near 3.3k requests/second
and 100--110 ms server CPU, so that controller is not the dominant cause. A
checked-program artifact launch raised VJ to about 3.9--4.0k requests/second
and reduced server CPU to 70--80 ms, but the result still did not establish
the `0.5x` throughput floor against Node at concurrency 4. Source admission
is measurable, while the remaining gap belongs to artifact execution and
runtime/tier work. The diagnostic controls and reports are retained under
`docs/plan/evidence/2026-10-12-current-installed-vjblog/install-c4-diagnostic/`;
they are not acceptance scores.

## 2026-10-12: artifact execution still crosses hot-tier boundaries

The checked-program lane was repeated with request-span diagnostics and tier
tracing at concurrency 4. It still published 37 native promotions, 37 JIT
publications, and 17 trace publications per round. Server CPU was 70--80 ms
for 300 responses, compared with 40--50 ms for the Node control; client CPU
remained similar. The artifact removes a measurable source-admission cost but
does not remove runtime hot-tier work.

This narrows the next owning boundary to promotion scheduling and compiled
frame execution. The evidence does not justify deleting tiers or declaring
promotion causal yet; a diagnostic control that suppresses promotion must be
added only with an explicit runtime contract and then compared through the
same ordinary artifact path.

## 2026-10-12: JIT owner duplication removed at the owning boundary

Static inspection of the tier owner found that every hot function created its
own `ComponentBaselineCode` through `prepare_jit(function)`. Each owner held
the same immutable checked program, a separate executable-memory manager,
function catalog, and async lifetime, so function-level feedback multiplied
program-level compiler state. The resulting trace of one JIT publication per
hot function was evidence of duplicated ownership, not evidence of distinct
compiled programs.

The tier owner now keeps one JIT code catalog per checked program. Feedback is
still tracked per function, and code remains lazily emitted per entered
function, but all JIT entries share one authenticated catalog, memory owner,
and compilation future. This follows the compilation-unit code-cache model
used by mature runtimes and removes the duplicate owner boundary without
adding a benchmark selector or changing the fallback semantics.

The component-tier correctness gate passed after this change. No new Node.js
performance score is claimed yet; the next measurement must verify that the
publication count and server CPU improve on the ordinary installed artifact
path while preserving response, lifecycle, cancellation, GC, and shutdown
contracts.

## 2026-10-12: shared JIT catalog confirmed by product diagnostic

After rebuilding the ReleaseFast runtime and the VJ Blog native artifacts, the
ordinary source lane was exercised with 300 validated requests at concurrency
4 for two paired rounds. Diagnostic tracing showed exactly one
`jit-published` event per process, while preserving 37 native function
compilations and 17 trace publications. The earlier diagnostic had shown 37
JIT publications per round for the same checked program. This confirms that
the duplicated program-level JIT owner was the actual ownership defect and
that the fix is active in the product path, not only in a unit fixture.

Every response, required header, database effect, and shutdown contract passed.
The raw diagnostic is archived at
`docs/plan/evidence/2026-10-12-current-installed-vjblog/install-c4-diagnostic/jit-owner-r1/`.
Because tier tracing and request diagnostics were enabled, its throughput and
CPU values are evidence of behavior and publication counts only, not a new
Node.js performance score. The next owning boundary is now function-level
native emission and trace construction; it must be measured independently
before another redesign.

## 2026-10-12: current VJ-only dispatch profile after JIT ownership fix

The ordinary source lane was then run without tier tracing or request
diagnostics, using two rounds of 300 validated requests at concurrency 4. All
600 responses passed the body, header, database, and shutdown contracts. The
current VJ process used 70--80 ms CPU per round and reached 6,843 and 8,075
requests/second; these are VJ-only observations and are not Node.js ratios.

The cost profile confirms that the remaining execution cost is still the
dispatch layer: dispatch accounted for 32.7--38.1 ms of the measured process
CPU, while the explicit call phase accounted for 2.8--3.0 ms. The execution
volume was 15,086 native runs and 16,344 direct-call attempts per round, with
15,382 direct completions and no direct fallbacks. This rules out the removed
JIT-owner duplication as the remaining request bottleneck and supports the
existing synchronous-stack decision: the next architectural change must reduce
native turn and frame-dispatch volume, rather than add more target validation
or tier selectors.

## 2026-10-12: rejected in-turn validation shortcut

One implementation experiment routed the already authenticated synchronous
child through an `advance_in_turn` entry that skipped the public handle and
execution-identity checks. The focused component gate passed, but the ordinary
VJ-only profile remained unchanged: 15,086 native runs, 16,344 direct-call
attempts, 15,382 direct completions, and approximately 32 ms of dispatch CPU
in both rounds. The shortcut was removed. This negative result proves that
the repeated validation prologue is not the dominant cost; the replacement
must change child-frame execution and native turn granularity itself.

## 2026-10-12: non-async runtime research and managed-call attribution

The next synchronous-stack design is now explicitly grounded in mature runtime
mechanisms rather than another `CALL_DIRECT` special case. Rust and Swift
ownership, Go's growable goroutine stack, JVM/V8 logical frames and
interpreter-to-optimized transitions, LLVM's single canonical CFG, and
LuaJIT/HotSpot guarded side exits are recorded as the applicable non-async
rules in `docs/design/vj-synchronous-stack-and-boundary-architecture-2026-10-11.md`.

The native cost profile now records `nativeManagedFrameActivations` and its
function-target histogram at the owning call boundary. This distinguishes the
remaining synchronous population that still re-enters the generic managed
frame executor from async scheduler children and from already completed native
linear calls. `make check-vj-component-tiers` passed after the instrumentation.

This is diagnostic evidence, not a performance result. The architectural
bottleneck remains the generic managed-frame re-entry for synchronous direct
calls. The next implementation must replace that owner with a canonical
SyncStack frame executor that can invoke a checked callee in the current job,
while returning to the scheduler only for suspension, blocking or allocating
host effects, cancellation, shutdown, failure, or deoptimization.

## 2026-10-12: managed synchronous-call target population identified

A rebuilt ReleaseFast ordinary VJ Blog source run with 100 validated public-read
requests at concurrency 4 recorded 3,088 `nativeManagedFrameActivations` out of
5,012 direct calls. The largest targets were `publicPostListRoutes::text` (720),
`publicHealthRoutes::integer` (307), `publicHealthRoutes::countFrom` (243),
`string::fromInt` (238), `db::query` (106), and
`json::stringifyValue` (79). The raw profile and method are archived under
`docs/plan/evidence/2026-10-12-current-installed-vjblog/install-c4-diagnostic/managed-target-r1/`.

All 100 responses and headers validated and shutdown was clean. The run had
client diagnostics enabled and is therefore not a performance score. The
population is now concrete enough to implement the SyncStack owner against
real application and standard-library frames instead of guessing from aggregate
`CALL_DIRECT` counts.

## 2026-10-12: native execution separated from dispatch overhead

The component cost profile now has a nested `native` phase around the actual
`ComponentBaselineCode::run` call. On the rebuilt ordinary VJ Blog source
lane, 100 validated public-read requests at concurrency 4 recorded 10.762 ms
of native execution across 5,085 native runs, 4.564 ms of dispatch scope, and
0.918 ms of call-phase work. The raw profile is archived under
`docs/plan/evidence/2026-10-12-current-installed-vjblog/install-c4-diagnostic/dispatch-phase-r1/`.

This attribution corrects the earlier interpretation of dispatch as a single
scheduler bottleneck. The largest measured cost is now the generated native
execution itself; the next root-cause step is to split that scope into checked
instruction work, host helper work, and frame/context setup before selecting a
SyncStack rewrite.

## 2026-10-12: native entry overhead isolated

A second ordinary VJ Blog diagnostic added exclusive `nativePrepare` and
`native` phase scopes. With 100 validated public-read requests at concurrency 4,
5,085 native entries consumed 0.551 ms in frame/context preparation and
10.358 ms in the generated native entry itself; dispatch was 5.232 ms and the
call phase was 0.851 ms. The raw profile and method are archived under
`docs/plan/evidence/2026-10-12-current-installed-vjblog/install-c4-diagnostic/dispatch-phase-r2/`.

Because phase scopes subtract nested host scopes, this isolates the dominant
cost as repeated tiny native entries rather than validation or frame setup. The
next SyncStack implementation must reduce native-entry count by executing
same-job synchronous callees in the current native turn. This remains
VJ-only diagnostic evidence and is not a Node.js performance result.

## 2026-10-12: native phase attributed to checked function turns

The native phase scopes now carry the active checked function identity. A
repeated ordinary source-lane diagnostic (100 validated public-read requests,
concurrency 4) recorded 5,085 native entries, 11.144 ms exclusive native CPU,
0.583 ms native preparation, 7.069 ms dispatch, and 0.903 ms call phase. The
public request callback (`<lambda>`, function 286) accounted for 18.786 ms of
its function turn CPU. Evidence is archived under
`docs/plan/evidence/2026-10-12-current-installed-vjblog/install-c4-diagnostic/dispatch-phase-r3/`.

This is still VJ-only diagnostic evidence. It confirms the high native-entry
population as the next architectural target, while leaving the useful body
work and entry overhead to be separated by the SyncStack implementation and
its before/after profile.

## 2026-10-12: native entries are fine-grained

The native control now records the consumed native instruction budget. On the
same ordinary VJ Blog source lane (100 validated public-read requests,
concurrency 4), 5,085 native entries executed 144,047 budgeted instructions,
an average of 28.33 instructions per entry. The run also recorded 3,088 managed
synchronous frame activations and 5,012 direct calls. Evidence is archived under
`docs/plan/evidence/2026-10-12-current-installed-vjblog/install-c4-diagnostic/native-instruction-r1/`.

This is the first direct evidence that the native-entry population is
genuinely fine-grained rather than merely a large count of long-running bodies.
The canonical SyncStack/native-turn redesign is now testable with two concrete
invariants: native entry count should fall, while total admitted instruction
work and host-effect results remain equivalent.

## 2026-10-12: optimized-tier ownership audit

The current `ComponentExecutionTiers::prepare_native_optimized` publishes a
second `ComponentBaselineCode` over the same immutable checked program. It
changes code ownership and compilation timing, but it does not produce an
optimized checked CFG, inlining plan, or distinct native lowering. This explains
why the native-entry diagnostic remains fine-grained after optimized promotion:
the advertised optimized tier still executes the baseline call ABI.

This is a design defect, not a reason to add another selector. Mature runtimes
separate baseline code from optimized code through a new lowering with guarded
inlining and deoptimization metadata. VJ must either implement that real
optimized owner or keep the tier explicitly unavailable; publishing a second
baseline owner is not accepted as optimization evidence.

## 2026-10-12: JSON host boundary removed from the native request path

The component JSON parser now uses a bounded two-phase contract: it parses and
counts the exact managed demand before publishing `JsonValue`, then hands off
only when the heap cannot admit that demand. `json.parseValue` and
`json.isValid` use the authenticated inline host owner. In a fresh Express
source-lane run with 100 validated requests at concurrency 4, all 101 JSON host
calls completed inline; native host handoffs and native managed-frame
activations were both zero. Evidence:
`docs/plan/evidence/2026-10-12-express-json-boundary-r1/`.

This removes one confirmed scheduler boundary without changing route behavior.
The run is VJ-only and does not establish Node.js parity. The next execution
cost target remains fine-grained native entry and same-job synchronous call
execution; asynchronous activation continues to follow the separate V8-style
task and continuation contract.

## 2026-10-12: artifact tier work moved behind warm-up

The ordinary checked-program Express artifact lane now enables native
promotion only after the validated-response warm-up threshold. In the R3 trace,
artifact admission reached the scheduler at 3.66 ms, the listener was ready at
6.49 ms, and application-ready time was 113.03 ms. Promotion began at
176.60 ms, after readiness, rather than during artifact admission. Evidence:
`docs/plan/evidence/2026-10-12-express-artifact-start-r3/`.

This confirms the startup critical path is separated from optional tier
publication. Explicit cancellation and draining of optional tier workers at
shutdown remains incomplete; the shutdown tail is tracked separately from
application-ready startup.

## 2026-10-12: captured indirect closures no longer hand off native turns

The current VJ Blog artifact profile isolated 170 native handoffs at
`CALL_INDIRECT`. The target was a captured closure, but the native linear
activation path has no capture installation phase; attempting it failed during
argument transfer and returned the whole native turn to the scheduler. The
runtime now excludes captured indirect targets from that uncaptured fast path
and enters the authenticated same-job managed frame, where the existing
capture owner installs the environment.

On the same VJ-only `/health` workload (100 validated requests after
readiness), native handoffs fell from 170 to 0, indirect fallbacks from 170 to
0, and indirect same-job frame activations became 170. Native runs remained
1,539 and all 100 responses plus clean shutdown passed. Evidence:
`docs/plan/evidence/2026-10-12-vjblog-current-profile-r7/`.

This is a boundary correction, not a Node.js performance claim. The next step
is to measure the same workload's CPU and latency with this corrected call
ownership, then continue reducing native entry granularity without bypassing
closure ownership or GC roots.

## 2026-10-12: corrected closure ownership performance acquisition

After excluding captured indirect closures from the uncaptured linear activation path, the ordinary checked-artifact VJ Blog `/health` lane was measured for three rounds (100 validated requests per round, concurrency 4). All responses were status 200 with a stable 462-byte body. Application-ready time ranged from 37.27 to 51.02 ms; throughput ranged from 1,175.83 to 1,325.30 requests/s; p95 latency ranged from 4.04 to 5.49 ms. Raw results and launch logs are archived under `docs/plan/evidence/2026-10-12-vjblog-current-performance-r1/`. CPU time was not captured, so no CPU conclusion is drawn.

This is VJ-only evidence. It confirms a reproducible corrected execution path and response correctness; it does not establish Node.js parity. The next root-cause target is native entry granularity and its per-entry call/frame cost, with CPU attribution captured in the next acquisition.

## 2026-10-13: artifact restore skips duplicate function validation

The checked artifact already carries authenticated function certificates and a
decoded execution image. Artifact decode now passes an explicit validated-image
capability to publication only after the artifact version, certificate section,
execution image, producer identity, and content digest checks succeed. Source
publication remains conservative and still performs normal function validation.

On the same ordinary `vj run vjblog/api.vj` artifact path, the trace recorded
`cpp.admission.functions` at 0.001 ms and `cpp.admission.initial` at 12.282 ms.
The restore work remained 2.240 ms for function descriptors, 1.061 ms for the
call-site index, and 1.152 ms for call sites; the listener became ready at
128.970 ms in this debug run. The prior artifact trace recorded 39.861 ms for
function admission, so this removes the duplicate validation phase from the
artifact path. This is startup-path evidence only; it is not Node.js parity and
does not change the source-cold body-scan cost.

## 2026-10-12: process CPU and per-function native attribution

The corrected ordinary VJ Blog checked-artifact `/health` path was measured for three VJ-only rounds (100 validated requests, concurrency 4). Application-ready time was 33.10–54.05 ms, throughput was 1585.90–1600.22 requests/s, p95 latency was 3.05–3.14 ms, and VJ child CPU was 0.902–0.942 ms per validated response. Every response passed status and body validation. Evidence: `docs/plan/evidence/2026-10-12-vjblog-current-performance-r5/`. No Node lane was run.

A new sampled profile records native work by function. `publicHealthRoutes::healthResponse` consumed 43,095 native instructions across 255 entries (169 per entry), and `httpPolicies::applyApiPolicies` consumed 33,235 across 255 entries (130.33 per entry). This localizes the next root-cause target to repeated hot-segment activation and direct-call/frame bookkeeping, rather than treating the implementation language or async scheduler as the only cause. Evidence: `docs/plan/evidence/2026-10-12-vjblog-native-attribution-r3/`.

The diagnostic attribution fields were added to `ComponentCostProfile`; they are measurement-only and do not change execution ownership.

## 2026-10-12: optimized publication is absent from the ordinary package lane

Source compilation and checked-artifact hydration both call `CheckedSourceProgram::publish_tables` with `PublicationTier::Baseline`. The ordinary runtime then loads one `ComponentBaselineCode` image. `ComponentExecutionTiers::prepare_native_optimized` is only invoked for an explicitly marked AOT package, and that method currently compiles the same checked program through the baseline emitter. Therefore the normal `vj run app.vj` and checked-artifact paths do not execute leaf or region rewrites, and the advertised optimized tier is not a distinct code owner.

This is a confirmed architecture gap, not a tuning hypothesis. It explains why the current hot-function profile still shows repeated native activation and call-frame work even after closure handoff removal. The replacement step is to publish an authenticated optimized package generation with its own checked metadata and code owner, then validate deoptimization/fallback and package identity before enabling it. Until that exists, optimized-tier performance remains unknown and must not be claimed.

## 2026-10-12: optimized AOT publication now has a real package owner

AOT publication now creates a second immutable checked generation through
`CheckedSourceProgram::republish_optimized`. The generation applies the existing
forwarding, leaf, and region rewrites, then rebuilds direct-call relocation
metadata while preserving package-local signatures, asynchronous contracts,
value layouts, scheduler ownership, and GC boundaries. The artifact stores the
optimized tables and native image; ordinary checked artifacts remain baseline
until their promotion policy is deliberately changed.

The first implementation incorrectly used linked-table signature indices when
writing package-local relocation metadata. Artifact admission caught this with a
signature mismatch. The implementation now uses each target package owner's
published signature and async descriptor. AOT hello and VJ Blog artifacts both
pass ordinary `vj run`; VJ Blog `/health` returned HTTP 200 from the optimized
artifact and the process shut down cleanly. The optimized VJ Blog publication
reported 301 leaf rewrites and 1 region rewrite across 467 functions. Evidence:
`docs/plan/evidence/2026-10-12-vjblog-aot-optimized-r1/`.

This closes the previously missing optimized publication owner for explicit AOT
packages. It does not yet switch ordinary `vj run app.vj` to optimized
publication, and it does not establish Node.js parity. The next gate is to add a
regression test for optimized package metadata and then decide, from measured
startup and steady-state evidence, how the ordinary package lane should promote
without rebuilding the execution graph during process startup.

The optimized publication path now regenerates metadata for single-package
programs as well as linked application-plus-stdlib packages. This closes the
remaining stale-relocation case for direct calls in standalone AOT artifacts;
`examples/demos/expressDemo.vj` builds as an optimized artifact and starts
through ordinary `vj run`. The component-tier regression gate still passes
after this change.

The ordinary tier owner no longer labels a second baseline compilation as
`NativeOptimized`. `prepare_native_optimized` now rejects ordinary source and
baseline-artifact promotion unless the runtime owns an authenticated optimized
package generation. Explicit AOT packages still publish their optimized image
and can recover by compiling that same optimized program if the image is
unavailable. This removes a false optimization path and prevents duplicate
baseline code from contaminating tier evidence; a real runtime promotion owner
remains to be implemented.

## 2026-10-12: remove repeated direct-target resolution from native calls

The native linear-call path already receives an authenticated target from the
native direct helper or the admitted nested instruction. It nevertheless
resolved the package direct-site target again for every call, repeating immutable
package-map work inside the hottest call phase. The fast path now reuses that
published target and retains site-shape, argument-count, result, and bounds
validation before execution. Invalid or unsupported calls still return to the
managed boundary.

The component-tier correctness gate passes after this change. A new performance
acquisition is intentionally deferred until the rebuilt product and a clean
same-workload VJ-only run are available; no speedup is claimed from the code
change alone.

A corrected three-round VJ-only checked-artifact acquisition after this change
measured 28.934–39.718 ms readiness, 1,379.98–1,458.48 requests/s, 2.687–2.755
ms p95, and 0.876–0.884 ms child CPU per validated response. Every response
passed status and body validation. Evidence:
`docs/plan/evidence/2026-10-12-vjblog-current-performance-r7/`. The earlier R6
acquisition is retained as invalid because it used cumulative child CPU instead
of a per-round delta. These results use a current 472-byte response body and
are not directly comparable to older 460-byte generations; no Node lane was
run.

## 2026-10-12: linear-call cost attribution and reference-free transfer fast path

The native linear completion counter was split into caller-owned activation and
managed child-frame categories. A fresh VJ Blog profile recorded 5,475
caller-owned body completions and zero managed linear-frame completions or
managed-frame activations. This rules out scheduler child creation as the
source of that hot cost; the next owner is activation argument/value transfer.
Evidence: `docs/plan/evidence/2026-10-12-vjblog-native-attribution-r4/`.

`NativeParameterMove` now copies authenticated, equal, reference-free shapes
directly between the reusable activation and caller storage. Reference-bearing
values retain the validating publication path. This uses the package's frozen
shape and offset contract while preserving reference-owner validation at the
boundary. The component-tier gate and release build pass. A same-protocol
VJ-only R8 acquisition is archived at
`docs/plan/evidence/2026-10-12-vjblog-current-performance-r8/`; its body size is
a new workload generation, so it is not compared numerically with R7.

A follow-up attribution after the owner-copy change recorded 5,475 native
linear body completions, 9,951 direct parameter copies, 8,846 of which were
reference-bearing same-owner copies, and zero validated fallback copies. This
confirms the hot synchronous call path stays within one immutable reference
owner; repeated reference validation was not providing additional ownership
information there. Evidence:
`docs/plan/evidence/2026-10-12-vjblog-native-attribution-r6/`.

The same-owner copy is restricted to the non-collecting authenticated native
activation contract. It does not alter managed calls, cross-owner transfers,
or async activation. Release and component-tier gates pass after the change.

A same-path-length VJ-only replay after the same-owner copy change measured
0.887–0.967 ms child CPU per response, 2.736–3.638 ms p95, and 1,260–1,442
requests/s. The result overlaps prior acquisition variance and does not prove a
stable whole-workload improvement; it is retained as R9 regression evidence.
The structural attribution, not this noisy run, is the basis for the ownership
change. Evidence: `docs/plan/evidence/2026-10-12-vjblog-current-performance-r9/`.

The same-path-length R9 replay after enabling same-owner reference copies
measured 0.887–0.967 ms child CPU per response, 2.736–3.638 ms p95, and
1,260–1,442 requests/s. It overlaps prior variance and is not a stable whole
workload improvement claim. The structural attribution remains valid: the
native path now performs zero validated parameter copies for this workload,
while retaining validation outside the same-owner non-collecting contract.
Evidence: `docs/plan/evidence/2026-10-12-vjblog-current-performance-r9/`.

## 2026-10-12: persist the reusable native value-access object

The caller-owned native activation already reused its word storage, but each
direct call still reconstructed `ComponentValueAccess` and its span/owner
metadata. The activation now owns one value-access object and rebuilds it only
when the frame layout or storage size changes. Calls reuse that object while
retaining the existing shape, ownership, and non-collecting activation
invariants. This removes repeated setup work from the call boundary without
changing managed or asynchronous activation.

`make check-vj-component-tiers` and `make release` pass after the change. An
explicit AOT package also builds and runs the `hello` program successfully.
No throughput or CPU improvement is claimed yet; a fresh VJ-only acquisition
with the same workload generation is required before attributing any gain.

The broader runtime direction remains deliberate: synchronous native calls may
reuse authenticated immutable activation state, while asynchronous execution
must receive a separate persistent continuation/task design informed by V8's
heap-owned resumable state. Rust, Go, Swift, LuaJIT, JVM, and .NET remain
reference points for ownership, frame layout, lowering, and scheduling outside
the V8-specific async model; they are inputs to design decisions, not evidence
of performance until implemented and measured in VJ.

The first post-change VJ-only diagnostic completed 100 validated `/health`
responses and recorded the same 5,475 native linear body completions and zero
managed linear-frame completions. Its call-phase diagnostic was 5,250,362 ns
over 5,475 calls. This is structural evidence, not a score: it used a serial
probe and its live-server CPU bracket was discarded because `RUSAGE_CHILDREN`
excludes a running server. Evidence:
`docs/plan/evidence/2026-10-12-vjblog-native-access-cache-r1/`. A matched
multi-round acquisition with a live-process observer remains required.

## 2026-10-12: publish direct-call relocation once

The native direct helper still called `resolve_direct_target()` on every
`CALL_DIRECT`. That repeated linked-package closure validation and symbol
relocation even though the call site had already been authenticated. Direct
site publication now resolves and stores the component-local target once;
runtime checks the emitted source target against the certificate and uses the
stored relocation. Package restore performs the same publication-time
resolution, so the ordinary artifact path has the same invariant.

The component-tier gate and ReleaseFast build pass. A three-round VJ-only
replay after the change validated 300 `/health` responses at concurrency 4,
with a stable 498-byte body and 5,151–6,202 requests/s. This is correctness
and path evidence only; no final Node.js ratio or CPU claim is made. Evidence:
`docs/plan/evidence/2026-10-12-vjblog-native-access-cache-r2/`.

The relocation audit then found four remaining runtime callers in the managed
fallback, synchronous child admission, fused async admission, and native
handoff paths. They also called `resolve_direct_target()` after publication.
All four now consume the same immutable `DirectSite::resolved_target`; the
resolver is reachable only while publishing call sites. Bounds and identity
checks remain at each runtime boundary. This makes the package-publication
decision the single owner for both native and managed direct calls instead of
maintaining parallel resolution logic.

The component-tier correctness gate passes after this wider replacement. A
fresh ReleaseFast product build and linked artifact replay are still required
before measuring the resulting change.

The follow-up ReleaseFast build passed, and the rebuilt linked VJ Blog artifact
served 20 validated `/health` responses successfully after the resolver was
removed from all runtime paths. This confirms the publication-only relocation
also works through the ordinary linked product path, not just isolated tier
tests.

## 2026-10-12: replace per-request route scans with an admitted immutable index

The representative router was still scanning its VJ route array multiple times
for one request: exact matching, path existence, method matching, and parameter
matching were separate linear passes. The compiler already exposed an immutable
native route index, but the component product host had no implementation for
`HttpRouteCompile` and `HttpRouteMatch`; the new router path therefore failed at
the product boundary instead of using the index.

The component host now admits both route identities with their exact checked
signatures. Compilation converts the checked method and pattern arrays into one
authenticated native resource, and matching borrows that resource and reuses an
execution-owner scratch buffer for trie traversal. Route handlers and parameter
decoding remain in VJ, while route structure is published once and shared by
requests. Native resource ownership and shape validation remain mandatory.

Validation passed with `make release`, the source and emitted-program HTTP
representative contract, and `tests/integration/routeIndexBoundaries.vj`
(`ROUTE_INDEX_PASS`). No throughput or latency improvement is claimed from this
change yet; a fresh VJ-only replay is required after the remaining product
cutover work is complete.

The first fresh VJ-only replay then exercised the ordinary source command with
exact routes, a parameter route, valid and invalid JSON, 404, and 405 cases.
Three rounds of 120 validated responses at concurrency 4 measured 4,451–7,029
responses per second, 0.782–1.935 ms p95 latency, and a 31.838 ms readiness
bracket. This is route-path evidence only: it has no CPU or memory measurement
and does not establish a Node.js ratio. Evidence:
`docs/plan/evidence/2026-10-12-vj-route-index-r1/`.

The existing V8-style asynchronous route dispatch gate also remains green after
the host-boundary change: source/program settlement, allocation pressure,
continuation headers, and rejection all passed. This confirms the synchronous
route-index replacement did not move asynchronous ownership into the routing
host.

## 2026-10-12: eliminate the route-match scheduler handoff

The first route-index replay exposed a second boundary defect: the component
executor implemented `HttpRouteMatch` only in the scheduler completion owner.
Native code therefore handed every read-only match back to the scheduler even
though trie matching needs no managed allocation. The inline host now borrows
the authenticated route resource, reuses executor-owned scratch state, and
publishes the scalar index directly. Compilation remains an allocating
publication boundary.

After the change, the same three-round route replay recorded zero native host
handoffs, zero scheduler children, and zero managed-frame activations for the
route workload; all 360 responses remained validated. The component-tier,
ReleaseFast, representative source/program, and asynchronous route dispatch
contracts pass. The structural profile is archived at
`docs/plan/evidence/2026-10-12-vj-route-index-r1/component-profile.json`.
No final CPU or Node.js ratio is claimed yet.

## 2026-10-12: attribute source component preparation before redesigning it

The source-cold trace previously contained a large uninstrumented interval
between checked-program admission and runtime construction. Startup tracing now
separates the two source component preparation operations: freezing the
admitted program and emitting the reusable native image. A fresh ordinary
`vjblog/api.vj` source run with one validated health response recorded
`cpp.source-component.freeze` at 3.466 ms and
`cpp.source-component.emit-native-image` at 5.371 ms. The listener-ready
boundary was 60.974 ms.

The largest measured startup phases in the same run were package discovery
(9.333 ms), dependency admission plus body completion (9.069 ms),
checked-program lowering (9.737 ms), and checked-program admission (9.515 ms).
Native-image emission is
therefore a real cost, but it is not the explanation for the earlier
unattributed interval or the dominant source-startup cost. Removing it from
the critical path without a replacement baseline owner would trade startup for
execution semantics and is not justified by this evidence.

The next root-cause design target is the source owner boundary itself: publish
one authenticated, body-complete package whose identities, layouts, checked
function records, operation plans, and native publication state can be reused
by ordinary launches. It must retain full static checking and fail-closed
invalidation. No Node.js comparison or performance-gate claim is made from
this attribution run. Evidence:
`docs/plan/evidence/2026-10-12-source-component-prep-r1/`.

## 2026-10-12: remove duplicate dependency body admission

The source package path was doing two semantic passes over dependency modules:
`admit_dependencies()` temporarily enabled deferred bodies, then a separate
body-completion owner reran type resolution and validation over the same
retained ASTs. Discovery already retains the complete graph and admission walks
it in dependency order, so the interface-first split added work without
providing a new ownership guarantee.

The product path now admits dependency modules with bodies enabled and the
obsolete body-completion helper has been deleted. This keeps the checked
compilation graph's full static-checking requirement while making one semantic
owner responsible for each module generation.

Three fresh ordinary source launches of `vjblog/api.vj` passed response,
header, shutdown, and package correctness checks. Listener-ready times were
52.391–57.819 ms; dependency admission was 7.707–8.259 ms, and the trace no
longer contained `cpp.package-body-completion`. The earlier one-round trace
had a 3.931 ms separate body-completion phase, so this is evidence of removed
duplicate work, not a Node.js performance claim. Evidence:
`docs/plan/evidence/2026-10-12-body-complete-admission-r1/`.

The remaining admission trace identifies the next architectural boundary. The
application package is first admitted to produce caller certificates
(`cpp.checked-program-admission.app-unit`: 4.423 ms). The linker then flattens
that application package with the installed dependency package
(`cpp.admission.link-closure`: 3.725 ms) and publishes a linked execution view
(`cpp.admission.linked-publication`: 1.081 ms). The linker's cross-package
relocation checks require the application certificate, so this is not an
accidental duplicate call that can be removed by another local shortcut.

The underlying design cost is that package ownership and the linked execution
view are represented by the same flattened table owner. The replacement design
must retain authenticated package owners as independent immutable units and
construct a relocatable linked view that reuses their certificates, type
graphs, layouts, and function records. This is the next architecture-level
change; it must preserve cross-package relocation validation and package
invalidation while eliminating the second application-owner publication.

## 2026-10-12: request-level attribution of the synchronous call boundary

After rebuilding the VJ Blog API and migration products with the current
ReleaseFast executable, an ordinary source-lane run completed three rounds of
100 public-read requests at concurrency 4. All 300 responses passed status,
body, and header validation, and every process shut down cleanly. Readiness was
66.326--77.822 ms; throughput was 4,792--8,910 responses per second; p95 was
0.837--1.968 ms; measured server CPU was 0.2--0.4 ms per validated response;
RSS was 90.3--120.9 MB. These are VJ-only diagnostic values and do not provide
a Node.js ratio.

The execution profile rules out the scheduler and generic managed-call path as
the current request hot path: it recorded zero native handoffs, zero direct-call
fallbacks, zero managed-frame activations, and zero scheduler-created async
children. The dominant path completed 13,338 native linear bodies across the
three rounds. Those calls still performed 22,266 direct parameter copies and
19,536 owner parameter copies, using a reusable typed activation for each call.
The profile therefore identifies the synchronous call ABI and activation
representation as the next root-cause target, rather than another scheduler or
host-dispatch patch.

The design direction is to preserve the checked shape, ownership, GC-root,
allocation, and deoptimization invariants while moving nonescaping synchronous
calls toward a stable register/slot call convention. Frame materialization and
ownership transfer should remain for calls that allocate, suspend, expose a
reference, or cross a host boundary. This follows the separation used by
mature runtimes between scalar fast calls and materialized activation frames;
it is a design target, not yet an implementation or performance claim.
Evidence: `docs/plan/evidence/2026-10-12-vjblog-root-cause-r1/`.

## 2026-10-12: first guarded machine-entry cutover

The native tier already emits AArch64 machine code, but its `CALL_DIRECT`
emission routed every callee through a C++ helper. A guarded machine-leaf entry
was added for one-block synchronous bodies containing only scalar constants,
local moves, and scalar arithmetic. It reuses the authenticated parameter
certificate, invokes the published machine entry, and rejects host, allocation,
reference, control-transfer, and nested-call shapes back to the existing path.

ReleaseFast compilation, the component-tier suite, and the representative HTTP
correctness contract passed. The representative VJ Blog workload also passed
all 300 response validations and graceful shutdowns, but recorded zero machine
leaf completions: all 13,338 calls remained on the native linear path. This is
a useful negative result. The current application does not contain enough pure
leaf calls for a narrow eligibility rule to change the product path, so adding
more local exceptions would be the wrong direction.

The next implementation must replace the generic synchronous call ABI for a
larger proven region: pass stable typed slots/registers through a compiled
region, materialize a full activation only at allocation, reference, host,
suspension, or deoptimization boundaries. The existing machine-leaf code is a
validated probe of the entry ABI and will be retained only if that broader
design subsumes it. Evidence:
`docs/plan/evidence/2026-10-12-vjblog-machine-leaf-r1/`.

The follow-up review found that linked calls could compare the resolved
execution slot with the original source target and miss the fast path. The
runtime now authenticates both identities separately and accepts either form
only at the internal handoff where publication has already established the
mapping. ReleaseFast, component-tier, representative HTTP, and asynchronous
route-dispatch checks remain green. A second three-round source replay passed
all 300 response validations but still recorded zero machine-leaf completions,
confirming that this fix preserves correctness without pretending to improve
the representative workload. Evidence:
`docs/plan/evidence/2026-10-12-vjblog-machine-leaf-r2/`.

## 2026-10-12: broadened the synchronous machine-call boundary

The narrow machine-leaf probe was replaced by a proof-gated machine-call
boundary. A direct callee may now contain ordinary branch blocks when its
published body has no PHI transfers, nested calls, host effects, allocation,
reference publication, closure creation, or suspension. The call still uses
the authenticated parameter-move certificate, a temporary typed activation,
and the published machine entry; every other shape stays on the checked
linear or managed boundary. Return values are read from the actual returned
block rather than assuming the entry block returns.

Release compilation, component-tier correctness, and the representative HTTP
contract passed after the change. A VJ-only source-cold replay then validated
300 public-read responses and clean shutdown in three rounds: readiness
62.964--67.919 ms, throughput 8,994--9,969 responses per second, p95
0.680--0.801 ms, CPU 0.2 ms per validated response, and RSS 79.8--100.5 MB.
These values are diagnostic VJ measurements; no Node.js comparison or overall
performance claim is made. Evidence remains separate until the complete
replacement correctness gate permits a new comparison.

## 2026-10-12: ordinary source launches still use baseline publication

The product compiler calls `PublicationTier::Baseline` for both the single
package and linked package paths. Forwarding, leaf, and region rewrites are
therefore not part of an ordinary `vj run` launch. The source command compiles
and prepares the component before execution, then publishes the adjacent
`.vjp` in a background thread. A later launch can validate and load that
artifact, but the first source-cold launch still pays parsing, complete static
admission, lowering, component preparation, and publication setup.

This establishes the next architectural boundary: source admission and package
publication need a persistent incremental owner, while baseline loading and
hot promotion need separate runtime tiers. Turning every source launch into
`Optimized` publication would repeat admission and increase startup cost; it is
not an acceptable fix. The replacement principles and the cross-language
mechanisms to evaluate are recorded in
`docs/design/vj-cross-language-runtime-principles-2026-10-12.md`.

The archived replay is `docs/plan/evidence/2026-10-12-vjblog-machine-call-r1/`.
It contains provenance for this uncommitted worktree; the launcher JSON was not
retained, so it is not treated as durable raw evidence. The machine-call cost
profile was not emitted by the benchmark launcher, so no machine-call hit count
is inferred from this run.

## 2026-10-12: authenticated artifact images use a zero-copy POSIX load path

The checked-artifact loader previously allocated a second buffer and copied the
entire file through `fread` before decoding. It now maps artifacts directly on
POSIX hosts only when the adjacent package manifest has supplied and
authenticated the recorded content digest. The mapping stays alive through
decode and is read-only; direct or otherwise untrusted artifact paths keep the
copy-based loader so concurrent truncation remains a normal load error. The
loader still computes and compares the content digest, so this change removes
the copy without weakening invalidation or authentication.

`make release`, `make check-vj-checked-package-invalidation`, and
`make check-vjblog-native-artifact-startup` passed after the change. The last
check confirmed compiler-free artifact startup and graceful shutdown. This is a
loader-level improvement; it does not establish source-cold parity or a Node.js
ratio.

## 2026-10-12: adjacent authenticated artifact replay

The ordinary `vj run vjblog/api.vj` path was replayed with an adjacent
manifest-authenticated `api.vjp`, exercising the product path that can use the
POSIX mapped artifact loader. Three rounds of 100 public-read requests at
concurrency 4 validated all 300 response bodies, required headers, and status
codes, with clean shutdown each time. Readiness was 30.106--34.663 ms,
throughput 10,205--12,398 responses per second, p95 latency 0.503--0.865 ms,
and RSS 40.4--40.8 MiB. This is VJ-only diagnostic evidence; no Node.js ratio
or loader-specific speedup is inferred without a before/after cohort under the
same workload. Raw report and command provenance:
`docs/plan/evidence/2026-10-12-vjblog-adjacent-mmap-r1/`.
### 2026-10-12 package-owner certificate boundary

An attempted clean separation between package ownership and linked execution was
rejected by the existing authenticated relocation contract. A lowered package
contains tables and bodies, but cross-package linking also requires caller
certificates for imported-call validation. Marking the lowered package as an
execution-admitted owner without producing those certificates caused the linker
to reject the relocation graph; treating empty certificate vectors as valid
caused an invalid caller-range failure. The path was removed and the product
build was restored.

The design consequence is precise: package ownership may be persisted and
reused only together with its authenticated body/type/caller certificate set.
The next replacement must create that certificate set once, persist it with the
package artifact, and construct the linked execution view from those immutable
owners. It must not bypass caller validation or infer certificates from tables.

An attempted artifact-loader fast path for this boundary was rejected during
review. Metadata, function certificates, and type completeness do not prove
all CFG, capture-layout, terminator, and opcode invariants; accepting them
would allow malformed authenticated bytes to reach linked restoration. The
path was removed and package owners continue to use complete admission until a
dedicated verifier proves every invariant required by the linked execution
owner.

The restored baseline was validated by `make release`,
`make check-vj-checked-package-invalidation`, and
`make check-vjblog-native-artifact-startup`.

### 2026-10-12 source admission root-cause direction

The current source-cold trace places the largest measured startup costs in
`cpp.package-discovery` and `cpp.package-dependency-admission`, followed by
checked-program lowering. This makes package graph reconstruction and repeated
dependency ownership work the current architectural target; asynchronous
dispatch and the implementation language are not sufficient explanations for
the gap.

The replacement direction is to persist an immutable package interface and its
authenticated body, type, relocation, and caller certificates, then reuse only
the unchanged dependency closure. The design borrows Go export data and Rust
crate metadata for stable package boundaries, Swift dependency fingerprints and
LLVM summary invalidation for incremental checking, and JVM/V8 baseline loading
for a compact execution image. Full static validation remains mandatory before
publication; no loader shortcut may infer CFG or opcode validity from a digest
alone. The next implementation step is a certificate-complete package owner
format and invalidation graph, followed by an equivalent source-cold replay.

The first module-level admission profile confirms that this is distributed
semantic-owner work rather than one pathological route: 19 application modules
were analyzed, with 10.170 ms represented in the captured per-module totals;
`src/api/authLoginRoutes.vj` was the largest at 2.583 ms. The run reached the
listener in 68.972 ms and readiness in 84.369 ms. Raw report and reproduction
command:
`docs/plan/evidence/2026-10-12-vjblog-source-package-profile-r1/`.

### 2026-10-12 certificate verifier hardening

The precomputed image path now runs the canonical CFG admission over each
decoded function view before accepting its certificate. This explicitly checks
block identity and ranges, operand slices, SSA definitions, opcode constraints,
terminator successors, dominance, and capture structure before the decoded
function vector can enter linked publication. The certificate/table equality
check remains in place afterward. This is a correctness prerequisite for safe
package-owner reuse; it is not reported as a startup optimization.

`make release`, `make check-vj-checked-package-invalidation`, and
`make check-vjblog-native-artifact-startup` passed after the change.

### 2026-10-12 immutable owner generation provenance

The linked artifact owner section previously emitted VPO2 records. Each owner stored a
SHA-256 generation digest over its serialized tables, type-transfer facts, and
function certificates; loading verifies the digest before publishing the
immutable owner. VPO1 remains readable for migration. This closes the
artifact-generation provenance gap but does not yet provide the complete
source-indexed package store or reverse-dependency invalidation graph.

The verifier also applies canonical local-initialization and cross-function
capture-layout admission to decoded owners. The release build, checked-package
invalidation gate, and VJBlog native-artifact startup gate passed after this
change. No performance improvement is claimed; the remaining startup work is
to remove repeated source graph reconstruction once the certificate-complete
package store exists.

### 2026-10-12 linked publication no longer revalidates package bodies

The package owner boundary already authenticates each decoded body, capture
layout, local-initialization rule, and CFG certificate. Linked publication now
skips the duplicate verifier only when every input table and certificate
pointer exactly matches the immutable owner named by the package-source set.
It still performs relocation, signature, aggregate-layout, host, and type
completeness checks. Any caller that cannot prove this owner identity has its
precomputed pointers discarded and takes the conservative full verifier path.

This removes a complete duplicate body admission from source and artifact
linked publication without weakening the owner boundary. `make release`,
`make check-vj-checked-package-invalidation`, and
`make check-vjblog-native-artifact-startup` passed after the change. A separate
before/after benchmark is still required before assigning a numeric startup
improvement.

### 2026-10-12 VPO2 identity restore and flattened package views

VPO2 artifact loading now validates owner generation digests and restores owner
identity order without decoding and re-admitting every serialized owner table.
The linked execution image creates immutable package views over the already
authenticated flattened function table. VPO1 artifacts retain the complete
owner decode path for migration. Linked-view signature checks use the
authenticated relocation certificate because linked type-word relocation can
change the numeric signature word from the package-local owner representation.

The focused checked-package invalidation gate passed, including two dependency
mutations and immutable rebuilt-artifact execution. The VJBlog build and native
artifact startup gate also passed. A post-change VJBlog API artifact trace
measured 50.334 ms to `startup.end`; `artifact.package-owners-decode` remained
6.974 ms, so this change reduces owner reconstruction work but does not remove
the digest scan or establish Node parity. The next root-cause target is the
remaining serialized-owner digest and table decode cost.

## 2026-10-12 authenticated nonallocating machine-call operations

The synchronous machine-call ABI now accepts authenticated operation plans
that are proven nonallocating. A temporary typed activation can execute these
plans through the normal operation owner without entering the scheduler. Host,
allocation, reference-publication, global, nested-call, suspension, and
deoptimization boundaries remain explicit fallbacks. This follows the mature
runtime split between a typed fast call convention and materialized frames at
runtime boundaries; it does not add a benchmark-only selector.

ReleaseFast, the component-tier correctness gate, checked-package invalidation,
and the compiler-free VJ Blog artifact startup gate passed after the change.
An ordinary artifact-path diagnostic served 50 validated `/health` responses
with clean shutdown. Its profile recorded 855 machine-call completions, 1,435
linear-frame completions, zero managed synchronous-frame activations, and zero
direct-call fallbacks. The profile also recorded 789 native entries, or about
15.8 per response. The earlier R7 profile recorded about 15.4 native entries
per response, so this change must not be reported as a whole-request speedup.
It proves the broader call ABI is active and correct, while the remaining
native-entry granularity is still the dominant target.

Evidence: `docs/plan/evidence/2026-10-12-vjblog-machine-operation-r1/`.

The scheduler's unused `fuse_completed_async_await` helper and its unused
inline-completion side channel were removed. They implemented a second
await-fusion protocol that had no callers; product async execution already
uses persistent Task publication and the `run_inline_child` path. Keeping
these dead paths would preserve an obsolete boundary and make it possible for
future code to reintroduce a scheduler-only continuation model. The
ReleaseFast build passed after removal. This is architecture cleanup, not a
performance result.

### 2026-10-12 scalar leaf ABI probe

The direct-call order now checks the authenticated scalar-leaf ABI before the
general native machine-call path, and the leaf's bounded value table uses
stack storage for functions with at most 32 parameters and 64 values. Larger
or non-scalar bodies retain the general path. This follows the leaf
specialization boundary used by mature runtimes while keeping the proof and
fallback contract unchanged.

An ordinary VJBlog artifact-path diagnostic served 50 validated `/health`
responses after the change. It recorded zero scalar-leaf completions, 855
machine-call completions, 1,435 linear-frame completions, and zero direct
fallbacks. Therefore this workload contains no eligible scalar leaves and the
change is not claimed as a whole-request improvement. Evidence:
`docs/plan/evidence/2026-10-12-vjblog-scalar-leaf-r1/`.

### 2026-10-12 VPO3 compact artifact owner index

The remaining owner-section cost was caused by putting complete serialized
owner tables into every executable artifact. The outer artifact already has a
content digest, so hashing and carrying those same owner bytes during ordinary
startup duplicated both I/O and verification work. VPO3 now stores only the
ordered package identities and bounded function counts in the executable
owner index. Complete owner generations remain a package-store concern; VPO1
and VPO2 remain readable for migration and strict in-memory validation.

On the same VJBlog API artifact path, the post-change trace reached
`startup.end` in 26.125 ms. The previous comparable artifact traces were
50.135 ms and 57.873 ms, with `artifact.package-owners-decode` taking about
7 ms. VPO3 removed that phase, reduced the artifact from 13,871,183 bytes to
9,933,327 bytes, and moved the largest measured phase to `artifact.load` at
14.101 ms. The checked-package invalidation gate and VJBlog native artifact
startup gate passed after the change. This is a startup improvement only; Node
runtime parity and sustained throughput remain unverified.

### 2026-10-12 rejected inline fused-async experiment

I tested an inline `advance` turn immediately after admitting a fused async
child, following the mature-runtime idea of avoiding a needless ready-queue
round trip for an immediately returning continuation. The experiment was
reverted: after 15 valid `/health` requests it violated the execution invariant
that `advance` must own the running deepest cursor and a positive quantum. The
failure is retained as diagnostic evidence in
`docs/plan/evidence/2026-10-12-vjblog-inline-async-r1/`; no performance result
is claimed. The next async redesign must move continuation ownership into a
single persistent task protocol before attempting further inline execution.

### 2026-10-12 scheduler quantum ownership guard

The shared `run_inline_child` boundary now checks the turn quantum before
changing a Ready child to Running. When the budget is exhausted it leaves the
child queued for the next scheduler turn, preserving the positive-quantum and
Ready/Running ownership invariants. ReleaseFast, component-tier correctness,
and compiler-free VJBlog artifact startup checks passed after this change.
This is a correctness fix; no throughput or latency improvement is claimed.

### 2026-10-12 branch-capable machine-call admission

The native machine-call boundary no longer rejects every CFG edge. It still
rejects any block join carrying PHI transfers, but ordinary branches without
value merges remain in the same authenticated typed activation. This removes
an unnecessary managed-frame boundary while preserving the existing value
transfer and root-safety contract.

ReleaseFast, component-tier correctness, and compiler-free VJBlog artifact
startup checks passed. A 50-request `/health` diagnostic remained unchanged:
789 native entries, 855 machine-call completions, 1,435 linear-frame
completions, and zero managed synchronous-frame activations. The workload did
not exercise an eligible branch-only callee, so no performance improvement is
claimed. Evidence: `docs/plan/evidence/2026-10-12-vjblog-machine-branch-r1/`.

### 2026-10-12 synchronous machine nested-call ABI

The machine-call ABI now admits authenticated synchronous `CALL_DIRECT`
instructions. The native callback invokes the existing proof-carrying linear
body executor in the same typed activation and shares the current instruction
quantum; async, indirect, allocating, host, and unsupported calls still return
to their owning boundaries. This removes the previous all-or-nothing fallback
where a function containing one synchronous child was interpreted entirely by
the linear path.

ReleaseFast, component-tier correctness, and compiler-free VJBlog artifact
startup checks passed. The 50-request `/health` workload was unchanged at 789
native entries, 855 machine-call completions, and 1,435 linear-body
completions, so no whole-request improvement is claimed. Evidence:
`docs/plan/evidence/2026-10-12-vjblog-machine-nested-r1/`.

### 2026-10-12 publication-time direct dispatch classes

Direct call sites now publish an authenticated dispatch class alongside their
resolved target and parameter moves: asynchronous activation, synchronous
native candidate, or managed boundary. The executor uses this immutable fact to
choose the route instead of rediscovering the target class from raw function
bodies at every call. Runtime eligibility still remains a separate capability
check because host and operation owners can reject a native candidate; such a
rejection falls back to the managed owner without changing semantics.

This applies mature resolved-call-site design from JVM/V8 while preserving the
single checked-program contract. ReleaseFast, component-tier correctness, and
compiler-free VJBlog artifact startup passed. No throughput or CPU improvement
is claimed: the next measurement must capture a representative workload that
actually exercises all three published classes. Evidence remains under
`docs/plan/evidence/`.

### 2026-10-13 dispatch-class route coverage

A real compiler-free VJBlog artifact run sent 50 validated `/health` requests
through the ordinary listener after publication-time dispatch classes were
added. The API process recorded 1,625 direct calls: 1,520 published as
`NativeSynchronous`, 105 as `Asynchronous`, and none as `Managed`. It completed
1,520 direct calls, 855 machine calls, and 1,435 linear-body completions with
zero managed synchronous-frame activations. All requests returned HTTP 200 and
shutdown was clean.

This proves that the new publication metadata is active on the product path,
but it also shows that `/health` does not exercise the managed class. It is
route coverage, not a speed result. Evidence:
`docs/plan/evidence/2026-10-13-vjblog-dispatch-class-r1/`.

### 2026-10-13 source-lane promotion observation

The public API correctness script, which stops soon after its finite request
set, recorded no native calls in its three process profiles. A separate
source-cold run using the ordinary listener, 50 validated health requests, and
three seconds of quiescence recorded 789 native entries, 1,625 direct calls,
1,520 native-synchronous dispatches, and 105 asynchronous dispatches. This
does not by itself prove delayed promotion: the fresh source trace shows
native-image emission completed before listener readiness, while the short
integration process profiles captured no native calls. This is a profile
lifecycle/coverage discrepancy, not yet a runtime bottleneck conclusion. It is
not a performance result. Route attribution must be made process-complete
before changing promotion policy.

The same source trace reached listener readiness at 59.418 ms elapsed. Its
largest measured source-lane phases were package discovery (9.525 ms), package
dependency admission (8.499 ms), checked-program lowering (14.278 ms),
checked-program admission (9.156 ms), and native-image emission (5.228 ms).
The native image was already emitted and loaded before readiness; later
promotion events were relocation/entry publication, not a second full compile.
The next startup redesign target is therefore the package/lowering/admission
contract rather than the native implementation language.

### 2026-10-13 process-owned profile records

Component cost records now include the operating-system `processId`. This
closes an evidence error: migration, API, and native helper processes were
previously indistinguishable in one JSONL stream, so zero-call startup records
could be mistaken for the request-serving process. A fresh compiler-free
artifact startup produced separate migration/API identities and confirmed that
startup-only records contain no request-level direct calls. The route workload
and startup workload must remain separate when attributing costs.

### 2026-10-13 source-lane contamination fix

The real API and JWT integration scripts now explicitly disable adjacent
artifact reuse when they invoke `.vj` sources. Previously, a source run could
leave `api.vjp`, and a later test would silently run the artifact lane. That
made cross-test profile comparisons invalid. Both correctness suites passed
with the fixed lane contract. Process-owned profiles now show the JWT API
process separately with 3,372 native entries, 2,098 direct calls, 2,069
native-synchronous routes, and 29 asynchronous routes; migration and shutdown
records are separate. The public API contract still produced no profiled direct
calls, so its route population remains a separate investigation.

### 2026-10-13 public-route promotion coverage

A source-lane VJBlog run with adjacent artifact reuse disabled sent 50 validated
`GET /api/posts` requests. The API process recorded 845 native entries, 485
direct calls, 345 native-synchronous dispatches, and 140 asynchronous
dispatches; all 50 responses were HTTP 200. The migration process was separate
and had no direct calls. This resolves the earlier public-API discrepancy: the
finite correctness contract was too cold to cross the native promotion
threshold, while a repeated real route reaches Native. It is route coverage,
not a throughput result.

### 2026-10-13 direct-call target attribution

The public `/api/posts` source workload now records successful direct-call
completions by target. In 50 validated requests, `queryInteger` completed 70
calls; `requestMetadata`, `withPolicies`, `integer`, `response`, `listSql`,
`rateLimitConsume`, and `db::query` completed 35 each. This identifies a
repeated pure-helper and policy/database call chain inside `handlePosts`; the
next design comparison is publication-time leaf inlining or a shared typed
request frame, following JVM/V8 inline-entry techniques. No change will be
claimed until the route remains semantically identical and its CPU cost is
measured on the same workload.

### 2026-10-13 publication-time scalar leaf descriptor

Direct sites now retain the authenticated parameter order for the narrow
scalar-leaf ABI. A synchronous scalar leaf therefore consumes its published
source-value mapping instead of scanning target parameter locals and rebuilding
the call argument map on every invocation. Sites without the structural
certificate retain the existing machine, linear, or managed fallback. This is
the same separation used by mature runtimes between link-time entry
descriptors and the execution loop; it does not add a benchmark-only route.

ReleaseFast compilation passed, the component-tier correctness test passed,
and the real VJBlog JWT HTTP integration passed with the ordinary C++ product
engine, including authenticated reads, writes, refresh rotation, rejection
cases, CORS, and shutdown. These are correctness and route-admission results,
not a Node.js performance claim. The next measurement must attribute scalar
leaf completion counts and CPU on the same representative `/api/posts`
workload before deciding whether this descriptor removes a material share of
the request cost.

The matched diagnostic was completed with three source-cold rounds of 50
validated `GET /api/posts` responses. Each API process recorded 690 direct
calls, 546 direct completions, 122 machine-call completions, and 3,032
linear-body completions; scalar-leaf completions were zero in all rounds.
This falsifies the hypothesis that the current scalar-leaf descriptor covers
the dominant route. The repeated helpers contain branches, matches, or
aggregate/string values, so the next design target is a branch-capable shared
typed request frame for the native linear path. Evidence:
`docs/plan/evidence/2026-10-13-vjblog-scalar-descriptor-r1/`. No Node.js or
whole-workload performance claim is made.

The follow-up replay moved source and destination binding indices into the
same authenticated parameter descriptor. The matched route retained exactly
5,130 direct parameter copies, 4,488 same-owner reference copies, zero scalar
leaf completions, 122 machine-call completions, and 3,032 linear-body
completions in each of three rounds. Call-phase CPU ranged from 1.854259 to
1.878543 ms per process under diagnostic instrumentation, so this change has
no measured whole-route improvement. The descriptor remains a correctness and
future optimization boundary; the next root-cause target is activation and
typed-frame work shared by the machine and linear paths. Evidence:
`docs/plan/evidence/2026-10-13-vjblog-scalar-descriptor-r2/`.

The next experiment applied generation-tagged initialization state to reused
native linear activations. The matched route retained 3,032 linear-body
completions, 5,130 direct parameter copies, and 4,488 same-owner reference
copies per round. Call-phase CPU was 1.853129–1.871242 ms per process under
diagnostic instrumentation, with no stable reduction against the binding
descriptor replay. This rules out full initialization-bit clearing as the
dominant cost for this route. The implementation remains a valid frame-state
optimization, but the root-cause work now moves to parameter transfer and
per-call operation execution. Evidence:
`docs/plan/evidence/2026-10-13-vjblog-generation-frame-r1/`.

## 2026-10-13 — native call cost split

Added diagnostic-only CPU attribution for the authenticated native call boundary:
parameter transfer and native linear-body execution are recorded separately using
the same thread CPU clock as the phase profile. The product path and native ABI
are unchanged; the new fields are `nativeParameterTransferCpuNs` and
`nativeLinearExecutionCpuNs`.

The matched source-cold VJBlog `/api/posts` acquisition is recorded in
`docs/plan/evidence/2026-10-13-vjblog-transfer-breakdown-r1/`. Three rounds of 50
validated responses all kept the same route counters (870 native entries, 690
direct calls, 3,032 linear-body completions, and 5,130 direct parameter copies).
Transfer CPU was 0.315598–0.343416 ms per round, while inclusive linear-body CPU
was 5.258187–5.653483 ms. Transfer is therefore a small, stable cost and is not
the dominant cause of the gap. The inclusive body measure points the next
investigation at repeated typed operation and activation work, with nested body
cost kept explicit rather than incorrectly added to the call phase.

This result is a diagnostic attribution, not a Node.js comparison or a claim that
the performance gate has moved. Correctness checks passed with
`make check-vj-component-tiers`; the ReleaseFast product build also passed.

## 2026-10-13 — admitted native operation route

The native body previously called the generic operation owner for every typed
operation. That path repeated owner checks, exact operation identity checks,
frame checks, contract checks, and a `Busy` guard. A new internal
`ComponentAdmittedExecutionKey` and admitted native operation route now validate
the package/frame boundary once at the checked publication boundary and execute
native noncollecting operations without reacquiring the generic per-operation
`Busy` guard. String kernels remain on the same admitted owner path rather than
being routed through an accidental fallback.

The matched VJBlog acquisition is in
`docs/plan/evidence/2026-10-13-vjblog-native-admitted-kernel-r1/`. Three rounds
kept identical route counters and all 50/50 responses valid per round. The
profiled call phase was 2.838962–2.896696 ms, compared with 2.947048–3.140677 ms
in the preceding transfer-breakdown diagnostic. This is evidence that the
repeated admission boundary was real and that the replacement path preserves
semantics, but the diagnostic clock itself changes cost; it is not yet a
production performance claim. An uninstrumented matched run is the next gate.

The implementation passed the ReleaseFast build and `make check-vj-component-tiers`.
The real VJBlog JWT HTTP integration also passed after the route change.

### Safety correction — nested machine calls

Review found that the machine tier reused activation depth 0 when a machine body
contained `CALL_DIRECT`, which could invalidate the outer activation. Nested direct
calls are now excluded from machine-tier admission and continue through the
separate linear activation path until an explicit bounded activation stack is
implemented. This closes the invalidation risk without adding a compatibility
adapter or changing the checked package contract.

### 2026-10-13 — trusted admitted operation handle

The admitted native route now passes an internal capability into the aggregate
executor. After checked publication, the hot loop no longer repeats generic
thread, package, operation identity, frame, contract, or per-operation `Busy`
validation. The capability is only reachable through the private native owner
path; ordinary execution retains all defensive checks.

A matched diagnostic acquisition kept all route counters and validated
responses unchanged. The call phase measured 2.765656–2.829045 ms, below the
previous admitted-route range of 2.838962–2.896696 ms. This remains diagnostic
CPU evidence because the profile adds clock reads; it is not a Node.js parity
claim. The separate nested-machine-call safety correction remains active:
machine tier excludes nested `CALL_DIRECT` until a bounded activation stack is
implemented.

## 2026-10-13 — source startup owner publication trace

A successful current source-lane trace for ordinary `vj run vjblog/api.vj` is
archived in `docs/plan/evidence/2026-10-13-vjblog-source-startup-current-r1/`.
The ReleaseFast C++ product process reached listener readiness at 57.295 ms and
the first qualified `/health` response at 68.293125 ms. The largest recorded
phases were package discovery (8.556 ms), dependency admission (8.127 ms),
checked-program lowering (14.870 ms), checked-program admission (8.831 ms),
and native-image emission (5.053 ms). These nested durations are attribution
boundaries and must not be summed.

This trace narrows the startup root cause to the source publication pipeline:
source package discovery and dependency admission are followed by lowering and
another admission/publication boundary before the execution owner is ready.
The next design is a single authenticated package-owner publication transaction
that transfers the checked graph, lowering result, publication certificate, and
tier metadata together. This follows mature language runtimes' separation of
front-end validation from reusable executable ownership; it is not a cache or a
prepared benchmark lane. The post-listener native promotion and relocation
events will be investigated separately for first-request coupling.

The acquisition passed the sampled response contract but does not establish full
VJ/Node semantic parity or a performance gate.

### Safety correction — host-effect replay on native fallback

Review found that native direct-call admission could accept a callee containing
`CALL_HOST`, execute a completed host effect, then fall back to the managed
callee when a later nested call was unsupported. That could replay an externally
visible effect such as rate-limit consumption. Until a real deoptimization
checkpoint can resume after the last completed instruction, native direct-call
admission now rejects `CALL_HOST` bodies. The managed path remains the single
execution owner for those bodies. This is a correctness boundary, not a
performance optimization.

ReleaseFast compilation, `make check-vj-component-tiers`, and the real VJBlog JWT
HTTP integration passed after the change.

### Safety correction — transitive native eligibility and allocation

A second review found two fallback hazards in the native linear tier. Nested
`CALL_DIRECT` previously entered a callee without checking that callee's full
native eligibility certificate was valid, and allocating operation plans could
mutate the heap before an unsupported later instruction forced managed replay.
Native direct admission now rejects allocating plans, and nested direct calls
must pass the cached transitive eligibility certificate before execution. This
keeps the tier limited to synchronous, nonallocating work with no partial heap
commit before fallback. A resumable deoptimization checkpoint remains a future
requirement before allocation or effectful operations can re-enter this tier.

ReleaseFast compilation, `make check-vj-component-tiers`, and the real VJBlog JWT
HTTP integration passed after this correction. No performance claim is made.

## 2026-10-14 — source publication transaction boundary

Source inspection confirmed that the current linked-publication helper is not yet
the required single source transaction: with an installed dependency, the product
first publishes the application owner to obtain certificates and then links and
publishes the closure. The new design contract in
`docs/design/vj-incremental-package-owner-format-2026-10-12.md` makes the missing
boundary explicit. The replacement must admit the application against the final
linked type graph once, reuse dependency certificates per authenticated owner,
and expose neither intermediate owner until the closure is complete.

The contract adopts immutable export-data/crate-metadata ownership from Go and
Rust and the authenticated linking/tier boundary used by JVM and LuaJIT-style
runtimes. It is a design decision, not a benchmark result. Implementation starts
by making per-package certificate inputs explicit, then removing the source
application's preliminary publication without weakening full static validation.

## 2026-10-14 — semantic validation versus executable lowering

The source trace and current lowering code show a deeper startup constraint than
link wrapper structure: complete static validation is required for every
transitive body, but executable CFG lowering is also performed eagerly for every
admitted execution instance before the first response. The replacement design
now separates these contracts in
`docs/design/vj-source-lazy-lowering-2026-10-14.md`.

The target is a V8-style demand-driven lowering owner: all bodies remain fully
semantically checked and fingerprinted before user-visible effects, while only
the initial entry closure is lowered before readiness. Deferred bodies acquire a
shared `(package generation, function identity)` lowering job on first call and
publish an immutable body atomically. This is the architectural route to remove
source-startup work without weakening static validation or adding a benchmark
shortcut. Implementation has not started yet; no performance result is claimed.

## 2026-10-14 — executable instance count evidence

Added diagnostic-only lowering count events and captured a fresh source-cold
VJBlog run in `docs/plan/evidence/2026-10-14-vjblog-source-lowering-count-r1/`.
The current path discovered 255 checked execution instances and 44 lambda
instances before listener readiness. Function-body lowering took 6.971 ms,
while the complete checked-program lowering phase took 23.142 ms; checked
program admission took 9.704 ms. The first qualified `/health` response was
124.282583 ms after process start.

This is the first direct evidence quantifying the executable instance set on the
source startup path. It supports separating complete semantic validation from
demand-driven executable lowering, while avoiding the unsupported claim that
all 255 instances are uncalled. The count instrumentation is diagnostic only;
no Node.js or performance-gate claim is made.

## 2026-10-14 — corrected lowering-count evidence

The count instrumentation was corrected so execution-instance and lambda counts
are emitted as explicit `kind: "metric"` records with a numeric `value`, rather
than being encoded as duration values. A fresh source-cold run is recorded in
`docs/plan/evidence/2026-10-14-vjblog-source-lowering-count-r2/`.

The run observed 255 checked execution instances and 44 lambda instances before
listener readiness. Listener readiness was 63.948 ms and the first qualified
`/health` response was 81.292 ms. Function-body lowering took 3.711 ms,
lambda-body lowering 0.113 ms, complete checked-program lowering 16.385 ms,
and checked-program admission 9.575 ms. Ten responses passed the validation
contract. The earlier r1 trace is superseded for count encoding; neither run is
a Node.js comparison or a performance-gate result.

## 2026-10-14 — single linked source publication transaction implemented

The source compiler no longer publishes the application owner as an intermediate
admitted package when an installed dependency is present. The raw checked
application tables and the authenticated dependency tables now enter one
closure-link transaction; the linked table is admitted once after relocation.
The linker installs authenticated direct-call targets even when detailed caller
certificates are deferred to final linked admission. This removes the previous
application admission and re-publication cycle from the source startup path
without weakening the final CFG/type admission boundary.

ReleaseFast installation, `make check-vj-component-tiers`, the VJBlog JWT
migration rehearsal, and the real HTTP JWT security integration passed after
this change. A new performance result has not been published; the next source
trace must measure the revised phase boundaries before any startup claim is
made.

A fresh source-cold diagnostic after the change recorded listener readiness at
68.434 ms and the first qualified `/health` response at 82.293333 ms. The trace
contains no `cpp.checked-program-admission.app-unit` phase; linked publication
was 8.146 ms and final checked-program admission was 8.383 ms. The previous
single sample is not used to claim a speedup because startup variance has not
been characterized with repeated rounds. The new evidence is in
`docs/plan/evidence/2026-10-14-vjblog-source-publication-r1/`.

## 2026-10-14 — deferred semantic bodies are not the replacement seam

Source inspection found that VJ already has a legacy deferred semantic-body
mechanism, but the current C++ product explicitly disables it and
`CheckedCompilationGraph::admit` rejects declaration-only owners. Enabling that
flag would defer type checking itself and violate the selected complete-static-
validation contract. The replacement therefore keeps complete semantic
validation and moves the deferred boundary to executable CFG/native lowering.

The required lifetime owner is `CheckedSourceOwner`, which pins the analyzer,
arena, AST annotations, type context, and checked graph. The next implementation
step is an authenticated deferred executable descriptor owned by that generation;
it must not expose raw AST pointers or reuse the retired VM lazy-bytecode path.

## 2026-10-14 — mature implementation cross-check for the next seam

The external design check confirms three compatible mechanisms for the next
replacement step: V8 separates immediately executed functions from lazy
compilation; Go publishes deep export data so importers need direct dependency
metadata rather than re-reading the full transitive source graph; and Swift
records per-input dependency state so unchanged owners can be reused without
recompiling the whole module. Rust's incremental compiler similarly reuses
stable compilation work products. VJ's next owner format must combine these
ideas while retaining complete semantic validation: immutable checked export
metadata, a source-owner generation, and separately authenticated executable
body descriptors.

## 2026-10-14 — source generation lifetime attached to executable owner

The product path now groups `Frontend` compiler storage into a shared
`FrontendStorage` owner containing the analyzer, arena, source text, parser,
package session, and type context. `vj_cpp_product_compile` transfers an opaque
shared generation token to the admitted `CheckedSourceProgram`; a prepared
component therefore pins the complete source generation for future deferred
lowering work instead of borrowing an analyzer that may already be destroyed.
The token is intentionally opaque and is not serialized into artifacts.

ReleaseFast installation, `make check-vj-component-tiers`, and the VJBlog JWT
migration/security integration passed after this ownership change. Deferred
lowering is not enabled yet; this change establishes its lifetime boundary.

## 2026-10-14 — non-async mature-runtime rules fixed

The replacement design now fixes the non-async mechanisms alongside the V8
continuation direction. Go/Rust/Swift-style package metadata and dependency
fingerprints own reuse; LLVM/Swift-style typed ABI records own synchronous
calls; Rust/Swift/JVM-style value and lifetime rules own representation;
V8/JVM/LuaJIT/.NET feedback owns tier promotion; and Go/Rust/JVM ownership and
safepoint rules own memory and code lifetime. These are implementation rules,
not independent backends or optional optimizations.

The next code seam remains the authenticated deferred executable descriptor:
complete static checking stays before publication, while executable lowering is
published per function generation and shared by concurrent callers. No source
startup or Node.js comparison is claimed until that descriptor, its atomic
publication, invalidation, and product-path correctness tests exist.

## 2026-10-14 — shared executable-body job kernel

Added `CheckedExecutableBodyJobRegistry` as the first implementation slice of
that seam. Requests contain only package identity, package-generation
fingerprint, stable function identity, and body fingerprint. Concurrent callers
share one `std::shared_future`; a lowering result is accepted only when its
monotonic generation epoch is still current. Replacing a package generation
retires indexed old jobs, and generation reuse cannot resurrect an in-flight
result.

The concurrency test exercises eight callers and verifies one lowerer and
stale-generation rejection. Header and test translation units pass C++20 syntax
checks. This is an isolated ownership kernel; the product call path still does
not use deferred executable lowering, so it is not a startup improvement claim.

The registry is now owned by each published `CheckedSourceProgram` that has an
authenticated package-owner generation; those generations register at
publication time and share that owner through later managed and tiered
execution. Publications without that owner deliberately expose no registry
instead of a permanently stale one. The call path still has no demand-driven
body lookup, so this remains a lifecycle integration step rather than a
lazy-lowering or performance result.

The next inspection found the exact product seam: native and managed frame
entry still index `source()->functions()` directly at many call sites. The
registry cannot be inserted around that vector without copying bodies or
creating a second owner. The next implementation must move body resolution
behind an immutable `CheckedComponentProgram` provider before enabling demand
loading; this is now the active architectural blocker for the product cutover.

The first provider seam is now implemented: `CheckedComponentProgram` exposes
one immutable `executable_body()` boundary returning an owning aliasing
`shared_ptr`. Root binding plus the native machine and linear direct-call paths
hold that owner through use, so generation retirement cannot invalidate an
active body. Existing eagerly published tables remain the fallback; when an
authenticated package-owner registry exists, publication is checked against a
private body proof and the registry retains the same source owner without
copying function tables. The component-tier build and its product-session
acceptance test pass. Demand-driven lowering is still disabled, so this is a
lifetime and ownership cutover, not a startup or throughput result.

The scheduler's asynchronous indirect-call, effect-boundary, and direct-call
paths now resolve executable bodies through the same provider. A missing body
for a direct language call fails before the generic host-effect handler, so a
provider failure cannot be reinterpreted as an external effect. The component
tier acceptance target and C++ syntax checks pass after this migration. The
remaining direct source-table accesses are outside this first scheduler seam;
they must be removed before demand-driven lowering is enabled.

The full `ComponentJobFrames` execution owner is now on that boundary. Root
liveness, managed and indirect calls, await and effect completion, tier
promotion checks, native admission, scalar and linear native calls, host/global
callbacks, and native direct handoff all retain an owning provider result. The
file has no remaining direct `source()->functions()` access. Missing bodies are
rejected or handed back to the scheduler according to the owning path. C++
syntax checks, component-tier acceptance, and code review pass. Other component
owners still need the same migration before deferred body substitution can be
enabled.

The remaining component owners are now migrated as well: HTTP completion,
boundary pumping, trace planning, literal pooling, host completion, product
HTTP-effect discovery, baseline compilation, and native-image emission all use
the authenticated owning body provider. A repository search finds no direct
`source()->functions()` access under `engine/cpp/include/vj` or
`engine/cpp/src`. Component-tier acceptance, C++ syntax checks, and the
cross-component code review pass. Deferred body substitution is still disabled;
the next seam can now add demand-driven lowering without leaving a second body
authority behind.

The lowering profile now separates two previously aggregated costs:
`cpp.lowering.execution-instances.collect` covers checked instance interning
and its semantic body scan, while `cpp.lowering.discovery-publication` covers
the transfer of discovered roots, lambdas, captures, and host signatures into
the lowering context. These are diagnostic events only; no performance claim
is made until a fresh source-cold trace records them on the representative
product workload.

This repository-wide provider cutover removes the last known duplicate body
authority before demand-driven lowering. It does not change startup cost or
constitute a performance result: all executable bodies are still eagerly
lowered today.

## Package discovery and dependency admission attribution (2026-10-12)

The ordinary source-cold VJBlog path now emits phase-level package evidence.
The run is archived under
`docs/plan/evidence/2026-10-12-vjblog-package-admission-attribution-r3/` and
reached `listener.ready` successfully.

The 20-module package spent 16.079 ms in import traversal and source-module
loading. Declaration indexing (0.123 ms total) and re-export indexing
(0.011 ms) are not material owners. Dependency admission spent 21.291 ms in
total across 20 module owners; the slowest individual owner was 5.700 ms.
These results identify source-module loading and repeated per-owner admission
as the next architectural bottleneck, rather than export indexing.

The replacement design decision is to move the ordinary product path toward an
authenticated immutable package interface and executable-body provider. Entry
startup should validate package identity and dependency contracts, then admit
only executable bodies reachable from the entry graph. This must preserve
semantic identity, version and failure checks, and ordinary runtime behavior;
it cannot be implemented as a cache-only or benchmark-only bypass. The new
trace instrumentation itself is diagnostic and makes no Node.js parity claim.

## Artifact startup attribution (2026-10-12)

After producing a checked artifact with the same ReleaseFast executable, three
ordinary adjacent-artifact launches reached `listener.ready` in 18.222 ms,
17.664 ms, and 23.712 ms. Artifact digest verification took 3.694–5.401 ms.
Call-site restoration was 0.638–0.837 ms; direct sites accounted for
0.495–0.666 ms, while closure and indirect sites were below 0.01 ms. The
artifact path emitted no package discovery or dependency-admission events.

This separates the two startup owners: repeated launches are already using a
single authenticated checked artifact, while source-cold launches still pay
semantic-pack hydration, source package discovery, per-module admission,
execution-instance collection, checked publication, and native-image emission.
The next implementation target is therefore the persistent package-owner
store and its source-cold reuse transaction. The artifact path must remain
unchanged and independently validated.

## Execution-instance collection attribution (2026-10-12)

## Semantic callable-fact publication (2026-10-12)

The semantic checker now publishes a `CheckedCallFact` for every call that has
passed argument, generic, receiver, and signature validation. Each fact retains
the checked expression, its owning function body, the authenticated target, and
the instantiated signature. The facts are owned by the semantic analyzer and
are cleared whenever that analyzer is reset or a new program analysis begins.

This is the first implementation step toward the Go/Rust/JVM-style immutable
call graph. The current lowering path still uses the existing AST discovery
visitor, so this is a publication boundary, not yet a startup improvement.
`make release` and `git diff --check` pass. The next step is a per-function
immutable index persisted in the package owner, followed by lowering validation
and removal of the duplicate AST scan.

The first integration review found that global initializers and function-value
calls do not always have a concrete declaration target. Facts are therefore
published only when a function owner, target, and instantiated signature are
all authenticated, and duplicate `(expression, owner)` publications are
discarded. Those dynamic or initializer calls remain on the existing callable-
use path until their own semantic owner record is defined; they are not counted
as complete call-graph coverage.

## Call-fact index diagnostic (2026-10-14)

The fresh source-cold VJBlog trace is archived under
`docs/plan/evidence/2026-10-14-vjblog-call-fact-index-r1/`. The immutable fact
index took 0.074 ms, while the remaining body scan took 7.986 ms and total
execution-instance collection took 8.129 ms. Checked-program lowering took
15.523 ms and listener readiness was 63.628 ms in this run.

This rules out the index itself as the bottleneck. The next implementation must
publish complete body facts during semantic admission and remove the duplicate
AST visitor; another lookup cache or index optimization would not address the
measured cost.

The first lowering cut now consumes semantic call facts directly for function
body calls: the AST callback no longer resolves or retains those static edges.
Global initializer and dynamic function-value calls remain on their existing
path until their owner facts are published. This is a semantic ownership cut,
not yet a full body-scan removal or a performance result.

The earlier source-cold trace separated execution-instance collection into
definition registration, interning, global scanning, and body scanning.
For 255 collected instances, registration was 0.013 ms, interning 0.002 ms,
global scanning 0.004 ms, and body scanning 7.074 ms. The total collection
phase was 7.106 ms.

The confirmed owner is repeated AST traversal of already semantically checked
function bodies to rediscover callable edges. The replacement design should
publish callable edges during semantic admission and persist them with the
package owner, so executable lowering consumes an authenticated immutable call
graph. The instrumentation is diagnostic only; the call graph has not yet
been migrated and no performance improvement is claimed.

### 2026-10-14 semantic body-fact publication

The semantic checker now publishes an owned index of authenticated expression, declaration, and pattern nodes together with their function-body owner. The C++ lowering path consumes this index for function bodies and retains the previous AST discovery path only when a body has no complete semantic fact set. This removes the second expression-level discovery traversal from eligible bodies while preserving a correctness fallback for incomplete owners. The change has passed the ReleaseFast build and the component-tier test; no end-to-end performance result is claimed until a fresh source-cold trace confirms that the fact path is complete and semantically equivalent.

### 2026-10-14 lambda owner propagation

Lambda body checking now inherits the enclosing `ASTFuncDecl` owner when it creates a temporary type checker. Expression, block, and nested lambda inference therefore publish facts under the same owner consumed by lowering. The temporary AST fallback for lambda-containing functions was removed after review confirmed owner propagation and capture/type-root handling. The component-tier test and ReleaseFast build pass; a fresh source-cold benchmark is still required before claiming a startup improvement.

### 2026-10-14 body-fact experiment result

The first end-to-end body-fact experiment was rejected as a product optimization. In the ordinary VJBlog source-cold path, the experimental run completed semantically but measured approximately 63.9 ms for call/body-fact indexing and 96.4 ms for body discovery. The added cost came from aggregating facts across analyzer owners during lowering and exceeded the removed AST work. The feature is therefore disabled by default and requires `VJ_ENABLE_BODY_FACTS` for isolated experiments. Normal product execution remains on the previously validated path. The next design must partition facts by package and owner during semantic publication so lowering performs no global aggregation.

### 2026-10-14 owner-partitioned body-fact index

The semantic analyzer now records body-fact positions under each owning
`ASTFuncDecl` at publication time. Lowering resolves the root declaration's
admitted semantic owner and reads only that owner's indexed positions; it no
longer scans every module's body-fact vector and filters by owner. Each index
position is bounds-checked, and reset clears the facts, deduplication keys, and
owner index together. The ReleaseFast build, component-tier test, and review
pass. This removes the measured lowering-side aggregation defect; it is not yet
an end-to-end startup result because the experimental fact path remains gated
until a fresh source-cold trace proves complete semantic coverage.

### 2026-10-14 complete semantic body-fact path

Contextual expression checking now publishes facts as well as the ordinary
expression dispatcher. This closes the missing aggregate-expression case that
caused the first product integration to fall back for `authLoginRoutes`.
Lowering now uses owner-indexed body facts for all source-owned functions, and
call facts are indexed by caller so each function no longer scans every module's
call-fact vector. The normal VJBlog source-cold run completed with 255 fact-body
functions and 0 AST-fallback functions. Its trace is archived under
`docs/plan/evidence/2026-10-14-vjblog-body-facts-r17/`.

The same path is active for the standard-library aggregate build; `make
release` and `make check-vj-component-tiers` pass. This is a root-cause change,
not yet a Node.js parity result. The remaining body-scan cost must be measured
against the previous source-cold trace after the evidence is independently
archived.

### 2026-10-14 AST body fallback retired

After contextual aggregate expressions were added to semantic publication, the
representative VJBlog path reached 255 fact-backed functions with zero AST
fallback functions. The source-function fallback was then removed: a non-empty
source body without an owner-indexed fact set is now a compilation error. Only
global initializer discovery remains on its separate initializer path. The
standard-library aggregate build, component-tier test, and a fresh ordinary
source-cold VJBlog launch pass. The latest trace is archived under
`docs/plan/evidence/2026-10-14-vjblog-body-facts-r18/`.

### 2026-10-14 external aggregate boundary correction

The source-body fallback retirement does not apply to installed aggregate
definitions: those definitions have no semantic analyzer owner in the current
package graph, so their authenticated ABI discovery still uses the legacy
callback until an equivalent persisted fact record exists. The callback now
skips call rediscovery only for source-owned functions with semantic body facts;
external aggregate calls continue through the legacy retention path. A review
found and corrected this boundary condition before acceptance.

The corrected implementation passed `make release`,
`make check-vj-component-tiers`, and a fresh ordinary VJBlog source-cold launch.
The launch trace is archived under
`docs/plan/evidence/2026-10-14-vjblog-body-facts-r19/`: call-fact indexing was
0.196 ms, body scanning was 12.721 ms, 255 source functions used body facts,
and the AST-fallback function count was 0. Generated `vjblog/*.vjp*` products
were removed after the run. This confirms removal of repeated AST discovery for
the source-owned function bodies in the representative path; it does not claim
Node.js parity.

### 2026-10-14 fact-scan cost decomposition

The next source-cold trace decomposed the fact-backed collection path into
15,566 body facts, 2,016 authenticated call facts, 17 root-type requests, and
zero conversion-provenance links. The representative body scan remained about
14 ms, so the short-lived call-site cache experiment was rejected: its key did
not encode the complete generic argument identity used by execution-instance
interning, and it produced no measured reduction. It was removed before the
final build.

The retained changes are limited to per-instance type-resolution memoization,
per-discovery root deduplication, and avoiding an unused binding set plus a
redundant callable lookup for already checked calls. ReleaseFast build,
component-tier tests, and `git diff --check` pass. The evidence trace is
`docs/plan/evidence/2026-10-14-vjblog-body-facts-r25/`; this is diagnostic
progress, not a parity claim.

## 2026-10-14 checked-body summary correction

The first lowering-only summary implementation exposed two correctness defects before it could replace the source-body scan:

- the synthetic empty aggregate entry function was source-owned but had no body facts; it must be accepted as an empty body, while non-empty source-owned bodies still fail closed when facts are absent;
- summary roots were initially captured before recursive type checking had written final expression types. This produced missing canonical type anchors in direct CFG lowering.

The owning fix is now in the semantic owner boundary. `type_check_function_body` rebuilds each `CheckedBodySummary` from the authenticated facts after the body has completed, including final inferred types, checked call signatures, conversions, lambdas, host contracts, and non-call function-valued uses. Lowering consumes the summary and publishes those callable uses without revisiting the function AST. The source-body visitor remains only for external installed aggregates with no source analyzer.

Validation completed after the fix:

- `make release` passed, including the generated standard-library checked program and semantic pack;
- `make check-vj-component-tiers` passed;
- `git diff --check` passed.

This is a correctness and duplicate-traversal removal result. No Node.js performance conclusion is claimed from it. A fresh ordinary VJBlog source-cold trace is still required after the next product-path gate.

## 2026-10-14 source-cold product-path recheck

A complete ordinary VJBlog source-cold run now passes after correcting the owner-index selection: source functions with an indexed fact vector use that vector; the summary fallback is used only when an owner has no fact index. This matters because selecting a summary whenever one existed silently bypassed the complete fact set for `main` and failed on a contextual function-valued grouping expression.

Evidence: `docs/plan/evidence/2026-10-14-vjblog-body-facts-r34/summary.json`.

The run used the normal `vj run vjblog/api.vj` command, an empty source cache, an isolated populated SQLite fixture, five validated requests, and one source-cold round. It reached the listener at 71.710 ms and the first qualified health response at 81.555 ms. All five responses had validated bodies and headers and the process exited cleanly.

The trace confirms the architectural boundary is now correct: `cpp.lowering.instances.ast-fallback-functions = 0`, `fact-body-functions = 255`, `fact-count = 15,872`, `call-fact-count = 2,016`, and `body-scan = 14.566 ms`. This does not yet prove a performance gain: the remaining cost is now fact interpretation and call-instance admission, not a second AST body traversal. The next root-cause task is to reduce that authenticated fact/call work without weakening semantic coverage.

## 2026-10-14 fact/call admission decomposition

The next source-cold diagnostic split the remaining body admission cost without changing the workload contract. Evidence: `docs/plan/evidence/2026-10-14-vjblog-body-facts-r35/summary.json`.

For the ordinary VJBlog source lane, `cpp.lowering.instances.body-scan` was 13.487 ms. The authenticated fact scan accounted for 7.309 ms across 15,872 facts, while call-fact retention accounted for 6.092 ms across 2,016 calls. The AST fallback count remained zero. This identifies two real owners: per-fact interpretation and per-call instance interning. No cache-only or Node comparison claim is made.

An attempted switch to the compact summary as the primary source lowering input was rejected by the product gate: a contextual function-valued grouping expression still lacked an instance-local canonical anchor. The source fact vector remains the correctness owner until that summary contract carries every expression shape and its callable identity. The new timing counters remain in place so the next change can be judged against these two owners.
## 2026-10-14: fact fast-path recheck (r38)

The source-cold VJBlog product path was rebuilt with the restricted callable
lookup in `CheckedBodyDiscovery::scan_facts`. The change only queries the
callable-use map for identifier, member, and scope expressions; literals,
operators, arrays, and other expression facts no longer perform that lookup.

The ordinary source lane still validated all five responses and exited cleanly.
The measured trace was:

| Metric | r38 |
| --- | ---: |
| Ready time | 80.299 ms |
| Listener ready | 69.457 ms |
| Body scan | 14.036 ms |
| Fact scan | 7.696 ms |
| Call-fact retention | 6.204 ms |
| Fact-backed functions | 255 |
| Body facts | 15,872 |
| Call facts | 2,016 |
| Validated responses | 5/5 |

Compared with r35, fact scan moved from 7.309 ms to 7.696 ms and call-fact
retention from 6.092 ms to 6.204 ms. This is noise-level movement, not a
performance improvement. The result rejects callable-map lookup as the
dominant cause. The remaining root cause is per-fact lowering work: resolving
and retaining 15,872 semantic facts and 2,016 call facts into instance-local
state. The next design cut must publish a compact owner-level executable plan
during semantic checking and let lowering consume that plan directly; merely
replacing the AST walk with another fact walk is insufficient.

`make check-vj-component-tiers` passed after the change. Generated product
artifacts were removed after the run.

## 2026-10-14: compact owner summary becomes the lowering input (r42)

The ordinary source path now prefers the immutable `CheckedBodySummary`
published by semantic checking for every source-owned function. The indexed
body-fact vector remains only as a compatibility fallback for owners that do
not publish a summary. Summary publication was completed with the function
return contract, checked formal types, and a final implicit-expression pass so
contextual return expressions retain canonical type anchors.

The source-cold VJBlog run passed the ordinary product path and validated all
five responses. The trace recorded:

| Metric | r42 |
| --- | ---: |
| Ready time | 76.287 ms |
| Listener ready | 67.340 ms |
| Throughput (5 requests) | 2,160.29 requests/s |
| Body scan | 13.597 ms |
| Fact scan | 0 ms |
| Call-fact retention | 6.495 ms |
| Summary-backed functions | 255 |
| Fact-backed functions | 0 |
| Fact count consumed by lowering | 0 |
| Validated responses | 5/5 |

This removes the measured 7.6 ms per-fact scan from the normal source path and
moves lowering to an owner-level summary. It does not yet remove eager CFG
construction or call-fact retention for all reachable functions; those remain
the next structural cost to eliminate through deferred per-body publication.
`make check-vj-component-tiers` and `git diff --check` passed. Generated
product artifacts were removed after the run.

A three-round source-cold recheck (r43) kept the summary path active in every
round: ready times were 80.582, 73.998, and 80.235 ms; listener-ready times
were 67.850, 65.286, and 72.814 ms; all rounds validated 5/5 responses; and
fact scan remained 0 ms. Throughput varied from 1,131.65 to 3,046.92 requests/s
for this five-request smoke workload, so it is retained as regression evidence,
not as a Node parity claim.

The diagnostic was then split into `summary-body-functions` and
`fact-body-functions`. r44 confirmed 255 summary-backed functions, 0
fact-backed functions, 0 fact-scan milliseconds, and 5/5 validated responses.
Its single-round timing was 90.448 ms ready and 79.504 ms listener-ready, so
that run is treated as a correctness/ownership confirmation rather than a
performance claim because the five-request workload is noisy.

The summary profile (r45) split the remaining 13.528 ms body-scan cost into
7.012 ms summary consumption and 6.325 ms call-fact retention. The nongeneric
`CheckedInstanceTypeView` path was then changed to return already-canonical
source types without entering the substitution memo table. r46 remained
correct (`5/5` responses) and measured 6.706 ms summary consumption and 6.455
ms call-fact retention. The change is a small local improvement, not a parity
claim; the structural next step remains deferred per-body publication.

The identity-view optimization was rechecked over three source-cold rounds
(r48). Summary consumption stayed between 6.918 and 7.447 ms, call-fact
retention between 6.464 and 7.084 ms, and every round validated 5/5 responses.
The change is retained as a semantic fast path, but the variation shows it is
not the dominant startup improvement. The confirmed architectural cost remains
eager publication of all reachable body metadata.

The deferred-body registry now publishes a successful `get_or_lower` result
into the same generation-checked `published_body` index used by existing
bodies. A conflicting function identity is rejected, and invalidated
registrations cannot publish. The component job test now asserts that a shared
successful job is observable through the canonical lookup. This closes the
registry publication gap required before scheduler-mediated deferred lowering;
it does not yet remove eager source lowering.

## 2026-10-14: root-cause correction after AST-rewalk audit

The current source-cold trace must not be described as a second AST walk in the
instance-discovery phase. The trace reports 255 summary-backed functions, zero
fact-backed functions, and zero AST-fallback functions. The remaining
`cpp.lowering.instances.body-scan` time is summary consumption plus call-fact
retention; the separate `cpp.lowering.function-bodies` phase is the actual
`CheckedExpressionCfg::lower_function` AST-to-CFG lowering pass.

A fresh ordinary source run after the summary path was rebuilt validated all
five responses. It measured 88.468 ms to health readiness, 76.079 ms to listener
readiness, 14.877 ms for instance body processing, 6.942 ms call-fact retention,
4.097 ms function-body lowering, and 5/5 validated response bodies and headers.
This is a correctness trace, not a Node parity result. The result confirms that
removing the already-fixed AST fallback would not solve the remaining cost: the
next root is eager instance/call-plan publication for 255 bodies, followed by
per-body AST-to-CFG lowering.

The required replacement is therefore not another cache or lookup tweak. The
semantic pass must publish an authenticated per-body execution descriptor and
resolved call-edge records once; source publication must lower only the entry
and demanded body jobs; `CheckedComponentProgram` must own a generation-aware
body provider instead of requiring a complete `functions_` table at freeze time.
Until that provider replaces the eager loops in `CheckedSourceProgram::lower_impl`
and `CheckedComponentProgram::build`, the startup root is not fixed.

## 2026-10-14: ordinary source startup no longer emits native image eagerly

The ordinary `vj run` source path now starts with the typed-slot tier and does
not emit a complete native baseline image before the listener is ready. The
existing feedback-driven `ComponentExecutionTiers` threshold remains the
promotion boundary; the native image is still emitted for explicit `--aot`
publication. This removes a cold-start compilation step from the ordinary
product path without adding a benchmark-only selector or changing the AOT
contract.

A fresh source-cold VJBlog run validated every response body and relevant
header (`5/5`). It measured:

| Metric | Before | After | Interpretation |
| --- | ---: | ---: | --- |
| Ready time | 88.468 ms | 74.172 ms | single-round improvement; multi-round confirmation required |
| Listener ready | 76.079 ms | 59.968 ms | single-round improvement; multi-round confirmation required |
| Body processing | 14.877 ms | 13.110 ms | normal run-to-run variation possible |
| Checked-program lowering | 24.472 ms | 21.111 ms | normal run-to-run variation possible |
| Native image phase | present | absent | structural change, not noise |

The evidence is stored under
`docs/plan/evidence/2026-10-14-deferred-native-cold-start/`. This is not a
Node.js parity claim. The next structural work remains deferred body/frame and
call-site materialization; the new executable-body provider boundary is now
available to replace the eager `functions_` publication safely.

A three-round recheck of the same ordinary source lane produced ready times of
81.978, 69.842, and 72.636 ms (median 72.636 ms), and listener-ready times
of 66.734, 60.704, and 61.197 ms (median 61.197 ms). Every round validated
5/5 response bodies and headers. The native-image phase was absent in all
rounds. These measurements support the structural removal and a likely
single-digit-to-low-double-digit startup reduction, but they are not a Node.js
comparison because this run intentionally omitted the Node control and used a
five-request smoke workload.

A review found and fixed a second ordinary-path violation: `vj build` was still
emitting a native image unconditionally even after source `vj run` stopped doing
so. Ordinary artifact publication now carries no native catalog; only explicit
`--aot` publication emits one. Artifact decoding also treats a zero native
section as absent instead of attempting to decode an empty image. A fresh
ordinary program artifact was built and launched through the normal `program`
lane with 5/5 validated responses; it reported no native image selection. This
keeps source and ordinary artifact startup on the same typed-slot-first
contract.

The executable-body provider slice is now present in both source and component
owners. Requests are authenticated by package generation, function identity,
and body fingerprint; concurrent requests share one job; successful results
are published under the same generation lock; invalidation removes jobs and
published bodies. This is an ownership boundary, not yet the performance
cutover: eager body lowering and eager frame/call-site construction remain in
place until the next migration slice.

## 2026-10-14: rejected identity-map reservation micro-change

The instance collector briefly reserved its publication maps from the already
known semantic fact counts. The change passed the release build and code review,
but an ordinary source-cold trace remained within the previous run-to-run range:
`body-scan` 13.156 ms, `execution-instances.collect` 13.567 ms, and
`checked-program-lowering` 22.191 ms. It was removed because it did not change
the measured startup cost. The confirmed root remains eager instance and call
plan publication, not hash-table growth.

The next implementation boundary is the authenticated body owner: semantic
checking publishes immutable per-body descriptors and call-edge records, while
source startup materializes only the entry body. Component frames, call-site
tables, and native storage must consume the generation-aware body provider on
demand; until those eager loops are removed, the whole execution graph is still
being published at startup.

## 2026-10-15: frame and call-site eager construction is an active replacement gate

The current `CheckedComponentProgram::build` still constructs every
`FunctionLayout` frame/block/target and then publishes all direct, indirect, and
closure call-site objects before the product can run. This is architecturally
invalid for the replacement even where a particular artifact trace shows a
small wall-time slice: an artifact trace measured `function-frame-block` at
0.415 ms and `call-sites` at 0.638 ms, while source publication currently
reports only the aggregate `source-component.freeze` interval. The absence of a
large isolated number is not evidence that the eager ownership model is sound.

The migration gate is now explicit: ordinary source and artifact publication
must retain only authenticated per-function descriptors. The first runtime
access to a caller must single-flight its immutable call-site catalog; the
second slice will single-flight the frame/block/target plan. Explicit AOT and
execution-image publication remain allowed to materialize all plans because
their contract is a complete image. No performance comparison will treat the
frame/call-site work as solved until unexecuted functions have zero materialized
catalogs and first-use costs are reported separately.

The first implementation scaffold now exists: each caller has a mutex/CV
publication state, and the managed frame advance path has one explicit
`ensure_call_sites` boundary. The release build passes. This scaffold is not a
performance change yet because the old aggregate site loop still marks every
caller ready. The next code change must move that loop into a caller-owned
builder and leave the state unpublished until first use.

The caller-owned builder is now implemented. Ordinary source publication
preallocates stable instruction-to-site slots and installs one authenticated
builder per caller, but does not construct `ComponentCallSite`, capture, or
dispatch objects. `ComponentJobFrames::advance` ensures the current caller's
catalog before reading those slots; concurrent callers of the same function
single-flight through the state mutex/CV. Explicit image restore and execution
image/AOT serialization call `ensure_all_call_sites` and retain the complete
image contract.

ReleaseFast compiled successfully. A source-cold VJBlog run reached listener
readiness at 61.895 ms and returned a validated `/health` response with status
200, body, and required headers. The trace reports `source-component.freeze` at
3.436 ms and contains no separate call-site construction phase. This is a
structural migration result, not a Node.js parity claim; first-use catalog cost
and multi-round response coverage remain to be measured.

## 2026-10-15 — Per-function plan materialization and corruption fix

The second lazy-construction slice is now implemented in the C++ component engine. Ordinary source and artifact publication resize stable `FunctionLayout` descriptor slots, retain admitted body metadata and index tables, and install a per-function single-flight builder. The builder constructs the frame, block plans, call target, operation plans, and native instruction storage only when `ensure_function_plan(function)` is first required. Image hydration and AOT/image emission still call `ensure_all_function_plans()` before publication and therefore retain their complete-materialization contract. Call-site builders request the caller and target plans before consuming their slots.

The first multi-package attempt exposed a real memory-corruption defect: descriptor construction initialized indirect-call indices, then an old eager-loop statement cleared the same vector after the descriptor had been published. The call-site builder consequently indexed an invalid indirect-site slot. The stale initialization was removed. The same pass rebinds `native_instructions` after moving a function plan into its stable slot so the span cannot reference moved-from storage. ReleaseFast compilation and `git diff --check` pass after these fixes.

A real VJBlog source-cold run using the ordinary `vj run vjblog/api.vj` path completed after schema migration. Evidence is retained in `docs/plan/evidence/2026-10-15-vjblog-frame-lazy-r1/`: `listener.ready` was observed at `56.799 ms`, and `/health` returned `HTTP/1.1 200` with the captured response body and headers. This validates the new lazy path and the representative product route; it is not a Node parity result, and no throughput or p95 claim is made from this run.

The descriptor and executable plan are still represented by one `FunctionLayout` type, although publication and consumption are gated by `FunctionPlanState`. Remaining work is to audit every public/direct reader, keep static validation eager, and then run the required correctness matrix before any equivalent Node benchmark.

The component product correctness gate was rerun after the per-function builder and corruption fix with `make check-vj-component-tiers`. Typed product sessions, initialization, interleaved roots, terminal failure, and retained managed results passed. This is a component-level correctness result, not full Express/VJBlog acceptance and not a performance result.

## 2026-10-16 — Direct-reader audit

The post-publication readers were audited against the new plan gate. Product entry points, scheduler root/call submission, HTTP coordinator startup, pump boundary completion, frame binding/advancement, baseline compilation, linked codec, and image construction call `ensure_function_plan` before reading executable fields. Lower-level operation, aggregate, string, and host helpers receive an already borrowed operation/frame and retain identity checks; they do not independently publish or construct plans. The component-tier correctness gate and the VJBlog source-cold health run both exercised these boundaries successfully.

This audit does not yet establish the final completion requirements: the public `FunctionLayout` still combines descriptor and executable-plan storage, and full Express/VJBlog lifecycle, cancellation, promotion, artifact startup, throughput, p95, CPU, memory, and Node-equivalent evidence remain outstanding.

## 2026-10-16 — Descriptor/plan separation

`FunctionLayout` has been replaced at the public component boundary by `FunctionDescriptor` plus an immutable published `FunctionPlan`. Descriptors retain identity, signatures, closure authority, stable call-site indices, root state, and the plan state; frames, blocks, call targets, operation tables, and native storage live only in `FunctionPlan`. Source/artifact publication creates descriptors and installs builders. `function_plan()` is the checked accessor for executable fields. Image/AOT paths still force all plans before publication. Core readers were migrated and no direct executable-field reads remain through `functions()[i]`.

Validation after the split: `make release` passed, `make check-vj-component-tiers` passed, and `git diff --check` passed. A real VJBlog source-cold run through the ordinary `vj run vjblog/api.vj` path completed successfully; evidence is in `docs/plan/evidence/2026-10-16-vjblog-descriptor-plan-r1/`, with `listener.ready = 62.647 ms` and `/health` returning `HTTP/1.1 200`. The startup value is not directly comparable to the previous run without repeated rounds and controlled conditions, so no performance improvement is claimed.

The remaining acceptance work is unchanged: full Express/VJBlog lifecycle and cancellation correctness, artifact startup, coordinated tier behavior, and equivalent multi-round Node measurements for startup, throughput, p95, CPU, and memory.

## 2026-10-16 — Artifact restore ordering fix

The first artifact startup attempt exposed a restore-only ordering defect. Image hydration published all `FunctionPlan` objects before registering the encoded direct/indirect/closure call-site indices. Plans copied empty index vectors, while descriptors were populated afterward; a direct call then failed with `cursor direct-call site has no frozen target`. The fix moves image plan publication after stable call-site index admission, preserving the immutable descriptor-to-plan snapshot invariant.

After the fix, ReleaseFast rebuilt successfully, VJBlog API and migration artifacts were regenerated through the normal `npm --prefix vjblog run build:api` path, and the migration artifact executed successfully. `make check-vjblog-native-artifact-startup` passed its ready/compiler-free/graceful-shutdown contract. `make check-vj-component-tiers` also passed again. No Node performance conclusion is drawn from these correctness results.

## 2026-10-16 — Representative product correctness gate

The ReleaseFast VJBlog GA gate was run with the rebuilt C++ component engine. It passed the native release boundary, package invalidation and cycle rejection checks, clean runtime bootstrap, schema lifecycle artifact checks, publish-worker source/program and cancellation checks, host-effects cleanup, public API HTTP integration, JWT/refresh/CORS/security integration, and client contract/build checks. The Linux container client build completed after the Docker process was allowed to finish. Generated `.vjp` products from the checks were removed after the run; retained evidence remains under `docs/plan/evidence/` and the check output is not a performance claim.

The older `make test-vjblog-integration` wrapper remains stale: its full-suite host files (`singleInstanceHost.vj` and `singleInstanceFastGate.vj`) are absent from the current repository. The GA gate uses the current product contracts and therefore provides the stronger available correctness evidence; the stale wrapper was not changed as part of the runtime migration.

## 2026-10-12: artifact hydration no longer eagerly materializes execution plans

The artifact restore path previously forced every `FunctionPlan` and every caller call-site catalog before publishing the component. That violated the same demand boundary already used by ordinary source publication and made unused functions pay frame, operation, native-plan, and call-site construction during startup. The restore path now retains the authenticated execution image on `CheckedComponentProgram`; it validates image cardinality and call-site identity during admission, then publishes each frame/operation/native plan and caller call-site catalog through the existing single-flight gates only when execution reaches that function or caller. Image encoding still explicitly calls the all-plan/all-call-site accessors, so serialization remains complete without making runtime startup eager.

Validation: `make release` passed; VJBlog API and migration artifacts rebuilt with the new executable; migration completed and `make check-vjblog-native-artifact-startup` passed with ready response and graceful shutdown; `make check-vj-component-tiers` passed. This removes the artifact-side eager frame/call-site construction; it is not a Node parity result.

## 2026-10-12: equivalent VJBlog source and program benchmark after lazy publication

The maintained HTTP harness ran the ordinary VJBlog contract against its Node
control with 10 qualified pairs at concurrency 1, 4, and 16. Every pair passed
the response status/body/header, keep-alive reuse, resource-sequence, and
graceful-shutdown checks. The source lane used ordinary `vj run app.vj` with a
fresh run root; the program lane used `vj build --emit program` followed by
ordinary `vj run artifact.vjp`. The raw reports are retained in
`docs/plan/evidence/2026-10-12-vjblog-lazy-frame-callsite-r1/`.

Median VJ/Node ratios from the 10-pair summaries were:

| Lane / concurrency | Ready time | Throughput | p95 latency | CPU/response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| source / 1 | 0.994x | 1.027x | 0.926x | 1.50x | 1.098x |
| source / 4 | 0.984x | 1.157x | 0.700x | 1.00x | 1.100x |
| source / 16 | 0.963x | 1.203x | 0.302x | 2.00x | 1.108x |
| program / 1 | 0.412x | 1.051x | 0.917x | 1.00x | 0.499x |
| program / 4 | 0.449x | 1.112x | 0.744x | 1.00x | 0.500x |
| program / 16 | 0.455x | 1.185x | 0.312x | 1.00x | 0.512x |

These are qualified representative results for the health/metadata workload,
not a full-language completion claim. The same matrix was then repeated on
`/api/posts`, which exercises database and business logic.

The `/api/posts` matrix also completed with 10 qualified pairs per lane and
concurrency, using the same database fixture and response contract. Median
VJ/Node ratios were:

| Lane / concurrency | Ready time | Throughput | p95 latency | CPU/response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| source / 1 | 1.004x | 0.989x | 0.939x | 1.50x | 1.090x |
| source / 4 | 1.044x | 1.059x | 0.883x | 1.25x | 1.092x |
| source / 16 | 0.977x | 1.115x | 0.317x | 1.50x | 1.101x |
| program / 1 | 0.410x | 1.033x | 0.828x | 0.50x | 0.502x |
| program / 4 | 0.447x | 1.061x | 0.868x | 1.00x | 0.503x |
| program / 16 | 0.449x | 1.089x | 0.328x | 1.00x | 0.517x |

The current fixed representative VJBlog matrix is therefore inside the initial
Node-equivalence threshold for startup, throughput, p95 latency, CPU, and RSS.
This does not close the broader goal: additional application shapes, source
compiler startup versus artifact startup accounting, and full-language semantic
coverage remain to be audited before declaring the goal complete.

The repository integration entry was also repaired. `make
test-vjblog-integration` previously referenced retired, absent
`singleInstanceHost.vj` and `singleInstanceFastGate.vj` files. Its maintained
runner now invokes the current GA product-contract gate directly, preserving
nonzero failure propagation. A fresh run passed the native build, package
invalidation and cycle checks, clean runtime/HTTP, schema lifecycle, publish
worker cancellation, host effects, public API, JWT/refresh/CORS/security, macOS
client, and Linux container client checks.

The canonical VJ Express HTTP harness then ran 10 rounds of 400 validated
requests at concurrency 1, 4, and 16 for both the stable shape workload and a
real global `next()` middleware workload. All Node, source, and program rounds
passed response and graceful-shutdown gates. Relative to the Node Express
control, source/program application-ready time was 0.937--0.997x, throughput
was 1.278--2.580x, p95 latency was 0.336--0.715x, and CPU per validated request
was 0.256--0.323x across the two workloads. Raw reports:
`docs/plan/evidence/2026-10-12-vj-express-lazy-frame-callsite-r1/shape.json`
and `middleware.json`. This is strong evidence for these fixed HTTP contracts,
but does not substitute for broader language and package coverage.

The VJBlog category-edit workload also passed 10 qualified source/Node and
program/Node pairs at its contract-required concurrency of 1. Source medians
were 1.000x startup, 0.976x throughput, 0.966x p95 latency, 1.000x CPU per
response, and 1.097x RSS. Program medians were 0.410x startup, 1.004x
throughput, 0.938x p95 latency, 0.750x CPU per response, and 0.501x RSS. Raw
reports are `source-node-category-edit.json` and
`program-node-category-edit.json` in the same evidence directory. This covers
the write/transaction path; it does not prove all language semantics or all
package shapes.


## 2026-10-12 — Eager-construction boundary audit

The frame and call-site publication boundary is now demand-driven for ordinary
source and artifact execution. `make check-vj-component-tiers` passed after the
change, and generated benchmark products were removed. Readers in the scheduler,
frame binder, HTTP coordinator, host executor, and product session call
`ensure_function_plan` before consuming executable fields.

The audit also found a separate upstream eager boundary that remains open: `CheckedSourceProgram::lower_impl` still calls `CheckedExpressionCfg::lower_function`,
`lower_lambda`, and `lower_global_initializer` for every admitted body during
source publication. This is not the frame or call-site boundary and must not be
reported as fixed. The next implementation must retain complete static checking
while moving executable body lowering behind an authenticated, generation-aware
per-body provider with private literal/capture pools and single-flight
publishing. Until that provider is wired into source publication, source-cold
compiler startup is not considered complete.


## 2026-10-12 — Authenticated per-body provider boundary

The C++ source/component path now exposes a real per-body publication boundary.
`CheckedExecutableBodyJobRegistry` authenticates package generation, function
identity, and body request identity; it owns single-flight jobs, immutable
published results, provider registration, and generation invalidation. Runtime
callers can request a body only through the provider-free API, so they cannot
inject a compiler callback or bypass owner validation.

The current provider intentionally aliases the already-published immutable body.


The provider boundary test now exercises the runtime-facing request API rather
than passing a lowerer into each request. Eight concurrent requests share one
registered provider invocation, and a generation change rejects the old request
and removes its provider. This verifies the ownership boundary independently of
source compilation.
This validates ownership, concurrency, and invalidation semantics but does not
claim a startup improvement. The next implementation replaces that provider
with a compiler-owned per-body lowerer backed by private literal/capture pools.
`make release`, `make check-vj-component-tiers`, and `git diff --check` passed;
Rust was not modified.


## 2026-10-12 — Source lowering context lifetime

`CheckedExecutionInstances` now supports an owner-owned diagnostic store and is
retained by `CheckedSourceProgram` after publication. The retained object keeps
the checked instance identities, generic type-substitution graphs, body
discovery facts, and their arena lifetime valid beyond `lower_impl`; deferred
providers no longer need to borrow a stack-local instance graph or caller-owned
diagnostic string. The existing eager lowering behavior is unchanged in this
slice, so no startup improvement is claimed.

`make release`, `make check-vj-component-tiers`, and `git diff --check` passed.


The source-owned context slice now retains the admitted compilation graph and
its execution-instance/type-substitution owner together. The product compiler
passes a shared graph owner into source publication; direct callers that do not
provide an owner do not retain the context. This prevents deferred work from
observing a dangling graph or caller-owned diagnostic string. The actual body
lowering timing remains eager until the provider is switched to private pools.

Validation after this lifetime change: `make release`,
`make check-vj-component-tiers`, and `git diff --check` passed.


The source-owned lowering context now also retains the immutable identity maps
used by body lowering: function, global, host, type, record-layout, variant,
and lambda identities. These maps are retained only when the caller supplies an
owned compilation graph; direct stack-only lowering does not retain borrowed
state. This is a lifetime and ownership prerequisite for private per-body
lowering, not yet a deferred execution result.

The release build, component-tier gate, and whitespace validation passed after
this change.


A source-owned `lower_deferred_body` operation is now available. It consumes
only the authenticated lowering context and lowers one checked function into
private literal, capture, and capture-type pools. The result is explicitly
marked non-executable until pool relocation and generation publication are
performed. This is the first function-level lowering operation separated from
the eager program table; the runtime provider is not switched to it yet.

`make release`, `make check-vj-component-tiers`, and `git diff --check` passed.


A reusable `CheckedProgramTablesLinker::relocate_function` primitive now copies
one private function body and applies authenticated function, global, capture, and
literal bases with overflow and bounds checks. It intentionally leaves package
type/layout remapping to the full linker and never mutates the private lowering
result. This is the relocation primitive required by deferred publication; the
provider is not connected until lambda and package-owner publication use it.

Validation: `make release`, `make check-vj-component-tiers`, and
`git diff --check` passed.


The source publication path now builds direct call-sites from caller frames and
checked call facts without materializing callee frames, operation plans, or
native instruction storage. Callee plans are demanded immediately before their
first scheduler or native activation through the existing per-function
single-flight gate. Async classification uses the admitted body descriptor;
source native activation classification waits for promotion-time callee
metadata. Image hydration retains eager target restoration because its persisted
image contract requires a complete catalog.

This removes cross-function frame and call-site eager expansion from ordinary
source startup. It does not remove source compiler body lowering or prove a
startup improvement; those remain separate gates. `make release`,
`make check-vj-component-tiers`, and `git diff --check` passed after this change.


The source-owned context now records every discovered lambda as an independent
descriptor: AST body, generic type view, stable function identity, and its
function or global owner. `lower_deferred_lambda` lowers one such lambda into
private pools using the same checked identities as ordinary functions. Lambda
code is still published through the eager path, so this change establishes the
identity and lifetime contract without claiming deferred startup behavior.

Validation: `make release`, `make check-vj-component-tiers`, and
`git diff --check` passed.

## 2026-10-12 — Async call-site metadata and lazy target-plan demand

Ordinary source call sites now retain the statically checked asynchronous
calling convention even when the callee `FunctionPlan` is not materialized at
publication. The scheduler uses that site metadata to route async direct calls
through Task creation instead of the synchronous managed-call boundary. The
fused async path now demands the target plan through the single-flight gate
before reading its target object. This closes the product-path gap exposed by
clean-machine onboarding after lazy frame/call-site publication.

Validation: the clean-machine onboarding contract, full local VJBlog GA gate,
component-tier gate, representative HTTP contract, ReleaseFast build, and
compiler-free native artifact startup all passed. Generated `.vjp` products
were removed after validation. No new Node performance result is claimed by
this correctness fix.

## 2026-10-12 — ReleaseFast equivalent Express remeasurement

After the correctness gate passed, the maintained Node/VJ HTTP harness ran two
rounds of 400 validated requests at concurrency 1, 4, and 16 for both the
stable Express-shaped workload and the global-`next()` middleware workload.
The source and checked-program lanes used ordinary `vj run` product paths;
responses, status, body, headers, and graceful shutdown were validated. Full
raw reports are retained at
`docs/plan/evidence/2026-10-12-vj-express-lazy-async-r1/shape.json` and
`docs/plan/evidence/2026-10-12-vj-express-lazy-async-r1-middleware/middleware.json`.

For the stable shape, VJ/Node ratios were: application-ready time
`0.713–1.010x`, throughput `1.978–2.244x`, p95 latency `0.362–0.807x`, CPU per
validated request `0.222–0.286x`, and resident memory at readiness
approximately `0.281–0.284x`. For the middleware workload, source/program
ready time was `0.557–1.176x`, throughput `0.960–2.945x`, p95 latency
`0.355–1.608x`, CPU `0.222–0.444x`, and resident memory at readiness
approximately `0.280–0.282x`.

These results pass the initial two-times Node threshold for this fixed
Express workload set. They are current evidence for these two applications,
not a full-language completion claim; broader package and semantic coverage
remain open.
## 2026-10-12 — declaration-parameter cache experiment rejected

A declaration-level parameter-vector cache was evaluated against the measured
execution-instance retention cost. Three ReleaseFast source-cold VJBlog runs
with the ordinary API path measured `execution-instances.collect` at `13.216`,
`13.320`, and `17.315` ms; the prior retained trace was `14.040` ms. The
variation overlaps the prior result, so this local cache does not establish a
real improvement and was removed. The retained evidence is archived under
`docs/plan/evidence/2026-10-12-execution-parameter-cache-vjblog-rounds-r2/`.

The result rules out this micro-level substitution cache as the next target.
The confirmed startup root remains the repeated owner-level admission and
publication work; the next change must move the checked package owner boundary
rather than add another local lookup cache.

## 2026-10-12 — frame and call-site eagerness is now an enforced contract

The ordinary checked-program publication test now asserts that function frames,
operation plans, and call-site objects remain absent after publication. It then
explicitly invokes `ensure_function_plan` and `ensure_call_sites` before reading
the entered function. This makes the demand boundary executable and prevents a
stale test from silently reintroducing eager frame or call-site construction.
The scheduler tests still contain legacy assumptions that require a separate
contract migration; they are not used as evidence of performance progress.

The next architectural owner is source body lowering: `CheckedSourceProgram`
still lowers every checked body before ordinary publication. That boundary must
be redesigned around an immutable deferred-body owner before another benchmark
claim is made.

## 2026-10-12 — scheduler test migration exposes remaining demand-boundary assumptions

The maintained scheduler fixtures now request function plans explicitly before
constructing test frames, so they no longer depend on a removed eager `frame`
field. Product compilation and the component-product regression gate remain
green. The full scheduler target is not yet an acceptance result: call/spawn
allocation and environment-root assertions still encode the old publication
timing and fail after demand materialization. Those failures are being treated
as contract migration work, not as performance evidence.

## 2026-10-12 — scheduler demand-boundary migration verified

The scheduler fixtures now validate the replacement contract: logical argument
coverage is checked independently of physical parameter moves, root enumeration
clears stale diagnostics before walking live bindings, and fused asynchronous
activations are measured by observable completion rather than internal slot
counts. `zig build test-component-scheduler` and `zig build test-component-product`
both pass. This verifies the scheduler and product correctness gates only; it
does not establish source-lowering latency or Node.js parity. Source publication
still lowers every checked body eagerly and remains the next architecture-level
task.

### 2026-10-12 — source lowering owner lifetime moved before body lowering

`CheckedSourceProgram::lower_impl` now constructs and retains the immutable
`LoweringContext` before lowering functions, lambdas, or global initializers.
The context owns the checked execution instances, identity maps, type/layout
maps, variant payloads, and lambda identities used by both the current eager
path and the deferred lowering API. This removes the previous lifetime flaw in
which deferred lowering could only copy stack-local maps after eager lowering
had already completed. It is an ownership prerequisite for request-time body
publication; it does not yet claim that eager CFG lowering has been removed.
The maps are moved into that owner rather than retained as duplicate local
copies, so the new boundary does not add a second identity/type graph.

Validation: `make release`, `make check-vj-component-tiers`, and `git diff
--check` pass. No new Node.js comparison was run because the source body
lowering path remains eager and the replacement correctness gate is incomplete.

The deferred-body relocation primitive now validates and rebases function
identities, direct-call/closure targets, capture ranges, global slots, and
string literal indices. Its focused regression covers both successful
relocation and invalid literal/capture inputs. This is the pool-publication
invariant needed before eager body tables can be removed; it is not itself a
startup improvement.

The executable-body registry now carries the body together with its immutable
literal, capture, and capture-type resources, validates their coherence, and
retains them across generation invalidation and shared requests. A source owner
can produce this complete payload through `lower_deferred_body_result()`;
runtime integration still waits for pool-index relocation into the component
owner.

`CheckedProgramTablesLinker::relocate_deferred_body()` now performs that
relocation as one body publication unit and rejects mismatched capture pools.
The focused regression verifies literal, function, global, closure, and
capture relocation together. The component runtime does not consume this unit
yet; the remaining integration work is to make its owner append the relocated
resources atomically before removing eager publication.

`CheckedSourceProgram::lower_deferred_body_result(function, bases, error)` now
performs lowering and relocation through the same source-owner API, returning a
registry payload whose indices already match the authenticated destination
owner. This closes the compiler-side half of the publication contract; the
component owner still needs to store and execute the payload lazily.

`CheckedComponentProgram` now owns a synchronized deferred-body catalog. A
relocated registry payload can be committed exactly once and is returned by the
single `executable_body()` lookup seam without forcing frame or operation plan
materialization. The product test covers this ownership handoff. The current
build still pre-publishes existing source bodies, so this is the owner path
needed for the next removal step rather than a completed lazy-startup result.

The component owner now has a synchronized deferred-body catalog and an
exactly-once `publish_deferred_body()` handoff. `executable_body()` checks this
catalog before the legacy source alias, so the owner can switch to relocated
payloads without changing frame or operation-plan APIs. The handoff is covered
by the component product test; eager source publication remains enabled until
runtime literal/capture consumers are migrated to the catalog resources.

Literal consumption now keys runtime string constants by `(function, shape,
local-literal-index)` and consults the body publication resources before the
legacy package literal pool. This prevents two deferred bodies from aliasing
identical local literal indices and gives the runtime a real consumer for
body-owned literal resources. Capture installation remains the next consumer;
eager body publication is still retained until both resource paths are
migrated.

Closure call-site materialization now selects capture records from the
published body resources when present and validates their range before reading
it; the legacy source capture table remains the fallback for existing eager
bodies. Literal execution and closure metadata therefore share one body-resource
lookup boundary. Full lazy publication is still pending because frame/shared
local admission and capture installation must also stop assuming the eager
catalog.

Function-plan materialization now resolves the executable body through the
component owner lookup seam at demand time instead of capturing the eager body
span in its builder. A published deferred body can therefore supply its own
CFG, frame shape, blocks, and operations to plan creation. Literal and closure
metadata consumers use the same seam. Shared-local classification is still
performed during source publication and remains the next eager dependency.

Shared-local classification now resolves each caller body and its capture table
through the component body-resource seam, with explicit range and slot checks.
This removes another direct dependency on the eager global capture table and
keeps frame admission consistent with a relocated body. The source build still
performs this classification for every body; moving the classification itself
to first plan materialization is the remaining startup-side step.

Shared-local classification now reads caller bodies and capture resources through
the same deferred lookup seam used by function plans and closure metadata, with
explicit slot validation. This makes the classification correct for relocated
bodies, but it still runs for every body during component build; deferring the
classification itself requires semantic capture summaries independent of CFG
lowering and remains the next startup redesign step.

Shared-local classification is now a first-plan operation for source publication.
Component construction allocates only per-function state gates; it no longer
walks every executable body or capture range to build frame shared-local sets.
The first demanded plan builds one authenticated shared-local graph, preserving
both caller and target slot marking, then publishes immutable per-function
results. Image hydration keeps its serialized frame certificate path. This
removes another startup-time frame dependency, while the source owner still
retains the larger eager CFG publication that must be removed next.

The source owner now retains its immutable lowering context for both graph-backed
and direct publication APIs. Deferred body requests therefore have one valid
owner boundary regardless of entry path; request-time lowering no longer depends
on a temporary compilation-graph wrapper. This fixes the ownership precondition
for replacing the remaining eager source-body loop. It does not claim that the
loop has been removed: source publication still materializes CFG bodies before
admission, so the ordinary cold-start gate remains open.

The eager function-body lowering loop now uses bounded parallel workers. Each
function lowers into private literal/capture/type pools; publication then
relocates those pools into the authenticated program tables in deterministic
function order. This removes shared mutable compiler-pool contention and keeps
function identities and resource indices stable. Lambdas and global initializer
bodies remain on the serial path because their instance ownership and global
initialization ordering still need an explicit independent publication contract.
This is a wall-time reduction within the current eager design, not the final
lazy source-publication fix.


## 2026-10-12 — eager body loop replaced by source lazy declarations

The bounded parallel lowering experiment recorded above is historical and is not the current implementation. It was superseded by source-owned lazy function declarations. Ordinary source publication now retains semantic facts and lowering ownership, publishes authenticated function signatures and parameter roots, and defers executable CFG/frame/call-site construction until a function plan or authenticated image explicitly requests it. The source path was exercised with a real `main -> helper` program in both Debug and ReleaseFast builds; both completed `vj run` successfully. This is a correctness seam result, not a Node parity claim. Linked multi-package owners, closure shared-local summaries, and the standard-library aggregate build still require separate gates.


## 2026-10-12 — linked package owner handoff for deferred bodies

Linked source publication now retains the application and dependency package owners instead of discarding the lowering providers. Component demand resolution authenticates the flattened function identity, selects the package-local symbol, and relocates function, global, capture, and literal indices into the linked generation before publication. The implementation compiles with the component library target. A full dependency workload still needs a current artifact fixture and correctness gate before this path can be called complete.

## 2026-10-12 — lazy lambda bodies and authoritative frame layout

Lambda bodies now use the same lazy declaration and authenticated materialization
boundary as ordinary source functions. This removes eager lambda CFG, frame, and
call-site construction from source publication. Materialization updates the
function frame base from the body-owned value layout before call-target planning;
the body layout is authoritative for formal destinations and range shapes. The
component target builds successfully, and the complete `zig build` stdlib
aggregate succeeds. This closes the observed checked-local and invalid-formal
failures at the eager-to-lazy seam. A full linked application correctness run and
the ordinary product entry-point gate remain open.

Artifact construction now follows the same owner boundary: image construction
materializes a source-owned body, relocates its literal and capture resources
into the package tables, and only then emits tables, type transfer, and function
certificates. This removes the previous certificate-before-body race and keeps
frame/call-site metadata tied to one authenticated table generation. The
component product, scheduler, aggregate test, and stdlib build gates remain
green. A direct `vj build` of a small source program still exposes the separate
semantic package-owner recovery gap for callable declarations; ordinary product
execution and linked package acceptance therefore remain open.

The maintained product and scheduler correctness gates now pass after restoring
their explicit semantic type and arena owners in the test link boundary:
`zig build test-component-product`, `zig build test-component-scheduler`, and
`zig build test` are green. This validates the lazy frame/call-site seam across
product sessions, scheduler calls, closure promotion, allocation-failure
rollback, and the retained parser suite. It is still not runtime parity
evidence; linked Express-shaped and VJ Blog product workloads remain open.

The direct ordinary product path now completes for
`tests/debug/diagnosticsMetadataFixture.vj`: `vj build --emit program` writes a
checked artifact and `vj run` executes it through the C++ component engine.
Artifact owner encoding accepts the same source-owned lowering context used by
the publication transaction, so a source owner is not rejected before its
materialized body is encoded. This validates the single-package build/run seam;
linked dependency publication and the Express/Blog product cutover remain
unverified.

A broader smoke check with `tests/misc/testSimple.vj` still fails before execution
because the built-in `assert` call has no canonical function declaration in the
standalone source owner. This is a callable identity/package-boundary defect,
not evidence that deferred frame or call-site construction is eager again; it
must be fixed before claiming ordinary source coverage.

The standalone core `assert` builtin now has an authenticated C++ component
host contract with a checked `Bool, String -> Void` signature and an admitted
runtime handler. A real source fixture using `assert(true, "ok")` completes
through ordinary `vj run`; the product gate remains green. `testSimple.vj`
now reaches its separate synchronous integer-result publication path, which
still rejects the final result shape and is tracked independently from callable
identity and lazy body materialization.

Lazy source callers with direct calls now pass the ordinary product path as
well. A real fixture with an `int` helper called from a `void` `main` completed
through `vj run`; same-package direct-call resolution accepts a demanded,
authenticated call site when declaration-only package metadata has no eager
relocation entry. This preserves deferred body construction while retaining
package identity and local-symbol checks. Product and scheduler component gates
remain green. A standalone `main -> int` result still exposes a separate result
shape propagation defect.

The same-package lazy direct-call seam is now verified again after rebuilding the
component target: a real helper returning `int`, called from a `void` entry with
`assert`, completes through ordinary `vj run`. When declaration-only metadata
has no eager relocation for a demanded source caller, the component validates
that caller and target share the authenticated package identity and resolves the
already admitted local slot; it does not reconstruct the package graph.
`main -> int` result publication remains a separate unresolved contract.

The standalone `main -> int` smoke failure was traced to the C++ host boundary,
not to integer return lowering. `assert` is a checked `Void` host call, but its
handler still sent `UINT32_MAX` through the generic result publication path.
That path correctly rejected the sentinel as a value without an admitted shape,
settled the root as failed, and left the synchronous result vector empty. The
handler now treats a `Void` result as having no publication slot and only
publishes when the call has a real result value. `tests/misc/testSimple.vj` now
passes through ordinary `vj run`; `zig build test`, `test-component-product`,
and `test-component-scheduler` also pass. This fixes one correctness blocker;
Express/Blog cutover and Node-equivalent performance remain unverified.

The fix is now enforced at the shared scheduler-to-host publication contract,
not only in the `assert` handler: a host call with `UINT32_MAX` result identity
must publish no payload, while a non-empty payload for a void call is rejected.
This removes the same failure mode from every synchronous void host capability.
The real `testSimple.vj` source path, component product tests, and scheduler
allocation-failure tests remain green after this generalization.

A direct `func main() -> int { return 0; }` source fixture now also completes
through ordinary `vj run` with exit status zero. The earlier synchronous integer
result gap was therefore caused by the void host publication contract, not by
return lowering or frame result extraction. Temporary fixture artifacts were
removed after the check.

The artifact publication boundary now materializes the complete deferred body
set before encoding execution-image certificates. Non-lazy CFG admission marks
its certificates as materialized, linked deferred bodies relocate canonical type
roots into the flattened graph, and already-relocated literal/capture resources
are not offset a second time. Native slot validation now distinguishes boundary
instructions from scalar fast-path slots. A real VJBlog migration artifact now
passes producer admission, function certificates, execution-image restoration,
and frame restoration; execution reaches the next authenticated cross-package
function-reference check. `zig build test-component-product` and `git diff
--check` pass. The VJBlog artifact startup gate remains open until that function
reference contract is fixed and the migration/API paths execute.

The next artifact restore failure was traced to linked `FUNCTION_ID` values that
still carried the external symbol encoding. The linked materialization boundary
now resolves those constants against authenticated package owners and the
expected function signature, rewrites both the immediate and target identity,
and the managed-call boundary now forwards the frozen direct-site target rather
than rereading the external instruction operand. A rebuilt VJBlog migration
artifact passes function-reference admission and reaches the database host
effect; the remaining migration failure is a malformed SQLite URL publication,
which is separate from frame/call-site eager construction. Product and scheduler
component suites remain green. No benchmark comparison is permitted yet.

The malformed URL was traced to linked lazy-body literal publication: body-local
literal indices were being looked up in a package-local pool after relocation,
so unrelated values such as `null` and `bool` replaced `/data`, `sqlite:`, and
`/vjblog.db`. The publication boundary now appends private resources exactly
once and preserves the relocated index domain. A rebuilt artifact passes the
SQLite URL validation and reaches the next runtime boundary. The remaining
failure is an admitted-frame shape gap for a lazily materialized value; this is
now the active product correctness blocker. No performance result has been
recorded from this path.

The next frame failure is now attributed to a concrete compiler/runtime
boundary: `schemaTyped::schemaBootstrap` reaches a `RECORD_PRIMITIVE` result
whose SSA value root is zero, so image frame publication records
`UINT32_MAX` for the corresponding value. This is an aggregate-result type
root admission defect, not a scheduler or database failure. The attempted
generic repair was rejected because it caused canonical-anchor conflicts in
the standard-library aggregate package; the owner contract still needs a
design-correct root publication fix before the product gate can advance.

The frame owner now fills an absent aggregate SSA root from the authenticated
layout identity table without changing already published roots. The rebuilt
artifact passes the previous admitted-shape failure and reaches heap lifetime
validation. The active failure is now `typed heap reference is stale`, which
requires tracing the payload generation through literal/aggregate publication
and GC root retention. This remains a correctness gate; no benchmark result is
valid yet.

Diagnostic instrumentation narrowed the heap failure further: the invalid
reference targets slot 24 with an expected generation of zero while the live
slot is generation one. The stale check is therefore correctly rejecting a
payload that lost its generation bits before the heap boundary; accepting
generation zero would hide an ownership bug. The remaining investigation is
the raw-word transfer that converts a full heap payload into a slot index.

## 2026-10-13 Root-Cause Audit: Frame and Call-Site Admission

The latest artifact run narrowed the failure to frame publication rather than heap allocation or generation-bit transport. A managed String validation received raw payload `24`, which is an integer-shaped value and not a valid heap handle. The failing restored frame is associated with function index `10`, value slot `0`, produced by a `LOAD_LOCAL` operation. This proves that a canonical slot root is missing before frame restoration; the runtime error is a downstream symptom.

A temporary experiment that guessed aggregate roots from `local_slot` was removed. That inference could assign an unrelated String shape to an aggregate value and was not a valid fix. The runtime root chain was also corrected so frozen construction roots are included in the collector's combined root source; this is required for literal-pool and construction-owned values, but it does not by itself resolve the missing frame root.

Current acceptance state: the guarded `zig build` passes after cleanup. The ordinary VJ Blog artifact still fails the correctness gate with `component value has no admitted shape`. No benchmark or Node.js comparison is valid until the function-10 slot-root publication is fixed and the artifact completes its normal run.
### 2026-10-13 root-cause audit: generated host producer remains unrooted

The ordinary migration artifact still fails before user code with `component value has no admitted shape`. A temporary admission-only audit (removed after diagnosis) identified the first missing canonical root as function 9, value 2, opcode `CALL_HOST`, host ordinal 4, and host result metadata 1. This is a generated host-call producer outside the normal expression publication path; it is not a frame allocator or native backend issue. The production build is restored and passes, but the artifact correctness gate remains open until this producer publishes the canonical result type at its owning lowering boundary. No benchmark result is valid for this revision.

The producer audit then exposed the broader owner-boundary defect: generated aggregate values created outside the generic expression wrapper were not publishing roots. This included parameter copies, place loads and projections, loop element reads, variant-pattern payload reads, array append updates, and optional or aggregate copy intermediates. Root publication is now attached to those lowering helpers, and the temporary audit passes the complete standard-library package build. The migration artifact must be rerun after the diagnostic audit is removed.

The historical precomputed frame-baseline reuse has now been removed from source frame planning. Non-image frames are built directly from the current authenticated value and local roots, so a stale eager baseline cannot silently reintroduce an invalid shape. A guarded build and standard-library package build pass after this change. The real `vjblog/migrate.vj` artifact still reports `component value has no admitted shape`; image-frame restoration or another artifact-only publication boundary remains to be isolated. No benchmark is permitted.

A temporary runtime context diagnostic identified the remaining migration failure more precisely: function 1, instruction 12, `ARRAY_PRIMITIVE` operation `Length` reads value slot 10, whose frame range is absent. The failure is therefore an unrooted array operand consumed by a generated length operation, rather than image decoding corruption itself. The diagnostic was removed after isolation. Rebuilding image frames from current roots did not yet clear this operand, so the next fix must trace the producer of value 10 through the linked function body and its aggregate root certificate.
### 2026-10-13: Artifact frame-root and derived-slot repair

The migration artifact failure was traced to a frame-root replacement bug. A
materialized function body publishes sparse aggregate roots; replacing the
complete admitted type table with that sparse vector erased scalar roots. The
frame then had no shape for the result of `ARRAY_PRIMITIVE Length` (function 1,
instruction 12, value 10), producing `component value has no admitted shape`.

The frame builder now overlays nonzero body-published roots onto the complete
admitted type table, preserving scalar and aggregate roots. Hydrated native
slots and operation shapes are derived from the authenticated current frame
instead of trusting offsets and shape ids from an older image packing.

Validation:

- `zig build` passed.
- `vj build vjblog/migrate.vj --emit program` passed.
- Ordinary `vj run /tmp/migrate-fixed3.vjp` passed and reached the application:
  `VJBlog schema ready: sqlite:/Users/linkworld01/lab/vj/vjblog/data/vjblog.db`.

This closes the previously observed migration-artifact admission failure. It
does not establish complete Express/Blog product migration or any performance
parity; benchmark work remains gated on the broader correctness contract.

### 2026-10-13: Component test target ownership repair

The first full `zig build test` attempt failed while linking component tests,
because those standalone targets compiled checked-expression headers without
their semantic type and arena owners. The product executable already linked
those owners through the compiler-core graph, but the maintained component
test graph did not. The scheduler and product test targets now link
`type.cpp`, `type_impl_interop.cpp`, `arena.cpp`, and `arena_interop.cpp` as
their explicit semantic/type ownership boundary.

Validation:

- `zig build test-component-scheduler` passed, including closure promotion,
  indirect-call rollback, and all allocation-failure positions.
- `zig build test-component-product` passed, including initialization,
  interleaved roots, terminal failure, and retained managed results.

The repaired aggregate `zig build test` command now completes with zero
failures across the retained parser, grammar, standalone, scheduler, and
product targets.

## 2026-10-13 source-lane admission findings

The ordinary source path now passes the VJBlog migration entry point after three owner-boundary repairs:

- Optional aggregate unwrap reuses the admitted array root instead of manufacturing a stack `Type` identity.
- Shared-local demand derives its extent from the materialized body and frame facts, so lazy parameter placeholders cannot truncate a real local slot table.
- Scalar producer instructions receive canonical admitted roots during CFG finalization; constants no longer reach frame construction with an absent shape.

Evidence:

```text
zig build                         passed
vj run vjblog/migrate.vj          passed
VJBlog schema ready: sqlite:/tmp/vjblog-debug15/data/vjblog.db
```

The API source entry remains blocked by one unresolved admission defect. `schemaTyped::schemaReady` produces a database host call at function 6, instruction 20, whose task/aggregate result still has no canonical frame shape. The runtime no longer reaches the old local-slot crash; publication rejects the value before execution. This is evidence that host result type ownership is still incomplete, not a performance result. No benchmark claim is made.
## 2026-10-13 deferred body stack boundary

Current evidence identifies a concrete failure in the lazy source path: deferred CFG lowering was executed synchronously on a runtime worker thread. The large `CheckedExpressionCfg::expression_raw` frame exhausted that worker stack while materializing the VJBlog API and produced `EXC_BAD_ACCESS`/SIGBUS. The source path now keeps body publication lazy but moves each compiler transaction to an explicit 8 MiB pthread stack before publishing the immutable body.

The SIGBUS is no longer reproduced. The next correctness blocker is a pre-existing closure capture contract mismatch in `authLoginRoutes`: the published capture table refers to a source local slot outside the provisional admitted frame. This must be fixed at capture identity and frame-shape ownership; no benchmark conclusion is valid until the closure admission gate passes.

The capture relocation boundary is now instrumented and corrected for linked package publication: package-local capture indices are rebased into the flattened source table before call-site validation. This moved the failure to the next owning invariant, canonical SSA type-root admission in `pageMutationRoutes::createPage`. The remaining failure is therefore a type-identity publication mismatch, not a runtime stack failure; benchmark work remains blocked until the linked type remap preserves both canonical identity and storage kind.

Further tracing identifies the failing operation as an optional unwrap `CALL_HOST` whose result is a non-nullable handle while the enclosing expression publication can retain the nullable source root. The compiler now derives the expression root from the produced scalar when stripping a nullable wrapper is semantically valid; the product gate still fails, so this change is not yet accepted as a complete fix.
## 2026-10-13: Async effect ownership correction

The product entry `vjblog/api.vj` exposed a missing ownership edge in the new
execution path. Its asynchronous entry reached the HTTP handler through a
runtime-resolved callable, so a direct-call-only effect walk incorrectly
classified the entry as HTTP-free. The ordinary pump then rejected the valid
HTTP boundary with `HTTP effect has no replacement coordinator`.

The product session now assigns every admitted asynchronous product entry to
the HTTP coordinator owner. The coordinator already supports an asynchronous
entry that completes without opening a listener, so this removes the unsound
static negative decision without adding a benchmark-only path. A clean
`vjblog/api.vj` source launch entered the coordinator and remained alive until
explicit interruption; the previous replacement-coordinator error did not
occur. This is a correctness gate only, not a performance result.

## 2026-10-13: Frame and call-site materialization boundary

The startup trace separates execution metadata restoration from source
semantic work. In the normal checked artifact path, function descriptors took
2.125 ms, call-site index publication 0.971 ms, and call-site catalog
publication 1.047 ms. The source component freeze took 5.035 ms. These values
show that frame and call-site objects are now demand-published and are not the
dominant startup cost.

The largest confirmed source-cold cost is earlier: the checked execution
instance body scan covered 255 function summaries and took approximately
303 ms. This is the next owning boundary. It belongs to the persisted semantic
package and typed body certificate design, not to the C++ execution language or
the runtime scheduler. No throughput or Node.js parity claim is made from this
trace.

## 2026-10-13: Execution-instance collection cache

The collector was repeatedly reconstructing the same authenticated generic
parameter vector for each call fact targeting a declaration. A declaration
identity cache now retains that validated parameter order for the lifetime of
one collection transaction. The source-cold trace moved body scan from
approximately 303 ms to 289.978 ms, with 255 summary-backed functions;
summary scanning measured 145.704 ms and call-fact retention 143.778 ms.
This is a measured local reduction, not a claim that the semantic package
boundary is solved. The remaining cost still belongs to per-run execution
instance retention and must be removed through persisted typed instance
metadata rather than more local caches.


## 2026-10-13: local call admission no longer probes external packages

Source-owned call facts were already authenticated by semantic checking, but
execution-instance collection still probed the external package map before
checking whether a target belonged to the local checked definition table. That
made every local call pay repeated external-map lookup and fallback scans. The
collector now dispatches local declarations directly and consults the external
map only for declarations absent from the local definition table. Checked call
publication also avoids a second callable-use record for call expressions;
CFG lowering consumes their authenticated reference directly.

The corrected ordinary source-cold `vjblog/api.vj` trace contains 255 summary
functions and 2,016 call facts. Execution-instance collection fell to 11.184 ms:
body discovery 7.963 ms, summary processing 4.668 ms, and call-fact retention
2.864 ms. The previous equivalent trace attributed approximately 290–304 ms to
body collection, with approximately 144–150 ms in call-fact retention. The same
trace recorded dependency admission at 95.360 ms and package discovery at
66.169 ms, which are now the largest measured startup owners. The process
entered the HTTP listener and passed the existing source-path correctness gate.
This is source-startup evidence only; no Node.js comparison or parity claim is
made.


## 2026-10-13: source startup is dominated by deferred body materialization

A source-cold trace after the local-call admission fix separates the remaining
startup path. Package discovery took 62.232 ms, dependency admission 91.678 ms,
checked-program admission 48.440 ms, and component freeze 5.092 ms. The process
then entered `vm.execute.begin` and reached `listener.ready` at 1,070.690 ms.

A measurement-only trace of the deferred compiler boundary recorded 299 body
materializations totaling 501.317 ms, with the ten largest individual bodies
between 8.708 ms and 15.524 ms. This proves that source startup still compiles
most reachable closures serially during top-level execution. It is separate from
frame and call-site publication and is absent from the authenticated artifact
restore path. The next design task is to preserve lazy closure creation while
validating capture layout from persisted certificates, so an uninvoked closure
does not force its full CFG lowering. No Node.js parity claim is made.

## 2026-10-13: closure creation no longer materializes lazy targets

Closure-site admission now separates a function value from the executable body
of its target. Creating a closure validates the caller capture source and the
authenticated signature, but does not lower a lazy target body. Target slot and
canonical type validation runs at invocation, after the target frame has been
materialized. This removes the eager `frame`/`call-site` target construction
boundary that forced unused closures through full CFG lowering. The change keeps
artifact validation strict and adds a runtime check against the materialized
target frame before capture installation.

`zig build`, `zig build test-component-product`, the full `zig build test` run,
and `vj run vjblog/migrate.vj` passed after this change. A fresh timing result is
intentionally deferred until the complete product correctness gate is rerun;
this entry records a design and correctness change, not a performance claim.

## 2026-10-13: host-result roots are retained at CFG publication

The ReleaseFast product build exposed a separate certificate defect in the same
startup boundary. Host-call results were emitted with a scalar representation,
but their checked source type was not retained in the SSA root map. The later
frame builder therefore saw a valid `json::objectHas` Boolean result with no
canonical shape. The CFG producer now records the host expression's checked
source type in `value_source_types_`; the existing canonical type transfer then
publishes the exact package-owned root. This preserves package identity instead
of guessing among duplicate primitive source nodes.

The Debug and ReleaseFast standard-library package builds both pass after this
fix, including the self-contained `install-vj-release` path. The change is a
correctness/build gate repair; it is not a benchmark result.

The resulting ReleaseFast binary also passed a normal VJBlog API smoke path:
`vj run vjblog/api.vj` reached the listener, and `GET /health` returned HTTP 200
with the expected JSON status payload. `/api/health` correctly remained a 404,
which confirms the check used the declared route rather than a fallback probe.
The process was then terminated through its normal signal boundary and all
temporary trace files were removed. This is a product correctness result, not a
Node.js comparison.

## 2026-10-13: ReleaseFast artifact ownership and invalidation gates

The ReleaseFast product now passes the ordinary checked-artifact gates without
re-entering source graph admission. `check_vj_checked_package_invalidation.sh`
passed with two dependency mutations rejected as stale packages while the
rebuilt `.vjp` remained immutable. The VJBlog schema lifecycle and host-effects
contracts also passed in both source and explicit `.vjp` lanes. These checks
exercise normal `vj build --emit program` and `vj run <program.vjp>` paths,
including artifact digest validation, schema recovery, asynchronous filesystem
effects, crypto signing, and cleanup. This establishes product correctness for
the current artifact lane; startup and throughput parity against Node.js remain
unmeasured until the complete replacement correctness gate is closed.

## 2026-10-13: deferred direct-call relocation and standalone cancellation

The publish-worker loop exposed two ownership defects in the lazy linked path.
First, a deferred body could retain an authenticated external function symbol in
its raw `CALL_DIRECT` instruction after the call-site catalog had already
resolved it. The scheduler treated that symbol as a local function index and
rejected a valid target. Runtime dispatch now consumes the published
call-site `resolved_target`; it does not repeat package lookup or reinterpret
the encoded external identity. The frame executor also uses the immutable
dispatch class when a lazy call site has no bound target object yet.

Second, asynchronous entries conservatively use the HTTP coordinator so dynamic
HTTP effects cannot escape ownership. A worker with no listener therefore
closed through coordinator cancellation, but the cancelled source task had no
settled value for the product session to consume. The coordinator now records
that cancellation and publishes the authenticated completion shape during
graceful close. This keeps signal handling, scheduler cancellation, and result
ownership in one lifecycle contract.

Validation:

- `zig build test-component-product` passed.
- `check_vjblog_publish_worker_loop.sh` passed for source and `.vjp` lanes,
  including due-post publication and clean SIGTERM shutdown.
- The public API HTTP contract passed source-cold after the direct-site fix.
- JWT security remains an open request-path gate and has not been counted as
  complete.

No Node.js performance comparison is made from these correctness results.
### 2026-10-13: authenticated request sequence remains open

The real-listener JWT gate now has a reduced reproduction. A login followed by
one authenticated session succeeds. The same session request after the gate's
invalid-token requests can return `401 missing_bearer` or a scheduler execution
failure, even though the transport has already copied the Authorization header
into the owned request. This excludes socket-body collection and JWT parsing as
the primary cause. The remaining owner is the managed HTTP request value/root
lifetime across completed handler jobs and subsequent GC or frame reuse. The
full correctness gate remains open until this sequence is deterministic.

### 2026-10-13: native promotion now requires capability admission

The remaining JWT sequence failure was reproduced at the tier boundary. With
the normal promotion threshold, the first authenticated request after the
invalid-token sequence could fail. Temporarily moving promotion beyond the
workload made the same complete request sequence pass, proving that the
failure was not caused by transport header collection or request parsing.

The root defect was that invocation heat was treated as native capability
proof. A hot function could enter the native emitter even when its body still
contained a managed operation plan or a direct call requiring a managed
continuation. The native path could execute a prefix and then cross into the
checked scheduler without an authenticated deoptimization checkpoint.

Promotion now revalidates the complete function body against the native ABI at
the promotion boundary. Functions containing operation plans or direct calls
remain on the checked tier until a resumable value/root boundary is available.
This is a general tier-admission rule shared by all products, not an HTTP
special case or a benchmark path.

Validation:

- Debug `zig build` passed.
- The complete real-listener JWT and admin API sequence passed, including
  invalid-token rejection, authenticated reads and writes, refresh replay,
  logout, CORS, and production host checks.
- Generated `.vjp` and manifest files were removed after the run.

This closes the reproduced native-promotion correctness failure. It does not
claim Node.js parity; native coverage is intentionally narrower until the
operation and deoptimization contracts are redesigned and independently
validated.

A controlled follow-up that re-enabled direct-call promotion while keeping
operation plans gated passed authentication and reads but failed the same
complete sequence at a later mutation (the delete response became 404). The
experiment was reverted. This confirms that direct-call handoff still lacks a
complete caller-frame/result checkpoint; direct-call bodies therefore remain
checked-tier only until that protocol is implemented.

### 2026-10-13: direct-call expansion remains rejected

A controlled build temporarily re-enabled direct-call native admission while
retaining the operation-plan gate. The real JWT/admin listener then hung during
the request sequence. The source was restored immediately. A subsequent run with
the restored source reached different mutation points (one run failed post update
with 404; the next reached category deletion with 404), so the complete sequence
is still not deterministic. These runs are correctness evidence only and are not
performance results.

The current safe rule is therefore unchanged: heat can select a tier only after
full native capability admission; operation-plan and direct-call bodies stay on
the checked tier; a native activation never starts a managed child inline. The
managed fallback deoptimizes at the call boundary so the checked scheduler owns
child creation, roots, effects, suspension, and result publication exactly once.
The remaining work is a real caller-frame/result checkpoint protocol, followed by
a deterministic full product gate before any native coverage expansion.

### 2026-10-14: native-disabled control separates remaining failures

A temporary control with native promotion disabled allowed the authenticated
JWT/admin sequence to reach the CORS checks without the earlier mutation 404s.
The run was interrupted while waiting for the subsequent production-process
readiness phase, so it is not evidence of a production startup failure. The
threshold change was reverted and no performance conclusion was drawn.

`zig build test-component-product` passes after the revert. The next diagnosis
must isolate the production-process readiness phase separately from the
caller-frame checkpoint work.

### 2026-10-14: call-site publication is now demand-driven

`ComponentJobFrames::advance` no longer builds the complete call-site catalog on
every function entry. Function-plan publication remains the entry contract; the
current direct or indirect instruction publishes its caller catalog immediately
before consuming the authenticated site. This removes frame/call-site eager work
from functions that do not reach a call and preserves the existing immutable
site/relocation contract.

Validation:

- `zig build test-component-product` passed after the change.
- The public API HTTP run reaches readiness and real requests with demand-driven
  publication, but still has a route-error contract failure (`invalid_request`
  versus the expected `not_found`), so it is not counted as a clean product gate.
- A control with the old eager entry publication failed earlier during startup
  with `HTTP response header or framing ownership is invalid`; this confirms the
  new boundary changes product behavior, while the remaining route contract is a
  separate defect.
- No Node.js comparison was run.

The next public API rerun after rebuild is blocked earlier by
`closure_signature_differs_from_its_admitted_callable_shape` while admitting the
HTTP handler closure. This supersedes the later route-error observation for this
generation; the route contract cannot be evaluated until handler-closure
admission is deterministic.

### 2026-10-14: lazy closure publication completed the handler admission path

The first demand-driven call-site change omitted `MAKE_CLOSURE`. The HTTP root
handler then consumed an unmaterialized closure site whose signature was zero,
which rejected handler admission before the listener became ready. The owning fix
now publishes the caller's call-site catalog at the actual closure-creation
boundary, just as direct and indirect calls do. Closure targets with no
declaration-level signature inherit the canonical function shape from the
`MAKE_CLOSURE` result value during component publication; all closure, frame, and
root admission paths consume that same immutable signature. Missing signatures are
now rejected at publication instead of failing later in HTTP startup.

Validation:

- `zig build test-component-product` passed.
- `test_public_api_http.sh` passed all readiness, error, route, and CORS checks.
- `test_jwt_api_http.sh` passed the full real-listener login, invalid-token,
  authenticated CRUD, refresh replay, logout, CORS, and production-host sequence.
- Generated package files were removed after the runs.
- No Node.js comparison was run.

### 2026-10-13: scalar direct-call experiment rejected by authenticated write

A controlled experiment admitted a narrow scalar leaf as a native direct call.
The component test passed, but the complete real JWT/admin listener failed an
authenticated mutation with HTTP 500. The experiment was reverted immediately.
This is a correctness failure, not a performance result. The safe rule remains
that direct calls stay on the checked tier unless the caller activation,
argument/value ownership, result publication, and root map are covered by one
authenticated checkpoint certificate. Native managed fallback continues to
handoff at the boundary so the checked scheduler owns the managed call exactly
once.

After the revert, serial real-listener validation passed the public API suite and
reached authenticated CRUD in the JWT suite; the JWT run still failed later at
an admin page-create mutation (HTTP 500), so the full product gate is not green
for this generation. No Node.js comparison was run.

### 2026-10-13: request/result mismatch was nondeterministic and did not reproduce

A diagnostic build added the rejected header name and value length to the
transport error without changing response behavior. The controlled frame-reuse
off experiment still failed during listener startup, so frame reuse was not
accepted as the root fix and was reverted. A fresh serial run then passed the
entire public HTTP suite and the complete JWT/admin listener suite, including
page/category writes, settings update, refresh replay, logout, CORS, and
production-host checks.

The earlier request-id mismatch and mutation 500s therefore remain an
intermittent correctness signal requiring repeated deterministic reproduction;
they are not counted as resolved by one green run. No Node.js comparison was
run.

### 2026-10-13: intermittent response corruption is above transport framing

Repeated ordinary JWT runs failed at different request boundaries: missing
Bearer headers, malformed access-token contents, wrong category IDs, and a
category delete returning 404 after a successful create. The diagnostic
transport build also captured one malformed response header whose name was
`Title is required.` and whose value was empty. This is application value or
closure/result corruption, not a legitimate HTTP header generated by the
transport.

Native-promotion and GC-disabled controls were each attempted only as
short-lived isolation experiments and then reverted; neither is accepted as a
root fix. The transport diagnostic remains. The next investigation must trace
one request from raw headers through `ComponentHttpValues::make_request`, the
handler closure, response construction, and `read_response`, with ownership
identities at every boundary.

### 2026-10-13: request boundary trace separates transport from value corruption

An environment-gated trace was used for one real JWT listener run and then
removed. Raw ingress method, path, headers, and bodies were intact. The C++
`read_response` result also carried valid status and transport headers, while
the VJ response body was already corrupted before `HttpTransport::respond`
(for example, an error body contained empty or shifted `error` and `message`
fields). This rules out HTTP framing as the owner of the observed mismatch and
places the remaining defect in the asynchronous handler, value, closure, or
result path. A direct C++ ASAN product build is currently refused by the
repository sanitizer qualification guard, so no sanitizer claim is made.

The eager call-site catalog change remains demand-driven: direct, indirect, and
closure metadata are published at their actual instructions, while image
emission explicitly requests a complete catalog. No Node.js comparison is run
until the product correctness gate is deterministic.

### 2026-10-13: deferred publication now has one immutable read boundary

The intermittent handler failures were traced to mutable source-generation
tables being read while another request published a deferred body. The affected
tables were the source function slot, canonical capture records, and admitted
value/local type roots. Readers could therefore combine a caller body from one
publication state with capture or type facts from another state, producing
inconsistent closure slots, malformed environment names, and missing managed
call targets.

The owning boundary now publishes an immutable shared snapshot for every
materialized body, snapshots capture and type tables before call-site admission,
and serializes deferred body publication per component generation. Runtime code
does not alias a source function slot that can still be replaced.

Validation:

- `scripts/maintenance/vj_build.sh` passed.
- `make check-vj-component-tiers` passed.
- `make check-vjblog-host-effects` passed.
- `make check-vjblog-api-http` passed in two consecutive complete real-listener
  runs after the fix.
- `git diff --check` passed.
- No Node.js comparison was run; correctness and publication determinism remain
  the prerequisite for performance evidence.

The same boundary audit also moved shared-local classification and root-map
materialization off direct source-table aliases. Both now consume the
component's immutable body and capture snapshots. A third consecutive real
HTTP run and the component-tier test passed after that change.

The deferred relocation path also reads literal and capture table sizes through
the source owner's publication lock, so separate component owners cannot race
resource-base calculation. The latest guarded build and real HTTP integration
run passed after this final alias removal.

Diagnostic publication state is also synchronized; concurrent failures no
longer overwrite the shared materialization error string while another owner is
reporting it. Host-effects and public HTTP integration both passed after this
change.

The runtime owner audit found direct source-table reads in module global
initialization, literal pooling, and runtime setup. These now use locked global
type/literal snapshots or single-item owner accessors. The guarded build and
component-tier test passed; the first HTTP attempt had a transient migration
setup failure, and the immediate rerun passed the complete real-listener suite.

Product-session entry and initializer dispatch now use owner snapshots as well;
they no longer inspect a function table while deferred body publication may be
replacing that slot. The guarded build and component-tier test passed after this
change. No performance claim is made yet.

The remaining runtime consumers were audited and updated too: module layout,
literal pooling, and session dispatch now obtain global types, literals,
initializers, entry identity, and parameter facts through the source owner
boundary. The guarded build and component-tier test passed after the changes.

The startup-trace checker was then aligned with the current artifact contract:
metric records validate their integer `value` instead of requiring a phase
duration, and restored artifacts are identified by the current
`artifact.execution-image-decode` and `cpp.restore.*` phases. The complete
`make check-vj-startup-trace` gate now passes.

## 2026-10-13 ReleaseFast deferred-root defect

ReleaseFast `vjblog/api.vj` previously failed during ordinary artifact construction with `function=176`, `CALL_HOST` variant `Is`, and an executable result whose canonical root was zero. The owning defect was in deferred CFG lowering: generated primitive results without a source type pointer used a conservative ambiguity rule that rejected equivalent primitive identities from separate checked source arenas. The published body then carried an unresolved root, so frame admission could not assign a value shape.

The lowering rule now selects the stable lowest admitted identity for an equivalent primitive kind. Aggregate and nominal values still require their exact source and layout identity. A publication-time invariant rejects any remaining non-void executable result without a root. ReleaseFast rebuilt successfully, and ordinary `vj build --emit program` completed for both `vjblog/api.vj` and `vjblog/migrate.vj`; direct `vj run` of the migration artifact also completed successfully.

A short real source-lane benchmark reached three qualified pairs at concurrency 1 and one qualified pair at concurrency 4 before the harness stopped on a VJ `/api/posts` HTTP 500. The report is diagnostic-only and incomplete; it is not a Node parity result. The remaining work is to diagnose that product-path 500, then rerun the fixed multi-round workload with the normal artifact path and no stale producer mismatch.
## 2026-10-13 Call-site admission crash and stability gate

The latest macOS crash report identified the abort owner: artifact encoding called `build_execution_image()`, which set `image_catalog_requested_` and then forced `ensure_all_call_sites()`. The failing stack entered `CheckedComponentProgram::ensure_call_site()` and aborted in a `std::vector<VjCppScalarCfgCapture>` subscript. This is evidence that the frame/call-site eager construction boundary is still active during image publication; it is not evidence of an HTTP or database throughput bottleneck.

The owning capture-table reads now validate the computed index and return a contextual admission error instead of allowing `std::vector::operator[]` to abort the process. A ReleaseFast rebuild and five-round source-lane vjblog run completed with all 20 responses returning status 200, equivalent bodies and headers, zero child crashes, and zero child 500 responses. The diagnostic report is retained under `docs/plan/evidence/vjblog-releasefast-source-baseline-20261013/`.

This is a stability result only. It does not establish Node parity: the run has no Node comparison and the workload is intentionally small. The next architecture change is to stop ordinary source publication from forcing a complete call-site catalog, then remove the corresponding all-function frame-plan requirement from the persisted execution-image contract. Until both are replaced by request-demanded immutable plans, startup and throughput claims remain provisional.

## 2026-10-13 Optional call-site catalog

Ordinary execution-image publication no longer calls `ensure_all_call_sites()` or marks the image as requiring a complete call-site catalog. The image still reserves deterministic slots for every admitted call instruction, while the immutable site is built only when the instruction is entered. Image hydration accepts a partial or absent persisted catalog and reconstructs missing entries through the same demand gate; stale identities are discarded instead of aborting before launch. This preserves the authenticated body/table generation as the source of truth and removes call-site construction from the ordinary image publication critical path.

Validation after the change: ReleaseFast build passed; the vjblog source lane completed a 4-request correctness run with all responses validated; the checked-program artifact lane also completed a 4-request correctness run with all responses validated. The source run reported 68.00 ms to readiness and the artifact run 33.84 ms; these are isolated diagnostic observations without a Node comparison and are not parity evidence.

## 2026-10-13 Frame-plan admission boundary

The ordinary single-package image path now requests only the entry function and global initializer plans. Other frame, block, operation, and native plans remain absent from the image and are created through `ensure_function_plan()` when the scheduler enters the function. AOT encoding explicitly opts into full plan materialization. Image hydration accepts empty per-function frame/operation/native records as a demand marker and reconstructs them from the authenticated body; linked multi-package publication remains eager until its relocation certificate is redesigned separately.

ReleaseFast and the existing startup-trace check pass. The vjblog source and checked-program lanes both completed a four-request correctness run after this change. The source observation was 89.40 ms to qualified readiness and the artifact observation was 34.78 ms; the source number regressed in this single sample, so this change is not claimed as a performance improvement. The evidence changes the architecture state and removes the single-package frame-plan startup requirement, but a multi-round Node comparison is still pending after linked relocation handling is redesigned.

The attempted linked body-only admission was reverted after validation exposed two concrete ownership violations: source-owned lowering received flattened dependency indices (`deferred body identity is outside the source generation`), and partial closure publication produced mismatched capture slots. The current linked path therefore remains fully admitted and working; the single-package lazy path remains active. This is a deliberate correctness boundary, not a performance result.

After restoring that boundary, a fresh ReleaseFast build, clean vjblog API/migration artifact generation, startup-trace verification, and diff hygiene all passed. The earlier linked errors were produced while replacing generated artifacts during the experiment; they are retained as diagnostic evidence, not treated as a product failure after the clean regeneration.
## 2026-10-13 — Immutable relocation lookup for the linked lazy boundary

The linked call-site validator no longer scans the complete relocation vector
when a caller is first materialized. `CheckedLinkedProgramMetadata` now owns an
authenticated `(caller identity, instruction) -> target identity` index, and
`CheckedLinkedProgram` builds the same index for in-memory publication. The
validator still enforces the existing local-call and cross-package rules, but
the first-use path now performs a constant-time identity lookup. This removes a
global relocation traversal from demand-driven call-site publication and keeps
relocation ownership in immutable package metadata.

ReleaseFast compilation, the component-tier correctness gate, and whitespace
validation passed after the change. This is an architectural cost reduction;
it is not a Node.js performance result. The multi-package frame-plan boundary
still requires the separate package-local-to-linked index redesign described
above before linked execution can become fully lazy.

An additional validation attempt removed the linked-path
`ensure_all_function_plans()` requirement while leaving body demand lowering
unchanged. The ReleaseFast build passed, but the ordinary VJBlog API product
build failed during closure admission with `program closure link relocation
references an unknown function or instruction`. The linked eager guard was
restored to keep the product path correct. This isolates the remaining
dependency to closure admission order and flattened function ownership; it is
not evidence that the demand builder itself is incorrect.

The failure was then reproduced with detailed diagnostics as `caller=20`,
`target=15`, `instruction=6`, `callerIndex=336`, and
`callerInstructions=0`. The caller slot is a lazy dependency body: its
relocation certificate is valid for the complete package body, but the
flattened table intentionally has no instructions until the body provider runs.
The linker must therefore authenticate this certificate without indexing an
unmaterialized instruction array. A follow-up attempt that skipped this check
reached `deferred body has no source-owned lowering context`, proving that
dependency artifacts currently lack a persisted raw-body provider for this
lazy path. The strict guard remains until that provider is added.

The same investigation found that deferred literal, capture, and type-graph
bases were iterating an unordered package identity set. They now follow the
authenticated `package_sources()` publication order, which is the same order
used by the linker and function-index bindings. ReleaseFast, clean VJBlog API
and migration generation, and diff validation pass with the corrected ordering.

The remaining package boundary is now explicit: a linked dependency whose
table contains a lazy descriptor must carry either a retained lowering context
or a persisted raw `CheckedFunctionTables` provider. The current artifact
loader carries neither for the failing dependency body, so the strict linker
and linked eager guard remain active until the artifact format publishes that
provider and authenticates it against the package generation digest.

Standalone package publication now materializes all source-owned deferred
bodies and refreshes the type-transfer, layout, and function certificates
before the artifact is written. This creates a durable raw-body provider for
future linked consumers without changing ordinary run startup. ReleaseFast and
VJBlog API/migration generation pass with this publication step. Removing the
linked eager guard now passes API generation but still fails the native artifact
startup gate with a SIGSEGV, so the guard remains active while the artifact
restore call-site boundary is repaired.

## 2026-10-13 — Linked lazy artifact restore boundary

The artifact boundary is now repaired. Artifact encoding first asks the
component to publish every raw body while package owners are still retained,
then encodes the execution image with frame, operation, and native plans still
demand-driven. Artifact restore treats empty operation/native vectors as the
lazy marker and falls back to the authenticated body resolver instead of
indexing them. With the linked eager plan guard removed, a real VJBlog
migration artifact completed successfully, and the maintained native artifact
startup gate passed readiness, compiler-free startup, and graceful shutdown.
The component-tier correctness gate and startup trace check also pass. This is
an architecture and correctness result; no Node parity or throughput claim is
made.

The eager-construction boundary is now explicit. Artifact startup may retain
authenticated function descriptors, relocation records, and compact call-site
facts because those are immutable admission data. It does not construct a
frame, operation array, native instruction array, or executable call-site
plan for every function. The entry function and global initializers are the
only ordinary startup plans; `ensure_function_plan()` and `ensure_call_site()`
publish the corresponding execution objects on first use. This separates the
cost of validating the call graph from the cost of allocating and wiring an
execution frame, and prevents a metadata table from silently becoming an
eager runtime graph again.

## 2026-10-14 — HTTP cutover gate lifecycle fix

The complete HTTP cutover gate now passes its source and program lanes. The
middleware sub-check had been stopping after a successful source response
because `wait` surfaced the expected non-zero status from the server's
SIGTERM shutdown. The check now treats that signal as normal lifecycle
completion, allowing the program lane to run as intended. Retired imports,
representative HTTP behavior, asynchronous route settlement, rejection
handling, continuation headers, middleware capture, and graceful shutdown all
pass. This repairs test evidence; it is not a performance claim.

The follow-up replacement gates also pass: the component product owner check,
checked-package invalidation, and package-cycle rejection. Together with the
HTTP cutover gates, these verify that the product entry owns execution through
the component scheduler, stale dependency artifacts are rejected after input
mutation, and cycles are rejected before user-visible effects. These are
correctness and ownership gates; they do not establish Node.js parity.

## 2026-10-14 — Entry-plan root cause and demand-driven repair

The startup trace crossed the scheduler boundary and isolated the historical
eager-plan cost. In a real source-lane VJBlog run, the first entry plan caused
the runtime to copy the complete admitted type-transfer graph and construct a
program-wide shared-local graph before publishing the entry frame. The trace
showed approximately 90–110 ms between `vm.execute.begin` and the entry-plan
boundary, while the individual plan materialization events accounted for less
than 1 ms. HTTP transport and listener creation remained below 0.3 ms.

The component runtime now borrows the selected function's immutable admitted
value and local root rows instead of copying the entire transfer result. Shared
local classification uses the already indexed closure-site records and derives
only the current function's shared-cell locals. It no longer scans every
function body or builds a global shared-local graph at first entry. A rebuilt
ReleaseFast source-lane trace reduced the first entry-plan boundary to roughly
35 ms in the same one-request diagnostic run. The full VJBlog workload still
has a later scheduler gap before the HTTP effect; that remaining cost is being
profiled separately and is not claimed as solved.

This is a root-cause architectural change: execution planning consumes
immutable admission rows and indexed closure metadata on demand. It removes
the global runtime construction that previously made a normal `vj run` behave
like an eager image restore.

The next trace isolated a second owner: source startup lowered dozens of
deferred bodies before opening the listener, and each body created and joined
its own 8 MiB compiler pthread. A real VJBlog source trace observed 64 body
lowerings before HTTP, totalling about 40 ms in that run. A persistent
per-component compiler worker was prototyped, but the first integration
introduced a call-target publication failure and was reverted. The explicit
8 MiB worker boundary therefore remains the next implementation task. The
post-change source lane measured about 148--153 ms to readiness in a
two-round equivalent workload, with response equivalence still validated.
This improves the confirmed cost owner but does not establish Node.js parity;
the remaining body-lowering and scheduler work is still being reduced.

## 2026-10-14 — Deferred-lowering ownership audit

The failed persistent-worker experiment exposed a second correctness boundary.
`CheckedInstanceTypeView` is shared source-generation state, not an immutable
descriptor: generic substitution, resolved-type memoization, callable-use
facts, and function-reference facts are stored in its maps. Deferred lowering
consults those maps through `CheckedExpressionCfg`, so reusing a compiler thread
or running body lowerings concurrently without an instance transaction can
cross-contaminate call-site authentication. The observed
`admitted_argument_transfer_names_an_absent_value` failure is therefore a
state-ownership failure, not evidence that the transfer algorithm itself is
wrong.

The owning boundary now exposes a per-instance lowering lock. Each function or
lambda lowering holds that transaction while it reads or updates the instance
view; unrelated instances can still lower independently. This is a correctness
guard only and does not claim a performance gain. ReleaseFast rebuilt cleanly,
and a real source-lane VJBlog `/health` run completed with response equivalence
validated (`result17.json`, 154.95 ms to readiness). The persistent-worker
implementation remains reverted until a separate immutable per-body lowering
snapshot is designed; a lock is not being presented as the final throughput
solution.

The snapshot boundary is now implemented. Each instance view lazily freezes
its checked substitution results, callable-use facts, and reference facts into
an independent lowering view; deferred function and lambda lowering uses that
view and cannot mutate the source admission maps. The publication mutex was
also narrowed to the relocation and publication phase, after compiler work
has completed. This removes the previous accidental serialization of every
body's lowering under the publication lock. A ReleaseFast rebuild and a real
source-lane VJBlog `/health` run passed (`result19.json`, 154.34 ms to
readiness, equivalence validated). That single run is within diagnostic
variation of the previous 154--155 ms results, so no startup improvement is
claimed yet; the next measurement must use a multi-round trace to determine
whether concurrent body demand is actually exposed by the product path.

The follow-up three-round source-lane run (`result20.json`) completed all
three validated responses without the prior argument-transfer failure:
150.08, 153.70, and 151.36 ms to readiness (mean 151.71 ms). The spread is
small enough to treat the snapshot change as stable for correctness, but the
workload still reaches body demand serially during startup, so this is not a
measured speedup or a Node.js comparison.

## 2026-10-14 — Persistent compiler pool

The per-body pthread boundary was replaced with a component-owned two-worker
compiler pool. Workers retain an 8 MiB stack for the lowering implementation's
deep temporary frames and live for the component generation; the runtime
thread waits on a private `packaged_task` result, while relocation and body
publication remain owned by the component thread. The pool uses the immutable
per-instance lowering snapshots above, so it does not reintroduce the failed
shared-context race.

The real source-lane VJBlog `/health` workload improved from the prior
three-round mean of 151.71 ms to 69.75 ms to readiness (three rounds, all
responses equivalent). A second workload with 20 validated requests at
concurrency 4 completed two rounds at 63.26 and 60.20 ms to readiness, with
all 40 response bodies and headers validated; p95 latency was 1.68 and 1.15
ms. These are VJ-only measurements and do not establish Node.js parity yet.

A trace after the pool change (`result24.json`) confirms the remaining shape of
the cost: the real startup path requests 299 bodies, with about 114 ms of
lowering work in total. Only 37 completed before the listener (about 21.5 ms);
the rest continue after the listener while the runtime finishes its startup
activation. The pool removed per-thread creation overhead, but it did not
reduce the direct CFG lowering work. The next root-cause task is therefore to
identify duplicate or semantically unnecessary body requests in the
initializer/HTTP registration path, rather than adding more worker threads.

## 2026-10-14 — Function identity trace isolates the eager trigger

A diagnostic-only ReleaseFast trace recorded the function id in each
`cpp.deferred-body.begin` event for an ordinary source run of
`vjblog/api.vj`. The run emitted one lowering request for every id from 0
through 298: 299 distinct bodies, rather than repeated lowering of a smaller
set. The listener became ready at 41.712 ms, while the deferred-body sequence
continued until 130.894 ms; the first valid health response completed at
58.626 ms.

This rules out the compiler pool as the root cause. The pool changes how the
requests execute, but the product path still admits the complete function
graph during entry and initializer execution. The owning defect is the
execution contract that requires a materialized callee frame or target while
publishing or traversing the startup call graph. The replacement must carry an
authenticated compact function descriptor (signature, async bit, capture
layout facts, and relocation identity) through closure and call-site creation,
and allocate the full frame, operation, and native plan only at actual
invocation. Changing the pool size or adding another cache would preserve the
defect.

An origin-tagged trace separates the trigger: the image entry and 17 image
initializer gates account for only the roots, while the runtime scheduler
entered its direct-call admission path 799 times during the same run. The
frame-indirect path appeared only 7 times. This makes the next owner boundary
the direct-call admission contract, not image hydration or closure capture.

The replacement boundary is now specified in
[`vj-executable-body-ownership-redesign-2026-10-14.md`](../design/vj-executable-body-ownership-redesign-2026-10-14.md): immutable semantic body certificates, one generation-keyed executable
body publication seam, and separately lazy runtime frame/operation/native
plans. Implementation has not yet claimed a speedup; this contract is the
required owner boundary for the next code change.

The first implementation slice is now present in `CheckedComponentProgram`:
each function publishes an immutable `BodyCertificate`, and async direct-call
classification reads that certificate instead of the complete executable
plan. ReleaseFast rebuilt successfully. A one-round ordinary source VJBlog
health run validated status, body, headers, and shutdown with a 55.881 ms
readiness measurement. This changes the ownership boundary but does not claim
an end-to-end performance improvement; body lowering remains the next seam to
move behind the certificate.

The certificate now also owns the generation's published executable-body
handle. Body publication stores the immutable body with an atomic release;
runtime body reads first consult that handle, instead of searching multiple
legacy owners. ReleaseFast rebuilt and a source VJBlog smoke run validated one
response, headers, and graceful shutdown (56.525 ms readiness, 57.620 ms all
paths ready). This is an ownership/invalidation change, not a measured speedup
claim.

The first bounded pool-width change now derives workers from hardware
concurrency, clamped to 2..8, while retaining the 8 MiB worker stack and
component-owned lifetime. Three ordinary source-lane `/health` rounds with
validated responses measured 56.863, 54.600, and 59.145 ms to readiness
(mean 56.869 ms; all equivalence checks passed), compared with 69.749 ms for
the prior two-worker run. This is a real VJ-only improvement, not a Node.js
parity claim; the remaining cost is still the 299-function direct-call
materialization and requires the compact admission redesign.

## 2026-10-13 direct-call admission split

The scheduler no longer materializes a target executable body before classifying a frozen `CALL_DIRECT` edge. It now authenticates the target through the immutable `BodyCertificate`; target body/frame/call-site plan creation remains at the actual ManagedCall or async-fusion boundary. A missing certificate is rejected as a publication defect. This removes one eager target-body admission from the ordinary execution path and preserves plan creation where the target is actually entered.

Validation:

- `git diff --check` passed.
- `touch engine/cpp/src/cpp_product_runner.cpp && scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `VJ_ARTIFACT_ROOT=$(scripts/lib/artifacts/resolve_root.sh) npm --prefix vjblog run build:api` passed.
- Three source-lane VJBlog `/health` runs passed the populated-health equivalence contract with graceful shutdown: time to readiness 57.7565 ms, 54.394292 ms, 53.593583 ms; time to all paths ready 58.933083 ms, 55.024167 ms, 54.155083 ms; all returned status 200 with validated bodies and headers.

These runs verify correctness and path safety only. They are not a Node parity result and do not yet isolate the remaining frame/call-site construction cost.

The native direct-call handoff was updated by the same rule: it now checks the target semantic certificate and frozen dispatch class instead of forcing `executable_body()` before publishing the scheduler boundary. The first smoke after rebuilding the executable correctly rejected stale `.vjbuild` artifacts as incompatible; rebuilding `vjblog` API artifacts and rerunning the ordinary source lane passed: readiness 57.557667 ms, all paths ready 58.687917 ms, one validated `/health` response, graceful shutdown, child exit 0.

## 2026-10-13 frozen direct-site consumption

The direct-call executor and native handoff now consume the published direct-site index without calling `ensure_call_site` on every direct invocation. If a source-lazy direct site is still unresolved, the first actual invocation performs one conditional `ensure_call_site`; subsequent invocations use the resolved frozen entry. Indirect calls and closure construction retain call-site admission because they still require runtime resolution/capture preparation.

The first implementation attempt exposed this boundary correctly: an unresolved lazy direct site failed with `cursor direct-call site has no resolved target`. The code now conditionally materializes only that unresolved site, then re-reads the published entry. After rebuilding the API artifacts, the ordinary source-lane smoke passed with populated `/health` equivalence and graceful shutdown: readiness 55.221209 ms, all paths ready 56.377667 ms, one validated response, child exit 0.

Three-round post-fix source-lane validation also passed: readiness 56.798917/53.473250/55.698250 ms and all-path readiness 58.643625/54.096083/56.289666 ms. Every round validated the populated health body and headers, returned status 200, and exited cleanly. The first round's 2.016209 ms request latency was an ordinary measurement outlier; no parity claim is based on this small sample.

## 2026-10-13 source-run publication root cause

Startup tracing isolated the remaining 299 deferred body lowerings to the hidden artifact publisher inside ordinary `vj run`. The publisher ran concurrently with the product and called artifact encoding, whose execution-image path materialized every deferred body. This duplicated compiler work during a source-cold launch even though the live product already had an admitted in-memory component.

The ordinary `run` path now executes the in-memory checked component only. Artifact generation remains explicit in `vj build` and package publication paths. This matches the mature runtime boundary: launching source does not silently build and publish a complete persistent package in parallel with application startup.

Evidence before the change (trace `/tmp/vj-body-name-trace.json`): 299 `cpp.deferred-body.complete` events, 113.959 ms aggregate measured body-lowering time. After the change (source-cold run with adjacent artifact disabled): 46 events, 15.229 ms aggregate measured body-lowering time; readiness 58.479167 ms, all paths ready 59.486542 ms, equivalence true, graceful shutdown, child exit 0.

Three ordinary source-lane rounds after the change also passed the populated-health equivalence contract: readiness 53.372459/56.923041/57.108292 ms and all paths ready 54.540500/57.554250/57.702833 ms; every round exited cleanly.

This is a real source-run path improvement, not a Node parity result. Artifact-start measurements remain a separate acceptance lane.

## 2026-10-13 checked-artifact restore boundary

The explicit checked-program artifact lane was traced after the source-run
publisher removal. The restored artifact produced zero
`cpp.deferred-body.complete` events. Its restore path decoded the authenticated
call-site index in 0.089 ms, and 97 function-plan materializations totaled
0.235 ms; no source AST or CFG lowering occurred in the child process.

The trace contains 17 serialized global initializer roots. The `duration_ms: 17`
value on `cpp.initializers.begin` is the root count, not elapsed time; the
corresponding initializer section completed in approximately 0.183 ms. The
initializer loop is therefore not the current artifact startup bottleneck and
must not be replaced based on the earlier misread. Frame/call-site
reconstruction remains ruled out by the zero deferred-body events and the
0.089 ms call-site restore phase. The next root-cause pass must attribute the
remaining listener-to-readiness interval to host effects, database setup, or
other runtime startup phases using a finer-grained trace.

The application-owned startup markers in the same artifact run reached
`http_serve_submit` at approximately 2 ms, and database open plus schema
validation each completed before that marker. The remaining interval is
therefore after the VJ application has submitted its HTTP service and before
the first external connection is accepted. This points to the host-loop and
socket activation boundary, not application module initialization. The
diagnostic host-effect trace was removed after attribution so ordinary runs do
not construct per-effect phase strings.

An explicit `HostLoop::wake()` before the first loop poll was tested as a
candidate fix for the listener-to-accept gap. Three artifact rounds remained
20.927, 25.176, and 23.450 ms to readiness, so the change was removed. The
current evidence does not justify changing the loop activation contract yet;
the next experiment must observe the actual socket accept and first loop poll
timestamps rather than infer them from the listener bind event.

The follow-up accept trace recorded a socket accept at approximately 13.144 ms,
only 0.48 ms after `listener.ready` at 12.664 ms. Request dispatch and response
publication were also observed at approximately 13.799 ms and 14.274 ms in a
repeat run. The HTTP accept and response path therefore becomes active almost
immediately after bind; the parent benchmark's later readiness timestamp cannot
be attributed to eager frame/call-site construction or a socket that was still
closed. The remaining discrepancy requires correlating parent and child clock
origins before making another runtime change.

## 2026-10-13 parent-child startup clock alignment

The benchmark now records a parent Unix-microsecond anchor and the first child
startup-trace wall-clock observation. A checked-artifact run measured a
7.324 ms pre-trace process offset, a child `listener.ready` at 12.591 ms, and
an external readiness result at 23.925 ms on the parent monotonic clock. After
subtracting the measured process offset, the listener-to-readiness interval is
approximately 4.0 ms, rather than the previously inferred 11 ms. The earlier
interpretation mixed parent and child clock origins and was invalid.

The benchmark result now exposes `parentStartedUnixUs`,
`startupTraceFirstObservedUnixUs`, and `startupTraceProcessEntryOffsetMs` so
future startup attribution uses one explicit clock conversion. This changes
measurement fidelity; it is not a runtime speedup claim.

## 2026-10-13 source lazy-body demand chain

The next source trace retained function-independent body events for schema
compatibility and separately inspected the lowering order. The 58 bodies in
the representative VJ Blog source run were requested in a deterministic
chain: entry and initialization work first admitted their own bodies, then
runtime execution admitted direct callees as each call crossed the scheduler
boundary. The first listener was already active at approximately 44 ms, while
the remaining body requests continued until approximately 59 ms. Each body
lowering took about 0.27--0.65 ms; the measured aggregate was approximately
15 ms.

This rules out the current frame and call-site restore code as the explanation
for the source gap. The remaining cost is the execution representation itself:
the source owner retains checked AST plus semantic facts, but no reusable
executable body or typed lowering product. Every first function admission
therefore invokes `CheckedExpressionCfg::lower_function`, which walks the
already checked function body again. This is a design boundary, not a C++
versus Rust implementation-language issue.

The replacement decision is to add a durable typed-body boundary between
semantic checking and execution. The checker must publish an immutable typed
body/HIR (including bindings, control-flow edges, storage identities, call
targets, captures, and literal references). The executable CFG/bytecode
lowerer will consume that product directly; it must not rediscover facts by
walking the source AST. Source runs may still materialize a body on first use,
but that operation must be a typed-body decode/relocation rather than a second
semantic AST traversal. Artifact publication and restore will serialize the
same typed-body product. Until this boundary is implemented and validated,
source startup and sustained performance remain unqualified.

## 2026-10-13 generation body reuse seam

`CheckedSourceProgram` already retained published immutable bodies, but
`CheckedComponentProgram::materialize_deferred_body` ignored that owner state
and lowered the source AST again whenever another component requested the same
function. The component path now consumes the generation-owned body and its
published literal/capture resources, then performs only component-local
certificate and call-index admission. This removes a duplicate lowering path
without adding a benchmark-only selector or changing source-cold semantics.

ReleaseFast build and an ordinary source-lane VJ Blog smoke passed after the
change: 54.4245 ms readiness, 10 validated response bodies, equivalence true,
and child exit 0. This smoke does not claim a source-cold speedup because one
component does not exercise cross-component body reuse; a multi-component
generation test is still required before attributing a measured saving.
The source trace now also emits `cpp.deferred-body.reuse` when this owner path
is taken, so a future concurrent-generation run can prove reuse without
inferring it from aggregate lowering time.

## 2026-10-13 shared-capture frame admission regression

The scheduler regression was traced to an ownership-ordering error, not to
scheduler execution or frame restoration. A source job could freeze the first
frame for a function that owns shared captures before its closure-site plan had
been published. The frame therefore had no binding slots (`binding_words=0`),
and closure completion failed with `shared capture has no frozen binding`.

`CheckedComponentProgram::ensure_shared_locals` now derives shared-cell
ownership from the immutable checked function and capture tables before frame
publication. This metadata pass does not walk the AST or lower a CFG and does
not depend on closure-site publication order. The scheduler can now publish a
frame and later publish the detailed call-site plan without changing the frame
layout contract.

Validation after the owning-boundary fix:

- `scripts/maintenance/vj_build.sh test-component-scheduler` passed, including
  indirect-entry rollback, retry at four allocation positions, and closure
  promotion across all 14 allocation-failure positions.
- `scripts/maintenance/vj_build.sh test-component-product` passed.
- `git diff --check` passed.

This resolves the focused correctness blocker. It is not a Node.js performance
claim; product-wide replacement and equivalent startup/runtime benchmarking
remain open.

## 2026-10-13 generation lowering-job deduplication

The generation body registry was present but the linked lazy-body path bypassed it:
`materialize_deferred_body` invoked the compiler pool directly, so two components
could lower the same package-generation/function concurrently. The linked path
now requests the body through the authenticated generation registry, using the
package generation digest plus function identity as the request key. Exactly one
caller lowers; concurrent callers receive the same immutable body and resources.

The change preserves direct source lowering and linked relocation rules. It does
not alter the ordinary source-cold workload or claim a single-component startup
speedup; it removes duplicate compiler work across components and execution
 tiers. Product and scheduler focused gates passed after the change.

## 2026-10-13 source-generation lowering ownership

A source-cold diagnostic run (`vj run vjblog/api.vj`, one round, ten validated
requests) recorded 68.21 ms to readiness and 54.82 ms to listener readiness.
The trace contained roughly 58 deferred body lowerings, generally 0.30--0.60 ms
each, extending from about 38 ms to 68 ms. This confirms that body lowering,
not frame restoration, remains the dominant compiler-side startup cost.

Direct source generations previously had no package identity for the body job
registry. The source owner now keeps an in-flight body future per function, so
multiple components sharing one source generation receive one lowering result
and its resources. This closes the same duplicate-lowering race for direct
source that the authenticated generation registry closes for linked packages.

The source trace is diagnostic evidence only; it is not a Node.js comparison or
a performance improvement claim. Product focused validation passed after the
change. The remaining root redesign is to make semantic checking publish a
reusable typed body so this first lowering does not rewalk the checked AST.

ReleaseFast build validation also passed after adding the source-generation
in-flight body owner. No benchmark result is attributed to this change yet.

## 2026-10-14 sealed typed-body owner

Semantic publication now seals a `CheckedTypedBody` for every source-owned
function. The owner copies final expression types, bindings, call targets, and
instantiated call signatures alongside the validated statement/control-flow
sequence. Deferred source lowering requires this owner before admission; it no
longer has an unqualified path that can proceed with only an AST declaration.

This follows the existing Rust engine's `TypedProgram` to
`TypedCfgProgram` boundary. The C++ CFG producer still reads AST nodes after
the owner check, so no performance improvement is claimed. The remaining work
is to make CFG operation and slot publication consume typed-body IDs directly,
then remove the duplicate AST lowering implementation.

ReleaseFast, `test-component-product`, and `test-component-scheduler` passed
after this change.

The same typed-body consumer seam now covers checked pattern types and binding
identities used by loop, conditional, and match lowering. This removes another
class of semantic AST reads; it is still a correctness and ownership change,
not a measured startup improvement.

The completed semantic owner no longer runs the post-check `summary_indexer`
AST traversal. That traversal duplicated the already refreshed body-fact
ledger solely to recover type roots. Summary construction now consumes the
owner-indexed facts directly. ReleaseFast, product, and scheduler gates passed
after the removal. A source-cold measurement is still required before
attributing a startup reduction.

The first source-cold measurement attempt did not produce a usable sample. The
existing VJBlog migration artifact was rejected as incompatible with the
current ReleaseFast executable; after rebuilding the application artifacts
from source, migration stopped at `HTTP value nominal anchor is missing`.
These failures are archived in
`docs/plan/evidence/2026-10-13-summary-indexer-removal/` and are treated as
correctness/ownership blockers, not performance data.

Further tracing isolated the later migration failure to a representation
invariant: a materialized CFG was being published with
`VJ_CPP_LAZY_FUNCTION_ENTRY` (`UINT32_MAX`). `CheckedExpressionCfg::finish`
now writes the concrete entry block, and source, linked, relocation, and
component publication reject a lazy descriptor at the materialized-body
boundary. The migration path still needs a clean post-fix run; no timing is
accepted until that correctness gate passes.

The owning cause was then found in component freeze: the executable-body
registry published every function table, including lazy declarations, as an
existing body. Lazy entries now remain demand-driven and are not registered as
completed bodies. After this fix, ReleaseFast, `migrate.vj`,
`test-component-product`, and `test-component-scheduler` passed. A one-round
source-cold driver attempt later hung without a child process or result file;
it was terminated and is not benchmark evidence.

## 2026-10-13 post-fix source-cold product run

After the component freeze fix that keeps lazy declarations out of the
completed-body registry, the ordinary source lane completed a valid product
run:

- command: `vj run vjblog/api.vj`, adjacent artifacts disabled, cold run cache;
- one round, five validated requests, concurrency one;
- readiness: `57.627583 ms`; all qualified paths ready: `64.156958 ms`;
- all five responses passed status, body, and header validation;
- the run reported `equivalenceValidated: true` and `p95: 0.478458 ms`.

The raw result and exact command are archived in
`docs/plan/evidence/2026-10-13-source-cold-post-lazy-registry/`. This is a
VJ-only sample, not a Node.js comparison or an acceptance result: it has one
round, no CPU or memory sampling, and no steady-state concurrency sweep.

A separate trace-enabled attempt was stopped after it continued emitting
startup events without reaching readiness. That diagnostic artifact is not
used for timing conclusions. The next measurement work must either complete
that diagnostic path or remove the trace-induced lifecycle defect before any
Node comparison is attempted.

## 2026-10-13 trace safety follow-up

The trace failure was reproduced under ReleaseFast with an `EXC_BAD_ACCESS` at
`resolve_checked_source_type`: an alias or type-variable edge contained the
low sentinel pointer `0x1`. The failure occurred during variant payload
discovery, before deferred frame or call-site materialization; it was not
evidence of eager frame/call-site construction. The source-type resolver now
validates every borrowed pointer before reading it, and the variant/type-table
boundaries fail closed on malformed entries.

After rebuilding the executable (including the changed component archive), a
ReleaseFast trace run reached `cpp.http.listen.complete` at `50.598 ms` and
completed cleanly under the bounded harness. A fresh normal source-lane
regression passed with readiness `60.249583 ms`, all paths ready
`66.860917 ms`, five validated `200` responses, and p95 `0.453917 ms`; the raw
result is archived beside the earlier sample. These are VJ-only correctness
and timing samples. They do not establish Node parity, CPU/memory parity, or
the two-times acceptance gate.

The malformed edge is carried by a source `TYPE_ALIAS` object whose
`aliased_type` field is `0x1`; the object is already corrupted before CFG
lowering. The generic `TypeSubstitutionGraph` now rejects low or misaligned
roots and child edges before traversal, while the source resolver remains
fail-closed for non-generic paths. This removes the undefined behavior at the
type-graph boundary. The producer or lifetime defect that creates or retains
that alias object remains open and is the next root-cause target; no performance
result is attributed to these guards.

`CheckedTypeGraph::capture_source` now applies the same validation after every
alias or type-variable hop, rather than only validating the original root. A
fresh source-cold regression after this change passed with readiness
`57.254750 ms`, five validated responses, throughput `2189.182 requests/s`,
and p95 `0.509625 ms`; its raw result is archived with the evidence set.
The direct source graph regression suite now also covers a resolved alias whose
target is the low sentinel address and requires capture to reject it before any
field access. The retained test suite passed with `0` failures.


### 2026-10-13 — Frame and call-site eagerness ruled out

A fresh source-cold trace of the ordinary C++ product path reached
`cpp.http.listen.complete` at 45.124 ms. The publication test confirms that
ordinary `CheckedComponentProgram::freeze` creates only function descriptors and
stable direct-site slots: both executable function plans and the
`ComponentCallSite` object remain empty until `ensure_function_plan` or
`ensure_call_sites` is requested. This is the same demand-driven boundary used
by the product path; no startup trace event shows frame or call-site
construction before the entry plan gate.

The trace attributes the remaining startup work to package graph work and body
materialization instead: 20 package-discovery import events covering 19
dependency modules (12.145 ms of module admission plus 6.718 ms discovery),
33 deferred-body lowerings totaling 11.066 ms, and 23 scheduler advances
(total 13.513 ms, including one 8.249 ms advance). Therefore the frame/call-site
eager-construction hypothesis is rejected as a root cause. The next design
question is whether package admission and scheduler work can be represented by
one immutable checked package with reusable module products, as in mature
module systems, while preserving the current ownership and correctness gates.
This trace is diagnostic evidence only; it is not a Node.js parity result.


### 2026-10-13 — Module admission profile

A VJ-only diagnostic run with `VJ_SOURCE_INTERFACE_PROFILE=1` and the ordinary
source product path completed with one validated health response. Readiness was
`59.347708 ms`; this is diagnostic evidence, not a benchmark acceptance result.
The per-module semantic profile attributes the largest admission costs to
`authLoginRoutes.vj` (`2.260 ms`, including `2.049 ms` semantic analysis),
`mediaMutationRoutes.vj` (`1.518 ms`), `replacementMarkdown.vj` (`1.356 ms`),
and `postMutationRoutes.vj` (`1.100 ms`). Across the application modules, the
validation pass is the largest recorded semantic pass; parse times are below
`0.5 ms` per module.

This changes the next optimization target from module discovery I/O to the
validation/body publication boundary. The work must preserve complete static
checking while publishing typed body facts once for reuse by executable
lowering; deleting validation or checking only reachable functions would violate
the language contract. The raw profile is retained in `docs/plan/evidence/2026-10-13-source-admission-profile/`;
no Node comparison or performance claim is made from it.

### 2026-10-13 — Single-pass checked-body publication

The type checker no longer walks each function body a second time after
validation to rebuild statement order and parent/ordinal facts. `type_check_stmt`
now publishes those structural facts at the same ownership boundary that checks
the statement, while expression facts continue to publish from their expression
checking boundaries. This removes duplicate AST work without weakening complete
static checking or executable-body ownership.

The first implementation exposed an existing lifecycle defect: `TypeChecker` is
zero-initialized with `memset`, so adding inline STL containers caused undefined
behaviour and a ReleaseFast-only `__next_prime overflow` during standard-library
package construction. The publication stacks are now explicitly heap-owned
through pointer fields, allocated in `type_checker_init`, cleared in reset, and
destroyed before the legacy zeroing boundary. ReleaseFast package construction
now completes successfully.

Validation evidence: `test-component-product` passed, the complete retained
suite passed with zero failures, and `scripts/maintenance/vj_build.sh
-Doptimize=ReleaseFast` completed. A fresh ordinary source-lane run completed
with readiness `60.592375 ms`, all paths ready `67.722292 ms`, one validated
`200` response, and p95 `0.616875 ms`. This is a VJ-only post-change sample;
Node comparison and the two-times acceptance gate remain intentionally open.
Raw output is retained in
`docs/plan/evidence/2026-10-13-single-pass-body-publication/`.

The publication owner now also clears stale per-function facts, call facts,
indices, and summary roots before rechecking a body. Call-fact deduplication
uses a `(caller, expression)` hash key instead of scanning all prior calls.

### 2026-10-13 — Deferred-body attribution for the remaining startup cost

The frame/call-site hypothesis was checked against a symbol-attributed startup
trace rather than inferred from aggregate timings. The ordinary source lane
materialized 60 deferred bodies, taking `21.815 ms` in aggregate. The trace
reached the listener at `54.700 ms`: 34 route/configuration functions before
the listener accounted for `12.608 ms`, while the first health and warmup
requests caused 26 handler/helper bodies after the listener (`9.207 ms`).
The trace names the concrete functions, including
`applicationRoutes::applicationRoutes`, `publicHealthRoutes::publicHealthRoutes`,
and `httpPolicies::apiPolicies`; it is archived as
`docs/plan/evidence/2026-10-13-single-pass-body-publication/vjblog-source-startup-body-attribution.json`.

This evidence changes the root-cause statement: executable frame and call-site
objects are not being eagerly built for the whole graph. The dominant remaining
startup cost is repeated per-function `CheckedExpressionCfg::lower_function`
work at the runtime body-publication boundary. The next design task is to
replace per-function runtime lowering with a generation-owned immutable body
product that can be published and reused as one package unit, while keeping
function objects and closure descriptors lazy and compiling a body only when
its execution path crosses the invocation boundary. No Node.js parity claim is
made from this diagnostic run.

The current `CheckedTypedBody` is not yet that product: it stores type and
ownership facts, but lowering still calls `statement(function.body, 0)` and
recursively dispatches through the source AST. The replacement boundary must
therefore publish an opcode-level typed body graph during the existing semantic
walk, including operand edges, storage/call/closure metadata, and source
locations. Runtime lowering can then consume that immutable graph without
re-entering AST nodes. Adding another runtime cache around the current AST
lowerer would preserve the wrong ownership boundary and is rejected. The
contract and migration gates are recorded in
`docs/design/vj-typed-body-product-2026-10-13.md`.

The first graph-contract field is now published during semantic checking:
`CheckedBodySummary::expression_order` records each owner-bound expression
once in semantic visit order, and `CheckedTypedBody` seals that order with an
immutable index. It is validated during typed-body sealing and cleared with
the rest of the owner's facts on recheck. This is scaffolding for the graph
lowerer, not yet a runtime performance result; the existing AST lowerer still
remains active until operand and operation nodes are migrated.

The graph now also records each expression's direct operand topology and
operator token during that same semantic publication. Calls, literals,
projections, assignments, lambdas, matches, and casts all publish their
checked child edges; the sealed product validates that every ordered
expression has one corresponding structure record. These edges are still
source-provenance pointers during migration and are not yet consumed by the
runtime lowerer. The lowerer now consumes the sealed edges for array literals,
index expressions, member expressions, calls, assignments, grouping, unary,
binary expressions, enum matches, and ternaries. Calls use the sealed callee and argument topology
when available; assignment and control-flow lowering likewise use sealed child
edges. Each branch rejects missing or inconsistent topology instead of silently
rediscovering child pointers from the AST. The remaining expression families
are intentionally still on the migration path.

The semantic publisher now also seals statement topology for every checked
statement. Blocks expose their ordered children, expression statements expose
their checked expression, declarations expose their declaration identity, and
`if` statements expose their condition or binding expression and branch
children. The direct lowerer consumes these records for those statement
families, while the other statement kinds remain on the compatibility path.
This removes another source-AST structural walk from the migrated paths; it is
still not an AST-free body product and is not a performance result.

Record literals now also consume their sealed value operands while retaining
field names only as checked layout metadata. This keeps value evaluation on
the typed topology and rejects a missing field topology during lowering.

For every migrated expression family, AST fallback is now disabled whenever a
sealed typed body is present. A missing callee, operand, field value, branch,
loop expression, or statement structure is a product error; only callers that
have not yet adopted a typed body may use the legacy source fallback. This
turns the migration boundary into an enforceable invariant rather than a
best-effort preference.

The product entry now also authenticates the typed-body owner against the
function being lowered, and rejects any statement without a sealed topology
before dispatch. This prevents a mismatched or incomplete graph from silently
re-entering the source-AST walker.

Literal payloads and operator tokens are now copied into the sealed expression
structures during semantic publication. The typed lowerer uses those values
for integer, float, string, boolean, unary, assignment, and binary operations;
source AST payloads remain only as fallback for non-typed callers. This moves
operation data across the semantic-to-runtime boundary instead of rereading it
from source nodes during body construction.

Operand topology is now sealed with body-local expression indices in addition
to its migration-time provenance pointers. Seal rejects an edge that cannot be
resolved into the checked expression product; expressions published in
semantic order but omitted from the auxiliary fact vector are recovered into
that same immutable product before index assignment. This keeps the graph
closed and exposed a real publication gap during validation rather than
silently accepting an incomplete edge set.

The lowerer now resolves typed operands through those body-local indices rather
than reading the structure's provenance pointer list directly. Source pointers
remain only as sealed provenance for the current migration; the runtime-facing
edge contract is the index into the immutable expression product.

Statement child edges now use the same body-local ID scheme. Block, branch,
and loop lowering resolves child statements through sealed indices, and seal
rejects a child that is not part of the checked statement product. This removes
another direct source-pointer edge from the runtime-facing topology.

Callable binding and call signature lookup now reject source-AST fallback when a
typed body is active. They must come from the sealed expression fact; only
legacy non-typed callers may consult the source node. This closes another
metadata escape from the checked package boundary.

Member names are now copied into the sealed expression product during semantic
publication. Typed member access and checked-place lowering resolve record
fields from that product, so the migrated path no longer rereads member names
from source AST nodes. This is a metadata-boundary change, not yet a complete
AST-free body implementation.

Single-package linked-artifact encoding no longer calls
`ensure_all_function_plans()` or `ensure_all_call_sites()` merely to write
relocation metadata. It now reads authenticated checked bodies and signature
tables directly, emitting direct-call records without constructing every frame,
operation plan, or call-site object. Those runtime objects remain demand-driven
when the package is executed; explicit native-image emission remains an
intentional eager mode.

The current source-startup trace changes the next priority. In the retained
`20261014-vjblog-source-startup-trace` evidence, checked-program lowering is
about 3.9 ms and package-dependency admission is about 11.5 ms for the tested
application. The trace does not show frame or call-site hydration as a
comparable startup owner. This does not prove overall parity, but it means the
next root-cause investigation should target dependency admission and its
semantic-package boundary rather than adding more scheduler frame machinery.

The existing semantic-interface loader was tested against an application
`.vjsi` pack. It authenticates and hydrates declaration/type owners, and a real
fixture passed through `vj check`. It is not yet enabled for ordinary `vj run`:
the current checked compilation graph requires every package owner to be
body-complete, while the interface pack is intentionally declaration-only.
Enabling it before that owner contract is redesigned makes `vj run` fail with
"declaration-only interface promotion is retired". The next package boundary
must therefore persist or hydrate body-complete owners together with the
interface, rather than adding an automatic interface-only shortcut.

The same statement product now carries checked operands and child statements
for `while`, C-style `for`, `for-in`, `return`, and `throw`. The lowerer uses
those records on the corresponding paths, including loop bodies and return or
failure values. Workflow, defer, try/catch, and other statement forms remain
explicitly outside this migration slice and continue through the compatibility
path.

Validation after this change: ReleaseFast build and `test-component-product`
passed. No new Node.js comparison was run.

## 2026-10-14: close deferred call-site publication hazards

The demand-driven frame and call-site boundary had three correctness hazards.
An ordinary artifact could serialize reserved but unpublished call-site slots as
fake records; an allocation failure in function-plan publication could leave a
producer permanently marked as building; and deferred body admission could
reallocate site storage while runtime readers held references to it.

The artifact image encoder now serializes only published direct, indirect, and
closure sites. Function-plan allocation failure clears the producer state,
records the typed error, and notifies waiters before propagating `bad_alloc`.
Call-site storage uses stable component-owned slots plus immutable index
snapshots, so deferred admission cannot invalidate already published
references or race a container reallocation. These changes preserve the single
owner boundary without making ordinary startup eager again.

Validation: `make check-vj-component-tiers`, ReleaseFast build,
`vj run tests/fixtures/cppProgramStringCall.vj`, and a checked-artifact build
and run all passed. `git diff --check` passed. No Node.js comparison was run.

The follow-up concurrency review found that deferred call-site kind metadata
could still be read while a lazy body replaced it. Reads and image snapshots
now share the call-site admission mutex. The site element storage remains
stable across deferred publication. The remaining architectural constraint is
that runtime callers must not retain a container view across a publication
transaction; current execution gates acquire the site only after admission.
This is a synchronization safeguard, not a performance claim.

That constraint is now removed from the site tables themselves. Direct,
indirect, and closure sites use a component-owned stable object store plus an
atomic immutable index snapshot. Deferred body admission publishes a copied
index vector in one swap; runtime `size()` and indexed reads never inspect a
mutating container. Existing call-site indices remain valid for the lifetime
of the component.

Validation after the snapshot change: the component-tier gate, ReleaseFast
build, ordinary source `vj run`, and `git diff --check` passed. No Node.js
comparison was run.

## 2026-10-14: dependency admission root attribution

The source profile was rerun on the current VJ Blog application with
`VJ_SOURCE_INTERFACE_PROFILE=1`. Dependency setup is negligible compared with
the semantic validation pass. The largest module costs were:

| Module | Semantic validation |
| --- | ---: |
| `src/api/authLoginRoutes.vj` | 3.077 ms |
| `src/api/mediaMutationRoutes.vj` | 2.898 ms |
| `src/services/replacementMarkdown.vj` | 2.233 ms |
| `src/api/postMutationRoutes.vj` | 2.046 ms |

This confirms the next root is not frame or call-site construction. Every
application dependency is being fully type-checked and validated from source
before the entry can publish. The mature-language design required here is a
body-complete checked package owner: compile and authenticate dependency bodies
once, then hydrate their checked facts and executable-body certificates without
creating a fresh semantic analyzer for every ordinary launch. The existing
`.vjsi` format is declaration-only and cannot serve that role; enabling it for
`vj run` would violate the body-complete owner contract. No implementation
shortcut or Node.js comparison was made from this attribution alone.

The semantic-pack boundary now makes that distinction explicit. An application
`.vjsi` may remain declaration-only for tooling, but an application pack that
claims an executable owner must carry a fingerprinted checked package image. The
loader authenticates that image before assigning `MODULE_BYTECODE_ARTIFACT`; an
empty owner cannot be promoted into the executable graph. This closes the
previously ambiguous interface/owner state. It does not yet make application
packs executable: the next implementation step is to persist the checked body
facts and bind their package relocations to that authenticated image, then make
ordinary dependency admission consume that owner without source semantic
analysis.

The loader now retains the authenticated owner path on the module itself. A
declaration-only application pack still fails at the ownership boundary; a pack
paired with a real `.vjp` has enough authenticated identity for the next linker
step, but is not admitted into ordinary application execution yet. The C++
product linker still needs the corresponding artifact lookup and relocation
import before this path can be enabled.

The CLI now accepts an explicit `VJ_APPLICATION_SEMANTIC_PACK` for testing the
future application-owner lane. A real application pack can be loaded and
authenticated, but `vj run` still rejects it at the body-complete graph gate;
this is intentional until the C++ linker imports the owner artifact. The lane
is not auto-discovered and therefore does not alter ordinary source startup.

## 2026-10-14: first authenticated application-owner execution

The C++ product linker now accepts an explicitly selected application artifact
through `VJ_APPLICATION_BYTECODE_AGGREGATE`. Its checked program, package
identity, function catalog, and relocations are loaded through the same
authenticated artifact reader used by the installed aggregate. The checked
graph recognizes `MODULE_BYTECODE_ARTIFACT` only when the semantic pack has
already authenticated its owner path. External symbol admission uses the
artifact's immutable function table, and linked publication reuses the same
package metadata path as the standard dependency owner.

Validation used a real two-file fixture: `dependency.vj` was compiled to a
checked `.vjp`; an application semantic pack containing that dependency was
produced; then an importing `app.vj` ran through ordinary C++ execution with
both explicit owner variables set. The run returned success. This proves the
owner path through semantic-pack hydration, checked-graph admission, external
function lookup, relocation publication, and execution. The current migration
supports one selected external package; multi-package application owners still
remain on the explicit rejection path. No Node.js comparison was run.

The artifact owner section has now moved from the compact VPO3 identity list to
VPO2 complete owner records. Each record carries its package identity,
generation digest, checked tables, type-transfer facts, and function
certificates. The existing decoder validates and hydrates these records, so
multi-package relinking can use package-owned tables instead of guessing ranges
from a flattened image. A checked-artifact build and run passed after this
format change.

The C++ publication path now consumes every hydrated owner record, constructs a
`PackageInput` for each package, maps external function indices to the owning
package's local symbol, and carries all owner generations into the linked
publication. The previous single-package rejection is gone for the explicit
application-owner lane. A real importing fixture passed after this change; no
Node.js comparison was run.

The owner encoder now also emits one complete VPO2 owner for a standalone
artifact that has no linked package metadata. It derives the fallback package
identity from the authenticated tables, materializes deferred bodies, and
recomputes the type-transfer and function certificates from those same tables.
This removes the previous "configured dependency artifact has no package
owners" failure for freshly generated standard-library and single-package
artifacts. ReleaseFast source and artifact runs now pass through the ordinary
C++ component path with installed packages enabled.

## 2026-10-14: VJ Blog GA correctness gate

The complete VJ Blog GA gate passed on the current component runtime. The
validated scope includes the guarded native build, release-artifact and npm
package boundaries, checked-package invalidation and cycle rejection, the React
client build, clean-machine onboarding, schema lifecycle recovery, publish
worker scheduling and cancellation, asynchronous host effects, real HTTP API
responses, JWT authentication and refresh rotation, security regressions, and
the Linux container client substitute.

This is correctness and product-path evidence only. It does not establish
Node.js performance parity, because no equivalent performance workload was run
in this gate.

The representative HTTP and asynchronous route contracts also passed on the
same current component runtime. They exercised source/program JSON responses,
invalid input, route errors, shutdown, asynchronous settlement, allocation
pressure, continuation headers, and rejection handling. These checks establish
Express-shaped HTTP correctness coverage; they are not performance evidence.

## 2026-10-14: real VJ Blog source and artifact measurements

After the GA correctness gate passed, the ordinary equivalent benchmark was run
against `vjblog/api.vj` with the public-read workload (`GET /health` and
`GET /api/metadata`), the populated response fixture, keep-alive connections,
validated headers and bodies, and ten paired rounds at concurrency 1, 4, and
16. The Node control used the equivalent Express application. The benchmark
metadata records this as a sampled-route diagnostic because complete
cross-runtime route parity is still open; these values are not a final product
acceptance claim.

The source lane medians were:

| Concurrency | Ready VJ/Node | Throughput VJ/Node | p95 VJ/Node | CPU/response VJ/Node | RSS VJ/Node |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 1.127x | 0.706x | 1.253x | 1.000x | 0.863x |
| 4 | 1.122x | 0.626x | 1.178x | 1.000x | 0.856x |
| 16 | 1.038x | 0.681x | 0.964x | 1.000x | 0.854x |

The checked-program artifact lane had faster startup and lower RSS, but its
throughput medians were 0.625x, 0.480x, and 0.496x at concurrency 1, 4, and 16;
the latter two fail the initial throughput threshold and remain a separate
cohort.

A diagnostic component profile identified the common execution root cause.
Both source and artifact processes recorded zero native runs and zero native
host calls. In the concurrency-four artifact profile, 211,631 checked
instructions were executed, with 610 fused async entries and no native
promotion. Native direct admission rejected the real application graph mainly
at host effects, direct-call boundaries, and non-boundary operation plans
(rejection reasons 13, 11, and 14). This confirms that the sustained gap is a
missing resumable native/managed boundary for effectful business graphs, not a
host implementation-language choice. The profile file was diagnostic-only and
was not used for the performance measurements.

## 2026-10-14: native admission boundary correction

Native admission now accepts a non-`Boundary` operation plan only when it is
nonallocating and proven not to produce managed references. Allocating and
reference-bearing plans still enter the managed frame before publication.
Direct calls are admitted only when their authenticated publication record is
`NativeSynchronous` and the callee passes recursive native admission;
asynchronous and managed calls remain scheduler-owned boundaries.

ReleaseFast compilation, the component-tier gate, and ordinary source/program
fixture execution passed after this change. A focused one-round VJ Blog profile
still recorded zero native runs because the real graph is dominated by host
effects and asynchronous boundaries. This is a semantic admission correction,
not a measured throughput improvement. The next owning boundary is resumable
native/managed execution around those effects.

The follow-up admission change removed the overbroad `CALL_HOST` rejection.
Effectful host calls are now admitted when the inline host owner is present;
the native helper returns `Handoff` without advancing the cursor, and the
checked scheduler owns the single execution of that host instruction. In the
focused VJ Blog artifact profile this changed the API process from zero native
runs to 354 native runs and 882 native instructions. All 354 host calls
handoff, with zero native host completions, which confirms that the boundary is
being exercised without moving effect execution into the borrowed activation.
The component-tier gate passed after the change. This is execution-path
progress, not yet Node.js parity evidence.

A ten-round paired artifact measurement at concurrency four remained fully
response-qualified. Its medians were 0.590x Node startup, 0.446x throughput,
1.572x p95 latency, 1.333x CPU per response, and 0.521x RSS. Startup and
memory passed the initial thresholds; throughput remains below 0.5x and p95
and CPU remain above 1.0x. The focused profile still showed host handoff
identities `10:32`, `11:41`, and `14:64`, with no native host completions, so
the next optimization boundary is the implementation of resumable effectful
host execution rather than further admission broadening.

The Boundary host result-shape check was then corrected to read the actual
instruction result slot from the authenticated frame. Boundary plans do not
carry a reliable result shape of their own. The focused profile subsequently
showed 34 native runs, 27 native host completions, and 7 UUID handoffs. A new
ten-round concurrency-four cohort measured 0.544x startup, 0.437x throughput,
1.727x p95 latency, 1.333x CPU per response, and 0.521x RSS. The scalar host
completion path is now exercised, but throughput and tail latency remain below
the acceptance target.

The final host-boundary revision removed the result-shape prefilter entirely.
Active native activations are enumerated as GC roots, while
`try_execute_inline` owns host capacity and suspension decisions. The focused
profile then reached 34 native runs, 34 native host completions, and zero host
handoffs. The subsequent ten-round artifact cohort measured 0.625x startup,
0.446x throughput, 1.644x p95 latency, 2.0x CPU per response, and 0.521x RSS.
Host execution is now fully native for this workload, but the remaining
throughput gap is in the native-to-HTTP and checked request path, not the host
call boundary itself.

## Certificate body fast path (2026-10-14)

The checked component now binds every already-published non-lazy executable
body directly into its immutable body certificate. Runtime body lookup still
uses the authenticated deferred publication path for lazy source bodies, but
non-lazy execution no longer falls through to source snapshots, deferred-body
maps, or the job registry on every scheduler, root, effect, and call-boundary
access. This removes a repeated ownership lookup from the ordinary artifact
path without adding a benchmark-only selector or changing workload semantics.

Validation: `ReleaseFast` build passed; `make check-vj-component-tiers` passed;
all ten benchmark pairs passed response and equivalence validation. Evidence:
`/tmp/vjblog-program-body-certificate-10rounds.json`.

| Metric | VJ median | Node median | VJ/Node | Gate |
|---|---:|---:|---:|---|
| application ready | 36.261 ms | 66.079 ms | 0.550x | Pass |
| all paths ready | 37.108 ms | 67.744 ms | 0.549x | Pass |
| throughput | 7,316.5 req/s | 11,658.6 req/s | 0.630x | Pass |
| p95 latency | 0.827 ms | 0.680 ms | 1.207x | Pass |
| CPU / validated response | 0.150 ms | 0.100 ms | 1.250x | Pass |
| RSS at end | 40.26 MiB | 73.84 MiB | 0.521x | Pass |

The result is a current artifact-lane result for the fixed VJ Blog workload;
it does not establish source-cold parity or overall goal completion. The next
profile must separate remaining checked scheduler cost from request transport
and host work before another optimization is selected.

## Source-cold verification after body certificate publication (2026-10-14)

The same ordinary `vj run` source lane was rerun against the equivalent Node.js
lane with ten qualified pairs. Evidence:
`/tmp/vjblog-source-body-certificate-10rounds.json`. Every pair validated the
response body, required headers, and execution path.

| Metric | VJ median | Node median | VJ/Node | Gate |
|---|---:|---:|---:|---|
| application ready | 84.151 ms | 73.438 ms | 1.146x | Pass |
| all paths ready | 86.478 ms | 74.703 ms | 1.158x | Pass |
| throughput | 6,673.4 req/s | 11,006.2 req/s | 0.606x | Pass |
| p95 latency | 1.011 ms | 0.830 ms | 1.218x | Pass |
| CPU / validated response | 0.150 ms | 0.150 ms | 1.000x | Pass |
| RSS at end | 66.82 MiB | 77.78 MiB | 0.859x | Pass |

This is the first current ten-round source-cold result meeting the initial
quantitative gate. Artifact-lane evidence remains separate; neither result
proves the five coordinated tiers or full goal completion.

## Native prefix handoff experiment rejected (2026-10-14)

A focused implementation experiment separated top-level native-frame admission
from nested native-call admission so a function with allocating or
reference-bearing operations could run a native prefix and hand back to the
checked loop. The ReleaseFast build passed, but the ordinary `/health` product
path returned validated HTTP 500 responses after native host/direct handoff.
The change was reverted and a 20-request smoke run returned 20/20 validated
HTTP 200 responses.

The current invariant remains: native admission must prove the complete
activation's root, cursor, host, and handoff state before entering native code.
Partial-prefix execution is not a safe optimization until the handoff state is
represented explicitly in the checked frame contract. The failed experiment is
retained as a design boundary, not a performance result.

## Tier owner correction: no duplicate JIT catalog (2026-10-14)

`ComponentExecutionTiers::prepare_jit()` no longer invokes the baseline
compiler a second time. Once the authenticated baseline catalog exists, JIT
promotion publishes that same immutable catalog through the shared tier owner.
This removes duplicate machine-code ownership, executable-memory allocation,
and teardown work. It does not claim an optimizing compiler: a distinct
feedback-driven optimized backend remains an explicit unfinished tier
capability rather than being misreported as implemented.

`make check-vj-component-tiers` and a 20-request validated `/health` smoke run
passed after the change.

## Dedicated feedback JIT owner (2026-10-14)

The previous alias publication was retired. `prepare_jit(function)` now
creates an independent JIT code catalog with its own executable-memory owner
and materializes only the function that crossed the invocation threshold.
The checked program, value model, frame ABI, scheduler, and fallback contract
remain shared with baseline; cold functions are not compiled into the JIT
catalog. This fixes tier ownership and publication semantics. The current C++
lowering still uses the same safe native emitter inside that catalog, so this
change does not claim a new optimizing pass or a throughput improvement.

The component-tier gate passes with the dedicated owner. An optimizing
lowering stage remains the next JIT implementation step and must be measured
separately before any performance claim.

## Native activation ownership and source direct-call admission (2026-10-14)

Review found two correctness gaps in the new direct-call path. Reusable native
activation slots now use a deque, so nested acquisition cannot reallocate and
invalidate an outer `NativeActivationScope` reference. The same direct
managed-frame continuation is also available for source-published synchronous
sites whose dispatch class is `Managed`; it first authenticates and materializes
the target plan at the actual call boundary, then enters the child in the
current job. Image-restored native certificates retain their borrowed native
fast path. No source startup work is added for unused callees.

ReleaseFast, component-tier, HTTP source/program, async-route, negative-route,
middleware, and diff-hygiene checks pass after these fixes. No new Node
comparison is claimed until the complete replacement correctness gate is
closed.

The admission gate now covers both sides of this boundary: source-published
`Managed` synchronous call sites are admitted by the native direct-call
eligibility check, while asynchronous sites remain on the scheduler boundary.
This makes the source path capable of using the same-job continuation without
weakening the package owner contract or eagerly lowering unused callees.

## Asynchronous JIT promotion (2026-10-14)

The JIT threshold previously compiled synchronously on the first hot request,
despite having a background-job owner. Promotion now schedules one bounded
background compilation job and atomically publishes the immutable JIT catalog;
until publication, the current interpreter or baseline tier continues serving
the request. The job shares the checked program and executable-memory owner and
does not change semantic admission or fallback behavior. Component-tier tests
and diff hygiene pass. This removes a request-thread compiler pause; it does
not claim an optimizing lowering or a throughput improvement.

Follow-up review found that one shared catalog cannot imply that every function
is compiled. The catalog now keeps a published bit per function and one future
per function; later hot functions extend the same owner through its serialized
compiler storage, while unpublished functions remain on the fallback tier.
The request path therefore cannot mistake another function's JIT entry for its
own or trigger a hidden synchronous first compile.
The component product test now verifies this invariant by publishing one JIT
function, asserting a second function is still absent, then publishing the
second function through the same catalog.

## Checked-artifact product smoke (2026-10-13)

The ordinary `vj run <api.vjp>` path selected an explicit checked-program
artifact and served 100 validated requests at concurrency 1. All status codes,
bodies, and required headers passed; the child exited with code 0 and did not
require forced shutdown. This is a correctness smoke only, not a Node.js
comparison or a multi-round startup/runtime result. The retained evidence is
`docs/plan/evidence/vjblog-program-artifact-smoke-2026-10-13/round-1.json`.

A ten-round artifact-only run then completed with the same two-path workload,
300 requests per round, and concurrency 4. All 3,000 responses passed status,
body, and required-header validation; all child processes exited cleanly. The
medians were 61.071 ms qualified readiness, 4,198.860 requests/s, 2.459 ms
p95 latency, 0.183 ms CPU per validated response, and 41,320,448 bytes RSS.
The observed ranges were retained because startup and throughput varied widely;
no Node ratio is inferred. Evidence:
`docs/plan/evidence/vjblog-program-10rounds-2026-10-13/program-10rounds.json`.

## Unified body-owner admission boundary (2026-10-14)

The package pipeline previously had several independent definitions of a
usable module: loader reuse accepted a finalized semantic module, package
admission accepted the returned pointer, checked-graph construction repeated
its own deferred-body checks, and function lookup added another set of
analyzer-state checks. This allowed a parsed or deferred owner to survive one
boundary and fail later, and made the package/body ownership contract
non-local.

The module owner layer now exposes one `module_is_body_complete_owner()`
predicate. It requires a loaded, finalized source module with a published
semantic analyzer, complete type-resolution and validation passes, matching
program and symbol-table identities, no interface-only marker, and no deferred
body policy. Package parsed-module admission rejects any result that does not
satisfy this predicate, and package sealing rechecks every retained module
before publishing the session. Checked function lookup uses the same owner
predicate.

This makes dependency package admission, deferred body lowering, and semantic
package ownership share one executable boundary. A deferred body may still be
lowered by an authenticated source generation, but it cannot be admitted as a
package owner until its complete semantic product is published. The change
also removes the old second body-materialization phase from package admission;
application dependencies are checked once with bodies enabled, while the
runtime's deferred executable lowering remains a separate post-check operation.

Validation: ReleaseFast build, component-tier checks, asynchronous HTTP route
contract checks, and `git diff --check` passed. This is an ownership and
correctness result; no new Node.js performance claim is attached.

## Local GA configuration identity (2026-10-14)

The local VJBlog GA wrapper could build a Debug runtime, export its artifact
root, and then let the GA script request ReleaseFast. That made checked
artifact startup fail before product execution with a producer/runtime identity
mismatch. The local runner now selects ReleaseFast for the GA build and
resolution path, while retaining the existing Debug lane for other local
checks. This is a verification-chain correction, not a runtime optimization.

After the correction, the complete local GA gate passed, including checked
package invalidation, cycle rejection, source/program startup, compiler-free
artifact startup, lifecycle, workers, host effects, real HTTP, JWT, client,
and Linux container substitute checks.

## Trace tier now has a real restricted executor (2026-10-14)

The trace tier had been only a block-index selection: it still ran the
ordinary checked loop for every instruction. That did not satisfy the unified
tier contract. Trace publication now rejects blocks containing calls, local
moves, boundary operations, allocations, or reference-producing results. For
the remaining authenticated straight-line operation sequence, the frame
executor batches execution through the existing noncollecting kernel and then
returns to the normal terminator and quantum path. Invalid or unsupported
functions remain on the checked fallback.

The component tier test asserts the published trace is executable. ReleaseFast,
component product-owner, component-tier, representative HTTP, async-route, and
middleware checks passed. This closes a design gap in the trace mechanism; it
is not a Node.js performance result. A fresh equivalent benchmark is still
required before attributing any throughput or CPU change to this tier.

## Activation-local trace ownership (2026-10-14)

The checked loop previously loaded the trace plan from the tier owner on every
instruction, even after the frame's initial tier decision had already accepted
or rejected trace promotion. The immutable plan is now captured in the
activation at that decision boundary. Subsequent instructions use the local
owner directly, while the plan lifetime remains pinned by the activation and
its tier owner. This removes repeated atomic owner lookup from ordinary frame
execution without changing trace eligibility, fallback, quantum accounting, or
GC roots.

ReleaseFast and the component-tier plus representative HTTP correctness gates
passed after the change. No standalone performance improvement is claimed
until a fresh equivalent workload is measured.

## Activation-local executable body ownership (2026-10-14)

Each scheduler `advance` previously repeated the executable-body lookup for the
current function. A function body is already authenticated and immutable when
an activation first enters it, so this repeated package-owner lookup added
shared-pointer and publication-table work at every effect, await, and resumed
turn. The activation now pins that body owner on first entry and reuses it for
all later turns. Deferred publication remains safe because no body is captured
before the first successful authenticated lookup.

ReleaseFast, component-tier, representative HTTP, async-route, middleware, and
format checks passed. This is a runtime ownership reduction; no performance
ratio is claimed until an equivalent benchmark isolates its effect.

## Benchmark migrator ownership correction (2026-10-14)

The VJ Blog API benchmark harness defaulted to a stale `.vjbuild/migrate`
artifact. That executable could be produced by an older compiler generation,
so a source-lane run failed before acquisition with an artifact-producer
identity mismatch. The default is now the current source-owned
`vjblog/migrate.vj` path; an explicitly supplied `BENCHMARK_SCHEMA_MIGRATOR`
still overrides it for a deliberate artifact experiment.

The corrected default completed a source-lane smoke acquisition with 30
validated requests. A separate two-round diagnostic acquisition at
`/tmp/vjblog-source-activation-owner-2rounds.json` completed 12 VJ/Node pairs
with response equivalence validation. Its medians were: concurrency 1,
ready 0.845x, throughput 0.888x, p95 1.006x, CPU 0.500x, RSS 0.866x;
concurrency 4, ready 1.140x, throughput 0.742x, p95 0.929x, CPU 0.750x,
RSS 0.866x; concurrency 16, ready 1.105x, throughput 0.798x, p95 0.489x,
CPU 0.500x, RSS 0.864x. The two-round sample is diagnostic only and does not
pass the acceptance sample gate.

## Current equivalent owner-boundary benchmark (2026-10-13)

After the package-owner and activation-owner changes, the benchmark harness
completed ten paired rounds for both ordinary source-cold execution and the
ordinary checked-program artifact path. Each pair used 100 requests at
concurrency 1, 4, and 16 against `/health` and `/api/metadata`; status, body,
required headers, and execution path were validated for every included
response. Raw evidence is retained under
`docs/plan/evidence/vjblog-owner-10rounds-2026-10-13/`.

## Checked typed-kernel boundary correction (2026-10-13)

Function-level attribution showed that the hot HTTP policy and JSON functions
were executing many nonallocating aggregate/string operations through the
generic checked switch solely because their result shapes contained managed
references. That restriction is required for a borrowed native activation
without collector roots, but it is incorrect for the ordinary checked frame:
the checked frame is already registered in the collector root domain and the
typed operation kernel publishes through the same frame access.

The checked loop now admits every authenticated nonallocating operation to the
typed kernel, including reference-bearing results. The native borrowed path
keeps its stricter reference rule. In a controlled 1,000-request, concurrency
4 profile, `dispatch` CPU fell from 129.5--136.4 ms to 99.6 ms and
`otherHost` calls fell from about 129,000 to 13,814. The change preserved the
HTTP correctness gates.

The follow-up ten-round equivalent benchmark measured program-lane throughput
ratios of 0.916x, 0.848x, and 0.880x at concurrency 1, 4, and 16, with
readiness ratios 0.579x, 0.596x, and 0.586x and RSS ratios 0.520x, 0.520x,
and 0.525x. Source-cold throughput ratios were 0.917x, 0.875x, and 0.894x;
readiness ratios were 1.185x, 1.136x, and 1.139x; RSS ratios were 0.865x,
0.864x, and 0.868x. All runs used ten qualified pairs and validated every
response. Raw post-change evidence is `program-kernel.json` and
`source-kernel.json` in the evidence directory.

The source-cold medians (VJ/Node) were: readiness 1.129x at concurrency 1,
1.122x at 4, and 1.119x at 16; throughput 0.834x, 0.783x, and 0.799x;
p95 latency 0.959x, 0.928x, and 0.451x; CPU per validated response 1.000x,
2.000x, and 1.000x; RSS 0.861x, 0.862x, and 0.865x. The checked-program
artifact medians were: readiness 0.540x, 0.592x, and 0.560x; throughput
0.858x, 0.790x, and 0.804x; p95 latency 0.971x, 0.907x, and 0.443x; CPU
0.750x, 0.500x, and 1.000x; RSS 0.518x, 0.519x, and 0.523x.

These measurements satisfy the initial two-times startup/runtime resource
thresholds for this workload, with throughput above 0.5x, but they do not
close the goal: they cover one VJ Blog workload, and the remaining root cause
for the throughput gap is still unmeasured across the scheduler, host-effect,
and managed async paths.

## Scheduler dispatch attribution and owner-cache result (2026-10-13)

An exact per-phase CPU profile was collected for 1,000 validated program-lane
requests at concurrency 4, before and after reusing the activation-pinned body
and function plan in effect completion. Both runs executed about 984,000
checked instructions and 14,823 native instructions. The `dispatch` phase
accounted for 129.5 ms before the change and 136.4 ms after it, while total
process CPU was approximately 160 ms and 180 ms respectively. The small
owner-cache change therefore did not reduce the dominant cost; its expected
benefit was disproved by the controlled profile.

The confirmed bottleneck for this workload is scheduler/checked execution,
not package-owner lookup and not native host implementation language. The
next design work must reduce the number of checked instructions and scheduler
turns for host-effect-heavy functions, with an explicit correctness-preserving
handoff boundary. The raw profiles are retained beside the benchmark JSON in
`docs/plan/evidence/vjblog-owner-10rounds-2026-10-13/`.

## Rejected typed-operation batching experiment (2026-10-13)

A follow-up experiment attempted to execute contiguous nonallocating checked
operations under one kernel guard. The ordinary source HTTP contract failed
before readiness with `value_copy_belongs_to_canonical_frame_transfer`.
The batch path crossed a value-publication boundary that the individual typed
kernel path preserves. The batch method and its caller were removed; no
benchmark result from that experiment is retained as performance evidence.
The typed-kernel boundary correction above remains in place and the release
build, component-tier checks, HTTP cutover, async, negative, and middleware
contracts pass after the rollback.

## Rejected native reference-result admission experiment (2026-10-13)

Native activations already have root enumeration support, so a controlled
experiment removed the remaining reference-result rejection from native
admission. The full HTTP correctness contract was not sufficient to validate
it: a diagnostic 1,000-request source run failed to complete and produced no
qualified result. The change was reverted. Native borrowed execution keeps the
conservative no-reference-result admission rule until a resumable, fully
rooted native activation contract is implemented and independently verified.

## Rejected checked-frame superinstruction experiment (2026-10-13)

A second experiment tried to batch contiguous nonallocating operations inside
the checked frame. The first version crossed canonical value-copy semantics;
the narrowed scalar-only version still failed during ordinary source startup
with `execution_scalar_producer_has_a_non-scalar_destination`. The existing
native-admitted executor does not implement the checked scalar producer
publication protocol, so the batch path was removed in full. No result from
either batch variant is performance evidence. A valid replacement needs one
shared scalar/aggregate publication contract before batching can be attempted.

The follow-up attempt reused the original checked `execute` path while only
removing its outer owner guard. It still failed with
`borrowed_aggregate_operation_is_outside_its_nonallocating_contract` during
source startup. This confirms that operation-kind allocation classification is
also inconsistent between the checked frame and aggregate executor. The
second batch implementation was removed as well; the next design task is to
make that classification a single published property of each operation plan.

## Canonical operation allocation fact (2026-10-13)

`ComponentOperationPlan` now publishes `requires_allocation()` as the single
allocation fact. Its `nonallocating()` result is derived from that fact, and
the job-kernel allocation checks delegate to it instead of repeating the
string and array kind test. Release build, component tiers, and all HTTP
source/program, async, negative, and middleware contracts pass after this
semantic refactor. This is a correctness and ownership change; no performance
gain is claimed until an equivalent benchmark isolates its effect.

The ten-round source-cold comparison completed with ten qualified pairs at
each concurrency. VJ/Node medians were: readiness 1.140x, 1.129x, and
1.100x; throughput 0.900x, 0.833x, and 0.915x; p95 latency 0.860x, 0.823x,
and 0.385x; CPU per validated response 0.500x at all three levels; RSS
0.862x, 0.862x, and 0.866x. Every response passed status, body, headers, and
execution-path validation. The raw report is
`docs/plan/evidence/vjblog-owner-10rounds-2026-10-13/source-operation-contract.json`.

## Package-admission transaction boundary (2026-10-14)

Package dependency admission now runs as a transaction. The loader's body
policy is restored on every exit, including an allocation failure or another
exception, and an unsuccessful admission cannot leave `admission_active_`
set. The sealed flag is written only after every retained module satisfies the
body-complete owner contract. This closes a lifecycle correctness gap that
could otherwise leave a half-published semantic owner and force a later
startup to rebuild against inconsistent state. Release build, HTTP cutover,
component-tier checks, and diff hygiene pass after the change. No performance
improvement is claimed from this lifecycle fix.

## Region trace for mixed functions (2026-10-14)

The previous trace tier rejected an entire function unless it was one
straight-line, synchronous, fully nonallocating block. That made mixed hot
functions remain entirely in checked execution even when they contained safe
arithmetic or literal regions between managed boundaries. The trace planner
now publishes the longest contiguous nonallocating region in any basic block.
It never crosses a call, allocation, local move, reference result, or block
terminator; execution returns to the same checked CFG immediately after the
region.

The release build and component-tier/HTTP cutover gates pass with this change.
A 300-request source diagnostic also passed response, body, header, and
shutdown validation (`throughput=6,655.7 req/s`, `CPU=0.133 ms/response`),
but it is a single diagnostic lane and is not a Node parity result. The raw
diagnostic is retained at
`docs/plan/evidence/vjblog-trace-region-2026-10-14/source-diagnostic.json`.
An equivalent multi-round comparison is still required before claiming a
performance improvement.

The required ten-round source-cold comparison is now available for the fixed
two-path workload at concurrency 4. All 10 VJ/Node pairs qualified after
status, body, header, and execution-path validation. VJ/Node medians were:
startup `1.085x`, all-path readiness `1.093x`, throughput `1.286x`, p95
latency `0.586x`, and RSS `0.877x`. CPU is incomplete because the short
300-request rounds quantized several process CPU samples to zero; it remains
unknown rather than being estimated. This is evidence that the region trace
change improved this workload, but it does not establish the full goal or
replace the broader workload matrix. The report is
`docs/plan/evidence/vjblog-trace-region-10rounds-2026-10-14/source-node-equivalent.json`.

The short-round report above is superseded for CPU and throughput by a
higher-sample ten-round run using 300 requests per pair. All ten pairs again
passed status, body, header, and execution-path validation. The VJ/Node median
ratios are: startup `1.133x`, all-path readiness `1.141x`, throughput
`0.792x`, p95 latency `1.009x`, CPU per validated response `0.750x`, and RSS
`0.859x`. The corresponding VJ medians are 81.337 ms startup, 8,557.3
requests/s, 0.772 ms p95, 0.100 ms CPU per response, and 67,592,192 bytes RSS;
Node medians are 74.568 ms, 10,591.4 requests/s, 0.790 ms, 0.133 ms, and
78,839,808 bytes. This fixed source-cold workload is within the initial 2x
gate for every measured metric, but the overall goal remains open because
artifact startup, other concurrency levels, the full Express and Blog
workloads, and all lifecycle and tier gates are not yet covered by this run.
The retained report is
`docs/plan/evidence/vjblog-trace-region-10rounds-300-2026-10-14/source-node-equivalent.json`
with SHA-256
`1e6a320198c4297c1dde57e48a1cde253301db1e316d2cc7bba2f695b692cee6`.

## Same-turn managed direct-call activation (2026-10-14)

Native `CALL_DIRECT` no longer returns to the scheduler merely because its
callee is not eligible for borrowed native execution. For an authenticated
synchronous site, the native helper now publishes the exact managed-call
boundary, enters one checked child frame in the current job, and returns a
`CallActivation` continuation. The native emitter handles that continuation
without replaying the call through the ready queue. Async calls, effects,
allocation, invalid identities, and failed admission retain their existing
fallback owners.

ReleaseFast, component-tier, representative HTTP, async-route, negative-route,
and middleware checks pass after the change. A VJ-only ten-round source-cold
run at concurrency 4 completed 300 validated requests per round; all ten
rounds passed status, body, headers, execution-path, and clean-shutdown checks.
Its medians were 69.017 ms ready, 9,520.8 requests/s, 0.100 ms CPU per
validated response, 67,133,440 bytes RSS, and 25.873 ms shutdown. This is
same-lane evidence for the new path, not a Node comparison or a causal speedup
claim. The report is
`docs/plan/evidence/vjblog-direct-managed-activation-10rounds-2026-10-14/source-vj-only.json`
with SHA-256
`7361d01c530e042453ef64a9c8e4b5dd51c0fb140ffc76f9559bb5b74ffee756`.
## Package admission and deferred body ownership audit (2026-10-13)

The current ownership boundary is now explicit: semantic admission publishes a
body-complete source owner, package admission accepts only that owner, and
deferred lowering can read the sealed typed-body map without borrowing an
analyzer or stack frame. Artifact publication materializes every lazy function
before freezing a standalone package, then refreshes its admitted certificates.
The linked consumer retains those immutable package owners instead of creating
analyzer-backed aliases.

The remaining correctness work is to make repeated semantic publication
transactional at the fact-index level. A repeated check must replace the
owner's roots, call facts, and body-fact indexes as one generation; otherwise
old facts can survive a refresh and be observed by deferred lowering. This is
being fixed at the semantic owner boundary before further performance claims.

The three-round startup trace archived in
`docs/plan/evidence/vjblog-program-startup-trace-2026-10-13/` attributes the
largest artifact-lane cost to package-owner decoding (17.6--49.4 ms) and the
aggregate artifact-load phase (29.8--62.1 ms). This is diagnostic evidence only;
it does not establish Node.js parity or prove a causal optimization.

The typed-body boundary also now seals array spread markers and lowers spread
without consulting the source AST. Dynamic arrays use an admitted `Extend`
primitive with runtime layout and element checks; fixed arrays reject extension
at admission. Expected-type checking and untyped array checking use the same
spread contract, so valid spread cannot be accepted by one semantic path and
rejected by another.

Linked package certificate reuse is now gated by both body-owner completion and
certificate cardinality. A source owner with only lazy declarations therefore
cannot be mistaken for a fully admitted package certificate; it enters the
single conservative linked admission transaction instead. The package artifact
owner remains the only durable source for deferred body publication.

## Normal artifact owner decode split (2026-10-13)

The startup trace identified a product-path design error: ordinary artifact
execution decoded every VPO2 package owner's tables, transfer facts, and
function certificates even though the flattened checked program already held
the executable image. The reader now has two explicit modes. Ordinary `vj run`
restores authenticated package identities and linked slot ranges only;
dependency compilation requests the full immutable owner records. The ordinary
path also skips rehashing each owner record because the enclosing artifact
content digest has already authenticated the section. Full dependency mode
retains generation-digest verification.

The three-round trace after the change measured package-owner decode at `0 ms`
and artifact load at `6.8--7.1 ms`; qualified readiness was `24.3--27.0 ms`.
All rounds validated responses and exited cleanly. A separate ten-round
artifact-only run (300 validated requests, concurrency 4) produced medians of
`24.136 ms` readiness, `9,148.0 req/s`, `0.661 ms` p95, `0.100 ms` CPU per
response, and `34,332,672` bytes RSS. These are VJ-only results and are not
Node.js ratios. Raw trace and run evidence are archived under
`docs/plan/evidence/vjblog-program-startup-trace-2026-10-13/` and
`docs/plan/evidence/vjblog-program-10rounds-owner-fast-2026-10-13/`.

## Checked-caller native activation experiment rejected (2026-10-13)

The current artifact diagnostic was profiled without a Node control so the
remaining execution cost could be attributed safely. Across 1,000 validated
requests at concurrency 4, the artifact lane executed `983,677` checked
instructions and spent `99.4 ms` in dispatch; `3,954` native runs completed
`3,954` native host calls. The dominant function was the async request
continuation (`<lambda>`, `109.1 ms` inclusive), confirming that the remaining
cost is the checked async continuation and its effect boundaries rather than
artifact owner lookup.

A controlled prototype sent authenticated synchronous calls from the checked
caller into the existing native activation. It completed only 245 tiny helper
calls and added `25.5 ms` of call-phase CPU; restricting the attempt to bodies
with at least eight instructions completed 9 calls and still added `12.1 ms`.
The product HTTP contract remained correct, but the activation setup cost was
larger than the work removed. The prototype was removed and no performance
improvement is claimed.

This rejects another per-call entry optimization. The next architecture task
is a persistent async continuation representation that keeps the checked
activation, pending Task state, and GC roots together across await boundaries,
so the request does not repeatedly re-enter generic frame setup. The raw
profiles and run records are retained at
`docs/plan/evidence/vjblog-checked-caller-activation-2026-10-13/`.

## Checked scalar superinstruction experiment rejected (2026-10-13)

A strict checked-interpreter batch was tested against the same artifact
diagnostic. The batch admitted only contiguous nonallocating scalar results;
it excluded calls, host effects, aggregate/reference results, allocation, and
local transfers, and reused the existing checked operation kernel for every
published value. The HTTP contract remained correct, but the 1,000-request
profile still executed `983,677` checked instructions and dispatch CPU was
`101.9 ms`, compared with `99.4 ms` in the unbatched control. Runtime
predicate scanning added overhead without reducing the actual checked work.

The batch implementation was removed. A useful superinstruction layer must be
generated as an immutable package fact during lowering, rather than discovered
on every checked instruction, and it must cover a region large enough to
amortize its publication and value-transfer costs. The experiment and its
validated run are retained at
`docs/plan/evidence/vjblog-checked-scalar-batch-2026-10-13/`.

## Resumable native async-entry experiment rejected (2026-10-13)

The native baseline was temporarily allowed to enter asynchronous functions
with a weaker prefix admission rule, relying on the emitter to hand control
back at host effects, allocation, unsupported operations, and await
terminators. The maintained HTTP contracts passed, but the real artifact
workload returned an internal error on `/health` after 24 successful requests
(`500` instead of `200`). This proves that admission-only widening does not
establish a correct resume contract: cursor advancement, reference
publication, and boundary re-entry must be transactional as one design.

The experiment was removed and the ReleaseFast product was rebuilt. The failed
run and profile are retained at
`docs/plan/evidence/vjblog-async-resumable-native-2026-10-13/`. No performance
claim is attached. The next implementation must first define and test a
transactional native-to-checked continuation record before async native entry
is reconsidered.

## Package admission rollback closure (2026-10-13)

`PackageCompilationSession::admit_dependencies()` already restored the loader
body policy after a failed admission, but its admission and definition-owner
indexes remained populated. A failed dependency body check could therefore
leave a cached null owner or a partial owner map that made a later retry reject
the same package without re-entering the canonical loader path.

The admission transaction now clears both indexes, resets package semantic
products, and marks the session terminated on rollback. A failed session cannot
be reused with partially mutated loader modules; a new package owner
transaction is required. Successful body-complete owners remain published only
after the entire package graph passes the owner check. ReleaseFast, the
maintained HTTP cutover contract, and `git diff --check` passed after this
change. This is a lifecycle correctness fix; no performance result is claimed.
The same session also rejects a subsequent discovery attempt after admission
failure, so the termination invariant cannot be bypassed by rebuilding its
graph against the old loader cache.

## Linked deferred-body type remap cache (2026-10-13)

Linked deferred-body lowering was rebuilding the complete authenticated type
graph for every materialized function. The package graph and linker order are
immutable for a `CheckedSourceProgram` generation, so this repeated work did
not contribute new validation. The component now builds and retains the
package-local-to-linked type remap table once per generation and reuses it for
all deferred bodies. Owner-position lookup still follows the authenticated
package order, and a failed link is cached as a terminal generation error.

ReleaseFast and the maintained HTTP cutover contract passed after the change.
No throughput or startup improvement is claimed until the equivalent workload
is rerun with a before/after profile. The remap cache now follows the
authenticated linked package order retained during component construction;
lookup collection order is never used as an address-space contract.

## Root native eligibility admission cache (2026-10-13)

Each new request activation previously reran `native_direct_call_eligible()`
for its root function. That proof allocates a traversal state and walks the
reachable function/block graph even though the authenticated program and its
native capability facts are immutable for the scheduler generation. The
existing scheduler-owned tri-state cache now covers root activation as well as
nested native calls (`unknown`, `eligible`, `rejected`). Rejected results are
cached fail-closed, and the cache is scoped to the scheduler's fixed program
generation.

ReleaseFast, the maintained HTTP cutover contract, and code review passed.
This is an admission-cost correction; no performance ratio is claimed until a
fresh equivalent workload profile confirms its effect.

## Activation function-plan pinning (2026-10-13)

Every scheduler turn previously re-entered the component's function-plan gate,
even after the immutable plan had already been published for the activation.
An execution now pins its admitted `FunctionPlan` alongside its body owner on
first binding (or first advance for a deferred child) and reuses that immutable
pointer across checked turns, native turns, and await resumption. Deferred body
publication remains a separate gate; a plan is never pinned before its body is
complete.

ReleaseFast, the maintained HTTP cutover contract, and code review passed.
No performance ratio is claimed until a fresh equivalent workload profile
confirms the reduction in repeated plan-gate work.

## Root enumeration consumes the pinned activation plan (2026-10-14)

Root pruning and enumeration previously called the component's public
`function_plan()` accessor for every live activation. That accessor re-entered
the plan publication gate even when the activation had already pinned its
immutable plan. `live_roots()` now uses `Execution::plan` directly and retains
the accessor only as a defensive fallback for an unbound activation. This
keeps suspended async activations and their GC scans on the same immutable
owner without changing root-liveness construction or ownership.

ReleaseFast, component-tier checks, HTTP cutover checks, code review, and
`git diff --check` passed. No performance ratio is claimed until a fresh
equivalent profile measures the collection and await paths.

## Goal acceptance matrix (current state, 2026-10-14)

| Requirement | Current evidence | Status | Remaining gap |
| --- | --- | --- | --- |
| Ordinary source `vj run` product path | Express-shaped HTTP, middleware, and VJ Blog source contracts pass through the C++ component runtime | verified for covered routes | Full Express and Blog route sets still require acceptance coverage |
| Ordinary checked-artifact path | Ten-pair checked-program cohort passes response and metric gates at concurrency 1, 4, and 16 | verified for the measured workload | Broader artifact workload and package variants remain |
| Source-cold Node comparison | Ten-round, 80-process VJ/Node cohort with 300 requests at each concurrency: readiness `1.130x`, `1.008x`, `0.852x`, `0.990x`; throughput `0.750x`, `0.747x`, `0.760x`, `0.806x`; p95 `1.317x`, `1.192x`, `1.381x`, `0.467x`; CPU `1.063x`, `1.000x`, `1.000x`, `0.875x`; RSS `0.987x`, `0.983x`, `0.977x`, `0.981x` for c=1,4,16,64 | All metrics are within the initial 2x threshold; c=1 and c=4 throughput/p95 summaries remain statistically unstable | Artifact startup, mutation/background work, and full route set remain |
| Five coordinated tiers | Shared checked program, value model, scheduler, GC/root owner, host contract, and fallback boundary are implemented; tier checks pass | implementation verified; execution evidence partial | Independent evidence for every tier in ordinary product runs is incomplete |
| Semantic package and deferred-body ownership | Body-complete admission, transactional rollback, sealed typed body, authenticated linked remap cache, and deferred publication checks pass | verified by focused gates | Package matrix across remaining dependency shapes is incomplete |
| Promotion, fallback, invalidation | Native eligibility cache, plan pinning, async rejection, and terminal admission behavior are covered by current checks | partially verified | Full tier invalidation/deoptimization lifecycle evidence is missing |
| Lifecycle, cancellation, GC, host effects, shutdown | The current ReleaseFast `check-vjblog-ga` runs schema recovery, publish-worker cancellation, host-effect cleanup, real HTTP/JWT mutation flows, source/program and artifact startup, and graceful shutdown in one product gate | verified by consolidated product gate | Broader language/runtime lifecycle matrix remains open |
| Startup and sustained performance for all required workloads | Current fixed VJ/Node evidence is within the initial threshold only for the measured source workload | partial | Full representative workload matrix and confidence reporting remain |

Unknown values remain unknown; no completion percentage is inferred from this
matrix.

## Fresh VJ Blog GA correctness run (2026-10-14)

`make check-vjblog-ga` passed against the current ReleaseFast component engine.
The run covered native build and package boundaries, stale-package
invalidation, cycle rejection, clean runtime bootstrap, schema lifecycle,
publish-worker source/program execution and cancellation, host-effect cleanup,
public API HTTP behavior, JWT and refresh-token security, CORS policy, client
builds, and graceful shutdown. This closes the current VJ Blog product
correctness gate; it does not establish performance ratios or prove every
language and standard-library feature.
## Native artifact startup configuration ownership fix (2026-10-14)

The native-artifact startup gate initially selected the newest host runtime without constraining the build configuration. That allowed a newer Debug runtime to execute checked artifacts produced by ReleaseFast, so the runtime correctly rejected the producer identity before migration ran. The defect was in the gate's root-selection boundary, not in artifact validation.

The Makefile target now defaults artifact-root resolution to `ReleaseFast` while preserving an explicitly supplied `VJ_ARTIFACT_ROOT`. The producer identity check remains enforced by the selected `vj` binary. Rebuilding the API and migration artifacts with that same ReleaseFast root, then rerunning `make check-vjblog-native-artifact-startup`, passed: migration completed, the API became ready without compiler-phase logging, and SIGTERM shutdown was clean. This is a build/artifact ownership correctness fix; it provides no performance result.

## GA now includes independent artifact startup (2026-10-14)

The VJ Blog GA script now runs the checked-artifact startup gate as a separate
product path. It clears the source-run artifact root for that one invocation
and resolves the matching `ReleaseFast` runtime, so a source-path pass cannot
hide a producer-identity or artifact-startup failure. The gate passed inside a
fresh `make check-vjblog-ga` run, which also passed the existing package, HTTP,
lifecycle, security, client, and Linux-container checks. This strengthens
correctness coverage only; it does not change or claim any performance ratio.

## Retired legacy VM parity gates from the active build surface (2026-10-14)

The former `check-vj-vm-profile`, `check-vj-vm-native-parity`, and
`check-vj-vm-native-parity-matrix` targets no longer described the maintained
product. The profile gate required removed VM telemetry and could leave a long
running array workload behind; the parity gate still requested the removed
`--emit exe` backend; the matrix compared compiler diagnostics from the old VM
lane rather than behavior of the unified checked-program runtime. They were
removed from the active Makefile surface. Historical scripts remain as
archived evidence and no longer own acceptance. The maintained tier proof is
`make check-vj-component-tiers`, which passed after this cleanup. This removes
false legacy failures and does not claim runtime performance improvement.

## Admission, deferred lowering, and body-owner boundary verification (2026-10-14)

The package boundary now has one admission transaction: dependencies are
admitted with complete bodies in dependency order, indexes and semantic
products roll back together on failure, and a failed session cannot be reused.
Deferred executable lowering consumes the sealed typed-body owner and its
authenticated generation context; it cannot fall back to an interface-only
module or publish a partial body. The runtime links a deferred body once and
shares the publication result across callers. The component tier, checked
package invalidation, package-cycle rejection, and startup-trace gates all
passed after this boundary was verified. This is correctness and ownership
evidence only; no new Node performance ratio is claimed.

## Ordinary product execution tier trace (2026-10-14)

The ordinary linked checked-program path for the VJ Blog `/api/posts` workload
was rerun after the body-owner and synthetic-lambda lowering fixes. The run
sent 120 validated requests through one product process and retained the raw
report at
`docs/plan/evidence/20261014-vjblog-component-tier-product-r1/report.json`.
Every response passed the workload equivalence contract. The trace published
the shared native baseline, native promotion, tiered JIT, and trace-specialized
events in the same process, with 26 native promotions, 29 compiled functions,
26 JIT publications, 2 trace publications, and zero deoptimizations. The
measured throughput was 3,433.96 requests/second for this single diagnostic
round. This is execution-tier evidence, not a Node.js performance result; the
multi-round workload matrix remains the acceptance authority.

## Current source-cold public-read matrix (2026-10-14)

The ordinary `vj run` source lane was rerun against the equivalent Node control
with ten qualified pairs at each concurrency. The workload used the real VJ
Blog `/api/posts` route, 100 validated requests per round, the Darwin task-info
CPU observer, and graceful-shutdown enforcement. Raw evidence is retained at
`docs/plan/evidence/20261014-vjblog-source-posts-r10-current/report.json`.

| Concurrency | Ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 1.104x | 0.778x | 1.177x | 0.959x | 1.256x |
| 4 | 1.111x | 0.982x | 0.854x | 0.996x | 1.254x |
| 16 | 1.135x | 1.007x | 0.279x | 0.990x | 1.259x |

All 60 VJ/Node process runs passed response equivalence and execution-path
qualification. This fixed public-read workload is within the initial 2x gate
for every measured metric. It does not close the full goal: mutation and
background workloads, complete route coverage, and independent artifact-start
matrices remain separate acceptance surfaces.

## Current checked-program public-read matrix (2026-10-14)

The same `/api/posts` workload was run through an explicitly built checked
program and ordinary `vj run` artifact startup, with ten qualified VJ/Node
pairs at each concurrency. Raw evidence is retained at
`docs/plan/evidence/20261014-vjblog-program-posts-r10-current/report.json`.

| Concurrency | Ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.394x | 0.811x | 1.003x | 0.907x | 0.437x |
| 4 | 0.413x | 0.989x | 0.794x | 0.951x | 0.437x |
| 16 | 0.442x | 1.019x | 0.269x | 0.969x | 0.448x |

All 60 artifact-lane VJ/Node process runs passed response equivalence,
artifact-path qualification, CPU observation, and graceful shutdown. This
artifact cohort independently meets the initial 2x gate. It remains separate
from the source-cold cohort and does not replace mutation, background, or full
route acceptance.

## Current authenticated mutation matrix (2026-10-14)

The ordinary source lane was measured on the authenticated category-edit
workload with ten qualified VJ/Node pairs at concurrency 1, 4, and 16. Each
round reset its isolated fixture, validated the mutation response and headers,
checked the persisted database state, verified persistence after restart, and
required graceful shutdown. Raw evidence is retained at
`docs/plan/evidence/20261014-vjblog-category-edit-source-r10-current/report.json`.

| Concurrency | Ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 1.109x | 0.912x | 1.029x | 0.991x | 1.280x |
| 4 | 1.224x | 1.074x | 0.994x | 1.092x | 1.280x |
| 16 | 1.199x | 0.912x | 0.747x | 1.153x | 1.273x |

All 60 mutation process runs passed the complete response and persistence
contract. This workload independently meets the initial 2x gate. Background
worker and broader authenticated route coverage remain open.

The same authenticated mutation workload was then run through an explicitly
built checked program and ordinary `vj run` artifact startup. Ten qualified
VJ/Node pairs completed at each concurrency; raw evidence is retained at
`docs/plan/evidence/20261014-vjblog-category-edit-program-r10-current/report.json`.

| Concurrency | Ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.406x | 0.917x | 0.987x | 0.958x | 0.438x |
| 4 | 0.444x | 1.072x | 0.939x | 1.103x | 0.442x |
| 16 | 0.447x | 0.955x | 0.741x | 1.125x | 0.451x |

All 60 artifact mutation runs passed response, persistence, restart, artifact
selection, CPU, and graceful-shutdown checks. This independently meets the
initial 2x gate; background-worker and broader authenticated route evidence
remain separate requirements.

## Current authenticated admin-read matrix (2026-10-14)

The ordinary source lane was measured on the fixed authenticated admin-read
workload with ten qualified VJ/Node pairs at concurrency 1, 4, and 16. The
workload performs the real login and bearer-token flow, then validates five
body-stable administrator routes, response headers, and graceful shutdown.
Raw evidence is retained at
`docs/plan/evidence/20261014-vjblog-admin-read-source-r10-current/report.json`.

| Concurrency | Ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 1.090x | 0.762x | 1.127x | 1.142x | 1.284x |
| 4 | 1.124x | 0.670x | 0.823x | 1.356x | 1.287x |
| 16 | 1.121x | 0.726x | 1.084x | 1.281x | 1.294x |

All 60 admin-read runs passed the authentication, response-equivalence, CPU,
RSS, and shutdown checks. This workload meets the initial 2x gate. Background
worker scheduling and the remaining authenticated route families are still
separate acceptance surfaces.

## Post-edit root-cause isolation (2026-10-14)

The authenticated post-edit source matrix remains outside the initial gate:
throughput ratios are `0.395x`, `0.380x`, and `0.369x` at concurrency 1/4/16,
while CPU per response is `2.583x`, `2.699x`, and `2.784x`. The full contract
still passes. Raw evidence is retained at
`docs/plan/evidence/20261014-vjblog-post-edit-source-r10-current/report.json`.

A focused reproduction kept the same authenticated PATCH, database writes,
response, persistence, and shutdown contract but supplied an empty body. Its
throughput ratios improved to `0.813x`, `0.837x`, and `0.768x`, and CPU ratios
fell to `1.159x`, `1.251x`, and `1.297x`. The focused report is
`docs/plan/evidence/20261014-vjblog-post-edit-empty-source-r10-diagnostic/report.json`.

This A/B result attributes the majority of the post-edit gap to the Markdown
rendering and post-processing pipeline (`cmark` plus repeated VJ string
materialization), rather than authentication, SQLite persistence, or generic
request scheduling. It is a root-cause diagnostic, not an acceptance result.
The owning redesign is a reusable Markdown rendering/output-buffer boundary;
adding another route-specific fast path would hide the shared cost.

## Authenticated package-order relocation fix (2026-10-14)

Deferred linked-body relocation previously accumulated literal, capture, and
global bases by iterating the source owner's lookup collection. That collection
is not an address-space order. Relocation now walks the authenticated linked
package order used by the function and type tables, while still resolving each
owner by identity. This removes a multi-package correctness hazard without
adding a cache or alternate execution path. Component-tier checks, the checked
package invalidation and cycle gates, startup traces, and the full VJ Blog GA
correctness gate passed after the change. Performance remains unclaimed until
the equivalent workload is rerun.

## Fresh source-cold Node comparison after relocation fix (2026-10-14)

The ordinary source lane was rerun after the authenticated package-order fix
with 10 alternating VJ/Node pairs at concurrency 1, 4, 16, and 64. Every
included response passed the status, body, header, and execution-path checks.
The archived report is
`docs/plan/evidence/20261014-authenticated-relocation-benchmark/source-node-equivalent.json`.
Median VJ/Node ratios were: readiness `0.901x`, `0.945x`, `0.898x`, and
`0.973x`; throughput `1.114x`, `1.249x`, `1.270x`, and `1.266x`; p95 latency
`0.792x`, `0.593x`, `0.545x`, and `0.778x`; RSS `0.892x`, `0.891x`, `0.893x`,
and `0.895x`, respectively. CPU per response remains `Incomplete` because the
process sampler is too coarse for this workload and is therefore not treated
as an acceptance result. These are valid results for this sampled route set,
not full Express or VJ Blog equivalence proof.

## CPU-accounted source-cold comparison (2026-10-14)

The same source-lane comparison was repeated with the admitted Darwin task
resource observer, so CPU values no longer depend on coarse `ps` time output.
The report is
`docs/plan/evidence/20261014-authenticated-relocation-benchmark/source-node-equivalent-with-cpu.json`.
Across concurrency 1, 4, 16, and 64, median VJ/Node ratios were readiness
`0.935x`, `0.979x`, `0.967x`, `0.959x`; throughput `1.095x`, `1.254x`,
`1.224x`, `1.210x`; p95 latency `0.778x`, `0.564x`, `0.566x`, `0.816x`;
CPU per validated response `0.550x`, `0.554x`, `0.543x`, `0.514x`; and RSS
`0.892x`, `0.891x`, `0.894x`, `0.895x`. All metrics passed the independent
initial 2x threshold for this sampled route set. Full application equivalence
and broader workload coverage remain open, so this is not a completion claim.

## Authenticated mutation workload comparison (2026-10-14)

The category-edit workload was also run through the ordinary source lane with
10 alternating VJ/Node pairs. Each authenticated mutation response and its
database persistence check qualified. Median VJ/Node ratios were readiness
`0.971x`, all-path readiness `0.889x`, throughput `0.850x`, p95 latency
`1.160x`, CPU per validated response `1.006x`, and RSS `0.894x`. The complete
report is
`docs/plan/evidence/20261014-authenticated-relocation-benchmark/category-edit-source-node-equivalent.json`.
This closes a real authenticated write-path evidence gap for the sampled
category contract, but does not yet prove every admin, media, page, post,
taxonomy, and auth route under one full differential workload.

## Retired obsolete native HTTP plan gates (2026-10-14)

Three remaining Makefile targets still invoked the retired `--emit exe`
backend and `VJ_NATIVE_*` route-plan implementation. They were removed from
the active build surface: `check-native-request-scope-global-escape`,
`check-native-http-json-shape-plan`, and `check-native-http-middleware-plan`.
Their scripts remain historical evidence only. Current HTTP acceptance is
owned by the unified component-runtime and VJ Blog product gates; no behavior
or performance claim is inferred from the retired scripts.

## Admission rejects deferred policy before analysis (2026-10-14)

`module_loader_admit_parsed_module()` now rejects a loader whose
`defer_function_bodies` flag is still enabled before it creates or mutates a
semantic owner. Package admission is therefore an explicit complete-body
transaction rather than a partial analysis followed by a late owner check.
The component-tier gate and `git diff --check` passed after this guard. This
closes an invalid entry path; it is not a new performance result.

## Tier feedback no longer stops at baseline threshold (2026-10-14)

The coordinated tier state machine had a real promotion defect: its per-
function invocation counter stopped incrementing at the native-baseline
threshold (`8`). As a result, the JIT (`64`) and trace (`256`) thresholds were
unreachable from ordinary execution, even though their publication code
existed. The counter now increments monotonically and saturates at the highest
tier threshold, while preserving the existing boundary where the threshold-
crossing call only schedules baseline publication. The product-tier fixture
now drives one function through both thresholds and verifies trace publication
on the same checked-program owner. `make check-vj-component-tiers` and
`git diff --check` pass. This is a correctness and reachability fix; no
throughput claim is inferred.

The same pass also changed optimized-tier promotion checks to use an atomic
owner load, matching publication and avoiding a shared-pointer data race under
concurrent requests. The tier reviewer found no blocker after the change.

## In-flight body lowering is rejected after generation invalidation (2026-10-14)

The active component-product regression suite now holds a deferred body
lowering job open while registering a new package generation. The old result is
marked stale and is absent from the publication registry; a provider registered
for the new generation then succeeds and publishes independently. This closes
the concurrent invalidation window rather than testing only an already-finished
old request. `make check-vj-component-tiers` and `git diff --check` pass.
## Package-owned symbol resolution cannot reopen deferred bodies (2026-10-14)

The package admission transaction already requires every application dependency
to publish a body-complete semantic owner. A remaining escape hatch was found
after admission: namespace and imported-symbol resolution could still consult
the source-implementation hydration map or call `module_loader_load` when the
bound owner was absent. That allowed executable lowering to create a second
source ownership universe after the package had been sealed.

`module_loader_resolve_symbol_owner` and
`module_loader_resolve_imported_symbol_owner` now recognize package-owned
source paths before those fallback branches. They resolve only through the
sealed `PackageCompilationSession::definition_owner` and require
`module_is_body_complete_owner`. A missing or incomplete owner is now a hard
loader error. Hydration and filesystem reload remain available only for
non-package provider paths that have their own authenticated owner contract.

This closes the boundary between dependency package admission, deferred body
workers, and executable body ownership: deferred workers cannot be promoted
into the product's source execution graph, and the IR/runtime owner cannot
disagree with the package semantic owner.

Validation: `make release` passed; `make check-vj-component-tiers` passed.
The first GA attempt exposed a stale VJBlog artifact produced by a different
runtime identity. Rebuilding the ordinary API and migration artifacts with the
current `ReleaseFast` runtime made `make check-vjblog-native-artifact-startup`
pass, including compiler-free startup and graceful shutdown. A fresh
`make check-vjblog-ga` then passed all package, artifact, HTTP, lifecycle,
security, client, and Linux-container gates. No performance claim is made from
the owner fix itself.

## Fresh source comparison after owner-boundary closure (2026-10-14)

After the owner-resolution guard and a matching ReleaseFast artifact rebuild,
the ordinary source lane was compared with the equivalent Node control using
the same populated fixture and validated response contract. The new report is
`docs/plan/evidence/20261014-vjblog-source-node-equivalent-r1.json`.

All 18 VJ/Node pairs qualified response status, body, headers, and execution
path, but the run has only three pairs per concurrency and is therefore marked
`Incomplete` by the benchmark harness. It is diagnostic evidence, not a new
acceptance result. The existing ten-round CPU-accounted reports remain the
authoritative source-cold performance evidence until this workload is repeated
with the required sample count.

## Product tier reachability trace after feedback-counter fix (2026-10-14)

An ordinary source `vj run vjblog/api.vj` diagnostic with 1,000 validated
`/api/posts` responses reached the typed-slot baseline, native promotion, and
JIT publication in one checked-program owner. The trace records one
`native-baseline-published`, 26 `native-promotion`, and 26 `jit-published`
events, with zero deoptimizations. A 10,000-request `/health` run independently
reached the same native and JIT tiers and validated all 10,000 responses.
The reports are
`docs/plan/evidence/20261014-vjblog-tier-hot-trace.json` and
`docs/plan/evidence/20261014-vjblog-tier-health-trace.json`.

Neither product trace published a trace-specialized plan. This is a real
remaining gap: the tier code is reachable in focused tests, but ordinary
product evidence does not yet prove a successful trace publication or execution
for a representative route. The trace runs include diagnostic event I/O and
are not performance measurements. AOT publication remains covered by the
independent artifact path, not by these source-lane traces.

## Scalar-local trace admission did not unlock product traces (2026-10-14)

The trace planner and executor were changed to admit non-shared scalar
`LOAD_LOCAL` and `STORE_LOCAL` operations. Shared locals, reference-containing
layouts, calls, allocation, and other control boundaries remain ordinary
execution boundaries. This follows the mature-runtime rule that scalar frame
moves may stay in a compiled region while ownership-bearing values and calls
retain explicit safepoints.

The component tier gate passed after the change. A fresh ordinary source run of
`vj run vjblog/api.vj` processed 1,000 validated `/api/posts` responses and
reported 26 JIT publications, zero deoptimizations, and zero trace publications.
The diagnostic report is
`docs/plan/evidence/20261014-vjblog-tier-hot-trace-local-scalar.json`.
Therefore this change is a correctness-preserving admission expansion, not a
measured product performance improvement. The missing trace publication is not
explained by scalar local moves alone; the next investigation must inspect the
remaining call and package-boundary shape of representative route bodies.

The full `make check-vjblog-ga` gate passed after rebuilding the matching
ReleaseFast API and migration artifacts. It covered package invalidation and
cycle rejection, clean source runtime, compiler-free checked-artifact startup,
HTTP behavior, lifecycle and host effects, JWT security, client build, and the
Linux-container substitute. The earlier failed attempt was correctly rejected
because the artifact producer identity did not match the selected runtime.

## Scalar trace regions now include checked arithmetic (2026-10-14)

The remaining trace admission gap was identified in the operation-plan boundary:
scalar constants and arithmetic are intentionally represented as `Boundary` in
the aggregate operation table, so the previous trace planner rejected the very
straight-line scalar regions that mature JITs specialize.

The trace planner now admits only scalar opcodes with scalar, non-reference
inputs and results. The trace executor evaluates them through the same checked
`ComponentValueAccess` scalar reads and writes used by the ordinary loop. Local
moves retain the non-shared, non-reference restriction; calls, host effects,
allocation, reference values, and control-flow boundaries remain outside the
trace. This preserves the existing root and scheduler invariants while making
the trace tier useful for real arithmetic paths.

Validation: `make release`, `make check-vj-component-tiers`, `make check-vjblog-ga`,
and `git diff --check` passed. A fresh ordinary source run of 1,000 validated
`/api/posts` responses produced 26 JIT publications and 6 trace publications,
with zero deoptimizations. The report is
`docs/plan/evidence/20261014-vjblog-tier-hot-trace-scalar-op.json`. This proves
trace publication and execution on the product path; it is diagnostic evidence,
not a Node.js performance result.

## Scalar trace quantum-resume correction (2026-10-14)

Review found that scalar trace execution could skip the remainder of a trace
when the current scheduler quantum ended. The cursor now stops at the next
unexecuted scalar instruction and resumes there on the next scheduler turn,
matching ordinary operation and local-move trace handling.

Validation after the correction: `make release`, `make check-vj-component-tiers`,
and `git diff --check` passed. A fresh ordinary source run validated all 1,000
`/api/posts` responses, published 26 JIT and 6 trace tiers, and recorded zero
deoptimizations in
`docs/plan/evidence/20261014-vjblog-tier-hot-trace-scalar-op-fixed.json`.
The rebuilt matching ReleaseFast artifact passed compiler-free startup, and a fresh
`make check-vjblog-ga` passed all product, lifecycle, HTTP, security, client, and
Linux-container gates after the correction.

## Controlled scalar-trace comparison (2026-10-14)

A three-pair diagnostic comparison was run through the ordinary source lane with
the same `/health`, `/api/posts`, and `/api/metadata` workload on both products.
All 12 pairs were response-equivalent. The report is
`docs/plan/evidence/20261014-source-node-equivalent-scalar-trace-r3.json`.
Because it has fewer than ten qualified pairs per concurrency, it is explicitly
diagnostic and does not replace the authoritative ten-round comparison.

The medians show VJ readiness at 0.917x, 0.989x, 0.990x, and 1.031x of Node
for concurrency 1, 4, 16, and 64; throughput at 1.010x, 1.300x, 1.229x, and
1.291x; p95 latency at 0.786x, 0.527x, 0.593x, and 0.778x; and RSS at
0.894x, 0.893x, 0.894x, and 0.898x. CPU per response is not informative in
this short run because the measured VJ samples round to zero, so it remains
unknown here. These results confirm that the scalar trace path is exercised in
an equivalent product workload; they do not establish the final performance
gate.

## Ten-round source-cold comparison after scalar trace correction (2026-10-14)

The formal ten-round comparison was rerun with the Node control enabled after
the diagnostic-only run. It used ReleaseFast, ordinary `vj run vjblog/api.vj`,
the populated response-contract dataset, four concurrency levels, and 30
requests per level in each paired round. All 80 measured processes and all
validated responses passed the equivalence contract. The report is
`docs/plan/evidence/20261014-source-node-equivalent-scalar-trace-r10.json`.

The source-cold VJ/Node medians by concurrency 1, 4, 16, and 64 were:

| Metric | c=1 | c=4 | c=16 | c=64 |
| --- | ---: | ---: | ---: | ---: |
| Ready-time ratio | 0.997x | 0.926x | 1.022x | 1.006x |
| Throughput ratio | 1.040x | 1.246x | 1.240x | 1.220x |
| p95 ratio | 0.811x | 0.612x | 0.564x | 0.803x |
| RSS ratio | 0.994x | 0.993x | 0.995x | 0.996x |

The request count is sufficient for the startup, throughput, p95, and RSS
sample gates, all of which pass the initial 2x threshold. CPU per validated
response is incomplete at c=1, 4, and 64 because the short run rounds VJ
process CPU to zero; c=16 reports 1.000x. CPU therefore remains an open metric
for this workload and cannot be treated as passed. This comparison is strong
current evidence for the source-cold public-read route, but it is not full goal
completion: normal checked-artifact startup, promoted-runtime isolation, AOT,
mutation/background-work equivalence, and higher-resolution CPU acquisition
still require independent evidence.

## Ten-round high-resolution source-cold comparison (2026-10-14)

The higher-request comparison completed with ten qualified pairs at each of the
four concurrency levels and 300 requests per level. All 80 processes and all
validated responses passed the same equivalence contract. The report is
`docs/plan/evidence/20261014-source-node-equivalent-scalar-trace-cpu-r10.json`.

The median VJ/Node ratios at c=1, 4, 16, and 64 were respectively: readiness
`1.130x`, `1.008x`, `0.852x`, `0.990x`; throughput `0.750x`, `0.747x`,
`0.760x`, `0.806x`; p95 `1.317x`, `1.192x`, `1.381x`, `0.467x`; CPU per
validated response `1.063x`, `1.000x`, `1.000x`, `0.875x`; and RSS `0.987x`,
`0.983x`, `0.977x`, `0.981x`. Every metric is within the initial 2x threshold;
the c=1 and c=4 throughput and p95 summaries are marked `Unstable` by the
statistical gate despite remaining within the threshold. This is the current
strongest source-cold public-read evidence. It does not cover artifact startup,
mutation/background work, or the full route matrix.

## CPU-resolution diagnostic comparison (2026-10-14)

A separate three-round run increased the request count to 300 per concurrency
so process CPU no longer rounded to zero. It used the same ordinary source lane
and response contract; all 24 processes and their responses were equivalent.
The report is
`docs/plan/evidence/20261014-source-node-equivalent-scalar-trace-cpu-r3.json`.

This run is diagnostic because it has only three pairs per concurrency. Its CPU
medians were 1.000x, 1.333x, 1.000x, and 1.333x of Node at c=1, 4, 16, and 64.
It also exposed a sustained-load gap hidden by the 30-request run: throughput
ratios were 0.876x, 0.734x, 0.753x, and 0.800x. Startup remained within 1.031x,
and RSS remained below 0.990x. This separates the current problem: source
startup is already near Node, while longer sustained request execution still
needs a root-cause profile. The result is not promoted to acceptance evidence
until the ten-round, higher-request comparison is complete.

## Path isolation confirms the gap is above the database (2026-10-14)

A three-round c=16 diagnostic comparison isolated `GET /health`, which does no
database query, through the same ordinary source lane. Every response passed
the equivalence contract. The report is
`docs/plan/evidence/20261014-path-health-r3.json`.

The VJ/Node medians were readiness `0.853x`, throughput `0.654x`, p95 `1.685x`,
CPU `1.000x`, and RSS `0.984x`. This confirms that the sustained gap is already
present on a no-database route. The confirmed root-cause boundary is therefore
the shared HTTP request submission, checked-job dispatch, and response
settlement path; database implementation is not sufficient to explain it.
The run is diagnostic-only (three pairs), so it identifies the owner of the
next redesign rather than closing the final performance gate.

## Rejected reference-result native admission experiment (2026-10-14)

The runtime was experimentally changed to admit nonallocating operation plans
whose results contain managed references. The existing collector root
enumeration was not sufficient for all native publication cases: the complete
GA run returned HTTP 500 for the authenticated session route. The experiment
was reverted immediately. The failure is retained as a correctness boundary,
not a performance result.

The maintained rule remains: native execution may use only nonallocating plans
with non-reference results; reference-bearing plans return through the managed
frame until a separate design supplies an authenticated write-barrier and root
publication contract. After the revert, `make release` and the real JWT
security integration passed. No benchmark improvement is attributed to the
rejected experiment.

## Authenticated handler environment preparation (2026-10-14)

The request profile showed that the HTTP coordinator submitted the same
long-lived handler closure for every request, while `install_captures_impl`
repeated closure lookup, capture-plan validation, frame-shape validation, and
immutable snapshot publication. This was a confirmed shared request-boundary
cost, not a database-only hypothesis.

The scheduler now prepares a closure environment once when a `CallablePlan` is
admitted. Non-shared captures are frozen into an immutable prepared snapshot;
shared captures retain their canonical cell identity. Each request still
publishes the snapshot into its private frame and binds the original shared
cells, so mutable capture semantics and collector ownership are unchanged.
The ordinary unprepared path remains available for dynamically submitted
callables.

The change compiled with `make release`, passed the component-tier and product
owner checks, and passed the complete `vjblog GA gate` including ordinary
source execution, compiler-free checked-artifact startup, HTTP, lifecycle,
workers, host effects, JWT security, and the Linux container substitute. A new
performance conclusion was deferred until the formal equivalent workload
completed with this generation's binary and artifact identities; that result
is recorded below.

## Prepared handler closure comparison (2026-10-14)

The prepared environment change was measured through the ordinary source-cold
VJ and Node equivalent workload after the full GA correctness gate passed. Ten
qualified pairs were collected at each concurrency with 300 validated
requests, and every response passed the existing status, body, header, and
execution-path contract. Evidence:
`docs/plan/evidence/20261014-source-node-equivalent-prepared-closure-r10.json`.

The median VJ/Node ratios at c=1, 4, 16, and 64 were respectively: readiness
`1.004x`, `0.982x`, `0.994x`, `1.004x`; throughput `0.894x`, `0.730x`,
`0.744x`, `0.765x`; p95 `1.079x`, `1.182x`, `1.441x`, `0.454x`; CPU per
validated response `0.750x`, `1.000x`, `1.000x`, `1.000x`; and RSS `0.989x`,
`0.984x`, `0.976x`, `0.982x`. The change preserves the 2x acceptance bounds,
but does not materially close the sustained-throughput gap relative to the
previous source-cold evidence. The capture-install path is therefore not the
dominant bottleneck; it remains as a correctness-preserving reduced-cost
mechanism while dispatch/continuation execution remains the next root-cause
owner.

## Body-owner admission hardening (2026-10-14)

Deferred function and lambda lowering now requires the same body-complete owner
certificate used by package publication. A lowering context alone is not enough:
interface-only packages, partial semantic owners, and incomplete transfer tables
are rejected before executable CFG creation or materialized-body publication.
Artifact-wide materialization and per-body publication use the same guard, so a
caller cannot bypass package admission by invoking a lower-level API directly.
ReleaseFast build, component product-owner validation, checked-package
invalidation, package-cycle rejection, and whitespace checks passed after this
change.

## Rejected async native-prefix experiment (2026-10-14)

A trial widened native admission to asynchronous bodies and allocation/reference
boundaries, relying on the native cursor handoff to resume at the current
instruction. The ordinary VJBlog GA path rejected this design: authenticated
`POST /api/posts` returned HTTP 500. The change was reverted immediately. The
result proves that the current cursor is not yet a sufficient async checkpoint
for all managed value and host-effect transitions. No performance improvement
is claimed. The next design must authenticate frame state, roots, pending
producer state, and value publication together before allowing an async native
prefix.

## Request-dispatch root-cause sample (2026-10-14)

A one-round diagnostic acquisition used the ordinary VJBlog API path with 300
validated requests and one concurrent client. It is diagnostic evidence only,
not a parity result: checked dispatch consumed 38.93 ms CPU and 365,271 checked
instructions; 1,014 async activations were fused and no scheduler child was
created. Native execution covered 1,051 runs and 3,926 instructions, while the
per-request lambda owner (function 286) accounted for 40.06 ms across 304
segments. Native admission rejected six async bodies, five call-site/capture
cases, and 22 reference-bearing operation cases. This confirms that the
remaining runtime cost is concentrated in the async checked state machine and
its managed value boundaries, rather than route compilation or database I/O.
The next implementation must add an authenticated resumable state-machine
checkpoint before any native async promotion; broadening admission without
that checkpoint already failed the GA write path and remains disallowed.

## Validated managed-kernel boundary (2026-10-14)

The checked interpreter now admits the immutable program, function plan, body,
operation identity, frame layout, and reference owner once per activation, then
uses a trusted nonallocating kernel entry for ordinary operation execution.
Per-instruction thread, owner, function-table, and pointer checks are no longer
repeated. Allocation, host, call, and reference-producing operations remain on
the checked boundary.

On the same 300-request diagnostic acquisition, dispatch CPU fell from 38.93 ms
to 33.22 ms and fused-call CPU remained 0.53 ms. This is a single-round
measurement and is not a final Node parity claim. The complete VJBlog GA gate,
including authenticated mutation requests, JWT security, artifact startup,
package invalidation, and client checks, passed after the change.

## Managed-kernel ten-round validation (2026-10-14)

After the trusted managed-kernel change, ten ordinary VJBlog/Node-equivalent
rounds were run with 300 validated requests and one concurrent client. All
responses passed body, status, header, and equivalence validation. Median
results were: VJ ready 65.44 ms vs Node 59.89 ms (1.07x), throughput 6,283.68
vs 7,167.73 requests/s (0.88x), p95 0.2272 vs 0.2128 ms (1.10x), and CPU
0.1333 vs 0.1333 ms per validated response (1.00x). This workload is within the
initial 2x/0.5x threshold, but it does not close the remaining async-state
machine gap or establish acceptance across the full required workload matrix.
Evidence: `docs/plan/evidence/20261014-managed-kernel-10round/result.json`.

## Trusted aggregate kernel boundary (2026-10-14)

The trusted managed-kernel boundary now reaches the aggregate executor. It
runs only after activation admission has authenticated the operation and frame,
and skips the executor's repeated owner checks and per-operation busy guard.
Allocation and collecting kernels remain outside this path. A post-change
300-request diagnostic sample measured 32.64 ms dispatch CPU; the complete GA
suite passed. The earlier ten-round result remains the stable comparison for
the previous kernel change; this latest sample is not yet a new multi-round
parity result.

## Cached body-owner certificate (2026-10-14)

The body-complete owner check is now a one-time certificate per immutable
source generation. The first check still verifies the lowering context,
function-instance table, lambda map, and sealed typed-body owners; subsequent
deferred lowering requests read the cached result instead of scanning every
function again. This removes repeated admission work without weakening the
owner boundary. Executable package publication remains the authoritative
transaction, and the cache is not used as a substitute for package identity or
body validation.

Release build, component product-owner validation, checked-package
invalidation, package-cycle rejection, and the full VJBlog GA gate passed after
the change. No new parity result is claimed until a fresh multi-round workload
acquisition is recorded.

## Body-owner certificate ten-round acquisition (2026-10-14)

The ordinary source-compiled VJBlog lane was rerun after the certificate
change with 10 paired rounds, 300 validated requests per round, and one client.
All pairs passed response and execution-path qualification. Medians were:
ready 60.58 ms versus Node 59.61 ms (1.01x), throughput 6,330.40 versus
7,053.80 requests/s (0.88x), p95 0.2236 versus 0.2113 ms (1.07x), CPU 0.10
versus 0.1333 ms per validated response (0.90x), and RSS 76.96 versus 78.05 MB
(0.99x). This is evidence for the current generation, not proof that the
entire workload matrix or final goal is complete.

Evidence: `docs/plan/evidence/20261014-body-owner-certificate-10round/result.json`.

## Admitted scalar access ten-round acquisition (2026-10-14)

After routing the checked interpreter's scalar reads and writes through the
authenticated frame layout, the same ordinary source-compiled workload was
run for 10 paired rounds with 300 validated requests and one client. Medians:
ready 58.48 ms versus Node 59.25 ms (0.99x), throughput 6,384.02 versus
7,227.47 requests/s (0.88x), p95 0.2248 versus 0.2152 ms (1.07x), CPU 0.10
versus 0.1167 ms per validated response (1.00x), and RSS 76.95 versus 78.02 MB
(0.99x). The change preserves the initial per-metric threshold on this lane;
the remaining confirmed cost is still the checked async state machine.

Evidence: `docs/plan/evidence/20261014-admitted-scalar-10round/result.json`.

## Async native admission boundary (2026-10-14)

Native admission no longer rejects an async result contract solely because the
target is asynchronous. Admission remains deliberately strict: every admitted
operation must be nonallocating and reference-free, async and indirect calls
remain managed boundaries, and a suspension returns through the scheduler's
cursor checkpoint. Bodies that require allocation, managed references, or an
unsupported continuation boundary stay on the managed state machine. This is a
resumable boundary design, not the earlier unsafe native-prefix experiment.

The ordinary VJBlog diagnostic run and full GA gate passed. The sample had 1,014
fused async entries and 28 async native eligibility rejects, all from the
existing managed-reference capability boundary, so it contained no promotable
async body. The ten-round ordinary source-compiled lane measured ready 62.63 ms
versus Node 59.12 ms (1.04x), throughput 6,735.85 versus 7,575.02 requests/s
(0.88x), p95 0.2119 versus 0.1974 ms (1.09x), CPU 0.10 versus 0.1333 ms per
validated response (0.75x), and RSS 77.10 versus 78.03 MB (0.99x). These
results do not claim a root-cause fix; they show that the strict admission
change preserves correctness without changing the current workload's main
throughput gap.

Evidence: `docs/plan/evidence/20261014-async-checkpoint-10round/result.json`.

## Dispatch stack confirmation on the database-free route (2026-10-14)

A long diagnostic acquisition sampled the ordinary VJ source lane while
serving 100,000 `GET /health` requests with one client. The route performs no
database query. The dominant stack was
`ComponentJobPump::pump -> ComponentJobScheduler::advance_impl ->
ComponentJobFrames::advance -> ComponentJobStorage::with_words`, followed by
generic aggregate/value execution. This is the first stack-level confirmation
of the shared owner: each request still enters the generic checked activation
and materializes values through the general aggregate dispatcher. Database
I/O, compiler startup, and HTTP transport are not sufficient explanations for
the sustained gap.

The rejected effect-handler allocation experiment did not change this stack or
throughput, so it was reverted. The next redesign target is an admitted
request execution plan that specializes the handler's immutable CFG and value
layout into a direct activation kernel, while retaining the checked frame only
at allocation, host-effect, reference-publication, and suspension boundaries.
That boundary must preserve root liveness, cancellation, and exact response
semantics before any performance claim is made.

Evidence: `docs/plan/evidence/20261014-dispatch-sample-health/`.

## Async admission rejection ownership profile (2026-10-14)

A fresh diagnostic source-lane profile recorded the native promotion decisions
for 300 requests. The handler roots (functions 286, 287, 292, 293, and 468)
are rejected at the asynchronous direct-call boundary (reason 11). A further
28 rejection records are reference-bearing operation results (reason 14) in
async helper bodies. The remaining performance work is therefore two linked
compiler/runtime contracts: compile CFG segments between authenticated await
points, and carry the segment's managed references in an explicit continuation
root set. Removing either rejection would only move the current correctness
failure into the next boundary.

Evidence: `docs/plan/evidence/20261014-async-admission-rejects/`.

## Async fusion boundary experiment rejected (2026-10-14)

A narrow admission change allowed a native direct-call candidate only when an
async site was marked as a continuation-fusion candidate. The full local GA
gate passed before measurement, but the diagnostic cost profile showed that no
async direct call was admitted: the same five root sites remained reason-11
rejects and the same 28 helper bodies remained reason-14 rejects. The native
runs observed were existing synchronous paths. The one-round result measured
5,028.40 VJ requests/s versus 5,878.59 Node requests/s (0.855x), so the
change had no demonstrated effect and was reverted.

Evidence: `docs/plan/evidence/20261014-async-fusion-narrow-rejected/`.

## Admitted aggregate projection experiment rejected (2026-10-14)

Fixed-shape admitted kernels for `RecordRead` and `ArrayLength` were tested
after the full product correctness gate. The ten-round ordinary source lane
remained equivalent, but throughput was 6,264.96 requests/s versus Node
7,250.38 (0.871x), and p95 was 1.094x Node. The maintained comparison was
0.876x throughput and 1.087x p95, so the local dispatcher shortcut was not a
stable improvement and was reverted.

Evidence: `docs/plan/evidence/20261014-admitted-projection-10round-rejected/`.

## Admitted tagged-value kernel rejected by correctness gate (2026-10-14)

The dispatch sample also showed `compute -> tagged` as a recurring stack. A
direct admitted kernel for Variant and Optional tag, test, projection, unwrap,
and copy operations was implemented as an experiment. The clean-machine GA
gate caught a real shape-contract violation during onboarding:
`admitted_optional_unwrap_differs_from_its_checked_result_shape`. The shortcut
was removed. The next implementation must publish a projection descriptor from
the admission phase and consume that descriptor at runtime; reconstructing
shape equivalence inside the executor is not an acceptable owner boundary.

Evidence: `docs/plan/evidence/20261014-admitted-tagged-kernel-rejected/`.

## Admitted OptionalHas kernel experiment rejected (2026-10-14)

A direct admitted `OptionalHas` kernel passed the complete VJBlog correctness
 gate. Ten paired ordinary source-lane rounds measured 6,337.95 VJ requests/s
versus 7,216.36 Node requests/s (0.882x), p95 1.087x, CPU 1.00x, and RSS
0.887x. The maintained comparison is 0.876x throughput and 1.087x p95; this
small difference is within run variation, so the kernel was reverted. The
remaining work is the admission-owned CFG execution descriptor, not another
per-kind dispatcher branch.

Evidence: `docs/plan/evidence/20261014-admitted-optional-has-rejected/`.

## Predecoded trace entry experiment rejected (2026-10-14)

A trace-plan entry descriptor was tested to remove repeated opcode-classification
work from the published trace loop. Release and the complete VJBlog GA gate
passed, but ten paired ordinary source-lane rounds measured 6,197.30 VJ
requests/s versus 7,248.37 Node requests/s (0.858x), p95 1.092x, CPU 1.00x,
and RSS 0.886x. The change was reverted. The stack evidence therefore still
points outside trace opcode dispatch, at the generic checked activation and
aggregate boundary.

Evidence: `docs/plan/evidence/20261014-trace-entry-decode-rejected/`.

## Fixed-stack tagged operand experiment rejected (2026-10-14)

The admitted Variant/Optional path was changed to collect operand spans in a
fixed stack array while retaining the existing `tagged()` validation and
projection owner. Both ten-round ordinary source-lane acquisitions passed
response equivalence and the full GA gate. Acquisition A measured 0.896x
throughput and 1.072x p95 versus Node; acquisition B measured 0.875x throughput
and 1.100x p95. The opposing results show run variation, not a stable gain, so
the change was reverted.

Evidence: `docs/plan/evidence/20261014-tagged-stack-fixed-rejected/`.

## Async trace segment admission experiment rejected (2026-10-14)

The trace-plan admission rejection for asynchronous bodies was removed for one
experiment. It preserved the safe-region proof: only a contiguous
nonallocating, non-reference-producing basic-block segment could be published;
calls, host effects, and suspend/terminator boundaries remained on the checked
scheduler path. Release and the complete VJBlog GA gate passed, and a
one-round diagnostic published 10 trace plans, confirming that the change
reached the intended tier.

The ten-round ordinary source-lane acquisition passed response equivalence but
measured median throughput at `0.8645x` Node (95% bootstrap interval
`0.8432x..0.8821x`) versus the maintained `0.876x` comparison. Median p95 was
`1.1008x` Node. The change was reverted because the result was not a stable
improvement. The evidence points away from async trace admission as the next
root-cause owner; work returns to the admitted activation and aggregate
boundary, including continuation root/liveness contracts.

Evidence: `docs/plan/evidence/20261014-async-trace-segment-rejected/`.

## Native admitted helper boundary (2026-10-14)

Native activation helpers now use the authenticated `execute_admitted` kernel
for nonallocating operations whose results contain no managed references.
Reference-producing operations retain the defensive executor. Release and the
complete VJBlog GA gate passed. The ten-round ordinary source-lane result was
`0.8769x` throughput and `1.0728x` p95 versus Node, statistically neutral to
the maintained `0.876x` throughput baseline; no performance credit is assigned.

This closes a repeated admission check at the correct owner boundary but does
not explain the sustained gap. The dispatch sample assigns materially more
stack weight to `ComponentJobFrames::advance`, `ComponentHostExecutor` and
SQLite continuation handling. The next investigation therefore targets
activation and host-effect continuation design rather than another aggregate
or trace shortcut.

Evidence: `docs/plan/evidence/20261014-native-admitted-helper-neutral/`.

## `/api/posts` diagnostic and owner-boundary decision (2026-10-14)

A one-round traced acquisition was archived for the ordinary VJ Blog `/api/posts` source lane. It measured VJ readiness at 62.657 ms, throughput 4,467.76 requests/s, p95 0.2911 ms, and 0.1333 ms CPU per validated response; the paired Node lane measured 72.198 ms, 5,364.05 requests/s, p95 0.2465 ms, and 0.1667 ms CPU. This acquisition is diagnostic only because tracing was enabled and the sample contained one round.

The trace recorded 26 native promotions, 29 compiled functions, and 6 trace publications. Startup package publication completed before the scheduler drive; the traced path then performed repeated scheduler advances through the request load. The `/api/posts` product route performs two or more `await db.query(...)` operations and therefore crosses the Task publication and scheduler continuation boundary for read-only SQLite work. The runtime already has an admitted `queryDatabaseSync` contract that performs a read-only query without a Task or pending record, but the route does not use it.

Decision: do not add another dispatcher shortcut or change the global read policy. The next design change must be an admission-owned synchronous read contract with explicit read-only proof and owner-thread/connection preconditions, then a real product-route migration and equivalence gate. The asynchronous `db.query` contract remains required for writes, contention, cancellation, and operations that cannot prove the synchronous preconditions.

Evidence: `docs/plan/evidence/20261014-vjblog-posts-diagnostic/`.

## Immediate read Task publication experiment rejected (2026-10-14)

The database service was changed experimentally so an inline read could publish a completed Task directly, bypassing `ComponentServiceTask`, the pending map, and the normal `adopt_after` path. Worker fallback remained for pool exhaustion, writer SQL, and transient `SQLITE_BUSY`/`LOCKED` conditions. Release and the complete VJ Blog GA gate passed, but ten interleaved ordinary source-lane `/api/posts` pairs measured `0.852x` Node throughput, `1.042x` p95, `1.250x` CPU per validated response, and `0.887x` RSS. The maintained throughput comparison is `0.876x`; the implementation was reverted. The result rejects this local publication shortcut and points back to the larger async managed-call/continuation boundary.

Evidence: `docs/plan/evidence/20261014-inline-query-r10-paired/`.

## Async direct admission into fused continuation rejected (2026-10-14)

The native whole-function proof was temporarily changed to admit asynchronous
`CALL_DIRECT` sites, relying on the existing authenticated callback to publish
the fused continuation and return an activation. Release and the complete
VJBlog GA gate passed, and a traced source diagnostic showed that the intended
boundary was reached: the runtime recorded 858 asynchronous native direct
calls and 1,208 fused continuation entries/completions with zero scheduler
child publications in the sampled runtime process. The remaining 20 native
eligibility rejects were reference-bearing operation cases (reason 14), not
the former asynchronous call rejection.

The real ten-round ordinary `/api/posts` source-lane acquisition passed
response equivalence but measured median throughput `0.786x` Node, p95
`1.080x`, CPU `0.900x`, and RSS `0.888x`; readiness was `0.981x`. Throughput
was below the maintained `0.876x` comparison, so the change was reverted. The
result confirms that broadening async admission does not remove the dominant
continuation/activation cost and receives no performance credit.

Evidence: `docs/plan/evidence/20261014-async-direct-admission-trace/` and
`docs/plan/evidence/20261014-async-direct-admission-r10/`.

## Reference-bearing native kernel admission rejected (2026-10-14)

The admission proof was temporarily widened for nonallocating operation plans
whose results contain managed references. The active native frame is already
enumerated as a collector root, and the native kernel can publish through the
same typed access owner. Release and the VJBlog GA gate passed. A cost-profiled
source acquisition confirmed that the change reached the intended work: the
runtime fell from approximately 466,204 to 411,213 checked instructions and
rose from 12,584 to 60,498 native instructions.

The real ten-round ordinary `/api/posts` acquisition nevertheless measured
median throughput `0.799x` Node, p95 `1.092x`, CPU `1.000x`, RSS `0.888x`, and
readiness `0.971x`, below the maintained `0.876x` throughput comparison. The
change was reverted. This rejects broad reference admission as a performance
fix and identifies the reference-bearing native value access/publication path
as a higher-cost implementation boundary than the checked path.

Evidence: `docs/plan/evidence/20261014-reference-native-admission-trace/` and
`docs/plan/evidence/20261014-reference-native-admission-r10/`.

## Reference aggregate-copy admission rejected (2026-10-14)

The reference experiment was narrowed to nonallocating `RecordCopy` and
`ArrayCopy` operations, preserving managed admission for strings, host calls,
and all allocating operations. The complete VJBlog GA gate passed and all ten
paired ordinary `/api/posts` rounds passed response equivalence. Median
throughput was `0.778x` Node and p95 was `1.139x`, below the maintained
`0.876x` throughput comparison, so the change was reverted.

This excludes even allocation-free aggregate copy as a viable shortcut through
the current native reference value-access path. The next redesign must reduce
the per-operation reference publication/access protocol itself, rather than
broaden native admission by operation kind.

Evidence: `docs/plan/evidence/20261014-reference-copy-admission-r10/`.

## Record-read native admission rejected (2026-10-14)

The native proof was temporarily widened only for nonallocating `RecordRead`
operations with managed-reference results. This operation already has a direct
typed copy emitter, so the experiment tested a mature-runtime-style specialized
load without opening the generic reference kernel. The full VJBlog GA gate
passed and all paired requests were equivalent.

The ten-round ordinary `/api/posts` acquisition measured median readiness
`0.977x` Node, throughput `0.813x`, p95 `1.135x`, CPU `1.000x`, and RSS
`0.887x`. Throughput remained below the maintained `0.876x` comparison, so the
change was reverted. The result rejects a single opcode admission as the root
fix; the remaining cost is distributed across the continuation and checked
dispatch model.

Evidence: `docs/plan/evidence/20261014-record-read-admission-r10/`.

## Current-tree revalidation after package-owner boundary closure

The maintained tree was revalidated after the package admission, deferred
body, and body-owner boundary changes. `make check-vj-component-tiers` passed
the typed product-session, initialization, interleaved-root, terminal-failure,
and retained-managed-result checks. `make check-vjblog-ga` then passed the
ReleaseFast build, package invalidation and cycle checks, clean-machine source
startup, independent checked-artifact startup, schema and worker lifecycle,
host effects, real HTTP API, JWT security, client builds, and the Linux client
substitute. This is current correctness evidence; it adds no new Node.js
performance claim.

## Full D14K public-read source matrix (2026-10-13)

A deterministic D14K/v1 dataset was regenerated from the retained VJ Blog
SQLite template. Its manifest matched the pinned schema, model, oracle, and
14,500-post counts. The ordinary source command `vj run vjblog/api.vj` was
compared with the equivalent Node Express server over all 31 public-read
oracle cases, 100 repetitions per case, concurrency 16, and ten alternating
rounds. The old/new VJ controls were the same current ReleaseFast product
binary; they are retained as acquisition controls, not as a before/after
claim. All 30 acquisitions passed response status, JSON body, required
headers, database immutability, process-group cleanup, and input-identity
checks, covering 93,000 validated responses.

The current VJ median versus Node median was: first valid health readiness
`0.980x` (67.168 ms vs 68.508 ms), throughput `0.960x` (122.825 vs 128.004
responses/s), p95 latency `1.087x` (245.386 ms vs 225.823 ms), CPU per
validated response `1.040x` (8.035 ms vs 7.724 ms), and peak RSS `0.990x`
(100,164 KiB vs 101,147 KiB). Every metric is inside the initial two-times
threshold for this complete public-read workload. This is source-lane read
coverage, not full product acceptance: authenticated writes, background
lifecycle work, the checked-artifact lane, and the Node worker control remain
separate required acquisitions.

Evidence: `docs/plan/evidence/20261013-vjblog-d14k-source-r10/`.

## Full D14K public-read checked-artifact matrix (2026-10-13)

The current ReleaseFast binary rebuilt `vjblog/api.vjp` with the matching
producer identity. The same 31-case D14K/v1 public-read workload was then run
through ordinary `vj run vjblog/api.vjp` and the equivalent Node Express
server, with 100 repetitions per case, concurrency 16, and ten alternating
rounds. The initial failed acquisition was retained separately because its
process-metrics helper had been removed before input hashing; it is not scored.
The replacement acquisition completed 30/30 controls successfully and
validated 93,000 responses with unchanged input identities, database bytes,
required headers, and process groups.

Artifact VJ versus Node medians were: first valid health readiness `0.397x`
(27.155 ms vs 68.376 ms), throughput `0.959x` (122.465 vs 127.698
responses/s), p95 latency `1.086x` (246.359 ms vs 226.853 ms), CPU per
validated response `1.040x` (8.052 ms vs 7.742 ms), and peak RSS `0.567x`
(54.6 MiB vs 96.4 MiB). Every metric is within the initial two-times
threshold for the complete public-read workload. This validates the checked
artifact read lane independently from the source lane; authenticated writes,
background lifecycle work, and the Node worker control remain open.

Evidence: `docs/plan/evidence/20261013-vjblog-d14k-artifact-r10c/`.


## Mixed lifecycle admission root cause and correction (2026-10-13)

The first mixed D14K acquisition exposed a real product correctness failure: concurrent VJ post mutations returned 500 after their SQLite commits, while the rows were present on disk. The owning boundary was the component database service's `InlineReadQueries` policy. A read-only `pagePayload` query could execute on an immediately available read lease while another request's writer transaction was still completing, so the follow-up read overtook the transaction's visibility boundary. This violated the ordinary request contract even though the write itself persisted.

The product binding now routes database operations through the serialized worker owner (`WorkerOnly`). This preserves the existing typed Database/Transaction admission and removes the unsafe inline bypass; no benchmark assertion was weakened. Focused mixed acquisitions passed with four concurrent writers and with four writers plus twelve readers, including lifecycle persistence and response equivalence. A long ten-round acquisition reached eight rounds with all VJ source controls passing; the retained run stopped on an unrelated Node worker control failure (one update returned 500 after 366 completed lifecycles), so it is not scored as a parity result and remains evidence for rerun.

Evidence: `docs/plan/evidence/20261013-vjblog-d14k-mixed-w4-r12-r10/` (pre-fix failure), `/tmp/vjblog-mixed-focus4-worker` and `/tmp/vjblog-mixed-focus-full` (focused post-fix controls), and `docs/plan/evidence/20261013-vjblog-d14k-mixed-w4-r12-r10-fixed/` (invalidated long acquisition with the failed Node control retained).


## Full D14K mixed lifecycle source matrix (2026-10-13)

After the database owner correction, the complete `D14K-post-lifecycle/v1`
workload passed ten alternating rounds for VJ source/artifact execution, Node
Express synchronous execution, and the Node worker control. Each round used
four concurrent authenticated writers, twelve readers, 100 lifecycle cycles
per writer, and 100 repetitions of all 31 read cases. Every control validated
14,000 responses, lifecycle persistence before and after shutdown, required
headers, input identity, and process-group retirement; 420,000 responses were
validated across the 30 controls.

Median VJ versus Node sync was readiness `0.850x`, throughput `1.165x`, all
request p95 `0.959x`, CPU per response `1.237x`, and peak RSS `0.935x`. Median
VJ versus Node workers was readiness `0.669x`, throughput `0.967x`, all request
p95 `0.928x`, CPU per response `1.144x`, and peak RSS `0.654x`. These results
meet the initial two-times threshold for this mixed workload. The Node worker
control was corrected to serialize SQLite writer jobs while retaining parallel
read workers; concurrent rollback-journal writers had previously produced
transient `SQLITE_BUSY` failures and invalidated the comparison.

Evidence: `docs/plan/evidence/20261013-vjblog-d14k-mixed-w4-r12-r10-final2/`.


## Final D14K mixed lifecycle matrix after writer-barrier review (2026-10-13)

The Node worker control was reviewed for starvation after the first serialized
writer fix. A writer-pending barrier now gives queued writer jobs priority when
no writer is active; readers remain parallel while a writer runs. Node worker
pool tests passed, and the final ten-round acquisition completed all 30
controls with unchanged inputs and no failed lifecycle.

The workload used four authenticated writers, twelve readers, 100 cycles per
writer, and 100 repetitions of all 31 read cases. Each control validated
14,000 responses; 420,000 responses were validated overall. VJ median versus
Node sync was readiness `0.894x`, throughput `1.197x`, p95 `0.955x`, CPU per
response `1.230x`, and RSS `0.936x`. VJ median versus Node workers was
readiness `0.768x`, throughput `1.067x`, p95 `0.884x`, CPU `1.127x`, and RSS
`0.658x`. Every metric is within the initial two-times threshold for this
workload.

Evidence: `docs/plan/evidence/20261013-vjblog-d14k-mixed-w4-r12-r10-final3/`.
The earlier `final` and `final2` directories remain retained as invalidated
acquisitions and are not used for the reported metrics.

## Authoritative mixed lifecycle matrix after evidence-boundary repair (2026-10-13)

The final source-lane acquisition was repeated after the strict Node writer barrier and after excluding generated Python bytecode from benchmark input identities. VJ's database service remains `WorkerOnly`, so reads cannot overtake pending writer transactions. The Node worker control permits one writer at a time, parallel readers when no writer is pending, and writer priority when one is pending.

Ten alternating rounds completed 30/30 controls and validated 420,000 responses. Independent replay passed all ten rounds and selected metric floors. Median VJ versus Node sync was readiness `0.939x`, throughput `1.175x`, p95 `0.959x`, CPU per response `1.250x`, and RSS `0.943x`. VJ versus Node workers was readiness `0.862x`, throughput `1.121x`, p95 `0.838x`, CPU `1.125x`, and RSS `0.662x`.

This is the authoritative mixed-workload result and supersedes the earlier `final2` and `final3` score sections. It closes the mixed writer visibility defect and the benchmark replay defect. The broader VJ goal remains open: full source and artifact coverage, cold startup analysis, additional workloads, and complete language/release acceptance are still required.

Evidence: `docs/plan/evidence/20261013-vjblog-d14k-mixed-w4-r12-r10-authoritative2/`.

## Synchronous public-route query migration rejected (2026-10-15)

The existing `std.db.querySync` contract was applied experimentally to the public `/api/posts` list route to remove its async database Task/continuation boundary. The complete VJ Blog GA gate passed before measurement, but the ordinary D14K public-read acquisition failed under concurrency 16: three requests returned HTTP 500 with `internal_error`. The synchronous contract requires an immediately available owner-thread database lease; the shared HTTP route has no dedicated read connection and cannot block or await for one. Replacing the async contract therefore violates the route's concurrency semantics. The route was restored to `db.query`, and the failed acquisition is retained as evidence rather than scored.

This closes the wrong migration path. The next design must move the lease and continuation boundary together: either an authenticated scheduler-owned read lease with explicit backpressure, or a resumable continuation that retains the lease without rebuilding the generic activation. No performance credit is assigned.

Evidence: `docs/plan/evidence/20261015-public-read-query-sync-r10/`.

## Authenticated await continuation descriptor (2026-10-15)

The await owner now authenticates the suspension site once, before publishing
the ready-queue notification. The retained descriptor carries the task value,
resume block and instruction, destination value, result scalar kind, and
canonical result type. Dequeued completion consumes that descriptor instead
of rediscovering the function body terminator and resume operation through the
generic program tables. The pre-issue ready probe still returns `Pending`, so
only an issued suspension can complete inline. Void results are represented
without a destination value.

ReleaseFast compilation, the typed component-tier gate, and the complete VJ
Blog GA gate passed after the change. No performance credit is assigned yet;
the next measurement must use an equivalent ordinary workload and compare a
fresh binary identity against the current source lane.

## Authenticated frame borrow on the execution hot path (2026-10-15)

The dispatch sample showed `ComponentJobFrames::advance` validating a frame
handle and then making `ComponentJobStorage::with_words` repeat the same owner
and generation lookup. The storage owner now exposes `with_words_admitted` for
synchronous internal callers that have already completed frame validation. It
keeps the owner-thread check and borrow lifetime, and still forbids retaining
the span or suspending; it only removes the duplicate handle lookup. The
method is currently used by the main checked execution loop and is not a
product or benchmark-only path.

ReleaseFast, the typed component-tier gate, the complete VJ Blog GA gate, and
`git diff --check` passed. This is an attributed structural optimization, not
a scored performance result; a fresh equivalent workload is still required
to measure its effect.

## Frame ownership validation correction (2026-10-15)

Review of the admitted borrow path found that frame validation checked the
storage handle but did not compare its storage owner with the frame record's
storage pointer. A valid handle from another job could therefore pass the slot
check and be used with the current frame's layout. Validation now requires the
record and handle to name the same storage owner. `with_words_admitted` is
private to the storage owner and its frame-owner friend, so callers cannot
invoke the unchecked borrow primitive directly.

ReleaseFast, the typed component-tier gate, and the complete VJ Blog GA gate
passed after the correction. This is a correctness prerequisite for the hot
path optimization; no performance credit is assigned until a fresh equivalent
measurement passes.

## Frame-borrow measurement control (2026-10-16)

A fresh ordinary D14K source-read acquisition completed 1 round with 30
repetitions of all 31 cases at concurrency 16. All three controls passed and
validated 2,790 responses. The two VJ controls intentionally used the same
current binary, so their difference is harness noise rather than an old/new
comparison. The current binary completed the workload successfully, but this
one-round run is not a performance score and provides no causal parity claim.

Evidence: `docs/plan/evidence/20261016-frame-borrow-d14k-r1/`.

## Fresh three-round source-read measurement (2026-10-16)

After the frame ownership correction, the ordinary D14K source-read lane was
rerun for three rounds at concurrency 16 with 100 repetitions of all 31
cases. The run passed all 12 controls and validated 37,200 responses. The
current VJ median versus Node sync was readiness `0.892x`, throughput `1.826x`,
p95 `0.676x`, CPU per response `1.135x`, and RSS `1.012x`. Versus Node workers
it was readiness `0.759x`, throughput `0.979x`, p95 `0.973x`, CPU `1.047x`, and
RSS `0.717x`.

The two VJ controls used the same current binary, so this is a current-generation
scoped result, not an old/new causal comparison. It qualifies only this
public-read source lane; source-cold startup, artifact startup, writes,
cancellation, AOT, all five tiers, and complete language acceptance remain
open.

Evidence: `docs/plan/evidence/20261016-frame-borrow-d14k-r3b/`.

## Fresh three-round checked-artifact measurement (2026-10-16)

The benchmark lane classifier now recognizes extensionless `VJCP` checked
artifacts such as `vjblog/.vjbuild/api`; the previous suffix-only classifier
could label that ordinary artifact path as source. Its regression tests pass.
The corrected three-round artifact acquisition passed all six controls and
validated 18,600 responses. VJ artifact versus Node sync was readiness
`0.399x`, throughput `1.842x`, p95 `0.667x`, CPU per response `1.125x`, and
RSS `0.653x`.

The VJ controls used the same current binary, so this is a current-generation
scoped artifact result, not an old/new causal comparison. It qualifies only
the checked-artifact public-read lane; source-cold startup, writes,
cancellation, AOT, all five tiers, and complete language acceptance remain
open.

Evidence: `docs/plan/evidence/20261016-artifact-d14k-r3b/`.

## Fresh three-round source-cold measurement (2026-10-16)

The ordinary `vj run vjblog/api.vj` source lane was measured with adjacent
artifacts disabled, the run cache disabled, and a new isolated runtime for each
round. Three alternating VJ/Node pairs were completed at concurrency 1 and 16;
all 12 controls passed response status, headers, bodies, and execution-path
qualification. The run validated 37,200 responses. Because this is a
three-round diagnostic acquisition, it is not a release gate and its confidence
interval is intentionally not used as a stable parity claim.

At concurrency 1, VJ versus Node sync medians were readiness `0.911x`,
throughput `0.984x`, p95 `0.938x`, and RSS `0.892x`. At concurrency 16, the
ratios were readiness `0.883x`, throughput `1.458x`, p95 `0.567x`, and RSS
`0.896x`. CPU per response is not yet measurable at this request count because
the platform CPU sample is quantized to sub-millisecond values. A separate
startup trace shows the current source path reaches the listener after roughly
82 ms; the largest named startup regions are package dependency admission
(`20.047 ms`), checked-program lowering (`10.367 ms`), package discovery
(`9.871 ms`), and execution-instance collection (`5.989 ms`). The historical
trace from this acquisition also contained two count-valued records incorrectly
labelled as duration metrics; they are retained as diagnostic evidence and are
not interpreted as time. The instrumentation was corrected and rerun separately
below.

This confirms that the previously observed 2--3x startup gap is not present in
the current source lane for this workload. It does not close the full goal:
the sample gate needs ten qualified pairs, CPU needs a higher-resolution
measurement, and writes, cancellation, all five tiers, artifact/source
identity coverage, and complete language acceptance remain open.

Evidence: `docs/plan/evidence/20261016-vjblog-source-cold-r3c/` and
`docs/plan/evidence/20261016-vjblog-source-cold-trace-r1b/`.

## Startup trace metric boundary correction (2026-10-16)

The startup profiler was emitting execution-instance counts through the
duration callback, which made values such as `255` and `2016` appear as
milliseconds. Counts now use the existing startup metric callback and elapsed
time remains reserved for measured phase durations. The compatibility
constructor for the internal profiling owner is retained through an overload;
the C callback types remain unchanged.

The corrected trace reports `summary-body-functions=255`,
`call-fact-count=2016`, and `fact-root-requests=17` as metrics. The measured
phase costs are now unambiguous: call-fact indexing `4.603 ms`, body scan
`1.057 ms`, summary fact scan `0.730 ms`, and call-fact retention `0.124 ms`.
ReleaseFast, the component-tier gate, and the complete VJ Blog GA gate pass
with this correction.

Evidence: `docs/plan/evidence/20261016-vjblog-source-cold-trace-r1c/`.

## Ten-round source-cold acceptance sample (2026-10-16)

Using the corrected ReleaseFast binary, the ordinary source lane completed 10
alternating VJ/Node pairs at concurrency 1 and 16, with adjacent artifacts and
the run cache disabled. All 40 controls passed and 18,600 responses were
validated. The sample gate met the required ten qualified pairs at both
concurrency levels.

VJ versus Node sync medians at concurrency 1 were readiness `0.906x`,
throughput `1.022x`, p95 `0.820x`, and RSS `0.892x`. At concurrency 16 they
were readiness `0.926x`, throughput `1.468x`, p95 `0.566x`, and RSS `0.894x`.
The CPU ratio has nine usable pairs at each concurrency, but the host's
millisecond process sample quantizes most observations to zero. CPU therefore
remains `unknown` rather than passing by inference. The source-cold public-read
lane passes the measured startup, throughput, latency, and memory gates for this
workload, while mixed writes, a higher-resolution CPU measurement, cancellation,
all five tiers, and complete language acceptance remain open.

Evidence: `docs/plan/evidence/20261016-vjblog-source-cold-r10d/`.

## Source-cold CPU-resolution acceptance sample (2026-10-16)

The source-cold public-read acquisition was repeated with the existing Darwin
Mach task observer and `1,000` requests per round. This raises the measured CPU
interval above the host's millisecond process-time quantization without
changing the application, routes, database fixture, or product invocation.
Ten alternating pairs at concurrency 1 and 16 completed with 40/40 controls
passing and 620,000 validated responses.

VJ versus Node sync medians at concurrency 1 were readiness `0.903x`,
throughput `0.717x`, p95 `1.226x`, CPU per validated response `1.163x`, and RSS
`0.807x`. At concurrency 16 they were readiness `0.918x`, throughput `0.756x`,
p95 `1.240x`, CPU `1.313x`, and RSS `0.796x`. The 95% bootstrap intervals for
the CPU ratios were `[1.150x, 1.210x]` and `[1.296x, 1.319x]`; all measured
metrics remain inside the initial two-times threshold and throughput remains
above `0.5x`.

This closes the CPU measurement gap for the source-cold public-read workload.
It does not establish whole-goal completion: artifact CPU, mixed writes,
cancellation, all five coordinated tiers, and complete language acceptance
still require current equivalent evidence.

Evidence: `docs/plan/evidence/20261016-vjblog-source-cold-cpu-r10/`.

## Checked-artifact CPU-resolution acceptance sample (2026-10-16)

The ordinary checked-program product path was measured with the same Mach task
observer and request volume. The harness built the checked program before the
paired sweep, then each measured process used `vj run <checked-artifact>`; the
build step was excluded from process startup timing. Ten alternating pairs at
concurrency 1 and 16 completed with 40/40 controls passing and 620,000
validated responses.

VJ versus Node sync medians at concurrency 1 were readiness `0.388x`,
throughput `0.688x`, p95 `1.303x`, CPU per validated response `1.217x`, and RSS
`0.417x`. At concurrency 16 they were readiness `0.381x`, throughput `0.760x`,
p95 `1.241x`, CPU `1.311x`, and RSS `0.434x`. All 95% bootstrap intervals
remain inside the initial two-times limits, and throughput remains above
`0.5x` at both concurrencies.

This closes the artifact-start CPU and resource evidence for the public-read
workload. Mixed writes, cancellation, all five coordinated tiers, and complete
language acceptance remain open.

Evidence: `docs/plan/evidence/20261016-vjblog-artifact-cpu-r10/`.

## Current-generation mixed lifecycle probe (2026-10-16)

The current ReleaseFast source product completed three alternating rounds of
the `D14K-post-lifecycle/v1` workload: four authenticated writers, twelve
readers, 100 complete lifecycle cycles per writer, and 100 repetitions of the
fixed read cases. VJ source, Node synchronous, and Node worker controls all
passed. Each control validated 14,000 responses, persistence before and after
shutdown, audit revisions, unchanged seeded business rows, and process-group
retirement. The restored canonical dataset was regenerated from the existing
admin-seeded template; its database digest matches the published manifest.

VJ versus Node sync medians were readiness `0.819x`, throughput `1.162x`, all
request p95 `0.950x`, CPU per validated response `1.269x`, and peak RSS
`0.864x`. Versus Node workers they were readiness `0.753x`, throughput
`1.076x`, p95 `0.849x`, CPU `1.138x`, and RSS `0.610x`. This is a current
source-lane diagnostic result with three rounds; the ten-round mixed acceptance
sample and the checked-artifact mixed lane remain open.

Evidence: `docs/plan/evidence/20261016-vjblog-mixed-current-r3b/`.

## Ten-round current-generation mixed source acceptance sample (2026-10-16)

The current ReleaseFast source product completed the full ten-round alternating
`D14K-post-lifecycle/v1` acquisition. All 30 controls passed: ten VJ source,
ten Node synchronous, and ten Node worker controls. Every control completed
400 authenticated lifecycle mutations, 8,400 fixed public reads, and 14,000
validated responses, followed by persistence checks before and after graceful
shutdown and process-group retirement.

VJ source versus Node sync medians were readiness `0.856x`, throughput
`1.170x`, all-request p95 `0.969x`, CPU per validated response `1.255x`, and
peak RSS `0.862x`. Versus Node workers they were readiness `0.757x`, throughput
`1.122x`, p95 `0.824x`, CPU `1.123x`, and RSS `0.606x`. Every metric is within
the initial two-times threshold and throughput is above `0.5x`.

This is the current source-lane mixed lifecycle acceptance result. The
checked-artifact mixed lane still needs its ten-round sample; category/tag/page
and media mutation contracts, cancellation, and complete language acceptance
remain open.

Evidence: `docs/plan/evidence/20261016-vjblog-mixed-current-r10/`.

## Current-generation mixed lifecycle artifact probe (2026-10-16)

After rebuilding `vjblog/.vjbuild/api` with the current ReleaseFast compiler
identity, the checked-artifact product completed three alternating rounds of
the same mixed lifecycle workload. VJ source, VJ checked artifact, Node sync,
and Node workers all passed; 12/12 controls validated 14,000 responses each,
including lifecycle persistence, audit revisions, unchanged seeded rows, and
graceful process retirement.

VJ artifact versus Node sync medians were readiness `0.426x`, throughput
`1.193x`, all request p95 `1.003x`, CPU per validated response `1.234x`, and
peak RSS `0.499x`. Versus Node workers they were readiness `0.348x`, throughput
`1.107x`, p95 `0.861x`, CPU `1.110x`, and RSS `0.350x`. This is a three-round
current-generation probe, not the required ten-round acceptance sample.

Evidence: `docs/plan/evidence/20261016-vjblog-mixed-artifact-current-r3c/`.

## Ten-round current-generation mixed artifact acceptance sample (2026-10-16)

The rebuilt checked artifact completed the full ten-round alternating mixed
lifecycle acquisition. All 40 controls passed: ten VJ source, ten VJ checked
artifact, ten Node synchronous, and ten Node worker controls. Each control
completed 400 authenticated lifecycle mutations, 8,400 fixed public reads, and
14,000 validated responses, with persistence and process-retirement checks.

VJ artifact versus Node sync medians were readiness `0.407x`, throughput
`1.179x`, all-request p95 `0.972x`, CPU per validated response `1.249x`, and
peak RSS `0.502x`. Versus Node workers they were readiness `0.344x`, throughput
`1.139x`, p95 `0.822x`, CPU `1.119x`, and RSS `0.352x`. Every metric is within
the initial two-times threshold and throughput is above `0.5x`.

This closes the ten-round source and checked-artifact mixed lifecycle evidence
for the selected workload. The remaining goal gaps are other mutation owners,
request cancellation, proof that all five tiers are product reachable with
correct fallback/invalidation, and complete language acceptance.

Evidence: `docs/plan/evidence/20261016-vjblog-mixed-artifact-current-r10/`.

## Package admission and body-owner product gate (2026-10-16)

The current ReleaseFast vjblog GA gate passed end to end. It rebuilt the
component runtime and checked artifacts, then exercised clean-machine startup,
checked-artifact startup, schema lifecycle, publish workers, host effects, real
HTTP API behavior, JWT flows, and the Linux container substitute. The package
invalidation and cycle-rejection gates both passed: dependency mutation rejects
stale packages before execution, and cyclic dependencies are rejected before
user effects.

The maintained component owner check and component-tier regression suite also
passed. These checks establish the current product boundary for dependency
admission, deferred body lowering, and body-complete semantic ownership. They
do not close the performance goal: request cancellation, product reachability
and fallback evidence for all five coordinated tiers, and complete language
acceptance remain open.

Evidence: `make check-vjblog-ga`, `make check-vj-component-tiers`,
`make check-vj-checked-package-invalidation`,
`make check-vj-package-cycle-rejection`, and
`python3 scripts/checks/product/check_vj_component_product_owner.py`.

## Current component tier reachability gate (2026-10-16)

The former mid-tier checker was retired at its owning boundary. It passed
obsolete VM `--no-cache` and `--opt` flags and required VM graph fields that no
longer describe the maintained component runtime. The replacement gate now
builds an authenticated checked program through the public `vj build --emit
program` path, runs the real HTTP benchmark path, and inspects the component
tier trace.

The current run validated 120 responses and recorded promotion enablement,
native baseline publication, native promotion, JIT publication, and trace
publication in one product process, with zero deoptimizations. The observed
trace counts were 26 native promotions, 26 JIT publications, and 2 trace
publications. AOT/native-optimized publication remains covered by the separate
authenticated AOT artifact evidence; it is not silently inferred from this
source/program run.

Evidence: `scripts/checks/product/vjblog/check_vjblog_continuous_mid_tier_region.sh`
and its current run under the temporary evidence root.

The first rewrite still accepted aggregate promotion events, which could have
come from startup helpers rather than the requested route. The tier owner now
emits function-qualified publication events without changing execution
semantics. The strengthened gate requires the real `publicPostListRoutes::handlePosts`
handler to publish both native and JIT tiers, and requires a trace publication
from the same route module. The current run passed with zero deoptimizations.

Evidence: `docs/plan/evidence/20261016-vjblog-component-tier-r3/report.json`.

## Shared JIT catalog publication fix (2026-10-16)

Review of the function-qualified tier trace found a real concurrent publication
bug: independent async JIT jobs could each observe an empty catalog, publish a
single-function catalog, and overwrite a catalog published by another job.
`jit_published` could then claim code existed in a catalog that no longer held
that function. The owning catalog transaction is now serialized under the JIT
mutex from catalog selection through function materialization and publication.
The per-function publication flag is set only after the selected shared catalog
contains the function.

Release build, component-tier tests, package invalidation, and the strengthened
product tier gate passed after the fix. The real `handlePosts` handler again
published function-qualified native and JIT events, the route module published
a trace tier, and deoptimization remained zero.

## Post-fix mixed workload probe after shared JIT catalog serialization (2026-10-16)

A three-round current-generation D14K post lifecycle probe was run after the
shared JIT catalog publication fix. The ordinary source lane, Node synchronous
control, and Node worker control all passed every response, persistence, audit,
and process-retirement check. Each control validated 14,000 responses.

VJ source versus Node sync medians were readiness `0.878x`, throughput `1.179x`,
all-request p95 `0.938x`, and CPU per validated response `1.267x`. Versus Node
workers they were readiness `0.768x`, throughput `1.125x`, p95 `0.836x`, and
CPU `1.124x`. This is a post-fix probe; the ten-round acceptance sample is still
being reacquired because the catalog transaction changed the maintained runtime.

Evidence: `docs/plan/evidence/20261016-vjblog-mixed-postjit-r3/`.

## Ten-round post-fix mixed workload acceptance sample (2026-10-16)

The shared JIT catalog serialization fix was followed by a fresh ten-round
D14K post lifecycle acquisition. All 40 controls passed: ten VJ source, ten VJ
checked artifact, ten Node synchronous, and ten Node worker controls. Every
control validated 14,000 responses and passed lifecycle persistence, audit
revision, response, and process-retirement checks. The archived input identities
were unchanged.

VJ source versus Node sync medians were readiness `0.840x`, throughput `1.174x`,
all-request p95 `0.973x`, CPU per validated response `1.254x`, and peak RSS
`0.868x`. VJ checked artifact versus Node sync were readiness `0.409x`,
throughput `1.182x`, p95 `0.981x`, CPU `1.244x`, and RSS `0.503x`. Versus the
Node worker control, source CPU was `1.125x` and artifact CPU `1.116x`; all
other reported ratios also remained within the initial two-times threshold.

This validates that the catalog race fix did not regress the representative
mixed workload. It does not close the complete goal: additional application
workloads, cancellation/failure semantics, all five tier fallback and
invalidation paths, and complete language acceptance still require evidence.

Evidence: `docs/plan/evidence/20261016-vjblog-mixed-postjit-r10/`.

## Ten-round post-fix source-cold startup sample (2026-10-16)

A fresh ten-round ordinary source-cold acquisition was run after the shared JIT
catalog serialization fix. Each round used a new source runtime, disabled the
adjacent artifact and source cache, and compared the same populated VJ Blog
public-read application with Node at concurrency 1 and 16. All 40 process
controls passed response, status, header, body, and execution-path validation.

At concurrency 1, VJ versus Node medians were readiness `0.965x`, throughput
`0.677x`, p95 `1.329x`, CPU per validated response `1.244x`, and RSS `0.786x`.
At concurrency 16, the ratios were readiness `0.966x`, throughput `0.754x`,
p95 `1.237x`, CPU `1.320x`, and RSS `0.796x`. Both startup and sustained
metrics satisfy the initial two-times / half-throughput threshold for this
public-read workload. The result is current-generation evidence; it does not
establish full route-set equivalence, mutation, cancellation, AOT, or complete
language acceptance.

Evidence: `docs/plan/evidence/20261016-vjblog-source-cold-postjit-r10/`.

## Consolidated lifecycle gate revalidation (2026-10-16)

`make check-vjblog-ga` was rerun against the current ReleaseFast build after the
post-fix benchmark acquisition and passed. The single product gate covered
source and checked-artifact bootstrap, package invalidation and cycle rejection,
schema recovery, publish-worker cancellation and shutdown, host-effect cleanup,
real HTTP routes, JWT mutation/security flows, and the Linux container client
substitute. This closes the previously stale “missing consolidated lifecycle
gate” bookkeeping item; it does not imply full language acceptance or complete
five-tier fallback/invalidation coverage.

## AOT image hydration relocation root fix (2026-10-16)

The first current-generation Express five-tier acquisition exposed an AOT-only
startup crash in `ComponentBaselineCode::load_image`: relocation validation
dereferenced target `FunctionPlan` objects before lazy image hydration had
materialized them. The owning boundary now completes the immutable function
plan catalog before validating or publishing native-image relocations. This
turns an invalid lazy-hydration ordering into an authenticated load failure
and removes the null-plan startup crash.

`make release-safe` completed, an AOT Express package built and ran through the
ordinary artifact path, and the AOT HTTP probe completed at concurrency 1, 4,
and 16 with validated responses. The full five-tier Express acceptance sample
is still open; this probe only establishes that the AOT path is executable after
the fix.

Evidence: `docs/plan/evidence/20261016-vj-express-five-tier-r2/report-aot-fix.json`.

A two-round Express tier probe after this fix completed source, checked-program,
and AOT lanes at concurrency 1, 4, and 16 with response validation. Relative to
Node Express, application-readiness ratios were `0.705x/1.003x/0.949x` for
source at 1/4/16 concurrency, `0.709x/0.986x/0.986x` for checked program, and
`0.707x/0.985x/0.980x` for AOT. Throughput ratios were respectively
`1.129x/1.385x/1.308x`, `1.296x/1.145x/1.312x`, and
`1.353x/1.598x/1.319x`. This is a short probe, not the final five-tier
acceptance sample. The new AOT load ordering may eagerly materialize plans at
startup; that cost is now an explicit follow-up measurement rather than an
unmeasured claim.

Evidence: `docs/plan/evidence/20261016-vj-express-five-tier-r2/report-postfix.json`.

## AOT plan-materialization cost measurement (2026-10-16)

The concern that the AOT relocation fix moved a material cost into startup was
measured on the ordinary Express AOT artifact path with startup tracing enabled.
The loader materialized 158 authenticated function plans; their summed traced
cost was `0.293 ms` (maximum single plan `0.020 ms`). The complete
`cpp.component-runtime.aot` phase was `0.694 ms`, while process startup to the
trace end was `173.907 ms` in this probe. The eager plan catalog is therefore not
the current startup bottleneck for this workload. The measurement is retained as
evidence; no speculative relocation redesign is being made until a larger
representative workload attributes materialization as a material cost.

Evidence: `docs/plan/evidence/20261016-vj-express-five-tier-r2/report-trace.json`.

## Ten-round Express tier probe after AOT hydration fix (2026-10-16)

A ten-round ordinary HTTP probe completed for Node, source, checked-program,
and AOT lanes at concurrency 1, 4, and 16. All 120 runs completed through the
public CLI and validated responses. Relative to Node, source readiness,
throughput, p95, and CPU ratios were respectively
`0.912/1.106/0.856/0.571`, `0.959/1.317/0.642/0.400`, and
`0.972/1.301/1.005/0.323` at concurrency 1/4/16. Checked-program ratios were
`0.912/1.103/0.873/0.571`, `0.957/1.264/0.664/0.500`, and
`0.970/1.292/0.998/0.387`. AOT ratios were
`0.909/1.147/0.854/0.571`, `0.964/1.440/0.552/0.400`, and
`0.970/1.491/0.713/0.323`.

This is current five-lane product-path evidence for the Express shape workload;
it does not by itself prove that all five internal tier mechanisms were each
independently promoted, nor does it close the broader VJ Blog, mutation,
cancellation, memory, or language-acceptance gates.

Evidence: `docs/plan/evidence/20261016-vj-express-five-tier-r2/report-r10.json`.

## VJ Blog AOT tier-path probe (2026-10-16)

An explicit AOT package built through `vj build --aot --emit program` and ran
through ordinary `vj run <artifact>` against the populated `/api/posts` HTTP
workload. All 120 responses returned status 200 with validated bodies and
headers. The authenticated tier trace recorded `native-optimized-published: 1`,
`native-promotion: 26`, `jit-published: 26`, `trace-published: 2`, zero
 deoptimizations, and both native and JIT publication for
`publicPostListRoutes::handlePosts`. This complements the non-AOT component gate
which records the typed-slot fallback, native baseline publication, native
promotion, JIT, and trace tiers. Together they show the five mechanisms are
coordinated across normal and AOT package modes; they do not yet constitute the
full multi-round VJ Blog acceptance matrix.

Evidence: `docs/plan/evidence/20261016-vjblog-aot-tier-r1/report.json`.

## Full VJ Blog GA revalidation (2026-10-16)

The complete `make check-vjblog-ga` gate passed against the current ReleaseFast
build. It covered package invalidation and cycle rejection, React client build,
clean-machine startup, checked artifact startup, schema lifecycle and recovery,
publish-worker scheduling and SIGTERM cancellation, asynchronous host effects,
real HTTP routes, JWT mutation/security flows, and the Linux container client
substitute. This confirms the current replacement product remains correct across
its lifecycle and host-effect gates after the AOT and tier changes. It does not
close the broader language acceptance matrix or the final multi-workload
performance gate.

## Scheduler admission allocation regression (2026-10-16)

The full test suite exposed a real regression in the component scheduler
rotation test: the first quantum returned `OutOfMemory` while the test's
allocation-failure probe was active. The cause was a lazily sized native
eligibility vector in `ComponentJobFrames::advance`; the hot quantum path
attempted to allocate and violated the scheduler's allocation-free execution
boundary.

The owning fix moves vector materialization to execution admission and makes a
missing or incorrectly sized table an admission error. After all runtime
owners are bound, the final admission step publishes the native eligibility
proof; successful transitive synchronous callees are published into the shared
table so nested native calls do not rediscover the proof inside a quantum. The
interpreter-only path keeps the table allocation-free without paying native
proof cost when no tier owner is present.

The same final admission call is now applied to prepared asynchronous child
jobs after they inherit operations, module, environment, task, and root
owners. This prevents a child from entering a promoted quantum with an
unpublished eligibility table.

Validation: the component scheduler target passes in Debug and ReleaseSafe
builds, and the complete Debug test target passes with 130 parser tests (260
assertions) plus the checked component scheduler and product regressions. The
remaining language and representative-workload acceptance gates are still
open.

## Native admission error boundary correction (2026-10-16)

The final native-admission proof previously treated every negative result as a valid interpreter fallback, including failures to materialize or authenticate a function plan. That delayed structural errors until execution and could admit a job with an invalid executable owner. `ComponentJobFrames::finalize_native_admission` now returns non-empty proof errors to the scheduler; only an explicitly negative capability proof (with no error) is recorded as an interpreter decision. The same rule applies to prepared asynchronous child jobs because they use the same final admission boundary.

Validation: `scripts/maintenance/vj_build.sh test-component-scheduler -Doptimize=ReleaseSafe` passed, including allocation-failure rollback and retry coverage. The package-admission trace remains a sequential complete-body semantic pass over 20 retained application modules (19.926 ms aggregate in the retained VJ Blog source-cold trace), not a duplicate interface/body pass. The next startup design work must therefore target reducing or replacing this package-level semantic work, rather than adding another admission cache or execution-side bypass.

## Package prelude lookup ownership (2026-10-16)

Package admission now publishes a hash-indexed immutable name view as analyzers become complete. Lookup no longer scans the root analyzer and every previously admitted module for each semantic name resolution. The index preserves first-owner precedence and is rebuilt transactionally with package products. This follows the export-table boundary used by mature package systems: module analyzers own mutable checking state, while the package publishes one stable lookup surface.

Validation: `make check-vjblog-ga`, `make check-vj-startup-trace`, and `scripts/maintenance/vj_build.sh test -Doptimize=Debug` passed. No Node parity claim is made from this isolated change; the retained source-cold trace remains the baseline until an equivalent multi-round benchmark is reacquired.

## Package prelude index diagnostic run (2026-10-16)

A same-product source-cold diagnostic was reacquired after the package prelude index change. It used the ordinary VJ Blog API path, validated every response, and paired VJ with Node at concurrency 1 for three rounds. The medians were VJ/Node: readiness 60.657/60.017 ms (1.001x), all-path readiness 62.835/62.262 ms (1.001x), throughput 2844/2829 requests/s (1.005x), p95 0.417/0.442 ms (0.943x), and RSS 66.6/73.8 MB (0.902x). The report is diagnostic-only because it has fewer than ten qualified pairs and does not establish causality or final parity; retained evidence: `docs/plan/evidence/20261016-vjblog-package-prelude-index-r1/report.json`.

## Ten-round package-prelude index validation (2026-10-16)

The ordinary VJ Blog source-cold path was rerun after the prelude lookup redesign with ten qualified VJ/Node pairs at concurrency 1 and 30 validated requests per pair. VJ/Node medians and ratios were: readiness 59.816/66.023 ms (0.909x), all-path readiness 61.958/68.304 ms (0.919x), throughput 3,877/3,979 requests/s (0.996x), p95 0.390/0.431 ms (1.041x), and RSS 66.9/75.0 MB (0.892x). Every response passed the workload's status, body, and header checks. CPU per response remained quantized by the process sampler and is incomplete, so it is not used for acceptance.

This is a valid ten-round current diagnostic for this one workload and concurrency, but it does not establish causality for the index change and does not complete the broader language or concurrency matrix. Evidence: `docs/plan/evidence/20261016-vjblog-package-prelude-index-r10/report.json`.

## Ten-round concurrent source-cold validation (2026-10-16)

The same ordinary VJ Blog source-cold workload was run at concurrency 4 and 16 with ten qualified VJ/Node pairs per concurrency and 30 validated requests per pair. At concurrency 4, VJ/Node medians were readiness 61.806/66.574 ms (0.938x), throughput 7,468/5,742 requests/s (1.349x), p95 0.899/1.556 ms (0.563x), and RSS 67.1/75.1 MB (0.893x). At concurrency 16, medians were readiness 59.459/65.345 ms (0.911x), throughput 7,171/5,180 requests/s (1.380x), p95 3.273/5.503 ms (0.595x), and RSS 67.6/75.3 MB (0.898x). All 600 responses passed status, body, and header validation; CPU remains sampler-quantized and is not used for acceptance.

These results satisfy the initial 2x gate for this VJ Blog public-read workload at all tested concurrency levels. They do not establish the goal globally: Express, mutation-heavy routes, cold source variants, and broader language/runtime coverage remain open. Evidence: `docs/plan/evidence/20261016-vjblog-package-prelude-index-r10-c4c16/report.json`.

## Express source-lane validation (2026-10-16)

The maintained Express shape and middleware workloads were rerun through ordinary source `vj run` and the equivalent Node servers. Each workload used ten rounds at concurrency 1, 4, and 16 with 100 validated requests per round.

For the shape workload, VJ/Node readiness ratios were `0.963x`, `0.971x`, and `0.981x`; throughput ratios were `1.345x`, `2.024x`, and `2.097x`; p95 ratios were `0.584x`, `0.250x`, and `0.212x` at concurrency 1/4/16 respectively. For the middleware workload, readiness ratios were `0.973x`, `0.975x`, and `0.977x`; throughput ratios were `1.344x`, `1.982x`, and `2.071x`; p95 ratios were `0.655x`, `0.350x`, and `0.212x`. The benchmark validates response contracts and uses the maintained component-runtime source lane. Process CPU sampling is quantized in several lanes and is not used for acceptance here.

Evidence: `docs/plan/evidence/20261016-vj-express-shape-source-r10/report.json` and `docs/plan/evidence/20261016-vj-express-middleware-source-r10/report.json`. Artifact and AOT lanes still require current equivalent reruns before the broader goal can be accepted.

## Express program and AOT validation (2026-10-16)

The ordinary checked-program and AOT artifact lanes were rerun for the Express shape workload with ten rounds, 100 validated requests per round, and concurrency 1/4/16. Program-lane readiness ratios versus Node were `0.965x`, `0.984x`, `0.984x`; throughput ratios were `1.393x`, `2.002x`, `2.107x`; p95 ratios were `0.639x`, `0.288x`, `0.200x`. AOT-lane readiness ratios were `0.970x`, `0.963x`, `0.969x`; throughput ratios were `1.454x`, `2.513x`, `2.431x`; p95 ratios were `0.592x`, `0.207x`, `0.179x`. All responses passed the maintained status/body/header validation. CPU samples remain quantized in higher-concurrency lanes and are not used as an acceptance claim.

Evidence: `docs/plan/evidence/20261016-vj-express-shape-program-aot-r10/report.json`. Express middleware program/AOT lanes and a write-heavy workload remain open before declaring the broader performance goal complete.

## Express middleware program and AOT validation (2026-10-16)

The middleware workload was also run through the ordinary checked-program and AOT artifact paths. With ten rounds and 100 validated requests per round, program-lane readiness ratios versus Node were `0.961x`, `0.983x`, `0.983x`; throughput ratios were `1.406x`, `1.948x`, `2.026x`; p95 ratios were `0.579x`, `0.342x`, `0.202x` at concurrency 1/4/16. AOT-lane readiness ratios were `0.964x`, `0.973x`, `0.973x`; throughput ratios were `1.430x`, `2.276x`, `2.315x`; p95 ratios were `0.584x`, `0.315x`, `0.180x`. All maintained response checks passed. CPU sampling remains incomplete at higher concurrency.

Evidence: `docs/plan/evidence/20261016-vj-express-middleware-program-aot-r10/report.json`.

## VJ Blog write workload validation (2026-10-16)

The category-edit workload exercised login, authenticated PATCH requests, SQLite persistence, exact per-client final state, and persistence after graceful shutdown. Ten qualified source-cold VJ/Node pairs ran at concurrency 1 with 30 validated requests per pair. VJ/Node medians were readiness `59.768/66.311 ms` (`0.901x`), all-path readiness `112.625/131.757 ms` (`0.851x`), throughput `1,483/1,671 requests/s` (`0.882x`), p95 `0.788/0.846 ms` (`0.901x`), CPU `0.333/0.667 ms` per response (`0.750x`), and RSS `68.5/76.8 MB` (`0.892x`). All mutation responses and persistence checks passed.

Evidence: `docs/plan/evidence/20261016-vjblog-category-edit-source-r10/report.json`. This closes the current write-path diagnostic at concurrency 1; concurrent write contention and broader mutation routes remain open.

## Darwin task-accounting CPU validation (2026-10-16)

The earlier short-load CPU results were incomplete because the default `ps -o time` fallback has one-second accounting granularity. The existing Darwin `task_info` observer was admitted before launch and used for a fresh ten-round source-cold VJ Blog public-read comparison at concurrency 1/4/16. The observer reports cumulative user plus system CPU from the process task accounting boundary.

At concurrency 1, VJ/Node medians were readiness `60.220/66.688 ms` (`0.898x`), throughput `4,237/5,467 requests/s` (`0.801x`), p95 `0.320/0.297 ms` (`1.171x`), CPU `0.155/0.188 ms` per validated response (`0.833x`), and RSS `67.9/76.8 MB` (`0.885x`). At concurrency 4, the corresponding ratios were readiness `0.919x`, throughput `0.988x`, p95 `0.744x`, CPU `0.883x`, RSS `0.882x`. At concurrency 16 they were readiness `0.992x`, throughput `1.026x`, p95 `0.311x`, CPU `0.891x`, RSS `0.888x`. All 3,000 responses passed the status/body/header contract. This is the first current evidence set with usable CPU ratios for this workload.

Evidence: `docs/plan/evidence/20261016-vjblog-public-read-observer-r10/report.json`. Future performance acceptance runs must use this observer or an equivalent high-resolution process accounting source; ps-only CPU rows remain incomplete.

## Initial concurrent write-path CPU validation (2026-10-16)

The category-edit workload was rerun at concurrency 4 and 16 with the admitted
Darwin task-accounting observer. Each concurrency used ten qualified
source-cold VJ/Node pairs, deterministic per-client mutation fixtures, 30
validated requests per pair, and exact persistence checks before and after
graceful shutdown. At concurrency 4, VJ/Node median ratios were readiness
`0.986x`, all-path readiness `0.888x`, throughput `1.038x`, p95 `1.013x`, CPU
`1.242x`, and RSS `0.891x`. At concurrency 16, the ratios were readiness
`0.992x`, all-path readiness `0.888x`, throughput `0.833x` (unstable because
two VJ rounds entered the harness's low-throughput startup sample), p95
`0.421x`, CPU `1.401x`, and RSS `0.910x`. All 600 mutation responses passed
status/body/header validation and every client row was confirmed persisted
after shutdown.

This was the pre-fix diagnostic that exposed the lock and completion-wake
defect. It is retained as historical evidence and is superseded for current
performance decisions by the corrected run below. Evidence:
`docs/plan/evidence/20261016-vjblog-category-edit-observer-r10-c4c16/c4.json`
and `docs/plan/evidence/20261016-vjblog-category-edit-observer-r10-c4c16/c16.json`.

## Write-transaction lock and completion-wake correction (2026-10-16)

The first concurrency-16 category-edit run exposed a real product defect: VJ
used deferred `BEGIN` for write transactions, allowing multiple connections to
take read snapshots and then contend while upgrading to a write lock. After
that boundary was changed to `BEGIN IMMEDIATE`, a second source of long tails
remained: writer admission and native completion could leave the HTTP
coordinator dependent on a single coalesced loop wake. A pending native task
had no replacement deadline, so one completion could wait for an unrelated
socket event.

The product path now uses `BEGIN IMMEDIATE` for admitted explicit database
transactions, establishes the writer execution intent before binding the
transaction lease, and arms a replaceable 1 ms HTTP-coordinator wake while
native work remains pending. The ordinary low-level `SqliteConnection::Begin`
API retains deferred `BEGIN`; only the typed product transaction boundary uses
the write-intent form.

Validation first reproduced a single 914--937 ms request at concurrency 16
(throughput about 32 requests/s). With the final `BEGIN IMMEDIATE` changes,
ten source-cold VJ/Node pairs and 30 validated authenticated PATCH requests per
pair produced these VJ/Node median ratios: readiness `0.934x`, all-path
readiness `0.873x`, throughput `0.883x`, p95 `0.765x`, CPU per validated
response `1.188x`, and RSS `0.897x`. Every response and every post-shutdown
persistence check passed; all ten VJ rounds stayed between 1,721 and 2,060
requests/s with no long-tail outlier. Evidence:
`docs/plan/evidence/20261016-vjblog-category-edit-observer-r10-c4c16/c16-final-immediate.json`.

## Checked-program concurrent write validation (2026-10-16)

The same authenticated category-edit contract was run through the ordinary
checked-program artifact lane at concurrency 16. Ten VJ/Node pairs each sent
30 validated PATCH requests, with deterministic per-client fixtures and exact
database state checks before and after graceful shutdown. VJ/Node median ratios
were readiness `0.377x`, all-path readiness `0.618x`, throughput `0.948x`, p95
`0.697x`, CPU per validated response `1.103x`, and RSS `0.451x`. Every one of
the 600 responses and persistence checks passed; VJ throughput stayed between
1,674 and 2,058 requests/s.

Evidence:
`docs/plan/evidence/20261016-vjblog-category-edit-observer-r10-c4c16/program-c16-final.json`.
The AOT write lane is recorded separately below; it is not merged into this
checked-program result.

## Package admission and body-owner boundary closure (2026-10-16)

The package boundary is now single-owner and transactional. Discovery retains
the reachable source graph and declaration index only; admission then analyzes
each application module with complete bodies, in dependency order, and seals
the package only after every retained module is a body-complete owner. A failed
admission clears owner indexes and terminates the session instead of allowing a
partial package to be retried or consumed.

Deferred executable lowering now requires the authenticated body-complete owner
certificate. Interface-only semantic packs, source-hydration views, and partial
lowering contexts cannot publish executable bodies or enter the linked checked
program. Package-owned symbol and import resolution likewise refuses to reopen
the filesystem or source-hydration path after admission; it must resolve through
the sealed package definition owner. This removes the old semantic-package /
executable-body ambiguity at the owning boundary.

Validation: `test-component-product -Doptimize=ReleaseSafe`, `make
check-vjblog-ga`, and `git diff --check` passed on the current tree. The
concurrent checked-program write workload also passed its ten paired rounds;
the AOT write lane is covered by the separate validation below.

## Post-edit body rendering root-cause isolation (2026-10-14)

The authenticated post-edit source workload isolated a second, independent
cost center after package admission was closed. The normal body contract was
about `0.243x` Node throughput and `4.477x` CPU per validated response in the
pre-change source matrix. The same workload with an empty body reached `0.788x`
throughput and `1.213x` CPU in a five-pair diagnostic run, while preserving
the response and persistence checks. This identifies Markdown/HTML contract
processing as the dominant remaining cost for this mutation path; it is not a
database or authentication conclusion.

The VJ update and revision paths also rendered the same body twice. The
owning fix renders once and passes the immutable HTML result through the
transaction and revision writer. A five-pair diagnostic rerun improved
throughput to `0.423x` Node and CPU to `2.621x` Node. This is a confirmed
local improvement, not a product-wide acceptance result; the full post-edit
matrix must be rerun after the remaining Markdown transformation work.

The first full post-change source matrix (ten qualified pairs at each of c1,
c4, and c16) confirms the improvement survives the real workload. Median
throughput ratios are `0.404x`, `0.383x`, and `0.344x`; CPU ratios are
`2.417x`, `2.000x`, and `2.917x`; p95 ratios are `2.129x`, `2.817x`, and
`1.734x`, respectively. All response, header, persistence, and shutdown
checks passed. The native replacement removes one avoidable allocation pattern,
but the workload remains below the throughput and CPU gates, so the remaining
cost is still in the VJ-level Markdown contract pipeline and its repeated
scanner/concatenation passes.

Evidence:
`docs/plan/evidence/20261014-vjblog-post-edit-observer-r10-c1c4c16/source-matrix.json`,
`docs/plan/evidence/20261014-vjblog-post-edit-empty-diagnostic/source.json`, and
`docs/plan/evidence/20261014-vjblog-post-edit-dedup-r5-c1/source.json`, and
`docs/plan/evidence/20261014-vjblog-post-edit-native-replace-r10-c1c4c16/source-matrix.json`.

A subsequent five-pair fast-path probe at c1/c4/c16 skipped scans when their
target tags or newline patterns were absent. All 15 pairs remained equivalent
and persisted their updates. Throughput medians moved to `0.423x`, `0.388x`,
and `0.352x` Node. The CPU samples were noisy (`3.0x`, `3.5x`, and `3.5x`)
and do not establish an improvement, so this remains a diagnostic result and
not a replacement of the ten-pair matrix. The fast paths are retained because
they are semantics-preserving and reduce work on tag-free inputs; the dominant
tagged-body path still requires the planned single-pass native implementation.

Evidence:
`docs/plan/evidence/20261014-vjblog-post-edit-fastpath-r5-c1c4c16/source-matrix.json`.

## AOT concurrent write validation (2026-10-16)

The category-edit contract is now also covered by the ordinary AOT artifact
path. The harness builds `vjblog/api.vj` once with the public
`vj build --aot --emit program` command, then starts every measured round with
ordinary `vj run <artifact>`. Ten counterbalanced AOT/Node pairs at concurrency
16 sent 30 authenticated PATCH requests each and performed the same response,
header, exact database-state, persistence-after-shutdown, and graceful-shutdown
checks.

The AOT-to-Node median ratios were readiness `0.481x`, all-path readiness
`0.653x`, throughput `0.936x`, p95 `0.735x`, CPU per validated response
`1.110x`, and RSS `0.691x`. All 600 responses and persistence checks passed;
AOT throughput ranged from 1,690 to 2,158 requests/s. The generated artifact
was format version `13`, carried authenticated AOT flag `1`, was `13,668,711`
bytes, and had SHA-256
`ea600daae565248caac6399566242dc34c3c7f13dcbd07613f650e0eaa260509`.
Evidence:
`docs/plan/evidence/20261016-vjblog-category-edit-observer-r10-c4c16/aot-c16-final.json`.

A separate one-round startup trace invoked the same artifact through ordinary
`vj run <artifact>` and observed both `cpp.component-runtime.aot` and
`cpp.component-tier.native-optimized-published`. It is diagnostic, not a
replacement for the ten-round score: `docs/plan/evidence/20261016-vjblog-category-edit-observer-r10-c4c16/aot-c16-trace.json`.

## AOT public-read concurrency matrix (2026-10-16)

The same public VJ Blog API fixture was run through the authenticated AOT
artifact lane at concurrency 1, 4, and 16. Each point used ten counterbalanced
VJ/Node pairs, 30 validated requests per pair, exact status/body/header checks,
and the Darwin task-accounting observer. The AOT-to-Node median ratios were:

| Concurrency | Ready | All paths ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.488x | 0.508x | 0.995x | 0.871x | 0.636x | 0.697x |
| 4 | 0.445x | 0.467x | 1.304x | 0.614x | 0.695x | 0.696x |
| 16 | 0.454x | 0.474x | 1.350x | 0.615x | 0.663x | 0.695x |

All 1,800 responses were valid and all 30 paired acquisitions qualified. The
artifact identity matched the AOT write validation: format version `13`, flag
`1`, size `13,668,711` bytes, SHA-256
`ea600daae565248caac6399566242dc34c3c7f13dcbd07613f650e0eaa260509`.
Evidence: `docs/plan/evidence/20261016-vjblog-aot-public-read-observer-r10-c1c4c16/report.json`.

## Express high-resolution CPU matrix (2026-10-16)

The Express shape and middleware workloads were rerun with the admitted Darwin
task-info observer. Each lane used ten counterbalanced rounds at concurrency
1, 4, and 16 with 100 validated requests per round. CPU is the cumulative
user-plus-system task time delta across the measured request phase, rather than
the one-second-granularity `ps` fallback.

For the shape workload, source/program/AOT VJ-to-Node ratios at concurrency 1
were respectively throughput `1.334x/1.350x/1.390x`, p95 `0.766x/0.667x/0.543x`,
and CPU per response `0.355x/0.349x/0.314x`. At concurrency 4 they were
`1.896x/1.992x/2.149x`, `0.388x/0.317x/0.334x`, and
`0.328x/0.312x/0.280x`; at concurrency 16 they were
`2.035x/2.130x/2.403x`, `0.228x/0.198x/0.181x`, and
`0.285x/0.271x/0.234x`.

For middleware, the corresponding throughput ratios were
`1.363x/1.357x/1.442x`, `1.993x/2.003x/2.302x`, and
`1.984x/2.026x/2.314x` at concurrency 1/4/16. CPU ratios were
`0.352x/0.349x/0.314x`, `0.319x/0.316x/0.268x`, and
`0.297x/0.292x/0.244x`; p95 ratios were all below `0.67x` at c1 and below
`0.36x` at c4/c16. Readiness stayed below `1.0x` for every lane and point.

All 6,000 responses passed the existing status/body assertions, and source and
AOT startup admission checks passed. This closes the Express CPU measurement
gap for these two workloads. It does not establish whole-language parity:
write-heavy VJ Blog concurrency, full route differential coverage, and broader
startup workloads remain separate acceptance surfaces.

Evidence: `docs/plan/evidence/20261016-vj-express-shape-observer-r10/report.json`
and `docs/plan/evidence/20261016-vj-express-middleware-observer-r10/report.json`.

## VJ Blog write artifact concurrency matrix (2026-10-16)

The category-edit harness no longer imposes the historical one-concurrency
restriction. Each concurrency resets its own fixture during every paired
round, so the same authenticated PATCH contract can be measured at c1/c4/c16
without sharing database state between acquisitions.

The AOT artifact lane completed ten qualified VJ/Node pairs at each point.
VJ-to-Node median ratios for c1/c4/c16 were respectively:

| Concurrency | Ready | All paths ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.494x | 0.627x | 0.941x | 0.920x | 0.942x | 0.691x |
| 4 | 0.491x | 0.647x | 1.188x | 0.914x | 1.035x | 0.693x |
| 16 | 0.455x | 0.635x | 0.913x | 0.724x | 1.117x | 0.693x |

The checked-program artifact lane completed the same matrix and ten qualified
pairs per point. Ratios at c1/c4/c16 were:

| Concurrency | Ready | All paths ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.444x | 0.609x | 0.887x | 0.922x | 1.011x | 0.437x |
| 4 | 0.454x | 0.616x | 1.143x | 1.007x | 1.100x | 0.441x |
| 16 | 0.450x | 0.638x | 0.933x | 0.749x | 1.136x | 0.451x |

All 1,800 AOT and 1,800 checked-program mutation responses passed status,
body, header, exact per-client database-state, persistence-after-shutdown,
and graceful-shutdown validation. These artifact lanes satisfy the initial 2x
resource and performance gate for this write workload. They do not close the
full product goal: source-cold multi-concurrency mutation, other mutation
routes, and complete application route parity remain open.

Evidence:
`docs/plan/evidence/20261016-vjblog-category-edit-observer-r10-c1c4c16/aot-matrix.json`
and
`docs/plan/evidence/20261016-vjblog-category-edit-observer-r10-c1c4c16/program-matrix.json`.

The ordinary source lane completed the same category-edit matrix after the
restriction was removed. Its VJ-to-Node median ratios at c1/c4/c16 were:

| Concurrency | Ready | All paths ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.916x | 0.864x | 0.883x | 1.017x | 0.996x | 0.892x |
| 4 | 0.917x | 0.856x | 1.058x | 1.039x | 1.098x | 0.896x |
| 16 | 0.933x | 0.881x | 0.886x | 0.764x | 1.188x | 0.898x |

All 900 source-lane mutation responses passed the same authenticated response,
header, database-state, persistence, and graceful-shutdown checks. The normal
`vj run app.vj` source path therefore meets the initial 2x gate for this
representative write workload at all three tested concurrency levels.

Evidence:
`docs/plan/evidence/20261016-vjblog-category-edit-observer-r10-c1c4c16/source-matrix.json`.

## VJ Blog public route contract matrix (2026-10-16)

The public-read fixture oracle covers 17 representative paths: health and
metadata, post and page list/detail/missing cases, pagination, archive index,
year and month variants, feed, search, categories, and tags. The source lane
completed ten qualified VJ/Node pairs at each concurrency point. Every one of
the 900 paired acquisitions passed the status, body, and response-header
contract checks.

The VJ-to-Node median ratios at c1/c4/c16 were:

| Concurrency | Ready | All paths ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.920x | 0.982x | 0.935x | 0.838x | 0.679x | 0.920x |
| 4 | 0.962x | 1.004x | 1.081x | 0.679x | 0.792x | 0.921x |
| 16 | 0.928x | 0.971x | 1.092x | 0.777x | 0.793x | 0.925x |

This establishes the current public route semantic contract for the fixed
fixture cases and meets the initial 2x gate for this source workload. It does
not establish complete application parity: authenticated admin and taxonomy
mutation routes, failure-path breadth outside the fixture oracle, and other
application-specific route behavior remain open acceptance surfaces.

Evidence:
`docs/plan/evidence/20261016-vjblog-public-route-contract-r10/source.json`.

## VJ Blog handler validation boundary (2026-10-16)

The complete Node-side VJ Blog handler suite now passes 59/59 tests. The only
failure in the preceding run was the launch-failure test itself: it depended on
Node's experimental module-mocking API and failed before exercising the worker
pool. The worker pool now accepts its Worker constructor as an ordinary
dependency, and the test injects a constructor that fails on the second launch.
The test consequently verifies the real partial-start cleanup path without
runtime module patching. This is a testability boundary only; the production
default remains the native `worker_threads.Worker` implementation.

## VJ Blog GA functional gate (2026-10-14)

`make check-vjblog-ga` passed on the current tree. The gate covered the C++
component-runtime native build, checked-artifact startup, schema lifecycle,
real HTTP public routes, authenticated administrator reads and mutations,
refresh-token rotation and replay rejection, CORS and security boundaries,
worker cleanup, and macOS/Linux client builds. This confirms the current
product path is functionally runnable across those boundaries. It is not a
Node parity result and does not replace the remaining full performance matrix.

Evidence:
`docs/plan/evidence/20261016-vjblog-ga-gate/report.json`.

## VJ Blog authenticated admin-read matrix (2026-10-14)

The authenticated admin-read workload uses the ordinary login endpoint and
five fixed, body-stable paths: post detail, page detail, category list, tag
list, and settings. Each round resets only the harness-owned administrator
credential and validates every status, response header, and response body
against an independent fixture oracle. Ten VJ/Node pairs qualified at c1/c4/c16
for the source, checked-program, and AOT lanes; each lane completed 1,800
measured requests with all equivalence checks passing.

Source-lane VJ-to-Node median ratios:

| Concurrency | Ready | All paths ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.928x | 0.874x | 0.727x | 1.202x | 1.177x | 0.903x |
| 4 | 0.927x | 0.881x | 0.697x | 0.790x | 1.315x | 0.904x |
| 16 | 0.904x | 0.870x | 0.742x | 1.073x | 1.250x | 0.914x |

Checked-program ratios:

| Concurrency | Ready | All paths ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.447x | 0.613x | 0.773x | 1.137x | 1.160x | 0.442x |
| 4 | 0.442x | 0.611x | 0.685x | 0.833x | 1.316x | 0.445x |
| 16 | 0.441x | 0.611x | 0.732x | 1.108x | 1.259x | 0.456x |

AOT ratios:

| Concurrency | Ready | All paths ready | Throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.498x | 0.638x | 0.759x | 1.186x | 1.162x | 0.694x |
| 4 | 0.420x | 0.599x | 0.712x | 0.773x | 1.270x | 0.694x |
| 16 | 0.494x | 0.641x | 0.744x | 1.071x | 1.217x | 0.699x |

All three lanes meet the initial 2x gate for this authenticated read workload.
This does not close mutation-route coverage, source cold-start coverage for
the complete application, or whole-product parity.

Evidence:
`docs/plan/evidence/20261014-vjblog-admin-read-observer-r10-c1c4c16/source-matrix.json`,
`docs/plan/evidence/20261014-vjblog-admin-read-observer-r10-c1c4c16/program-matrix.json`,
and
`docs/plan/evidence/20261014-vjblog-admin-read-observer-r10-c1c4c16/aot-matrix.json`.

## Post-edit markdown scanner fast paths (2026-10-14)

The post-edit path now uses the native `strings.replace` operation for its
global substitutions and returns immediately when a transformation has no
matching input. This removes the product-local repeated replacement loop and
avoids constructing output for transformations that cannot change the value.
The five-round source matrix completed all 450 VJ/Node pairs with status,
headers, body, persistence, restart, and graceful-shutdown checks passing.

| Concurrency | Throughput | p95 | CPU/response |
| ---: | ---: | ---: | ---: |
| 1 | 0.413x | 1.736x | 2.333x |
| 4 | 0.386x | 3.104x | 2.000x |
| 16 | 0.373x | 1.621x | 2.333x |

The matrix improves the previously measured post-edit source lane in some
subpaths but remains below the initial throughput gate. It is therefore a
diagnostic result, not a completion claim. The remaining cost is still in the
scanner's repeated suffix materialization and concatenation.

An attempted three-argument native `indexOfFrom` operation was rejected before
product use after a real source startup reproduced a checked-frame ownership
failure: the second string operand arrived as word zero. The operation and its
ABI additions were removed. The failure identifies an unresolved call-site
argument publication defect in the current checked lowering; it must be fixed
at that owner boundary before a native indexed scanner can be introduced.

Evidence:
`docs/plan/evidence/20261014-vjblog-post-edit-fastpath-final-r5-c1c4c16/source-matrix.json`.

## Mixed reference/scalar call-transfer regression (2026-10-14)

The component call test now exercises a checked direct call with two managed
string arguments followed by an integer argument. It verifies each callee
formal after admission and after transfer, including the exact heap payload for
both strings. The ReleaseSafe component-product test passed, proving that the
general checked call transfer preserves mixed reference/scalar arguments.

This narrows the rejected `indexOfFrom` experiment to its new host-operation
identity or operation-plan binding. It is not evidence of a general call-frame
transfer failure, and the experimental identity remains out of the product
surface until its own binding test passes.

The follow-up identity experiment narrowed the failure further. A real source
startup reached the new component string operation and rejected its second
string operand as heap word zero. The independent mixed-call regression still
passed, so the defect is specific to the wrapper function's formal value-slot
publication: the local destination is admitted, but the SSA parameter value
consumed by the host operation is not initialized for this three-argument
wrapper shape. The experimental host identity was removed again. The owning
fix is to make checked function parameter lowering publish and validate every
used formal value before operation-plan admission.

## 2026-10-14 package and body-owner boundary closure

The package admission boundary now requires an attached active package owner and rejects loaders or semantic analyzers owned by a different package or type context. Package-owned modules must be body-complete and cannot fall back to standalone source materialization. Semantic body materialization and deferred source-program preparation now reject package-owned analyzers, leaving deferred lowering as a standalone source-lane operation. These checks were reviewed with no P1/P2 findings. ReleaseSafe validation passed 260 tests.

The generic string output path now exposes `concatParts([string]) -> string` through the compiler host and engine standard library. The VJBlog Markdown post-processing loops use one array accumulation and one final materialization for task lists, headings, anchors, images, paragraph breaks, blockquotes, and tag whitespace. The implementation preserves indented blockquote behavior after review.

A matched 10-round post-edit source-cold benchmark with response equivalence passed for every pair, but the change is currently neutral at the whole-application level: throughput ratios were 0.404x, 0.383x, and 0.370x of Node at concurrency 1, 4, and 16; ready ratios were 1.117x, 1.138x, and 1.116x; p95 ratios were 2.116x, 2.748x, and 1.641x; RSS ratios were 1.342x, 1.342x, and 1.350x. This does not establish a performance improvement. The remaining gap must be investigated with a profile that identifies the dominant post-processing or runtime cost before further optimization claims.

## 2026-10-14 literal-pool native reference boundary closure

The native admission boundary previously allowed a `STRING_CONSTANT` body to
enter an ABI that carried only scalar immediates and generic operation plans.
That allowed a source literal index to reach heap-reference validation as if it
were a runtime payload. The boundary now treats the literal pool as the sole
native reference-producing operation: admission, linear execution, native
helpers, and managed fallback all call the authenticated typed literal-pool
kernel. `indexOfFrom(string, string, int)` was restored on this contract and
the VJ Blog tag scanner uses it.

ReleaseFast build, the VJ Blog GA correctness gate, clean-machine onboarding,
and the guarded ReleaseSafe component test gate passed after the change. Code
review found no P1, P2, or P3 issue.

The first post-fix source-lane comparison used three alternating qualified
pairs at concurrency 1 and 16. Every response passed status, body, header,
side-effect, and shutdown validation. This cohort is diagnostic only and is
below the ten-pair scoring gate:

| Concurrency | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 1.067x | 0.872x | 1.177x | 1.000x* | 1.291x |
| 16 | 0.980x | 1.424x | 0.581x | 1.000x | 1.283x |

`*` CPU has only two finite paired observations in the three-round cohort.
These measurements do not establish final parity, but they confirm that the
literal-pool fix does not reintroduce the invalid-owner failure. Raw evidence:
`docs/plan/evidence/20261014-vjblog-literal-pool-fix-source/source-node.json`.

## 2026-10-14 literal-pool checked-artifact ten-round comparison

The ordinary checked-program-artifact lane completed ten qualified pairs at
concurrency 1, 4, and 16. Response status, body, headers, side effects, and
shutdown validation passed for every pair. The artifact lane is within the
initial Node-equivalence gate for startup, throughput, p95 latency, and RSS;
per-response CPU remains unknown because process sampling produced fewer than
ten finite observations.

| Concurrency | Ready | Throughput | p95 | CPU/response | End RSS |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.409x | 0.978x | 0.969x | Unknown | 0.435x |
| 4 | 0.408x | 1.283x | 0.586x | Unknown | 0.436x |
| 16 | 0.412x | 1.329x | 0.631x | Unknown | 0.442x |

Ratios are VJ divided by Node for time and resource metrics, and VJ divided
by Node for throughput after the benchmark's normalization. The result is
valid only for this fixed VJ Blog application, checked artifact, environment,
and workload; it does not establish whole-language completion. Raw evidence:
`docs/plan/evidence/20261014-vjblog-literal-pool-fix-artifact10/program-node.json`.

## 2026-10-14 Darwin task-accounting CPU closure

The ten-round source and checked-artifact comparisons were repeated with the
repository's admitted Darwin task-info observer. This replaces the coarse
`ps` fallback for CPU acceptance. Every pair at concurrency 1, 4, and 16
passed response equivalence and the minimum-pair gate; all CPU metrics now have
ten finite observations.

| Lane / concurrency | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| Source / 1 | 1.118x | 0.977x | 0.963x | 0.665x | 1.289x |
| Source / 4 | 1.106x | 1.311x | 0.610x | 0.692x | 1.289x |
| Source / 16 | 1.230x | 1.330x | 0.620x | 0.693x | 1.288x |
| Checked artifact / 1 | 0.384x | 0.959x | 0.886x | 0.644x | 0.435x |
| Checked artifact / 4 | 0.409x | 1.373x | 0.553x | 0.673x | 0.437x |
| Checked artifact / 16 | 0.409x | 1.330x | 0.629x | 0.670x | 0.442x |

Ratios are VJ divided by Node; lower is better for time, CPU, and memory,
while higher is better for throughput. The source lane remains within the
initial independent 2.0x gates, including CPU and RSS. These results cover the
fixed VJ Blog workload only and do not establish the whole-language completion
requirements. Evidence:

- `docs/plan/evidence/20261014-vjblog-literal-pool-fix-source10-cpu/source-node.json`
- `docs/plan/evidence/20261014-vjblog-literal-pool-fix-artifact10-cpu/program-node.json`
- `/tmp/vj-benchmark-tools/process-observer` (observer used; source is
  `scripts/benchmarks/process_metrics_darwin.cpp`)

## 2026-10-14 Express-shaped five-tier product matrix

The Express-shaped HTTP workload completed ten rounds at concurrency 1, 4,
and 16 for Node, source-cold VJ, checked-program VJ, and AOT VJ. The normal
product command was used for each VJ lane. Every response validated the exact
status and body contract, keep-alive reuse was observed, and all 120 process
runs completed with graceful shutdown. The same checked package owns the VJ
source, program, and AOT lanes; the AOT lane additionally entered authenticated
optimized-tier admission.

| Lane / concurrency | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| Source / 1 | 0.903x | 1.595x | 0.594x | 0.282x | 0.269x |
| Program / 1 | 0.897x | 1.622x | 0.526x | 0.270x | 0.199x |
| AOT / 1 | 0.898x | 1.734x | 0.437x | 0.234x | 0.223x |
| Source / 4 | 0.961x | 2.424x | 0.294x | 0.259x | 0.269x |
| Program / 4 | 0.966x | 2.295x | 0.287x | 0.263x | 0.198x |
| AOT / 4 | 0.959x | 2.912x | 0.209x | 0.204x | 0.222x |
| Source / 16 | 0.965x | 2.485x | 0.198x | 0.226x | 0.268x |
| Program / 16 | 0.976x | 2.388x | 0.207x | 0.225x | 0.200x |
| AOT / 16 | 0.965x | 2.910x | 0.158x | 0.183x | 0.223x |

Ratios are VJ divided by Node; lower is better except throughput. This matrix
passes the initial independent gates for every Express lane. It proves product
coverage for the Express-shaped workload, but it does not by itself close the
full-language acceptance audit or all lifecycle and invalidation cases.
Evidence: `docs/plan/evidence/20261014-vj-express-five-tier-cpu/report.json`.

## 2026-10-14 lifecycle and invalidation gate revalidation

The complete local VJ Blog GA gate was rerun against the current ReleaseFast
component runtime. It passed checked-package dependency invalidation, package
cycle rejection, clean-machine startup, compiler-free artifact startup, schema
bootstrap/idempotence/transaction recovery/reconnect, publish-worker source and
artifact execution, timer-driven worker cancellation and clean shutdown, async
host effects, real HTTP API contracts, JWT authentication/security, and the
Linux client substitute. This revalidates the lifecycle and invalidation
boundaries after the literal-pool native reference change.

The continuous product-tier gate also passed on the current checked package:
26 native promotions, JIT publication for the exercised route graph, trace
publication, and zero deoptimizations. These gates establish current VJ Blog
product evidence; full-language completion still requires the remaining
Express and language-wide semantic/lifecycle audit.

## 2026-10-14 ordinary-path ownership audit

The current owner and cutover checks passed against the maintained artifact
root. The component product owner check found no retired product-session owner
on the ordinary product path. The representative HTTP contract passed source
and program JSON/error/shutdown cases. Async route dispatch passed source and
program settlement, allocation pressure, continuation headers, and rejection;
the async handler and middleware contracts also passed their negative and
response-dispatch cases. The component-tier test passed typed product-session
initialization, interleaved roots, terminal failure, and retained managed
results. This is current evidence that Express-shaped HTTP uses the unified
component runtime owner; it is not a claim that every language feature has
finished acceptance.

## 2026-10-14 ReleaseSafe full-suite verification

The guarded ReleaseSafe test entry completed with exit status zero. The
visible suites covered parser state, token streams, memoization, LL(*) parser
recovery and diagnostics, grammar reachability/action ownership, VJ grammar,
component product sessions, closure promotion and capture transfer, and all
reported allocation-failure rollback positions. The reported parser/grammar
sub-suites had zero failures (including 260/260 LL(*) parser checks, 64/64
grammar checks, and 28/28 VJ grammar checks). This is repository-wide
correctness evidence for the current source state, not a claim that the
mainstream-language goal has completed its full semantic coverage audit.

## 2026-10-14 runtime checker ownership repair

The retired GC and task/actor checker scripts were still invoking removed
`test-gc`, `test-async`, and deleted fixture APIs. They were replaced with
current component-owner checks and ordinary VJ Blog product gates. The GC
owner test is now an explicit `test-component-gc` executable in the guarded
build graph and is a dependency of the aggregate `test` step; it links the
same direct component owner used by the scheduler test. The test now publishes
function plans through the current lazy body owner before exercising frame
root retention, collection leases, collection, and frame retirement. It no
longer assumes the retired eager managed-call fixture.

Evidence:

- `scripts/maintenance/vj_build.sh test-component-gc -Doptimize=ReleaseSafe`
  passed.
- `python3 scripts/checks/runtime/check_vj_gc_resource_boundaries.py` passed;
  its aggregate test and host cleanup gates passed.
- `python3 scripts/checks/runtime/check_vj_task_actor_supervision_contract.py`
  passed; its aggregate test and async route/worker shutdown gates passed.
- The prior static-only GC coverage hole is closed because the maintained GC
  executable now runs in the default test graph.

This closes an acceptance-infrastructure defect and validates the current
owner boundaries. It does not claim completion of the mainstream-language
performance or full semantic acceptance goal.

The GC regression was tightened after review: the fixture now leaves the
`dead` allocation out of all frame roots and asserts that the first collection
reclaims it while the published `live` root remains readable. This closes the
false-positive case where a sweep could retain every object and still pass.

The GC checker now runs `test-component-gc` explicitly before the aggregate
`test` step. This makes the owner-level collection evidence direct and keeps
the aggregate dependency as a separate integration check.

## 2026-10-14 authenticated native-image fallback regression

The coordinated tier owner already rejected an incompatible native image and
recompiled the authenticated checked program for the fallback path, but this
failure boundary lacked an owner-level regression. `component_product_session_test`
now constructs an image with a mismatched emitter version, starts the ordinary
`ComponentJobRuntime`, asserts that the fallback event is emitted, and verifies
that runtime creation succeeds without an error. The fallback therefore keeps
the same checked-program owner instead of accepting foreign machine code or
silently dropping to an unrelated runtime.

Validation: `scripts/maintenance/vj_build.sh test -Doptimize=ReleaseSafe`
passed with exit status zero. This adds fallback evidence; package generation
invalidation and full language acceptance remain separate open gates.

## 2026-10-14 request cancellation late-commit regression

The existing async HTTP gate only checked that the server stayed healthy after
an aborted client connection. It did not prove that the suspended handler was
cancelled before it could commit a response. The abort fixture now awaits the
real `std.clock` suspension before emitting a late-commit marker. The product
gate closes the client socket, verifies health, and fails if the marker appears
in either the source or checked-program process logs.

Validation: `scripts/checks/product/vjblog/check_vjblog_async_route_http.sh`
passed for both source and checked-program lanes. This is current request
cancellation evidence; broader cancellation/failure coverage remains open.

## 2026-10-14 optional-tier fallback boundary regression

The tier lifecycle fixture now covers two negative promotion boundaries in
addition to successful five-tier publication. A body that cannot provide a
contiguous nonallocating trace region is rejected by trace admission, and an
ordinary non-AOT package rejects optimized-native preparation rather than
recompiling baseline code under an optimized label. Both cases retain the
same typed-slot/native owner as the valid fallback.

Validation: `scripts/maintenance/vj_build.sh test -Doptimize=ReleaseSafe`
passed with 260/260 parser assertions, 64/64 grammar assertions, 28/28 VJ
grammar assertions, and the component product/tier regressions. No new Node.js
comparison was run.

## 2026-10-14 deferred-body admission boundary

Component admission now rejects a lazy executable body when neither a complete source lowering owner nor an authenticated package-generation owner is retained. This prevents a malformed artifact from constructing a runtime successfully and deferring the ownership failure until its first request. The product regression suite constructs an orphan lazy body and verifies the rejection message. ReleaseSafe `test-component-product` passed.

## 2026-10-14 post-admission GA revalidation

The VJ Blog GA gate was rerun after the orphan deferred-body admission change. Checked-package invalidation and cycle rejection, compiler-free artifact startup, schema lifecycle, publish-worker source and artifact execution, timer cancellation and shutdown, filesystem and crypto host effects, real HTTP API contracts, JWT security, and the Linux client substitute all passed. No new Node.js comparison was run because this was a correctness revalidation.

## 2026-10-16 current lowering-owner audit

The latest ordinary VJ Blog source trace confirms that the legacy AST fallback is not on this product path: `cpp.lowering.instances.ast-fallback-functions=0`. The lowering owner consumed 255 authenticated summary bodies, 15,872 body facts, and 2,016 call facts. The remaining measured lowering cost therefore belongs to authenticated fact interpretation and call-instance admission, not a second AST traversal or a legacy VM selector. This narrows the next optimization boundary without changing semantic coverage or benchmark rules.

## 2026-10-16 fact-admission index allocation reduction

The first implementation change against the measured fact-admission boundary now reserves the authenticated call-fact index, per-owner index, body-fact map, body-summary map, and summary validation sets from published cardinalities before ingestion. This removes repeated hash-table growth during package lowering without skipping any fact validation or changing ownership. ReleaseSafe `test-component-product` passed. A performance effect is not claimed until the same source-cold trace is rerun under the benchmark protocol.

## 2026-10-16 fact-admission reserve diagnostic

A three-round ordinary VJ Blog source-lane trace was collected after the index-reserve change. The median phases were 2.404 ms for call-fact indexing, 1.688 ms for body scanning, 10.762 ms for execution-instance collection, and 15.988 ms for checked-program lowering. The result is diagnostic only: it is not paired with Node.js and is not treated as a performance improvement. Raw evidence: `docs/plan/evidence/20261016-fact-admission-index-reserve-r3/`.

## 2026-10-16 authenticated call-structure index

`publish_reference_metadata` previously scanned every expression structure for each callable use. It now uses a per-function authenticated expression-to-structure index built once from the sealed summary, while retaining duplicate and missing-structure rejection. ReleaseSafe `test-component-product` passed. In an adjacent three-round source trace, execution-instance collection moved from a 10.762 ms median with only capacity reservations to 9.324 ms, and checked-program lowering moved from 15.988 ms to 13.827 ms. This is a diagnostic delta, not a final performance claim; the full paired Node.js workload must still be rerun.

Raw evidence: `docs/plan/evidence/20261016-call-structure-index-r3/`.

## 2026-10-14 lazy typed-body materialization

The source admission path no longer seals every `CheckedTypedBody` during
`CheckedExecutionInstances::collect`. Semantic admission still requires the
complete authenticated body summary and fact indexes before publication.
Execution-product sealing now belongs to the generation-owned
`typed_body_for(owner)` provider. It seals one owner under a mutex, publishes
an immutable shared result, and reuses that result for concurrent deferred
lowering requests. Artifact publication continues to request all lazy bodies
explicitly through its existing materialization step.

This closes the boundary between semantic package completeness and executable
body materialization. `body_owner_complete()` now checks the authenticated
semantic body product rather than requiring all execution indexes to have been
allocated already. No AST or analyzer fallback was added.

Validation:

- `scripts/maintenance/vj_build.sh test-component-product -Doptimize=ReleaseSafe`: passed.
- Full `ReleaseFast` product build: passed.
- `bash scripts/checks/product/vjblog/check_vjblog_ga.sh`: passed.
- Three-round ordinary VJ Blog source diagnostic trace: all health and 30/30
  workload responses validated; evidence is in
  `docs/plan/evidence/20261016-lazy-typed-body-r3/`.
- The trace has no eager `typed-body-seal` phase. Median collection decreased
  from 9.747 ms to 3.742 ms, and checked-program lowering from 14.371 ms to
  8.267 ms on the compared diagnostic runs. These are internal attribution
  measurements, not a Node.js parity claim.

Remaining work is to review the provider under concurrent artifact and
component publication, then continue root-cause attribution for the remaining
package admission and deferred-lowering costs before any new Node comparison.

## 2026-10-14 package admission pass attribution

A temporary profile at the package owner boundary measured the retained VJ Blog
application modules after `module_loader_admit_parsed_module()`. The 19 module
admissions account for approximately 25 ms of ordinary source startup. Semantic
validation (pass 2) dominates the cost; declaration collection and type
resolution are small, and parsing/import indexing are not the owner of this
latency.

This rules out another execution-side cache as the root fix. The current design
still performs a complete body validation pass for every application module in
a source-cold launch. The next package-level design must either reuse an
authenticated semantic validation product with source/dependency invalidation,
or validate independent modules in a dependency-safe parallel phase. Any
reuse must retain complete static validation before user-visible effects and
must fail closed on changed source, package identity, compiler contract, or
transitive dependency.

Evidence: `docs/plan/evidence/20261014-package-admission-pass-profile/`.
The temporary profiler was removed after acquisition.

## 2026-10-14 lazy typed-body source-cold acceptance sample

After the generation-owned lazy typed-body change, the ordinary source-cold VJ
Blog public-read path was compared with the equivalent Node control using ten
qualified pairs and 300 validated requests at concurrency 1. The result passed
the initial independent thresholds: readiness `1.051x`, all-path readiness
`1.053x`, throughput `0.758x`, p95 `1.229x`, CPU per validated response
`1.000x`, and RSS `1.107x` of Node. Evidence:
`docs/plan/evidence/20261014-lazy-typed-body-source-node-r10/`.

This is a regression check for the typed-body boundary, not full goal
completion. Artifact, AOT, mutation/background, and broader concurrency gates
remain separate.

## 2026-10-14 post-edit indexed Markdown scan

The Markdown replacement scanner now searches the original string with
`strings.indexOfFrom` instead of creating a copied suffix before every search.
The change covers tag discovery, paragraph scanning, task-list inputs, heading
and anchor closing tags, image tags, and quoted attribute values. The C++ host
boundary was corrected at the same time: `StringHostIndexOfFrom` must publish
two string views before reading its numeric start argument. The previous count
of one caused a real null optional dereference in the first post-edit run.

ReleaseFast rebuilt successfully and the complete VJ Blog GA gate passed after
that fix. The corrected ten-round source-cold post-edit comparison produced
qualified pairs at concurrency 1, 4, and 16, with all response and persistence
checks passing. Throughput ratios were `0.420x`, `0.394x`, and `0.375x`; p95
ratios were `1.968x`, `2.560x`, and `1.634x`; CPU ratios were `3.000x`,
`2.000x`, and `3.000x`. Readiness remained near parity (`1.058x`, `1.094x`,
and `1.054x`). The workload still fails the throughput and CPU gates, so the
indexing change is not claimed as a goal-level improvement.

The result narrows the remaining bottleneck: eliminating copied suffix
searches was insufficient. The next owning boundary is the transformation
pipeline's per-character `substring` allocation and repeated intermediate
string materialization. It must be redesigned around indexed views and one
builder/materialization pass, then revalidated with the same equivalent
post-edit workload.

Evidence: `docs/plan/evidence/20261014-vjblog-post-edit-index-scan-r10/`.

## 2026-10-14 post-edit Markdown allocation redesign

The remaining post-edit transformation hot paths were redesigned around indexed
segments and one final materialization. `collapseTagWhitespace` now locates
`>\n...<` regions with `indexOfFrom`, validates only the intervening newline
run, and appends source ranges to one parts array. `slugifyHeading` now uses
scalar splitting plus `concatParts`, retaining separator coalescing and trailing
separator removal without repeated growth of the output string.

Validation:

- ReleaseFast product build: passed.
- `bash scripts/checks/product/vjblog/check_vjblog_ga.sh`: passed.
- Ten qualified source-cold VJ/Node pairs at each concurrency 1, 4, and 16:
  all response, header, mutation-persistence, and execution-path checks passed.
- Readiness ratios: `1.019x`, `1.124x`, `1.111x`.
- Throughput ratios: `0.676x`, `0.642x`, `0.622x`.
- p95 ratios: `1.267x`, `1.488x`, `1.046x`.
- CPU ratios: `1.833x`, `1.417x`, `1.500x`.
- RSS ratios: `1.181x`, `1.180x`, `1.178x`.

This is the first post-edit workload result that passes every initial independent
threshold at all tested concurrency levels. It does not establish completion of
the VJ goal: public-read, category-edit, admin-read, artifact, promoted, AOT,
and broader lifecycle gates remain independently required.

Evidence: `docs/plan/evidence/20261014-vjblog-post-edit-markdown2-r10/`.

## 2026-10-14 post-edit artifact and AOT coverage

The optimized Markdown pipeline was validated on the same authenticated
post-edit workload through all three ordinary execution products:

- source-cold `vj run`: ten qualified pairs at concurrency 1, 4, and 16;
  throughput ratios `0.673x`, `0.666x`, `0.626x`; p95 ratios `1.363x`,
  `1.645x`, `1.023x`; CPU ratios `1.750x`, `1.333x`, `1.500x`; RSS ratios
  `1.180x`, `1.179x`, `1.178x`;
- checked-program artifact: throughput ratios `0.691x`, `0.683x`, `0.669x`;
  p95 `1.167x`, `1.427x`, `0.938x`; CPU `1.417x`, `1.333x`, `1.500x`;
- whole-program AOT artifact: throughput ratios `0.725x`, `0.689x`, `0.676x`;
  p95 `1.234x`, `1.527x`, `0.903x`; CPU `1.333x`, `1.333x`, `1.500x`.

All three paths passed readiness, response, required-header, mutation-persistence,
and shutdown validation. Every independent initial threshold passes in each
matrix. The AOT and checked-program reports also show lower RSS than Node.

The source matrix was reacquired after fixing the consecutive-newline fast-path
semantic regression identified by review. That fix is included in the current
source, program, and AOT evidence set.

Evidence:

- `docs/plan/evidence/20261014-vjblog-post-edit-markdown3-source-r10/`
- `docs/plan/evidence/20261014-vjblog-post-edit-program-r10/`
- `docs/plan/evidence/20261014-vjblog-post-edit-aot-r10-final/`

## 2026-10-14 post-edit program recheck after semantic fix

The checked-program matrix was reacquired after the consecutive-newline fast-path
fix so that the current source, program, and AOT evidence use the same source
revision. Ten qualified pairs were obtained at concurrency 1, 4, and 16.
Throughput ratios were `0.680x`, `0.693x`, and `0.645x`; p95 ratios were
`1.292x`, `1.381x`, and `1.001x`; CPU ratios were `2.000x`, `1.333x`, and
`1.333x`; RSS ratios were `0.458x`, `0.464x`, and `0.478x`. Every independent
threshold passes.

Evidence: `docs/plan/evidence/20261014-vjblog-post-edit-markdown3-program-r10/`.

## 2026-10-14 current ReleaseSafe regression gate

After the Markdown scanner redesign and the consecutive-newline semantic fix, the
full ReleaseSafe test target completed with 130 tests and 260 passing assertions,
with zero failures. The complete VJ Blog GA gate also passed on the same build.
The remaining source wrapper process was still performing dependency/build
cleanup when this entry was recorded; the test result itself is complete and
successful.

## 2026-10-14 asynchronous route and boundary gates

The current ReleaseFast artifact passed the ordinary VJ Blog asynchronous HTTP
lifecycle check for both source and checked-program lanes. Success, rejected
async work, client abort, post-abort health, and process cleanup all passed.
The checked-package route-boundary gate also passed success, 404, and 405
contracts with the expected boundary reason.

Evidence:

- `docs/plan/evidence/20261014-vjblog-async-route-http-r1/`
- `docs/plan/evidence/20261014-vjblog-route-boundary-r1/`

## 2026-10-14 current coordinated tier reachability report

The current linked checked-program path was reacquired with a persistent report
for 120 validated `/api/posts` responses. The trace recorded typed-slot fallback
and promotion enablement, native baseline publication, 26 native promotions, 26
JIT publications, two trace publications, handler-level native and JIT
publication for `publicPostListRoutes::handlePosts`, and zero deoptimizations.
This is a one-round reachability/correctness gate, not a Node performance claim.

Evidence: `docs/plan/evidence/20261014-vjblog-component-tier-current-r1/`.

## 2026-10-14 coordinated tier reachability ten-round gate

The ordinary checked-program VJ Blog path completed ten rounds of the real
`/api/posts` workload, 120 requests per round. All 1,200 responses validated
status, body, headers, process exit, and graceful shutdown. The same immutable
checked-program owner published the native baseline in all ten rounds, crossed
260 native promotions, published 260 JIT entries, and published 20 trace
entries. Deoptimization count was zero in every round; throughput ranged from
3,234 to 3,674 requests/s (diagnostic only, with no Node comparison).

This upgrades ordinary-product execution evidence for the coordinated tiers.
It does not close generation replacement/invalidation or prove that every
optional tier survives a source/package mutation; those remain separate gates.

Evidence: `docs/plan/evidence/20261014-vjblog-component-tier-r10/`.

## 2026-10-14 current semantic validation reprofile

The earlier package-admission profile attributed approximately 25 ms to
application-module semantic validation, but that result predates the current
authenticated semantic-pack path. A fresh ordinary `vj run vjblog/api.vj`
profile with `VJ_SEMANTIC_PROFILE_DETAIL=1` and
`VJ_SEMANTIC_PROFILE_DETAIL_ALL=1` now records 6.659 ms across seven modules
and 148 validation declarations. The largest current owners are
`authLoginRoutes.vj` at 2.223 ms and `adminReadRoutes.vj` at 2.043 ms;
`taxonomyMutationRoutes.vj` contributes 1.291 ms.

This invalidates the old 25 ms attribution as a current bottleneck claim. The
semantic-pack boundary is working for the other modules. The next optimization
must measure repeated validation work inside these remaining owners or move
their authenticated products into the package artifact; it must not add an
execution-side cache or weaken complete static validation. This is diagnostic
evidence only and contains no Node.js performance claim.

Evidence: `docs/plan/evidence/20261014-current-semantic-validation-profile-r1/`.

## 2026-10-14 post-profile VJ Blog GA revalidation

The complete `scripts/checks/product/vjblog/check_vjblog_ga.sh` gate passed
after the current semantic-owner profile. It revalidated package invalidation
and cycle rejection, clean-machine source startup, compiler-free checked
artifact startup, schema recovery and reconnect, publish-worker scheduling and
cancellation, filesystem and crypto host effects, real public and authenticated
HTTP routes, JWT replay/forgery/CORS boundaries, client packaging, and the
Linux container substitute. This confirms that the profile instrumentation did
not change the ordinary product contract. It is correctness evidence, not a
new Node.js performance result.

## 2026-10-14 generation replacement chain

A two-generation ordinary checked-artifact chain now covers source mutation and
rebuild. `api-v1.vjp` was built from the current VJBlog source and executed with
the normal linked-artifact product path. A copied source tree then received a
change in `replacementMarkdown.vj`, producing `api-v2.vjp` with a distinct
SHA-256 digest. Both generations independently served 20 validated `/api/posts`
responses, passed body/header/status equivalence, exited cleanly, and published
the coordinated tier sequence. No deoptimization or forced shutdown occurred,
and the original artifact remained immutable.

This closes the artifact-level proof that a new source generation creates a new
execution image instead of reusing the old artifact bytes or its publication
state across processes. The remaining gap is an in-process generation swap with
requests in flight: the existing executable-body registry test covers stale
single-flight results, but a product-level hot replacement and invalidation gate
has not yet been measured.

Evidence: `docs/plan/evidence/20261014-generation-replacement-v1/`.

## 2026-10-14 in-process tier retirement

The coordinated tier owner now has an explicit retirement epoch. Publishing a
replacement generation can retire the old owner without destroying frames that
still hold it: native baseline, optimized, JIT, and trace publications are
removed atomically, promotion feedback is disabled, and background compilation
must pass a serialized check before publication. The typed-slot interpreter
remains the only valid fallback for an old frame.

The ReleaseSafe component-product gate reached all optional tiers, retired the
owner, and verified that the old owner could no longer promote or prepare a
trace. This closes the tier-level invalidation race. Product-level replacement
of the complete HTTP runtime owner, with request draining and atomic runtime
publication, remains unimplemented and is the next lifecycle integration gate.

Evidence: `docs/plan/evidence/20261014-inprocess-tier-retirement-v1/`.

## 2026-10-14 post-retirement GA regression

After adding the serialized tier retirement boundary, the complete
`scripts/checks/product/vjblog/check_vjblog_ga.sh` gate passed again. Package
invalidation, source and artifact startup, schema recovery, worker scheduling
and cancellation, host effects, real public and authenticated HTTP routes,
JWT/CORS protections, client packaging, and the Linux container substitute all
remained green. This is a correctness regression result; it does not change the
separate Node.js performance measurements.

## 2026-10-14 runtime generation owner

The replacement engine now has an RCU-style `ComponentRuntimeGenerationOwner`.
It publishes complete `ComponentJobRuntime` generations, gives new requests a
lease on the current immutable owner, retires the old tier owner at publication,
and exposes a drain wait that completes only after all old leases are released.
The component product test verified generation 1 to generation 2 publication,
old-tier retirement, new-lease selection, timeout while an old lease remained,
and successful drain after release.

This establishes the runtime lifetime contract needed for hot replacement. The
remaining integration work is to make the live HTTP coordinator acquire these
leases per request and swap listeners through the owner while requests are in
flight.

Evidence: `docs/plan/evidence/20261014-runtime-generation-owner-v1/`.

## 2026-10-14 HTTP coordinator generation lease integration

The ordinary product path now publishes its runtime through
`ComponentRuntimeGenerationOwner`. The HTTP coordinator acquires and retains a
lease for the listener lifetime, so every request, scheduler task, heap root,
host effect, and tier publication remains attached to one immutable runtime
until the coordinator drains and closes.

The full VJBlog GA gate passed after this integration, including real public and
authenticated HTTP, request cancellation, database recovery, host effects,
artifact startup, and graceful shutdown. A live listener-to-listener replacement
scenario is still required to prove swapping two coordinators on one service
endpoint while requests are in flight.

Evidence: `docs/plan/evidence/20261014-runtime-generation-owner-v1/`.

## 2026-10-14 same-endpoint HTTP generation handoff

The component product gate now creates two complete HTTP runtimes on one
`HostLoop` and one fixed TCP endpoint. Generation 1 starts first; publication of
generation 2 retires generation 1, the old coordinator drains and closes its
listener, and generation 2 then binds the same endpoint successfully. The new
coordinator also drains and closes cleanly.

This verifies listener ownership ordering and generation lease retention at the
real coordinator boundary. A request-in-flight handoff with an admitted socket
and response still needs a separate external HTTP concurrency acquisition.

Evidence: `docs/plan/evidence/20261014-runtime-generation-owner-v1/`.

## 2026-10-14 request-in-flight generation handoff

The same-endpoint gate now uses real TCP clients. The first request is admitted
into generation 1; the coordinator starts draining at the admission boundary,
yet the already-admitted request completes with the generation-1 response. Only
after that listener closes does generation 2 bind the same endpoint, and a second
TCP request receives the generation-2 response. Both coordinators then shut down
cleanly on the owner loop.

This closes the request-in-flight generation handoff and drain contract at the
component HTTP boundary. It remains lifecycle evidence, not a Node.js
performance comparison.

Evidence: `docs/plan/evidence/20261014-runtime-generation-owner-v1/`.

## 2026-10-14 post-handoff GA regression

After adding the request-admission observation boundary and real TCP generation
handoff, the complete VJBlog GA gate passed again. Source and artifact startup,
package invalidation, schema recovery, worker cancellation, host effects, public
and authenticated HTTP, JWT/CORS checks, client packaging, and the Linux
container substitute remained green.

## 2026-10-14 current equivalent VJBlog benchmark

The current ReleaseFast product was measured on the real `/api/posts` HTTP
workload with ten qualified round pairs for the linked checked artifact lane.
Each pair validated the response and execution path before scoring. The Node
side used the script's ordinary `node-equivalent` lane; no prepared or
benchmark-only path was used. Median VJ/Node values were:

| Concurrency | Startup (ms) | Throughput (requests/s) | p95 (ms) | CPU/response (ms) | RSS (bytes) |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 27.35 / 67.22 (0.40x) | 4049 / 4960 (0.82x) | 0.323 / 0.334 (0.96x) | 0.185 / 0.202 (0.92x) | 34,127,872 / 78,692,352 (0.43x) |
| 4 | 26.96 / 66.33 (0.41x) | 7635 / 7599 (1.00x) | 0.811 / 1.033 (0.80x) | 0.168 / 0.174 (0.96x) | 34,242,560 / 79,020,032 (0.43x) |
| 16 | 26.87 / 63.51 (0.42x) | 7483 / 7470 (0.99x) | 2.643 / 8.994 (0.28x) | 0.177 / 0.179 (1.01x) | 35,012,608 / 79,290,368 (0.44x) |

The linked artifact lane therefore meets the initial 2x resource and latency
gate in this workload. The ten-round cold-source acquisition also met the
sample gate. Its median VJ/Node startup ratios were 1.09x, 1.03x, and 1.10x
at concurrency 1, 4, and 16; throughput ratios were 0.78x, 1.00x, and 0.97x.
Source RSS ratios were 1.08x, 1.08x, and 1.08x. Thus this workload is within
the initial 2x gate for the reported metrics, while the single-concurrency
source throughput remains the largest measured gap.

Evidence: `docs/plan/evidence/20261014-current-vjblog-linked-node-r10/` and
`docs/plan/evidence/20261014-current-vjblog-source-node-r3/`.

## 2026-10-14 adaptive database read dispatch

Sampling identified an unconditional owner-to-worker round trip for ordinary
read-only database queries as the dominant single-request throughput cost. A
first inline-only experiment improved the concurrency-1 source ratio from
0.79x to 0.87x, but serialized concurrent reads and reduced the concurrency-4
and concurrency-16 ratios. The product path now selects inline reads only
when one HTTP request is active and retains worker dispatch when multiple
requests are active. SQLite writer reservation and contention handling remain
the admission authority; this is a scheduling decision, not a semantic
database shortcut.

The ten-round source acquisition after this change remained equivalent and
passed the sample gate. Median VJ/Node ratios were:

| Concurrency | Startup | Throughput | p95 | CPU/response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 1.032x | 0.858x | 0.882x | 0.848x | 1.078x |
| 4 | 0.987x | 0.988x | 0.844x | 0.975x | 1.077x |
| 16 | 1.036x | 0.991x | 0.304x | 1.002x | 1.080x |

This confirms the queue round trip as a real bottleneck for the isolated
single-request path without introducing a concurrency regression. The package
admission transaction also now restores the loader's deferred-body setting on
all exits, rejects incomplete owners before sealing, and clears partial owner
indexes on failure; body lowering therefore consumes only a complete semantic
owner. These boundaries passed the component-product and VJBlog GA gates.

Evidence: `docs/plan/evidence/20261014-current-vjblog-source-adaptive-inline-r10/`.

## 2026-10-14 current VJBlog artifact and AOT Node comparison

The current VJBlog `/api/posts` workload now has ten-round paired Node
comparisons for both ordinary checked-program artifacts and AOT artifacts.
Every included response passed the existing status, body, header, and
execution-path qualification. Median VJ/Node ratios are:

| Lane | Concurrency | Startup | Throughput | p95 | CPU/response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| checked program | 1 | 0.388x | 0.835x | 0.964x | 1.000x | 0.432x |
| checked program | 4 | 0.411x | 1.006x | 0.810x | 1.000x | 0.432x |
| checked program | 16 | 0.437x | 0.963x | 0.309x | 1.000x | 0.442x |
| AOT | 1 | 0.436x | 0.859x | 1.036x | 1.000x | 0.685x |
| AOT | 4 | 0.428x | 0.980x | 0.882x | 1.000x | 0.680x |
| AOT | 16 | 0.456x | 0.938x | 0.303x | 1.000x | 0.687x |

Both lanes independently satisfy the initial 2x acceptance thresholds for
this workload. CPU ratios are quantized by the short 120-request sample and
remain recorded as measured values; longer runs are still needed before using
them to distinguish small CPU differences. These results close the current
artifact and AOT evidence gap for VJBlog, but do not yet establish the five
tier-specific baseline/promotion/steady-state matrix.

Evidence:
`docs/plan/evidence/20261014-current-vjblog-program-node-r10/report.json`
and
`docs/plan/evidence/20261014-current-vjblog-aot-node-r10/report.json`.

## 2026-10-14 replacement correctness boundary

The current component owner and package checks pass without reintroducing the
retired `vj-express` transport owner: component owner audit, retired-import
audit, dependency invalidation, and package-cycle rejection all pass. VJBlog
async route success/rejection/abort cleanup, host effects, publish-worker
cancellation, and the continuous promotion gate also pass. The promotion gate
observed the coordinated runtime tiers (native baseline, native promotion,
JIT publication, and trace publication) with zero deoptimizations in the
representative run.

This is correctness and tier evidence only. It does not close the full goal:
the Express-shaped workload still needs a complete current ordinary-path
correctness gate, and all source/artifact/steady-state metrics must be
maintained per workload before the replacement can be declared complete.

The current Express-shaped gate has now been closed for its defined contract:
`check_vj_http_representative_contract.sh` passed the source, checked-program
artifact, and AOT lanes, covering readiness, routed JSON, valid and invalid
request bodies, unknown routes, method rejection, response headers, and
graceful shutdown. This is a correctness gate; it does not replace the
separate five-tier and Node.js performance evidence.

## 2026-10-14 current Express-shaped Node comparison

After the source, checked-program, and AOT correctness lanes passed, the
maintained `run_node_vj_http_benchmark.mjs` measured ten ordinary round pairs
for each concurrency. The workload is the same `/health`, routed JSON, valid
JSON body, invalid JSON body, unknown-route, and method-rejection contract;
responses were validated before scoring. Source, checked-program, and AOT
were each started through ordinary `vj run` paths. Mean VJ/Node ratios were:

| Lane | Concurrency | Ready | Throughput | p95 | CPU/response | RSS end |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| source | 1 | 0.906x | 1.199x | 0.756x | 0.436x | 0.277x |
| checked program | 1 | 0.912x | 1.168x | 0.846x | 0.440x | 0.208x |
| AOT | 1 | 0.904x | 1.263x | 0.690x | 0.385x | 0.231x |
| source | 4 | 0.971x | 1.591x | 0.540x | 0.413x | 0.276x |
| checked program | 4 | 0.964x | 1.637x | 0.535x | 0.400x | 0.209x |
| AOT | 4 | 0.974x | 1.859x | 0.455x | 0.348x | 0.229x |
| source | 16 | 0.974x | 1.757x | 0.705x | 0.372x | 0.282x |
| checked program | 16 | 0.965x | 1.716x | 0.755x | 0.366x | 0.217x |
| AOT | 16 | 0.978x | 1.901x | 0.663x | 0.339x | 0.228x |

All reported metrics are inside the initial independent acceptance thresholds
for this workload. This is a current equivalent result, not a claim that the
whole language goal is complete: the same evidence still needs to be tied to
tier-specific baseline, promotion, and steady-state labels and the VJBlog
workload matrix.

Evidence: `docs/plan/evidence/20261014-current-express-shape-node-r10/report.json`.

## 2026-10-14 owner-boundary defect fixes

Two admission defects were fixed at their owning boundaries. First, the
body-complete certificate no longer caches a transient incomplete result as a
permanent rejection. Deferred body materialization can now re-evaluate the
same source owner after its checked body products are published; only a
positive certificate is monotonic and cached.

Second, direct standard-library wrapper publication now runs the ordinary
semantic checker before any AST, import, symbol, or declaration-catalogue
mutation. This validates the wrapper's explicit signature and call/return
contract against the canonical compiler host type. The commit phase also
preflights host availability and removes transient import/call facts before
publishing the host-only owner, so checked graph admission cannot retain edges
to declarations that were removed from the published program.

Validation after these changes:

- `scripts/maintenance/vj_build.sh install-vj-release --release=fast`
- `scripts/maintenance/vj_build.sh test-component-product -Doptimize=ReleaseSafe`
- `check_vj_checked_package_invalidation.sh` and `check_vj_package_cycle_rejection.sh`
- `scripts/checks/product/vjblog/check_vjblog_ga.sh`

All passed. No benchmark result is attributed to this correctness repair; the
five-tier product matrix remains the next performance evidence gap.

## 2026-10-14 coordinated tier policy gate

The component runtime now exposes one product-level `VJ_COMPONENT_TIER_POLICY`
deployment policy with `typed-slot`, `native-baseline`, `tiered-jit`, `trace`,
and `full` modes. The policy gates optional publication only; every mode keeps
the same checked program, frames, scheduler, value model, GC roots, host
effects, cancellation, and fallback path. The default is `full`, so ordinary
runtime behavior is unchanged.

The maintained VJBlog component route gate was made policy-aware and executed
through the ordinary checked-program product path:

- `typed-slot`: zero optional tier events, 120 valid `/api/posts` responses;
- `native-baseline`: native baseline and native promotion only, 120 valid responses;
- `tiered-jit`: native baseline, native promotion, and JIT publication, 120 valid responses;
- `trace`: native baseline, native promotion, JIT, and trace publication, 120 valid responses;
- default `full`: all coordinated tier events, zero deoptimizations, 120 valid responses.

Observed one-round throughputs were approximately 3.57–3.80k requests/s for
these policy checks. They are tier-path correctness evidence, not Node.js
performance claims; the multi-round equivalent Node matrix remains separate.

The first policy-specific equivalent measurements are now archived for the
checked-program `/api/posts` workload. Each has five qualified VJ/Node pairs;
the benchmark correctly labels this sample as diagnostic-only until ten
qualified pairs are collected.

| Policy | Concurrency | Ready | Throughput | p95 | CPU/response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| typed-slot | 1 | 0.402x | 0.901x | 0.833x | 1.000x | 0.425x |
| typed-slot | 4 | 0.410x | 1.110x | 0.547x | 1.000x | 0.425x |
| typed-slot | 16 | 0.452x | 1.114x | 0.281x | 1.000x | 0.429x |
| native-baseline | 1 | 0.450x | 0.870x | 1.034x | 1.000x | 0.428x |
| native-baseline | 4 | 0.427x | 1.069x | 0.542x | 1.000x | 0.429x |
| native-baseline | 16 | 0.445x | 1.072x | 0.283x | 1.000x | 0.435x |

These are current ordinary checked-program runs with response and execution
path qualification. They are not final acceptance evidence because the round
count is five and CPU timing is quantized for this short request sample.
Evidence:
`docs/plan/evidence/20261014-vjblog-tier-policy-typed-slot-r5/report.json`
and
`docs/plan/evidence/20261014-vjblog-tier-policy-native-baseline-r5/report.json`.

Ten-round measurements are now available for the remaining policies with 500
validated `/api/posts` requests per process and concurrency. Every report has
60 qualified VJ/Node observations (10 rounds × 3 concurrencies × 2 lanes).
Median VJ/Node ratios are:

| Policy | Concurrency | Ready | Throughput | p95 | CPU/response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| tiered-jit | 1 | 0.401x | 0.764x | 1.076x | 1.143x | 0.486x |
| tiered-jit | 4 | 0.440x | 0.831x | 0.797x | 1.333x | 0.481x |
| tiered-jit | 16 | 0.452x | 0.821x | 0.878x | 1.333x | 0.483x |
| trace | 1 | 0.405x | 0.775x | 1.092x | 1.143x | 0.485x |
| trace | 4 | 0.419x | 0.819x | 0.826x | 1.333x | 0.483x |
| trace | 16 | 0.447x | 0.806x | 0.889x | 1.333x | 0.485x |
| full | 1 | 0.391x | 0.763x | 1.124x | 1.143x | 0.486x |
| full | 4 | 0.422x | 0.823x | 0.834x | 1.333x | 0.482x |
| full | 16 | 0.449x | 0.814x | 0.893x | 1.333x | 0.485x |

All listed metrics are inside the initial independent thresholds for this
workload. The evidence is current and equivalent, but it covers checked
artifact startup rather than source-cold startup and does not by itself close
the broader language goal.

Evidence:
`docs/plan/evidence/20261014-vjblog-tier-policy-tiered-jit-r10/report.json`,
`docs/plan/evidence/20261014-vjblog-tier-policy-trace-r10/report.json`, and
`docs/plan/evidence/20261014-vjblog-tier-policy-full-r10/report.json`.

## 2026-10-14 source-cold tier matrix

The same five policies were also exercised through ordinary source-cold
`vj run` startup. The full policy has ten qualified rounds; the other four
policies have five qualified rounds each and are therefore diagnostic-only
until their sample count reaches ten. Median VJ/Node ratios were:

| Policy | Concurrency | Ready | Throughput | p95 | CPU/response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| typed-slot | 1 | 1.002x | 0.738x | 1.182x | 1.143x | 1.118x |
| typed-slot | 4 | 0.981x | 0.876x | 0.720x | 1.000x | 1.116x |
| typed-slot | 16 | 1.014x | 0.885x | 0.866x | 1.286x | 1.110x |
| native-baseline | 1 | 1.017x | 0.747x | 0.997x | 1.143x | 1.125x |
| native-baseline | 4 | 0.996x | 0.859x | 0.736x | 1.333x | 1.122x |
| native-baseline | 16 | 1.004x | 0.859x | 0.841x | 1.333x | 1.113x |
| tiered-jit | 1 | 1.014x | 0.797x | 1.082x | 1.143x | 1.118x |
| tiered-jit | 4 | 1.020x | 0.853x | 0.776x | 1.333x | 1.121x |
| tiered-jit | 16 | 1.045x | 0.862x | 0.909x | 1.333x | 1.117x |
| trace | 1 | 1.040x | 0.748x | 1.116x | 1.143x | 1.130x |
| trace | 4 | 1.066x | 0.822x | 0.822x | 1.333x | 1.123x |
| trace | 16 | 0.999x | 0.820x | 0.967x | 1.429x | 1.115x |
| full | 1 | 1.010x | 0.757x | 1.048x | 1.143x | 1.127x |
| full | 4 | 1.007x | 0.833x | 0.855x | 1.310x | 1.120x |
| full | 16 | 1.040x | 0.852x | 0.879x | 1.333x | 1.116x |

The source-cold matrix is inside the initial independent thresholds for every
reported metric. It is separate from checked-artifact startup and uses the
same response and execution-path qualification. CPU values remain quantized
by the short request duration, so they are retained as measured evidence and
not treated as fine-grained CPU attribution.

Evidence:
`docs/plan/evidence/20261014-vjblog-tier-policy-source-typed-slot-r5/`,
`docs/plan/evidence/20261014-vjblog-tier-policy-source-native-baseline-r5/`,
`docs/plan/evidence/20261014-vjblog-tier-policy-source-tiered-jit-r5/`,
`docs/plan/evidence/20261014-vjblog-tier-policy-source-trace-r5/`, and
`docs/plan/evidence/20261014-vjblog-tier-policy-source-full-r10/`.

The four previously diagnostic source policies have now been rerun to the
full ten-round sample gate. Their final median VJ/Node ratios are:

| Policy | Concurrency | Ready | Throughput | p95 | CPU/response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| typed-slot | 1 | 1.018x | 0.787x | 0.979x | 1.071x | 1.126x |
| typed-slot | 4 | 1.110x | 0.843x | 0.746x | 1.333x | 1.117x |
| typed-slot | 16 | 1.106x | 0.852x | 0.835x | 1.333x | 1.106x |
| native-baseline | 1 | 1.010x | 0.788x | 1.025x | 1.143x | 1.126x |
| native-baseline | 4 | 1.064x | 0.832x | 0.755x | 1.333x | 1.123x |
| native-baseline | 16 | 1.121x | 0.852x | 0.827x | 1.333x | 1.110x |
| tiered-jit | 1 | 1.007x | 0.760x | 1.072x | 1.143x | 1.128x |
| tiered-jit | 4 | 1.108x | 0.817x | 0.801x | 1.333x | 1.122x |
| tiered-jit | 16 | 1.111x | 0.844x | 0.877x | 1.333x | 1.115x |
| trace | 1 | 1.020x | 0.752x | 1.149x | 1.143x | 1.126x |
| trace | 4 | 1.070x | 0.817x | 0.827x | 1.238x | 1.120x |
| trace | 16 | 1.113x | 0.819x | 0.904x | 1.333x | 1.116x |

All source-cold policies now meet the ten-round sample requirement and remain
inside the initial independent thresholds. The `-r5` directories above are
historical diagnostic runs; the `-r10` directories are authoritative for this
matrix.

Authoritative evidence:
`docs/plan/evidence/20261014-vjblog-tier-policy-source-typed-slot-r10/`,
`docs/plan/evidence/20261014-vjblog-tier-policy-source-native-baseline-r10/`,
`docs/plan/evidence/20261014-vjblog-tier-policy-source-tiered-jit-r10/`, and
`docs/plan/evidence/20261014-vjblog-tier-policy-source-trace-r10/`.

## 2026-10-14 Express-shaped typed-slot comparison

The maintained Express-shaped workload was also run with the product
`typed-slot` policy across Node, source, checked-program, and AOT lanes. Each
lane completed five rounds at concurrency 1, 4, and 16, with the route/error
contract validated before scoring. For the checked-program lane, mean VJ/Node
ratios were:

| Concurrency | Ready | Throughput | p95 | CPU/response |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 0.988x | 1.225x | 0.747x | 0.350x |
| 4 | 0.959x | 1.700x | 0.490x | 0.294x |
| 16 | 0.974x | 1.970x | 0.402x | 0.333x |

This is five-round diagnostic evidence, not the ten-round acceptance result.
The existing ten-round Express-shaped full-policy report remains the
authoritative current full-lane result.

Evidence:
`docs/plan/evidence/20261014-current-express-tier-policy-typed-slot-r5/report.json`.

The remaining Express-shaped policies now also have ten-round ordinary-path
reports. Each report contains 120 qualified results (10 rounds × 3
concurrencies × 4 lanes: Node, source, checked program, and AOT). Checked
program mean VJ/Node ratios are:

| Policy | Concurrency | Ready | Throughput | p95 | CPU/response |
| --- | ---: | ---: | ---: | ---: | ---: |
| typed-slot | 1 | 0.967x | 1.219x | 0.730x | 0.371x |
| typed-slot | 4 | 0.965x | 1.764x | 0.428x | 0.333x |
| typed-slot | 16 | 0.973x | 1.923x | 0.454x | 0.333x |
| native-baseline | 1 | 0.956x | 1.248x | 0.704x | 0.316x |
| native-baseline | 4 | 0.969x | 1.743x | 0.455x | 0.323x |
| native-baseline | 16 | 0.875x | 2.011x | 0.076x | 0.270x |
| tiered-jit | 1 | 0.971x | 1.230x | 0.679x | 0.381x |
| tiered-jit | 4 | 1.004x | 1.857x | 0.443x | 0.289x |
| tiered-jit | 16 | 0.965x | 1.901x | 0.538x | 0.303x |
| trace | 1 | 0.882x | 1.177x | 0.827x | 0.457x |
| trace | 4 | 0.964x | 1.646x | 0.554x | 0.312x |
| trace | 16 | 0.965x | 1.913x | 0.349x | 0.323x |

The default `full` policy is covered by the ten-round report already recorded
in the Express-shaped comparison section above. All independent metrics remain
inside the initial thresholds. These results are evidence for the maintained
Express-shaped contract, not a claim that every VJ language workload has
reached Node.js parity.

Evidence:
`docs/plan/evidence/20261014-current-express-tier-policy-typed-slot-r10/`,
`docs/plan/evidence/20261014-current-express-tier-policy-native-baseline-r10/`,
`docs/plan/evidence/20261014-current-express-tier-policy-tiered-jit-r10/`, and
`docs/plan/evidence/20261014-current-express-tier-policy-trace-r10/`.

## 2026-10-14 admission contract closure

The package admission boundary now rejects a module unless its semantic analyzer, TypeContext, symbol table, current program, checked module/export program, and non-deferred policy all belong to the active `PackageCompilationSession`. The same contract is rechecked for every retained module before the package is sealed. This closes the remaining ownership gap between dependency admission, deferred body lowering, and the body-complete semantic owner: a complete body from another loader or semantic package cannot be reused as an executable package owner.

Validation:

- `scripts/maintenance/vj_build.sh install-vj-release --release=fast` passed.
- `scripts/maintenance/vj_build.sh test-component-product -Doptimize=ReleaseSafe` passed.
- `bash scripts/checks/product/vjblog/check_vjblog_ga.sh` passed, including package invalidation, cycle rejection, source/program/AOT product execution, worker and host-effect contracts, and real HTTP integration.

This is an ownership/correctness gate, not a claim that the complete mainstream-language performance goal is finished.

## 2026-10-14 completed VJBlog checked-artifact tier matrix

The two remaining policy lanes were rerun with ten paired rounds through ordinary `vj run` checked-artifact startup, 500 validated `GET /api/posts` responses per round, and concurrency 1, 4, and 16. Each report contains 60 qualified observations and the same response/header/execution-path qualification as the other tier lanes.

| Policy | Concurrency | Ready | Throughput | p95 | CPU/response | RSS end |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| typed-slot | 1 | 0.364x | 0.776x | 1.078x | 1.125x | 0.479x |
| typed-slot | 4 | 0.359x | 0.867x | 0.727x | 1.143x | 0.478x |
| typed-slot | 16 | 0.390x | 0.884x | 0.750x | 1.333x | 0.478x |
| native-baseline | 1 | 0.364x | 0.793x | 1.012x | 1.000x | 0.482x |
| native-baseline | 4 | 0.367x | 0.864x | 0.741x | 1.214x | 0.481x |
| native-baseline | 16 | 0.365x | 0.866x | 0.798x | 1.333x | 0.482x |

All independent metrics are within the initial thresholds for this workload. This closes the sample-count gap in the five-policy checked-artifact matrix; it does not establish whole-language parity because the benchmark's own equivalence field remains scoped to the sampled VJBlog route contract.

Evidence:

- `docs/plan/evidence/20261014-vjblog-tier-policy-typed-slot-r10/report.json`
- `docs/plan/evidence/20261014-vjblog-tier-policy-native-baseline-r10/report.json`

The benchmark report now records the effective `componentTierPolicy` (`full`, `typed-slot`, `native-baseline`, `tiered-jit`, or `trace`) instead of requiring the policy to be inferred from the launching shell. The authoritative typed-slot and native-baseline reports were regenerated after this change and record their policy identities directly.

## 2026-10-14 cross-runtime public route contract

The benchmark qualification layer now records a stable response-contract digest for every ordinary round. The digest includes each requested path, status, body hash, and application headers (`content-type`, cache policy, security headers, and CORS policy); transport-specific headers such as `etag`, `connection`, `keep-alive`, `date`, and `uWebSockets` are excluded. A VJ/Node pair is rejected when these digests differ.

A ten-round checked-artifact comparison covered the complete public route corpus in the populated fixture: health, post listing and pagination, post and page detail plus misses, categories, tags, search, archive index/year/month plus misses, feed, and metadata. It produced 60 qualified observations (10 rounds × 3 concurrencies × VJ/Node), zero cross-runtime contract mismatches, and `Pass` for startup, throughput, p95, CPU per response, and RSS at every concurrency.

Evidence: `docs/plan/evidence/20261014-vjblog-public-route-contract-r10/report.json`.

This proves the public-read route contract for this fixture. It does not claim complete VJBlog application equivalence for authentication, admin routes, mutations, workers, and shutdown side effects; those remain separate acceptance work.

## 2026-10-14 authenticated and mutation response contracts

The same cross-runtime response-contract digest and ordinary checked-artifact
execution path were applied to three additional VJBlog workloads. Each report
contains ten paired rounds at concurrency 1, 4, and 16; every concurrency has
10 qualified VJ/Node pairs, zero rejected pairs, and `Pass` for readiness,
throughput, p95 latency, CPU per validated response, and end-of-run RSS.

| Workload | Requests/round | Qualified observations | Contract result |
| --- | ---: | ---: | --- |
| authenticated admin read | 200 | 60 | status, body, application headers matched |
| category edit | 100 | 60 | status, body, application headers, and persistence matched |
| post edit | 100 | 60 | status, body, application headers, and persistence matched |

Evidence:

- `docs/plan/evidence/20261014-vjblog-admin-read-contract-r10/report.json`
- `docs/plan/evidence/20261014-vjblog-category-edit-contract-r10/report.json`
- `docs/plan/evidence/20261014-vjblog-post-edit-contract-r10/report.json`

These results close the current differential evidence for the sampled
authenticated read and write paths, including mutation persistence checks. They
still do not establish the complete application contract: login/refresh/logout
as a cross-runtime workload, background workers, cancellation, and shutdown
side effects require their own equivalent fixtures and acceptance reports.

## 2026-10-14 VJBlog correctness gate revalidation

The complete VJBlog GA gate was rerun after the package-admission and
body-owner changes and passed. The gate exercised the current ordinary product
owners rather than test-only runtime paths:

- source and checked-artifact startup with release identity checks;
- package invalidation and cycle rejection;
- schema bootstrap, idempotence, transaction recovery, and reconnect;
- publish worker scheduling, retention, idempotence, reconnect, SIGTERM
  cancellation, and clean shutdown;
- asynchronous filesystem and crypto host effects with cleanup;
- real HTTP readiness, error handling, CORS, and response contracts;
- JWT login, refresh rotation, replay rejection, logout, bearer enforcement,
  origin policy, and secret-safe telemetry;
- macOS and Linux-container client build parity.

Command:
`bash scripts/checks/product/vjblog/check_vjblog_ga.sh`

Result: `vjblog GA gate: PASS`.

This is the required correctness prerequisite for new Node.js comparisons. It
does not itself prove the quantitative performance thresholds or complete
cross-runtime equivalence; those still require the remaining lifecycle and
full-workload differential reports.

## 2026-10-14 ordinary source-cold VJBlog baseline

The ordinary source-cold `vj run` path also has a current ten-round public-read
comparison. Every concurrency has ten qualified VJ/Node pairs, validated
responses, and `Pass` for each independently measured metric.

| Concurrency | Ready VJ/Node | Throughput VJ/Node | p95 VJ/Node | CPU/response VJ/Node | RSS VJ/Node |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 67.22/65.31 ms (1.095x) | 3754/4901 (0.779x) | 0.331/0.323 ms (1.010x) | 0.193/0.194 ms (0.980x) | 84.9/78.5 MB (1.082x) |
| 4 | 66.31/64.86 ms (1.031x) | 7653/7664 (0.995x) | 0.786/0.984 ms (0.802x) | 0.169/0.174 ms (0.972x) | 85.1/79.1 MB (1.076x) |
| 16 | 66.15/59.59 ms (1.102x) | 7567/7853 (0.966x) | 2.623/8.767 ms (0.300x) | 0.177/0.170 ms (1.039x) | 85.8/79.4 MB (1.081x) |

Evidence: `docs/plan/evidence/20261014-current-vjblog-source-node-r10/report.json`.

This closes the source-cold public-read performance gate for this VJBlog
fixture. It is scoped evidence: authenticated lifecycle, mutation, worker,
Express-shaped, and whole-language coverage remain separate requirements.

## 2026-10-14 typed-body owner lookup normalization

Deferred typed-body materialization previously recovered an owner declaration by
scanning every admitted definition. Admission now builds and reserves an
owner-to-declaration index, so materialization performs one identity lookup
before requesting the authenticated semantic analyzer and body facts. The
change preserves the complete-owner check and does not introduce an AST or
execution fallback.

Validation: `scripts/maintenance/vj_build.sh test-component-product
-Doptimize=ReleaseSafe` passed, including typed product sessions,
initialization, interleaved roots, terminal failure, and retained managed
results. No performance improvement is claimed until the current source-cold
and deferred-materialization traces are reacquired under the normal benchmark
protocol.

## 2026-10-14 owner-index trace attribution

After the owner-to-declaration index change, a fresh ordinary `vj run
vjblog/api.vj` startup trace was collected from the rebuilt ReleaseFast binary.
The trace contains 33 deferred-body completions with 3.568 ms aggregate
materialization time. The owning phases were:

- package admission: 28.131 ms;
- execution-instance collection: 4.169 ms;
- checked-program lowering: 9.178 ms;
- call-fact indexing: 2.584 ms;
- body scan: 1.473 ms.

The owner lookup is therefore not the dominant startup cost. This is an
attribution result, not a performance improvement claim. The next root-cause
work must split package admission and checked-program lowering further, while
keeping complete static validation and owner authentication intact.

Evidence: `docs/plan/evidence/20261014-owner-index-startup-trace-r1/`.

## 2026-10-14 package admission semantic boundary attribution

Package admission now exposes three owner-level phase measurements through the
existing startup trace: semantic setup, semantic analysis, and owner
publication. The instrumentation is attached to `PackageCompilationSession`,
so it observes the ordinary source admission owner and cannot be enabled only
by a benchmark lane.

A fresh ReleaseFast `vj run vjblog/api.vj` trace recorded 19 admitted source
modules. Aggregate durations were:

| Phase | Aggregate duration |
| --- | ---: |
| Package discovery | 10.344 ms |
| Semantic setup | 0.737 ms |
| Semantic analysis | 41.662 ms |
| Semantic owner publication | 0.004 ms |
| Package admission total | 42.862 ms |

The per-module semantic profile shows the same boundary: validation is the
largest semantic pass, while declaration collection and type resolution are
small. For example, `mediaMutationRoutes.vj` spent 3.392 ms in validation and
4.151 ms in total semantic analysis; its type-checker profile covered 1,803
expressions and 558 statements. This rules out package owner publication and
loader setup as the current admission root cause. The current cost belongs to
the required full static body validation and type checking, after which the
checked program is lowered once for execution.

The evidence does not justify disabling validation or moving it to first use.
The next design task is to make the package semantic product persistent across
ordinary artifact creation and source-cold runs, then measure that artifact
path separately. No Node.js claim is made from this attribution alone.

Evidence: `docs/plan/evidence/20261014-admission-semantic-phases-r1.jsonl` and
`docs/plan/evidence/20261014-admission-semantic-phases-r1-profile.txt`.

## 2026-10-14 compiler-owned owner publication transaction boundary

Intrinsic and direct standard-library wrapper publication now reports whether
it has mutated the loader-owned semantic state. If a fallible publication step
fails after mutation, source admission terminates with an owned error instead
of sending the damaged AST through ordinary semantic analysis. This removes a
partial-owner fallback that could leave package indexes and declaration
catalogues describing different source generations.

Direct standard-library wrappers also reject async, generic, variadic,
activity, and default-parameter forms before semantic analysis. Those forms
can rewrite the AST or change the host ABI, so they cannot enter the narrow
one-to-one wrapper owner contract. Ordinary source analysis remains the owner
for rejected candidates.

Validation:
`scripts/maintenance/vj_build.sh test-component-product -Doptimize=ReleaseSafe`
passed, and `bash scripts/checks/product/vjblog/check_vjblog_ga.sh` passed.
No performance improvement is claimed; this is a correctness and ownership
boundary required before further artifact and startup optimization.

## 2026-10-14 dependency admission, deferred lowering, and body-owner closure

The three previously open ownership edges are now enforced as one contract:

- `PackageCompilationSession::admit_dependencies()` disables declaration-only
  admission for the transaction, admits the retained dependency graph in
  dependency order, and seals only modules whose semantic analyzer belongs to
  the same package session and whose complete body product is published.
- `module_loader_admit_parsed_module()` rejects a deferred-body policy before
  mutating the retained module. A package-owned symbol cannot reopen the
  filesystem loader or fall back to an interface/deferred owner.
- `CheckedSourceProgram::lower_deferred_body()` and lambda lowering require
  the positive body-complete owner certificate. The source generation keeps one
  shared future per function, while `CheckedExecutableBodyJobRegistry` publishes
  one immutable body/resource owner per package generation. Concurrent or later
  callers reuse the published result instead of lowering the AST again.
- Semantic interface packs remain declaration/type inputs. They cannot satisfy
  an executable body owner check or enter the component runtime without a
  separately authenticated body-complete checked package.

The product and component regressions passed after this boundary work:

- `scripts/maintenance/vj_build.sh test-component-product -Doptimize=ReleaseSafe`
- `bash scripts/checks/product/vjblog/check_vjblog_ga.sh`

The GA gate passed, including package invalidation, cycle rejection, source and
checked-artifact startup, real HTTP, authentication, mutation persistence,
worker cancellation, and clean shutdown. This closes the ownership/correctness
blocker. It does not claim that source-cold semantic validation is cheap: the
current fresh trace still attributes `41.662 ms` aggregate to semantic analysis.
That remaining cost must be reduced through a persistent body-complete package
path and typed-body lowering, followed by a new equivalent VJ/Node acquisition.

## 2026-10-14 current ordinary-source profile after owner-boundary fixes

A fresh ordinary `vj run vjblog/api.vj` source lane used the normal product
entry with adjacent artifacts disabled, one round, twenty validated requests,
and the populated public-read fixture. The run reached the qualified health
boundary in `74.026 ms`; all 20 response bodies and headers were validated and
the process shut down cleanly. Evidence is retained in
`docs/plan/evidence/20261014-current-source-profile-r3.json`.

The paired component cost record shows the current native execution shape:

- source admission used `2,224` checked instructions before request work;
- the request phase used `28` native turns and `39,964` checked instructions;
- no native direct-call activation or handoff was recorded in this cohort;
- native eligibility rejections were attributed to reasons `4`, `9`, `11`, and
  `14`, with opcode identities `13`, `17`, `23`, and `24`.

This rules out the previously suspected managed-frame/direct-call boundary as
an explanation for this current public-read cohort: it was not exercised. The
next runtime investigation must classify those eligibility reasons and the
host/aggregate operations that dominate the checked instruction count before
changing the call ABI. Evidence: `docs/plan/evidence/20261014-current-component-cost-r3.jsonl`.

## 2026-10-14 semantic validation attribution after owner-boundary closure

A fresh ordinary source run of `vjblog/api.vj` was captured with
`VJ_SEMANTIC_PROFILE_DETAIL=1` and two validated public-read requests. The
source lane remained on the normal `vj run` product path and produced
`docs/plan/evidence/20261014-semantic-detail-r4.json`.

The detail records attribute application-module validation overwhelmingly to
type checking. Representative modules:

| module | validation | type-checking | expressions | statements |
| --- | ---: | ---: | ---: | ---: |
| `authLoginRoutes.vj` | 2.356 ms | 2.272 ms | 1,304 | 264 |
| `adminReadRoutes.vj` | 2.166 ms | 2.111 ms | 997 | 233 |
| `replacementMarkdown.vj` | 2.993 ms | 2.882 ms | 1,666 | 411 |
| `postMutationRoutes.vj` | 2.707 ms | 2.614 ms | 1,476 | 392 |
| `mediaMutationRoutes.vj` | 3.578 ms | 3.453 ms | 1,803 | 558 |

The type-checker records show zero cache hits and zero cache misses because the
current cache is local to each newly created checker; the cache therefore does
not provide cross-module or cross-launch reuse. This is the first confirmed
remaining startup root cause after dependency admission, deferred lowering,
and body-owner publication were made transactional.

The same run's runtime evidence does not justify changing the direct-call ABI:
request execution used 39,964 checked instructions, 81 fused async calls, and
zero native direct calls. Native eligibility rejections were concentrated in
host/global/aggregate boundaries. The next design must therefore establish a
persistent authenticated semantic package or shared type-fact product before
attempting call-boundary optimization. Any implementation must preserve source
cold and artifact startup as separate lanes and must invalidate on source,
package, compiler, or runtime identity changes.

## 2026-10-14 semantic-pack audit

The repository already has an authenticated semantic interface-pack format. It
records compiler identity, compile-input identity, module source hash/size/write
time, interface fingerprints, dependency fingerprints, and atomic publication.
It is therefore the correct foundation; a second cache format would duplicate
ownership and invalidation logic.

The remaining architectural gap is product integration, not pack authentication:
normal application `vj run app.vj` does not automatically select an
application semantic pack, and the existing pack stores interface/type facts
rather than a complete application executable owner. The entry source and its
application modules still enter the full source admission lane. Standard and
explicit application packs are currently opt-in through environment/configuration
and are not yet the ordinary product contract.

The next implementation must extend this existing package product so that the
normal launcher can discover an authenticated application package by source
identity, while preserving a source-cold mode that deliberately bypasses it.
The package must include the complete checked owner needed by the unified
runtime, or prove that its interface facts plus authenticated executable body
artifact are sufficient. It must invalidate atomically on source, dependency,
compiler, runtime, or host-contract identity changes.

## 2026-10-16 application semantic-pack integration failure

A real application-pack attempt was built with:

    vj build vjblog/api.vj --emit semantic-interface -o <pack>.vjsi

and then used through the existing `VJ_APPLICATION_SEMANTIC_PACK` product
configuration while running the normal `vj run` schema path. Authentication
succeeded, but package admission failed with:

    Package module is not retained in parsed state

This is an ownership-boundary defect: the loader returns an authenticated
`semantic_interface_only` finalized module from the pack, while
`PackageCompilationSession::admit_module()` requires the package's executable
owner to be a parsed source module that can publish a body-complete owner. The
interface pack cannot be treated as that owner, and silently falling back to an
unrelated owner would violate package identity.

The failure is retained as evidence in
`docs/plan/evidence/20261016-app-semantic-pack-r1.json`. The pack was not
connected to ordinary product startup after this result. The required fix is a
single ownership transition: hydrate source and bind it to the authenticated
interface/artifact owner, or load a complete checked application artifact as
the package owner. Returning the interface-only module to body admission is
invalid and must remain rejected until that transition exists.

## 2026-10-14 package-owner boundary closure

The integration failure was traced through three distinct ownership errors:

1. an application semantic pack duplicated `std/*` interface modules even
   though it did not own a standard-library executable artifact;
2. installed dependency packs were entry-pruned, so a transitive nominal type
   owner such as `std/dbTypes.vj` was not published to the consumer; and
3. application-pack type validation rejected a nominal type whose owner had
   already been authenticated by the installed standard-library pack.

The corrected contract is now implemented:

- application packs omit `std/*` modules and retain only application and
  declared dependency interfaces;
- installed dependency packs publish their complete authenticated module
  set, while application packs alone use entry-closure selection; and
- nominal types may reference an already published external owner only when
  that owner carries an authenticated installed aggregate or bytecode-artifact
  identity. Declaration-only owners without such provenance remain rejected.

The package admission transition hydrates authenticated interface-only
application modules through the canonical source loader, rebinds package
edges and global definition owners to the hydrated body-complete owners, and
seals the package only after those owners satisfy the shared semantic contract.
The normal product path now completes `vj run vjblog/migrate.vj` with an
explicit application semantic pack and the installed standard-library pack.

Validation passed:

- `scripts/maintenance/vj_build.sh install-vj-release --release=fast`
- `scripts/maintenance/vj_build.sh test-component-product -Doptimize=ReleaseSafe`
- `git diff --check`

This closes the current package-admission/body-owner correctness blocker. It
does not claim a performance result: no equivalent VJ/Node benchmark was run
for this ownership fix. Persistent body-complete lowering and ordinary product
pack discovery remain the next startup work.

## 2026-10-14 application-pack product discovery

The authenticated application interface pack is now part of the ordinary
source launcher contract. When `vj run app.vj` has no valid adjacent checked
artifact, the launcher discovers `app.vjsi`, authenticates it against the
compiler input identity, and enters the same package admission path. Setting
`VJ_RUN_USE_ADJACENT_ARTIFACT=0` explicitly selects the source-cold lane and
disables this automatic application-pack discovery for controlled comparison.

An ordinary source launch of `vjblog/migrate.vj` with an adjacent generated
semantic pack completed through the product path in `14.850 ms`; the trace is
retained at
`docs/plan/evidence/20261014-app-pack-source-owner-r1/automatic-trace.json`.
This is an application-pack startup observation, not a Node.js comparison and
not a replacement for the required multi-round equivalent benchmark.

## 2026-10-14 application-pack cost attribution

The same authenticated application-pack path was traced against the real
`vjblog/api.vj` entry with adjacent checked-artifact execution disabled. The
package reached the C++ product runtime successfully, but dependency admission
still consumed `34.243 ms`, including `34.053 ms` across module admissions.
The trace is retained at
`docs/plan/evidence/20261014-app-pack-source-owner-r1/api-trace.json`.

This identifies the next architectural gap precisely: interface-pack loading
is fast, while package admission reparses and semantically analyzes each
application body to create a body-complete owner. The next replacement must
persist authenticated body facts or consume a checked executable owner; adding
another interface cache or dispatch special case would not remove this cost.

## 2026-10-14 current source-vs-Node diagnostic acquisition

A real HTTP acquisition used the maintained `vjblog/api.vj` source lane,
validated `/health` and `/api/metadata` responses and headers, and compared
the ordinary Node control at concurrency `1,4,16`. It used two paired rounds,
so it is diagnostic evidence and below the ten-round acceptance sample gate.
The complete report is
`docs/plan/evidence/20261014-current-source-node-r11.json`.

Median VJ/Node ratios were:

| concurrency | ready | throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.790x | 0.831x | 0.988x | 0.900x | 1.093x |
| 4 | 1.076x | 0.851x | 0.881x | 1.000x | 1.082x |
| 16 | 0.974x | 0.858x | 1.034x | 1.125x | 1.083x |

All paired rounds passed response-equivalence and execution-path validation.
These values are not completion evidence because the sample is incomplete,
but they show the current source lane is within the initial 2x / 0.5x envelope
for this workload. The remaining startup work must be judged on the larger
representative matrix and must not trade away the already qualified runtime
ratios.

## 2026-10-14 ten-round source acceptance cohort

The same real HTTP source-cold workload was repeated for ten qualified paired
rounds at concurrency `1,4,16`. The report is
`docs/plan/evidence/20261014-current-source-node-r12.json`. Every round passed
response-body, required-header, execution-path, and shutdown validation.

| concurrency | ready ratio (95% CI) | throughput ratio (95% CI) | p95 ratio (95% CI) | CPU ratio (95% CI) | RSS ratio (95% CI) |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 1.011 (0.981–1.042) | 0.825 (0.810–0.875) | 1.097 (1.014–1.180) | 1.000 (0.800–1.000) | 1.092 (1.090–1.094) |
| 4 | 1.054 (1.004–1.106) | 0.751 (0.739–0.773) | 1.003 (0.960–1.031) | 1.250 (1.125–1.458) | 1.093 (1.091–1.094) |
| 16 | 1.099 (1.056–1.115) | 0.767 (0.763–0.782) | 1.161 (1.108–1.186) | 1.250 (1.125–1.667) | 1.086 (1.082–1.087) |

Every metric independently satisfies the initial envelope for this workload.
This is a qualified workload result, not overall goal completion: the
representative matrix still requires the Express-shaped workload, artifact
startup, promoted tiers, and the remaining application/package identities.

## 2026-10-14 ten-round checked-artifact cohort

The same ten-round HTTP workload was run through the ordinary checked-program
artifact lane at concurrency `1,4,16`; Node used the same control workload.
All 30 paired cohorts passed equivalence and execution-path qualification. The
report is `docs/plan/evidence/20261014-current-program-node-r1.json`.

| concurrency | ready ratio (95% CI) | throughput ratio (95% CI) | p95 ratio (95% CI) | CPU ratio (95% CI) | RSS ratio (95% CI) |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.417 (0.389–0.454) | 0.833 (0.810–0.883) | 1.110 (0.988–1.177) | 1.000 (0.900–1.000) | 0.449 (0.448–0.450) |
| 4 | 0.440 (0.432–0.457) | 0.754 (0.746–0.770) | 1.002 (0.966–1.025) | 1.250 (1.250–1.292) | 0.453 (0.449–0.454) |
| 16 | 0.426 (0.419–0.442) | 0.770 (0.767–0.773) | 1.171 (1.152–1.181) | 1.250 (1.250–1.667) | 0.457 (0.456–0.458) |

Every metric independently satisfies the initial envelope for this artifact
workload. This confirms that the checked artifact owner is materially cheaper
to start than source admission, while the source-cold and artifact cohorts
remain separate as required.

## 2026-10-14 Express-shaped HTTP cohort

The maintained Express-shaped fixture was measured separately with the same
request contract, ten rounds, and concurrency `1,4,16`. The source and checked
program lanes both use the ordinary product launcher and the Node control uses
the corresponding Express server. Evidence is
`docs/plan/evidence/20261014-express-shape-node-r1.json`.

Median ratios derived from the ten-round means are:

| lane | concurrency | ready | throughput | p95 | CPU/response |
| --- | ---: | ---: | ---: | ---: | ---: |
| source | 1 | 0.818x | 1.165x | 0.744x | 0.476x |
| source | 4 | 0.970x | 1.284x | 0.633x | 0.333x |
| source | 16 | 0.978x | 1.344x | 0.817x | 0.333x |
| program | 1 | 0.759x | 1.213x | 0.698x | 0.476x |
| program | 4 | 0.977x | 1.300x | 0.606x | 0.633x |
| program | 16 | 0.970x | 1.352x | 0.834x | 0.367x |

This fixture does not expose the full RSS metric required by the final
acceptance matrix, so it is workload evidence rather than a complete goal
gate. It independently confirms that the Express-shaped source and artifact
paths are within the current startup, throughput, latency, and CPU envelope.

The current Express-shaped AOT lane was also measured for ten rounds at the
same concurrency points. Evidence is
`docs/plan/evidence/20261014-express-shape-aot-node-r1.json`.

| concurrency | ready | throughput | p95 | CPU/response |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 0.960x | 1.155x | 0.746x | 0.500x |
| 4 | 0.973x | 1.499x | 0.553x | 0.452x |
| 16 | 0.980x | 1.599x | 0.449x | 0.333x |

The component tier promotion gate also passed on the current release artifact:
26 native promotions, 26 JIT publications, trace publications, and zero
deoptimizations. Its output recorded the required typed-slot baseline,
native-baseline, tiered-JIT, trace, and AOT ownership events. This verifies
coordination on one checked runtime contract; it is not a claim that every
language feature has reached all tiers.

## 2026-10-14 interface-owner admission closure

The remaining package boundary was closed in the implementation. An
interface semantic pack is still declaration metadata, but package admission
now has one explicit upgrade transaction: it clones the authenticated
interface symbols, prepares the source AST, materializes all function bodies
through the semantic body checker, and only then clears deferred mode and
publishes the module as a body-complete owner. Deferred lowering and checked
program construction continue to reject declaration-only owners.

This removes the old ambiguous state in which a semantic-interface module was
accepted as a package owner and reopened later during execution. Reopening an
already complete package owner remains rejected. The package transaction also
continues to reject owners from another semantic session or type context.

Validation:

- ReleaseFast `install-vj-release` passed after the change.
- `test-component-product -Doptimize=ReleaseSafe` passed.
- `check_vjblog_ga.sh` passed, including release boundary, package
  invalidation, cycle rejection, checked-artifact startup, lifecycle,
  cancellation, host effects, real HTTP authentication/mutations, and client
  builds.
- The app-pack product path executed successfully with the current C++
  component runtime; startup trace was retained at
  `docs/plan/evidence/20261014-app-pack-source-owner-r1/`.

This is an ownership and correctness closure, not a final Node.js parity
claim. The source-cold and artifact benchmark cohorts remain the performance
evidence for the current revision.

## 2026-10-14 post-owner source-cold cohort

After the interface-owner admission change, the current source-cold VJBlog
HTTP lane was rerun against Node.js with ten qualified paired rounds at
concurrency 1, 4, and 16. Evidence: `docs/plan/evidence/20261014-current-source-node-r13.json`.

Median VJ/Node ratios were:

| concurrency | ready | all paths ready | throughput | p95 | CPU/response | RSS |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1.074x | 1.065x | 0.752x | 1.216x (unstable) | 1.000x | 1.092x |
| 4 | 1.027x | 1.019x | 0.886x | 0.821x | 0.900x | 1.082x |
| 16 | 1.057x | 1.049x | 0.797x | 1.099x | 1.250x | 1.081x |

All ten pairs at each concurrency passed response and execution-path
qualification. The initial independent thresholds pass except the c1 p95
sample, which is marked unstable by the benchmark harness and is not treated
as a completed p95 claim. This is current evidence for the revised owner
boundary; it does not complete the full goal because artifact, AOT, mutation,
worker, and broader representative workload gates remain separate.

## 2026-10-14 post-owner checked-artifact cohort

The checked-program artifact lane was rerun after the owner-boundary change with
ten qualified paired rounds at each concurrency. Evidence:
`docs/plan/evidence/20261014-current-program-node-r2.json`.

Median VJ/Node ratios:

| concurrency | ready | all paths ready | throughput | p95 | CPU/response | RSS |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 0.403x | 0.407x | 0.828x | 1.145x | 0.800x | 0.449x |
| 4 | 0.439x | 0.441x | 0.772x | 0.965x | 1.250x | 0.452x |
| 16 | 0.433x | 0.433x | 0.765x | 1.169x | 1.292x | 0.457x |

Every pair passed response and execution-path qualification, and every metric
passed the initial independent threshold. This confirms the boundary change
did not regress checked-artifact startup or runtime behavior.

## 2026-10-14 request CPU attribution after owner closure

A diagnostic-only three-round artifact run collected the component cost profile at
`docs/plan/evidence/20261014-current-program-cost-profile-r1.json` with the raw
profile at `/tmp/vj-component-cost-r13.jsonl`. The profile is excluded from
performance scoring and is used only for cost attribution.

Across the qualified steady-state VJ processes, the dominant measured runtime
phase was scheduler dispatch: roughly 31--36 ms CPU per process, versus about
2.1--2.5 ms in native execution, 0.7--0.8 ms in managed calls, and about
2.1--2.2 ms in other host operations. Native promotion was active in these
processes (`nativeRuns` about 1,536--1,554), so the remaining throughput gap is
not explained by missing native code generation. The next root-cause target is
the dispatch/boundary loop and its repeated checked activation steps, not the
package owner or native emitter.

## 2026-10-14 dispatch callable lifetime correction

The pump previously constructed and moved a new `std::function` effect handler
inside every scheduler dispatch. The handler is now created once for the pump
run and passed by reference through `advance_with_effect`. This removes a
per-continuation callable wrapper boundary from the common ready/await path
without changing effect ownership or product semantics.

ReleaseFast installation and the ReleaseSafe component-product session tests
passed after the change. A three-round diagnostic artifact run was repeated at
`docs/plan/evidence/20261014-current-program-cost-profile-r2.json`; it remains
diagnostic-only. Dispatch CPU stayed in the same measured 30--36 ms range, so
this correction is valid but does not explain the full dispatch cost. The next
investigation remains the repeated checked activation and await continuation
work inside `ComponentJobFrames::advance`, `complete_await`, and
`issue_await`.

## 2026-10-14 authenticated activation resume

The activation record now retains a successful package/function identity
authentication. `advance`, `complete_await`, and `issue_await` reuse that
immutable proof on later resumes; a failed first authentication still rejects
the activation, and the program owner remains immutable for its lifetime.
This follows the persistent activation model used by mature runtimes: resume
work consumes an admitted continuation rather than reopening package
admission on every scheduler turn.

ReleaseSafe component-product tests passed. Diagnostic evidence is in
`docs/plan/evidence/20261014-current-program-cost-profile-r3.json`, with raw
profile `/tmp/vj-component-cost-r15.jsonl`. The artifact lane remained
semantically equivalent in all three paired rounds. Dispatch CPU remained
roughly 30--36 ms in this short diagnostic cohort, so the change is a correct
boundary reduction but not yet evidence of a large end-to-end speedup. The
remaining cost is now narrowed further to continuation state restoration and
frame/value access inside the admitted activation, rather than repeated
identity admission.

## 2026-10-14 await lookup experiment

A single-lookup `TaskStore::observe_result` experiment was reverted. It did not
produce a measurable end-to-end improvement in the diagnostic cohort and added
an owner/result observation API without being the dominant cost. The current
await path remains the established `state` plus `borrow_result` contract until
the larger dispatch boundary is redesigned and measured as one change.

## 2026-10-14 frame versus scheduler attribution

The diagnostic profile now separates the exclusive CPU inside
`ComponentJobFrames::advance` from scheduler control. In the current artifact
cohort, dispatch inclusive CPU was about 29--35 ms per steady process, while
the frame/checked execution scope accounted for about 31--36 ms exclusive and
the scheduler control remainder was about 6.5--7.5 ms. Await completion was
only about 0.6--0.7 ms, so continuation lookup and value publication are not
the dominant cost.

The same profile recorded about 405k checked instructions per process but
only about 5.8k native instructions. The largest checked functions were
`publicHealthRoutes::healthResponse`, `httpPolicies::requestMetadata`,
`httpPolicies::applyApiPolicies`, `httpPolicies::withPolicies`, and the JSON
field helpers. This identifies the primary architectural gap: async product
functions are currently admitted as all-managed bodies instead of native
synchronous regions separated by authenticated async handoffs.

An experimental admission widening was tried and immediately rejected by the
full VJBlog GA gate: the missing-Bearer path returned HTTP 500 instead of 401.
That widening was removed. The failed revision is not performance evidence.

## 2026-10-14 native handoff continuation correction

The regression was isolated with the tier policy controls: `typed-slot` passed
the JWT HTTP contract while `native-baseline` failed only on the authenticated
admin tags route. A temporary native failure diagnostic identified a handoff at
function 455, instruction 1. The native path accepted a function containing a
host operation, but its handoff branch only recognized `CALL_DIRECT`; a valid
`CALL_HOST` handoff therefore became an execution failure and surfaced as HTTP
500.

The handoff boundary now maps non-direct native handoffs to the existing
managed `Effect` boundary and indirect calls to `IndirectCall`. The cursor is
left at the handed-off instruction, so the product effect executes it once and
the native prefix is not replayed. The change does not widen async admission or
add a benchmark-only path.

Validation completed:

- ReleaseFast guarded build and artifact installation passed.
- NativeBaseline real-listener JWT integration passed, including the tags route,
  mutation, refresh, CORS, telemetry, and shutdown checks.
- The complete `scripts/checks/product/vjblog/check_vjblog_ga.sh` gate passed,
  including source startup, checked-artifact startup, schema lifecycle,
  publish worker, host effects, public HTTP, JWT security, and Linux container
  client checks.

The next architectural work remains dependency-package admission and deferred
body lowering. It must preserve this explicit native-to-managed continuation
contract and pass the same GA gate before any new performance comparison is
published.

## 2026-10-14 asynchronous native-prefix admission

The native admission proof now permits an asynchronous caller when its body is
otherwise executable by the native baseline emitter. A `SUSPEND` terminator is
accepted only for an asynchronous body. Direct synchronous callees still
require recursive native proof; direct asynchronous callees are admitted only
as fused activation boundaries; managed calls, indirect calls, allocation, and
shared mutable locals remain outside the native proof. This matches the
runtime's existing persistent activation model instead of treating the whole
async function as an interpreter-only unit.

The native handoff correction above is required for this change: unsupported
host or aggregate operations return to the existing Effect boundary, while an
async direct call uses the authenticated fused activation path. No source
semantics, Task ownership, root map, or cancellation rule is bypassed.

Validation:

- ReleaseFast guarded build passed.
- NativeBaseline JWT HTTP integration passed.
- The complete VJBlog GA gate passed after the admission change.
- A ten-round, 400-request-per-round Express-shaped source/program cohort is
  retained at `docs/plan/evidence/20261014-async-native-prefix-express-r1.json`.
  All measured responses passed the harness contract. On this workload the
  source lane reached 1.26x, 1.62x, and 1.76x Node throughput at concurrency
  1, 4, and 16; startup ratios were 0.89x, 0.96x, and 1.09x. The checked
  program lane reached 1.24x, 1.62x, and 1.90x throughput with startup ratios
  0.88x, 0.96x, and 0.94x. This is workload evidence, not final VJBlog parity
  evidence, because the fixture does not cover the full database/business
  workload and must not replace the broader acceptance matrix.
- The diagnostic profile at
  `docs/plan/evidence/20261014-async-native-prefix-express-profile-r1/` records
  802 fused async entries, zero async scheduler children, 6,191 native
  instructions, and 65,568 checked instructions in the c16 source process.
  It confirms that async calls are using the intended fused boundary, but the
  profile is excluded from performance scoring.

The remaining measured gap is still the checked activation/dispatch work in
the full VJBlog database workload. The next step is to apply the same
continuation model to one authenticated database-backed route, with the full
GA gate and a fresh ten-round source/artifact/Node comparison before claiming
an end-to-end improvement.

## 2026-10-14 sealed member lowering boundary

The typed-body lowerer had already copied member operation, member name,
binding, and operand topology into the semantic body summary, but the member
case still opened `ASTMemberExpr` as a fallback while lowering a sealed body.
That made the semantic owner and the source AST remain competing authorities.
The lowerer now requires a sealed member structure for typed bodies and reads
the copied operation, name, binding, and operand records. Missing structure is
an admission error; it no longer falls back to mutable source syntax. The
unsealed compatibility branch remains only for external legacy-shaped inputs.

Validation completed:

- ReleaseFast guarded build passed.
- `scripts/checks/product/vjblog/check_vjblog_ga.sh` passed, including source
  and checked-artifact startup, lifecycle, worker, host effects, public HTTP,
  JWT security, and Linux container checks.
- `git diff --check` passed.

This is an ownership and correctness boundary, not a claimed Node.js speedup.
The dominant measured gap remains checked activation/dispatch on the full
database workload. The next implementation slice must remove the same source
fallback from one call-site or lambda record family, then repeat the complete
GA gate before any performance attribution.

## 2026-10-14 async-prefix VJBlog verification

The real VJBlog public-read workload was rerun after async-prefix admission on
the ordinary source and checked-program lanes. The workload used the same
isolated database fixture, `/health` and `/api/posts`, 1,000 requests per
round, ten paired rounds, and concurrency 1, 4, and 16. Every pair passed
response, header, side-effect, keep-alive, and execution-path qualification.

Source evidence:
`docs/plan/evidence/20261014-async-native-prefix-vjblog-source-r1.json`.
Median VJ/Node ratios (ready, throughput, p95, CPU/response, RSS) were:

| concurrency | ready | throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 1.068x | 0.702x | 1.173x | 1.273x | 0.958x |
| 4 | 1.072x | 0.716x | 0.992x | 1.455x | 0.960x |
| 16 | 1.065x | 0.744x | 1.110x | 1.364x | 0.962x |

Checked-program evidence:
`docs/plan/evidence/20261014-async-native-prefix-vjblog-program-r1.json`.
Median ratios were:

| concurrency | ready | throughput | p95 | CPU/response | RSS |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.401x | 0.710x | 1.192x | 1.273x | 0.419x |
| 4 | 0.400x | 0.716x | 0.997x | 1.364x | 0.423x |
| 16 | 0.398x | 0.738x | 1.116x | 1.364x | 0.435x |

All metrics in these two current cohorts remain inside the initial independent
thresholds. They establish correctness and current envelope preservation; they
do not prove that async-prefix admission alone improved the previous VJBlog
baseline because the workload and revision must be compared against a matched
control acquisition before attributing a delta.

## 2026-10-14 sealed call topology boundary

The typed-body call lowering path now consumes an explicit `call_has_callee_operand` fact published by semantic checking. The fact records whether operand zero is the retained receiver or callable for direct member and indirect calls. Typed bodies reject a missing sealed call structure before lowering; they no longer rediscover callee retention from `ASTCallExpr`.

This removes another AST fallback from the body-complete boundary while preserving the legacy source path for unsealed external input. Validation passed with the ReleaseFast build, the full VJBlog GA gate, and `git diff --check`. This change establishes a correctness boundary only; it does not claim a performance improvement. The remaining call path still needs sealed target/variant metadata and AST-free argument/callee dispatch before the old lowering owner can be retired.

## 2026-10-14 sealed enum-call metadata boundary

Enum constructor/member identity is now published as `call_variant` in the sealed call structure. Typed-body lowering uses this metadata instead of inspecting `ASTCallExpr::callee`; source-AST fallback remains only for unsealed legacy input. The call topology and variant identity are therefore owned by the semantic package before CFG lowering.

ReleaseFast build, the full VJBlog GA gate, and `git diff --check` passed. This is a correctness and ownership change, not a measured performance result. Remaining work is to remove the other call-site source fallbacks and make the complete call dispatch path consume sealed target, signature, arguments, and instance-reference facts.

## 2026-10-14 sealed lambda-body identity boundary

Typed lambda metadata now carries a sealed expression or statement identity for its body. `CheckedTypedBody::seal` assigns and validates the identity against the owner product; deferred lambda lowering resolves the body through that identity and rejects an incomplete owner product. This closes the previous contract where the lambda structure's raw body pointer was trusted without an indexed owner fact.

ReleaseFast build, the full VJBlog GA gate, and `git diff --check` passed. This remains a correctness and ownership result, not a performance claim. Nested lambda body lowering still uses the authenticated source node as provenance while the durable nested-body owner contract is completed.

## 2026-10-14 nested lambda-owner correction

The block-lambda identity check was corrected after review. A block body is checked under the nested lambda owner and therefore must not be assigned an enclosing-function statement index. The sealed outer structure now records no fabricated statement index for this case; deferred lowering requires the authenticated nested body pointer and lets the nested lambda lowering contract validate it. Expression-bodied lambdas continue to use an enclosing typed-body expression index.

## 2026-10-14 nested lambda lowering owner correction

Block-bodied lambda lowering no longer passes the enclosing function's typed body into the nested lambda function. It preserves the sealed formal/capture facts but lowers the already checked nested body through its own owner boundary; expression-bodied lambdas continue to use the enclosing expression product. This prevents a valid nested block from being rejected as if it belonged to the outer statement graph.

ReleaseFast build and the full VJBlog GA gate passed. The nested lambda typed-body product remains an explicit follow-up before this transitional source lowering can be removed; no performance improvement is claimed.

## 2026-10-14 lambda owner evidence correction

Source inspection confirmed that the current type checker keeps `current_function_decl` on the enclosing function while entering a lambda control-flow context; `type_checker_enter_function()` changes only return/control-flow state. Therefore block-lambda statements are currently published in the enclosing typed body. The lowering path now uses the sealed statement index and the enclosing typed body again. A future independent lambda owner product remains a redesign item, but the current implementation must follow the actual publication owner rather than an assumed nested map.

## 2026-10-14 lambda owner verification

A source review confirmed the current publication owner: `type_checker_enter_function()` does not change `current_function_decl`, so lambda block statements are part of the enclosing checked body summary in the current implementation. The sealed statement index and typed lowering path therefore remain correct. The two intermediate nested-owner notes above are superseded diagnostic findings, retained only to preserve the investigation record.

The final state was validated by the ReleaseFast build, the full VJBlog GA gate, `git diff --check`, and independent code review. No performance claim is attached.

## 2026-10-14 call topology seal invariant

The typed-body seal now rejects a call structure that claims a retained callee operand while publishing no operand topology. This moves the invariant check to admission, before CFG lowering, and prevents lowering from carrying a malformed callee offset. ReleaseFast build, the full VJBlog GA gate, and `git diff --check` passed. No performance claim is attached.

## 2026-10-14 indexed lambda structure lookup

Deferred lambda lowering no longer scans every expression structure to find the lambda metadata. Typed-body sealing now builds an authenticated `ASTLambdaExpr* -> expression structure index`; lowering performs a bounded map lookup and rejects duplicate identities. This removes repeated O(lambda_count * expression_count) structure discovery from the deferred lowering path. It is an implementation-level startup improvement, not yet a measured product performance claim.

ReleaseFast build, the full VJBlog GA gate, and `git diff --check` passed.

## 2026-10-14 indexed deferred-lambda lookup

Deferred lambda publication now builds an authenticated identity-to-descriptor index in the lowering context. Request-time deferred lowering uses that index instead of scanning the immutable descriptor vector, and duplicate identities are rejected during publication. This removes another repeated linear lookup from the source-to-executable path while preserving the owner and body-completeness checks.

ReleaseFast build, the full VJBlog GA gate, and `git diff --check` passed. This is a measured-cost reduction in the lowering path, not a product-level performance claim; equivalent startup and runtime benchmarks remain gated on the complete correctness transition.

## 2026-10-14 removed two remaining body-discovery scans

Typed-body sealing now resolves block-lambda statement identities through the already authenticated `statement_ids` map instead of scanning the statement vector. Summary discovery now merges lambda bodies through an identity set, preserving publication order while avoiding repeated vector membership scans. These changes remove duplicate lookup work from the body admission path without changing the checked owner or lambda identity contract.

ReleaseFast build, the full VJBlog GA gate, `git diff --check`, and independent code review passed. No product-level performance claim is attached.

## 2026-10-14 package-admission root-cause profile

A source-profile acquisition of `vjblog/api.vj` recorded 19 application modules admitted as separate semantic owners. The current run spent 32.517 ms across those module admission analyses, of which 31.948 ms was semantic analysis; the largest modules were `mediaMutationRoutes.vj` (4.587 ms), `authLoginRoutes.vj` (4.183 ms), `postMutationRoutes.vj` (3.753 ms), and `replacementMarkdown.vj` (3.204 ms). This confirms that the dominant remaining admission cost is repeated per-module semantic validation, not deferred-body lookup or CFG lowering.

Evidence: `docs/plan/evidence/20261014-package-admission-profile-r1/`. This profile is diagnostic only and is not a Node parity result. The architectural follow-up is a package-level semantic product with authenticated per-module interface/body facts, so ordinary startup does not recreate independent semantic owners for every already-checked module.

## 2026-10-14 workflow validation gate reduction

The semantic validator now performs one cached program-feature scan and runs the workflow-control/input/output walkers only for programs that contain their syntax markers. Ordinary application modules still receive complete declaration, type, interface, and body validation; workflow programs retain all previous workflow checks. The analyzer resets this gate whenever its program changes or it is reset.

A matched diagnostic profile of the same `vjblog/api.vj` source admission measured 19-module semantic admission at 27.482 ms (26.985 ms semantic analysis) after the change, compared with 32.517 ms (31.948 ms semantic analysis) in the immediately preceding profile. This is diagnostic evidence only, not a product benchmark or Node parity claim. Evidence: `docs/plan/evidence/20261014-package-admission-profile-r1/` and `docs/plan/evidence/20261014-package-admission-profile-r2/`.

ReleaseFast build, full VJBlog GA, `git diff --check`, and independent code review passed.

## 2026-10-14: authenticated executable package owners no longer re-enter source admission

The package admission boundary had one remaining ownership error. A semantic pack could authenticate a checked aggregate owner, but `PackageCompilationSession::admit_module` still sent the pack-backed module through source admission. That reopened the source graph and recreated a semantic analyzer even though the executable body was already owned by the checked aggregate.

The package owner now distinguishes two cases:

- an authenticated aggregate-backed module is registered directly as the package definition owner; its checked image remains the executable owner and no source analyzer is created;
- a declaration-only or unauthenticated interface is still rejected at admission and cannot cross into the checked compilation graph.

The seal checks and definition-owner index use the same rule, so the owner contract is consistent from pack hydration through checked-graph construction. This removes the old source fallback at the artifact boundary instead of adding a fast path around it.

Validation completed after this change:

- ReleaseFast build passed.
- `bash scripts/checks/product/vjblog/check_vjblog_ga.sh` passed, including checked-artifact startup, lifecycle, real HTTP, authentication, and shutdown gates.
- `git diff --check` passed.

This is an ownership-boundary correction, not a new Node parity result. A matched source-cold versus authenticated-artifact startup measurement remains required after the package artifact path is exercised explicitly.

## 2026-10-14: reject declaration-only application packs before admission

An application semantic interface pack may be produced for editor and checking
tools without an executable aggregate. The run lane must not accept that file
as if it were a body-complete package. The loader now requires an authenticated
aggregate whenever an application pack is loaded with an execution entry. A
tooling load without an execution entry retains the interface-only contract.

This moves the failure to pack authentication and prevents a later package
seal failure from reopening source admission. The change does not convert an
interface pack into an executable artifact; the producer must publish the
checked aggregate and its fingerprint for the run lane.

Validation: ReleaseFast build passed, the full
`bash scripts/checks/product/vjblog/check_vjblog_ga.sh` gate passed, and
`git diff --check` passed. No performance result is claimed from this
validation.

## 2026-10-14: external nominal ownership uses persisted package identity

The authenticated application and standard-library interface lanes exposed a
second owner-boundary defect after package admission was bypassed: packed
nominal types could retain a producer-arena declaration pointer, or no usable
declaration pointer at all. The checked type graph already persisted the
module path, nominal name, and declaration offset. External nominal admission
now authenticates that persisted identity against the body-complete package
owner, recursively checks packed module scopes, and consults the reconstructed
module declaration table when the symbol declaration pointer is absent. The
consumer never dereferences a producer-owned declaration for an authenticated
external owner.

The same external-owner rule now applies to module bytecode artifacts in
execution-instance validation. This keeps semantic-pack hydration, checked
graph admission, nominal identity, and executable-instance ownership on one
boundary instead of falling back to source ownership.

Validation evidence:

- ReleaseFast build passed after the owner changes.
- A real `vjblog/api.vj` aggregate was produced and its application semantic
  interface was loaded through the ordinary source command.
- The authenticated source path reduced package admission from the previous
  approximately 34 ms to approximately 0.05 ms before reaching later linking
  work.
- A standalone checked artifact produced by the same CLI launched through the
  normal artifact path and reached the product entry successfully.

The source command now selects the authenticated application artifact as the
sole executable owner when `VJ_APPLICATION_BYTECODE_AGGREGATE` is configured;
it no longer compiles and links a second source copy of the same package. A
real source command with the matching semantic interface and aggregate reached
the normal component engine and product entry successfully. This is an
owner-selection correctness result, not a Node parity or completion claim.

## 2026-10-14: close deferred-body and compiler-owner admission gaps

Compiler-owned intrinsic and direct-standard-library wrappers now validate the
complete wrapper shape and exact host signature before mutating the retained
AST or declaration catalogue. Their catalogue entries are marked signature
resolved and body complete only at the commit boundary. A failed validation
cannot leave a partially published owner that later re-enters source analysis.

Interface-bound source completion now recursively materializes function bodies
inside nested module declarations before publishing a body-complete owner.
Top-level-only materialization could otherwise mark a package complete while a
nested body remained deferred.

The explicit application aggregate run path also rejects an aggregate whose
authenticated entry does not canonically match the requested `.vj` input. This
prevents a stale or unrelated artifact from executing under the wrong product
identity.

Validation: ReleaseFast build, the full VJBlog GA gate, a mismatched aggregate
negative test (failed closed with exit code 1), and `git diff --check` passed.
Independent review found no remaining P0/P1/P2 issue in the aggregate entry
path. No Node parity or completion claim is attached.

## 2026-10-14: certify completed semantic bodies at the owner boundary

The source admission path was still rechecking statement identities,
control-flow parent links, and child ordinals after semantic checking had
already published those facts. This duplicated work on every body and made the
semantic owner and execution owner disagree about who was responsible for
validation.

`CheckedBodySummary` now carries an in-process completion certificate. The
semantic owner sets it only after body checking, owner-level return validation,
and summary finalization have completed without errors. Certified source
summaries can therefore be admitted without reconstructing the same hash sets
and ordinal map. Interface-only and persisted external summaries never receive
this certificate and continue through conservative validation or artifact
ownership checks.

Validation: ReleaseFast build, the full VJBlog GA gate, and `git diff --check`
passed. This is an admission-cost and ownership-boundary correction; no new
Node parity result is claimed.

The continuous component mid-tier promotion gate was also rerun against the
same ReleaseFast artifact after the certificate change. It passed with native
promotion, JIT publication, trace publication, zero process deoptimizations,
and a qualified HTTP response stream. This confirms that the admission
certificate did not weaken tier promotion or fallback ownership. The gate is a
runtime correctness check, not a new cross-runtime performance result.

## 2026-10-14: package admission no longer enters deferred body lowering

Package-owned source admission previously had a remaining interface-loader
branch that could bind an interface and then call deferred body materialization
when `package_compilation_active` was true. That preserved the retired
declaration-first/two-pass owner model and could re-traverse a program after
its package boundary had already been selected.

The package path now admits only through the normal complete semantic analysis.
Interface binding and body materialization remain available only to the
standalone source-hydration lane (`defer_function_bodies`); a package owner
cannot be promoted from an interface view after admission. This makes the
semantic package owner and the body-complete executable owner the same
transaction and removes the deferred-lowering product bypass.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `bash scripts/checks/product/vjblog/check_vjblog_ga.sh` passed, including
  source/program startup, package invalidation and cycle rejection, schema and
  worker lifecycle, host effects, real HTTP, JWT/security, and client checks.
- `git diff --check` passed.

This is an ownership and correctness boundary change. No new Node.js parity
claim is made from this validation.

The now-unreachable package promotion helper was removed as part of the same
boundary cleanup. There is no product call site that can materialize a deferred
body and then relabel it as a package executable owner.

## 2026-10-14: close the HTTP request-admission cancellation window

The HTTP coordinator previously exposed a gap between scheduler submission and
publication of the request record. If the transport aborted in that interval,
`abort()` could not find the request, leaving the admitted handler running and
retaining its input through an orphaned scheduler task.

The coordinator now publishes a transport-id to scheduler-id admission record
before the request becomes visible, tracks the exact pending input owner, and
cancels both on transport abort, failure, and shutdown. Reentrant cancellation
also removes the matching input root before returning. The normal publication
path removes the same record atomically with the move into `requests_`.

Validation:

- ReleaseFast build passed after the change.
- `VJ_ARTIFACT_ROOT=... bash scripts/checks/runtime/check_vj_http_representative_contract.sh`
  passed for source/program/AOT response, invalid-input, route-error, and
  shutdown behavior.
- `git diff --check` passed.

This closes an HTTP lifecycle ownership hole. It is not a new Node.js
performance result.

The cancellation boundary was tightened once more after review: the resumed
submission path now rejects any admission that observes `Closing`, `Closed`, or
`Failed`, even if shutdown cleared its pending maps during reentrant scheduler
cancellation. This prevents a request from being published after transport
shutdown.

ReleaseFast build, the representative HTTP contract, and `git diff --check`
passed after this guard.

## 2026-10-14: product reachability for all five execution tiers

The maintained VJ Blog component gate was run separately through all five tier
policies on the same ReleaseFast checked artifact and the ordinary HTTP route:

- `typed-slot`: 120/120 validated responses; no optional tier publication, as
  required by the policy.
- `native-baseline`: 120/120 validated responses; native baseline publication
  and native promotion were observed, with zero deoptimizations.
- `tiered-jit`: 120/120 validated responses; native baseline, native
  promotion, and JIT publication were observed, with zero deoptimizations.
- `trace`: 120/120 validated responses; native, JIT, and trace publication were
  observed, with zero deoptimizations.
- `full`: 120/120 validated responses; native, JIT, and trace publication were
  observed, with zero deoptimizations.

The gate checks the same handler, response status, and execution trace for each
policy; it does not substitute a benchmark-only selector. Raw outputs and the
reproduction command are retained in
`docs/plan/evidence/20261014-five-tier-policy-r1/`.

This closes the product-reachability evidence gap for the five coordinated
policies on this workload. It does not close the separate AOT artifact matrix,
full route-set equivalence, or complete-language acceptance gates.

## 2026-10-14: ReleaseSafe regression gate after admission ownership fixes

The full ReleaseSafe test target completed successfully after the package-owner
and HTTP admission-lifecycle changes:

- `scripts/maintenance/vj_build.sh test -Doptimize=ReleaseSafe` completed with
  the grammar and parser suites passing (130 parser cases, 260 assertions),
  followed by the C++ component scheduler, closure-capture, typed product
  session, failure, and retained-resource checks.
- The component checks covered indirect-entry rollback, allocation-failure
  retries, copied captures, terminal failure, retained managed results, and
  cleanup of the idle benchmark cache and temporary roots.
- No test-only execution path or benchmark result is inferred from this gate;
  it is a correctness and lifecycle regression result.

This validates the current ownership changes under ReleaseSafe. It does not
close the remaining full-language, complete route-set, or Node.js parity gates.

## 2026-10-14: preserve source fallback for ABI-mismatched stdlib wrappers

The compiler-owned wrapper regression exposed two distinct defects that had
been conflated by the runtime error:

1. Source lowering skipped an entire stdlib-path session, even when a wrapper
   had a retained source body and an ABI different from the host capability.
2. Semantic resolution could leave a host identity on that retained wrapper
   symbol. The identity was not an execution owner until the wrapper body had
   actually been consumed by the compiler-owned publication transaction.

The source candidate boundary now excludes only body-free, committed host
owners. Retained source bodies remain ordinary checked candidates, and the
owner publication code clears copied identities only on the local wrapper
symbol; imported host symbols are untouched. The scheduler also preserves the
owning lowering error instead of replacing it with the generic “no admitted
target” message.

Validation:

- ReleaseFast build passed.
- The focused compiler-owned module contract regression passed all five cases:
  exact owner publication, wrong parameter rejection, wrong return rejection,
  transactional partial failure, and an ABI-mismatched `int` to `int?`
  source fallback that executed successfully.
- ReleaseSafe full regression completed with the grammar/parser and component
  lifecycle suites passing; `git diff --check` passed.
- The representative HTTP contract passed again on the rebuilt ReleaseFast
  runtime for source, checked-program, and AOT JSON responses, invalid input,
  route errors, and shutdown.

The original `int` to `float` wrapper case now reports the real owning error:
`direct CFG checked conversion representation is not implemented`. That is a
separate numeric-conversion design gap and is not counted as source-owner
admission failure or as a performance result.

## 2026-10-14: add the missing checked-CFG integer-to-float conversion

The remaining numeric error was caused by a missing representation in the
checked component IR, not by package admission or wrapper ownership. Semantic
checking already admits `int` to `float` widening and the legacy IR/runtime
already defines the operation, but the checked CFG had no conversion opcode.
Consequently, source fallback reached CFG lowering and failed with the generic
unsupported-representation diagnostic.

The checked CFG now emits an explicit `INT_TO_FLOAT` instruction for the
authenticated contextual conversion. Admission and type transfer require an
integer input and a float result. The ordinary managed component executor
performs the conversion using the signed integer value and IEEE double
representation. This preserves the mature language rule at the typed IR
boundary instead of routing a scalar conversion through a host call or a
benchmark-only shortcut.

The native instruction decoder and borrowed linear activation recognize the
same scalar conversion, so this widening does not force a managed call solely
because it crosses from integer to float. The checked opcode remains the
single source of truth for both paths.

The same opcode is also admitted by root liveness, aggregate-borrow checks,
dominance, trace planning, and leaf/region inlining. This prevents a later
tier from treating a semantically valid conversion as an unknown instruction.

Validation:

- ReleaseFast build passed.
- The full ReleaseSafe regression gate passed: 130 parser cases and 260
  assertions, followed by the component scheduler, closure, product-session,
  retained-result, and cleanup checks.
- The focused compiler-owned module contract regression passed all six cases,
  including a source wrapper returning `float` from an `int` argument and a
  checked float comparison.
- The representative HTTP contract passed for source/program/AOT JSON,
  invalid input, route errors, and shutdown.
- The full ReleaseSafe regression gate passed after the tier-boundary updates;
  the component scheduler, closure, product-session, retained-result, and
  cleanup checks remained green.
- `git diff --check` passed for the changed source, CFG, runtime, and focused
  regression files.

This closes the independently reproduced numeric CFG correctness gap. It does
not constitute a Node.js startup or throughput result.

## 2026-10-14: VJ Blog unified-runtime GA gate

The complete VJ Blog product gate passed on the same ReleaseFast runtime
generation. The maintained product-owner audit also passed: the CLI enters
`cpp_product_runner`, the component runtime is the build owner, and the
retired backend selectors and HTTP owner are absent from the product graph.

The GA gate verified source and checked-artifact startup, package invalidation
and cycle rejection, clean-machine onboarding, schema lifecycle and recovery,
publish-worker scheduling and reconnect, host effects, real HTTP API behavior,
JWT authentication and refresh rotation, cancellation/shutdown, browser
client contracts, and the Linux container substitute. All checks reported
PASS, including the real API and artifact startup paths.

This is current correctness and product-path evidence for VJ Blog. It does not
establish Express equivalence or any Node.js performance ratio.

## 2026-10-14: typed-body cycle tracking uses sealed expression IDs

The checked-body lowerer no longer hashes an `ASTExpr*` in its recursion-cycle
set for sealed bodies. Semantic publication already assigns every expression a
stable body-local index, so the typed path now uses a byte vector indexed by
that identity. The legacy pointer set remains only for unsealed compatibility
callers. This removes one per-expression pointer-hash operation without
changing lowering semantics, ownership, or fallback behavior.

Validation:

- ReleaseFast build passed.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

This is a lowering-overhead slice, not a startup or Node.js performance result.
The larger remaining redesign is to make operand and statement recursion consume
sealed IDs directly instead of recovering source nodes from the typed-body
provenance tables.

## 2026-10-14: sealed IDs reused for binary operand lowering

The typed-body lowerer now passes the already-published expression ID when
recursing into binary operands. Binary operators therefore avoid a second
source-pointer lookup in the sealed expression index; the unsealed compatibility
path still resolves operands from the source AST. This slice covers coalesce,
nullable comparisons, short-circuit boolean operators, scalar comparisons,
string operators, and arithmetic binary operators through the same checked
operand topology.

Validation:

- ReleaseFast build passed.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed from
this isolated lowering change. Remaining work is to extend the same ID-based
entry to other expression families and then remove source-AST reads from the
typed lowerer once complete-body coverage is available.

## 2026-10-14: sealed IDs reused for call operand lowering

The typed-body lowerer now carries published expression IDs through normalized
ordinary and indirect call arguments, and through indirect call callees when a
sealed call record provides the operand identity. Binary operands use the same
ID path. These paths no longer perform the extra typed-expression index lookup
before recursive lowering; unsealed compatibility callers retain the existing
source-AST path. Append expressions and enum constructors still require the
same migration.

Validation:

- ReleaseFast build passed.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

This is an implementation and correctness slice only. It provides no startup,
throughput, latency, CPU, or memory result. The next boundary is to publish
complete operand IDs for the remaining expression families, then make the
sealed lowerer reject any source-AST fallback instead of retaining a duplicate
typed-body walk.

## 2026-10-14: sealed IDs cover aggregate, control, and constructor operands

The typed-body lowerer now forwards published expression IDs through array
elements, indexing, record fields, member receivers, assignments, grouping,
unary operations, enum-constructor payloads, match subjects and value arms,
and ternary branches. This extends the same single checked operand topology
already used by binary and ordinary call lowering. The unsealed compatibility
path remains source-based; sealed paths reject missing operand identities.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining compiler work is to remove the typed lowerer's source-node recovery
from metadata and make the sealed representation itself the lowering input;
this slice only eliminates recursive operand re-indexing while preserving the
current AST-backed record lookup.

## 2026-10-14: direct sealed expression-to-structure identity

`CheckedTypedBody` now publishes a direct expression-id to structure-id table.
When recursive lowering already carries a sealed expression ID, the CFG entry
uses that table instead of looking up the source pointer in
`expression_structure_index`. The seal validates that every published
expression has exactly one structure identity and rejects incomplete products.
This makes the ID path authoritative at the admission boundary while keeping
source pointers as provenance for the remaining migration.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No performance result is claimed. The remaining AST dependency is inside
`expression_raw`, which still reads source-backed fields for operation-specific
details; the next design slice must copy those details into the sealed
expression record and lower directly from that immutable record.

## 2026-10-14: sealed literal lowering uses the published record

The sealed expression entry now passes its direct structure identity into
`expression_raw`. Integer, float, string, and boolean literals consume the
immutable checked values from that record, so sealed literal lowering no longer
re-reads the source union or performs a source-pointer structure lookup. The
unsealed path retains the source literal representation for compatibility.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining operation-specific source reads are concentrated in call, lambda,
member, and identifier lowering; those fields must be copied into the sealed
record before the AST-backed lowering path can be retired.

## 2026-10-14: operation lowering reuses sealed structure metadata

The sealed `expression_raw` path now consumes the published structure directly
for expression kind, aggregate shape, member operation/name, lambda metadata,
call metadata, assignment conversion metadata, unary operations, and binary
operations. This removes repeated source-pointer structure lookups while
preserving source unions only for unsealed compatibility callers. The direct
expression-to-structure identity remains validated at body seal time.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining source dependency is now primarily semantic value/type helpers and
the call/lambda source unions used only where the sealed record does not yet
carry a copied field. Those fields are the next migration boundary.

## 2026-10-14: sealed lambda identity is explicit

The checked expression structure now publishes an authenticated lambda identity
alongside its copied capture and parameter metadata. Sealed closure lowering
uses that identity to address the program lambda table and no longer binds the
closure through `node->as.lambda`. Source lambda fields remain available only
to unsealed compatibility callers.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. Call
metadata and semantic type/value helpers remain the next sealed-record boundary.

## 2026-10-14: sealed call target and signature identities are direct

Sealed call lowering now consumes the published call target, callable
signature, variant, argument counts, and callee topology directly from the
expression structure. It no longer asks the source-pointer maps to recover the
call target or signature, and indirect callee structure lookup uses the sealed
operand ID. Unsealed calls retain the source-backed compatibility path.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining call source dependency is limited to unsealed fallback behavior and
the semantic type/value helpers that still accept source nodes; those helpers
are the next boundary for a fully record-driven lowerer.

## 2026-10-14: sealed checked type anchors are direct

Expression structures now carry the canonical checked result type copied during
body sealing. Sealed `expression_raw` lowering derives its input type from the
published conversion chain and its result type from the same immutable record,
avoiding repeated source-node type-map queries across aggregate, member,
identifier, call, assignment, unary, binary, match, and conditional paths.
Unsealed callers retain the existing type helpers.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining source dependency is now limited to operand type checks and semantic
helpers for child nodes; the next step is to propagate child expression IDs
through those helpers and remove their source-node map lookups.

## 2026-10-14: child operand type checks use sealed IDs

The typed CFG lowerer now resolves child operand types directly from sealed
expression IDs for aggregate elements and fields, indexed/member receivers,
assignments, unary and binary operands, conditionals, and normalized call
arguments. The helper fails closed when a sealed operand identity is missing;
unsealed callers continue to use source-node type lookup.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. Match
arm values, nested member receivers, and remaining semantic helper APIs still
need direct ID-aware type access before source-node type lookup can be removed
from sealed lowering entirely.

## 2026-10-14: match values and nested receivers use sealed IDs

Match arm value validation now reads the arm expression type from the sealed
match value identity before lowering it. Sealed enum pattern validation uses
the copied pattern type, and array-append receiver checks use the sealed callee
operand structure and receiver type. These paths no longer recover child types
through source-node maps when the body is sealed.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining migration is to make semantic helper APIs accept expression IDs
directly, then reject source-node type lookup for all sealed child paths.

## 2026-10-14: sealed grouping, null checks, and match structures use IDs

Grouping validation now uses the sealed operand type. Null-comparison detection
uses the sealed child expression kind and optional identity instead of walking
the source grouping chain. Match lowering reuses the sealed expression
structure, and match pattern/value checks remain ID-based for sealed bodies.
Nested member and append receiver checks continue to use their sealed operand
structures.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining design work is to expose ID-aware semantic type helpers outside the
CFG header and remove the final sealed source-node fallback checks.

## 2026-10-14: sealed operand sources are read from structure IDs

Recursive typed CFG lowering now obtains child source identities through the
already-authenticated sealed structure rather than calling the source-pointer
`typed_operand` lookup for each operand. This covers aggregate elements,
index/member operands, calls, assignments, unary/binary expressions,
conditionals, and match subjects. The source pointer remains provenance for
diagnostics and for unsealed compatibility callers.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
next boundary is to remove the remaining source-node access from semantic
helpers and make sealed lowering consume only expression IDs and copied facts.

## 2026-10-14: sealed root conversion and type anchoring are direct

The sealed `expression` entry now obtains conversion input/output types,
identifier storage binding, and the canonical root type from the sealed
structure and checked expression record. It no longer re-queries
`expression_input_type(node)` or `expression_type(node)` for sealed roots before
or after lowering. Unsealed expressions continue through the original semantic
helpers.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining source-node semantic lookups are now limited to compatibility paths
and child helper APIs that still lack an expression-ID overload.

## 2026-10-14: recursive block lowering uses sealed statement IDs

`CheckedTypedBody` now publishes a direct statement-id to structure-id table.
The statement lowerer accepts an optional sealed statement identity, and typed
block recursion passes child IDs directly instead of rediscovering each child
structure through the source statement pointer map. Seal validation rejects
missing or duplicate statement structure identities.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. Other
control-flow statement edges still need to forward their child IDs; after that,
the remaining statement helper APIs can be made ID-only for sealed bodies.

## 2026-10-14: statement branches reuse sealed child topology

Control-flow statement lowering now reads its sealed statement structure and
child sources directly for blocks, conditionals, loops, range loops, and
returns. These paths no longer perform a second source-node structure lookup
after the statement entry has been admitted. Block recursion already forwards
the child statement ID; the remaining branch recursion still needs to forward
its IDs into `statement()`.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
next step is to pass sealed child IDs through conditional, loop, and return
statement recursion, then remove the source-pointer statement helper from the
sealed path.

## 2026-10-14: control-flow recursion forwards sealed child IDs

Conditional branches, C-style loop initialization/body, integer and collection
range-loop bodies, and while-loop bodies now pass their sealed child statement
IDs into recursive lowering. The statement entry can therefore select the
already-published statement structure directly instead of rediscovering it from
the child source pointer. Unsealed source programs continue with the legacy
recursive call form.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining statement source dependency is limited to expression and pattern
helpers inside control-flow lowering; those need the same ID-aware treatment.

## 2026-10-14: statement expression IDs reach declarations and exits

Declaration initializers, expression statements, returns, and throws now carry
their sealed expression IDs into typed lowering. Their type checks use the
authenticated expression record rather than re-reading the source expression
type map. Sealed expression type lookup also preserves the final target of an
authenticated contextual conversion, so valid widening such as `int` to
`int?` remains accepted while the lowerer stays independent of the source
inferred type.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases, including optional
  source returns and numeric source conversion.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining migration work is to forward expression IDs through conditional and
loop conditions and to remove the last source-node helper dependencies from
sealed control-flow lowering.

## 2026-10-14: sealed control-flow conditions use expression IDs

Conditional conditions and if-let values, C-style loop conditions and
increments, integer and array range operands, and while conditions now forward
their sealed expression IDs into lowering. Type checks, conversion handling,
array layout selection, and expression emission therefore consume the
authenticated typed-body records on these paths instead of consulting the
source expression type map.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining source dependency is now concentrated in pattern handling and the
legacy unsealed compatibility path; the next design step is to publish pattern
IDs and finish the AST-free typed-body lowerer boundary.

## 2026-10-14: match block bodies forward sealed statement IDs

Match arms with statement bodies now pass the sealed body statement identity
into recursive lowering. This removes another source-pointer structure lookup
from typed match lowering while preserving the existing authenticated pattern
and arm-value records.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. Pattern
identity publication and the remaining legacy unsealed compatibility path are
still outside the AST-free typed-body boundary.

## 2026-10-14: typed match form checks no longer require source patterns

Typed match lowering now treats sealed pattern records as the semantic source
for arm form, variant identity, wildcard checks, and exhaustive coverage. The
source pattern accessor is only used by the unsealed compatibility path; typed
arms no longer require a source pattern pointer merely to pass admission.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. Match
arm value and block source pointers remain as provenance while their sealed
expression and statement IDs are consumed; the unsealed compatibility path is
still separate from the target typed-body pipeline.

## 2026-10-14: sealed expression lowering has a single typed-body entry

Typed match arm values now use a single `sealed_expression` entry that validates
the expression identity and dispatches lowering with its sealed ID. This keeps
the remaining source provenance access in one migration boundary instead of
scattering direct `CheckedTypedBody::expressions[id].source` reads through
control-flow lowering.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
next step is to apply this entry to remaining typed call, match, and aggregate
operand paths and then replace the source-backed expression implementation with
an immutable structure-based lowerer.

## 2026-10-14: sealed variant payloads use pattern identities

Sealed pattern records now publish direct identities for variant inner, tuple
element, and record field patterns. Variant payload lowering consumes those
indices directly when projecting bindings, instead of converting nested sealed
patterns back to source pointers and resolving them through `pattern_index`.
Seal validation still rejects any nested pattern outside the authenticated
body product.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. Match
arm pattern form publication and the legacy unsealed compatibility path remain
to be completed before the typed lowerer can be declared AST-free.

## 2026-10-14: typed call operands use the sealed expression entry

Typed operand lowering, direct and indirect call callees, normalized call
arguments, and call operands now use the shared sealed-expression entry. The
lowerer no longer repeats direct source access at each call-site when resolving
an authenticated expression ID. This preserves one owner for identity checks
and makes the eventual immutable expression lowerer replaceable at one
boundary.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. Lambda
body provenance and a small number of source-backed compatibility helpers
remain before the typed expression implementation can be replaced wholesale.

## 2026-10-14: expression-bodied lambdas carry a sealed body ID

Expression-bodied sealed lambdas now pass their body expression identity through
the synthetic-return lowering boundary. The synthetic return is no longer
required to rediscover the body through the enclosing source statement
topology; return validation and lowering consume the authenticated expression
ID. Source provenance remains available only for the current migration bridge.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. Block
lambdas and the final source-backed expression implementation still require the
same ID-first boundary before the AST-free lowerer is complete.

## 2026-10-14: block-bodied lambdas pass their sealed root statement ID

Block-bodied sealed lambdas now pass the root statement identity through
`lower_function` into the initial statement lowering call. The lambda body no
longer relies on an unqualified source-pointer lookup to discover its root
statement structure; recursive lowering remains ID-driven from that entry.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
lambda source pointer remains provenance for the current AST-backed lowering
implementation and will be removed when the immutable body lowerer replaces
that implementation.

## 2026-10-14: expression lambda signatures use sealed type facts

Expression-bodied sealed lambdas now derive their callable signature from the
sealed lambda structure's checked type. The lambda initialization path no
longer reads the body expression source merely to recover the lambda type;
synthetic-return lowering receives the body expression ID separately.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
body expression source remains only at the synthetic-return compatibility
bridge until the expression lowerer itself accepts immutable body records.

## 2026-10-14: typed match values no longer require source operands

Typed match arm values now validate their presence and type through the sealed
expression index and lower directly through `sealed_expression`. The source
arm value is required only by the unsealed compatibility path, removing another
source-provenance dependency from the typed match pipeline.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. Match
block body provenance and the core AST-backed expression implementation remain
the final typed-lowering migration boundaries.

## 2026-10-14: sealed-lowering source dependency audit

An exact source audit of `checked_expression_cfg.hpp` identified 49 matching
references, but most are already guarded compatibility or provenance helpers.
The remaining typed-path dependencies cluster into three owners: statement
child source recovery (block and match body entry), expression source recovery
inside the legacy implementation, and a small set of source-backed helper
queries used by assignment/member lowering. This separates the next work into
an interface migration rather than more local call-site substitutions.

No implementation or performance claim is made from this audit. The next
design change must give statement lowering an immutable structure entry and
give expression lowering an immutable operation record, then remove these
source recoveries at their owning boundaries.

## 2026-10-14: sealed block statements can lower without child source nodes

Typed block recursion now passes sealed child statement IDs without requiring a
source statement pointer. The statement entry accepts an ID-only invocation,
and expression statements, declaration initializers, returns, and throws use
their sealed expression IDs directly in that mode. Unsealed callers retain the
existing source-based path.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
remaining statement source dependency is concentrated in control-flow branch
topology and match block body lowering; those cases need the same ID-only
statement entry treatment.

## 2026-10-14: typed match block bodies use ID-only statement entry

Typed match arm block bodies now invoke statement lowering with the sealed body
statement ID and no source body pointer. The unsealed match path still passes
its AST body normally. This completes the same source-removal boundary already
used by typed blocks for match-body entry.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. Typed
control-flow branches still pass source nodes while their child IDs are
forwarded; those branches are the next statement migration boundary.

## 2026-10-14: sealed if branches use ID-only bodies and expressions

Typed `if` lowering now obtains its condition, if-let binding value, and then
and else bodies from sealed expression and child-statement IDs. The sealed path
does not read the `ASTIfStmt` union or require branch source pointers; unsealed
callers retain the existing path.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. C-style
loops, range loops, and while branches remain to receive the same ID-only
control-flow treatment.

## 2026-10-14: C-style for lowering uses sealed child and expression IDs

Typed C-style `for` lowering now obtains condition and increment expressions,
initializer and body statements from sealed IDs. The sealed path no longer
reads the `ASTForStmt` union or requires source pointers for its child
statements; missing optional condition and initializer cases remain explicit in
the sealed topology.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. Range
loop and while lowering still need the same ID-only control-flow treatment.

## 2026-10-14: range-loop lowering uses sealed expression and body IDs

Typed integer-range and array-range lowering now obtains iterable and range
expressions from sealed IDs and enters the loop body through its sealed child
statement ID. The sealed path no longer reads the `ASTForInStmt` union for loop
control or requires a source body pointer; unsealed range loops remain
compatible.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. While
lowering remains the final control-flow branch requiring the same ID-only
statement treatment.

## 2026-10-14: while lowering uses sealed condition and body IDs

Typed `while` lowering now obtains its condition expression and body statement
from sealed IDs. The sealed path no longer reads the `ASTWhileStmt` union or
requires a source body pointer; unsealed callers retain their source-based
behavior.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
main statement control-flow branches now have ID-only entry paths; remaining
source dependencies are inside the expression implementation and compatibility
helpers.

## 2026-10-14: ID-only return paths are null-safe

The statement migration audit found an unguarded `ASTReturnStmt` union access
that would have dereferenced a null source node in an ID-only return. The
return lowering path now treats source metadata as optional, obtains workflow
flags from the sealed statement structure, and lowers the value through its
sealed expression ID. The build failure introduced while making this boundary
explicit was corrected before validation.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. This
is a correctness and ownership fix; expression implementation source accesses
remain the next migration surface.

## 2026-10-14: ID-only control-flow audit remains green

After completing the while migration, the focused ownership contract exercised
the updated sealed statement paths again. The audit also caught and corrected
an unguarded return-union access before accepting the build, confirming that
ID-only statements are not merely compile-time substitutions.

Validation:

- ReleaseFast build passed after the correction.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
next work remains the AST-backed expression implementation, especially
assignment/member/place lowering.

## 2026-10-14: deferred lowering now requires a positive body certificate

The deferred executable-body boundary previously treated the presence of a
`CheckedBodySummary` as sufficient ownership. That allowed a partially
visited or structurally incomplete summary to authorize deferred lowering,
where the lowerer could fall back to source AST discovery. This blurred the
semantic package/body-complete owner boundary and could reintroduce duplicate
body work.

`CheckedExecutionInstances::has_complete_body_product` now requires the
semantic owner's `execution_structure_validated` certificate and matching
statement and expression structure indexes before a body can authorize
deferred lowering. A missing or incomplete certificate fails closed; it does
not trigger an AST fallback. This keeps package admission, typed-body sealing,
and deferred executable publication on one authenticated owner contract.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
change closes an ownership and correctness gap; expression lowering still has
remaining source-provenance migration work.

## 2026-10-14: typed expression lowering removes direct union binding

The typed lowering path previously created unconditional references to the
source AST unions for calls, assignments, unary and binary operators, enum
matches, and conditional expressions. Even when sealed facts were available,
those references kept the source representation as an implicit execution
dependency.

These expression branches now bind source unions only for the unsealed
compatibility path. Typed lowering obtains operators, operands, call metadata,
assignment storage conversions, match arm topology, and conditional operands
from sealed structures and IDs. An incomplete typed structure fails closed
instead of silently reopening source interpretation.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. This
removes a source ownership dependency from the typed execution boundary; the
remaining source references are confined to compatibility paths and metadata
provenance.

## 2026-10-14: sealed statement diagnostics are null-safe

The ID-only statement path can intentionally have no AST source node. Its
missing-topology diagnostic still read the return-statement union while
formatting the error, which made an admission failure capable of becoming a
null dereference. The diagnostic now treats source location and return-value
metadata as optional and reports an authenticated owner failure instead.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No performance result is claimed; this closes a failure-mode defect at the
sealed statement ownership boundary.

## 2026-10-14: external package bodies no longer fall back to AST discovery

`CheckedExecutionInstances` still had one legacy branch for installed
aggregates and bytecode artifacts: when no source analyzer was present, it
rescanned the borrowed declaration AST to discover callable edges. That made a
dependency-owned body part of the source admission path and could assign
local execution identities to foreign code.

The branch now requires an authenticated aggregate owner and consumes its
already-linked call identities. It does not visit the declaration AST. A body
without either a source owner or an authenticated package owner is rejected
immediately. This makes package certificates and linked tables the sole owner
of dependency call edges.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. This
removes the final identified external-body AST fallback from execution-instance
admission.

## 2026-10-14: source admission requires the complete typed-body summary

Source-owned execution-instance collection still accepted an older
fact-only fallback when a function had no `CheckedBodySummary`. That path was
not sufficient to authorize deferred executable lowering and retained a
second representation of body metadata.

Source owners now require the complete checked-body summary at this boundary.
Missing summaries fail admission with the function identity; the collector no
longer downgrades to fact-only body discovery. This aligns semantic
publication, typed-body sealing, and deferred lowering around one owner
contract while leaving structured facts available for diagnostics and
non-source package metadata where explicitly required.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. This
removes another legacy admission fallback; current quantitative performance
status remains unchanged.

## 2026-10-14: foreign owners cannot consume source body facts

The remaining fact-only branch allowed a non-source execution owner to use
`CheckedBodyFact` records borrowed from another semantic owner. Those facts
are useful for diagnostics, but they are not a package certificate and cannot
authorize executable identities.

The branch now fails closed. Dependency-owned execution must use its
authenticated package certificate and linked tables; source-owned execution
must use the complete typed-body summary. This removes the last executable
consumer of cross-owner fact-only body discovery.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
change closes an ownership boundary and keeps quantitative status unchanged.

## 2026-10-14: retired fact-only execution storage removed

After source owners were made summary-only, the execution-instance collector
still allocated and indexed per-function `CheckedBodyFact` vectors solely for
the retired fallback. That preserved duplicate metadata and unnecessary
startup allocation even though no valid execution path could consume it.

The collector no longer stores those vectors or enables the fact-only mode.
Typed summaries remain the source-owner execution input; package certificates
remain the dependency input. The diagnostic fact structures remain available
to semantic tooling and typed-body sealing where they are explicitly owned.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. This
removes obsolete admission storage; quantitative measurement remains pending a
complete correctness gate.

## 2026-10-14: dead fact-only discovery implementation removed

The old `CheckedBodyDiscovery::scan_facts` implementation had no remaining
callers after execution admission moved to complete typed summaries and
authenticated package tables. Keeping it would preserve a second body
discovery algorithm and invite future fallback use.

The unused implementation is now deleted. Semantic facts remain part of the
semantic analyzer and typed-body sealing contracts, but there is no standalone
fact-only execution discovery path.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. This
is an architectural deletion and maintenance reduction.

## 2026-10-14: source visitor is restricted to global initializers

The remaining AST visitor entry point could still be called with function
definitions even though function execution now requires a typed summary. Its
contract was implicit, so a future caller could silently reintroduce source
body discovery.

`scan_with_callback` now rejects non-empty function input explicitly. The
visitor is retained only for global initializers, which do not yet have a
function-owned typed-body record. This makes the source/function boundary
enforceable in code rather than by caller convention.

Validation:

- ReleaseFast build passed, including the standard-library checked program and
  semantic package build.
- The compiler-owned module contract passed all six cases.
- The component product-owner audit passed.
- The HTTP middleware source/program contract passed.
- `git diff --check` passed.

No startup, throughput, latency, CPU, or memory improvement is claimed. The
change prevents reintroduction of function AST discovery through this helper.

## 2026-10-14: function discovery fallback is closed at the execution owner

The execution-instance owner now rejects any function list before invoking the remaining source visitor fallback. The fallback is explicitly limited to global initializers, which do not yet have a function-owned typed-body summary. Function bodies must enter through a complete semantic body summary or an authenticated package owner; a future visitor change cannot silently reintroduce AST-based deferred function lowering through this branch.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

This closes an admission invariant. It is not a performance result. Global initializer discovery remains a separately tracked boundary until its semantic package receives an equivalent typed product.

## 2026-10-14: package-owned analyzers cannot materialize deferred bodies

The semantic materialization APIs now reject every analyzer attached to a package compilation session. Deferred body materialization remains available only to the standalone source lane. This removes the last API-level permission to reopen a package body after declaration or interface publication and makes the package owner immutable once attached to the package transaction.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

This closes the package materialization escape hatch. It is an ownership and correctness change, not a measured performance result.

## 2026-10-14: source discovery API now exposes only the global boundary

The remaining AST discovery entry point was narrowed from a generic function-and-global scanner to `scan_global_initializers_with_callback`. The execution owner no longer passes a function span into this visitor, and the compatibility `scan` wrapper rejects nonempty function input before forwarding only globals. This expresses the invariant in the API shape instead of relying on a runtime guard.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

This removes the function AST visitor path from the discovery API. Global initializer typed-product work remains separately tracked; no performance claim is made.

## 2026-10-14: global initializers publish a semantic summary

Global initializers now have an explicit semantic owner map keyed by `ASTDecl*`. Expression facts published while a variable declaration is checked populate that summary, and the execution-instance owner consumes the certified summary through `scan_summary`. A global initializer without a complete summary or compilation-graph owner is rejected; it no longer falls back to source AST discovery in the product path.

The summary is separate from function summaries, so no fake function owner or synthetic activation is introduced. The existing CFG initializer lowering still consumes the initializer expression for code generation, but its type and callable discovery admission now comes from the semantic product.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

This removes the product-path global discovery fallback. It is an admission and correctness improvement; no performance result is claimed.

## 2026-10-14: global initializer admission is summary-only

The product execution-instance collector now requires a complete global initializer summary from the owning semantic analyzer whenever a global is present. Missing compilation ownership or an uncertified summary is a hard admission failure. The old global AST discovery fallback is no longer reachable in the product path.

The summary currently authenticates global expression topology, types, callable uses, and lambdas. `CheckedExpressionCfg::lower_global_initializer` still uses the source expression as provenance while emitting CFG instructions; replacing that final code-generation input with summary IDs is the next lowering step.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

No performance result is claimed.

## 2026-10-14: one executable-owner predicate closes package and lowering boundaries

Package admission, checked compilation-graph admission, execution-instance
construction, semantic-pack validation, and IR module linking now share
`module_is_authenticated_executable_owner()`. The predicate requires a loaded
semantic-interface view, an authenticated owner path, and an explicit installed
aggregate or module-artifact ownership kind. It is deliberately separate from
`module_is_body_complete_owner()`, which remains the rule for source-owned
modules.

This removes the previous duplicated ownership tests that could accept a
declaration-only view in one layer and reject it later during lowering. A
semantic interface can still provide import metadata, but it cannot silently
become a deferred source owner or trigger source hydration. Deferred body
lowering continues to require a body-complete source generation and a sealed
typed body; incomplete owners fail at admission.

Validation:

- ReleaseFast build passed.
- ReleaseSafe component-product regression passed.
- Full VJ Blog GA gate passed, including source/program startup, checked
  artifact startup, lifecycle, host effects, real HTTP API, JWT integration,
  and Linux client substitute.
- `git diff --check` passed.

No performance result is claimed. This is an ownership and failure-boundary
correction required before measuring artifact-start improvements.

## 2026-10-14: source-cold trace isolates dependency admission as the remaining cost

A fresh source-cold launch was run with `VJ_RUN_USE_ADJACENT_ARTIFACT=0` on the
same `vjblog/api.vj` workload. The trace recorded 19 dependency semantic
admission operations totaling 27.100 ms, root `semantic.analysis` at 1.341 ms,
and `listener.ready` at 59.283 ms. The artifact lane separately reached
`listener.ready` at 14.312 ms without any semantic analyzer phase.

An attempted hypothesis that package admission also rechecked the entry module
was rejected by the trace and source state: discovery stores the entry with no
loader module, so admission already skips it. The no-op change was removed.
The confirmed source-cold bottleneck is the serial body-check admission of the
19 dependency modules, not duplicate entry analysis.

Evidence is archived under
`docs/plan/evidence/20261014-source-cold-owner-boundary-r2/`.

The `PackageTypedProduct` publish and seal operations now call the same
predicate directly, so the product builder cannot diverge from the loader,
graph, linker, or execution-instance ownership contract.

Validation: ReleaseFast build and `git diff --check` passed.

## 2026-10-14: current artifact-start trace excludes semantic admission

A fresh ReleaseFast checked artifact was built from `vjblog/api.vj` and launched
through ordinary `vj run <artifact.vjp>`. The trace recorded `artifact.load` at
7.085 ms and `listener.ready` at 14.312 ms. It contains no semantic analyzer,
package-admission, source parsing, or body-checking phase; the remaining work is
checked-table restoration and runtime/listener construction.

The trace and acquisition record are archived under
`docs/plan/evidence/20261014-artifact-start-owner-boundary-r1/`. This is a
boundary result only. It does not establish Node.js parity or claim that the
source-cold lane has been optimized.

## 2026-10-14: type equality avoids the recursive guard for scalar comparisons

The semantic type checker frequently compares resolved scalar or other
non-recursive type categories. `type_equal` now resolves those cases directly
after pointer/null checks, without entering the thread-local recursive-pair
stack. Alias, type-variable, and structural kinds still use the existing
cycle-safe path, so recursive type semantics are unchanged.

A three-round diagnostic source-cold profile of the same VJ Blog package
recorded application-module validation totals of `22.720 ms`, `23.897 ms`, and
`23.040 ms` (type-checking portions `21.615 ms`, `22.729 ms`, and `21.970 ms`).
The earlier owner-index profile recorded `24.139 ms` for the same module set,
but the runs are not a controlled before/after benchmark cohort. This is
therefore retained as diagnostic evidence only, not a performance claim or a
Node.js comparison.

Validation:

- ReleaseFast build passed.
- ReleaseSafe component-product regression passed.
- The three source-cold profile rounds completed the normal `vj run` path and
  retained startup traces and semantic records under
  `docs/plan/evidence/20261014-type-equality-fastpath-r1/`.
- `git diff --check` passed.

The confirmed architectural bottleneck remains package body type checking; the
next work must still address persistent typed package products rather than
assuming this local fast path closes the startup gap.

## 2026-10-14: product lowering now requires a sealed package typed product

The C++ product compiler now enforces the package semantic ownership boundary
before constructing a checked execution graph. When an analyzer belongs to a
package compilation session, its `PackageTypedProduct` must exist and be
sealed; otherwise product lowering fails before any executable publication.
This closes the remaining entry-point bypass in which a caller could provide
complete-looking body summaries without publishing the package-wide module,
import identity, rollback, and owner contract.

Deferred body lowering remains demand-driven, but it can only run on a source
product that passed this sealed package gate and the existing body-complete
certificate. Incomplete source owners and declaration-only external owners
continue to fail closed at admission.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `check_vjblog_ga.sh` passed, including clean runtime, checked artifact
  startup, worker lifecycle, host effects, real HTTP API, JWT integration, and
  Linux client substitute.
- `git diff --check` passed.

This is an ownership and correctness result. No new Node.js performance result
is claimed.

## 2026-10-14: sealed package records are read-only to execution consumers

`PackageTypedProduct::ModuleProduct` now stores `const VJModule*` and
`const SemanticAnalyzer*`. The mutable package session remains the sole
publisher; once consumers obtain the sealed product, they can inspect owner
identity and semantic provenance but cannot mutate the owner through that
record. This makes the package/body-owner boundary enforceable in the C++ type
system instead of relying only on call-site discipline.

Validation:

- ReleaseFast build passed.
- Component product-owner audit passed.
- Compiler-owned module contract passed all six cases.
- `git diff --check` passed.

No performance result is claimed.

## 2026-10-14: package admission is the next measured startup boundary

The current diagnostic startup trace identifies package dependency admission as
the largest measured source-lane phase. In
`docs/plan/evidence/20261014-app-pack-source-owner-r1/api-trace.json`, the
19 package-module admission events total 33.501 ms, while the enclosing
`cpp.package-dependency-admission` phase is 34.243 ms. This is diagnostic
phase attribution, not a Node.js parity result.

The ownership audit found no remaining deferred-body fallback or cross-package
owner bypass. The next optimization must therefore reduce repeated work inside
the already-correct package admission transaction, beginning with per-module
semantic setup and analysis. Any change must preserve one package TypeContext,
one body-complete owner per module, transactional sealing, and full static
validation.

Evidence status: confirmed diagnostic bottleneck; implementation change pending.

## 2026-10-14: package admission cost is type checking, not loader setup

Per-module profiling with `VJ_SEMANTIC_PROFILE=1`,
`VJ_SEMANTIC_PROFILE_DETAIL=1`, and `VJ_SEMANTIC_PROFILE_DETAIL_ALL=1` shows
that the admission cost is concentrated in the validation type checker. Across
the application modules, validation totals about 23.679 ms; analyzer setup,
compiler-host publication, diagnostics, and definite-initialization checks are
small by comparison. The largest modules are:

| Module | Validation |
| --- | ---: |
| `mediaMutationRoutes.vj` | 3.719 ms |
| `postMutationRoutes.vj` | 2.881 ms |
| `replacementMarkdown.vj` | 2.772 ms |
| `authLoginRoutes.vj` | 2.713 ms |
| `adminReadRoutes.vj` | 2.533 ms |

This rules out another loader-only patch. The current design type-checks each
module by walking its AST directly through a fresh `TypeChecker`; the checked
facts are then lowered separately. Mature compilers reduce this boundary with
an immutable typed HIR or persisted package export/body products, rather than
repeating source interpretation in every downstream phase. The next design
change must therefore make typed semantic products the package compilation
unit and let lowering consume them without reopening module AST semantics.

Evidence paths:

- `docs/plan/evidence/20261014-package-admission-module-profile-r2/`
- `docs/plan/evidence/20261014-package-admission-validation-profile-r1/`

Confidence: high for cost attribution; this remains diagnostic evidence and
does not claim Node.js parity.

## 2026-10-14: final product gate after certificate accounting fix

The final ReleaseFast artifact was rebuilt after both function-body and global-initializer certificate fixes. The complete VJ Blog GA gate passed, including source and program worker paths, long-lived worker cancellation, host effects, real HTTP API integration, checked artifact startup, JWT security checks, and the Linux client substitute.

No performance result is claimed.

## 2026-10-14: global initializer certificates distinguish warnings from errors

The same certificate accounting defect was present for global initializers: initializer validation compared the aggregate diagnostic count, so a warning-only initializer could not publish a complete summary. Global initializer certificates now compare the type-error counter before and after the initializer. Warnings remain diagnostics and do not invalidate a semantically valid initializer; actual type errors still fail admission.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `check_vjblog_publish_worker_loop.sh` passed for source and program lanes.
- `compiler_owned_module_contract_test.py` passed all six cases.
- `check_vj_component_product_owner.py` passed.
- `git diff --check` passed.

No performance result is claimed.

## 2026-10-14: body certificates now distinguish errors from warnings

The source package admission failure for the long-lived VJ Blog publish worker was traced to `runLoop`. Its intentional `while true` liveness warning was stored in the type checker's diagnostic vector, and the body certificate incorrectly treated the aggregate diagnostic count as a type-error count. That made a semantically valid body appear incomplete and blocked package publication.

Body certificates now compare the type-error counter before and after the function body. Warnings remain visible diagnostics but do not invalidate an otherwise complete typed body. The admission boundary remains fail-closed for actual type errors, missing structure products, and incomplete owner identities.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `check_vjblog_publish_worker_loop.sh` passed for both source and program lanes, including database effects and SIGTERM cancellation.
- `check_vjblog_ga.sh` passed, including real HTTP integration, worker loop, host effects, artifact startup, and security checks.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

No performance result is claimed.

## 2026-10-14: closed package admission and deferred-body ownership boundaries

The package path now has one semantic ownership contract. Admission forces complete body analysis before publication, rejects a foreign or interface-only owner, and rolls back all owner indexes when any module fails. Package-owned analyzers reject both single-body and batch deferred materialization, and package deferred-source preparation is rejected before it can mutate an admitted AST.

Deferred lowering has a separate positive gate. A source generation must publish a complete body certificate for every admitted function before lowering can consume its immutable lowering context. Lowering does not treat a non-null context or an interface pack as sufficient evidence. Direct source, linked package, and deferred lambda paths all fail closed when the authenticated owner, typed body, or checked CFG product is missing.

This removes the old semantic-package/body-owner split: package admission owns complete checked bodies; deferred lowering consumes only that published owner. The remaining deferred path is limited to the standalone source lane and authenticated linked publication, where it is an execution-product publication mechanism rather than a second semantic analysis.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

No performance result is claimed.

## 2026-10-14: CFG initializer entry is selected by semantic expression ID

Global semantic summaries now publish the initializer root expression and its stable expression-order ID. `CheckedExpressionCfg::lower_global_initializer` validates that certificate and uses the published root expression as its lowering entry instead of reading `ASTDecl::initializer` to select the root. The remaining source pointer is provenance required by the current CFG emitter; entry selection and admission are now summary-owned.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

No performance result is claimed.

## 2026-10-14: removed the retired AST discovery visitor

The former global initializer AST visitor and its function-and-global compatibility wrapper have been deleted from `CheckedBodyDiscovery`. The discovery component now exposes only summary consumption. Product collection already requires a certified global summary, so this deletion removes the unused fallback implementation instead of leaving a callable legacy path in the codebase.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

No performance result is claimed.

## 2026-10-14: discovery callbacks no longer depend on AST visitor status

After removing the source visitor, summary discovery now uses a local boolean callback contract. The execution collector and summary consumer no longer include or depend on `ASTVisitorResult`; the remaining discovery component is a semantic-summary consumer rather than an AST traversal adapter.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

No performance result is claimed.

## 2026-10-14: global CFG entry validates the complete expression product

Global initializer lowering now rejects a partial expression product. Before emitting CFG it verifies the semantic certificate, root expression ID, expression-order identity, structure cardinality, structure-key cardinality, and root structure identity. A malformed or partially published global summary cannot reach the emitter through a source fallback.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

No performance result is claimed.

## 2026-10-14: removed stale fact-scan profiling

The retired AST discovery visitor no longer produces fact counters or fact-scan timing. Those zero-valued compatibility metrics were removed from `CheckedBodyDiscovery` and execution-instance profiling. Current diagnostics report only summary scanning and authenticated call-fact retention, so profiles no longer imply that a deleted source scan still runs.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `check_vj_http_middleware_contract.sh` passed.
- `git diff --check` passed.

No performance result is claimed.

## 2026-10-14: type equality fast path preserves interface identity

The scalar fast path in `type_equal` now keeps interface types on the guarded structural path. Interface equality is name-based, so treating interfaces as flag-only scalar values could incorrectly equate two distinct interfaces. The fast path remains limited to kinds whose equality contract is fully represented by kind and flags; aliases, variables, structural types, and interfaces retain the recursive/name-aware implementation.

Validation:

- `scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast` passed.
- `scripts/maintenance/vj_build.sh test-component-product -Doptimize=ReleaseSafe` passed.
- `compiler_owned_module_contract_test.py` passed all six ownership and conversion cases.
- `check_vj_component_product_owner.py` passed.
- `git diff --check` passed.

The semantic profile collected before this correctness repair remains diagnostic only; it is not a controlled performance comparison.

## 2026-10-14: interface equality repair passed the complete VJ Blog gate

The interface-aware `type_equal` correction was rebuilt and exercised through the full VJ Blog product gate. The gate passed native build, package invalidation and cycle rejection, clean source/program runtime, checked artifact startup, schema lifecycle, publish-worker source/program paths, worker cancellation and shutdown, host effects, real HTTP API behavior, JWT security integration, and the Linux client substitute.

This confirms that the type-equality fast path repair preserves the unified product path. It does not change the performance conclusion: no new Node.js comparison is attributed to this change, and the confirmed startup bottleneck remains per-module body type checking during source package admission.

## 2026-10-14: typed package product design contract established

The audit found no second complete semantic-analysis call for an admitted source
module. The remaining cost is therefore intrinsic to the current source-cold
checker, which must produce types, conversions, call facts, statement
structure, and ownership certificates from the AST. A new design contract now
separates source-cold compilation from artifact-start and defines the durable,
immutable typed package product required to remove body checking from artifact
startup. The contract and migration gates are recorded in
`docs/design/vj-typed-package-product-2026-10-14.md`.

This is a design result, not an implementation or performance result.

## 2026-10-14: sealed typed products now expose deterministic package identity

`PackageTypedProduct::seal()` now computes a deterministic identity over the
sorted canonical module set, source bytes for source-owned modules, and
interface/dependency fingerprints for authenticated external modules. The
identity is exposed as fixed bytes and hexadecimal text for the future typed
product writer and invalidation reader. It is explicitly an input identity,
not an authentication token; artifact authentication remains owned by the
versioned semantic-pack envelope until typed-product serialization is added.

Validation:

- ReleaseFast build passed.
- ReleaseSafe component-product regression passed.
- `git diff --check` passed.

No performance result is claimed. The identity is groundwork for package
artifact invalidation, not a cache-only startup shortcut.

## 2026-10-14: checked package IDs now include the sealed typed product identity

C++ checked-package metadata now uses the sealed `PackageTypedProduct` identity
for package-owned source compilation. The previous entry-path-only identity
remains only for standalone callers without a package session. Application
package IDs therefore change when the reachable module set or module inputs
change, while dependency package IDs remain independently authenticated. This
connects package invalidation identity to the typed ownership boundary without
adding a cache-only execution path.

Validation:

- ReleaseFast build passed.
- ReleaseSafe component-product regression passed.
- Component product owner check passed.
- Full `vjblog GA gate` passed, including source/program paths, checked artifact
  startup, lifecycle, host effects, real HTTP API, JWT integration, and Linux
  client substitute.
- `git diff --check` passed.

No performance result is claimed; this is package identity correctness and
artifact-boundary groundwork.

The identity input encoding now includes explicit little-endian lengths for
paths, fingerprints, and source bytes, avoiding concatenation ambiguity while
remaining deterministic across platforms.

Validation: ReleaseFast build and `git diff --check` passed.

## 2026-10-14: typed identity is now the checked package owner identity

The C++ checked-program compiler now receives the sealed package typed product
from the source analyzer and uses its identity for application package metadata,
linked relocations, package sources, and deferred owner publication. A package
with the same entry path but a different reachable module set can no longer
reuse the previous entry-path-only checked package identity.

The existing semantic-pack envelope remains declaration-oriented and is not yet
claimed to contain complete typed body records. Its future versioned typed
product extension must authenticate against this same package owner identity.

Validation:

- ReleaseFast build passed.
- ReleaseSafe component-product regression passed.
- Component product owner check passed.
- Full VJ Blog GA gate passed after identity integration.
- `git diff --check` passed.

No performance result is claimed.
## 2026-10-14: source-cold admission root cause is serial validation, not call-fact indexing

Fresh ReleaseFast source-cold profiling of `vjblog/api.vj` shows nineteen
application modules admitted with complete bodies. The dependency admission
phase takes about 27 ms. A detailed validation profile attributes the dominant
share to the semantic Validation pass: `mediaMutationRoutes.vj` spends about
3.4 ms in type validation for 1,803 expressions and 558 statements, while
smaller route modules spend roughly 0.3–2.7 ms each. Setup, declaration
collection, and type-resolution are minor by comparison.

This changes the design target. Rebuilding call-fact indexes or adding another
lowering cache cannot remove the source-cold cost. The owning boundary is the
package semantic pipeline: independent modules are fully validated one at a
time and their typed facts are then consumed by lowering. A mature replacement
must preserve complete static checking while publishing a package-level typed
product, with dependency-layer scheduling or persistent authenticated typed
modules, so the same bodies are not revalidated merely to construct an
executable owner.

Evidence: `docs/plan/evidence/20261014-owner-indexed-call-facts-r1/` and the
`VJ_SOURCE_INTERFACE_PROFILE` / `VJ_SEMANTIC_PROFILE_DETAIL` acquisition for
the same source-cold workload. No performance improvement is claimed from the
discarded call-fact-index experiment.
## 2026-10-14: typed product is still an owner index, not a persisted body product

The current `PackageTypedProduct` records canonical module paths, semantic
owners, external-owner fingerprints, and a deterministic package identity. It
does not yet contain versioned typed body records, expression or statement
IDs, call targets, conversion chains, or serialized type identities. Its
identity implementation explicitly remains an input fingerprint rather than
an executable authentication token. Therefore it cannot currently eliminate
source-cold validation or serve as a safe deferred-lowering owner across
processes.

This is the concrete missing contract behind the remaining admission cost. The
replacement must add a versioned body-product writer and reader, authenticate
the complete package owner before runtime publication, and make lowering
consume those IDs without reopening source AST semantics. Until that exists,
the source-cold validation cost remains expected and no cache-based result may
be called a performance improvement.
## 2026-10-14: package seal now rejects incomplete typed body summaries

The package identity was already connected to artifact metadata: source
publication derives the checked package ID from the sealed
`PackageTypedProduct`, and artifact publication carries that ID through linked
metadata. The missing invariant was body completeness at the package seal.

`PackageTypedProduct::seal()` now validates every source module's semantic
owner and rejects incomplete body summaries, including missing execution
structure certificates or mismatched expression and statement indexes. This
keeps an incomplete semantic owner from becoming a deferred-lowering owner.
The check is at the package owner boundary and does not add a second semantic
pass.

Validation: ReleaseFast compiler build passed; all six compiler-owned-module
contract cases passed; a fresh source-cold VJ Blog run reached
`listener.ready`. Evidence is in
`docs/plan/evidence/20261014-body-summary-owner-r1/`. No performance gain is
claimed; this change strengthens the correctness prerequisite for the typed
product migration.
## 2026-10-14: owner certificate survives artifact publication

After the package-seal validation change, a freshly built ordinary checked
artifact was published and executed through `vj run <program.vjp>`. The
artifact reader restored package owners and reached `listener.ready` without
semantic package-admission phases. The trace recorded about 7.7 ms for artifact
load and 15.9 ms to listener readiness. The source-cold path remains separate
and still records roughly 27 ms of dependency validation.

This confirms the new body-owner invariant does not break the existing artifact
contract. It is not a Node.js parity claim; no equivalent Node acquisition was
run in this validation.
## 2026-10-14: ordinary `vj run app.vj` now exercises the adjacent artifact lane

The previous ordinary-run trace used a stale adjacent artifact manifest, so
the launcher correctly invalidated it and fell back to source admission. After
rebuilding the adjacent `vjblog/api.vjp` and manifest through the normal
product command, ordinary `vj run vjblog/api.vj` validated the manifest,
loaded the artifact, skipped package semantic admission, and reached
`listener.ready` in 24.5 ms. Artifact decode included the package-owner
section and execution certificates.

This confirms invalidation is functioning rather than hiding stale output. The
source-cold and adjacent-artifact lanes must remain separate in all future
measurements; this is a correctness/path result, not a Node.js parity claim.

## 2026-10-14: package admission closes the body-owner boundary

Package admission now rejects deferred-body policy before it can create a
declaration-only owner. It admits source dependencies with one package loader,
requires the analyzer, type context, symbol table, checked programs, and
package session to match that owner, and rolls back all admission indexes on
failure. The package seal also walks the checked declaration graph and requires
one certified body summary for every executable function, while rejecting
summary entries that do not belong to that graph. This closes the three-way
boundary between dependency admission, deferred lowering, and the
body-complete semantic package owner.

Validation: the guarded ReleaseFast compiler build passed,
`compiler_owned_module_contract_test.py` passed all six cases, and
`git diff --check` passed. No performance improvement is claimed; this is a
correctness gate required before further startup measurements.
