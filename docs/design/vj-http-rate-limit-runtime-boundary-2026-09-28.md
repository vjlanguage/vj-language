# VJ HTTP Rate-Limit Runtime Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.

Date: 2026-09-28
Status: Process-local fixed-window capability and VJBlog middleware integration are implemented and covered by Rust and ordinary CLI process tests; distributed coordination and performance measurements remain unimplemented
Scope: Atomic request accounting for middleware using the replacement `std.http` runtime

## Contract

`std.http.rateLimitConsume(scope, remoteAddress, windowMilliseconds, maximum)`
updates one process-local, scoped fixed-window counter and returns allowed,
remaining, and retry-after values. A changed window length starts a new
window. The host rejects empty or oversized keys and non-positive window or
maximum values. `engine/src/http_rate_limit.rs` and its tests own the counter
transition and storage limits.

The current VJBlog middleware applies its 60-second API window only when
`VJBLOG_RATE_LIMIT_ENABLED` is set to `1`, `true`, `yes`, or `on` and
`VJBLOG_RATE_LIMIT_MAX_REQUESTS` is a positive integer. An optional separate
comment-submission window also requires the switch and a positive
`VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS`. Missing or invalid maxima disable
their respective limits.
Denials become HTTP 429 JSON with a `Retry-After` header. Origin and HTTPS
rejection occur before API window consumption; an accepted CORS preflight
consumes a request when the API limit is enabled.

The application key combines the caller-supplied scope and peer IP. The
current VJBlog adapter may derive a production ingress address from configured
HTTPS host policy. `X-Forwarded-For` is not implicitly trusted.

## Ownership and resource bounds

The table stores at most 16,384 scoped keys, removes expired entries every 256
consumes, then evicts the least-recently-seen key if still full. State is
process-local; distributed coordination is not provided.

## Verification and limits

Unit tests cover the exact allowance boundary, non-incrementing rejection,
window expiry, policy changes, and the key-capacity bound. The ordinary
`vj run vjblog/api.vj` TCP process test sends requests from one real peer and
checks successful requests through the configured limit, then validates the
429 status, JSON error code, and retry header. The same product test covers
security headers, request-ID propagation, Origin rejection, and configured
CORS preflight.

These are correctness tests only. They establish no throughput, latency, CPU,
memory, or startup improvement. Distributed coordination and an explicit
trusted-proxy deployment contract remain unimplemented.
