# Network HTTP request Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

`std.net.httpRequestResult(method, url, headers, body)` is the canonical
structured-result boundary for a generic HTTP client request. It returns
`Result<string, object>` and does not use an empty response body as a failure
sentinel.

## Semantics

- A completed HTTP exchange returns `Result::Ok(responseBody)`, including an
  empty response body and HTTP error statuses.
- Invalid arguments, invalid URLs, unsupported backends, transport failures,
  and response-body allocation failures return `Result::Err(error)`.
- The error object has stable `domain`, `code`, `operation`, `url`, `message`,
  and `nativeCode` fields. `domain` is `net` and `operation` is
  `httpRequest`.
- The checked VM and native paths call the generic network backend directly
  and raise the structured error; the public Result wrapper catches that
  error and constructs the canonical `Result::Err` variant.

## Evidence gate

The positive fixture must observe the exact response body from a real local
HTTP request using a non-GET method. The negative fixture must observe a
structured transport error rather than an empty-string `Ok` value. The same
fixtures are run through the VM and a separately built native executable with
source-backed module resolution.
