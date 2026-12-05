# C++ Source Admission: Measured Cost Attribution

Status: diagnostic evidence on the frozen frame-base-binding products, not a production change or new Node performance score. Rust/Cargo inputs are unchanged. The whole-language goal remains active.

## Reproduction and validity

Ten ordinary `vj run` AOT application processes use the same 19 populated public-read routes, concurrency 16 and 1,000 validated responses per child. Complete checking is retained; source-cache reuse is disabled. All ten children exit normally. Before and after each process, the preceding generation's 7,400 source inputs, five product inventories and comparator/provider identities are authenticated. Product inputs are never mutated during acquisition.

The existing `VJ_SOURCE_INTERFACE_PROFILE=1`, startup trace and AOT profile are enabled. Per-module diagnostic output perturbs measured phase duration, so these results are attribution observations. They are not interchangeable with the preceding diagnostics-disabled startup score or evidence of a new improvement. OS caches are not purged. No Node comparison is admitted.

An initial process completed 1,000 valid responses and exited normally but was rejected by the statistical driver: it incorrectly expected promotion records and treated every shared-tag parse record as an aggregate. The raw run and launched driver remain in `initial-parser-failure/`. The corrected cohort is ten additional processes; the rejected initial run is excluded and disclosed, not deleted.

## Aggregate phase evidence

Every run contains 53 unique full module analyses and 171 static edges. No shallow-interface promotion occurs in this product path. The labels describe owners, not necessarily exclusive CPU costs.

| Scope | Median ms | Observed min–max ms |
| --- | ---: | ---: |
| `total_ms` | 19.901500 | 19.257000–23.393000 |
| `parse_graph_ms` | 10.309000 | 9.803000–13.288000 |
| `load_ms` | 6.431000 | 6.147000–7.461000 |
| `edge_scan_ms` | 3.220500 | 2.898000–4.610000 |
| `resolve_ms` | 2.801895 | 2.517533–4.178127 |
| `identity_ms` | 0.003315 | 0.002670–0.004128 |
| `publish_ms` | 9.614500 | 9.213000–11.599000 |
| `promote_ms` | 0.000000 | 0.000000–0.000000 |

`parse_graph_ms` includes loading/parsing and edge discovery. `resolve_ms` is inside edge scans, and `identity_ms` is also nested. `publish_ms` includes dependency ordering and full semantic analysis through module loads. Do not sum these nested fields. Per-run total equals parse-graph plus publish within displayed rounding; medians need not add exactly.

| Sum across the 53 module pass records | Median ms |
| --- | ---: |
| DeclCollection | 1.102000 |
| TypeResolution | 2.448500 |
| Validation | 4.145500 |

These pass sums exclude unassigned setup/driver work and are children of module analysis. TypeResolution includes compiler-host publication. They are not additional startup durations to add to their parents.

## What this changes

The measured dependency cost is distributed: graph loading/edge discovery and full module analysis are both substantial. Canonical identity string comparisons account for approximately 0.003 ms, so replacing that comparison is not a credible explanation for the remaining startup gap. No single module dominates the full admission interval. The six largest module analysis medians are:

| Module | Median ms | Observed min–max ms |
| --- | ---: | ---: |
| `vjblog/src/api/mediaMutationRoutes.vj` | 0.879000 | 0.853000–1.889000 |
| `vjblog/src/api/postMutationRoutes.vj` | 0.685000 | 0.663000–0.712000 |
| `vjblog/src/services/replacementMarkdown.vj` | 0.640000 | 0.623000–0.788000 |
| `vjblog/src/api/authLoginRoutes.vj` | 0.626000 | 0.607000–0.742000 |
| `vjblog/src/api/adminReadRoutes.vj` | 0.429500 | 0.411000–0.833000 |
| `vjblog/src/api/taxonomyMutationRoutes.vj` | 0.417000 | 0.401000–0.457000 |

Source inspection also finds an existing session resolution cache keyed by import spelling and importer directory, with canonical-path sharing. CheckedCompilationGraph already authenticates checked owner edges without resolving the filesystem during backend admission. A proposal to add another path cache or graph adapter would duplicate an existing owner; this evidence does not justify it.

## Mature mechanisms and fit

[Go's compiler documentation](https://go.dev/src/cmd/compile/README) describes indexed serialized export graphs for downstream type and compilation information. An equivalent VJ mechanism would require a normal package artifact owner with format/compiler/semantic/dependency identities, invalidation and complete body validation at its producing build. It could reduce consumer-side work for already-built dependencies, at the cost of artifact lifecycle and decoder correctness. It must be disclosed as valid-artifact startup; it cannot be used to claim cold-source improvement. No such new artifact mechanism is implemented here.

[V8's preparser design](https://v8.dev/blog/preparser) validates syntax and records scope information while deferring full parsing/compilation. VJ's selected complete static checking includes uncalled bodies, so adopting syntax-only admission would violate the contract. Deferring machine-code materialization after complete checking remains a separate execution-policy decision; AOT intentionally compiles its full catalog. Existing five-policy results already distinguish eager and demand-driven policies.

## Next decision gate

The preceding controlled catalog still assigns about 14.677 ms to direct native emission, with object generation/loading as separate measured children. This investigation does not overturn that owner or prove a request CPU hotspot. Before another redesign, separately attribute parse work and semantic body/signature work, and investigate continuation publication/recovery against actual callback, root and failure consumers. Choose by measured removable work; do not cut modules, omit bodies or specialize routes.

[Previous five-policy performance and limits](vj-cpp-frame-base-binding-five-policy-results-2026-10-03.md). [Raw acquisition and independent replay](../plan/evidence/cpp-source-admission-attribution-2026-10-03/README.md) (unavailable).
