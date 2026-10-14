# VJ Crypto Selection Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

> Default choices for new code; legacy algorithms are only for integrating with existing systems.

## Quick decision guide

| Scenario | Prefer | Avoid |
|------|------|------|
| Signing / identity tokens for new services | **Ed25519** or **EdDSA JWT** | RS256 or ES256 unless required by the IdP. |
| Symmetric encryption for new data | **XChaCha20-Poly1305** or **AES-256-GCM** | AES-CBC/ECB except for legacy interoperability. |
| Password storage | **Argon2id** (`vj_pwhash_argon2id`) | Bare SHA or a single MD5 pass. |
| Checksums / fingerprints | **SHA-256** / **SHA-512** | MD5 or SHA-1 except in non-security contexts. |
| Validating third-party JWTs | Select the API matching the issuer's `alg`. | Validate an RS256 token with HS256. |

## JWT

### New code (tokens issued by us)

```
Preferred: `vj_jwt_sign_eddsa` / `vj_jwt_validate_eddsa` (alg: EdDSA, Ed25519)
```

### Legacy interoperability (validating external tokens)

| `alg` | API |
|-------|-----|
| EdDSA | `vj_jwt_verify_eddsa` |
| HS256 | `vj_jwt_verify_hs256` |
| HS384 | `vj_jwt_verify_hs384` (legacy interoperability) |
| HS512 | `vj_jwt_verify_hs512` (legacy interoperability) |
| RS256 | `vj_jwt_verify_rs256` |
| PS256 | `vj_jwt_verify_ps256` |
| ES256 | `vj_jwt_verify_es256` |
| ES384 | `vj_jwt_verify_es384` |

Validate claims consistently with `vj_jwt_validate_*` plus `VjJwtValidationOptions`.

**Not recommended by default (available when required by an integration party):** ES512, RSA1_5, and similar algorithms. HS384/HS512, OAEP-SHA1, and PKCS#1 v1.5 encryption are implemented; see the legacy notes in `crypto.h`.

## Asymmetric encryption / signatures

| Use | New code | Legacy |
|------|--------|--------|
| Digital signatures | Ed25519 (`vj_ed25519_sign`) | RS256 / PS256 / ES256 / ES384 |
| RSA encryption | — | OAEP SHA-256 (default); OAEP SHA-1 and PKCS#1 v1.5 (interop only) |
| Key exchange | — | (No built-in ECDH; extend as needed.) |

## Symmetric encryption and KDF

- **AEAD**: `vj_aead_xchacha20poly1305_*` (libsodium) or `vj_aead_aes256gcm_*`
- **HMAC**: SHA-256/512 (libsodium); MD5/SHA-1/SHA-384 (mbedTLS, interoperability).
- **PBKDF2**: `vj_pbkdf2_hmac` (mbedTLS, PKCS#8, and related formats); use Argon2id for new storage.

## Backend responsibilities

- **libsodium**: random numbers, SHA-256/512, HMAC, HKDF, Argon2, Ed25519, EdDSA JWT, XChaCha, and AES-GCM.
- **mbedTLS**: SHA-384, legacy digest/HMAC, PBKDF2, AES-CBC/CTR, RSA, and ECDSA JWT.

See the header comments in `include/vj/crypto.hpp`.

## VJ language layer

The C API and `stdlib/std/crypto.vj` are wired into the VM (EdDSA JWT, HS256/384/512, RS256 verification, OAEP/OAEP-SHA1/PKCS1, and `sha256Hex`).
