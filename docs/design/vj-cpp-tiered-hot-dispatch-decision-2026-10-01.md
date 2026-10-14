# C++ Tiered Hot-Dispatch Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-01

Status: implemented and measured on the three-route VJBlog slice; the synchronous JIT stall was removed, while the workload still misses the Node.js performance gate.

## Confirmed evidence

The ordinary ReleaseFast cold-source A-E comparison validates the same three
VJBlog routes, but no execution strategy reaches the startup gate. The phase
traces were collected separately with startup tracing enabled and one paired
sample; they are diagnostic attribution, not benchmark results.

The Native Baseline trace attributes 715.7 ms to 33 per-function LLVM backend
compilations. Their checked direct-call subgraphs total only about 2,300
instructions, while subgraph copies take 0.11 ms. The largest compile events
are `loginConfigIsReady` (114.7 ms), `loginConfig` (140.1 ms), and
`publicPostListRoutes::summary` (148.2 ms). The three-route workload later
compiles another five functions after the first health response. The matching
untraced paired benchmark reports a 775 ms median first response and 969 ms to
exercise all three routes.

Whole Program AOT has the same product structure: its trace recorded 33
per-function AOT object compilations totaling 732 ms. The production scheduler
branch invokes `StrategyCallExecutor` for both A and E, and that executor calls
the corresponding single-program compile API on a function-specific copied
subgraph. The E build flag therefore does not currently produce one
whole-program object for the product run.

Typed Slot has no strategy compiler events and reached its first valid health
response in 205 ms in the one-sample trace. Its matching ten-pair untraced
median is 216 ms. All three strategies show about 60-70 ms for source-interface
preparation and about 80 ms for IR generation. Those front-end costs remain a
separate startup problem.

Tiered JIT uses a 32-invocation native promotion threshold, but its product
adapter currently constructs a TieredProgram (including a private typed-slot
interpreter) on the first call to each eligible function. Before promotion,
every call creates, executes, and destroys a second typed-slot execution for a
copied direct-call subgraph. The canonical outer Typed Slot execution already
owns and can execute that same checked call when a strategy returns
`VJ_CPP_STATUS_FALLBACK`. In the ten-pair untraced comparison, C achieved only
0.15-0.19 of Node throughput and used 5.2-6.0 times Node CPU per validated
response; B achieved 0.44-0.50 throughput and used 1.77-2.05 times Node CPU.
This makes duplicate cold interpretation the first C runtime hypothesis to
remove and remeasure.

The raw phase traces are:

- [Native Baseline phase trace](../plan/evidence/cpp-vjblog-native-baseline-startup-phase-trace-2026-10-01.json)
- [Typed Slot phase trace](../plan/evidence/cpp-vjblog-typed-slot-startup-phase-trace-2026-10-01.json)
- [Tiered JIT phase trace](../plan/evidence/cpp-vjblog-tiered-jit-startup-phase-trace-2026-10-01.json)
- [Whole Program AOT phase trace](../plan/evidence/cpp-vjblog-whole-program-aot-startup-phase-trace-2026-10-01.json)

## Decision

Keep the product's Typed Slot program and scheduler as the sole owner of cold
checked-CFG execution. Tiered JIT will act as a promotion hook for eligible
synchronous direct-call functions:

1. Count calls at the strategy boundary without constructing a copied backend
   program or a second interpreter.
2. Return `VJ_CPP_STATUS_FALLBACK` for cold calls. The existing Typed Slot
   activation then executes the original checked callee once in its current
   program, value arena, root set, and error context.
3. At the existing hotness threshold, compile the eligible function's direct
   call subgraph once with Native Baseline. Execute that call natively only
   after compilation succeeds.
4. On eligibility or compilation failure, keep delegating every call to the
   outer checked interpreter. Never execute the function and then fall back,
   which could duplicate side effects.

The standalone Tiered JIT API may retain its self-owned interpreter contract
for focused backend use. The product direct-subset API must not run a private
interpreter while the scheduler already owns the canonical execution.

This preserves full static checking before user-visible effects. Only execution
body promotion is deferred; no semantic check, source module, or reachable
function body is omitted from checking.

## Research and transfer

V8 separates preparsing from full function compilation: skipped bodies remain
syntactically validated and carry scope metadata, then are fully compiled when
called. Its documentation warns that eager compilation delays startup and
consumes memory. VJ's static checking contract is stricter, so the transferable
mechanism is deferring execution compilation after complete checking, not
copying JavaScript's parser contract. [V8 lazy parsing](https://v8.dev/blog/preparser)

