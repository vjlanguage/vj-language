# Immutable Program State Layout: C++ Component and Five-Strategy Results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: ownership component accepted; no overall performance gain established.
C++ only. Complete native program-state/async integration remains incomplete.

## Implemented boundary

The compiled typed program and its executions now share an owning reference to one immutable, validated ProgramStateLayout. Mutable globals and initialization bits remain instance-owned. Identical type tables do not establish identity, including empty tables. Shared child execution validates the layout identity and both arena identities before body materialization. Duplicate typed-owner/per-slot type tables and the count-only sharing check are removed.

Initialized values validate declared type and arena at creation/store. Root traversal uses their runtime tags, retaining heap/Task roots and separate callable-root traversal. Uninitialized values and nullable nulls remain excluded. [Lua GC source](https://www.lua.org/source/5.4/lgc.c.html) demonstrates tag-based collectable-value marking; the VJ design borrows that mechanism, not Lua collection policy.

This layout is the global-state identity component, not the complete immutable checked program. Native dispatch still discards ProgramInstance, native program copying still excludes global descriptors, and native closure/resumption support is incomplete. No admission predicate, native context ABI or Rust code changes belong to this delta.

## Correctness and identities

- Read-only source review approves the ownership and tag-root revisions without critical/high findings.
- Debug and ASan/UBSan ProgramInstance and typed execution checks pass. They cover independent instances, identical-types foreign layouts, null/empty/invalid layouts, wrong arenas, initialized values, failed-store preservation, move behavior and retained layout lifetime. The lifetime assertion proves collective instance ownership, not a sole moved owner.
- Initialized heap/Task/function roots, uninitialized managed values and nulls pass explicit checks; wrong initialized Task/value arenas are rejected.
- Seven HTTP request/Task/service cases pass in Debug and ASan/UBSan. Five Debug backend and StrategyCallExecutor components pass.
- All five guarded ReleaseFast product builds pass; fifteen ordinary module fixtures and five invalid uncalled-import fixtures pass. Invalid bodies remain rejected before execution.
- The scoped delta is four C++ header/source/test files; before/after snapshots and a patch are retained. No Rust/Cargo changes are in the delta.

All 7,275 frozen source identities and fifteen retained product binary hashes were verified after the measurements. Full language/platform parity is not inferred from these scoped checks.

## Equivalent product measurement

Each flag completes ten alternating VJ/Node cold-source pairs on the fixed nineteen public-read paths, concurrency sixteen and ten thousand requests per process. Response bodies and relevant headers qualify every counted request. All children exit with code zero, no signal and no forced shutdown. Ordinary source compilation is asserted; source caching and startup/tier profiling are disabled. OS file pages are not flushed.

The five sweeps qualify 1,000,000 load responses. The pre-component retained-binary control qualifies 400,000 more; the direct first-candidate control qualifies another 400,000. Final-candidate acceptance totals 1,800,000 measured responses. Instrumented startup diagnostics qualify 270 additional responses and are excluded from performance scores. The superseded first candidate separately qualifies 1,400,000 measured responses; its negative results are retained.

### Absolute VJ medians

| Flag | Ready ms | All paths ms | Responses/s | p95 ms | CPU ms/response | End RSS MiB |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 62.3159 | 67.7415 | 11888.63 | 2.6953 | 0.1290 | 85.5234 |
| cpp-typed-slot-interpreter | 51.3069 | 56.6607 | 10812.77 | 2.9640 | 0.1210 | 51.1641 |
| cpp-tiered-jit | 57.6931 | 62.8803 | 12140.94 | 2.6343 | 0.1370 | 98.2031 |
| cpp-trace-jit | 57.3234 | 62.3542 | 10563.47 | 3.0241 | 0.1230 | 66.8594 |
| cpp-whole-program-aot | 59.2209 | 64.5954 | 12145.05 | 2.6362 | 0.1230 | 84.7031 |

### Paired VJ/Node ratios and 95% bootstrap intervals

| Flag | Ready | All paths | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 0.9755 [0.9420, 1.0415] | 0.9485 [0.9163, 1.0132] | 0.7772 [0.7716, 0.7809] | 1.5038 [1.4946, 1.5096] | 1.7365 [1.7200, 1.7500] | 0.9211 [0.9194, 0.9589] |
| cpp-typed-slot-interpreter | 0.7408 [0.6884, 0.7951] | 0.7458 [0.6860, 0.7922] | 0.7045 [0.7016, 0.7057] | 1.6842 [1.6696, 1.7058] | 1.6267 [1.6175, 1.6463] | 0.5496 [0.5482, 0.5703] |
| cpp-tiered-jit | 0.9438 [0.9087, 0.9980] | 0.9199 [0.8941, 0.9760] | 0.7886 [0.7847, 0.7943] | 1.4787 [1.4748, 1.4836] | 1.8514 [1.8378, 1.8649] | 1.0592 [1.0497, 1.0983] |
| cpp-trace-jit | 0.9603 [0.9440, 0.9905] | 0.9363 [0.9278, 0.9576] | 0.6880 [0.6853, 0.6900] | 1.6976 [1.6890, 1.6996] | 1.6622 [1.6486, 1.6622] | 0.7380 [0.7191, 0.7547] |
| cpp-whole-program-aot | 0.9833 [0.9592, 1.0327] | 0.9603 [0.9366, 1.0070] | 0.7928 [0.7852, 0.7963] | 1.4823 [1.4725, 1.4871] | 1.6511 [1.6400, 1.6667] | 0.9143 [0.9108, 0.9532] |

All six median and interval gates pass in this public-read workload. Each flag retains its own paired Node medians, raw values and run-to-run ratios in summary.json; a single Node median is not reused across sweeps. Bootstrap uses ten thousand median resamples and seed 20261002. This limited corpus does not complete the goal.

## Controlled comparison and retained negative evidence

The original baseline is the accepted host-registration-borrow product. Ten groups alternate baseline/candidate order; each binary has its own accompanying Node control. Ratios below compare VJ candidate directly with VJ baseline, not differences between independent Node sweeps.

| Metric | Baseline median | Final median | Final/baseline | 95% interval |
|---|---:|---:|---:|---|
| timeToReadyMs | 48.423625 | 48.548792 | 1.003722 | 0.989690-1.021593 |
| timeToAllPathsReadyMs | 56.284146 | 56.495625 | 1.009514 | 0.993189-1.022071 |
| throughputRequestsPerSecond | 10633.341220 | 10633.776939 | 0.999500 | 0.994653-1.002571 |
| cpuMsPerValidatedResponse | 0.122000 | 0.122000 | 1.000000 | 1.000000-1.008197 |
| rssBytes | 53551104.000000 | 53739520.000000 | 1.004134 | 1.000918-1.007366 |
| latencyMs.p95 | 2.998666 | 2.998771 | 1.000022 | 0.996352-1.002884 |

Throughput, p95 and startup intervals include no change. CPU does not establish an improvement; recorded CPU resolution and ties are retained. End RSS increases approximately 0.41% in this control, with an interval above one. No net speedup is claimed.

The first immutable-layout candidate recorded throughput ratio 0.993036 [0.990805, 0.998809] and p95 ratio 1.006226 [1.001270, 1.007483] against the same earlier baseline. Source inspection identified a redundant immutable type lookup in root traversal; the final candidate instead enumerates validated tags. The direct first/final control below does not establish a causal performance correction: every interval includes one. Keep the negative first result and avoid attributing the difference between separate controls entirely to root enumeration.

| Metric | Final/first candidate | 95% interval |
|---|---:|---|
| timeToReadyMs | 0.994901 | 0.972035-1.018937 |
| timeToAllPathsReadyMs | 0.994422 | 0.978574-1.017994 |
| throughputRequestsPerSecond | 0.996790 | 0.991055-1.002731 |
| cpuMsPerValidatedResponse | 1.004098 | 0.995935-1.012295 |
| rssBytes | 1.001833 | 0.998325-1.002751 |
| latencyMs.p95 | 1.001766 | 0.997160-1.005479 |

## Fresh startup cost boundaries

Six startup-only and three ownership-instrumented ordinary processes pass the response and lifecycle oracle. The generic ir.generate phase is absent from all six startup traces. Historical 44 ms semantic / 75 ms generic IR figures do not describe this source revision.

| Interval | Typed-slot three-run range ms | Tiered three-run range ms |
|---|---:|---:|
| semantic.analysis | 18.561-18.775 | 18.738-18.810 |
| cpp.checked-program-lowering | 6.162-6.335 | 6.002-6.064 |
| cpp.typed-program-setup | 4.158-4.308 | 4.006-4.163 |
| cpp.host-services-setup | 0.502-0.522 | 0.501-0.513 |

Dependency instrumentation admits fifty-one modules and 168 edges. Graph discovery takes 9.016-9.128 ms; module loading within it takes 5.491-5.587 ms; edge scanning takes 2.531-2.686 ms, including canonical resolution 2.250-2.375 ms. Checking/publication takes 9.474-9.585 ms; total dependency preparation is 18.586-18.713 ms. These nested diagnostic intervals are not additive performance predictions. Identity lookup itself records 168 calls and only 0.003039-0.003416 ms; it is not supported as the main startup cost.

Typed program preparation copies/validates and computes roots for 455 functions. Its three diagnostic totals are 4.011-4.112 ms: copy/validation 1.366-1.368 ms and root analysis 2.339-2.437 ms. Complete static checking and root metadata remain required. A smaller diagnostic interval alone is not a product speedup.

## Remaining work and next boundary

Cold-source startup already meets the initial public-read gate. Sustained throughput and CPU remain the larger sampled difference. Prior running-only CPU profiles belong to the preceding host-registration revision; their execution/host/GC shares must not be treated as measurements of this new source or multiplied by current CPU/response.

Next integrate canonical owner identity and globals into native entry/compiled program generation, then closure/capture and shared continuation/resume state. Remove displaced production owners after semantic, lifetime and ordinary-product acceptance. Predicted gains remain unknown until equivalent controlled measurements; this ownership prerequisite is not a measured explanation of the entire Node gap.

Complete native async, valid-artifact warm startup, authenticated writes/media, peak memory, extended steady-state runs and platform parity remain incomplete. No completion percentage or full-goal claim is made.

## Reproduction and evidence

Retained products: zig-out/performance/cpp-program-state-layout-roots-2026-10-02/. Run accept_serial.py then finish_acceptance.py serially against the frozen identities. Never rebuild or edit production sources during measurement. The first-control script uses the retained first-layout candidate; controlled_typed.py uses the pre-component host-registration product. Binary paths and guarded build configurations are recorded in builds.json.

- [Final raw evidence and scripts](../plan/evidence/cpp-program-state-layout-roots-2026-10-02/summary.json)
- [Controlled original/final results](../plan/evidence/cpp-program-state-layout-roots-2026-10-02/controlled-summary.json)
- [Direct first/final results](../plan/evidence/cpp-program-state-layout-roots-2026-10-02/first-control/controlled-summary.json)
- [Startup owner diagnostics](../plan/evidence/cpp-program-state-layout-roots-2026-10-02/startup-owner-summary.json)
- [Preserved negative first candidate](../plan/evidence/cpp-program-state-layout-first-2026-10-02/controlled-summary.json)
- [Source and binary verification](../plan/evidence/cpp-program-state-layout-roots-2026-10-02/final-identities.json)
- [Evidence hashes](../plan/evidence/cpp-program-state-layout-roots-2026-10-02/SHA256SUMS)
