# C++ Lambda Body Validation and Five-Strategy Results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented and verified for the stated checking boundary. This is a
correctness repair and a fresh performance checkpoint, not a demonstrated speedup.
The mainstream-language goal remains incomplete. Rust sources were not changed.

## Owning defect and repair

`type_check_lambda` treated a published inferred signature as proof of completed
validation, checked only defaults, and returned without checking the body. The
retained pre-repair typed binary accepts invalid expression and block lambdas in
uncalled functions, including an imported uncalled function. Each invalid program
then executes `main` and creates the test directory. The repaired product rejects
all three before execution, and creates no directory. A valid entry-point control
still creates the same directory. See the
[before/after boundary evidence](../plan/evidence/cpp-lambda-validation-before-after-boundary-2026-10-02.json).

The checker now uses inferred signatures for contextual parameter and return
types while always validating bodies. Block lambdas have their own function
context; lambda control flow cannot break or continue an enclosing function's
loop. Enclosing contexts are restored. Known concrete nonvoid signatures require
returns, and incompatible expression/block returns are diagnosed.

This change removes the incorrect early-return boundary; it does not replace
the generic IR producer or eliminate duplicate semantic ownership. A completed
checked-body fact must remain distinct from an inferred type in the replacement.

## Correctness acceptance

- Debug and ReleaseFast: 29 strict lambda semantic tests and 11 assertion-based
  type-system tests pass. Eight new semantic tests cover uncalled expression and
  block bodies, contextual parameters, nested return contexts, loop isolation,
  missing returns, and preassigned incompatible expression/block signatures.
- Five ReleaseFast flags build separately and pass 55 ordinary-command checks:
  15 negative checks reject before entry-point side effects, and 40 positive
  checks preserve contextual captures, entry effects, and existing import,
  closure, alias, reexport, and diamond behavior.
- Scoped C++ review found the missing-return gap in the first revision; it was
  repaired and directly tested. The final scoped review reported no blocker.
- The independent type-system fixture crashed in ReleaseFast because
  `assert(type_context_init(...))` removed initialization together with its test
  oracle. Assertions now remain enabled in that fixture in every profile.
- An outdated lambda fixture used `i32`, which this checker does not resolve as
  the current integer type; it now exercises the supported `int` contract.
- The legacy advanced-context suite reports 12 passes, but several tests tolerate
  parser failure. Its pass count is not evidence for unsupported syntax coverage.

Initial stdout-marker probes failed at backend binding, so they were replaced by
an actual filesystem side effect with a passing positive control. The separate
`std.io.print` binding failure remains an unaccepted runtime feature; these
negative tests do not establish that feature's implementation.

[All 55 ordinary-command observations](../plan/evidence/cpp-lambda-validation-correctness-2026-10-02.json).

## Equivalent measured workload

Each strategy uses ordinary `vj run vjblog/api.vj`, ReleaseFast, cold source,
the same populated response-contract-v2 dataset, 19 public-read paths,
concurrency 16, and HTTP keep-alive. Each path receives one validated warmup
request after readiness. Ten alternating VJ/Node pairs per flag then issue
10,000 measured requests per runtime. All 1,000,000 measured responses pass
status, content, and relevant header validation. No prepared path or diagnostic
logging is used in these performance runs.

Environment: Apple M4, macOS ARM64, Node v24.14.1. Exact revision, dirty-worktree
source hashes, compiler hashes, build identities, workloads, observations,
absolute ranges, bootstrap intervals, and qualification are retained in the
[stage evidence](../plan/evidence/cpp-lambda-validation-stage-2026-10-02.json).
Ratios below are medians of paired VJ/Node ratios, not ratios of absolute medians.
Intervals use the harness's deterministic 95% percentile bootstrap. RSS is end
memory, not peak memory. Native CPU and AOT p95 are unstable at the threshold;
they are not accepted as passes.

