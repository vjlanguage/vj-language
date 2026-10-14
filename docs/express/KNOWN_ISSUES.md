# VJ Express - Historical Router Known Issues

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Truth-Source Status**: Archive/reference only. Treat `docs/express/vj-express-framework.md` and `stdlib/express/README.md` as the current Express contract owners, and treat `docs/stages/stage9c-express-commercial-readiness.md` as the owner for current open Express blockers.

This file is an audit log only. It preserves historical Express bug notes and retired workaround context, but it is not active usage guidance. Use `docs/express/vj-express-framework.md` and `stdlib/express/README.md` for the supported API surface.

Current open Express product blockers live in `docs/stages/stage9c-express-commercial-readiness.md`, not in this archive log. No currently supported Express API requires a framework-local workaround for the historical bug classes listed below.

## Known VM/Compiler Bugs

### 1. Cross-Module Function-Type Alias Regression (historical)

This class of bug was observed in earlier snapshots and is now guarded by a dedicated regression test.

### 2. Cross-Module Struct Field Access Bug — **FIXED** (2026-06)

The struct-return field access bug is fixed. Use `createApp()` and field access from imported modules directly. See `tests/express/testCrossModuleFix.vj` and `tests/bugs/testCrossModuleStructAccess.vj`.

### 3. Retired Workaround Context (historical)

Some modules still contain compatibility text and patterns from bug workarounds. This section is retained only as archive history and should not be read as implementation guidance.

For the remaining cleanup inventory, use `docs/express/workaround-inventory.md`. That file tracks the residual compatibility-era wording as audit history only.

### 4. Router Middleware Param-Order Caveat (historical, fixed)

An earlier implementation gap where `routerUseMiddleware(...)` could run before `req.params` was injected has been removed on the current typed router path.

Current regressions prove this sequence is now stable:

- `tests/express/testParamHandlers.vj`
- `tests/express/testNestedRouterParamHandlers.vj`
- `tests/express/testNestedRouterParentChildParams.vj`

Keep using `setParamHandlerFn(...)` for `:param`-specific logic as the intended public shape, while using path middleware for prefix-scoped behavior.

### 5. Middleware Error Raise Is Now Typed End-to-End (historical, fixed)

The native runtime path is now typed on the primary route: Express raises middleware errors through `raiseMiddlewareError(res, err)`, which uses `_mw_error_raise_parts(...)` below the hood, and `tests/express/testMiddlewareErrorPropagation.vj` covers that path.

The old raw `_mw_error_raise(server_id, conn_id, error_json)` path is no longer part of the registered runtime contract.

Practical implication for Express internals right now:

- use `raiseMiddlewareError(...)` from Express modules and tests
- treat typed `HttpError` transport as the only supported middleware-error product path

### 6. `express/mod` Aggregate Wrapper Blocker Was Closed (historical, fixed)

The old aggregate-wrapper failures are no longer the active Stage 9C issue. The imported-symbol/type-alias root cause was fixed below Express, and the public onboarding surface now works through `express/mod`.

Current evidence:

- `tests/express/testModTypeExports.vj` passes
- `tests/express/testModFunctionsSplitTypes.vj` passes
- `tests/express/testModRequestAliasLiteral.vj` passes
- `tests/express/testModMountedRouterInfoAlias.vj` passes
- `tests/express/testModAggregateSurface.vj` passes
- public onboarding examples now use `express/mod` with direct handlers and `listen()`, while blocking loops live on `express/appServer`

Practical implication right now:

- treat `express/mod` as the preferred GA onboarding surface
- use split modules only when a caller intentionally wants a narrower import boundary
- focus remaining Stage 9C work on server lifecycle, response model completeness, and any remaining runtime/compiler bugs below Express
- treat the remaining lower-layer caveat as the deterministic module / IR compile-ordering item in `docs/stages/stage9-ga-launch-gate.md`, not as an open cross-module Express API blocker

### Historical Audit Notes

These notes are archived because the original workaround-shaped cases now have dedicated regressions and the public docs should not treat them as active guidance.

The historical regression anchors remain:

- `tests/bugs/testFuncTypeAliasCrossModule.vj`
- `tests/bugs/testCrossModuleStructAccess.vj`
- `tests/express/testParamHandlers.vj`
- `tests/express/testNestedRouterParamHandlers.vj`
- `tests/express/testNestedRouterParentChildParams.vj`
- `tests/express/testMiddlewareErrorPropagation.vj`
- `tests/express/testModTypeExports.vj`
- `tests/express/testModFunctionsSplitTypes.vj`
- `tests/express/testModRequestAliasLiteral.vj`
- `tests/express/testModMountedRouterInfoAlias.vj`
- `tests/express/testModAggregateSurface.vj`

### Archived Historical Notes

These historical bug notes are archived because dedicated regression coverage exists for the original bug class:

- Cross-Module Function-Type Alias Regression: archived; `tests/bugs/testFuncTypeAliasCrossModule.vj`
- Cross-Module Struct Field Access Bug: archived; `tests/bugs/testCrossModuleStructAccess.vj`, `tests/express/testCrossModuleFix.vj`
- Router Middleware Param-Order Caveat: archived; `tests/express/testParamHandlers.vj`, `tests/express/testNestedRouterParamHandlers.vj`, `tests/express/testNestedRouterParentChildParams.vj`
- Middleware Error Raise Is Now Typed End-To-End: archived; `tests/express/testMiddlewareErrorPropagation.vj`
- `express/mod` Aggregate Wrapper Blocker Was Closed: archived; `tests/express/testModTypeExports.vj`, `tests/express/testModFunctionsSplitTypes.vj`, `tests/express/testModRequestAliasLiteral.vj`, `tests/express/testModMountedRouterInfoAlias.vj`, `tests/express/testModAggregateSurface.vj`
