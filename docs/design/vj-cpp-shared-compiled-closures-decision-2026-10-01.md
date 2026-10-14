# C++ Shared Compiled-Closure Design

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status: no demonstrated performance gain by itself; superseded by the
program-scoped ORC-session experiment.** Shared ownership reduces duplicate
subset handles but does not reduce backend compile work. It is not counted as
performance progress on its own. No Rust source was changed.

## Evidence and root cause

A ReleaseFast `cpp-native-baseline` VJBlog cold-source run took 761.75 ms to
the first validated health response. Its diagnostic startup trace recorded 33
`cpp.strategy.backend-compile` events with 730.46 ms total compile duration;
28 compile calls had completed by the first response and accounted for
549.34 ms. The largest individual compile events were 149.51 ms for
`publicPostListRoutes.summary`, 139.47 ms for `loginConfig`, and 114.19 ms for
`loginConfigIsReady`. In the common strategy executor, the first call to each
function builds a function-rooted transitive `StrategyProgramSubset`, compiles
it, and stores a separate handle in that function's state. This repeats
validation, CFG copying, LLVM module construction, and ORC JIT ownership for
overlapping call closures.

The trace is one instrumented diagnostic run, so its timings are attribution
evidence rather than a performance score. Ten ordinary uninstrumented pairs
established the startup and request baseline separately. After the shared
closure implementation, ten response-validated ordinary `vj run` source-lane
pairs with tracing disabled measured 748.34 ms median to first readiness (95%
bootstrap interval 742.44–753.00 ms) against Node.js at 60.48 ms
(59.88–61.27 ms), a 12.28x median ratio. All-path readiness was 937.52 versus
62.41 ms (14.97x). Throughput was 2,940.26 versus 4,420.39 requests/s
(0.669x); p95 was 0.467 versus 0.375 ms (1.257x); end RSS was 144.5 versus
74.6 MB (1.936x). Startup and throughput fail the initial 2x threshold. CPU
sampling has insufficient resolution and remains unknown. The benchmark
validates three selected routes only; full application equivalence has not
been established. All ten pairs passed the sampled route response contract.
The earlier run that enabled startup tracing is attribution evidence, not a
performance score. Uninstrumented raw data is in
[`cpp-native-shared-closures-uninstrumented-releasefast-node-paired-2026-10-01.json`](../plan/evidence/cpp-native-shared-closures-uninstrumented-releasefast-node-paired-2026-10-01.json).

An instrumented diagnostic run after the change observed 24 backend compile events,
736.31 ms aggregate backend compile duration, and 556.17 ms across 21 compile
events completed before first readiness. The pre-change diagnostic had 33
events and 730.46 ms aggregate duration, with 549.34 ms before readiness. Event
count fell, but aggregate compile cost and end-to-end readiness did not. This
fails the design's performance acceptance gate. Raw evidence is in
[`cpp-native-shared-closures-releasefast-node-paired-2026-10-01.json`](../plan/evidence/cpp-native-shared-closures-releasefast-node-paired-2026-10-01.json)
and [`cpp-vjblog-native-current-startup-trace-2026-10-01.json`](../plan/evidence/cpp-vjblog-native-current-startup-trace-2026-10-01.json).

The more likely owning cause is repeated JIT-owner construction: each
`CompiledProgram::compile` creates a new `orc::LLJIT`, and every independently
compiled subset therefore pays for a separate ORC session and module setup.
Sharing the subset record does not eliminate compilation work when the
reachable closures are mostly distinct. The next design must test a
program-scoped ORC owner with independently materialized, uniquely named
function modules, and measure whether avoiding repeated owner/session setup
reduces the measured wall time. This is a hypothesis grounded in code
ownership, not yet a measured finding.

Ten ordinary uninstrumented pairs established the startup and request baseline
separately. Earlier raw data is in
[`cpp-vjblog-native-current-startup-trace-2026-10-01.json`](../plan/evidence/cpp-vjblog-native-current-startup-trace-2026-10-01.json),
[`cpp-vjblog-native-interface-workers1-releasefast-node-paired-2026-10-01.json`](../plan/evidence/cpp-vjblog-native-interface-workers1-releasefast-node-paired-2026-10-01.json),
and [`cpp-vjblog-native-interface-workers4-releasefast-node-paired-2026-10-01.json`](../plan/evidence/cpp-vjblog-native-interface-workers4-releasefast-node-paired-2026-10-01.json).

## Ownership and invariants

`StrategyCallExecutor` owns compiled closure records for exactly one checked
program instance. Each record owns one backend program handle and the mapping
from source function indices to the backend's compact subset indices. A
function may reuse a record only when that function is present in the record's
closed direct-call/function-value graph. The program instance and its execution
context outlive every record and invocation.

The backend API must execute a selected function index from a compiled program,
not assume that every call enters the program's original root. Direct calls
inside the subset continue to use remapped indices. Arguments, result tags,
arena identities, active roots, host callbacks, and task context are passed
unchanged through the existing execution contract.

Eligibility remains a per-root decision. An unsupported function or failed
compile stays on checked-CFG execution; it must not invalidate unrelated
functions. Tiered JIT retains per-function hotness accounting. One scheduler
owner performs lazy compilation, so this change adds no concurrent cache
mutation. Destruction releases each shared handle once.

## Migration and acceptance

1. Add indexed entry invocation to each C++ backend API while preserving the
   existing entry-point API for current callers.
2. Expose source-to-subset indices from `StrategyProgramSubset`.
3. Move backend handle ownership from per-function state to shared closure
   records. Register every function in a successfully compiled closure.
4. Keep per-function eligibility, tier counters, failure fallback, and trace
   attribution; ensure no duplicate handle destruction.
5. Run C++ unit tests and the ordinary VJBlog route contract for each of the
   five `cpp-solution` choices.
6. Compare each changed C++ strategy against its prior ReleaseFast baseline in
   an interleaved, response-validated cold-source benchmark. Report absolute
   values and uncertainty for ready time, all-path readiness, throughput, p95,
   per-response CPU, and RSS. Reject the change if the reduced compile count
   does not create a repeatable end-to-end improvement or causes a correctness
   regression. This experiment has failed that gate.

No Rust files or Rust runtime behavior are part of this design.
