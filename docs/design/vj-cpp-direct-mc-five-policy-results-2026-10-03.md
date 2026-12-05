# Direct MC Five-Policy Product Results

Status: fixed-workload comparison verified; complete goal acceptance remains open.

## Generation and qualification

Only C++ production and its build/test integration are changed. Rust and Cargo remain unchanged. Whole-program AOT emits native instructions directly from checked CFG through LLVM MC, without LLVM IR construction or assembly text. Every admitted AOT catalog entry is compiled and resolved before user effects. Complete static checking, canonical activation state and shared host/action owners remain required.

The five build selections are `cpp-native-baseline`, `cpp-typed-slot-interpreter`, `cpp-tiered-jit`, `cpp-trace-jit`, and `cpp-whole-program-aot`. Each retained ReleaseFast product is built using `scripts/maintenance/vj_build.sh -Dcpp-solution=<selection> -Doptimize=ReleaseFast`. Runtime switching and Rust fallback are not used.

Fresh qualification passes 298 Debug tests across five suites, all five ReleaseFast builds, the frontend suite, fifteen route smoke checks and 155 ordinary-source semantic/correctness gates. Tests include an independent arithmetic oracle rather than relying only on agreement between generated implementations.

## Acquisition and evidence

The independent final verifier checks 7,392 source identities, 109 runtime resource identities, 15 product executables and 10,895 Node dependency files. The recorded absolute Node executable is invoked directly. The comparator is Node v24.14.1 with Express 5.2.1. All sixty bootstrap intervals reproduce with seed 20261002 and 10,000 resamples.

Each policy has ten alternating-order VJ/Node pairs per workload, concurrency sixteen. Public reads use nineteen fixed populated cases with 120,000 responses per process; persisted authenticated category edits use 10,000 responses per process. Ordinary `vj run vjblog/api.vj` executes the checked source path. Compiler/source caches are disabled, but OS filesystem caches are not purged. No prepared artifact or benchmark-only execution shortcut is used. No other build, profiler or workload runs concurrently with scored acquisition; read-only evidence inspection and documentation work occur. The host is not isolated.

There are 13,000,000 validated response bodies and headers, 200 normal child exits, 598/600 individual gates and 60/60 median/interval gates. Every recorded failure is retained.

CPU per response is process CPU delta during timed load divided by validated responses; it includes background work and excludes startup/readiness/shutdown CPU. RSS is end-of-load resident memory, not peak RSS. Readiness means the harness-observed first valid response; all-path readiness includes the entire fixed correctness probe set.

## Absolute values, variation and paired ratios

The ratio is VJ/Node. Lower is better except throughput. Startup, latency, CPU and RSS gates require at most 2x; throughput requires at least 0.5x. Central/interval gates apply to the paired-ratio median and its bootstrap interval; they do not imply that every individual round passes. Absolute values are medians with the observed minimum–maximum range.

### public-read

