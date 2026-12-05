# Cryptography Runtime Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.

Date: 2026-09-28
Status: Synchronous primitives and bounded asynchronous bcrypt are implemented and tested through ordinary `vj run`; VJBlog authentication migration remains incomplete
Scope: Ed25519 JWT keys, secure random values, SHA-256 token digests, base64url, and bcrypt verification

## Boundary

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

## Current boundary

VJ owns JWT structure, claims, token policy, and HTTP error mapping. The host
owns validated Ed25519 key objects and bounded OS randomness. Synchronous
hash/signature operations use the interpreter callback; bcrypt runs through
the shared bounded host-service worker pool. Key capabilities are process
local, capped at 1,024, and are trusted-code handles rather than a sandbox.
The bcrypt cost ceiling is 16; worker parallelism is capped at four and by
available CPU parallelism. Cancellation suppresses completion delivery but
does not interrupt an active password check.

The VJBlog authentication routes currently use the replacement primitives.
The process fixture covers ordinary credential checks; production key
rotation, refresh/replay equivalence, and performance are outside this
primitive-boundary record.

## Sources

- [Rust ring Ed25519 key-pair API](https://docs.rs/ring/latest/ring/signature/struct.Ed25519KeyPair.html)
- [Rust ring signature API](https://docs.rs/ring/latest/ring/signature/)
- [Rust ring SHA-256](https://docs.rs/ring/latest/ring/digest/static.SHA256.html)
- [Rust ring operating-system random source](https://docs.rs/ring/latest/ring/rand/struct.SystemRandom.html)
- [Go standard Ed25519 package](https://pkg.go.dev/crypto/ed25519)
- [Rust bcrypt verification API](https://docs.rs/bcrypt/latest/bcrypt/fn.verify.html)
- [Rust bcrypt parsed hash cost](https://docs.rs/bcrypt/latest/bcrypt/struct.HashParts.html)
- [Tokio blocking task and CPU-bound concurrency guidance](https://docs.rs/tokio/latest/tokio/task/fn.spawn_blocking.html)
