# Network HTTP GET Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

`std.net.httpGetResult(url)` is the canonical network client boundary for an
HTTP GET whose response body is consumed as text. It returns
`Result<string, object>` and does not use an empty string as a transport-error
sentinel.

## Semantics

- A completed HTTP exchange returns `Result::Ok(body)`, including an empty
  response body and HTTP error statuses. HTTP status is transport metadata, not
  a failed body conversion.
- Invalid arguments, invalid URLs, unsupported backends, transport failures,
  and response-body allocation failures return `Result::Err(error)`.
- The error object has stable `domain`, `code`, `operation`, `url`, `message`,
  and `nativeCode` fields. `domain` is `net` and `operation` is `httpGet`.
- The checked VM and native paths call the network backend directly and raise
  the structured error; the public Result wrapper catches that error and
  constructs the canonical `Result::Err` variant.

## Evidence gate

The positive fixture must observe a real local HTTP response body, including
its exact bytes. The negative fixture must observe a structured transport
error rather than an empty-string `Ok` value. The same fixtures are run through
the VM and a separately built native executable, with the source-backed module
path used to ensure the changed stdlib is exercised.
