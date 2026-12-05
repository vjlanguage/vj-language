# Current C++ frontend and runtime cost refresh

## Status and version

This is new diagnostic evidence for the frozen [typed aggregate primitive product](vj-cpp-language-primitive-five-result-2026-10-02.md), not another performance improvement. No production input, Rust file or Cargo input changed. All 7,312 source identities and retained binary identities were verified; installed-resource hashes were checked in the frontend summary. The five-strategy uninstrumented scores remain the primitive-stage results.

## Frontend experiment

Six fresh ordinary `vj run vjblog/api.vj` processes used the retained typed-slot ReleaseFast product, full transitive static checking, the populated fixture and disabled source/adjacent artifact selection. Each validated all 19 fixed public read paths and exited normally. Separate fixture provisioning validates 30 requests per invocation. Source-cache disabling does not purge the OS page cache or establish a reboot-cold disk experiment.

Three runs record module/pass totals, and three add detailed declaration logging. Their order and logging differ; do not compare them as an A/B experiment or subtract detailed-log overhead. All durations below are diagnostic wall-clock intervals with logging/clock overhead, not benchmark scores or exclusive CPU costs.

| Interval | Module-total runs, min–max ms | Detailed runs, min–max ms |
| --- | ---: | ---: |
| Complete semantic analysis | 19.970–23.810 | 21.277–21.782 |
| Graph discovery/loading/edge processing | 10.565–12.137 | 8.534–8.823 |
| Parsed-module checking/publication | 8.844–11.074 | 12.045–12.261 |
| Sum of dependency parse records | 4.223–4.836 | 3.862–4.003 |
| Sum of declaration collection pass records | 1.001–1.285 | 3.195–3.247 |
| Sum of type resolution pass records | 1.905–2.598 | 1.809–1.854 |
| Sum of validation pass records | 3.895–4.313 | 4.859–4.954 |
| Checked CFG lowering | 6.486–7.777 | 5.928–6.134 |
| Typed-program setup | 3.677–4.097 | 3.652–3.695 |

Scopes are nested: parsing is inside loading/graph preparation, and module passes are inside module checking. They cannot be added to complete semantic analysis or treated as removable cost. The complete 51-module graph contains 168 edges. Each process has exactly 51 dependency parse records with 51 distinct canonical paths and 153 distinct module/pass records. Detailed logs have 693 distinct outer declaration-validation keys per process, with no duplicate source/declaration key. These are declaration records, not counts of function bodies. They do not prove that every inner AST traversal occurs once.

Source inspection confirms that `VJ_CPP_PRODUCT_EXECUTION` excludes the legacy type-resolution function-body prewalk; the ordinary declaration validation owner remains. The prior generic IR construction phase is absent. Thus the historical 75 ms generic-IR interval and a hypothesis of repeated parsing of the same dependency cannot explain this frozen version. Necessary checking still has a real cost, and nested expression inference, effects, initialization and other inner traversals require further attribution before fusion/removal is justified.

The largest measured startup region remains complete graph admission/checking. No single unnecessary mechanism is established as its largest root cause. Do not remove validation of uncalled bodies, invent lazy-error semantics, or rewrite a parser solely because this interval exists.

## Running-only CPU experiment

Serial Time Profiler recordings sampled the current native VJ product and the same Node equivalent application during 300,000-response loads per runtime. Both loads validated status/content/header contracts and normal shutdown, for 600,000 diagnostic responses. Startup was excluded by attaching after the ordinary process entered load. Waiting threads were excluded. VJ contains 17,188 Running samples; Node contains 12,456. Instrumented throughput/CPU values are not used as performance scores.

The named-stack classifications below are mutually exclusive within each runtime. Collector/compiler ancestry has precedence in the VJ classifier; Node uses its own named language/native categories. These are diagnostic ownership labels with different boundaries, not a common normalized differential CPU budget.

| Runtime | Named region | Sample share |
| --- | --- | ---: |
| VJ | SQLite/database | 36.57% |
| VJ | Checked execution/scheduler | 24.87% |
| VJ | Host/value runtime | 18.89% |
| VJ | HTTP transport/dispatch | 10.55% |
| VJ | Collector | 8.56% |
| VJ | Compiler | 0.56% |
| Node | SQLite/database | 61.66% |
| Node | Language runtime/JavaScript | 27.78% |
| Node | Transport/native services | 8.39% |
| Node | Collector | 2.18% |

