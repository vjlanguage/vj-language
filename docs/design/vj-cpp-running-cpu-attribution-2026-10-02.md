# Running-Thread CPU Attribution and the Next C++ Execution Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: accepted diagnostic evidence; no production performance
change or complete root-cause claim. C++ retained release products only; Rust and
Cargo were not changed.

## Question and experiment

Previous all-thread stack sampling included waiting threads and could not partition
request CPU. This experiment uses Instruments Time Profiler, with
`recordWaitingThreads=false`, context-switch sampling disabled, and 1 ms samples.
The exported table records only `Running` rows. Apple's
[Time Profiler explanation](https://developer.apple.com/videos/play/wwdc2025/308/)
describes periodic sampling of executing CPU call stacks. These are sampled CPU
weights, not cycles, exact function timings or per-request causality.

The retained `cpp-host-registration-borrow-2026-10-02` ReleaseFast products run
ordinary `vj run vjblog/api.vj` with source caching disabled. The same Node Express
application, populated-response-contract-v2 dataset, 19 public-read paths,
keep-alive and concurrency 16 are used. Each of AOT, typed-slot and Node processes
qualifies 300,000 measured responses and exits with code 0, without signal or
forced shutdown: 900,000 responses across accepted profiles. The AOT flag remains
partial native coverage, with unsupported functions executed by checked CFG.

The profiler attaches after the process is observed and a one-second delay. Its
12-second limit yields samples over approximately 12.35 seconds. The window does
not cover all requests, cold startup or a complete process lifetime. Do not report
sample weights divided by total run responses as CPU/response. Runs are serial,
with one profile per target; no confidence interval or repeatability claim is
made for these proportions. Instrumented throughput/CPU readings are diagnostic
and do not supersede the ten-pair uninstrumented performance scoreboard.

## Mutually exclusive sampled owner partition

The parser resolves XML ID/reference chains, validates the target process and
Running state, and sums per-row sample weights. Attribution follows the closest
named owning subsystem from the leaf, with collector and compiler ancestry taking
precedence for VJ, and collector ancestry for Node. Allocation inside a subsystem
belongs to that subsystem. The independent leaf table retains allocation and
other activity. Categories sum to the full sampled weight; inclusive call-tree
weights are not added together.

| Owning category | VJ AOT | VJ typed-slot | Node |
| --- | ---: | ---: | ---: |
| Checked execution and scheduler | 30.89% | 37.37% | Included below |
| Host/value runtime | 16.40% | 15.64% | Included below |
| Language runtime / JS | Included above | Included above | 27.44% |
| Collector | 9.23% | 8.46% | 2.58% |
| Database | 33.76% | 29.98% | 61.81% |
| HTTP transport/dispatch or native services | 9.35% | 8.53% | 8.16% |
| Compiler | 0.37% | 0.00% | Included in language runtime |
| Other ancestor-unclassified | 0.00% | 0.006% | 0.00% |

AOT has 16,399 samples and 16,399 ms sampled weight. Typed-slot has 15,986 and
15,986 ms; Node has 12,468 and 12,468 ms. Concurrent running threads allow sampled
CPU weight to exceed window elapsed time. These totals cannot be compared as cost
for identical request counts inside the windows: window request counts are not
recorded. Node's language bucket includes JS application/Express dispatch, while
VJ's C++ HTTP dispatch may fall in its transport bucket. They are coarse owner
partitions, not identical instruction-level categories.

VJ checked execution, host/value runtime and collector sum to 56.52% in AOT and
61.48% in typed-slot. Node language/JS plus collector sums to 30.02%. This supports
investigating the language execution boundary as substantial VJ work; it does not
establish what fraction of the Node gap this work explains, or prove that database
work is identical in CPU cost. The normal Node implementation retains several
connection-owned prepared statements and prepares other queries per operation;
VJ's current worker connection path prepares query work. No new statement cache,
prepared application path or benchmark-only optimization was introduced.

The exclusive execute_program_step leaf accounts for 10.09% in AOT and 18.62% in
typed-slot. Its host invocation lambda accounts for another 3.18% and 5.78%,
respectively. These are self samples, not the entire inclusive cost of those
functions. The remaining category includes activation, decoding and scheduler
work. No single instruction or redundant check is identified as the entire cause.

## Symbol and measurement uncertainty

No row has a missing complete backtrace, but some machine frames lack names.
Unknown leaf samples are AOT 971/16,399, typed-slot 3/15,986 and Node 780/12,468.
Samples containing any unknown machine frame are AOT 2,922, typed-slot 7 and Node
11,382. Unknown frames can still be assigned through a known ancestor. Therefore,
`other_or_unresolved` is not a symbol completeness percentage. AOT generated code
and Node JS frames cannot be completely attributed to individual user functions.

The parser uses explicit symbol-name rules, and the archive includes full exported
CPU tables plus rules for reproduction. Category boundaries are heuristic; kernel
execution, CPU frequency differences, sampling noise and profiler perturbation
remain limitations. A finer native-symbol map or repeated windows may alter the
proportions. Do not multiply these shares by a different uninstrumented run's
CPU/response and present the product as measured per-request cost.

## Source-confirmed architecture that guides the next change

The current native dispatcher discards ProgramInstance, its compiled subset omits
global descriptors, and native input copying rejects global and initialization
tables. Async, closure and global-dependent functions are consequently excluded
from common native execution. Typed call execution still performs frame creation,
argument/result adaptation and checked host dispatch for those paths. The running
samples now establish that this execution layer is substantial, while source
inspection identifies the ownership boundary preventing complete native coverage.
They do not prove the gain from replacing it.

The selected [canonical program/execution state contract](vj-cpp-program-execution-state-contract-2026-10-02.md)
uses one authenticated immutable program, isolated mutable instances and shared
logical activation/root/resume metadata. This follows the applicable shared-frame
idea in [V8 Sparkplug](https://v8.dev/blog/sparkplug), explicit transfer ownership in
[Go's coroutine source](https://go.dev/src/runtime/coro.go), and separated
entry/suspend/resume/destruction in [LLVM coroutine lowering](https://llvm.org/docs/Coroutines.html).

Implementation begins with program and instance identity, then native globals,
canonical captures, and resumable native frames. The current scalar-only boundary
must be replaced rather than retained through another permanent adapter. Native
admission must not be expanded before these ownership checks exist. Complete AOT,
full application parity and ordinary cold/warm performance remain unproved. No
estimated speedup or completion percentage is assigned.

## Tool failure and successful recording

The first recorder exceeded its 55-second completion bound and was terminated.
Its ordinary workload qualified 300,000 responses, but the partial trace could not
export: Document Missing Template Error. It is explicitly excluded from accepted
CPU profiles. The precise cause of recorder delay is not conclusively attributed.
A succeeding attempt used `--no-prompt`, persisted stdout/stderr and a longer
completion bound. All three subsequent recordings reached the time limit, saved
normally and exported valid running-only tables. Do not call the first attempt a
valid profile or infer that increasing a timeout fixed a production defect.

## Reproduction, review and archive

Local stage: `zig-out/performance/cpp-running-cpu-profile-2026-10-02`.
Archive: `docs/plan/evidence/cpp-running-cpu-profile-2026-10-02/`.
Exact recording commands, options, process IDs, workload qualification, parser
scripts, compressed XML exports, all per-leaf/owner weights, source/product hashes
and a SHA-256 archive manifest are retained. Raw trace bundles remain in ignored
local output because they contain captured process environment; exported tables
of contents remove environment and device identity before archiving. CPU sample
tables contain stacks and weights, not environment values.

Read-only source/evidence review verifies architecture statements, XML references,
Running-only 1 ms rows and mutually exclusive partition sums. Its two disclosure
findings are addressed: Node precedence metadata is corrected and symbol
uncertainty is explicit. All 7,275 source and 15 retained product hashes match
after the experiments. No production sources changed during this diagnosis, so
previous uninstrumented five-strategy results retain their original identities.
