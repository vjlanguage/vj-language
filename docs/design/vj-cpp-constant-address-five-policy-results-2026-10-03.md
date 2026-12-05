# Constant Address Selection: Five-Policy Product Results

Status: fixed-workload comparison independently verified; complete goal acceptance remains open.

Artifact availability update: the generated `zig-out` tree was removed after the
formal archive was created. All 104 archived files still authenticate and all
7,392 source identities still match. Live product executables and the live-stage
verification command are no longer available; rebuilding requires a newly
identified product generation. Archived raw results and verifier source remain.
[Subsequent diagnostic artifact-loss record](../plan/evidence/cpp-current-write-tail-client-unavailable-2026-10-03/README.md) (unavailable).

## Implementation and qualification

The C++ direct MC emitter now selects encodable constant slot displacements instead of materializing each offset in a scratch register. Larger offsets retain the general address form. Canonical state, complete static checking, shared runtime operations and the 455-function catalog remain required. Rust and Cargo are unchanged. The ordinary C++ source path directly lowers the fully checked source graph to checked CFG; legacy generic IR is not traversed on this path.

The five build selections are `cpp-native-baseline`, `cpp-typed-slot-interpreter`, `cpp-tiered-jit`, `cpp-trace-jit`, and `cpp-whole-program-aot`. Each ReleaseFast product is selected with `scripts/maintenance/vj_build.sh -Dcpp-solution=<selection> -Doptimize=ReleaseFast`. No runtime selector or Rust fallback is used. Qualification passes 298 Debug tests, five ReleaseFast products, the frontend suite, fifteen route smoke checks and 155 ordinary-source gates. Independent address-boundary fixtures check values, locals, neighboring shared cells, initialization, cursor state and opcode counts. Other-platform execution remains unqualified.

## Acquisition and evidence

Ten alternating-order VJ/Node pairs per policy and workload run at concurrency sixteen. Public reads use nineteen fixed populated cases and 120,000 responses per process. Authenticated category edits use 10,000 responses per process, including persisted-state validation. Ordinary `vj run vjblog/api.vj` is the execution path. Source/compiler caches are disabled; OS filesystem caches are not purged. No prepared artifact or benchmark-specific execution shortcut is used.

The independent verifier authenticates 7,392 source files, 109 runtime resources, fifteen executables and 10,895 Node dependency files. Node v24.14.1 and Express 5.2.1 are bound to the recorded absolute executable and dependency identities. External LLVM dynamic-library bytes match before and after acquisition. All sixty bootstrap intervals reproduce with seed 20261002 and 10,000 resamples.

All 13,000,000 measured response bodies and headers validate, with 200 normal child exits. All sixty paired-median/interval gates pass, but only 597/600 individual gates pass. No failed round is excluded. No build, profiler or other workload runs concurrently; read-only evidence inspection and documentation occur on a non-isolated host.

CPU/response is process CPU during timed load divided by valid responses, including runtime threads; startup and shutdown CPU are excluded. RSS is end-of-load, not peak. First valid response is externally observed readiness, not an independently measured listener timestamp. Paired-ratio medians can differ from the ratio of absolute medians. Throughput must be at least 0.5x Node; each other metric must be at most 2x Node.

## Absolute values, observed ranges and paired ratios

### Public reads

Cells show median [minimum–maximum] across ten runs. Intervals describe the paired-ratio median, not every individual run.

