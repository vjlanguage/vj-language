# Telemetry Native Baseline Root-Cause Checkpoint

Status: diagnostic evidence only. This document records a matched native-baseline
experiment and selects the next execution-design investigation. It is not a
whole-product performance acceptance result.

## Question

The earlier five-policy read/write capture was close to Node for CPU and
throughput. The current telemetry product remains far behind Node even when the
current C++ native-baseline build is selected. This experiment checks whether
the typed-slot interpreter is the sole cause of the telemetry gap.

## Matched product experiment

The source, artifact, Node application, request contract, concurrency and
machine were held constant for three alternating rounds. Every request carried
the same 32 events, and the client validated status, response headers and the
complete JSON body before counting a response.

| Lane | Median throughput (responses/s) | Median p95 (ms) | Median CPU/response (ms) | Median peak RSS (MiB) |
| --- | ---: | ---: | ---: | ---: |
| C++ native baseline, source | 4,448.96 | 4.4675 | 0.217979 | 16.69 |
| C++ native baseline, checked artifact | 4,461.99 | 4.7841 | 0.216759 | 13.50 |
| Node.js v24.14.1 | 25,198.45 | 1.0817 | 0.030766 | 76.81 |

The native source lane therefore reached 0.1765x of Node throughput and 7.085x
of Node CPU per validated response in this diagnostic cohort. The artifact lane
was correct and had the same runtime cost within measurement variation. The
cohort is retained at
`docs/plan/evidence/telemetry-sustained-1791631501479664000/`; it is not yet a
formal acceptance record because it uses three short rounds and a temporary
product stage.

A separate ordinary native-baseline run enabled the existing component phase
profile and accepted 23,494 validated responses in ten seconds. Its retained
profile and command custody are in
`docs/plan/evidence/telemetry-native-component-cost-1791631600000000000/`.
That profile reports 5.923242175 seconds of inclusive dispatch CPU, 0.580966597
seconds of JSON parse CPU, 0.224182835 seconds of collection CPU, 0.372167071
seconds of HTTP input CPU, and 0.118582394 seconds of HTTP output CPU. These
phase intervals overlap and are diagnostic, not additive CPU totals.
The same profile recorded 3,571,093 call-boundary scopes and 3,594,589
return-boundary scopes for 23,494 validated responses: approximately 152 call
entries and 153 returns per response. These are counts rather than CPU
attribution, but they quantify how often this workload crosses the managed
call boundary.

## Execution evidence

An additional native-baseline run used the ordinary source command and a
10-second, concurrency-16 load. A macOS `sample` capture ran during the load;
the raw sample is retained at
`/tmp/vj-native-sample/sample.txt` as diagnostic material. The sample was not
used as a scored CPU attribution because its interval was not authenticated by
the acquisition driver's containment check.

The visible native hot path is dominated by:

- `ComponentFrame::execute_native` and its generic operation callback;
- `ComponentValueAccess::publish_payload`, `publish_reference`, `read` and
  `walk_component_value`;
- `ComponentFrame::retain_live` and `ComponentHeap::validate`;
- `ComponentHeap::publish`, `make_array` and `make_string`;
- `ComponentJson::decode` and `ComponentJson::encode`.

The 1,565-observation main-thread sample contained 678 observations under
`ComponentFrame::execute_native`, 291 under `ComponentValueAccess`, 224 under
`ComponentHeap`, 207 under `walk_component_value`, 115 under `ComponentJson`,
and 733 under `ComponentActivation::advance`. These categories overlap by
design because they are ancestry counts; they must not be added as CPU time.
The sample also contained 104 transport/kernel observations.

The same sample contains network wait and transport observations, so these
symbols are stack observations rather than exclusive CPU durations. They are
nevertheless a direct falsification of the simpler hypothesis that changing
from the typed-slot interpreter to the current native baseline is sufficient.

## Root-cause decision

The current component execution contract treats a dynamic value as a canonical
word span that must be walked and reference-validated whenever it crosses a
frame, operation or host boundary. The native baseline emits direct code for a
small scalar subset, but hands aggregate, string and JSON operations back to the
generic `ComponentValueAccess`/heap machinery. Telemetry exercises exactly those
dynamic aggregate paths on every request. Consequently, the dominant cost is
the repeated value representation and ownership protocol, not the host language
used to implement the engine and not the scalar native instruction emitter.

The call and return counts add a second architectural constraint. Each
synchronous user-function edge currently creates a separate activation and
`ComponentCall` record, validates it, and retires it before the caller resumes.
Mature runtimes keep synchronous calls on one execution stack and reserve a
heap or task boundary for suspension, host effects, or escaping references.
The replacement must address this transition cost together with value
publication; another scalar instruction fast path cannot remove it.

This is a design-level finding, not a claim that every request spends the same
fraction in each function. The next measurement must count per-request value
walks, validations, publications, heap allocations and JSON nodes, then compare
those counts with an equivalent typed or monomorphic path.

## Next replacement boundary

The next candidate is a request-lifetime typed value route modeled on mature
language runtimes: decode JSON into an admitted request schema, keep scalar
fields in fixed slots, keep reference fields in an arena-owned table, and cross
the component boundary with an authenticated borrow instead of rewalking the
entire dynamic shape. The generic `JsonValue` route remains for genuinely
dynamic programs; the typed route must be selected from checked program facts,
not from the benchmark name or a test-only flag.

Before implementation, measure and record:

1. JSON nodes decoded and encoded per validated request;
2. complete shape walks, reference validations and canonical publications;
3. heap allocations and bytes by value family;
4. component frame entries and generic-operation handoffs;
5. identical response and error behavior for source and artifact lanes.

The next replacement boundary is a checked **synchronous activation stack**.
Each frame is pre-sized from the admitted function layout. A direct
synchronous call pushes a frame and transfers arguments without constructing a
heap-owned `ComponentCall`; the caller cursor and result slot remain in the
stack record. This path is allowed only for a target in the same checked
program generation that is non-asynchronous, non-host, non-variadic, and cannot
collect or suspend during the call. Host calls, collection-capable allocation,
await, closure escape, indirect targets, and failures retain the managed
boundary. Return publication must finish before the callee frame is popped;
unwind must pop deepest-first and clear every caller/callee link.

The first implementation must expose counters for stack pushes,
managed-boundary fallbacks, and value walks. It must use the ordinary source
and artifact lanes and preserve the existing response contract. A lower counter
or faster microbenchmark alone is not acceptance; the equivalent telemetry
acquisition must show a material reduction in CPU per response and p95.

## First implementation checkpoint

The C++ session now stores synchronous direct-call edges inline in the job
stack. `ComponentCall::enter_into` uses the same admission, argument transfer,
receiver clearing and publication order as the existing heap-owned entry, but
constructs the edge in a reserved `std::optional` slot. The stack uses a deque
so an inline edge is never moved after its caller/callee links are published.
The inline constructor requires an unforgeable private construction key, so an
unlinked `ComponentCall` cannot be created outside the admission functions.
Asynchronous calls and the public heap-owned `issue_call` path remain
unchanged.

The rebuilt component gates passed the job environment, activation, indirect
call, spawn, and job execution suites, including closure capture, aggregate
arguments/results, cancellation, unwind, and allocation-failure retry cases.
This is a correctness checkpoint only. No telemetry performance improvement is
claimed until the ordinary source and artifact lanes are reacquired with the
same validated response contract.

The first matched three-round reacquisition is now retained at
`docs/plan/evidence/telemetry-sustained-1791632194940712000/`. It used the
rebuilt ordinary native product, the ordinary checked artifact, the same Node
application, 16 concurrent clients, 32 fixed events per request, and complete
response validation. The native source medians were 4,712.89 responses/s,
4.035958 ms p95, 0.211318 ms CPU per response and 17.596416 MiB peak RSS;
Node measured 27,112.98 responses/s, 1.012416 ms p95, 0.029830 ms CPU per
response and 78.125 MiB peak RSS. The resulting ratios are 0.1738x throughput,
3.986x p95, 7.084x CPU and 0.2148x RSS. This short cohort is diagnostic rather
than final acceptance, but it demonstrates a real ~3% CPU and ~10% p95
reduction after removing the heap allocation for synchronous call edges. The
remaining gap is therefore dominated by value access, JSON and dispatch work,
not the call-edge allocation alone.

