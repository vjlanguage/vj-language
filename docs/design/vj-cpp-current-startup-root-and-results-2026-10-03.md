# Current C++ Startup: Root Ownership and Requalified Results

Status: fresh startup qualification and current owner attribution. No compiler/runtime production input changed in this round, and no new causal engine speedup is claimed. Rust and Cargo are unchanged. The broader language goal remains active.

## What replaced the historical bottleneck

The ordinary selected C++ source runner completes semantic checking, publishes the canonical entry module, admits the checked dependency graph, and lowers checked source bodies directly into typed CFG. It returns through the C++ runtime before the historical generic-IR builder. The old approximately 44 ms semantic and 75 ms generic-IR observations do not describe these products. This is a product-path replacement; it is not a claim that every legacy compiler command or source file has been deleted.

Current owners are visible in `src/main.cpp`, `engine/cpp/src/cpp_product_runner.cpp`, and `engine/cpp/src/continuation_object_emitter.cpp`. Complete checking of uncalled bodies remains required. The five execution policies share that admission contract.

## Experiment and identity

The retained expression-context-owner generation supplies five ReleaseFast C++ products: 7,412 current input identities, 124 product files, and 175 previously qualified ordinary-source gates. These gates are inherited from the unchanged products, not rerun in this measurement-only round. Source, complete product inventories, installed standard-library resources, Node/Express dependencies, LLVM, and fixture-provider dependencies are authenticated before and after acquisitions.

Host: Apple M4 ARM64, 24 GiB RAM, macOS 27.0.1 (26A434). Comparator: Node v24.14.1 and Express 5.2.1. Each policy receives ten alternating VJ/Node pairs on the populated 19-route VJBlog public-read contract, concurrency 16, with 1,000 subsequent valid responses per process. Both runtimes use isolated, normally provisioned application data. Every counted response requires the expected status, body, and headers. All 100 application processes exit normally.

The measured command is ordinary `vj run vjblog/api.vj` in the selected C++ build. Source-cache and adjacent-artifact admission are disabled to disclose cold-source compilation explicitly. OS filesystem caches are not purged. This does not measure valid-artifact warm startup or qualify the repository default legacy build.

The driver receives a recorded six-key base environment plus exact benchmark settings. The shared resource observer is admitted before any application launch, outside application timing. Its initialization is a measurement prerequisite, not a VJ application cache. Startup/tier/client instrumentation is disabled for the scored cohort. First readiness retains and qualifies that exact response. CPU observations follow the boundary and include the recorded observation lag.

Independent replay validates 100 exact first-health proofs, 100,000 subsequent response bodies/headers, 100 normal exits, raw process-resource sequences, and all 150 published bootstrap intervals. All twenty paired startup gates and all 200 individual startup ratios pass. Paired medians are not quotients of marginal medians. Confidence intervals use 10,000 bootstrap samples, seed 20260927.

## First qualified response

All absolute values are milliseconds. Lower is better.

| Policy | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [95% interval] | Gate |
| --- | ---: | ---: | ---: | --- |
| cpp-native-baseline | 43.276 (38.471–49.450) | 60.664 (58.814–75.891) | 0.662095 [0.642213, 0.726993] | Pass |
| cpp-typed-slot-interpreter | 38.843 (37.849–44.663) | 59.884 (58.319–74.060) | 0.649622 [0.637100, 0.665246] | Pass |
| cpp-tiered-jit | 38.814 (38.183–44.831) | 59.712 (58.074–62.516) | 0.655452 [0.641349, 0.706392] | Pass |
| cpp-trace-jit | 39.338 (37.703–46.076) | 60.575 (58.114–67.903) | 0.656629 [0.627410, 0.714625] | Pass |
| cpp-whole-program-aot | 69.841 (69.203–86.977) | 59.423 (57.128–68.339) | 1.172829 [1.137858, 1.264115] | Pass |

## All nineteen routes qualified

All absolute values are milliseconds. Lower is better.

