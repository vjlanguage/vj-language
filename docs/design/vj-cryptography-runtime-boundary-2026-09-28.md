# Cryptography Runtime Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Synchronous primitives and bounded asynchronous bcrypt are implemented and tested through ordinary `vj run`; VJBlog authentication migration remains incomplete
Scope: Ed25519 JWT keys, secure random values, SHA-256 token digests, base64url, and bcrypt verification

## Workload requirements

The VJBlog authentication control requires Ed25519 key generation, signing,
verification, SHA-256 refresh-token digests, UUID and opaque-token generation,
JWT base64url encoding, and bcrypt password verification. The current VJ
authentication modules call a missing legacy `std.crypto` surface that mixes
these operations behind token-specific functions. That surface is evidence of
required behavior, not the API to reproduce.

## Selected boundary

VJ owns JWT structure and policy: header and claim construction, base64url
segments, issuer/audience/time validation, key rotation windows, principal
validation, and the mapping of invalid credentials to HTTP responses.
The host owns cryptographic primitives and key material:

- `std.crypto.loadSigningKey(seedHex, publicKeyHex)` validates the pair and
  returns a process-local signing capability.
- `std.crypto.loadVerificationKey(publicKeyHex)` validates and returns a
  process-local verification capability.
- `std.crypto.signEd25519(key, message)` returns a base64url signature.
- `std.crypto.verifyEd25519(key, message, signature)` returns false for an
  invalid signature or malformed signature encoding.
- `std.crypto.randomToken(byteCount)` returns base64url-encoded secure random
  bytes; `std.crypto.uuid()` returns an RFC 4122 version-4 UUID.
- `std.crypto.base64UrlEncode(value)` and `base64UrlDecode(value)` provide
  unpadded base64url conversion for UTF-8 text; invalid or non-UTF-8 decoded
  data returns `null`.
- `std.crypto.sha256Hex(message)` returns the lowercase hexadecimal SHA-256
  digest.
- `std.crypto.bcryptVerify(password, hash)` returns `Task<bool>`. A malformed
  stored hash produces false, matching the authentication contract.

VJ receives no raw signature bytes or untyped binary values. Encoded key
strings cross the boundary during configuration; the host validates them and
keeps Ed25519 objects in a process-owned registry. A capability carries a
random positive integer ID checked against that registry on every use. IDs
from another process and fabricated IDs fail. The current language does not
have private record fields, so an application holding a key capability can
copy its ID; this is a trusted-code capability boundary, not a sandbox.
The registry is destroyed with the process host. At most 1,024 key capabilities
can be registered by one process.

Randomness failures and invalid key imports are explicit failures. The host
never substitutes a weaker generator or silently accepts a mismatched public
key. Untrusted signature encodings are normal verification failures, not
process failures. JWT semantics stay in VJ rather than being reimplemented in
the host.

## CPU scheduling and ownership

Ed25519 signing and verification, SHA-256, and bounded random-token generation
run synchronously because their work is short and bounded. Random-token
requests have a fixed maximum byte count.

Bcrypt is deliberately asynchronous. The replacement interpreter has one
owner for VJ state; a synchronous bcrypt call there would stop every other
request while performing a deliberately expensive password check. The host
service runtime accepts password checks through its bounded command bridge,
runs them on Tokio's blocking pool, and returns only an owned boolean or failure event. The
worker count is capped at four and also bounded by available parallelism; the
service command channel and supervised-task set each remain capped at 128.
Hashes with costs above 16 are rejected as invalid credentials before CPU work,
covering the application's current cost 12 and test cost 4 while bounding a
corrupted stored hash. Queue saturation is reported as overload; it must not
grow an unbounded backlog or silently run bcrypt inline.

The host owns every key object and password task. VJ tasks own only their
completion state. Cancellation suppresses delivery to a cancelled VJ task;
it does not promise to interrupt an active bcrypt computation. Shutdown stops
new submissions, drains or aborts queued work under the runtime's selected
shutdown policy, and joins the owner before destroying keys.

## Mature implementation comparison

