# C++ Semantic Body and Module Admission Attribution

Status: independently replayed diagnostics on the unchanged, sealed continuation-dispatch products. This investigation changes cost attribution and work selection, not production behavior or the formal Node scores. Rust/Cargo inputs are unchanged. The whole-language goal remains active.

## Workload and provenance

Ten ordinary C++ AOT `vj run vjblog/api.vj` processes complete the same 19 populated public routes, concurrency 16 and 1,000 validated responses each. All 10,000 responses validate and all ten processes exit normally. Complete transitive static checking, including uncalled bodies, remains enabled. Source-cache reuse is disabled; OS caches are not purged. Existing source-interface, semantic-detail, startup and AOT diagnostic switches are enabled. No Node comparison is admitted for these instrumented runs.

The preceding generation authenticates 7,400 source inputs and 124 retained product files. Its 318-file evidence seal is checked before this investigation. Per-process guards authenticate source, product, provider and comparator dependencies before and after acquisition. The independently replayed acquisition source is exactly the preceding source-admission driver with the product generation changed and two semantic-detail environment assignments added. This derivation was enforced during independent replay, **not by the acquisition producer before launch**. The executed driver hash and terminal command journal agree; no reacquisition or substitution is claimed.

Independent replay pins the exact frozen entry `vjblog/api.vj`. Each run contains exactly 53 unique dependency analyses, 53 parse owners, 53 setup owners, 159 module/pass records, 54 successful validation owners including the entry, and 108 effect-propagation invocations. Validation owner identity must equal the dependency set plus that exact entry. Each validation owner consumes the two preceding effect records, matching the source's declaration-collection and type-resolution order. Raw captures and verifier prerequisites are hash-checked before and after replay. All launched stage journals retain terminal exit zero and process-group exit.

## Current cost attribution

Durations are instrumented wall-clock observations. Module parse/setup records exclude entry parsing/setup; validation and effect totals include the entry. The scopes below overlap and cannot be summed into startup. Independent replay checks per-run graph total conservation and validates all owner matrices.

| Scope | Median ms | Observed min–max ms |
| --- | ---: | ---: |
| Dependency graph preparation and full publication/checking | 19.894500 | 19.454000–26.672000 |
| Graph discovery, loading and edge scans | 9.821500 | 9.586000–16.578000 |
| Nested module load intervals | 6.068500 | 6.009000–6.850000 |
| Nested dependency parse intervals | 4.081000 | 3.992000–4.230000 |
| Edge scans | 2.971000 | 2.868000–8.839000 |
| Nested filesystem resolution | 2.559921 | 2.461383–7.035261 |
| Dependency publication and full analysis | 9.929500 | 9.747000–10.422000 |
| Validation owner total, including entry | 4.342000 | 4.204000–4.607000 |
| Nested validation type checking | 2.531000 | 2.421000–2.742000 |
| Nested validation listener work | 1.185000 | 1.150000–1.216000 |
| Nested definite-initialization checking | 0.429500 | 0.404000–0.459000 |
| Nested validation special rules | 0.068000 | 0.054000–0.074000 |
| Nested validation unassigned residual | 0.097500 | 0.082000–0.109000 |
| Effect propagation after declaration collection | 0.261500 | 0.236000–0.276000 |
| Effect propagation after type resolution | 0.210000 | 0.189000–0.225000 |
| Both effect-propagation invocations | 0.474000 | 0.425000–0.501000 |
| Async checking | 0.145500 | 0.138000–0.159000 |
| Async desugaring | 0.000000 | 0.000000–0.002000 |

The parser processes 222,339 dependency source bytes across the same 53 paths per run. Setup builtin registration totals 0.351 ms median (0.311–0.382); preprocessor setup totals 0.073 ms (0.066–0.077). These repeated setup operations are not established as a major removable cost. Byte counts are not proof of parsing every language construct correctly.

