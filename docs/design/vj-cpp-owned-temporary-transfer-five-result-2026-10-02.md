# C++ Owned Temporary Transfer: Five-Strategy Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: scoped implementation retained with controlled benefit.
Full goal and full-language acceptance remain incomplete.

## Replacement and correctness

The direct checked producer now records fresh-owned SSA capabilities for record
and array construction and ordinary owned reads. Immediate initialization,
foreach snapshot, and return consume those values instead of copying again.
Assignments keep independent copies because their original input remains the
assignment-expression result. Loads, borrowed receivers, calls, PHIs and resumed
values remain conservative. Only one production header changed; there is no
runtime selector, application special case, new cache, or Rust modification.

See the [ownership decision](vj-cpp-owned-temporary-transfer-2026-10-02.md).
The mechanism uses explicit ownership-transfer reasoning from
[Swift Ownership SSA](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md),
without claiming a complete ownership verifier or a different VJ value model.

Five guarded ReleaseFast products build. Ten ordinary product fixture executions
pass local/array/read-copy isolation, assignment results, aggregate returns,
literal and mutated-source foreach snapshots, global initialization, async
resumption, and repeated Task awaits after modifying a local resumed copy.
The exact small fixture observes one record construction, one scalar read and
no explicit record copy on all five strategies. This demonstrates compiler
selection on the ordinary source path, not just helper behavior.

Scoped C++ review found no blocker. Sanitized execution-library compilation
succeeds, but the old `vj_cpp_checked_scalar_lowering_test` fails to compile:
six unchanged calls still pass `IRModule*` to the source product API that now
requires `SemanticAnalyzer*`. The failure is retained in full and is not claimed
fixed. No successful sanitizer execution or full-suite acceptance is inferred
from library compilation. Migrate this test to its current owning contract
before further claims of broad compiler validation; do not restore an IR bridge.

## Controlled comparison

Ten alternating typed-slot old/new groups, each with Node controls, qualify
400,000 responses. Baseline is the immediately preceding access-chain-borrowing
product. Both use the same application and data, ordinary source compilation,
19 public-read routes, concurrency 16 and 10,000 requests per child. Diagnostic
counters are disabled. All children exit normally; frozen inputs and retained
binary identities verify. Raw outliers are retained.

| Metric | Baseline median | Candidate median | Candidate/baseline | 95% interval |
| --- | ---: | ---: | ---: | ---: |
| Ready ms | 48.6645 | 48.3753 | 0.986969 | 0.977096-1.002278 |
| All paths ready ms | 56.2896 | 55.9252 | 0.985821 | 0.977635-1.001783 |
| Valid responses/s | 10646.0452 | 10889.0479 | 1.025075 | 1.018348-1.027480 |
| CPU ms/valid response | 0.1220 | 0.1200 | 0.983607 | 0.979508-0.987671 |
| p95 ms | 2.9648 | 2.9161 | 0.984086 | 0.977749-0.986395 |
| End RSS bytes | 53673984 | 53026816 | 0.987189 | 0.985360-0.989159 |

Supported changes are throughput +2.51%, CPU/response -1.64%, p95 -1.59%, and
end RSS -1.28%. Startup remains inconclusive. End RSS is neither peak memory
nor a retained-heap measurement. Ratios are paired medians, not ratios of
absolute medians. CPU uses the harness's child-process accounting divided by
valid requests, not instruction-level attribution. No compounded improvement
over multiple stages is inferred without a combined retained control.

## Five-strategy Node comparison

Each strategy completes ten equivalent Node pairs; all one million measured
responses pass status, body and header qualification and normal shutdown.
All thirty sampled median/interval gates pass. This applies to the disclosed
public-read workload, not full application parity or full-goal completion.
The four strategies without a retained old/new control have no causal speedup
claim from this independent Node sweep.

Environment: local Apple M4 macOS ARM64, ReleaseFast products, Node v24.14.1,
populated-response-contract-v2, concurrency 16 and keep-alive. The ordinary
`vj run vjblog/api.vj` path is source-compiled with empty run-cache directories
and source cache disabled; parsing is observed. Schema provisioning is excluded
as disclosed by the harness. Ready means spawn to the first valid health
response; all-path readiness includes subsequent validated probes. Warm valid
artifacts, writes/media, peak/long/platform behavior and complete lifecycle/native
continuation coverage remain open.

