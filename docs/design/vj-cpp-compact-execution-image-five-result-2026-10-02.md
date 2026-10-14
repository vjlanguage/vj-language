# C++ Compact Execution Image: Rejected Experiment

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented, qualified, measured, then removed from production. C++ only; no Rust/Cargo changes. Full language goal remains incomplete.

## Decision

The candidate replaced both typed-slot execution loops with owned 32-byte records and flattened immutable side tables. Checked-program validation and root analysis consumed rich CFG first; installation then released the typed owner's rich blocks. Full-width identities, immediates, phi ordering, host diagnostics and continuation instruction identities were preserved. There was no benchmark selector or second retained execution path.

Two alternating retained-product controls establish no throughput, CPU/response, p95 or startup improvement. Both report increased end RSS. The first control is noisy; the second extends each run to 50,000 requests while retaining the same nineteen public-read routes, populated data, response contract and concurrency 16. All raw observations, including outliers, remain included. An interval containing no change is not evidence of zero possible benefit, but supplies no demonstrated benefit supporting adoption.

The candidate is rejected. Its new header, test and CMake registration are removed; production dispatch is restored to the scope-before implementation. Only discovered correctness defects remain fixed: standalone compilation rejects unmaterialized declarations, and the first and subsequent lazy module initializers materialize before activation. Regression tests cover both successful initializer order and rejection at each position. Current retained fixes pass five backend/strategy components and scoped ASan/UBSan/HTTP checks; they have no new product benchmark claim.

## Retained typed-slot before/after controls

Ratios below are medians of paired candidate/baseline ratios. Both controls contain ten alternating groups with a Node companion per run. Confidence intervals use 10,000 paired bootstrap samples, seed 20261002. No observation was discarded. Startup includes image production through ordinary source compilation. RSS is the reported end-of-run resident set, not retained heap or peak memory; its change does not establish an allocation cause.

| Metric | 10k ratio | 95% interval | 50k ratio | 95% interval |
|---|---:|---|---:|---|
| timeToReadyMs | 1.013977 | 0.980490-1.039946 | 0.999251 | 0.969922-1.027985 |
| timeToAllPathsReadyMs | 0.999866 | 0.980078-1.034540 | 0.999781 | 0.971927-1.021878 |
| throughputRequestsPerSecond | 1.001560 | 0.905492-1.207527 | 1.004083 | 0.990148-1.084764 |
| cpuMsPerValidatedResponse | 1.000000 | 0.863636-1.051309 | 0.999227 | 0.948740-1.007321 |
| rssBytes | 1.018767 | 1.014939-1.020283 | 1.018413 | 1.016455-1.020243 |
| latencyMs.p95 | 1.002673 | 0.790176-1.142869 | 1.001231 | 0.933336-1.007216 |

The extended control reports throughput ratio 1.004083 [0.990148, 1.084764], CPU ratio 0.999227 [0.948740, 1.007321], p95 ratio 1.001231 [0.933336, 1.007216] and RSS ratio 1.018413 [1.016455, 1.020243]. Its absolute typed-slot medians are 10,487.38/10,513.30 requests/s, 0.1237/0.1237 ms CPU/response and 53,772,288/54,755,328 bytes end RSS, baseline/candidate. These do not explain the remaining Node gap.

## Five-flag experimental product comparison

Ten Node pairs per flag, 10,000 responses per run, cold source path with source caching disabled. OS page cache is not evicted. All thirty sampled median/interval gates pass in this candidate; this does not make it adopted or establish a component improvement. These scores belong to archived candidate binaries, not the current retained-fix worktree. Absolute values are medians; paired ratios need not equal ratios of displayed medians.