| Policy | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [95% interval] | Gate |
| --- | ---: | ---: | ---: | --- |
| cpp-native-baseline | 50.198 (44.858–73.506) | 69.655 (67.859–85.700) | 0.699391 [0.651166, 0.742355] | Pass |
| cpp-typed-slot-interpreter | 44.835 (44.229–54.246) | 68.461 (66.822–83.509) | 0.656084 [0.647604, 0.672841] | Pass |
| cpp-tiered-jit | 45.258 (44.683–53.526) | 68.953 (66.792–80.764) | 0.663522 [0.652383, 0.692461] | Pass |
| cpp-trace-jit | 45.705 (44.032–54.070) | 69.297 (66.330–80.910) | 0.667864 [0.641704, 0.736122] | Pass |
| cpp-whole-program-aot | 75.381 (74.925–94.188) | 67.882 (65.305–79.837) | 1.113560 [1.068587, 1.190488] | Pass |

## Process CPU through first qualified response

All absolute values are milliseconds. Lower is better.

| Policy | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [95% interval] | Gate |
| --- | ---: | ---: | ---: | --- |
| cpp-native-baseline | 44.025 (40.516–48.831) | 64.396 (63.361–69.255) | 0.680039 [0.626279, 0.697031] | Pass |
| cpp-typed-slot-interpreter | 36.990 (35.774–39.245) | 63.631 (62.190–68.777) | 0.584841 [0.567950, 0.590627] | Pass |
| cpp-tiered-jit | 40.068 (38.589–45.781) | 64.651 (63.616–67.781) | 0.623824 [0.604141, 0.641017] | Pass |
| cpp-trace-jit | 37.263 (35.850–39.195) | 64.373 (63.549–69.112) | 0.576880 [0.573161, 0.586840] | Pass |
| cpp-whole-program-aot | 66.915 (64.867–77.549) | 64.848 (62.620–70.399) | 1.031953 [1.001168, 1.072147] | Pass |

## Process CPU through all routes

All absolute values are milliseconds. Lower is better.

| Policy | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [95% interval] | Gate |
| --- | ---: | ---: | ---: | --- |
| cpp-native-baseline | 53.552 (49.780–62.204) | 72.133 (70.890–77.837) | 0.735177 [0.688834, 0.758855] | Pass |
| cpp-typed-slot-interpreter | 39.627 (38.392–42.020) | 71.723 (70.176–77.547) | 0.556574 [0.543173, 0.562220] | Pass |
| cpp-tiered-jit | 49.340 (48.673–57.402) | 72.723 (71.662–79.446) | 0.681033 [0.676366, 0.699405] | Pass |
| cpp-trace-jit | 40.203 (38.606–41.859) | 72.170 (71.352–78.507) | 0.553196 [0.549443, 0.562098] | Pass |
| cpp-whole-program-aot | 69.342 (67.337–80.786) | 72.425 (70.488–78.879) | 0.953956 [0.924558, 0.988322] | Pass |

## Newly exposed gap: the first 1,000 requests

These are real validated post-startup request windows on the same ordinary application. They establish an early-load failure for native and tiered policies; they are not a sustained-throughput acceptance result. The failure remains actionable even though startup passes. Prior long-load scores must not hide this behavior.

| Policy | p95 VJ median (min–max), ms | p95 Node median (min–max), ms | Paired VJ/Node [95%] | Early-load gate |
| --- | ---: | ---: | ---: | --- |
| cpp-native-baseline | 6.147937 (5.771792–7.044208) | 2.116479 (2.077917–2.627792) | 2.865992 [2.755690, 3.030877] | Fail |
| cpp-typed-slot-interpreter | 1.778104 (1.731500–1.856292) | 2.140250 (2.064250–2.392334) | 0.823798 [0.788595, 0.848704] | Pass |
| cpp-tiered-jit | 6.230063 (6.016208–6.901500) | 2.113021 (2.033083–2.637750) | 2.974503 [2.846540, 3.092739] | Fail |
| cpp-trace-jit | 1.805667 (1.786084–2.024375) | 2.128458 (2.070500–2.375833) | 0.843203 [0.813019, 0.876761] | Pass |
| cpp-whole-program-aot | 1.758083 (1.652750–1.968459) | 2.123125 (2.067709–3.970250) | 0.828499 [0.795278, 0.856825] | Pass |

