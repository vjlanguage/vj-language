# C++ Spawn Root-Source: Five-Policy Results

Date: 2026-10-03. Status: this frozen generation passes public-read and persisted category-edit initial performance gates; full application AOT and the broader goal remain incomplete.

## Generation and acceptance

The implementation removes eager parent-root array reconstruction from both async spawn callbacks, replacing it with a synchronous borrowed root source. Exactly three C++ header/runtime/test files differ from the frozen sparse-observer predecessor. Rust/Cargo and workloads are unchanged. Full assertion-active Debug components pass 58/58, frontend qualification passes, five ReleaseFast products build, fifteen route checks and 155 ordinary-source gates pass. Callback ABI is intentionally breaking and consumers must recompile; no flat-array adapter is retained.

Every policy is built through `scripts/maintenance/vj_build.sh -Dcpp-solution=<policy> -Doptimize=ReleaseFast`. Exact commands, fifteen binary identities, 109 installed-resource identities and 7,389 source identities are archived. Node is v24.14.1 on the recorded macOS ARM64 environment. Source artifacts and diagnostic observers are disabled; OS caches are not purged. The ordinary source product command executes full checking before effects. Valid-artifact hot startup is not qualified.

The terminal serial pipeline completed 13 million validated VJ/Node responses and 200 normal child exits: five policies, ten alternating pairs per workload. Independent verification checks all 600 individual gates and sixty central/interval gates, recomputes all sixty bootstrap intervals and revalidates frozen source/product/resource identities. Read is concurrency 16, 120,000 responses per child, nineteen unchanged paths and populated-response-contract-v2. Mutation is concurrency 16, 10,000 responses per child, authenticated-category-edit-v1, with exact final per-client database state before and after graceful shutdown and public HTTP reads.

## Retained causal control

Twenty alternating native predecessor/candidate pairs qualified an additional 4.8 million responses and forty normal exits. Paired candidate/predecessor ratios are CPU 0.977358 [0.970400, 0.983020], throughput 1.027735 [1.021939, 1.035189] and p95 0.977651 [0.973743, 0.980729]. Startup and end-RSS intervals include one. This supports a modest native runtime improvement, with no demonstrated startup gain. It does not establish the change magnitude for the other policies. Including this control, the stage qualifies 17.8 million responses and 240 child exits.

## Paired VJ/Node ratios

Ratios are medians of paired ratios, not quotients of the separately reported absolute medians. Throughput is better when higher; elapsed time, CPU and RSS are better when lower. Node comparisons do not provide a randomized direct causal ranking among C++ policies.

### Public read

| Policy | First valid | All paths | Throughput | CPU/response | p95 | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 0.695806 | 0.690437 | 1.269488 | 1.021032 | 0.885664 | 0.741310 |
| cpp-typed-slot-interpreter | 0.736741 | 0.720888 | 1.144653 | 1.099191 | 0.992484 | 0.397833 |
| cpp-tiered-jit | 0.645482 | 0.647148 | 1.264394 | 1.070018 | 0.892042 | 0.842932 |
| cpp-trace-jit | 0.684136 | 0.679511 | 1.118061 | 1.121819 | 1.015504 | 0.399842 |
| cpp-whole-program-aot | 0.668758 | 0.672255 | 1.292987 | 1.008651 | 0.876302 | 0.741445 |

#### cpp-native-baseline

| Metric (unit) | VJ median | Node median | Paired ratio | Ratio 95% interval | VJ min–max | Node min–max |
|---|---:|---:|---:|---:|---:|---:|
| First valid response (ms) | 45.336541 | 66.820396 | 0.695806 | 0.589679–0.738755 | 43.609333–72.792500 | 60.117209–116.231209 |
| All sampled paths ready (ms) | 50.853750 | 74.753521 | 0.690437 | 0.590893–0.732952 | 49.978583–78.621458 | 68.196459–124.988167 |
| Throughput (responses/s) | 20782.249223 | 16060.651168 | 1.269488 | 1.251798–1.306017 | 18343.332497–21613.459456 | 15393.132014–16764.457686 |
| p95 (ms) | 1.516459 | 1.726959 | 0.885664 | 0.872742–0.895985 | 1.496083–1.597542 | 1.675667–1.783000 |
| CPU/valid response (ms) | 0.064500 | 0.063667 | 1.021032 | 1.005882–1.038718 | 0.062250–0.068250 | 0.061417–0.065667 |
| End RSS (MiB) | 80.695312 | 109.289062 | 0.741310 | 0.734467–0.749641 | 79.906250–81.640625 | 104.281250–120.046875 |

