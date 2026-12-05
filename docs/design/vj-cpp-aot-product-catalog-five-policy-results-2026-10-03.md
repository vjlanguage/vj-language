# C++ Complete Object Catalog: Five-Policy Results

## Completed fixed read and mutation comparisons

All five C++ policies completed ordinary cold-source public-read and persisted
category-edit acquisition. Results belong to this frozen generation only.
Previous scores do not transfer. Rust/Cargo and workload sources are unchanged.

**Complete AOT fails startup and end-RSS gates on both workloads.** Read first-valid
median is 1,978.446 ms versus Node 61.212 ms, paired ratio 32.380930.
Read end RSS is 2.615397x Node; mutation end RSS is 3.013429x Node.
Runtime throughput passes but cannot offset these failures.

The audit verifies 13,000,000 response bodies and headers, 200 normal child exits,
540/600 individual gates and 54/60 central-plus-interval gates. All sixty failed
individual gates belong to AOT: first-valid startup, all-path readiness and end
RSS fail in every round on both workloads. The other four policies pass all
recorded individual and central/interval gates for these fixed workloads.
All sixty bootstrap intervals are recomputed from raw pairs. Complete application
differential parity, broader language coverage and overall acceptance remain open.

## Paired VJ / Node ratio medians

| Workload / policy | First valid | All paths | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| public-read / cpp-native-baseline | 0.720761 | 0.715976 | 1.251470 | 0.902395 | 1.043011 | 0.740403 |
| public-read / cpp-typed-slot-interpreter | 0.747189 | 0.725918 | 1.151323 | 0.988788 | 1.093355 | 0.397370 |
| public-read / cpp-tiered-jit | 0.750950 | 0.736492 | 1.248671 | 0.897853 | 1.078517 | 0.846406 |
| public-read / cpp-trace-jit | 0.697059 | 0.682763 | 1.133782 | 1.002334 | 1.107676 | 0.399628 |
| public-read / cpp-whole-program-aot | 32.380930 | 28.653186 | 1.177724 | 0.966885 | 1.072925 | 2.615397 |
| category-edit / cpp-native-baseline | 0.727116 | 0.741843 | 1.213473 | 0.554074 | 1.115815 | 0.876853 |
| category-edit / cpp-typed-slot-interpreter | 0.737940 | 0.747939 | 1.198324 | 0.543537 | 1.151852 | 0.453054 |
| category-edit / cpp-tiered-jit | 0.725406 | 0.750639 | 1.209839 | 0.536509 | 1.214535 | 1.099512 |
| category-edit / cpp-trace-jit | 0.732782 | 0.747636 | 1.172795 | 0.549471 | 1.166963 | 0.457949 |
| category-edit / cpp-whole-program-aot | 32.146351 | 15.008659 | 1.200989 | 0.547161 | 1.130128 | 3.013429 |

Throughput must be at least 0.5x Node. Other recorded ratios must be at most 2x
Node. Central medians and 95% paired bootstrap intervals are checked separately
from individual rounds. An advantage in another metric cannot cancel a failed gate.

## Absolute values, ranges and uncertainty

