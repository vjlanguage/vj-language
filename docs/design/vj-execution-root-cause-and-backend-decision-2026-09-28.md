# VJ Execution Root Cause and Backend Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-29
Status (updated 2026-09-29): A fresh 10-pair replay of the exact Rust B block-loop binary on the fixed 16-route workload measured 2.033x Node CPU per validated response (95% CI 1.994–2.060), with 10/10 pairs and response/execution-identity checks passing. Two earlier 16-route windows measured 2.014x and 2.027x. The intervals and point estimates put the score near, but still above, the 2x target; stable attainment is not established. A previously cited 1.920x control used only three routes, as did the static-route-index control and treatments; those runs cannot establish drift against or update the 16-route score. The route-index treatment was removed after its same-window three-route deltas were small and uncertain. A profile of the block-loop binary places `run_frame_until_suspend` at 4.88% of sampled process CPU as a self leaf and 17.31% inclusively; host services account for 20.75% and SQLite workers together 22.30% of process samples. These overlapping sampled shares do not identify a single root cause. Allocation/free leaves and `RuntimeValue` clone/drop remain visible. The native-baseline application gate has a reproduced blocker: `std.httpRouter.composeMiddleware` calls `middlewarei (unavailable retained target: `composed`)`, an indexed dynamic closure call. The current native-call map only recognizes direct declaration loads, so the feature rejects the ordinary VJBlog application before startup. Exact exclusive costs of interpreter, host, and value-management subcomponents remain open.
Scope: Explain the current Rust replacement's startup and request costs, separate measured causes from hypotheses, and set the next backend experiment.

## Finding

The user observed only a small throughput difference between Rust-hosted and
C++-hosted engines. That points away from host implementation language as the
dominant lever: rewriting the same execution model in Rust or C++ leaves the
core request work intact. The retained current-workload evidence is not a
matched C++/Rust A/B, so it does not assign a numeric language effect; it does
show where the current Rust product spends time. The latest qualified 16-route
Rust B result is 2.033x Node CPU per validated response (95% CI 1.994–2.060);
older 2.2x-plus checkpoints describe different binaries and are historical.

The leading architectural mismatch is that VJ checks and lowers the entire
reachable application to typed control-flow IR, then executes hot request
handlers in a general-purpose interpreter. Each operation still enters the
interpreter dispatch loop and manipulates dynamically represented
`RuntimeValue`s. Calls also construct activations, and asynchronous host calls
cross the interpreter task scheduler and host-service event bridge. These are
real costs. Historical 10-pair concurrency sweeps found total process CPU
plateauing near concurrency four, with CPU per response above 2.2x for the
specific binary and workload tested then. The latest matched 16-route result
is closer to 2x, so the old sweep is not a current ratio estimate. Current
profiles still show interpreter dispatch and dynamic-value lifetime work, with
host marshalling and SQLite also visible; overlapping samples cannot assign
the exact excess CPU to each component. The ordinary native-baseline run still
fails before startup at indexed invocation of an array-held captured async
closure, so A has not yet provided a causal test of interpreter removal on the
representative request path.

## Evidence and limits

### Native-baseline application blocker

The current Rust A build was rebuilt from this worktree with
`solution-native-baseline` and invoked through the ordinary product command:
`vj run vjblog/api.vj`. Compilation stops before module initialization at
`engine/stdlib/std/httpRouter.vj:165`, where `composeMiddleware` evaluates
`middlewarei (unavailable retained target: `composed`)`. The checked CFG represents this callee as an
`Index` result, not as a `LoadResolved(ModuleBinding::Declaration(...))` value.
`reachable_functions` only follows statically declared direct calls and rejects
this correctly rather than silently routing the operation through the
interpreter. This is a real semantic-coverage boundary in A, not a benchmark
result. The prior attribution of this rejection to `routes.vj` was incorrect;
the module ID in the CLI error is not a source-file index. The compiler error
now distinguishes indexed, closure, local, merged, and other computed call
targets to make this boundary diagnosable.

Supporting this path requires the native value/runtime boundary to represent
managed callable values and invoke them under the same execution owner, with
captures, task creation, result checking, cancellation, and GC roots preserved.
Simply treating an indexed closure as a direct declaration is not valid: the
selected middleware is determined by runtime array contents. Until this shared
callable boundary is implemented and semantic parity is established, Rust A
cannot run the representative app and must remain unmeasured.