#### cpp-typed-slot-interpreter

| Metric (unit) | VJ median | Node median | Paired ratio | Ratio 95% interval | VJ min–max | Node min–max |
|---|---:|---:|---:|---:|---:|---:|
| First valid response (ms) | 44.883667 | 60.958750 | 0.736741 | 0.706899–0.751233 | 43.569500–45.846375 | 58.246792–66.889000 |
| All sampled paths ready (ms) | 50.164145 | 69.193792 | 0.720888 | 0.707512–0.730088 | 48.706541–52.459875 | 66.220542–74.704167 |
| Throughput (responses/s) | 19052.495472 | 16625.474366 | 1.144653 | 1.139706–1.149116 | 17879.706896–19110.936538 | 16450.279237–16703.242904 |
| p95 (ms) | 1.679584 | 1.692021 | 0.992484 | 0.989883–0.994993 | 1.673500–1.699250 | 1.687708–1.703208 |
| CPU/valid response (ms) | 0.067917 | 0.061917 | 1.099191 | 1.093960–1.104839 | 0.067750–0.070583 | 0.061667–0.062500 |
| End RSS (MiB) | 43.539062 | 109.320312 | 0.397833 | 0.379216–0.399598 | 43.156250–43.625000 | 108.906250–120.421875 |

#### cpp-tiered-jit

| Metric (unit) | VJ median | Node median | Paired ratio | Ratio 95% interval | VJ min–max | Node min–max |
|---|---:|---:|---:|---:|---:|---:|
| First valid response (ms) | 41.849312 | 66.591562 | 0.645482 | 0.626572–0.677502 | 41.148375–48.584292 | 60.735459–68.100917 |
| All sampled paths ready (ms) | 46.847437 | 74.237896 | 0.647148 | 0.625947–0.680531 | 45.837542–55.618417 | 69.011125–76.095083 |
| Throughput (responses/s) | 20396.545202 | 16156.034178 | 1.264394 | 1.248642–1.282898 | 19606.627600–21009.456530 | 15391.330839–16691.321624 |
| p95 (ms) | 1.539959 | 1.723021 | 0.892042 | 0.881066–0.897448 | 1.512666–1.558916 | 1.688750–1.790291 |
| CPU/valid response (ms) | 0.067875 | 0.063375 | 1.070018 | 1.055772–1.082677 | 0.066167–0.069167 | 0.061667–0.065833 |
| End RSS (MiB) | 92.187500 | 109.382812 | 0.842932 | 0.839093–0.853156 | 91.437500–93.468750 | 104.718750–115.968750 |

#### cpp-trace-jit

| Metric (unit) | VJ median | Node median | Paired ratio | Ratio 95% interval | VJ min–max | Node min–max |
|---|---:|---:|---:|---:|---:|---:|
| First valid response (ms) | 43.667584 | 62.296687 | 0.684136 | 0.641239–0.713534 | 41.321417–48.303709 | 60.310750–95.774708 |
| All sampled paths ready (ms) | 48.669042 | 70.632250 | 0.679511 | 0.642802–0.718189 | 46.338875–54.453458 | 68.554500–103.305750 |
| Throughput (responses/s) | 18377.851510 | 16168.310738 | 1.118061 | 1.100814–1.136418 | 17089.790696–18501.732408 | 15828.423755–16521.028259 |
| p95 (ms) | 1.736625 | 1.725437 | 1.015504 | 1.006508–1.023984 | 1.727208–1.816708 | 1.701458–1.748417 |
| CPU/valid response (ms) | 0.070083 | 0.063417 | 1.121819 | 1.105620–1.125490 | 0.069667–0.071750 | 0.062167–0.064667 |
| End RSS (MiB) | 43.617188 | 109.265625 | 0.399842 | 0.398059–0.400488 | 43.484375–43.953125 | 108.812500–120.203125 |