| Policy | Metric | VJ | Node | Paired VJ/Node | 95% interval | Median/interval gate |
|---|---|---:|---:|---:|---:|---|
| `cpp-native-baseline` | First valid response (ms) | 45.603833 [39.289167–83.763791] | 61.337520 [60.051792–98.671625] | 0.734165 | 0.648775–0.751489 | Pass |
| `cpp-native-baseline` | All paths ready (ms) | 50.903229 [44.370417–89.062458] | 69.266396 [68.019375–106.697667] | 0.725977 | 0.644507–0.739717 | Pass |
| `cpp-native-baseline` | Throughput (responses/s) | 20721.955438 [20074.926176–20816.471597] | 16650.295128 [16506.086516–16687.298172] | 1.244402 | 1.232784–1.249145 | Pass |
| `cpp-native-baseline` | p95 latency (ms) | 1.537416 [1.531208–1.551792] | 1.692354 [1.683209–1.698541] | 0.907773 | 0.906160–0.911251 | Pass |
| `cpp-native-baseline` | Load CPU/response (ms) | 0.065042 [0.064667–0.065833] | 0.061833 [0.061750–0.062417] | 1.051213 | 1.044355–1.055331 | Pass |
| `cpp-native-baseline` | End RSS (MiB) | 80.851562 [79.515625–81.500000] | 109.367188 [108.906250–120.156250] | 0.738994 | 0.703970–0.742903 | Pass |
| `cpp-typed-slot-interpreter` | First valid response (ms) | 44.920187 [39.001583–46.100209] | 61.109916 [59.257667–66.446375] | 0.732329 | 0.676489–0.748568 | Pass |
| `cpp-typed-slot-interpreter` | All paths ready (ms) | 50.012999 [43.732416–50.984959] | 69.160000 [67.107917–74.739125] | 0.720709 | 0.671618–0.729748 | Pass |
| `cpp-typed-slot-interpreter` | Throughput (responses/s) | 19122.398020 [18930.564433–19198.732629] | 16650.743297 [16568.648537–16728.381325] | 1.150351 | 1.142867–1.151202 | Pass |
| `cpp-typed-slot-interpreter` | p95 latency (ms) | 1.679292 [1.675208–1.692542] | 1.692770 [1.678583–1.702208] | 0.991265 | 0.989614–0.996964 | Pass |
| `cpp-typed-slot-interpreter` | Load CPU/response (ms) | 0.067917 [0.067667–0.068667] | 0.061833 [0.061583–0.062167] | 1.096904 | 1.095816–1.102842 | Pass |
| `cpp-typed-slot-interpreter` | End RSS (MiB) | 43.453125 [43.375000–43.546875] | 109.398438 [108.875000–109.875000] | 0.397374 | 0.396375–0.398624 | Pass |
| `cpp-tiered-jit` | First valid response (ms) | 44.559042 [39.102667–46.032125] | 61.289125 [60.169542–62.640084] | 0.729342 | 0.687349–0.747700 | Pass |
| `cpp-tiered-jit` | All paths ready (ms) | 50.666041 [44.078417–51.829459] | 69.290312 [68.094959–70.824042] | 0.732400 | 0.685479–0.744502 | Pass |
| `cpp-tiered-jit` | Throughput (responses/s) | 20660.582787 [20513.045658–20770.403249] | 16655.092461 [16584.917134–16824.465844] | 1.241320 | 1.237475–1.245031 | Pass |
| `cpp-tiered-jit` | p95 latency (ms) | 1.533917 [1.526416–1.545958] | 1.693792 [1.674958–1.698792] | 0.906528 | 0.903718–0.910334 | Pass |
| `cpp-tiered-jit` | Load CPU/response (ms) | 0.067250 [0.066750–0.067583] | 0.061833 [0.061250–0.061917] | 1.087601 | 1.085581–1.090237 | Pass |
| `cpp-tiered-jit` | End RSS (MiB) | 92.484375 [91.625000–93.671875] | 109.445312 [108.875000–120.265625] | 0.842277 | 0.806817–0.849264 | Pass |
| `cpp-trace-jit` | First valid response (ms) | 45.772771 [39.179875–49.833667] | 61.141479 [59.669333–64.474791] | 0.742404 | 0.712968–0.758496 | Pass |
| `cpp-trace-jit` | All paths ready (ms) | 50.444354 [44.058709–57.268833] | 69.439375 [67.663625–72.486625] | 0.725310 | 0.698083–0.737869 | Pass |
| `cpp-trace-jit` | Throughput (responses/s) | 18710.800388 [18670.611974–18806.671135] | 16647.391039 [16551.206676–16727.152165] | 1.125011 | 1.120961–1.127521 | Pass |
| `cpp-trace-jit` | p95 latency (ms) | 1.713334 [1.705667–1.717625] | 1.694166 [1.686125–1.702375] | 1.010638 | 1.008450–1.013388 | Pass |
| `cpp-trace-jit` | Load CPU/response (ms) | 0.069167 [0.068750–0.069417] | 0.061875 [0.061583–0.062250] | 1.117686 | 1.114865–1.120270 | Pass |
| `cpp-trace-jit` | End RSS (MiB) | 43.726562 [43.312500–43.875000] | 109.476562 [104.890625–120.031250] | 0.399401 | 0.397303–0.401049 | Pass |
| `cpp-whole-program-aot` | First valid response (ms) | 96.646042 [94.136500–108.215458] | 61.191041 [59.414375–62.531625] | 1.572974 | 1.540207–1.652112 | Pass |
| `cpp-whole-program-aot` | All paths ready (ms) | 101.323375 [98.813917–115.287583] | 69.221042 [67.453583–70.664041] | 1.467307 | 1.431262–1.537444 | Pass |
| `cpp-whole-program-aot` | Throughput (responses/s) | 19018.002146 [18915.575444–19199.003827] | 16656.930626 [16456.152668–17020.009650] | 1.140280 | 1.138531–1.149170 | Pass |
| `cpp-whole-program-aot` | p95 latency (ms) | 1.687937 [1.674792–1.695208] | 1.695104 [1.622459–1.717333] | 0.996776 | 0.991914–1.000520 | Pass |
| `cpp-whole-program-aot` | Load CPU/response (ms) | 0.068125 [0.067500–0.068500] | 0.061708 [0.060500–0.062500] | 1.104381 | 1.095430–1.106757 | Pass |
| `cpp-whole-program-aot` | End RSS (MiB) | 93.062500 [92.125000–93.250000] | 109.328125 [108.890625–120.406250] | 0.846999 | 0.823198–0.853543 | Pass |

