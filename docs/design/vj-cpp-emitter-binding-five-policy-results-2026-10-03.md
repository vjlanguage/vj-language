# C++ Emitter Binding: Five-Policy Qualification

Status: verified for the explicit workloads below on native ARM64 macOS ReleaseFast. The language-wide goal remains active.

## Scope and reproducibility

All five products use the same 7,399 authenticated product inputs. This generation adds CMake integration and an actual ARM64/x86 metadata corruption/retry test to the preceding emitter-binding implementation. Rust/Cargo inputs are unchanged. The preceding controlled old/new emitter study remains separate: native-emission median fell from 31.383729 to 16.216896 ms with the complete catalog unchanged. These new Node cohorts do not establish another causal old/new improvement.

The ordinary source product path performs complete static checking before effects. Source artifacts/cache shortcuts, client diagnostics, startup tracing, tier tracing and experimental A/B selectors are disabled in formal acquisition. Cold source means no source artifact reuse; the OS file cache was not purged. Node 24.14.1 and Express 5.2.1 dependencies are pinned by 10,895 file identities.

Build each policy with `scripts/maintenance/vj_build.sh -Dcpp-solution=<policy> -Doptimize=ReleaseFast`. Exact build, application, dataset and load commands are retained in the [evidence directory](../plan/evidence/cpp-emitter-binding-five-policy-2026-10-03/README.md) (unavailable). Acquisition drivers retain every pair and failure. Independent verifiers reproduce bootstrap statistics (10,000 samples, seed 20260927). Pairwise ratio medians are not quotients of marginal medians.

## Qualification

- Focused Debug CTest: 62/62 passed, including real ARM64/x86 opcode/register metadata, operand-arity rejection and retry.
- Ordinary-source contracts: 155/155 passed across five policies.
- Formal reads: 12 million validated responses, 100 normal exits, 90 reproduced intervals, 300/300 individual gates.
- Formal persisted edits: 1 million validated responses, 100 normal exits, 90 reproduced intervals, 300/300 individual gates.
- Producer validation: 40 malformed fixtures rejected; two valid shape fixtures accepted. These are validator checks, not workload scores.
- Four compiler providers retain exactly the two selected exports and no monolithic LLVM dependency.

The six scored metrics all pass their paired median/interval gates and every individual gate: upper bound 2x for time/CPU/end RSS, lower bound 0.5x for throughput.

## Public reads

19 explicit populated public-read paths; concurrency 16; 120,000 requests/process; ten alternating matched VJ/Node pairs per policy.

Absolute values are medians; brackets give the observed minimum–maximum. Ratio intervals are bootstrap 95% confidence intervals. Full raw pairs, quartiles and absolute-value confidence intervals remain in the verifier JSON.