#### cpp-whole-program-aot

| Metric (unit) | VJ median | Node median | Paired ratio | Ratio 95% interval | VJ min–max | Node min–max |
|---|---:|---:|---:|---:|---:|---:|
| First valid response (ms) | 41.793146 | 63.361750 | 0.668758 | 0.624317–0.690391 | 40.616333–46.857834 | 59.619083–74.507417 |
| All sampled paths ready (ms) | 47.446416 | 71.538313 | 0.672255 | 0.644235–0.694410 | 46.542166–53.930292 | 67.382458–83.712167 |
| Throughput (responses/s) | 21166.630843 | 16389.036795 | 1.292987 | 1.288498–1.301627 | 20713.030542–21283.622514 | 15427.488722–16440.649036 |
| p95 (ms) | 1.500500 | 1.711187 | 0.876302 | 0.873096–0.879701 | 1.491500–1.508791 | 1.705625–1.781625 |
| CPU/valid response (ms) | 0.063333 | 0.062750 | 1.008651 | 1.003984–1.014628 | 0.063000–0.064000 | 0.062417–0.064500 |
| End RSS (MiB) | 81.195312 | 109.500000 | 0.741445 | 0.705165–0.745404 | 80.453125–82.734375 | 109.000000–120.296875 |

### Persisted category edit

| Policy | First valid | All paths | Throughput | CPU/response | p95 | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 0.671277 | 0.717549 | 1.234296 | 1.099828 | 0.528526 | 0.882534 |
| cpp-typed-slot-interpreter | 0.706023 | 0.743313 | 1.176817 | 1.156892 | 0.549063 | 0.454972 |
| cpp-tiered-jit | 0.719547 | 0.741108 | 1.228663 | 1.198248 | 0.548792 | 1.097049 |
| cpp-trace-jit | 0.671100 | 0.720026 | 1.206547 | 1.163026 | 0.554322 | 0.455853 |
| cpp-whole-program-aot | 0.634724 | 0.717317 | 1.238955 | 1.075128 | 0.531086 | 0.888693 |

#### cpp-native-baseline

| Metric (unit) | VJ median | Node median | Paired ratio | Ratio 95% interval | VJ min–max | Node min–max |
|---|---:|---:|---:|---:|---:|---:|
| First valid response (ms) | 41.275646 | 61.049480 | 0.671277 | 0.659282–0.684831 | 40.018000–45.540625 | 59.990416–67.066583 |
| All sampled paths ready (ms) | 98.318084 | 136.736084 | 0.717549 | 0.712343–0.733480 | 97.048250–106.117625 | 135.104833–143.719500 |
| Throughput (responses/s) | 3977.857376 | 3216.182646 | 1.234296 | 1.210147–1.243597 | 3658.799227–4028.049727 | 3156.804517–3284.893653 |
| p95 (ms) | 4.570604 | 8.634562 | 0.528526 | 0.521886–0.541396 | 4.462125–5.126417 | 8.534000–8.762125 |
| CPU/valid response (ms) | 0.316500 | 0.288000 | 1.099828 | 1.088235–1.118467 | 0.313000–0.335000 | 0.283000–0.294000 |
| End RSS (MiB) | 83.757812 | 94.773438 | 0.882534 | 0.876739–0.886882 | 82.703125–84.281250 | 94.500000–95.234375 |

#### cpp-typed-slot-interpreter

