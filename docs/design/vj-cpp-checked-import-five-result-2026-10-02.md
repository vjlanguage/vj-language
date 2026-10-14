# C++ Checked Import Boundary: Five-Strategy Acceptance

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: the checked import failure boundary is implemented and five C++ ReleaseFast variants are built and compared. The overall language goal remains incomplete. No performance gain is attributed to the correctness repair. Rust implementation, Cargo, and Rust FFI were not changed.

## Correctness and product test ownership

Debug and ReleaseFast each pass 44 IR product tests, 32 lifecycle/lambda tests, 11 lambda type tests, 65 semantic tests, 47 module tests, and 37 edge tests. All five variants pass 55 ordinary-command fixtures, including invalid uncalled bodies before effects and valid callbacks, closures, reexports, alias shadowing, and diamond imports.

The IR test target previously compiled a legacy semantic environment regardless of its selected product flag. It now receives the same VJ_CPP_PRODUCT_EXECUTION selection as the C++ frontend. Source fixtures choose the matching standard-library root. The shared source accumulation test still runs. The legacy responseCore accumulation test remains in the legacy branch. C++ loads actual engine/stdlib/std/http.vj and verifies one compiler-authenticated serving declaration and nominal anchor presence. Nominal presence alone does not prove the complete nominal contract. These are distinct implementations and distinct checks. The C++ product uses typed Header arrays; the legacy framework uses an object-based string builder and imports standard modules unavailable in the C++ product library. No production compatibility module was added to satisfy that retired path.

This supersedes the earlier current-product IR-suite failure report. The older diagnostic is retained as historical evidence. The legacy responseCore test is not claimed passed. Broader W15 acceptance remains incomplete.

## Workload and results

Every flag has ten ordinary cold-source VJ/Node pairs, 19 public-read paths, concurrency 16, and 10,000 measured responses per process. One million measured responses passed status, body, and necessary-header qualification. Each metric is gated independently using its paired ratio and interval. There is no source-free warm artifact acceptance, peak RSS measurement, full authentication/mutation/media/HTML parity, or graceful lifecycle parity. C++ processes terminate by SIGTERM. The results do not establish the full language goal.

### cpp-native-baseline

| Metric | VJ median | Node median | Paired VJ/Node | Ratio 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 92.6896 | 64.7435 | 1.4624 | 1.3869–1.6284 | Pass |
| All paths ready (ms) | 98.6834 | 71.8638 | 1.4119 | 1.3314–1.5556 | Pass |
| Throughput (requests/s) | 10070.8195 | 14894.0711 | 0.6608 | 0.6482–0.6879 | Pass |
| p95 (ms) | 3.1097 | 1.8276 | 1.7229 | 1.6890–1.7422 | Pass |
| CPU per valid response (ms) | 0.1515 | 0.0760 | 2.0333 | 1.9739–2.1097 | Unstable |
| End RSS (MiB) | 124.0312 | 93.0469 | 1.3334 | 1.3293–1.3639 | Pass |

[All round observations, absolute spread, and identities](../plan/evidence/cpp-checked-import-five-native-2026-10-02.json).

### cpp-typed-slot-interpreter

| Metric | VJ median | Node median | Paired VJ/Node | Ratio 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 86.0394 | 65.4029 | 1.3276 | 1.2585–1.3867 | Pass |
| All paths ready (ms) | 91.4275 | 72.5593 | 1.2564 | 1.2033–1.3168 | Pass |
| Throughput (requests/s) | 9910.5232 | 14053.4396 | 0.6858 | 0.6714–0.7311 | Pass |
| p95 (ms) | 3.1997 | 1.8810 | 1.7361 | 1.6192–1.7666 | Pass |
| CPU per valid response (ms) | 0.1300 | 0.0795 | 1.6689 | 1.5595–1.7112 | Pass |
| End RSS (MiB) | 84.2188 | 93.0156 | 0.9076 | 0.9021–0.9435 | Pass |

[All round observations, absolute spread, and identities](../plan/evidence/cpp-checked-import-five-typed-slot-interpreter-2026-10-02.json).

### cpp-tiered-jit

