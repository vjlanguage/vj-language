# Canonical Edge Identity: Five C++ Strategies

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: current cold-source public-read comparison qualified; full goal remains incomplete.

## Contract

All five explicit flags were independently built with guarded ReleaseFast commands. Twenty-five ordinary source import fixtures passed, including relative and symlink entries plus self-import, missing-module and uncalled invalid-function rejection. Each strategy completed ten alternating VJ/Node pairs on the fixed 19 public-read paths, concurrency 16, 10,000 validated load responses per process. Tracing and profiling were disabled. Selected source and retained binary hashes matched after measurement. Rust was not modified.

## Paired median ratios (VJ / Node)

| Strategy | Ready | All paths | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.2644 | 1.2109 | 0.6536 | 1.7580 | 2.0338 | 1.2002 |
| cpp-typed-slot-interpreter | 1.0845 | 1.0463 | 0.6916 | 1.6838 | 1.6486 | 0.7174 |
| cpp-tiered-jit | 1.2672 | 1.2202 | 0.6406 | 1.8003 | 3.1420 | 1.2781 |
| cpp-trace-jit | 1.3247 | 1.3306 | 0.3829 | 2.9933 | 2.7230 | 0.9009 |
| cpp-whole-program-aot | 1.2569 | 1.2209 | 0.6034 | 1.8788 | 3.3041 | 1.3369 |

## Absolute medians and 95% ratio intervals

Time is milliseconds, throughput is requests per second, RSS is bytes. Raw JSON includes all rounds and distributions.

| Strategy | Metric | VJ median | Node median | Ratio 95% interval |
|---|---|---:|---:|---:|
| cpp-native-baseline | timeToReadyMs | 76.489834 | 60.671479 | 1.196921–1.304005 |
| cpp-native-baseline | timeToAllPathsReadyMs | 82.189625 | 67.564583 | 1.159086–1.253486 |
| cpp-native-baseline | throughputRequestsPerSecond | 10035.900866 | 15378.967700 | 0.650554–0.654234 |
| cpp-native-baseline | latencyP95Ms | 3.124583 | 1.776604 | 1.750628–1.762449 |
| cpp-native-baseline | cpuMsPerValidatedResponse | 0.151000 | 0.074000 | 2.013333–2.054517 |
| cpp-native-baseline | rssBytesAtEnd | 111747072.000000 | 93028352.000000 | 1.148428–1.205763 |
| cpp-typed-slot-interpreter | timeToReadyMs | 64.616563 | 60.025833 | 1.064446–1.103592 |
| cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 69.468250 | 66.981270 | 1.029217–1.057958 |
| cpp-typed-slot-interpreter | throughputRequestsPerSecond | 10642.521898 | 15355.943006 | 0.688761–0.695439 |
| cpp-typed-slot-interpreter | latencyP95Ms | 2.994729 | 1.780146 | 1.676293–1.689664 |
| cpp-typed-slot-interpreter | cpuMsPerValidatedResponse | 0.122000 | 0.074000 | 1.637658–1.655405 |
| cpp-typed-slot-interpreter | rssBytesAtEnd | 69910528.000000 | 97419264.000000 | 0.713784–0.742232 |
| cpp-tiered-jit | timeToReadyMs | 76.759292 | 60.346854 | 1.217016–1.294010 |
| cpp-tiered-jit | timeToAllPathsReadyMs | 82.335500 | 67.198521 | 1.186908–1.237504 |
| cpp-tiered-jit | throughputRequestsPerSecond | 9858.686143 | 15414.651014 | 0.632763–0.644202 |
| cpp-tiered-jit | latencyP95Ms | 3.193666 | 1.772979 | 1.789334–1.821633 |
| cpp-tiered-jit | cpuMsPerValidatedResponse | 0.232000 | 0.073500 | 3.114144–3.205479 |
| cpp-tiered-jit | rssBytesAtEnd | 123846656.000000 | 97034240.000000 | 1.268608–1.326055 |
| cpp-trace-jit | timeToReadyMs | 82.202646 | 60.228604 | 1.280339–1.378394 |
| cpp-trace-jit | timeToAllPathsReadyMs | 91.841875 | 67.271438 | 1.282313–1.382688 |
| cpp-trace-jit | throughputRequestsPerSecond | 5910.220016 | 15363.745824 | 0.381347–0.385645 |
| cpp-trace-jit | latencyP95Ms | 5.306417 | 1.777417 | 2.974242–3.032393 |
| cpp-trace-jit | cpuMsPerValidatedResponse | 0.202000 | 0.074000 | 2.693333–2.743243 |
| cpp-trace-jit | rssBytesAtEnd | 87924736.000000 | 97484800.000000 | 0.898008–0.903215 |
| cpp-whole-program-aot | timeToReadyMs | 76.805625 | 61.375083 | 1.177131–1.301312 |
| cpp-whole-program-aot | timeToAllPathsReadyMs | 83.203750 | 68.793583 | 1.154787–1.263158 |
| cpp-whole-program-aot | throughputRequestsPerSecond | 9302.389040 | 15427.433337 | 0.599939–0.606183 |
| cpp-whole-program-aot | latencyP95Ms | 3.338105 | 1.775958 | 1.868385–1.885881 |
| cpp-whole-program-aot | cpuMsPerValidatedResponse | 0.244000 | 0.074000 | 3.283784–3.342466 |
| cpp-whole-program-aot | rssBytesAtEnd | 129744896.000000 | 97050624.000000 | 1.324133–1.395107 |

## Evidence limits

The source change removes repeated filesystem normalization during edge identity comparison. Prior instrumented attribution supports that local mechanism, but this independently collected VJ/Node comparison is not a controlled old/new causal experiment. It cannot isolate the startup benefit of this change. Do not equate a local timing reduction with complete goal achievement.

Warm artifact startup, authenticated and mutating workloads, media, HTML, peak RSS, long-run behavior and graceful shutdown remain unqualified. Generic IR construction and conversion remain. The next work must target the largest measured remaining cost, without moving to Rust while useful C++ approaches remain.

Evidence prefix: `../plan/evidence/cpp-canonical-edge-five-2026-10-02-`. Includes commands, source identities, binary hashes, fixture outputs, all raw benchmark results and logs.