### Persisted category edits

Cells show median [minimum–maximum] across ten runs. Intervals describe the paired-ratio median, not every individual run.

| Policy | Metric | VJ | Node | Paired VJ/Node | 95% interval | Median/interval gate |
|---|---|---:|---:|---:|---:|---|
| `cpp-native-baseline` | First valid response (ms) | 44.608583 [41.942541–46.060250] | 61.715646 [59.912333–66.289875] | 0.722377 | 0.677070–0.744468 | Pass |
| `cpp-native-baseline` | All paths ready (ms) | 100.414521 [100.063375–101.758625] | 135.882708 [134.172291–172.720375] | 0.737302 | 0.718604–0.746393 | Pass |
| `cpp-native-baseline` | Throughput (responses/s) | 3873.226094 [3812.736433–3997.840234] | 3179.621676 [3065.266771–3354.845019] | 1.229292 | 1.198027–1.248180 | Pass |
| `cpp-native-baseline` | p95 latency (ms) | 4.742896 [4.521000–4.899209] | 8.766854 [8.414416–9.019917] | 0.536564 | 0.530925–0.559400 | Pass |
| `cpp-native-baseline` | Load CPU/response (ms) | 0.323500 [0.317000–0.328000] | 0.291500 [0.276000–0.298000] | 1.105130 | 1.085616–1.128028 | Pass |
| `cpp-native-baseline` | End RSS (MiB) | 83.210938 [82.234375–84.281250] | 95.007812 [94.593750–95.328125] | 0.875706 | 0.870550–0.884912 | Pass |
| `cpp-typed-slot-interpreter` | First valid response (ms) | 43.157895 [39.166833–45.899166] | 60.260437 [58.769250–65.229167] | 0.700916 | 0.662398–0.753649 | Pass |
| `cpp-typed-slot-interpreter` | All paths ready (ms) | 98.301209 [93.383917–104.486458] | 133.922791 [132.212083–139.441375] | 0.725814 | 0.707714–0.754153 | Pass |
| `cpp-typed-slot-interpreter` | Throughput (responses/s) | 3703.278312 [3594.702182–3824.024876] | 3183.196409 [3094.544325–3316.710945] | 1.166788 | 1.149545–1.191658 | Pass |
| `cpp-typed-slot-interpreter` | p95 latency (ms) | 4.899104 [4.692417–5.007209] | 8.681562 [8.382583–8.838917] | 0.562064 | 0.552108–0.573322 | Pass |
| `cpp-typed-slot-interpreter` | Load CPU/response (ms) | 0.337000 [0.329000–0.342000] | 0.290000 [0.280000–0.300000] | 1.156067 | 1.141154–1.179931 | Pass |
| `cpp-typed-slot-interpreter` | End RSS (MiB) | 43.062500 [43.000000–43.203125] | 94.742188 [94.546875–95.046875] | 0.454343 | 0.453647–0.455394 | Pass |
| `cpp-tiered-jit` | First valid response (ms) | 44.488584 [39.142083–44.684500] | 60.904479 [59.404375–62.231667] | 0.724410 | 0.690347–0.736348 | Pass |
| `cpp-tiered-jit` | All paths ready (ms) | 100.181667 [94.945416–101.667792] | 134.815520 [133.820708–138.305083] | 0.742787 | 0.722698–0.745694 | Pass |
| `cpp-tiered-jit` | Throughput (responses/s) | 3766.027840 [2124.529698–3886.437141] | 3216.913588 [3115.690536–3296.920676] | 1.170466 | 0.812103–1.196009 | Pass |
| `cpp-tiered-jit` | p95 latency (ms) | 4.995729 [4.780583–21.110500] | 8.622792 [8.507917–8.788625] | 0.578992 | 0.559131–1.919314 | Pass |
| `cpp-tiered-jit` | Load CPU/response (ms) | 0.351000 [0.344000–0.362000] | 0.287000 [0.282000–0.293000] | 1.216783 | 1.207612–1.245197 | Pass |
| `cpp-tiered-jit` | End RSS (MiB) | 103.929688 [102.171875–104.781250] | 94.710938 [94.125000–95.078125] | 1.097471 | 1.091355–1.103427 | Pass |
| `cpp-trace-jit` | First valid response (ms) | 44.437313 [39.351916–45.934583] | 60.546646 [57.544000–62.047500] | 0.727216 | 0.696803–0.750499 | Pass |
| `cpp-trace-jit` | All paths ready (ms) | 100.088437 [93.324250–100.965708] | 135.009104 [130.920125–137.247875] | 0.735873 | 0.721831–0.743139 | Pass |
| `cpp-trace-jit` | Throughput (responses/s) | 3672.471541 [3577.026192–3733.162737] | 3197.972009 [2833.867928–3270.951117] | 1.149045 | 1.128520–1.166850 | Pass |
| `cpp-trace-jit` | p95 latency (ms) | 4.944271 [4.871875–5.157875] | 8.714604 [8.523083–9.147167] | 0.568221 | 0.557468–0.586672 | Pass |
| `cpp-trace-jit` | Load CPU/response (ms) | 0.341000 [0.338000–0.345000] | 0.288500 [0.282000–0.299000] | 1.181819 | 1.168733–1.201783 | Pass |
| `cpp-trace-jit` | End RSS (MiB) | 43.250000 [43.187500–43.515625] | 94.781250 [94.468750–95.281250] | 0.456902 | 0.455730–0.457647 | Pass |
| `cpp-whole-program-aot` | First valid response (ms) | 96.493124 [94.123083–100.033791] | 61.068750 [59.203250–66.483291] | 1.575366 | 1.500400–1.625455 | Pass |
| `cpp-whole-program-aot` | All paths ready (ms) | 151.966458 [149.274125–159.896125] | 135.867458 [133.375625–142.077666] | 1.114092 | 1.094632–1.152265 | Pass |
| `cpp-whole-program-aot` | Throughput (responses/s) | 3612.789377 [1726.812667–3755.531605] | 3092.462669 [2852.248366–3171.218737] | 1.173124 | 1.147856–1.201803 | Pass |
| `cpp-whole-program-aot` | p95 latency (ms) | 5.118500 [4.805167–31.154833] | 9.022375 [8.823583–9.352375] | 0.562605 | 0.552428–0.580348 | Pass |
| `cpp-whole-program-aot` | Load CPU/response (ms) | 0.344000 [0.335000–0.352000] | 0.297500 [0.292000–0.305000] | 1.148206 | 1.140940–1.158249 | Pass |
| `cpp-whole-program-aot` | End RSS (MiB) | 92.656250 [91.125000–93.156250] | 94.546875 [94.203125–95.046875] | 0.978951 | 0.970475–0.983152 | Pass |

