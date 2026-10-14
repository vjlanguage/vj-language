# AOT Program Owner: Five C++ Strategy Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: rejected experiment; candidate retained separately; production restored to the host-effects baseline.

## Tested replacement, withdrawal and scope

The withdrawn candidate compiled the entire supported synchronous native partition once, rather than independently compiling overlapping closures of called roots. All entries and shared callees use one object owner and one publication mapping. Compilation failure marks the whole partition failed. The common checked scheduler retains unsupported and asynchronous execution. Full-application AOT remains incomplete. See the [ownership decision](vj-cpp-aot-program-compilation-owner-2026-10-02.md).

The change is confined to AOT branches of the C++ strategy executor and its regression test. No Rust/Cargo source changed. All five guarded ReleaseFast builds, ten focused component executions, fifteen ordinary module fixtures, five invalid uncalled imported-body rejections and ten shutdown/client-abort cases passed. The regression invokes an independent entry before the caller and shared callee and requires exactly one AOT completion. Scoped review found no blocker; the failure state transition was reviewed in source, not exercised by the new successful-publication regression.

## Equivalent measurement

The unchanged populated SQLite fixture covers 19 public-read routes at concurrency 16, 10,000 measured requests per process and ten alternating VJ/Node pairs per strategy. All 1,000,000 responses passed status/body/header validation, and every child exited normally without forced shutdown. Ordinary source compilation is used with execution cache disabled. Another ten alternating old/new AOT pairs, with contemporaneous Node controls, qualified 400,000 responses. All 7,274 candidate source identities and fifteen retained binary hashes were verified during measurement. After withdrawal, all current source identities were verified against the retained host-effects baseline. Raw JSON preserves commands, versions, application identities, fixture, configuration and round variation.

Tables use medians of paired ratios with bootstrap 95% intervals, ten pairs, 10,000 bootstrap samples, seed 20261002 and discrete sorted indices 249/9749. Throughput requires at least 0.5; elapsed/resource metrics require at most 2. End RSS is not peak memory.

## Withdrawn candidate ratios to Node

| Strategy | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
| --- | --- | --- | --- | --- | --- | --- |
| cpp-native-baseline | 1.0297 [0.9570, 1.0548] | 0.9962 [0.9285, 1.0190] | 0.7796 [0.7706, 0.7821] | 1.5006 [1.4954, 1.5172] | 1.7190 [1.7059, 1.7368] | 0.9269 [0.9196, 0.9598] |
| cpp-typed-slot-interpreter | 0.8486 [0.8294, 0.8742] | 0.8343 [0.8178, 0.8543] | 0.7117 [0.7055, 0.7205] | 1.6465 [1.6395, 1.6583] | 1.6053 [1.5921, 1.6193] | 0.5480 [0.5462, 0.5494] |
| cpp-tiered-jit | 1.0615 [1.0485, 1.0895] | 1.0270 [1.0127, 1.0476] | 0.7911 [0.7884, 0.7931] | 1.4788 [1.4730, 1.4824] | 1.8543 [1.8411, 1.8667] | 1.0554 [1.0505, 1.0806] |
| cpp-trace-jit | 1.0248 [0.9594, 1.0710] | 0.9840 [0.9262, 1.0305] | 0.7004 [0.6956, 0.7049] | 1.6771 [1.6735, 1.6861] | 1.6382 [1.6104, 1.6490] | 0.7246 [0.7195, 0.7518] |
| cpp-whole-program-aot | 1.0272 [0.9710, 1.0745] | 1.0085 [0.9472, 1.0344] | 0.6923 [0.6838, 0.6992] | 1.6936 [1.6826, 1.7138] | 2.9342 [2.9206, 2.9671] | 1.9332 [1.9226, 2.0070] |

Unmet sampled gates:
- cpp-native-baseline: none in this workload
- cpp-typed-slot-interpreter: none in this workload
- cpp-tiered-jit: none in this workload
- cpp-trace-jit: none in this workload
- cpp-whole-program-aot: cpuMsPerResponse, endRssBytes

This does not establish full-language, mutation/error-route, warm-artifact, long-run, peak-memory or other-platform acceptance. No metric offsets another failure.

## Absolute medians (VJ / Node)