## Allocation verification

Six separate instrumented source runs qualify 152,000 responses. Typed-slot and
AOT have identical incremental host counts, with identical short-run repeats.
Host calls fall from 852 to 786.3158 per request; synchronous host-attributed
ValueStore allocations fall from 395.6842 to 330, about 16.60%.
Record copies fall from 105.4211 to 46.0526 and array copies from 45.6842 to
39.3684. Construction, reads and borrowed reads remain unchanged.

These are allocation events within synchronous host calls, not bytes, total
allocation, CPU time, or asynchronous completion work. Their reduction does not
predict an equal CPU reduction. Remaining parameter/storage copies and generic
host transitions need further ownership/effect attribution.

## Evidence and reproduction

[Five-strategy summary](../plan/evidence/cpp-owned-temporary-transfer-2026-10-02/summary.json),
[controlled results](../plan/evidence/cpp-owned-temporary-transfer-2026-10-02/controlled-summary.json),
[ordinary ownership fixtures](../plan/evidence/cpp-owned-temporary-transfer-2026-10-02/owned-acceptance.json),
[legacy test failure](../plan/evidence/cpp-owned-temporary-transfer-2026-10-02/legacy-lowering-build.json),
[allocation deltas](../plan/evidence/cpp-owned-temporary-transfer-2026-10-02/cpp-whole-program-aot-host-delta.json),
and [checksums](../plan/evidence/cpp-owned-temporary-transfer-2026-10-02/SHA256-MANIFEST.json).

Retained stage: `zig-out/performance/cpp-owned-temporary-transfer-2026-10-02`.
Use its `build_five.py`, `qualify_owned.py`, `controlled_typed.py`,
`compare_five.py`, and `summarize_five.py` sequentially from a frozen checkout.
Diagnostic reproduction uses `run_census.py` and `summarize_hosts.py`. Controls
require retained baseline products in the access-chain-borrowing stage.
Helpers reject changed source or binary hashes. Before/candidate snapshots,
full raw samples, workload metadata and logs are retained.

## Absolute metrics and observed variation

Values are medians with observed minimum–maximum across ten rounds. Ratio intervals are bootstrap intervals of paired medians; they do not establish platform-wide stability.

### cpp-native-baseline

| Metric | VJ median [min–max] | Node median [min–max] | VJ/Node | Ratio 95% interval |
| --- | ---: | ---: | ---: | ---: |
| Ready ms | 57.6758 [56.8740–66.8222] | 60.9904 [59.5695–94.7138] | 0.949211 | 0.917761–0.976000 |
| All paths ready ms | 62.9105 [61.6146–74.3725] | 68.1051 [66.6230–102.1543] | 0.922228 | 0.898711–0.940310 |
| Valid responses/s | 12229.3731 [11841.9882–12378.9149] | 15136.0621 [14686.0157–15249.7761] | 0.808115 | 0.791896–0.813288 |
| p95 ms | 2.6110 [2.5697–2.6710] | 1.8039 [1.7832–1.8669] | 1.444775 | 1.427941–1.480212 |
| CPU ms/valid response | 0.1285 [0.1270–0.1330] | 0.0750 [0.0740–0.0780] | 1.702018 | 1.688772–1.750000 |
| End RSS bytes | 89653248.0000 [89358336.0000–89899008.0000] | 94961664.0000 [92504064.0000–97599488.0000] | 0.944127 | 0.921314–0.967651 |

### cpp-typed-slot-interpreter

| Metric | VJ median [min–max] | Node median [min–max] | VJ/Node | Ratio 95% interval |
| --- | ---: | ---: | ---: | ---: |
| Ready ms | 50.7668 [45.1193–51.8296] | 59.7572 [57.3832–61.8121] | 0.844607 | 0.800051–0.879228 |
| All paths ready ms | 55.7621 [49.7804–56.6929] | 66.5950 [64.2907–68.6145] | 0.830244 | 0.791020–0.853659 |
| Valid responses/s | 11115.5687 [10984.0656–11206.5536] | 15197.4349 [15143.6661–15307.9764] | 0.730756 | 0.727709–0.733789 |
| p95 ms | 2.8674 [2.8447–2.8884] | 1.7998 [1.7860–1.8098] | 1.592661 | 1.586738–1.601598 |
| CPU ms/valid response | 0.1180 [0.1170–0.1190] | 0.0750 [0.0740–0.0760] | 1.573333 | 1.560000–1.586667 |
| End RSS bytes | 53108736.0000 [52723712.0000–53149696.0000] | 95109120.0000 [92848128.0000–97992704.0000] | 0.556725 | 0.543168–0.569708 |