| Metric (unit) | VJ median | Node median | Paired ratio | Ratio 95% interval | VJ min–max | Node min–max |
|---|---:|---:|---:|---:|---:|---:|
| First valid response (ms) | 44.603063 | 61.316104 | 0.706023 | 0.677329–0.747409 | 41.458959–45.787375 | 59.552875–66.953417 |
| All sampled paths ready (ms) | 100.983249 | 136.216125 | 0.743313 | 0.718219–0.750666 | 97.632417–104.941583 | 133.679416–142.245167 |
| Throughput (responses/s) | 3768.886669 | 3196.517335 | 1.176817 | 1.155288–1.195823 | 3353.532967–3845.670487 | 3131.591020–3261.906195 |
| p95 (ms) | 4.804146 | 8.710000 | 0.549063 | 0.540550–0.580020 | 4.664125–5.433291 | 8.596708–8.879500 |
| CPU/valid response (ms) | 0.335000 | 0.289500 | 1.156892 | 1.148538–1.185070 | 0.330000–0.347000 | 0.284000–0.291000 |
| End RSS (MiB) | 43.164062 | 94.859375 | 0.454972 | 0.453215–0.456615 | 42.953125–43.328125 | 94.468750–95.046875 |

#### cpp-tiered-jit

| Metric (unit) | VJ median | Node median | Paired ratio | Ratio 95% interval | VJ min–max | Node min–max |
|---|---:|---:|---:|---:|---:|---:|
| First valid response (ms) | 44.919854 | 63.216167 | 0.719547 | 0.669924–0.760887 | 43.594917–49.854167 | 59.462000–76.292459 |
| All sampled paths ready (ms) | 103.466645 | 139.379146 | 0.741108 | 0.715375–0.757780 | 100.873875–113.658083 | 134.290875–162.179084 |
| Throughput (responses/s) | 3921.275861 | 3219.061420 | 1.228663 | 1.194857–1.237444 | 3506.187501–4007.215326 | 2888.804464–3270.963287 |
| p95 (ms) | 4.700979 | 8.637896 | 0.548792 | 0.527092–0.577782 | 4.524084–5.880292 | 8.515958–9.375875 |
| CPU/valid response (ms) | 0.347000 | 0.288500 | 1.198248 | 1.180952–1.218883 | 0.340000–0.372000 | 0.282000–0.315000 |
| End RSS (MiB) | 104.140625 | 94.968750 | 1.097049 | 1.085215–1.100723 | 102.625000–104.843750 | 94.671875–95.234375 |

#### cpp-trace-jit

| Metric (unit) | VJ median | Node median | Paired ratio | Ratio 95% interval | VJ min–max | Node min–max |
|---|---:|---:|---:|---:|---:|---:|
| First valid response (ms) | 41.697604 | 61.909521 | 0.671100 | 0.626901–0.716949 | 40.368125–54.385541 | 60.570375–74.012875 |
| All sampled paths ready (ms) | 99.385291 | 138.219791 | 0.720026 | 0.698107–0.774860 | 97.782042–118.146125 | 136.759750–156.546292 |
| Throughput (responses/s) | 3797.629576 | 3160.195111 | 1.206547 | 1.180146–1.218488 | 3521.536832–3890.001645 | 2921.552268–3228.271349 |
| p95 (ms) | 4.813771 | 8.759188 | 0.554322 | 0.529300–0.600339 | 4.491583–5.564375 | 8.581875–8.842334 |
| CPU/valid response (ms) | 0.336500 | 0.290500 | 1.163026 | 1.134948–1.182432 | 0.328000–0.350000 | 0.285000–0.299000 |
| End RSS (MiB) | 43.226562 | 94.953125 | 0.455853 | 0.453737–0.456513 | 43.046875–43.437500 | 94.484375–95.343750 |

#### cpp-whole-program-aot