| Policy | Metric | VJ median [min–max] | Node median [min–max] | Paired ratio | 95% interval | Central/interval gate |
|---|---|---:|---:|---:|---:|---|
| `cpp-native-baseline` | First valid response (ms) | 41.461000 [40.291250–42.699333] | 61.522562 [60.920625–78.654584] | 0.663916 | 0.646933–0.680944 | Pass |
| `cpp-native-baseline` | All paths ready (ms) | 46.628000 [45.522584–50.916583] | 69.328417 [68.950250–86.872250] | 0.666288 | 0.646803–0.677980 | Pass |
| `cpp-native-baseline` | Throughput (responses/s) | 20549.492614 [19844.096237–20666.205710] | 16397.643859 [16153.063740–16535.248189] | 1.250379 | 1.235686–1.260747 | Pass |
| `cpp-native-baseline` | p95 latency (ms) | 1.545041 [1.537625–1.581166] | 1.712395 [1.699167–1.733000] | 0.904441 | 0.897415–0.908927 | Pass |
| `cpp-native-baseline` | Load CPU/response (ms) | 0.065500 [0.065250–0.066917] | 0.062750 [0.062250–0.063583] | 1.046003 | 1.036697–1.055175 | Pass |
| `cpp-native-baseline` | End RSS (MiB) | 80.906250 [79.234375–81.953125] | 109.351562 [108.859375–109.625000] | 0.739397 | 0.738221–0.744002 | Pass |
| `cpp-typed-slot-interpreter` | First valid response (ms) | 42.068666 [40.749625–47.544125] | 61.077895 [60.408041–67.637000] | 0.685856 | 0.678768–0.721045 | Pass |
| `cpp-typed-slot-interpreter` | All paths ready (ms) | 47.113792 [45.555875–53.942959] | 69.195708 [68.740333–76.071000] | 0.676809 | 0.669364–0.707794 | Pass |
| `cpp-typed-slot-interpreter` | Throughput (responses/s) | 18956.883907 [17737.352273–19567.622267] | 16421.394303 [16183.665906–16460.970832] | 1.154286 | 1.148932–1.161903 | Pass |
| `cpp-typed-slot-interpreter` | p95 latency (ms) | 1.691042 [1.674459–1.744250] | 1.709750 [1.705750–1.721625] | 0.989086 | 0.982631–0.993446 | Pass |
| `cpp-typed-slot-interpreter` | Load CPU/response (ms) | 0.068625 [0.066167–0.070750] | 0.062667 [0.062500–0.063167] | 1.096277 | 1.087597–1.101129 | Pass |
| `cpp-typed-slot-interpreter` | End RSS (MiB) | 43.164062 [43.125000–43.312500] | 109.382812 [109.031250–120.421875] | 0.394897 | 0.393948–0.395884 | Pass |
| `cpp-tiered-jit` | First valid response (ms) | 44.812479 [43.549375–46.137791] | 65.519500 [60.052000–104.113709] | 0.690660 | 0.663858–0.737042 | Pass |
| `cpp-tiered-jit` | All paths ready (ms) | 50.424791 [49.930875–51.835459] | 74.014396 [68.091625–112.381292] | 0.693702 | 0.668385–0.729571 | Pass |
| `cpp-tiered-jit` | Throughput (responses/s) | 20451.756995 [20280.865481–20635.204769] | 16432.254087 [16256.185839–16459.554136] | 1.248847 | 1.240729–1.256224 | Pass |
| `cpp-tiered-jit` | p95 latency (ms) | 1.543187 [1.535958–1.552708] | 1.708854 [1.703417–1.715708] | 0.902412 | 0.900765–0.907197 | Pass |
| `cpp-tiered-jit` | Load CPU/response (ms) | 0.067667 [0.067250–0.067917] | 0.062583 [0.062417–0.063250] | 1.078559 | 1.073853–1.083888 | Pass |
| `cpp-tiered-jit` | End RSS (MiB) | 92.085938 [91.156250–93.125000] | 109.296875 [109.140625–109.609375] | 0.842098 | 0.838208–0.846812 | Pass |
| `cpp-trace-jit` | First valid response (ms) | 45.828250 [42.424417–51.924208] | 63.726062 [58.581083–118.178000] | 0.731734 | 0.649630–0.761036 | Pass |
| `cpp-trace-jit` | All paths ready (ms) | 50.973563 [49.769500–58.119250] | 71.914834 [66.927000–126.495792] | 0.719194 | 0.652729–0.751390 | Pass |
| `cpp-trace-jit` | Throughput (responses/s) | 18643.966484 [18384.834925–18821.704814] | 16424.943283 [16128.053699–16539.753160] | 1.136292 | 1.131574–1.141552 | Pass |
| `cpp-trace-jit` | p95 latency (ms) | 1.712438 [1.705208–1.720958] | 1.706000 [1.698542–1.724000] | 1.004082 | 1.000731–1.006762 | Pass |
| `cpp-trace-jit` | Load CPU/response (ms) | 0.069333 [0.068500–0.069917] | 0.062542 [0.062167–0.063417] | 1.106906 | 1.098667–1.113864 | Pass |
| `cpp-trace-jit` | End RSS (MiB) | 43.218750 [43.078125–43.765625] | 109.125000 [109.015625–109.484375] | 0.395739 | 0.395048–0.397938 | Pass |
| `cpp-whole-program-aot` | First valid response (ms) | 101.849771 [100.437250–207.219709] | 61.284229 [59.578792–67.389666] | 1.665872 | 1.605150–1.723283 | Pass |
| `cpp-whole-program-aot` | All paths ready (ms) | 106.809666 [105.431875–214.178292] | 69.402791 [67.353375–75.763625] | 1.541435 | 1.490843–1.602014 | Pass |
| `cpp-whole-program-aot` | Throughput (responses/s) | 18998.475207 [18665.487267–19071.053867] | 16428.149159 [16303.808334–16554.885550] | 1.153762 | 1.148435–1.161481 | Pass |
| `cpp-whole-program-aot` | p95 latency (ms) | 1.686041 [1.681000–1.697125] | 1.709334 [1.697625–1.721166] | 0.988399 | 0.982419–0.990938 | Pass |
| `cpp-whole-program-aot` | Load CPU/response (ms) | 0.068167 [0.067917–0.068833] | 0.062542 [0.062167–0.063000] | 1.091333 | 1.083777–1.094474 | Pass |
| `cpp-whole-program-aot` | End RSS (MiB) | 95.156250 [94.109375–95.890625] | 109.132812 [108.718750–120.531250] | 0.868351 | 0.829369–0.876011 | Pass |

