# C++ Fully Qualified First Response: Five Policies

Status: ordinary-source startup independently replayed on unchanged C++ products. The benchmark readiness owner is corrected; this is measurement correctness and new evidence, not a production-engine speed improvement. Rust/Cargo and compiler/runtime inputs remain unchanged.

## Exact response and lifetime contract

HTTP response completion is captured in the client callback before promise continuation and fixture validation. The same response must pass HTTP status, complete security/transport headers and the full populated health body before readiness returns. Transport failures remain retryable; an invalid successful fixture response fails acquisition immediately. Raw status, headers, body, response latency, completion time, qualification-completion time and attempt history are retained. CPU observation occurs after qualification; query lag is explicit and is not subtracted.

Independent Python replay validates all one hundred exact first-health proofs, including strict body scalar types, duplicate/missing header rejection and response/qualification/query ordering. Resource tick conversion, process identity and monotonicity are independently replayed at all five boundaries. Thirty-eight observer/response/statistics checks pass with zero skips. The unchanged 124 product files and 155 ordinary-source gates are reused with their frozen identities; no fresh product build is claimed. The new 7,403-input generation differs in exactly the benchmark loop, shared response contract and response-contract tests.

## Startup workload

Five native ARM64 macOS ReleaseFast products each run ten alternating VJ/Node pairs through ordinary vj run or the equivalent Node application, complete static checking, empty source caches, nineteen populated public routes and concurrency sixteen. Each process serves 1,000 subsequent valid responses and exits normally: 100,000 valid follow-on responses and one hundred normal exits. OS caches are not purged. The initial database/fixture preparation contract is shared and disclosed in raw reports; ordinary application/database initialization remains in the startup boundary.

This cohort qualifies startup only. Its short follow-on load does not qualify sustained throughput, request CPU, p95 or long-load peak RSS; raw reports retain those arithmetic fields for audit, but no sustained acceptance or old-score transfer is assigned. The separately sealed 120,000-response cohort establishes its own long-load contract and has only predicate-level first-health evidence. Neither cohort alone closes the full language goal.

## Absolute startup metrics and uncertainty

Every metric retains all ten pairs. Medians and min–max ranges for each runtime are marginal statistics; ratio medians and 95% percentile bootstrap intervals use matched pairs, 10,000 samples and seed 20260927. Times and CPU are milliseconds. The initial gate is at most 2× Node. Observer/helper delay can affect later all-routes readiness and warmup; these are observer-cohort results, not uninstrumented gains.