| Metric (unit) | VJ median | Node median | Paired ratio | Ratio 95% interval | VJ min–max | Node min–max |
|---|---:|---:|---:|---:|---:|---:|
| First valid response (ms) | 41.919771 | 66.842792 | 0.634724 | 0.623007–0.697277 | 41.321917–51.955333 | 61.060250–69.683500 |
| All sampled paths ready (ms) | 101.939209 | 143.255854 | 0.717317 | 0.705673–0.750198 | 99.704959–115.976958 | 137.786458–146.589375 |
| Throughput (responses/s) | 3846.822336 | 3085.979671 | 1.238955 | 1.184734–1.254434 | 3172.131723–3892.881589 | 2871.997340–3176.635213 |
| p95 (ms) | 4.748416 | 8.991438 | 0.531086 | 0.521058–0.553286 | 4.553083–11.868083 | 8.819541–9.796375 |
| CPU/valid response (ms) | 0.322000 | 0.299500 | 1.075128 | 1.064677–1.089109 | 0.309000–0.337000 | 0.290000–0.314000 |
| End RSS (MiB) | 84.242188 | 94.898438 | 0.888693 | 0.870327–0.896942 | 81.937500–85.437500 | 94.328125–95.265625 |

## Interpretation and implementation coverage

All selected products pass the initial 2x gates on both fixed workloads. Public-read CPU medians remain 1.009–1.122x Node; mutation CPU remains 1.075–1.198x Node. Trace read p95 remains 1.016x Node and tiered mutation end RSS remains 1.097x Node. No favorable metric offsets these remaining differences.

The five flags select distinct code paths, but their names do not establish whole-application compilation coverage. Native/tiered/AOT policies share hot async continuation compilation after 64 entries. Trace recording uses hot loop backedges with threshold 32 and its compiler rejects async CFG, so asynchronous work remains on the common checked execution owner. AOT eligible synchronous partitions are compiled as runtime-submitted objects; it still uses runtime async compilation and instruction/terminator cursor boundaries. Full application AOT remains incomplete. A defined invocation/action contract, complete native operation coverage and compatible object generation/loading are required before calling that scheme complete.

The compiled-entry/action proposal is recorded in [checked function ownership](vj-cpp-checked-function-materialization-2026-10-03.md#compiled-entry-and-scheduler-action-contract-proposal). It must release canonical activation borrows before stack mutation, preserve roots, completion identity, failure and suspension lifecycle, and replace generic instruction fallback with native emission or named runtime services. Its speedup remains unknown; eager AOT may worsen cold startup.

## Measurement limits and next work

Bootstrap intervals use 10,000 paired-median draws, seed 20261002, percentile indices 249 and 9749. Independent final verification reproduces them exactly. All outliers remain. First valid response and all sampled paths ready are externally observed polling endpoints, not isolated frontend or listener timers. CPU/response uses the child process CPU delta across snapshots bracketing the timed load, not exclusive handler CPU; startup, readiness and shutdown CPU are excluded; end RSS is not peak memory. A fixed dataset, concurrency sixteen and ten pairs do not establish maximum capacity, multi-hour stability, other platforms or broader application/language parity.

This closes the root-source generation measurement stage, not the overall goal. Continue C++; the condition that all C++ policies are ineffective is false, so no Rust fallback is activated. Full AOT, compatible hot artifacts, default-product and broader semantic coverage remain open. Investigate current source preparation and executable ownership using fresh attribution; historical 44 ms semantic / 75 ms generic-IR measurements do not describe this checked-CFG product. The root-source change has no proven startup effect.

## Reproduction and evidence

[Qualification, exact snapshots, commands, full raw streams and hashes](../plan/evidence/cpp-spawn-root-source-owner-2026-10-03/README.md) (unavailable). `final-verification.json` records independent paired/interval checks. `measurement-pipeline.json` and `performance-pipeline.json` record terminal zero exits. Retained binaries and resources remain local in `zig-out/performance/cpp-spawn-root-source-owner-2026-10-03/`; scripts refuse overwritten results and changed frozen inputs. Reacquisition requires a fresh stage with matching newly pinned identities. [Root-source ownership and safepoint audit](vj-cpp-spawn-root-source-owner-2026-10-03.md).
