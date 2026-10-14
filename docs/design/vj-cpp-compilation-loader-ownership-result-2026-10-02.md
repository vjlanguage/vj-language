# C++ Compilation Loader Ownership Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: loader ownership replacement implemented and scoped checks verified.
No stable startup improvement is established. The overall language goal remains
incomplete; the broader W15 midend suite is explicitly not passed. Rust files,
Cargo, and Rust FFI were not changed.

## Implementation

The analyzer constructor now accepts the compilation session loader explicitly.
Module analysis and L5 reuse that loader without creating and discarding a default
loader or repeating default standard-library discovery. A separate ownership flag
ensures only standalone analyzers release their loader. Hydration changes ownership
explicitly. All borrowed test fixtures use constructor injection.

The loader now owns copies of its resolver project root, search-path array, search
strings, and selected standard-library path. Empty arrays are cleared. Relative
standard-library paths are canonicalized once by the loader; a canonicalization
error preserves a copied input path. Read-only views borrow the owner's stable
configuration under their existing lifetime contract.

An intermediate revision copied a relative standard-library path into a field
consumers treated as canonical. Expanded midend checking exposed lost trusted
effect metadata. That revision was replaced before the final acceptance run.
Its older measurements remain historical diagnostic records.

## Correctness evidence

Debug and ReleaseFast each pass 32 strict lifecycle/lambda tests, 11 assertion-enabled
type tests, 65 semantic tests, 47 module tests, and 37 module edge tests. The new
cases verify borrowed loader/cache survival, standalone ownership, relative root
identity, and configuration survival after caller strings and arrays are mutated.
All five ReleaseFast flags build and pass 55 ordinary-command fixtures, including
rejection of uncalled invalid bodies before entry-point filesystem side effects.

The W15 midend suite still exits 1. Its own summary double-counts helper results
and cannot be treated as a reliable pass percentage. Retained older executables
also fail, but their source identity is unknown; this does not establish a clean
before/after regression baseline. In particular, a fixture mutates a bound symbol's
module path, the checked-owner resolver rejects that identity, and import collection
silently omits the rejected dependency. That boundary needs an explicit error
contract. This ownership repair does not resolve it or prove full IR correctness.

## Controlled equivalent comparison

Ten alternating before/after pairs use ordinary cold-source `vj run vjblog/api.vj`,
19 public-read paths, concurrency 16, and 10,000 valid responses per process.
Both versions complete the same response-header and body contracts. The 200,000
measured responses are separate from the final five-strategy Node comparison.

| Metric | Before median | After median | Paired after/before | Bootstrap 95% interval |
| --- | ---: | ---: | ---: | --- |
| Application ready (ms) | 80.0573 | 80.3874 | 1.0069 | 0.9782–1.0238 |
| All paths ready (ms) | 87.6903 | 87.9326 | 1.0058 | 0.9810–1.0208 |
| Throughput (requests/s) | 10072.9293 | 10128.8867 | 1.0063 | 1.0019–1.0080 |
| p95 (ms) | 3.1548 | 3.1396 | 0.9942 | 0.9930–0.9985 |
| CPU/valid response (ms) | 0.1280 | 0.1275 | 0.9922 | 0.9922–1.0000 |
| End RSS (MiB) | 84.3047 | 84.3125 | 0.9997 | 0.9990–1.0022 |

The ready/all-paths intervals include 1: no stable startup improvement is proved.
Throughput and p95 move by less than 1% in this sample; this is not an architectural
performance breakthrough. CPU and memory do not establish a stable improvement.
The largest repeated setup owner remains builtin registration. Three final
instrumented runs total 7.051–7.160 ms for 51 builtin installations; analyzer
construction sums 0.001–0.003 ms after per-module rounding. A sum of 51 three-decimal
measurements has up to approximately 0.026 ms rounding uncertainty. These diagnostic
intervals do not establish uninstrumented savings.

## Final five-strategy Node comparison

Ten equivalent cold-source VJ/Node pairs per flag validate one million measured
responses. Each gate is assessed independently. These are public-read sample gates,
not full-application, warm-artifact, graceful-lifecycle, or long-run acceptance.

### cpp-native-baseline

| Metric | VJ median | Node median | Paired VJ/Node | Bootstrap 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 94.2580 | 66.2466 | 1.4238 | 1.1639–1.5117 | Pass |
| All paths ready (ms) | 100.0281 | 73.7482 | 1.3597 | 1.1411–1.4382 | Pass |
| Throughput (requests/s) | 10080.2608 | 15355.2478 | 0.6512 | 0.6420–0.6685 | Pass |
| p95 (ms) | 3.1299 | 1.7686 | 1.7804 | 1.7164–1.8047 | Pass |
| CPU/valid response (ms) | 0.1515 | 0.0740 | 2.0613 | 2.0333–2.1127 | Fail |
| End RSS (MiB) | 123.8828 | 92.7656 | 1.3349 | 1.3302–1.3918 | Pass |

### cpp-typed-slot-interpreter

| Metric | VJ median | Node median | Paired VJ/Node | Bootstrap 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 81.2981 | 60.5867 | 1.3324 | 1.2746–1.3580 | Pass |
| All paths ready (ms) | 86.2102 | 67.4801 | 1.2805 | 1.2110–1.2840 | Pass |
| Throughput (requests/s) | 10283.5745 | 15408.9166 | 0.6678 | 0.6640–0.6732 | Pass |
| p95 (ms) | 3.0987 | 1.7843 | 1.7346 | 1.7270–1.7417 | Pass |
| CPU/valid response (ms) | 0.1255 | 0.0740 | 1.6892 | 1.6846–1.7027 | Pass |
| End RSS (MiB) | 84.2188 | 92.8281 | 0.9071 | 0.9049–0.9462 | Pass |

