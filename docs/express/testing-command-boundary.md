# Express Testing Command Boundary

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Last Updated: 2026-06-28

## Purpose

This note is the Express-specific companion to:

- [../guides/build-command-boundary.md](../guides/build-command-boundary.md)

It answers one practical question:

Which commands are safe for Express inspection work, and which commands actually trigger repository build or test execution?

## Safe For Inspection

These commands do not execute the build or test system:

- `rg -n "express" stdlib/express tests/express docs/express`
- `rg -n "test-w15-backend" build.zig Makefile tests/integration/test_w15_backend_run_batch.cpp`
- `sed -n '1,220p' tests/integration/test_w15_backend_run_batch.cpp`
- `sed -n '1,220p' stdlib/express/appServer.vj`
- `sed -n '1,220p' docs/stages/stage9c-express-execution-todo.md`
- `git diff`
- `git status`

Use these for:

- code audit
- Stage 9C planning
- test inventory review
- route or middleware behavior inspection
- command-boundary review

## Build-Triggering Commands

These commands execute build or test flows and should be treated as blocked unless explicitly allowed.

### Direct Zig entrypoints

- `zig build test`
- `zig build test-w15-backend`
- `zig build test-w15-backend-long`
- `zig build test-w15-backend-stress`

### Make wrappers

- `make test`
- `make build`

`make test` is equivalent to `zig build test`.

### Repository scripts that indirectly build or test

There is no dedicated top-level `a dedicated Express shell runner` script right now, but these repository scripts still count as build-triggering if used in Express work:

- `./scripts/quality/lint.sh`
- `./scripts/quality/legacy_health_check.sh`
- `./scripts/tests/test_examples.sh`
- `./scripts/tests/test_examples_simple.sh`

## Express Test Inventory

### Runtime batch entrypoint

The main batch runner implementation is:

- `tests/integration/test_w15_backend_run_batch.cpp`

It is wired into `build.zig` as:

- `test-w15-backend`
- `test-w15-backend-long`
- `test-w15-backend-stress`

### Express stress selection

The current stress batch explicitly includes these Express files when present:

- `tests/express/testCrossModuleFix.vj`
- `tests/express/testMiddleware.vj`
- `tests/express/testDirectHandlers.vj`
- `tests/express/testModAggregateSurface.vj`
- `tests/express/testNestedSubrouters.vj`
- `tests/express/testNestedRouterParentChildParams.vj`
- `tests/express/testResponse.vj`

### Important limitation

The dedicated file:

- `tests/express/testStress.vj`

is currently excluded from the quick batch and is not the same thing as the `test-w15-backend-stress` selection logic.

So "Express stress test" can mean two different things in this repository:

- the standalone file `tests/express/testStress.vj`
- the curated stress batch behind `zig build test-w15-backend-stress`

These should not be treated as interchangeable.

## Express Test Classification

This inventory uses one primary tier per Express test file.

This list covers every `tests/express/test_*.vj` file explicitly. Paths below are relative to `tests/express/`. Helper fixtures and support files under `tests/express/` are not part of this test classification.

### quick (132)