| Workload / policy | Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% interval] | Central/interval gate |
|---|---|---:|---:|---:|---|
| public-read / cpp-native-baseline | First valid response (ms) | 44.694792 [39.496208, 46.130209] | 61.590021 [59.806250, 72.879041] | 0.720761 [0.656490, 0.742674] | Pass |
| public-read / cpp-native-baseline | All sampled paths ready (ms) | 50.111396 [44.711750, 51.963584] | 69.841688 [67.570042, 81.045125] | 0.715976 [0.658926, 0.735317] | Pass |
| public-read / cpp-native-baseline | Throughput (responses/s) | 20746.056226 [20477.195587, 20867.220830] | 16593.248890 [16501.798895, 16695.029474] | 1.251470 [1.242835, 1.254565] | Pass |
| public-read / cpp-native-baseline | p95 latency (ms) | 1.531480 [1.516625, 1.548666] | 1.696625 [1.673208, 1.706959] | 0.902395 [0.901630, 0.907704] | Pass |
| public-read / cpp-native-baseline | Load-interval process CPU per valid response (ms) | 0.064750 [0.062500, 0.065583] | 0.062042 [0.061583, 0.062417] | 1.043011 [1.041051, 1.047170] | Pass |
| public-read / cpp-native-baseline | End RSS (MiB) | 80.773438 [79.828125, 81.453125] | 109.203125 [108.671875, 109.421875] | 0.740403 [0.738541, 0.742825] | Pass |
| public-read / cpp-typed-slot-interpreter | First valid response (ms) | 45.765917 [44.475542, 49.710000] | 61.360167 [58.921625, 67.615459] | 0.747189 [0.736453, 0.762760] | Pass |
| public-read / cpp-typed-slot-interpreter | All sampled paths ready (ms) | 50.506022 [49.330500, 56.547417] | 69.449042 [66.708916, 75.829250] | 0.725918 [0.722149, 0.745720] | Pass |
| public-read / cpp-typed-slot-interpreter | Throughput (responses/s) | 19095.655150 [18918.904804, 19343.367494] | 16612.270205 [16402.021288, 16675.127460] | 1.151323 [1.145384, 1.155131] | Pass |
| public-read / cpp-typed-slot-interpreter | p95 latency (ms) | 1.677125 [1.666417, 1.690792] | 1.695104 [1.690209, 1.706000] | 0.988788 [0.986444, 0.994995] | Pass |
| public-read / cpp-typed-slot-interpreter | Load-interval process CPU per valid response (ms) | 0.067917 [0.067083, 0.068583] | 0.062000 [0.061750, 0.062750] | 1.093355 [1.090726, 1.099865] | Pass |
| public-read / cpp-typed-slot-interpreter | End RSS (MiB) | 43.445312 [43.187500, 43.687500] | 109.312500 [108.906250, 111.093750] | 0.397370 [0.395594, 0.398598] | Pass |
| public-read / cpp-tiered-jit | First valid response (ms) | 46.037146 [43.551208, 65.400458] | 61.436146 [59.307875, 91.253291] | 0.750950 [0.678127, 0.811274] | Pass |
| public-read / cpp-tiered-jit | All sampled paths ready (ms) | 51.046042 [48.769000, 70.846375] | 69.458188 [67.541167, 99.513041] | 0.736492 [0.666950, 0.806792] | Pass |
| public-read / cpp-tiered-jit | Throughput (responses/s) | 20723.247153 [20325.572194, 20955.214800] | 16658.775475 [15912.183312, 17111.921234] | 1.248671 [1.236426, 1.256640] | Pass |
| public-read / cpp-tiered-jit | p95 latency (ms) | 1.520229 [1.513959, 1.542166] | 1.691187 [1.608333, 1.732958] | 0.897853 [0.895172, 0.906820] | Pass |
| public-read / cpp-tiered-jit | Load-interval process CPU per valid response (ms) | 0.066667 [0.065083, 0.067333] | 0.061792 [0.060167, 0.063583] | 1.078517 [1.065933, 1.085695] | Pass |
| public-read / cpp-tiered-jit | End RSS (MiB) | 92.445312 [90.937500, 93.343750] | 109.242188 [108.921875, 109.656250] | 0.846406 [0.838597, 0.849391] | Pass |
| public-read / cpp-trace-jit | First valid response (ms) | 45.644645 [43.219667, 47.636583] | 65.834938 [59.779917, 68.295666] | 0.697059 [0.675507, 0.740200] | Pass |
| public-read / cpp-trace-jit | All sampled paths ready (ms) | 50.411604 [49.518458, 52.292291] | 73.973813 [68.097250, 76.653541] | 0.682763 [0.669424, 0.730044] | Pass |
| public-read / cpp-trace-jit | Throughput (responses/s) | 18815.370788 [18741.889617, 18877.299238] | 16605.247262 [16449.850403, 16853.377019] | 1.133782 [1.126823, 1.137403] | Pass |
| public-read / cpp-trace-jit | p95 latency (ms) | 1.703896 [1.697041, 1.706667] | 1.695979 [1.654458, 1.713875] | 1.002334 [0.998481, 1.008718] | Pass |
| public-read / cpp-trace-jit | Load-interval process CPU per valid response (ms) | 0.068625 [0.068250, 0.068917] | 0.061958 [0.061083, 0.062417] | 1.107676 [1.103958, 1.114710] | Pass |
| public-read / cpp-trace-jit | End RSS (MiB) | 43.796875 [43.593750, 43.953125] | 109.398438 [109.171875, 120.578125] | 0.399628 [0.381858, 0.400658] | Pass |
| public-read / cpp-whole-program-aot | First valid response (ms) | 1978.446271 [1973.439542, 1990.146875] | 61.212063 [60.159250, 67.897250] | 32.380930 [29.600090, 32.761184] | Fail |
| public-read / cpp-whole-program-aot | All sampled paths ready (ms) | 1983.302167 [1977.991583, 1995.176791] | 69.348646 [68.211292, 75.807000] | 28.653186 [26.447843, 28.885655] | Fail |
| public-read / cpp-whole-program-aot | Throughput (responses/s) | 19711.670564 [19504.117959, 19838.185158] | 16709.751150 [16628.038329, 16859.859976] | 1.177724 [1.170858, 1.186049] | Pass |
| public-read / cpp-whole-program-aot | p95 latency (ms) | 1.628395 [1.621084, 1.636833] | 1.685146 [1.654167, 1.695875] | 0.966885 [0.962187, 0.970814] | Pass |
| public-read / cpp-whole-program-aot | Load-interval process CPU per valid response (ms) | 0.066000 [0.065667, 0.066250] | 0.061667 [0.061000, 0.061750] | 1.072925 [1.067751, 1.078697] | Pass |
| public-read / cpp-whole-program-aot | End RSS (MiB) | 285.726562 [285.234375, 286.609375] | 109.171875 [108.734375, 120.171875] | 2.615397 [2.498694, 2.623397] | Fail |
| category-edit / cpp-native-baseline | First valid response (ms) | 45.037042 [39.224125, 46.313708] | 61.773083 [60.120250, 65.717667] | 0.727116 [0.677395, 0.746091] | Pass |
| category-edit / cpp-native-baseline | All sampled paths ready (ms) | 102.073813 [95.830000, 103.353416] | 135.891729 [134.360583, 144.145458] | 0.741843 [0.722248, 0.757097] | Pass |
| category-edit / cpp-native-baseline | Throughput (responses/s) | 3863.696431 [3727.292808, 3926.396619] | 3176.801839 [3091.125451, 3200.946627] | 1.213473 [1.192186, 1.229625] | Pass |
| category-edit / cpp-native-baseline | p95 latency (ms) | 4.861042 [4.728375, 5.208750] | 8.765062 [8.670333, 8.968000] | 0.554074 [0.545351, 0.569008] | Pass |
| category-edit / cpp-native-baseline | Load-interval process CPU per valid response (ms) | 0.329000 [0.322000, 0.337000] | 0.294000 [0.289000, 0.302000] | 1.115815 [1.100557, 1.139058] | Pass |
| category-edit / cpp-native-baseline | End RSS (MiB) | 83.609375 [82.515625, 85.703125] | 95.148438 [94.109375, 95.921875] | 0.876853 [0.870355, 0.889409] | Pass |
| category-edit / cpp-typed-slot-interpreter | First valid response (ms) | 45.131604 [43.781334, 67.160666] | 63.691417 [59.334250, 93.185417] | 0.737940 [0.671592, 0.755572] | Pass |
| category-edit / cpp-typed-slot-interpreter | All sampled paths ready (ms) | 101.462896 [100.094834, 125.742916] | 138.042916 [133.292750, 176.039542] | 0.747939 [0.715689, 0.752153] | Pass |
| category-edit / cpp-typed-slot-interpreter | Throughput (responses/s) | 3686.560479 [3378.533798, 3916.775697] | 3213.177887 [2828.205600, 3313.966513] | 1.198324 [1.131109, 1.211856] | Pass |
| category-edit / cpp-typed-slot-interpreter | p95 latency (ms) | 4.935166 [4.617291, 7.108542] | 8.666667 [8.432583, 9.784000] | 0.543537 [0.537361, 0.579018] | Pass |
| category-edit / cpp-typed-slot-interpreter | Load-interval process CPU per valid response (ms) | 0.333500 [0.323000, 0.362000] | 0.287000 [0.281000, 0.335000] | 1.151852 [1.110653, 1.169611] | Pass |
| category-edit / cpp-typed-slot-interpreter | End RSS (MiB) | 43.007812 [42.843750, 43.218750] | 94.921875 [94.500000, 95.390625] | 0.453054 [0.452306, 0.454201] | Pass |
| category-edit / cpp-tiered-jit | First valid response (ms) | 44.632458 [39.340583, 50.281375] | 61.105750 [59.401208, 67.210792] | 0.725406 [0.665272, 0.735640] | Pass |
| category-edit / cpp-tiered-jit | All sampled paths ready (ms) | 101.851125 [95.880250, 110.793417] | 135.478334 [133.734375, 144.832292] | 0.750639 [0.716945, 0.761832] | Pass |
| category-edit / cpp-tiered-jit | Throughput (responses/s) | 3981.451659 [3194.336739, 4092.457202] | 3276.006806 [3168.672559, 3307.084544] | 1.209839 [1.186639, 1.239603] | Pass |
| category-edit / cpp-tiered-jit | p95 latency (ms) | 4.584021 [4.331416, 10.710792] | 8.523354 [8.477958, 8.678833] | 0.536509 [0.527801, 0.565953] | Pass |
| category-edit / cpp-tiered-jit | Load-interval process CPU per valid response (ms) | 0.341500 [0.334000, 0.354000] | 0.282000 [0.280000, 0.285000] | 1.214535 [1.197880, 1.229743] | Pass |
| category-edit / cpp-tiered-jit | End RSS (MiB) | 104.203125 [102.421875, 105.312500] | 94.773438 [94.453125, 95.312500] | 1.099512 [1.091169, 1.104753] | Pass |
| category-edit / cpp-trace-jit | First valid response (ms) | 44.939855 [43.382875, 50.124791] | 61.183896 [60.030250, 61.622166] | 0.732782 [0.721061, 0.752328] | Pass |
| category-edit / cpp-trace-jit | All sampled paths ready (ms) | 101.508208 [99.429042, 180.342792] | 134.933355 [133.812334, 135.775291] | 0.747636 [0.743038, 0.781645] | Pass |
| category-edit / cpp-trace-jit | Throughput (responses/s) | 3840.877966 [3663.152772, 3874.757880] | 3279.883341 [3225.372154, 3297.498819] | 1.172795 [1.151947, 1.181728] | Pass |
| category-edit / cpp-trace-jit | p95 latency (ms) | 4.690917 [4.597042, 4.918333] | 8.544166 [8.475625, 8.675250] | 0.549471 [0.539990, 0.562043] | Pass |
| category-edit / cpp-trace-jit | Load-interval process CPU per valid response (ms) | 0.329500 [0.327000, 0.336000] | 0.282000 [0.279000, 0.285000] | 1.166963 [1.155477, 1.182158] | Pass |
| category-edit / cpp-trace-jit | End RSS (MiB) | 43.429688 [43.328125, 43.640625] | 94.937500 [94.000000, 95.343750] | 0.457949 [0.456762, 0.459401] | Pass |
| category-edit / cpp-whole-program-aot | First valid response (ms) | 1979.589812 [1968.799250, 1989.471000] | 61.663438 [59.271708, 66.776042] | 32.146351 [31.906327, 32.700292] | Fail |
| category-edit / cpp-whole-program-aot | All sampled paths ready (ms) | 2034.554250 [2023.789250, 2044.522417] | 135.575375 [133.196708, 141.616875] | 15.008659 [14.925952, 15.118135] | Fail |
| category-edit / cpp-whole-program-aot | Throughput (responses/s) | 3964.504383 [3515.031563, 4041.431612] | 3320.024030 [3287.452955, 3336.184705] | 1.200989 [1.161982, 1.209793] | Pass |
| category-edit / cpp-whole-program-aot | p95 latency (ms) | 4.628625 [4.494292, 4.922209] | 8.461479 [8.369958, 8.485750] | 0.547161 [0.538209, 0.553355] | Pass |
| category-edit / cpp-whole-program-aot | Load-interval process CPU per valid response (ms) | 0.315500 [0.313000, 0.333000] | 0.279000 [0.278000, 0.281000] | 1.130128 [1.123882, 1.138251] | Pass |
| category-edit / cpp-whole-program-aot | End RSS (MiB) | 285.859375 [285.437500, 287.296875] | 94.828125 [94.593750, 95.156250] | 3.013429 [3.009545, 3.020300] | Fail |

