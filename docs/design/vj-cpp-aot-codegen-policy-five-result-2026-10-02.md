# C++ AOT Session Code-Generation Policy: Measured Results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: policy ownership correction retained with a measured runtime tradeoff. Overall goal incomplete.

## Root cause and selected boundary

Six instrumented ordinary application runs place machine code generation at 90.94% median of AOT compiler-thread CPU (90.78–91.18%). The worker declares a FAST compilation session, but its object target builder previously omitted that policy and used the LLVM default. The candidate maps the declared object-session policy exactly as the native IR compiler does: FAST to LLVM None and OPTIMIZING to LLVM Default. Standalone optimizing object emission retains its prior default.

This is a target-policy ownership change, not an ABI, scheduler, function-identity, collection or publication change. AOT still emits and links real relocatable object bytes; full application AOT and portable warm artifacts remain incomplete. No Rust/Cargo input changed. Phase instrumentation was removed and all 7,274 accepted source identities were verified before applying the two-file policy/test change.

The [design](vj-cpp-aot-codegen-policy-2026-10-02.md) records the tradeoff and alternatives; [phase attribution](vj-cpp-aot-phase-attribution-2026-10-02.md) records diagnostics and mature implementation references. Compiler-job intervals include startup/load/shutdown and cannot be subtracted from timed request CPU. LLVM None can trade runtime code quality for lower compilation cost; the controlled longer workload evaluates that risk.

## Measurement contract

The fixed 19 public-read routes, populated SQLite fixture, status/content/header oracle, concurrency 16 and normal source `vj run vjblog/api.vj` path are unchanged. Source/artifact cache is disabled, without an operating-system page-cache flush. Five frozen ReleaseFast products each ran ten VJ/Node pairs at 10,000 measured requests per process, qualifying 1,000,000 responses.

Controlled previous/new AOT comparison alternates revision order and retains contemporary Node controls: ten pairs at 10,000 requests (400,000 qualified responses) and five pairs at 120,000 requests (2,400,000 qualified responses). Every counted response is semantically qualified and every process exits normally without forced shutdown. The longer run is an amortization check, not long-run stability acceptance. End RSS is not peak memory.

Ratios are paired medians. Intervals use a paired median bootstrap with 10,000 samples and seed 20261002. Current sampled gates require both median and interval within the 2x time/resource or 0.5x throughput boundary; they apply only to the measured workload. Five longer pairs provide less statistical strength than ten short pairs.

## Current five C++ products

| Strategy | Ready ratio | All paths ready ratio | Throughput ratio | p95 ratio | CPU/response ratio | End RSS ratio | Sampled gates |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| cpp-native-baseline | 1.0240 | 0.9801 | 0.7732 | 1.5074 | 1.7303 | 0.9175 | Pass |
| cpp-typed-slot-interpreter | 0.8023 | 0.7838 | 0.7109 | 1.6479 | 1.6225 | 0.5502 | Pass |
| cpp-tiered-jit | 1.0358 | 1.0053 | 0.7880 | 1.4790 | 1.8570 | 1.0575 | Pass |
| cpp-trace-jit | 1.0327 | 0.9917 | 0.6923 | 1.6946 | 1.6667 | 0.7220 | Pass |
| cpp-whole-program-aot | 1.0559 | 1.0354 | 0.7870 | 1.4881 | 1.6556 | 0.9302 | Pass |

### cpp-native-baseline

| Metric | VJ absolute median | Node absolute median | Paired ratio [95% interval] | Observed paired ratio range | Gate |
| --- | ---: | ---: | --- | --- | --- |
| readyMs | 62.626354 | 60.570208 | 1.0240 [0.9834, 1.0714] | 0.5306–1.0917 | Pass |
| allPathsReadyMs | 68.351604 | 67.978959 | 0.9801 [0.9534, 1.0365] | 0.5620–1.0495 | Pass |
| throughput | 11665.932381 | 15095.865382 | 0.7732 [0.7701, 0.7791] | 0.7529–0.7844 | Pass |
| p95Ms | 2.726167 | 1.808812 | 1.5074 [1.5018, 1.5129] | 1.4921–1.5258 | Pass |
| cpuMsPerResponse | 0.131000 | 0.075500 | 1.7303 [1.7237, 1.7533] | 1.7105–1.7867 | Pass |
| endRssBytes (MiB) | 85.453125 | 92.968750 | 0.9175 [0.9164, 0.9204] | 0.9156–0.9236 | Pass |

### cpp-typed-slot-interpreter

