# C++ cryptographic host boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: source host contracts are published and tested under B. Native
cryptographic execution, key capabilities, bcrypt worker dispatch, and full
application performance are not implemented or qualified by this checkpoint.

## Source boundary

All eleven current std.crypto exports keep their public signatures. SigningKey
and VerificationKey have distinct canonical declaration identities in
std.cryptoTypes and are re-exported by std.crypto. This removes the source cycle
that would result from an intrinsic importing its own public wrapper module.
Each intrinsic wrapper goes through the ordinary parser, static checker, module
graph, and checked IR. Module 14 owns stable host identities 58 through 68.
BoolTask is a normal checked Task constructor, not an untyped promise shortcut.
Private builtins are available only through their compiler-owned intrinsic owner.
No source spelling can grant host identity.

## Native implementation decision and pending gates

Use the bundled libsodium implementation directly for Ed25519, SHA-256, random
bytes, and strict unpadded base64url. Do not implement cryptographic algorithms in
VJ and do not retain a legacy runtime adapter. The
[libsodium signatures contract](https://doc.libsodium.org/public-key_cryptography/public-key_signatures)
provides seed-derived keypairs and detached signatures. Its stored secret key
includes the derived public key, avoiding repeated derivation on each signature.
The native host should validate a supplied public key against the seed-derived
keypair when loading, retain native key bytes once, and zeroize secrets at owner
teardown. Source values contain handles rather than secret bytes. Handle kind,
generation, and owning service must be validated at each use; record shape or
an integer alone is not authority.

[Libsodium helpers](https://doc.libsodium.org/helpers) supply length-aware hex and
base64 conversion. The host must require complete input consumption and the exact
unpadded URL-safe variant. Base64UrlDecode returns null for malformed encoding or
invalid UTF-8; embedded NUL in valid text is preserved. SHA-256 and signatures
consume exact UTF-8 byte lengths. Invalid signatures return false; invalid key
capabilities are host failures. Random-token count must be validated before
allocation. UUID construction sets the version and variant bits on OS-generated
random bytes.

Bcrypt verification must run in a bounded worker service, with detached owned
inputs and owner-thread Task settlement. The
[libuv work scheduling contract](https://docs.libuv.org/en/v1.x/threadpool.html)
separates worker execution from loop completion. VJ adopts that separation but
requires finite admission including undrained results. Expensive password work
must not block the HTTP owner or use a synchronous fake Task. Shutdown must drain
accepted work before worker resources and completion roots are destroyed.

These are implementation requirements, not claims of current runtime support.
Acceptance requires published vectors, seed/public mismatch rejection, malformed
hex/base64, tampered signatures, Unicode/NUL byte preservation, invalid/stale
handles, random-token bounds, bcrypt mismatch/malformed hashes, and actual source
execution under every strategy before application benchmarks.

## Source qualification checkpoint

B's frontend type-graph regression passes. It resolves both key declarations,
publishes their IR anchors, accepts each proper nominal identity, and rejects
cross-use despite identical token field shape. A public import fixture returns
42; it does not call cryptographic operations. Wrong parameters and private host
calls in unused functions fail before IR execution. The VJBlog static graph now
passes intrinsic.crypto resolution and stops at missing intrinsic.clock.
[Commands and outputs](../plan/evidence/cpp-crypto-source-contract-2026-09-30.json)
record this exact scope. All five complete-application performance results remain
Unknown. No Rust or Cargo files were edited or built.

## Native keypair checkpoint (2026-10-01)

The standalone C++ crypto primitive now directly initializes libsodium and
generates the current publicHex|seedAndPublicHex result. A noncopyable native
secret buffer uses sodium_memzero at scope exit. The final exported string is
intentional source-visible secret material under the existing contract; it is
not an opaque retained key capability. The primitive avoids an extra secret
hexadecimal temporary. Native qualification verifies seed-derived key equality,
detached signing over embedded NUL, and tamper rejection. Evidence:
`../plan/evidence/cpp-crypto-keypair-native-2026-10-01.json`.

Product dispatch and build integration are pending. Remaining operations, native
key capability storage, bounded bcrypt worker settlement, and all-five source
qualification remain incomplete. This does not fix the current application
module-14 dispatch failure yet and supports no application performance claim.

## Product keypair integration (2026-10-01)

Module 14 operation 68 now executes the native keypair primitive on the ordinary
C++ product path. It requires zero arguments and the published String result
identity. The temporary exported hex string is wiped by a scope owner after the
ValueStore copy, including failure exits. Other crypto operations fail explicitly.
Zig obtains headers from its target dependency prefix. CMake resolves a required
libsodium include/library pair using VJ_SODIUM_PREFIX or normal search paths, and
links the same provider for every strategy. B's build, source fixture (result 42),
and registered cpp-crypto-primitives ctest pass. Review found no actionable issue.

Evidence: `../plan/evidence/cpp-crypto-keypair-source-2026-10-01.json`. The complete
B application passes keypair generation and reaches unimplemented operation 59,
loading a VerificationKey. Native key capability ownership remains the next
implementation requirement. Five flag-selected source checks are running in
`../plan/evidence/cpp-crypto-keypair-five-source-2026-10-01.json`. No startup or
throughput comparison is established.

## Key capabilities and signatures (2026-10-01)

Operations 58 through 61 are implemented with direct libsodium execution. Key
loads consume exact 32-byte hexadecimal seed/public inputs; signing-key loading
derives the public key and rejects mismatch. Native resources hold the expanded
secret once, and secret buffers wipe on destruction. Compiler-validated nominal
key results use the program's checked record layout. Native attachment supplies
authority; fields alone do not. Every use checks value ownership, generation,
resource kind and concrete Ed25519KeyResource type. Invalid capabilities fail
host execution; invalid signatures return false. Signatures consume exact byte
lengths and use canonical unpadded base64url.

A review found that kind-only downcasting could permit a colliding native subclass
to trigger undefined behavior. The implementation now uses a checked concrete
cast and a regression for that collision. Re-review found no remaining issue.
Three B registered tests pass, including RFC8032 test vector 1, malformed hex,
seed/public mismatch and native ownership. Source signing/verification with an
embedded NUL returns 42; a forged key fails before subsequent output. Evidence:
`../plan/evidence/cpp-crypto-sign-verify-source-2026-10-01.json`.

The complete application now reaches database module 13 operation 46 (open).
Other crypto operations and bounded bcrypt workers remain incomplete. All-five
signature source qualification remains pending; all complete-app metrics Unknown.
