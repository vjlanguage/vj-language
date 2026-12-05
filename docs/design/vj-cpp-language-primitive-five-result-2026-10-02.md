# C++ typed aggregate primitives: implementation and measured result

## Status

The C++ product now owns array and record operations as checked language instructions. Their production generic-host lowering and product dispatch have been removed. Complete static checking remains before user-visible effects. Rust and Cargo inputs are unchanged. This is an implemented and measured replacement of one runtime boundary; the overall mainstream-language goal remains open.

The [owning design](vj-cpp-language-primitive-ownership-boundary-2026-10-02.md) explains the mature mechanisms, alternatives and ownership constraints. The historical 44/75/6 ms semantic/generic-IR/lowering sample predates the direct checked-CFG pipeline and cannot describe this version. No startup improvement is established by this change.

## Owning contract and implementation

- Checked opcodes 23 and 24 carry the aggregate operation, canonical layout and checked operand side table. They have no function operand or foreign-host identity. Both source-to-CFG and the retained generic-IR consumer emit this contract.
- One ProgramInstance borrows the canonical ValueStore. The heap must outlive the instance and all execution frames. A fresh standalone interpreter attaches its arena before execution; foreign or replacement arenas are rejected.
- Typed interpretation, native compilation, tiered compilation, trace execution and the AOT build consume the same primitive validator and runtime helper. ABI version 5 supplies a runtime-owned primitive callback distinct from the foreign-host callback. Generated code still materializes VjValue arguments internally; this is not zero-cost inlining.
- Noncollecting synchronous primitives cannot suspend or call user code. Handle, layout, arity, result, stale-generation and bounds checks remain. Primitive operands participate in liveness and later collector root maps. Canonical native session state identity also propagates into tiered and replacement code owners.
- Aggregate copy-on-write storage and independent mutable handles are preserved. This change removes foreign-boundary work; it does not remove logical copy allocations or prove an allocation-volume reduction. An explicit ownership verifier remains required before more copy elision.
- Trace runs these primitives through its ordinary interpreter owner. The AOT flag still includes demand native compilation and interpreted execution; it is not evidence of whole-application ahead-of-time execution.

## Correctness and coverage

All five ReleaseFast products were frozen against 7,312 source inputs, three binary hashes per flag and 100 adjacent installed-resource hashes. The source delta contains 16 changed existing C++ build/source files and three new C++/VJ inputs, with no Rust/Cargo input changes. Preexisting unrelated working-tree edits are outside this delta.

The five component configurations pass 25 executable checks. Sixty ordinary-source checks pass, including independent array/record mutation, append/length, closure capture, await spill/resume and rejection of invalid uncalled bodies before effects. Native ASan/UBSan aggregate and strategy checks pass; generated LLVM machine code is not sanitizer-instrumented. The focused aggregate test exercises actual strategy results, compiled continuation execution, retained/stale handles and repeated failed tiered compilation. Read-only C++ review found no remaining blocking issue. Earlier failed attempts and before/after source snapshots are retained.

Five separate instrumented application censuses validate another 50,000 responses. Native and tiered continuation counters each record 2,890,328 compiled primitive operations and zero continuation compile failures; AOT records 2,890,326. Typed and trace counters each record 6,014,330 interpreted primitive operations. Counters cover different execution owners and are not a CPU partition or a directly comparable total across backends. Synchronous compiled work is not fully described by continuation counters. Diagnostic runs are excluded from timing comparisons.

## Fixed equivalent workload

macOS ARM64 on Apple M4; ReleaseFast builds; ordinary `vj run app.vj` through the source product lane; source cache disabled. The populated VJBlog fixture exercises 19 fixed public read paths, concurrency 16, 10,000 measured requests per process, ten alternating VJ/Node rounds per flag. Status, response bodies and relevant response headers are qualified before requests count. Processes must shut down gracefully with zero exit status. All five comparisons validate 1,000,000 measured responses.

This is a short populated public-read application workload. Write/authentication/error/abort behavior, broader application families, effective-artifact warm startup, peak memory and broader platforms remain outside the performance conclusion. The reported RSS is the process's end-of-measurement RSS, not peak memory. Application readiness and qualification of all paths do not replace a separately reported first-valid-request distribution.

### Absolute medians

| Flag | Ready VJ / Node ms | All paths VJ / Node ms | Throughput VJ / Node req/s | p95 VJ / Node ms | CPU VJ / Node ms/response | End RSS VJ / Node MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 57.452 / 59.662 | 62.740 / 66.823 | 12757 / 15140 | 2.357 / 1.805 | 0.1225 / 0.0760 | 79.922 / 92.906 |
| cpp-typed-slot-interpreter | 45.344 / 59.947 | 50.017 / 67.080 | 11952 / 15188 | 2.674 / 1.801 | 0.1110 / 0.0750 | 44.578 / 92.992 |
| cpp-tiered-jit | 57.329 / 59.956 | 62.082 / 66.957 | 12886 / 15268 | 2.355 / 1.796 | 0.1270 / 0.0750 | 89.883 / 92.555 |
| cpp-trace-jit | 57.839 / 59.222 | 62.455 / 66.263 | 11713 / 15329 | 2.733 / 1.786 | 0.1130 / 0.0750 | 60.641 / 90.883 |
| cpp-whole-program-aot | 57.818 / 60.865 | 62.871 / 67.886 | 13139 / 15323 | 2.305 / 1.787 | 0.1165 / 0.0750 | 82.148 / 92.828 |

### Paired ratios and uncertainty

