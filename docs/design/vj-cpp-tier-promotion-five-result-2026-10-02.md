# C++ tier promotion: five-strategy ordinary-path results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope and evidence

All five ReleaseFast flags were built from 7,272 frozen source identities. Each variant completed ten alternating VJ/Node pairs over the same 19 public-read paths, concurrency 16, and 10,000 validated responses per process: one million validated measured responses in total. Every process exited normally, without a signal or forced shutdown. VJ used ordinary cold-source execution with source cache disabled. Compilation diagnostics were disabled during timed runs.

Fifteen semantic fixtures and both pending-response and client-abort graceful shutdown cases passed for all five variants. Source and all three retained executable identities were authenticated before and after the sweep. This is public-read cold-source evidence, not full language or application acceptance.

## Absolute medians

Each cell is VJ / Node. CPU covers the measured load interval only; RSS is sampled at load end, not peak RSS.

| Strategy | Ready ms | All paths ms | Requests/s | p95 ms | CPU ms/response | End RSS bytes |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 58.592458 / 60.138125 | 65.194896 / 67.218750 | 10359.571333 / 15199.939005 | 3.024312 / 1.803520 | 0.143500 / 0.075000 | 90292224 / 95436800 |
| cpp-typed-slot-interpreter | 51.887354 / 60.392708 | 56.892437 / 67.415999 | 10684.745453 / 15268.805435 | 2.980854 / 1.789375 | 0.121500 / 0.075000 | 53297152 / 96493568 |
| cpp-tiered-jit | 63.286438 / 60.083875 | 69.027041 / 67.151834 | 10582.088479 / 15290.406090 | 2.977521 / 1.789146 | 0.152000 / 0.075000 | 103669760 / 93544448 |
| cpp-trace-jit | 59.905729 / 60.389354 | 66.081000 / 67.486812 | 7980.500360 / 15247.876320 | 3.973104 / 1.792959 | 0.155000 / 0.075000 | 70262784 / 97304576 |
| cpp-whole-program-aot | 62.883667 / 60.582854 | 69.051312 / 67.739771 | 9866.558277 / 15395.071760 | 3.174646 / 1.777125 | 0.231000 / 0.074000 | 112156672 / 95051776 |

## Paired VJ/Node ratios

Cells show the median paired ratio and its 95% bootstrap interval (10,000 resamples; harness seed 20260927). Absolute ranges and individual observations remain in the raw records. Throughput must be at least 0.5; other listed ratios must be at most 2.

| Strategy | Ready | All paths | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.0059 [0.9639, 1.0583] | 0.9866 [0.9465, 1.0261] | 0.6843 [0.6771, 0.6895] | 1.6726 [1.6652, 1.6966] | 1.9134 [1.8933, 1.9459] | 0.9487 [0.9265, 0.9696] |
| cpp-typed-slot-interpreter | 0.8572 [0.8158, 0.8679] | 0.8395 [0.8059, 0.8505] | 0.6995 [0.6943, 0.7042] | 1.6686 [1.6619, 1.6771] | 1.6309 [1.6133, 1.6400] | 0.5533 [0.5466, 0.5703] |
| cpp-tiered-jit | 1.0451 [1.0012, 1.0672] | 1.0250 [0.9853, 1.0402] | 0.6906 [0.6895, 0.6944] | 1.6630 [1.6514, 1.6663] | 2.0400 [2.0265, 2.0541] | 1.1074 [1.0614, 1.1168] |
| cpp-trace-jit | 0.9980 [0.9725, 1.0425] | 0.9815 [0.9535, 1.0161] | 0.5229 [0.5204, 0.5262] | 2.2225 [2.2060, 2.2332] | 2.0800 [2.0600, 2.0933] | 0.7213 [0.7191, 0.7545] |
| cpp-whole-program-aot | 1.0339 [0.9864, 1.0548] | 1.0185 [0.9777, 1.0372] | 0.6426 [0.6396, 0.6446] | 1.7829 [1.7729, 1.7966] | 3.1081 [3.0873, 3.1216] | 1.1777 [1.1525, 1.2072] |

## Remaining gaps

- Tiered CPU/response fails: 2.0400 [2.0265, 2.0541].
- Trace p95 fails: 2.2225 [2.2060, 2.2332]; CPU/response fails: 2.0800 [2.0600, 2.0933].
- AOT CPU/response fails: 3.1081 [3.0873, 3.1216].
- The AOT flag still performs background subset object compilation; this is not a completed whole-application artifact lifecycle.
- Typed-slot has passing sampled median and interval gates. Native also has passing median and interval gates, but an individual CPU ratio reaches 2.0133; this must not be described as every round passing.
- Warm-artifact execution, authenticated writes/media, longer sustained loads, peak memory, failure/cancellation coverage and broader platform acceptance remain unproven.

## Controlled previous/current tiered comparison

Ten alternating retained-binary pairs completed against the preceding module-target stage, validating another 200,000 measured responses. Build settings are equal and the source delta is exactly seven C++ implementation/header/test files. Sources and retained binaries were authenticated before and after. This measures the complete tier implementation change, not promotion alone.

| Metric | Before median | After median | Paired after/before | 95% interval |
|---|---:|---:|---:|---:|
| Ready ms | 61.550126 | 62.238688 | 1.010392 | [0.984474, 1.046897] |
| Requests/s | 10160.408633 | 10367.584708 | 1.016028 | [1.006387, 1.025467] |
| p95 ms | 3.091605 | 3.008646 | 0.974694 | [0.963243, 0.979883] |
| CPU ms/response | 0.212000 | 0.155000 | 0.730958 | [0.728111, 0.741627] |
| End RSS bytes | 104062976 | 103743488 | 0.997163 | [0.987686, 1.002054] |

The paired result supports 26.90% lower CPU/response, 1.60% higher throughput and 2.53% lower p95 for this workload. Startup and end-memory intervals cross 1, so improvement is unproven for those metrics. Bootstrap intervals use 10,000 resamples with seed 20261002. The Node sweep still shows tiered CPU outside the acceptance threshold. Compilation diagnostic CPU and request-load CPU cover different intervals; their difference must not be presented as a cost attribution percentage.

The remaining CPU gap requires runtime cost attribution on this source revision. Source verification corrected an earlier claim: tiered native compilation copies a CFG view but does not create an extra interpreter; the standalone interpreter is allocated lazily only on fallback execution. Longer sustained workloads and failure/reentrant/GC promotion cases remain necessary; passing this short public-read workload cannot establish the full goal.

## Reproduction and retained evidence

Stage: `zig-out/performance/cpp-tier-promotion-five-2026-10-02`. Run `build_five.py`, `qualify_five.py`, `lifecycle_five.py`, then `compare_five.py` sequentially. The stage freezes sources and authenticates retained binaries. `compare_retained_tiered.py` runs the controlled previous/current comparison.

Archived evidence prefix: `docs/plan/evidence/cpp-tier-promotion-five-2026-10-02-`. It includes raw results, logs, build commands, binary hashes, source hashes, fixtures, lifecycle records and orchestration scripts. Raw harness summaries preserve all absolute observations, uncertainty and qualification decisions. Rust was not modified.
