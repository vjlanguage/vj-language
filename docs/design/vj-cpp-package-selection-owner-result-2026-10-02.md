# C++ Package Selection Ownership and Component Acceptance

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented; scoped correctness and fresh five-strategy
public-read acceptance passed. Full goal acceptance remains incomplete.

## Root cause and replacement

The stronger nearest-dependency test failed before the change under ASan/UBSan.
The Boolean ancestor search conflated an absent package with an invalid entry in
an existing package. It could execute a farther package before a second ancestor
walk enforced the closure rule. All five retained baseline products demonstrate
that error by executing the farther function (payload 99).

The ancestor search now binds the nearest admitted package before resolving its
entry. Its result distinguishes Absent, Resolved and InvalidEntry. An invalid
selected entry terminates lookup. The redundant ancestor discovery pass is
removed, and the ancestor node_modules join rejects truncation before use.
This applies VJ's existing package-closure contract; it does not claim identical
Node CommonJS semantics. No Rust, Cargo, native execution ABI or host boundary
was modified. Self-package and configured-root discovery remain separate current
mechanisms; this is not a complete manifest-based resolver replacement.

## Correctness and review

The direct component test uses the real resolver, manifest reader and platform
filesystem implementation. Plain, AddressSanitizer/UndefinedBehaviorSanitizer,
and ThreadSanitizer builds and runs all exit zero. Checks cover root admission,
failed admission retry, last-owner lifetime, independent sessions, exact case,
symlink roots and children, scoped imports, self-package imports, source type,
parent traversal, oversized joins, output sentinels, nearest-package identity,
and eight simultaneous borrowers performing 800 resolutions per run.

All five ReleaseFast products rebuilt from 7,275 frozen inputs. Fifteen ordinary
module fixtures passed. Five invalid uncalled-import bodies failed before effects.
The new shadowing fixture fails at static graph preparation on every new product,
where the corresponding retained baseline incorrectly executes the farther entry.
Read-only C++ review found no critical/high issue. Concurrent borrower tests do
not establish full loader/view lifetime integration or atomic filesystem snapshot
behavior. Topology must remain stable within the compilation session.

## Fresh equivalent product measurements

The ordinary source command ran 19 fixed public-read routes, concurrency 16,
10,000 qualified load responses per child, and ten paired Node/VJ rounds per flag.
All 1,000,000 measured response bodies and headers qualified. Children exited zero
without a signal or forced shutdown. Source and all fifteen binary identities
were verified after measurement. No persistent artifact cache, prepared lane,
startup trace or tier trace was used for the scores.


### Absolute VJ medians

| Flag | Ready ms | All paths ms | Responses/s | p95 ms | CPU ms/response | End RSS MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 58.4842 | 63.6846 | 11600.3009 | 2.7438 | 0.1320 | 85.5781 |
| cpp-typed-slot-interpreter | 46.9931 | 52.0040 | 10644.9857 | 2.9945 | 0.1220 | 51.0781 |
| cpp-tiered-jit | 57.8532 | 62.9119 | 11922.3421 | 2.6759 | 0.1400 | 98.3906 |
| cpp-trace-jit | 60.2747 | 66.1327 | 10322.3554 | 3.0767 | 0.1260 | 67.0000 |
| cpp-whole-program-aot | 58.2107 | 63.8060 | 11836.7728 | 2.6837 | 0.1260 | 84.8906 |

### Paired VJ/Node ratios and 95% bootstrap intervals