VJ has 1,406 unknown leaf samples and 5,523 samples with an unknown frame somewhere in the stack. Known ancestors may classify unresolved generated frames; the tiny other/unresolved bucket does not mean full symbol coverage. The two profiles cover different recording windows, achieved response rates and native SQLite builds. Percentages cannot be subtracted or multiplied by an unrelated benchmark ratio to claim an exact removable CPU gap.

Independent inclusive VJ known-frame attribution finds continuation callbacks in 10.12% of sample weight, primitive execution in 6.63%, record helpers in 4.77%, array helpers in 3.36%, root tracing in 3.83%, sweeping in 3.02%, logical value copying in 2.26% and allocation in 1.64%. These overlap; never sum them. SQLite preparation appears in 20.28% of VJ inclusive sample weight, but Node also spends substantial time in database execution and parsing. Both applications already retain connections; VJ is not opening a new SQLite connection for every query. Large database weight alone does not identify the unique language-performance cause.

## Decision changed by this evidence

1. Reject repeated dependency parsing and the retired generic-IR interval as current startup explanations. Investigate inside the canonical graph/checking owner before replacing its algorithms; preserve complete static checking before effects.
2. Do not prioritize another execution-language switch or broad JIT policy change. Background compiler work is small in this running-only window, while checked execution, value operations and collection remain material general runtime costs.
3. Continue toward explicit checked places, Copy/Move/Borrow and verified lifetime/escape facts. The first primitive migration still materializes values and dispatches internal helpers, and aggregate copies still allocate logical entries. Removing copies without proof is invalid. Quantify temporary ownership, helper admission and collector work on this exact revision before selecting which implementation to replace next; do not treat one small copy leaf as the full remaining gap.
4. Keep sustained application comparisons, effective-artifact warm startup, first-valid-request distributions, peak memory, other application/error/write/abort workloads and broader platform validation open. A diagnostic refresh does not close these acceptance gaps.

[Go compiler documentation](https://go.dev/src/cmd/compile/README) separates syntax, type checking, compiler representations, lowering and liveness, and records indexed checked package exports. It supports clear stage ownership and reuse of established facts; it does not show that several compiler passes are automatically redundant. [Rust MIR documentation](https://rustc-dev-guide.rust-lang.org/mir/index.html) provides a structured control-flow representation for analyses; applying that idea requires explicit VJ ownership and lifecycle invariants. Neither source supplies a predicted VJ speedup. The pending detailed ownership contract is recorded in the [primitive-boundary design](vj-cpp-language-primitive-ownership-boundary-2026-10-02.md).

## Evidence and reproduction

[SHA-256 archive manifest](../plan/evidence/cpp-current-frontend-cost-2026-10-02/SHA256SUMS.json) (unavailable) covers full frontend logs/traces, distinct parse/pass records, qualification results, source/binary/resource identities, sampler options/tool output, exported Running stacks, classifiers and summaries. Raw `.trace` bundles remain locally; exported XML is archived. Generated fixtures and executable binaries are excluded from the archive.

Run the recorded scripts serially from the repository root, retaining the primitive-stage products and resources:

```sh
python3 zig-out/performance/cpp-current-frontend-cost-2026-10-02/profile_frontend_totals.py
python3 zig-out/performance/cpp-current-frontend-cost-2026-10-02/profile_frontend_complete.py
python3 zig-out/performance/cpp-current-frontend-cost-2026-10-02/summarize_frontend.py
python3 zig-out/performance/cpp-current-frontend-cost-2026-10-02/runtime-profile/profile_runtime.py
python3 zig-out/performance/cpp-current-frontend-cost-2026-10-02/runtime-profile/node/profile_runtime.py
```

Use a fresh diagnostic directory. Frontend scripts reuse their fixture directory and overwrite their named files; preserve earlier raw records before rerunning. Runtime scripts reject an existing recording/result. Export each recording with `xcrun xctrace export --input <recording> --xpath '/trace-toc/run[@number="1"]/data/table[@schema="time-profile"]' --output <profile-directory>/time-profile.xml`, then run the adjacent `summarize_cpu.py`. Instrumentation availability and unknown symbols remain evidence limitations; sampler success alone does not establish performance parity.