LLVM ORC keeps a JIT session and symbol ownership stable while using lazy
reexports to materialize a function on first call. This is a better future
model for A/E than creating an independent LLJIT or object load for every
function; it still needs an invocation-level performance test because a
function first called during application construction remains startup work.
[LLVM ORCv2 design](https://llvm.org/docs/ORCv2.html)

## Invariants and validation

- Only the scheduler owner mutates promotion counters and function state.
- Eligibility is checked over the full direct-call graph before dispatch.
- Cold fallback preserves the exact original checked execution and performs
  all host calls, root publication, and side effects once.
- A native result must still match the callee result type and arena before it
  is published to the outer activation.
- Promotion failure is sticky for that function and does not fail the program
  when the checked interpreter can execute it.
- Tests must prove cold fallback count, single promotion at threshold,
  recursive-call correctness, compile-failure fallback, and that side effects
  occur once across the threshold boundary.
- Performance acceptance requires the same ordinary source lane, fixed VJBlog
  fixture, response checks, 10 paired rounds, and concurrency 1/4/16/64 used by
  the recorded A-E baseline. No improvement is claimed from the diagnostic
  trace itself.

## Implementation result (2026-10-01)

The C++ product adapter now counts eligible synchronous calls without creating
a backend owner, returns cold calls to the canonical checked-CFG activation,
and attempts native promotion on call 32. A failed promotion becomes a sticky
fallback. The Tiered program owner no longer eagerly creates a private
interpreter; standalone execution creates it only when interpreted execution is
actually requested. The focused Tiered JIT and strategy-call executor tests
pass, including cold fallback through call 31 and one successful scalar native
promotion at call 32. The ordinary ReleaseFast `vj run vjblog/api.vj` probe
returned valid 200 JSON for `/health`, `/api/posts`, and `/api/metadata`.

This did not improve the measured VJBlog workload. In the matched 10-pair,
1,000-request cold-source comparison, median startup remained 3.83x Node at
concurrency 1 and 3.86-3.93x at 4/16/64. Throughput remained 0.14-0.18x Node,
and CPU per validated response remained 5.35-6.11x Node. These results are
within the prior run's range and do not support a performance claim. The full
paired distributions are in [the post-change benchmark](../plan/evidence/cpp-tiered-jit-post-hot-dispatch-releasefast-node-paired-2026-10-01.json).

## Asynchronous tier-up follow-up (2026-10-01)

The product promotion path still compiled Tiered LLVM code synchronously inside
request dispatch after a function crossed the hot threshold. An instrumented
diagnostic attributed tens of milliseconds to individual backend compilations
during requests. The product adapter now submits one copied checked-CFG subset
to a single lazily created C++ worker. The current request and subsequent calls
continue through the canonical checked interpreter until the scheduler owner
observes completion; only then does it publish the compiled handle and route
future calls to native code. Compilation failure remains a sticky interpreter
fallback. The worker compiles only: it does not execute VJ code or mutate
scheduler state.

The worker object and its mutex are created only when an eligible function
reaches the existing hot threshold, keeping cold dispatch free of worker
locking. Shutdown joins an active compile before destroying strategy handles,
and an unclaimed completed handle is released. The strategy-call test covers
cold fallback, asynchronous promotion, direct callee dispatch, host callbacks,
and exactly-once side effects. All 34 Tiered CMake tests pass.

The ordinary ReleaseFast source-lane comparison used the populated fixture,
Node v24.14.1, 10 interleaved pairs per concurrency, 1,000 requests per pair,
and validation of every response status, body, and relevant response headers.
All 40 pairs qualified. It covers `/health`, `/api/posts`, and `/api/metadata`;
full application equivalence remains incomplete. The table compares medians
with the previous synchronous Tiered build under the same workload. CPU is
sampled at coarse process-time resolution.

| Concurrency | Startup ratio before -> after | Throughput fraction before -> after | p95 ratio before -> after | CPU per response ratio before -> after | RSS ratio after |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 3.83x -> 3.54x | 0.177 -> 0.333 | 2.33x -> 2.66x | 5.35x -> 5.45x | 1.51x |
| 4 | 3.87x -> 3.54x | 0.146 -> 0.411 | 1.79x -> 2.21x | 5.89x -> 4.39x | 1.44x |
| 16 | 3.93x -> 3.55x | 0.146 -> 0.410 | 19.53x -> 2.39x | 5.94x -> 4.39x | 1.47x |
| 64 | 3.88x -> 3.60x | 0.139 -> 0.377 | 33.78x -> 3.28x | 6.11x -> 4.37x | 1.65x |

The data confirm that request-thread compilation was the dominant cause of the
extreme p95 and throughput collapse at higher concurrency: p95 drops sharply
at concurrency 16 and 64, and throughput improves at every measured level.
This is a targeted root-cause fix, not goal completion. Startup remains around
3.5x Node, throughput stays below half of Node, and CPU per response remains
above 4x. Earlier reachability probes also show that representative router
helpers may be ineligible for the native backend, so the async worker does not
remove the interpreter cost for those functions. Source-interface/IR startup
cost and the checked interpreter/request path remain open bottlenecks.

The [raw benchmark evidence](../plan/evidence/cpp-tiered-jit-async-compile-1000-releasefast-node-2026-10-01.json)
records per-round results, exact workload, reproduction environment, build
identity, and binary/source hashes.
