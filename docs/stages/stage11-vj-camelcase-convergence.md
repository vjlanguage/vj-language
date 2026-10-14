# Stage 11: VJ CamelCase Whole-Surface Convergence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Goal

Finish the naming convergence that Stage 9 intentionally left at launch scope.

Stage 11 closes the whole VJ-facing source surface:

- `stdlib/**/*.vj`
- `stdlib/express/**/*.vj`
- `vjblog/**/*.vj`
- `examples/**/*.vj`
- canonical `tests/**/*.vj`
- VJ docs/tutorial snippets
- naming gates and tooling that define the VJ style contract

## Current Reality (2026-07-04)

Whole-surface scan:

- total `.vj` files across `stdlib/`, `examples/`, `tests/`: `578`
- `.vj` files with underscore in filename: `508`
- total VJ function declarations: `13,132`
- function declarations with underscore: `11,395`
- total exported VJ functions: `993`
- exported VJ functions with underscore: `11`

By area:

- `stdlib`: `44` files, `0` underscore filenames, `0` exported underscore functions
- `examples`: `212` files, `201` underscore filenames, `259` underscore functions
- `tests`: `322` files, `299` underscore filenames, `11` exported underscore functions

Important interpretation:

- `stdlib` is now a cleanup target, not an exploration target
- `stdlib/express` and `vjblog` must be closed as real product surfaces, not left as special naming islands
- `examples` are the biggest user-facing debt
- `tests` are the biggest raw volume, but must be split between canonical usage and low-priority fixtures

## P0 Rules

- VJ camelCase is the only intended naming style for active VJ source surfaces.
- No new snake_case VJ filenames or declarations are allowed outside explicit debt allowlists.
- Do not introduce compatibility alias exports just to preserve old snake_case call sites.
- Canonical examples, tests, and docs must show only the intended camelCase style.

## Work Queue

### A. Standard Library Closure

- [x] rename the remaining underscore `.vj` filenames under `stdlib/`
- [x] rename the remaining underscore exported functions under `stdlib/`
- [x] rename remaining internal underscore helpers under `stdlib/` where they are part of active VJ source, not dead compatibility debris
- [x] update all `stdlib` imports/usages/tests that depend on the renamed files or symbols
- [x] remove any leftover non-essential compatibility paths in VJ stdlib source after the renames land

Current `stdlib` debt called out by scan:

- underscore filenames:
  - none remaining under `stdlib/`
- underscore exported functions still present there:
  - none remaining under `stdlib/`

### B. Public Examples and Tutorials

- [x] migrate examples used in README, docs, install flow, demos, and first-run surfaces to camelCase filenames and declarations
- [x] migrate the rest of `examples/demos/**` to camelCase
- [x] migrate `examples/advanced/**` to camelCase
- [x] migrate `examples/express/**` to camelCase without preserving old snake_case teaching patterns
- [x] migrate `examples/tests/**` that still act as language learning or feature-reference material
- [x] update docs/tutorial imports and links that reference renamed example files

Early high-visibility example debt from scan:

- `examples/advanced/01Generics.vj`
- `examples/advanced/07LambdasAdvanced.vj`
- `examples/express/testRadixRouter.vj`
- `examples/express/benchRadixRouter.vj`
- `examples/express/testHttpsSimple.vj`

