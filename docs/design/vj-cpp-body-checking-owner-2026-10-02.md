# C++ Function Body Checking Owner

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: qualified for the fixed public-read contract; full-goal acceptance remains open.

## Evidence and selected boundary

Current retained products spend approximately 18 ms in semantic graph admission and 4.1 ms in typed execution preparation. Three complete frontend profiles without per-declaration logging attribute approximately 3.1 ms to type resolution and 3.8 ms to validation across 51 dependencies; these totals contain different work and are not assumed to be fully redundant. Typed preparation separately attributes approximately 1.36 ms to copy/validation and 2.37 ms to root analysis, already using packed membership bits.

Source inspection finds the type-resolution pass pre-walks top-level named function bodies, creating parameter/local scopes and inferring lambdas. Validation then invokes TypeChecker on those same bodies; TypeChecker owns checked bindings, captures, flow context and conversion evidence. This creates overlapping expression and scope owners. The candidate removes the preliminary body walk from the C++ product.

The [Go type-checker driver](https://go.dev/src/go/types/check.go) separates declaration setup, package object checking and delayed body actions, with state scoped to checking. VJ borrows the phase ownership principle; it retains its own language semantics and full static checking before execution. Go implementation code is not copied.

## Contract

- Signature resolution, compiler host capability publication, interface relationships, global type inference and named-parameter constraint collection complete before body validation.
- TypeChecker owns named function body checking, including nested lambdas, checked lexical binding/capture identities, expression types and ordered conversions.
- Validation runs for every static dependency and uncalled body before executable publication. Definite-initialization and listener/effect checks retain their independent obligations.
- The compilation session owns all source and semantic objects until CFG capture completes. Execution performs no source lookup or type inference.
- Any newly exposed TypeChecker dependency must be resolved in its proper owner; restoring an unconditional competing body checker is not the target design.

Global inference and inline struct/impl method resolution still need their own ownership inventory. The candidate must not be described as a complete semantic frontend rewrite. The non-C++ historical frontend retains its old compile-time path; the five selected C++ products use the new owner without a runtime selector.

## Migration and acceptance

Remove the named body pre-walk in the C++ type-resolution pass, qualify contextual/direct/nested lambdas, captures, forward and imported calls, local scopes, optional conversions, suspension and errors in uncalled dependency bodies. Check metadata is produced by validation without preliminary body annotations. Run the appropriate semantic and sanitizer gates, then build all five products from one frozen candidate. Compare retained old/new products and Node using the unchanged equivalent public-read contract. Expected benefit is bounded by the redundant subset of the measured type-resolution pass, not the entire semantic duration. Startup, runtime and memory effects are currently unknown. Rust is not modified.

## Coverage ownership migration

Removing the preliminary body walk exposed match obligations previously owned only by that walk. Pure structural helpers now live in `include/vj/semantic/match_coverage.hpp`; TypeChecker checks binding consistency, duplicate bindings, ordered coverage and closed-enum exhaustiveness after arm validation. Hard enum coverage uses canonical checked declaration and variant identities, including imported aliases. Guarded patterns add no unconditional coverage. Dynamic-array payload patterns are conservatively refutable because matching their length is a runtime constraint. Empty closed-enum matches also require validation.

Initial ordinary-command negative fixtures reject uncalled invalid bodies before user effects. Existing match runtime fixtures using the global `assert` intrinsic fail executable-owner admission; the focused positive fixture instead checks outcomes and emits a marker through `std.io`. The direct CFG currently rejects an OR-only exhaustive enum match, so that separate lowering limitation is not counted as successful runtime coverage. All-five acceptance and equivalent performance comparisons remain pending.

## Retained old/new control

Ten alternating retained typed-slot pairs validate 400,000 VJ/Node responses through the unchanged ordinary public-read workload (19 paths, 10,000 requests per child, concurrency 16). Cache and tracing are disabled. Required response bodies, headers and graceful child exit all qualify.

| Metric | Retained old median | Candidate median | Paired candidate/old median | Bootstrap 95% interval | Interpretation |
| --- | ---: | ---: | ---: | --- | --- |
| Health readiness | 50.462 ms | 47.806 ms | 0.93157 | 0.89471–1.01322 | Improvement unconfirmed |
| All paths ready | 58.249 ms | 55.463 ms | 0.94168 | 0.90848–1.01190 | Improvement unconfirmed |
| Throughput | 10,741.62 req/s | 10,761.57 req/s | 0.99812 | 0.98896–1.00285 | No established change |
| CPU/response | 0.1220 ms | 0.1215 ms | 1.00000 | 0.99180–1.00826 | No established change |
| End RSS | 51,150,848 bytes | 47,816,704 bytes | 0.93449 | 0.93248–0.93656 | 6.55% reduction |
| p95 latency | 2.9474 ms | 2.9440 ms | 1.00131 | 0.99734–1.00412 | No established change |

Intervals use 10,000 seeded paired bootstrap resamples of medians, seed 20261002. The intervals describe this sample, not platform-wide guarantees. A lower median with an interval crossing one is not an established startup speedup. The owner change reduces retained memory and removes a competing semantic traversal; it does not establish a runtime throughput gain.

Five guarded ReleaseFast products pass 50 ordinary source checks, including the six body-owner fixtures. The guarded Debug semantic target passes 175/175. A scoped C++ source review approved the migration after the array and guard fixes. No Rust source changed. clang-tidy and cppcheck were unavailable in PATH; no static-analyzer result is claimed. Imported aliases can still miss unreachable-arm warnings because the warning helper compares source spellings; hard coverage uses canonical identities. Local type-declaration probes remain inconclusive: baseline and candidate both rejected the tested forms, and one interface probe was syntactically invalid. These probes do not establish language support or preservation.

## Current equivalent Node comparison

Five ten-pair sweeps qualify 1,000,000 responses. All 30 sampled median and interval gates pass. These are current frozen-product results; they do not establish warm-start, peak-memory, long-duration, cross-platform or broader application acceptance. No previous score was reused.

| Backend | Ready ratio | All paths ratio | Throughput ratio | p95 ratio | CPU/response ratio | End RSS ratio |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-typed-slot-interpreter | 0.7712 | 0.7594 | 0.7430 | 1.5702 | 1.5621 | 0.4922 |
| cpp-native-baseline | 0.9417 | 0.9123 | 0.8328 | 1.3986 | 1.6742 | 0.8608 |
| cpp-tiered-jit | 0.9018 | 0.8742 | 0.8233 | 1.4188 | 1.8105 | 0.9839 |
| cpp-trace-jit | 0.9542 | 0.9319 | 0.7299 | 1.6110 | 1.5974 | 0.6648 |
| cpp-whole-program-aot | 0.9210 | 0.9026 | 0.8336 | 1.4173 | 1.6259 | 0.8709 |

Each cell is a paired VJ/Node ratio. Lower is preferable except throughput. Absolute medians and observed ranges follow; CI ratios are preserved in `summary.json`.

| Backend / metric | VJ median | VJ min–max | Node median | Node min–max | Ratio 95% interval |
| --- | ---: | --- | ---: | --- | --- |
| cpp-typed-slot-interpreter / readyMs | 46.648813 | 45.234875–51.302834 | 60.938603 | 60.145208–67.982000 | 0.728224–0.781943 |
| cpp-typed-slot-interpreter / allPathsReadyMs | 51.542479 | 49.986125–57.279500 | 68.396646 | 67.464041–75.573542 | 0.730790–0.772304 |
| cpp-typed-slot-interpreter / throughput | 10881.643367 | 10759.316825–11042.171668 | 14647.459567 | 14167.621253–14892.180598 | 0.729055–0.756819 |
| cpp-typed-slot-interpreter / p95Ms | 2.907395 | 2.876875–2.943833 | 1.847688 | 1.822167–1.883666 | 1.555799–1.592266 |
| cpp-typed-slot-interpreter / cpuMsPerResponse | 0.121000 | 0.119000–0.122000 | 0.077000 | 0.076000–0.080000 | 1.534972–1.592105 |
| cpp-typed-slot-interpreter / endRssBytes | 47742976.000000 | 47546368.000000–48250880.000000 | 96976896.000000 | 92504064.000000–97550336.000000 | 0.489912–0.515404 |
| cpp-native-baseline / readyMs | 64.090167 | 58.462459–96.548709 | 68.058125 | 59.880000–74.802416 | 0.866903–0.987691 |
| cpp-native-baseline / allPathsReadyMs | 69.732667 | 63.210333–108.781417 | 75.326729 | 67.247417–84.022583 | 0.847128–0.980960 |
| cpp-native-baseline / throughput | 10995.568627 | 7954.718560–12853.711370 | 13017.591809 | 10247.957888–14960.076246 | 0.791979–0.890408 |
| cpp-native-baseline / p95Ms | 2.860646 | 2.420125–4.867375 | 2.078542 | 1.817792–3.298042 | 1.255943–1.475943 |
| cpp-native-baseline / cpuMsPerResponse | 0.141000 | 0.123000–0.190000 | 0.084500 | 0.075000–0.095000 | 1.597629–1.738974 |
| cpp-native-baseline / endRssBytes | 83894272.000000 | 83394560.000000–84213760.000000 | 97402880.000000 | 92471296.000000–97959936.000000 | 0.857119–0.897837 |
| cpp-tiered-jit / readyMs | 62.646041 | 57.489292–66.087833 | 67.520104 | 59.778042–99.971291 | 0.852036–0.955784 |
| cpp-tiered-jit / allPathsReadyMs | 68.284875 | 62.477417–71.537166 | 75.425937 | 66.752042–108.350166 | 0.845328–0.925319 |
| cpp-tiered-jit / throughput | 11618.279930 | 9621.863960–12228.344783 | 14492.124807 | 12820.539530–14934.503800 | 0.787892–0.833803 |
| cpp-tiered-jit / p95Ms | 2.644458 | 2.588458–3.428417 | 1.868063 | 1.809625–2.159625 | 1.390152–1.450683 |
| cpp-tiered-jit / cpuMsPerResponse | 0.142000 | 0.138000–0.162000 | 0.078500 | 0.076000–0.086000 | 1.768933–1.844156 |
| cpp-tiered-jit / endRssBytes | 96157696.000000 | 95944704.000000–96714752.000000 | 97771520.000000 | 93011968.000000–98222080.000000 | 0.981113–1.008616 |
| cpp-trace-jit / readyMs | 62.813292 | 55.409834–65.477334 | 65.944209 | 60.649750–84.206500 | 0.882770–0.973159 |
| cpp-trace-jit / allPathsReadyMs | 68.793833 | 60.279667–70.313708 | 73.211270 | 68.035917–92.015042 | 0.865598–0.956803 |
| cpp-trace-jit / throughput | 10677.650744 | 10224.634358–10788.243939 | 14642.694938 | 13622.813581–15336.924439 | 0.719024–0.743576 |
| cpp-trace-jit / p95Ms | 2.965750 | 2.942417–3.005458 | 1.842021 | 1.763541–2.053708 | 1.589170–1.632179 |
| cpp-trace-jit / cpuMsPerResponse | 0.122500 | 0.121000–0.124000 | 0.077000 | 0.074000–0.081000 | 1.564103–1.626667 |
| cpp-trace-jit / endRssBytes | 64421888.000000 | 64258048.000000–64684032.000000 | 97091584.000000 | 92618752.000000–98025472.000000 | 0.661473–0.684045 |
| cpp-whole-program-aot / readyMs | 58.024667 | 57.481750–65.007083 | 65.448000 | 58.987292–73.447459 | 0.882669–0.959005 |
| cpp-whole-program-aot / allPathsReadyMs | 63.554834 | 62.474250–71.994625 | 73.263833 | 66.203584–81.956417 | 0.869852–0.944717 |
| cpp-whole-program-aot / throughput | 12231.251969 | 11291.737087–12410.233292 | 14690.657342 | 13814.787119–14993.915289 | 0.818693–0.838331 |
| cpp-whole-program-aot / p95Ms | 2.586562 | 2.555583–2.781916 | 1.842146 | 1.810125–2.017167 | 1.395031–1.425584 |
| cpp-whole-program-aot / cpuMsPerResponse | 0.124500 | 0.123000–0.133000 | 0.077500 | 0.075000–0.080000 | 1.604082–1.644737 |
| cpp-whole-program-aot / endRssBytes | 83091456.000000 | 82853888.000000–83427328.000000 | 95420416.000000 | 92569600.000000–98172928.000000 | 0.850226–0.894747 |

Timing units are milliseconds, throughput requests/second and RSS bytes. These runs use macOS ARM64 ReleaseFast with LLVM 18.1.8 on Apple M4; exact build paths, input hashes, workload, fixture and environment are in the raw records. A cold source run means no reusable VJ compilation artifact; filesystem page-cache eviction is not claimed.

## Current startup attribution and next investigation

Three complete frontend diagnostic runs per revision (without per-declaration logging) show cumulative dependency type-resolution medians of 3.135 ms retained old versus 1.830 ms candidate. Validation remains 3.839 versus 3.821 ms. This supports eliminating overlapping resolution work, not eliminating full body checking. Diagnostic log overhead and separate run ordering prevent interpreting these as a controlled whole-startup speedup. Both graphs contain 51 modules and 168 edges. Each dependency is parsed once.

Three separate traced candidate runs put semantic analysis at 17.168 ms, containing 16.655 ms dependency preparation, followed by direct checked CFG lowering at 6.183 ms and typed-program preparation at 4.082 ms. Listener-ready trace elapsed time is 30.114 ms; this is a different clock boundary from parent-observed HTTP readiness. `startup.end` follows scheduler completion and must not be used as listener startup time. Nested graph/load/resolve/publication timers are not additive.

The remaining largest startup owner is complete dependency graph admission, combining parsing, package resolution and checking. The next investigation should quantify its exclusive costs and retained graph/type allocations before selecting another replacement. Typed-program preparation's separate baseline profile attributes approximately 1.36 ms to copy/validation and 2.37 ms to root analysis; root liveness already uses packed bit sets. No future speedup is promised. Runtime CPU remains 1.56–1.81 times Node in this public-read workload, so request execution needs an independent cost attribution; reducing cold preparation does not explain away that gap.

## Evidence and reproduction

### Resource provenance correction

The 7,287-input manifest below omitted `engine/stdlib`. Retained binaries did not include their adjacent installed standard-library resources and could read the repository fallback. Current resources match the installed products, but the old manifest does not establish historical resource identity. Treat these performance results as having that provenance limitation; the phrase "frozen-product" above does not establish a fully frozen resource bundle. See [the corrected retention and async boundary record](vj-cpp-async-compilation-boundary-2026-10-02.md). Newly retained complete bundles require fresh qualification and measurement before publishing fully frozen performance conclusions.

[Retained raw records and SHA-256 manifest](../plan/evidence/cpp-body-checking-owner-2026-10-02/SHA256SUMS.json) include 7,287 source identities, 15 retained binary identities, exact commands, complete diagnostic stderr, 50 ordinary checks, 175 semantic results, old/new controls and current Node sweeps. Local products remain under `zig-out/performance/cpp-preparation-ownership-2026-10-02/<backend>/bin`; retained old products remain under `zig-out/performance/cpp-checked-conversion-cfg-2026-10-02/<backend>/bin`. The source-delta record verifies that this stage changed no Rust or Cargo input.

Run these scripts from the repository root against the frozen inputs and retained products, serially. Raw benchmark JSON records the dataset, paths, request mix and runtime identities.

```sh
python3 zig-out/performance/cpp-preparation-ownership-2026-10-02/qualify_sources.py
python3 zig-out/performance/cpp-preparation-ownership-2026-10-02/controlled_typed.py
python3 zig-out/performance/cpp-preparation-ownership-2026-10-02/compare_five.py
python3 zig-out/performance/cpp-preparation-ownership-2026-10-02/summarize_five.py
```

No commit or push was performed. Existing unrelated worktree changes were retained.
