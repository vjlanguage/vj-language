# C++ Authenticated Strategy State Entry: Five-Strategy Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: entry component accepted; no performance improvement established.

## Implemented replacement

The typed compiled owner publishes an owning immutable layout reference. Every product StrategyCallExecutor retains that same reference and checks ProgramInstance identity and both arenas before admission, compilation, root enumeration or host work. The discarded instance argument and implicit null-state entry are removed. Product construction now creates the typed owner before the strategy, so reverse destruction releases the strategy first. The layout reference does not own function bodies.

The constructor validates descriptor count/types without narrowing uint32 type identifiers. Invalid publication is explicitly distinguishable from a valid unsupported strategy. The product rejects invalid publication before installing eligibility or executing user code; it cannot silently fall back to checked execution to hide a binding failure. Standalone tests now own explicit layouts and instances.

No native global/capture/resume opcode admission, emitted context ABI, Rust or Cargo changes belong to this component. Generated native bodies still lack full state access. Native globals and shared continuation generation remain required next work, not completed features.

## Review and correctness

The review found two blockers: narrowing 32-bit type IDs to an 8-bit enum could accept invalid IDs, and zero eligibility on invalid binding could conceal failure as checked-only execution. Both are corrected and re-reviewed. Tests reject 257 and UINT32_MAX, distinguish constructor validity from unsupported functions, and verify null/foreign instances, wrong arenas and failure before root/host effects with preserved result sentinels. A first test incorrectly assumed a previous successful result in the typed fallback strategy; its assertion failure and explicit-sentinel correction are retained.

Five Debug backend/StrategyCallExecutor components pass. ASan/UBSan ProgramInstance, typed execution, strategy-entry and seven HTTP request/Task/service checks pass. All five guarded ReleaseFast products build. Fifteen ordinary module fixtures and five uncalled-invalid-import fixtures pass; static errors remain rejected before execution. Scope is six C++ headers/sources/tests, with before/after snapshots and a patch.

Source-review validation attempts were stopped before edits; owned process trees were verified terminal. Rejected-publication/binding builds remain historical evidence and are excluded from scores. Final source inputs and fifteen retained product binary hashes verify after measurement. Existing diagnostic-only unused-variable/function warnings are retained in build logs; they are not test failures.

## Equivalent product results

Five flags each complete ten alternating ordinary cold-source VJ/Node pairs over the fixed nineteen public-read paths, concurrency sixteen and ten thousand requests per process. Every counted response validates body and relevant headers. All processes exit zero, without signals or forced shutdown. Source caching and profiling are disabled; OS page caches are not flushed. The five sweeps qualify one million responses. An AOT retained-product control adds four hundred thousand: total 1.4 million measured responses. This is public-read acceptance, not whole-application or whole-language completion.

### Absolute VJ medians

| Flag | Ready ms | All paths ms | Responses/s | p95 ms | CPU ms/response | End RSS MiB |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 62.1845 | 67.6273 | 11832.45 | 2.7025 | 0.1300 | 85.6406 |
| cpp-typed-slot-interpreter | 51.1759 | 56.5134 | 10637.83 | 3.0065 | 0.1230 | 51.1641 |
| cpp-tiered-jit | 58.8796 | 63.7852 | 11992.62 | 2.6578 | 0.1390 | 98.1094 |
| cpp-trace-jit | 59.1501 | 64.1347 | 10450.43 | 3.0523 | 0.1245 | 67.3359 |
| cpp-whole-program-aot | 58.8335 | 64.3536 | 11985.53 | 2.6582 | 0.1250 | 84.8203 |

### Paired VJ/Node ratios and 95% intervals