The existing interpreter already executes ordinary checked VJ function calls
by replacing the active CFG frame and keeping the caller in
`ExecutionState::active_callers`; it does not recursively enter a new Rust
interpreter loop for every direct VJ call. The uncovered path is runtime
callable dispatch across native code and retained closures. CPython's 3.11
interpreter made a related transition for Python-to-Python calls: instead of
recursively re-entering the C evaluator, it pushes an interpreter frame and
continues dispatch, then pops that frame on return
([CPython interpreter design](https://github.com/python/cpython/blob/main/InternalDocs/interpreter.md)).
For VJ, the transferable mechanism is one owner-controlled call stack that
can represent both interpreted and native activations. A helper that calls
back into `Interpreter::invoke_closure_value` while a native adapter holds
mutable borrows of its state is not that design; it risks aliasing the same
owner and leaves call-stack, async, and root ownership split across engines.
The next backend change therefore needs an explicit callable activation in the
shared call driver, plus runtime-owned roots for its callee, arguments, and
result. Native code may call this operation only through a fixed ABI, and the
owner must resume the caller after the activation returns. The existing
async-only `Suspend`/`ResumeValue` protocol does not yet provide this
synchronous call/return transition.

The preceding qualified 16-path VJBlog source-lane run used the then-current
Rust B Release binary, 20 interleaved pairs, 10,000
requests per process, concurrency four, a populated SQLite fixture, keep-alive,
and per-response validation. All 20 pairs passed route status, body, header,
and execution-path checks. Median throughput was 8,557 req/s for VJ and
15,258 req/s for Node (ratio 0.558, 95% CI 0.556-0.563). Median CPU per
validated response was 0.184 ms and 0.0745 ms respectively (preceding ratio 2.473, 95% CI
2.460-2.486). Median first-health readiness was 24.124 ms and 60.497 ms
(ratio 0.396, 95% CI 0.389-0.404); all-path readiness was 29.940 ms versus
67.282 ms (ratio 0.442, 95% CI 0.436-0.453). This current aggregate is worse
than the 2x CPU gate, while startup is faster on this slice. It is still a
route slice, not full-app parity. Peak memory, steady-state memory, first
non-health result, and ordinary warm-artifact startup are Unknown. See the
current paired replay (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/solution-rust-b-specialized-interpreter-current-raw.json`).

The 2026-09-29 task-owner replay rebuilt the current B source into a distinct
Release binary (`f6107b5a376ecaf1f32e06caac3409d9ed9ead8d65c61b7285ea0740cbc73f2e`)
and repeated the same 16-route, 20-pair contract. Every pair passed response
and execution-path checks. VJ/Node medians were 20.319/60.313 ms first-health
readiness, 25.969/66.735 ms all-path readiness, 10,232/15,811 req/s throughput,
0.570/0.410 ms p95, 0.160/0.072 ms CPU per validated response, and 28.15/91.27
MiB end RSS. The paired CPU ratio is 2.229x (95% CI 2.210–2.248). This confirms
that task-owner bookkeeping did not measurably reduce total request CPU; it is
a separate replay rather than a causal A/B experiment. Raw data:
task-owner current B replay (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/solution-rust-b-task-owner-current-raw.json`),
SHA-256 `07eaaec00c172882cae2188006c59c6dac9e314825d9bc1b58cd380ee552f293`.

The subsequent 20-pair replay rebuilt B after introducing a zero-box,
compile-time `ExecutionSession` boundary. All 20 pairs again passed response
and execution-identity validation. CPU was 0.161/0.072 ms per valid response,
2.219x (95% CI 2.192–2.243), overlapping the prior interval; no causal
improvement is established. Throughput was 10,226/15,685 req/s (0.651x), p95
was 0.570/0.416 ms (1.362x), first-health readiness was 20.407/60.238 ms
(0.346x), and end RSS was 27.86/91.32 MiB (0.305x). The result remains a
route-slice comparison with incomplete full-application parity. Its Release
binary SHA-256 is
`9e64f538d5d694f4573fafd09ad3335b285bc00dc2914a41e56bd5cc4d60e131`; the raw
record is
session-boundary B replay (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/solution-rust-b-session-boundary-2026-09-29-raw.json`),
SHA-256 `63c43c52a2a7791c91f50304dfc27ce1e2b60908454b053f69be33d7d323574c`.

### B synchronous-frame reuse experiment (2026-09-29)

The sampled allocator and value-copy frames justified testing a bounded pool
for empty synchronous call frames. Reuse is owned by the interpreter execution
state, selects a frame with sufficient retained local/value-slot capacity,
clears all `RuntimeValue`s before retention, and caps both retained frame count
and slot capacity. The Release semantic gate passed (196 library, one binary,
and 60 CLI tests); formatting and `git diff --check` passed.

The ordinary 16-route source-lane benchmark ran 20 qualified, alternating
VJ/Node pairs for each binary, with the same populated fixture, 10,000 requests
per process, concurrency four, 10,000 bootstrap samples, and seed 20260929.
The retained pre-change binary measured 0.1595 ms median CPU per validated
response for VJ and 0.072 ms for Node (2.207x, 95% CI 2.181–2.234). The
frame-pool binary measured 0.156 and 0.072 ms (2.161x, 95% CI 2.137–2.181).
VJ throughput shifted from 10,330 to 10,704 requests/s, p95 from 0.565 to
0.547 ms, while first-health readiness shifted from 20.390 to 25.396 ms; the
readiness intervals overlap broadly. Both binaries passed all 20 route pairs
and build-identity checks. The treatment's Release binary SHA-256 is
`fce7257d700639b572ac572dd2ae809975f629b6376518c1553aacc4da784891`; the
control binary is the retained `9e64f538d5d694f4573fafd09ad3335b285bc00dc2914a41e56bd5cc4d60e131`.
Raw treatment and control data are
here (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/solution-rust-b-frame-pool-2026-09-29-raw.json`)
and
here (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/solution-rust-b-frame-pool-control-2026-09-29-raw.json`).

This supports frame allocation as a small reducible cost, not the cause of the
roughly 2.2x CPU ratio: the ratio remains above the 2x gate, and the profile's
largest identified path is still the general CFG interpreter dispatcher.
The two benchmark sweeps were run separately against Node, so the small delta
is directional rather than a fully interleaved treatment/control estimate.
The next request-side experiment should target dispatch and call-boundary cost
and retain the same response and execution-identity gates. HTTP, host, database,
and value-management costs remain separate candidates until measured; none is
assumed to be the sole cause.

### Post-reuse request profile (2026-09-29)

A 15-second `xctrace` Time Profiler capture overlapped one ordinary cold-source
16-route sweep with 100,000 validated responses at concurrency four. The
selected request-serving process accumulated 14,330 sampled CPU-ms, including
8,655 ms on its main thread. `run_frame_until_suspend` appeared in 2,546 ms of
main-thread stacks (29.4% inclusive) and was the leaf in 702 ms (8.1%). Main
thread allocator and release leaves included tiny allocation at 320 ms (3.7%),
free at 280 ms (3.2%), `RuntimeValue` drop glue at 165 ms (1.9%), SipHash at
150 ms (1.7%), and `RuntimeValue::clone` at 131 ms (1.5%). The host-services
thread accounted for 3,108 sampled CPU-ms (21.7% of process samples), and
three SQLite worker threads each accounted for about 645–650 ms. These figures
show a large generic interpreter path plus active host/database work; they do
not assign mutually exclusive semantic costs. 62.2% of main-thread leaf samples
were unknown or deduplicated, and profiling perturbs execution.

The exact profiler export is compressed at
the raw XML (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/solution-rust-b-frame-pool-time-profile-2026-09-29.xml.gz`),
SHA-256 `1188964e625a6ca1016e20869fbb4008767777aa475d25f2f09edae8aa856a7f`.
The benchmark run record is
here (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/solution-rust-b-frame-pool-profile-run-2026-09-29-raw.json`),
and the filtered summary is
here (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/solution-rust-b-frame-pool-time-profile-summary-2026-09-29.json`).
The summary is generated from the archived XML with
`scripts/benchmarks/analyze_xctrace_profile.py`; use `gzip -dc` to restore the
XML before running the analyzer with `--pid 15763`. This confirms dispatcher
work is a visible path after frame pooling, while preserving host and SQLite
execution as independently measurable costs. The later matched 16-route
replay measured 2.033x CPU per response, consistent with the prior 16-route
windows; the earlier apparent spread came from comparing a three-route run.

### B block-local dispatch profile (2026-09-29)

The follow-up profile was captured on the block-local dispatch binary during a
single ordinary source-cold 100,000-response run on the same 16-route fixture
at concurrency four. The serving PID accumulated 15,826 weighted CPU-ms. The
`run_frame_until_suspend` self leaf fell to 772 ms (4.88% of process samples),
while its inclusive weight was 2,739 ms (17.31%). The main thread contributed
9,013 ms (56.95%), host services 3,284 ms (20.75%), and five SQLite workers
3,529 ms combined (22.30%). `RuntimeValue` drop and clone were 1.07% and 1.00%
self leaves; allocator and free leaves were 4.16% and 3.00%.

On a process-wide denominator, the earlier frame-pool profile's interpreter
method was about 4.9% self and 17.8% inclusive; the new block-loop profile is
4.88% self and 17.31% inclusive. The apparent 8.1% to 4.88% self-share change
comes from comparing the old main-thread denominator with the new process-wide
denominator. These profiles do not establish a meaningful causal reduction in
sampled interpreter CPU, even though the paired benchmark moved directionally.
The captures are separate diagnostic windows with different traffic and symbol
uncertainty, so neither is an exclusive cost estimate. The new profile also
shows meaningful costs across task/closure dispatch, host service, and database
workers. It does not support assigning the residual 2x miss to any one of
those layers. The block-loop profile summary, archived XML, and raw
100,000-request run are recorded in the
[stage evidence](../plan/vj-execution-solution-benchmark-stages-2026-09-28.md#variant-b-block-local-dispatch-profile-2026-09-29).

### Request routing algorithm investigation (2026-09-29)

The ordinary VJ HTTP router at `engine/stdlib/std/httpRouter.vj` compiles each
route by splitting its path pattern into segments, but `dispatch` still scans
the complete route array for every request. For each route with a matching
method and segment count, `routeMatches` checks segments and invokes the VJ
`startsWith` intrinsic to identify parameter segments. The scan is therefore
linear in registered routes, with additional work proportional to path depth.
This is a source-confirmed algorithmic property, not yet a confirmed dominant
share of the 2x CPU miss.

A diagnostic build measured 2,428 CFG instructions, 164 CFG calls, 34.7 host
calls, 3.67 task advances, and 0.33 task suspensions per validated response in
one 100,000-request VJBlog slice run. The `startsWith` intrinsic ran about 17.3
million times over those responses. That total includes all product code and
does not identify which call sites contributed each operation; source and
counts make routing a concrete candidate, not an exclusive attribution.

Mature implementations clarify the tradeoffs. Express 4.21.2 still advances
through a router layer stack in order, but constructs each layer's regular
expression once at registration and applies fast flags to catch-all and root
middleware paths ([router loop](https://github.com/expressjs/express/blob/4.21.2/lib/router/index.js),
[layer matching](https://github.com/expressjs/express/blob/4.21.2/lib/router/layer.js)).
Go's standard library instead branches first by host, then method, then
consecutive path segments; it tries literal branches before wildcard branches
and backtracks when a more-specific literal path later fails
([routing tree](https://go.dev/src/net/http/routing_tree.go)). Rust `matchit`
stores hierarchical paths in a radix trie, shares prefixes, and specifies
static-versus-parameter precedence ([design](https://github.com/ibraheemdev/matchit#how-does-it-work)).
The transferable mechanisms are registration-time pattern classification,
method/static-path indexing, and path-directed search. Express demonstrates
that Node's framework is not itself evidence of an asymptotically better
router; its V8 execution and the rest of its runtime remain separate factors.

The first VJ experiment built an immutable sorted method/path index for static
routes and a compact ordered list containing only parameterized routes. Binary
search looked up exact routes; compilation also preclassified each segment's
parameter marker. An exact static match remained more specific than a parameter
match, and dynamic candidates retained insertion-order ties and static-segment
specificity. It preserved the existing HTTP integration test for static over
dynamic route precedence.

The experiment did not establish a material performance benefit on its
three-route sample and has been removed. Two 10-pair treatments measured
0.129 ms (1.870x Node, 95% CI
1.857–1.884) and 0.132 ms (1.913x, 1.884–1.929) CPU per response. The
same-window block-loop control measured 0.133 ms (1.920x, 1.884–1.957).
Their ratio intervals overlap or touch, and the repeated treatment improved
the VJ CPU median by only 0.001 ms. Throughput ratios were 0.986x and 0.967x
for treatment versus 0.959x for control, also with overlapping intervals.
Readiness changed by less than one millisecond. These three-route results are
not directly comparable to the separate 16-route replay of the same binary,
which measured 2.033x (1.994–2.060), consistent with the two prior 16-route
baseline windows. Route count and route mix are part of the benchmark identity. The
route index is not accepted as a fix for the CPU gap. Its raw records and interpretation are in the
[stage report](../plan/vj-execution-solution-benchmark-stages-2026-09-28.md#variant-b-static-route-index-experiment-2026-09-29).

The implementation was deleted after the test because retaining an extra
route table would add startup work and complexity without reproducible material
request-side benefit. The source-confirmed O(R) router remains a design weakness
for large route tables, but this 16-route application workload does not show
that it is the dominant 2x cause. A full segment decision tree should only be
revisited if larger representative route tables or better attribution shows
that path-directed matching is important.

The required acceptance includes static-over-parameter precedence, overlapping
dynamic routes, duplicate exact routes, missing routes, methods, trailing and
repeated slashes, percent-decoded parameters, and the complete 16-route product
contract. Current three-route data do not show whether the index matters for
the full 16-route workload. Cold source startup must also be remeasured
because the index is built on the ordinary server startup path.

The original **2.34x** concern came from the single `/api/categories` route,
not the 16-route aggregate. The prior 10-pair category run used the exact Rust B binary
from the latest 16-route measurement (SHA-256
`7f6d450afa718ac05a9b2632ff6071ddeed294b4d2b98dc19b7b134101cc8887`). At
10,000 requests per process, concurrency four, and the populated fixture, all
10 pairs passed response and execution-path validation. CPU per validated
response was 0.142 ms for VJ versus 0.060 ms for Node: 2.367x (95% CI
2.347-2.407). Throughput was 10,161 versus 18,997 requests/s (ratio 0.535,
95% CI 0.530-0.541); p95 was 0.417 versus 0.344 ms (ratio 1.206, 95% CI
1.181-1.231). The category route makes one SQLite query, but its result cannot
separate application execution, host dispatch, value conversion, and database
work. Raw data:
paired category replay (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/solution-rust-b-current-categories-paired-raw.json`),
SHA-256 `371bc27e24982b1c2c7aea7107710d1d1f95e2d5b48aafa1bdcb6bfb04b37c14`.

A fresh eight-second macOS `sample` capture was attached to the same binary
during 250,000 validated category responses at concurrency four. In the 3,422
main-thread samples, `run_frame_until_suspend` appears on 1,965 stacks (57.4%)
within the repeated interpreter/task-dispatch path. It is the top-of-stack
frame in 1,246 samples (36.4%). The process-wide top-of-stack totals also
include 336 tiny-allocation, 231 `RuntimeValue::clone`, 215 free-path, and 174
`RuntimeValue` drop-glue samples; these are stack samples, not exclusive CPU
shares or per-request operation counts. All response bodies and headers
validated. This diagnostic process measured 0.143 ms CPU per response and
8,698 req/s; neither is a paired score. Raw profile-run JSON and compressed
sample are retained with the paired category replay.

The release sample before direct call-frame argument forwarding repeatedly
contained `run_frame_until_suspend`; top-of-stack observations included
`RuntimeValue::clone`, drop glue, `Vec<RuntimeValue>` construction in direct
call dispatch, and frame construction. The forwarding change removes the
intermediate vector on eligible synchronous VJ calls. The follow-up profile no
longer shows that direct-call vector construction, but the interpreter loop,
clone, and drop frames remain. Profile counts are stack samples, not exclusive
CPU percentages or operations per request. A historical qualified paired
result after that change was still 2.444x. The change therefore removed one
measured cost but did not remove the architectural mismatch or prove a causal
end-to-end gain.

Ten instrumented startup diagnostics recorded the same 34 modules, 219,537
source bytes, 186 imports, 394 functions, and 15,160 CFG instructions. Median
driver-internal times were 0.276 ms for package resolution, 5.319 ms for
module-graph loading and parsing, 4.118 ms for semantic checking, and 4.779 ms
for CFG lowering; the runtime-entry marker occurred at a median 14.556 ms.
External first-health readiness in these diagnostic runs was 24.787 ms median
(23.206-50.156 ms range). Subtracting each run's driver elapsed marker from its
external readiness leaves 10.118 ms median spanning **both** pre-driver
process/CLI work and post-marker application/runtime/listener work; this
residual is not a phase attribution. One earlier instrumented diagnostic
reached 901.960 ms, but the following ten-round replay did not reproduce that
tail. Neither trace set is acceptance timing; the qualified uninstrumented
20-pair result remains separate. Exact diagnostic JSON is retained in the
route evidence folder (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/startup-stage-diagnostic-10rounds.json`).

The source driver has now been changed so CFG/module counters and JSON detail
strings are computed only when `VJ_STARTUP_TRACE_FILE` opens successfully.
Previously, the counters were traversed even with tracing disabled, which
added avoidable work to the ordinary path and could contaminate startup
results. The current uninstrumented paired run after this correction is
recorded separately in the progress table.

The earlier 10-pair concurrency-scaling sweep used the same 16-path
response-contract-v2 workload, ordinary cold-source lane, and validated
responses at concurrency 1, 4, 16, and 64. VJ median throughput rose from
4,894 req/s at concurrency 1 to 8,959 at 4, then remained 9,164 and 9,137 at
16 and 64. Node rose from 10,951 to 15,855 req/s at 4 and remained near 15,900
thereafter. VJ median process CPU utilization rises from 83.8% at concurrency
1 to 157-169% at 4-64; CPU per response remains 2.260x, 2.458x, 2.465x, and
2.563x Node respectively. This pattern rules out queueing as the only cause:
more concurrency initially hides wait and increases throughput, then VJ stops
scaling at roughly 9,000 req/s while retaining a large CPU cost per response.
At 64 concurrency p95 grows to 2.655x Node. Exact medians, ranges, IQRs, and
confidence intervals are in the
[concurrency evidence](../plan/evidence/vjblog-public-routes-2026-09-28/README.md#concurrency-scaling-and-cpu-saturation-2026-09-28).

The source confirms a single `Interpreter` owns all VJ globals, tasks, values,
and frames. Hyper/Tokio accepts requests on host-service tasks, sends each VJ
callback through a bounded host-event queue, then waits for the owner to run
the callback and return an owned response. A separate current-thread host
runtime dispatches host-service commands; SQLx SQLite connections have their
own workers. A sampled 120,000-response run shows the main thread repeatedly
inside CFG execution/task advancement while the host-service and SQLite worker
threads spend most captured samples parked. The profile is diagnostic and its
inclusive stack counts are not exclusive CPU shares. The scaling sweep
therefore confirms CPU saturation, and the profile/source triangulation points
to VJ owner-thread execution as the primary place to test a different backend.

Startup is a separate conclusion. On this 16-path slice, VJ cold-source
first-health medians stay near 20.2-20.4 ms at every concurrency, versus
60.2-61.9 ms for Node. The ten-round phase diagnostic measures about 14.2 ms
of package resolution, source graph loading/parsing, semantic checking, and
CFG lowering in total; it places runtime entry at 14.556 ms median. The
remaining interval to first health is still not split between executable/CLI
setup, application initialization, database/schema checks, route creation,
and listener bind. This workload does not show a cold-start deficit, but the
whole-app and warm-artifact gates remain Unknown. Startup phase instrumentation
must follow the actual `vjblog/api.vj` entry path; older VJBlog app-bootstrap
markers are not imported by that server and cannot attribute its startup.

### Readiness attempt follow-up

The actual `api.vj` path now has gated stage markers for configuration,
directory checks, login key initialization, database open, schema validation,
route construction, and HTTP submission; the Rust HTTP owner marks listener
bind. A ten-pair instrumented replay also retained every external readiness
probe. Its VJ first-health median was 23.882 ms (22.669–38.740), and the final
health exchange took 0.624–1.603 ms. All ten pairs passed response and path
validation. The ~0.9 s tail did not recur. The observed retries are
connection-refused probes before bind while source startup is still running.
The successful `/health` exchange took 0.624–1.603 ms in that diagnostic;
current source inspection shows that handler performs two database queries,
so this short trace cannot apportion health-handler CPU between VJ execution,
SQLite, and filesystem checks.

The API's stage clock begins when `main` first calls `std.clock`, while the
benchmark clock begins at process spawn. The two clocks are not aligned, so
their values must not be subtracted to invent a stage residual. The diagnostic
is retained at
startup-readiness-attempt-history-diagnostic-raw.json (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/startup-readiness-attempt-history-diagnostic-raw.json`)
and excludes performance acceptance because tracing was enabled and only ten
requests were served per process. Source-cold readiness is not a current
performance deficit on this slice. Warm-artifact startup, full-app parity, and
first business response still require separate measurements.

Consequently:

- **Confirmed:** request execution uses the CFG interpreter; its dispatch loop,
  runtime-value management, and call-frame construction appear on sampled hot
  paths.
- **Confirmed:** eliminating one direct-call temporary vector does not bring
  CPU per response within the 2x gate.
- **Leading root cause:** typed static information is not yet converted into a
  low-overhead execution form for hot code; the single-owner CFG interpreter
  pays per-operation dispatch and generic value costs and caps request scaling.
- **Measured system-level cause:** process CPU utilization and throughput
  plateau by concurrency four, while CPU per response remains 2.260-2.563x
  Node. The concurrency sweep rules out queue waiting as the only cause.
- **Startup status:** measured source-cold readiness is faster than Node for
  this route slice. Stage markers now cover the actual API startup path, but
  the process-spawn and API clocks are not aligned for full phase attribution;
  other application/startup lanes and warm-artifact startup remain unknown.
- **Separate earlier process profile:** an 8.784-second Time Profiler capture during
  a validated 250,000-response run attributes 63.0% of sampled process CPU to
  the main interpreter owner, 20.2% to host services, and 16.8% to five
  SQLite workers. Among the 3,712 main-thread samples with backtraces,
  allocator frames account for 28.0%, interpreter dispatch for 19.6%, and
  `RuntimeValue` clone/drop for 10.0%. This supersedes the older 120,000-run
  profile's mostly parked host/SQLite observation. These are sampled leaf
  counts, not exclusive whole-process costs; 4,523 main-thread samples had no
  captured backtrace. The `ExecutionFrame`, Arc-backed value, argument-vector,
  string conversion, and JSON call chains appear under allocator samples.
- **Route sensitivity:** a 10-pair `/health` comparison measured 3.44x Node
  CPU per validated response; the preceding matched `/api/categories` run measured
  2.367x using the same B binary as the 16-route score. `/health` does two SQLite queries and filesystem checks, while
  categories makes one query. The gap on the lower-work route shows that
  health-specific checks are not the whole explanation, and the category
  result shows the database path does not erase the interpreter/host excess.
  Different response logic prevents treating their difference as a causal
  database-cost estimate. Both route diagnostics are linked in the evidence
  README below.
- **Previous direct profile:** on the exact binary used by the preceding paired
  measurements, `run_frame_until_suspend` appeared in 57.4% of main-thread
  stacks during the category workload. The repeated call path included
  `call_value`, `invoke`, and `advance_task`. This confirmed interpreter/task
  dispatch was the largest identified request-path target after dense slots
  and owned call arguments. Clone/drop and allocator activity were
  visible without an exclusive-cost attribution.
- **Mature-runtime comparison:** the paired Node sample enters HTTP callbacks
  through libuv and `llhttp`, then invokes application handlers through V8.
  V8 is not a per-CFG-operation VJ-style interpreter on this hot path. This
  supports the architectural diagnosis: Rust versus C++ does not remove the
  cost of VJ's execution model. The profile is diagnostic; only unprofiled
  preceding paired runs established the 2.367 single-route and 2.473 aggregate ratios.
- **Next causal split:** hold the route and benchmark contract fixed, then
  instrument dispatch count, VJ function/continuation transitions, host calls,
  dynamic-value copies/allocations, and SQL rows/worker time. The backend
  experiment should remove per-operation interpreter dispatch for hot typed
  CFG while preserving full static checking and async semantics, then repeat
  the paired 10-round benchmark. Do not optimize SQLite first: current sampled
  CPU attribution and the one-query route do not support it as the dominant
  cause.
- **Still open:** split host-service CPU into HTTP event scheduling, response
  conversion/serialization, and host-call work; split SQLite CPU into query,
  row materialization, and worker/pool overhead. Initial route diagnostics now
  show different costs for `/health` and `/api/categories`, but these perform
  different application work and cannot be subtracted to estimate database
  cost. Measure per-request scheduler transitions, host calls, queries, and
  rows on matched route workloads. The attached Instruments recording is
  suitable for interactive stack inspection, but does not establish exclusive
  component costs.
- **Not supported by this workload:** the claim that VJ source startup is
  slower than Node. The qualified route-slice median is faster, although one
  severe outlier and incomplete full-app parity prevent a general claim.

The first fresh-root route attempt failed before the API started because the
benchmark's schema-provisioning step compiles the migration entry through the
Rust replacement CLI. That legacy migration dependency graph imports 21
standard-library exports the Rust replacement does not currently provide,
including synchronous database and older JSON helpers. Reusing a verified
schema-version-1 database allowed the current API source to start through the
ordinary Rust `vj run` path; ten-pair health and category-route diagnostics
then passed full response and execution-path validation. Thus the migration
compatibility gap is real but separate from API startup and request execution.
Preserve and repair it in its owning migration/stdlib contract; do not use that
failed control-plane attempt as evidence about API performance. The qualified
16-route results remain the acceptance record, and full-app equivalence remains
Unknown.

## Mature mechanisms and tradeoffs

V8 keeps a compact bytecode interpreter for fast initial execution, then uses
Sparkplug to compile baseline machine code without a heavy optimizing pass.
Maglev adds a later SSA-based optimizing tier when feedback warrants its code
generation and metadata costs. The transferable idea is to remove repeated
interpreter dispatch with a low-latency native baseline; V8's full tier stack is
not justified for VJ before one baseline has been measured. Sources:
[Ignition and TurboFan](https://v8.dev/blog/ignition-interpreter),
[Sparkplug](https://v8.dev/blog/sparkplug), and
[Maglev](https://v8.dev/blog/maglev).

Go lowers typed compiler IR through SSA to machine code ahead of execution,
showing the value of preserving type and control-flow facts into code
generation. LLVM IR specifies the machine-independent operations and
control-flow semantics that backends consume. Cranelift offers a Rust-native
JIT and object-code backend, so it is a plausible way to test native baseline
code generation without first writing a target-specific assembler. Each
choice still carries compile latency, code memory, ABI/safepoint, async-frame,
platform, and maintenance costs. Sources: [Go compiler pipeline](https://go.dev/src/cmd/compile/README),
[LLVM Language Reference](https://llvm.org/docs/LangRef.html), and
[Cranelift](https://cranelift.dev/).

## Remaining attribution and solution review

The dominant request-path cause is now identified: ordinary VJ requests
repeatedly execute typed CFG through the interpreter and task-dispatch loop.
The remaining work is to size subsidiary host, SQLite, value, and allocation
costs and to evaluate replacement designs. The category-route sample localizes
the main execution path but is not an exclusive CPU breakdown. Follow-up
measurements must preserve the ordinary workload and separate diagnostic
instrumentation from acceptance timing.

Startup attribution remains separate: align process-spawn and API stage clocks,
then repeat on ordinary warm-artifact startup and additional representative
applications. For request cost, split host-service CPU into HTTP event
scheduling, response conversion/serialization, and host-call work; split
SQLite CPU into query, row materialization, and worker/pool overhead. Count
VJ-to-host calls, suspensions, task wakeups, allocations, and DB operations;
do not add async wait duration to CPU time.

## Backend comparison

Direct request-path sampling has already confirmed the interpreter/task loop as
the leading architectural cause; subsidiary costs are not yet exclusive
attributions. Compare compiling the existing checked CFG directly to
baseline machine code, initially evaluating Cranelift behind the execution
backend boundary. It will preserve eager whole-graph checking and existing VJ
semantics. It will not add a permanent second execution pipeline or depend on
a benchmark-only flag: an experimental product build must launch via its
ordinary `vj run app.vj` command. The current interpreter remains the active
owner only until native execution passes correctness and measured workload
gates; after that, the replaced production owner is removed.

The prototype must establish these contracts before implementation:

1. The checked CFG remains the only semantic input. Backend code performs no
   name resolution, type inference, or source-text dispatch.
2. Function and closure entries, direct and indirect calls, module
   initialization, host calls, and async suspend/resume have explicit ABI and
   ownership rules. Live managed values remain rooted across allocation,
   calls, and suspension.
3. Source locations and VJ error behavior survive lowering. Host failures,
   task failures, cancellation, and shutdown preserve their current observable
   contracts.
4. Native code ownership and reclamation are explicit. Compile failures cannot
   publish partial code or execute application side effects.
5. Eager versus first-call compilation is compared on the same application
   path. If first-call compilation is selected, it is the normal product
   behavior for every application, not a benchmark-specific prepared mode.

The experiment is accepted only if it passes the engine and CLI
semantic suite, the full VJBlog differential response suite, and separate
counterbalanced cold-source and ordinary warm-artifact benchmarks. Report
compile time, first valid result, sustained throughput, p95, CPU per validated
response, code size, peak RSS, and steady RSS. No interpreter speed credit is
claimed merely because the backend emits native code. If code generation
reduces dispatch samples but the qualified CPU ratio does not improve, continue
to host-service and request-stage attribution before selecting another
architecture.

The comparative design options and decision sequence are recorded in the
[execution bottleneck solution review](vj-execution-bottleneck-solution-review-2026-09-28.md).

## Current acceptance status

The latest repaired Release 16-path cold-source slice passes listener
readiness, throughput, p95, and end RSS gates; CPU per validated response is
2.229x Node and fails. The qualified sample used 20 interleaved 10,000-request
pairs, and all 20 pairs passed response and execution-path validation. Full
application parity, first business response, warm artifact, and peak and
steady memory are Unknown. Exact metrics and binary identity are in the
[current dispatcher replay](../plan/vj-execution-solution-benchmark-stages-2026-09-28.md#variant-b-iterative-dispatch-correctness-repair-and-current-replay-2026-09-29).

The preceding tail-await binary's category-route profile does not narrow the conclusion
to a single function. In 3,367 main-thread samples,
`run_frame_until_suspend` occurred in 2,256 (67.0% inclusive) and was
top-of-stack in 1,199 (35.6%). Top-of-stack samples also include tiny
allocation, `RuntimeValue` clone/drop, free, and SipHash. These are diagnostic
sample counts, not exclusive component costs. The tail-await fusion
experiment preserved its focused semantics and moved one separate aggregate
replay from 2.269x to 2.205x, which was not enough evidence to claim a causal
gain. The subsequent iterative-dispatch correctness repair has a qualified
2.229x result; separate runs do not support a before/after causal performance
claim. The dispatcher defect involved restoring the callee identity instead
of the suspended caller after an async call, plus using a stale outer-function
identity when parking a closure suspension. Both are repaired in the current
B source and covered by the B/C test suites. The next performance
investigation must profile the exact repaired binary and measure VM dispatch
separately from application string/integer conversion, value management, host
calls, and SQL work.

A new eight-second sample was captured from the exact repaired dispatcher
binary during 250,000 ordinary source-lane category responses. The main thread
contributed 3,440 samples; `run_frame_until_suspend` was top-of-stack in 1,352
(39.3%). The process-wide top-frame table also included 303 allocator, 221
`RuntimeValue::clone`, 200 drop-glue, 182 free-path, and 104 SipHash samples.
This confirms that the correctness repair did not remove general CFG dispatch
or dynamic-value lifecycle work. It still does not assign an exclusive CPU
fraction or prove how much a native backend would save. The validated
diagnostic run and compressed sample, with hashes and binary identity, are
recorded in the
[execution solution benchmark stages](../plan/vj-execution-solution-benchmark-stages-2026-09-28.md#variant-b-repaired-iterative-dispatch-cpu-profile-diagnostic-only-2026-09-29).

The goal remains incomplete.

## Request-work ledger: category route, 2026-09-29

Two diagnostic Release builds were run through the ordinary source lane for
10,000 `GET /api/categories` requests at concurrency four. The benchmark
validated all 10,000 response bodies and headers for both runs. These builds
include `execution-diagnostics`; their timings are diagnostic and are not
performance scores or paired comparisons. Full-application differential
parity remains unestablished.

The B build (`solution-specialized-interpreter,execution-diagnostics`) reported
22,614,856 CFG instructions, 1,190,571 CFG calls, 360,175 host calls, and
30,006 task advances. Normalized by the 10,000 validated responses, that is
about 2,261 CFG instructions, 119 CFG calls, 36 host calls, and 3 task
advances per response. The intrinsic counters include approximately 24
`string.startsWith`, four `string.toLower`, and one database query per
response. The C build (`solution-tiered-jit,execution-diagnostics`) reported
essentially the same work: 22,616,904 CFG instructions, 1,190,667 CFG calls,
and 360,207 host calls. It recorded **zero tiered native calls and zero
compile attempts** across the measured run.

The zero-coverage result is explained by the current C eligibility boundary:
the tiered path accepts only synchronous, capture-free functions returning
`int` with scalar integer arguments. The route's work is dominated by an async
handler returning a response, and the request path crosses dynamic values,
host calls, and task suspension. Thus C's current JIT cannot compile the
dominant request path. Merely selecting the tiered-JIT feature does not make
this workload native. This is a confirmed architecture/coverage gap, not proof
that native execution itself cannot help.

The VJ standard-library router also scans the full compiled route vector for
each request, checks segment patterns, and runs specificity comparisons among
matches. Its implementation uses repeated `startsWith` checks to identify
parameter segments. This is a concrete repeated-work source and aligns with
the measured per-response string intrinsic counts. A radix/trie route index is
a candidate design to investigate against mature routers such as Axum's
[`matchit`-backed path router](https://github.com/tokio-rs/axum/blob/main/axum/src/routing/path_router.rs)
and [the `matchit` radix-tree design](https://github.com/ibraheemdev/matchit);
the observed string-call count alone does not quantify
its share of total CPU and does not justify claiming it is the main cause.

Together with the exact-repaired-binary profile (39.3% of process top-of-stack
samples in `run_frame_until_suspend`), this establishes the strongest current
explanation for the persistent roughly 2.2–2.4x CPU gap: the product executes
thousands of general CFG interpreter operations for each request, while the
existing JIT covers none of this async response path. The data do **not** yet
prove how much of the gap comes from interpreter dispatch versus async task
transitions, runtime-value ownership, application routing/policies, or SQL.
The diagnostic counters measure work volume, not exclusive CPU time. The
single-route paired CPU ratio also varies across qualified replays (2.219x on
the latest aggregate slice and 2.367x on a category-only replay); `2.34x` is a
summary of those measurements, not a fixed invariant.

Raw diagnostic records and artifact identities:

| Variant | Build features | Binary SHA-256 | Raw data SHA-256 |
| --- | --- | --- | --- |
| B | `solution-specialized-interpreter,execution-diagnostics` | `e214e4b8ed0e9e65df0b4768cb74ab3ed0aaf85eec8be00d50104ae84796c143` | `93b961844ec0db19e12b08b648ea7e35608d376f90a645e8058da13648a71625` |
| C | `solution-tiered-jit,execution-diagnostics` | `d3c30e9d418fd0c79d99c3381783ae3050b38f9939f0e252a82e8bfdbbf8c73e` | `dbbb8ddd1e01cac396320a9d2b45de4bb31f3adc0bfde4a4b4644a856f83b64f` |

The next architecture gate is to increase C's coverage to the ordinary async
request path with an explicit resumable native ABI and precise managed-value
roots, then measure native coverage before interpreting an end-to-end score.
In parallel, evaluate the generic router data structure as a separate
hypothesis, with route precedence, parameter decoding, and 404/405 behavior
covered by semantics tests. Do not combine both changes into one benchmark
and infer which mechanism helped.