| Flag | Metric | Candidate median | Node median | Candidate/Node | 95% interval |
|---|---|---:|---:|---:|---|
| cpp-native-baseline | readyMs | 63.865021 | 64.747167 | 0.988939 | 0.931486-1.055627 |
| cpp-native-baseline | allPathsReadyMs | 69.374480 | 71.948854 | 0.955976 | 0.907896-1.020150 |
| cpp-native-baseline | throughput | 11866.848695 | 15012.760448 | 0.791049 | 0.783047-0.805975 |
| cpp-native-baseline | p95Ms | 2.680396 | 1.805521 | 1.476608 | 1.445926-1.491404 |
| cpp-native-baseline | cpuMsPerResponse | 0.131000 | 0.075500 | 1.746667 | 1.697535-1.758468 |
| cpp-native-baseline | endRssBytes | 90726400.000000 | 95404032.000000 | 0.950893 | 0.926006-0.976135 |
| cpp-typed-slot-interpreter | readyMs | 52.317354 | 63.116625 | 0.808544 | 0.786589-0.859925 |
| cpp-typed-slot-interpreter | allPathsReadyMs | 56.943230 | 70.452292 | 0.797093 | 0.778031-0.834900 |
| cpp-typed-slot-interpreter | throughput | 10628.311470 | 15163.337685 | 0.702565 | 0.697073-0.707343 |
| cpp-typed-slot-interpreter | p95Ms | 2.999229 | 1.800667 | 1.660187 | 1.655165-1.673338 |
| cpp-typed-slot-interpreter | cpuMsPerResponse | 0.123000 | 0.075000 | 1.640000 | 1.626667-1.651081 |
| cpp-typed-slot-interpreter | endRssBytes | 54550528.000000 | 95297536.000000 | 0.571893 | 0.559770-0.584410 |
| cpp-tiered-jit | readyMs | 62.605083 | 61.145437 | 1.005122 | 0.972914-1.036193 |
| cpp-tiered-jit | allPathsReadyMs | 68.116020 | 68.553459 | 0.985553 | 0.941831-1.000202 |
| cpp-tiered-jit | throughput | 11978.500252 | 15031.575426 | 0.794766 | 0.789698-0.804898 |
| cpp-tiered-jit | p95Ms | 2.654333 | 1.811813 | 1.467567 | 1.461092-1.477604 |
| cpp-tiered-jit | cpuMsPerResponse | 0.139500 | 0.075000 | 1.860000 | 1.828947-1.872523 |
| cpp-tiered-jit | endRssBytes | 103538688.000000 | 97263616.000000 | 1.062619 | 1.055083-1.082670 |
| cpp-trace-jit | readyMs | 62.972375 | 66.103625 | 0.961626 | 0.928860-1.005772 |
| cpp-trace-jit | allPathsReadyMs | 67.703125 | 73.539271 | 0.931248 | 0.902755-0.993675 |
| cpp-trace-jit | throughput | 10385.630619 | 14920.992887 | 0.694568 | 0.692706-0.702334 |
| cpp-trace-jit | p95Ms | 3.074416 | 1.819167 | 1.688903 | 1.673915-1.697949 |
| cpp-trace-jit | cpuMsPerResponse | 0.125000 | 0.076000 | 1.649035 | 1.638158-1.666667 |
| cpp-trace-jit | endRssBytes | 71196672.000000 | 97206272.000000 | 0.734563 | 0.728097-0.762529 |
| cpp-whole-program-aot | readyMs | 63.520813 | 66.179209 | 0.956834 | 0.883399-1.052297 |
| cpp-whole-program-aot | allPathsReadyMs | 69.247333 | 73.431563 | 0.938321 | 0.873923-1.013421 |
| cpp-whole-program-aot | throughput | 11551.820003 | 13988.379958 | 0.805960 | 0.787124-0.878414 |
| cpp-whole-program-aot | p95Ms | 2.695271 | 1.934667 | 1.437387 | 1.295371-1.466992 |
| cpp-whole-program-aot | cpuMsPerResponse | 0.130000 | 0.080500 | 1.654720 | 1.548780-1.690789 |
| cpp-whole-program-aot | endRssBytes | 89997312.000000 | 97345536.000000 | 0.924983 | 0.920413-0.959768 |

## Evidence and limits

Five Debug backend/strategy components, native and typed ASan/UBSan checks, scoped HTTP checks, five guarded ReleaseFast builds, fifteen ordinary module fixtures and five uncalled-invalid-import rejection fixtures pass before candidate measurement. The compact encoder additionally checks every current opcode, full-width fields, side ownership/move lifetime, invalid scalar/opcode input and failure-to-success error reuse.

The original include-path error, unconfigured CMake target and invalid void-return test sentinel are rejected preliminary checks. Source review found and resolved stale encoder error text and missing executable bodies at standalone/initializer boundaries. Post-removal acceptance is separately recorded. The candidate source snapshot hashes and fifteen retained binary hashes were verified before removal. No concurrent source mutation occurred during builds, tests or measurement.

3,400,000 uninstrumented responses qualify: 1,000,000 in the five-flag comparison, 400,000 in the short control, and 2,000,000 in the extended control. Each measured status, body and required header qualifies and every process exits with code zero without forced shutdown. The extended request count is a distinct disclosed experiment; its absolute scores must not replace the fixed 10k scoreboard workload.

Reproduce the candidate in an isolated checkout matching source-identities.json, applying the archived after snapshots for the five scoped files. Copy the archived scripts into a fresh generated evidence stage and run acceptance serially; do not run frozen-candidate scripts against the current retained-fix sources. The before snapshots for the two changed existing C++ files were reconstructed and checked against the previous accepted source hashes. Local retained binaries remain under zig-out/performance/cpp-compact-execution-image-2026-10-02/.

## Next investigation

The current strategy owner rejects every asynchronous function before examining its body; suspend terminators, ResumeValue, indirect calls and closures also remain excluded. This confirms a coverage boundary, not its quantified share of the Node difference. The earlier running-only profile assigns substantial weight to checked execution/scheduling, but cannot establish a speedup forecast. Next measure executed fallback bodies and compare native continuation designs, preserving hot Task calls, settlement/failure/cancellation, edge-specific roots, shared cells, host diagnostics and canonical global state. Merely removing eligibility checks would be incorrect. The compact representation experiment does not justify repeating representation tuning as the main remedy.

Warm artifacts, writes/media, peak memory, longer steady-state acceptance, platform coverage and complete native continuations remain incomplete. No completion percentage is assigned.

- [Five-flag measurements](../plan/evidence/cpp-compact-execution-image-2026-10-02/summary.json)
- [Short direct control](../plan/evidence/cpp-compact-execution-image-2026-10-02/controlled-summary.json)
- [Extended direct control](../plan/evidence/cpp-compact-execution-image-2026-10-02/long-controlled-summary.json)
- [Candidate implementation snapshots and diff](../plan/evidence/cpp-compact-execution-image-2026-10-02/component.diff)
- [Retained-fix verification](../plan/evidence/cpp-compact-execution-image-2026-10-02/post-rejection-checks.json)
- [Evidence identities](../plan/evidence/cpp-compact-execution-image-2026-10-02/SHA256-MANIFEST.json)