| Flag | Ready | All paths | Throughput | p95 | CPU/response | End RSS |
| --- | --- | --- | --- | --- | --- | --- |
| cpp-native-baseline | 0.9578 [0.9459, 0.9893] | 0.9337 [0.9189, 0.9682] | 0.7733 [0.7651, 0.7813] | 1.5054 [1.4983, 1.5154] | 1.7368 [1.7237, 1.7568] | 0.9222 [0.9189, 0.9555] |
| cpp-typed-slot-interpreter | 0.7765 [0.7655, 0.8099] | 0.7664 [0.7539, 0.8088] | 0.7089 [0.6988, 0.7120] | 1.6452 [1.6372, 1.6647] | 1.6078 [1.5883, 1.6200] | 0.5620 [0.5502, 0.5755] |
| cpp-tiered-jit | 0.9607 [0.9595, 0.9879] | 0.9354 [0.9307, 0.9585] | 0.7976 [0.7918, 0.8049] | 1.4685 [1.4660, 1.4743] | 1.8301 [1.8052, 1.8421] | 1.0562 [1.0523, 1.1047] |
| cpp-trace-jit | 0.9939 [0.9605, 1.0471] | 0.9643 [0.9316, 1.0116] | 0.6856 [0.6782, 0.6921] | 1.6965 [1.6846, 1.7029] | 1.6556 [1.6447, 1.6800] | 0.7526 [0.7189, 0.7581] |
| cpp-whole-program-aot | 0.9613 [0.9235, 1.0466] | 0.9428 [0.9081, 1.0194] | 0.7847 [0.7819, 0.7941] | 1.4907 [1.4799, 1.4974] | 1.6689 [1.6579, 1.6801] | 0.9414 [0.9171, 0.9553] |

Each strategy has its own paired Node observations. Raw samples and summary retain
both absolute medians and all per-pair ratios. Bootstrap uses 10,000 samples and
seed 20261002. All central and interval gates pass this sampled workload.
This is a fresh Node comparison, not a controlled before/after comparison with
the previous source revision. No incremental performance gain is claimed.

## Remaining work and priority

The historical 44 ms semantic / 75 ms generic IR intervals no longer describe the
ordinary C++ source product. It enters the direct checked-source CFG producer
before the legacy IR path. The previous retained-product phase audit measured
complete semantic analysis at 19.765-20.587 ms and direct CFG lowering at
5.736-5.890 ms; those are historical instrumentation intervals, not measurements
of this package-selection revision. Current product startup ratios above are
untraced and measured on this revision.

The larger current sampled gap is CPU per valid response and throughput. The
[common execution and host boundary design](vj-cpp-complete-program-execution-boundary-2026-10-02.md)
identifies separate compiled/scheduled host boundaries and missing authenticated
program state as architectural coverage gaps. Their CPU share remains unmeasured;
implementing that owner must not be advertised as a proven explanation of the
whole gap. Preserve complete checking before effects.

Full compiled async/global/closure coverage, valid-artifact warm startup,
authenticated writes, media, peak memory, extended steady-state load, full
loader/view lifetime integration and cross-platform coverage remain incomplete.
This checkpoint does not complete the goal.

## Evidence and reproduction

Retained products and scripts: zig-out/performance/cpp-package-selection-owner-2026-10-02/.
Run build_five.py, qualify_five.py, uncalled_import.py, compare_five.py and
summarize_five.py serially against the recorded source inputs. Component compile
commands, compiler version, outputs and hashes are in component-tests.json.
The product shadowing fixture source and both baseline/candidate outputs are
recorded separately. Recreate the fixture from fixtureSources before executing
the recorded ordinary commands. Keep builds and sanitizers separate from timing.

- [All current values and intervals](../plan/evidence/cpp-package-selection-owner-2026-10-02/summary.json)
- [Component commands and sanitizer results](../plan/evidence/cpp-package-selection-owner-2026-10-02/component-tests.json)
- [New product rejection](../plan/evidence/cpp-package-selection-owner-2026-10-02/package-shadowing-product.json)
- [Retained baseline failure](../plan/evidence/cpp-package-selection-owner-2026-10-02/package-shadowing-baseline.json)
- [Source, build, workload and review records](../plan/evidence/cpp-package-selection-owner-2026-10-02/SHA256SUMS.json)