| Metric | VJ median | Node median | Paired VJ/Node | Ratio 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 95.4218 | 66.7106 | 1.4029 | 1.2483–1.5661 | Pass |
| All paths ready (ms) | 101.2795 | 74.3742 | 1.3479 | 1.1822–1.4926 | Pass |
| Throughput (requests/s) | 9319.2574 | 14094.4622 | 0.6606 | 0.6304–0.7295 | Pass |
| p95 (ms) | 3.3417 | 1.8944 | 1.7816 | 1.5048–1.8278 | Pass |
| CPU per valid response (ms) | 0.2440 | 0.0800 | 3.0687 | 2.8554–3.2121 | Fail |
| End RSS (MiB) | 135.8594 | 92.6328 | 1.4647 | 1.4534–1.5465 | Pass |

[All round observations, absolute spread, and identities](../plan/evidence/cpp-checked-import-five-tiered-2026-10-02.json).

### cpp-trace-jit

| Metric | VJ median | Node median | Paired VJ/Node | Ratio 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 98.7001 | 63.7857 | 1.5330 | 1.5081–1.6069 | Pass |
| All paths ready (ms) | 109.6911 | 71.2470 | 1.5256 | 1.5018–1.5793 | Pass |
| Throughput (requests/s) | 5661.6549 | 14537.9995 | 0.3790 | 0.3638–0.3959 | Fail |
| p95 (ms) | 5.4930 | 1.8672 | 3.0171 | 2.8893–3.1425 | Fail |
| CPU per valid response (ms) | 0.2090 | 0.0775 | 2.7788 | 2.6625–2.8863 | Fail |
| End RSS (MiB) | 101.3984 | 93.0312 | 1.0894 | 1.0864–1.1175 | Pass |

[All round observations, absolute spread, and identities](../plan/evidence/cpp-checked-import-five-trace-2026-10-02.json).

### cpp-whole-program-aot

| Metric | VJ median | Node median | Paired VJ/Node | Ratio 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 92.3985 | 61.0409 | 1.5181 | 1.4645–1.5260 | Pass |
| All paths ready (ms) | 98.5438 | 68.1520 | 1.4496 | 1.4060–1.4730 | Pass |
| Throughput (requests/s) | 9051.1104 | 15340.1324 | 0.5908 | 0.5886–0.5964 | Pass |
| p95 (ms) | 3.4016 | 1.7883 | 1.9113 | 1.8891–1.9252 | Pass |
| CPU per valid response (ms) | 0.2495 | 0.0740 | 3.3467 | 3.3200–3.3784 | Fail |
| End RSS (MiB) | 141.5938 | 90.9219 | 1.5562 | 1.5196–1.5945 | Pass |

[All round observations, absolute spread, and identities](../plan/evidence/cpp-checked-import-five-whole-program-aot-2026-10-02.json).

## Interpretation and next architectural boundary

The typed-slot variant meets the six sampled public-read gates. Native CPU is unstable around the two-times boundary; tiered and AOT CPU fail; trace throughput, p95, and CPU fail. This does not mean all C++ mechanisms have failed or justify starting Rust. The next work remains C++. No stable before/after performance effect is established for this error-handling change.

The production pipeline still builds generic IR and lowers it to checked CFG. Shared immutable builtin declarations and direct checked-fact publication are still unimplemented. Earlier approximately 75 ms IR observations are historical. The latest source-session diagnostic reported generic IR at approximately 16–18 ms and repeated builtin installation at approximately 7 ms; instrumented costs do not predict end-to-end savings. A replacement must retain complete static checking and publish chosen bindings, conversion plans, captures, effects, and suspension contracts once.

## Reproduction and retained artifacts

Run python3 zig-out/performance/cpp-checked-import-five-2026-10-02/run_acceptance.py from the repository root. The helper serially runs guarded Debug/ReleaseFast checks, builds the five flags, retains binaries, runs equivalent Node comparisons, then verifies ordinary fixtures. Each product can also be built using scripts/maintenance/vj_build.sh -Dcpp-solution=<flag> -Doptimize=ReleaseFast. Do not run builds or other loads concurrently with comparisons.

[Stage manifest with project source and binary hashes](../plan/evidence/cpp-checked-import-five-stage-2026-10-02.json), [ordinary fixture evidence](../plan/evidence/cpp-checked-import-five-fixtures-2026-10-02.json). Full logs and immutable binaries are retained under zig-out/performance/cpp-checked-import-five-2026-10-02.