### category-edit

| Policy | Metric | VJ median [min–max] | Node median [min–max] | Paired ratio | 95% interval | Central/interval gate |
|---|---|---:|---:|---:|---:|---|
| `cpp-native-baseline` | First valid response (ms) | 44.796187 [42.684125–49.526708] | 61.478521 [59.878500–66.938167] | 0.732959 | 0.711511–0.746496 | Pass |
| `cpp-native-baseline` | All paths ready (ms) | 101.140417 [99.161708–109.344750] | 136.200063 [133.466625–141.964459] | 0.742587 | 0.732205–0.755980 | Pass |
| `cpp-native-baseline` | Throughput (responses/s) | 3985.644867 [3888.685093–4011.491117] | 3241.160618 [3170.667437–3301.087576] | 1.228274 | 1.219980–1.237691 | Pass |
| `cpp-native-baseline` | p95 latency (ms) | 4.618375 [4.486625–4.704541] | 8.578979 [8.487667–8.819250] | 0.536223 | 0.533099–0.543856 | Pass |
| `cpp-native-baseline` | Load CPU/response (ms) | 0.320000 [0.316000–0.322000] | 0.287000 [0.282000–0.290000] | 1.113236 | 1.104718–1.121951 | Pass |
| `cpp-native-baseline` | End RSS (MiB) | 83.593750 [82.562500–84.562500] | 94.921875 [94.062500–95.140625] | 0.880658 | 0.872242–0.886393 | Pass |
| `cpp-typed-slot-interpreter` | First valid response (ms) | 44.520729 [43.415834–48.141250] | 62.820729 [59.455333–66.499708] | 0.720805 | 0.696527–0.732604 | Pass |
| `cpp-typed-slot-interpreter` | All paths ready (ms) | 99.722645 [98.142375–108.153958] | 137.131208 [133.675166–141.290333] | 0.731042 | 0.721757–0.741891 | Pass |
| `cpp-typed-slot-interpreter` | Throughput (responses/s) | 3852.169759 [3709.406459–3875.830033] | 3237.606911 [3099.559918–3270.317272] | 1.192194 | 1.179856–1.200084 | Pass |
| `cpp-typed-slot-interpreter` | p95 latency (ms) | 4.699000 [4.609416–4.962334] | 8.658729 [8.485167–9.038000] | 0.544094 | 0.534787–0.548347 | Pass |
| `cpp-typed-slot-interpreter` | Load CPU/response (ms) | 0.329000 [0.327000–0.336000] | 0.286500 [0.284000–0.300000] | 1.146853 | 1.139152–1.155320 | Pass |
| `cpp-typed-slot-interpreter` | End RSS (MiB) | 43.015625 [42.968750–43.250000] | 94.867188 [94.156250–95.125000] | 0.453796 | 0.453250–0.455093 | Pass |
| `cpp-tiered-jit` | First valid response (ms) | 44.830042 [39.791791–48.631292] | 61.200771 [59.388542–65.786083] | 0.727586 | 0.679239–0.755778 | Pass |
| `cpp-tiered-jit` | All paths ready (ms) | 101.373145 [98.080167–108.253875] | 135.890771 [132.846583–141.681042] | 0.736823 | 0.725763–0.755680 | Pass |
| `cpp-tiered-jit` | Throughput (responses/s) | 3927.663290 [3719.917320–4004.735600] | 3213.556656 [3096.884523–3250.866701] | 1.218346 | 1.199807–1.240553 | Pass |
| `cpp-tiered-jit` | p95 latency (ms) | 4.637459 [4.548667–5.007792] | 8.725375 [8.626042–8.826625] | 0.534079 | 0.525131–0.547311 | Pass |
| `cpp-tiered-jit` | Load CPU/response (ms) | 0.348500 [0.343000–0.353000] | 0.288000 [0.286000–0.293000] | 1.203829 | 1.195213–1.212181 | Pass |
| `cpp-tiered-jit` | End RSS (MiB) | 104.578125 [102.906250–105.109375] | 94.781250 [94.640625–95.093750] | 1.103002 | 1.092889–1.105216 | Pass |
| `cpp-trace-jit` | First valid response (ms) | 44.928396 [44.282959–45.952917] | 61.311334 [59.159333–66.210833] | 0.726756 | 0.685077–0.755029 | Pass |
| `cpp-trace-jit` | All paths ready (ms) | 100.917875 [99.331917–103.991375] | 135.163104 [133.831125–141.186000] | 0.742981 | 0.727822–0.751687 | Pass |
| `cpp-trace-jit` | Throughput (responses/s) | 3780.305568 [3659.247853–3859.624182] | 3197.185157 [3026.121747–3240.623156] | 1.182100 | 1.158410–1.205110 | Pass |
| `cpp-trace-jit` | p95 latency (ms) | 4.803854 [4.631542–4.972875] | 8.716125 [8.581417–9.271041] | 0.546643 | 0.535498–0.561165 | Pass |
| `cpp-trace-jit` | Load CPU/response (ms) | 0.333000 [0.332000–0.342000] | 0.289000 [0.287000–0.306000] | 1.154277 | 1.140893–1.165209 | Pass |
| `cpp-trace-jit` | End RSS (MiB) | 43.007812 [42.953125–43.296875] | 94.804688 [94.343750–95.187500] | 0.454043 | 0.451915–0.456658 | Pass |
| `cpp-whole-program-aot` | First valid response (ms) | 103.687792 [100.316041–107.763167] | 61.644833 [60.158375–67.185292] | 1.656097 | 1.616550–1.699393 | Pass |
| `cpp-whole-program-aot` | All paths ready (ms) | 159.658749 [155.442500–164.346083] | 136.382271 [134.221459–142.363458] | 1.161969 | 1.152881–1.178236 | Pass |
| `cpp-whole-program-aot` | Throughput (responses/s) | 3807.113628 [3650.485706–3895.983728] | 3223.794199 [3120.433441–3248.978613] | 1.183829 | 1.171143–1.197569 | Pass |
| `cpp-whole-program-aot` | p95 latency (ms) | 4.743542 [4.629875–4.945083] | 8.697667 [8.539666–8.730125] | 0.547041 | 0.539248–0.551554 | Pass |
| `cpp-whole-program-aot` | Load CPU/response (ms) | 0.328000 [0.323000–0.333000] | 0.287000 [0.283000–0.290000] | 1.144855 | 1.128028–1.153310 | Pass |
| `cpp-whole-program-aot` | End RSS (MiB) | 95.218750 [93.906250–95.828125] | 94.742188 [94.421875–95.156250] | 1.003711 | 0.995878–1.011072 | Pass |