Entries are VJ/Node paired-ratio medians with percentile-bootstrap 95% intervals (10,000 resamples, fixed seed 20261002). These describe sampled median uncertainty, not guarantees for every run or a broad population. Throughput must be at least 0.5; the other metrics must be at most 2.0. All 30 metric medians and their intervals pass this scoped gate. A paired-ratio median need not equal the ratio of the two absolute medians.

| Flag | Ready | All paths | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 0.9664 [0.9214, 0.9855] | 0.9361 [0.8941, 0.9574] | 0.8502 [0.8388, 0.8567] | 1.3030 [1.2897, 1.3129] | 1.6093 [1.5987, 1.6250] | 0.8630 [0.8551, 0.9033] |
| cpp-typed-slot-interpreter | 0.7509 [0.7382, 0.7790] | 0.7411 [0.7288, 0.7724] | 0.7873 [0.7820, 0.7929] | 1.4878 [1.4796, 1.4947] | 1.4800 [1.4671, 1.4933] | 0.4815 [0.4789, 0.5004] |
| cpp-tiered-jit | 0.9605 [0.9377, 0.9698] | 0.9312 [0.9102, 0.9390] | 0.8462 [0.8422, 0.8485] | 1.3100 [1.3035, 1.3168] | 1.7114 [1.6933, 1.7230] | 0.9735 [0.9666, 1.0167] |
| cpp-trace-jit | 0.9718 [0.9571, 0.9987] | 0.9370 [0.9276, 0.9765] | 0.7627 [0.7606, 0.7681] | 1.5333 [1.5241, 1.5400] | 1.5133 [1.5067, 1.5375] | 0.6667 [0.6510, 0.6830] |
| cpp-whole-program-aot | 0.9457 [0.9170, 0.9847] | 0.9216 [0.8924, 0.9551] | 0.8577 [0.8551, 0.8627] | 1.2902 [1.2808, 1.2972] | 1.5600 [1.5526, 1.5743] | 0.8853 [0.8792, 0.9063] |

Raw per-round values and ratios retain the variation; do not substitute historical scores for this frozen version.

## Controlled previous/current native comparison

Ten alternating pairs compare the frozen previous `cpp-direct-cfg-continuation-2026-10-02` product with this candidate. Each process also has a fresh Node control. The same input application, populated fixture, 19 paths, concurrency, normal source path and response contract are retained. Another 400,000 measured responses qualify. Both products' installed-resource identities were verified before and after measurement.

| Metric | Previous median | Current median | Current/previous paired median [95% interval] | Conclusion |
| --- | ---: | ---: | ---: | --- |
| timeToReadyMs | 61.585229 | 61.760833 | 1.002116 [0.980995, 1.058291] | No established readiness change |
| timeToAllPathsReadyMs | 69.776792 | 69.821416 | 0.998431 [0.981515, 1.045296] | No established all-path readiness change |
| throughputRequestsPerSecond | 11962.322601 | 12642.921718 | 1.059642 [1.053645, 1.063494] | 5.96% higher throughput |
| cpuMsPerValidatedResponse | 0.129000 | 0.122000 | 0.945736 [0.938462, 0.945736] | 5.43% less CPU/response |
| rssBytes | 87228416.000000 | 83902464.000000 | 0.960173 [0.958210, 0.964299] | 3.98% lower end RSS |
| latencyMs.p95 | 2.517645 | 2.385896 | 0.946634 [0.941824, 0.954369] | 5.34% lower p95 |

These are effects of the complete recorded C++ change, including canonical tiered/session ownership fixes. They cannot be attributed solely to one instruction or extrapolated to sustained or other workloads. The short application comparison supports retaining this general primitive boundary. Longer sustained comparisons remain open.

## Remaining root-cause work

Startup and request execution remain separate tracks. Startup requires exclusive attribution of dependency discovery, parsing, declaration/type publication, complete body checking and backend admission; the old generic-IR cost cannot be reused. The primitive implementation has no confirmed startup benefit. Request work requires refreshed running-only CPU and allocation attribution on this exact version before selecting the next largest cost. Old inclusive host samples overlap and cannot quantify the remaining gap. Explicit places, ownership, moves and borrows must be designed and verified before reducing semantic aggregate copies. No unique remaining root cause is claimed.

## Evidence and reproduction

[Archived raw records, source snapshots, scripts and SHA-256 manifest](../plan/evidence/cpp-language-primitives-2026-10-02/SHA256SUMS.json) (unavailable) contain accepted and failed component attempts, source qualification, sanitizer output, five application comparisons, controlled pairs, diagnostic censuses and source/binary/resource identities. Retained runnable product bundles remain locally under `zig-out/performance/cpp-language-primitives-2026-10-02`; executable binaries are not copied into the documentation evidence archive.

From the repository root, with the recorded inputs and tools, run these scripts serially:

```sh
python3 zig-out/performance/cpp-language-primitives-2026-10-02/build_five.py
python3 zig-out/performance/cpp-language-primitives-2026-10-02/qualify_sources.py
python3 zig-out/performance/cpp-language-primitives-2026-10-02/compare_five.py
python3 zig-out/performance/cpp-language-primitives-2026-10-02/summarize_five.py
python3 zig-out/performance/cpp-language-primitives-2026-10-02/controlled_native.py
python3 zig-out/performance/cpp-language-primitives-2026-10-02/census_five.py
```

Use a fresh evidence directory for reruns. Census scripts intentionally reject appending a fresh process to an existing census. Preserve product-local resources and verify both retained bundles when reproducing the controlled comparison. Subsequent source or application changes invalidate the recorded frozen-version acceptance.