| Metric | VJ absolute median | Node absolute median | Paired ratio [95% interval] | Observed paired ratio range | Gate |
| --- | ---: | ---: | --- | --- | --- |
| readyMs | 51.771084 | 63.957417 | 0.8023 [0.7819, 0.8865] | 0.7559–0.9087 | Pass |
| allPathsReadyMs | 56.579771 | 71.219646 | 0.7838 [0.7698, 0.8615] | 0.7476–0.9256 | Pass |
| throughput | 10665.856651 | 14987.525199 | 0.7109 [0.7047, 0.7162] | 0.7016–0.7279 | Pass |
| p95Ms | 2.996521 | 1.812916 | 1.6479 [1.6326, 1.6613] | 1.6295–1.6737 | Pass |
| cpuMsPerResponse | 0.122000 | 0.076000 | 1.6225 [1.5975, 1.6291] | 1.5696–1.6486 | Pass |
| endRssBytes (MiB) | 50.859375 | 92.515625 | 0.5502 [0.5456, 0.5746] | 0.5420–0.5772 | Pass |

### cpp-tiered-jit

| Metric | VJ absolute median | Node absolute median | Paired ratio [95% interval] | Observed paired ratio range | Gate |
| --- | ---: | ---: | --- | --- | --- |
| readyMs | 63.141979 | 60.764145 | 1.0358 [0.9753, 1.0800] | 0.8850–1.0904 | Pass |
| allPathsReadyMs | 68.501083 | 67.941646 | 1.0053 [0.9377, 1.0412] | 0.8971–1.0470 | Pass |
| throughput | 11927.303711 | 15082.342163 | 0.7880 [0.7822, 0.7994] | 0.7072–0.8105 | Pass |
| p95Ms | 2.669750 | 1.802229 | 1.4790 [1.4715, 1.4953] | 1.4630–1.5617 | Pass |
| cpuMsPerResponse | 0.140000 | 0.076000 | 1.8570 [1.8289, 1.8800] | 1.7722–1.9342 | Pass |
| endRssBytes (MiB) | 98.273438 | 93.031250 | 1.0575 [1.0546, 1.0820] | 1.0491–1.1087 | Pass |

### cpp-trace-jit

| Metric | VJ absolute median | Node absolute median | Paired ratio [95% interval] | Observed paired ratio range | Gate |
| --- | ---: | ---: | --- | --- | --- |
| readyMs | 63.390938 | 61.995458 | 1.0327 [0.9659, 1.0598] | 0.9343–1.0624 | Pass |
| allPathsReadyMs | 68.588542 | 69.452146 | 0.9917 [0.9465, 1.0187] | 0.9139–1.0256 | Pass |
| throughput | 10387.269440 | 14971.982897 | 0.6923 [0.6863, 0.6977] | 0.6794–0.7011 | Pass |
| p95Ms | 3.068812 | 1.812417 | 1.6946 [1.6867, 1.7027] | 1.6600–1.7446 | Pass |
| cpuMsPerResponse | 0.125000 | 0.075000 | 1.6667 [1.6406, 1.6824] | 1.6234–1.6933 | Pass |
| endRssBytes (MiB) | 67.046875 | 92.812500 | 0.7220 [0.7204, 0.7380] | 0.7170–0.7548 | Pass |

### cpp-whole-program-aot

| Metric | VJ absolute median | Node absolute median | Paired ratio [95% interval] | Observed paired ratio range | Gate |
| --- | ---: | ---: | --- | --- | --- |
| readyMs | 64.842416 | 61.038354 | 1.0559 [1.0032, 1.0944] | 0.9751–1.1640 | Pass |
| allPathsReadyMs | 69.696354 | 68.028291 | 1.0354 [0.9737, 1.0594] | 0.9423–1.1183 | Pass |
| throughput | 11958.022783 | 15103.844104 | 0.7870 [0.7843, 0.7981] | 0.7749–0.8072 | Pass |
| p95Ms | 2.667833 | 1.800271 | 1.4881 [1.4755, 1.4941] | 1.4690–1.4969 | Pass |
| cpuMsPerResponse | 0.125000 | 0.075000 | 1.6556 [1.6490, 1.6892] | 1.6400–1.7027 | Pass |
| endRssBytes (MiB) | 84.710938 | 91.070312 | 0.9302 [0.9136, 0.9539] | 0.9099–0.9631 | Pass |

## Controlled 10,000-request AOT comparison

| Metric | Previous absolute median | New absolute median | New/previous paired ratio [95% interval] | Observed paired ratio range |
| --- | ---: | ---: | --- | --- |
| timeToReadyMs | 62.095688 | 62.179041 | 1.0008 [0.9324, 1.0366] | 0.9108–1.0943 |
| timeToAllPathsReadyMs | 71.123583 | 70.810229 | 0.9977 [0.9404, 1.0313] | 0.9201–1.0701 |
| throughputRequestsPerSecond | 11543.971476 | 11748.154807 | 1.0198 [1.0102, 1.0273] | 0.9448–1.0491 |
| cpuMsPerValidatedResponse | 0.193500 | 0.126000 | 0.6537 [0.6462, 0.6606] | 0.6364–0.6927 |
| rssBytes (MiB) | 98.468750 | 84.734375 | 0.8592 [0.8577, 0.8643] | 0.8499–0.8696 |
| latencyMs.p95 | 2.741124 | 2.703834 | 0.9867 [0.9741, 0.9955] | 0.9476–1.0521 |

