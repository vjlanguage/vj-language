# Stage 11 Canonical Test Surface

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This file defines the Stage 11 canonical VJ usage test set.

These are the tests that must read like intended product VJ style.
They are not just internal regression assets.
They are the maintained proof surface for how VJ code is expected to look on product-facing paths.

## Selection Rules

A test belongs in the canonical set when all of the following are true:

1. it is a runnable `.vj` proof, not a helper module or fixture
2. it teaches or verifies a supported product-facing VJ surface
3. it is referenced by release, docs, onboarding, framework contract, or maintained batch evidence
4. maintainers would reasonably point users or contributors at it as intended VJ usage

A test does not belong in the canonical set when it is primarily:

- a helper/import-only support file
- a stress-only or perf-only lane
- a temporary scratch file
- a synthetic volume outlier
- a historical repro that exists to pin a bug rather than teach normal style

## Current Canonical Set

The current Stage 11 canonical VJ usage test set is the maintained Express product-proof lane recorded in:

- `scripts/loop/stage11_canonical_vj_usage_tests.txt`

That manifest is intentionally narrow.
It defines the V1 canonical test surface that must be migrated before lower-signal historical debt.

### Routing and Product App Shape

- `tests/express/testModSmallProdApp.vj`
- `tests/express/testTodoApiExample.vj`
- `tests/express/testModAggregateSurface.vj`
- `tests/express/testModCanonicalRouterExports.vj`
- `tests/express/testRouterRouteBuilderContract.vj`
- `tests/express/testAppRouteBuilderContract.vj`
- `tests/express/testNestedRouterParentChildParams.vj`
- `tests/express/testNestedRouterDuplicateParamShadowing.vj`

### Request and Response Surface

- `tests/express/testRequest.vj`
- `tests/express/testRequestBodyValueContract.vj`
- `tests/express/testResponseLifecycle.vj`
- `tests/express/testNegativePathHttpContract.vj`
- `tests/express/testAccessLogFormat.vj`

### Middleware and Error Pipeline

- `tests/express/testDirectHandlers.vj`
- `tests/express/testMiddleware.vj`
- `tests/express/testRouteLevelMiddleware.vj`
- `tests/express/testThrowErrorPipelineContract.vj`
- `tests/express/testMiddlewareErrorPropagation.vj`

### Body Parsing, Auth, and Templating

- `tests/express/testJsonBodyParserMiddleware.vj`
- `tests/express/testUrlencodedBodyParserMiddleware.vj`
- `tests/express/testBasicAuthMiddleware.vj`
- `tests/express/testAppDefaultHeadersContract.vj`
- `tests/express/testViewContractAndRenderErrors.vj`
- `tests/express/testTemplateLocalsIntegration.vj`

## Explicit Non-Canonical Buckets

These are not allowed to define intended VJ style during Stage 11:

- helper modules and import-only support files under `tests/express/` such as `*helper*.vj` and `*_fixture*.vj`
- explicit stress/perf lanes such as `tests/express/testNestedRouterStressLoop.vj`
- temporary scratch files such as `tests/express/tmpcheck3.vj`
- synthetic volume outliers such as `tests/misc/testEdgeLargeFile.vj`
- historical repros and bug pins that remain valuable for correctness but are not intended style owners

The maintained deferred-debt registry for these exclusions now lives in:

- `scripts/loop/stage11_deferred_vj_test_debt.txt`
- `docs/stages/stage11-deferred-test-debt.md`

That registry exists so excluded files are bucketed explicitly instead of being
left as an unstructured remainder that can silently influence normal VJ style
decisions.

## Why Express First

The next Stage 11 checkbox after this definition is `migrate tests/express/** first because they are currently the most product-facing VJ usage proofs`.

That ordering is deliberate:

- `tests/express/**` is the most user-visible executable test surface
- it already backs the maintained Stage 9 product and release evidence
- it is the highest-signal source for intended VJ framework style

The broader non-debug language-behavior test surface now follows this Express-first lane instead of blocking it.

## Maintained Non-Debug Language-Behavior Lane

Stage 11 now also treats the following non-debug runnable VJ proofs as maintained
public-example style owners:

- `tests/misc/*.vj` except the explicit synthetic outlier `tests/misc/testEdgeLargeFile.vj`
- `tests/stdlib/*.vj`
- `tests/generics/*.vj`
- runnable `tests/module/workstream2/test_*.vj` entrypoints
- `tests/module/testStdIoBuiltinNamespaceImport.vj`

These files are not just low-level bug pins.
They are the checked-in runnable language-behavior examples maintainers already
use to demonstrate:

- core syntax and control flow
- lambdas, interfaces, and callback patterns
- stdlib feature contracts
- generic function/struct behavior
- module/import ordering and namespace usage

This lane is intentionally narrower than all non-debug tests.
It excludes helper-only support modules, stress/perf lanes, temporary scratch
files, and historical repro buckets that should not define normal VJ teaching
style.