| Build flag | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS | Outstanding sampled gates |
|---|---:|---:|---:|---:|---:|---:|---|
| cpp-native-baseline | 1.500 | 1.432 | 0.663 | 1.731 | 2.053 | 1.339 | cpuMsPerValidatedResponse (Unstable) |
| cpp-typed-slot-interpreter | 1.329 | 1.265 | 0.679 | 1.729 | 1.675 | 0.928 | None in this sample |
| cpp-tiered-jit | 1.523 | 1.443 | 0.634 | 1.842 | 3.185 | 1.464 | cpuMsPerValidatedResponse (Fail) |
| cpp-trace-jit | 1.553 | 1.531 | 0.382 | 3.019 | 2.729 | 1.092 | throughputRequestsPerSecond (Fail), latencyP95Ms (Fail), cpuMsPerValidatedResponse (Fail) |
| cpp-whole-program-aot | 1.505 | 1.435 | 0.591 | 1.961 | 3.384 | 1.519 | latencyP95Ms (Unstable), cpuMsPerValidatedResponse (Fail) |

## Absolute results and paired uncertainty

### `cpp-native-baseline`

| Metric | VJ median | Node median | VJ/Node | Paired 95% interval | Gate |
|---|---:|---:|---:|---:|---|
| timeToReadyMs | 98.684313 | 66.376854 | 1.500373 | 1.413267–1.845986 | Pass |
| timeToAllPathsReadyMs | 106.010396 | 73.817000 | 1.432237 | 1.356597–1.726260 | Pass |
| throughputRequestsPerSecond | 9644.150432 | 14901.142422 | 0.663118 | 0.619841–0.671879 | Pass |
| latencyP95Ms | 3.211895 | 1.817458 | 1.731419 | 1.691686–1.835532 | Pass |
| cpuMsPerValidatedResponse | 0.158000 | 0.076000 | 2.052632 | 2.000000–2.144737 | Unstable |
| rssBytesAtEnd | 130220032.000000 | 97460224.000000 | 1.338947 | 1.332523–1.401444 | Pass |

### `cpp-typed-slot-interpreter`

| Metric | VJ median | Node median | VJ/Node | Paired 95% interval | Gate |
|---|---:|---:|---:|---:|---|
| timeToReadyMs | 80.787688 | 60.979084 | 1.329499 | 1.279397–1.342043 | Pass |
| timeToAllPathsReadyMs | 86.233271 | 68.272583 | 1.264679 | 1.218040–1.282667 | Pass |
| throughputRequestsPerSecond | 10058.841515 | 14851.586718 | 0.679054 | 0.667846–0.685577 | Pass |
| latencyP95Ms | 3.163083 | 1.822855 | 1.729183 | 1.719148–1.751930 | Pass |
| cpuMsPerValidatedResponse | 0.128000 | 0.077000 | 1.675439 | 1.658092–1.706667 | Pass |
| rssBytesAtEnd | 88522752.000000 | 95428608.000000 | 0.927888 | 0.905256–0.950834 | Pass |

### `cpp-tiered-jit`

| Metric | VJ median | Node median | VJ/Node | Paired 95% interval | Gate |
|---|---:|---:|---:|---:|---|
| timeToReadyMs | 92.602354 | 61.098500 | 1.523435 | 1.469150–1.539831 | Pass |
| timeToAllPathsReadyMs | 98.394458 | 68.670709 | 1.443463 | 1.397624–1.464618 | Pass |
| throughputRequestsPerSecond | 9458.993418 | 14970.734401 | 0.633512 | 0.629879–0.643188 | Pass |
| latencyP95Ms | 3.354250 | 1.810396 | 1.842099 | 1.792240–1.884926 | Pass |
| cpuMsPerValidatedResponse | 0.241500 | 0.075500 | 3.185351 | 3.149123–3.203947 | Fail |
| rssBytesAtEnd | 142016512.000000 | 97394688.000000 | 1.464261 | 1.457482–1.496833 | Pass |

### `cpp-trace-jit`

| Metric | VJ median | Node median | VJ/Node | Paired 95% interval | Gate |
|---|---:|---:|---:|---:|---|
| timeToReadyMs | 93.454500 | 60.793125 | 1.553439 | 1.519614–1.602896 | Pass |
| timeToAllPathsReadyMs | 103.319396 | 67.954312 | 1.531394 | 1.503790–1.571659 | Pass |
| throughputRequestsPerSecond | 5758.460077 | 15053.476166 | 0.381817 | 0.380180–0.385389 | Fail |
| latencyP95Ms | 5.434167 | 1.806750 | 3.018710 | 2.985066–3.029917 | Fail |
| cpuMsPerValidatedResponse | 0.206000 | 0.076000 | 2.728509 | 2.710526–2.746667 | Fail |
| rssBytesAtEnd | 106135552.000000 | 97239040.000000 | 1.091577 | 1.086657–1.118738 | Pass |