All ten native and all ten tiered individual p95 ratios fail the twofold boundary. Two CPU/response pairs fail in each of those policies. Interpreter, trace and AOT early-load p95 gates pass. This policy pattern narrows the next investigation to initial compilation admission, publication, checked fallback and request scheduling. It does not prove that worker CPU contention is the root cause.

Source inspection confirms that native and tiered submission build and own a reachable checked-program subset on the runtime thread before enqueueing worker compilation. Completion polling and publication also have runtime-thread owners. The shared worker performs LLVM compilation. The current optional worker profile records duration and thread CPU, but not submission/start/publication timestamps; these data cannot yet correlate compilation phases with specific slow responses.

The next overall performance work takes priority over further AOT startup optimization: measure foreground subset preparation, queue/wait, worker compilation and runtime publication against the early response timeline, then replace the expensive owning mechanism. Preserve normal product paths, the same first-request work and complete checking. A causal test must show both the early p95 failure and sustained metrics improving; it must not obtain a fast first response by moving equivalent costs into the next requests.

## Remaining startup cost: current attribution

Three fresh native and three fresh AOT ordinary-source diagnostic processes each validate 1,000 responses and normal exit. Startup, source-interface and client diagnostics are enabled; these durations are nested wall intervals, not active CPU shares or comparative scores. The separate instrumented producer disables performance scoring. Trace events belong to the measured PID. Native profile records lack a PID field; their controlled producer is bound by a pinned profile-free fixture-migrator wrapper and a fresh output file per application. The wrapper only removes diagnostics during fixture setup and executes the unchanged normal migration executable. It does not change application execution.

| Policy / owner | Median ms | Min–max ms |
| --- | ---: | ---: |
| cpp-native-baseline / semantic.analysis | 17.483 | 17.321–17.585 |
| cpp-native-baseline / cpp.checked-program-lowering | 5.364 | 4.799–5.463 |
| cpp-native-baseline / cpp.scheduler-setup | 0.009 | 0.009–0.010 |
| cpp-whole-program-aot / semantic.analysis | 17.566 | 17.379–18.318 |
| cpp-whole-program-aot / cpp.checked-program-lowering | 5.045 | 5.002–9.550 |
| cpp-whole-program-aot / cpp.scheduler-setup | 32.124 | 30.296–33.415 |

No historical generic-IR event appears in these six traces. All three AOT catalogs contain 455 functions, 19,469 checked instructions, 325,560 native instructions, and 1,430,864 object bytes. Their compiler-IR construction counters are zero. The AOT scheduler-setup owner includes full catalog materialization; native scheduler creation does not. This identifies a current policy-specific cost owner, without subtracting instrumented medians from formal startup or claiming a causal policy-switch benefit.

| AOT catalog child | Median ms | Min–max ms |
| --- | ---: | ---: |
| native_emission | 14.558542 | 14.309333–17.368459 |
| machine_object_generation | 4.792833 | 4.476292–5.413750 |
| object_loading_lookup | 5.591250 | 5.292750–6.299209 |

The remaining startup candidate is the native catalog emission and materialization owner. The newly failing early-load contract has higher overall priority. The current emitter streams MC instructions, finalizes a relocatable object, then gives its bytes to the JIT object loader. Object serialization and runtime publication are distinct responsibilities. The observed object-generation and loading scopes include necessary layout, fixups, memory finalization and unwind work; their entire duration is not proven removable. Static instruction categories also do not establish runtime CPU savings.

## Mature mechanisms and next design gate