| Policy | Startup metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95% CI] | Gate |
| --- | --- | ---: | ---: | ---: | --- |
| cpp-native-baseline | timeToReadyMs | 40.761667 (39.601292–46.234833) | 60.652917 (59.791500–76.007958) | 0.671394 [0.651221, 0.679396] | Pass |
| cpp-native-baseline | timeToAllPathsReadyMs | 47.591312 (46.333167–61.155708) | 69.164938 (68.646666–86.215625) | 0.689487 [0.676978, 0.696033] | Pass |
| cpp-native-baseline | cpuThroughFirstValidHealthMs | 42.947604 (41.770166–44.287958) | 66.022812 (63.651875–73.160333) | 0.653758 [0.636902, 0.665209] | Pass |
| cpp-native-baseline | cpuThroughAllPathsReadyMs | 52.412416 (51.336291–58.028250) | 73.796833 (71.531166–81.473916) | 0.706967 [0.697268, 0.735028] | Pass |
| cpp-typed-slot-interpreter | timeToReadyMs | 40.902625 (40.341708–58.687416) | 60.711083 (60.000333–61.971583) | 0.675435 [0.669883, 0.684945] | Pass |
| cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 47.192437 (46.873917–72.396208) | 69.443667 (68.650833–72.400375) | 0.679626 [0.675048, 0.691404] | Pass |
| cpp-typed-slot-interpreter | cpuThroughFirstValidHealthMs | 37.286895 (36.792333–45.776291) | 65.450771 (63.629083–68.187333) | 0.573449 [0.564188, 0.580552] | Pass |
| cpp-typed-slot-interpreter | cpuThroughAllPathsReadyMs | 39.979749 (39.435041–49.357833) | 73.444875 (71.527875–77.068875) | 0.547007 [0.539186, 0.553950] | Pass |
| cpp-tiered-jit | timeToReadyMs | 40.622188 (39.649708–57.670291) | 60.340333 (58.610833–62.488750) | 0.675967 [0.658188, 0.685748] | Pass |
| cpp-tiered-jit | timeToAllPathsReadyMs | 47.318730 (46.225708–68.756791) | 69.075854 (67.823708–72.487125) | 0.685836 [0.673804, 0.697074] | Pass |
| cpp-tiered-jit | cpuThroughFirstValidHealthMs | 42.003708 (41.004625–53.033083) | 64.992041 (63.565750–67.567291) | 0.647188 [0.635067, 0.658813] | Pass |
| cpp-tiered-jit | cpuThroughAllPathsReadyMs | 51.526458 (50.177958–66.532000) | 72.514646 (71.662541–75.746625) | 0.711468 [0.700406, 0.718161] | Pass |
| cpp-trace-jit | timeToReadyMs | 40.965291 (39.878500–56.947875) | 60.961562 (57.575542–61.420833) | 0.673903 [0.667935, 0.733343] | Pass |
| cpp-trace-jit | timeToAllPathsReadyMs | 47.511333 (46.227375–67.980958) | 69.781146 (66.498042–70.427375) | 0.683709 [0.677238, 0.742267] | Pass |
| cpp-trace-jit | cpuThroughFirstValidHealthMs | 37.742312 (37.353333–42.887166) | 64.625666 (63.457916–67.973166) | 0.588911 [0.580988, 0.607119] | Pass |
| cpp-trace-jit | cpuThroughAllPathsReadyMs | 40.662666 (40.282125–46.284333) | 72.723500 (71.619083–76.090166) | 0.564844 [0.556260, 0.581336] | Pass |
| cpp-whole-program-aot | timeToReadyMs | 69.259458 (67.493959–93.279709) | 60.506625 (59.310958–66.690292) | 1.138270 [1.128801, 1.157280] | Pass |
| cpp-whole-program-aot | timeToAllPathsReadyMs | 75.260833 (74.046292–103.832042) | 69.220667 (68.063875–76.284708) | 1.085502 [1.074033, 1.096148] | Pass |
| cpp-whole-program-aot | cpuThroughFirstValidHealthMs | 66.217270 (65.235791–76.899458) | 65.568812 (64.433500–69.650000) | 1.007143 [0.996874, 1.031268] | Pass |
| cpp-whole-program-aot | cpuThroughAllPathsReadyMs | 68.604812 (67.769916–80.008916) | 73.717124 (72.335291–77.777125) | 0.931833 [0.919822, 0.955655] | Pass |

## Root-cause interpretation and next work

The historical roughly 44 ms semantic and 75 ms generic-IR startup observations are superseded. Current ordinary C++ execution owns a checked source graph and lowers directly to typed CFG; the expensive generic-IR route is already removed. Current instrumented graph admission is approximately 19.8945 ms, dependency parsing 4.081 ms and full validation 4.342 ms with overlapping scopes; effect propagation totals 0.474 ms. They do not justify removing complete checks or selecting another broad frontend rewrite without current removable-cost evidence.

The measured narrow startup/long-load contracts must be distinguished from full language/application parity. Next work should expand representative workload/error/resource-lifecycle coverage and separately establish valid-artifact warm startup and complete lifetime resource accounting before claiming the language-wide floor. Cross-platform/profile and independent x86 execution/unwind coverage remain unknown. Every further engine redesign requires current cost attribution, explicit ownership/invariants and controlled equivalent old/new validation.

[First-response owner and failure contract](vj-cpp-first-response-qualification-decision-2026-10-03.md). [Separate long-load resource cohort](vj-cpp-process-resource-five-policy-results-2026-10-03.md). [Exact source, commands and independent replay](../plan/evidence/cpp-qualified-startup-resources-2026-10-03/README.md) (unavailable).
