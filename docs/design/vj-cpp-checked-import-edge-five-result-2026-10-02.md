# Checked Static Import Edge: Five C++ Strategy Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: ordinary cold-source public-read acceptance only.

## Implemented replacement

Semantic declaration collection publishes source-ordered checked import edges
owned by its analyzer session. Direct CFG lowering consumes those edges once
instead of twice resolving syntax paths. Missing or wrong-program edges and
incompletely checked modules are rejected. Reset invalidates the table. No
resolver fallback, benchmark selector, persistent execution cache, or Rust change
was introduced. See the [ownership decision](vj-cpp-checked-static-import-edge-decision-2026-10-02.md).

This replaces a producer boundary, not the entire temporary CLI module graph.
Interface/source owner replacement, broader language/application coverage, hot
artifacts, peak memory, long operation and platform acceptance remain incomplete.

## Build and correctness evidence

All five explicit `-Dcpp-solution` flags built with `-Doptimize=ReleaseFast` through
the guarded build entrypoint. The Debug typed-slot `test-cpp-frontend` suite passed.
Fifteen ordinary module fixtures passed: valid import dispatch, invalid namespace
call argument, and shadow rejection on each strategy. Five additional ordinary
commands rejected an invalid uncalled imported body before Phase 3; the imported
`valid` function itself was never called. Exact diagnostics and fixture hashes
are retained in `uncalled-import-acceptance.json`. Ten shutdown/client-abort
cases passed across the five products. Scoped C++ review found no blocking issue.

The first frontend run exposed an old test assertion inconsistent with the
current selected-call-target contract: a direct namespace call can use its
checked call target without a redundant member binding, while an indirect member
value still requires that binding. The test now checks each actual contract; no
production bypass was added. New tests also cover missing edge/owner, wrong
checked program, changed source-path spelling after admission, reset rejection,
and execution of the previously lowered owner after frontend destruction.

## Workload and identity

The unchanged 19 public-read routes use the same isolated SQLite fixture,
request/response oracle, status/content/header checks, concurrency 16 and 10,000
load requests per process. Ordinary `vj run vjblog/api.vj` is source-compiled with
source cache disabled. Ten alternating VJ/Node pairs per strategy qualified all
1,000,000 measured responses with normal child exit and no forced shutdown.

A separate controlled typed-slot comparison alternated retained old/new revisions
over ten pairs with contemporaneous Node controls: 40 processes and 400,000 valid
responses. This uses the preceding native-root-chain stage as the baseline.
The source delta is exactly four files: the semantic analyzer header/implementation,
checked-source producer, and frontend tests. All 7,274 frozen source identities
and retained launcher/compiler/server identities were verified after measurement.
Node version, OS, workload, commands and execution evidence remain in raw JSON.

## Current Node-relative ratios

Each cell reports the median of paired VJ/Node ratios with a bootstrap 95% interval.
There are 10 paired observations per metric, 10,000 bootstrap samples and seed
20261002. Intervals use discrete sorted bootstrap samples 249 and 9749 (zero based).
Throughput requires at least 0.5; elapsed/resource metrics require at most 2.
No metric offsets another metric's failure.

| Strategy | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | --- | --- | --- | --- | --- |
| native-baseline | 1.0664 [1.0281, 1.0773] | 0.4801 [0.4752, 0.4829] | 2.4133 [2.3984, 2.4240] | 2.4637 [2.4380, 2.4868] | 0.9226 [0.9194, 0.9400] |
| typed-slot-interpreter | 0.8397 [0.7953, 0.8591] | 0.7113 [0.6998, 0.7190] | 1.6465 [1.6346, 1.6712] | 1.6184 [1.6053, 1.6400] | 0.5473 [0.5456, 0.5715] |
| tiered-jit | 1.0623 [1.0076, 1.0694] | 0.4849 [0.4814, 0.4860] | 2.3831 [2.3772, 2.3924] | 2.6067 [2.5844, 2.6133] | 1.0813 [1.0552, 1.1123] |
| trace-jit | 1.0076 [0.9579, 1.0443] | 0.6858 [0.6774, 0.6893] | 1.7137 [1.7050, 1.7232] | 1.6800 [1.6667, 1.6867] | 0.7249 [0.7190, 0.7493] |
| whole-program-aot | 1.0182 [0.9624, 1.0736] | 0.4860 [0.4823, 0.4893] | 2.3873 [2.3770, 2.4045] | 3.7267 [3.6667, 3.7568] | 1.1399 [1.1331, 1.1905] |

Typed-slot and trace pass the sampled central-value and interval gates. Native,
tiered and AOT fail throughput, p95 and CPU gates. End RSS is not peak memory.
Passing this read workload does not complete the full language performance goal.

