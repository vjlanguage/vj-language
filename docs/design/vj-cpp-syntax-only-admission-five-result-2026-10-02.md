# C++ Syntax-only Admission: Five-strategy Comparison

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: five builds and scoped comparisons complete. The overall language performance goal remains incomplete.

## Revision and qualification

All five explicit `-Dcpp-solution` flags were built with the guarded ReleaseFast command. Retained binaries and 6,862 source identities matched their recorded hashes after measurement. The 15 ordinary-run overload value and negative controls passed. Each strategy completed ten alternating cold-source VJ/Node pairs, 19 fixed public-read paths, concurrency 16, and 10,000 validated load responses per process. All 50 pairs qualified; one million load responses passed status/body/header checks. Profiling and tracing were disabled.

## Paired VJ/Node ratios

| Flag | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.2227 | 1.1797 | 0.6786 | 1.7108 | 2.0000 | 1.1739 |
| cpp-typed-slot-interpreter | 1.1446 | 1.1011 | 0.7075 | 1.6702 | 1.6364 | 0.7234 |
| cpp-tiered-jit | 1.3233 | 1.2717 | 0.6484 | 1.8285 | 3.1204 | 1.2847 |
| cpp-trace-jit | 1.3932 | 1.3916 | 0.3905 | 2.9446 | 2.6646 | 0.9025 |
| cpp-whole-program-aot | 1.3306 | 1.2846 | 0.5940 | 1.9380 | 3.3867 | 1.3391 |

## Absolute medians and uncertainty

Each cell lists VJ / Node absolute medians and the paired-ratio 95% bootstrap interval. Time units are milliseconds; throughput is requests/second; RSS is bytes.

| Flag | Metric | VJ / Node | Ratio 95% interval |
|---|---|---:|---:|
| cpp-native-baseline | timeToReadyMs | 88.736646 / 70.317001 | 1.097030–1.428437 |
| cpp-native-baseline | timeToAllPathsReadyMs | 95.188688 / 78.256396 | 1.057290–1.362828 |
| cpp-native-baseline | throughputRequestsPerSecond | 9400.597512 / 14047.936923 | 0.620984–0.727613 |
| cpp-native-baseline | latencyP95Ms | 3.293500 / 1.915875 | 1.332515–1.945365 |
| cpp-native-baseline | cpuMsPerValidatedResponse | 0.162000 / 0.079500 | 1.936618–2.126424 |
| cpp-native-baseline | rssBytesAtEnd | 111984640.000000 / 95264768.000000 | 1.147089–1.204650 |
| cpp-typed-slot-interpreter | timeToReadyMs | 73.850396 / 64.760458 | 1.117005–1.192785 |
| cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 79.026896 / 72.121271 | 1.071241–1.141570 |
| cpp-typed-slot-interpreter | throughputRequestsPerSecond | 10422.973978 / 14774.456703 | 0.701609–0.721776 |
| cpp-typed-slot-interpreter | latencyP95Ms | 3.065646 / 1.830916 | 1.640996–1.692522 |
| cpp-typed-slot-interpreter | cpuMsPerValidatedResponse | 0.125500 / 0.077000 | 1.602828–1.644737 |
| cpp-typed-slot-interpreter | rssBytesAtEnd | 70205440.000000 / 97157120.000000 | 0.718225–0.755960 |
| cpp-tiered-jit | timeToReadyMs | 86.663583 / 65.050521 | 1.295195–1.354899 |
| cpp-tiered-jit | timeToAllPathsReadyMs | 93.126041 / 72.322458 | 1.240109–1.294997 |
| cpp-tiered-jit | throughputRequestsPerSecond | 9505.201440 / 14702.750704 | 0.627068–0.678714 |
| cpp-tiered-jit | latencyP95Ms | 3.326417 / 1.840083 | 1.722498–1.837603 |
| cpp-tiered-jit | cpuMsPerValidatedResponse | 0.241000 / 0.077500 | 3.056962–3.209877 |
| cpp-tiered-jit | rssBytesAtEnd | 125206528.000000 / 97632256.000000 | 1.274900–1.310035 |
| cpp-trace-jit | timeToReadyMs | 88.839958 / 67.291604 | 1.194178–1.501658 |
| cpp-trace-jit | timeToAllPathsReadyMs | 99.604917 / 75.352750 | 1.177926–1.501466 |
| cpp-trace-jit | throughputRequestsPerSecond | 5623.401063 / 14361.057032 | 0.374386–0.432663 |
| cpp-trace-jit | latencyP95Ms | 5.520167 / 1.864562 | 2.263874–3.116584 |
| cpp-trace-jit | cpuMsPerValidatedResponse | 0.211500 / 0.079000 | 2.493976–2.789474 |
| cpp-trace-jit | rssBytesAtEnd | 88145920.000000 / 97591296.000000 | 0.900085–0.941269 |
| cpp-whole-program-aot | timeToReadyMs | 81.561562 / 61.604084 | 1.236376–1.344898 |
| cpp-whole-program-aot | timeToAllPathsReadyMs | 88.118334 / 69.024313 | 1.218076–1.290030 |
| cpp-whole-program-aot | throughputRequestsPerSecond | 8930.420078 / 15000.866763 | 0.587140–0.598877 |
| cpp-whole-program-aot | latencyP95Ms | 3.514396 / 1.814583 | 1.920136–1.956022 |
| cpp-whole-program-aot | cpuMsPerValidatedResponse | 0.254000 / 0.075000 | 3.364298–3.413333 |
| cpp-whole-program-aot | rssBytesAtEnd | 130285568.000000 / 97476608.000000 | 1.334454–1.348810 |

## Interpretation and next work

This revision removes provisional exported-symbol/type construction from parse-only graph discovery. It does not eliminate generic IR. The measurements do not establish a causal speedup over the previous revision: those revision samples were collected separately, and Node controls varied. A lower relative ratio alone is insufficient. Backend runtime differences remain substantial; startup architecture work cannot be presented as a throughput improvement.

Warm artifacts, authenticated/mutating/media/HTML routes, long-run stability, peak RSS, and graceful shutdown remain unqualified here. The next implementation target remains the authoritative checked-program-to-CFG producer, with full static checking before effects and ordinary-path equivalence gates. Rust remains outside this implementation stage.

Evidence prefix: `../plan/evidence/cpp-syntax-only-admission-five-`; the result JSON retains complete distributions, pair counts, ratios, and confidence intervals. Build scripts, commands, source identities, binary hashes, fixture results, and raw benchmark logs are retained.