| Strategy | Ready ms | All paths ready ms | Requests/s | p95 ms | CPU/response ms | End RSS bytes |
| --- | --- | --- | --- | --- | --- | --- |
| cpp-native-baseline | 62.8721 / 60.9993 | 68.2153 / 68.0902 | 11697.6543 / 15009.6426 | 2.7240 / 1.8170 | 0.1310 / 0.0760 | 89915392.0000 / 97132544.0000 |
| cpp-typed-slot-interpreter | 51.7278 / 60.3130 | 56.8632 / 67.2238 | 10674.1381 / 14900.4487 | 2.9925 / 1.8192 | 0.1220 / 0.0760 | 53338112.0000 / 97419264.0000 |
| cpp-tiered-jit | 64.3369 / 60.4875 | 69.7647 / 67.6189 | 11920.3148 / 15056.1211 | 2.6732 / 1.8108 | 0.1400 / 0.0755 | 102686720.0000 / 97583104.0000 |
| cpp-trace-jit | 63.8851 / 62.8591 | 69.0179 / 69.7883 | 10422.3927 / 14869.3301 | 3.0619 / 1.8245 | 0.1250 / 0.0760 | 70328320.0000 / 97255424.0000 |
| cpp-whole-program-aot | 63.2102 / 61.3553 | 69.2481 / 69.6762 | 10362.8293 / 15031.6420 | 3.0723 / 1.8145 | 0.2225 / 0.0760 | 188071936.0000 / 97312768.0000 |

## Controlled AOT old/new comparison

The baseline is the retained native-host-effects stage; the only source delta is the C++ executor and its test. Ratios are candidate/baseline.

| Metric | Baseline median | Candidate median | Paired ratio | 95% interval | Interpretation |
| --- | --- | --- | --- | --- | --- |
| timeToReadyMs | 65.414250 | 65.947354 | 0.998007 | 0.935911-1.054862 | improvement not confirmed |
| timeToAllPathsReadyMs | 74.432750 | 73.942374 | 0.989063 | 0.933143-1.035692 | improvement not confirmed |
| throughputRequestsPerSecond | 11385.377299 | 10266.065862 | 0.901822 | 0.892757-0.911288 | sampled regression confirmed |
| cpuMsPerValidatedResponse | 0.203000 | 0.224000 | 1.103448 | 1.082949-1.114157 | sampled regression confirmed |
| rssBytes | 111001600.000000 | 188907520.000000 | 1.703759 | 1.695806-1.706843 | sampled regression confirmed |
| latencyMs.p95 | 2.776728 | 3.089812 | 1.113875 | 1.087985-1.123501 | sampled regression confirmed |

The controlled comparison confirms regressions: throughput falls 9.82%, CPU/response increases 10.34%, p95 increases 11.39%, and end RSS increases 70.38%. Startup improvement is not confirmed. Production source has been restored exactly to the retained host-effects baseline; this candidate is not the current accepted performance state.

## Compilation ownership diagnostic

Before replacement, the 10,000-response diagnostic recorded 60 objects, 219 function appearances, 89 distinct functions and 983.997 ms compilation-thread CPU. The 120,000-response diagnostic recorded 63 objects, 242 appearances, 94 distinct functions and 1,189.670 ms worker CPU. These whole-job clocks span startup/load/shutdown and cannot be subtracted from timed load CPU. Prior diagnostics are archived as `cpp-aot-cost-attribution-2026-10-02-*`.

| Candidate diagnostic requests | Jobs | Function appearances | Distinct functions | Repeated functions | Worker CPU ms |
| --- | --- | --- | --- | --- | --- |
| 10000 | 1 | 257 | 257 | 0 | 2041.103 |
| 120000 | 1 | 257 | 257 | 0 | 2116.986 |

The native partition includes eligible functions not called by this read workload. This compilation cost stays in ordinary product behavior and accounting; no warmed/prepared lane excludes it. The diagnostic establishes ownership and duplication removal. The controlled table, not job counts, establishes end-to-end benefit or regression.

## Current startup diagnostic

Six traced ordinary processes each qualified 30 responses. Generic IR remains absent. Ranges below are instrumented evidence, not uninstrumented performance scores. Nested intervals are not additive.

| Phase | Typed-slot ms | Tiered ms |
| --- | --- | --- |
| source.parse | 0.756-3.782 | 0.771-3.422 |
| source.interface-prepare | 20.251-21.209 | 20.159-21.112 |
| semantic.analysis | 20.873-22.361 | 20.790-22.227 |
| cpp.checked-program-lowering | 6.209-8.019 | 6.145-7.294 |
| cpp.typed-program-setup | 4.039-4.570 | 4.109-4.569 |
| cpp.host-services-setup | 0.520-1.104 | 0.507-1.098 |

## Evidence and remaining work

Frozen products and runnable scripts remain at `zig-out/performance/cpp-aot-program-owner-five-2026-10-02`. Evidence is archived as `docs/plan/evidence/cpp-aot-program-owner-five-2026-10-02-*` with SHA-256 verification. Scripts require the retained stage layout. No commit or push was performed.

Next design: one authoritative symbol owner with demand-driven, disjoint object materialization. Its API must define global function identities, relocation/call binding, object ownership, atomic publication, failure propagation and teardown; it is not implemented yet. Remaining work includes complete application AOT and artifact lifecycle, broader equivalent workloads, failure-path regression coverage, peak and long-run memory, and supported platforms. Further startup work must attribute full checking and direct lowering by owner before another rewrite. A passing narrow read workload does not complete the overall goal.
