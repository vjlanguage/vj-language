# VJ HTTP Rate-Limit Runtime Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Process-local fixed-window capability and VJBlog middleware integration are implemented and covered by Rust and ordinary CLI process tests; distributed coordination and performance measurements remain unimplemented
Scope: Atomic request accounting for middleware using the replacement `std.http` runtime

## Contract

`std.http.rateLimitConsume(scope, remoteAddress, windowMilliseconds, maximum)`
performs one atomic consume operation and returns `RateLimitDecision`:

- The first `maximum` requests for a key during a window are allowed.
- Further requests are rejected without increasing the count.
- The result reports the remaining count and the milliseconds until the
  current window ends.
- A changed window length starts a new window for that key.
- Invalid keys, non-positive windows, and non-positive limits fail at the host
  boundary.

VJBlog uses a 60-second window and the `VJBLOG_RATE_LIMIT_MAX_REQUESTS`
configuration, defaulting to 100 as the previous application did. Its
middleware turns a rejected decision into HTTP 429 JSON with a `Retry-After`
header. Origin and HTTPS checks precede rate-limit consumption, matching the
existing transport policy order; accepted CORS preflight requests consume a
request as they did in the old API middleware chain.

The key is the pair of caller-supplied scope and peer IP obtained from the
accepted TCP socket. Separate applications or policy domains use different
scopes, even when the peer address matches. The application does not trust
`X-Forwarded-For` implicitly. A proxy-aware deployment requires
an explicit trusted-proxy configuration and parsing contract before a
forwarded address can become the rate-limit identity.

## Ownership and resource bounds

The `ProcessHost` is the sole owner of the VJ interpreter and invokes host
functions synchronously on that owner. The fixed-window consume operation
therefore has a linearization point in one `HashMap::entry` update and does not
need a mutex or a second asynchronous hop. This keeps state per runtime
instance and avoids cross-process state leakage.

The table has a hard limit of 16,384 client keys. Every 256 consumes it removes
expired windows. If it remains full, insertion evicts the least-recently-seen
key. This bounds memory under high-cardinality or forged-source traffic. The
trade-off is explicit: an active client's window can be evicted under table
pressure and that client may receive a fresh window. Distributed or persistent
rate limiting is not provided by this in-memory capability.

Rust's standard `HashMap` uses a randomly seeded hashing algorithm intended to
provide resistance to HashDoS attacks; VJ adopts that default rather than a
deterministic custom hash. Go's `golang.org/x/time/rate` uses a mutex-protected
token bucket with explicit burst and reservation semantics. Those semantics
are useful when smoothing traffic, but replacing the existing VJBlog fixed
window would change which request sequences are accepted. The current runtime
therefore borrows the clear atomic state transition while retaining fixed
windows for behavioral parity. A token bucket may be considered as a separately
versioned application policy, not as a transparent runtime rewrite.

Sources: [Rust `HashMap` security and implementation notes](https://doc.rust-lang.org/std/collections/struct.HashMap.html), [Go rate limiter source and token-bucket contract](https://go.googlesource.com/time/+/refs/heads/master/rate/rate.go).

## Verification and limits

Unit tests cover the exact allowance boundary, non-incrementing rejection,
window expiry, policy changes, and the key-capacity bound. The ordinary
`vj run vjblog/api.vj` TCP process test sends requests from one real peer and
checks successful requests through the configured limit, then validates the
429 status, JSON error code, and retry header. The same product test covers
security headers, request-ID propagation, Origin rejection, and configured
CORS preflight.

These are correctness tests only. They establish no throughput, latency, CPU,
memory, or startup improvement. The implementation still lacks distributed
coordination and trusted-proxy support, and the VJBlog API still lacks complete
request logging, transport body-limit error conversion, handler-failure error
mapping, and JSON not-found behavior.