## Build selection and reproduction

All products use the normal build selector:

```sh
scripts/maintenance/vj_build.sh -Dcpp-solution=cpp-native-baseline -Doptimize=ReleaseFast
scripts/maintenance/vj_build.sh -Dcpp-solution=cpp-typed-slot-interpreter -Doptimize=ReleaseFast
scripts/maintenance/vj_build.sh -Dcpp-solution=cpp-tiered-jit -Doptimize=ReleaseFast
scripts/maintenance/vj_build.sh -Dcpp-solution=cpp-trace-jit -Doptimize=ReleaseFast
scripts/maintenance/vj_build.sh -Dcpp-solution=cpp-whole-program-aot -Doptimize=ReleaseFast
```

Before acquisition, assertion-active Debug suites passed 60/58/60/60/60; five
ReleaseFast builds, frontend, fifteen route checks and 155 ordinary-source gates
passed. These checks do not establish complete language or platform parity.

Exact acquisition command: `python3 zig-out/performance/cpp-aot-product-catalog-final-2026-10-03/run_performance.py`.
The populated stage is retained; do not rerun it in place. Reproduction requires
a fresh stage, the retained configuration and matching source/product/resource
identities. The source manifest binds 7,389 files; retained product checks bind
fifteen binaries and 109 resources; comparator checks bind 10,895 dependency files.
Retained local binaries support replay; a source manifest is not a portable full
repository snapshot. Full commands, environments, raw reports and logs are archived.

