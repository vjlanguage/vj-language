# Stage 9C Express Execution TODO

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Created**: 2026-06-19  
**Status**: Open  
**Source audit**: [../express/node-express-gap-audit.md](../express/node-express-gap-audit.md)  
**Parent stage**: [stage9c-express-commercial-readiness.md](stage9c-express-commercial-readiness.md)

## Purpose

This is the execution checklist for finishing Stage 9C.

The audit explains why VJ Express is not product-grade yet. This file turns that audit into ordered implementation tasks with deliverables, acceptance criteria, and evidence requirements.

## Stage Completion Rule

Stage 9C is complete only when:

- [x] every P0 work package in this file is complete
- [x] every P1 work package is either complete or explicitly downgraded from the first GA Express tier
- [x] all public examples use the GA API or are clearly labeled experimental/perf-lab/legacy
- [x] release evidence exists for quick, long, stress, and realistic app validation
- [x] docs no longer claim Node Express parity beyond evidence

No item may be closed by moving a workaround. If the root cause is in VJ function values, closures, module IR, runtime callable storage, or response lifecycle state, fix that root cause.

## Current execution checkpoint (2026-06-27)

- Latest execution follow-up (2026-06-30, quick/long tests-root boundary closure):
  - `tests/integration/test_w15_backend_run_batch.cpp` now applies the same canonical release-module boundary to quick and long directory scans that the stress declaration already uses, so a `tests/**/test_*.vj` symlink alias can no longer escape to an assert-backed `examples/` target and masquerade as supported launch evidence just because the alias string still looks like a release proof.
  - the new release-lane harness self-test locks both quick and long rejection of tests-root escape aliases, and the focused run stayed green at `118/118`, so this turn advances the active release-gate stability item again at the C++ harness layer by closing another quick/long false-green proof-selection loophole without widening into an explicit stress turn.
  - Regression evidence:
    - `zig build test-w15-backend`

- Latest execution follow-up (2026-06-30, stress runtime preflight closure):
  - `tests/integration/test_w15_backend_run_batch.cpp` now refuses to enter explicit stress execution when the declared proof list still contains a missing path, a non-assert-backed regression, a non-standard `func main() -> int` entrypoint, or a legacy top-level `main();` double invocation.
  - this turn advances the active release-gate stability item again at the C++ harness layer by moving stress proof-contract enforcement from self-tests alone into the actual stress runner preflight, so explicit stress evidence cannot silently start from an already-invalid declared proof set.
  - Regression evidence:
    - `zig build test-w15-backend`

- Latest execution follow-up (2026-06-30, stress tests-root boundary closure):
  - `tests/integration/test_w15_backend_run_batch.cpp` now normalizes declared stress proof paths before deciding whether they stay on valid `tests/**/test_*.vj` release modules, so a hand-maintained declaration like `tests/../examples/testFakeReleaseProof.vj` can no longer escape the `tests/` root while still looking like supported launch evidence by raw prefix plus basename alone.
  - the new `release_test_module_detector_rejects_paths_that_escape_tests_root` self-test locks that C++ harness rule, and the focused run stayed green at `118/118`, so this turn advances the active release-gate stability item again at the C++ harness layer by closing another stress-side false-green declaration loophole without widening into an explicit stress turn.
  - Regression evidence:
    - `zig build test-w15-backend`

- Latest execution follow-up (2026-06-30, stress helper-module declaration closure):
  - `tests/integration/test_w15_backend_run_batch.cpp` now rejects `_lib.vj` helper modules from the declared Week 15 stress proof list before any repeat-run execution starts, so a non-runnable import helper cannot silently drift into stress-side release evidence just because it was hand-added to `kStressPaths`.
  - the new `stress_batch_declared_paths_avoid_helper_library_modules` self-test locks that C++ harness rule, and the focused run stayed green at `118/118`, so this turn advances the active release-gate stability item again at the C++ harness layer by keeping the stress declaration runnable-only without widening into an explicit stress turn.
  - Regression evidence:
    - `zig build test-w15-backend`

- Latest execution follow-up (2026-06-30, stress declaration duplicate-proof closure):
  - `tests/integration/test_w15_backend_run_batch.cpp` no longer lets duplicate Week 15 stress declarations hide behind `append_path_once(...)` collector-side dedup, so the declared stress proof list must now be unique before collection instead of merely looking unique after collection.
  - the new `stress_batch_declared_paths_are_unique_before_collection` self-test locks that C++ harness rule, and the focused run stayed green at `118/118`, so this turn advances the active release-gate stability item again at the C++ harness layer by removing another stress-side false-green loophole without widening into an explicit stress turn.
  - Regression evidence:
    - `zig build test-w15-backend`

- Latest execution follow-up (2026-06-30, quick/long standard-entry lane closure):
  - `tests/integration/test_w15_backend_run_batch.cpp` now makes the default quick and long release-evidence lanes honor the same supported entry contract already enforced for the stress declaration: non-stress collectors still require assert-backed proofs, and they now also reject files that lack `func main() -> int` or still carry a legacy top-level `main();` double invocation.
  - the new quick/long harness self-tests lock both rules, and the focused run stayed green at `118/118`, so this turn advances the active release-gate stability item again at the C++ harness layer by removing another false-green proof-classification loophole from the default release lanes without widening into an explicit stress turn.
  - Regression evidence:
    - `zig build test-w15-backend-long`

- Latest execution follow-up (2026-06-30, identifier-substring proof-classification closure):
  - `tests/integration/test_w15_backend_run_batch.cpp` no longer treats identifier substrings like `func assert(...)`, `myassert(...)`, `prefixfunc main() -> int`, `func main() -> integer`, or `helper_main();` as honest release evidence when scanning quick/long/stress proof files.
  - the C++ harness now requires real token boundaries and rejects `func assert(...)` declarations before counting an assert-backed proof, and the new self-tests lock those false-green cases so future proof classification cannot silently drift on identifier text alone.
  - the focused run stayed green at `233/233`, so this turn advances the active release-gate stability item again at the C++ harness layer by closing another false-green proof-classification hole without widening into an explicit stress turn.
  - Regression evidence:
    - `zig build test-w15-backend`

- Latest execution follow-up (2026-06-30, dedicated stress-fixture lane split closure):
  - `tests/integration/test_w15_backend_run_batch.cpp` now excludes dedicated stress-only fixtures from every non-stress release-evidence lane instead of only from quick mode, so `tests/express/testStress.vj` and `tests/express/testNestedRouterStressLoop.vj` no longer count as ordinary long-batch release evidence just because they are assert-backed `test_*.vj` files.
  - the new `release_batches_skip_dedicated_stress_fixtures` self-test locks that C++ harness rule across both quick and long collection, and the focused run stayed green at `233/233`, so this turn advances the active release-gate stability item again at the C++ harness layer by keeping dedicated stress fixtures out of the default release-evidence lanes without widening into an explicit stress turn.
  - Regression evidence:
    - `zig build test-w15-backend-long`

- Latest execution follow-up (2026-06-30, long lane assert-backed proof-only closure):
  - `tests/integration/test_w15_backend_run_batch.cpp` now excludes non-assert-backed legacy smoke/parsing files from the long collector too, so old print-only paths like `tests/bugs/testCppMath.vj`, `tests/bugs/testCppTime.vj`, `tests/generics/testGenericFunctions.vj`, and `tests/parser/vj/testConcat.vj` no longer count as supported GA long-batch release evidence.
  - the new `long_batch_collects_only_assert_backed_release_proofs` self-test locks that C++ harness rule, and the focused run stayed green at `235/235`, so this turn advances the active release-gate stability item again at the C++ harness layer by making the long lane itself proof-only without widening into an explicit stress turn.
  - Regression evidence:
    - `zig build test-w15-backend-long`

- Latest execution follow-up (2026-06-30, stress proof-list assertion-backed closure):
  - `tests/integration/test_w15_backend_run_batch.cpp` now enforces that every declared Week 15 stress proof path is assertion-backed, and the old print-only smoke `tests/bugs/testSimpleCrossModule.vj` has been removed from `kStressPaths` instead of continuing to count as repeat-run release evidence.
  - the focused run stayed green at `250/250`, so this turn advances the active release-gate stability item again at the C++ harness layer by making the stress declaration itself more honest without widening into an explicit stress turn.
  - Regression evidence:
    - `zig build test-w15-backend`

- Latest execution follow-up (2026-06-30, assert-text false-positive closure):
  - `tests/integration/test_w15_backend_run_batch.cpp` no longer treats raw `assert(` text inside comments or string literals as proof that a `test_*.vj` file is assertion-backed release evidence.
  - the new `source_contains_assert_call_in_code(...)` scanner skips comments and string literals before recognizing real `assert(...)` calls, and the new harness self-tests lock both the false-positive rejection and the real-assert acceptance paths.
  - the focused run stayed green at `234/234`, so this turn advances the active release-gate stability item again at the C++ harness layer by closing another false-green proof-classification hole without widening into an explicit stress turn.
  - Regression evidence:
    - `zig build test-w15-backend`

- Latest execution follow-up (2026-06-30, std/net header lookup fail-fast proof path):
  - `tests/misc/testNetGetHeader.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the native `_net_get_header(...)` quick-gate regression fails fast on the first real mismatch instead of depending on printed `[PASS]` / `[FAIL]` text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens one more std/net proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testNetGetHeader.vj`

- Latest execution follow-up (2026-06-30, very-long-string literal fail-fast proof path):
  - `tests/misc/testEdgeLongString.vj` now uses a hard `assert(...)` check with a standard `main() -> int` entrypoint, so the lexer/parser very-long-string literal quick-gate regression fails fast on the first real mismatch instead of depending on printed `PASS` / `FAIL` text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens one more language-layer string literal proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testEdgeLongString.vj`

- Latest execution follow-up (2026-06-30, renamed aggregate wrapper fail-fast proof path):
  - `tests/express/testMinimalRouteCreateOnlyRenamed.vj` now uses a hard `assert(...)` check with a standard `main() -> int` entrypoint, so the renamed imported aggregate wrapper-name linkage quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens one more imported aggregate wrapper proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMinimalRouteCreateOnlyRenamed.vj`

- Latest execution follow-up (2026-06-30, std/string starts_with/ends_with fail-fast proof path):
  - `tests/misc/testStringFuncs.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the shared std/string prefix/suffix quick-gate regression fails fast on the first real mismatch instead of depending on printed `PASS` / `FAIL` text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens one more language/stdlib proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testStringFuncs.vj`

- Latest execution follow-up (2026-06-30, collections binary-string fail-fast proof path):
  - `tests/express/testCollectionsBinaryStringRegression.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the collections embedded-null string quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens one more string/JSON/collections substrate proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testCollectionsBinaryStringRegression.vj`

- Latest execution follow-up (2026-06-30, builtin string-array fail-fast proof path):
  - `tests/express/testBuiltinStringArrayContracts.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the builtin-produced typed string-array quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens one more language-layer typed-array proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testBuiltinStringArrayContracts.vj`

- Latest execution follow-up (2026-06-30, regex-style route fail-fast proof path):
  - `tests/express/testRegexRoutes.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the regex-style route matcher/extractor quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens one more router matcher proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRegexRoutes.vj`

- Latest execution follow-up (2026-06-30, appSupport formatError native-JSON fail-fast proof path):
  - `tests/express/testAppSupportFormatErrorNativeJson.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the app-level dev/prod `formatError(...)` native-JSON quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens another supported app/error payload proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppSupportFormatErrorNativeJson.vj`

- Latest execution follow-up (2026-06-30, template config typed-contract fail-fast proof path):
  - `tests/express/testTemplateConfigTypedContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the typed template-config ingress quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens another Express/template typed-config proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateConfigTypedContract.vj`

- Latest execution follow-up (2026-06-30, minimal create-only aggregate fail-fast proof path):
  - `tests/express/testMinimalRouteCreateOnly.vj` now uses a hard `assert(...)` check with a standard `main() -> int` entrypoint, so the imported type-wrapper field-read quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens one more imported aggregate field-safety proof on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMinimalRouteCreateOnly.vj`

- Latest execution follow-up (2026-06-30, minimal create+get aggregate fail-fast proof path):
  - `tests/express/testMinimalRouteCreateGet.vj` now uses a hard `assert(...)` check with a standard `main() -> int` entrypoint, so the imported-type-alias / route-wrapper quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens one more imported aggregate compile-path proof on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMinimalRouteCreateGet.vj`

- Latest execution follow-up (2026-06-30, response JSON typed-contract fail-fast proof path):
  - `tests/express/testResponseJsonDataTypedContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the canonical native-JSON `sendJson(...)` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens one more native response-value proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseJsonDataTypedContract.vj`

- Latest execution follow-up (2026-06-30, gzip response fail-fast proof path):
  - `tests/express/testGzipResponseContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the opt-in gzip real-dispatch quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens another VM-backed response-send proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testGzipResponseContract.vj`

- Latest execution follow-up (2026-06-30, file/download response fail-fast proof path):
  - `tests/express/testFileResponseContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the real-dispatch file/download response quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens another real-dispatch response proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testFileResponseContract.vj`

- Latest execution follow-up (2026-06-30, cookie response fail-fast proof path):
  - `tests/express/testCookieResponseContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the cookie response quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens another response send-path proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testCookieResponseContract.vj`

- Latest execution follow-up (2026-06-30, response template-config value fail-fast proof path):
  - `tests/express/testResponseTemplateConfigValueContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the typed response-template config-value quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens another template-config proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseTemplateConfigValueContract.vj`

- Latest execution follow-up (2026-06-30, optional-segment route fail-fast proof path):
  - `tests/express/testOptionalSegmentsRouteContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the brace optional-segment router quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens another supported route-semantics proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testOptionalSegmentsRouteContract.vj`

- Latest execution follow-up (2026-06-30, middleware-chain native-value fail-fast proof path):
  - `tests/express/testMiddlewareChainNativeValueContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the middleware-chain native-value quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens another typed middleware/native-value proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareChainNativeValueContract.vj`

- Latest execution follow-up (2026-06-30, mounted-router middleware fail-fast proof path):
  - `tests/express/testNestedRouterMiddleware.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the mounted-router middleware quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it tightens another mounted-router middleware proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterMiddleware.vj`

- Latest execution follow-up (2026-06-30, template-locals integration fail-fast proof path):
  - `tests/express/testTemplateLocalsIntegration.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the template-locals merge quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it closes another native-object/template merge proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateLocalsIntegration.vj`

- Latest execution follow-up (2026-06-30, radix-router precedence fail-fast proof path):
  - `tests/express/testRadixRouterPrecedenceContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the radix-router precedence quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it closes another print-only route-selection proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRadixRouterPrecedenceContract.vj`

- Latest execution follow-up (2026-06-30, app locals fail-fast proof path):
  - `tests/express/testAppLocals.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the typed `app.locals` commercial-readiness proof path fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another supported native-object app-state proof path honest on the default focused-regression lane without widening the framework surface or requiring repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppLocals.vj`

- Latest execution follow-up (2026-06-30, view-contract render-error fail-fast proof path):
  - `tests/express/testViewContractAndRenderErrors.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the app-level view contract plus structured template render-error quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the focused run stayed green, so this turn did not expose a new `VJ Language C++ source-layer root cause`; it closes another print-only proof path on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testViewContractAndRenderErrors.vj`

- Latest execution follow-up (2026-06-30, namespace mount-helper fail-fast proof path):
  - `tests/express/testAppMountLikeNsHelper.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the namespace-import helper rebuild `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - the earlier namespace-import/member-call compiler defect for this lane is already closed below Express, so this turn keeps the supported helper rebuild proof path honest on the default focused-regression lane without widening scope or requiring repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppMountLikeNsHelper.vj`

- Latest execution follow-up (2026-06-30, request-param typed-contract fail-fast proof path):
  - `tests/express/testRequestWithParamsTypedContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the native request-param rebuild quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the typed request-param rebuild proof path honest on the default focused-regression lane without widening the framework surface or requiring repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequestWithParamsTypedContract.vj`

- Latest execution follow-up (2026-06-30, nested-router param-handler fail-fast proof path):
  - `tests/express/testNestedRouterParamHandlers.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the mounted-router param-handler dispatch proof path fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another mounted-router request-dispatch proof path honest on the default focused-regression lane without widening the framework surface or requiring repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterParamHandlers.vj`

- Latest execution follow-up (2026-06-30, mounted-router info alias fail-fast proof path):
  - `tests/express/testModMountedRouterInfoAlias.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the lower-level mounted-router metadata alias `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another imported alias / mounted-router metadata proof path honest on the default focused-regression lane without widening the framework surface or requiring repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModMountedRouterInfoAlias.vj`

- Latest execution follow-up (2026-06-30, mod inline-view fail-fast proof path):
  - `tests/express/testModInlineViewRegression.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the aggregate inline-template render quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the aggregate inline render proof path honest on the default focused-regression lane without widening the framework surface or requiring repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModInlineViewRegression.vj`

- Latest execution follow-up (2026-06-30, middleware entry kind imported-helper root-cause fix + fail-fast proof path):
  - `src/ir/ir_builder.cpp` now drops partially built imported functions even when nested on-demand compilation appended sibling functions after them, and imported helper member access now falls back to the identifier symbol's direct/imported struct metadata before giving up on `app.middleware`-style reads.
  - this restores the helper-scope `VJ Language C++ source-layer root cause` path where `useGlobalMiddleware(...)` had been compiling into a truncated `return_void` stub and nulling typed middleware fields during helper-function rebuilds, instead of papering over that corruption in the Express layer.
  - `tests/bugs/testImportedAppGlobalThenErrorMiddlewareVoidShape.vj` now locks the helper-scope imported-App rebuild regression directly, and `tests/express/testMiddlewareEntryKindContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint so the typed middleware metadata proof path fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testImportedAppGlobalThenErrorMiddlewareVoidShape.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareEntryKindContract.vj`

- Latest execution follow-up (2026-06-30, app settings typed-contract fail-fast proof path):
  - `tests/express/testAppSettingsTypedContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the native `app.settings` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the canonical typed settings bag proof path honest on the default focused-regression lane without widening the framework surface or requiring repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppSettingsTypedContract.vj`

- Latest execution follow-up (2026-06-30, mod error-middleware surface fail-fast proof path):
  - `tests/express/testModErrorMiddlewareSurface.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the aggregate `express/mod` app-level error-middleware proof path fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps one more launch-gate quick-lane aggregate error-pipeline proof path honest without widening the framework surface or requiring repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModErrorMiddlewareSurface.vj`

- Latest execution follow-up (2026-06-30, handler-local response-header fail-fast proof path):
  - `tests/express/testResponseHeaderHandlerLocalContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the handler-local `Response` header observation `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another handler-local response-state proof path honest on the default focused-regression lane without widening the framework surface or requiring repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseHeaderHandlerLocalContract.vj`

- Latest execution follow-up (2026-06-30, router typed-inspection fail-fast proof path):
  - `tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the canonical typed router middleware/param-handler inspection proof path fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another no-compat typed router-state proof path honest on the default focused-regression lane without widening the framework surface or requiring repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj`

- Latest execution follow-up (2026-06-30, middleware typed-chain fail-fast proof path):
  - `tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj` now uses hard `assert(...)` checks and relies only on the standard `main() -> int` entrypoint, so the typed middleware and error-middleware quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text or an extra top-level `main();` invocation while still exiting `0`.
  - this keeps the natural middleware/runtime proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj`

- Latest execution follow-up (2026-06-30, typed route-match fail-fast proof path):
  - `tests/express/testMatchRouteInfo.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the typed route-match transport quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the typed route-match proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMatchRouteInfo.vj`

- Latest execution follow-up (2026-06-30, nested-router imported-merge rebuild fail-fast proof path):
  - `tests/express/testAppRebuildWithNestedRouterAndImportedMerges.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the nested mounted-router plus imported middleware/error-merge rebuild `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps one more imported router/app rebuild proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppRebuildWithNestedRouterAndImportedMerges.vj`

- Latest execution follow-up (2026-06-30, merged-router rebuild fail-fast proof path):
  - `tests/express/testAppRebuildWithMergedRouter.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the mounted-router app rebuild `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another app/router rebuild proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppRebuildWithMergedRouter.vj`

- Latest execution follow-up (2026-06-30, app rebuild with imported middleware merge fail-fast proof path):
  - `tests/express/testAppRebuildWithImportedMiddlewareMerge.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the app rebuild plus imported middleware merge `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another app/module/import rebuild proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppRebuildWithImportedMiddlewareMerge.vj`

- Latest execution follow-up (2026-06-30, mod request-alias literal fail-fast proof path):
  - `tests/express/testModRequestAliasLiteral.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the imported public `Request` alias local-literal field-read `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another imported public-type / local-literal proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModRequestAliasLiteral.vj`

- Latest execution follow-up (2026-06-30, mod type-export fail-fast proof path):
  - `tests/express/testModTypeExports.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the `express/mod` public type-export field-access proof path fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another imported public-type / field-access `VJ Language C++ source-layer root cause` quick-gate regression honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModTypeExports.vj`

- Latest execution follow-up (2026-06-30, namespace direct-return fail-fast proof path):
  - `tests/express/testRouterNamespaceDirectReturn.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the namespace-import direct-return wrapper `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another router merge / imported-function proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterNamespaceDirectReturn.vj`

- Latest execution follow-up (2026-06-30, basic-auth middleware fail-fast proof path):
  - `tests/express/testBasicAuthMiddleware.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the Basic Auth middleware factory quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another middleware proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testBasicAuthMiddleware.vj`

- Latest execution follow-up (2026-06-30, mounted-router error-middleware fail-fast proof path):
  - `tests/express/testNestedRouterErrorMiddleware.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the mounted-router error-middleware prefix-scope quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the mounted-router typed error-middleware proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterErrorMiddleware.vj`

- Latest execution follow-up (2026-06-30, middleware public-chain fail-fast proof path):
  - `tests/express/testMiddlewarePublicChainContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the typed middleware-chain public helper quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the public middleware-chain delegation proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewarePublicChainContract.vj`

- Latest execution follow-up (2026-06-30, middleware error propagation fail-fast proof path):
  - `tests/express/testMiddlewareErrorPropagation.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the app/router typed middleware-error quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the explicit middleware-error pipeline proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareErrorPropagation.vj`

- Latest execution follow-up (2026-06-30, request route-path fail-fast proof path):
  - `tests/express/testRequestRoutePathContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the canonical matched-route-path quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the typed `req.route_path` / `req.route.*` dispatch proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequestRoutePathContract.vj`

- Latest execution follow-up (2026-06-30, imported direct-return rebuild fail-fast proof path):
  - `tests/express/testAppRebuildWithImportedDirectReturn.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the imported wrapper / merged-router rebuild `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another imported router/runtime rebuild proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppRebuildWithImportedDirectReturn.vj`

- Latest execution follow-up (2026-06-30, imported router-merge rebuild fail-fast proof path):
  - `tests/express/testAppRebuildWithRouterAndImportedMerges.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the imported router-merge rebuild `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another imported router/runtime rebuild proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppRebuildWithRouterAndImportedMerges.vj`

- Latest execution follow-up (2026-06-30, empty-array callable fail-fast proof path):
  - `tests/misc/testEmptyArrayPushFunctionPreservesCallable.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the fresh-empty-array function push `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another function-value container proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testEmptyArrayPushFunctionPreservesCallable.vj`

- Latest execution follow-up (2026-06-30, variadic callback fail-fast proof path):
  - `tests/misc/testVariadicCallbackContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the variadic callback function-type/runtime `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another variadic callback proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testVariadicCallbackContract.vj`

- Latest execution follow-up (2026-06-30, cross-module fn-struct fail-fast proof path):
  - `tests/misc/testCrossModuleFn.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the imported function-field / nested-container callback `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another cross-module function-value proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testCrossModuleFn.vj`

- Latest execution follow-up (2026-06-30, named variadic dispatch fail-fast proof path):
  - `tests/express/testDispatchNamedVariadicContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the named `_call_handler(...)` variadic-dispatch `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the VM/dispatch variadic-signature proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDispatchNamedVariadicContract.vj`

- Latest execution follow-up (2026-06-30, loop string-concat fail-fast proof path):
  - `tests/bugs/testStringLoopConcat.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the repeated `string.str(...)` loop-concat `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
  - this keeps another pure language/runtime loop-string proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testStringLoopConcat.vj`

- Latest execution follow-up (2026-06-30, any-array struct string-field fail-fast proof path):
  - `tests/bugs/testAnyStructStringFieldRoundtrip.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the `_array_get_at(...)` any-array struct/string-field `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
  - this keeps another typed array-element recovery proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testAnyStructStringFieldRoundtrip.vj`

- Latest execution follow-up (2026-06-30, native JSON value fail-fast proof path):
  - `tests/bugs/testJsonNativeValuesRegression.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the native JSON object/array/path/clone/merge/remove `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
  - this keeps another language/runtime JSON proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonNativeValuesRegression.vj`

- Latest execution follow-up (2026-06-30, named callback-argument fail-fast proof path):
  - `tests/bugs/testNamedFunctionAsCallbackArg.vj` now uses a hard `assert(...)` check with a standard `main() -> int` entrypoint, so the direct named-function callback-argument `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another callback-dispatch proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testNamedFunctionAsCallbackArg.vj`

- Latest execution follow-up (2026-06-30, simple imported-struct fail-fast proof path):
  - `tests/bugs/testSimpleStruct.vj` now uses a hard `assert(...)` check with a standard `main() -> int` entrypoint, so the imported simple-struct field-access `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another cross-module struct-field proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testSimpleStruct.vj`

- Latest execution follow-up (2026-06-30, struct-size imported-field fail-fast proof path):
  - `tests/bugs/testStructSizes.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the imported small/medium/large struct-size field-access `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps another imported-struct layout proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testStructSizes.vj`

- Latest execution follow-up (2026-06-30, function-arg-through-array fail-fast proof path):
  - `tests/bugs/testFuncArgThroughArray.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the function-value-through-struct-held-array `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
  - this keeps another function-value container proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testFuncArgThroughArray.vj`

- Latest execution follow-up (2026-06-30, JSON struct-field fail-fast proof path):
  - `tests/bugs/testJsonStructFieldsRegression.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the historical JSON struct-field `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
  - this keeps another language-level JSON/struct proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonStructFieldsRegression.vj`

- Latest execution follow-up (2026-06-30, named-dispatch private-handler fail-fast proof path):
  - `tests/bugs/testCallHandlerPrivateFunctionGate.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the `_call_handler(...)` exported-only gate on the `src/vm/vm_stdlib_dispatch.cpp` path fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
  - this keeps another named-dispatch `VJ Language C++ source-layer root cause` quick-gate proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testCallHandlerPrivateFunctionGate.vj`

- Latest execution follow-up (2026-06-30, router-heavy route-builder fail-fast proof path):
  - `tests/bugs/testFuncStruct.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, and it now covers the natural cross-module function-struct contract directly: plain struct fields, sibling payload fields, locally created function fields, library-created function fields, and multi-function-field structs all fail fast on the first mismatch instead of relying on `[PASS]/[FAIL]` print output.
  - this keeps one more `VJ Language C++ source-layer root cause` quick-gate proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testFuncStruct.vj`

- Latest execution follow-up (2026-06-30, router-heavy route-builder fail-fast proof path):
  - `tests/express/testRouterRouteBuilderContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the router-heavy stdlib quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the router-heavy proof path honest on the default focused regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterRouteBuilderContract.vj`

- Latest execution follow-up (2026-06-28, VM struct-loop regression promotion):
  - `tests/bugs/testVmStructLoopRegression.vj` now covers the natural struct-field loop-condition path directly, without the old local-variable workaround shape from the debug repro.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats that regression in the Week 15 stress batch so the loop-field contract participates in repeat-run evidence instead of staying as a one-off debug repro.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testVmStructLoopRegression.vj`
    - `zig build test-w15-backend-stress`

- Latest execution follow-up (2026-06-28, transitive imported getter regression promotion):
  - `tests/bugs/testJsonTransitiveImportedGetters.vj` now covers the natural transitive JSON getter helper path directly instead of leaving that shape only under `tests/debug/`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats that regression in the Week 15 stress batch so the imported-helper contract participates in repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonTransitiveImportedGetters.vj`
    - `zig build test-w15-backend-stress`

- Latest execution follow-up (2026-06-28, cross-module void-return regression promotion):
  - `tests/bugs/testVoidReturnCrossModule.vj` now covers the natural cross-module void-return path directly, so the old debug repro is no longer the only regression evidence for `OP_RETURN_VOID` preserving module context.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats that regression in the Week 15 stress batch so the void-return contract participates in repeat-run evidence instead of only the one-pass debug run.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testVoidReturnCrossModule.vj`
    - `zig build test-w15-backend-stress`

- Latest execution follow-up (2026-06-28, param-handler natural-contract conversion):
  - `tests/express/testParamHandlerRuntimeIgnoresCompatJson.vj` now exercises the mounted param-handler path directly instead of clearing the compatibility JSON mirror first.
  - this keeps the param-handler runtime regression on the natural router contract and removes the workaround-shaped setup from the test body.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testParamHandlerRuntimeIgnoresCompatJson.vj`

- Latest execution follow-up (2026-06-30, param-handler typed-contract fail-fast proof path):
  - `tests/express/testParamHandlerRuntimeIgnoresCompatJson.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the mounted param-handler typed-contract quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the natural typed router-state proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testParamHandlerRuntimeIgnoresCompatJson.vj`

- Latest execution follow-up (2026-06-28, middleware runtime natural-contract conversion):
  - `tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj` now asserts the typed middleware and error-middleware path directly instead of clearing compatibility mirrors.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats that regression in the Week 15 stress batch, so the natural middleware/runtime contract participates in repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj`
    - `zig build test-w15-backend-stress`

- Latest execution follow-up (2026-06-28, router compat-helper cleanup):
  - `stdlib/express/router.vj` no longer carries the dead compatibility helper pair `extract_param_names*` / `json_array_contains`; the remaining path-param flow stays on the typed `pathExtractParams(...)` surface.
  - `tests/express/testDirectHandlers.vj` still covers route matching and typed parameter extraction, so this cleanup stays on the real router path instead of a workaround path.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDirectHandlers.vj`

- Latest execution follow-up (2026-06-28, stdlib compat-mount audit closure):
  - `stdlib/express/router.vj` no longer exports the dead `stripCompatMountMetadata(...)` helper; router mount and route helpers now stay on the canonical typed surface only.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModCanonicalRouterExports.vj`
    - `zig build test-w15-backend`

- Latest execution follow-up (2026-06-28, multi-route router caveat closure):
  - `tests/express/testRouterImportedMultiRoute.vj` now covers an imported helper returning a multi-route child router, then mounting and dispatching both routes through `appUseRouter(...)`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats that regression in the Week 15 stress batch so the imported multi-route router flow participates in repeat-run evidence instead of only the one-pass quick scan.
  - this closes the remaining multi-route router caveat item without adding compatibility behavior or widening `express/mod`.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterImportedMultiRoute.vj`
    - `zig build test-w15-backend-stress`

- Latest execution follow-up (2026-06-28, imported multi-route router return coverage):
  - `tests/express/testRouterImportedMultiRoute.vj` now covers an imported helper returning a multi-route child router, then mounting and dispatching both routes through `appUseRouter(...)`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats that regression in the Week 15 stress batch so the imported multi-route router flow participates in repeat-run evidence instead of only the one-pass quick scan.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterImportedMultiRoute.vj`
    - `zig build test-w15-backend-stress`

- Latest execution follow-up (2026-06-27, template locals integration repeat-run coverage):
  - `tests/express/testTemplateLocalsIntegration.vj` now imports `createApp(...)`, `getAppLocal(...)`, and `setAppLocal(...)` from `express/app`, and `setLocal(...)` from `express/response`, instead of relying on removed `express/mod` re-exports.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testTemplateLocalsIntegration.vj` in the Week 15 stress batch, so template locals precedence participates in repeat-run evidence instead of only the one-pass quick scan.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateLocalsIntegration.vj`
    - `zig build test-w15-backend-stress`

- Latest execution follow-up (2026-06-28, request-body contract repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testRequestBodyValueContract.vj` in the Week 15 stress batch, so the owning-module request body contract participates in repeat-run evidence instead of only the one-pass owning-module regression.
  - this keeps the request-body value surface on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequestBodyValueContract.vj`
    - `zig build test-w15-backend-stress`

- Latest execution follow-up (2026-06-30, route-record local binding fail-fast proof path):
  - `tests/express/testRouterRecordLocalBindingContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the imported route-record local-binding quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - this keeps the imported route-record struct-shape proof path honest on the default focused-regression lane without needing repeat-run evidence in the current turn.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterRecordLocalBindingContract.vj`

- Latest execution follow-up (2026-06-27, nested-router base-url repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testNestedRouterBaseurlContract.vj` in the Week 15 stress batch, so the mounted/nested base-url contract participates in repeat-run evidence instead of only the one-pass quick scan.
  - this keeps the nested-router base-url regression on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterBaseurlContract.vj`
    - `zig build test-w15-backend-stress`

- Latest execution follow-up (2026-06-27, route-record local binding repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testRouterRecordLocalBindingContract.vj` in the Week 15 stress batch, so the imported route-record local-binding contract participates in repeat-run evidence instead of only the one-pass quick scan.
  - this keeps the imported struct-shape regression on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`

- Working tree check: `tests/express/testUrlencodedBodyParserMiddleware.vj` now uses owning-module imports for `getBodyValue(...)` and `urlencodedBodyParser(...)`, and the Week 15 stress batch repeats it for repeat-run evidence in this cycle.
- Latest execution follow-up (2026-06-27, imported middleware merge repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testAppImportedMiddlewareMerge.vj` in the Week 15 stress batch, so the imported middleware merge flow participates in repeat-run evidence instead of only the one-pass quick scan.
  - this keeps the app/module/import merge path on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppImportedMiddlewareMerge.vj`
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, app rebuild with imported middleware merge repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testAppRebuildWithImportedMiddlewareMerge.vj` in the Week 15 stress batch, so the app rebuild plus imported middleware merge flow participates in repeat-run evidence instead of only the one-pass quick scan.
  - this keeps the rebuild/merge path on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppRebuildWithImportedMiddlewareMerge.vj`
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, urlencoded body-parser repeat-run coverage):
  - `tests/express/testUrlencodedBodyParserMiddleware.vj` now imports `getBodyValue(...)` from `express/request` and `urlencodedBodyParser(...)` from `express/middleware`, instead of expecting those helpers from `express/mod`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testUrlencodedBodyParserMiddleware.vj` in the Week 15 stress batch, so the URL-encoded middleware body contract participates in repeat-run evidence.
  - the direct request precondition now asserts the raw body stays null before middleware runs, which keeps the test aligned with the actual middleware contract instead of assuming parsed state too early.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testUrlencodedBodyParserMiddleware.vj`
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, JSON sibling export repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/bugs/testJsonSiblingExports.vj` in the Week 15 stress batch, so the sibling-export JSON import path participates in repeat-run evidence instead of only the one-pass debug run.
  - this keeps another historical JSON repro on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonSiblingExports.vj`
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, JSON body-parser middleware repeat-run coverage):
  - `tests/express/testJsonBodyParserMiddleware.vj` now imports `getJsonBodyValue(...)` from `express/request` and `jsonBodyParser(...)` from `express/middleware`, instead of expecting those helpers from `express/mod`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testJsonBodyParserMiddleware.vj` in the Week 15 stress batch, so the middleware body-value contract participates in repeat-run evidence.
  - this closes the middleware surface regression evidence for the current cycle without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonBodyParserMiddleware.vj`
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, JSON struct-field debug repro promotion):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/bugs/testJsonStructFieldsRegression.vj` in the Week 15 stress batch so the historical JSON struct-field crash repro participates in repeat-run evidence.
  - this keeps the language-level JSON struct-field regression on the stress path without adding compatibility behavior or widening `express/mod`.
  - Regression evidence:
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-28, JSON array-set regression promotion):
  - `tests/bugs/testJsonArraySetRegression.vj` now covers the natural `json.arraySet(...)` contract directly instead of leaving that shape only under `tests/debug/`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted bug regression in the Week 15 stress batch so the array-set path participates in repeat-run evidence as a stable regression.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonArraySetRegression.vj`
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, function-array callable repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/bugs/testFunctionArrayCallbackArg.vj` in the Week 15 stress batch, so the function-array callable inference repro participates in repeat-run evidence instead of only the one-pass debug run.
  - this keeps the callable-container regression on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testFunctionArrayCallbackArg.vj`
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-28, function-array repush repeat-run coverage):
  - `tests/bugs/testFuncArrayRepushCall.vj` now covers the natural function repush/copy path directly instead of leaving that shape only under `tests/debug/`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 stress batch so the repush/copy contract participates in repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testFuncArrayRepushCall.vj`
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, canonical router export repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testModCanonicalRouterExports.vj` in the Week 15 stress batch so the canonical router export surface participates in repeat-run evidence.
  - this keeps the Router mini-app aggregate path honest without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, body parser example ownership sync):
  - `examples/express/bodyParserExample.vj` now imports `getBodyValue(...)` and `getHeader(...)` from `express/request`, `postRouteWithNextMiddleware(...)` and `useGlobalMiddleware(...)` from `express/appRoutes`, `run(...)` from `express/appServer`, and `sendJson(...)` from `express/response`, instead of teaching those helpers through `express/mod`.
  - this keeps the public example aligned with the tiny-entrypoint rule: `express/mod` stays the onboarding facade, while route registration, request body inspection, JSON response ownership, and server startup stay on their owning modules.
  - Regression evidence:
    - `zig build vjc -- --check examples/express/bodyParserExample.vj`
- Latest execution follow-up (2026-06-27, mounted-router repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testMountedRouterExample.vj` in the Week 15 stress batch so the mounted-router example participates in repeat-run evidence instead of only the quick batch's auto-discovered pass.
  - this closes the mounted-router quick/stress gate item without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, router-heavy repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testRouterRouteBuilderContract.vj` in the Week 15 stress batch so the router-heavy stdlib flow participates in repeat-run evidence instead of only the quick batch's auto-discovered pass.
  - this closes the router-heavy repeat-run item without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, app route-builder repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testAppRouteBuilderContract.vj` in the Week 15 stress batch so the app route-builder contract participates in repeat-run evidence instead of only the quick batch's auto-discovered pass.
  - this keeps the app route-builder surface on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, type-export repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testModTypeExports.vj` in the Week 15 stress batch so canonical public alias field-access evidence participates in repeat-run validation alongside the other imported-symbol surfaces.
  - this keeps the aggregate public type-export contract on the repeat-run path without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`
- Latest execution follow-up (2026-06-27, request-field example ownership sync):
  - `examples/express/requestFieldContractExample.vj` now imports `createApp(...)` from `express/app`, `postRoute(...)` from `express/appRoutes`, request helpers from `express/request`, and `sendJson(...)` from `express/response` instead of teaching them through `express/mod`.
  - this keeps the public example aligned with the tiny-entrypoint rule: `express/mod` stays the onboarding facade, while app construction, route registration, request field access, and JSON response ownership stay on the owning modules.
  - Regression evidence:
    - `zig build vjc -- --check examples/express/requestFieldContractExample.vj`
- Latest execution follow-up (2026-06-27, health readiness example ownership sync):
  - `examples/express/healthReadiness.vj` now imports `createApp(...)` from `express/app`, `getRoute(...)` and `postRoute(...)` from `express/appRoutes`, `getQuery(...)` from `express/request`, `sendJson(...)` and `setStatus(...)` from `express/response`, and `run(...)` from `express/appServer` instead of teaching those helpers through `express/mod`.
  - this keeps the public readiness example aligned with the tiny-entrypoint rule: `express/mod` stays thin, while app construction, route registration, query access, response mutation, and lifecycle ownership stay on the owning modules.
  - Regression evidence:
    - `zig build vjc -- --check examples/express/healthReadiness.vj`
- Latest execution follow-up (2026-06-27, middleware example ownership sync):
  - `examples/express/middleware.vj` now imports `enableCors(...)`, `getRoute(...)`, `getRouteWithNextMiddleware(...)`, and `useGlobalMiddleware(...)` from `express/appRoutes`, `getHeader(...)` from `express/request`, `sendHtml(...)`, `sendJson(...)`, and `setStatus(...)` from `express/response`, and `run(...)` from `express/appServer` instead of teaching those helpers through `express/mod`.
  - this keeps the public example aligned with the tiny-entrypoint rule: `express/mod` stays the onboarding facade, while middleware-domain and response-lifecycle helpers stay on their owning modules.
  - Regression evidence:
    - `zig build vjc -- --check examples/express/middleware.vj`
- Latest execution follow-up (2026-06-27, todo API example ownership sync):
  - `examples/express/todoApi.vj` now imports `getBodyValue(...)`, `getParam(...)`, and `getQuery(...)` from `express/request`, `sendJson(...)` and `setStatus(...)` from `express/response`, and `run(...)` from `express/appServer` instead of teaching those helpers through `express/mod`.
  - this keeps the public CRUD example aligned with the tiny-entrypoint rule: `express/mod` stays the onboarding facade, while request-body inspection, request params, response ownership, and server startup stay on their owning modules.
  - the new regression `tests/express/testTodoApiExample.vj` keeps the realistic CRUD flow covered directly so the public example is not just documentation-only.
  - Regression evidence:
    - `zig build vjc -- --check examples/express/todoApi.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTodoApiExample.vj`
- Latest execution follow-up (2026-06-27, todo API repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testTodoApiExample.vj` in the Week 15 stress batch so the realistic CRUD app flow participates in repeat-run evidence.
  - this keeps the real app validation path on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`
- Interaction checkpoint (2026-06-25, implementation-status sync pass):
  - `git status` is clean; no pending local edits were found.
  - current stage path remains: language/runtime first, framework freeze second, no compatibility-first workaround accepted.
  - architecture comparison continues to stay aligned with Node Express philosophy: tiny onboarding facade, explicit middleware chain ownership, lower runtime owns response lifecycle semantics.
  - no reopen of this checkpoint was made from implementation deltas because this pass is documentation/state sync only.
- Latest execution follow-up (2026-06-27, aggregate route-middleware facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `getRouteWithMiddleware(...)` or `postRouteWithMiddleware(...)`.
  - route-level middleware stays on `express/appRoutes`, which keeps the aggregate onboarding surface thinner and leaves the owning-module helper boundary explicit.
  - `stdlib/express/README.md` now states that `routeGetWithMiddleware(...)` and `routePostWithMiddleware(...)` stay on `express/appRoutes`.
  - Regression evidence:
    - `tests/express/testModAggregateSurface.vj`
- Latest execution follow-up (2026-06-27, boolean app-settings facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `enable(...)`, `disable(...)`, `enabled(...)`, or `disabled(...)`.
  - boolean app-settings helpers stay on `express/app`, which keeps the aggregate onboarding surface thinner and leaves typed settings ownership with the app module.
  - `stdlib/express/README.md`, `docs/express/vj-express-framework.md`, and `docs/express/node-express-gap-audit.md` now describe the boolean settings helpers as app-owned.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testModAppBooleanSettingsContract.vj` in the Week 15 stress batch so the app-settings contract participates in repeat-run evidence instead of only the quick scan.
  - Regression evidence:
    - `tests/express/testModAppBooleanSettingsContract.vj`
- Latest execution follow-up (2026-06-27, OPTIONS route-middleware facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `optionsRouteWithMiddleware(...)`.
  - OPTIONS route-local middleware stays on `express/appRoutes`, which keeps the aggregate onboarding surface a little thinner and leaves the owning-module helper boundary explicit.
  - `stdlib/express/README.md` now states that `optionsRouteWithMiddleware(...)` stays on `express/appRoutes`.
  - Regression evidence:
    - `tests/express/testRouteLevelMiddleware.vj`
- Aggregate facade scan result from this pass:
  - `express/mod` does not expose `response`, `view`, or `render` as first-path helper ownership.
  - Helper-level request/response operations remain in lower modules (`express/appServer`, `express/response`, `express/responseCore`, `express/request`).
- Latest execution follow-up (2026-06-27, aggregate route-builder binding repair):
  - `stdlib/express/mod.vj` now imports `postRouteWithMiddleware(...)` from `express/appRoutes` again, so the aggregate route-builder surface compiles cleanly instead of carrying a stale missing alias binding.
  - Regression evidence:
    - `tests/express/testAppRouteBuilderContract.vj`
- Latest execution follow-up (2026-06-27, router route-middleware facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `routerRouteGetWithMiddleware(...)`, `routerRoutePostWithMiddleware(...)`, or `routerRouteDeleteWithMiddleware(...)`.
  - router-local middleware stays on `express/router`, which keeps the aggregate onboarding surface thinner and leaves the owning-module helper boundary explicit.
  - `stdlib/express/README.md` now states that the router-side `*WithMiddleware(...)` helpers stay on `express/router`.
  - Regression evidence:
    - `tests/express/testRouterRouteBuilderContract.vj`
- Language-first rule remains unchanged:
  - if a gap appears in this facade scan, first fix it in compiler/VM/runtime substrate or framework runtime ownership.
  - keep framework-surface cleanup to explicit deltas only after runtime semantics are proven.
- Latest compare against Node Express architecture:
  - current ownership still matches: app/router/middleware is the tiny onboarding layer, while response lifecycle/error/write is owned by lower runtime.
  - no new facade workaround was introduced in this pass.
  - remaining non-language workaround work should be around release evidence and API tiering, after finishing async/promise-like error propagation semantics on the runtime lane.
- README surface sync from this turn:
  - `stdlib/express/README.md` now keeps `sendText(...)`, `sendJson(...)`, and `setStatus(...)` on `express/response` instead of implying they are part of the `express/mod` first-path list.
  - this matches the thin aggregate facade shape already enforced by `express/mod` and keeps the documented onboarding surface honest.
- [x] Latest execution follow-up (2026-06-27, route-post middleware facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `routePostWithMiddleware(...)`.
  - POST route-local middleware stays on `express/appRoutes`, which keeps the aggregate onboarding surface thinner and leaves the owning-module helper boundary explicit.
  - `stdlib/express/README.md` now states that `routePostWithMiddleware(...)` stays on `express/appRoutes`.
  - Regression evidence:
    - `tests/express/testAppRouteBuilderContract.vj`

- [x] Latest execution follow-up (2026-06-27, route-get middleware facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `routeGetWithMiddleware(...)`.
  - GET route-local middleware stays on `express/appRoutes`, which keeps the aggregate onboarding surface thinner and leaves the owning-module helper boundary explicit.
  - `stdlib/express/README.md` now states that `routeGetWithMiddleware(...)` stays on `express/appRoutes`.
  - Regression evidence:
    - `tests/express/testAppRouteBuilderContract.vj`

- [x] Latest execution follow-up (2026-06-27, route-put middleware facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `routePutWithMiddleware(...)`.
  - route-local PUT middleware stays on `express/appRoutes`, which keeps the aggregate onboarding surface thinner and leaves the owning-module helper boundary explicit.
  - `stdlib/express/README.md` now states that `routePutWithMiddleware(...)` stays on `express/appRoutes`.
  - Regression evidence:
    - `tests/express/testAppRouteBuilderContract.vj`

- [x] Latest execution follow-up (2026-06-27, router PUT middleware facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `routerRoutePutWithMiddleware(...)`.
  - put-specific router middleware stays on `express/router`, which keeps the aggregate onboarding surface thinner and leaves the owning-module helper boundary explicit.
  - `docs/express/vj-express-framework.md` now states that `routerRoutePutWithMiddleware(...)` stays on `express/router`.
  - Regression evidence:
    - `tests/express/testRouterRouteBuilderContract.vj`

- [x] Latest execution follow-up (2026-06-27, router HEAD facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `routerRouteHead(...)`.
  - `stdlib/express/router.vj` now prefers an explicit `HEAD` route over the `GET` fallback when both exist for the same path, so the owning-module helper boundary and the dispatch precedence now agree.
  - Regression evidence:
    - `tests/express/testRouterRouteBuilderContract.vj`

- Latest execution follow-up (2026-06-25, async contract lane):
  - the residual Express gap most consistent with Node Express semantics is still async/promise-like failure propagation and public `next(err)` continuity.
  - this is a language/runtime-lane issue, not a facade patch, so framework-only changes should pause until that lane is fixed or explicitly downgraded.
  - the objective remains unchanged: sellable GA path is blocked more by runtime contract certainty than by thin API wording.

- Latest execution follow-up (2026-06-26, send-alias demotion lane):
  - `stdlib/express/response.vj` no longer exports the `send(...)` alias.
  - the canonical text response helpers stay on `sendText(...)` and `sendJson(...)`, which keeps the public response facade smaller and avoids carrying a redundant shorthand alongside the owning send primitive.
  - `stdlib/express/README.md` now documents the canonical `sendText(...)` entrypoint without the removed alias.

- Latest execution follow-up (2026-06-26, request-helper boundary trim):
  - `stdlib/express/mod.vj` no longer re-exports `isContentType(...)`.
  - content-type matching stays on `express/request`, which keeps the aggregate onboarding surface slightly thinner and leaves request parsing helpers with their owning module.
  - `stdlib/express/README.md` now reflects the narrower aggregate request-accessor boundary.
  - Regression evidence:
    - `tests/express/testRequest.vj`
    - `tests/express/testModAggregateSurface.vj`

- Latest execution follow-up (2026-06-26, route middleware alias trim):
  - `stdlib/express/mod.vj` no longer re-exports the redundant `*WithNextMiddleware(...)` route-builder aliases.
  - the aggregate facade now keeps the shorter `*WithMiddleware(...)` naming for the explicit `next()` callback shape, while array-form `*WithNextMiddlewares(...)` helpers remain on the owning route modules.
  - `stdlib/express/README.md` now reflects the single canonical route-middleware name on the GA onboarding surface.
  - Regression evidence:
    - `tests/express/testAppRouteBuilderContract.vj`
    - `tests/express/testRouterRouteBuilderContract.vj`

- Latest execution follow-up (2026-06-27, all-method middleware ownership trim):
  - `stdlib/express/mod.vj` no longer re-exports `routeAllWithMiddleware(...)`.
  - grouped `*` route middleware stays on `express/appRoutes`, which keeps the aggregate facade a little closer to the tiny-entrypoint shape and leaves the all-method middleware helper with its owning module.
  - `stdlib/express/README.md` now names `routeAllWithMiddleware(...)` as an owning-module helper instead of implying it belongs on the GA aggregate path.
  - Regression evidence:
    - `tests/express/testAppRouteBuilderContract.vj`

- Latest execution follow-up (2026-06-27, route-options facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `routeOptions(...)`.
  - OPTIONS route registration stays on `express/appRoutes`, which keeps the aggregate onboarding surface thinner and leaves the owning-module helper boundary explicit.
  - `stdlib/express/README.md`, `docs/express/vj-express-framework.md`, and `docs/stages/stage9c-express-commercial-readiness.md` now describe `routeOptions(...)` as appRoutes-owned.
  - Regression evidence:
    - `tests/express/testAppRouteBuilderContract.vj`

- Latest execution follow-up (2026-06-27, route-all aggregate wiring repair):
  - `stdlib/express/mod.vj` now imports the owning `routeAll(...)` helper from `express/appRoutes` instead of leaving the public aggregate entrypoint with a stale internal call target.
  - `tests/express/testAppRouteBuilderContract.vj` now exercises `routeAll(...)` through `express/mod`, so the GA-facing route-builder surface is covered by a real regression instead of an unused export stub.
  - Regression evidence:
    - `tests/express/testAppRouteBuilderContract.vj`

- Latest execution follow-up (2026-06-27, router-all aggregate demotion):
  - `stdlib/express/mod.vj` no longer re-exports `routerRouteAll(...)`.
  - router-wide `*` route registration stays on `express/router`, which keeps the aggregate onboarding surface a little closer to the tiny-entrypoint shape while leaving the grouped builder with its owning module.
  - `stdlib/express/README.md` now points `routerRouteAll(...)` at `express/router` instead of implying it belongs on the aggregate facade.
  - Regression evidence:
    - `tests/express/testRouterRouteBuilderContract.vj`

- Latest execution follow-up (2026-06-27, router PATCH middleware facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `routerRoutePatchWithMiddleware(...)`.
  - PATCH route-local middleware stays on `express/router`, which keeps the aggregate onboarding surface thinner and leaves the owning-module helper boundary explicit.
  - `stdlib/express/README.md` now names `routerRoutePatchWithMiddleware(...)` as an owning-module helper instead of implying it belongs on `express/mod`.
  - Regression evidence:
    - `tests/express/testRouterRouteBuilderContract.vj`

- Latest execution follow-up (2026-06-27, routeAll facade demotion):
  - `stdlib/express/mod.vj` no longer re-exports `routeAll(...)`.
  - grouped `*` route registration stays on `express/appRoutes`, which keeps the aggregate onboarding surface closer to the tiny-entrypoint shape and removes a stale surface split between `express/mod` and its owning route-builder module.
  - `stdlib/express/README.md` now points `routeAll(...)` at `express/appRoutes` instead of implying it belongs on the aggregate facade.
  - Regression evidence:
    - `tests/express/testAppRouteBuilderContract.vj`

- Latest execution follow-up (2026-06-27, HEAD route-local middleware facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `headRouteWithMiddleware(...)`.
  - HEAD route-local middleware stays on `express/appRoutes`, which keeps the aggregate onboarding surface thinner and leaves the owning-module helper boundary explicit.
  - `stdlib/express/README.md` now names `headRouteWithMiddleware(...)` as an owning-module helper instead of implying it belongs on `express/mod`.
  - Regression evidence:
    - `tests/express/testAppRouteBuilderContract.vj`

- Latest execution follow-up (2026-06-27, DELETE/PATCH route-middleware facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `routeDeleteWithMiddleware(...)` or `routePatchWithMiddleware(...)`.
  - DELETE/PATCH route-local middleware stays on `express/appRoutes`, which keeps the aggregate onboarding surface closer to the tiny-entrypoint shape and leaves those helpers with their owning route-builder module.
  - `stdlib/express/README.md` now states that `routeDeleteWithMiddleware(...)` and `routePatchWithMiddleware(...)` stay on `express/appRoutes`.
  - Regression evidence:
    - `tests/express/testAppRouteBuilderContract.vj`

- Latest execution follow-up (2026-06-26, router error helper boundary trim):
  - `stdlib/express/mod.vj` no longer re-exports `routerUseErrorMiddleware(...)`.
  - router-local error middleware stays on `express/router`, which keeps the aggregate onboarding surface smaller and leaves the explicit error lifecycle boundary with its owning module.
  - `stdlib/express/README.md` now points the canonical router mini-app surface at `express/router` for router-local error middleware.
  - Regression evidence:
    - `tests/express/testModAggregateSurface.vj`

- Latest execution follow-up (2026-06-26, param-handler boundary trim):
  - `stdlib/express/mod.vj` no longer re-exports `setParamHandler(...)`.
  - param-handler registration stays on `express/router`, which keeps the aggregate onboarding surface smaller and leaves router-core param ownership with the owning module.
  - `stdlib/express/README.md` and `docs/express/vj-express-framework.md` now point the router mini-app surface at `express/router` for param-handler registration.
  - Regression evidence:
    - `tests/express/testModCanonicalRouterExports.vj`
    - `tests/express/testModAggregateSurface.vj`

- Latest execution follow-up (2026-06-26, tail-call frame reuse lane):
  - `src/vm/interpreter.cpp` now reuses tail-call frames with the same user-argument slot layout as ordinary calls, so terminal middleware calls like `next()` no longer trample caller-visible request state.
  - cross-module tail calls now fall back to the ordinary call path, because the middleware continuation lives in `appServer` while the body-parser helpers live in `express/middleware`; that keeps the caller frame stable instead of forcing a risky frame-reuse path across modules.
  - this is a language/runtime-lane fix, not an Express compatibility shim; it keeps the `req.body_value` contract intact across middleware pipelines instead of letting the tail-call path corrupt it.
  - regression evidence pending in the Express middleware surface tests for the current cycle.

- Latest execution follow-up (2026-06-26, aggregate facade contract trim):
  - `tests/express/testModAggregateSurface.vj` now keeps the aggregate surface focused on supported GA-facing middleware behavior instead of asserting direct-call body value mutation on parser helpers.
  - the dedicated middleware regression owns the body-value contract; the aggregate surface only checks that the body parsers call `next()` and that the public facade stays aligned with the tiny Express-style entrypoint.
  - this keeps the stage boundary honest: middleware semantics are verified where the pipeline is real, while the facade test stays about onboarding shape and not unsupported helper invocation.

- Latest execution follow-up (2026-06-26, server-handle façade trim):
  - `stdlib/express/mod.vj` no longer re-exports `ServerHandle`.
  - explicit lifecycle ownership stays on `express/appServer`, which keeps the aggregate onboarding surface smaller and leaves blocking or typed lifecycle control on the owning module.
  - `tests/express/testModAggregateSurface.vj` still verifies the GA onboarding path through `listen(...)`, while explicit lifecycle tests continue to own the `ServerHandle` contract on `express/appServer`.

- Latest execution follow-up (2026-06-26, cache-helper demotion lane):
  - `stdlib/express/response.vj` no longer exports `setCache(...)`.
  - cache-control shaping stays on `express/response` through the explicit `setCacheControl(...)` helper, which keeps the response facade a bit closer to the tiny-entrypoint philosophy instead of promoting shorthand sugar.
  - `tests/express/testModAggregateSurface.vj` now imports `setCacheControl(...)` from the owning response module instead of relying on the shorthand cache helper.

- Latest execution follow-up (2026-06-26, cookie-helper demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `defaultCookieOptions(...)`, `setCookieWithOptions(...)`, or `clearCookie(...)`.
  - cookie option ownership stays on `express/response`, so the aggregate surface keeps the first-path onboarding contract small and obvious.
  - the basic `setCookie(...)` action also stays on `express/response`, which keeps the GA-facing module smaller and leaves all cookie response behavior with the owning module.

- Latest execution follow-up (2026-06-26, cookie-options type demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `CookieOptions`.
  - the typed cookie policy contract stays on `express/response`, which keeps the aggregate surface from pulling cookie-serialization details into the first-path onboarding module.

- Latest execution follow-up (2026-06-26, links-helper demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `links(...)`.
  - `links(...)` stays on `express/response`, which keeps the GA-facing `express/mod` surface smaller and more obviously aligned with Node Express's tiny-entrypoint design.
  - `tests/express/testModAggregateSurface.vj` now imports `links(...)` from the owning response module instead of treating the aggregate facade as the source of every response helper.

- Latest execution follow-up (2026-06-26, attachment-helper demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `attachment(...)`.
  - attachment/disposition shaping stays on `express/response`, which keeps file-download response behavior out of the first-path onboarding surface.
  - `tests/express/testModAggregateSurface.vj` now imports `attachment(...)` from the owning response module so the helper ownership matches the exercised code path.

- Latest execution follow-up (2026-06-26, response-header observer demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports the response header getter.
  - response-header inspection stays on `express/response`, so the aggregate façade remains a small onboarding entry rather than a full response observation toolkit.
  - `tests/express/testModAggregateSurface.vj` now imports the header reader from the owning response module under the local `responseHeader` alias.

- Latest execution follow-up (2026-06-26, headers-sent observer demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `headersSent(...)`.
  - send-state observation stays on `express/response`, keeping the public aggregate entrypoint focused on request/route composition and basic response mutation.
  - `tests/express/testModAggregateSurface.vj` now imports `headersSent(...)` from the owning response module so the contract remains verified without expanding the facade.

- Latest execution follow-up (2026-06-26, redirect helper demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `redirect(...)` or `redirectTo(...)`.
  - redirect behavior stays on `express/response`, which keeps the aggregate façade aligned with the tiny Node Express entrypoint contract instead of hoarding response-flow helpers.
  - `tests/express/testModAggregateSurface.vj` now imports `redirect(...)` from the owning response module so the route redirect behavior stays covered.

- Latest execution follow-up (2026-06-26, location helper demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `setLocation(...)`.
  - location header shaping stays on `express/response`, which keeps the first-path onboarding surface smaller and leaves response-flow details in the owning module.
  - `tests/express/testModAggregateSurface.vj` now imports `setLocation(...)` from the owning response module so the behavior stays covered without expanding the facade.

- Latest execution follow-up (2026-06-26, status helper demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `setStatus(...)`.
  - response status mutation stays on `express/response`, which keeps the aggregate entrypoint focused on the smallest useful GA contract.
  - `tests/express/testModAggregateSurface.vj` now imports `setStatus(...)` from the owning response module so the status-mutation behavior remains covered.

- Latest execution follow-up (2026-06-26, vary helper demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `setVary(...)`.
  - vary-header shaping stays on `express/response`, which keeps the aggregate entrypoint focused on the smallest useful GA contract.
  - `tests/express/testModAggregateSurface.vj` now imports `setVary(...)` from the owning response module so the header-shaping behavior remains covered.

- Latest execution follow-up (2026-06-26, text-send helper demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `sendText(...)`.
  - plain-text response sending stays on `express/response`, which keeps the GA aggregate entrypoint smaller and more obviously aligned with the owning response layer.
  - `tests/express/testModAggregateSurface.vj` now imports `sendText(...)` from the owning response module so the plain-text response contract remains covered.

- Latest execution follow-up (2026-06-26, end-response helper demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `endResponse(...)`.
  - terminal response completion stays on `express/response`, which keeps the GA aggregate entrypoint smaller and leaves the low-level response lifecycle helper with its owning module.
  - `tests/express/testModAggregateSurface.vj` now imports `endResponse(...)` from the owning response module so terminal response completion remains covered.

- Latest execution follow-up (2026-06-26, direct-route sendJson alignment):
  - `tests/express/testModDirectRoute.vj` and `tests/express/testModDirectRouteInferred.vj` now import `sendJson(...)` from `express/response` instead of expecting `express/mod` to own that helper.
  - this keeps the direct-route regressions aligned with the owning response module and avoids teaching a broader `express/mod` facade contract than the code actually provides.

- Latest execution follow-up (2026-06-26, lifecycle-entrypoint boundary trim):
  - `tests/express/testModAggregateSurface.vj` now imports `run(...)` from `express/appServer` as the owning lifecycle module instead of treating it as an aggregate `express/mod` entrypoint.
  - `stdlib/express/README.md` now keeps `run()` out of the aggregate first-path list and says explicitly that the blocking loop belongs to `express/appServer`.
  - this keeps the tiny-entrypoint story honest without widening the GA facade.

- Latest execution follow-up (2026-06-30, aggregate listen surface fail-fast proof path):
  - `tests/express/testModListenSurface.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint while still exercising `listen(...)` through `express/mod` and closing the resulting `ServerHandle` via `express/appServer`.
  - this keeps the last aggregate lifecycle entry honest and fail-fast on the focused quick lane: `express/mod` still offers the thin non-blocking startup wrapper, while handle inspection and shutdown stay on the owning lifecycle module instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModListenSurface.vj`

- Latest execution follow-up (2026-06-26, request-negotiation facade trim):
  - `stdlib/express/mod.vj` no longer re-exports `accepts(...)`, `acceptsEncoding(...)`, or `acceptsCharset(...)`.
  - core request accessors stay on the aggregate facade, but content-negotiation helpers now remain owned by `express/request`, which keeps the first-path onboarding entry smaller and closer to the Node Express tiny-entrypoint shape.
  - `stdlib/express/README.md` now calls out the narrower aggregate request-helper boundary so the documented surface matches the code.
  - Regression evidence:
    - `tests/express/testModAggregateSurface.vj`

- Latest execution follow-up (2026-06-26, raw-body accessor boundary correction):
  - `stdlib/express/README.md` now states `getBody(...)` as a `express/request` helper instead of implying it belongs to `express/mod`.
  - `tests/express/testModAggregateSurface.vj` now asserts the raw-body accessor through `express/request`, which keeps the aggregate surface test aligned with the real ownership boundary.
  - this is a documentation/surface alignment pass rather than a compatibility shim: the aggregate facade stays thin, and raw-body access remains explicitly lower-level.
  - Regression evidence:
    - `tests/express/testModAggregateSurface.vj`

- Latest execution follow-up (2026-06-26, query-value projection demotion pass):
  - `stdlib/express/mod.vj` no longer re-exports `getQueryValue(...)`.
  - parsed native query values stay on `express/request`, which keeps the aggregate facade on the string-convenience path while the structured-value projection remains on the owning request module.
  - `tests/express/testModAggregateSurface.vj` now imports `getQueryValue(...)` from `express/request`, so the regression still covers the native query-value contract without broadening the GA onboarding surface.

- Latest execution follow-up (2026-06-26, transport-owned dispatch lane):
  - `stdlib/express/appServer.vj` now builds the direct-handler and direct-middleware dispatch path around transport-owned `server_id`/`conn_id` and event-level method/path values instead of copying unstable `Request` fields through the middleware chain.
  - direct middleware regression coverage is now green again for the main route/middleware flow, and the dispatch path no longer crashes on the prior `req.server_id` / `req.path` null-field reads.
  - remaining known blockers in this lane are the missing-route/error path and the request-field parsing regression, both of which still need transport-safe cleanup before the checklist can claim full dispatch stability.

- Latest execution note (2026-06-25, _call_handler export gate pass):
  - `vm_stdlib_dispatch` now enforces export-boundary dispatch for `_call_handler(...)` at runtime:
    - when resolving global handler values, callable objects must resolve to exported bytecode functions;
    - module-name fallback now only resolves exported `BC_FUNC_FLAG_EXPORTED` entries.
  - This addresses the language-layer root cause that made private top-level helpers still addressable by string dispatch.
  - `src/codegen/bytecode_emitter.cpp` now propagates `func->is_exported` into `BC_FUNC_FLAG_EXPORTED`.
  - `src/ir/ir_builder.cpp` now carries `AST` export intent onto IR function declarations (`is_exported`).
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testCallHandlerPrivateFunctionGate.vj`

- Latest execution note (2026-06-26, imported-module exported-phase pass):
  - `src/ir/ir_builder.cpp` now turns the documented imported-module phase contract into a real explicit state step:
    - module support advances through `globals -> local helpers -> exported functions` before later imported entry-point scheduling marks `entry points`;
    - imported entry-point lowering now asserts that exported-function support has completed first.
  - The same pass also removes a scheduling seam:
    - if an imported exported function was already compiled during module support, later worklist processing now returns the owning module instead of `nullptr`, so transitive scheduling can still expand deterministically.
  - Why this matters for Stage 9C:
    - Express still depends on imported module entry points having one deterministic ownership path;
    - this is the language-layer state-machine tightening we want instead of leaving module/export ordering patch-shaped below the framework.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/module/workstream2/testModuleEntryPhaseImport.vj`

- Latest execution note (2026-06-26, named-dispatch resolution snapshot pass):
  - `src/vm/vm_stdlib_dispatch.cpp` now records a real dispatch-failure snapshot when `_call_handler(...)` cannot resolve the requested handler name.
  - Before this pass, name-resolution failure collapsed to a bare `false`, which left Express with no lower-runtime ownership details for the error lane.
  - Runtime behavior is now explicit:
    - kind: `resolution_error`
    - code: `HANDLER_NOT_FOUND`
    - message: `Handler not found: <name>`
  - Why this matters for Stage 9C:
    - this keeps handler lookup failure on the same runtime-owned diagnostic contract as other dispatch failures instead of pushing framework code toward guesswork or compatibility-side message synthesis;
    - it is a smaller but real step toward Node-Express-style explicit middleware/error lifecycle semantics.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDispatchBuiltinErrorContract.vj`

- Latest execution note (2026-06-26, direct-dispatch non-callable snapshot pass):
  - `src/vm/vm_stdlib_dispatch.cpp` now also records a dispatch-failure snapshot when `_call_fn(...)` receives a non-callable target.
  - Before this pass, direct dispatch to a bad target also collapsed to a bare `false`, which left direct handler/middleware call sites without runtime-owned failure identity.
  - Runtime behavior is now explicit:
    - kind: `resolution_error`
    - code: `NON_CALLABLE_DISPATCH_TARGET`
    - message: `Dispatch target is not callable`
  - Why this matters for Stage 9C:
    - direct function dispatch is the canonical Express route/middleware lane now, so invalid callable targets must preserve the same lower-runtime diagnostics contract as missing named handlers and VM-thrown failures;
    - this keeps middleware/error lifecycle ownership centralized at the dispatch boundary instead of pushing framework code toward ad hoc type-guessing.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDispatchBuiltinErrorContract.vj`

- Latest execution note (2026-06-26, native direct-dispatch non-callable snapshot pass):
  - `src/runtime/vj_native_runtime.cpp` now applies the same contract on the native lane:
    - `vj_call_fn(...)` inspects the packed `VjValue` bits before trampoline dispatch;
    - non-callable direct targets now fail with `resolution_error / NON_CALLABLE_DISPATCH_TARGET / Dispatch target is not callable` instead of falling through to an opaque native dispatch failure shape.
  - Why this matters for Stage 9C:
    - commercial runtime ownership cannot stop at the VM build lane once native executables are part of the release story;
    - this keeps direct handler/middleware failure classification aligned across VM and native execution instead of letting the native lane drift into a weaker contract.
  - Regression evidence:
    - native regression added: `tests/codegen/test_native_pipeline.cpp::native_pipeline_reports_direct_dispatch_non_callable_failure`
    - targeted native build verification:
      - `$VJ_ARTIFACT_ROOT/bin/vj build /tmp/.../non_callable_dispatch.vj --emit exe -o /tmp/.../non_callable_dispatch.out`
      - native output: `resolution_error:NON_CALLABLE_DISPATCH_TARGET:Dispatch target is not callable`

- Latest execution note (2026-06-26, native named-dispatch failure classification alignment pass):
  - `src/runtime/vj_native_runtime.cpp` now aligns native `_call_handler(...)` lookup failure with the VM dispatch contract instead of using a native-only error family.
  - Native runtime behavior is now explicit and cross-lane consistent:
    - kind: `resolution_error`
    - code: `HANDLER_NOT_FOUND`
    - message: `Handler not found: <name>`
  - Why this matters for Stage 9C:
    - this closes one more “VM works one way, native executable reports another way” seam at the dispatch boundary;
    - Express supportability depends on handler lookup failures carrying one coherent runtime-owned contract regardless of execution lane.
  - Regression evidence:
    - native regression updated: `tests/codegen/test_native_pipeline.cpp::native_pipeline_reports_named_dispatch_lookup_failure`
    - targeted native build verification:
      - `$VJ_ARTIFACT_ROOT/bin/vj build /tmp/.../missing_named_handler.vj --emit exe -o /tmp/.../missing_named_handler.out`
      - native output: `resolution_error:HANDLER_NOT_FOUND:Handler not found: missing_named_handler`

- Latest execution note (2026-06-26, native null-dispatch classification alignment pass):
  - `src/runtime/vj_native_runtime.cpp` now treats `vj_call_fn(...)` with a null callable the same way as other non-callable direct targets.
  - Before this pass, native direct dispatch had one remaining split:
    - null callable -> `native_dispatch_lookup_error / NATIVE_DISPATCH_LOOKUP_ERROR`
    - string/object non-callable -> `resolution_error / NON_CALLABLE_DISPATCH_TARGET`
  - Runtime behavior is now unified:
    - kind: `resolution_error`
    - code: `NON_CALLABLE_DISPATCH_TARGET`
    - message: `Dispatch target is not callable`
  - Why this matters for Stage 9C:
    - direct handler/middleware dispatch should not expose different failure families based only on whether the bad target was `null` or some other non-callable value;
    - this removes another small VM/native classification seam at the dispatch boundary.
  - Regression evidence:
    - VM regression updated: `tests/express/testDispatchBuiltinErrorContract.vj`
    - native regression added: `tests/codegen/test_native_pipeline.cpp::native_pipeline_reports_direct_dispatch_null_failure`

- Latest aggregate-facade trim (2026-06-26, error-setter demotion pass):
  - `stdlib/express/mod.vj` no longer re-exports `setErrorHandler(...)`.
  - error middleware stays on `useErrorMiddleware(...)`, which keeps the GA-facing aggregate entrypoint closer to the Express-style middleware lifecycle instead of preserving a dedicated setter-shaped surface.
  - focused regression check this turn:
    - `tests/express/testModAggregateSurface.vj`

- Latest aggregate-facade trim (2026-06-26, settings-helper demotion pass):
  - `stdlib/express/mod.vj` no longer re-exports `setSetting(...)` or `getSetting(...)`.
  - generic app settings stay on `express/app`, while the aggregate surface keeps only the boolean app-setting helpers needed for the tiny-entrypoint contract.
  - focused regression check this turn:
    - `tests/express/testModAggregateSurface.vj`

- Latest aggregate-facade trim (2026-06-27, cookie-helper demotion pass):
  - `stdlib/express/mod.vj` no longer re-exports `getCookie(...)`.
  - parsed request cookies stay on `express/request`, which keeps the aggregate onboarding surface a little thinner and leaves cookie access with the owning request module.
  - focused regression check this turn:
    - `tests/express/testModAggregateSurface.vj`

- Latest execution note (2026-06-25, runtime snapshot binary-safety pass):
  - `vj_native_runtime` response snapshot access now stores header/body lengths when recording replies, avoiding `strlen` truncation on payloads that contain `\\0`.
  - this fixes a real transport contract risk in the language/runtime lane and keeps express response lifecycle probing aligned with Node Express's explicit send state (`sent`, `status`, `headers`, `body`) without compatibility hacks.
  - Evidence:
    - `src/runtime/vj_native_runtime.cpp`

- Latest execution note (2026-06-25, net payload length-accurate pass):
  - `vm_stdlib_net` now sends raw response bodies via `vj_net_server_reply_bytes(...)` using `VjString::length`, so Express responses no longer rely on null-terminated bodies.
  - `sendGzip` path now compresses from explicit byte length too, so gzip transforms preserve `\0` bytes and response snapshots stay byte-accurate.
  - this is still in language/runtime ownership: response transport correctness is fixed at the VM/backend boundary before any framework-surface cleanup.
  - Evidence:
    - `src/vm/vm_stdlib_net.cpp`

- Latest execution note (2026-06-25, response length fallback hardening):
  - `src/vm/net_backend_libhv.cpp::vj_net_server_reply(...)` now prefers `Content-Length` when present, rather than always using `strlen(body)`, so transport send length no longer depends on C-string termination in API paths that still pass explicit headers.
  - Evidence:
    - `src/vm/net_backend_libhv.cpp`

- Latest execution note (2026-06-25, response snapshot accessor binary safety):
  - `src/vm/vm_stdlib_net.cpp::native_response_body(...)` now returns body bytes via explicit length-based construction, preventing response snapshot reads from truncating on embedded `\\0` bytes.
  - Evidence:
    - `src/vm/vm_stdlib_net.cpp`

- Latest execution note (2026-06-25, response mark-state ownership pass):
  - `src/vm/vm_stdlib_net.cpp` now requires an existing response lifecycle entry for `_net_response_mark_sent(...)`; marking without prior request initialization returns false instead of creating hidden state.
  - this keeps VM response ownership consistent with runtime and prevents framework-level workaround behavior from masking lifecycle initialization bugs.
  - `tests/codegen/test_native_pipeline.cpp` adds `native_pipeline_response_mark_sent_fails_without_reset_state` to lock this contract.
  - Evidence:
    - `src/vm/vm_stdlib_net.cpp`
    - `tests/codegen/test_native_pipeline.cpp`

- Latest execution note (2026-06-25, net accessor binary-safety follow-up):
  - `src/vm/vm_stdlib_net.cpp` now also hardens response headers, middleware error message/code, and net last-error accessors to explicit-length string construction.
  - this removes additional C-string truncation risk in runtime-owned response/error snapshots.
  - Evidence:
    - `src/vm/vm_stdlib_net.cpp`

- Latest execution note (2026-06-25, http request parsing pass):
  - `src/stdlib/http.cpp` now treats parsed `Content-Length` as authoritative request body length and fixes header scan start-offset parsing for `\r\n` line endings.
  - this removes a remaining body truncation risk for binary request bodies containing `\0` and keeps request-lifecycle metadata closer to runtime/Express expectations.
  - Evidence:
    - `src/stdlib/http.cpp`

- Latest execution note (2026-06-25, response-send terminality correction pass):
  - `src/vm/vm_stdlib_net.cpp` now updates response lifecycle snapshots (`_net_response_sent`, `response_headers`, `response_body`, `response_status`) only on successful transport writes.
  - if `vj_net_server_reply_bytes(...)` fails, the request state is no longer marked sent, preserving strict single-write ownership and preventing false-positive `sent` states under failure paths.
  - Practical effect: error middleware can own the fallback route without being blocked by phantom transport success.
  - Evidence:
    - `src/vm/vm_stdlib_net.cpp`

- Latest execution note (2026-06-25, native runtime single-write hardening pass):
  - `src/runtime/vj_native_runtime.cpp` now rejects `_net_server_reply(...)` calls when `_net_response_sent(...)` already reports sent.
  - `_net_response_mark_sent(...)` now returns false when the same `(server_id, conn_id)` is already marked sent, keeping native runtime lifecycle ownership idempotent and explicit.
  - `tests/codegen/test_native_pipeline.cpp` adds a regression test that verifies double-send is rejected after a successful first reply and accepted only after explicit `_net_response_reset(...)`.
  - Evidence:
    - `src/runtime/vj_native_runtime.cpp`
    - `tests/codegen/test_native_pipeline.cpp`

- Latest execution note (2026-06-25, VM response-mark sent idempotence pass):
  - `src/vm/vm_stdlib_net.cpp` now makes `_net_response_mark_sent(...)` idempotent-safe.
  - A second mark call on the same `(server_id, conn_id)` now fails, matching the runtime single-write contract and avoiding VM/runtime sent-state drift.
  - `tests/codegen/test_native_pipeline.cpp` adds `native_pipeline_response_mark_sent_is_idempotent_guarded` to lock this behavior.
  - Evidence:
    - `src/vm/vm_stdlib_net.cpp`
    - `tests/codegen/test_native_pipeline.cpp`

- Latest execution note (2026-06-25, response slot ownership cleanup pass):
  - `src/runtime/vj_native_runtime.cpp` now releases response slots on `_net_response_reset(...)` by clearing the slot's `in_use` flag.
  - that prevents reset-recycled `(server_id, conn_id)` entries from consuming fixed state capacity indefinitely and keeps lifecycle ownership explicit (no stale slot occupancy after a reset).
  - Practical effect: repeated request handling no longer accumulates hidden response-slot occupancy in long-running server runs.
  - Evidence:
    - `src/runtime/vj_native_runtime.cpp`

- Latest execution note (2026-06-25, vm response-state map reclamation pass):
  - `src/vm/vm_stdlib_net.cpp` now erases `g_response_sent` entries in `native_response_reset(...)` instead of only clearing their boolean state.
  - this makes reset a true cleanup operation and prevents stale per-request response-state rows from surviving unbounded server loops.
  - Practical effect: runtime-level request-state snapshots are now bounded without relying on request-side compatibility behavior.
  - Evidence:
    - `src/vm/vm_stdlib_net.cpp`

- Latest execution note (2026-06-25, request header lookup restoration pass):
  - `src/vm/vm_stdlib_net.cpp` now restores `_net_get_header` as a real lookup over the event JSON `headers` object (case-insensitive key match), instead of returning a compatibility stub.
  - this closes a Node-Express contract gap where request header access could silently return empty.
  - Evidence:
    - `src/vm/vm_stdlib_net.cpp`

## Current Priority Order

The remaining Express work is no longer evenly distributed. Stage 9C is now bottlenecked by a small number of P0 items:

### Language-first checkpoint (2026-06-25, facade-surface re-scan)

- `express/mod` was re-scanned for first-path helper leakage. `response`, `view`, and `render`-style low-level helpers are not re-exported on the GA onboarding surface anymore; `sendFile`, `sendJson`, and other handler-response operations remain owned by lower response modules and are not promoted as first-path facade ownership.
- Framework continuation rule is unchanged: if this validation path surfaces any lifecycle mismatch again, fix it below on runtime/import/type behavior first, then reduce `express` API glue.
- Next engineering step: continue scanning `responseCore` + `appServer` for remaining helper-level first-write-wins violations, now that `appServer` fallback ownership has been reduced to a single `run_error_middleware(...)` lane before any final fallback response emission.

- [x] Latest aggregate-surface trim (2026-06-27, routeHead facade demotion):

- `stdlib/express/mod.vj` no longer re-exports `routeHead(...)`.
- grouped `HEAD` route-builder registration stays on `express/appRoutes`, which keeps the aggregate onboarding surface a little thinner and leaves the owning-module helper boundary explicit.
- `stdlib/express/README.md` now names `routeHead(...)` as an owning-module helper instead of implying it belongs on the GA aggregate facade.
- Regression evidence:
  - `tests/express/testAppRouteBuilderContract.vj`

1. close the remaining error-pipeline contract gaps: response-already-sent safety, double-send protection, and continued reduction of JSON-string compatibility transport
2. remove the remaining router-structure debt: remaining serialized route/middleware mirrors and any undefined edge semantics still leaking through those paths
3. unify and freeze the public GA import surface so users do not need internal-module knowledge to build a small app
4. finish request/response lifecycle completeness and release evidence for the first sellable Express tier
5. keep comparing against Node Express product philosophy without copying its internals blindly: small facade, strict semantics, middleware-first execution

Immediate semantic closure rule:

- when a Node Express comparison reveals a real product-contract gap, prefer fixing the language/runtime/framework source of truth over adding another compatibility helper
- current examples: method-surface completeness (`headRoute`, `optionsRoute`), explicit-vs-implicit `OPTIONS` behavior, and eventual `HEAD` no-body enforcement

In practical terms:

- Work Package 1 is largely complete for the first GA tier.
- Work Package 2 has a working mainline and is no longer the primary blocker.
- Work Package 3 now has the critical VM-boundary exception lane working on the canonical path.
- Work Package 4 mini-app behavior is largely closed on the canonical path.
- Work Package 5 is now the main product-surface closure lane, with remaining WP3/WP4 work mostly limited to lifecycle semantics, double-send safety, and legacy-contract removal.
- Work Package 5+ are productization and release-surface closure work.

- [x] Latest engineering checkpoint (2026-06-25, post language-first scan):

- `stdlib/express/mod.vj` re-scan still shows no first-path re-exports for `response`, `view`, or `render`-style low-level helpers.
- Next target remains language/runtime-first: continue scanning `appServer`/`responseCore` for any remaining first-write-wins mismatch and typed lifecycle gaps before touching facade convenience surface again.
- No framework-level compatibility workaround was added in this checkpoint; changes stay in runtime ownership/contract lanes when needed.

- [x] Latest engineering checkpoint (2026-06-25, node-express architecture alignment pass):

- Architecture compare with Node Express is still consistent with current direction: tiny onboarding facade in `express/mod`, all request/response semantics in lower-layer runtime, and explicit pipeline ownership across middleware/error middleware.
- No re-introduced compatibility surface was found in this scan (`response`, `view`, `render`-style helpers remain out of GA first path).
- Language/runtime ownership remains the next hard gate; no framework-only workaround was required in this run.

- [x] Latest execution note (2026-06-24, compat-mount rebirth pass):

- The app-side compat mount layer has been removed from `express/app`; `mountedRouter*` is now the only mount inspection contract on the app surface.
- `appRoutes` no longer strips or reconstructs any compatibility mount metadata when rebuilding apps around structured router state.
- Regression evidence:
  - `tests/express/testAppMountContract.vj`
  - `tests/express/testRouterMountMetadata.vj`
  - `tests/express/testMountedRouterExample.vj`

- [x] Latest execution note (2026-06-25, single fallback-owner pass):

- `express/appServer` now has stricter fallback ownership on the error path:
  - `run_error_middleware(...)` is now the only helper that owns final fallback send semantics
  - repeated caller-side `if !_net_response_sent(...) { send_error(...) }` branches were removed from param-handler, middleware, route-runtime, and terminal not-found/method-not-allowed paths
  - `run_error_middleware_from(...)` now returns the final error value upward instead of recursively emitting its own fallback reply from lower helper frames

- [x] Latest execution note (2026-06-26, missing-route error-chain safety pass):

- `run_error_middleware_from(...)` now clamps its iteration to actual `entry_records` length before accessing each middleware record.
- This prevents a null-object crash for canonical not-found/method-not-allowed requests when error-chain metadata is temporarily inconsistent.
- Evidence:
  - `tests/express/testDirectHandlers.vj`

- [x] Latest execution note (2026-06-25, facade dedupe pass):

- `express/appRoutes` and `express/mod` now have duplicate `useMiddleware(...)` facade definitions removed.
- The language-first rule is preserved: we removed duplicate function bodies instead of keeping old compatibility aliases, keeping middleware registration semantics explicit on a single facade path.
- Implementation files:
  - `stdlib/express/appRoutes.vj`
  - `stdlib/express/mod.vj`
- Practical consequence:
  - this is closer to Node Express product philosophy: one error lane decides the fallback response, while lower helpers only propagate state
  - it removes another old double-send / first-write-wins seam from the runtime hot path without preserving compatibility behavior
- Evidence:
  - `stdlib/express/appServer.vj`

- [x] Latest execution note (2026-06-26, logger helper demotion pass):

- `stdlib/express/mod.vj` no longer re-exports `enableLogger(...)`.
- logging setup stays on `express/appRoutes`, which keeps the GA aggregate entrypoint smaller and more obviously aligned with the tiny-entrypoint contract.
- `stdlib/express/README.md` now shows `enableLogger(...)` as a lower-level import instead of a first-path aggregate helper.
- Regression evidence:
  - `tests/express/testModAggregateSurface.vj`

- [x] Latest execution note (2026-06-25, typed method-not-allowed contract pass):

- `express/errorCore` and `express/middlewareCore` now drop the dead string-based method-not-allowed constructor:
  - removed `createMethodNotAllowedError(method, path, allowed_methods: string)`
  - canonical error construction stays on the typed `createMethodNotAllowedErrorFromList(...)` path
- Practical consequence:
  - this keeps the active 405 error lane aligned with structured allowed-method metadata instead of a serialized-array ingress
  - it removes another compatibility-shaped branch that the runtime no longer needs
- Evidence:
  - `stdlib/express/errorCore.vj`
  - `stdlib/express/middlewareCore.vj`

- [x] Latest execution note (2026-06-25, view-config surface demotion pass):

- `express/mod` now drops the remaining app-aware view configuration helpers from the default GA facade:
  - removed `setViewsDir(...)`, `getViewsDir(...)`, `setViewExtension(...)`, `getViewExtension(...)`, `setViewCacheEnabled(...)`, and `isViewCacheEnabled(...)` from `stdlib/express/mod.vj`
  - those helpers remain on `express/app`, while app-aware rendering continues to live on `express/viewSupport`
- Practical consequence:
  - this keeps the aggregate surface aligned with the intended Node Express product shape: no render helpers and no render-configuration helpers on the first-path onboarding module
  - it removes another implementation-oriented view seam from the facade before further GA surface freeze
- Evidence:
  - `stdlib/express/mod.vj`

- [x] Latest execution note (2026-06-25, dead error-helper removal pass):

- `express/errorCore` and `express/middlewareCore` now drop two unused error helpers:
  - removed `createNotFoundHandler(...)`
  - removed `createRouteLookupError(...)`
- Practical consequence:
  - this keeps the public error-construction surface aligned with active runtime behavior instead of preserving dead alternate constructors
  - it removes another low-value legacy branch before the remaining GA surface freeze work
- Evidence:
  - `stdlib/express/errorCore.vj`
  - `stdlib/express/middlewareCore.vj`

- [x] Latest execution note (2026-06-25, redundant middleware-alias removal pass):

- `express` now drops the redundant `WithNext` naming lane for ordinary middleware registration:
  - removed `useMiddlewareWithNext(...)` from `express/appRoutes` and `express/mod`
  - removed `routerUseMiddlewareWithNext(...)` plus router-local `useMiddlewareWithNext(...)` from `express/router`
  - examples/docs/regressions now use `useMiddleware(...)` / `routerUseMiddleware(...)` as the canonical explicit-`next()` contract
- Practical consequence:
  - this keeps middleware naming closer to the real Node Express product shape: `next()` is part of middleware execution semantics, not a separate public registration family
  - it removes another redundant alias cluster before further GA surface freeze
- Evidence:
  - `stdlib/express/appRoutes.vj`
  - `stdlib/express/router.vj`
  - `stdlib/express/mod.vj`

- [x] Latest execution note (2026-06-25, router-local middleware alias trim pass):

- `express/router` now drops one remaining duplicate middleware alias:
  - removed `useMiddleware(router, path, middleware)` from `stdlib/express/router.vj`
  - the canonical router-local registration name remains `routerUseMiddleware(...)`
- Practical consequence:
  - this keeps router-local naming explicit and avoids a second public name that overlaps the app-level middleware verb
  - it trims one more low-value framework-surface duplicate without changing runtime behavior
- Evidence:
  - `stdlib/express/router.vj`

- [x] Latest execution note (2026-06-25, global middleware naming collapse pass):

- `express` now drops the `WithNext` naming lane for pathless global middleware too:
  - `express/appRoutes` keeps `useGlobalMiddleware(...)` as the canonical pathless explicit-`next()` entrypoint
  - `express/mod` no longer re-exports that alias; callers import it from `express/appRoutes`
  - docs/examples/regressions were migrated to that owning-module boundary
- Practical consequence:
  - this keeps global middleware naming aligned with the same product rule as app and router middleware: `next()` is execution semantics, not a naming suffix
  - it removes another redundant alias from the GA surface
- Evidence:
  - `stdlib/express/appRoutes.vj`
  - `stdlib/express/mod.vj`

- [x] Latest execution note (2026-06-25, router error-middleware naming alignment pass):

- `express/routerRegisterCore` and `express/router` now align router-local error middleware naming on one explicit path:
  - lower-level `useErrorMiddleware(router, ...)` was renamed to `routerUseErrorMiddleware(router, ...)`
  - `router.vj` now imports and forwards that aligned name directly
  - a duplicate `useMiddleware` core import was removed while tightening the router surface
- Practical consequence:
  - this keeps router-local error middleware naming explicit across both lower-level and public router modules
  - it trims one more low-value naming split without changing runtime semantics
- Evidence:
  - `stdlib/express/routerRegisterCore.vj`
  - `stdlib/express/router.vj`

- [x] Latest execution note (2026-06-25, aggregate router-facade tightening pass):

- `express/mod` now enforces the intended product boundary more honestly:
  - raw `addRouteFn(router, method, ...)` is no longer re-exported on the aggregate facade
  - lower-level `useRouter(router, prefix, child)` is no longer re-exported on the aggregate facade either
  - aggregate mini-app registration stays on `routerRoute(...)` plus grouped method helpers such as `routerRouteGet(...)`
  - aggregate mounting stays on `appUseRouter(...)`, while direct router-core mutation remains an explicit lower-level import
  - mounted-router inspection on the aggregate regression path now also imports its structured metadata from lower-level modules explicitly instead of pretending that mount bookkeeping belongs to the first-path facade
- Practical consequence:
  - this aligns the public surface more closely with Node Express philosophy: app/router composition first, lower-level mutation and inspection only by explicit import
  - it also reduces one more accidental compatibility channel where users could learn implementation-flavored route registration from the default product surface
- Evidence:
  - `zig build`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testModCanonicalRouterExports.vj`
  - `tests/express/testModMountedRouterInfoAlias.vj`

- [x] Latest execution note (2026-06-25, aggregate env-surface tightening pass):

- `express/mod` now drops the remaining environment/bootstrap exports from the default GA facade:
  - removed `setEnv(...)`, `createAppWithEnv(...)`, `getEnvFromSystem(...)`, `setProduction(...)`, `setDevelopment(...)`, `setTest(...)`, `getEnv(...)`, `isDevelopment(...)`, `isProduction(...)`, and `isTest(...)` from `stdlib/express/mod.vj`
  - those helpers remain available on `express/app` for callers that intentionally own app-environment policy
- Practical consequence:
  - this is closer to Node Express product philosophy: the default import teaches app/router/middleware/web composition, not process-environment bootstrap
  - it removes another implementation-oriented cluster from the aggregate onboarding story before Work Package 5 freezes
- Evidence:
  - `zig build`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testModInlineViewRegression.vj`
  - `tests/express/testModWideInlineViewRegression.vj`

- [x] Latest execution note (2026-06-25, aggregate gzip-surface tightening pass):

- `express/mod` now drops another lower-level response/transport cluster from the default GA facade:
  - removed `clientAcceptsGzip(...)` and `sendGzipResponse(...)` from `stdlib/express/mod.vj`
  - those helpers remain on `express/response` for callers that intentionally own response/compression policy
- Practical consequence:
  - this is closer to Node Express product philosophy: the first-path facade teaches composition and handler semantics, while lower-level response transport helpers stay on explicit lower modules
  - aggregate regressions now import gzip helpers from `express/response` instead of pretending they belong to the onboarding namespace
- Evidence:
  - `zig build`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testGzipResponseContract.vj`

- [x] Latest execution note (2026-06-25, aggregate middleware-factory tightening pass):

- `express/mod` now drops another lower-level middleware-domain cluster from the default GA facade:
  - removed `jsonBodyParser(...)`, `urlencodedBodyParser(...)`, `textBodyParser(...)`, `rawBodyParser(...)`, `basicAuthMiddleware(...)`, and `staticMiddleware(...)` from `stdlib/express/mod.vj`
  - those helpers remain on `express/middleware` for callers that intentionally own middleware-domain imports
- Practical consequence:
  - this is closer to Node Express product philosophy: the first-path facade teaches composition and route semantics, while middleware-domain factories stay on explicit lower modules
  - aggregate regressions now import middleware factories from `express/middleware` instead of pretending they belong to the onboarding namespace
- Evidence:
  - `zig build`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testBasicAuthMiddleware.vj`

- [x] Latest execution note (2026-06-25, typed router-inspection tightening pass):

- `routerCore` now exposes typed inspection helpers directly:
  - added `routeRecords(router)` and `paramHandlers(router)` alongside the existing `mountedRouters(router)` and record-at accessors
  - `middlewareChainCore` now also exposes `middlewareEntries(chain)` as the typed middleware-record view beside the debug JSON value helper
  - the old bulk router JSON dump helper has now been removed from `routerCore`, so lower-level inspection stays on typed records instead of a quasi-public debug snapshot
  - several core router regressions now assert against typed `RouteRecordInfo` arrays directly
- Practical consequence:
  - this keeps Work Package 4 / 5 moving in the right direction: canonical router/app state is inspected as typed state first, without preserving a lower-level bulk JSON facade as shadow structure
  - it reduces one more place where Stage 9C evidence could accidentally keep teaching a JSON mirror as if it were the product contract
- Evidence:
  - `zig build`
  - `tests/express/testRouter.vj`
  - `tests/express/testIntegration.vj`
  - `tests/express/testSimpleNestedRouter.vj`
  - `tests/express/testNestedSubrouters.vj`

- [x] Latest execution note (2026-06-25, language-first default-import closure pass):

- The current priority order is now reaffirmed by another real fix below Express:
  - JS-style default import syntax such as `import string from "std/string"` was already supported
  - the real defect was deeper: default-import module aliases did not fully support exported variable/constant member access on the same semantic/runtime footing as functions
  - that gap is now being closed in compiler/semantic/IR/VM layers instead of by adding any Express-local wrapper path
- Practical consequence:
  - this is exactly the Stage 9C direction we want for Router-as-mini-app and Work Package 5: if a thin Express facade exposes a substrate defect, repair the substrate until the facade can stay thin honestly
  - Node Express comparison remains architecture/philosophy guidance, not a license to bolt more compatibility metadata onto VJ
- Evidence:
  - `zig build`
  - `tests/bugs/testModuleAliasConstantAccess.vj`
  - `tests/bugs/testExportConstSameModuleRuntime.vj`

- [x] Latest repeat-run coverage note (2026-06-28, module alias constant access repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/bugs/testModuleAliasConstantAccess.vj` in the Week 15 stress batch so default-import constant member access participates in repeat-run evidence instead of only the one-pass bug repro.
  - this keeps the default-import alias constant-access path on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testModuleAliasConstantAccess.vj`
    - `zig build test-w15-backend-stress`

- [x] Latest execution note (2026-06-25, callable-name runtime tightening pass):

- Handler/middleware naming is now pushed down into the language/runtime layer:
  - added `std/string::callableName(...)` backed by `_string_callable_name`
  - `routerRegisterCore` and `middlewareChainCore` now use that runtime-backed callable display name instead of parsing `string.str(handler)` and stripping `<closure ...>` text locally
- Practical consequence:
  - Express no longer owns callable-name formatting heuristics
  - route records and middleware records now inherit one shared runtime naming contract, which is closer to the product-grade architecture we want
- Evidence:
  - `zig build`
  - `tests/express/testCallableNameContract.vj`

- [x] Latest execution note (2026-06-25, canonical middleware continuation pass):

- The mainstream middleware API has been tightened to the Node-Express-like explicit continuation model:
  - `useMiddleware(...)`, `routerUseMiddleware(...)`, and route-builder `*WithMiddleware(...)` now accept `func(Request, Response, func() -> void) -> void`
  - direct `func(Request, Response) -> void` remains the route-handler shape, not the middleware shape
  - the old two-argument auto-continue middleware storage (`legacy_middleware_handlers`) has been removed from the typed middleware chain
- Practical consequence:
  - app middleware, route-level middleware, and mounted-router middleware now participate in one explicit `next()` request chain
  - tests no longer encode the old implicit-continuation lane as a compatibility contract
  - this closes one more Router-as-mini-app/product-boundary gap before the remaining Work Package 5 facade freeze
- Evidence:
  - `zig build`
  - `tests/express/testDirectHandlers.vj`
  - `tests/express/testRouteLevelMiddleware.vj`
  - `tests/express/testNestedRouterMiddleware.vj`
  - `tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj`
  - `tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj`
  - `tests/express/testAppRouteBuilderContract.vj`
  - `tests/express/testRouterRouteBuilderContract.vj`
  - `tests/express/testThrowErrorPipelineContract.vj`
  - `tests/express/testParamHandlerRuntimeIgnoresCompatJson.vj`
  - `tests/express/testNestedRouterParamHandlers.vj`

- [x] Latest execution note (2026-06-25, dispatch failure classification pass):

- The VM dispatch failure snapshot now separates channel class from specific VM result code:
  - `_dispatch_error_kind()` reports the broad failure lane (`runtime_error` for runtime result codes, `exception` for explicit exception results)
  - `_dispatch_error_code_name()` reports the precise VM result such as `DIVIDE_BY_ZERO`
  - runtime result codes may still reuse VM exception payloads for message/file/line, but the presence of that payload no longer changes the failure lane
- Practical consequence:
  - Express error middleware receives stable `err.details.dispatch_failure.kind` semantics instead of seeing runtime errors drift into `exception`
  - this is a language/runtime-layer fix under Work Package 4 / 5, not an Express-side compatibility mapping
- Evidence:
  - `zig build`
  - `tests/express/testDispatchBuiltinErrorContract.vj`
  - `tests/express/testRequest.vj`
  - `tests/express/testRequestWithParamsTypedContract.vj`
  - `tests/express/testMountedRouterExample.vj`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testHeaderCaseInsensitiveContract.vj`
 - `tests/express/testIntegration.vj`
 - `tests/express/testStress.vj`

- [x] Latest execution note (2026-06-26, native dispatch arity/error-classification pass):

- Native dispatch error contracts now align with the VM/Express runtime lane rules for root-cause reporting:
  - unresolved callable targets and non-callable values continue to surface as `kind == "resolution_error"`
  - unsupported packed arity now reports `kind == "resolution_error"` with
    `code_name == "UNSUPPORTED_DISPATCH_ARITY"`
  - malformed arg-count paths now report `kind == "resolution_error"` with
    `code_name == "INVALID_DISPATCH_ARG_COUNT"`
- Practical consequence:
  - Express receives one stable `_dispatch_error_*` contract from VM and native callers, instead of native-specific families like `native_dispatch_*`
  - runtime lane semantics no longer fork by host so error-middleware ownership can stay centralized
- Evidence:
  - `src/runtime/vj_native_runtime.cpp`
  - `tests/codegen/test_native_pipeline.cpp::native_pipeline_reports_direct_dispatch_arity_limit`

- [x] Latest execution note (2026-06-25, stale router-core string-handler cleanup):

- A dead router-core helper from the pre-typed-handler model has been removed:
  - `routeDirectHandlersPush([string], string)` no longer matched the active `Router.direct_handlers: [func(Request, Response) -> void]` model
  - no Express code or regression used it; keeping it would falsely suggest a string-handler storage lane still exists below the typed router runtime
- Practical consequence:
  - router core now presents one less compatibility-shaped escape hatch while Work Package 5 freezes the public/import surface
  - this is source cleanup, not a compatibility shim

- [x] Latest execution note (2026-06-25, file-validator substrate pass):

- The next file-response hardening step was closed from the language/runtime side first, then consumed by Express:
  - `std/fs` now exposes `lastModified(...)` on the canonical path instead of leaving mtime trapped in lower runtime code
  - `std/time` now exposes `formatUtc(...)` and `parseUtc(...)`
  - the native/LLVM runtime surface was tightened too: the existing `time.parse(...)` contract is now implemented below `std/time`, and the new UTC helpers are available across VM and native paths
  - `express/responseCore` now uses those shared contracts to emit `Last-Modified` and honor `If-Modified-Since`, while keeping `If-None-Match` precedence
- Practical consequence:
  - this is the product-grade direction we want versus Node Express: file-validator semantics are built on shared filesystem/time primitives, not on another Express-only compatibility helper
  - Work Package 4 and Work Package 5 both benefit because public file responses now depend on stronger substrate truth instead of another framework-local string seam
- Evidence:
  - `zig build`
  - `tests/stdlib/testFsTimeUtcContract.vj`
  - `tests/express/testFileResponseContract.vj`

- [x] Latest execution note (2026-06-25, HEAD transport-body closure pass):

- HTTP method semantics were tightened one layer below handler code:
  - `std/net` now exposes last-reply diagnostics through `responseBody(...)` and `responseStatus(...)` in addition to `responseHeaders(...)`
  - canonical `express/responseCore` send helpers now suppress transport bodies for `HEAD` requests on the shared send path instead of relying on each handler/helper to remember that rule
- Practical consequence:
  - this is closer to the real Node Express product contract: `HEAD` is not just routed like `GET`; the final response body is also suppressed consistently
  - Stage 9C response-lifecycle and method-surface regressions can now verify actual reply payload semantics directly instead of inferring them from handler counters alone
- Evidence:
  - `zig build`
  - `tests/express/testHeadOptionsContract.vj`
  - `tests/express/testResponseLifecycle.vj`
  - `tests/express/testFileResponseContract.vj`

- [x] Latest execution note (2026-06-25, HEAD default-error no-body pass):

- The `HEAD` lifecycle contract now covers default error responses too:
  - `express/appServer` no longer sends a JSON error body on the default fallback path when the request method is `HEAD`
  - the shared `std/net` reply snapshot surface now lets that behavior be asserted directly with `responseBody(...)` and `responseStatus(...)`
- Practical consequence:
  - VJ Express is closer to the real Node Express HTTP contract here: `HEAD` now suppresses transport bodies on both normal response helpers and default fallback error responses, not only on successful handler sends
  - this reduces one more "toy framework" edge where routing looked right but the observable wire behavior was still wrong
- Evidence:
  - `zig build`
  - `tests/express/testHeadOptionsContract.vj`
  - `tests/express/testResponseLifecycle.vj`

- [x] Latest execution note (2026-06-25, negative-path wire contract pass):

- Negative-path Stage 9C evidence is now more honest because it asserts observable HTTP replies instead of only internal error objects:
  - `tests/express/testNegativePathHttpContract.vj` covers `404`, `405`, malformed JSON `400`, double-send first-write-wins behavior, and a deliberately broken direct-handler runtime path
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testNegativePathHttpContract.vj` in the Week 15 backend stress batch so the negative-path wire contract participates in repeat-run evidence.
  - the test uses the lower `std/net` reply snapshot surface (`responseStatus(...)`, `responseBody(...)`) so the contract is measured at the transport/result boundary
- Practical consequence:
  - this is the Node-Express-style product direction we want: users and support engineers care about the actual reply status/body, not just that some internal middleware counter incremented
  - Work Package 10 now has concrete negative-path wire evidence for `404`, `405`, malformed JSON, missing/broken handler execution, and double-send behavior
- Evidence:
  - `tests/express/testNegativePathHttpContract.vj`
  - `tests/express/testResponseLifecycle.vj`

- [x] Latest execution note (2026-06-24, mounted-router `base_url` pass):

- The mini-app request-context contract is now tighter on the typed runtime path:
  - `Request` now carries `base_url`
  - canonical route records carry mounted ancestry as structured `base_url` state instead of requiring compatibility mount JSON
  - runtime route matching and `appServer` dispatch now inject cumulative mounted prefixes into the final routed request
- Practical consequence:
  - top-level routes keep `req.base_url == ""`
  - child routers mounted at `/api` observe `req.base_url == "/api"`
  - nested routers such as `/api/users/:id` observe the cumulative mounted prefix (`"/api/users"`) while still keeping route params on the canonical typed path
- Evidence:
  - `zig build`
  - `tests/express/testNestedRouterBaseurlContract.vj`
  - `tests/express/testNestedRouterParentChildParams.vj`
  - `tests/express/testRouterMountMetadata.vj`
  - `tests/express/testMountedRouterExample.vj`

- [x] Latest execution note (2026-06-24, matched `route_path` pass):

- The request linkage contract is now one step less skeletal on the canonical runtime path:
  - `Request` now carries `route_path`
  - `RouteMatchResult` preserves the matched route pattern from canonical typed route records, while params come from `pathExtractParams(...)`
  - `appServer` injects that route pattern into the routed request before handler execution
- Practical consequence:
  - handlers can observe the matched route pattern without reparsing router metadata
  - this is intentionally narrower than Node Express `req.route`; VJ now exposes stable matched-route identity first, without pretending the richer object model is already closed
- Evidence:
  - `tests/express/testRequestRoutePathContract.vj`
  - `tests/express/testModCanonicalRouterExports.vj`

- [x] Latest execution note (2026-06-24, typed minimal `req.route` pass):

- The request linkage contract is now one step more object-shaped on the canonical runtime path:
  - `Request` now carries `route: RequestRoute`
  - `RequestRoute` currently includes `method`, `path`, and `direct`
  - `RouteMatchResult` now preserves route method so runtime dispatch can populate the typed route object directly from canonical route records, while direct indices and handler lookup stay on `RouteRecordInfo`
- Practical consequence:
  - handlers can now read `req.route.method`, `req.route.path`, and `req.route.direct` without reparsing compatibility metadata
  - this is still intentionally narrower than full Node Express `req.route`; VJ now exposes a typed minimal route object first instead of pretending the whole richer shape is already closed
- Evidence:
  - `tests/express/testRequestRoutePathContract.vj`
  - `tests/express/testModCanonicalRouterExports.vj`
  - `tests/express/testModRequestAliasLiteral.vj`
  - `tests/express/testModTypeExports.vj`

- [x] Latest execution note (2026-06-24, minimal response request-linkage pass):

- The response lifecycle contract is now less anonymous on the canonical path:
  - `Response` now carries request linkage fields (`request_method`, `request_path`, `request_original_url`, `request_base_url`, `request_route_path`)
  - `appServer` injects raw request context before global middleware and enriches routed responses before route middleware / handlers
  - matched-route error lanes now keep using the same routed request/response context instead of partially degrading to pre-route state
- Practical consequence:
  - handlers can read stable response-side request context without needing a fake `res.req` object
  - this is intentionally still narrower than Node Express `res.req`; VJ now exposes stable lifecycle identity first, not a pretend full mirror
- Evidence:
  - `tests/express/testResponseRequestContextContract.vj`
  - `tests/express/testResponse.vj`
  - `tests/express/testModTypeExports.vj`

- [x] Latest execution note (2026-06-28, direct middleware throw propagation repair):

- `run_middleware_chain(...)` and `run_route_middleware_chain(...)` now use `_call_fn(...)` for direct middleware and error-next dispatch, so explicit `throw` inside middleware enters the typed Express error pipeline instead of bypassing it.
- that keeps the earlier explicit-throw and error-middleware escalation contracts intact at the direct middleware call boundary, including the next error middleware fallback when the first error handler throws.
- Regression evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testThrowErrorPipelineContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testErrorMiddlewareFailureEscalation.vj`
  - `zig build test-w15-backend-stress`

- [x] Latest execution note (2026-06-24, explicit-throw VM-boundary pass):

- The remaining “explicit user `throw` disappears before Express can classify it” bug has now been fixed at the source instead of being papered over in `appServer`.
- Root-cause repairs landed across the VM/dispatch boundary:
  - direct middleware and historical compatibility error middleware now dispatch through `_call_fn(...)` instead of bypassing the VM call boundary
  - direct route failures no longer retry the same handler through by-name fallback after a failed `_call_fn(...)`
  - `src/vm/vm.cpp::vj_vm_call_value(...)` now preserves a newly produced uncaught exception for the external caller when the caller did not already have an active exception
- Resulting product behavior:
  - explicit `throw "route throw"` inside a direct route now enters `run_error_middleware()` as `ROUTE_HANDLER_RUNTIME_ERROR`
  - explicit `throw "middleware throw"` inside direct middleware now enters `run_error_middleware()` as `MIDDLEWARE_RUNTIME_ERROR`
  - both flows preserve `details.dispatch_failure.kind == "exception"` and the original thrown message instead of degrading to `runtime_error` / `"No error"`
- Regression evidence:
  - `tests/express/testThrowErrorPipelineContract.vj`
  - backed up by `tests/express/testMiddlewareErrorPropagation.vj`

- [x] Latest execution note (2026-06-24, error-middleware escalation pass):

- The error-pipeline contract is now tighter one step beyond the original route/middleware throw fix:
  - if one error middleware itself fails during direct dispatch, VJ Express now escalates that new typed middleware runtime error to the next matching error middleware in the chain instead of collapsing immediately to a generic fallback 500
  - this is closer to Node Express philosophy: the public surface stays small, but error propagation semantics remain composable and legible
- Source-level repair:
  - `stdlib/express/appServer.vj` now scans error middleware from a starting index and continues with the next matching entry when the current error middleware fails
  - the fallback send path now keeps the specific `MIDDLEWARE_RUNTIME_ERROR` via `send_error(...)` instead of flattening immediately to `send_500(...)`
- Regression evidence:
  - `tests/express/testErrorMiddlewareFailureEscalation.vj`

- [x] Latest lower-layer blocker refinement:

- `express/mod` and the minimal aggregate wrappers were traced to an imported-symbol contract bug below Express itself, and that root-cause line is now repaired in the rebuilt compiler/runtime.
- Imported symbols now preserve canonical linkage/type information strongly enough for:
  - aggregate `createApp()`/`getRoute()` wrappers
  - canonical public type aliases
  - mounted-router aggregate flows
- `express/mod` is no longer blocked on its main app/router/type surface.
- Router namespace-import/member-call crashes are no longer the active Work Package 4 blocker:
  - the old imported-wrapper and aggregate-return contract failures are now covered by green regressions on both the named-import and namespace-import paths
  - current `Router as Mini-App` work is therefore no longer blocked on a live language defect in that lane
  - the next closure priority shifts back to product semantics and public-surface consolidation rather than mount-assembly rescue

Historical execution note (2026-06-21):

- `tests/express/testAppMountLikeHelper.vj` passes for a small exported helper that rebuilds `App` around `useRouter(...)` through a named import.
- `tests/express/testAppMountLikeNsHelper.vj` fails when the same helper uses only `import * as routerLib` plus `routerLib.useRouter(...)`.
- `tests/express/testRouterNamespaceDirectReturn.vj` also fails for a smaller namespace-import direct-return wrapper, proving the remaining bug exists even before rebuilding `App`.
- At the time this was the highest-priority WP4 bug because the structured app mount path behind `appUseRouter(...)` used that same namespace-import path in the canonical mini-app mount surface.
- `appRoutes.vj` now reuses the shared typed middleware merge contract through the public `express/middleware` wrapper; local merge duplication is no longer the active blocker for `appUseRouter`.

- [x] Latest execution note (2026-06-21, later pass):

- The namespace-import direct-return crash was traced to nested imported-function compilation clobbering outer `IRBuilder` state. `src/ir/ir_builder.cpp` now preserves and restores the outer function/block/symbol/loop/defer context around on-demand imported-function compilation.
- With that repair in place, `tests/express/testRouterNamespaceDirectReturn.vj` and `tests/express/testRouterMountMetadata.vj` pass again.
- `stdlib/express/routerRegisterCore.vj` now exports the real typed core param-handler mutator (`setParamHandlerFn`), fixing a broken API surface where router param-handler registration routed through missing or by-name core exports.
- `stdlib/express/router.vj` now keeps route inspection on typed `RouteRecordInfo` helpers instead of the old handwritten route-object parser; the route-table matcher itself continues to use the canonical stored state directly.
- Mounted route prefix normalization now produces `/api/ping` style paths again, and the ad-hoc route-prefix precheck in `matchRoute()` has been removed so canonical matching flows through `pathMatch()` only.
- Remaining WP4 blockers have shifted again:
  - direct route handlers are currently invoked twice on some flows, which points to a lower-level `_call_fn(...)` / direct-dispatch contract issue
  - param-handler dispatch still does not execute even though param routes now match and param metadata is present on the router
  - app-level method-not-allowed error dispatch still needs final repair/verification after the route-matching fixes

- [x] Latest status check (2026-06-24, direction reset):

- The old namespace-import/member-call aggregate-return blocker should now be treated as closed, not as the active planning center.
- Fresh verification on the rebuilt compiler/runtime is green for:
  - `tests/express/testRouterNamespaceDirectReturn.vj`
  - `tests/express/testRouterImportedDirectReturn.vj`
  - `tests/express/testAppRouterFieldToUseRouter.vj`
  - `tests/express/testRouterMergedDirectFields.vj`
  - `tests/express/testAppRebuildWithMergedDirectFields.vj`
  - `tests/express/testRouterMountMetadata.vj`
  - `tests/express/testMountedRouterExample.vj`
  - `tests/express/testNestedRouterParentChildParams.vj`
- Practical consequence:
  - Work Package 4 is no longer blocked by a live mini-app assembly defect below Express
  - the next highest-value work follows Node Express philosophy more closely: keep the onboarding facade small, but freeze the remaining semantics and public tiering honestly
  - that means the active priorities are now:
    - Public API Surface Consolidation (`express/mod` and lower-level tier boundaries)
    - final response/request lifecycle honesty
    - remaining error/middleware contract closure such as async/promise-style failure surfaces

- [x] Latest language-layer closure (2026-06-24, variadic function-type pass):

- A real lower-layer blocker behind future `next(err)` parity is now closed:
  - VJ already supported variadic functions and variadic call dispatch in declarations/runtime
  - but function-type syntax itself did not preserve variadicity, so callback types such as the now-canonical `func(rest: any...) -> void` could not be expressed in user code
- Source-level repair:
  - `include/vj/ast.hpp` now stores `is_variadic` on function type expressions
  - `src/parser/statement.cpp` now parses the canonical named postfix form
    `rest: any...`; prefix and untyped variadic slots are rejected
  - semantic/type-check lowering now preserves function-type variadicity instead of collapsing it back to non-variadic
- Evidence:
  - `zig build test-parser`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testVariadicCallbackContract.vj`
  - Practical consequence:
    - a Node-Express-like single continuation shape for `next()` / `next(err)` is now source-feasible in VJ itself
    - middleware helpers now expose an error-continuation path, so future work can focus on deeper async/promise-style semantics instead of fighting the type system

- [x] Latest execution note (2026-06-21, runtime pass):

- The direct-dispatch runtime defect was traced below Express into `src/vm/vm.cpp::vj_vm_call_value(...)`:
  - re-entrant closure calls were not mirroring the interpreter's `[callee, arg1, ...]` stack contract
  - nested direct calls could also read args from stack-backed memory after stack growth
- That runtime fix is now in place, which closes the old "direct handler runs but `_call_fn(...)` returns false" blocker and restores direct param-handler execution as well.
- `stdlib/express/response.vj` was also rebuilt as a self-contained public response surface so direct route dispatch no longer depends on split-model wrapper round-trips for public `Response` values.
- Remaining WP4 blockers are now reduced to:
  - cross-module `Request` contract instability on mounted/nested route handlers: param handlers see values, but final route handlers still lose `req.params` on the mounted-app path
  - app-level method-not-allowed still not reaching the configured app error handler on `tests/express/testMountedRouterExample.vj`

- [x] Latest execution note (2026-06-24, variadic signature fidelity pass):

- Another lower-layer dispatch defect has now been root-caused and fixed below Express:
  - direct variadic function calls and named `_call_handler(...)` dispatch could lose variadic semantics after semantic typing
  - the break happened because multiple compiler/runtime rebuild paths recreated function signatures with arity only, dropping `is_variadic`
- Repaired source-level contract:
  - `src/ir/ir.cpp` now has an explicit `ir_type_create_function_ex(..., is_variadic)` path and the relevant IR-builder / monomorph rebuild sites use it instead of silently defaulting to non-variadic
  - `src/ir/ir_builder.cpp::ir_builder_ast_type_to_ir(...)` now preserves function variadicity when lowering semantic function types into IR
  - bytecode function definitions now emit `BC_FUNC_FLAG_VARARGS`, and VM/dispatch bytecode reconstruction restores variadic metadata onto `VjFunction`
  - `src/vm/vm.cpp::vj_vm_call_value(...)` now packages variadic args for re-entrant closure calls, matching interpreter behavior instead of only checking fixed arity
- Regression coverage added:
  - `tests/express/testDispatchNamedVariadicContract.vj` now proves both direct
    `collect("x", ...items)` calls and public `std.dispatch.tryNamedCall3(...)`
    dispatch preserve vararg count and values
- Stage 9C impact:
  - Express callback dispatch no longer relies on a fragile non-variadic subset of the language runtime
  - this closes another real language-layer blocker under WP4/WP5 instead of papering over it in framework code

- [x] Latest execution note (2026-06-24, function-array callable inference pass):

- Another root-cause language issue under Express callback transport is now repaired:
  - pushing a function into a fresh empty array (`let arr = []; let arr2 = _array_push(arr, fn)`) still left later indexed values typed as non-callable in the unannotated path
  - that made function values degrade when routed through first-path array construction, which is exactly the class of callable-container bug that later leaks into framework aggregation and middleware/handler state
- Root cause:
  - `type_checker` had no reliable local provenance path from a variable symbol back to its current initializer expression
  - that meant `_array_push(...)` specialization could not prove that a `[any]` source really came from a fresh empty array literal, so it conservatively left the result at `[any]`
- Repaired source-level contract:
  - `TypeChecker` now tracks variable initializer provenance in its own internal cache instead of overloading generic symbol metadata
  - `_array_push(...)` return specialization can now recover “fresh empty array + pushed function value” and preserve the callable element type for the returned array
- Regression coverage:
  - `tests/bugs/testFunctionArrayCallbackArg.vj`
  - `tests/misc/testEmptyArrayPushFunctionPreservesCallable.vj`
- Stage 9C impact:
  - callable values survive a more natural source-level container flow instead of requiring explicit array type annotations
  - this removes another language-layer excuse for framework-local callback transport workarounds

- [x] Latest execution note (2026-06-21, WP4 closeout pass):

- The cross-module `Request` failure was caused by duplicate imported-function compilation in `src/ir/ir_builder.cpp`.
  - imported-module local-helper compilation and exported-entry compilation could both emit the same imported helper
  - the duplicate `stdlib/express/request.vj::getParam(...)` body could be rebuilt with incomplete struct metadata, which miscompiled `req.params`
- The mounted app-level `METHOD_NOT_ALLOWED` miss was caused by merge-time loss of error-middleware JSON metadata in `stdlib/express/middlewareChainCore.vj`; direct error-handler arrays survived, but `run_error_middleware(...)` had no merged metadata entries to iterate.
- The fixes are now in place:
  - imported-module local-helper compilation skips exported entries
  - mounted middleware metadata merge no longer depends on `json.array_push(...)`
- WP4 blocking regressions are now closed:
  - [x] mounted app+router regression with direct handlers and typed param handlers (`tests/express/testMountedRouterExample.vj`)
  - [x] parent+child flattened param visibility in final route handlers (`tests/express/testNestedRouterParentChildParams.vj`)

- [x] Latest execution note (2026-06-21, bytecode-emitter hardening pass):

- The remaining helper regressions were traced below Express into compile-time heap corruption in `src/codegen/bytecode_emitter.cpp`.
- Root cause:
  - several emitter paths still appended raw operand bytes directly into `module->code`
  - those writes did not consistently grow the code buffer first
  - one leftover helper, `bc_emit_call(...)`, still encoded the old immediate-call layout instead of the current `BC_CALL_W` contract
- Repaired paths:
  - jump placeholder offsets
  - `BC_CALL` argc emission
  - closure payload emission
  - capture load/store operands
  - `BC_TRY` placeholder offsets
- Regression impact now closed:
  - [x] `tests/express/testAppRouterFieldToUseRouter.vj`
  - [x] `tests/express/testAppMountLikeHelper.vj`
  - [x] `tests/express/testAppMountLikeNsHelper.vj`
- This confirms the remaining helper/mount instability was a source-level bytecode emitter defect below Express, and it is now fixed at root cause.

- [x] Latest execution note (2026-06-21, native JSON value groundwork):

- The old `std/json` surface was confirmed to be string-centric only: `json.parse(...)` and `json.stringify(...)` normalize JSON strings rather than round-tripping native VJ values.
- That language/runtime gap directly limits Work Package 4 and Work Package 5 because Express still has to lean on compatibility JSON blobs for mutable metadata and shared state bags.
- Native JSON value groundwork is now in progress below Express:
  - VM now has a first-class JSON wrapper object kind
  - `std/json` now exposes native-value APIs such as `parseValue(...)`, `stringifyValue(...)`, `object()`, `array()`, `objectSet(...)`, and `getValueAt(...)`
  - array mutation parity now exists in the lower JSON library as `vj_json_array_set(...)`, not only in string-normalization helpers
- The same language/runtime lane has now advanced one step further:
  - `std/json` exposes `objectKeys(any) -> [string]`
  - the helper is backed by yyjson object iteration in both VM and native runtime paths
  - `Response.headers` now uses a native JSON object as its canonical storage instead of a serialized JSON string bag
  - `Request.headers` and parsed `Request.cookies` now also use native JSON object state as their canonical storage, so request header/cookie helpers and gzip negotiation no longer depend on serialized compatibility bags
- This is intentional Stage 9C work, not a tangent: typed router/app contracts can only fully stop depending on compatibility JSON transport once VJ can carry structured JSON values as runtime values.
- The mount-summary lane has now tightened further too:
  - lower-level app/router helpers expose compatibility mount summaries as native JSON arrays before any legacy string mirror is produced
  - the old router-wide JSON dump helper has since been removed entirely; lower-level inspection now stays on typed route/param/mount records instead of any bulk router payload
  - this reduces one more internal place where Express could teach a compatibility/debug object as if it were enduring framework structure
- The aggregate-facade lane has tightened further too:
  - `express/mod` no longer re-exports `CorsConfig`, `StaticConfig`, `StaticFileResult`, or CORS/static helper entrypoints such as `defaultCorsConfig(...)`, `buildCorsHeaders(...)`, `isPreflightRequest(...)`, `defaultStaticConfig(...)`, `getMimeType(...)`, and `serveStaticFile(...)`
  - those helpers now live only on `express/middleware`, which is closer to Node/Express layering and keeps the aggregate entrypoint focused on app/router/request/response composition
- Another remaining response transport seam has now tightened too:
  - `express/responseCore::sendJsonp(...)` no longer treats JSONP as a string-only response lane
  - the canonical path now accepts native VJ/JSON payloads and serializes them through the shared `std/json` substrate; already-serialized response JSON strings are no longer a product API
  - that ingress normalization is no longer private to `responseCore`; `std/json::canonicalText(...)` now owns the lower-layer “serialized JSON string vs ordinary string vs native JSON value” contract
- The template-config lane has now tightened in the same direction:
  - `express/template::templateConfigFromValue(...)` is now the canonical config constructor, and `templateConfigFromJson(...)` has been removed
  - `templateRenderFileWithConfig*` helpers accept native config values on the canonical path, and serialized config JSON ingress is removed
  - the lower template module now says that directly in its naming too: `templateRenderFileWithConfig*` is canonical, while the old `templateRenderFileJson*` aliases are gone
- The template-data lane has now been aligned to that same product truth:
  - app-aware `express/mod` render helpers and response-level render helpers no longer pretend render data is string-only
  - the public signatures now accept native values on the canonical path, matching the internal merge/render contract that was already object-native
- The lower JSON access lane also moved one step closer to product shape:
  - request creation now parses the inbound event once into native JSON object state and reads typed fields from that parsed object instead of repeatedly walking the raw JSON string with `_json_get(...)`
  - this keeps the hottest request bootstrap path on native JSON values even before broader std/json typed-getter surface work is fully productized
  - the lower typed getter ladder is now symmetric across object, array, and path access (`objectGet*`, `arrayGet*`, `getValueAt*`), which lets Express continue deleting generic `any` JSON reads instead of inventing framework-local narrowing helpers
  - the path-access lane now also traverses ordinary VJ array roots, not only native JSON wrapper roots, which removes one more representation leak from mixed Express/native JSON flows
  - `stdlib/std/array.vj` now exposes generic array helpers as real `[any]` array operations at the source layer instead of a stale `[int]`-only facade or raw `any` passthrough, so JSON-derived arrays keep both usability and visible array shape through ordinary standard-library calls
  - empty array literals now infer/type-check as `[any]` rather than `[unknown]`, which closes the last obvious source-level excuse for building mixed JSON-ish arrays with private `_array_push(...)` scaffolding
  - `_array_new` is now registered consistently as a 0-argument builtin in both semantic analysis and VM dispatch, which removes the old public-stdlib/runtime arity split behind `std/array::newArray()`
  - `_array_pop` now follows one consistent cross-lane contract too: native runtime returns the removed element instead of the array handle, matching the VM/runtime product behavior behind `std/array::pop(...)`
  - `_array_get_at` now also matches VM semantics on the native lane: out-of-bounds reads return `null` rather than a raw zero bit-pattern, so array indexing keeps one language-visible "missing element" contract across execution targets
  - the same null-input cleanup now covers the remaining mutators too: native `_array_push`, `_array_set`, `_array_reverse`, and `_array_sort` return language-visible `null` on null input, matching VM behavior instead of leaking raw zero handles

- [x] Latest execution note (2026-06-21, JSON backend convergence):

- A new lower-layer cleanup line is now active under the same Stage 9C goal:
  - project-owned JSON paths must converge on `yyjson` only
  - `cJSON` fallback code is no longer acceptable as a supported substrate for Express commercialization
- Why this sits inside Stage 9C instead of outside it:
  - Work Package 4 and Work Package 5 both depend on removing compatibility-only JSON transport
  - that transport cannot be retired cleanly while runtime/config/stdlib JSON behavior still depends on two different native backends
- Immediate execution rule:
  - if a remaining Express typed-contract cleanup is blocked by JSON backend divergence, fix the lower-layer JSON substrate directly instead of adding more framework-side normalization

- [x] Latest execution note (2026-06-22, yyjson-only convergence pass):

- The source-level convergence step is now materially complete for active project-owned paths:
  - `src/vm/vm_stdlib_json.cpp` no longer carries a `cJSON` fallback branch
  - `build.zig` no longer keeps the main executable on a project-owned `VJ_USE_YYJSON` switch
- Consequence for next execution order:
  - Work Package 4 and Work Package 5 should now treat `yyjson` as the only live substrate
  - remaining cleanup should focus on deleting compatibility JSON transport from Express contracts, not on preserving backend-agnostic wrappers

- [x] Latest execution note (2026-06-24, yyjson-only enforcement pass):

- The `yyjson` decision is now enforced at repository level, not just described in Stage 9C notes:
  - `scripts/quality/lint.sh quick` now fails when project-owned code reintroduces `cJSON`, `vendor/cJSON`, or `VJ_USE_YYJSON`
  - third-party inventory and policy docs now classify `yyjson` as the active runtime dependency and `cJSON` as legacy-only cleanup inventory
- Why this matters for Work Package 4 / 5:
  - typed router/app contract cleanup depends on a stable lower JSON substrate
- without an enforcement layer, future language/runtime edits could silently re-open backend-split behavior and re-contaminate Express commercialization work

- [x] Latest execution note (2026-06-24, transport semantics pass):

- Another important Stage 9C blocker is now confirmed below Express itself in the HTTP transport/backend layer:
  - `responseCore` and `appServer` can now describe richer HTTP semantics (`Allow`, explicit `Content-Type`, `HEAD`/`OPTIONS` behavior), but commercialization still depends on the backend honoring those headers and method rules on the wire
- Root-cause fixes now landed below the framework:
  - `src/vm/net_backend_libhv.cpp::vj_net_server_reply(...)` now parses raw CRLF header lines instead of silently collapsing response output to a default content type
  - the backend now preserves `HEAD` no-body semantics at transport write time while still emitting the computed `Content-Length`
  - vendored `libhv` `HttpService::Any(...)` now includes `OPTIONS`, which was previously missing and caused real HTTP `OPTIONS` requests to fail with backend-generated `501 Not Implemented` before VJ Express could answer them
- Verified wire-level improvement:
  - real `curl -X OPTIONS /docs` now returns `204` with `Allow: GET, HEAD, OPTIONS`
  - real `curl -I /docs` now returns headers only with no response body bytes
- Follow-up closure after the parameter-rebind language fix:
  - the live HTTP transport fixture now also emits custom response headers on wire again (`X-Transport-Test` visible on both `HEAD` and `GET`)
  - this confirms the last visible custom-header gap was not a separate framework-level router bug; it was coupled to the lower IR/local-storage defect that had been hiding reassigned `Response` state before send
  - transport/backend fidelity still matters, but this specific custom-header blocker is now closed

- [x] Latest execution note (2026-06-24, router debug/native-value pass):

- Another small but important compatibility-transport leak is now closed inside the Express router surface:
  - `middlewareChainCore::middlewareEntriesValue(...)` still exposes a native JSON value view where a JSON-shaped diagnostic is actually useful
  - `router::matchRoute(...)` no longer stringifies compatibility JSON and immediately parses it back just to build debug/result payloads
- Why this matters:
  - it removes one more internal place where router/app state was still treated as text-first metadata
  - Work Package 4 and Work Package 5 need this kind of cleanup repeatedly so the remaining public contract converges on typed/native state instead of serialized shadow payloads

- [x] Latest execution note (2026-06-24, error-details native-value pass):

- The next compatibility-transport seam was the Express error details contract:
  - request/handler/param/method-not-allowed detail builders were still assembling JSON text eagerly
  - runtime dispatch-failure enrichment then had to parse those strings back into native JSON, patch them, and stringify again
- Root-cause cleanup now in place:
  - `errorCore` now exposes native-value detail builders alongside the legacy string helpers
  - `appServer` direct runtime-error and method-not-allowed paths now enrich/build details on native JSON values first and stringify only at the final `HttpError.details` boundary
- Why this matters:
  - this removes another hot-path stringify/parse/stringify loop from the active Express runtime
  - the remaining Stage 9C work can keep shrinking compatibility string transport instead of treating error details as a permanently text-first contract

- [x] Latest execution note (2026-06-24, template data native-value pass):

- The template/view lane was still carrying one of the remaining active stringify/parse loops:
  - app locals, response locals, and explicit render data were merged into JSON text first
  - render/layout helpers then normalized that text back into objects before interpolation
- Root-cause cleanup now in place:
  - `express/template` now exposes `templateMergeDataValue(...)` and `templateComposeDataValue(...)` as the canonical merge contract
  - file render, inline render, and layout render helpers now accept native values on the active path
  - layout rendering now injects `body` by mutating a normalized native object instead of calling `_json_set(...)` on serialized JSON text
  - `express/response`, `express/viewSupport`, and aggregate `express/mod` template flows now use the value-native merge helpers internally
- Why this matters:
  - it removes another product-visible place where Express was still treating structured state as transport text
  - it moves Work Package 5 closer to a clean public contract where string JSON helpers are thin compatibility wrappers, not the internal truth

- [x] Latest execution note (2026-06-24, request event parse-once pass; updated 2026-06-25):

- Another active string-ingress seam has now been narrowed at the request/server boundary:
  - the server/transport boundary parses raw event text into a native JSON object once
  - `appServer.dispatchRequest(...)` had still been peeking `event_json.type` through `_json_get(...)` before handing the same payload into request creation
- The lower contract is now tighter:
  - `express/request` now exposes `createRequest(event: any) -> Request` as the native-event constructor
  - the old string-ingress `createRequest(event_json)` wrapper has been removed from the request module
  - `appServer.dispatchRequest(...)` now parses the event once, validates `type` from the native object, and reuses that same object for request construction
  - regression expanded: `tests/express/testRequestWithParamsTypedContract.vj`
- Result:
- the active server ingress path no longer double-treats the same event as both raw transport JSON and structured request state

- [x] Latest execution note (2026-06-25, facade + issues alignment pass):

- `docs/express/KNOWN_ISSUES.md` is now aligned with runtime closure so it no longer keeps router param-order guidance in active status.
- this keeps execution evidence and onboarding guidance consistent, which is required by Work Package 11 and Work Package 12 closure criteria.
- status: active docs audit checkpoint for `response/view/render` and `response/request` helper leakage in `express/mod` is green from current facades.

- [x] Latest execution note (2026-06-24, request/server text-contract cleanup pass):

- Another low-level contract seam has been tightened in the active Express request path:
  - request helpers and server dispatch still had many user-visible branches spelling “has meaningful text” as ad hoc `string.len(...) > 0` and `== 0`
  - that kept request parsing, header/cookie negotiation, direct-handler fallback, and startup/shutdown error reporting on duplicated string-presence rules
- Root-cause cleanup now in place:
  - `std/string::hasText(...)` is now the active contract inside `express/request`, `express/appServer`, and the active route-registration helpers in `express/appRoutes`
  - query/original-url assembly, forwarded-IP extraction, content negotiation, cookie parsing, middleware/param-handler lookup guards, security-header assembly, and server error-message fallback now read through the same lower-layer predicate
  - `express/app` comments were aligned with current behavior too: effective compatibility mount reads no longer claim a raw `sub_routers` fallback path
- Why this matters:
  - Node Express treats `req`/`res` as the hot-path lifecycle objects of the middleware stack; duplicated local string-shape rules in those modules become product debt very quickly
  - this is not cosmetic cleanup; it reduces one more framework-private semantic dialect and keeps Stage 9C moving toward language-level contracts instead of Express-local heuristics

- [x] Latest execution note (2026-06-24, stack-shared text-contract pass):

- The same cleanup line has now been pushed one layer wider across the middleware/response/app substrate:
  - middleware mount-path matching, response header append/vary logic, cookie header scanning, and app env/view defaults still had their own raw `string.len(...)` presence checks
  - those are not isolated helpers; they sit directly under the middleware stack / response lifecycle / app bootstrap contract
- Root-cause cleanup now in place:
  - `middlewareChainCore::middlewarePathMatches(...)` and prefix normalization now use `std/string::hasText(...)`
  - `middlewareCore` path matching, CSP/security header assembly, and gzip-accept checks now use the same lower-layer text predicate
  - `response::appendHeader(...)` and `responseModelCore::setVary(...)` now share the same presence contract instead of open-coding empty-header checks
  - `cookieSupport::lookupCookieValue(...)` now scans on the same `hasText(...)` contract used by request cookie parsing
  - `app::getEnvFromSystem(...)`, `getViewsDir(...)`, `getViewExtension(...)`, and `isViewCacheEnabled(...)` now use the same lower-layer defaulting rule
- Why this matters:
  - this pushes the product shape closer to Node Express's actual architecture: the app is a middleware stack and req/res are lifecycle objects, so the shared substrate under those surfaces must have one semantic rule-set
  - it also lowers the odds that Work Package 5 reintroduces inconsistent GA behavior simply because different lower modules disagree about what counts as “present text”

- [x] Latest execution note (2026-06-24, express-wide text-contract completion pass):

- The text-presence cleanup line has now been completed across the entire `stdlib/express` tree:
  - router path/prefix/param matching, router-register prefix normalization, response-core accept/etag/gzip checks, radix-router insert/search, middleware facade helpers, template missing-view/layout checks, and testing helpers were the remaining holdouts
  - a stale aggregate-surface regression was also corrected on the same pass: template-local integration tests were still importing `createResponse(...)` from `express/mod` even though Stage 9C had intentionally kept response fabrication on `express/response`
- Result:
  - active `stdlib/express` code no longer spells text presence as raw `string.len(...) > 0` or `== 0`
  - the remaining language for “is there meaningful text here?” is the lower-layer `std/string::hasText(...)` contract
  - template/view tests now align with the current GA aggregate-surface rule: `express/mod` stays thin, while low-level request/response factories remain on split modules
- Why this matters:
  - this is a real product-shape cleanup, not only style cleanup; Node Express succeeds partly because its thin facade sits on one coherent internal stack contract instead of many near-duplicate local heuristics
  - Work Package 4 mini-app behavior and Work Package 5 surface consolidation are both safer once lower modules stop disagreeing about the most basic string-presence semantics

- [x] Latest execution note (2026-06-24, aggregate-boundary + raw-mirror alignment pass):

- Two remaining Stage 9C consistency gaps were closed together:
  - `stdlib/express/mod.vj` still carried a couple of low-level mounted-router imports that no longer belonged to the thin GA facade, even though the exported surface had already been narrowed
  - some Stage 9C docs still described `compatMount*` readers as if they could fall back to raw `App.sub_routers`, even though the implementation had already removed that read path
- Cleanup now in place:
  - the aggregate module import surface was tightened again so `express/mod` does not even locally drag along unused full-record mounted-router helpers
  - framework docs and execution notes were updated so older compat-mount language no longer reads like a live contract; the app surface now uses structured mount records only
- Why this matters:
  - Node Express keeps its public onboarding surface thin because low-level object-graph details do not leak back upward accidentally
  - Stage 9C needs the same discipline here: once a fallback or helper is demoted below GA, both code and docs have to stop treating it as part of the living public/runtime story

- [x] Latest execution note (2026-06-24, aggregate mount-slice count demotion pass):

- Another aggregate-facade trim has now been applied on top of the earlier mounted-router record demotion:
  - `express/mod` was still exporting app/router mount helpers like `*RouteCountAt(...)` and `*ParamHandlerCountAt(...)`
  - those are typed and useful, but they still describe internal mount-slice bookkeeping more than an Express-like first-path facade
- Cleanup now in place:
  - `express/mod` now keeps only the thinnest mounted-router onboarding view (`*Count` and `*PrefixAt`)
  - route-count / param-handler-count mount helpers remain fully supported on lower-level `express/app` and `express/routerCore`
  - aggregate regression coverage was updated so mount bookkeeping assertions use the lower-level structured modules directly
- The same trim has now gone one step further:
  - router-side aggregate mount counters/prefix readers are no longer part of `express/mod` either
  - callers inspecting router-internal mount slices now do that explicitly through `express/routerCore`, which is a better architectural match for the information they are asking for
  - app-side mounted-router count/prefix introspection has also been demoted out of `express/mod`; callers that want mount bookkeeping now opt into `express/app` directly
- Why this matters:
  - this moves the public surface one step closer to Node Express philosophy: the default import should help people compose apps and routers, not teach them the framework's internal flattened mount slices
  - Work Package 5 is specifically about deleting this kind of accidental public surface, not only adding nicer wrappers
- this keeps the hottest Express runtime entrypoint aligned with the same parse-once/native-object direction already used in request headers, cookies, params, template data, and response payloads

- [x] Latest execution note (2026-06-24, aggregate lifecycle demotion pass):

- The `express/mod` facade is now thinner in one more product-facing way:
  - explicit server-handle lifecycle (`ServerHandle`, `startServer`, `isServerRunning`, `pollServer`, `stopServer`) no longer lives on the aggregate onboarding surface
  - those helpers remain supported on `express/appServer`, while `express/mod` keeps non-blocking `listen(...)` as the first-path runtime entry and `run(...)` as explicit blocking loop ownership
- Why this matters:
  - it aligns the default VJ Express facade more closely with Node/Express philosophy: a small app/router/middleware surface first, lower runtime ownership details only when intentionally imported
  - it removes another place where aggregate users needed internal-server concepts before they needed ordinary routing/middleware composition

- [x] Latest execution note (2026-06-24, aggregate boundary tightening pass):

- The same Node/Express-style facade rule is now being applied more consistently across handler-facing helpers too:
  - `express/mod` is the onboarding facade for app/router/middleware/view flows
  - lower-level request/response object construction such as `createRequest(...)` and `createResponse(...)` stays on split modules instead of reappearing on the aggregate surface
- Why this matters:
  - Node/Express exposes a small default surface around `express()` / `Router()` / `res` helpers, not a bag of internal object-factory hooks
  - keeping request/response fabrication off the aggregate import reduces API drift and forces Stage 9C work toward a cleaner public contract instead of an ever-wider migration bundle

- [x] Latest execution note (2026-06-24, middleware-chain native-value truth pass; updated 2026-06-25):

- Another internal Express state holder has now crossed the same line from compatibility text to structured truth:
  - `middlewareChainCore::MiddlewareChain.entry_records` now stores typed `MiddlewareEntryRecord[]` state instead of serialized JSON text
  - the old duplicate `MiddlewareChain.middlewares` alias has since been removed, so the canonical state is one typed record array plus derived debug/compat views
  - `middlewareEntriesJson(...)` has now been removed from the public Express middleware surface
  - `middlewareEntriesValue(...)` is the structured native inspection boundary when lower-level tests/tools need to inspect entries
- Why this matters:
  - Node/Express middleware stacks are internal structured runtime state, not mutable JSON strings
  - Work Package 4 / 5 cannot honestly claim typed mini-app/runtime closure while active middleware-chain state still depends on string mirrors
- Regression coverage:
  - `tests/express/testMiddlewareChainNativeValueContract.vj`
  - `tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj`
  - `tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj`

- [x] Latest execution note (2026-06-24, std-json array-length naming cleanup):

- Another small but important language-surface leak has now been corrected below Express:
  - the only obvious public array-length helper on native JSON/VJ arrays had been `arrayLength(...)`
  - that `Value` suffix exposed implementation history instead of a product-grade collection contract
- Source-level cleanup:
  - `std/json` now exposes canonical `arrayLength(arr)`
  - snake_case parity now also exists at the cleaner contract name via `array_length(...)`
- Why this matters:
  - Express cleanup should not have to speak in implementation-shaped stdlib names when the underlying contract is simply “array length”
  - this is the same Stage 9C rule in miniature: when the framework keeps surfacing a lower-layer naming defect, fix the lower layer rather than normalize around it in framework code

- [x] Latest execution note (2026-06-24, std-json object-keys naming cleanup):

- The same lower-layer naming cleanup has now continued on the object side:
  - the only obvious typed key-list helper had been `objectKeys(...)`
  - that again exposed implementation history instead of a product-grade object contract
- Source-level cleanup:
  - `std/json` now exposes canonical `objectKeys(obj)`
  - snake_case parity now also exists at the cleaner contract name via `object_keys(...)`
- Why this matters:
  - Express and other stdlib consumers should not need to encode “value wrapper” history into ordinary object-key reads
  - this keeps the language surface moving toward the same minimalist/product-grade shape we want from the framework facade

- [x] Latest execution note (2026-06-24, std-json object-field-view and string-array naming cleanup):

- The same naming cleanup has now continued into two more typed helper lanes:
  - `objectStringFields(...)` is canonical
  - `stringArray(...)` is canonical
- Source-level cleanup:
  - snake_case parity also exists at the cleaner names via `object_string_fields(...)` and `string_array(...)`
  - active Express callers such as request param reconstruction, response header assembly, and template cache restore now use the cleaner canonical names
- Why this matters:
  - these helpers are ordinary object/array shaping operations, not implementation-detail entrypoints
  - if lower-layer names keep advertising wrapper history, framework code will keep inheriting that product smell even when the runtime contract itself is sound

- [x] Latest execution note (2026-06-24, std-json parse-normalize-clone-text naming cleanup):

- The same product-language cleanup has now reached the core native-value helper set:
  - canonical names now include `parseObject(...)`, `parseArray(...)`, `normalizeObject(...)`, `mergeObject(...)`, `clone(...)`, and `text(...)`
- Source-level cleanup:
  - active Express callers now use the cleaner canonical names for request-event parsing, template-data normalization/merge, header assembly, app/settings cloning, error-details list parsing, and similar paths
  - alias coverage was expanded in `tests/express/testJsonNodeTypeRegression.vj`
- Why this matters:
  - these are the core user-facing verbs of the JSON/native-value substrate, so implementation-history naming here directly contaminates framework code above it
  - this is exactly the Stage 9C rule: when Express keeps inheriting awkward lower-layer language, fix the language surface itself instead of letting the framework normalize around it forever

- [x] Latest execution note (2026-06-24, app-model runtime decoupling pass):

- The same architecture cleanup has now moved one layer deeper than `express/mod`:
  - `express/app::App` no longer stores `server_id`, `port`, or `running`
  - live server lifecycle now belongs only to `express/appServer::ServerHandle`
- Why this matters:
  - it removes a false product contract where `App` looked like a mutable live server object even though `listen(...)` never wrote those fields back
  - it aligns VJ Express more closely with Node/Express architecture, where the app object is primarily the routing/middleware/config container and explicit server ownership is separate

- [x] Latest execution note (2026-06-24, testing-ingress native-event pass):

- Another string-first seam has now been removed from the Express support layer:
  - `express/testing::MockRequest.params` now carries native JSON object state, not serialized JSON text
  - `mockRequestToRequest(...)` no longer hand-builds event JSON strings; it now constructs a native event object and delegates to `createRequest(...)`
  - `MockResponse.headers_sent` also now uses a native JSON array instead of serialized JSON text
- Why this matters:
  - it removes a fragile helper-only transport path where request bodies/headers could be corrupted by manual JSON string assembly before framework logic ever ran
  - it keeps testing/support surfaces on the same native-value request contract already used by the active app-server ingress path

- [x] Latest execution note (2026-06-24, radix-router native tree pass; updated 2026-06-25):

- Another internal serialized-JSON dependency has now been demoted inside the Express router family:
  - `stdlib/express/radixRouter.vj` now stores its state as a native route index object with `routes` and `route_count`
  - the old tree-shaped `RadixTree.root` contract is no longer the active shape; matching now runs over structured route records directly
  - `radixSearch(...)` now returns a native result object instead of serializing the match result back to JSON text for compatibility
- Why this matters:
  - it removes one more place where router internals were paying stringify/parse costs just to emulate mutable structure
  - it is the same Stage 9C direction as the main app/router cleanup: keep structured runtime state native, and delete compatibility boundaries when they are not part of the product contract
- Regression coverage:
  - `tests/express/testRadixRouterNativeTreeContract.vj`
  - `tests/debug/testWithComplexImports.vj`

- [x] Latest execution note (2026-06-24, native callable-value + shared type-expr pass):

- Another active Stage 9C risk was traced below Express into the language native pipeline and legacy parser boundary, not into router/app business logic:
  - native LLVM lowering still rejected `IR_CLOSURE`, so zero-capture function values stored in structs or other containers could not survive real executable builds
  - typed lambda params in the recursive-descent parser were also not using the shared type-expression parser, which left `type_expr` uninitialized and could crash IR building on native compile-from-source regressions
- Root-cause closure now in place:
  - `src/codegen/llvm_backend.cpp` now lowers zero-capture `IR_CLOSURE` / `IR_LOAD_FUNC` values as pointer-like callable carriers instead of failing native compilation
  - `src/parser/statement.cpp::parse_type_expr(...)` is now a shared parser entrypoint, and `src/parser/expression.cpp` uses it for typed lambda params instead of consuming a bare identifier only
  - lambda param records now initialize `type_expr` deterministically and preserve named-type metadata when applicable
- Regression/evidence:
  - `zig build test-native-pipeline`
  - `tests/codegen/test_native_pipeline.cpp` now includes `native_pipeline_runs_struct_function_field_contract`
- Stage 9C impact:
  - Express no longer has to treat native function-value transport as an unverified edge under mounted router callbacks, middleware lists, or future typed metadata holders
  - Work Package 4 / 5 can keep deleting compatibility JSON/state scaffolding without re-opening a lower-layer “function value exists in VM only” trap

- [x] Latest execution note (2026-06-24, native-value boundary tightening pass):

- Another small but real stringify/parse seam has now been removed from active Express internals:
  - route-match compatibility results were still rebuilding `params` by first stringifying typed `RequestParam[]` pairs and then parsing that JSON string back into a native object
  - app-side typed compat-mount record mirroring also used to build the native summary array only implicitly through a string-first helper before that lane was deleted
- Cleanup now in place:
- `stdlib/express/router.vj` now returns typed route params directly from `pathExtractParams(...)` and no longer routes them through a serialized JSON boundary
  - `stdlib/express/app.vj` now has a native `compat_mount_summary_value_from_records(...)` helper and derives the raw mirror string from that value helper only at the final legacy boundary
- Why this matters:
  - it keeps more of Work Package 4’s remaining compat surface on top of the same native JSON value contract that Stage 9C has been building below Express
  - it removes another pair of internal places where active code still treated typed/native state as transport text first

- [x] Latest execution note (2026-06-24, named error-handler payload evidence pass):

- A remaining commercialization question under the error pipeline was whether named handler dispatch only looked typed on the VM lane while still degrading structured payloads in other execution paths.
- Evidence now added at both framework and native levels:
  - `tests/express/testThrowErrorPipelineContract.vj` proves app-level and router-level named error handlers receive typed `HttpError` values with readable `code` / `details`
  - `tests/codegen/test_native_pipeline.cpp` now includes `native_pipeline_runs_named_dispatch_struct_arg_contract`, proving native `_call_handler(...)` can carry a struct payload by name-dispatch as well
- Why this matters:
  - Stage 9C no longer has to treat named error middleware as a second-class or VM-only payload path
  - Work Package 5 can keep classifying named registration as legacy/public-surface debt without assuming the lower runtime still requires stringifying structured errors to make that path work

- [x] Latest execution note (2026-06-24, std-json coercion helper pass):

- Another recurring Express cleanup pattern has now been pushed down into the standard library instead of repeated ad hoc in framework modules:
  - request creation, template-data normalization, response-format handler parsing, compat-mount raw-summary parsing, and method-not-allowed detail parsing all needed the same “parse JSON and coerce to object/array or return a safe empty value” behavior
  - keeping that logic scattered in `express/request`, `express/template`, `express/app`, and similar files would leave Work Package 4 / 5 chasing the same string-ingress bug class in multiple places
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `parseObject(...)` / `parseArray(...)` plus snake_case aliases
  - active Express callers now reuse those helpers instead of local parse-and-check copies
- Why this matters:
  - it strengthens the lower JSON substrate so Express can keep deleting string-first compatibility handling without rebuilding object/array coercion logic per module
  - it is another example of the Stage 9C rule in practice: when framework cleanup keeps repeating the same normalization pattern, prefer making it a real language/stdlib capability

- [x] Latest execution note (2026-06-24, std-json string-array normalization pass):

- Another repeated framework-local normalization pattern has now been pushed down into `std/json`:
  - template cache restore and similar helper paths still needed a safe way to turn a native/JSON array into a typed `[string]` surface
  - keeping that logic inside `express/template` would leave a product-hostile gap where array normalization behavior depended on which framework module happened to need it first
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `stringArray(...)` plus the snake_case alias `string_array(...)`
  - `express/template` now uses the stdlib helper instead of its own private array-to-string coercion loop
  - request-param rebuild helpers later removed the string ingress entirely, keeping request-param coercion on native objects or typed `RequestParam[]`
- Why this matters:
  - it removes another small but real reason for Express internals to drift apart in how they coerce structured JSON values into typed VJ surfaces
  - it keeps Work Package 4 / 5 pointed at deleting compatibility transport, not babysitting per-module coercion helpers

- [x] Latest execution note (2026-06-24, std-json object-normalization pass):

- The same cleanup pattern has now been pushed one step further down into the standard library:
  - `express/template` still carried its own private “null/json/string -> object or empty object” normalization helper for render data and cache restore
  - leaving that logic private would keep object-normalization semantics fragmented across framework modules even after the earlier parse/coercion cleanup
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `normalizeObject(...)` plus the snake_case alias `normalize_object(...)`
  - `express/template` now reuses that stdlib helper instead of maintaining its own private object-normalization contract
- Why this matters:
  - it keeps one more repeated string/native-object ingress pattern inside the language/stdlib layer instead of scattering it through Express internals
  - this is exactly the Stage 9C product direction: when the framework keeps repeating the same structured-value recovery rule, make it a real lower-layer capability

- [x] Latest execution note (2026-06-24, std-json safe object-read pass):

- Another repeated Express-side micro-contract has now been promoted into the standard library:
  - multiple framework modules still carried their own “if value is an object, then has/get this field, otherwise return empty/default” guard patterns
  - that kind of defensive field-read logic belongs in the JSON/value substrate, not copied into testing helpers, compat-summary readers, gzip negotiation, and similar framework call sites
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes safe maybe-object readers such as `readObjectString(...)`, `readObjectInt(...)`, `readObjectBool(...)`, `readObjectObject(...)`, `readObjectArray(...)`, and `hasObjectField(...)` plus snake_case aliases
  - active Express callers now use those helpers instead of repeating `nodeType(...) == "object"` + `objectHas(...)` guards inline
- Why this matters:
  - it removes another class of duplicated structured-value handling from Express internals
  - it further shifts Work Package 4 / 5 from “framework-specific defensive JSON reading” toward real shared language/stdlib contracts

- [x] Latest execution note (2026-06-24, std-json default-read consolidation pass):

- The next repeated config-ingress rule has now been lifted below Express too:
  - framework modules still kept writing local `objectHas(...) + objectGet* (...)` branches only to preserve field defaults like `true`, `"./views"`, or `".html"`
  - that is not an Express-specific behavior; it is a missing JSON/value convenience contract
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `readObject(...)`, `readObjectStringDefault(...)`, `readObjectIntDefault(...)`, and `readObjectBoolDefault(...)` plus snake_case aliases
  - `express/template` now builds `TemplateConfig` through those stdlib defaults instead of carrying bespoke per-field fallback code
  - `express/app`, `express/responseModelCore`, `express/responseCore`, and `express/appServer` now consume the same safe/default-read helpers for settings, locals, response format handlers, and request-event ingress
- Why this matters:
  - it removes one more configuration micro-contract from framework code and makes it part of the shared language surface
  - this is the right Stage 9C direction: when multiple Express modules repeat the same defensive read pattern, the product fix is a stdlib capability, not another framework helper

- [x] Latest execution note (2026-06-24, raw compat-mirror demotion pass):

- Another lingering half-compat contract has now been closed on the app mount lane:
  - `App.sub_routers` had already been described as a legacy mirror, but `express/app` still kept a last-resort fallback that reparsed that raw string when typed compat slices and structured mount slices were absent
  - that meant a compatibility field could still silently behave like a runtime source of truth
- Source-level closure now in place:
  - `appWithCompatMountMetadata(...)` used to normalize raw ingress into typed `CompatMountInfo[]` immediately and rebuild `sub_routers` from those typed records in canonical form; that compat lane has since been removed
  - `effective_compat_mounts(app)` used to trust typed compat records first and structured mounted-router slices second; the current app model now uses structured mounted-router records only
  - new regression: `tests/express/testAppCompatMountRawMirrorNotSource.vj`
- Why this matters:
  - it removes one more backdoor where compatibility JSON could influence behavior after the typed contract had already been established
  - this is a direct Work Package 4/5 win: `sub_routers` is now materially closer to a pure legacy ingress/mirror field instead of a shadow runtime contract

- [x] Latest execution note (2026-06-24, std-json object-string-field view pass):

- Another repeated object-walk micro-contract has now moved below Express:
  - request param rebuilding and response header emission were still each hand-writing the same `objectKeys(...)` + `objectGetString(...)` loop
  - that loop is not framework behavior; it is a missing JSON/view helper in the standard library
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `StringField` plus `objectStringFields(...)` and snake_case `object_string_fields(...)`
  - the helper returns a typed `[StringField]` projection for maybe-object values and stringifies non-string field values into a stable textual representation
  - `express/request` now rebuilds typed route params through that shared helper
  - `express/responseCore` now emits custom headers through that shared helper instead of manually walking object keys
- Why this matters:
  - it removes another duplicated object-iteration rule from Express internals
  - it keeps the product moving in the right direction: shared structured-value traversal belongs in `std/json`, not in every framework subsystem that happens to need string fields

- [x] Latest execution note (2026-06-24, std-json guaranteed-object-merge pass):

- Another tiny but repeated merge-defense rule has now moved below Express:
  - template data composition was still normalizing both inputs, calling `mergeValue(...)`, and then locally re-checking whether the result was still an object
  - that guarantee belongs in the JSON/object substrate, not in every framework caller that wants an object merge
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `mergeObject(...)` plus snake_case `merge_object(...)`
  - the helper normalizes both operands to objects, merges them, and guarantees an object-shaped native JSON result
  - `express/template::templateMergeDataValue(...)` now delegates directly to that lower-layer contract instead of carrying its own post-merge object guard
- Why this matters:
  - it removes another framework-local “merge then re-validate object” micro-contract
  - it continues the Stage 9C pattern: when Express repeats a structured-value invariant, the right fix is to teach `std/json` that invariant directly

- [x] Latest execution note (2026-06-24, std-json loose string-ingress pass):

- Another framework-owned JSON-string rule has now moved below Express:
  - `errorCore` still owned its own “if this string is valid JSON, parse it; otherwise keep the raw string” logic for error details
  - the older response JSON-value helper owned a sibling “can this string be parsed as a JSON value?” check before dispatch
  - these are not Express contracts; they are shared string-to-native JSON ingress rules
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes canonical `canParse(...)` / `can_parse(...)`
  - `stdlib/std/json.vj` now also exposes canonical `parseLoose(...)` / `parse_loose(...)`
  - `express/errorCore::normalizeErrorDetailsValue(...)` now delegates its loose string-ingress behavior to that stdlib helper
  - the later response public-surface consolidation removed the JSON-string send helper entirely, leaving this lower-layer rule available for true parsing/coercion call sites instead of response sending
- Why this matters:
  - it removes another product-relevant parsing rule from framework internals
  - it keeps Stage 9C moving toward a real language/stdlib substrate where JSON string ingress semantics are defined once and consumed everywhere

- [x] Latest execution note (2026-06-24, std-json text-projection pass):

- Another user-visible rendering rule has now moved below Express:
  - template interpolation still treated object fields as “string or empty”, which meant numbers, booleans, and nested objects were not rendered through any shared contract
  - that text-projection rule should live in `std/json`, not inside template rendering logic
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `text(...)` / `text_value(...)`
  - it also exposes `readObjectText(...)`, `readObjectTextDefault(...)`, and snake_case aliases
  - string values stay unquoted, while other JSON-compatible values stringify into stable display text
  - `express/template::templateRender(...)` now uses that lower-layer text contract for variable interpolation
  - regression coverage now proves template rendering handles numeric, boolean, and object values without a framework-local workaround
- Why this matters:
  - it turns another framework-private presentation rule into a real standard-library capability
  - it directly improves product quality: template rendering now behaves like a serious framework instead of silently dropping non-string values

- [x] Latest execution note (2026-06-24, safe-read edge cleanup pass):

- The remaining edge-callers have now also been moved onto the same lower JSON read contract:
  - request event bootstrapping still used raw `objectGet* (...)` reads on the parsed event object
  - response format-handler decoding still kept one last explicit `nodeType(...) == "object"` guard before filling defaults
- Source-level closure now in place:
  - `express/request::createRequest(...)` now uses `std/json` safe maybe-object readers for method/body/ids/headers instead of raw object getters
  - `express/responseCore::response_format_handlers_from_value(...)` now relies entirely on the shared `readObject* (...)` / `readObject(...)` contract and no longer carries its own object guard
  - regression coverage now proves malformed/non-object request-event ingress falls back through the same stdlib defaults instead of depending on caller discipline
  - `src/vm/net_backend_libhv.cpp` `vj_net_url_decode(...)` now guards `%` decode paths with explicit `p[1]/p[2]` bounds checks; malformed/truncated encodings now cannot read out of bounds before falling back to literal byte copy.
- Why this matters:
  - it closes the last obvious framework-owned edge reads in active Express code
  - at this point the structured JSON read contract is not just available in `std/json`; it is the actual live substrate for the request/response/template lanes

- [x] Latest execution note (2026-06-24, std-json native-kind predicate pass):

- Another small but user-facing branch rule has now moved below Express:
  - `errorCore` still switched on raw `json.valueType(...) == "null" / "string" / "json"` text to decide how error details should normalize
  - that kind check belongs in the language/stdlib surface, not in framework code carrying around magic strings
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes canonical native-kind predicates: `isNativeJson(...)`, `isStringValue(...)`, `isNumberValue(...)`, `isBooleanValue(...)`, `isObjectValue(...)`, and `isArrayValue(...)`
  - snake_case aliases now exist too: `is_native_json(...)`, `is_string_value(...)`, `is_number_value(...)`, `is_boolean_value(...)`, `is_object_value(...)`, and `is_array_value(...)`
  - `express/errorCore::normalizeErrorDetailsValue(...)` now uses those lower-layer predicates instead of open-coding `valueType(...)` string comparisons
- Why this matters:
  - it removes another implementation-history flavored branch pattern from active Express code
  - it keeps Stage 9C aligned with product-grade language design: frameworks should ask the substrate semantic questions, not decode its internal tag strings themselves

- [x] Latest execution note (2026-06-24, std-json value-presence pass):

- Another repeated micro-contract has now moved below Express:
  - framework code still mixed `!isNullValue(...)` and manual `string.len(...) > 0` checks to decide whether a payload or detail value was meaningfully present
  - that rule belongs in the lower JSON/value substrate, not in every response or error helper
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes canonical `hasValue(...)` and `hasTextValue(...)`
  - snake_case aliases now exist too: `has_value(...)` and `has_text_value(...)`
  - `express/errorCore::hasErrorDetailsValue(...)` now delegates null-vs-text presence checks to those stdlib helpers
  - `express/responseCore::formatResponseHandlers(...)` now uses canonical `json.hasValue(...)` for JSON handler presence instead of open-coding `!isNullValue(...)`
- Why this matters:
  - it removes another family of tiny framework-owned branch rules that would otherwise keep spreading
  - it keeps commercial-grade behavior anchored in the language/stdlib layer, which is the only way `express/mod` can stay small without becoming shallow

- [x] Latest execution note (2026-06-24, std-json container-presence pass):

- Another container-level branch rule has now moved below Express:
  - active framework code still used `hasObjectEntries(...)` directly when what it really meant was “does this object-shaped value meaningfully exist?”
  - that distinction belongs in the stdlib contract, not in template-cache and radix-router call sites carrying low-level container tests around
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes canonical `hasObjectValue(...)` and `hasArrayValue(...)`
  - snake_case aliases now exist too: `has_object_value(...)` and `has_array_value(...)`
  - `express/template::templateCacheGet(...)` now uses canonical `hasObjectValue(...)` for cached template presence
  - `express/radixRouter::radix_search_node(...)` now uses canonical `hasObjectValue(...)` for wildcard-child presence
- Why this matters:
  - it keeps pushing framework code away from storage-shape vocabulary and toward semantic vocabulary
  - that is directly aligned with the Node Express product philosophy: keep the default framework surface and its internal orchestration about web semantics, not about decoding substrate container mechanics

- [x] Latest execution note (2026-06-24, std-string text-presence pass):

- Another tiny but repeated branch rule has now moved below Express:
  - active error/response helpers still spelled “does this text exist?” as raw `string.len(...) > 0`
  - that should be a standard-library semantic helper, not a framework habit
- Source-level closure now in place:
  - `stdlib/std/string.vj` now exposes canonical `hasText(...)`
  - snake_case alias now exists too: `has_text(...)`
  - active Express callers now use that helper in user-facing branches such as error-code emission, CORS-header inclusion, and response format selection
- Why this matters:
  - it keeps the framework from owning yet another low-level representation rule
  - it also keeps the language surface moving toward product-grade readability, which is necessary if VJ Express is going to feel like a real framework instead of a pile of internal helpers

- [x] Latest execution note (2026-06-24, std-json array text-projection pass):

- Another symmetry gap in the lower JSON display contract has now been closed:
  - `std/json` already had `readObjectText(...)` for object fields, but array callers still had no first-class way to project JSON array elements into display text
  - that would eventually force framework or app code to hand-roll “if string then raw else stringify” logic again
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `arrayGetText(...)` plus snake_case `array_get_text(...)`
  - string items stay unquoted, while numbers, booleans, and objects stringify into stable text
  - missing items and non-array roots return the empty string through one shared contract
  - regression coverage now proves numeric/bool/object array items render through that stdlib path
- Why this matters:
  - it keeps the JSON text-projection API product-grade and internally consistent instead of object-only
  - it reduces the chance that upper layers reintroduce their own ad hoc array display rules later

- [x] Latest execution note (2026-06-24, std-json path text-projection pass):

- Another remaining asymmetry in the lower JSON display API has now been removed:
  - `std/json` already supported typed path reads for string/int/bool/object/array, but callers still had no single path-level helper for “give me this nested value as display text”
  - without that, upper layers would keep reassembling `getValueAt(...) -> text(...)` or inventing ad hoc missing-path behavior
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `getValueAtText(...)` plus snake_case `get_value_at_text(...)`
  - it returns the empty string for missing paths, leaves strings unquoted, and stringifies other JSON-compatible values into stable text
  - regression coverage now proves the same display contract across nested string/number/bool/object/array path reads
- Why this matters:
  - it makes the JSON display/read substrate more complete and more predictable
  - it keeps future framework and app code from rebuilding one-off nested display rules above the standard library

- [x] Latest execution note (2026-06-24, std-json text-default symmetry pass):

- Another product-quality symmetry gap has now been closed in the lower JSON display API:
  - object text reads already supported caller-provided defaults via `readObjectTextDefault(...)`
  - array/path text reads still only exposed fixed empty-string fallback behavior
  - that asymmetry would eventually force callers back into wrapper helpers for simple fallback customization
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `arrayGetTextDefault(...)` plus snake_case `array_get_text_default(...)`
  - `stdlib/std/json.vj` now also exposes `getValueAtTextDefault(...)` plus snake_case `get_value_at_text_default(...)`
  - regression coverage now proves caller-supplied fallback text works for both missing array items and missing nested paths
- Why this matters:
  - it makes the object/array/path display contract genuinely symmetric instead of partially symmetric
  - that is the kind of completeness a product-grade standard library needs if upper layers are going to depend on it without rebuilding local variants

- [x] Latest execution note (2026-06-24, std-json structured-default symmetry pass):

- Another lower-layer symmetry gap has now been closed for structured values themselves:
  - object/array/path reads for structured values already had fixed empty-object/empty-array fallbacks
  - but callers still had no first-class way to provide their own fallback object/array when that default was not the desired product behavior
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `readObjectObjectDefault(...)`, `readObjectArrayDefault(...)`
  - it also exposes `arrayGetObjectDefault(...)`, `arrayGetArrayDefault(...)`
  - and the same pattern now exists for nested path reads: `getValueAtObjectDefault(...)`, `getValueAtArrayDefault(...)`
  - snake_case aliases are included for the whole set
  - regression coverage now proves caller-provided structured fallbacks are honored across object/array/path access
- Why this matters:
  - it makes the structured JSON access surface more complete and more predictable
  - it keeps app/framework code from rebuilding one-off fallback wrappers the moment empty object/array is not enough

- [x] Latest execution note (2026-06-24, std-json any-default symmetry pass):

- The last obvious fallback asymmetry at the generic value layer has now been closed too:
  - object/array/path access now had rich typed fallback variants, but the most generic `any` reads still did not
  - that would still force upper layers to wrap the standard library for the most basic “give me this value or else this fallback” behavior
- Source-level closure now in place:
  - `stdlib/std/json.vj` now exposes `readObjectDefault(...)`
  - it also exposes `arrayGetValueDefault(...)` and `getValueAtDefault(...)`
  - snake_case aliases are included for the whole generic-value fallback set
  - regression coverage now proves caller-provided fallbacks work for object field reads, array item reads, and nested path reads at the raw `any` layer too
- Why this matters:
  - it removes one more reason for framework/app code to rebuild local wrappers above `std/json`
  - it makes the JSON access API feel like one coherent product surface instead of a ladder with holes in the middle

- [x] Latest execution note (2026-06-24, HttpError native-details pass):

- Another last-mile string contract has now been narrowed inside the typed error lane itself:
  - `HttpError.details` was still typed as `string`, which forced runtime error constructors and default error formatting to keep crossing back through serialized JSON even after details were already built as native values
  - lookup/runtime/method-not-allowed paths in `appServer` still had to stringify native detail objects just to satisfy that field contract
- The lower contract is now tighter:
  - `errorCore.HttpError.details` now carries native VJ/JSON values (`any`)
  - `createDetailedHttpError(...)` / `createBadRequestError(...)` now normalize detail ingress into that native contract instead of preserving serialized JSON as the canonical field shape
  - `appServer.formatDefaultErrorBody(...)` and `appSupport.formatError(...)` now rebuild error payloads through native JSON object assembly instead of hand-concatenating `details` text
  - `raiseMiddlewareError(...)` now stringifies only at the `_mw_error_raise_parts(...)` boundary, which is the remaining middleware-state transport seam
  - regressions updated:
    - `tests/express/testDirectHandlers.vj`
    - `tests/express/testErrorResponseFormat.vj`
    - `tests/express/testMiddlewareErrorPropagation.vj`
- Result:
  - typed Express error handlers now observe `err.details` as structured native state on the active path
  - one more hot runtime/data contract no longer treats serialized JSON as the source of truth

- [x] Latest execution note (2026-06-24, middleware-error GC root pass):

- The last active middleware-error seam was no longer an Express API problem, but a VM object-lifetime bug:
  - `_mw_error_raise_parts(...)` had been upgraded to carry native `any` details
  - but the VM stdlib net lane stored those `VjValue` details in external request-state maps without participating in GC root marking
  - result: typed object details could disappear before router/app error middleware observed them
- Root-cause repair now in place:
  - `src/vm/vm_stdlib_net.cpp` exposes `vj_stdlib_net_mark_roots(...)` and marks all typed middleware-error detail values held in request-state storage
  - `src/vm/vm.cpp::vj_vm_collect_garbage(...)` now treats that stdlib-held state as part of the VM root set before sweep
  - `raiseMiddlewareError(...)` and `_mw_error_details(...)` now keep native detail values end-to-end instead of stringifying at the middleware-error transport boundary
- Regression evidence:
  - `zig build`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareErrorPropagation.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testErrorResponseFormat.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDirectHandlers.vj`
- Why this matters:
  - Work Package 4 and Work Package 5 cannot claim typed mini-app/runtime contracts if stdlib-held `any` state is only conditionally alive
  - this is exactly the Stage 9C rule: when Express finds a lower-layer value-lifetime bug, fix the VM/runtime substrate once instead of adding another framework-local compatibility encoding

- [x] Latest execution note (2026-06-22, middleware typed-contract pass):

- The active middleware runtime path has now moved another step off compatibility JSON:
  - `MiddlewareChain` now keeps canonical `[MiddlewareEntryRecord]` metadata rather than parallel arrays for name/path/handler/kind/index
  - runtime middleware dispatch and error-middleware dispatch read those typed entries directly
  - router-side mounted middleware merge now delegates to the shared typed merge path instead of keeping a second JSON-reparse implementation
- The same Stage 9C push also forced one more language-layer cleanup under Express view regressions:
  - `src/vm/interpreter.cpp` string equality/order/length/index paths no longer use raw `strcmp(...)` / `strlen(...)` assumptions
  - those runtime operations now compare VJ strings by stored length + bytes, which keeps rendered template bodies and file-backed strings inside the actual VJ string contract
- New regression evidence locks this in:
  - `tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj`
  - `tests/express/testModInlineViewRegression.vj`
  - `tests/express/testModWideInlineViewRegression.vj`
  - mounted middleware and app error-middleware still execute after clearing the `middlewares` compatibility JSON mirror

- [x] Latest execution note (2026-06-22, byte-safe string substrate pass):

- Another active Express blocker line has now been pushed down and repaired in the language/runtime layer instead of papered over in framework code:
  - `src/vm/vm_stdlib_string.cpp` no longer uses C-string search semantics for `indexOf`, `replace`, `split`, or `contains`
  - `src/vm/vm_stdlib_json.cpp` plus `src/stdlib/json.cpp` now preserve explicit string byte lengths when converting between VJ strings and yyjson values
  - `src/vm/vm_stdlib_array.cpp` string sort order now compares stored VJ string length + bytes, not `strcmp(...)`
  - `stdlib/std/array.vj` now exposes `sort(...)` / `reverse(...)` as array-agnostic wrappers instead of falsely advertising an int-only source contract over a runtime that already supports broader array element shapes
  - `src/vm/vm_stdlib_collections.cpp` map/set/vector storage now keeps explicit string lengths instead of truncating through `strdup(...)` / `strcmp(...)`
  - active `src/stdlib/string_lib.cpp` is now aligned with that contract too, so the source-level `std/string` module no longer routes `split`, `join`, `substring`, `indexOf`, `startsWith`, `endsWith`, `replace`, `repeat`, `reverse`, `charAt`, or `format` through `strlen(...)`, `strstr(...)`, or null-terminated `std::string_view` assumptions
  - `src/vm/vm_stdlib_string.cpp` `utf8proc` case-mapping and normalization paths are now also length-aware, so VM-backed `toUpper(...)`, `toLower(...)`, and `normalize(...)` no longer truncate on embedded NUL bytes or rely on null-terminated input/output
  - `stdlib/std/string.vj` snake_case compatibility exports now bind directly to the native builtins instead of forwarding through second-hop VJ wrapper calls, which removes the alias-hop instability that was surfacing in `to_upper`, `to_lower`, and `normalize_nfc` style paths
- Why this is Stage 9C work and not drift:
  - Express templates, view rendering, route metadata serialization, and future typed mount cleanup all depend on VJ strings staying byte-safe through JSON and collections boundaries
  - a framework-level “works for visible ASCII only” contract would not be commercially supportable
- New regression evidence:
  - `tests/express/testStringJsonBinarySafetyRegression.vj`
  - `tests/express/testCollectionsBinaryStringRegression.vj`
  - `tests/express/testStringStdlibBinarySafetyRegression.vj`
  - `tests/stdlib/testStringUtf8proc.vj`

- [x] Latest execution note (2026-06-22, file-handle object-model pass):

- Extending the string/file binary-safety checks exposed a real value-system bug below Express:
  - `src/stdlib/io_lib.cpp` was coercing `VjFile*` into `VjObj*` and storing it through `vj_value_obj(...)`
  - this was undefined behavior and crashed as soon as stdlib file I/O coverage was tightened
- Root-cause repair landed in the language/runtime layer:
  - new first-class runtime file wrapper kind: `VJ_OBJ_FILE` / `VjFileObject`
  - `io.open(...)` now returns a real runtime object wrapper
  - `io.close(...)` invalidates the owned handle on the wrapper instead of leaving a dangling fake object
  - `io.read(...)`, `io.readAll(...)`, `io.write(...)`, and `io.writeLine(...)` preserve explicit string byte lengths
- New evidence:
  - `zig build test-stdlib`
  - `tests/stdlib/test_stdlib.cpp` binary-safe file write/read/readAll coverage
- Why this stays in Stage 9C priority:
  - Express template loading and file-backed helpers sit on the same stdlib/runtime I/O contract
  - if typed router/app cleanup is blocked by lower-layer file or value semantics, fix the lower layer first

Next lower-layer blocker after this pass:

- Native/LLVM codegen still does not fully honor the same string contract:
  - `src/runtime/vj_native_runtime.cpp` and `src/codegen/llvm_backend.cpp` still expose `const char*`-style string ABI seams
  - before Stage 9C can call the string substrate truly closed, that ABI needs a length-aware redesign too

- [x] Latest execution note (2026-06-22, native runtime string ABI pass):

- [x] Latest execution note (2026-06-23, multi-module native JSON getter pass):

- The next real blocker under Work Package 4 / 5 was again below Express, in the language/native product path:
  - `std/json` exports `array()`, but module-level function declaration collection still treated builtin-name collisions as duplicate declarations instead of a clean shadow/replace contract
  - that left `std/json` in an unstable state for multi-module native compilation even when interpreter and direct native-pipeline coverage looked healthy
  - typed JSON getter wrappers (`objectGetString`, `objectGetInt`, `objectGetBool`) also relied on VJ-level `any` narrowing only, which was not a product-safe native contract
- Root-cause fixes now landed:
  - semantic function collection now reuses and replaces builtin symbol entries for module/global user functions instead of preserving a builtin/user conflict
  - IR function refs now prefer explicit declaration signatures when semantic function symbols still carry incomplete placeholder types
  - runtime/VM/semantic builtin surfaces now include `_json_object_get_string`, `_json_object_get_int`, `_json_object_get_bool`
  - `stdlib/std/json.vj` typed getters now delegate directly to those runtime builtins
- Verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj build tests/bugs/testJsonSiblingExports.vj --emit exe -o /tmp/test_json_sibling_exports.out`
  - `$VJ_ARTIFACT_ROOT/bin/vj build /tmp/vj_native_json_any_runtime_flow.vj --emit exe -o /tmp/vj_native_json_any_runtime_flow_cli.out`
  - `zig build test-native-pipeline`
- Result:
  - the old CLI multi-module native failure path is no longer blocking `std/json`
  - Express can keep moving away from compatibility-only JSON transport on top of a stable native getter contract instead of framework-local `any` narrowing

- [x] Latest execution note (2026-06-23, CLI native import-closure pass):

- The same native product lane exposed one more root-cause mismatch below Express:
  - CLI native build was treating loader-discovered imports as independent native translation units
  - VJ root IR generation already inlines imported function/module-support closure into the entry module, so recompiling those discovered imports produced duplicate symbols instead of a valid executable
- The source-layer repair is now in place:
  - `src/main.cpp` native build dispatch now compiles the root entry IR directly for single-source CLI builds instead of forwarding every discovered import to `native_compile_modules(...)`
  - `tests/codegen/test_native_pipeline.cpp` now covers the real CLI path with temporary files plus `$VJ_ARTIFACT_ROOT/bin/vj build ... --emit exe`
- Verification target:
  - `zig build test-native-pipeline`
- Result:
  - Stage 9C now has executable-level regression coverage for the actual CLI import graph path, not only `native_compile_string(...)`
  - Work Package 4 / 5 cleanup can keep leaning on `std/json` and imported helper modules without reopening duplicate-symbol linker failures on the supported single-entry build contract

- [x] Latest execution note (2026-06-23, app compat-mount normalization pass):

- Another Work Package 4 cleanup line is now tighter on the app side:
  - `App.sub_routers` was already intended to be a legacy mirror only, but app-side compat readers could still fall back to reparsing that raw JSON string directly
  - that left too much room for compat JSON to behave like semi-canonical state instead of a narrow legacy visibility ingress
- The contract is now stricter:
  - `appWithCompatMountMetadata(...)` immediately normalizes raw mount-summary JSON into typed `CompatMountInfo[]`
  - `compatMountCount(...)`, `compatMountAt(...)`, and derived helpers now read through one typed effective-mount path instead of re-decoding raw mirror JSON at multiple call sites
  - new regression: `tests/express/testAppCompatMountMetadataNormalizesRaw.vj`
- Result:
  - raw `sub_routers` is further demoted toward a mirror/ingress-only role
  - Work Package 4 structured mount cleanup now has less app-side JSON-state debt to carry into Work Package 5

- [x] Latest execution note (2026-06-23, request params typed-ingress pass; updated 2026-06-25):

- Another small but real compat JSON seam has been removed from the request model:
  - the old request-param string helper rebuilt route params through `_json_keys(...)` + `_json_array_get(...)` + `_json_get(...)` over raw JSON text
  - that meant even though the active router/runtime path already carried typed `RequestParam[]`, a public helper still depended on the older string-JSON field walk contract
- The request-side contract is now tighter:
  - `withParamsValue(req, params_value)` now accepts a native JSON object directly
  - `withParamPairs(req, params)` accepts typed `RequestParam[]` directly
  - the string-param helper has been removed from the active Express request API
  - regression updated: `tests/express/testRequestWithParamsTypedContract.vj`
- Result:
  - request param rebuilding is now more aligned with the Stage 9C typed JSON direction
  - Work Package 4 keeps one less framework-local reason to retain raw `_json_get(...)` style parameter transport

- [x] Latest execution note (2026-06-23, template typed-state pass):

- Another Express-internal JSON-string pocket has now been collapsed:
  - `template.vj` was still storing compiled template parts/variables as JSON strings and rendering them back through `_json_array_get(...)`
  - config JSON parsing for template file/layout helpers also still existed as repeated raw `_json_get(...)` field reads
- The template contract is now tighter:
  - `ParsedTemplate.parts` and `ParsedTemplate.variables` are now typed `[string]` arrays instead of JSON-string storage
  - template render now reads normalized template data through native JSON object helpers instead of per-variable raw `_json_get(...)`
  - `templateConfigFromValue(...)` now builds typed `TemplateConfig` from native config values, and response/template helpers reuse that path
- Verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testViewContractAndRenderErrors.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModInlineViewRegression.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModWideInlineViewRegression.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateLocalsIntegration.vj`
- Result:
  - the template/view lane now carries materially less JSON-string transport debt inside its own core state
  - this is another Work Package 4/5 closure step where the right move was shrinking internal string-JSON state, not adding more Express-level wrappers

- [x] Latest execution note (2026-06-23, response negotiation typed-contract pass):

- Another response-side string protocol is now narrower:
  - `responseCore.formatResponse(...)` previously depended only on `handlers_json` and read every candidate body back through `_json_get(...)`
  - that left content-negotiation behavior on a JSON-string protocol even though the framework already had typed response helpers everywhere else
- The lower contract is now tighter:
  - `responseCore` now defines typed `ResponseFormatHandlers`
  - `formatResponseHandlers(...)` is the typed implementation path
  - the canonical `formatResponse(..., handlers_value)` path now accepts native handler maps directly
  - the old `formatResponseJson(..., handlers_json)` ingress has now been removed; content negotiation stays on typed handler values
  - new regression: `tests/express/testResponseFormatHandlersTypedContract.vj`
- Result:
  - content negotiation has a typed core below the legacy string ingress
  - this gives Work Package 5 a cleaner boundary for deciding whether the JSON-string form should remain lower-level compatibility only

- [x] Latest execution note (2026-06-24, response negotiation native-json payload pass):

- The previous typed response-negotiation cleanup still left one product-shape leak:
  - `ResponseFormatHandlers` existed, but its `json` slot still carried serialized JSON text
  - that meant the "typed" content-negotiation lane still encoded one transport-string contract internally
- The lower contract is now tighter:
  - `ResponseFormatHandlers.json` now carries a native VJ/JSON payload (`any`)
  - `responseCore.formatResponseHandlers(...)` now sends that payload through canonical `sendJson(...)`
  - `formatResponse(..., handlers_value)` now stays on typed/native handler values before dispatch
  - regression updated: `tests/express/testResponseFormatHandlersTypedContract.vj`
- Result:
  - content negotiation no longer forces serialized JSON inside its canonical typed contract
  - this is another Work Package 5 closure step where the right move was correcting the internal data contract, not adding another wrapper above it

- [x] Latest execution note (2026-06-25, response JSON public-surface consolidation pass):

- The response send lane still exposed three overlapping JSON response entrypoints below the aggregate facade:
  - the serialized-string variant taught callers to send transport strings directly
  - the JSON-value string variant mixed JSON-string validation with response sending
  - the typed-data alias duplicated the already-canonical `sendJson(...)` contract
- The public contract is now intentionally smaller:
  - `sendJson(res, data)` is the only JSON response-send helper and accepts native VJ/JSON values
  - serialized JSON text is no longer a response API; callers should parse or construct native values before sending
  - `sendJsonp(...)` remains separate because JSONP is a distinct response format, not a compatibility JSON-send alias
- The router mini-app tests were moved onto `sendJson(...)` too, so Stage 9C route/middleware verification no longer depends on legacy response helpers.
- Why this matters:
  - it matches Node Express's product philosophy more closely: business handlers pass objects, the framework owns serialization
  - it removes another compatibility-shaped choice from the onboarding path instead of preserving a transitional API

- [x] Latest execution note (2026-06-23, typed JSON response-send pass):

- The response send lane has now moved one step further away from string-only JSON contracts:
  - the previous JSON-value string helper validated/normalized JSON value text, but the public/core response path still had no direct typed native JSON send entrypoint
  - that kept canonical structured response payloads one conversion away from the lower response contract even after request/app/template state had mostly moved onto native JSON objects
- The lower response contract is now tighter:
  - `responseCore` now exposes the native-value serialization lane behind canonical `sendJson(res, data: any)`
  - the earlier string-value and serialized-string helpers were later removed from the public response surface
  - `express/response` exposes the same canonical typed helper as the aggregate facade
- The error-details lane has now been pushed one step further down too:
  - `std/json::normalizeLooseValue(...)` now owns the shared “valid JSON string vs invalid/plain string vs native JSON handle vs other VJ value” ingress rule
  - `errorCore.normalizeErrorDetailsValue(...)` now consumes that lower-layer helper and only adds the Express-specific empty-details fallback to `{}` instead of carrying the full normalization decision tree itself
  - new regressions:
    - `tests/express/testResponseJsonDataTypedContract.vj`
    - expanded `tests/express/testResponseLifecycle.vj`
    - expanded `tests/express/testModAggregateSurface.vj`
- Result:
  - canonical response JSON send now has a native-value lane below the old string-oriented helpers
  - this gave Work Package 5 the basis to remove serialized-string send helpers from the product surface rather than keeping them as compatibility APIs

- [x] Latest execution note (2026-06-23, canonical JSON send consolidation pass):

- Work Package 5 has now used that lower-layer opening to tighten the public surface itself:
  - `responseCore.sendJson(...)` no longer means "caller already serialized a JSON string"
  - the canonical `sendJson(...)` contract now takes native JSON data and delegates into the typed serialization path directly
  - `formatResponseHandlers(...)` and related lower-level response-core flows were later moved fully onto canonical typed JSON sending
- Aggregate-surface consequence:
  - `express/response` keeps canonical typed `sendJson(...)`
  - the serialized/value/data JSON-send variants were later removed from `express/response` too, leaving `sendJson(...)` as the only JSON response-send helper on the public Express surface
  - `sendJsonp(...)` remains on `express/response` as a distinct JSONP response capability
- Why this matters:
  - the old surface was product-hostile because the most obvious API name still encoded legacy string transport semantics
  - the aggregate onboarding import now points users at the least surprising JSON response contract, and the split response module no longer preserves alternate JSON string-send helpers as a compatibility layer

- That native/LLVM blocker is now partially closed at the source layer:
  - `src/runtime/vj_native_runtime.hpp/.cpp` now define a native runtime string object with explicit byte length
  - native string helpers no longer use C-string search/replace/length assumptions for the active string builtin surface
  - native file I/O helpers now write/read exact payload lengths
  - native map/set/vector helpers now hash, compare, clone, and return strings by explicit length
  - `src/codegen/llvm_backend.cpp` now routes IR string literals through `vj_string_from_bytes(...)` so native string constants enter the same runtime model as computed strings
- New evidence:
  - `zig build test-native-runtime-strings`
  - `tests/runtime/test_native_runtime_strings.cpp`
- Remaining native-path caution:
  - this closes the obvious `const char*` ABI seam for the active runtime string builtin path, but it does not by itself prove every native string operation in the full compiler pipeline is now commercially closed
  - additional native execution regressions should be added as Work Package 4 / 5 cleanup continues to lean on file-backed and metadata-heavy string flows

- [x] Latest execution note (2026-06-22, regex array-contract pass):

- Another root-cause cleanup under the same Stage 9C line is now required below Express:
  - `src/stdlib/regex.cpp` stdlib bindings were returning `VjList*` by forging them through `vj_value_obj((VjObj*)list)`
  - after the typed builtin array-contract tightening, that behavior was no longer merely ugly; it was wrong and could corrupt `_array_len(...)`, indexing, and chained field/index access
- Product decision:
  - regex split/find-all are now part of the language's real array contract, not a parallel legacy collection contract
  - public regex APIs should therefore return `VjArray*`, and stdlib `_regex_split(...)` / `_regex_find_all(...)` should return `vj_value_array(...)`
- Why this is directly in Stage 9C scope:
  - Express route/middleware cleanup is intentionally pushing type-sensitive metadata flows downward into the language/runtime
  - if builtin array producers still hand back fake objects, Work Package 4 and Work Package 5 cannot close on a stable typed surface

- [x] Latest execution note (2026-06-22, native JSON struct-field + clone pass):

- Another Stage 9C blocker line has now been fixed below Express rather than normalized around in framework code:
  - `any` was recognized by the resolver and the type checker, but not consistently by `src/semantic/semantic_analyzer.cpp` or module-context type resolution
  - that inconsistency made `struct` fields like `payload: any` fail semantic analysis even though native JSON value builtins already returned `any`
- Root-cause repair:
  - semantic builtin type resolution now recognizes `any` and `null` on the same path used for struct-field and imported-module field resolution
  - `std/json` now also exposes native `clone(...)` and `objectRemove(...)` on top of the existing native object/array builder surface
- Why this mattered directly to Express:
  - `App.settings`, `App.locals`, and `Response.locals` were still forced onto JSON strings because native JSON handles could not be used safely as stable struct-field state
  - after enabling `any` struct fields, a second language/runtime seam showed up immediately: immutable `App`/`Response` rebuild helpers would alias and mutate the same underlying native JSON object
  - `clone(...)` closes that root cause so Express can preserve immutable API semantics while moving local/settings bags onto native JSON objects
- Product consequence:
  - `app.locals`, `app.settings`, and `res.locals` are no longer just stringified JSON bags internally
  - template locals merge and aggregate view helpers now sit on real native JSON object state instead of compatibility strings

- [x] Latest execution note (2026-06-23, native `any` signature repair):

- The next native-path blocker was traced below Express into IR type-name resolution:
  - `ir_builder_resolve_type_name(...)` recognized `int` / `string` / `bool` / `float`, but not `any`
  - user-defined wrapper functions with `any` params could therefore compile as raw `i64` signatures on the native lane
- Root-cause repair is now in place:
  - `any` is preserved as `IR_TYPE_ANY` in the IR type-name path
  - builtin contract tables now carry semantic parameter kinds in addition to ABI kinds, and semantic builtin registration consumes that typed contract directly
- Regression impact now closed:
  - [x] native JSON wrapper argument boxing through `std/json::objectSet(...)`
  - [x] native JSON stringify/object-key/node-type regressions in `tests/codegen/test_native_pipeline.cpp`
  - [x] aggregate Express facade regression coverage remains green after the language-layer fix
- Immediate consequence for Stage 9C:
  - native execution is no longer blocked on the old `any -> i64` wrapper-signature corruption
  - remaining Work Package 4 / 5 blockers are back to framework/runtime-surface closure, not this lower-layer type-loss defect

- [x] Latest execution note (2026-06-22, native JSON merge pass):

- The next cleanup step on that same Stage 9C line is now also closed at the language/runtime layer:
  - `include/vj/json.hpp` + `src/stdlib/json.cpp` now expose `vj_json_merge_values(...)` as the shared shallow object-merge primitive on top of `yyjson`
  - `std/json` now exposes native `mergeValue(...)` / `merge_value(...)`
  - the VM/native runtime string `json.merge(...)` path now reuses the same lower merge helper instead of carrying a second handwritten object merge implementation
- Why this mattered directly to Express:
  - `stdlib/express/template.vj::templateMergeData(...)` had already moved to `any`, but it still downgraded both sides back into strings and called `_json_merge(...)`
  - that meant the app-local / response-local typed contract still crossed back through compatibility JSON in the real template path
- Product consequence:
  - template locals merge now normalizes inputs into native object values, merges through `json.mergeValue(...)`, and stringifies only at the final render boundary

- [x] Latest execution note (2026-06-22, native JSON node-type pass):

- Another small but real framework detour has now been pushed down and removed in the language layer:
  - `std/json` now exposes `nodeType(any)` / `node_type(any)` on top of the existing native JSON value lane
  - the old state only exposed `valueType(any)`, which could tell Express that a value was a native JSON handle but could not tell whether that handle wrapped an object or an array
  - that gap forced `stdlib/express/template.vj` to round-trip native locals through `json.stringifyValue(...)` and `json.typeOf(...)` just to validate object-shaped template data
- Root-cause repair:
  - the JSON builtin contract now includes `_json_node_type`
  - VM and native runtime lanes now both classify native JSON handles by actual wrapped node kind while still classifying plain VJ values by their JSON-facing kind
  - `stdlib/express/template.vj` now uses `json.nodeType(...) == "object"` directly instead of a stringify/typeOf compatibility round-trip
- Evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonNodeTypeRegression.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateLocalsIntegration.vj`
  - `zig build test-native-pipeline`
  - `express/response`, `express/viewSupport`, and `express/mod` no longer pre-stringify `app.locals` / `res.locals` before calling the template merge helpers
- Regression evidence:
  - `tests/bugs/testJsonNativeValuesRegression.vj`
  - `tests/express/testTemplateLocalsIntegration.vj`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testMountedRouterExample.vj`

- [x] Latest repeat-run coverage note (2026-06-28, json node-type repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testJsonNodeTypeRegression.vj` in the Week 15 stress batch, so the native JSON node-type contract participates in repeat-run evidence instead of only the one-pass quick scan.
  - this keeps the JSON node-type surface on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonNodeTypeRegression.vj`
    - `zig build test-w15-backend-stress`

- [x] Latest execution note (2026-06-22, app compat mount record pass):

- Another Work Package 4 cleanup line has now been collapsed into a more product-grade typed contract:
  - `App` no longer stores legacy mount compatibility state as four parallel arrays (`prefixes`, `route_counts`, `param_handler_counts`, `nested_mount_counts`)
  - `stdlib/express/app.vj` briefly used a single typed `CompatMountInfo[]` record array as the app-side source of truth for legacy mount summaries before that compat layer was removed
- Why this matters:
  - the old app-side shape was better than raw `sub_routers` JSON, but it was still a fragmented internal contract that made rebuild helpers and regression fixtures drag four synchronized arrays around
  - collapsing that state into one typed record lane materially reduces the remaining surface area that still exists only to preserve legacy mount metadata
- Product consequence:
  - structured `appUseRouter(...)` flows stay clean with `sub_routers == ""`
  - ordinary app rebuilds also clear `sub_routers` now, so only explicit legacy compat helpers are allowed to repopulate the raw mirror
  - legacy `mountRouter(...)` still works, but its compatibility mirror is now rebuilt from one typed record array rather than four parallel arrays plus a raw JSON string
- Regression evidence:
  - `tests/express/testAppCompatMountSummaryIgnoresRawJson.vj`
  - `tests/express/testAppMountContract.vj`
  - `tests/express/testAppUseRouterClearsCompatMetadata.vj`
  - `tests/express/testAppRebuildWithMergedRouter.vj`
  - `tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj`

- [x] Latest execution note (2026-06-23, effective compat mount accessor pass):

- Another Work Package 4 cleanup line has now moved one step further away from raw JSON:
  - `stdlib/express/app.vj` briefly exposed effective typed compatibility-mount accessors (`compatMountCount`, `compatMountAt`, `compatMounts`, and focused field helpers)
  - those accessors preferred typed `CompatMountInfo[]` and otherwise derived from structured mounted-router slices; that lane has since been deleted
- that effective compat-mount surface now stays lower-level in `express/app`, while the aggregate facade keeps only typed mounted-router helpers
- Why this matters:
  - callers no longer need to treat `App.sub_routers` as a readable contract just to inspect legacy visibility
  - this keeps `sub_routers` on a much narrower role: a compatibility mirror field rather than the practical inspection API
- Regression evidence:
  - `tests/express/testAppMountContract.vj`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testRouterMountMetadata.vj`

- [x] Latest execution note (2026-06-24, app compat-mount typed-source synchronization pass):

- Another `sub_routers` cleanup line has now been removed from app-side state management itself:
  - `stdlib/express/app.vj::appWithCoreState(...)` used to clear the raw legacy `sub_routers` mirror for ordinary app rebuilds, while `appWithCompatMounts(...)` derived the raw mirror explicitly for legacy compat entry points; that branch has since been deleted
  - `appWithoutCompatMountMetadata(...)` and `appAppendCompatMountEntry(...)` were part of that same typed-source path before deletion
- Why this matters:
  - typed compat records are now the single mutable source of truth whenever app-side legacy mount visibility is present
  - this removes one more internal drift vector between structured state and compatibility JSON while Work Package 4 continues deleting raw metadata dependence
- Regression evidence:
  - `tests/express/testAppCompatMountsSyncRawSummary.vj`
  - `tests/express/testAppCompatMountMetadataNormalizesRaw.vj`
  - `tests/express/testAppMountContract.vj`
  - `tests/express/testMountedRouterExample.vj`

- [x] Latest execution note (2026-06-22, router mounted-record storage pass):

- The lower-layer typed-array repair has now been exercised more aggressively in the real Router contract:
  - `Router` no longer stores mounted-router metadata as five parallel arrays
  - `stdlib/express/routerCore.vj`, `routerRegisterCore.vj`, and `router.vj` now keep mounted-router state as canonical `[MountedRouterInfo]`
- Why this matters:
  - mounted-router metadata is now a real typed struct-array lane in production framework state, not only in helper return values
  - this removes another class of parallel-array bookkeeping that previously survived only because typed struct-array field access had been unsafe below Express
- Product consequence:
  - router mount metadata helpers still behave the same on the public surface
  - internal rebuild/debug/runtime paths now share one mounted-router record shape instead of synchronized `mounted_prefixes` / `mounted_route_starts` / `mounted_route_counts` style arrays
- Regression evidence:
  - `tests/express/testMountedRouterStructArrayAccess.vj`
  - `tests/express/testRouterMountMetadata.vj`
  - `tests/express/testMountedRouterExample.vj`
  - `tests/express/testAppRebuildWithMergedRouter.vj`
  - `tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj`
  - `tests/express/testParamHandlerRuntimeIgnoresCompatJson.vj`
  - `tests/express/testModMountedRouterInfoAlias.vj`

- [x] Latest execution note (2026-06-22, router route-record storage pass):

- The same lower-layer typed-array repair is now carrying the real route table too:
  - `Router` no longer stores canonical route state as six parallel arrays (`method`, `path`, `handler_name`, `direct_index`, `route_middleware_index`, `direct_handler_name`)
  - `stdlib/express/routerCore.vj`, `routerRegisterCore.vj`, and `router.vj` now keep canonical route state as `[RouteRecordInfo]`
- Why this matters:
  - this was one of the last major places where Express still held product state in parallel arrays only because struct-array field/index access used to be unsafe below the framework
  - moving mounted metadata first and route records second gives us a much stronger signal that the language/runtime contract is now good enough for real internal framework storage, not only helper return values
- Product consequence:
  - typed runtime matching still goes through `routeRecordAt(...)` / `matchRouteInfo(...)`
  - the route debug surface is rebuilt from a single typed route-record array instead of six synchronized arrays
- Regression evidence:
  - `tests/express/testMatchRouteInfo.vj`
  - `tests/express/testParamHandlerRuntimeIgnoresCompatJson.vj`
  - `tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj`
  - `tests/express/testRouterMountMetadata.vj`
  - `tests/express/testMountedRouterExample.vj`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj`

- [x] Latest execution note (2026-06-22, IR string metadata pass):

- The next source-layer blocker under that same native-path cleanup has now been repaired:
  - IR string constants now store explicit byte length metadata
  - `ir_builder` string pooling now matches by length + bytes instead of `strcmp(...)`
  - backend codegen paths now consume `constant.str_len` directly instead of recovering length with `strlen(...)`
- New evidence:
  - `zig build test-ir-builder`
  - `zig build test-backend`
  - `tests/ir/test_ir_builder.cpp`
  - `tests/ir/test_instructions.cpp`
- Why this remains Stage 9C work:
  - typed router/app cleanup depends on file/template/metadata strings surviving every compiler/backend layer intact
  - a product-grade VJ/Express stack cannot have parser-known string length thrown away in IR and guessed back later

- [x] Latest execution note (2026-06-22, native pipeline execution pass):

- Native-path verification is now stronger than helper-level ABI tests:
  - new target `zig build test-native-pipeline`
  - `tests/codegen/test_native_pipeline.cpp` drives `native_compile_string(...)` end-to-end, links a host executable, runs it, and validates exact stdout bytes
  - current coverage proves embedded-NUL preservation through both literal print and runtime string concatenation on the real native/LLVM pipeline
- Execution consequence:
  - future native string fixes should extend this compile-and-run lane first, not stop at isolated runtime helper assertions
  - Work Package 4 / 5 cleanup that depends on byte-safe native strings now has a real executable-level regression anchor

- [x] Latest execution note (2026-06-22, native `any` ABI blocker surfaced):

- Extending that same compile-and-run lane into `std/json` native-value wrappers exposed the next real language-layer blocker:
  - native compilation now verifies modules before optimization, which prevented LLVM from crashing and exposed the actual defect
  - native call lowering was also tightened so arguments are coerced to callee parameter widths instead of silently emitting mismatched LLVM calls
  - after those fixes, the real closure item became clear: imported stdlib wrappers need a first-class native `any` ABI rather than an `i64` placeholder
- Practical consequence:
  - Stage 9C should treat native `std/json` value APIs as language/backend closure work first, not Express-side glue work
  - the next source-layer closure item was preserving and lowering `any` intentionally across native call/return boundaries

- [x] Latest execution note (2026-06-22, native `std/json` host closure landed):

- That blocker has now been materially closed on the host-native lane:
  - `TYPE_ANY` now lowers as explicit `IR_TYPE_ANY`
  - LLVM lowering now boxes native strings before they cross an `any` boundary
  - `_json_*` builtins now map into dedicated `vj_builtin_json_*` runtime symbols instead of colliding with `vj_json_*` yyjson wrapper APIs
  - native link now bundles the JSON substrate (`vj_native_runtime.cpp` + `json.cpp` + `yyjson.c`)
  - rebuilt host-native execution now succeeds for `json.object()` + `json.objectSet(...)` + `json.stringifyValue(...)`
- Current consequence:
  - Express host-native work is no longer blocked on the basic `std/json` value path
  - remaining source-layer work here is breadth/hardening, not “make first example compile at all”

- [x] Latest execution note (2026-06-25, `std/net.httpStatus` contract fix):

- Under Stage9C's “language-layer root cause first” rule, `std/net.vj`'s `httpStatus(url)` was found to fall back to constant behavior again after routing through `vj_net_http_status`:
  - `_net_http_status` in `src/vm/vm_stdlib_net.cpp` depended on the old implementation returning a fixed `200`, so `net.httpStatus` could not represent failure.
- Root-cause fix:
  - `_net_http_status` now performs a real `HEAD` request and returns the actual status from `vj_net_http_request` (returns 0 on failure so callers do not mistake “no request occurred” for success).
- Regression proof:
  - Added `native_pipeline_http_status_returns_real_status` to `tests/codegen/test_native_pipeline.cpp`.
  - `zig build test-native-pipeline` verifies the test passes (the false `200` no longer appears).

- [x] Latest execution note (2026-06-25, `std/net.httpRequest` argument-order regression):

- While continuing to align Node's single entry point and predictable contract, a low-level deviation remained in the `std/net` VM client entry point:
  - `native_http_request` in `src/vm/vm_stdlib_net.cpp` processed `headers/body` in reverse at `arg[2]/arg[3]`, so `httpRequest(method, url, headers, body)` used the header string as the request body.
- Root-cause fix:
  - Bind `_net_http_request` as `args[2] -> headers` and `args[3] -> body`, matching the public signature in `std/net.vj`.
- Regression proof:
  - Added `native_pipeline_http_request_keeps_headers_body_order` to `tests/codegen/test_native_pipeline.cpp`.
  - `zig build test-native-pipeline` verifies the test passes.

- [x] Latest execution note (2026-06-25, `std/net.httpRequest` runtime transport pass):

- Following the language-layer-first principle, fixed the broken native-runtime chain caused by the lack of a real transport implementation for `httpRequest`; previously, `native_pipeline_http_request_keeps_headers_body_order` failed at runtime linking.
- Root-cause fix:
  - Added `native_http_request_via_socket(...)` to `src/runtime/vj_native_runtime.cpp`, implementing a minimal synchronous HTTP client path and removing the external backend symbol alias dependency from `vj_net_http_request(...)`.
  - Reuse the corrected VM-layer order: pass `args[2] -> headers` and `args[3] -> body` directly to the runtime transport.
- Regression proof:
  - `tests/codegen/test_native_pipeline.cpp::native_pipeline_http_request_keeps_headers_body_order` passes under `zig build test-native-pipeline`.
- Constraint:
  - The current implementation covers the host-native synchronous `http://` path; HTTPS and complex header behavior can be extended later without compatibility patches.

- [x] Latest execution note (2026-06-22, `std/net` builtin contract drift repair):

- The next rebuilt-compiler Express blocker was not router logic; it was another lower-layer contract split:
  - `stdlib/std/net.vj` and `stdlib/express/middlewareCore.vj` referenced `_net_create_redirect`, `_net_set_keepalive*`, `_net_pool_stats`, `_net_init_tls`, `_net_listen_tls`, `_net_rate_limit_*`, and `_net_server_reply_gzip`
  - `src/vm/vm_stdlib_net.cpp` already registered those VM natives
  - but `src/semantic/semantic_analyzer.cpp` had not registered the same builtin symbol set, so rebuilt compilation failed early with `Undefined identifier: _net_create_redirect`
- Root-cause repair:
  - semantic builtin registration now includes the missing `std/net` surface instead of relying on partial symbol exposure
- Regression consequence:
  - rebuilt `$VJ_ARTIFACT_ROOT/bin/vj` now passes the mounted-router Stage 9C regressions again:
    - `tests/express/testNestedRouterParentChildParams.vj`
    - `tests/express/testRouterMountMetadata.vj`
    - `tests/express/testMountedRouterExample.vj`
- Follow-up caution:
  - semantic/VM builtin drift is now a known product risk class for Stage 9C
  - when another stdlib wrapper compiles in the VM but fails in rebuilt compiler mode, audit both builtin registration tables before touching Express business logic

- [x] Latest execution note (2026-06-22, host-native `std/net` contract pass):

- The same builtin-surface drift existed one layer lower on the host-native lane:
  - semantic + VM already knew about the active `std/net` / Express helper builtins
  - but LLVM runtime declaration and `vj_native_runtime` still did not expose the same `vj_net_*` / `vj_mw_error_*` symbol surface
- Root-cause repair:
  - `src/codegen/llvm_backend.cpp` now declares the full active `std/net` + Express request-state/error-state runtime surface for native codegen
  - `src/runtime/vj_native_runtime.hpp/.cpp` now expose matching native implementations for:
    - `std/net` wrapper entry points
    - response sent/reset bookkeeping
    - typed middleware error state helpers
    - keepalive/pool stats placeholders
    - in-memory rate-limit helpers
  - the native runtime implementation was intentionally kept free of new STL container/runtime-link dependencies, so standalone native executables do not pick up a fresh C++ ABI/link failure
- New evidence:
  - `zig build test-native-pipeline`
  - `tests/codegen/test_native_pipeline.cpp` now includes `native_pipeline_runs_std_net_stub_contract`
- Practical consequence:
  - host-native Express work is no longer waiting on a missing `std/net` symbol surface before product-level behavior can be validated

- [x] Latest execution note (2026-06-22, semantic/LLVM/VM `std/net` contract convergence):

- The remaining drift class on this lane was VM registration itself:
  - semantic registration and LLVM native declarations already consumed the shared `src/semantic/net_mw_builtin_contracts.hpp` table
  - but `src/vm/vm_stdlib_net.cpp` still hand-registered `_net_*` / `_mw_*` entries one by one, which left name/arity drift possible again below the compiler
- Root-cause repair:
  - `vj_stdlib_register_net(...)` now registers the active `std/net` + Express middleware-error builtin surface by iterating the shared contract table
  - VM-side implementation binding is resolved explicitly per builtin, so the active symbol set and arity contract now converge across semantic analysis, LLVM lowering, and VM startup
  - dead `_mw_chain_*` VM-only registrations were dropped from the active surface instead of preserving a second undocumented contract
- Evidence:
  - `zig build test-semantic-analyzer`
  - `zig build test-native-pipeline`
  - `zig build test-vm`
  - `zig build test-vm-debug`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterParentChildParams.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterMountMetadata.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterExample.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`
- Follow-up note:
  - the earlier `test-vm` link debt was root-caused to incomplete test-target source assembly in `build.zig`, not to a runtime contract mismatch
  - `build.zig` now assembles VM test targets with the required JSON, file-I/O, and IR support sources, so the new VM builtin-contract regression executes on a real green target instead of a broken harness

- [x] Latest execution note (2026-06-22, native middleware-error/runtime contract pass):

- The next lower-layer proof point for Express was native host execution, not VM registration alone:
  - Stage 9C depends on `_net_response_*` and `_mw_error_*` builtins for response lifecycle and typed middleware error propagation
  - those symbols were already registered and implemented, but they still needed executable-level evidence on the LLVM/native path
- Root-cause closure:
  - `tests/codegen/test_native_pipeline.cpp` now includes `native_pipeline_runs_mw_error_runtime_contract`
  - the new compile-and-run regression proves native executables can call `_net_response_reset`, `_net_response_mark_sent`, `_net_response_sent`, `_mw_error_raise_parts`, `_mw_error_has`, `_mw_error_status`, `_mw_error_code`, `_mw_error_message`, `_mw_error_details`, and `_mw_error_clear` end-to-end
- Evidence:
  - `zig build test-native-pipeline`
- Practical consequence:
  - Express middleware error and response-state semantics are now backed by executable-level host-native evidence, not only semantic/VM/native symbol-table alignment

- [x] Latest execution note (2026-06-24, response-sent single-source pass):

- Another response-lifecycle cleanup is now explicit at the source level:
  - `stdlib/express/responseCore.vj` no longer performs a second helper-local `_net_response_mark_sent(...)` after `net.serverReply(...)`
  - sent-state transition is now owned by the lower `std/net` reply primitive itself, which already marks the request as terminal on both the VM and native lanes
- Why this matters:
  - it keeps `headersSent(...)` closer to Node Express philosophy, where response-write state is fundamentally transport/runtime truth rather than a second helper-local bookkeeping side effect
  - it also removes one more place where response lifecycle semantics could drift if helper code and runtime code stopped agreeing
- Follow-up closure:
  - `stdlib/express/responseModelCore.vj` now also removes the public `Response.sent` field entirely
  - practical consequence: handler-facing lifecycle state no longer advertises a copied bool that can drift from `_net_response_sent(...)`
- Evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseLifecycle.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseFormatHandlersTypedContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponse.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModTypeExports.vj`
  - `zig build test-native-pipeline`
  - `tests/codegen/test_native_pipeline.cpp::native_pipeline_server_reply_sets_sent_state_contract`

- [x] Latest execution note (2026-06-22, semantic/LLVM/VM `std/json` contract convergence):

- The same drift class that previously existed for `std/net` also existed for `std/json`:
  - semantic builtin registration, VM native registration, and LLVM native declaration each maintained their own hand-written `_json_*` surface
  - that left the JSON substrate exposed to the same “one lane updates, another silently drifts” product risk class
- Root-cause repair:
  - `src/semantic/json_builtin_contracts.hpp` now defines the active `_json_*` runtime surface, including text helpers and native-value/`any` helpers
  - `src/semantic/semantic_analyzer.cpp`, `src/vm/vm_stdlib_json.cpp`, and `src/codegen/llvm_backend.cpp` now consume that shared contract instead of preserving three separate name/arity/return tables
  - semantic and VM regression coverage now validates the shared JSON contract directly
- Evidence:
  - `zig build test-semantic-analyzer`
  - `zig build test-vm`
  - `zig build test-native-pipeline`
- Practical consequence:
  - Express Stage 9C can keep deleting compatibility JSON transport above the language layer with lower risk that `std/json` itself will split across compiler, VM, and native host execution

## Next Batch: Must-Finish Before Broader Cleanup

- [x] Rebuild and verify the VM-side `_call_handler(...)` recovery draft so `ROUTE_HANDLER_RUNTIME_ERROR` and `MIDDLEWARE_RUNTIME_ERROR` reliably reach typed error middleware
- [x] Add/verify double-send protection when an error path runs after a response has already been sent
- [x] Decide and document the final GA error classification set: `NOT_FOUND`, `METHOD_NOT_ALLOWED`, `BAD_REQUEST`, `ROUTE_HANDLER_LOOKUP_ERROR`, `MIDDLEWARE_HANDLER_LOOKUP_ERROR`, `ROUTE_HANDLER_RUNTIME_ERROR`, `MIDDLEWARE_RUNTIME_ERROR`, `PARAM_HANDLER_ERROR`
- [x] Treat native middleware-error clear as lifecycle deallocation (set slot `in_use=false`) so stale cleared error slots no longer consume fixed runtime capacity

These three items should be finished before spending time on broader API-surface cleanup, because they determine whether Express can safely handle production failure paths at all.

## Work Package 1: Direct Function Handler Contract

**Priority**: P0  
**Audit refs**: P0-1, P0-6, P1-6, P2-2  
**Goal**: Canonical route registration accepts real handler functions instead of string names.

**Primary surfaces**:

- `stdlib/express/appRoutes.vj`
- `stdlib/express/router.vj`
- `stdlib/express/routerCore.vj`
- `stdlib/express/routerRegisterCore.vj`
- `stdlib/express/appServer.vj`
- `tests/express/**`
- function value / closure / cross-module function alias compiler-runtime support

**Tasks**:

 - [x] Define the public handler type for canonical routes, e.g. `func(Request, Response) -> void` or the final VJ equivalent
 - [x] Add a minimal language-level regression proving functions can be stored, passed across modules, and called later with struct arguments
- [x] Add a minimal language-level regression proving structs that contain function-array fields with imported struct-typed signatures remain field-access-safe
- [x] Add a route-level regression proving `getRoute(app, "/users/:id", handleUser)` compiles
- [x] Add a runtime regression proving `listen` or the canonical app dispatcher invokes the function handler
- [x] Change canonical route storage so the handler is a typed callable, not only a string
- [x] Keep string-handler registration only as `compat`/legacy API if needed
- [x] Add direct closure handler regression (local lambda) via dispatch path
 - [x] Rename or split current string APIs so public docs cannot confuse them with the GA API
 - [x] Explicitly document GA support for cross-module closure-returned handlers used as direct routes
- [x] Add multiple handlers for one route or explicitly defer route handler arrays to a later tier
  - Deferred: Route handler arrays are explicitly out-of-scope for GA in Stage 9C; GA path requires one direct terminal route handler plus explicit route-level middleware arrays.
- [x] Update `stdlib/express/README.md` Quick Start to use direct handler functions
- [x] Update GA candidate examples to use direct handler functions in GA-only flows
- [x] Add a scan/check that fails if GA examples use `getRoute(..., "...")` string handlers

**Acceptance**:

 - [x] canonical route examples use direct functions
 - [x] string handler names are not part of the GA route-registration contract
 - [x] route handler tests cover local functions, imported functions, and at least one closure/lambda case or explicitly document closure deferral
- [x] no Stage 9C GA example requires manual handler dispatch

Evidence found this pass:

- `app.vj` now exposes `RouteHandler = func(Request, Response) -> void` as the canonical GA route signature.
- `matchRoute` now reports `"direct": true` for canonical `getRoute(..., handler)` registrations (and stores `direct_index`).
- `dispatchRequest` now executes canonical direct handlers via function index dispatch from `app.router.direct_handlers`, with string-name fallback removed from the Express route path.
- Direct route execution tables and route-record identity now stay aligned again across appRoute/router registration (`direct_index` and `direct_handler_name` stay coherent with `direct_handlers`).
- Cross-module closure-returned direct handlers now survive route registration and dispatch: closure names are normalized consistently between router metadata and `app.router.direct_handlers`.
- Route registration is now direct-function-only on the active Express source surface; earlier `*ByName` compatibility entrypoints are no longer part of the product contract, and examples no longer teach string handler registration.
- `appUseRouter` is now the preferred GA mount contract and uses `routerLib.useRouter`; no `attachSubRouter` runtime symbol path is present in the current source path.
- GA onboarding parity issue is now closed for direct handlers: `examples/demos/expressDemo.vj`, `examples/express/hello.vj`, `examples/express/restApi.vj`, `examples/express/staticServer.vj`, `examples/express/middleware.vj`, and `examples/express/todoApi.vj` all use direct handlers with `express/mod` and `listen()`, while blocking loops remain on `express/appServer`.

**Evidence**:

- `tests/express/testDirectHandlers.vj` now covers direct handler route registration, request dispatch, and typed middleware/error ordering.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDirectHandlers.vj` now passes.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testFuncArrayFieldCrossModule.vj` covers cross-module function array fields.
- `tests/bugs/testFuncTypeAliasCrossModule.vj` verifies alias and cross-module callable behavior.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/tmpcheck3.vj` now proves an imported closure-returned route handler survives app storage and dispatch.
- [x] docs/example diff
- [x] quick/stress validation results (`scripts/checks/general/check_ga_examples_no_string_routes.sh`; `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDirectHandlers.vj`; `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`; `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddleware.vj`)

## Work Package 2: Middleware Pipeline And `next()`

**Priority**: P0  
**Audit refs**: P0-2, P2-2, P2-3  
**Goal**: Middleware becomes a real pipeline, not a string registry.

**Primary surfaces**:

- `stdlib/express/appRoutes.vj`
- `stdlib/express/middleware.vj`
- `stdlib/express/middlewareChainCore.vj`
- `stdlib/express/appServer.vj`
- `tests/express/testMiddleware*.vj`

**Tasks**:

- [x] Define canonical middleware type: request, response, next/control value
- [x] Decide the VJ representation for `next()`: function callback, enum/control return, or runtime continuation
- [x] Implement pathless `use(middleware)` behavior
- [x] Implement path-scoped `use(path, middleware)` behavior
- [x] Support middleware before route dispatch
- [x] Support middleware after mounted router path stripping
- [x] Stop the pipeline when response has been sent
- [x] Route explicit middleware errors into error middleware
 - [x] Add route-level middleware support or explicitly defer route middleware arrays
- [x] Remove example-local middleware chains from GA examples

**Acceptance**:

- [x] middleware can mutate request/response before route handler
- [x] middleware can stop the request by sending a response
- [x] middleware can pass control to the next middleware/route
- [x] path-scoped middleware behavior is tested
- [x] no canonical middleware API requires string handler names
- [x] middleware handler names no longer live in parallel arrays; `MiddlewareEntryRecord.handler_name` is the single diagnostic-name source and the typed handler arrays are execution-only
- [x] the old simplified `Middleware` entry shell is removed; public middleware inspection uses the complete `MiddlewareEntryRecord` layer record
- [x] explicit-next and error-next middleware execution ordering is regression tested
- [x] exported middleware-chain structs with typed handler arrays remain runtime-safe for app and router registration flows

**Evidence**:

- [x] middleware unit/regression tests
- [x] mixed registration regression test in `tests/express/testDirectHandlers.vj`
- [x] param handler runtime regressions in `tests/express/testParamHandlers.vj` and `tests/express/testNestedRouterParamHandlers.vj`
- [x] mounted-router middleware regression in `tests/express/testNestedRouterMiddleware.vj`
- [x] route-level middleware regression for GET/POST/PUT/DELETE/PATCH in `tests/express/testRouteLevelMiddleware.vj`
  - [x] matched-route dispatch now runs through a dedicated `dispatch_matched_route_core(...)` helper so the oversized outer `dispatchRequestCore(...)` frame no longer owns the route-local `Request`/`Response` path
- [x] realistic auth/logging example
- [x] body parsing example with canonical middleware surface
- [x] repeated-run evidence

## Work Package 3: Error Pipeline

**Priority**: P0  
**Audit refs**: P0-3, P1-10  
**Goal**: Handler and middleware failures enter a canonical error pipeline.

**Design reference**:

- [../express/error-pipeline-design.md](../express/error-pipeline-design.md)

**Primary surfaces**:

- `stdlib/express/appServer.vj`
- `stdlib/express/appRoutes.vj`
- `stdlib/express/middlewareCore.vj`
- `stdlib/express/response*.vj`
- runtime exception/handler invocation APIs

**Tasks**:

- [x] Define canonical error middleware type
- [x] Wire error middleware into the main request path
- [x] Detect missing handler/function invocation failure
- [x] Detect explicit middleware error
- [x] Detect thrown/runtime handler error with preserved dispatch diagnostics from the VM call layer
- [x] Add default error handler with development vs production formatting
- [x] Distinguish route not found, method not allowed, malformed body, handler not found, and handler exception
- [x] Ensure error handler cannot double-send after response is already sent
- [x] Add diagnostics for route, method, handler/function identity, and current request context

**Current verified state**:

- `dispatchRequest()` now routes not-found, missing route-handler, and missing middleware-handler failures through `run_error_middleware()`.
- Canonical direct error handlers are now typed as `func(HttpError, Request, Response) -> void`, and the older direct/by-name compatibility registrations have now been removed from the active source surface.
- Error payloads are still encoded as JSON strings for `_call_handler(...)` compatibility fallback paths, so the runtime contract is only partially migrated.
- Explicit middleware-raised errors now enter the same typed error pipeline for app-level and mounted-router middleware, with regression coverage in `tests/express/testMiddlewareErrorPropagation.vj`.
- `_call_handler(...)` / `_call_fn(...)` runtime failures now expose a dispatch-failure snapshot from the VM call layer (`_dispatch_error_has`, `_dispatch_error_kind`, `_dispatch_error_code_name`, `_dispatch_error_message`, ...), and `express/appServer` attaches that data to `HttpError.details.dispatch_failure` for route/middleware/param runtime failures.
- Typed middleware execution has now shed another compatibility crutch:
  - executable `MiddlewareEntryRecord` state now uses `kind_tag: int` instead of a string execution discriminator
  - `middlewareChainCore` also exposes helper predicates (`middlewareIsWithNext(...)`, `middlewareIsWithErrorNext(...)`, `middlewareIsError(...)`) so dispatch logic stays structured
  - typed middleware / typed error middleware now dispatch directly from structured handler indexes in `appServer`
  - handler-name reverse lookup, `_handler_exists(...)`, and string-tag branching are no longer part of the typed middleware hot path

- [x] Latest execution note (2026-06-25, no-named-middleware pass):

- Another compatibility-only middleware lane has now been removed:
  - `useLegacyNamedMiddleware(...)` and `routerUseLegacyNamedMiddleware(...)` are gone from the source surface
  - string-based `middlewareAdd(...)` / `addMiddleware(..., handler_name)` registration is also gone from the source surface
  - public `addMiddleware(...)` now accepts the same typed `func(Request, Response, func() -> void) -> void` middleware as the rest of the product path
  - middleware runtime dispatch no longer falls back to named handler lookup for middleware entries
  - canonical middleware registration is now typed-function-only across app and router paths
- Native direct callback dispatch is now live for the first-class function lane that Express depends on:
  - LLVM lowering no longer treats function values as unsized bare LLVM function types when they flow through locals/params
  - native `_call_fn(...)` now receives an injected fixed `arg_count` plus packed machine-word callback args
  - the native runtime now dispatches direct callback pointers through that packed trampoline instead of returning `UNAVAILABLE_NATIVE_DISPATCH`
  - native release builds now also preserve top-level named handler symbols through `llvm.used`, so `_call_handler(...)` keeps working under LTO/dead-strip instead of silently losing handlers that are only reachable by name
- Response lifecycle hardening is now drafted as well: `dispatchRequest()` resets request-scoped sent state at request entry, default error senders short-circuit when a response is already sent, response helpers now consult `headersSent` via request-scoped runtime state, and `tests/express/testResponseLifecycle.vj` captures double-send plus repeated-request behavior. The currently checked-in `$VJ_ARTIFACT_ROOT/bin/vj` still reflects the pre-rebuild behavior for helper-level `headersSent` / double-send checks.
- Error construction is also being consolidated into `express/middlewareCore` so route/middleware/param failure shapes stop being hand-built inside `appServer.vj`. A dedicated constructor-level regression is still deferred until the rebuilt runtime can stably round-trip imported `HttpError` helpers through response formatting.
- Express surface minimization continued one notch lower too:
  - dead legacy verb sugar wrappers (`getLegacyRoute(...)`, `postLegacyRoute(...)`, `putLegacyRoute(...)`, `deleteLegacyRoute(...)`, `patchLegacyRoute(...)`) have been removed from `routerRegisterCore`
  - the remaining string-registration contract is now easier to reason about: one generic legacy route mutator
  - this keeps Work Package 5 moving in the Node/Express direction: fewer alternate spellings, smaller lower-level API, clearer canonical first path
- Param-handler registration has now been tightened on the public surface as well:
  - `setLegacyParamHandler(...)` and `setLegacyAppParamHandler(...)` are gone from the source surface
  - canonical app/router param hooks now register through typed function handlers only
  - this is a direct Node/Express philosophy alignment step: `router.param(...)`-style behavior belongs on function registration, not string-name lookup
- Direct route dispatch has now been tightened on the runtime path too:
  - canonical direct routes now execute from `app.router.direct_handlers` via `_call_fn(...)`
  - the old branch that could replay a matched direct route through named `_call_handler(...)` fallback after direct dispatch has been removed
  - this keeps the hot path aligned with the product contract: direct routes are true function routes, not name-indirected routes with a typed facade
- App-level string route registration has now been tightened as well:
  - `express/appRoutes` no longer exports `addLegacyRoute(...)`, `addLegacyRouteWithMiddleware(...)`, `addLegacyRouteWithNextMiddleware(...)`, `addLegacyRouteWithErrorNextMiddleware(...)`, or `defineLegacyRoute(...)`
  - this keeps the product-facing app surface closer to Node Express philosophy: app-level registration teaches function routes first, not migration helpers
- Router-level string route registration has now been removed as well:
  - `express/router` and `express/routerRegisterCore` no longer export `addLegacyRoute(...)` or the legacy named route-with-middleware variants
  - `express/appServer` no longer executes named route or named param-handler fallback inside the Express routing path
  - this is the actual product-grade cutover point: Express route definition is now callable-only instead of "function-first with a hidden string backdoor"
- Compatibility-route retirement has now started moving through the mini-app regression suite too:
  - mount/rebuild/imported-return regressions that only validate router composition are being migrated from `addLegacyRoute(...)` to typed `addRouteFn(...)`
  - this matters because those tests are part of Work Package 4 evidence, and they should prove Router-as-mini-app semantics directly instead of silently depending on the legacy named-dispatch lane
  - this is the right next step before deleting more of the remaining low-level compatibility route surface from `express/router`
- The same cleanup is now moving through older router/integration/perf fixtures too:
  - `testRouter.vj`, `testIntegration.vj`, `testStress.vj`, and `testRouter_profile.vj` are being shifted to typed function route registration where they only validate route-table shape or matching behavior
  - this is important philosophically as well as mechanically: Node Express's product shape teaches callable middleware/handlers as the real contract, and VJ should stop teaching string-name registration in non-compatibility evidence
- That retirement pass has now pushed the remaining test-side named-route usage into a much smaller tail set:
  - generic router/integration/stress/profile and mounted-param/middleware regressions now ride the typed direct-route contract
  - the old ordinary-test `addLegacyRoute(...)` usage has been eliminated
  - this is exactly the right shape for the product: Node Express-style first-path tests now prove callable contracts directly, instead of hiding a migration contract under mainstream framework evidence
- Current direction check:
  - Work Package 4 evidence is no longer structurally leaning on a named-route lane at all
  - this is a meaningful Node/Express philosophy alignment point: the mainstream framework story is now callable handlers first all the way through router/app route definition

### Current local verification (source vs. runtime artifact split)

- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDirectHandlers.vj` passes for direct runtime failure regression paths, including route/middleware runtime errors.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDispatchBuiltinErrorContract.vj` passes for the lower-layer dispatch failure snapshot contract.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareErrorPropagation.vj` passes.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareEntryKindContract.vj` passes for the structured typed middleware/error-middleware metadata contract.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseLifecycle.vj` passes and includes repeated-request double-send checks.
- `zig build test-native-pipeline` passes, including `native_pipeline_runs_direct_dispatch_callback_contract`, `native_pipeline_runs_named_dispatch_contract`, and `native_pipeline_reports_named_dispatch_lookup_failure`.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterErrorMiddleware.vj` passes; the remaining runtime log chatter is from the current checked-in binary being built from older sources.

**Acceptance**:

- [x] route handler lookup failure reaches error middleware
- [x] middleware lookup failure reaches error middleware
- [x] direct typed error handler receives structured `HttpError.code` for current lookup-failure paths
- [x] method-not-allowed path reaches error middleware with a distinct `METHOD_NOT_ALLOWED` code
- [x] route handler runtime error reaches error middleware
- [x] middleware runtime error reaches error middleware
- [x] runtime handler failures preserve VM dispatch diagnostics in the typed Express error details payload
- [x] missing route and method not allowed now produce distinct diagnostics
- [x] production mode does not leak internal stack/details by default
- [x] response-already-sent paths reliably block default error fallback and helper-level double-send across rebuilt runtime validation

**Evidence**:

- [x] error-path regressions for missing route, method not allowed, missing route handler, and missing middleware handler in `tests/express/testDirectHandlers.vj`
- [x] diagnostics regressions in `tests/express/testDirectHandlers.vj`
- [x] lower-layer dispatch failure snapshot regression in `tests/express/testDispatchBuiltinErrorContract.vj`
- [x] GA error code set defined and aligned in `docs/express/error-pipeline-design.md`
- [x] dev/prod output samples in `tests/express/testErrorResponseFormat.vj`
- [x] response lifecycle regression in `tests/express/testResponseLifecycle.vj` after rebuild-level validation

## Work Package 4: Router As Mini-App

**Priority**: P0/P1  
**Audit refs**: P0-4, P1-7, P2-3  
**Goal**: Router behaves like a mountable mini-app with routes, middleware, params, and error handling.

**Primary surfaces**:

- `stdlib/express/router.vj`
- `stdlib/express/routerCore.vj`
- `stdlib/express/appRoutes.vj`
- `stdlib/express/appServer.vj`
- `tests/express/testNestedSubrouters.vj`
- `tests/express/testSimpleNestedRouter.vj`

**Tasks**:

- [x] Define Router public contract independent of serialized JSON route tables
- [x] Give Router its own middleware stack
- [x] Give Router its own error middleware stack or explicitly inherit app-level handling
- [x] Implement `use(prefix, router)` with base URL context
- [x] Define parent/child params behavior and whether `mergeParams` exists
- [x] Preserve route params across nested routers
- [x] Add router-local param middleware or explicitly defer
- [x] Replace serialized route-count mounting with structured router mounting
- [x] Add nested router + middleware + param tests

**Acceptance**:

- [x] mounted router can handle routes under a prefix
- [x] mounted router middleware runs only for its prefix
- [x] nested router params behave predictably
- [x] mounted router request context exposes cumulative `base_url`
- [x] router does not rely on hidden JSON blobs for GA behavior

**Evidence**:

- [x] nested router regression tests (`tests/express/testNestedRouterMiddleware.vj`, `tests/express/testNestedSubrouters.vj`, `tests/express/testSimpleNestedRouter.vj`) with `testSimpleNestedRouter.vj` now asserting typed `mountedRouter*` metadata instead of `sub_routers` payload
- [x] nested router param-handler regression tests (`tests/express/testNestedRouterParamHandlers.vj`)
- [x] parent+child param merge regression (`tests/express/testNestedRouterParentChildParams.vj`)
- [x] mounted/nested route handlers observe the same merged `req.params` values that already reach param handlers (`tests/express/testNestedRouterParentChildParams.vj`)
- [x] mounted/nested route handlers now also observe cumulative `req.base_url` on the canonical runtime path (`tests/express/testNestedRouterBaseurlContract.vj`)
- [x] mounted method-not-allowed path reaches app-level error middleware on canonical mini-app flow (`tests/express/testNestedRouterErrorMiddleware.vj`)
- [x] nested router error-middleware regression tests (`tests/express/testNestedRouterErrorMiddleware.vj`)
- [x] flattened-route runtime regression without `sub_routers` metadata (`tests/express/testNestedRouterFlattenedRuntime.vj`)
- [x] structured router mutation path no longer stores raw `sub_routers` mount JSON on `Router`, so GA runtime does not depend on serialized mount summaries
- [x] typed mount metadata regression via structured mount records plus compatibility helpers (`tests/express/testRouterMountMetadata.vj`)
- [x] compatibility-metadata scrub regression for mixed legacy mount path (`tests/express/testAppUseRouterClearsCompatMetadata.vj`)
- [x] direct structured `appUseRouter(...)` compatibility-metadata scrub regression (`tests/express/testMountRouterStructClearsCompatMetadata.vj`)
- [x] compatibility mount summary path now accumulates on app-level typed legacy mount records plus the mirrored `app.sub_routers` string for legacy `mountRouter()` callers, so structured router mutations no longer clear legacy compatibility payloads while raw JSON stops being the only source of truth
- [x] app-level structured mount rebuild logic centralized in `express/app` so compatibility cleanup no longer lives as duplicated raw `sub_routers` sentinel assembly in `appRoutes`
- [x] legacy `mountRouter()` mirror generation now also routes through the app-level typed compatibility contract instead of locally hand-assembling compatibility JSON in `appRoutes`
- [x] `express/appRoutes` route/middleware/error-middleware mutators now rebuild through shared runtime helpers instead of repeatedly hand-copying `App` fields and manually mirroring direct-handler arrays
- [x] derived compatibility-mount accessors now rebuild legacy summary JSON from structured mount slices in the lower-level app/router modules, reducing direct field dependence on raw `sub_routers` and removing mutable router-side compatibility JSON state without keeping compat-summary helpers on the aggregate GA surface
- [x] route registration + mounted child route rewrite no longer use serialized JSON as the runtime route-table storage; Express now keeps the route table in canonical `RouteRecordInfo[]` and only rebuilds JSON route objects for compatibility/debug surfaces
- [x] middleware registration + mounted middleware merge paths now build compatibility middleware metadata through native `std/json` object builders in `middlewareChainCore` / `router`, removing bracket-splice JSON assembly from the mini-app middleware path
- [x] middleware runtime and error-middleware runtime now read canonical `MiddlewareEntryRecord[]` entries directly, and compatibility JSON can be cleared without breaking dispatch (`tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj`)
- [x] mainstream app/router/route middleware APIs now require explicit `next()` callbacks, and the separate two-argument legacy middleware handler array has been removed from the typed runtime contract
- [x] string-based middleware registration has been removed from `middlewareChainCore`, `express/middleware`, and `express/middlewareCore`; `addMiddleware(...)` is now typed-function-only (`tests/express/testMiddlewarePublicChainContract.vj`)
- [x] route matching now has a structured internal result contract (`RouteMatchResult`, `matchRouteInfo(...)`) and `appServer` consumes that typed path directly; the legacy JSON route-match wrapper has been removed from the product surface
- [x] route decoding/scanning is now shared across `matchRouteInfo(...)`, `findMatchingRouteRecord(...)`, and allowed-method lookup, and `allowedMethodsList(...)` provides a typed method-not-allowed surface used directly by runtime and tests
- [x] `RouteMatchResult` is now scalar-only: metadata stays on the match result, while params and route-record indices come from canonical route-record / `pathExtractParams(...)` helpers so runtime param-handler lookup and mounted param-handler merges no longer depend on match-result payload arrays
- [x] `express/mod` no longer re-exports route-introspection helpers at all; typed diagnostics (`RouteMatchResult`, `matchRouteInfo(...)`, `allowedMethodsList(...)`) are now constrained to lower-level `express/router`
- [x] route-core dead shells removed: `RouteRecordInfo` no longer carries a route-level named-handler placeholder, `RouteMatchResult` now exposes only `direct_handler_name`, and `routerCore` no longer keeps unused `RouteEntry` compatibility builders as if they were part of the canonical router model
- [x] language-layer Express debug coupling reduced: imported-type and type-lookup diagnostics no longer hardcode `express/mod.vj`, `RouteMatchResult`, `app`, or `router` names inside semantic/type-checker debug paths; the compiler now uses generic env-driven filters instead of framework-specific watches
- [x] direct route runtime no longer falls back from canonical route records to any second route-name table; `RouteRecordInfo.direct_handler_name` is now the single route-identity truth on the dispatch path
- [x] `App` no longer mirrors direct-route execution tables; the canonical callable route tables live only on `Router`, and app dispatch reads through `app.router`
- [x] param-handler dispatch now uses one structured record table; runtime matches by param key, calls the typed handler on that record, and keeps the diagnostic handler name on the same record
- [x] param-handler runtime no longer depends on compatibility JSON mirrors; regression added for “cleared compat JSON still dispatches param handlers” (`tests/express/testParamHandlerRuntimeIgnoresCompatJson.vj`)
- [x] request-route-param transport is now typed end-to-end in the runtime path: `Request` carries `RequestParam[]`, and `appServer` rebuilds those params from canonical typed route records plus `pathExtractParams(...)` rather than from compatibility JSON strings
- [x] router-wide compatibility/debug dumping is no longer part of `routerCore`; typed route/param/mount records are the lower-level inspection contract instead of a bulk JSON snapshot
- [x] middleware compatibility/debug views now also prefer typed middleware records over the mutable mirror string: `middlewareChainCore` exposes native `MiddlewareEntryRecord[]` views, and regression coverage exists for corrupted middleware mirror input (`tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj`)
- [x] `express/middleware` public chain helpers now delegate to the typed middleware chain core instead of maintaining a second public chain model (`tests/express/testMiddlewarePublicChainContract.vj`)
- [x] error transport is now split into `express/errorCore`, so `HttpError` constructors/builders no longer have to live inside the same module that fronts public middleware helpers; `express/middlewareCore` is now a thin facade over `errorCore` plus `middlewareChainCore`
- [x] wrapper exports in `express/middleware` and `express/middlewareCore` now declare their public signatures against the underlying canonical imported types (`_MiddlewareChain`, `_HttpError`) instead of stacking an extra local alias layer into exported function signatures; this keeps the public facade path green for named imports (`tests/express/testMiddlewarePublicChainContract.vj`, `tests/express/testMiddlewareErrorPropagation.vj`, `tests/express/testModAggregateSurface.vj`)
- [x] namespace-imported middleware/helper paths are green again through `express/middlewareCore`, `express/cookieSupport`, and related helper modules (`tests/express/testMiddlewareExtended.vj`)
- [x] the earlier route-table struct-array migration exposed an underlying VJ/runtime field-access defect for “array element then field” reads; that language-layer blocker has since been repaired, and Express has now moved route and middleware runtime state onto canonical struct-record arrays
- [x] nested router stress loop for deep mount chains (`tests/express/testNestedRouterStressLoop.vj`)
- [x] app + router example (`examples/express/mountedRouterApp.vj`)
- [x] mounted app+router regression with direct handlers and typed param handlers (`tests/express/testMountedRouterExample.vj`)
- [x] separated `testMountedRouterExample` named-route assertion into an isolated mount builder so direct-mount coverage does not perturb `/api/ping`/`/health` helper scenarios
- [x] app-level structured mount metadata helpers exposed without touching `sub_routers` (`tests/express/testAppMountContract.vj`)
- [x] typed mounted-router records now carry nested child-mount count as part of the real structured contract, so compat-summary derivation no longer has to hard-code `nested_mount_count: 0` for structured mini-app flows
- [x] ordinary app rebuild helpers used to flow through one core-state path that cleared the raw compat mirror by default, so only dedicated compat-mount helpers could rewrite `sub_routers` / `compat_mounts`; that compat path is now removed
- [x] stress loop for nested routers
- [x] VM `_call_handler` recovery now infers handler closure capture shape from bytecode and initializes safe fallback upvalues instead of hardcoded `upvalue_count = 0`
- [x] rebuild and rerun the aggregate-wrapper regressions after the imported-symbol lower-layer fix set lands in a fresh compiler binary

## Work Package 5: Public API Surface Consolidation

**Priority**: P0/P1  
**Audit refs**: P0-5, P2-15  
**Goal**: Users get one coherent Express import surface instead of internal module leakage.

**Primary surfaces**:

- `stdlib/express/mod.vj`
- `stdlib/express/README.md`
- `docs/express/vj-express-framework.md`
- package/import docs

**Tasks**:

- [x] Decide final public import style: `express/mod` is the preferred GA onboarding surface, while the documented canonical module set remains available for finer-grained imports
- [x] Make `express/mod.vj` actually expose a GA aggregate wrapper surface
- [x] Move internal modules out of public docs or label them internal
- [x] Remove the old fixed-slot `express/express.vj` compatibility router and its dedicated tests
- [x] Normalize import paths: public GA examples use `express/...`, with the documented canonical module set as the preferred onboarding path today
- [x] Add import-path lint/scan for public docs/examples
- [x] Update all GA examples to the chosen import style

Current closure note:

- `express/mod` now covers the main app + router flow as well as the primary onboarding imports needed for mounted-router, aggregate route, and public type regressions.
- `express/mod` keeps the main GA request surface, while response header inspection stays on `express/response` so the aggregate surface does not widen around a duplicate header reader.
- `express/mod` keeps first-path app/router/request onboarding, while response mutation and CORS/static helper entrypoints now intentionally live on lower modules.
- `express/mod` no longer re-exports compatibility mount-summary helpers; aggregate onboarding now stays on typed mount metadata while lower-level compat-summary access remains in `express/app` and `express/routerCore` only.
- `express/mod` also no longer re-exports compatibility-cleanup helpers or explicitly legacy-named error helpers; those remain lower-level migration/debug surfaces only.
- `express/mod` also avoids redundant alias exports when a canonical helper name already exists, keeping the aggregate surface narrower and more consistent for GA onboarding.
- `express/mod` also no longer re-exports static probing helpers or result/config structs; GA static-file probing now lives entirely on `express/middleware`, and lower-level helpers such as `buildStaticPath(...)` remain outside the facade as well.
- `express/mod` also no longer re-exports route/middleware runtime-diagnostic error constructors or error-response assembly helpers; those stay on lower-level middleware/error modules while the aggregate surface keeps only generic app-facing error constructors.
- `express/mod` also no longer re-exports JSON-string response-format dispatch helpers such as `formatResponse(...)`; those remain lower-level response helpers instead of part of the GA onboarding contract.
- `express/mod` also no longer re-exports conditional-response helpers such as `sendNotModified(...)`; the helper stays lower-level on `express/responseCore` instead of the first-path facade, so the public onboarding surface does not teach HTTP validator plumbing by default.
- `express/mod` also no longer re-exports raw template-config JSON helpers; aggregate view rendering now stays on app-aware configuration plus structured render-result helpers rather than surfacing `config_json` transport.
- The aggregate response onboarding surface now keeps only the basic redirect path, while `send(...)`, header mutation, and response-state observation stay on `express/response`.

- Latest execution follow-up (2026-06-26, response type-setting demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `setType(...)`.
  - content-type shaping stays on `express/response`, which keeps the GA-facing `express/mod` surface smaller and leaves response-format ownership in the lower module.
  - `tests/express/testModAggregateSurface.vj` now imports `setType(...)` from the owning response module so the content-type contract remains covered.
- Latest execution follow-up (2026-06-26, plain send demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `send(...)`.
  - plain response sending stays on `express/response`, which keeps the GA-facing `express/mod` surface smaller and leaves the basic send contract with the owning response module.
  - `tests/express/testModAggregateSurface.vj` now imports `send(...)` from `express/response` so the redirect/send interaction stays covered without widening the facade.

- Latest response-facade cleanup (2026-06-26, redirect alias demotion):
  - `stdlib/express/response.vj` no longer re-exports `redirectTo(...)`.
  - `redirect(...)` remains the canonical redirect helper, so the response facade keeps only one public redirect name instead of a compatibility alias.
  - `tests/express/modWideInlineViewRegressionFixture.vj` now imports only the canonical redirect helper from `express/response`.
- `express/response` itself is now consolidated as a thin public facade over the split core modules, which removes duplicate send/template logic from the GA-facing module without re-exposing those internals to users.
- `express/mod` has now been pushed further in the same direction: route/middleware app assembly delegates back to canonical app/router runtime helpers, and the aggregate response helpers now forward to `express/response` instead of maintaining a second copy of response mutation/send behavior.
- `express/mod` no longer re-exports `run(...)`; blocking loops now stay on `express/appServer`, which keeps the aggregate onboarding surface on non-blocking `listen(...)` plus explicit lower-layer lifecycle ownership.
- `express/mod` now also labels the router mini-app tier correctly at the source level: route-builder composition (`routerRoute(...)`, `routerRouteGet(...)`, and the matching typed middleware variants), typed param handlers, typed router middleware, and `appUseRouter(...)` sit on the canonical aggregate path, while lower-level method-string helpers stay in `express/router` and explicitly legacy named-registration helpers remain migration-only.
- `express/mod` has now been tightened into a product-facing surface rather than a migration bundle: legacy string-registration and compatibility mount helpers are no longer re-exported there, and `tests/express/testModCanonicalRouterExports.vj` keeps the mounted-router aggregate path locked to canonical direct-function APIs.
- `express/mod` no longer re-exports `sendHtml(...)`; HTML response rendering stays on `express/response` / `express/viewSupport`, which keeps the aggregate onboarding surface closer to the tiny Node Express style and keeps render-heavy helpers out of the first-path contract.
- `stdlib/express/appServer.vj` now carries `HttpError` through the main route/middleware/error-middleware runtime path directly, and middleware-raised errors now flow through typed native field transport instead of serialized JSON.
- Express now exposes `raiseMiddlewareError(res, err)` from `express/appServer` and `express/mod`, so middleware no longer need to handcraft serialized error JSON to enter the typed error pipeline, and the old raw `_mw_error_raise(...)` form is no longer registered as part of the current runtime contract.
- The GA example set now matches that onboarding contract end-to-end:
  - `hello.vj`, `rest_api.vj`, `static_server.vj`, `middleware.vj`, `todo_api.vj`, `mounted_router_app.vj`, and `examples/demos/expressDemo.vj` all compile through the public `express/mod` surface, with blocking lifecycle ownership kept on `express/appServer`
  - `scripts/checks/product/express/check_express_ga_imports.sh` now scans that full GA example set instead of only a subset
- The split canonical module set remains supported for finer-grained imports and lower-level docs, but the first user example should no longer require internal-module knowledge.
- Current blocker compression:
  - `tests/express/testMinimalRouteCreateOnly.vj`, `tests/express/testMinimalRouteCreateGet.vj`, `tests/express/testModDirectRoute.vj`, `tests/express/testModFunctionsSplitTypes.vj`, and `tests/express/testModMinimalRouteAggregate.vj` now pass after the imported-type-alias and `type_resolve(...)` root-cause repairs.
  - `tests/express/testModRequestAliasLiteral.vj` plus `tests/express/testModTypeExports.vj` now prove that canonical aliases for `Request` / `Response` / `HttpError` are safe for local value construction and field reads too.
  - `tests/express/testModCanonicalRouterExports.vj` and `tests/express/testModAggregateSurface.vj` are green again after the latest lower-layer alias-resolution repair, so the aggregate onboarding path is no longer carrying a stale semantic mismatch on typed handlers or typed return structs.

**Acceptance**:

- [x] first user example does not require knowing internal module splits
- [x] public docs use one import style
- [x] internal support modules are not presented as product API

**Evidence**:

- [x] import path scan (`scripts/checks/product/express/check_express_ga_imports.sh`)
- [x] GA example compile gate (`scripts/checks/product/express/check_express_ga_examples_compile.sh`)
- [x] docs/example diffs

Open blocker note:

- `express/mod` now documents and exposes the intended GA onboarding surface, and the main aggregate route/mount regressions are green on a rebuilt compiler binary.
- Aggregate public type field access is now working on canonical aliases in `tests/express/testModTypeExports.vj`.
- Canonical alias exposure is now closed for the current aggregate surface:
  - `App`, `Request`, `Response`, `HttpError`, and `Router` are all safe on canonical aliases
  - local value construction through imported public struct aliases is covered by `tests/express/testModRequestAliasLiteral.vj`
- lower-layer evidence now includes `tests/semantic/test_semantic_analyzer.cpp`, which covers imported type-alias struct preservation in addition to earlier imported-linkage coverage

- [x] Latest execution note (2026-06-24, aggregate mounted-router record demotion pass):

- Another aggregate-facade boundary has now been tightened:
  - `express/mod` had still been exporting the raw `MountedRouterInfo` alias plus direct record access helpers such as `appMountedRouterAt(...)`, `appMountedRouters(...)`, and `mountedRouterAt(...)`
  - those helpers are valuable for lower-level typed-runtime evidence, but they are not part of an Express-like first-path facade
- Root-cause cleanup:
  - raw mounted-router record access now stays on lower-level `express/app` / `express/routerCore`
  - `express/mod` keeps only the thinnest mounted-router onboarding helpers (`*Count` and `*PrefixAt`) instead of surfacing implementation-record reads or deeper slice-count bookkeeping by default
  - the `MountedRouterInfo` alias regression coverage now remains lower-level rather than aggregate-facade proof
- Why this matters:
  - Node/Express philosophy favors a small compositional app/router facade, not a public mirror of internal mount bookkeeping
  - Work Package 5 still includes deleting the wrong abstractions from the public facade even when the lower-level typed runtime support remains important and fully tested

- [x] Latest execution note (2026-06-24, aggregate request-response plumbing demotion pass):

- Another default-facade boundary has now been tightened around runtime plumbing:
  - `express/mod` had still been exporting `createRequest(...)`, `createResponse(...)`, and `dispatchRequest(...)`
  - those helpers are useful and product-supported, but they belong to split request/response/server modules rather than to an Express-like first-path facade
- Root-cause cleanup:
  - aggregate tests that previously consumed those helpers now import them from `express/request`, `express/response`, and `express/appServer`
  - `express/mod` keeps handler-facing request/response helpers plus app/router assembly, while direct request construction and direct dispatch stay lower-level
  - `raiseMiddlewareError(...)` remains publicly surfaced because it is the intentional middleware-author bridge into the typed error pipeline, not just runtime plumbing
- Why this matters:
  - Node/Express default onboarding is centered on app/router composition and handler authoring, not on raw event simulation or internal response object factories
  - Work Package 5 is still about deleting public-surface drift even when the lower-level modules remain stable and fully supported

- [x] Latest execution note (2026-06-22, aggregate alias on-demand resolution pass):

- The last `express/mod` semantic failures were not in Express business logic; they came from compiler-side lazy type resolution for re-exported aliases referenced inside imported function signatures.
- Root-cause repair:
  - `src/semantic/semantic_analyzer.cpp` and `src/semantic/type_checker.cpp` now resolve unresolved imported `DECL_TYPE_ALIAS` entries on demand from the source module declaration instead of propagating half-resolved alias shells into downstream function signatures
  - this specifically closes the product bug where aggregate wrappers could expose handler params or return structs as semantic mismatches or “non-struct” values depending on import shape
- Fresh rebuilt evidence:
  - `tests/express/testModDirectRoute.vj`
  - `tests/express/testModCanonicalRouterExports.vj`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testModReexportIdentity.vj`

- [x] Latest execution note (2026-06-24, imported wrapper signature and direct named-handler inference pass):

- The next aggregate-surface failures were still not Express business logic bugs. They were lower-layer compiler defects:
  - imported public wrapper functions could reuse stale module-semantic signatures that no longer matched the exported declaration, which let aggregate helpers degrade into wrong or `void`-like contracts on some import paths
  - direct named handlers with omitted param types still had no reliable pre-body inference path from aggregate route-registration call sites
- Root-cause repair:
  - exported declarations are now unwrapped consistently during module/import/type reconstruction, so imported public functions are rebuilt from the real declaration shape rather than from export-shell artifacts
  - imported function signatures are only reused when the cached signature still matches the function declaration's concrete parameter/return contract
  - semantic analysis now runs a narrow call-site inference pass before body analysis to backfill missing param types on named handlers when the expected callable type is already concrete
  - reused function scopes and downstream validation now sync parameter symbols from the inferred function signature instead of holding onto stale `unknown` params
- Why this matters for Work Package 4 / 5:
  - `express/mod` onboarding stability is again being closed at the language layer instead of papered over with more framework wrappers
  - typed router/app assembly can keep deleting compatibility JSON and legacy helper exports only if aggregate helpers and direct named handlers stay stable across import shapes
- Fresh evidence:
  - `zig build`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModDirectRouteInferred.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModDirectRoute.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModFunctionsSplitTypes.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModReexportIdentity.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseLifecycle.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppMountContract.vj`

- [x] Latest execution note (2026-06-24, aggregate template-config export demotion pass):

- `express/mod` had still been exporting raw template-config JSON entrypoints (`renderTemplateWith(...)`, `renderTemplateLayoutWith(...)`, and their `*Result` variants) even though the Stage 9C public-surface docs already classified that transport as lower-level only.
- Root-cause cleanup:
  - those raw `config_json` template entrypoints are now removed from `stdlib/express/mod.vj`
  - the aggregate surface keeps the app-aware render helpers (`renderTemplate(...)`, `renderTemplateString(...)`, `renderTemplateLayout(...)`, and structured result helpers) while split modules keep the lower-level config-JSON hooks
- Why this matters:
  - this aligns the code with the intended Express-like product philosophy: the default facade should stay small and app-oriented, not expose internal transport knobs by default
  - Work Package 5 is not just about adding wrappers; it is about deleting the wrong exports from the GA facade

- [x] Latest execution note (2026-06-24, aggregate mount-slice helper demotion pass):

- Another aggregate-surface mismatch has now been removed:
  - `express/mod` had still been exporting mount slice index helpers such as `appMountedRouterRouteStartAt(...)`, `appMountedRouterParamHandlerStartAt(...)`, `mountedRouterRouteStartAt(...)`, and `mountedRouterParamHandlerStartAt(...)`
  - those are useful for lower-level rebuild/debug work, but they are not part of an Express-like default onboarding facade
- Root-cause cleanup:
  - those slice-index helpers now stay in lower-level `express/app` / `express/routerCore`
  - `express/mod` keeps the higher-level mounted-router view (`*Count`, `*At`, `*PrefixAt`, `*RouteCountAt`, `*ParamHandlerCountAt`) instead of exposing implementation-slice coordinates by default
- Why this matters:
  - Node/Express-style product shape favors a small compositional facade and pushes lower-level inspection knobs down a layer
  - Work Package 5 is still active wherever the aggregate facade leaks implementation-oriented metadata instead of user-facing framework concepts

- [x] Latest execution note (2026-06-24, runtime-backed `objectGetObject` pass):

- Another JSON typed-contract cleanup was pushed below Express into the shared language/runtime surface:
  - `std/json::objectGetObject(...)` had still been a VJ-level wrapper that loaded `any`, checked `nodeType(...)`, and manually defaulted to `object()`
  - that kept object-field reads one step behind the already-runtime-backed `objectGetString(...)` / `objectGetInt(...)` / `objectGetBool(...)` contract
- Root-cause repair:
  - `_json_object_get_object` is now a first-class JSON builtin contract
  - VM and native runtime both return the nested native object handle directly when present, or a fresh empty object handle when the field is missing/wrong-typed
  - `stdlib/std/json.vj::objectGetObject(...)` now delegates straight to that builtin instead of rebuilding the contract in VJ code
- Why this matters:
  - request/template/app-side object reads can keep moving off framework-local `any` narrowing and onto shared runtime-backed typed getters
  - this is the right direction for Stage 9C: fix the language/runtime substrate once, then let Express delete weakly typed read paths on top
- Fresh evidence:
  - `zig build`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonObjectGetObjectRuntime.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseLifecycle.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppMountContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`

- [x] Latest execution note (2026-06-24, runtime-backed `objectGetArray` pass):

- Another JSON field-access contract was pushed out of framework code and into the shared language/runtime surface:
  - object-field arrays were still coming back through generic `objectGet(...)` and then forcing upper layers to decide whether they had a real array or needed to synthesize `[]`
  - template/cache reconstruction was still one of the concrete Express paths carrying that burden
- Root-cause repair:
  - `_json_object_get_array` is now a first-class JSON builtin contract
  - VM and native runtime both return the nested VJ array directly when present, or an empty VJ array when the field is missing/wrong-typed
  - `stdlib/std/json.vj::objectGetArray(...)` now delegates to that builtin and exposes the result as `[any]`, so direct indexing works at the VJ type layer too
  - template cache reconstruction now uses that shared contract for `parts` / `variables`
- Why this matters:
  - this keeps moving typed JSON/array recovery into one shared substrate instead of leaving every framework surface to rebuild the same defaulting logic
  - this closes one more language-surface gap where runtime semantics had already improved but the VJ type experience still lagged behind
- Fresh evidence:
  - `zig build`

- [x] Latest execution note (2026-06-24, typed getter default symmetry pass):

- Another cleanup step moved repeated Express-side JSON shape/default logic into the shared language surface:
  - `std/json` direct typed getters now have caller-default variants across object, array, and path access (`objectGet*Default`, `arrayGet*Default`, `getValueAt*Default`)
  - text projection now has the same symmetry (`arrayGetTextDefault(...)`, `getValueAtTextDefault(...)`)
  - object shape probing also gained `hasObjectAnyField(...)`, so app-side compat-mount ingress no longer hand-rolls "does any known key exist?" checks inside Express
- Why this matters:
  - Work Package 4 and Work Package 5 still require deleting framework-local JSON narrowing and legacy metadata heuristics
  - this pass removes another reason for `express/app` and neighboring modules to keep bespoke fallback logic around `sub_routers`-era compatibility shapes
- Fresh evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonSiblingExports.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonArrayTypedGettersRuntime.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonPathTypedGettersRuntime.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppCompatMountMetadataNormalizesRaw.vj`

- [x] Latest execution note (2026-06-24, null/shape helper pass):

- Another small but important Express cleanup line has now been pushed into the shared JSON substrate:
  - `std/json` now exposes `isNullValue(...)` and `hasObjectEntries(...)` as first-class helpers, plus snake_case aliases
  - app-side compat ingress already moved to `hasObjectAnyField(...)`, and error/template/response paths now reuse these lower helpers instead of spelling null/object-shape checks inline
  - duplicate framework-side empty/null JSON-input guards were also removed where `parseObject(...)` / `parseArray(...)` already own that contract
- Why this matters:
  - Work Package 4 is not just about mounted routing working; it is about shrinking the amount of framework-private JSON semantics that can drift from the language layer
  - this keeps `express/app`, `express/errorCore`, `express/template`, and `express/responseCore` closer to pure framework behavior instead of re-implementing substrate rules
- Fresh evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonSiblingExports.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseFormatHandlersTypedContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateLocalsIntegration.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testViewContractAndRenderErrors.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppMountContract.vj`

- [x] Latest execution note (2026-06-24, empty JSON ingress helper pass):

- Another tiny but real framework-side compatibility rule is now owned by `std/json` instead of Express:
  - `std/json::isEmptyJsonInput(...)` now centralizes the active ingress rule that `""` and `"null"` both mean "treat as empty JSON input" for object/array parsing helpers
  - `parseObject(...)` and `parseArray(...)` now both route through that helper
  - the old request-param string helper was later removed entirely, so this lower-layer empty-input rule now serves true parsing/coercion call sites rather than a request-param compatibility API
  - `express/errorCore::normalizeErrorDetailsValue(...)` now reuses the same lower-layer ingress rule for string details before deciding whether to parse or keep text
- Why this matters:
  - it removes one more framework-local shadow definition of what "empty JSON ingress" means
  - Work Package 4/5 cleanup gets safer each time Express can trust one language-layer rule instead of keeping private null/empty sentinel branches
- Fresh evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonSiblingExports.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonPathTypedGettersRuntime.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequestWithParamsTypedContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testThrowErrorPipelineContract.vj`

- [x] Latest execution note (2026-06-24, null-literal string helper pass):

- Another tiny compatibility rule has now moved out of ad hoc Express checks and into the standard library:
  - `std/string` now exposes `isEmptyOrNullLiteral(...)` plus snake_case alias
  - Express request cookie parsing, cookie existence checks, router JSON-array sentinel scans, and app-server fallback handler-name checks now reuse that helper instead of spelling `len(...) == 0 || value == "null"` or `value != "null"` inline
- Why this matters:
  - not every remaining compatibility seam is JSON-shaped; some are legacy text/sentinel rules
  - Stage 9C still benefits when those rules live once in the language layer instead of fragmenting across framework modules
- Fresh evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequest.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequestWithParamsTypedContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterMountMetadata.vj`

- [x] Latest execution note (2026-06-24, serialized JSON emptiness helper pass):

- Another compatibility-only text contract has now moved below Express into `std/json`:
  - `std/json` now exposes `stringJsonObjectHasEntries(...)` and `stringJsonArrayHasEntries(...)`, plus snake_case aliases
  - `express/radixRouter` no longer uses the old `len(wildcard) > 2` heuristic to guess whether a serialized wildcard child object is present
  - compat-metadata regressions now also assert legacy array payload presence through that shared helper instead of raw string length checks
- Why this matters:
  - Stage 9C is not just deleting explicit `sub_routers` dependencies; it also has to delete framework-private heuristics about serialized JSON text shape
  - this keeps another class of text-first compatibility rule owned by the standard library rather than by router internals or test fixtures
- Fresh evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonSiblingExports.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppUseRouterClearsCompatMetadata.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountRouterStructClearsCompatMetadata.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/debug/testExactRouterPattern.vj`

- [x] Latest execution note (2026-06-24, null-literal sentinel helper pass):

- The remaining text-sentinel cleanup has now moved one step further into `std/string`:
  - `std/string` now exposes `isNullLiteral(...)` plus snake_case alias
  - active Express consumers that still need to reason about the legacy `"null"` text sentinel can now share one explicit standard-library helper instead of spelling `== "null"` / `!= "null"` inline
  - direct-handler regression coverage now uses that helper when asserting imported route metadata rather than comparing against the raw sentinel string directly
- Why this matters:
  - some old compatibility seams still return text sentinels instead of typed null/native absence
  - Stage 9C should keep shrinking even those text-level rules toward one language-owned contract before attempting wider API removal/redesign
- Fresh evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDirectHandlers.vj`

- [x] Latest execution note (2026-06-24, serialized empty container helper pass):

- Another stringified-compatibility contract is now owned by `std/json` instead of individual Express modules:
  - `std/json` now exposes `emptyObjectString()` / `emptyArrayString()` and snake_case aliases
  - `express/middlewareChainCore`, `express/template`, `express/testing`, and `express/radixRouter` now reuse those helpers instead of hardcoding `"{}"` / `"[]"` as private serialized-empty sentinels
- Why this matters:
  - Work Package 4 / 5 cleanup is partly about deleting framework-private conventions around serialized compatibility payloads
  - even when a legacy text contract still exists, the language/stdlib layer should own the canonical empty-container representation rather than leaving each framework module to spell it independently
- Fresh evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonSiblingExports.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/debug/testExactRouterPattern.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testViewContractAndRenderErrors.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequest.vj`

- [x] Latest execution note (2026-06-24, canonical serialized null helper pass):

- Another compatibility-text contract is now explicitly owned by the lower layers:
  - `std/json` now exposes `nullString()` / `null_string()` as the canonical serialized JSON null text
  - `std/string` now exposes `nullLiteral()` / `null_literal()` for the plain legacy text sentinel contract
  - router-core/string-compat helpers and cookie lookup no longer need to spell `"null"` inline when they intentionally participate in those older text contracts
- Why this matters:
  - Work Package 4 / 5 still have to live with a few legacy text-returning seams for now
  - even before those seams are redesigned away, the language/stdlib layer should own the canonical representation rather than leaving framework modules to duplicate it ad hoc
- Fresh evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonSiblingExports.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDirectHandlers.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareExtended.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/debug/testExactRouterPattern.vj`

- [x] Latest execution note (2026-06-24, canonical serialized container-value pass):

- The lower JSON compatibility surface is now more complete and product-shaped:
  - `std/json` now exposes canonical `objectString()` / `arrayString()` for the serialized empty-container values
  - together with `nullString()`, `emptyObjectString()`, and `emptyArrayString()`, the standard library now owns the canonical serialized text contract for the common JSON compatibility values instead of leaving callers to mix raw literals with ad hoc `stringifyValue(object())` style reconstruction
- Follow-up naming cleanup:
  - `std/json` now also exposes canonical `canParse(...)` for parseability checks, so new framework code can stay on the product-grade name
- Why this matters:
  - Stage 9C still has a few legacy text-returning seams, and those seams need one clear lower-layer source of truth while they exist
  - this keeps future cleanup and API redesign work from proliferating slightly different serialized JSON conventions across Express modules
- Fresh evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonSiblingExports.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonObjectGetArrayRuntime.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateLocalsIntegration.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testViewContractAndRenderErrors.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`

- [x] Latest execution note (2026-06-24, typed JSON array getter symmetry pass):

- The next lower-layer cleanup was the array-element side of the same contract:
  - once `objectGetArray(...)` started returning `[any]`, the remaining weak point was that callers still had to use `arrayGetValue(...)` plus manual narrowing to recover strings/bools/objects/child arrays from array elements
  - the first implementation also exposed a deeper substrate mismatch: array helpers were only reading native JSON array handles, not ordinary VJ arrays that came back from `objectGetArray(...)`
- Root-cause repair:
  - `std/json` now exposes runtime-backed `arrayGetString(...)`, `arrayGetInt(...)`, `arrayGetBool(...)`, `arrayGetObject(...)`, and `arrayGetArray(...)`
  - VM/native runtime `arrayGetValue(...)` and `arrayLength(...)` now accept both native JSON array handles and ordinary VJ arrays, so typed array-element reads and length checks no longer split across two internal array worlds
- Why this matters:
  - the JSON typed-access ladder is now materially more symmetric between object fields and array elements
  - Express and stdlib call sites can keep deleting `arrayGetValue(...) + nodeType(...)` style narrowing instead of reintroducing it one level down
- Fresh evidence:
  - `zig build`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonArrayTypedGettersRuntime.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonObjectGetArrayRuntime.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonNodeTypeRegression.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`

- [x] Latest execution note (2026-06-24, method-not-allowed typed transport pass):

- Another active Express error-path string detour has now been removed from the main runtime path:
  - `stdlib/express/appServer.vj` had still been taking the typed result from `allowedMethodsList(...)`, stringifying it, then parsing it back through `createMethodNotAllowedDetailsValue(...)`
  - that was not a compatibility requirement; it was just a leftover transport downgrade inside the hot route-miss/method-mismatch path
- Root-cause repair:
  - `method_not_allowed_error(...)` in `appServer` now accepts the canonical `[string]` method list directly
  - route-miss handling now branches on `_array_len(allowed_methods_list)` instead of comparing a serialized JSON string against `"[]"`
  - `express/errorCore` and `express/middlewareCore` expose typed `createMethodNotAllowedErrorFromList(...)` helpers so lower-level callers do not need to reintroduce stringify/parse bridges
  - the unused `attachDispatchFailureDetails(...)` string wrapper was removed from `appServer`; the live runtime path already uses the native-value helper directly
- Why this matters:
  - Work Package 4 and Work Package 5 are explicitly trying to retire compatibility-only JSON transport from active runtime contracts, not just from happy-path metadata
  - method-not-allowed is part of the router mini-app contract, so this cleanup belongs in Stage 9C core closure rather than as optional polish
- Fresh evidence:
  - `zig build`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDirectHandlers.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterErrorMiddleware.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`

- [x] Latest execution note (2026-06-25, error detail value-only surface pass):

- Another compatibility-only JSON string surface has been removed from Express core:
  - `express/errorCore` no longer exports `createRequestContextDetails(...)`, `createHandlerContextDetails(...)`, `createParamContextDetails(...)`, `createMethodNotAllowedDetails(...)`, or `createMethodNotAllowedDetailsFromList(...)` string helpers
  - `express/middlewareCore` no longer re-exports those string wrappers
  - the supported internal contract is now the native `create*DetailsValue(...)` object helpers, with HTTP serialization confined to actual response rendering
- Why this matters:
  - Node Express's routing/error model is a stack of layers carrying structured request/error context through `next()`; VJ Express should keep the same architectural shape rather than turning internal context into serialized debug text
  - Work Package 4's router-as-mini-app contract depends on typed context propagation across app/router/middleware/error layers
  - Work Package 5's public API consolidation is easier when compatibility-only helpers are removed instead of documented as accidental GA surface

- [x] Latest execution note (2026-06-25, template data value-only surface pass):

- Template data composition has also moved to a value-only Express contract:
  - `express/template` no longer exports `templateMergeData(...) -> string` or `templateComposeData(...) -> string`
  - the supported composition helpers are `templateMergeDataValue(...)` and `templateComposeDataValue(...)`
  - aggregate and inline view fixtures now keep merged data as native values until the actual render boundary
- Language-layer root-cause repair:
  - IR struct-literal resolution now shares a semantic imported-type resolver with ordinary type-name resolution
  - exported aliases like `export type TemplateConfig = _TemplateConfig` can now be used in struct literals even inside wide aggregate modules
  - unresolved `TYPE_ALIAS` symbols are no longer treated as final resolved types during IR type lookup
- Why this matters:
  - template locals are request/response/app state, not serialized transport
  - this keeps render composition aligned with Node Express's `app.locals` / `res.locals` object model
  - it removes another accidental public string surface before Stage 9C freezes the GA API
  - it follows the Stage 9C rule that language/runtime source bugs exposed by Express must be fixed at the source layer rather than hidden behind framework shims

- [x] Latest execution note (2026-06-25, request body value contract pass):

- Request body handling now has a clearer product contract:
  - `Request.body` remains the raw HTTP body text
  - `Request.body_value` carries parsed native structured values for JSON, flat URL-encoded forms, text, and raw octet-stream bodies
  - `getBody(req)` is the explicit raw-body accessor
  - `getBodyValue(req)` is the typed structured-body accessor
  - `getJsonBodyValue(req)` is the typed JSON-body accessor
  - the misleading `getJsonBody(req) -> string` aggregate/request API was removed instead of kept as a compatibility alias
- Why this matters:
  - Node Express separates transport body bytes/text from parsed `req.body` populated by middleware
  - VJ Express now has the structured request-body slot needed for that middleware model instead of forcing handlers through raw JSON strings
  - VJ Express exposes raw octet-stream bodies as binary-safe strings because that is the language/runtime substrate currently proven by native string tests

- [x] Latest execution note (2026-06-25, body parser middleware pass):

- Request-body handling now participates in the middleware pipeline:
  - `express/middleware::jsonBodyParser(req, res, next)` validates `application/json` bodies before handlers run
  - `express/middleware::urlencodedBodyParser(req, res, next)` validates malformed percent escapes before handlers run
  - `express/middleware::textBodyParser(req, res, next)` leaves the already-parsed `req.body_value` from request creation intact for `text/plain` bodies
  - `express/middleware::rawBodyParser(req, res, next)` leaves the already-parsed `req.body_value` from request creation intact for `application/octet-stream` bodies
  - `express/mod` exposes the same body parser middleware as GA app-facing middleware entrypoints
  - valid structured bodies continue to reach handlers through native `req.body_value` / `getBodyValue(req)`
  - malformed JSON raises `BAD_REQUEST` through the existing error-middleware pipeline and skips the route handler
- Why this matters:
  - this matches Node Express's philosophy that body parsing is middleware, not an ad hoc helper called inside every handler
  - VJ's current request value-passing model does not support JS-style in-place mutation of `req`, so request creation owns parsing and the middleware owns validation/error semantics
  - the middleware layer must not disturb the already parsed structured body value; it should preserve the request contract, not re-derive it
  - JSON, URL-encoded, text, and raw now have real GA pipeline contracts instead of fake string helper surfaces

- [x] Latest execution note (2026-06-24, heterogeneous array literal widening pass):

- The next product-grade language issue was no longer about JSON helpers themselves; it was about how natural VJ code could express mixed runtime values:
  - array literals such as `["vj", 7, true, json.object(), ["x"]]` were still rejected during semantic checking with "Array elements have incompatible types"
  - users had to fall back to `_array_push(...)` scaffolding just to construct a plain `[any]` sequence, which is not acceptable for a sellable scripting language surface
- Root-cause repair:
  - `type_check_array_literal(...)` now widens heterogeneous array literals to `[any]` instead of emitting a hard type error
  - `type_infer` array-literal inference now follows the same rule, keeping homogeneous numeric/string cases intact while promoting genuinely mixed literals to `[any]`
- Why this matters:
  - the JSON typed-access improvements now compose with natural VJ syntax instead of only with workaround construction patterns
  - this is exactly the Stage 9C product direction: when Express or stdlib usage exposes a language ergonomics defect, fix the language contract rather than forcing framework-side ceremony
- Fresh evidence:
  - `zig build`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testHeterogeneousArrayLiteralAny.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonArrayTypedGettersRuntime.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonStructFieldsRegression.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`
- Latest execution follow-up (2026-06-30, heterogeneous array literal fail-fast proof path):
  - `tests/express/testHeterogeneousArrayLiteralAny.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the heterogeneous array literal widening regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
  - this focused quick-lane tightening did not expose a new `VJ Language C++ source-layer root cause`; it keeps the mixed-value array literal proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testHeterogeneousArrayLiteralAny.vj`

- [x] Latest execution note (2026-06-22, middleware helper namespace pass):

- After the compiler/facade repairs, the last failing `tests/express/testMiddlewareExtended.vj` assertion was no longer a type-contract defect; it reduced to a framework bug in cookie lookup.
- `stdlib/express/cookieSupport.vj::lookupCookieValue(...)` now parses `Cookie` header segments structurally instead of relying on a brittle prefix/pattern shortcut.
- This restores correct lookup for ordinary multi-cookie headers such as `sid=abc123; theme=dark` and closes the old “remaining middleware namespace helper blocker”.
- Evidence:
  - `tests/express/testMiddlewareExtended.vj`

## Work Package 6: Request And Response Lifecycle

**Priority**: P0/P1  
**Audit refs**: P0-7, P1-3, P1-4, P2-4, P2-5, P2-6, P2-9, P2-11  
**Goal**: Request/response objects are lifecycle-aware and useful for production handlers.

**Primary surfaces**:

- `stdlib/express/request.vj`
- `stdlib/express/response.vj`
- `stdlib/express/responseCore.vj`
- `stdlib/express/responseModelCore.vj`
- runtime net response state

**Tasks**:

- [x] Define minimum GA `Request` contract: method, path, params, query, body, headers, cookies, ip, protocol, original URL
- [x] Implement robust query decoding enough for GA examples
- [x] Add cookies as first-class request state
- [x] Define trust-proxy behavior for ip/ips or explicitly defer
- [x] Add `acceptsLanguages` or explicitly defer language negotiation
- [x] Define minimum GA `Response` contract: status, set/append header, type, json, text/send, redirect, end, headersSent
- [x] Fix response lifecycle so send operations update reliable sent state
- [x] Add double-send protection tests
- [x] Clearly document string-only JSON response contract as current GA behavior
- [x] Add response locals to the typed response contract

**Acceptance**:

- [x] handlers can reliably check whether response was sent
- [x] common request fields work without manual JSON/string parsing in app code
- [x] response helpers are tested through real handler execution

**Evidence**:

- [x] request/response contract table
  - [x] `parse_query_params(...)` and `parse_urlencoded_body_value(...)` now use `decode_query_component_safe(...)` to avoid hard failures on malformed percent-encoding.
  - [x] `parse_cookies(...)` shares the same safe decoder, keeping cookie ingestion consistent with query/body behavior.
  - [x] invalid `%` escapes are preserved as raw text while valid `%XX` escapes continue to decode, giving malformed-input resilience at language-runtime boundary.
- [x] lifecycle regression tests
- [x] realistic handler examples

Current closure note:

- The minimum GA request contract now includes `cookies` as first-class parsed request state.
- Query parsing now has a structured request contract: `createRequest(...)` builds native `req.query_params`, `getQueryValue(...)` exposes native values, repeated keys are preserved as arrays, empty values survive, encoded keys/separators decode correctly, and `getQuery(...)` is now a convenience read over structured state rather than a raw-string scanner.
- Content negotiation now has a shared request-helper contract: `accepts(...)`, `acceptsEncoding(...)`, `acceptsCharset(...)`, and `acceptsLanguages(...)` respect q-values, `q=0` exclusions, wildcard matches, and language primary/region fallback for the minimum GA tier.
- Trust-proxy behavior is now explicitly narrowed rather than implied:
  - `ip` is the GA field
  - multi-hop `ips` remains deferred
- General boolean app settings now have a canonical contract too:
  - `enable(app, key)` / `disable(app, key)` / `enabled(app, key)` / `disabled(app, key)` sit directly on the typed native settings bag
  - this is now the preferred GA path for Node-Express-style boolean setting toggles beyond feature-specific helpers such as `enableLogger(...)`
  - feature-specific helper paths like `enableCors(...)` stay below `express/mod` so the default facade stays smaller and closer to the Node Express entrypoint shape
- `App.settings` is now part of the typed app contract, with `setSetting(...)` accepting native values and `getSettingValue(...)` exposing the native path directly from `express/app`.
  - view-cache and gzip preference helpers now ride that same typed path too, storing boolean/number state instead of `"true"` / `"false"` or numeric-string sentinels
- `App.locals` is now part of the typed app contract, with `setAppLocal(...)` accepting native values and `getAppLocalValue(...)` staying on `express/app` for direct native reads while `getAppLocal(...)` stays on `express/app` instead of the aggregate facade.
- `Response.locals` is now part of the typed response contract, with `setLocal(...)` accepting native values and `getLocalValue(...)` exposing the native path directly from `express/response`.
- Another Work Package 4 / 5 blocker was closed in the language layer rather than in Express:
  - imported struct reconstruction in `src/semantic/semantic_analyzer.cpp` now resolves composite field types through the source module context for function/array/union shapes instead of falling back to caller-local lookup
  - imported type shadows now rehydrate from the source module's `module_path + link_name` truth, so local alias/re-export copies do not keep stale degraded field signatures
  - matching `type_checker` recovery now uses already-loaded dependency modules to recover imported alias types instead of trusting the local imported shadow blindly
  - product consequence: `express/router` re-exported `Router` values keep `direct_handlers: [func(Request, Response) -> void]` as a real typed field on the caller side, which unblocks canonical app rebuild helpers from using router direct-handler arrays without workaround copies
  - this is exactly the Stage 9C direction: when Router-as-mini-app exposes a substrate defect, fix the compiler/import contract instead of papering it over in framework code
  - regressions:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testReexportedFuncArrayStructField.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppRebuildWithMergedDirectFields.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`
- Another lower-layer blocker under Work Package 4 / 5 is now closed too:
  - explicit imported struct annotations such as `let app: App = createApp()` were still unstable because second-pass rebuild heuristics treated legitimate `any` fields as corruption and then reconstructed imported structs through a caller-local view
  - named-import type hydration also skipped some exported struct/type-alias declarations unless the import path happened to avoid `DECL_EXPORT` wrappers
  - root-cause repair now keeps owner-module imported types hydrated in semantic analysis and stops `struct_needs_rebuild(...)` from classifying intentional `any` fields as broken
  - this matters directly for Node-Express-style product trust: explicit app typing must preserve the same middleware/error-chain contract as inference, otherwise the public Express surface is not supportable
  - regressions:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testImportedStructNestedFieldExplicitAnnotation.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareErrorPropagation.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterMountMetadata.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterExample.vj`
- Latest execution note (2026-06-26, imported symbol fallback ownership hardening):
  - `type_checker_try_get_imported_symbol_type` fallback branch now rebuilds struct/function/alias from the matched dependency module (`dep`) only, removing residual fallback to `owner_module` in ambiguity recovery.
  - this prevents imported function return types such as `createRequest(...)` from being rebound through wrong owner context when `express/request`/`express/middleware` are imported together.
  - regressions:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`
- Template rendering now consumes those locals in the real render path:
  - `express/response` render helpers merge `Response.locals` with explicit render data
  - `express/mod` render helpers merge `App.locals`, then `Response.locals`, then explicit render data
  - explicit render data wins on key conflicts
- The minimum app-aware view contract now includes:
  - configurable views directory
  - configurable view extension
  - configurable view-cache enabled flag
- File/layout template rendering no longer collapses every failure into `false`; structured diagnostics are now available via `TemplateRenderResult`, including stable error codes for missing view/layout and send-state failures.
- The minimum GA response contract now explicitly includes:
  - `setStatus(...)`
  - `setHeader(...)` / `appendHeader(...)`
  - `setLocal(...)` / `getLocal(...)` / `getLocalValue(...)` / `hasLocal(...)` / `clearLocal(...)`
  - `setType(...)`
  - `attachment(...)` / `links(...)`
  - `sendText(...)` / `sendJson(...)`
  - `redirect(...)`
  - `endResponse(...)`
  - `headersSent(...)`
- `links(...)` now follows the same contract shape documented by Node Express more honestly:
  - single relation values can be strings
  - the same relation can also emit multiple URLs through `String[]`
  - VJ still keeps the surface typed/immutable rather than cloning the exact Node object model
- JSON responses are now intentionally consolidated:
  - `sendJson(...)` is the canonical typed JSON send helper
  - raw serialized-string JSON send helpers are no longer part of the Express public API
  - callers should construct or parse native JSON values before response send
- Latest execution follow-up (2026-06-26, status-send helper demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `sendStatus(...)`.
  - canonical status-body sending stays on `express/response`, which keeps the GA-facing `express/mod` surface smaller and leaves terminal response formatting in the lower module.
  - `tests/express/testModAggregateSurface.vj` now covers the status/body path with `setStatus(...)` plus `sendText(...)`, so the aggregate regression stays on the canonical lower helpers instead of the sugar helper.
- Latest execution follow-up (2026-06-26, json-send helper demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `sendJson(...)`.
  - canonical typed JSON sending stays on `express/response`, which keeps the GA-facing `express/mod` surface smaller and leaves JSON response ownership in the lower module.
  - `tests/express/testModAggregateSurface.vj` now imports `sendJson(...)` from the owning response module so the JSON-send contract remains covered.
- Latest execution follow-up (2026-06-26, explicit sendText wording pass):
  - `stdlib/express/README.md` and `docs/express/vj-express-framework.md` now describe the first-path response helper surface with `sendText(...)` instead of the generic `send(...)` alias.
  - this keeps the tiny-entrypoint narrative aligned with the explicit response-helper naming already used in the quick-start docs, without changing the underlying response ownership split.
- Latest execution follow-up (2026-06-26, response locals demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `setLocal(...)`, `getLocal(...)`, `getLocalValue(...)`, `hasLocal(...)`, or `clearLocal(...)`.
  - response-local state stays on `express/response`, which keeps the GA-facing `express/mod` surface smaller and leaves response-scoped storage ownership in the lower module.
  - `tests/express/testModAggregateSurface.vj` now imports the response-local helpers from the owning response module so the locals contract remains covered.
- Latest execution follow-up (2026-06-26, error-constructor demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `createHttpError(...)`, `createDetailedHttpError(...)`, `createBadRequestError(...)`, or `createNotFoundError(...)`.
  - error construction stays on `express/middlewareCore`, which keeps the GA-facing `express/mod` surface smaller and leaves error-typing ownership in the lower module.
  - `tests/express/testModAggregateSurface.vj` now imports `createDetailedHttpError(...)` from the owning middleware-core module so the error constructor contract remains covered.
- Latest execution follow-up (2026-06-26, middleware-error bridge demotion lane):
  - `stdlib/express/mod.vj` no longer re-exports `raiseMiddlewareError(...)`.
  - middleware-error bridging stays on `express/appServer`, which keeps the GA-facing `express/mod` surface smaller and leaves the middleware-to-error-pipeline bridge at the dispatch owner.
  - `tests/express/testModAggregateSurface.vj` already imports `raiseMiddlewareError(...)` from `express/appServer`, so the error-pipeline bridge remains covered.
- aggregate onboarding and split response imports now teach the same JSON response shape:
  - `express/response` exports canonical `sendJson(...)`
  - there are no alternate JSON-send aliases on the public Express surface
- `express/response` is now a public facade over `responseModelCore`, `responseCore`, and `template`, so the GA-facing module no longer carries a second drifting copy of response-send logic.
- `stdlib/express/template.vj` was repaired at source level as part of this closure pass:
  - broken layout helper tail now exports a valid legacy alias
  - template parsing now uses an explicit `findIndexFrom(...)` helper instead of relying on a nonexistent three-argument `string.index_of(...)`
  - JSON escaping no longer depends on a loop shape that tripped semantic analysis
- `stdlib/express/template.vj` template compilation no longer depends on `_json_array_set(...)` for append-style writes. It now builds parts/variables with push semantics and counts rendered parts via JSON length, which restores real placeholder compilation for the commercial template path.
- `tests/express/testResponseLifecycle.vj` is now green again, which closes the old direct-helper sent-state blocker.
- `tests/express/testResponse.vj`, `tests/express/testAppLocals.vj`, `tests/express/testResponseLifecycle.vj`, `tests/express/testModAggregateSurface.vj`, `tests/express/testTemplateLocalsIntegration.vj`, and `tests/express/testViewContractAndRenderErrors.vj` now lock response-local behavior, app-local behavior, JSON-value validation, template locals precedence, view configuration, and structured render diagnostics at the public API layer.

## Work Package 7: Built-In Middleware Surfaces

**Priority**: P1  
**Audit refs**: P1-1, P1-2, P1-8, P2-6, P2-7, P2-10  
**Goal**: Body parsing, static files, CORS/security/compression, cookies, sessions, and auth have honest GA/Beta boundaries.

**Primary surfaces**:

- `stdlib/express/middleware.vj`
- `stdlib/express/middlewareCore.vj`
- `stdlib/express/appSupport.vj`
- `stdlib/express/cookieSupport.vj`
- `stdlib/express/basicAuthSupport.vj`
- `stdlib/express/response.vj`

**Tasks**:

- [x] Implement `json()` body parser middleware or equivalent GA API (`jsonBodyParser`)
- [x] Implement `urlencoded()` body parser middleware or explicitly defer (`urlencodedBodyParser`, flat key/value form bodies)
- [x] Implement `text()` and `raw()` body parser boundaries (`textBodyParser`, `rawBodyParser`)
- [x] Define malformed body error behavior for JSON bodies (`BAD_REQUEST` through error middleware)
- [x] Define malformed body error behavior for URL-encoded percent escapes (`BAD_REQUEST` through error middleware)
- [x] Implement `static(root, options)` middleware or explicitly keep static helpers Beta (`staticMiddleware(root)`)
- [x] Add path traversal and root-boundary tests for static files
- [x] Promote CORS/security/CSP helpers from settings-only metadata into the app-level default response-header contract
- [x] Promote compression out of stub status into real opt-in gzip response support; transparent middleware compression remains Beta/deferred
- [x] Define cookie behavior: parsed request cookies are core GA state; response cookies use typed options, multi-header output, and injection guards
- [x] Decide whether sessions/auth are GA or Beta-only: Basic Auth middleware is GA-lite; full sessions/JWT/passport-style auth remain Beta/ecosystem scope

**Acceptance**:

- [x] each built-in middleware surface has GA/Beta/experimental status
- [x] GA middleware runs through the real middleware pipeline
- [x] app-level security/CORS headers are tested through the real dispatch/serverReply lifecycle
- [x] security-sensitive static/file/cookie behavior is tested

**Evidence**:

- [x] middleware status matrix
- [x] security/path traversal tests
- [x] docs examples

**Current middleware status matrix**:

| Surface | Status | Contract |
| --- | --- | --- |
| `jsonBodyParser` | GA | malformed JSON raises `BAD_REQUEST` through error middleware |
| `urlencodedBodyParser` | GA | flat form bodies; malformed percent escapes raise `BAD_REQUEST` |
| `textBodyParser` | GA | text bodies expose string `req.body_value` |
| `rawBodyParser` | GA | binary-safe string body value; no fake Buffer contract |
| `staticMiddleware(root)` | GA | real middleware factory, mount-relative serving, traversal/root-boundary guards, `Content-Length`/weak `ETag`, `If-None-Match` 304, fallthrough on miss |
| CORS/security/CSP defaults | GA | app-level default headers applied before handlers and tested through dispatch |
| Request cookies | GA | parsed as first-class `Request` state |
| Response cookies | GA | typed options, append semantics, injection guards |
| `basicAuthMiddleware(username, password)` | GA-lite | real explicit-`next()` middleware; invalid credentials send Basic challenge |
| Gzip response helper | GA opt-in | `sendGzipResponse(...)` uses native gzip reply path |
| Transparent compression middleware | Beta/deferred | not default interception path |
| Sessions / JWT / passport-style auth | Beta/ecosystem | no production store/rotation/signed-session strategy in Stage 9C core |

## Work Package 8: Route Semantics And HTTP Behavior

**Priority**: P1/P2  
**Audit refs**: P1-6, P2-1, P2-2, P2-3  
**Goal**: Define and test the Express-compatible routing subset.

**Primary surfaces**:

- `stdlib/express/router.vj`
- `stdlib/express/appRoutes.vj`
- `tests/express/testRouter*.vj`
- `tests/express/testRegexRoutes.vj`

**Tasks**:

- [x] Define supported path syntax: literals, params, regex-like params, wildcards, optional segments
- [x] Define the current wildcard baseline: `*` and `*name` tail capture are supported on both linear matcher/runtime dispatch and radix-router paths
- [x] Implement and document HEAD behavior: GET auto-serves HEAD unless an earlier explicit HEAD route exists for the same path
- [x] Implement and document OPTIONS behavior: explicit OPTIONS routes win, otherwise routable paths return automatic `204` + `Allow`
- [x] Add method-not-allowed behavior with typed `allowed_methods`
- [x] Implement route-level middleware arrays or explicitly defer
- [x] Add `app.route()` equivalent or explicitly defer
- [x] Add route compatibility tests with expected Express differences

- [x] Latest execution note (2026-06-24, route-builder middleware parity pass):

- `appRoute(app, path)` and `routerRoute(router, path)` now carry route-local middleware helpers alongside the grouped method helpers, so the public route-builder contract is closer to Node Express's route-callback style without reopening the compatibility-JSON path.
- The builder contract now also supports typed route-local middleware arrays, which closes the earlier route-level middleware array gap on the GA path.
- Direct multi-handler route arrays remain open, but the current builder contract is now a real typed surface instead of a thin method-only shell.

**Acceptance**:

- [x] routing docs say exactly what is supported
- [x] HEAD/OPTIONS policy is tested
- [x] param and wildcard baseline is now stable and documented for the active Stage 9C contract (`:param`, regex-like params, `*`, `*name`)

- [x] Latest execution note (2026-06-24, named wildcard contract pass):

- Another route-semantics gap is now closed with a concrete executable contract instead of vague "wildcard-ish" behavior:
  - `stdlib/express/router.vj` now treats both `*` and `*name` as wildcard segments, carries named wildcard keys through `extract_param_names_list(...)`, `pathMatch(...)`, and `extract_param_match_data(...)`, and exposes the captured tail through the active request-param contract
  - `stdlib/express/radixRouter.vj` now mirrors that same behavior with explicit `is_wildcard` node metadata plus segment-aware child insertion, so the radix path does not silently diverge from the linear matcher on nested wildcard routes such as `/public/*path`
  - this is important architecturally because Node Express's product value is not just "can match something"; it is that the routing contract is small, legible, and consistent no matter which internal execution path is active
  - we still are not claiming full Express 5 path-syntax parity; the current contract covers brace optional segments, while the rest of the compatibility table remains open
- Evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNamedWildcardRouteContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRadixRouterNativeTreeContract.vj`

- [x] Latest execution note (2026-06-25, brace optional-segment contract pass):

- The router syntax contract now includes brace-based optional segments on the canonical path:
  - `stdlib/express/router.vj` now expands brace optionals before matching, so concrete paths can resolve both optional whole segments such as `/users{/:id}` and mixed suffix forms such as `/files/:file{.:ext}`
  - param extraction now runs against the chosen concrete expansion, so `pathExtractParams(...)` keeps `req.params` aligned with the same branch that `pathMatch(...)` selected
  - the supported syntax set is now explicit and test-locked: literals, params, regex-like params, wildcards, named wildcards, and brace optional segments
- Evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testOptionalSegmentsRouteContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRegexRoutes.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNamedWildcardRouteContract.vj`

- [x] Latest execution note (2026-06-24, radix precedence contract pass):

- Another route-semantics edge is now explicit instead of accidental:
  - `stdlib/express/radixRouter.vj` search now applies route specificity in the order `static > param > wildcard`
  - that removes insertion-order accidents where a broad `:id` or `*tail` route could steal a later exact static route such as `/users/list`
  - this is part of the same Node/Express product philosophy alignment: users should be able to reason about why a route matched without reading internal storage order
  - we still are not claiming full Express 5 path-parser parity, but the active precedence rule is now stable and test-locked
- Evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRadixRouterPrecedenceContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRadixRouterNativeTreeContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNamedWildcardRouteContract.vj`

**Evidence**:

- [x] route syntax compatibility table
- [x] route behavior regression tests
- [x] route compatibility differences are regression-covered (`tests/express/testHeadOptionsContract.vj`, `tests/express/testRouteLevelMiddleware.vj`, `tests/express/testMatchRouteInfo.vj`, `tests/express/testRequestRoutePathContract.vj`)
- [x] mounted-router param visibility difference from Node Express is documented and regression-covered (`tests/express/testNestedRouterParentChildParams.vj`, `tests/express/testNestedRouterDuplicateParamShadowing.vj`)

## Work Package 9: Server Lifecycle, Diagnostics, And Operability

**Priority**: P1/P3  
**Audit refs**: P1-9, P1-10, P3-3, P3-4  
**Goal**: VJ Express can be operated and debugged by a user who did not write the framework.

**Primary surfaces**:

- `stdlib/express/appServer.vj`
- runtime net APIs
- docs/express diagnostics and deployment docs

**Tasks**:

- [x] Decide whether `listen()` remains blocking or gains start/stop server handle APIs
- [x] Add graceful shutdown/close API if runtime supports it
- [x] Add port conflict diagnostics
- [x] Remove debug router-data startup prints from production path
- [x] Define development vs production logging
- [x] Add request ID policy
- [x] Add access log format
- [x] Add health/readiness example
- [x] Add deployment note: reverse proxy, process supervision, TLS termination, graceful restart

**Acceptance**:

- [x] production server path does not emit debug noise
- [x] common startup/runtime failures are diagnosable
- [x] docs explain how to run and stop a service

**Evidence**:

- [x] `stdlib/express/appServer.vj` (access logging via `dispatchRequest` + `startLogger/endLogger`)
- [x] `stdlib/express/middlewareCore.vj` + `stdlib/express/appServer.vj` (env-aware access logs and request-id fallback policy)
- [x] diagnostics examples
- [x] deployment checklist

- [x] Latest execution note (2026-06-25, lifecycle/documentation parity pass):

- Added `examples/express/healthReadiness.vj` and linked it into `examples/express/README.md`.
- Added explicit run/stop lifecycle guidance for service operators in `examples/express/README.md` and `stdlib/express/README.md`, covering blocking `run(...)` and explicit `startServer`/`pollServer`/`stopServer` ownership.
- Added production-oriented deployment guidance (reverse proxy, TLS termination, process supervision, graceful restart) in `stdlib/express/README.md` to match the Node Express operational model where host process orchestration is external.
- Marked `common startup/runtime failures are diagnosable` as complete based on `ServerHandle.error_message` usage in startup path and app lifecycle docs.
- Added runtime hardening for `vj_net_listen` in `src/vm/net_backend_libhv.cpp`: port extraction now uses `hv_parse_url` + bracket-aware fallback parsing so IPv6/listen URLs parse reliably without ambiguous `:` heuristics.

## Work Package 10: Testing, Stress Gates, And Release Evidence

**Priority**: P0/P1  
**Audit refs**: P2-12, P2-13, Stage 9A Workstream 1  
**Goal**: Replace component-only confidence with release evidence.

**Primary surfaces**:

- `tests/express/**`
- `tests/integration/test_w15_backend_run_batch.cpp`
- `build.zig`
- examples and release evidence archive

**Tasks**:

- [x] Classify every Express test as quick, long, stress, perf, or experimental
  - Progress (2026-06-28): `docs/express/testing-command-boundary.md` now lists every `tests/express/test_*.vj` file explicitly with one primary tier; the current set is `quick` for 132 files, `stress` for `tests/express/testStress.vj` and `tests/express/testNestedRouterStressLoop.vj`, and `perf` for `benchmarks/express/routerProfileBench.vj`.
- [x] Add direct-function-handler tests to quick gate
  - quick gate now includes direct handler regressions through `tests/express/testDirectHandlers.vj`, `tests/express/testModDirectRoute.vj`, and `tests/express/testModDirectRouteInferred.vj`; the mod-side closure regression keeps a direct-function-handler surface in the auto-discovered quick batch.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModDirectRoute.vj`
- [x] Add middleware/next tests to quick and stress gates
  - quick gate already covers `tests/express/testMiddlewarePublicChainContract.vj` through `tests/express/test_*.vj` auto-discovery
  - stress batch now repeats `tests/express/testMiddlewarePublicChainContract.vj` in the Week 15 backend stress list so middleware/next chain ownership participates in repeat-run evidence
- [x] Add error pipeline tests to quick and stress gates (native pipeline regression added for `_net_response_reset` + middleware error lifecycle; quick/stress command split still pending)
- [x] Add error-middleware failure escalation to the Week 15 backend stress batch
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testErrorMiddlewareFailureEscalation.vj` so the case where one error middleware throws and the next one must continue participates in repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testErrorMiddlewareFailureEscalation.vj`
- [x] Add mounted-router tests to quick and stress gates
  - quick batch already includes mounted-router regressions through the `tests/express/test_*.vj` auto-discovery pass
  - stress batch now repeats `tests/express/testMountedRouterExample.vj` in the Week 15 backend stress batch so the mounted-router example participates in repeat-run evidence
- [x] Add router-heavy stdlib flow to quick and stress gates
  - quick batch already includes the router builder regression through the `tests/express/test_*.vj` auto-discovery pass
  - stress batch now repeats `tests/express/testRouterRouteBuilderContract.vj` in the Week 15 backend stress batch so the router-heavy stdlib flow participates in repeat-run evidence
- [x] Add realistic CRUD app validation
- [x] Add negative-path validation: 404, 405/unsupported method, malformed JSON, missing handler, double-send
- [x] Add repeated-run stress for historically fragile app/module/import flows
  - Progress (2026-06-29): `src/ir/ir_builder.cpp` now sorts imported module support work items deterministically before scheduling them, so the transitive import/module compilation path no longer depends on symbol-table iteration order; focused regression `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testThreeHopImport.vj` passed on the current commit.
  - Week 15 backend stress batch now repeats `tests/express/testModRequestAccessors.vj`, so the request-accessor split-ownership flow is part of repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/express/testResponseLifecycle.vj`, so the response lifecycle path participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/express/testNewFeatures.vj`, so the app-environment smoke path participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/express/testModDirectRoute.vj`, so the plain direct-handler mod route surface participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/express/testModDirectRouteInferred.vj`, so the inferred direct-handler import path participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/express/testAppRouteBuilderContract.vj`, so the app route-builder contract participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/express/testStaticMiddleware.vj`, so the static-file middleware flow participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/bugs/testJsonStructFieldsRegression.vj`, so the historical JSON struct-field crash repro participates in repeat-run evidence instead of only the one-pass debug run.
  - Week 15 backend stress batch now also repeats `tests/bugs/testJsonArraySetRegression.vj`, so the historical JSON array-set regression participates in repeat-run evidence instead of only the one-pass debug run.
  - Week 15 backend stress batch now also repeats `tests/bugs/testJsonSiblingExports.vj`, so the sibling-export JSON import path participates in repeat-run evidence instead of only the one-pass debug run.
  - Week 15 backend stress batch now also repeats `tests/bugs/testJsonTransitiveImportedGetters.vj`, so the transitive JSON import chain participates in repeat-run evidence instead of only the one-pass debug run.
  - Week 15 backend stress batch now also repeats `tests/bugs/testJsonNativeValuesRegression.vj`, so the native JSON value API regression participates in repeat-run evidence instead of only the one-pass debug run.
  - Week 15 backend stress batch now also repeats `tests/bugs/testExactRouterPattern.vj`, so the routerToRadix exact-pattern repro participates in repeat-run evidence instead of only the one-pass debug run.
  - Week 15 backend stress batch now also repeats `tests/bugs/testVoidReturnCrossModule.vj`, so the historical cross-module void-return crash repro participates in repeat-run evidence instead of only the one-pass debug run.
  - Week 15 backend stress batch now also repeats `tests/bugs/testCrossModuleStruct.vj`, so the historical cross-module struct-field crash repro participates in repeat-run evidence instead of only the one-pass debug run.
  - Week 15 backend stress batch now also repeats `tests/debug/testImportedStruct.vj`, so the imported-struct cross-module repro participates in repeat-run evidence instead of only the one-pass debug run.
  - Week 15 backend stress batch now also repeats `tests/express/testNestedRouterDuplicateParamShadowing.vj`, so the duplicate-param mounted-router regression participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/debug/testStructFieldAccess.vj`, so the minimal struct-field access repro participates in repeat-run evidence instead of only the one-pass debug run.
  - focused repeat evidence:
    - `for i in $(seq 1 25); do $VJ_ARTIFACT_ROOT/bin/vj run tests/debug/testStructFieldAccess.vj >/dev/null; done`
  - the earlier `tests/bugs/testSimpleCrossModule.vj` repeat-run slot was later retired on 2026-06-30 because it was only a print-only smoke, not an assertion-backed supported regression; `tests/bugs/testAppCreateOnly.vj` remains the supported focused `createApp()` / `getEnv()` proof on the active launch gate.
  - Week 15 backend stress batch now also repeats `tests/module/workstream2/testModuleThreeHopImport.vj`, so the transitive import chain participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/express/testAppImportedMiddlewareMerge.vj`, so the imported middleware merge flow participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/express/testModErrorMiddlewareSurface.vj`, so the aggregate error-middleware onboarding surface participates in repeat-run evidence without widening `express/mod`.
  - Week 15 backend stress batch now also repeats `tests/express/testDispatchBuiltinErrorContract.vj`, so the dispatch-failure snapshot contract participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/bugs/testFuncArgThroughArray.vj`, so the array-held callable path participates in repeat-run evidence instead of only the one-pass debug run.
  - Week 15 backend stress batch now also repeats `tests/bugs/testNamedFunctionAsCallbackArg.vj`, so the named callback invocation path participates in repeat-run evidence instead of only the one-pass debug run.
  - Week 15 backend stress batch now also repeats `tests/express/testHeadOptionsContract.vj`, so the explicit HEAD/OPTIONS contract participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/express/testModFunctionsSplitTypes.vj`, so the split-type wrapper regression participates in repeat-run evidence instead of only the one-pass quick scan.
  - Week 15 backend stress batch now also repeats `tests/express/testAppMountContract.vj`, so the app mount metadata contract participates in repeat-run evidence instead of only the quick scan.
- [x] Define benchmark commands and metadata for performance evidence
  - `scripts/benchmarks/express_perf.sh` now provides explicit Express perf-lab entrypoints for `benchmarks/express/routerProfileBench.vj` and `tests/express/testStress.vj`.
  - `benchmarks/express_performance_manifest.json` records the command metadata so the performance-evidence surface is defined in one place.
  - `benchmarks/express_performance_manifest.json` now also records the public claim-to-command mapping, so the supported performance statements point at exact reproducible perf-lab commands instead of loose narrative claims.
  - Regression evidence:
    - `./scripts/benchmarks/express_perf.sh --manifest`
    - `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfileBench.vj`
- [x] performance claims map to reproducible commands
  - claim mapping now lives in `benchmarks/express_performance_manifest.json` and is mirrored in the candidate evidence archive.
  - Regression evidence:
    - `./scripts/benchmarks/express_perf.sh --manifest`
    - `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfileBench.vj`
    - `./scripts/benchmarks/express_perf.sh tests/express/testStress.vj`
- [x] Add response/request context repeat-run coverage to the W15 stress batch
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testResponseRequestContextContract.vj` in the Week 15 stress batch so the response lifecycle context contract participates in repeat-run evidence.
  - this keeps request/response lifecycle evidence on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`
- [x] Add view/render diagnostics repeat-run coverage to the W15 stress batch
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testViewContractAndRenderErrors.vj` in the Week 15 stress batch so the structured view/render diagnostics contract participates in repeat-run evidence.
  - this keeps the view and render error surface on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`

- [x] Latest repeat-run coverage note (2026-06-28, inline view regression repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testModInlineViewRegression.vj` in the Week 15 stress batch so the inline template render regression participates in repeat-run evidence instead of only the one-pass quick scan.
  - this keeps the inline render surface on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`

- [x] Latest repeat-run coverage note (2026-06-28, app mount contract repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testAppMountContract.vj` in the Week 15 stress batch so the app mount metadata contract participates in repeat-run evidence instead of only the quick scan.
  - this keeps app-level mount metadata on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, request alias literal repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testModRequestAliasLiteral.vj` in the Week 15 stress batch so the imported public struct alias construction path participates in repeat-run evidence instead of only the quick scan.
  - this keeps the canonical alias/value-construction path on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, app module repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testApp.vj` in the Week 15 stress batch so the app-module smoke path participates in repeat-run evidence instead of only the one-pass quick batch.
  - this keeps the app module on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testApp.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, imported struct repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/debug/testImportedStruct.vj` in the Week 15 backend stress batch so the imported-struct cross-module repro participates in repeat-run evidence instead of only the one-pass debug run.
  - this keeps another imported-struct regression on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/debug/testImportedStruct.vj`
    - `zig build test-w15-backend-stress`

- [x] Latest repeat-run coverage note (2026-06-28, imported struct explicit-annotation repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/bugs/testImportedStructNestedFieldExplicitAnnotation.vj` in the Week 15 stress batch so explicit imported struct annotations participate in repeat-run evidence instead of only the one-pass bug repro.
  - this keeps the imported-struct hydration regression on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testImportedStructNestedFieldExplicitAnnotation.vj`
    - `zig build test-w15-backend-stress`

- [x] Latest repeat-run coverage note (2026-06-28, imported struct alias repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/bugs/testReexportedFuncArrayStructField.vj` in the Week 15 stress batch so the imported struct alias + function-array field contract participates in repeat-run evidence.
  - this keeps the imported-struct field-shape regression on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testReexportedFuncArrayStructField.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, cross-module function-struct repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/bugs/testCrossModule.vj` in the Week 15 stress batch so the cross-module function-struct repro participates in repeat-run evidence instead of only the one-pass debug run.
  - this keeps another historical cross-module regression on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testCrossModule.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, simple cross-module debug repeat-run, later retired):
  - `tests/integration/test_w15_backend_run_batch.cpp` had repeated `tests/bugs/testSimpleCrossModule.vj` in the Week 15 stress batch, but that slot was removed on 2026-06-30 once the path was identified as print-only smoke rather than an assertion-backed supported regression.
  - the supported `createApp()` / `getEnv()` proof remains `tests/bugs/testAppCreateOnly.vj`, so the launch gate no longer treats the older smoke path as repeat-run release evidence.
  - Regression evidence:
    - `zig build test-w15-backend`
- [x] Latest repeat-run coverage note (2026-06-28, cross-module struct debug repro promotion):
  - `tests/bugs/testCrossModuleStruct.vj` now covers the historical `createApp()`-returned-struct field access path directly, instead of leaving that shape only under `tests/debug/`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 stress batch so the imported struct field-access contract participates in repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testCrossModuleStruct.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, minimal struct-field access regression promotion):
  - `tests/bugs/testStructFieldAccess.vj` now covers the natural `createApp()` + `setEnv(...)` + `app.env` path directly instead of leaving that shape only under `tests/debug/`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 stress batch so the minimal struct-field access contract participates in repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testStructFieldAccess.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, response header handler local contract repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testResponseHeaderHandlerLocalContract.vj` in the Week 15 stress batch, so the response header state contract participates in repeat-run evidence instead of only the one-pass quick scan.
  - this keeps another response-lifecycle surface on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseHeaderHandlerLocalContract.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, app boolean settings repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testAppBooleanSettingsContract.vj` in the Week 15 stress batch, so the app boolean settings contract participates in repeat-run evidence instead of only the one-pass quick scan.
  - this keeps the typed app-settings surface on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppBooleanSettingsContract.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, app settings typed repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testAppSettingsTypedContract.vj` in the Week 15 stress batch, so the native app.settings contract participates in repeat-run evidence instead of only the one-pass quick scan.
  - this keeps the typed app-settings surface on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppSettingsTypedContract.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, app locals repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testAppLocals.vj` in the Week 15 stress batch, so the app locals contract participates in repeat-run evidence instead of only the one-pass quick scan.
  - this keeps the typed app-local surface on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppLocals.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, param-handler runtime compat-json repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testParamHandlerRuntimeIgnoresCompatJson.vj` in the Week 15 stress batch, so the typed param-handler dispatch contract participates in repeat-run evidence instead of only the one-pass regression.
  - this keeps the typed router-state path on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testParamHandlerRuntimeIgnoresCompatJson.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest repeat-run coverage note (2026-06-28, router middleware compat-json repeat-run):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj` in the Week 15 stress batch, so the typed middleware inspection contract participates in repeat-run evidence instead of only the one-pass regression.
  - this keeps the router data contract on the stress gate without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest execution follow-up (2026-06-28, router typed-inspection natural-contract conversion):
  - `tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj` now reads the canonical `router3.middleware` and `router3.param_handlers` state directly instead of first cloning a corrupted middleware mirror.
  - this keeps the router typed-inspection regression on the natural router contract and removes the last workaround-shaped setup from that test body.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj`
- [x] Latest execution follow-up (2026-06-28, middleware-chain metadata regression promotion):
  - `tests/bugs/testMiddlewareHandlerNameProbe.vj` now uses the actual `middlewareChainCore` entry metadata surface directly instead of leaving that shape only under `tests/debug/`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 stress batch so middleware-chain metadata participates in repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testMiddlewareHandlerNameProbe.vj`
    - `zig build test-w15-backend-stress`

- [x] Latest execution follow-up (2026-06-28, native JSON value regression promotion):
  - `tests/bugs/testJsonNativeValuesRegression.vj` now covers the native JSON value API path directly instead of leaving that shape only under `tests/debug/`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 backend stress batch so the JSON value contract participates in repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonNativeValuesRegression.vj`
    - `zig build test-w15-backend-stress`

- [x] Latest execution follow-up (2026-06-28, sibling-export JSON regression promotion):
  - `tests/bugs/testJsonSiblingExports.vj` now covers the sibling-export JSON import path directly instead of leaving that shape only under `tests/debug/`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 backend stress batch so the sibling-export JSON import path participates in repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonSiblingExports.vj`
    - `zig build test-w15-backend-stress`

- [x] Latest execution follow-up (2026-06-28, exact router pattern regression promotion):
  - `tests/bugs/testExactRouterPattern.vj` now covers the router-to-radix exact static route path directly instead of leaving that shape only under `tests/debug/`.
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 backend stress batch so the exact-pattern router contract participates in repeat-run evidence.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testExactRouterPattern.vj`
    - `zig build test-w15-backend-stress`
- [x] Latest execution follow-up (2026-06-28, candidate evidence archive):
  - `docs/completed/stage9c-express-candidate-evidence.md` now archives the current Stage 9C candidate evidence bundle so the release review has one stable location for quick/long/stress commands, repeat-run summaries, and the current router perf-lab report.
  - `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfileBench.vj`
  - evidence source: `benchmarks/express_performance_manifest.json`
- [x] Archive candidate evidence before marking Stage 9C complete

- [x] Latest execution follow-up (2026-06-28, cookie response import alignment):
  - `tests/express/testCookieResponseContract.vj` now imports `sendText(...)`, `setCookie(...)`, `setCookieWithOptions(...)`, `clearCookie(...)`, and `CookieOptions` from `express/response` instead of stale `express/mod` re-exports.
  - the cookie response contract is green again as a standalone regression, which keeps the quick-gate P0 response surface aligned with the owning response module while the unrelated non-Express quick-batch failure is investigated separately.
  - Regression evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testCookieResponseContract.vj`
- [x] Latest execution follow-up (2026-06-28, quick gate P0 closure):
  - the Week 15 backend quick batch now passes `128/128`, so the current quick-gate P0 surface is fully covered again after the cookie contract import alignment.
  - this keeps the release gate honest without widening `express/mod` or adding compatibility behavior.
  - Regression evidence:
    - `zig build test-w15-backend`

- [x] Latest execution follow-up (2026-06-28, no retry masking closure):
  - `zig build test-w15-backend` now passes `128/128` with the Week 15 backend batch runner executing each file once per mode, so the release-critical Express gate no longer relies on retry masking.
  - this closes the last open launch-gate item in Work Package 10 without adding any workaround path or compatibility branch.
  - Regression evidence:
    - `zig build test-w15-backend`

**Acceptance**:

- [x] quick gate covers all P0 behavior
- [x] stress gate repeats direct handler, middleware, error, router, and response lifecycle paths
- [x] performance claims map to reproducible commands
- [x] no release-critical Express gate relies on retry masking

**Evidence**:

- [x] test classification table
- [x] quick/long/stress command list
- [x] repeated-run summaries
- [x] benchmark report

## Work Package 11: Documentation And Examples Cleanup

**Priority**: P0/P1/P2  
**Audit refs**: P0-6, P2-14, P2-15, P3-1, P3-5  
**Goal**: Public docs teach only the true product surface.

**Primary surfaces**:

- `stdlib/express/README.md`
- `examples/express/README.md`
- `examples/express/*.vj`
- `docs/express/*.md`
- release notes

**Tasks**:

- [x] Rewrite Quick Start after direct handler API lands
- [x] Update `todo_api.vj` to the GA API
- [x] Remove legacy/prototype Express examples that depended on deleted toy router variants
- [x] Remove outdated feature-parity percentages or mark historical docs archived
- [x] Add GA/Beta/experimental API matrix
- [x] Add migration notes for old string-handler examples
- [x] Add troubleshooting guide
- [x] Add project scaffold or minimal app template if chosen for GA
- [x] Add version/deprecation policy for Express APIs

**Acceptance**:

- [x] first-time user docs do not show string handler registration
- [x] examples match the supported API
- [x] historical docs cannot be mistaken for current readiness

**Evidence**:

- [x] docs scan result
- [x] example validation results
- [x] GA/Beta/experimental API matrix
- [x] migration notes for old string-handler examples
- [x] troubleshooting guide
- [x] project scaffold or minimal app template

- [x] Latest execution follow-up (2026-06-28, string-handler migration notes):
  - `stdlib/express/README.md` now explains the direct-function replacement for legacy string-handler examples, and `examples/express/README.md` now shows the same migration shape in the examples entrypoint doc.
  - verification:
    - `rg -n "Migration note for old string-handler examples|Migration Notes For Older Examples" stdlib/express/README.md examples/express/README.md`

- [x] Latest execution follow-up (2026-06-28, troubleshooting guide):
  - added `docs/express/troubleshooting.md` as a standalone support guide for the common Express failure modes called out in Stage 9C.
  - the guide covers startup, handler lookup, routing, malformed request state, runtime exceptions, and import or symbol mismatches, with links to the owning diagnostics and regression files.
  - verification:
    - `rg -n "VJ Express Troubleshooting|Port Is Already In Use|Handler Not Found|Runtime Exception In Middleware Or Handler" docs/express/troubleshooting.md`

- [x] Latest execution follow-up (2026-06-28, minimal app template):
  - added `examples/express/minimalAppTemplate.vj` as a GA-surface starter that keeps the onboarding flow to one app, one route, and one handler.
  - `scripts/checks/product/express/check_express_ga_examples_compile.sh` now compiles the minimal template alongside the other GA onboarding examples.
  - verification:
    - `bash scripts/checks/product/express/check_express_ga_examples_compile.sh`

- [x] Latest execution follow-up (2026-06-28, version/deprecation policy):
  - `docs/express/vj-express-framework.md` now defines the Express API versioning and deprecation policy against the project versioning scheme.
  - GA APIs inherit the stable minor/patch promise, Beta APIs may evolve before promotion, experimental/perf-lab/internal surfaces remain explicitly unlabeled as stable, and deprecated APIs must be announced before removal in the next major.
  - verification:
    - `rg -n "Versioning And Deprecation Policy|Deprecated Express APIs|GA APIs are expected to remain backward compatible" docs/express/vj-express-framework.md`

## Work Package 12: Commercial Boundary And Release Decision

**Priority**: P0/P1  
**Audit refs**: P2/P3 plus Stage 9C C8  
**Goal**: Define what can be sold in the first Express release.

**Tasks**:

- [x] Define first GA Express tier
- [x] Define Beta-only features
- [x] Define experimental/perf-lab features
- [x] Define explicitly unsupported workloads
- [x] Define support severity mapping
- [x] Define compatibility promises
- [x] Add Express-specific candidate release checklist
- [x] Add release notes language that does not claim broad Node Express parity

**Latest execution follow-up (2026-06-28, candidate release checklist)**:

- `docs/completed/stage9c-express-candidate-evidence.md` now carries the Express-specific candidate release checklist for quick, long, stress, sanitizer, release, and GA onboarding checks.
- this gives the Stage 9C candidate flow a stable, docs-runnable checklist instead of leaving the release evidence bundle implicit.
- verification:
  - `rg -n "Express Candidate Release Checklist|zig build test-w15-backend-stress|testTodoApiExample" docs/completed/stage9c-express-candidate-evidence.md`

**Latest execution follow-up (2026-06-28, unsupported workload definition)**:

- `docs/stages/stage9c-express-commercial-readiness.md` now names the workloads that are explicitly outside the first GA Express support promise: high-scale public gateway / edge proxy, advanced streaming / long-lived transport workflows, multi-process clustering / worker orchestration, plugin ecosystem parity, undocumented Node Express compatibility claims, and unproven scaling/resilience/failover guarantees.
- the commercial boundary now tells support and sales to classify those workloads as out of scope for the first GA tier unless a later evidence-backed promotion happens.
- verification:
  - `rg -n "Unsupported Workloads|high-scale public gateway|advanced streaming|plugin ecosystem parity|Undocumented Node Express compatibility claims" docs/stages/stage9c-express-commercial-readiness.md`

**Latest execution follow-up (2026-06-28, support severity mapping)**:

- `docs/stages/stage9c-express-commercial-readiness.md` now defines the default support severities for crash, wrong response, flake, performance regression, and docs bugs, including release-blocking rules and default owners.
- this closes the commercial triage gap so support can classify Express issues without inventing a compatibility promise or guessing who owns the fix.
- verification:
  - `rg -n "Support Severity Mapping|Sev-0 / release-blocking|Sev-1 / customer-blocking|Sev-2 by default|Sev-3 by default" docs/stages/stage9c-express-commercial-readiness.md docs/stages/stage9c-express-execution-todo.md`

**Latest execution follow-up (2026-06-28, compatibility promises definition)**:

- `docs/stages/stage9-product-release-todo.md` now defines release compatibility promises separately for language syntax, stdlib, CLI behavior, C API, lockfile, and package metadata, with explicit notes about prerelease drift and unsupported surfaces.
- `docs/stages/stage9-ga-launch-gate.md` now carries the same split with the C API surface included, so the GA gate and the broader release-governance doc stay aligned on what compatibility does and does not promise.
- this closes the compatibility-promise gap so release docs can describe stability by surface instead of using one broad compatibility claim.
- verification:
  - `rg -n "Compatibility Promises|Define compatibility promises separately for|C API|release compatibility promises" docs/stages/stage9-product-release-todo.md docs/stages/stage9-ga-launch-gate.md docs/stages/stage9c-express-execution-todo.md`

**Latest execution follow-up (2026-06-28, release-notes parity guard)**:

- `docs/stages/stage9-product-release-todo.md` now says release notes must mirror the per-surface compatibility language and must not claim broad Node Express parity unless a specific surface is explicitly supported and evidenced.
- `docs/stages/stage9c-express-commercial-readiness.md` now marks the release-notes GA/Beta/experimental boundary item complete.
- verification:
  - `rg -n "release notes must mirror this per-surface language|broad Node Express parity" docs/stages/stage9-product-release-todo.md docs/stages/stage9c-express-commercial-readiness.md`

**Latest execution follow-up (2026-06-28, experimental/perf-lab definition)**:

- `docs/stages/stage9c-express-commercial-readiness.md` now gives `express/testing`, `radixRouter`, `scripts/benchmarks/express_perf.sh`, `benchmarks/express/routerProfileBench.vj`, and `tests/express/testStress.vj` explicit experimental/perf-lab roles instead of leaving the label split implicit.
- the commercial boundary now states that perf-lab claims must point at reproducible perf-lab commands rather than the GA runtime path.
- verification:
  - `rg -n "Experimental / Perf-Lab Features|Define experimental/perf-lab features" docs/stages/stage9c-express-commercial-readiness.md docs/stages/stage9c-express-execution-todo.md`

**Latest execution follow-up (2026-06-28, first GA tier definition)**:

- added a first-GA-tier boundary table to `docs/stages/stage9c-express-commercial-readiness.md`
- the GA tier is now explicitly limited to the canonical app/router/request/response onboarding path plus the supporting modules needed by the public onboarding examples
- verification:
  - `rg -n "First GA Express Tier|Define first GA Express tier" docs/stages/stage9c-express-commercial-readiness.md docs/stages/stage9c-express-execution-todo.md`

**Latest execution follow-up (2026-06-28, struct-held function-array regression promotion)**:

- `tests/bugs/testFuncArgThroughArray.vj` now covers the natural "store a function value in a struct-held array and call it back through the array element" path directly instead of keeping that shape only in `tests/debug/`.
- `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 stress batch so the struct-held function-array contract participates in repeat-run evidence.
- verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testFuncArgThroughArray.vj`
  - `zig build test-w15-backend-stress`

**Latest execution follow-up (2026-06-28, named function callback regression promotion)**:

- `tests/bugs/testNamedFunctionAsCallbackArg.vj` now covers the natural "pass a named function directly as a callback argument" path instead of leaving that shape only in `tests/debug/`.
- `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 stress batch so the named callback contract participates in repeat-run evidence.
- verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testNamedFunctionAsCallbackArg.vj`
  - `zig build test-w15-backend-stress`

**Latest execution follow-up (2026-06-28, middleware-chain callback regression promotion)**:

- `tests/bugs/testFuncArgViaMiddlewareChain.vj` now covers the natural "store a function value in a middleware chain and call it back through the handler slot" path directly instead of leaving that shape only in `tests/debug/`.
- Current turn note (2026-06-30): `tests/bugs/testFuncArgViaMiddlewareChain.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so this middleware-chain callback `VJ Language C++ source-layer root cause` proof path fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
- `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 stress batch so the middleware-chain callback contract participates in repeat-run evidence.
- verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testFuncArgViaMiddlewareChain.vj`
  - `zig build test-w15-backend-stress`

**Latest execution follow-up (2026-06-28, three-arg function callback regression promotion)**:

- `tests/bugs/testThreeArgFunctionCallback.vj` now covers the natural "pass a named function into a three-argument middleware-style call" path directly instead of leaving that shape only in `tests/debug/`.
- `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 stress batch so the three-arg callback contract participates in repeat-run evidence.
- verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testThreeArgFunctionCallback.vj`
  - `zig build test-w15-backend-stress`

**Latest execution follow-up (2026-06-28, complex import regression promotion)**:

- `tests/bugs/testWithComplexImports.vj` now covers the natural "import router plus radixRouter in one file and exercise both surfaces" path directly instead of leaving that shape only under `tests/debug/`.
- `tests/integration/test_w15_backend_run_batch.cpp` now repeats the promoted regression in the Week 15 stress batch so the complex-import contract participates in repeat-run evidence.
- verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testWithComplexImports.vj`
  - `zig build test-w15-backend-stress`

**Latest execution follow-up (2026-06-30, complex import fail-fast proof path)**:

- `tests/bugs/testWithComplexImports.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the complex import `VJ Language C++ source-layer root cause` quick-gate regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`.
- this keeps the router-plus-radix imported module proof path honest on the default focused-regression lane without needing stress or repeat-run evidence in the current turn.
- verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testWithComplexImports.vj`

**Acceptance**:

- [x] no P0 item remains open
- [x] P1 items are either closed or excluded from GA tier
- [x] support/sales wording matches evidence

**Evidence**:

- [x] GA/Beta/experimental table
- [x] candidate release checklist
- [x] approved release wording

## Recommended Execution Order

1. Work Package 1: Direct Function Handler Contract
2. Work Package 2: Middleware Pipeline And `next()`
3. Work Package 3: Error Pipeline
4. Work Package 4: Router As Mini-App
5. Work Package 6: Request And Response Lifecycle
6. Work Package 8: Route Semantics And HTTP Behavior
7. Work Package 7: Built-In Middleware Surfaces
8. Work Package 9: Server Lifecycle, Diagnostics, And Operability
9. Work Package 10: Testing, Stress Gates, And Release Evidence
10. Work Package 11: Documentation And Examples Cleanup
11. Work Package 5: Public API Surface Consolidation
12. Work Package 12: Commercial Boundary And Release Decision

## Tracking Notes

- Work Package 1 is the first implementation blocker. Do not spend time polishing docs around string-handler APIs.
- Work Package 2 and 3 should be designed together because `next(error)` and thrown handler errors need one control model.
- Work Package 4 should avoid JSON route-table workarounds; if typed router storage is blocked, fix the language/runtime issue.
- Work Package 10 must grow with every implementation package so tests do not trail the product work.

## Latest Lower-Layer Closure

- [x] Latest execution note (2026-06-22, native `std/fs` and aggregate-return closure landed):

- The next Work Package 4 / 5 blocker was below Express itself:
  - importing `std.fs` on the native/LLVM lane still exposed a split `_fs_*` contract across semantic registration, LLVM declaration, VM registration, and host-native runtime implementation
  - structured function signatures using aggregate returns such as `[string]` were still degrading to `void` when only `return_type_expr` / `type_expr` metadata was available

- [x] Latest execution note (2026-06-24, parameter rebind root-cause pass in progress):

- The next Express-visible blocker is confirmed below the framework:
  - ordinary function parameters were being read through a raw IR parameter fast path while assignment wrote back through the entry-block alloca/symbol binding path
  - that split made `b = 7; print(b)`-style parameter rebinding observe stale argument values, and the same defect surfaced in Express handlers such as `res = setHeader(res, ...)`
  - Node/Express philosophy assumes the host language already provides coherent local-variable semantics; Stage 9C should do the same and fix the compiler/IR contract rather than carrying framework-local workarounds
- The active repair direction is the right one:
  - normalize both named-function and lambda parameters onto one canonical local-storage path
  - make identifier reads prefer the symbol/local binding that assignment writes back into
  - keep closure captures on their dedicated load/store path without reintroducing parameter special cases
- This lower-layer closure already paid off in real Express behavior:
  - the pure language regression tests for ordinary function parameter rebinding and lambda parameter rebinding now pass
  - `tests/misc/testParameterRebindContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the ordinary function / plain-struct / `Response` parameter-rebind proof path fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` print output while still exiting `0`
  - Express handler-local `Response` reassignment now stays visible before send
  - the live HTTP transport fixture now emits custom response headers on wire again (`X-Transport-Test` visible on `HEAD` and `GET`), proving the earlier missing-header symptom was largely a language/IR storage-path defect rather than only an HTTP backend defect
  - LLVM lowering still treated `IR_TYPE_ARRAY` as a fixed LLVM aggregate instead of the runtime-managed dynamic array handle used by VJ execution
- Root-cause repairs now landed in the language/runtime layer:
  - `src/semantic/fs_builtin_contracts.hpp` now single-sources the active `_fs_*` contract
  - host-native runtime now implements `vj_fs_read_dir`, `vj_fs_script_dir`, and `vj_fs_script_file`
  - monomorphization and IR building now prefer structured `return_type_expr` / `type_expr` for function signatures, preserving aggregate returns instead of silently collapsing them to `void`
  - LLVM lowering now maps `IR_TYPE_ARRAY` to the runtime dynamic-array handle ABI
  - host-native `std/fs` directory reads now return real native array handles, not boxed JSON/any array payloads
- Evidence:
  - `zig build test-native-pipeline`
  - `zig build test-semantic-analyzer`
  - `zig build test-vm`

- [x] Latest execution note (2026-06-22, compiler toolchain build-graph closure):

- Another real Stage 9C blocker was in the language/tooling delivery path, not in Express source:
  - `zig build vjc` was compiling `src/module/module.cpp` twice, which produced duplicate-symbol failure in the standalone compiler target
  - even after that was fixed, the `vjc` and `vjbuild` build steps still ran the freshly built binaries with no args, which made `zig build vjc` fail on CLI usage instead of build health
- Root-cause repairs now landed in `build.zig`:
  - the duplicate `vjc_exe.addCSourceFile("src/module/module.cpp")` entry was removed
  - `vjc` and `vjbuild` steps now follow product-grade tool semantics: build/install by default, run only when explicit `-- args ...` are supplied
- Why this belongs in Stage 9C:
  - Work Package 4 and Work Package 5 are no longer just framework-code cleanup; they depend on the compiler, auxiliary tools, and native lane being shippable as a coherent product surface
  - a sellable Express tier cannot sit on a compiler target that fails its own canonical build step for non-Express reasons
- Evidence:
  - `zig build vjc`
  - `zig build vjbuild`
  - `zig build vjfmt`
  - `zig build test-native-pipeline`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterParentChildParams.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterMountMetadata.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterExample.vj`

- [x] Latest execution note (2026-06-22, typed route-record runtime pass):

- Another Work Package 4 cleanup line has now been pushed through the actual router runtime path:
  - the router already stored canonical route state in `RouteRecordInfo[]`
  - but `matchRouteInfo(...)` and allowed-method scanning were still rebuilding each route through a compatibility JSON layer before the cleanup
- Root-cause cleanup now landed in the structured contract:
  - `stdlib/express/routerCore.vj` now exports typed `RouteRecordInfo` plus `routeRecordAt(...)`
  - `stdlib/express/router.vj` runtime route decode now reads that typed record directly
  - compatibility JSON route views for routes have now been removed
- Why this matters for Stage 9C:
  - Work Package 4 is not complete if the runtime path still round-trips canonical router state through compatibility JSON
  - this reduces one more unnecessary dependency on the JSON substrate from the route-matching hot path and keeps typed router storage as the real source of truth
- Evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMatchRouteInfo.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterMountMetadata.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterParentChildParams.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterExample.vj`

- [x] Latest execution note (2026-06-22, typed array builtin contract repair):

- Another lower-layer Stage 9C blocker was confirmed and then repaired in the language pipeline:
  - structured helpers such as `mountedRouters(app)` already returned typed arrays like `[MountedRouterInfo]`
  - but builtin helper calls through `_array_get_at(...)` and related array helpers still degraded typed array contracts to `any` in semantic checking and IR semantic-type recovery
  - result: array-element field access and array-transform flows on typed struct arrays were not commercially safe, which kept pressure on Express to prefer parallel arrays and accessor wrappers
- Root-cause repair now landed below Express:
  - `src/semantic/type_checker.cpp` now specializes active array builtins instead of treating them as undifferentiated `any`:
    - `_array_get(...)`, `_array_get_at(...)`, `_array_pop(...)` return `T` for `[T]`
    - `_array_push(...)`, `_array_set(...)`, `_array_reverse(...)`, `_array_sort(...)` return `[T]` for `[T]`
  - `src/ir/ir_builder.cpp` now mirrors that specialization in `ir_builder_get_semantic_expr_type(EXPR_CALL)`, so field-index lowering keeps the right struct metadata instead of silently falling back to field zero
- Consequence for Stage 9C:
  - typed struct-array reads and helper-driven mutations are now materially safer on the actual language contract
  - Express no longer needs to avoid struct-array runtime storage in its router/middleware core, and one more real lower-layer reason for compatibility-heavy accessors has now been removed
- Evidence:
  - `zig build`
  - `zig build test-semantic-analyzer`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterStructArrayAccess.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModMountedRouterInfoAlias.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterMountMetadata.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterExample.vj`

- [x] Latest execution note (2026-06-24, array-get lowering coherence pass):

- The next real Stage 9C regression was narrower but more important than it first looked:
  - direct member access on `_array_get_at(arr, i)` had recovered for typed struct arrays only inconsistently
  - local rebinding such as `let first = _array_get_at(arr, 0); first.code` could still silently fall back to field zero even when `arr[0].code` was correct
- Root cause was again below Express:
  - the language still treated `_array_get(...)` / `_array_get_at(...)` as ordinary builtin function calls in IR lowering and in some local-binding inference paths
  - that let array-element semantics diverge from direct index semantics, which is unacceptable for a product language even before framework concerns
- Root-cause repair now landed in `src/ir/ir_builder.cpp`:
  - `_array_get(...)` and `_array_get_at(...)` now lower through `IR_ARRAY_GET`, the same semantic lane used by direct `arr[index]`
  - `EXPR_CALL` IR type recovery now mirrors that rule, so local bindings created from `_array_get_at(...)` inherit the real element type instead of a placeholder call-return shell
  - local identifier recovery also prefers initializer-derived precision when symbol storage only carries a placeholder
- Why this matters for Work Package 4 / 5:
  - Router-as-mini-app and public-surface cleanup both depend on typed struct-array state behaving identically whether callers use canonical index syntax or standard-library helper forms
  - if VJ cannot keep those two surfaces coherent, Express will keep being pressured back toward wrapper-heavy accessor APIs and compatibility metadata
- Evidence:
  - `zig build`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testAnyStructStringFieldRoundtrip.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAnyStructFieldAccessContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterMountMetadata.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterExample.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppMountContract.vj`

- [x] Latest execution note (2026-06-22, array-alias index resolution pass):

- The same lower-layer cleanup was extended one step further so it is not fragile around aliases:
  - `type_check_index(...)` had still been calling `type_array_element(arr_type)` on the pre-resolved type shell
  - `ir_builder_get_semantic_expr_type(EXPR_INDEX)` also still looked only for a raw `TYPE_ARRAY`
  - that meant array type aliases could still become a hidden re-entry point for losing typed element access even after the `_array_*` builtin return repair
- Root-cause repair now landed:
  - semantic index typing now extracts the element type from the resolved array type
  - IR semantic type recovery for index expressions now resolves aliases before asking for the element type
- Why this matters for Stage 9C:
  - Work Package 5 depends on the aggregate/public type surface being safe through aliases, not only through direct concrete types
  - this keeps `[MountedRouterInfo]` style data viable even when it crosses canonical facade aliases on `express/mod`
- Evidence:
  - `zig build`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterStructArrayAliasAccess.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModMountedRouterInfoAlias.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterStructArrayAccess.vj`

- [x] Latest execution note (2026-06-25, imported route-record local binding pass):

- Another lower-layer seam was still visible once route records started flowing through imported helper results:
  - `routeRecordAt(...)` and `matchRouteInfo(...)` were already returning the right structured data when read directly, but binding the result to a local variable could still drop the precise struct shape needed for later member access
  - that is not acceptable for a product language: local bindings must preserve imported aggregate shapes just as faithfully as direct call expressions do
- Root-cause repair now landed in `src/ir/ir_builder.cpp`:
  - variable declarations now keep the most precise struct initializer shape whenever the initializer exposes real field metadata, even if the symbol type itself is only a coarser shell
  - that keeps imported route-record helpers stable across the direct-call and local-binding forms that Express uses heavily during route introspection
- Evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterRecordLocalBindingContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterParentChildParams.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterMountMetadata.vj`

- [x] Latest aggregate-facade adjustment (2026-06-26, request-body getter demotion):

- `stdlib/express/mod.vj` no longer re-exports `getBodyValue(...)` or `getJsonBodyValue(...)`.
- request-body value ownership stays on `express/request`, which keeps the GA-facing `express/mod` entrypoint closer to the tiny onboarding facade shape instead of mirroring request-lifecycle helpers.
- `tests/express/testModAggregateSurface.vj` now stops importing the redundant getters from `express/mod`; dedicated request-body regressions continue to cover the owning request contract directly.
- Public docs/examples now mirror the split too: response helpers are imported from `express/response`, while `express/mod` stays on the thin app/router/request entrypoint path.

- [x] Latest aggregate-facade adjustment (2026-06-26, request-language helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `acceptsLanguages(...)`.
- language negotiation stays on `express/request`, which keeps the aggregate onboarding surface smaller and leaves request-specific content negotiation with the owning module.
- `tests/express/testModRequestAccessors.vj` now owns the `acceptsLanguages(...)` coverage, while `tests/express/testModAggregateSurface.vj` keeps the broad facade regression focused on app/router and response helpers.

- [x] Latest response-facade trim (2026-06-27, compression-helper demotion):

- `stdlib/express/response.vj` no longer exports `enableCompression(...)`.
- compression toggling now stays lower-level, which keeps the public response facade a little closer to the tiny-entrypoint shape instead of promoting a non-essential transport knob into the main response import path.
- `docs/stages/stage9c-express-commercial-readiness.md` now describes `enableCompression(...)` as out of the public facade.

- [x] Latest import-surface alignment (2026-06-27, static-middleware owner correction):

- `tests/express/testStaticMiddleware.vj` now imports `staticMiddleware(...)` from `express/middleware` and `sendText(...)` from `express/response` instead of trying to pull both helpers through `express/mod`.
- this keeps the static-file regression aligned with the owning middleware/response modules and matches the current tiny-entrypoint policy in the product docs.
- the aggregate facade stays thin; static serving remains an explicit lower-level middleware import rather than a first-path onboarding helper.

- [x] Latest aggregate-facade adjustment (2026-06-26, app-local cleanup demotion):

- `stdlib/express/mod.vj` no longer re-exports `clearAppLocal(...)`.
- app-local cleanup stays on `express/app`, which keeps the first-path facade a little thinner and leaves state-bag mutation with the owning module.
- this is a small but honest tiny-entrypoint trim: `express/mod` still teaches app/router composition, while cleanup helpers remain explicit lower-level imports.

- [x] Latest aggregate-facade adjustment (2026-06-26, app-local ownership trim):

- `stdlib/express/mod.vj` no longer re-exports `setAppLocal(...)` or `hasAppLocal(...)`.
- app-local read/write ownership stays on `express/app`, which keeps the GA-facing aggregate surface smaller and avoids promoting app state-bag helpers into the first-path facade.
- `tests/express/testModAggregateSurface.vj` now imports the app-local helpers from `express/app` so the regression still covers the same contract through the owning module.

- [x] Latest repeat-run coverage note (2026-06-26, router-heavy aggregate flow):

- `tests/express/testModAggregateSurface.vj` now repeats the nested `appUseRouter(...)` flow 100 times in-process and keeps the mounted router + middleware contract stable across all iterations.
- this closes the remaining router-heavy repeat-run gap in the GA launch gate without widening `express/mod` or adding compatibility behavior.
- evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`

- [x] Latest repeat-run coverage note (2026-06-27, error pipeline repeat-run):

- `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testThrowErrorPipelineContract.vj` in the Week 15 stress batch so the explicit throw-based error pipeline participates in repeat-run evidence.
- this keeps the error-path gate honest without widening `express/mod` or shifting ownership into a compatibility shim.
- evidence:
  - `zig build test-w15-backend-stress`

- [x] Latest import-surface alignment (2026-06-26, hello example split-entrypoint pass):

- `examples/express/hello.vj` now imports `enableCors(...)` and `enableLogger(...)` from `express/appRoutes`, `run(...)` from `express/appServer`, and response writers from `express/response`.
- this keeps the public example aligned with the thin `express/mod` onboarding surface instead of treating the aggregate module as the owner of response and blocking-loop helpers.
- evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj dump --bc examples/express/hello.vj`

- [x] Latest import-alignment adjustment (2026-06-26, basic-auth response helper alignment):

- `tests/express/testBasicAuthMiddleware.vj` now imports `sendText(...)` from `express/response` instead of `express/mod`.
- this keeps the tiny entrypoint honest: response write helpers stay on the owning response module, while `express/mod` remains the app/router/request aggregate surface.
- regression coverage is unchanged; only the import source moved to match current ownership.

- [x] Latest middleware-request preservation adjustment (2026-06-26, basic-auth header propagation fix):

- `stdlib/express/appServer.vj` now builds middleware request objects from the original dispatch request instead of zeroing `headers` and other request state.
- this keeps middleware-visible request data faithful to the incoming request, so header-driven middleware like Basic Auth can make the same decision the route pipeline sees.
- regression evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testBasicAuthMiddleware.vj`

- [x] Latest aggregate-facade cleanup (2026-06-26, error-middleware alias removal):

- `stdlib/express/appRoutes.vj` no longer exports `setErrorHandler(...)`.
- error middleware now stays on `useErrorMiddleware(...)`, which keeps the owning module contract explicit and removes the last old-shape setter alias from the Express surface.
- tests and docs now point at the canonical helper instead of the compatibility-shaped name.

- [x] Latest import-surface alignment (2026-06-26, mounted-router example cleanup):

- `examples/express/mountedRouterApp.vj` now keeps app-level error middleware on `useErrorMiddleware(...)` from `express/mod`, while request lookup, router-local middleware/error middleware helpers, and param-handler registration come from `express/request` and `express/router`; `run(...)` and `sendJson(...)` stay on `express/appServer` and `express/response`.
- this keeps the mounted-router example aligned with the current tiny-entrypoint shape and avoids teaching stale setter-style or wrong-owner imports in the public example path.
- evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj dump --bc examples/express/mountedRouterApp.vj`

- [x] Latest import-surface alignment (2026-06-27, mounted-router param-handler alias update):

- `examples/express/mountedRouterApp.vj` now uses `setParamHandlerFn(...)` from `express/router` instead of the older setter alias, so the public mounted-router example stays on the canonical typed param-handler entrypoint.
- this keeps the example aligned with the current owning-module surface without widening `express/mod` or preserving a compatibility-shaped alias in public example code.
- evidence:
  - `zig build vjc -- --check examples/express/mountedRouterApp.vj`

- [x] Latest aggregate-facade trim (2026-06-26, array middleware-helper demotion):

- `stdlib/express/mod.vj` no longer re-exports the array-form `*WithNextMiddlewares(...)` route helpers.
- the plural middleware-array variants stay on `express/appRoutes` and `express/router`, which keeps the GA aggregate facade closer to the tiny-entrypoint model while preserving the lower-level owning-module APIs.
- regression coverage moved to the owning modules:
  - `tests/express/testAppRouteBuilderContract.vj`
  - `tests/express/testRouterRouteBuilderContract.vj`