## Retained individual failures

| Policy | Workload | Round | Metric | VJ absolute | Node absolute | Ratio |
|---|---|---:|---|---:|---:|---:|
| `cpp-tiered-jit` | category-edit | 2 | p95 (ms) | 19.513166 | 8.532541 | 2.286911 |
| `cpp-tiered-jit` | category-edit | 8 | p95 (ms) | 21.110500 | 8.703209 | 2.425600 |
| `cpp-whole-program-aot` | category-edit | 3 | p95 (ms) | 31.154833 | 9.139958 | 3.408641 |

These rounds validate all responses and persistence and exit normally. They are runtime latency failures, not startup failures. Neither formal lane enables runtime profiling, so compilation, GC, SQLite persistence, scheduler delay and client/host interference are not separated for the tail events. No cause is assigned from policy names or wall/CPU ratios alone. All-round stability is not qualified. Historical startup spikes remain retained and unexplained in their own generations; their absence in this cohort does not prove they were fixed.

## Mechanism evidence and next work

Three separately instrumented ordinary-source runs retain all 455 functions and 19,469 checked instructions. Native instructions fall from 542,885 to 444,228; object bytes fall from 2,243,312 to 1,848,960. Native emission has a 29.259 ms median and first-valid response spans 93.411–94.684 ms. These diagnostics validate 3,000 additional responses and normal exits. They are not the formal throughput workload. Predecessor/current timing cohorts are not randomized paired causal measurements; no exact speedup is attributed to the address change.

