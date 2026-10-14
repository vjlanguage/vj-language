# VJ Error-Handler Frame ABI

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: active P4-03 design contract

## Problem

The native HTTP route plan enters ordinary Request/Response handlers through a
borrowed request frame and a response sink. An unmatched route or a route
failure still falls back to the canonical aggregate dispatcher. That fallback
materializes public Request and Response values and repeats generic route and
middleware dispatch work.

The error path must be lowered without changing Express error semantics. A
direct 404 response is not sufficient because applications may register
custom error middleware, inspect `HttpError.details`, change the status, or
commit a response through the normal Response API.

## ABI

The compiler may emit an authenticated error sidecar with this shape:

```text
error_frame_handler(error_value, request_frame, response_sink) -> decision
```

Where:

- `error_value` is the managed `HttpError` value for the current failure.
- `request_frame` is the owner-local borrowed `VjHttpRequestFrame`.
- `response_sink` is the owner-local `VjHttpResponseSink`.
- `decision` is `error`, `response_committed`, or `invalid`.

The sidecar obtains owner-local Request and Response tokens only when calling
the existing three-argument VJ error handler. These tokens are synchronous
views over the frame and sink; they must not copy the transport request or
create a second response owner.

## Admission rules

An error sidecar is eligible only when all of the following hold:

1. The source signature is exactly `(HttpError, Request, Response) -> void`.
2. The function is synchronous, non-variadic, non-capturing, and has no async
   calls.
3. Request and Response operations are limited to the authenticated HTTP
   frame/sink effects already accepted by the ordinary frame bridge.
4. Error fields and details are passed through the original `HttpError` value;
   the compiler must not replace them with a status-only shortcut.
5. A response terminal effect is present, or the sidecar is rejected and the
   canonical aggregate path remains authoritative.

Unknown calls, stored borrowed values, unsupported field access, dynamic
handler replacement, and failed metadata authentication must all reject the
sidecar without changing the ordinary handler.

## Runtime contract

The route planner invokes the error sidecar only after the app and route
middleware have either continued or raised an error. It must preserve:

- error-middleware registration order and path matching;
- status, message, code, and details fields;
- response-sent checks and single-commit behavior;
- HEAD/body suppression and transport headers;
- deoptimization when the sidecar generation, Request shape, or call target
  is stale;
- VM/native parity for error middleware and default error responses.

If any guard fails, the runtime performs exactly one canonical aggregate
fallback. It must not invoke the sidecar a second time after a failed terminal
attempt, and it must not duplicate an external response commit.

## Verification gate

The implementation is not complete until the following evidence exists:

- positive and negative compiler fixtures for the exact error-handler shape;
- a custom error middleware fixture that reads status, code, message, and
  details and commits a response;
- a non-committing error handler that exercises canonical default fallback;
- stale shape and call-target guard tests with one deoptimization only;
- VM/native parity for 404, 405, 500, custom details, and HEAD responses;
- real VJBlog 404 and handler-failure requests showing error-frame entry,
  zero Request/Response materializations on the sidecar path, and graceful
  shutdown.
