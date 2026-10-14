# C++ Checked Binding: Five-strategy Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: scoped correctness and five-strategy comparison complete. Direct CFG production and overall goal acceptance remain incomplete.

The revision publishes checked identifier, parameter, and ordinary variable identities; consumes them in slot mapping, reads, assignment and increments; gives local identity precedence over same-named captures; and removes an invalid scalar postfix IR_COPY. This remains an intermediate migration through generic IR. Capture collection and several unchecked paths still use names. Rust was not modified.

## Evidence and measurement contract

All five explicit cpp-solution flags were rebuilt with guarded ReleaseFast commands. Forty-five ordinary execution fixtures, including wrong-result negative controls, passed. Each strategy completed ten alternating VJ/Node cold-source pairs on the same 19 public-read paths, concurrency 16, 10,000 validated load responses per process. All 50 pairs qualified, one million load responses passed status/body/header validation. Tracing and profiling were disabled. All retained binary hashes and 6,862 source hashes matched after measurement.

## Paired ratios

| Flag | Ready | All paths | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.3366 | 1.2745 | 0.6599 | 1.7373 | 2.0066 | 1.1651 |
| cpp-typed-slot-interpreter | 1.1802 | 1.1213 | 0.7056 | 1.6609 | 1.6184 | 0.7174 |
| cpp-tiered-jit | 1.3590 | 1.2989 | 0.6457 | 1.7807 | 3.1192 | 1.2897 |
| cpp-trace-jit | 1.3799 | 1.3797 | 0.3886 | 2.9598 | 2.6954 | 0.9072 |
| cpp-whole-program-aot | 1.2529 | 1.2166 | 0.6075 | 1.8868 | 3.2933 | 1.3341 |

## Absolute medians and uncertainty

Time units are milliseconds; throughput is requests/second; RSS is bytes. Ratios use paired-round medians and 95% bootstrap intervals. Full distributions and per-round execution qualification are in the raw JSON.

| Flag | Metric | VJ median | Node median | Ratio 95% interval |
|---|---|---:|---:|---:|
| cpp-native-baseline | timeToReadyMs | 81.922291 | 60.690646 | 1.265400–1.375748 |
| cpp-native-baseline | timeToAllPathsReadyMs | 87.850708 | 67.959542 | 1.219617–1.309222 |
| cpp-native-baseline | throughputRequestsPerSecond | 9966.721694 | 15049.114572 | 0.656791–0.663118 |
| cpp-native-baseline | latencyP95Ms | 3.137084 | 1.811021 | 1.729112–1.743144 |
| cpp-native-baseline | cpuMsPerValidatedResponse | 0.152000 | 0.076000 | 1.993421–2.032895 |
| cpp-native-baseline | rssBytesAtEnd | 111411200.000000 | 95584256.000000 | 1.143867–1.198590 |
| cpp-typed-slot-interpreter | timeToReadyMs | 70.843937 | 59.530292 | 1.145751–1.220125 |
| cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 75.584916 | 66.833042 | 1.104959–1.161193 |
| cpp-typed-slot-interpreter | throughputRequestsPerSecond | 10615.284566 | 15027.845583 | 0.700048–0.710583 |
| cpp-typed-slot-interpreter | latencyP95Ms | 2.997791 | 1.807063 | 1.649127–1.673955 |
| cpp-typed-slot-interpreter | cpuMsPerValidatedResponse | 0.122500 | 0.076000 | 1.601333–1.635702 |
| cpp-typed-slot-interpreter | rssBytesAtEnd | 70074368.000000 | 97615872.000000 | 0.715172–0.738926 |
| cpp-tiered-jit | timeToReadyMs | 82.471834 | 60.226500 | 1.311145–1.396921 |
| cpp-tiered-jit | timeToAllPathsReadyMs | 88.153375 | 67.329167 | 1.252653–1.340114 |
| cpp-tiered-jit | throughputRequestsPerSecond | 9739.369884 | 15099.126764 | 0.642860–0.651533 |
| cpp-tiered-jit | latencyP95Ms | 3.228833 | 1.805687 | 1.767323–1.822892 |
| cpp-tiered-jit | cpuMsPerValidatedResponse | 0.235000 | 0.075500 | 3.078947–3.146667 |
| cpp-tiered-jit | rssBytesAtEnd | 125452288.000000 | 97181696.000000 | 1.285160–1.341980 |
| cpp-trace-jit | timeToReadyMs | 84.083958 | 61.332645 | 1.294894–1.426298 |
| cpp-trace-jit | timeToAllPathsReadyMs | 93.703229 | 68.685062 | 1.306119–1.434865 |
| cpp-trace-jit | throughputRequestsPerSecond | 5855.135703 | 15103.677651 | 0.383448–0.395516 |
| cpp-trace-jit | latencyP95Ms | 5.344250 | 1.805375 | 2.921617–3.000535 |
| cpp-trace-jit | cpuMsPerValidatedResponse | 0.203500 | 0.075000 | 2.628205–2.733333 |
| cpp-trace-jit | rssBytesAtEnd | 88055808.000000 | 97132544.000000 | 0.902697–0.944819 |
| cpp-whole-program-aot | timeToReadyMs | 82.849458 | 65.719521 | 1.222147–1.370449 |
| cpp-whole-program-aot | timeToAllPathsReadyMs | 88.901688 | 72.871563 | 1.193320–1.315079 |
| cpp-whole-program-aot | throughputRequestsPerSecond | 9177.181723 | 15101.956842 | 0.603356–0.612070 |
| cpp-whole-program-aot | latencyP95Ms | 3.392458 | 1.800687 | 1.866722–1.901510 |
| cpp-whole-program-aot | cpuMsPerValidatedResponse | 0.247500 | 0.075000 | 3.271579–3.333333 |
| cpp-whole-program-aot | rssBytesAtEnd | 129409024.000000 | 97042432.000000 | 1.327337–1.363988 |

## Interpretation

No causal speedup over the previous revision is established by this separately collected comparison. Correctness fixes and checked identity publication are implemented, but cannot be presented as elimination of the compilation bottleneck. Generic IR construction and conversion remain. Warm artifacts, authentication/mutation/media/HTML, peak RSS, long-run behavior, and graceful shutdown remain separate unqualified gates. This read workload cannot establish the complete language goal.

Evidence prefix: `../plan/evidence/cpp-checked-binding-five-`, including raw benchmark JSON/logs, build commands, source identities, binary hashes and fixture outcomes. Next work remains replacing capture discovery and completing the authoritative checked-program-to-CFG producer, followed by ordinary-path qualification and equivalent measurements.