### `cpp-whole-program-aot`

| Metric | VJ median | Node median | VJ/Node | Paired 95% interval | Gate |
|---|---:|---:|---:|---:|---|
| timeToReadyMs | 92.433897 | 63.354792 | 1.505461 | 1.390197–1.544232 | Pass |
| timeToAllPathsReadyMs | 99.456229 | 70.702104 | 1.435098 | 1.344145–1.497386 | Pass |
| throughputRequestsPerSecond | 8813.750750 | 14990.820847 | 0.590630 | 0.570505–0.595408 | Pass |
| latencyP95Ms | 3.533375 | 1.809125 | 1.960981 | 1.919657–2.037181 | Unstable |
| cpuMsPerValidatedResponse | 0.257000 | 0.075500 | 3.384211 | 3.355263–3.510721 | Fail |
| rssBytesAtEnd | 148406272.000000 | 97361920.000000 | 1.519348 | 1.516347–1.532715 | Pass |

## Complete semantic diagnostic and next ownership boundary

Three additional ordinary typed runs each validate all 19 paths and retain
complete 180,604-byte stderr logs, avoiding the benchmark harness's 20,000-byte
output tail. Each records 693 top-level collection operations and 693 TypeChecker
declaration dispatches across the entry and dependency graph. The summed
collection intervals are 0.900–0.992 ms; TypeChecker dispatch intervals are
2.404–2.545 ms. These are instrumented operation subsets, not total semantic
phase costs. The dispatch timer starts after `semantic_validate_decl` and
excludes listener checks and checker setup. Type resolution and other promotion
work are not separately accounted for by these logs.

Graph preparation records 51 imported modules and 168 raw import-resolution
calls. The heavily logged promotion interval is 20.140–20.402 ms, nested inside
33.102–33.946 ms of graph preparation. Neither interval may be added to enclosing
semantic time. Per-declaration logging changes cost, so comparison to older,
differently instrumented 30–31 ms traces is not a causal repair-cost estimate.
The 0.001 ms formatting resolution also limits sums of small operations.

[Complete diagnostic, traces, counts, and limitations](../plan/evidence/cpp-lambda-validation-complete-semantic-profile-2026-10-02.json).

The next startup decision needs complete pass and publication attribution,
including type resolution, semantic-only validation, and module state setup.
The checked-program replacement must publish completed-body status and canonical
resolution facts before removing resolver/IR consumers. Current 16–17 ms generic
IR time cannot be treated as entirely removable: equivalent executable data must
still be constructed. The direct checked-CFG producer remains unimplemented.

## Scope limits and remaining gaps

This turn establishes a checking repair and current sampled comparisons. No
controlled before/after performance experiment establishes a speedup or cost
increase from the repair. Historical scores belong to their retained binaries.

Authentication, mutation, media, HTML, full language validation coverage,
`std.io.print`, graceful shutdown, source-free warm artifacts, and long paired
Node acceptance remain unaccepted. In these measured runs C++ terminates on
SIGTERM while Node exits normally. Passing all six public-read gates for typed
execution does not establish whole-application or mainstream-language acceptance.
Tiered and AOT still fail CPU; trace fails CPU, throughput, and p95. Native CPU
and AOT p95 remain statistically unstable at the gate. The goal stays active.

## Reproduction

From the repository root, run:

```sh
python3 zig-out/performance/cpp-startup-validation-2026-10-02/run_acceptance.py
```

The script runs scoped tests, guarded sequential builds, retains separate
artifacts, performs the five Node comparisons, and invokes `run_fixtures.py`.
To rerun only retained-artifact correctness checks:

```sh
python3 zig-out/performance/cpp-startup-validation-2026-10-02/run_fixtures.py
```

The fixture runner verifies compiler hashes and checks the filesystem marker
before and after every process. Do not run benchmarks while builds are active.
To recapture complete diagnostic output separately from performance runs:

```sh
python3 zig-out/performance/cpp-startup-validation-2026-10-02/run_complete_profile.py
```

Complete diagnostic logs and raw measurements are retained in the same artifact
root. The stage JSON is the durable evidence record for the exact measured
binaries; later source edits do not retroactively change their qualification.