### cpp-native-baseline

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node median [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 42.801375 [39.281500–46.260416] | 62.378709 [59.517792–67.739792] | 0.667517 [0.628690–0.720118] | Pass |
| All workload paths ready (ms) | 49.408125 [44.578375–51.579875] | 70.326812 [67.299125–76.835292] | 0.685970 [0.636062–0.718039] | Pass |
| Valid responses/s | 20462.463521 [19347.553342–20599.908535] | 16424.296699 [16185.815591–16474.694902] | 1.244940 [1.233087–1.251203] | Pass |
| p95 (ms) | 1.546895 [1.539834–1.563375] | 1.708312 [1.703417–1.720416] | 0.906243 [0.903565–0.911611] | Pass |
| Load CPU/valid response (ms) | 0.065458 [0.065167–0.067500] | 0.062667 [0.062417–0.063500] | 1.046003 [1.043275–1.053121] | Pass |
| End RSS (bytes) | 72245248.000000 [71237632.000000–72957952.000000] | 114515968.000000 [114196480.000000–126091264.000000] | 0.628121 [0.610702–0.634195] | Pass |

### cpp-typed-slot-interpreter

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node median [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 44.899708 [39.526917–46.184917] | 62.274604 [59.674500–66.212417] | 0.712573 [0.684369–0.736822] | Pass |
| All workload paths ready (ms) | 49.628333 [44.251167–51.212000] | 69.987437 [67.968500–74.497500] | 0.703097 [0.680688–0.719112] | Pass |
| Valid responses/s | 18948.226629 [18678.069127–19047.791134] | 16409.083994 [16125.588320–16969.995016] | 1.155782 [1.144262–1.164263] | Pass |
| p95 (ms) | 1.687520 [1.683500–1.700792] | 1.711999 [1.608625–1.723125] | 0.986628 [0.982203–0.992705] | Pass |
| Load CPU/valid response (ms) | 0.068458 [0.068250–0.069250] | 0.062625 [0.060667–0.063667] | 1.094541 [1.087495–1.100000] | Pass |
| End RSS (bytes) | 45203456.000000 [45088768.000000–45432832.000000] | 114565120.000000 [114245632.000000–115032064.000000] | 0.394475 [0.393985–0.395359] | Pass |

### cpp-tiered-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node median [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 45.184750 [44.143708–46.622125] | 60.620625 [58.873917–66.085083] | 0.755154 [0.679750–0.772223] | Pass |
| All workload paths ready (ms) | 50.880104 [49.759167–57.176750] | 69.074479 [66.964625–74.195959] | 0.742231 [0.679224–0.774507] | Pass |
| Valid responses/s | 20524.725241 [20119.675040–20614.230635] | 16448.634578 [16361.376821–16529.247592] | 1.247728 [1.239021–1.253516] | Pass |
| p95 (ms) | 1.542979 [1.536708–1.556458] | 1.706104 [1.698000–1.711834] | 0.904443 [0.901732–0.907466] | Pass |
| Load CPU/valid response (ms) | 0.067667 [0.067333–0.068667] | 0.062417 [0.062250–0.062833] | 1.084280 [1.078457–1.088235] | Pass |
| End RSS (bytes) | 84230144.000000 [82690048.000000–85622784.000000] | 114589696.000000 [109133824.000000–126435328.000000] | 0.736321 [0.728535–0.741582] | Pass |

### cpp-trace-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node median [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 44.857374 [42.677375–47.295792] | 60.551188 [58.956833–98.525042] | 0.741646 [0.690134–0.764660] | Pass |
| All workload paths ready (ms) | 50.100770 [47.874250–55.031125] | 68.378604 [67.624792–107.195792] | 0.738945 [0.681900–0.751443] | Pass |
| Valid responses/s | 18520.439066 [18030.275652–18584.512538] | 16451.567591 [16370.474664–16583.589792] | 1.124420 [1.107201–1.128432] | Pass |
| p95 (ms) | 1.727313 [1.722042–1.745709] | 1.705999 [1.697333–1.712709] | 1.012607 [1.010439–1.014986] | Pass |
| Load CPU/valid response (ms) | 0.069833 [0.069500–0.071083] | 0.062500 [0.062000–0.062833] | 1.118825 [1.113333–1.130495] | Pass |
| End RSS (bytes) | 45285376.000000 [45154304.000000–45842432.000000] | 114507776.000000 [114229248.000000–116981760.000000] | 0.395377 [0.394581–0.395578] | Pass |

### cpp-whole-program-aot

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node median [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 76.134104 [70.543958–91.538334] | 61.144521 [59.253750–66.145333] | 1.245342 [1.161890–1.288686] | Pass |
| All workload paths ready (ms) | 81.260625 [75.455167–99.418459] | 69.453292 [67.593125–74.605916] | 1.178562 [1.097234–1.207615] | Pass |
| Valid responses/s | 19028.902556 [18683.088029–19186.345078] | 16455.423021 [16108.480863–16693.372585] | 1.155977 [1.150436–1.159017] | Pass |
| p95 (ms) | 1.687229 [1.678167–1.697000] | 1.706354 [1.690333–1.725166] | 0.990108 [0.985931–0.992373] | Pass |
| Load CPU/valid response (ms) | 0.068042 [0.067500–0.068833] | 0.062542 [0.061667–0.063333] | 1.088000 [1.085385–1.095174] | Pass |
| End RSS (bytes) | 85352448.000000 [84770816.000000–85639168.000000] | 114671616.000000 [114114560.000000–126222336.000000] | 0.743957 [0.709028–0.745658] | Pass |

## Persisted category edits

Authenticated category PATCH; concurrency 16; 10,000 requests/process; ten alternating matched pairs per policy. Unicode, quotes, newlines and backslashes, explicit/derived slugs, response headers/body, final database commit and public-read persistence are checked.

Absolute values are medians; brackets give the observed minimum–maximum. Ratio intervals are bootstrap 95% confidence intervals. Full raw pairs, quartiles and absolute-value confidence intervals remain in the verifier JSON.

### cpp-native-baseline

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node median [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 44.775042 [39.158459–89.840000] | 61.062792 [59.679458–98.315417] | 0.686911 [0.646568–0.752692] | Pass |
| All workload paths ready (ms) | 100.318271 [93.049958–150.926292] | 133.841313 [132.324542–175.580417] | 0.730926 [0.701819–0.756841] | Pass |
| Valid responses/s | 3885.570865 [3525.581221–4035.000197] | 3280.306689 [2982.759131–3367.490585] | 1.187927 [1.161474–1.210256] | Pass |
| p95 (ms) | 4.800021 [4.606625–5.137708] | 8.440812 [8.224333–9.501208] | 0.559612 [0.551538–0.572565] | Pass |
| Load CPU/valid response (ms) | 0.325000 [0.316000–0.348000] | 0.281500 [0.276000–0.315000] | 1.141067 [1.126761–1.163111] | Pass |
| End RSS (bytes) | 75276288.000000 [74416128.000000–75939840.000000] | 99360768.000000 [99237888.000000–100073472.000000] | 0.757606 [0.750294–0.762958] | Pass |

### cpp-typed-slot-interpreter

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node median [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 44.440334 [39.147541–48.553792] | 61.093249 [58.486042–64.805875] | 0.724237 [0.664113–0.737027] | Pass |
| All workload paths ready (ms) | 99.311229 [93.122750–108.860750] | 135.115313 [131.444250–138.270416] | 0.730357 [0.704216–0.757292] | Pass |
| Valid responses/s | 3858.187083 [3761.395795–3916.018376] | 3278.226496 [3186.785970–3334.306997] | 1.178138 [1.158309–1.203355] | Pass |
| p95 (ms) | 4.775604 [4.712084–4.927250] | 8.553000 [8.394375–8.846917] | 0.561033 [0.551002–0.571754] | Pass |
| Load CPU/valid response (ms) | 0.331000 [0.327000–0.336000] | 0.284500 [0.280000–0.290000] | 1.163448 [1.147368–1.174825] | Pass |
| End RSS (bytes) | 45080576.000000 [44974080.000000–45400064.000000] | 99524608.000000 [98828288.000000–99762176.000000] | 0.453439 [0.451926–0.455987] | Pass |

### cpp-tiered-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node median [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 44.578812 [39.076792–46.109458] | 60.508792 [59.684625–65.913750] | 0.736080 [0.711097–0.750986] | Pass |
| All workload paths ready (ms) | 100.678604 [95.092542–111.133333] | 134.792625 [133.657458–138.878375] | 0.742338 [0.736748–0.753836] | Pass |
| Valid responses/s | 3928.497562 [3870.175168–3992.116102] | 3285.669454 [3239.988368–3301.847013] | 1.198066 [1.194317–1.201862] | Pass |
| p95 (ms) | 4.601792 [4.492500–4.813875] | 8.487354 [8.410791–8.609666] | 0.542516 [0.537523–0.547418] | Pass |
| Load CPU/valid response (ms) | 0.344000 [0.341000–0.353000] | 0.283500 [0.280000–0.287000] | 1.219067 [1.210247–1.226290] | Pass |
| End RSS (bytes) | 96288768.000000 [94699520.000000–97959936.000000] | 99401728.000000 [99008512.000000–99631104.000000] | 0.970288 [0.963000–0.979723] | Pass |

### cpp-trace-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node median [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 44.111167 [39.739583–46.067375] | 60.587709 [58.837083–62.189375] | 0.730811 [0.697771–0.747825] | Pass |
| All workload paths ready (ms) | 99.759813 [94.948000–100.934125] | 135.196875 [133.118875–136.147333] | 0.739360 [0.724309–0.745512] | Pass |
| Valid responses/s | 3826.007778 [3736.060700–3856.386992] | 3255.713195 [3209.067112–3299.883014] | 1.167626 [1.157777–1.183450] | Pass |
| p95 (ms) | 4.748499 [4.645500–4.977084] | 8.581479 [8.417083–8.772875] | 0.552940 [0.545999–0.560646] | Pass |
| Load CPU/valid response (ms) | 0.332500 [0.331000–0.340000] | 0.285000 [0.281000–0.288000] | 1.169313 [1.164624–1.176712] | Pass |
| End RSS (bytes) | 45056000.000000 [44990464.000000–45662208.000000] | 99311616.000000 [98893824.000000–99844096.000000] | 0.453975 [0.453084–0.455733] | Pass |

### cpp-whole-program-aot

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node median [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 73.886687 [69.969666–87.252833] | 61.171708 [59.668625–66.267709] | 1.216404 [1.177343–1.267229] | Pass |
| All workload paths ready (ms) | 129.439542 [124.602333–146.149167] | 135.255063 [133.396833–140.614250] | 0.957529 [0.935545–1.003261] | Pass |
| Valid responses/s | 3862.608680 [3668.352896–3886.577114] | 3285.097404 [3136.360650–3315.773319] | 1.173355 [1.161348–1.189963] | Pass |
| p95 (ms) | 4.762291 [4.706917–4.915708] | 8.480750 [8.407292–8.711375] | 0.560131 [0.554843–0.566016] | Pass |
| Load CPU/valid response (ms) | 0.327000 [0.323000–0.331000] | 0.283000 [0.281000–0.288000] | 1.153996 [1.147887–1.163701] | Pass |
| End RSS (bytes) | 85131264.000000 [84295680.000000–85377024.000000] | 99426304.000000 [98828288.000000–99680256.000000] | 0.855909 [0.852155–0.858299] | Pass |

## Separate diagnostic catalog

Ten instrumented ordinary AOT processes each retain 455 functions, 19,469 checked instructions, 444,228 native instructions and 1,848,960 object bytes. They validate 10,000 responses in total and are excluded from comparative scores.

| Catalog interval | Median ms | Minimum ms | Maximum ms |
| --- | ---: | ---: | ---: |
| catalogTotalMs | 27.226562 | 26.346625 | 27.868916 |
| nativeEmissionMs | 16.759645 | 16.412375 | 16.877833 |
| machineObjectGenerationMs | 3.809354 | 3.577542 | 3.869459 |
| objectLoadingLookupMs | 5.583292 | 5.029625 | 6.089334 |

Parent catalog/admission scopes overlap; do not sum their timings. Remaining emission work is confirmed, but its frame, cursor, flag and dispatch categories are not yet cost-ranked. The [continuation publication investigation](vj-cpp-continuation-publication-investigation-2026-10-03.md) defines the next measurement and design gates.

## Evidence limits and remaining work

Full application differential parity is incomplete. The results cover the explicit read/edit contracts only. Warm valid artifacts, startup CPU, peak RSS, other applications, other platforms and sanitizer/profile parity remain unqualified. End RSS is not peak memory. Different policy cohorts are not a randomized head-to-head ranking. Historical failures remain in their original generations.

Toolchain identities were freshly observed after builds and before acquisition; this is not per-build authentication of every SDK/static archive. Debug used deployment target macOS 14 with external libraries built for macOS 27; passing on the actual host does not establish macOS 14 compatibility.

The qualified product archive retains 124 files, modes and hashes: `built-products.tar.gz`, 122,493,350 bytes, SHA-256 `e214d909b74b8e7ba91821d747d802bccc84d013abb67291f5aa909c8be96eab`. Initial archive creation and later qualification binding are separate retained records. Source, products and comparator/provider dependencies were authenticated around acquisition. Documentation edits occurred after acquisition and are outside the frozen product input set.