The design follows mature direct baseline compilation: [V8 Sparkplug](https://v8.dev/blog/sparkplug) generates code directly while sharing interpreter frames and runtime builtins. VJ uses its own checked CFG and canonical activation contract; copying V8 does not establish correctness or performance.

Next priority is request-level attribution of the retained persisted-write tail failures across the shared host/runtime/persistence boundaries, while keeping this source generation and its raw failures intact. Continue investigating the known provider-loading startup spike separately. Full language/application differential parity, source-free hot artifacts, independent unwind verification, other-platform execution, startup CPU and peak memory remain incomplete. Fixed-workload median gates do not establish full goal completion.

## Reproduction and archive

The live products and scripts are under `zig-out/performance/cpp-mc-constant-address-final-2026-10-03`. Exact build, source-validation and comparison commands and environments are retained in the evidence. Independent verification: `python3 zig-out/performance/cpp-mc-constant-address-final-2026-10-03/verify_final_results.py`. A new acquisition requires a fresh directory; the drivers reject overwriting prior results.

[Archived raw results, commands, verifiers, dependency identities and changed-source snapshots](../plan/evidence/cpp-mc-constant-address-final-2026-10-03/README.md) (unavailable). Generated executables remain outside the documentation archive. [Address-selection contract and diagnostics](vj-cpp-native-slot-address-selection-2026-10-03.md).
