# C++ Semantic Ownership: Five-Strategy Comparison

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: measured checkpoint; the overall language goal is incomplete.

19 public read paths; cold-source startup; concurrency 16; 10 alternating VJ/Node pairs per strategy; 10000 requests per process. All 1,000,000 responses passed status, body, and relevant-header validation. All five retained binary hashes and 1,664 source file hashes were checked after measurement. All 15 product overload value/control fixtures passed. No tracing or profiling was enabled.

## Node-relative medians

| Strategy | Ready | All paths ready | Throughput | p95 | CPU/valid response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.3469 | 1.2912 | 0.6664 | 1.7137 | 2.0268 | 1.1559 |
| cpp-typed-slot-interpreter | 1.1531 | 1.1032 | 0.6978 | 1.6685 | 1.6486 | 0.7253 |
| cpp-tiered-jit | 1.3937 | 1.3263 | 0.6415 | 1.8089 | 3.1467 | 1.2926 |
| cpp-trace-jit | 1.3867 | 1.3806 | 0.3820 | 3.0038 | 2.7316 | 0.9108 |
| cpp-whole-program-aot | 1.3137 | 1.2615 | 0.5931 | 1.9004 | 3.3699 | 1.3483 |

Ratios are VJ/Node. Higher throughput is better; lower time and resource ratios are better. Each strategy has its own alternating Node controls. End RSS is not peak memory.

## Absolute values and paired uncertainty

| Strategy | Metric | VJ median | Node median | Paired ratio median | Paired ratio 95% bootstrap interval |
|---|---|---:|---:|---:|---|
| cpp-native-baseline | timeToReadyMs | 81.537563 | 60.169604 | 1.346863 | 1.275637–1.389536 |
| cpp-native-baseline | timeToAllPathsReadyMs | 87.378646 | 67.197750 | 1.291241 | 1.228834–1.329873 |
| cpp-native-baseline | throughputRequestsPerSecond | 10127.742268 | 15199.844348 | 0.666450 | 0.649833–0.671436 |
| cpp-native-baseline | latencyP95Ms | 3.076959 | 1.801166 | 1.713715 | 1.700114–1.720356 |
| cpp-native-baseline | cpuMsPerValidatedResponse | 0.151000 | 0.075000 | 2.026847 | 2.000000–2.047297 |
| cpp-native-baseline | rssBytesAtEnd | 112476160.000000 | 97189888.000000 | 1.155942 | 1.152831–1.208311 |
| cpp-typed-slot-interpreter | timeToReadyMs | 69.716459 | 60.379375 | 1.153067 | 1.114721–1.175574 |
| cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 74.429854 | 67.480521 | 1.103245 | 1.068945–1.127341 |
| cpp-typed-slot-interpreter | throughputRequestsPerSecond | 10684.539117 | 15294.285012 | 0.697810 | 0.695233–0.699997 |
| cpp-typed-slot-interpreter | latencyP95Ms | 2.987188 | 1.791749 | 1.668503 | 1.662749–1.676003 |
| cpp-typed-slot-interpreter | cpuMsPerValidatedResponse | 0.122000 | 0.074000 | 1.648649 | 1.626667–1.648649 |
| cpp-typed-slot-interpreter | rssBytesAtEnd | 70361088.000000 | 97214464.000000 | 0.725316 | 0.721302–0.756695 |
| cpp-tiered-jit | timeToReadyMs | 83.027458 | 60.195124 | 1.393726 | 1.293759–1.415642 |
| cpp-tiered-jit | timeToAllPathsReadyMs | 88.552271 | 67.404250 | 1.326264 | 1.240699–1.348158 |
| cpp-tiered-jit | throughputRequestsPerSecond | 9752.037217 | 15290.887255 | 0.641516 | 0.633431–0.647390 |
| cpp-tiered-jit | latencyP95Ms | 3.242063 | 1.787750 | 1.808950 | 1.775924–1.844156 |
| cpp-tiered-jit | cpuMsPerValidatedResponse | 0.234500 | 0.074000 | 3.146667 | 3.100811–3.211218 |
| cpp-tiered-jit | rssBytesAtEnd | 125157376.000000 | 97189888.000000 | 1.292636 | 1.274215–1.337065 |
| cpp-trace-jit | timeToReadyMs | 83.226167 | 59.907313 | 1.386651 | 1.346161–1.409417 |
| cpp-trace-jit | timeToAllPathsReadyMs | 93.141479 | 67.311584 | 1.380641 | 1.351205–1.417613 |
| cpp-trace-jit | throughputRequestsPerSecond | 5834.673102 | 15244.500834 | 0.382007 | 0.380017–0.384877 |
| cpp-trace-jit | latencyP95Ms | 5.376520 | 1.790687 | 3.003799 | 2.981889–3.015094 |
| cpp-trace-jit | cpuMsPerValidatedResponse | 0.203500 | 0.074500 | 2.731622 | 2.693333–2.763514 |
| cpp-trace-jit | rssBytesAtEnd | 88399872.000000 | 97271808.000000 | 0.910837 | 0.906308–0.952255 |
| cpp-whole-program-aot | timeToReadyMs | 80.806895 | 61.519146 | 1.313690 | 1.251690–1.334970 |
| cpp-whole-program-aot | timeToAllPathsReadyMs | 87.005750 | 69.094167 | 1.261532 | 1.216460–1.293023 |
| cpp-whole-program-aot | throughputRequestsPerSecond | 9181.788040 | 15485.182310 | 0.593105 | 0.557336–0.598728 |
| cpp-whole-program-aot | latencyP95Ms | 3.372729 | 1.769813 | 1.900368 | 1.878475–2.094198 |
| cpp-whole-program-aot | cpuMsPerValidatedResponse | 0.247000 | 0.073500 | 3.369863 | 3.342466–3.549369 |
| cpp-whole-program-aot | rssBytesAtEnd | 130883584.000000 | 97501184.000000 | 1.348308 | 1.340044–1.404522 |

## Interpretation and remaining gates

The semantic ownership fixes restore correctness and remove IR overload scoring; this measurement does not demonstrate a throughput breakthrough. Typed-slot remains the strongest candidate in this read workload. Native baseline, tiered JIT, and whole-program AOT exceed the 2x CPU threshold; trace JIT has additional throughput and latency gaps. No isolated old/new intervention was measured in this checkpoint, so no causal speedup is attributed to a particular edit.

Full authenticated/mutating application behavior, media and HTML routes, warm artifact startup, peak RSS, longer sustained operation, graceful shutdown, grouped callees, namespace/member overload decisions, and the direct checked-CFG producer remain incomplete or unverified. The representative read workload cannot establish full goal completion. The next architecture work remains replacing repeated semantic recovery and generic-IR mediation with checked program ownership and direct executable production.

## Evidence

[Full result](../plan/evidence/cpp-semantic-overload-owner-five-result-2026-10-02.json). Per-strategy raw JSON/logs, build manifests, source identities, fixture results, and orchestration scripts share the `cpp-semantic-overload-owner-five` evidence prefix. The immutable binaries are retained under `zig-out/performance/cpp-semantic-overload-owner-five-2026-10-02/`.