## Controlled 120,000-request AOT comparison

| Metric | Previous absolute median | New absolute median | New/previous paired ratio [95% interval] | Observed paired ratio range |
| --- | ---: | ---: | --- | --- |
| timeToReadyMs | 63.124209 | 66.054458 | 1.0477 [0.9164, 1.0918] | 0.9164–1.0918 |
| timeToAllPathsReadyMs | 72.218875 | 74.471041 | 1.0334 [0.9235, 1.0791] | 0.9235–1.0791 |
| throughputRequestsPerSecond | 12475.182454 | 11910.400834 | 0.9554 [0.9409, 0.9657] | 0.9409–0.9657 |
| cpuMsPerValidatedResponse | 0.114167 | 0.112833 | 0.9869 [0.9825, 1.0007] | 0.9825–1.0007 |
| rssBytes (MiB) | 98.500000 | 85.000000 | 0.8625 [0.8560, 0.8649] | 0.8560–0.8649 |
| latencyMs.p95 | 2.559042 | 2.663416 | 1.0416 [1.0358, 1.0476] | 1.0358–1.0476 |

## Longer candidate versus contemporary Node

| Metric | VJ absolute median | Node absolute median | Paired VJ/Node ratio [95% interval] | Observed paired ratio range |
| --- | ---: | ---: | --- | --- |
| timeToReadyMs | 66.054458 | 67.372084 | 0.9775 [0.9166, 1.0859] | 0.9166–1.0859 |
| timeToAllPathsReadyMs | 74.471041 | 75.480084 | 0.9801 [0.9248, 1.0787] | 0.9248–1.0787 |
| throughputRequestsPerSecond | 11910.400834 | 16482.287953 | 0.7240 [0.7119, 0.7308] | 0.7119–0.7308 |
| cpuMsPerValidatedResponse | 0.112833 | 0.062417 | 1.8053 [1.7971, 1.8289] | 1.7971–1.8289 |
| rssBytes (MiB) | 85.000000 | 109.187500 | 0.7799 [0.7722, 0.7828] | 0.7722–0.7828 |
| latencyMs.p95 | 2.663416 | 1.701667 | 1.5626 [1.5581, 1.5766] | 1.5581–1.5766 |

## Correctness, scope and evidence

- All ten five-strategy backend/executor component test executions pass. The shared-object test now exercises FAST and OPTIMIZING policies: shared bodies, noncontiguous IDs, function values, recursion, rejected identities/ABI and surviving handles. Standalone object emission and linked runner tests remain.
- Fifteen ordinary module fixtures, five invalid uncalled imported-body cases rejected before side effects, and ten lifecycle cases pass.
- Read-only C++ review found no blocking policy/default/ABI issue. This is not full language or platform verification; actual relocation failure injection remains uncovered.
- Full application AOT, warm valid artifacts, broad mutation/error workloads, peak memory, long-run stability and platform parity remain incomplete or unknown. The broad goal remains active.

Reproduce serially from the repository root with the archived stage scripts: component_tests.py, build_five.py, qualify_five.py, uncalled_import.py, lifecycle_five.py, compare_five.py, summarize_five.py, controlled_aot.py and controlled_long_aot.py. Each script lives under `zig-out/performance/cpp-aot-codegen-policy-five-2026-10-02/`. Build flags, environment, workload identity, Node version, source and binary SHA-256 records are retained with raw results. The previous shared-symbol products remain separately retained; independent historical sweeps are not used as causal evidence.

Production sources and products were frozen throughout builds and measurements. Evidence prefix: `docs/plan/evidence/cpp-aot-codegen-policy-five-2026-10-02-*`, with a verified SHA-256 manifest.

## Retention decision

Retain the policy ownership correction. Every sampled short-workload metric passes its median and interval gate for all five products. The AOT short-load CPU gate changes from failing in the accepted previous product to passing on this revision. Controlled short-load CPU decreases 34.63%, end RSS decreases 14.08%, throughput increases 1.98% and p95 decreases 1.33%; startup change is inconclusive.

This is not a uniformly faster execution engine. On five longer 120,000-request pairs, throughput decreases 4.46% [3.43%, 5.91% decrease] and p95 increases 4.16% [3.58%, 4.76% increase]. CPU change is inconclusive (ratio 0.9869, interval 0.9825–1.0007); end RSS decreases 13.75%. Every longer candidate/Node metric remains within the disclosed initial boundary, including CPU 1.8053x [1.7971, 1.8289]. Each loss is retained explicitly; CPU and memory gains do not erase the throughput or latency loss.

The correction preserves one policy owner and improves ordinary source-run compilation cost while keeping all measured metrics within their current gates. It does not establish the best sustained-execution policy. Further work must compare compilation cost and generated-code quality through a coherent execution-tier/artifact design, without load-length selectors, prepared paths or benchmark exceptions. The true full-program AOT and portable artifact boundary remains a required open component. No conclusion about full language performance or long-run stability follows from these public-read runs.