A follow-up experiment attempted to skip recursive traversal for top-level scalar
and reference publications. Its first three-round run was highly noisy (native
source median 2,837 responses/s), so it was repeated under the same harness.
The repeat measured 4,644.53 responses/s, 4.098583 ms p95 and 0.210883 ms CPU
per response. These values do not establish a reproducible improvement over the
inline-call-edge checkpoint, so the fast path was removed. This negative result
shows that bypassing a leaf check is not a root-cause fix; the next value
redesign must reduce repeated traversal across aggregate boundaries and JSON
construction.

A second follow-up changed JSON array publication to an explicitly move-owned
heap entry. This removes the copy from the decoded `std::vector` into the heap
array storage while preserving the same admission, shape validation and
recursive value checks. The three-round ordinary acquisition is retained at
`docs/plan/evidence/telemetry-sustained-1791632691592605000/`. Native source
measured 4,335.67 responses/s, 4.901833 ms p95 and 0.218062 ms CPU per
response; native artifact measured 4,588.17 responses/s, 4.558333 ms p95 and
0.214199 ms CPU per response. These are worse than the preceding inline-edge
checkpoint, so the change does not explain the product gap and must not be
reported as an improvement. The result narrows the hypothesis: one aggregate
vector copy is not a dominant cost. The next investigation must measure the
number and cost of JSON node conversions, aggregate field accesses and managed
boundary crossings before changing another storage operation.

## Sampled attribution checkpoint

To choose the next owner, a five-second macOS `sample` interval was captured
inside a ten-second ordinary source-lane load. Every response remained
contract-valid, and the interval was authenticated as belonging to the loaded
server. The categorized self-observation record is retained at
`docs/plan/evidence/telemetry-sustained-1791632773609334000/round-01-source/sample-partition-component-categories.json`.
It contains 3,713 main-thread observations. The categories are mutually
exclusive call-tree self observations, not exclusive CPU durations:

| category | observations | fraction |
| --- | ---: | ---: |
| value access and validation | 609 | 16.40% |
| baseline execution | 389 | 10.48% |
| JSON codec and materialization | 309 | 8.32% |
| aggregate execution | 303 | 8.16% |
| host helper execution | 246 | 6.63% |
| heap access and validation | 200 | 5.39% |
| transport, runtime and collection remainder | 1,657 | 44.63% |

This rules out the single vector copy as the dominant explanation and points to
a wider repeated-boundary cost: value publication and validation, aggregate
execution and JSON materialization together account for 32.87% of sampled
self-observations before counting their callers. The largest remaining bucket
includes `retain_live`, event-loop/network waits, call admission and transport,
so it cannot be treated as one optimization target. The next implementation
experiment must reduce repeated checked-value traversal at the aggregate
boundary while preserving one validated ownership transition, then reacquire
the unchanged workload before making any performance claim.

### Stack record contract

The replacement record has four pieces of state:

1. the admitted function identity and its immutable frame layout;
2. the live frame storage and cursor owned by the session stack;
3. a parent edge containing the caller result slot, the frozen call-site
   identity, and the callee result shape;
4. a small phase enum (`running`, `returned`, `unwinding`) with no raw pointer
   used as the ownership authority.

Entering a direct call performs these steps in order: validate the selected
site and target against the same checked program generation; reserve the next
stack record; transfer arguments into the fresh callee frame; clear the caller
receiver; then publish the parent edge. If any step fails, the reserved record
is discarded and the caller cursor and receiver remain unchanged. Returning
validates the callee result shape, transfers the result while both frames are
live, clears the parent edge, and only then releases the callee frame. A
cancelled job walks the records from the deepest callee to the root and clears
each edge before releasing storage.

The stack record must not call host code, allocate a closure, run collection,
or suspend while it owns an in-flight synchronous edge. Those operations first
materialize an ordinary managed boundary and hand ownership back to the
session. This gives the optimizer a precise fallback point and gives the GC a
single root list to scan.

## Mature-runtime constraints used for this design

This boundary follows mechanisms that are already used in production runtimes,
while keeping VJ's checked ownership rules:

- Go keeps ordinary goroutine calls on a growable user stack and switches to a
  separate system stack only for runtime work that must not grow or be
  preempted. See the official [runtime stack and runtime engineering notes](https://go.dev/src/runtime/HACKING)
  and [stack implementation](https://go.dev/src/runtime/stack.go). VJ should
  apply the same separation:
  synchronous user calls stay in the activation stack; GC, host effects and
  suspension remain explicit runtime boundaries.
- V8's compiler has an explicit `InlineCall` reduction and records frame state
  for deoptimization rather than allocating a managed object for every
  synchronous call. See the official [V8 inlining implementation](https://chromium.googlesource.com/v8/v8/+/8cfbe0fc75a0655b2b69a02f35983b3f17a825fb/src/compiler/js-inlining.h).
  VJ's first step is stack fusion with exact checked layouts; inlining can be a
  later optimization after deoptimization and diagnostics have an owner.

These references support the design choice; they do not justify claiming a
performance gain. The gain must come from the counters and matched product
acquisition described above.

Only after those counters identify a removable majority cost should the current
boundary be replaced. The replacement must pass the existing complete static
checking, lifecycle, source/artifact and response-contract gates before another
Node comparison.

A canonical record-composition experiment then moved nonallocating
`RecordBuild` and `RecordUpdate` publication into `ComponentValueAccess`. It
consumes the frozen operation operands directly, compares graph-equivalent
shapes, stages into the destination range, and commits only after every field
is accepted. The complete three-round acquisition is retained at
`docs/plan/evidence/telemetry-sustained-1791633174779215000/`. Native source
measured 4,629.19 responses/s, 4.649375 ms p95 and 0.209185 ms CPU per response;
Node measured 27,044.77 responses/s, 1.016250 ms p95 and 0.029849 ms CPU per
response. The source ratios are 0.1712x throughput, 4.575x p95 and 7.008x CPU.
Compared with the preceding inline-call-edge checkpoint, this is not a
reproducible end-to-end improvement. It removes a per-operation allocation and
passes the complete qualification contract, but the measured gap remains in
the wider managed execution, value access and JSON boundary work. The next
experiment must therefore target a measured majority of those boundaries
rather than another isolated storage copy.

A safer JSON construction experiment then removed only the duplicate staging
walk. `ComponentJson` uses a private `ValueConstruction::write_unchecked`
entry, while `ValueConstruction::commit` still performs the authoritative
reference walk once for every construction. The complete five-round acquisition
is retained at `docs/plan/evidence/telemetry-sustained-1791633476914122000/`.
Native source measured 4,640.55 responses/s, 4.328208 ms p95 and 0.213711 ms
CPU per response; Node measured 26,585.01 responses/s, 1.027541 ms p95 and
0.030163 ms CPU per response. The source ratios are 0.1745x throughput, 4.213x
p95 and 7.082x CPU. This is within measurement noise of the preceding
checkpoint and is not a reproducible end-to-end improvement. The private
staging boundary is retained because it removes redundant work without
weakening public construction validation, but the dominant gap remains outside
this single JSON walk.

A direct canonical `VariantBuild` experiment was also tested because JsonValue
is a recursive variant. It passed all qualification cases but produced a
native source median of 4,159.64 responses/s, 5.695709 ms p95 and 0.223072 ms
CPU per response in a three-round acquisition. This regressed the preceding
cohort and was removed. The retained evidence is
`docs/plan/evidence/telemetry-sustained-1791633637876107000/`; variant
composition is not currently a validated performance direction.

## 2026-10-10 admitted operation dispatch checkpoint

The aggregate executor now exposes an admitted operation entry. The ordinary
baseline callback still performs the full identity admission once, then the
executor skips repeating owner, program, instruction, frame, and reference
owner checks for that operation. Semantic operation checks, busy-state
ownership, canonical record publication and final value validation remain in
place. This follows the mature-runtime pattern of separating admission from
execution, but it does not weaken public or cross-frame admission.

The [three-round matched acquisition](../plan/evidence/telemetry-sustained-1791633936611189000/README.md)
passed all 26 qualification cases in source, artifact and Node lanes. Native
source measured 4,661.96 responses/s, 4.030500 ms p95 and 0.212048 ms CPU per
response. Node measured 25,162.29 responses/s, 1.148333 ms p95 and 0.033413 ms
CPU per response. The source ratios are 0.1853x throughput, 3.511x p95 and
6.345x CPU. This is not a reproducible end-to-end improvement over the
preceding inline-call-edge checkpoint. Repeated identity checks are therefore
not the dominant cost; the next investigation must target the larger value,
heap, JSON and managed-boundary categories together.

## 2026-10-10 synchronous activation frame reuse checkpoint

The repeated synchronous call boundary was found to allocate a new
`ComponentFrame`, attach a new root registration, and initialize fresh storage
for every nested call. Mature runtimes reuse activation records while they are
inactive, so the C++ product now keeps detached completed synchronous frames in
an owner-thread pool keyed by the checked frame layout. Reuse reattaches the
same root node and resets activation, capture, and publication state. A frame
is returned to the pool only after its call edge is retired and all shared
owners are released; active frames are never shared.

The [three-round matched acquisition](../plan/evidence/telemetry-sustained-1791634121399250000/README.md)
passed all 26 qualification cases and all nine load lanes. Native source
measured 5,031.55 responses/s, 4.235125 ms p95 and 0.196975 ms CPU per
response. Node measured 25,773.68 responses/s, 1.054541 ms p95 and 0.031398
ms CPU per response. The source ratios are 0.1952x throughput, 4.017x p95 and
6.273x CPU. Compared with the preceding admitted-operation checkpoint, source
throughput improved 7.9% and CPU per response fell 7.1%, while p95 did not
improve reproducibly. Frame allocation and root registration are confirmed as
a real cost, but the remaining value, heap, JSON and managed-boundary work is
still larger than this optimization.

## 2026-10-10 direct synchronous argument transfer checkpoint

The general frame transfer algorithm staged every call argument and copied it a
second time to protect arbitrary overlapping phi maps. Call admission already
proves that caller and callee frames are distinct and that the callee is fresh,
so argument binding now uses direct validated slot copies. The general staged
path remains for arbitrary frame transfers and overlap-safe phi publication.

The [three-round matched acquisition](../plan/evidence/telemetry-sustained-1791634248525980000/README.md)
passed all 26 qualification cases and all nine load lanes. Native source
measured 5,075.55 responses/s, 4.213542 ms p95 and 0.195504 ms CPU per
response. Node measured 26,326.20 responses/s, 1.037541 ms p95 and 0.031022 ms
CPU per response. The source ratios are 0.1928x throughput, 4.060x p95 and
6.302x CPU. Relative to frame reuse, the change is within run-to-run
variation; it is retained for a simpler correct boundary, not counted as
performance progress.

## 2026-10-10 admitted operand slot access checkpoint

Aggregate execution now has a checked-plan operand read that indexes the
canonical frame storage directly after static CFG and owner admission. The
public frame read still verifies range and initialization, and host, JSON and
external publication paths retain full validation.

The [three-round matched acquisition](../plan/evidence/telemetry-sustained-1791634496917338000/README.md)
passed all 26 qualification cases and all nine load lanes. Native source
measured 5,131.80 responses/s, 4.053125 ms p95 and 0.192896 ms CPU per
response. Node measured 25,712.24 responses/s, 1.042458 ms p95 and 0.031104 ms
CPU per response. The source ratios are 0.1996x throughput, 3.888x p95 and
6.202x CPU. Relative to the root-slot checkpoint, the difference is within
run-to-run variation. Repeated operand range lookup is therefore not the
remaining dominant cost.

## 2026-10-10 non-owning inline call edge checkpoint

Synchronous inline calls no longer copy owning `shared_ptr` handles for their
caller, callee, checked call site and target. The active stack item and selected
activation already own those objects, so the inline edge stores raw pointers
with the same admission, return, cancellation and capture-proof checks. Heap
owning call edges remain unchanged.

The [five-round matched acquisition](../plan/evidence/telemetry-sustained-1791634754529194000/README.md)
passed all 26 qualification cases and all 15 load lanes. Native source measured
5,086.78 responses/s, 3.861292 ms p95 and 0.194751 ms CPU per response. Node
measured 26,370.48 responses/s, 1.029416 ms p95 and 0.030779 ms CPU per
response. The source ratios are 0.1929x throughput, 3.752x p95 and 6.326x CPU.
The result does not establish a reproducible gain over admitted operand slot
access; the prior three-round increase was within the five-round range. This
boundary is retained for simpler ownership, but the remaining gap is elsewhere.

## 2026-10-10 activation-object reuse experiment (removed)

A follow-up experiment pooled `ComponentActivation` objects alongside the
successful frame pool. After fixing its retired-phase invariant, it passed the
26-case semantic qualification, but the three-round acquisition measured
5,109.00 native source responses/s, 4.292500 ms p95 and 0.192202 ms CPU per
response. This was within the five-round variation of the preceding generation
and added lifecycle complexity without a reproducible gain. The activation
pool was removed; the raw evidence remains in
`docs/plan/evidence/telemetry-sustained-1791635068759079000/`.

## 2026-10-10 admitted result publication

The next measured cost was the recursive publisher used after an aggregate
operation had already passed checked-plan admission. The admitted aggregate and
projection paths now copy words directly into canonical destination slots;
public and unadmitted paths retain recursive shape and reference validation.

The five-round acquisition in
`docs/plan/evidence/telemetry-sustained-1791635269834671000/` passed all 26
qualification cases and all 15 load lanes. Source measured 5,418.88
responses/s, 3.770167 ms p95 and 0.181814 ms CPU per response. Node measured
26,496.48 responses/s, 1.028291 ms p95 and 0.030163 ms CPU per response.
Compared with the preceding inline-call generation, source throughput improved
6.5% and CPU per response fell 6.6% on the same workload. This confirms
recursive admitted publication as a real cost, but the remaining gap is still
dominated by other managed execution, value, heap, JSON and transport work.

## 2026-10-10 admitted synchronous call setup

A five-second source sample after admitted result publication showed
`ComponentExecutionSession::frame` and `ComponentCall::enter_into` among the
largest visible native frames. The synchronous checked call path now uses a
private reference-only entry for the already-owned caller, callee, site and
target. It retains frame liveness checks and argument transfer, while avoiding
repeated shared ownership and public site admission work. The public owning
path remains for non-admitted calls.

The [five-round acquisition](../plan/evidence/telemetry-sustained-1791635671109468000/README.md)
passed all 26 qualification cases and all 15 load lanes. Source measured
5,652.91 responses/s, 3.849041 ms p95 and 0.175043 ms CPU per response; Node
measured 27,196.04 responses/s, 1.005292 ms p95 and 0.029764 ms CPU per response.
The medians improved 4.3% in throughput and 3.7% in CPU versus the prior
checkpoint, but the ranges overlap. This is retained as partial progress while
call/activation setup remains a candidate cost rather than a fully isolated
root cause.

The admitted aggregate publication path is now authorized by an empty
`ComponentAdmittedExecutionKey` created only by `ComponentActivation`. This
closes the earlier public boolean trust boundary without changing the normal
path's semantics.

## 2026-10-10 admitted argument transfer result

A direct frozen-range argument transfer was tested after the reference-only
call setup path. The implementation retained owner, initialization, shape and
duplicate-destination checks while skipping repeated public range lookup.
However, the five-round acquisition measured 5,640.48 source responses/s and
0.174363 ms CPU per response, within the preceding generation's variation
(5,652.91 and 0.175043). It is retained for a simpler checked boundary, but it
is not a measured performance improvement. The next work therefore moves away
from call setup micro-optimizations and back to the larger value, JSON, heap and
execution shares in the sampled call tree.

## Post-call-setup sampled attribution

The authenticated source sample in
`docs/plan/evidence/telemetry-sustained-1791635799182983000/` contains 3,448
main-thread observations after the reference-only call setup change. The
partition is observation-based rather than CPU-duration based: other transport,
host and collection 40.17%, baseline execution 13.31%, aggregate execution
11.37%, JSON codec and materialization 10.30%, value access and validation
9.89%, host helpers 8.29% and heap access and validation 6.67%.

`ComponentCall::enter_into` is no longer a top sampled frame, while
`ComponentExecutionSession::frame` remains visible. The direct argument
transfer experiment did not move the end-to-end five-round median. The next
root-cause investigation therefore targets the larger aggregate, JSON, value
and execution shares, with frame lookup treated as a secondary allocator
question rather than another isolated micro-optimization.

## 2026-10-10 authenticated JSON array publication

The sampled JSON share exposed repeated recursive validation: `ComponentJson`
constructed every nested child through the same heap owner, then
`ComponentHeap::make_array_owned` walked the complete decoded graph again. A
private decoder-only publication entry now checks owner, shape, count and word
extent before publishing the already-decoded array. Public and native heap
callers keep the fully validating path.

The [five-round acquisition](../plan/evidence/telemetry-sustained-1791636370775671000/README.md)
passed all 26 qualification cases and all 15 load lanes. Source measured
5,799.13 responses/s, 3.613458 ms p95 and 0.170367 ms CPU per response; Node
measured 27,337.03 responses/s, 1.001667 ms p95 and 0.029888 ms CPU per response.
Compared with the preceding complete five-round generation, source throughput
improved 2.8%, CPU fell 2.3% and p95 fell 6.9%. The change is retained as
partial progress; aggregate execution and value access remain significant
shares in the sampled tree.

## Decoder publication access revalidation

The decoder-only array publication method was moved into `ComponentHeap`'s
private section after review found that the first implementation was publicly
callable. The rebuilt binary passed all 26 source/artifact/Node qualification
cases. A three-round revalidation remained consistent with the preceding JSON
five-round result (source 5,773.79 responses/s, 3.377459 ms p95 and 0.171792
ms CPU per response), so the optimization remains valid while its private
ownership boundary is now enforced by the type system.

## Admitted aggregate projection candidate (superseded)

The next audit found that admitted record, variant, and optional projections
already carried an exact checked word span into the aggregate executor, but the
projection callback still rebuilt a public `CanonicalValue`. That repeated
range, initialization, shape, and active-variant validation on every admitted
projection. The capability-gated admitted callback now publishes the selected
span directly; public and unadmitted callbacks retain defensive validation.

The first five-round measurement was later rejected during review: it did not
prove dynamic selected-child shape, overlap-safe copying, or capability-only
access. Its apparent small CPU gain is therefore not product evidence.

## Capability-safe admitted aggregate projection

The corrected implementation requires `ComponentAdmittedExecutionKey`, keeps
range, initialization, and shared-cell checks, verifies selected-child and
destination shape equivalence, checks exact span width, and uses `memmove` for
overlap safety. The [five-round acquisition](../plan/evidence/telemetry-sustained-1791636998427527000/README.md)
passed all qualification and timed lanes. Source measured 5,771.23
responses/s, 3.626542 ms p95, and 0.171066 ms CPU per valid response; Node
measured 26,953.72 responses/s, 1.022666 ms p95, and 0.030150 ms CPU. The
candidate gain disappeared after enforcing the necessary invariants, showing
that admitted projection is not the dominant root cause. Investigation returns
to the larger transport/host/collection, baseline, aggregate, JSON, value,
and heap shares in the authenticated sample.

## Final capability-safe projection boundary

The final cleanup removed the remaining public raw frame helpers and guarded
zero-width admitted publication. The [five-round acquisition](../plan/evidence/telemetry-sustained-1791637154440030000/README.md)
passed all qualification and timed lanes. Source measured 5,776.78
responses/s, 3.740208 ms p95, and 0.170008 ms CPU per valid response; Node
measured 27,062.36 responses/s, 1.011958 ms p95, and 0.030021 ms CPU. The
projection boundary is now capability-safe and overlap-safe, but the result
confirms it is not the dominant performance bottleneck. The next root-cause
work must target the larger transport/host/collection, baseline, aggregate,
JSON, value, and heap shares.

## 2026-10-10 ordinary Express source-path admission check

The historical near-parity V4 result cannot yet be replayed against the
current product with the generic HTTP benchmark. The benchmark driver still
uses the retired `vj build --opt ... --emit exe` command for its native lane,
and its ordinary source lane reaches the current full static checker before
serving a request. The source lane then rejects the imported `vj-express`
graph because the package still depends on legacy `std.net`, `std.dispatch`,
`std.array`, `std.promise`, `std.object`, and recursive `std.jsonValue`
contracts that are not part of the current C++ replacement boundary.

This is a product integration finding, not a performance result. The old V4
parity number and the current telemetry result therefore cannot be treated as
a same-workload regression. The next valid comparison requires one canonical
ordinary source path whose standard-library and host contracts pass complete
static checking, followed by the original V4 workload and the complete
telemetry workload on the same rebuilt product. Registering the retired
underscore globals in the C++ checker was considered and rejected because it
would hide the ownership boundary without providing a maintained execution
owner.

## 2026-10-10 JSON type-boundary migration

The root `stdlib/std/jsonValue.vj` was still the historical recursive union,
while the current C++ host contract authenticates a nominal recursive
`JsonValue` enum and its `JsonField` record. It has now been replaced with the
replacement enum contract. Express declarations that used the removed
`JsonValueOrNull` module alias now spell the nullable nominal type directly as
`JsonValue?`.

The ordinary Express check no longer reports an undefined `JsonValueOrNull`
type. It still fails on the separate legacy `std.net`, `std.dispatch`,
`std.array`, `std.promise`, and `std.object` owners, so this change is a type
boundary correction and not an application readiness or performance result.

## 2026-10-10 native array boundary migration

The legacy `std.array` module was another direct source of admission failure: it
published `_array_*` names even though the C++ replacement does not maintain
that owner. The module now uses VJ's native array value operations (`length`,
indexing, `append`, and explicit loops) and no longer publishes those retired
runtime globals. The Express source graph therefore loses the former array
owner diagnostics; the remaining admission owners are `std.object`,
`std.net`, `std.dispatch`, and `std.promise`. This is a semantic-boundary
migration, not a performance result. The focused `tests/bugs/testStringArrayPush.vj`
source check passes; execution still reaches the independent checked-owner
admission blocker and is not counted as a runtime pass.

## 2026-10-10 object boundary decision

`std.object` cannot be repaired by publishing another alias for the retired
`_json_object_*` names. The replacement checked CFG deliberately excludes
`Any` from native host signatures, while the current component value owner only
admits typed records, arrays, variants, strings, bytes, and nominal host
values. A facade that keeps `object`/`any` would therefore preserve the exact
architecture that made the Express graph unauditable.

The replacement has two valid owner designs: port the Express data surfaces to
the checked recursive `JsonValue` enum, or introduce a first-class checked
`DynamicObject` value with explicit ownership and host operations. The former
is the smaller coherent migration because JSON object fields already have a
finite recursive layout and an existing C++ `ComponentJson` owner. Until that
port is complete, `std.object` remains an intentionally failing legacy boundary
and no performance claim may use the Express path.

## 2026-10-10 typed JSON object API foundation

The replacement `std.json` owner now exposes typed `JsonValue` object
construction, lookup, membership, key enumeration, persistent update, and
persistent removal. These operations are implemented in the checked VJ module
using the nominal recursive enum; they do not add dynamic `Any` host calls.
The nominal `std.jsonValue` module remains type-only, so the public operations
live in `std.json`, where the compiler host already owns JSON parsing and
serialization. This foundation passes its standalone source check and is the
next migration target for Express fields currently declared as `object`.

## 2026-10-10 benchmark payload migration

The representative Express benchmark now uses the typed `std.json` object API
and constructs response payloads as `JsonValue` variants. Its three responses
preserve the previous status, item-id, and request-name semantics while
removing dynamic object mutation from the benchmark application itself. This
is a source-contract migration only: the framework import graph still fails
before application admission on the four legacy owner modules, so no load or
performance result is valid yet.

## 2026-10-10 rebuilt native-baseline telemetry replay

The current C++ native-baseline ReleaseFast product was rebuilt and qualified
against the unchanged 32-event telemetry contract. Ten alternating rounds of
source, checked artifact, and Node.js completed with all 26 qualification cases
valid and all process groups retired without force. Independent replay verified
the retained response bodies, statuses, headers, latency values, CPU derivation,
and peak RSS values.

Source medians were 5,851.83 responses/s, 3.310709 ms p95, and 0.169425 ms CPU
per valid response. Node medians were 27,798.90 responses/s, 1.005854 ms p95,
and 0.028585 ms CPU. The ratios are 0.2105x throughput, 3.291x p95, and
5.927x CPU; source peak RSS was 17.143 MiB versus Node's 87.726 MiB. The
first-valid-health proxy was 25.687 ms for source and 47.124 ms for Node; it is
not an independent listener-ready measurement.

This fresh result confirms the telemetry gap on the current product without
showing a temporal regression from D14K/V4. The next implementation boundary
remains the typed request value layout plus a continuous synchronous activation
stack. The acquisition and independent replay are retained under
`docs/plan/evidence/telemetry-sustained-1791638203924964000/`.

## 2026-10-10 native baseline dispatch audit

Source inspection of the rebuilt native baseline identifies the remaining
execution boundary precisely. The AArch64 emitter lowers scalar constants,
integer operations, local copies, function references, and admitted record
reads directly. Aggregate operations outside that scalar subset, together with
nonallocating string operations, call `synchronous_operation` once per
instruction. Allocating aggregate operations hand control back to the generic
activation loop. The callback is therefore not a source/artifact distinction;
both lanes use the same operation plan and value owner.

This explains why the artifact lane does not improve the sustained CPU result.
The next implementation is a general checked basic-block lowering boundary:
admitted nonallocating value and string operations execute as one native block
with one validated frame borrow, while allocation, host effects, suspension,
and escaping references terminate the block. The block must preserve the
existing shape, initialization, ownership, GC-root, and failure invariants.
It must be selected from checked operation facts rather than a benchmark or
module name, and it must be compared on the unchanged telemetry workload.

## 2026-10-10 batch-boundary implementation result

The first implementation of the checked block boundary adds a batch callback to
the native frame ABI. The emitter groups only adjacent nonallocating plans in the
same checked CFG block. The activation validates that the pointer range belongs
to the exact immutable operation vector, that every plan belongs to the current
function, and that every plan remains nonallocating. The synchronous owner then
executes the group under the same borrowed frame and admitted execution key.
The native caller reloads the batch length after the callback because the
callback owns all scratch registers; this is required by the AArch64 ABI.

The first qualification run caught an invalid-turn-budget failure caused by
using a caller-clobbered register after the callback. Rebuilding with the
post-call reload fixed the defect. The final qualification passed every 26
source, artifact and Node contract case, and the ten-round sustained replay
passed all 30 lanes with independent archive verification.

The replay did not produce the required performance improvement. Source CPU
was 0.169017 ms per valid response versus Node's 0.028654 ms, a 5.899x ratio;
source throughput was 0.2109x Node and p95 was 3.356x. The batch therefore
proves that callback entry is not the dominant cost. The next root-cause
boundary is the aggregate kernel itself: value range lookup, initialized-state
checks, shape traversal, and publication are repeated per operation even after
the borrow is admitted. A replacement must prebind those facts once per
checked block and publish only the block's final destinations, while retaining
root liveness and failure atomicity. No benchmark-specific exception is
permitted.


## 2026-10-10 activation-frame pool result

Completed asynchronous child frames and native callback frames now share a
layout-keyed reuse boundary. A frame is released only after its task or callback
owner has copied the returned value, so the pool does not retain active managed
roots. The first implementation exposed two ownership errors: asynchronous frames
were returned to a pool that was never consulted, and callback frames were returned
without a matching allocator. Both paths now use the same admission contract and
qualification remains 26/26.

The controlled replay did not produce a material speedup: source CPU remained
about 0.1687 ms per valid response and throughput about 5.88k responses/s. The
change is retained as a lifecycle correction, not as a performance claim. Fresh
sampling still assigns the largest category to session transport, host, and
collection work (43.1%), followed by baseline execution (14.0%), value access
and validation (12.3%), and aggregate execution (10.3%). The next design decision
concerns scheduler and validation boundaries; frame storage is no longer the
leading hypothesis for this workload.


The allocator was hardened before acceptance: a pooled callback frame must belong
to the exact binding roots and reference authority, be unattached to any activation,
call, spawn, or callback, and contain no initialized values or cells. The hardened
implementation still passed 26/26 source, artifact, and Node cases and preserved
the measured replay range.
## 2026-10-10 admitted slot access boundary

The admitted aggregate kernel now authenticates the exact frame layout and
reference owner once at its entry. Operand and result access then uses the
immutable `ValueRange` selected by the checked operation plan. The defensive
`ComponentFrame` completion path still performs its normal owner and busy
checks; only the authenticated `ComponentValueAccess` borrow uses the direct
slot form. Shared-cell ownership and per-slot initialization checks remain in
the fast accessors.

This change removes repeated range lookup from the admitted aggregate loop and
closes the previously implicit frame-identity boundary. It is not yet a
performance result. The same source, artifact, and Node qualification must be
replayed before any scoreboard value is changed.

## 2026-10-10 immutable string backing and baseline-safe scalar slices

The checked heap now stores each String as an immutable shared backing plus a
byte range and scalar count. `StringHostSliceScalars` publishes a managed range
without copying the selected bytes. The backing is pinned by the published
String entry, so collection and slot-vector growth cannot invalidate a live
slice. `StringView` has explicit copy and move operations that rebuild its view
from the retained backing rather than moving a raw pointer independently.

Scalar slices are also admitted by the checked baseline as a bounded synchronous
allocation. The admission still requires the exact function operation, frame,
reference owner, String contract, and checked execution key. Other allocating
String operations remain host boundaries. This removes the per-slice activation
handoff while retaining the existing collection boundary before each scheduler
turn.

The five-round ordinary telemetry acquisition passed all 26 qualification cases
for source, checked artifact, and Node.js. The retained evidence is
`docs/plan/evidence/telemetry-sustained-1791641625929665000/`. Median source
throughput was 5,837.37 responses/s, p95 was 3.644083 ms, and CPU was
0.169661 ms per valid response. Node medians were 27,053.36 responses/s,
1.019250 ms, and 0.030395 ms. The resulting ratios are 0.2158x throughput,
3.576x p95, and 5.583x CPU; source peak RSS was 18.75 MiB versus Node's
77.92 MiB. These results remain below the 2x acceptance gate and do not claim
mainstream parity.

The paired sampled component profile is diagnostic and excluded from scoring.
For the artifact lane, String host calls fell from 2,923,496 in the preceding
sample to 204,715 in the new sample, approximately 100 to 7 calls per valid
response. Scalar calls remain approximately 9.5 million in the new sample, and
call/return calls remain approximately 4.4 million. The next owning boundary is
therefore continuous function activation and call/return dispatch, rather than
String byte copying or collection frequency.

## 2026-10-10 synchronous call return experiment and admission repair

A candidate that bypassed the defensive `ComponentCall::finish` and
`ComponentActivation::complete_call` checks on the synchronous inline stack was
implemented and measured. Its five-round replay did not improve the workload:
source throughput was 5,696.08 responses/s, below the preceding 5,837.37
responses/s checkpoint. The candidate was removed; synchronous returns retain
the defensive lifecycle path.

The retained admitted call-entry path was then repaired for correctness. It now
rechecks the exact caller and callee layouts, signature and owner identity,
registered-frame ownership, idle roots, and fresh callee initialization before
publishing the inline edge. This is an admission invariant repair, not a
performance claim.

The repaired generation passed 26/26 qualification cases in all three lanes for
three ordinary rounds. Evidence is retained at
`docs/plan/evidence/telemetry-sustained-1791642028932895000/`. Source medians
were 5,773.98 responses/s, 3.705959 ms p95, and 0.171627 ms CPU per valid
response. Node medians were 27,318.43 responses/s, 1.010458 ms p95, and
0.030037 ms CPU. Ratios are 0.2114x throughput, 3.667x p95, and 5.711x CPU.
This replay confirms the string intervention remains correct but the mainstream
performance gate remains open.

## 2026-10-10 baseline allocation handoff and inline-edge ownership repair

Baseline-safe scalar String slices now perform an admission readiness check
before publishing a managed heap entry. The check observes allocation debt and
available heap entries; when collection or capacity work is due, the baseline
returns a handoff and the normal session boundary performs collection before
retrying the allocating host operation. This closes the previous path in which
one native baseline turn could publish multiple slices without the scheduler's
allocation gate.

The admitted inline call entry is now restricted to the execution-session
friend boundary. The public owning call API remains available, while the
reference-only inline edge cannot be requested by an unrelated caller after
its frames, site, or target have been released. A null callee is rejected
before admission.

The ReleaseFast C++ product rebuilt successfully, `git diff --check` passed,
and the repository-wide debug test command passed after restoring the missing
crypto facade sources in `vj-cpp-frontend-test`. The earlier linker failure was
caused by that test target compiling `crypto_jwt.cpp` without its public
`crypto.cpp` implementation boundary; it was a test-graph defect, not a
runtime workaround. The full test run now includes the checked C++ type-graph
and source-session suites.

## 2026-10-10 direct forwarding elimination candidate

The checked source admission pass previously folded a transparent wrapper only
when its final operation was a host call. A wrapper that returned an ordinary
synchronous VJ function still created a separate activation at every caller.
That left a generic call boundary in place even though the wrapper had no
branch, capture, mutation, conversion, suspension, or observable work of its
own.

The forwarding proof now also terminates at a non-forwarding direct language
body. The wrapper is replaced at its direct callers with the authenticated
terminal direct target, while the terminal body keeps its own frame, root
liveness, error, and collection boundary. Recursive cycles, asynchronous
bodies, indirect calls, closures, aggregate copies, and dynamic function
identities remain outside the proof. The rewrite runs before component plans
are frozen and remains idempotent on an already admitted artifact.

The focused structural test passed, including a wrapper-to-language-body case,
cycle rejection, dynamic-target rejection, and idempotence. A complete
`test-cpp-frontend` run still stops at the existing
`function_count == 3` assertion in `tests/ir/test_cpp_checked_type_graph.cpp`;
that failure occurs outside this transformation and is retained as an explicit
test blocker rather than being attributed to the candidate.

The ReleaseFast product was rebuilt and replayed through the ordinary telemetry
source, artifact, and Node lanes for one five-second round with 16 concurrent
clients. All response bodies and required headers validated. The source lane
measured 5,725.95 responses/s, 3.890083 ms p95, and 0.1725386 ms CPU per valid
response. The artifact lane measured 5,849.29 responses/s, 3.372916 ms p95,
and 0.1698974 ms CPU. Node measured 27,358.21 responses/s, 1.004584 ms p95,
and 0.0296794 ms CPU. Relative to the preceding two-round source range of
5,862.83--5,903.08 responses/s and 0.1683436--0.1689785 ms CPU, this candidate
has no measured performance improvement. It is retained as a correctness-safe
compiler improvement, but it does not explain the dominant telemetry gap.

The next design boundary is therefore the broader checked synchronous leaf
inliner: clone only bounded, non-capturing, synchronous scalar/record bodies
into the caller's admitted SSA, with explicit growth budgets and a second full
admission pass. This is required to remove the remaining activation and
call/return cost; the forwarding-only candidate was deliberately kept small so
its null result cannot be mistaken for progress toward Node-class throughput.

## Correction: direct forwarding candidate requalified after review

The first forwarding replay above is invalid as performance evidence because its
implementation reused `left = 0` for a direct call, which is not an authenticated
FunctionId operand. That generation is rejected and must not be used for any
score or comparison.

The corrected implementation only rewrites a direct wrapper when the caller
already contains an authenticated FunctionId SSA for the terminal target; it
otherwise leaves the call unchanged. The focused test now covers both cases
with matching two-argument signatures. The corrected ReleaseFast product was
rebuilt and replayed through the same ordinary one-round telemetry contract.
All response bodies and required headers validated. Source measured 5,677.34
responses/s, 4.038167 ms p95, and 0.1716199 ms CPU per response; the checked
artifact measured 5,930.06 responses/s, 3.311292 ms p95, and 0.1675111 ms CPU;
Node measured 26,966.07 responses/s, 1.022584 ms p95, and 0.0306181 ms CPU.
The record is diagnostic only and retained at
`docs/plan/evidence/telemetry-sustained-1791643242826082000/`.

## Final corrected generation after async-target guard

The final source generation adds an explicit synchronous-target check to the
forwarding rewrite and keeps async terminal bodies on their spawn boundary. The
ReleaseFast build and focused structural test passed. A fresh one-round ordinary
replay passed complete response validation in all lanes. Source measured
5,957.35 responses/s, 3.484625 ms p95, and 0.1663765 ms CPU per response;
artifact measured 6,012.54 responses/s, 3.657666 ms p95, and 0.1635309 ms;
Node measured 26,680.33 responses/s, 1.016083 ms p95, and 0.0298251 ms. The
single round is diagnostic and cannot establish a stable gain; it remains far
from the Node-class threshold. Evidence is retained at
`docs/plan/evidence/telemetry-sustained-1791643333866863000/`.

## Final dominance-safe requalification

The forwarding candidate now selects a terminal FunctionId only when its
admitted definition is in the same CFG block and precedes the call. A later
same-block definition is rejected; this prevents a rewrite from introducing a
non-dominating SSA use. ReleaseFast rebuild and focused tests passed. The fresh
one-round replay passed complete response validation: source 5,792.58
responses/s, 3.592875 ms p95, 0.1709638 ms CPU; artifact 5,921.07 responses/s,
3.375875 ms p95, 0.1675014 ms CPU; Node 27,202.24 responses/s, 1.014000 ms
p95, 0.0303617 ms CPU. Evidence is retained at
`docs/plan/evidence/telemetry-sustained-1791643447380630000/`. This remains a
short diagnostic, not stable acceptance evidence, and shows no material change
to the dominant activation/call-return gap.

## 2026-10-10 bounded checked leaf inlining implementation

The next compiler boundary is now implemented as a proof-oriented leaf
inliner. It only considers synchronous one-block functions whose instructions
are bounded to pure scalar constants, parameter loads, integer arithmetic and
comparisons, boolean operations, and a return. Calls, branches, captures,
aggregates, strings, host operations, globals, and suspension remain explicit
activation boundaries. A direct call is rewritten only when its FunctionId is
authenticated in the same CFG block before the call. The rewrite allocates
fresh caller SSA values, preserves the call result identity, updates block
offsets, enforces a small body and growth budget, and is followed by full
program re-admission.

The standalone structural test passed after adding parameter-backed caller
values, rejection of non-scalar bodies, dominance checks, repeated-fold
idempotence, and integer growth guards. The forwarding structural test also
passed. The ReleaseFast C++ product rebuilt successfully and `git diff --check`
passed. A complete product benchmark has not yet been run against this exact
generation, so its performance effect is currently unknown and no throughput
improvement is claimed. The next acceptance step is an ordinary source,
artifact, and Node replay with fresh product identities, followed by a stable
multi-round comparison.

The fresh two-round replay is retained at
`docs/plan/evidence/telemetry-sustained-1791643875523333000/`. Every lane
validated the response body and required headers in every round. Median results
for this exact generation were:

| Lane | Throughput | p95 latency | CPU per valid response | Peak RSS |
| --- | ---: | ---: | ---: | ---: |
| VJ source | 5,850.21 req/s | 3.912479 ms | 0.168080 ms | 18.91 MiB |
| VJ artifact | 5,934.19 req/s | 3.369021 ms | 0.167151 ms | 15.16 MiB |
| Node | 26,610.47 req/s | 1.025938 ms | 0.030046 ms | 79.20 MiB |

Relative to Node, source throughput is 0.2198x, p95 is 3.814x, CPU is
5.594x, and RSS is 0.239x. The artifact lane is 0.2230x, 3.284x, 5.563x,
and 0.191x respectively. This correctly measured result shows no material
improvement from the leaf candidate yet; the activation and scalar execution
boundary remains the dominant unresolved cost. The candidate is therefore
retained as a verified structural step, not as performance progress.

After the callee-plan invalidation fix, the exact rebuilt product was replayed
again for two ordinary five-second rounds. Evidence is retained at
`docs/plan/evidence/telemetry-sustained-1791644019894245000/`; all responses and
required headers validated in every lane. Median results were:

| Lane | Throughput | p95 latency | CPU per valid response | Peak RSS |
| --- | ---: | ---: | ---: | ---: |
| VJ source | 5,799.49 req/s | 3.722875 ms | 0.169782 ms | 18.66 MiB |
| VJ artifact | 5,878.55 req/s | 3.642854 ms | 0.167096 ms | 15.46 MiB |
| Node | 26,906.85 req/s | 1.021605 ms | 0.030798 ms | 78.14 MiB |

Relative to Node, source throughput is 0.2155x, p95 is 3.644x, CPU is
5.513x, and RSS is 0.239x. Artifact throughput is 0.2185x, p95 is 3.566x,
CPU is 5.426x, and RSS is 0.198x. The result confirms that this bounded leaf
candidate does not reach the dominant request path; the next work must target
the broader activation, scheduler, and JSON/aggregate execution design rather
than adding more leaf cases.

## 2026-10-10 frame-pool intervention and owner selection

The ordinary frame pool was changed from a single linear vector to buckets keyed
by the admitted `ComponentFrameLayout`. The ReleaseFast product rebuilt
successfully, and a fresh two-round, five-second, concurrency-16 acquisition
used the unchanged telemetry aggregate source, artifact, Node version, request
corpus and response contract. All six lanes produced independently validated
responses.

Median results were:

| Lane | Throughput | p95 latency | CPU per valid response | Peak RSS |
| --- | ---: | ---: | ---: | ---: |
| VJ source | 5,844.48 req/s | 3.688458 ms | 0.168571 ms | 18.67 MiB |
| VJ artifact | 5,876.29 req/s | 3.854959 ms | 0.168521 ms | 15.16 MiB |
| Node | 26,538.13 req/s | 1.034667 ms | 0.030295 ms | 78.94 MiB |

The source lane is 4.54x behind Node in throughput, 3.57x higher in p95 and
5.56x higher in CPU per valid response. Compared with the preceding exact
generation, the frame-pool change is a small movement and does not explain or
remove the gap. Further lookup tuning in the old pool is therefore rejected as
the main intervention.

The ordinary HTTP product still runs through `ComponentExecutionSession`, which
creates and retires split `ComponentFrame`, `RegisteredComponentFrame`,
`ComponentCall` and `ComponentActivation` ownership for managed calls. The
replacement `ComponentJobFrames` and `ComponentJobScheduler` already express a
single job-owned stack and generation-based frame handles, but they are still
internal foundations and are not the product execution owner. This is the
architectural boundary that explains why local old-frame changes do not move the
complete workload. The next work is to integrate the job-owned owner through
host effects, callbacks, results and root enumeration, then retire the old
owner after semantic gates and the unchanged benchmark pass.

Evidence: [completed frame-pool acquisition](../plan/evidence/telemetry-sustained-1791644631534555000/acquisition.json).

The next owner migration now has a tested seam: `ComponentHostExecutor::complete_job_effect`
accepts the job-owned lexical borrow directly for synchronous stdout and String
hosts. This removes the need to manufacture a legacy activation for those
boundaries. Synchronous clock reads and process-environment operations now use
the same boundary; environment values are transactionally rooted by the host
service and copied into the job borrow. JSON parse/stringify/validation now use
the same owner-neutral publication path. It is not yet selected by
`ComponentProductSession`, and the remaining asynchronous host services still
require explicit scheduler publication contracts. Filesystem submissions now
publish admitted Task handles through this boundary; the scheduler still owns
notification, cancellation and result settlement. Database submissions now use
the same host transaction and publication contract.

## New scheduler root admission — tested boundary, 2026-10-10

The job-owned scheduler now has a root submission boundary for asynchronous external producers. It publishes arguments directly into the typed job frame, creates the canonical pending `Task`, and owns settlement through the existing queue lifecycle. A focused regression executes and completes a root function without constructing a registered activation or callback event. This removes one prerequisite for the HTTP migration, but it is not itself a production-path change; the HTTP service and product session still require an explicit integration and an equivalent benchmark before any performance claim.

The root admission seam now authenticates both direct function values and environment-backed closure values. This removes the need for an activation adapter when a handler is a closure, but it does not yet prove production HTTP parity. The remaining integration must bind module state, host operations, environment roots, and scheduler collection into the product owner before sustained-load measurement.

The old session collector now has an explicit external scheduler root seam. This prevents a future HTTP migration from silently collecting request frames or their Task results as unreachable. The seam has compiled session, HTTP, and product-session coverage; no sustained benchmark result is attributed to it.

## Current component-runtime Blog diagnostic (2026-10-11)

A manual five-second `sample` capture was taken while the ordinary checked-program
Blog API served 20,000 validated public-read responses at concurrency 16. The
run reported 3,320 ms process CPU, 0.166 ms CPU per validated response and
6,160.6 responses per second. The capture contained 1,542 main-thread
observations and is retained at
`docs/plan/evidence/blog-sample-20261011071733/`.

This capture is diagnostic only: its sampling interval was not authenticated by
the structured telemetry acquisition driver and it is excluded from acceptance.
Its broad observational partition was transport/host/collection remainder
43.19%, host helper execution 27.04%, value access and validation 11.74%,
baseline execution 7.39%, aggregate execution 4.41%, heap access and
validation 5.12%, and JSON codec/materialization 1.10%. Blocking kernel frames
are included in the broad categories, so these fractions are not exclusive CPU
time.

The current result changes the investigation priority. JSON materialization is
not the dominant observed bucket in this Blog workload. The largest VJ-owned
frames are repeated scheduler/frame advancement, host helper calls, value
publication/validation and database dispatch; the next qualified acquisition
must separate transport wait from active CPU and attribute database work on the
component owner. The existing `DatabaseTaskTimeline` is owned by the retired
`DatabaseTaskService` path and is not emitted by `ComponentDatabaseService` /
`NativeDatabaseOperations`, so its absence is a diagnostic coverage gap rather
than evidence that SQLite is cheap.

## Root completion fusion and product revalidation (2026-10-11)

The component scheduler now completes a product root in the same execution turn
as its terminal `Return` boundary. The product pump receives one explicit
finished step and performs terminal notification exactly once; test schedulers
retain the explicit return boundary for failure and lifecycle coverage. This
removes the product-only return-to-pump-finish handoff instead of adding another
selector or compatibility path.

The guarded component test suite passed after this change. The maintained HTTP
cutover gate also passed, covering source/program JSON, invalid input, route
errors, shutdown, asynchronous dispatch, negative handler contracts and
middleware. The VJ Blog local GA gate passed again, including native build,
release boundary, client build, clean runtime, schema lifecycle, publish worker
and loop, host effects, real HTTP API, JWT/security, and Linux-container checks.
These are correctness and product-routing results; no performance improvement
is claimed until the same ordinary source and artifact lanes are re-measured
with the full equivalence contract.

## Component-runtime phase profile (2026-10-11)

The opt-in component profile is now wired to `ComponentJobRuntime`; the previous
profile environment variables were inert on this product path. A diagnostic
run served 5,000 validated Blog responses at concurrency 16 and recorded
245,497 scheduler dispatch scopes (49.099 per response) and 195,438 typed
boundary scopes (39.088 per response). Sampled inclusive thread CPU was
0.089434 ms per response for dispatch and 0.038043 ms per response for
boundary completion. Boundary time is nested inside dispatch and must not be
added to it. The process reported 0.156 ms CPU per response in this run; the
profile run is diagnostic and its timing overhead excludes it from acceptance.

The retained records are in
`docs/plan/evidence/blog-cost-profile-20261011072023/`. This is the first
current component-runtime evidence that quantifies the frequency of the
scheduler/boundary protocol. It moves the primary design target above the
SQLite implementation: one public request repeatedly re-enters the generic
scheduler and typed publication boundary. The replacement should therefore
create a checked synchronous execution region that can run a sequence of
non-suspending operations in one scheduler turn, and should batch a typed host
operation's input/output publication before returning to the scheduler. The
region must stop at await, host I/O, allocation requiring collection, indirect
or escaping calls, and failure; those boundaries retain the existing ownership
and cancellation rules.

## Host-boundary split (2026-10-11)

The diagnostic profile was refined to classify the component boundary by admitted
host module. In a 5,000-response Blog run at concurrency 16 it recorded:

| phase | calls per response | sampled inclusive CPU ms per response |
| --- | ---: | ---: |
| dispatch | 49.099 | 0.104930 |
| boundary completion | 39.088 | 0.048606 |
| filesystem | 1.670 | 0.021887 |
| other host | 21.381 | 0.007894 |
| string/bytes/url/plain host | 12.362 | 0.004144 |
| database | 1.335 | 0.002328 |
| crypto | 1.001 | 0.001821 |
| JSON host | 1.001 | 0.002446 |

The phase values are inclusive and overlap: boundary is nested in dispatch, and
host phases are nested in boundary. They are diagnostic values, not additive
CPU totals. The result rules out a database-only explanation for the current
Blog cost. The largest measurable cost is the generic dispatch protocol itself,
with filesystem host work the largest individual host category. The next
replacement should reduce scheduler re-entry and make synchronous host effects
explicitly distinguishable from suspendable effects; changing SQLite alone
would not target the measured cost.


## Inline host boundary follow-up (2026-10-11)

Filesystem and scalar clock operations used by the representative health path
now execute through an inline host boundary owned by the component job frame.
Root and child jobs receive the same host owner, and only admitted
non-allocating operations are eligible for this path. The retained diagnostic
acquisition in
`docs/plan/evidence/blog-inline-host-profile-20261011072532/` validated 5,000
ordinary checked-program responses at concurrency 16 with clean shutdown.
Filesystem calls remained 1,671, matching the workload's four directory checks
per request, while generic boundary calls fell from 195,438 to 188,757. This
confirms removal of the generic boundary for those operations; it is diagnostic
evidence and does not establish product-level performance acceptance.


## Scalar inline follow-up (2026-10-11)

The inline boundary was extended to admitted non-allocating scalar String,
Bytes, integer, and cryptographic verification operations. Correctness gates
remained green, but the diagnostic acquisition in
`docs/plan/evidence/blog-inline-scalar-crypto-profile-20261011072812/` recorded
185,421 generic boundary calls for 5,000 responses, unchanged from the prior
scalar profile. This extension is therefore not treated as a performance
result. The remaining cost must be attributed by host identity and frame
transition before another operation is moved across the boundary.


## Host identity attribution (2026-10-11)

The remaining generic boundary was attributed by compiler-published host identity
rather than by broad phase labels. In the retained 5,000-response diagnostic
acquisition at concurrency 16, the largest repeated allocating operations were
String lower-case (identity 14: 20,023 calls), String concat (identity 7: 18,368),
String split (identity 21: 10,050), and database query (identity 47: 6,673).
These calls are semantically part of the ordinary health workload; removing them
from the workload would invalidate the comparison. The result identifies the
actual architectural bottleneck: an allocating operation returns to the generic
scheduler boundary after each call. The next design must execute a sequence of
allocating operations inside one GC-safe frame turn, with the frame and all
intermediate values rooted during collection and a retry boundary only when an
allocation actually requires collection.


## Coalesced allocating execution turn (2026-10-11)

The first implementation of the allocating execution-turn design is now on the
ordinary component product pump. The scheduler accepts an effect callback and
consumes completed effects while the same job remains in its Running slot; the
pump returns only when an operation suspends, creates an async child, or fails.
Collection-sensitive allocation checkpoints still have an explicit retry
boundary and are not silently bypassed. HTTP cutover and Blog host-effects
gates pass after the change.

A diagnostic acquisition at 5,000 validated Blog responses and concurrency 16
recorded 66,758 dispatch scopes and zero generic boundary scopes, versus
235,480 dispatch scopes and 185,421 generic boundary scopes in the immediately
preceding scalar-inline profile. The result confirms that repeated scheduler
re-entry was the dominant measured boundary cost. It is not itself a final
performance claim; the refreshed 10-pair Node comparisons are retained in the
baseline evidence directory and still leave broader language acceptance open.

## Product quantum attribution and correction (2026-10-11)

The next diagnostic split the remaining dispatch scopes by boundary action. The
5,000-response checked-program Blog run at concurrency 16 recorded 66,758
boundaries: 26,704 `Yield`, 18,354 `Await`, and 21,700 `Return`; no generic
`Effect` boundary remained. `Yield` consumed 6,836,224 scheduler steps in
total, or 255.8 steps per occurrence, with a maximum of 256. This identifies
the fixed product quantum as the source of the remaining yield churn rather
than a host operation or database wait.

The maintained product pump previously passed a 256-instruction quantum to
every product turn. It now uses the explicit `ComponentJobRuntime::product_quantum`
of 4,096 instructions. Scheduler tests and callers can still pass a smaller
quantum when they need deterministic fairness or suspension coverage. The
same workload then recorded zero `Yield` boundaries, while the semantic
`Await` and `Return` boundaries remained. HTTP cutover and host-effects
correctness gates passed after the change. The before/after diagnostic records
are retained in `blog-boundary-step-profile-20261011073844/` and
`blog-boundary-quantum4096-profile-20261011073947/`.

This is a root-cause correction to product scheduling, not a final Node
performance result. The remaining approximately eight semantic boundaries per
response require a separate async-frame and continuation design review; they
must not be hidden by increasing the quantum further.

## Async boundary ownership attribution (2026-10-11)

The post-quantum diagnostic also recorded boundary counts by admitted function.
The largest owners were `applyApiPolicies` (5,004 Await and 5,004 Return),
`dispatch` (5,004 Await and 5,004 Return), `healthResponse` (3,338 Await and
1,669 Return), the generated response lambda (5,004 Return), `queryPage`
(1,668 Await and 1,668 Return), `handlePosts` (1,668 Await and 1,668 Return),
and `handleMetadata` (1,667 Await and 1,667 Return). These are language-level
async wrappers and route handlers, not database or filesystem host identities.

The next architectural target is therefore the async frame and continuation
model: a fulfilled child continuation should resume the waiting parent inside
the same scheduler turn when ownership and rooting permit it, while a real
external wait must still publish one notification and preserve cancellation.
The evidence does not justify removing `await` semantics or flattening user
functions in the compiler. It identifies the repeated async wrapper frame
transitions as the remaining product-wide cost.

## Ready-Task continuation check (2026-10-11)

The product runtime now has an explicit fast path for an `Await` whose Task is
already fulfilled: it publishes the result in the current frame and skips a
notification and Waiting transition. The 5,000-response Blog diagnostic still
recorded 18,354 Await and 21,700 Return boundaries, so the representative
requests are reaching `Await` while their child Tasks are still Pending. The
fast path is correct and remains useful for other workloads, but it does not
address this workload's dominant case.

The next root cause is therefore async child admission itself. A direct async
child is currently published as a separate Ready scheduler slot; the parent
then suspends and is resumed only after the child is pumped. The required
redesign is to run an admitted child inline until its first real external
suspension or completion, preserving separate slot ownership and collection
roots. Increasing the quantum further would not remove these semantic
transitions.

## Inline async child queue-state correction (2026-10-11)

The first product request after enabling inline async child execution exposed a
scheduler state-transition defect. `commit_slot` correctly publishes a child
in `Ready` and enqueues it for the ordinary pump, but the inline path called
the running-only `advance_impl` before consuming that queue entry. The request
therefore failed with a stale identity diagnostic even though the generation
was current; the slot was `Ready` while advancement required `Running`.

The owner fix is in the scheduler boundary: inline execution authenticates the
committed child, unlinks its ready-queue entry, transitions it to `Running`,
and only then enters nested advancement. This preserves one queue ownership
rule for both ordinary and coalesced execution. The release build, full guarded
test suite, representative HTTP cutover gate, and VJ Blog GA gate pass after
the correction. No performance score is claimed by this correctness fix.

## Inline async child diagnostic result (2026-10-11)

The corrected inline path was exercised through ordinary checked-program
`vj run vjblog/api.vj` with 5,000 populated public-read responses at concurrency
16. All response bodies and headers were validated and shutdown was clean. The
profile recorded 1,673 `Await` boundaries, down from 18,354 in the preceding
ready-await diagnostic for the same workload, while `Return` boundaries stayed
at 21,700. This confirms that the dominant await boundary family was caused by
separate async child scheduling rather than an already-completed Task lookup.
The run is diagnostic only; it contains no Node comparison and no acceptance
score.