Every run checks 697 outer declarations, 486 initialization bodies, 14,766 expressions and 3,792 statements. These counters describe their specific observers; they are not an independently proven inventory of every function body or AST traversal. The declaration/type/validation pass sums for dependencies are 1.1355/2.5265/4.197 ms medians; do not confuse these 53-owner pass sums with the 54-owner validation partition.

Effects are separate from the validation partition. Three-decimal effect output permits at most 0.054 ms cumulative rounding error per 108-record run; each 53-record parse/setup sum permits 0.0265 ms. Timers and diagnostic output perturb parent duration. No subtraction of nested medians yields an exclusive unexplained interval, and no percentage here is a normalized CPU budget.

## Root-cause decisions

1. The historical 44 ms semantic and 75 ms generic-IR observations do not describe this generation. The ordinary C++ runner admits the checked graph and lowers source bodies directly to typed CFG. The removed generic-IR route must not be used as a current bottleneck or an improvement claim for this diagnostic round.
2. Reject effect propagation as the primary startup target for this workload. Its repeated AST walks are source-confirmed, but all current invocations total approximately 0.474 ms with diagnostic overhead. Replacing their algorithm alone cannot explain the historical tens-of-milliseconds gap. Convergence-round counts remain unmeasured; they are unnecessary to select against this direction at its measured scale.
3. Reject deleting workflow rules, sharing mutable type contexts, adding another path cache, or replacing the parser solely because the outer admission interval is large. Current records distribute cost across parsing, resolution and semantic work; they establish no single unnecessary traversal that explains the full interval. Complete checking and canonical nominal identity remain required.
4. The current formal public-read and persisted-edit contracts already pass all five policies' measured startup, sustained throughput, p95, load CPU/response and end-RSS gates. This does not close startup CPU, peak RSS, valid-artifact startup, broader application/error/cancellation contracts or platform coverage. Those acceptance gaps require measurement before declaring the language-wide floor achieved.
5. The next frontend design review targets the ownership of the entire cold-source compilation session: canonical graph edges, syntax, symbol/type identities and checked facts should have one lifetime and be consumed directly. Existing resolution and retained-AST caches already supply part of this behavior. A replacement is selected only after identifying remaining repeated work in the owning path and bounding its removable cost. Do not introduce a second graph adapter or silently weaken checking. The next performance acceptance work should also fill the unqualified startup CPU and peak-memory metrics on the same ordinary path rather than repeatedly optimizing sub-millisecond leaves.

## Mature mechanisms and fit

[LLVM Attributor](https://llvm.org/doxygen/Attributor_8h_source.html) provides dependency-guided fixpoint infrastructure. A call-dependency worklist or SCC formulation can avoid whole-program rescans, but VJ would need correct unknown-call conservatism, signature readiness and invalidation. It is a candidate mechanism, not a selected rewrite or a claimed gain at the measured 0.474 ms scale.

[Go's compiler architecture](https://go.dev/src/cmd/compile/README) separates syntax, types, IR, lowering and liveness. Its indexed export graph supports selective decoding of previously compiled package information. This supports explicit ownership and normal package artifacts; it does not establish that compiler passes are inherently wasteful. Artifact reuse belongs to separately disclosed valid-artifact startup, with version, dependency and semantic invalidation. It cannot substitute for cold-source results.

[V8's preparser](https://v8.dev/blog/preparser) defers full parsing/compilation while retaining syntax and scope checks. Syntax-only admission does not satisfy VJ's selected complete static-checking contract. Deferred machine-code generation after checking remains valid and is already separately represented by the five execution policies.

## Evidence and reproduction

[Raw captures, exact commands and independent replay](../plan/evidence/cpp-semantic-body-owner-attribution-2026-10-03/README.md). [Unchanged formal generation and performance limits](vj-cpp-continuation-dispatch-five-policy-results-2026-10-03.md).

Use a fresh stage directory. Retain the exact executed acquisition source and launch journal. Run acquisition serially with frozen inputs, then source, body and parse/setup replay serially after acquisition becomes terminal. Review and seal records only after all handles have ended. Do not overwrite this sealed cohort, transfer historical scores, or promote diagnostic timings to performance gains.
