# Phase 9.2 — Consistency Governance Policy

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document defines the consistency governance policy for VJ stdlib third-party library integrations.

## Auth / Error / Log / Rate-Limit / Timeout Contract

| Concern | Standard | Notes |
|---------|----------|-------|
| Authentication | VJ does not embed auth in stdlib; auth is user-space business logic | Third-party HTTP clients (libhv) pass user-supplied `Authorization` headers verbatim |
| Error codes | All stdlib builtins return `""` or `false` on failure; never crash the VM | VJ runtime error propagation is via `RuntimeError` thrown from the VM, not errno |
| Logging | Third-party libs must not write to stdout/stderr in production builds; use `VJ_LOG_*` macros from `include/vj/log.h` | libhv: silence via `hlog_set_level(LOG_LEVEL_SILENT)` on non-debug builds |
| Rate limiting | Rate limiting is user responsibility (stdlib does not enforce) | Future: `std.net` may expose a `throttle(rps)` option |
| Timeouts | All blocking calls accept an explicit `timeout_ms: int` parameter; `-1` = no timeout, `0` = non-blocking | libhv HTTP client: `HttpRequest.timeout = timeout_ms / 1000` |

## Third-Party Library Selection Criteria

1. **License safety** — MIT, BSD, ISC, or Apache 2.0 only. No LGPL or GPL.
2. **No runtime malloc from hot path** — libraries that only allocate at init/deinit are preferred.
3. **C ABI** — preferred over C++ ABI to keep linkage simple.
4. **Single-file or small source set** — vendored sources must not exceed 50 KLOC.
5. **Active maintenance** — last release within 24 months.

## Replacement Library Status

| Capability | Current | Target | Status |
|------------|---------|--------|--------|
| JSON | cJSON (vendored) | yyjson | Blocked: network unavailable |
| Regex | POSIX regex.h | re2 | Blocked: network unavailable |
| Unicode | custom + libc | utf8proc | Blocked: network unavailable |
| Crypto/RNG | OpenSSL RNG | libsodium | Blocked: network unavailable |
| Compression | none (passthrough) | zstd | ✅ Integrated (v1.5.7, `-Dzstd=true`) |
| HTTP client | mongoose | libhv (net_backend.hpp) | ✅ Integrated |
| WS server | mongoose | uWebSockets (net_backend.hpp) | ✅ Integrated |
| HTTP facade | std.net (combined) | std.http + std.ws | ✅ Integrated |

## Rollback Policy

Every third-party replacement must:

1. Keep the old implementation for 1 milestone cycle as `_legacy_<name>`.
2. Provide a `-D<lib>=false` build flag to revert to the old path.
3. Have a test that runs both old and new paths and compares output.

## VJ-to-Native API Contract

Third-party capabilities MUST be exposed as VJ stdlib module functions (e.g. `std.http.get(url)`). Direct access to native library APIs from user VJ code is forbidden. This ensures the underlying library can be swapped without breaking user programs.

## Compliance Date

2026-05-22 — Phase 9.2 target. All network-blocked items are deferred until connectivity is restored.