| Flag | Ready | All paths | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.0018 [0.9271, 1.0254] | 0.9721 [0.9102, 0.9923] | 0.7820 [0.7751, 0.7892] | 1.5014 [1.4828, 1.5284] | 1.7333 [1.7013, 1.7432] | 0.9398 [0.9224, 0.9648] |
| cpp-typed-slot-interpreter | 0.7822 [0.7624, 0.8385] | 0.7747 [0.7548, 0.8149] | 0.7026 [0.7008, 0.7069] | 1.6680 [1.6602, 1.6841] | 1.6333 [1.6184, 1.6577] | 0.5617 [0.5494, 0.5759] |
| cpp-tiered-jit | 0.9382 [0.8798, 0.9625] | 0.9152 [0.8809, 0.9334] | 0.7939 [0.7894, 0.7997] | 1.4754 [1.4670, 1.4822] | 1.8591 [1.8411, 1.8919] | 1.0790 [1.0563, 1.1093] |
| cpp-trace-jit | 0.9807 [0.9609, 1.0135] | 0.9532 [0.9409, 0.9827] | 0.6909 [0.6874, 0.6946] | 1.6936 [1.6879, 1.7018] | 1.6513 [1.6382, 1.6712] | 0.7250 [0.7215, 0.7566] |
| cpp-whole-program-aot | 0.9734 [0.9497, 1.0005] | 0.9514 [0.9292, 0.9858] | 0.7949 [0.7887, 0.8025] | 1.4771 [1.4670, 1.4816] | 1.6689 [1.6533, 1.6846] | 0.9183 [0.9112, 0.9534] |

All thirty median/interval public-read gates pass. Each flag has its own paired Node distribution. Raw absolute Node medians and run-to-run ratios are retained in summary.json. Bootstrap uses ten thousand resamples and seed 20261002. No metric compensates for another.

## Direct retained-product AOT control

The baseline is the preceding immutable-layout-root product. Ten groups alternate baseline/candidate order, each with its own Node companion. Ratios below compare VJ directly with VJ. AOT is selected because the new dispatch authentication executes there; a typed-only control would not isolate this added strategy-entry cost. The helper retains its historical controlled_typed.py filename, but its strategy and all retained binary hashes explicitly select cpp-whole-program-aot.

| Metric | Baseline median | Candidate median | Candidate/baseline | 95% interval |
|---|---:|---:|---:|---|
| timeToReadyMs | 62.650521 | 62.080500 | 0.987186 | 0.970012-1.007344 |
| timeToAllPathsReadyMs | 70.876708 | 70.502896 | 0.994504 | 0.968897-1.006492 |
| throughputRequestsPerSecond | 11826.797755 | 11784.000071 | 0.993065 | 0.988413-1.006301 |
| cpuMsPerValidatedResponse | 0.125000 | 0.126000 | 1.008000 | 0.996032-1.016000 |
| rssBytes | 89030656.000000 | 88899584.000000 | 1.000646 | 0.996694-1.002941 |
| latencyMs.p95 | 2.686500 | 2.698396 | 1.004982 | 0.998458-1.009580 |

Every interval includes one. No improvement or stable regression is established. Authentication is a correctness prerequisite, not an explanation or measured removal of the full Node CPU gap. Startup diagnostic intervals from the prior layout revision must not be assigned to this revision: constructor ordering also changes nested phase attribution.

## Remaining implementation and acceptance

The strategy boundary now consumes validated state, but native program copying still excludes globals and generated native contexts do not yet carry shared instance state. Next replace that native contract and implement canonical global load/store, initializer ownership and root publication before enabling those instructions. Then integrate captures and explicit suspension/resume frames under the selected full execution-state contract. Expected gains remain unknown until equivalent controls.

Warm artifacts, authenticated writes/media, peak memory, extended steady-state load, platform coverage and complete native async remain incomplete. The goal remains active. No completion percentage is assigned.

## Reproduction and evidence

Retained products and helpers: zig-out/performance/cpp-native-state-entry-2026-10-02/. Run accept_serial.py and finish_components.py serially against the recorded frozen sources. Rejected local products are retained separately and must not be selected for measurement. All source/build/runtime configurations are in the archived records.

- [All metrics](../plan/evidence/cpp-native-state-entry-2026-10-02/summary.json)
- [AOT retained-product control](../plan/evidence/cpp-native-state-entry-2026-10-02/controlled-summary.json)
- [Build identities](../plan/evidence/cpp-native-state-entry-2026-10-02/builds.json)
- [Final source and binary verification](../plan/evidence/cpp-native-state-entry-2026-10-02/final-identities.json)
- [Source review](../plan/evidence/cpp-native-state-entry-2026-10-02/review.json)
- [Acceptance commands](../plan/evidence/cpp-native-state-entry-2026-10-02/acceptance-commands.json)
- [ASan/UBSan entry checks](../plan/evidence/cpp-native-state-entry-2026-10-02/asan-entry.json)
- [Evidence hashes](../plan/evidence/cpp-native-state-entry-2026-10-02/SHA256SUMS)