Progress (2026-07-04): the remaining `examples/demos/**` lane is now closed on the real demo surface. `scripts/loop/stage11_rename_examples_demos.py` now owns the demos rename pass, the runnable demo files were renamed to camelCase paths such as `00Simple.vj`, `08CompleteDemoWorking.vj`, `12GameExample.vj`, `17StringProcessing.vj`, `20Temperature.vj`, `23Geometry.vj`, `deferDemo.vj`, `expressDemo.vj`, `httpServer.vj`, `moduleDemo.vj`, and `sqliteCrud/main.vj`, and the local demo declarations/fields/helpers were converged to camelCase without adding compatibility aliases. Downstream owner references were updated where they point at the live demos lane, including `build.zig`, `examples/README.md`, `examples/demos/README.md`, `examples/express/README.md`, the public release inventory/checkers, and the direct Express demo references. Focused verification: `python3 scripts/loop/stage11_rename_examples_demos.py` now reports `demo_content_changed=0`, `repo_path_refs_changed=0`, `files_renamed=0`, and `dirs_renamed=0`. The next active checkbox in document order is `migrate \`examples/advanced/**\` to camelCase`.
Progress (2026-07-04): the `examples/advanced/**` lane is now closed on the real advanced-reference surface. `scripts/loop/stage11_rename_examples_advanced.py` now owns the advanced rename pass, the runnable files were renamed to camelCase paths such as `01Generics.vj`, `01GenericsSimple.vj`, `01GenericsWorking.vj`, `02Concurrency.vj`, `03Traits.vj`, `04MemoryManagement.vj`, `05WebServer.vj`, `06CliApp.vj`, `07ExceptionHandling.vj`, `07LambdasAdvanced.vj`, `apiVersioning.vj`, `debugReleaseConfig.vj`, `functionMacros.vj`, `platformSpecific.vj`, and `preprocessorDemo.vj`, and the remaining local example declarations and fields were converged to camelCase without adding compatibility aliases. Downstream owner references were updated where they point at the maintained advanced lane, including `examples/README.md`, `examples/advanced/README.md`, Stage 11 tracking, and the touched historical implementation notes that reference the live example filenames. Focused verification: `python3 scripts/loop/stage11_rename_examples_advanced.py` now reports `advanced_content_changed=0`, `repo_path_refs_changed=0`, and `files_renamed=0`. The next active checkbox in document order is `migrate \`examples/express/**\` to camelCase without preserving old snake_case teaching patterns`.
Progress (2026-07-04): the `examples/express/**` lane is now closed on the real Express example surface. `scripts/loop/stage11_rename_examples_express.py` now owns the Express rename pass, the remaining underscore filenames were renamed to camelCase paths such as `benchKeepalive.vj`, `benchRadixRouter.vj`, `lifecycleDiagnostics.vj`, `measureG2Keepalive.vj`, `minimalAppTemplate.vj`, `requestFieldContractExample.vj`, `testHttpsSimple.vj`, `testKeepalive.vj`, `testPrintln.vj`, `testRadixConversion.vj`, `testRadixRouter.vj`, and `testRadixSimple.vj`, and the touched Express example declarations/locals were converged to camelCase without adding compatibility aliases. Downstream owner references were updated where they point at the maintained Express example lane, including `examples/express/README.md`, the Stage 11 tracker, the Stage 9 release/commercial-readiness docs, the Express GA example checker scripts, `scripts/loop/stage9-loop-state.md`, and the touched historical implementation notes that cite the live example filenames. Focused verification: `python3 scripts/loop/stage11_rename_examples_express.py` now reports `identifier_rewrites=0`, `path_rewrites=0`, `express_content_changed=0`, `repo_path_refs_changed=0`, and `files_renamed=0`. The next active checkbox in document order is `migrate \`examples/tests/**\` that still act as language learning or feature-reference material`.
Progress (2026-07-04): the `examples/tests/**` lane is now closed on the real language-learning and feature-reference surface. `scripts/loop/stage11_rename_examples_tests.py` now owns the tests-example rename pass, the maintained files were renamed to camelCase paths such as `08CompleteEnumDemo.vj`, `10ModulesAdapted.vj`, `10ModulesWorkingImpl.vj`, `11StructsComprehensiveTest.vj`, `keywordTest.vj`, `testPatternDestructuring.vj`, `testStructSimple.vj`, and `testVscodeIoFunctions.vj`, and the touched example-test declarations, parameters, locals, commented teaching snippets, and same-surface path strings were converged to camelCase without adding compatibility aliases. Downstream owner references were updated where they point at the maintained `examples/tests` lane, including `README.md`, the generated HTML docs surface, the C++20 migration notes, and the module-system todo notes that cite the live example-test filenames. Focused verification: `python3 scripts/loop/stage11_rename_examples_tests.py` now reports `identifier_rewrites=0`, `path_rewrites=0`, `tests_content_changed=0`, `repo_path_refs_changed=0`, and `files_renamed=0`. The next active checkbox in document order is `update docs/tutorial imports and links that reference renamed example files`.
Progress (2026-07-04): the docs/tutorial reference sweep is now closed on the maintained example-teaching surface. `examples/tutorial/README.md` no longer carries the deleted `examples/tutorial/01HelloWorld.vj` lane, `docs/guides/llvm-setup.md` now points its assembly/LLVM walkthrough at the live `examples/tutorial/01HelloWorld.vj` path and matching generated artifact names, and the active C++20 migration notes now reference `examples/tutorial/01HelloWorld.vj` instead of the removed underscore tutorial path. Focused verification: `rg -n "examples/basic/01_hello_world\\.vj|examples/basic/hello_world\\.vj|examples/tutorial/01_hello_world\\.vj" examples/tutorial/README.md docs/guides/llvm-setup.md docs/migration/cpp20/WEEK20_COMPLETION.md docs/migration/cpp20/cpp-migration-steps.md` returned no matches. The next active checkbox in document order is `define the canonical VJ usage test set that must read like intended product style`.