### cpp-tiered-jit

| Metric | VJ median [min–max] | Node median [min–max] | VJ/Node | Ratio 95% interval |
| --- | ---: | ---: | ---: | ---: |
| Ready ms | 57.2180 [56.1264–61.9943] | 60.0065 [58.6968–63.4658] | 0.970007 | 0.943807–1.008782 |
| All paths ready ms | 62.0168 [60.9701–68.1623] | 67.0814 [65.7068–70.5450] | 0.940953 | 0.915574–0.976817 |
| Valid responses/s | 12430.4336 [12317.8808–12514.5749] | 15199.1853 [15103.8531–15300.3243] | 0.817959 | 0.812578–0.821532 |
| p95 ms | 2.5699 [2.5527–2.5867] | 1.7975 [1.7854–1.8280] | 1.425882 | 1.417228–1.432718 |
| CPU ms/valid response | 0.1350 [0.1340–0.1360] | 0.0750 [0.0740–0.0750] | 1.800000 | 1.793333–1.813333 |
| End RSS bytes | 101851136.0000 [101515264.0000–102744064.0000] | 93298688.0000 [92520448.0000–97976320.0000] | 1.092823 | 1.049308–1.097205 |

### cpp-trace-jit

| Metric | VJ median [min–max] | Node median [min–max] | VJ/Node | Ratio 95% interval |
| --- | ---: | ---: | ---: | ---: |
| Ready ms | 57.4498 [56.4560–61.7866] | 60.9211 [57.7089–65.2683] | 0.953552 | 0.925934–0.990794 |
| All paths ready ms | 62.2938 [61.3054–69.3454] | 67.9263 [64.8429–72.2894] | 0.930542 | 0.903064–0.956014 |
| Valid responses/s | 10893.4795 [10681.7902–10952.8285] | 15200.0914 [14912.8512–15265.0509] | 0.716176 | 0.715158–0.719012 |
| p95 ms | 2.9263 [2.9109–2.9855] | 1.7968 [1.7808–1.8316] | 1.629270 | 1.619477–1.633564 |
| CPU ms/valid response | 0.1200 [0.1190–0.1220] | 0.0750 [0.0740–0.0770] | 1.600000 | 1.592208–1.604054 |
| End RSS bytes | 70221824.0000 [70090752.0000–70402048.0000] | 96051200.0000 [92717056.0000–98189312.0000] | 0.731514 | 0.717923–0.753917 |

### cpp-whole-program-aot

| Metric | VJ median [min–max] | Node median [min–max] | VJ/Node | Ratio 95% interval |
| --- | ---: | ---: | ---: | ---: |
| Ready ms | 57.6117 [57.1782–62.7750] | 59.9597 [58.6544–60.9293] | 0.977703 | 0.955113–1.013645 |
| All paths ready ms | 63.1424 [62.1680–68.8290] | 67.0536 [65.6196–68.0095] | 0.956496 | 0.935183–0.991207 |
| Valid responses/s | 12430.2665 [12189.4113–12523.3358] | 15266.4907 [15104.9748–15356.2084] | 0.815875 | 0.809293–0.818400 |
| p95 ms | 2.5696 [2.5515–2.6065] | 1.7949 [1.7837–1.8082] | 1.434966 | 1.422885–1.442178 |
| CPU ms/valid response | 0.1230 [0.1220–0.1230] | 0.0750 [0.0740–0.0760] | 1.626667 | 1.618421–1.640000 |
| End RSS bytes | 88793088.0000 [88506368.0000–89161728.0000] | 97542144.0000 [93011968.0000–98205696.0000] | 0.910251 | 0.907368–0.932639 |