[V8 Sparkplug](https://v8.dev/blog/sparkplug) supports a baseline compiler that consumes an already analyzed execution representation without another optimization IR. VJ already uses that principle for direct checked-CFG continuation emission. Its [baseline compiler source](https://github.com/v8/v8/blob/main/src/baseline/baseline-compiler.cc) is a reference for a code-building owner, not a ready-made VJ memory or GC contract.

[LLVM 18.1.8 JITLink](https://releases.llvm.org/18.1.8/docs/JITLink.html) permits clients to construct a LinkGraph directly and manages allocation, relocations, finalization and resource removal. Investigate emitting an owned runtime code image or LinkGraph instead of serializing and reparsing an object solely for in-process execution. Keep LLVM target encoding and mature linking responsibilities where they fit. This is a candidate design, not an implemented replacement or predicted millisecond saving.

[LuaJIT machine-code management](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_mcode.c) provides a source reference for reserve/commit and executable-memory lifetime. Its collector and trace semantics are different from VJ; copying its allocator alone would not establish safety or performance.

[Go compiler export data](https://go.dev/src/cmd/compile/README) supports normal compiled-package reuse with indexed checked information. That belongs to a separately disclosed valid-artifact startup mechanism. It cannot replace cold-source evidence. [V8 preparsing](https://v8.dev/blog/preparser) defers full function parsing/compilation after syntax and scope work; syntax-only admission would violate VJ's selected complete static-checking contract.

Before implementing the runtime-code-image candidate, specify one owner for target metadata, code/data/fixups, publication, profiler identity and unwind registration. Preserve the existing continuation ABI, frame/root maps, phi/suspension behavior and failure locations. Resolve labels and branch/table ranges before publishing entry addresses. Finalize code permissions and instruction-cache synchronization before use. Register unwind data before publication; deregister it before deallocation. Compiler jobs and active frames must retain the owner until they have exited. Failure must publish no callable entry and release every provisional resource.

The replacement must cover all current direct continuation consumers rather than add an AOT-only selector or benchmark lane. Retire the replaced production object path after component, ordinary-source, failure/lifecycle, target and five-policy gates pass. Preserve the same AOT function catalog and business workload during its causal old/new comparison. A change that merely delays required AOT compilation or omits functions does not qualify this replacement.

## Limits and retained negative evidence

This short-load cohort qualifies startup only. It retains 24 individual short-load failures: twenty p95 and four CPU/response ratios exceed the initial twofold gate. They are not erased or offset by startup advantages. Their short post-startup windows do not qualify sustained runtime, nor can older long-load scores be transferred to these products. A long equivalent current-product cohort remains required before claiming sustained acceptance.

Full application/language differential parity, valid-artifact startup, complete-lifetime memory peaks and broader platforms/workloads remain unqualified. The broad goal remains active. This round updates evidence and root selection; it does not report a new engine gain.

The first acquisition preflight failed before application launch because an extracted guard lacked its pathlib import. Its record is retained. Review also rejected unrecorded inherited environment and optimized verifier mode; both are corrected before the admitted cohort. The first six instrumented captures are retained but excluded from native owner attribution because their profile completeness and provisioning ownership were not enforced. The replacement six-capture v2 cohort and independent replay provide the accepted attribution.

## Evidence and reproduction

[Current immutable evidence](../plan/evidence/cpp-current-startup-pinned-2026-10-03/README.md) (unavailable) contains raw reports, full driver logs, commands with actual environments, source/product inventories, prior source gates, independent statistics, accepted and rejected diagnostic generations, and review resolutions. [Rejected preflight](../plan/evidence/cpp-current-startup-refresh-2026-10-03/acquisition-command.json) (unavailable) launched no application.

Use a fresh directory and preserve the selected retained products. The drivers reject reused outputs. Reproduce serially with the stage runner, then seal only after every process group has exited:

```sh
python3 <fresh-stage>/run_stage.py acquisition acquire.py
python3 <fresh-stage>/run_stage.py verification verify.py
python3 <fresh-stage>/run_stage.py diagnostics-v2 diagnose_v2.py
python3 <fresh-stage>/run_stage.py diagnostic-replay replay_diagnostics.py
```

Diagnostic fixture provisioning uses the pinned wrapper in that fresh stage. Do not overwrite this cohort or promote its instrumented durations into startup scores.