### C. `stdlib/express` and `vjblog` Product Closure

- [x] scan active `stdlib/express/**/*.vj` source for remaining snake_case file names, function names, fields, and local teaching patterns
- [x] rename active `stdlib/express` VJ source to camelCase without preserving old snake_case compatibility aliases
- [x] scan active `vjblog/**/*.vj` source for remaining snake_case file names, function names, fields, and local teaching patterns
- [x] rename active `vjblog` VJ source to camelCase on the real application surface, not via wrapper aliases
- [x] update imports, route wiring, tests, and docs references after `stdlib/express` and `vjblog` renames land
- [x] ensure the framework/app product surfaces teach only the intended VJ camelCase style

Why this is separate:

- `stdlib/express` is one of the most visible VJ framework surfaces
- `vjblog` is the main real VJ application proof in the repo
- if these two surfaces stay mixed-style, Stage 11 is not actually closed even if generic examples are cleaned

Current `stdlib/express` scan snapshot (2026-07-04):

- `.vj` files scanned: `22`
- underscore filenames: `0`
- files still containing snake_case tokens: `21`
- snake_case function declarations: `185`
- snake_case struct/object field names: `353`
- highest-concentration files:
  - `stdlib/express/appServer.vj` (`51` snake_case functions, `44` snake_case fields)
  - `stdlib/express/router.vj` (`39` snake_case functions, `28` snake_case fields)
  - `stdlib/express/request.vj` (`32` snake_case functions, `35` snake_case fields)
  - `stdlib/express/routerRegisterCore.vj` (`7` snake_case functions, `22` snake_case fields)
  - `stdlib/express/middleware.vj` (`12` snake_case functions, `22` snake_case fields)

Interpretation:

- filename debt is already closed for the active `stdlib/express` surface
- the remaining work was direct source-surface symbol convergence, not alias cleanup
- Progress (2026-07-04): active `stdlib/express` declarations were renamed to camelCase across the whole `.vj` surface with no remaining non-boundary snake_case `func` / field / local declarations, the rename-induced duplicate/self-shadow collisions in `responseCore.vj`, `template.vj`, and `appServer.vj` were fixed at source, and focused verification `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModSmallProdApp.vj` passed after updating that proof to the new `Request`/`Response` camelCase field names.

Current `vjblog` active-source scan snapshot (2026-07-04):

- `.vj` files scanned: `28`
- underscore filenames: `6`
- files still containing snake_case declaration/local debt: `28`
- snake_case function declarations: `195`
- snake_case local bindings: `240`
- highest-concentration files:
  - `vjblog/src/db/repositories/posts.vj` (`22` snake_case functions, `21` snake_case locals, `38` snake_case parameters)
  - `vjblog/src/admin/handlers/posts.vj` (`13` snake_case functions, `30` snake_case locals, `13` snake_case parameters)
  - `vjblog/src/web/handlers.vj` (`34` snake_case functions, `8` snake_case locals, `9` snake_case import aliases)
  - `vjblog/src/db/schema.vj` (`8` snake_case functions, `36` snake_case locals, `4` snake_case parameters)
  - `vjblog/config/app.vj` (`13` snake_case functions, `15` snake_case locals, `6` snake_case parameters)

Interpretation:

