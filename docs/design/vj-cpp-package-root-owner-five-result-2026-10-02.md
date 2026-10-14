# C++ Package Root Admission: Five-Strategy Results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope and status

The ordinary C++ source product now authenticates a package root within its
compilation session and validates source suffixes relative to that admitted root.
Read-only loader views share the same owner. This replaces repeated absolute
ancestor enumeration for successful self-package imports; package discovery and
manifest parsing are not replaced. Rust was not modified.

All five ReleaseFast flags built from one frozen source. Each passed three
ordinary module fixtures and rejection of an invalid uncalled imported body.
Typed-slot additionally passed eleven package fixtures: valid entry, wrong-case
root and child, missing entry, symlink child and root, directory candidate,
parent traversal, scoped package, repeated root, and invalid uncalled body.
These are sampled acceptance checks, not whole-language or platform parity.
Independent direct owner, oversized-path and concurrent-view component checks
remain incomplete. No concurrent filesystem snapshot guarantee is made.

Fifty ordinary-source VJ/Node pairs over 19 fixed public-read paths, concurrency
16 and 10,000 validated load responses per process qualified 1,000,000 responses.
Ten alternating retained baseline/candidate pairs with Node controls separately
qualified 400,000 responses. All counted bodies and headers qualified; children
exited zero with no signal or forced shutdown. Source identities and all fifteen
product binary identities were verified after measurement. No artifact cache,
prepared lane or trace was used for performance acceptance.

All five pass the sampled cold-source public-read central and confidence-interval
gates. Overall goal completion remains unproven: valid-artifact warm startup,
authenticated writes, media workloads, peak memory, long-run behavior, broader
language coverage and platform acceptance remain incomplete. The AOT flag still
uses partial compiled coverage and interpreter fallback; it is not complete
application AOT.

## Absolute VJ medians

| Build flag | Ready ms | All paths ready ms | Responses/s | p95 ms | CPU ms/response | End RSS MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 58.8679 | 64.2516 | 11725.6278 | 2.7198 | 0.1300 | 85.4766 |
| cpp-typed-slot-interpreter | 47.2326 | 52.1221 | 10678.8581 | 2.9864 | 0.1210 | 51.2266 |
| cpp-tiered-jit | 58.8580 | 64.0609 | 11807.9464 | 2.7012 | 0.1410 | 98.3125 |
| cpp-trace-jit | 58.6270 | 63.5930 | 10383.0768 | 3.0689 | 0.1250 | 67.0391 |
| cpp-whole-program-aot | 62.7189 | 68.3035 | 11914.0076 | 2.6753 | 0.1260 | 85.0547 |

## Paired VJ/Node median ratios

| Build flag | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 0.9689 | 0.9448 | 0.7798 | 1.5000 | 1.7124 | 0.9198 |
| cpp-typed-slot-interpreter | 0.7698 | 0.7624 | 0.7136 | 1.6373 | 1.5921 | 0.5758 |
| cpp-tiered-jit | 0.9481 | 0.9229 | 0.7954 | 1.4766 | 1.8423 | 1.0591 |
| cpp-trace-jit | 0.9557 | 0.9262 | 0.7015 | 1.6770 | 1.6364 | 0.7242 |
| cpp-whole-program-aot | 0.9547 | 0.9435 | 0.7999 | 1.4670 | 1.6533 | 0.9173 |

Each flag has its own paired Node observations. Raw samples and summary retain
both runtimes' absolute medians, per-pair ratios and 95% bootstrap intervals.
Ratios are medians of per-pair ratios, not ratios of absolute medians. Throughput
must be at least 0.5; all time and resource metrics must be at most 2.0. Earlier
five-strategy scores describe their own source revisions and are not controlled
before/after comparisons for this owner change.

## Controlled typed-slot comparison

| Metric | Baseline median | Candidate median | Candidate/baseline | Ratio 95% interval |
| --- | ---: | ---: | ---: | --- |
| timeToReadyMs | 48.761249 | 48.419958 | 0.980150 | 0.921935-1.005694 |
| timeToAllPathsReadyMs | 56.793729 | 56.365958 | 0.985161 | 0.918024-1.004106 |
| throughputRequestsPerSecond | 10449.462833 | 10445.977046 | 0.998341 | 0.990689-1.004692 |
| cpuMsPerValidatedResponse | 0.124000 | 0.124000 | 1.000000 | 0.991935-1.012195 |
| rssBytes | 53534720.000000 | 53673984.000000 | 1.002449 | 1.000612-1.003674 |
| latencyMs.p95 | 3.037667 | 3.040521 | 1.003121 | 0.995697-1.010542 |

Readiness, all-path readiness, throughput, p95 and CPU intervals include no
change. No stable end-to-end speedup is established. End RSS increases by a
paired median 0.2449%, with interval 0.0612%-0.3674%. This resource cost is
retained explicitly; it is not offset or concealed by another metric.

## Mechanism evidence and retention

Three ordinary instrumented application runs each qualified 30 responses and
normal exit. Canonical resolution took 2.197, 2.211 and 2.185 ms, versus
3.777-3.991 ms in the separate accepted-product refresh. Graph preparation took
11.333, 8.571 and 8.540 ms; the first run's source loading was elevated at
7.937 ms versus 5.240 and 5.242 ms. Keep that variation. These nested diagnostic
intervals are not predicted end-to-end savings and are not a controlled benchmark.

The owner change is retained for removal of repeated root validation and the
verified sampled contract, with the small RSS cost and inconclusive overall
speedup disclosed. This is an ownership/algorithm checkpoint, not a claim that
the remaining startup or request gap is solved. Do not continue adjusting the
same predicates: the failed reorder remains withdrawn. Further work must target
larger measured costs and finish outstanding acceptance.

## Evidence and reproduction

Retained binaries and scripts: zig-out/performance/cpp-package-root-owner-2026-10-02/.
Build commands, workload identities, raw outputs, diagnostics, review, before and
candidate source snapshots, and hash manifest are archived under the matching
evidence directory. Reproduce serially with build_five.py, qualify_five.py,
uncalled_import.py, compare_five.py and controlled_typed.py, preserving recorded
source and binary identities. Never run builds alongside performance comparisons.

- [All five metrics and intervals](../plan/evidence/cpp-package-root-owner-2026-10-02/summary.json)
- [Controlled comparison](../plan/evidence/cpp-package-root-owner-2026-10-02/controlled-summary.json)
- [Package fixtures](../plan/evidence/cpp-package-root-owner-2026-10-02/package-fixtures.json)
- [Build identities](../plan/evidence/cpp-package-root-owner-2026-10-02/builds.json)
- [Owner contract](vj-cpp-package-root-admission-2026-10-02.md)
