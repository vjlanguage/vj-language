# C++ Host Type Publication Owner

Status: bounded owner replacement implemented and reviewed; five builds and source gates passed. Retained comparisons completed. No overall startup or sustained improvement is established against the original checkpoint. This is not a whole-session canonical type graph and does not eliminate all module publication.

## Confirmed ownership cost

Three ordinary-source diagnostics publish compiler hosts once for each of 54 distinct modules, including the entry. Aggregate host-publication durations are 2.424042, 2.288801 and 2.100828 ms. Dependency TypeResolution totals are 2.816, 2.694 and 2.486 ms; excluding entry publication gives measured dependency child shares of 84.40%, 83.34% and 82.95%. These diagnostic shares include no claim about uninstrumented application latency. The interface parent is 20.060, 20.366 and 19.519 ms. Nested scopes and diagnostic output must not be added or treated as uninstrumented startup scores.

The old resolver allocated a fresh descriptor-indexed resolved-type table for every required nominal, parameter and result query. Source `type_array`, `type_task` and `type_function` constructors allocate fresh arena objects. Repeated resolution therefore reconstructs descriptor composite types within a single publication. Availability checks and nominal-owner lookups are separate costs; the measured publication total cannot all be assigned to allocation.

## Mature mechanism and selected boundary

[Rust compiler type representation](https://rustc-dev-guide.rust-lang.org/ty.html) separates source type occurrences from canonical semantic types and owns interned types through its typing context. It also distinguishes pointer identity from inference-aware compatibility. VJ adopts a narrower proven boundary here: one descriptor resolver owns the table for one synchronous host publication. It does not change source inference or claim cross-module canonicalization.

`CompilerHostTypeResolver` is private to the semantic implementation. It borrows the current analyzer and its arena; successful descriptor nodes are reused across parameter/result/dependency queries. Imported nominal nodes retain their checked declaration identity. Host descriptors contain no inference-variable nodes. Missing dependencies remain uncached and cause the existing error/skip behavior; publication does not advance checking phases.

The owner is local, single-threaded and destroyed before publication returns. The arena owns constructed types afterward. There is no process-global storage, disk artifact, source cache, alternate selector or retained legacy resolver. The unused per-query public resolver declaration is removed. Availability checks, source-name shadowing, capability identity and complete pre-effect checking remain in their existing owners. A failure still follows the analyzer's existing rejection contract; atomic rollback of all symbols is not introduced or claimed.

## Acceptance

Review composite-type sharing and nominal identity, then build the five C++ products and run their existing ordinary-source gates. Acquire fresh nested publication diagnostics. Compare retained predecessor and candidate ordinary source public-read products on 20 alternating pairs with traces, client diagnostics and artifact reuse disabled. Record readiness, all-path readiness, CPU per valid response, throughput, p95 and end RSS with variation and paired bootstrap intervals. Do not claim application startup improvement from a diagnostic child alone. Preserve the earlier trace-JIT tail failure.

The predecessor is the host-attribution product with identical semantic behavior and the same optional timer. This controls the added instrumentation branch independently from the owner replacement. Rust and Cargo are untouched.

## Ownership review

Read-only C++ review found no correctness blocker. Host descriptor wrappers do not contain inference variables; builtin signature publication copies parameter arrays; reviewed narrowing and contextual lambda paths construct new types. The descriptor DAG is checked at compile time. Availability, canonical nominal identity, source shadowing and failure rejection remain unchanged. Review is not a substitute for runtime qualification or allocation-failure coverage.

The implementation deliberately retains module-local arenas and module publication: nominal readiness changes across checking phases. A session-wide type owner remains a separate architecture decision requiring full lifecycle and immutable-catalog design. This change removes a concrete repeated-query construction boundary; it does not claim to replace the frontend or solve all startup cost.

## Acquired results

Five C++ ReleaseFast build flags passed, followed by 100 ordinary-source gates. Eighteen additional original/candidate semantic checks cover contextual lambdas, invalid uncalled and imported lambdas, legacy builtin spelling rejection, source-owned spelling, crypto/database nominal contracts and continuations. This does not establish full language parity or allocation-failure injection coverage for this semantic owner.

Three fresh ordinary typed-slot public-read diagnostics completed 30,000 valid responses and normal exits. Host publication totals are 1.886330, 1.915500 and 1.918250 ms versus the retained separate instrumented 2.100828–2.424042 ms. Dependency interface parents remain 19.627–19.884 ms, and direct checked-program lowering is 5.521–5.613 ms. The measured child reduction is small relative to overall frontend preparation.

Two separate uninstrumented acquisitions each contain 20 alternating pairs and 400,000 valid responses. Both disable source artifact reuse, startup/tier traces and client diagnostics. Correctness, headers, bodies, execution path and graceful exit passed. The immediate predecessor includes the optional host timer but has the old per-query type resolver. The original checkpoint has neither new owner nor host timer. Every comparison runs the same current benchmark driver and workload.

### Original checkpoint versus candidate

| Metric | Original median (range) | Candidate median (range) | Median paired candidate/original ratio [bootstrap 95%] |
|---|---|---|---|
| Readiness, ms | 43.101750 (40.230917–44.394875) | 42.966437 (40.334750–49.184333) | 1.001864 [0.989615, 1.028411] |
| All-path readiness, ms | 44.864125 (42.097875–46.186833) | 44.776145 (42.254708–51.076083) | 1.002144 [0.990233, 1.027590] |
| Throughput, requests/s | 17686.930970 (15571.811534–17965.885937) | 17733.711192 (15560.601793–18033.831479) | 1.000112 [0.996683, 1.008437] |
| CPU per valid response, ms | 0.086000 (0.085000–0.091000) | 0.085000 (0.085000–0.091000) | 1.000000 [1.000000, 1.000000] |
| p95, ms | 1.428834 (1.405458–1.648791) | 1.423917 (1.405833–1.621375) | 0.999156 [0.991090, 1.001368] |
| End RSS, bytes | 45375488.000000 (45137920.000000–45596672.000000) | 45170688.000000 (44957696.000000–45416448.000000) | 0.995486 [0.990975, 1.000180] |

All original-control intervals include 1 (CPU is exactly 1 at the reported counter granularity). No overall startup or sustained speedup is established. End RSS is not peak memory.

### Diagnostic predecessor versus candidate

The initial retained comparison reported throughput ratio 1.161985 [1.157877, 1.171515], CPU ratio 0.923913 and p95 ratio 0.890329 [0.883056, 0.895225]. Readiness was 43.388271 versus 42.887375 ms, with paired ratio 0.996345 [0.965974, 1.006389]. These are real observations against that predecessor, but the original-checkpoint control does not reproduce the large sustained gain. The diagnostic predecessor's sustained discrepancy remains unexplained; neither timers nor generated-code layout has been established as its cause. Do not attribute the 16% observation to type publication or claim it as improvement over the previously qualified product.

## Current decision and remaining gap

The bounded owner removes a demonstrated repeated construction boundary with no material measured difference versus the original product in this short read workload. It is retained as an ownership simplification, not a startup breakthrough. The full frontend still owns approximately 20 ms in instrumented dependency graph preparation; availability/name-resolution queries, validation and graph operations require further cost attribution. No single remaining mechanism explains the entire cost.

The new generation's five-product Node comparison has now been reacquired on four fixed profiles, including the original nineteen public paths and 120,000 requests per child. All 15,000,000 responses, 1,200 individual ratios and 120 central/interval gates pass their scoped initial bounds. See [current full-path qualification](vj-cpp-five-product-full-workload-results-2026-10-03.md) for absolute values, variation and limits. This does not attribute a speedup to the host owner. Older Node results belong to their recorded generation. The original trace-JIT category-edit failure remains unresolved; the separate client diagnostic run did not reproduce it. Effective-artifact startup, peak memory, broad language/application parity and long duration remain unknown. No goal completion, commit or push is claimed.

[Qualification](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/qualification.json), [original checkpoint control](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/original-checkpoint-control/summary.json), [diagnostic predecessor comparison](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/retained-comparison/summary.json), [fresh child diagnostics](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/diagnostic/summary.json) and [predecessor attribution](../plan/evidence/cpp-host-publication-attribution-2026-10-03/summary.json) include retained raw reports, commands, identities and checksums.
