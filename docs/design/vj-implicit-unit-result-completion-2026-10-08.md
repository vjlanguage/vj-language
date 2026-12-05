# Named function result completion

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

`SemanticDeclarationCatalogue::BodyCheckState` owns named-body completion. `type_checker_complete_function_result` checks a local inferred-result body before a dependent expression consumes its signature, rejects unresolved recursive inference without an annotation, and restores the caller's checking context. `type_check_func_decl` completes a no-return omitted result as `void`; async functions publish `Task<void>` while retaining the inferred body result for validation.

The source fixtures are under `tests/integration/semanticUnitResults/`. `scripts/benchmarks/check_semantic_unit_results.py` defines source check/run, program build, and unchanged artifact replay controls, including forward results, imported async helpers, bare returns, and negative no-effect cases. Repository search found no build or CI invocation of this runner, so no pass claim is made.

The 2026 v1–v5 acquisition directories cited by the former chronology are absent. Their gate totals, D14K observations, and remaining method failures cannot qualify current source. Performance and broad package/service acceptance remain unverified.