## Absolute medians (VJ / Node)

| Strategy | Ready ms | Requests/s | p95 ms | CPU/response ms | End RSS bytes |
| --- | --- | --- | --- | --- | --- |
| native-baseline | 63.7672 / 59.7503 | 7193.2565 / 15056.0896 | 4.3635 / 1.8080 | 0.1870 / 0.0760 | 89645056 / 97345536 |
| typed-slot-interpreter | 51.0791 / 61.0105 | 10633.7318 / 14955.7699 | 3.0016 / 1.8164 | 0.1230 / 0.0760 | 53403648 / 97337344 |
| tiered-jit | 63.7594 / 60.5442 | 7287.3319 / 15022.0083 | 4.3031 / 1.8056 | 0.1960 / 0.0750 | 103120896 / 95354880 |
| trace-jit | 63.3739 / 63.5730 | 10328.6431 / 15024.9211 | 3.0873 / 1.8035 | 0.1260 / 0.0750 | 70377472 / 97239040 |
| whole-program-aot | 64.2694 / 62.0262 | 7371.2950 / 15121.3910 | 4.3060 / 1.8029 | 0.2785 / 0.0750 | 110731264 / 97329152 |

Raw rounds, including each metric's variation, are retained in per-strategy JSON.
All-path readiness and its ratios are also retained in `summary.json`.

## Controlled old/new typed-slot comparison

Ratios here are candidate/baseline, independently of the Node-relative table.

| Metric | Baseline median | Candidate median | Paired ratio | Bootstrap 95% interval |
| --- | --- | --- | --- | --- |
| timeToReadyMs | 55.255688 | 54.883104 | 0.973262 | 0.920048-1.002202 |
| timeToAllPathsReadyMs | 63.046437 | 62.367708 | 0.974306 | 0.936466-0.995871 |
| throughputRequestsPerSecond | 10480.173872 | 10495.134275 | 1.001584 | 0.993455-1.006192 |
| cpuMsPerValidatedResponse | 0.124000 | 0.124000 | 1.000000 | 0.992000-1.008130 |
| rssBytes | 53755904.000000 | 53518336.000000 | 0.995580 | 0.992707-0.999086 |
| latencyMs.p95 | 3.036709 | 3.039125 | 1.000364 | 0.996534-1.005999 |

Readiness improvement is not confirmed: its interval includes 1. All-path
readiness has a modest sampled reduction of approximately 2.57%. Throughput,
p95 and CPU improvements are not confirmed. The small end RSS reduction does not
establish peak or long-run memory improvement. This is not a major performance
breakthrough and cannot explain the runtime gap.

## Revised cost attribution and next action

Six current traced ordinary processes additionally qualified 180 responses.
Direct checked construction remains approximately 6.1-6.7 ms; complete semantic
analysis remains approximately 20.7-21.0 ms in these instrumented runs. These are
diagnostic intervals rather than performance scores or controlled phase deltas.

Source inspection confirms that `module_loader_resolve_canonical_path` delegates
to a session resolution table in `module_loader_resolve_cache_key`. Repeated
queries may return before filesystem probing. Removing repeated queries is a
sound ownership simplification, but repeated queries alone were not evidence of
repeated filesystem cost. The current result does not support this boundary as
the dominant remaining producer bottleneck. Do not continue treating it as such.

The next priority is the runtime root publication/collection-capability boundary:
current tiered samples observe root expansion at compiled entry and native host
transitions, while the product scheduler explicitly disallows collection inside
host calls and collects between execution turns. Native contexts do not currently
carry that collection-capability contract. Establish a general owner/capability
contract, measure its actual cost, and preserve collecting hosts, reentrancy,
captures and standalone embedding acceptance. No projected gain is claimed.

## Reproduction and archived evidence

Original retained stage:
`zig-out/performance/cpp-checked-import-edge-five-2026-10-02`.
Its `build_five.py`, `verify_and_compare.py`, `compare_five.py`,
`summarize_five.py`, `controlled_typed.py`, and `profiles/refresh_startup.py`
record the sequential build, correctness, comparison, and diagnostic workflow.
Run with the retained stage layout and the frozen revision; archived filenames
are evidence copies and do not constitute another product execution path.

Archived files use the prefix
`../plan/evidence/cpp-checked-import-edge-five-2026-10-02-`.
The evidence manifest records their SHA256 values. Summary, controlled summary,
raw rounds/logs, fixtures, lifecycle records, build commands/hashes, source identity
inventory, and diagnostic traces are included. No commits or push were performed.
