# C++ Capture Alias Removal: Five-strategy Measurement

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: current cold-source public-read comparison complete; overall goal remains incomplete. No causal speedup is established.

## Measurement contract

All five explicit C++ flags were built with guarded ReleaseFast commands and retained independently. Five executed closure/postfix fixtures per strategy, including a wrong-result negative control, passed. Each strategy completed ten alternating VJ/Node pairs over the same 19 public-read paths at concurrency 16, with 10,000 validated load responses per process. Profiling and tracing were disabled. Source and binary hashes matched after measurement. Rust was not modified.

## Paired median ratios (VJ / Node)

| Strategy | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.3550 | 1.3008 | 0.6557 | 1.7517 | 2.0132 | 1.1938 |
| cpp-typed-slot-interpreter | 1.1778 | 1.1286 | 0.6954 | 1.6807 | 1.6400 | 0.7226 |
| cpp-tiered-jit | 1.3432 | 1.2841 | 0.6389 | 1.8232 | 3.1600 | 1.2857 |
| cpp-trace-jit | 1.3892 | 1.3828 | 0.3865 | 2.9762 | 2.6933 | 0.8989 |
| cpp-whole-program-aot | 1.3210 | 1.2697 | 0.6035 | 1.8986 | 3.3356 | 1.3830 |

## Absolute values and uncertainty

| Strategy | Metric | VJ median | Node median | Ratio 95% interval |
|---|---|---:|---:|---:|
| cpp-native-baseline | timeToReadyMs | 81.882292 | 60.719167 | 1.279777–1.389014 |
| cpp-native-baseline | timeToAllPathsReadyMs | 87.687396 | 67.676292 | 1.234805–1.325315 |
| cpp-native-baseline | throughputRequestsPerSecond | 9913.009988 | 15164.562984 | 0.649396–0.659732 |
| cpp-native-baseline | latencyP95Ms | 3.148313 | 1.795854 | 1.745056–1.764394 |
| cpp-native-baseline | cpuMsPerValidatedResponse | 0.152500 | 0.076000 | 2.000000–2.060455 |
| cpp-native-baseline | rssBytesAtEnd | 111566848.000000 | 93462528.000000 | 1.145638–1.195519 |
| cpp-typed-slot-interpreter | timeToReadyMs | 70.535937 | 59.612916 | 1.143144–1.200080 |
| cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 75.177417 | 66.754979 | 1.097850–1.143468 |
| cpp-typed-slot-interpreter | throughputRequestsPerSecond | 10579.637277 | 15165.952928 | 0.691243–0.701939 |
| cpp-typed-slot-interpreter | latencyP95Ms | 3.009374 | 1.791542 | 1.670583–1.691590 |
| cpp-typed-slot-interpreter | cpuMsPerValidatedResponse | 0.123500 | 0.075000 | 1.625000–1.653333 |
| cpp-typed-slot-interpreter | rssBytesAtEnd | 70262784.000000 | 97255424.000000 | 0.719564–0.753386 |
| cpp-tiered-jit | timeToReadyMs | 82.346021 | 61.624063 | 1.225264–1.364269 |
| cpp-tiered-jit | timeToAllPathsReadyMs | 88.133500 | 68.922875 | 1.202624–1.302886 |
| cpp-tiered-jit | throughputRequestsPerSecond | 9685.493217 | 15211.458241 | 0.632293–0.644526 |
| cpp-tiered-jit | latencyP95Ms | 3.250895 | 1.784250 | 1.794020–1.840357 |
| cpp-tiered-jit | cpuMsPerValidatedResponse | 0.236000 | 0.075000 | 3.133333–3.165526 |
| cpp-tiered-jit | rssBytesAtEnd | 124829696.000000 | 97533952.000000 | 1.279456–1.303483 |
| cpp-trace-jit | timeToReadyMs | 83.709000 | 60.566834 | 1.322083–1.403069 |
| cpp-trace-jit | timeToAllPathsReadyMs | 93.395812 | 67.924937 | 1.318001–1.396838 |
| cpp-trace-jit | throughputRequestsPerSecond | 5874.241813 | 15070.496103 | 0.381587–0.393411 |
| cpp-trace-jit | latencyP95Ms | 5.331938 | 1.796375 | 2.941503–3.037693 |
| cpp-trace-jit | cpuMsPerValidatedResponse | 0.202500 | 0.075000 | 2.658355–2.760000 |
| cpp-trace-jit | rssBytesAtEnd | 87793664.000000 | 97705984.000000 | 0.897505–0.922461 |
| cpp-whole-program-aot | timeToReadyMs | 81.705437 | 61.302771 | 1.247159–1.351251 |
| cpp-whole-program-aot | timeToAllPathsReadyMs | 88.143625 | 68.476271 | 1.226576–1.298252 |
| cpp-whole-program-aot | throughputRequestsPerSecond | 9132.750120 | 15082.397741 | 0.601520–0.604482 |
| cpp-whole-program-aot | latencyP95Ms | 3.410813 | 1.799687 | 1.885594–1.908025 |
| cpp-whole-program-aot | cpuMsPerValidatedResponse | 0.248500 | 0.075000 | 3.313333–3.346667 |
| cpp-whole-program-aot | rssBytesAtEnd | 129802240.000000 | 93470720.000000 | 1.332658–1.394654 |

## Interpretation and remaining gates

These independently collected results do not establish causal improvement over the previous revision. The removed synthetic aliases eliminate incorrect declaration substitution; they do not eliminate capture pre-scans, IR repair scans, or generic IR conversion. Continue replacing those owners rather than treating alias removal as a completed performance redesign.

Only cold-source public-read behavior is qualified here. Warm artifacts, authentication, mutation, media, HTML, peak RSS, long-run behavior, and graceful shutdown remain unqualified. End RSS is not peak memory. A ratio table for this workload cannot establish the complete language goal.

Evidence prefix: `../plan/evidence/cpp-capture-alias-five-2026-10-02-`. Raw JSON contains all rounds, absolute distributions, confidence intervals, response qualification, runtime versions, workload and execution-path metadata. Build commands, binary hashes, selected source hashes and fixture outcomes are retained with the same prefix.
