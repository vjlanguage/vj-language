# VJ Express Error Pipeline Design

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Last Updated: 2026-06-24
Status: Stage 9C implementation note

## Purpose

This document defines the target error pipeline contract for VJ Express Stage 9C.

It exists because the current runtime already routes some failures into `run_error_middleware()`, and the public and internal contract is now partially Express-grade:

- route handlers still use `func(Request, Response) -> void`, but middleware/error-middleware no longer use that two-argument shape as a compatibility lane
- error payloads are now typed at the runtime boundary instead of always flowing as JSON strings
- typed `(err, req, res)` error middleware is the canonical GA contract
- `next(err)` is now available as an error-continuation path on middleware helpers, but the public GA error middleware contract still stays typed-first

## Current State

### What already works

- missing route falls into `run_error_middleware()`
- middleware runtime failures and lookup failures fall into `run_error_middleware()` with typed diagnostic codes
- explicit middleware-raised errors can now enter `run_error_middleware()` through the request-scoped native middleware-error path
- middleware helpers can now escalate with `next(err)` through an error continuation path that reuses the same typed error middleware lane
- `HttpError` already exists in `express/middlewareCore`
- `App` already has an `error_middleware` chain

### What is still wrong

- async/promise-style failure parity with Node Express is not yet defined for the first GA tier
- the main request-scoped middleware-error path is now typed at the native boundary too (`_mw_error_raise_parts` plus typed field reads), and the older serialized `_mw_error_raise(...)` form has been removed from the registered runtime contract
- typed/runtime and lookup failure codes are now separated (`*_RUNTIME_ERROR`, `*_LOOKUP_ERROR`) at the source level, with runtime recovery in `vm_*` pending rebuilt-binary verification

## Stage 9C Target

The Stage 9C GA target remains:

```vj
func(err: HttpError, req: Request, res: Response) -> void
```

This is intentionally smaller than full Node Express:

- include typed `HttpError`
- include `Request`
- include `Response`
- `next(err)` is supported as a middleware continuation path, but the canonical error middleware contract stays typed-first

For first GA, the priority is a reliable typed error pipeline, not full Express callback parity.

## Canonical API Proposal

### New canonical registration

Add one typed registration path:

```vj
useErrorMiddlewareFn(app, handler: func(HttpError, Request, Response) -> void) -> App
```

Optional alias if naming should stay shorter:

```vj
useErrorMiddleware(app, handler: func(HttpError, Request, Response) -> void) -> App
```

The old 2-argument form is no longer a middleware/error-middleware registration contract.

### Compatibility registration

The old compatibility-only named entrypoints and 2-argument direct-function entrypoints have now been removed from the source surface.

The key rule remains the same: public GA docs must not present anything other than typed `func(HttpError, Request, Response) -> void` as the main error contract.

## Error Model

Use `HttpError` as the canonical error transport.

Minimum required fields:

- `status`
- `message`
- `code`
- `details`

Stage 9C should keep `details` structured enough for diagnostics:

- route or middleware identity
- failure kind
- request path
- request method

Current implementation now carries request method/path on default lookup-failure paths, and adds handler identity for route and middleware invocation failures.

GA-ready failure kinds:

- `NOT_FOUND`
- `MALFORMED_PATH`
- `ROUTE_HANDLER_LOOKUP_ERROR`
- `MIDDLEWARE_HANDLER_LOOKUP_ERROR`
- `ROUTE_HANDLER_RUNTIME_ERROR`
- `MIDDLEWARE_RUNTIME_ERROR`
- `BAD_REQUEST`
- `METHOD_NOT_ALLOWED`
- `PARAM_HANDLER_ERROR` (router-param failure path)

## Error Sources

### 1. Router miss

When no route matches:

- build `HttpError { status: 404, code: "NOT_FOUND" }`
- invoke typed error middleware chain
- if nothing sends a response, send default 404 JSON

### 1a. Malformed request path

When the request target path is malformed:

- build `HttpError { status: 400, code: "MALFORMED_PATH" }`
- include request method and path in `details`
- invoke typed error middleware chain
- if nothing sends a response, send default 400 JSON

### 2. Middleware lookup failure

When string compatibility middleware cannot be invoked:

- build `HttpError { status: 500, code: "MIDDLEWARE_HANDLER_LOOKUP_ERROR" }`
- include handler identity in `details`
- invoke typed error middleware chain