- `testApp.vj`
- `testAppBooleanSettingsContract.vj`
- `testAppDefaultHeadersContract.vj`
- `testAppImportedMiddlewareMerge.vj`
- `testAppLocals.vj`
- `testAppMiddlewareFieldAccess.vj`
- `testAppMountContract.vj`
- `testAppMountLikeHelper.vj`
- `testAppMountLikeNsHelper.vj`
- `testAppRebuildWithImportedMiddlewareMerge.vj`
- `testAppRebuildWithMergedDirectFields.vj`
- `testAppRebuildWithMergedRouter.vj`
- `testAppRebuildWithNestedRouterAndImportedMerges.vj`
- `testAppRebuildWithRouterAndImportedMerges.vj`
- `testAppRouteBuilderContract.vj`
- `testAppRouterFieldToUseRouter.vj`
- `testAppSettingsTypedContract.vj`
- `testAppSupportFormatErrorNativeJson.vj`
- `testBasicAuthMiddleware.vj`
- `testBuiltinStringArrayContracts.vj`
- `testCallableNameContract.vj`
- `testCollectionsBinaryStringRegression.vj`
- `testCookieResponseContract.vj`
- `testCrossModuleFix.vj`
- `testDirectHandlers.vj`
- `directHandlersImportHelperLib.vj`
- `testDispatchBuiltinErrorContract.vj`
- `testDispatchNamedVariadicContract.vj`
- `testErrorMiddlewareFailureEscalation.vj`
- `testErrorResponseFormat.vj`
- `testFileResponseContract.vj`
- `testGzipResponseContract.vj`
- `testHeadOptionsContract.vj`
- `testHeaderCaseInsensitiveContract.vj`
- `testHeterogeneousArrayLiteralAny.vj`
- `testIntegration.vj`
- `testJsonArrayStdlibContract.vj`
- `testJsonArrayTypedGettersRuntime.vj`
- `testJsonBodyParserMiddleware.vj`
- `testJsonNodeTypeRegression.vj`
- `testJsonObjectGetArrayRuntime.vj`
- `testJsonObjectGetObjectRuntime.vj`
- `testJsonPathTypedGettersRuntime.vj`
- `testJsonTypedGettersRuntime.vj`
- `testMatchRouteInfo.vj`
- `testMiddleware.vj`
- `testMiddlewareChainNativeValueContract.vj`
- `testMiddlewareEntryKindContract.vj`
- `testMiddlewareErrorPropagation.vj`
- `testMiddlewareExtended.vj`
- `testMiddlewarePublicChainContract.vj`
- `testMiddlewareRuntimeIgnoresCompatJson.vj`
- `testMinimalRouteCreateGet.vj`
- `testMinimalRouteCreateOnly.vj`
- `testMinimalRouteCreateOnlyPass.vj`
- `testMinimalRouteCreateOnlyRenamed.vj`
- `testModAggregateSurface.vj`
- `testModAppBooleanSettingsContract.vj`
- `testModCanonicalRouterExports.vj`
- `testModDirectRoute.vj`
- `testModDirectRouteInferred.vj`
- `testModErrorMiddlewareSurface.vj`
- `testModFunctionsSplitTypes.vj`
- `testModInlineViewRegression.vj`
- `testModListenSurface.vj`
- `testModMinimalAliasRouteAggregate.vj`
- `testModMinimalRouteAggregate.vj`
- `testModMountedRouterInfoAlias.vj`
- `testModReexportIdentity.vj`
- `testModRequestAccessors.vj`
- `testModRequestAliasLiteral.vj`
- `testModTypeExports.vj`
- `testModWideInlineViewRegression.vj`
- `testMountedRouterExample.vj`
- `testMountedRouterStructArrayAccess.vj`
- `testMountedRouterStructArrayAliasAccess.vj`
- `testNamedWildcardRouteContract.vj`
- `testNegativePathHttpContract.vj`
- `testNestedRouterBaseurlContract.vj`
- `testNestedRouterDuplicateParamShadowing.vj`
- `testNestedRouterErrorMiddleware.vj`
- `testNestedRouterFlattenedRuntime.vj`
- `testNestedRouterMiddleware.vj`
- `testNestedRouterParamHandlers.vj`
- `testNestedRouterParentChildParams.vj`
- `testNestedSubrouters.vj`
- `testNewFeatures.vj`
- `testOptionalSegmentsRouteContract.vj`
- `testParamHandlerRuntimeIgnoresCompatJson.vj`
- `testParamHandlers.vj`
- `testPhase1.vj`
- `testRadixRouter_native_tree_contract.vj`
- `testRadixRouter_precedence_contract.vj`
- `testRegexRoutes.vj`
- `testRequest.vj`
- `testRequestBodyValueContract.vj`
- `testRequestRoutePathContract.vj`
- `testRequestWithParamsTypedContract.vj`
- `testResponse.vj`
- `testResponseAttachmentContract.vj`
- `testResponseFormatHandlersTypedContract.vj`
- `testResponseHeaderHandlerLocalContract.vj`
- `testResponseHeadersCrossModuleContract.vj`
- `testResponseJsonDataTypedContract.vj`
- `testResponseLifecycle.vj`
- `testResponseLinksContract.vj`
- `testResponseRequestContextContract.vj`
- `testResponseTemplateConfigValueContract.vj`
- `testRouteLevelMiddleware.vj`
- `testRouter.vj`
- `testRouterDataIgnoresMiddlewareCompatJson.vj`
- `testRouterImportedDirectReturn.vj`
- `testRouterMergedDirectFields.vj`
- `testRouterMountMetadata.vj`
- `testRouterNamespaceDirectReturn.vj`
- `testRouterRecordLocalBindingContract.vj`
- `testRouterRouteBuilderContract.vj`
- `testServerHandleLifecycle.vj`
- `testSimpleNestedRouter.vj`
- `testStaticMiddleware.vj`
- `testStringJsonBinarySafetyRegression.vj`
- `testStringStdlibBinarySafetyRegression.vj`
- `testTemplateCacheNativeObjectContract.vj`
- `testTemplateConfigTypedContract.vj`
- `testTemplateLocalsIntegration.vj`
- `testTemplateRenderWithConfigContract.vj`
- `testTestingMockRequestNativeParams.vj`
- `testTextRawBodyParserMiddleware.vj`
- `testThrowErrorPipelineContract.vj`
- `testTodoApiExample.vj`
- `testUrlencodedBodyParserMiddleware.vj`
- `testViewContractAndRenderErrors.vj`

### stress (2)

- `testNestedRouterStressLoop.vj`
- `testStress.vj`

### perf (1)

- `testRouter_profile.vj`

### long

- none at present

### experimental

- none at present

## Practical Stage 9C Rule

For Stage 9C Express work:

- allowed without extra permission:
  - inspect `stdlib/express/**`
  - inspect `tests/express/**`
  - inspect `build.zig`, `Makefile`, and test runner source
  - update docs and TODO files
- not allowed without explicit permission:
  - run any `zig build ...` command
  - run any `make ...` target that triggers build or test
  - run repository shell scripts that invoke build, test, or benchmark flows

## Recommended Language In Progress Notes

When reporting Express status without executing tests, prefer precise wording:

- "inspected the test entrypoints"
- "confirmed the build step exists in `build.zig`"
- "confirmed the batch runner selects these Express files"
- "did not execute the build or test command"

Avoid wording that sounds like runtime validation happened when the work was inspection-only.
