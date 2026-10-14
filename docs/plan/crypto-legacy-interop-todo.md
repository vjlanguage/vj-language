# Crypto Legacy Interop — TODO

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical supporting planning record.** This document preserves pre-C++20-convergence context and is not a current task-status, implementation-ownership, grammar-contract, product-priority, or release-scope authority. Use the current authoritative plans instead.

> Last updated: 2026-06-09
> Scope: C/C++ stdlib (`include/vj/crypto.hpp`, `crypto_mbedtls.c`, `crypto_jwt.c`, `crypto_third_party.c`).

## Decision (current milestone closure)

**Do not proactively expand the legacy algorithm surface** unless a concrete integration party (IdP, HSM, or compliance document) explicitly requires an algorithm.

| Principle | Description |
|------|------|
| Signing for new code | Prefer **Ed25519** (libsodium). |
| Symmetric encryption for new code | Prefer **XChaCha20-Poly1305** / **AES-256-GCM**. |
| Required legacy integration | Use the mbedTLS legacy layer: RS256, ES256, RSA-OAEP-SHA256, and HS256 JWT. |
| Enable only when integration requires it | OAEP-SHA1, PKCS#1 v1.5 **encryption**, and HS384/512 JWT (implemented and labeled legacy in the documentation). |

---

## Completed (this milestone)

- [x] HS256 JWT — sign / verify / claim validation (libsodium)
- [x] ES256 JWT + P-256 key import / signature verification (mbedTLS, local DER↔raw)
- [x] RSA-OAEP SHA-256 encryption/decryption (mbedTLS)
- [x] RSA / ES256 encrypted PKCS#8 PEM import tests
- [x] RSA-OAEP negative tests (wrong key, label mismatch, corrupted ciphertext)
- [x] JWT cross-interoperability: external RS256 vectors, `jwt.io` HS256, and OpenSSL ES256 verification
- [x] PS256 JWT + RSA-PSS sign/verify（mbedTLS）
- [x] ES384 JWT + P-384 ECDSA sign/verify（mbedTLS）
- [x] EdDSA JWT（Ed25519，RFC 8037）
- [x] Crypto selection guide (`docs/design/crypto-selection.md`)
- [x] Remove `psa_util.c` from `build.zig` (local ES256 DER↔raw conversion; link verification passed)
- [x] VJ stdlib binding (`stdlib/std/crypto.vj` + `vm_stdlib_crypto.c`)
- [x] **L-1** RSA-OAEP SHA-1 encryption/decryption (legacy interoperability)
- [x] **L-2** PKCS#1 v1.5 RSA encryption/decryption (legacy interoperability)
- [x] **L-5** JWT HS384 / HS512 sign / verify / validate
- [x] `zig build test-crypto` — 82/82 passed
- [x] `zig build test-cpp20-runtime -Dcpp20_runtime=true` — 125/125 passed

---

## Integration-driven items (implemented; use as needed)

| ID | Item | Status | Description |
|----|-----|------|------|
| L-1 | RSA-OAEP **SHA-1** | [x] | Use `vj_rsa_oaep_sha1_*` when the integration party specifies SHA-1 MGF1 in the OAEP parameters. |
| L-2 | PKCS#1 v1.5 **RSA encryption** | [x] | Use `vj_rsa_pkcs1_v15_*` only for systems that do not support OAEP; record the security risk. |
| L-3 | JWT **PS256** (RSA-PSS) | [x] | Complete. |
| L-4 | JWT **ES384** (P-384) | [x] | Complete. |
| L-5 | JWT **HS384 / HS512** | [x] | `vj_jwt_*_hs384` / `_hs512` |

**Explicitly out of scope unless compliance requires it**

- PKCS#1 v1.5 encryption as the default or recommended path.
- Bulk addition of legacy APIs for "algorithm completeness" without an integration requirement.

---

## Optional — proactive planning (new-code paths)

Ordered by priority and independent of legacy expansion.

| ID | Item | Rationale | Status |
|----|-----|------|------|
| N-1 | **EdDSA JWT** (`alg: EdDSA`, Ed25519, RFC 8037) | Consistent with “prefer Ed25519 for new code”; libsodium already provides the primitive. | [x] Complete |
| N-2 | **Crypto selection guide** (under `docs/design/` or linked from `crypto.h`) | Prevent new services from accidentally using RS256/HS256. | [x] Complete |
| N-3 | **VJ language stdlib binding** (`.vj` exposes JWT / OAEP / ES256 / Ed25519) | The C API exists but was not exposed by the runtime. | [x] Complete |
| N-4 | Evaluate whether `build.zig` can remove `psa_util.c` | ES256 no longer depends on psa_util DER↔raw conversion. | [x] Removed |
| N-5 | Keep `crypto.cpp` synchronized with C changes (`scripts/archive/refactor/convert_crypto_to_cpp.py`) | C++20 path consistency. | [x] Verified |

---

## Capability boundary (documented; not a bug)

Current production combination (libsodium + mbedTLS):

```
New-code signing  Ed25519
Legacy signing    RS256, PS256, ES256, ES384
JWT            EdDSA, RS256, PS256, HS256, HS384, HS512, ES256, ES384
RSA encryption    OAEP + SHA-256 (default); OAEP + SHA-1, PKCS#1 v1.5 (legacy interoperability only)
RSA signing       PKCS#1 v1.5 + SHA-256 (RS256); PSS + SHA-256 (PS256)
VJ language layer std/crypto (EdDSA JWT, HS256/384/512, RS256 verification, OAEP/OAEP-SHA1/PKCS1, sha256Hex)
```

---

## Related files

| File | Purpose |
|------|------|
| `include/vj/crypto.hpp` | Public API and backend notes |
| `src/stdlib/crypto_jwt.c` | JWT parsing / verification / claims |
| `src/stdlib/crypto_mbedtls.c` | RSA / ES256 / OAEP |
| `src/stdlib/crypto_third_party.c` | libsodium (Ed25519, HS256, and related algorithms) |
| `tests/stdlib/test_crypto.c` | Unit tests |
| `src/stdlib/vj_mbedtls_config.hpp` | mbedTLS feature switches |