## Evidence boundaries

- Environment: macOS ARM64, ReleaseFast products, Node v24.14.1, Express 5.2.1.
- Public reads: populated-response-contract-v2, nineteen routes, concurrency sixteen, 120,000 validated responses per child. Mutations: authenticated-category-edit-v1, persisted category edits, concurrency sixteen, 10,000 validated responses per child. Each policy/workload has ten alternating VJ/Node pairs.
- Ordinary `vj run vjblog/api.vj`, source cache disabled, no startup/tier/census instrumentation in scored processes. OS caches are not purged; these are cold source compilations, not disk-cold starts. Compatible native hot startup remains unmeasured.
- CPU is the child process CPU delta across snapshots bracketing the timed load, divided by validated responses; startup, readiness and shutdown CPU are excluded; end RSS is not peak memory. Closed-loop throughput at concurrency sixteen is not maximum capacity.
- Complete application differential parity remains unestablished in raw metadata. Only sampled response contracts, mutation persistence and normal process lifecycle are qualified.
- Comparator files are hash checked around acquisition stages. Scripts launch `node` via inherited PATH; one live harness sample matches the recorded executable, but every child executable identity is not independently proved.
- Policies have separate Node cohorts. Ratios do not establish a randomized causal ranking between policies or a causal improvement over predecessors.
- The host is not isolated. Concurrent read-only evidence audits ran during acquisition; no product builds or additional application workloads were launched.

[Archived evidence and qualification](../plan/evidence/cpp-aot-product-catalog-final-2026-10-03/README.md) (unavailable).
[Object catalog contract and cost investigation](vj-cpp-continuation-object-catalog-2026-10-03.md).

## Decision and remaining work

Continue C++: four policies satisfy the initial gates on both fixed workloads,
so the condition for a Rust fallback is not met. Do not claim complete acceptance.
AOT admits the full registered application object catalog before effects; its
remaining cost must be attributed before redesigning the compiler/artifact owner.
A reviewed C++ diagnostic change now splits preparation, IR, code emission and
loading in a later source generation. Its AOT Debug build and 60/60 tests pass; ReleaseFast and three route gates pass.
Three accepted diagnostics identify machine-object generation as 97.1031% of
admission (per-run median share), with median 1,820.065 ms. These comparative
scores do not transfer to the diagnostic generation. Native hot artifacts, broader AOT semantic
coverage, full differential parity and overall goal acceptance remain open.