### 3. Route lookup failure

When string compatibility route handler cannot be invoked:

- build `HttpError { status: 500, code: "ROUTE_HANDLER_LOOKUP_ERROR" }`
- include handler identity in `details`
- invoke typed error middleware chain

### 4. Runtime handler failure

Runtime failures are routed as:

- route handler runtime failure -> `ROUTE_HANDLER_RUNTIME_ERROR`
- middleware runtime failure -> `MIDDLEWARE_RUNTIME_ERROR`
- convert both into `HttpError` and route into typed error middleware

Current status: lookup vs invoke/runtime separation is present in source and test contracts, and the VM recovery draft is in place (`src/vm/vm.cpp`, `src/vm/vm_stdlib_dispatch.cpp`). Rebuild-level verification is still needed because the currently checked-in `$VJ_ARTIFACT_ROOT/bin/vj` is from an earlier artifact.

### 5. Explicit `next(err)`

This is now available as a middleware continuation path on the canonical middleware helpers.

If added later, the canonical shape should be:

```vj
next(err: HttpError) -> void
```

or a runtime-supported equivalent.

## Execution Order

Target request flow:

1. run normal middleware chain
2. if middleware produces error -> jump to error middleware chain
3. route request
4. if route produces error -> jump to error middleware chain
5. if no error middleware sends response -> run default error sender

Important rule:

- once `_net_response_sent(...)` is true, stop the error chain

Current implementation direction now follows that rule more closely:

- `dispatchRequest()` resets request-scoped sent state at request entry
- `run_error_middleware()` now short-circuits if a response was already sent
- default fallback senders (`send_error`, `send_500`) now no-op once sent state is terminal
- response helpers now rely on request-scoped `headersSent(...)`, and the canonical `Response` shape no longer exposes a stale `sent` field

Rebuild-level verification is still required for the helper/runtime boundary because the checked-in `$VJ_ARTIFACT_ROOT/bin/vj` still shows the pre-fix helper-level double-send behavior in `tests/express/testResponseLifecycle.vj`.

## Default Error Handler

Stage 9C should define one internal default error sender.

### Development mode

- include `status`
- include `message`
- include `code`
- include structured `details`

### Production mode

- include `status`
- include safe `message`
- include `code`
- do not expose internal raw handler names unless explicitly marked safe

Current Stage 9C implementation now follows that contract through `formatDefaultErrorBody(...)` in `stdlib/express/appServer.vj`, with regression coverage in `tests/express/testErrorResponseFormat.vj`.

## Data Structure Direction

The current `error_middleware: MiddlewareChain` is serviceable for the next step, but it is not ideal because it is shaped for normal middleware.

Short-term Stage 9C path:

- keep `error_middleware` storage if that reduces blast radius
- add typed error-handler arrays beside the existing compatibility name storage

Longer-term cleanup:

- split normal middleware and error middleware storage types

## Recommended Implementation Phases

### Phase E1

- define typed error handler function storage
- add canonical registration API
- update `run_error_middleware()` to prefer typed direct handlers
- keep string-name fallback

### Phase E2

- convert current lookup failures to structured `HttpError` values instead of ad-hoc JSON-only flow
- keep default fallback sender

### Phase E3

- add distinct codes for route miss vs lookup/runtime failure
- add regression coverage for diagnostics

### Phase E4

- add runtime handler failure path if VJ exposes it
- evaluate whether deeper async/promise error semantics enter first GA or remain deferred

## Tests Required

Minimum regression coverage for the typed pipeline:

- not found -> typed error middleware invoked
- missing route handler -> typed error middleware invoked
- missing middleware handler -> typed error middleware invoked
- error middleware stops after response sent
- default error sender runs when no error middleware sends response
- development vs production output shape

## Non-Goals For First Milestone

These can be explicitly deferred if needed:

- async/promise error semantics
- router-local error middleware
- stack traces in public responses
- arbitrary thrown object transport

## Decision Summary

For first commercial GA progress, VJ Express should prefer:

- typed `HttpError`
- typed direct error middleware
- compatibility-only string-name error handlers
- middleware continuations that can escalate with `next(err)` when callers want a single-callback control path
- default error sender with dev/prod modes

This is a smaller but honest contract, and it aligns with the Stage 9C rule of fixing root cause and avoiding new workaround surfaces.
