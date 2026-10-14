# `express/mod` Aggregate Surface Status

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This note records the current Stage 9C boundary for the single-entry `express/mod` onboarding surface after the imported-wrapper and type-alias root-cause repairs landed.

The old blocker state is no longer accurate. `express/mod` is no longer broadly unstable for app creation, route registration, mounted-router flows, or canonical public type aliases.

## Current Boundary

Passing aggregate regressions:

- `tests/express/testModDirectRoute.vj`
- `tests/express/testModFunctionsSplitTypes.vj`
- `tests/express/testModAggregateSurface.vj`
- `tests/express/testModMinimalRouteAggregate.vj`
- `tests/express/testMinimalRouteCreateOnly.vj`
- `tests/express/testMinimalRouteCreateGet.vj`
- `tests/express/testModMountedRouterInfoAlias.vj`
- `tests/express/testModTypeExports.vj`
- `tests/express/testModRequestAliasLiteral.vj`

What is now stable:

- aggregate `App` wrappers keep struct semantics across imported create-only and create+route helper flows
- aggregate route wrappers no longer hit the earlier imported-linkage / IR decl-recovery crash path
- aggregate mounted-router flows can use canonical typed `MountedRouterInfo` through `express/mod`
- aggregate public value types can now use canonical aliases for local literal construction and field reads
- aggregate pathless app middleware entrypoints now stay on `express/appRoutes` and no longer re-export through `express/mod`
- aggregate static helper entrypoints now include `defaultStaticConfig(...)`, `serveStatic(...)`, `serveStaticFile(...)`, and `getMimeType(...)`
- public mounted-router metadata no longer depends on legacy `sub_routers` JSON payloads in GA structured flows

## Current Stage 9C Boundary

No `express/mod`-specific aggregate wrapper blocker remains on the core app/router/type surface exercised by current Stage 9C regressions.

The current boundary is narrower and now lives below Express:

- if new aggregate regressions appear, treat them as language/compiler/runtime bugs first
- do not reintroduce mirror structs or JSON-heavy mount metadata just to paper over lower-layer defects

## Root Cause Closed In This Pass

The main imported-wrapper failure was below Express:

1. imported type aliases were being degraded during semantic import handling
2. module-context type resolution did not honor local import aliases such as `import { App as _App }`
3. `type_resolve(...)` only resolved `TYPE_VAR`, not `TYPE_ALIAS`
4. IR struct-literal lowering and semantic fallback paths still assumed `TYPE_STRUCT`/`SYMBOL_STRUCT` and did not fully accept struct aliases

That lower-layer repair is what reopened:

- aggregate `App` as a canonical alias
- aggregate helper wrappers that forward imported route builders
- typed mounted-router alias reads through `express/mod`
- canonical alias re-export of `Request`, `Response`, and `HttpError`

## Current Product Decision

`express/mod` now uses canonical aliases for:

- `App`
- `Request`
- `Response`
- `HttpError`
- `Router`
- `MountedRouterInfo`

## Recommended Next Step

Do not reopen broad `express/mod` wrapper surgery.

The next product-grade step is outside this closed blocker:

1. keep `express/mod` aggregate regressions in the GA suite
2. continue Work Package 5 doc/example consolidation on the now-stable canonical aggregate surface, including keeping route introspection and deeper mount bookkeeping off `express/mod`
3. continue retiring compatibility-only JSON transport from the remaining Express internals