Rust's `ring` provides Ed25519 signing and verification, SHA-256, and an
operating-system-backed `SystemRandom`. Its key-pair constructor accepting a
seed and public key verifies they are consistent. The API keeps algorithm
choices explicit instead of accepting an arbitrary hash/signature
combination. Go's standard `crypto/ed25519` likewise fixes key and signature
sizes and separates signing from verification. VJ adopts these narrow,
validated primitive boundaries rather than implementing cryptographic
algorithms or exposing algorithm-agility knobs to application code.

Rust's `bcrypt::verify` is synchronous. Tokio documents `spawn_blocking` for
blocking calls and recommends a semaphore or another concurrency limiter for
CPU-bound work because its blocking pool can otherwise expand to a high limit.
VJ adopts that pool with explicit permits and an application-appropriate cost
ceiling. The current bcrypt.js API divides
asynchronous work into chunks and yields through the JavaScript event queue.
That cooperative strategy protects a JavaScript event loop, but VJ's selected
single-owner interpreter cannot yield in the middle of a host function.
Therefore VJ submits bcrypt to a bounded host worker and resumes the VJ task
when the result is ready. The CPU cost remains part of the real login workload;
offloading changes scheduling, not the amount of password-hash work.

## Rejected designs

- Porting the missing legacy `std.crypto` module would retain JWT policy and
  generic native handles inside an unstable old ABI.
- Parsing signing keys and public keys for every HTTP request would repeat
  validation and key construction on the hot path. Validated process-local
  key capabilities are created during configuration.
- Running bcrypt synchronously on the interpreter owner would block unrelated
  requests. An unbounded task queue would only move the overload into memory.
- Returning random bytes, signatures, or secret keys as VJ arrays would expose
  binary representation and force avoidable allocations and copies.
- Weak or deterministic random fallback behavior is rejected. If the operating
  system source fails, the operation fails.

## Migration and acceptance

1. **Implemented:** the host crypto ABI and VJ wrapper provide strict Ed25519
   seed/public-key validation, process-owned signing and verification
   capabilities, SHA-256, base64url, bounded OS-backed random tokens, and
   version 4 UUIDs. An RFC 8032 test vector passes through ordinary `vj run`;
   mismatched key pairs and unregistered capability IDs fail. Key-pair
   generation and persistence are deferred until configuration ownership is
   migrated.
2. **Implemented:** a bounded asynchronous bcrypt command uses the shared host
   service runtime. Ordinary `vj run` verifies correct and incorrect passwords,
   malformed hashes, and over-limit costs while an unrelated host task completes
   during verification. The process test exercises async scheduling; request-level
   concurrency and saturation tests remain part of application integration.
3. Replace VJBlog's token-specific host calls with VJ-owned JWT encoding,
   signature verification, claims, rotation, and typed key capabilities.
4. Move login, session, refresh, logout, and authorization onto typed database
   and HTTP boundaries. Verify token rotation, replay revocation, expiry,
   account-version invalidation, malformed tokens, malformed stored hashes,
   and storage failures against the Node control.
5. Remove the old crypto host calls and the Express authentication owner only
   after the replacement route group passes full contract tests.
6. Measure the same authentication workload on ordinary cold-source and
   validated-artifact `vj run` paths. Report login and protected-request
   metrics separately; this design claims no performance result.

## Sources

- [Rust ring Ed25519 key-pair API](https://docs.rs/ring/latest/ring/signature/struct.Ed25519KeyPair.html)
- [Rust ring signature API](https://docs.rs/ring/latest/ring/signature/)
- [Rust ring SHA-256](https://docs.rs/ring/latest/ring/digest/static.SHA256.html)
- [Rust ring operating-system random source](https://docs.rs/ring/latest/ring/rand/struct.SystemRandom.html)
- [Go standard Ed25519 package](https://pkg.go.dev/crypto/ed25519)
- [Rust bcrypt verification API](https://docs.rs/bcrypt/latest/bcrypt/fn.verify.html)
- [Rust bcrypt parsed hash cost](https://docs.rs/bcrypt/latest/bcrypt/struct.HashParts.html)
- [Tokio blocking task and CPU-bound concurrency guidance](https://docs.rs/tokio/latest/tokio/task/fn.spawn_blocking.html)
- [bcrypt.js async scheduling](https://github.com/dcodeIO/bcrypt.js/)