- the source-only scan baseline is now historical evidence, not the current active debt state
- active `vjblog` source has now been renamed to camelCase on the real application surface; the remaining work moves to downstream imports, route wiring, tests, and docs references outside this closed checkbox
- Progress (2026-07-04): the active `vjblog` scan checkbox is now closed with a source-only baseline that excludes `vjblog/tests/**` and the root `test_*.vj` scripts. Focused verification was the direct source scan used to produce that baseline.
- Progress (2026-07-04): the active `vjblog` source rename checkbox is now closed on the real application surface without alias wrappers. `scripts/loop/stage11_rename_vjblog_active_source.py` now owns the token-aware active-source rename pass for `vjblog/app.vj`, `vjblog/config/**/*.vj`, and `vjblog/src/**/*.vj` excluding `vjblog/tests/**` and the root `test_*.vj` scripts; the applied pass renamed the remaining underscore filenames (`schemaDebug.vj`, `postStates.vj`, `defaultTheme.vj`, `errorPages.vj`, `routesAdmin.vj`, `routesPublic.vj`) and converged the remaining active-source config, handler, repository, and route identifiers to camelCase. Focused verification: `python3 scripts/loop/stage11_rename_vjblog_active_source.py` now reports `identifier_rewrites=0`, `path_rewrites=0`, `content_changed=0`, and `files_renamed=0`. The next active checkbox in document order is `update imports, route wiring, tests, and docs references after `stdlib/express` and `vjblog` renames land`.
- Progress (2026-07-04): the downstream rename closure now lands on the real `vjblog` product/test/docs surface instead of stopping at active-source rewrites. `scripts/loop/stage11_rename_vjblog_downstream_tests.py` now reports `content_changed=0` across `vjblog/tests/**` plus the root `test_*.vj` proofs, the downstream docs and bootstrap references now point at `routesPublic.vj`, `routesAdmin.vj`, `defaultTheme.vj`, and the camelCase config/schema/repository APIs, and `vjblog/config/routes.vj` plus `vjblog/tests/integration/testRouteManifests.vj` were normalized back onto the compiler-supported namespace-import shape after the downstream pass briefly introduced a broken import form. The owning VJ source-layer blocker was also fixed directly in `src/module/module_parser.cpp`: named import/export specifiers now accept keyword-shaped public symbol names such as `delete`, which unblocked `vjblog/src/admin/handlers/media.vj` and the route/handler import chain without adding wrappers. Focused verification: `$VJ_ARTIFACT_ROOT/bin/vj run vjblog/tests/integration/testRouteManifests.vj` passed on the rebuilt binary. The next active checkbox in document order is `ensure the framework/app product surfaces teach only the intended VJ camelCase style`.
- Progress (2026-07-04): the framework/app product-surface teaching pass is now closed. `stdlib/express/README.md` no longer teaches snake_case handler names, legacy snake_case request/response field names, or snake_case example-variable names; it now matches the live camelCase API surface such as `handleUser`, `queryParams`, `bodyValue`, `serverId`, `connId`, `statusCode`, `errorMessage`, and `maxAge`. `vjblog/specification.md`, `vjblog/implementation-plan.md`, and `vjblog/README.md` were also aligned to the live camelCase app/framework surface: outdated snake_case VJ naming rules and stale file-path examples were replaced with the current camelCase contract, while the remaining `site_title`-style names are now explicitly framed as storage-boundary keys rather than intended VJ source style. Focused verification: `rg -n "handle_[a-z]|request_guards|routes_api|post_repository|media_repository|settings_repository|post_show|post_publish|snake_case" stdlib/express/README.md vjblog/README.md vjblog/specification.md vjblog/implementation-plan.md` returned no matches. The next active checkbox by Stage 11 queue order is `migrate examples used in README, docs, install flow, demos, and first-run surfaces to camelCase filenames and declarations`.
- Progress (2026-07-04): the public first-path example rename pass is now closed. The published tutorial entrypoints now use camelCase filenames from `01HelloWorld.vj` through `13BasicModuleImportSmoke.vj`, the GA Express onboarding example set now uses camelCase filenames such as `restApi.vj`, `staticServer.vj`, `routeMiddlewareTutorial.vj`, `bodyParserExample.vj`, `todoApi.vj`, `negativePathExample.vj`, `mountedRouterApp.vj`, and `healthReadiness.vj`, and the maintained first-path owner surfaces (`README.md`, `examples/README.md`, `examples/tutorial/README.md`, `examples/express/README.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `Makefile`, and the release-policy checker scripts) now point at the renamed paths instead of the old underscore filenames or the stale `examples/hello.vj` lane. Focused verification: `rg -n "examples/hello\\.vj|examples/tutorial/01_hello_world\\.vj|examples/tutorial/13_basic_module_import_smoke\\.vj|examples/tutorial/05_functions\\.vj|examples/tutorial/08_enums_demo\\.vj|examples/tutorial/08_enums_match\\.vj|examples/tutorial/08_enums_simple\\.vj|examples/tutorial/09_error_handling\\.vj|examples/express/rest_api\\.vj|examples/express/static_server\\.vj|examples/express/route_middleware_tutorial\\.vj|examples/express/body_parser_example\\.vj|examples/express/todo_api\\.vj|examples/express/negative_path_example\\.vj|examples/express/mounted_router_app\\.vj|examples/express/health_readiness\\.vj" README.md examples/README.md examples/tutorial/README.md examples/express/README.md docs/project/RELEASE.md docs/CONTRIBUTING.md Makefile scripts/checks/release/check_release_*.py scripts/checks/product/express/check_express_ga_*.sh scripts/distribution/source_checkout_validate.sh` returned no matches. The next active checkbox in document order is `migrate the rest of \`examples/demos/**\` to camelCase`.

### D. Canonical Test Surface

- [x] define the canonical VJ usage test set that must read like intended product style
- [x] migrate `tests/express/**` first because they are currently the most product-facing VJ usage proofs
- [x] migrate non-debug language behavior tests that are effectively public examples
- [x] separate historical repros / stress fixtures / synthetic large files into explicit debt buckets instead of letting them define normal style
- [x] update test runners/import paths after renames so canonical coverage stays intact

Progress (2026-07-04): the canonical test boundary is now explicitly defined instead of being implied across scattered Stage 9 evidence notes. `docs/stages/stage11-canonical-test-surface.md` now states the inclusion/exclusion rules for what counts as intended product-style VJ usage, and `scripts/loop/stage11_canonical_vj_usage_tests.txt` now names the maintained V1 canonical set as the Express product-proof lane covering routing, request/response, middleware/error flow, body parsing, auth, templating, and docs-backed app examples. Helper modules, stress/perf lanes, scratch files, synthetic outliers, and historical bug pins are explicitly excluded from defining normal VJ style. Focused verification: `python3 scripts/checks/stages/check_stage11_canonical_vj_usage_tests.py` reports `status=OK`. The next active checkbox in document order is `migrate \`tests/express/**\` first because they are currently the most product-facing VJ usage proofs`.
Progress (2026-07-04): the `tests/express/**` lane is now closed on the real canonical Express proof surface. `scripts/loop/stage11_rename_tests_express.py` now owns the token-aware rename pass for `tests/express/**/*.vj` plus maintained repo path references, the pass renamed the remaining underscore test/helper/fixture filenames to camelCase paths such as `testApp.vj`, `testRequest.vj`, `testResponseLifecycle.vj`, `testModSmallProdApp.vj`, `testTodoApiExample.vj`, `importedRouteModuleRegistrationHelper.vj`, and `responseHeadersCrossModuleHelper.vj`, and the touched test declarations, local bindings, struct field literals, and same-surface imports were converged to camelCase without adding compatibility aliases. Downstream owner references were updated where they point at the maintained Express proof lane, including the Stage 11 canonical manifest, Stage 9/11 tracking docs, build/test runners, release policy scripts, and benchmark metadata. Focused verification: `python3 scripts/loop/stage11_rename_tests_express.py` now reports `identifier_rewrites=0`, `path_rewrites=0`, `tests_content_changed=0`, `repo_path_refs_changed=0`, and `files_renamed=0`. The next active checkbox in document order is `migrate non-debug language behavior tests that are effectively public examples`.
Progress (2026-07-04): the maintained non-debug language-behavior/public-example lane is now closed. `scripts/loop/stage11_rename_tests_language_examples.py` now owns the token-aware rename pass for the maintained runnable proofs under `tests/misc/*.vj` (excluding the explicit synthetic outlier `testEdgeLargeFile.vj`), `tests/stdlib/*.vj`, `tests/generics/*.vj`, runnable `tests/module/workstream2/test_*.vj`, and `tests/module/testStdIoBuiltinNamespaceImport.vj`; the applied pass renamed the remaining underscore filenames to camelCase paths such as `testSimple.vj`, `testTryCatch.vj`, `testGenericFunctions.vj`, `testStringUtf8proc.vj`, `testStdIoBuiltinNamespaceImport.vj`, and `testModuleTwoHopImport.vj`, while converging touched local declarations like `reachedAfterThrow`, `cleanupCalled`, `myHandler`, `httpDate`, and `observedResponseHeader` to camelCase without adding compatibility aliases. Downstream owner references were updated where they point at this maintained language-behavior lane across docs, build/test wiring, release evidence, and parser/runtime/semantic source references. Helper-only module support files, stress/perf lanes, temporary scratch files, and the explicit synthetic outlier `tests/misc/testEdgeLargeFile.vj` remain outside this closed checkbox so they can move into the next debt-bucketing item instead of defining normal style. Focused verification: `python3 scripts/loop/stage11_rename_tests_language_examples.py` now reports `identifier_rewrites=0`, `path_rewrites=0`, `tests_content_changed=0`, `repo_path_refs_changed=0`, and `files_renamed=0`. The next active checkbox in document order is `separate historical repros / stress fixtures / synthetic large files into explicit debt buckets instead of letting them define normal style`.
Progress (2026-07-04): the deferred-test bucketing checkbox is now closed with an explicit machine-checked registry instead of an implicit leftover pile. `scripts/loop/stage11_deferred_vj_test_debt.txt` now records the non-canonical VJ test buckets for `historical-repros`, `stress-fixtures`, `synthetic-large-files`, and `scratch-temp`, while `docs/stages/stage11-deferred-test-debt.md` explains why those paths stay outside the maintained Stage 11 teaching surface. `docs/stages/stage11-canonical-test-surface.md` now points directly at that deferred registry so excluded files cannot silently drift back into normal-style ownership. Focused verification: `python3 scripts/checks/stages/check_stage11_deferred_vj_test_debt.py` reports `status=OK`. The next active checkbox in document order is `update test runners/import paths after renames so canonical coverage stays intact`.
Progress (2026-07-04): the canonical runner/import-path closure is now landed at the owning C++ harness layer instead of leaving Stage11 renames to drift against old runner assumptions. `tests/integration/test_w15_backend_run_batch.cpp` now treats camelCase `test*.vj` basenames as runnable release proofs while still excluding non-runnable `*Helper.vj`, `*HelperLib.vj`, and `*Fixture.vj` support files, helper-library stress matching now recognizes camelCase helper names such as `directHandlersImportHelperLib.vj`, and the declared stress suite now points at the current bug-proof paths `tests/bugs/testAppCreateOnly.vj`, `tests/bugs/testCrossModule.vj`, `tests/bugs/testCrossModuleStruct.vj`, `tests/bugs/testMiddlewareHandlerNameProbe.vj`, and `tests/bugs/testCrossModuleStructAccess.vj` instead of stale pre-convergence spellings. Focused verification: a direct harness-alignment check over `scripts/loop/stage11_canonical_vj_usage_tests.txt`, `kStressPaths`, and `kHelperLibraryModules` reported `status=OK manifest_entries=24 stress_paths=94 helper_modules=2`. The next active checkbox in document order is `update README and docs snippets that still show snake_case VJ usage`.

Known test triage note:

- `tests/misc/testEdgeLargeFile.vj` is a volume outlier and should not drive normal naming decisions for the canonical surface

### E. Docs, Snippets, and Generated Reference Surfaces

- [x] update README and docs snippets that still show snake_case VJ usage
- [x] update tutorial code blocks and generated examples to camelCase-only teaching style
- [x] ensure future generated reference/docs surfaces do not reintroduce snake_case from older snippets

Progress (2026-07-04): the maintained README/docs-snippet lane is now closed on the public product-facing read surfaces. `stdlib/express/README.md` no longer teaches snake_case middleware/example identifiers or old snake_case cookie-key snippets, `examples/express/README.md` now matches the live camelCase onboarding names such as `requireDemoToken` and `ServerHandle.errorMessage`, and `examples/advanced/README.md` no longer advertises stale underscore VJ filenames in its public topic notes. Focused verification: `rg -n "request_metrics|session_id|require_demo_token|ServerHandle\\.error_message|linked_list\\.vj|binary_tree\\.vj|hash_map\\.vj|binary_search\\.vj|dfs_bfs\\.vj|higher_order\\.vj|map_filter_reduce\\.vj|async_await\\.vj|web_server\\.vj|json_parser\\.vj|text_editor\\.vj" stdlib/express/README.md examples/express/README.md examples/advanced/README.md` returned no matches. The next active checkbox in document order is `update tutorial code blocks and generated examples to camelCase-only teaching style`.
Progress (2026-07-04): the tutorial/generated-example lane is now closed on the maintained tutorial source that feeds public teaching surfaces. `scripts/loop/stage11_rename_examples_tutorial.py` now owns the tutorial rename pass, and the remaining tutorial-local snake_case identifiers in `examples/tutorial/*.vj` were converged to camelCase, including callable teaching variables such as `colorName`, `okResult`, `pathId`, `primaryResult`, `riskyOp`, `sinPi2`, `sqrtE`, `msgLen`, `maxSize`, and `appName`. The generated-doc surface remained generator-owned instead of being patched by hand: `Doxyfile` already keeps `EXAMPLE_PATH = examples`, so the generated example lane now inherits the corrected tutorial source rather than a separate snake_case copy. Focused verification: `python3 scripts/loop/stage11_rename_examples_tutorial.py` now reports `identifier_rewrites=0` and `tutorial_content_changed=0`. The next active checkbox in document order is `ensure future generated reference/docs surfaces do not reintroduce snake_case from older snippets`.
Progress (2026-07-04): the generated reference/docs anti-regression lane is now closed at the generator boundary instead of relying on ad-hoc snippet cleanup. `Doxyfile` no longer sweeps the whole `examples/` tree into Doxygen; `EXAMPLE_PATH` is now limited to the maintained camelCase Stage11 example lanes `examples/tutorial`, `examples/express`, `examples/demos`, `examples/advanced`, and `examples/tests`, which prevents deferred snake_case lanes such as `examples/modules/**` from being reintroduced through regenerated reference docs. `scripts/checks/general/check_generated_surface_policy.py` now enforces that narrowed generated-doc example scope and fails if Doxygen-owned inputs like `README.md`, `docs/guides/**`, `src/**`, or `include/**` reintroduce underscore `examples/...*.vj` paths; the live stale path in `docs/guides/testing-guide.md` was also updated from deleted `examples/largeFile.vj` to maintained camelCase example `examples/advanced/01Generics.vj`. Focused verification: `make check-generated-surfaces` passed. The next active checkbox in document order is `extend the existing camelCase scan into a Stage 11 whole-surface gate`.

### F. Tooling and Gate

- [x] extend the existing camelCase scan into a Stage 11 whole-surface gate
- [x] add separate scopes for `stdlib`, `stdlib/express`, `vjblog`, `examples`, `canonical-tests`, and `deferred-fixtures`
- [x] make the gate fail on new underscore VJ filenames and declarations outside explicit allowlists
- [x] produce a machine-readable remaining-debt report so cleanup progress is measurable
- [x] document any temporary exemptions as tracked debt, not as a second standard

Progress (2026-07-04): the existing camelCase scan is now extended into a named Stage11 whole-surface gate instead of stopping at the Stage9 `launch-stdlib` lane. `scripts/checks/language/check_vj_camelcase.py` now supports `--scope stage11-whole-surface`, which scans the maintained Stage11 VJ surface across `stdlib/**/*.vj`, `examples/**/*.vj`, active `vjblog` source (`app.vj`, `config/**/*.vj`, `src/**/*.vj`), the canonical test manifest `scripts/loop/stage11_canonical_vj_usage_tests.txt`, and the explicit deferred-fixture manifest `scripts/loop/stage11_deferred_vj_test_debt.txt`. The owning root cause was checked first and stayed in tooling ownership rather than the C++ source layer, so the direct fix was to extend the existing scanner and expose one executable entrypoint in `Makefile` (`make check-stage11-camelcase-whole-surface`) plus one direct Zig step (`zig build test-stage11-vj-camelcase-whole-surface`) without introducing wrapper scripts or alias gates. Focused verification: `make check-stage11-camelcase-whole-surface` passed. The next active checkbox in document order is `add separate scopes for `stdlib`, `stdlib/express`, `vjblog`, `examples`, `canonical-tests`, and `deferred-fixtures``.
Progress (2026-07-04): the Stage11 gate now exposes the exact per-surface scopes needed for queue-owned cleanup instead of only one aggregate union. `scripts/checks/language/check_vj_camelcase.py` now supports `--scope stdlib`, `--scope stdlib/express`, `--scope vjblog`, `--scope examples`, `--scope canonical-tests`, and `--scope deferred-fixtures`, with the whole-surface scope reusing the same owned-surface registry instead of duplicating path logic. `Makefile` now exposes matching commands from `check-stage11-camelcase-stdlib` through `check-stage11-camelcase-deferred-fixtures` plus aggregate `check-stage11-camelcase-scopes`, and `build.zig` now mirrors those entrypoints with direct `zig build test-stage11-vj-camelcase-*` steps for each surface and the combined `test-stage11-vj-camelcase-scopes` step. Focused verification: `make check-stage11-camelcase-scopes` passed, reporting clean isolated scopes for `stdlib`, `stdlib/express`, `vjblog`, and `canonical-tests`, while `examples` and `deferred-fixtures` now expose their remaining debt on dedicated scope output instead of being hidden inside the union scan. The next active checkbox in document order is `make the gate fail on new underscore VJ filenames and declarations outside explicit allowlists`.
Progress (2026-07-04): the Stage11 gate now fails on newly introduced underscore VJ filenames and declarations while still allowing only explicit tracked debt. The owning root cause stayed in tooling ownership rather than the C++ source layer: `scripts/checks/language/check_vj_camelcase.py` previously counted Stage11 debt but always exited success, so the direct fix was to make the existing Stage11 gate compare collected violations against explicit allowlists instead of adding a second checker. `scripts/loop/stage11_vj_camelcase_allowlist.txt` now freezes the small remaining non-deferred example debt by exact violation key, while the existing deferred registry `scripts/loop/stage11_deferred_vj_test_debt.txt` now acts as a path-level allowlist for the intentionally deferred test buckets. Stage11 gate output now reports `allowlist_entries`, `allowlisted_violations`, and `new_violations`, and returns non-zero when any Stage11 scope introduces underscore debt outside those explicit allowlists. Focused verification: `make check-stage11-camelcase-whole-surface` passed with `new_violations=0`. The next active checkbox in document order is `produce a machine-readable remaining-debt report so cleanup progress is measurable`.
Progress (2026-07-04): the remaining-debt report checkbox is now closed on the existing Stage11 gate path instead of adding a second report generator. `scripts/checks/language/check_vj_camelcase.py` now writes the machine-readable JSON snapshot `scripts/loop_runtime/stage11/remaining-debt-report.json` from the same owned Stage11 scope registry, including whole-surface totals, per-scope debt totals, and exact allowlisted/new violation entries so cleanup progress is measurable from one stable artifact. `Makefile` now exposes `make check-stage11-camelcase-report`, and `build.zig` mirrors it with `zig build test-stage11-vj-camelcase-report`, both writing the same tracked report path instead of duplicating logic. The current snapshot records `debt_total=10164`, `new_violations=0`, `examples debt_total=9`, and `deferred-fixtures debt_total=10155`, which makes the remaining non-canonical debt explicit without weakening the fail-on-new gate. Focused verification: `make check-stage11-camelcase-report` passed and rewrote `scripts/loop_runtime/stage11/remaining-debt-report.json`. The next active checkbox in document order is `document any temporary exemptions as tracked debt, not as a second standard`.
Progress (2026-07-04): the temporary-exemptions checkbox is now closed with a machine-checked registry instead of leaving Stage11 debt as raw allowlist lines. `scripts/loop/stage11_temporary_exemptions.txt` now records every remaining example allowlist entry and every deferred-fixture bucket with an owner, a reason, and an exit criterion, while `docs/stages/stage11-temporary-exemptions.md` explains the rule that exemptions are tracked debt and not a second naming standard. `scripts/checks/stages/check_stage11_temporary_exemptions.py` verifies that the registry fully covers `scripts/loop/stage11_vj_camelcase_allowlist.txt` and `scripts/loop/stage11_deferred_vj_test_debt.txt` without undocumented leftovers, and the verifier is exposed through `Makefile` and `build.zig` for repeat Stage11 runs. Focused verification: `python3 scripts/checks/stages/check_stage11_temporary_exemptions.py` reports `status=OK`. The Stage11 queue is now fully complete.

## Suggested Execution Order

### Wave 1: close `stdlib` completely

- remaining `stdlib` filenames
- remaining `stdlib` exported functions
- direct call sites

### Wave 2: close `stdlib/express` and `vjblog`

- active framework source
- active blog/application source
- direct imports and product-surface tests

### Wave 3: close public examples

- README/docs examples
- `examples/demos/**`
- `examples/advanced/**`
- `examples/express/**`

### Wave 4: close canonical tests

- `tests/express/**`
- product-facing and tutorial-like tests
- non-debug language behavior tests

### Wave 5: install whole-surface gate

- repo scan command
- allowlist model
- measurable remaining debt output

### Wave 6: long-tail cleanup

- historical repros
- stress fixtures
- synthetic or generated VJ test surfaces

## Exit Criteria

- all `stdlib/**/*.vj` filenames are camelCase
- all intended `stdlib` public APIs are camelCase
- active `stdlib/express` source is camelCase-first
- active `vjblog` source is camelCase-first
- public examples and tutorial examples are camelCase
- canonical tests no longer model snake_case VJ usage
- a Stage 11 gate blocks new snake_case VJ debt
- remaining exemptions are explicit, justified, and non-canonical
