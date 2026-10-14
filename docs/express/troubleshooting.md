# VJ Express Troubleshooting

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This guide covers the most common Express failures that show up in real app setup, routing, and release validation.

Truth-source status: support-only troubleshooting guidance. While the public line remains below GA, do not treat this file as the canonical Express API contract or as permission to preserve compatibility-era workaround wording in the GA-supported surface.

Use it with:

- [Express testing command boundary](testing-command-boundary.md)
- [Express operations checklist](express-operations-checklist.md)
- [Lifecycle diagnostics example](../../examples/express/lifecycleDiagnostics.vj)
- [Customer bug report template](customer-bug-report-template.md)

## Fast Triage

When something fails, check these in order:

1. The exact command you ran.
2. The module you imported the failing helper from.
3. Whether the failure is happening at startup, dispatch, middleware, or response commit time.
4. The smallest repro that still fails.

If you are unsure whether a command is safe to inspect or actually runs the test/build system, see [testing-command-boundary.md](testing-command-boundary.md).

## Diagnostics And Logging

Keep Express diagnostics useful, but not noisy.

- Access logging is opt-in through `enableLogger(app)`. A default app does not emit access logs.
- In development, the access log line includes the timestamp, method, path, status, request id, and elapsed milliseconds.
- In production, the access log line keeps the same fields but labels latency explicitly with `latency=` and avoids extra debug chatter.
- Request IDs come from `express/request::getRequestId(req)`, which prefers `X-Request-Id`, then `X-Correlation-Id`, then the transport identity fallback.
- For startup failures, capture `ServerHandle.running` and `ServerHandle.error_message`.
- For routing and middleware failures, capture the request method, path, imported module surface, and the first error line.
- If a proxy injects request IDs, include that exact header value in the support handoff; otherwise use the file, command, surface, and first failure line as the stable triage identity.
- Use [Lifecycle diagnostics example](../../examples/express/lifecycleDiagnostics.vj) for controlled evidence capture, and use [Customer bug report template](customer-bug-report-template.md) for the repro package.

## Common Failure Diagnostics

Use the shortest evidence that still identifies the failure class.

- Startup or port-conflict failures: capture the exact `vj` command, the port, `ServerHandle.running`, and `ServerHandle.error_message`. The lifecycle diagnostics example shows the expected shape.
- Route mismatch or malformed-path failures: capture the request method, path, route registration surface, and the first error code. The negative-path contract shows the expected `404`, `405`, and `MALFORMED_PATH` diagnostics.
- Handler lookup or runtime exceptions: capture the handler name, route, method, module surface, and the first error line or typed error code. The handler lookup context contract shows the expected module-scoped details.
- Production logging failures: confirm `enableLogger(app)` is the only access-log opt-in, and compare the observed output against the access-log and error-response format regressions before asking for more debug output.

## 1) Port Is Already In Use

Typical symptom:

- `startServer(app, port)` returns a `ServerHandle` with `running == false`
- `error_message` reports a bind or listen failure
- the second server never starts on the same port

What to check:

- Confirm nothing else is bound to the port.
- Confirm you are using explicit lifecycle helpers from `express/appServer`.
- Confirm the app itself is valid by starting it on a free port.

Useful example:

- [examples/express/lifecycleDiagnostics.vj](../../examples/express/lifecycleDiagnostics.vj)

## 2) Handler Not Found

Typical symptom:

- a direct dispatch or named handler lookup fails with a resolution error
- the route path exists, but the handler symbol does not resolve

What to check:

- Confirm the handler is imported from the module that actually owns it.
- Confirm the handler is callable and has the expected direct-handler shape.
- Confirm the route registration uses the same symbol you think it does.

Relevant regressions:

- `tests/express/testDispatchBuiltinErrorContract.vj`
- `tests/express/testDirectHandlers.vj`

## 3) Route Exists, But The Request Does Not Match

Typical symptom:

- the handler is registered, but the request goes to the fallback route or 404 path
- path parameters are empty or missing

What to check:

- Confirm the route method matches the request method.
- Confirm the path pattern matches the actual request path.
- Confirm route-local middleware did not change the request shape earlier than expected.

Relevant regressions:

- `tests/express/testRouterRouteBuilderContract.vj`
- `tests/express/testNestedRouterBaseurlContract.vj`
- `tests/express/testParamHandlers.vj`

## 4) Malformed Request Body Or Headers

Typical symptom:

- body parsing returns empty or null state
- header lookup does not match the incoming request
- middleware sees the wrong request state

What to check:

- Confirm the parser middleware is registered before the handler that reads parsed body state.
- Confirm header access comes from `express/request` for request values and `express/response` for response values.
- Confirm the request body is valid for the parser you chose.

Relevant regressions:

- `tests/express/testJsonBodyParserMiddleware.vj`
- `tests/express/testUrlencodedBodyParserMiddleware.vj`
- `tests/express/testTextRawBodyParserMiddleware.vj`
- `tests/express/testRequest.vj`

## 5) Runtime Exception In Middleware Or Handler

Typical symptom:

- a direct `throw` inside a handler or middleware reaches error middleware
- a failure in error middleware escalates to the next handler
- the response may already be committed when the exception happens

What to check:

- Confirm the failure is not being hidden behind a compatibility wrapper.
- Confirm the error path uses the typed Express error lane.
- Confirm the response lifecycle contract is tested on the module that owns it.

Relevant regressions:

- `tests/express/testThrowErrorPipelineContract.vj`
- `tests/express/testErrorMiddlewareFailureEscalation.vj`
- `tests/express/testMiddlewareErrorPropagation.vj`

## 6) Import Error Or Missing Symbol

Typical symptom:

- a module import fails
- a symbol exists in docs but not in the module you imported

What to check:

- Confirm the helper lives on the owning module, not on `express/mod`.
- Confirm the import path matches the current public contract.
- Confirm you are not relying on a historical example that predates the current GA surface.

Useful references:

- [stdlib/express/README.md](../../stdlib/express/README.md)
- [docs/express/KNOWN_ISSUES.md](KNOWN_ISSUES.md)

## What To Collect For Support

When reporting an Express issue, capture:

- the exact `vj` command
- the file you ran
- the import list used by that file
- the first failing stack or error message
- whether the failure is reproducible with a smaller example

Use [customer-bug-report-template.md](customer-bug-report-template.md) as the default handoff format so support can request a minimal repro with documented fields.

For startup issues, include the `ServerHandle` state and `error_message`.
For routing issues, include the exact method and path.
For middleware issues, include the order of registration.

## Minimal Repro Pattern

Prefer a tiny single-file repro, and use the customer bug report template to capture it:

1. import only the modules that own the failing helper
2. register one route or one middleware path
3. reproduce the failure
4. reduce until the smallest failing case remains

If you need a lifecycle-oriented repro, start from:

- [examples/express/lifecycleDiagnostics.vj](../../examples/express/lifecycleDiagnostics.vj)

If you need a routing repro, start from the relevant file under `tests/express/` and trim it down rather than inventing a new compatibility path.