### cpp-tiered-jit

| Metric | VJ median | Node median | Paired VJ/Node | Bootstrap 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 88.6516 | 60.5865 | 1.4642 | 1.4355–1.5291 | Pass |
| All paths ready (ms) | 94.4398 | 67.6816 | 1.3974 | 1.3746–1.4721 | Pass |
| Throughput (requests/s) | 9820.1075 | 15400.3429 | 0.6376 | 0.6242–0.6464 | Pass |
| p95 (ms) | 3.2343 | 1.7811 | 1.8187 | 1.7656–1.8687 | Pass |
| CPU/valid response (ms) | 0.2325 | 0.0740 | 3.1554 | 3.1292–3.1971 | Fail |
| End RSS (MiB) | 134.3438 | 92.7578 | 1.4441 | 1.4169–1.4839 | Pass |

### cpp-trace-jit

| Metric | VJ median | Node median | Paired VJ/Node | Bootstrap 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 93.4381 | 60.4452 | 1.5512 | 1.4888–1.5704 | Pass |
| All paths ready (ms) | 103.3253 | 67.6283 | 1.5237 | 1.4770–1.5405 | Pass |
| Throughput (requests/s) | 5871.2770 | 15454.0110 | 0.3798 | 0.3792–0.3815 | Fail |
| p95 (ms) | 5.3385 | 1.7682 | 3.0105 | 2.9977–3.0272 | Fail |
| CPU/valid response (ms) | 0.2020 | 0.0740 | 2.7415 | 2.7297–2.7552 | Fail |
| End RSS (MiB) | 100.9375 | 92.9609 | 1.0850 | 1.0823–1.0910 | Pass |

### cpp-whole-program-aot

| Metric | VJ median | Node median | Paired VJ/Node | Bootstrap 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 89.1394 | 59.9744 | 1.4798 | 1.4711–1.5048 | Pass |
| All paths ready (ms) | 95.5157 | 66.9254 | 1.4224 | 1.4170–1.4410 | Pass |
| Throughput (requests/s) | 9124.8760 | 15398.2041 | 0.5927 | 0.5871–0.5956 | Pass |
| p95 (ms) | 3.3683 | 1.7836 | 1.8918 | 1.8875–1.9066 | Pass |
| CPU/valid response (ms) | 0.2480 | 0.0740 | 3.3742 | 3.3446–3.3973 | Fail |
| End RSS (MiB) | 141.6328 | 92.7578 | 1.5251 | 1.5181–1.5947 | Pass |

Typed passes the six sampled gates. Native, tiered, and AOT fail CPU/response.
Trace fails throughput, p95, and CPU/response. Advantages in other metrics do not
cancel these failures. RSS is end-of-load process RSS, not peak memory. C++ SIGTERM
termination differs from Node's normal exit; lifecycle equivalence remains open.
Complete static checking coverage, stdout host binding, mutation/authentication/media
workloads, source-free warm artifacts, and longer paired Node acceptance remain open.

## Evidence and reproduction

- [Build flags, identities, source hashes, helper source, and test summaries](../plan/evidence/cpp-compilation-loader-ownership-stage-2026-10-02.json).
- [Controlled before/after observations](../plan/evidence/cpp-compilation-loader-ownership-controlled-2026-10-02.json).
- [Five-strategy ordinary-command correctness](../plan/evidence/cpp-compilation-loader-ownership-fixtures-2026-10-02.json).
- [Complete initialization attribution](../plan/evidence/cpp-compilation-loader-ownership-profile-2026-10-02.json).
- [Unpassed W15 diagnostic](../plan/evidence/cpp-compilation-loader-ownership-w15-final-2026-10-02.txt).
- [native Node evidence](../plan/evidence/cpp-compilation-loader-ownership-five-native-2026-10-02.json).
- [typed-slot-interpreter Node evidence](../plan/evidence/cpp-compilation-loader-ownership-five-typed-slot-interpreter-2026-10-02.json).
- [tiered Node evidence](../plan/evidence/cpp-compilation-loader-ownership-five-tiered-2026-10-02.json).
- [trace Node evidence](../plan/evidence/cpp-compilation-loader-ownership-five-trace-2026-10-02.json).
- [whole-program-aot Node evidence](../plan/evidence/cpp-compilation-loader-ownership-five-whole-program-aot-2026-10-02.json).

Retained local reproduction helpers are in
`zig-out/performance/cpp-compilation-loader-ownership-2026-10-02/`.
Run `python3 .../run_acceptance.py`, then `run_controlled_comparison.py`, then
`run_complete_profile.py` sequentially with no source edits or concurrent builds.
The controlled helper uses the retained pre-ownership typed product under
`zig-out/performance/cpp-semantic-owner-attribution-2026-10-02/` and verifies full
response contracts. The stage evidence embeds exact helper contents and identities.

## Remaining replacement work

Make checked definition identity and error propagation consistent before accepting
the broader compiler boundary. Establish immutable session-owned builtin declarations
and separate per-module inference/use state; do not share today's mutable `Symbol*`
and `Type*` payloads without auditing their writers. Publish complete checked facts
and replace generic IR construction with direct checked typed CFG production.
[Session design and mature implementation references](vj-cpp-compilation-session-cost-2026-10-02.md).
These larger components remain unimplemented. Expected savings remain unmeasured.
