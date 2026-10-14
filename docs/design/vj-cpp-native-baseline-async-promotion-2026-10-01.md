# C++ Native Baseline Asynchronous Compilation Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-01

Status: implemented and measured; first-response compilation was removed from the synchronous request path, but throughput regressed and the result does not meet the workload gate.

## Evidence

The current-source five-strategy ReleaseFast comparison measures Native
Baseline startup at 11.4x to 11.7x Node.js across concurrency levels. An earlier
phase attribution recorded 33 per-function LLVM backend compilations taking
about 716 ms before readiness, although the checked direct-call subgraphs
contained only about 2,300 instructions. The current Native Baseline strategy
compiles these subgraphs synchronously inside `StrategyCallExecutor::invoke`.
Typed-slot reaches the first response at about 3.4x Node.js with no LLVM
compilation, so most of the native startup penalty is avoidable compilation
work on the startup path.

The Native Baseline backend already uses one program-scoped ORC session for
the executor lifetime. Session reuse reduces repeated setup but does not move
compilation off the scheduler's call path.

## Decision

For `cpp-native-baseline`, the first eligible call submits its copied checked
direct-call subset to one lazily created C++ compiler worker and immediately
returns `VJ_CPP_STATUS_FALLBACK`. The canonical checked interpreter executes
that call exactly once. Further calls use the interpreter while compilation is
pending. The scheduler owner adopts the completed Native Baseline handle and
uses it only on future calls. A failed compile becomes a sticky interpreter
fallback.

The worker owns the program-scoped Native Baseline JIT session, so no ORC
session mutation occurs concurrently with scheduler dispatch. The compiled
subset owns every CFG table passed to the worker. Completion transfers the
opaque compiled handle and source-to-subset mapping back to the scheduler owner;
the worker never executes VJ code, host calls, or user-visible effects.

The worker is created only when the first eligible function reaches dispatch.
Cold calls must not acquire a worker mutex. At most one subset compile is
active per program owner. A busy worker leaves additional eligible functions
on the canonical interpreter until the next opportunity to submit.

## Lifetime and failure rules

- The scheduler thread exclusively owns function states and publishes compiled
  handles to the scheduler only after observing completion.
- Worker jobs contain owned CFG storage and do not retain pointers into mutable
  activation, task, root, or arena state.
- The Native Baseline ORC session outlives every compiled handle created in it.
- Destruction stops and joins the worker, releases any unclaimed completion,
  destroys compiled program handles, then destroys the ORC session.
- Thread creation or native compilation failure preserves exactly-once
  interpreter fallback.
- No operation in the worker changes the program's static-checking contract.

## Validation gate

The focused C++ test must prove that the first call falls back, native code is
eventually installed, direct calls preserve results, host side effects occur
once, and worker shutdown releases resources. Build and run the C++ product
under the `cpp-native-baseline` flag, then rerun the ordinary source-lane
VJBlog/Node comparison at 10 paired rounds, 1,000 requests, and concurrency
1/4/16/64. Compare absolute first-ready and all-routes-ready time, throughput,
p95, CPU per validated response, and RSS against the current five-strategy
evidence. The run qualifies only if every response passes the existing body,
status, header, and execution-path checks.

This is a startup experiment, not a performance claim. The existing C++
five-strategy data remain the baseline until the implementation and matched
benchmark pass.

## Implementation and measurement result

The C++ product and focused strategy-call test now use the asynchronous
first-call path. The test passed under the `cpp-native-baseline` CMake
selection. A fresh ReleaseFast Native Baseline product build succeeded. The
ordinary source-lane comparison then ran 10 interleaved VJ/Node pairs at each
concurrency, with 1,000 requests per pair. All 40 pairs passed the response
status, body, header, and execution-path checks for the three measured routes.