## Individual failures and next root-cause work

| Policy | Workload | Metric | Round | Ratio |
|---|---|---|---:|---:|
| `cpp-whole-program-aot` | public-read | readyMs | 1 | 3.074948 |
| `cpp-whole-program-aot` | public-read | allPathsReadyMs | 1 | 2.826928 |

Both failures come from AOT public-read round one: first valid response is 207.220 ms versus Node 67.390 ms, and all-path readiness is 214.178 ms versus 75.764 ms. The last failed connection probe is at 199.555 ms; the successful response takes 1.202 ms and the largest gap between probe completions is 7.634 ms. A 100 ms harness polling gap does not explain the spike. Scored acquisition has no runtime startup tracing, so process-loader delay and in-process frontend/native admission are not separated for this round. The cause remains unknown; the result is not excluded or replaced.

Current medians and intervals satisfy the initial fixed-workload thresholds, including AOT cold source startup. All-round startup stability remains unqualified. Complete application/language differential parity, independent unwind checks, other platform execution, source-free hot artifacts and peak/startup resource measurements remain incomplete. No full-language goal completion is claimed.

The preceding LLVM-None cohort had AOT startup ratios around 4.65–4.98x Node. The present comparison establishes current Node-relative behavior, not randomized predecessor/current causality. Instrumented stage timings are diagnostic evidence only and cannot replace these scored results.

[Archived source/product identities, commands, raw results and verification](../plan/evidence/cpp-direct-mc-final-2026-10-03/README.md) (unavailable).

## Post-acquisition diagnostic checkpoint

Three subsequent instrumented runs through the same retained product validate
3,000 response bodies/headers and normal exits. First valid response is
102.167–111.461 ms; the 207.220 ms scored spike is not reproduced. Its cause remains
unknown and its two failed individual gates remain in the formal results.

Native emission/encoding has a 37.591 ms median within 47.289 ms emission/loading;
finalization is 3.687 ms and loading/lookup 4.973 ms. Full static analysis has a
17.997 ms median and checked-program lowering 5.338 ms. These diagnostic timings
include observation overhead, have overlapping parent/child scopes and are not
Node-relative acceptance data. The catalog still has 455 functions, 542,885 native
instructions and a 2,243,312-byte object.

Next investigation: distinguish sporadic pre-listener delay from steady native
emission cost. The emitter currently materializes constant slot offsets in scratch
registers and loads activation-array bases for each access. Mature instruction
selection folds encodable constant offsets into target load/store operands; an
owning target-selection change could reduce generated code and emission work
without changing canonical roots, callback boundaries or language semantics.
No speedup is assigned from counts alone, and this change is not yet implemented.