Compared with the immediately preceding synchronous Native Baseline build,
median first-response startup moved from 11.4x–11.7x Node to 3.55x–3.63x, and
all-three-route readiness moved from 14.0x–14.3x to 3.47x–3.55x. Sustained
throughput fell from 0.45x–0.52x to 0.33x–0.42x Node. CPU per validated
response rose from 1.8x–2.1x to 4.3x–5.7x; p95 also worsened modestly at each
concurrency. RSS stayed near 1.4x–1.6x Node. Therefore this design addresses
startup latency but is not an overall performance improvement.

The current implementation only allows one outstanding compile per
`StrategyCallExecutor`. Calls whose functions are not yet compiled continue on
the checked interpreter while the worker compiles. The data are consistent
with two remaining costs—worker CPU competing with request execution and
continued interpreter dispatch—but do not isolate their individual shares.
The next diagnostic must capture submitted and completed roots, backend call
counts, and fallback counts during the same ordinary route workload before
choosing whether the owner needs a bounded compile queue or whether the
representative functions are not eligible for native execution.

See the [raw asynchronous comparison](../plan/evidence/cpp-native-current-1000-releasefast-node-2026-10-01.json)
and the [synchronous baseline](../plan/evidence/cpp-native-sync-current-1000-releasefast-node-2026-10-01.json).

## Dispatch attribution after async tier-up

A separate one-pair Debug diagnostic ran the same three ordinary VJBlog routes
with 1,000 requests and validated every response. Debug tracing changes timing,
and one pair is below the performance sample gate; the run is used only for
function-coverage attribution.

The executor submitted and completed 26 native compilations, with no compile
failures. It recorded 53,283 successful native backend calls, 7,067 checked
interpreter fallbacks, and 748 calls that arrived while their function was
pending compilation. The checked-CFG native eligibility scan marked 253
functions eligible and 190 ineligible. Reasons included 89 non-scalar results,
61 async functions, 20 non-scalar instruction-result types, and 20 unsupported
opcodes.

The largest fallback groups were `std.db.query` and its database intrinsic
(2,684 combined calls), `httpRouter.routeParameters` and the `withPolicies`
wrapper (2,008), plus `queryInteger`, URL `parseQuery`, and `getAll` (2,004
combined). These functions form the database/query and request-routing path;
the current Native Baseline compiler accepts only a scalar checked-CFG subset.
This explains why compilation can complete successfully while a meaningful
part of the request still runs in the interpreter. The worker also compiles
functions during the measured load, so its CPU share may be contributing to
the elevated CPU/request result; Debug counters cannot quantify that share.

The next C++ step is to compare a longer, ordinary source-lane request run to
see whether the current throughput gap is transient compilation work, then
select between broadening correct native support for the checked aggregate
paths and reducing the cost of those interpreter fallbacks. Do not expand
native eligibility by treating complex or async operations as scalar; each
newly admitted CFG class needs semantic and side-effect tests.

The exact Debug event counts and top per-function groups are recorded in the
[dispatch trace summary](../plan/evidence/cpp-native-async-dispatch-trace-debug-summary-2026-10-01.json).

## Longer sustained-load recheck

To test whether the lower 1,000-request throughput was only temporary
compilation work, the same ordinary source-lane comparison was repeated with
10,000 requests per pair, 10 interleaved pairs, and all four concurrency
levels. Every response passed the same route contracts. This remains the same
three-route diagnostic workload, not full-application equivalence.

At concurrency 1/4/16/64, median throughput fractions were 0.396/0.398/0.382/
0.357 of Node, and CPU per response was 3.19x/3.28x/3.37x/3.49x Node. Startup
remained 3.61x–3.67x. The longer run lowers CPU cost relative to the 1,000
request sample, but throughput stays below half of Node at every concurrency.
That rules out startup compilation as the only sustained-runtime cause. The
debug attribution points to substantial checked-interpreter execution for
non-scalar database and request-routing operations, in addition to background
compiler CPU.

See the [10,000-request paired evidence](../plan/evidence/cpp-native-async-10000-releasefast-node-2026-10-01.json)
for absolute distributions and confidence intervals.
