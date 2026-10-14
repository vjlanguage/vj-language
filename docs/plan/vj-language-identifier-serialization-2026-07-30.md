# VJ Identifier Generation and Serialization

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-017.4`  
**Status:** Contract defined on top of `VJLANG-LT-017.3`. Deterministic and
platform tests remain `VJLANG-LT-017.5`.

## Scope

This contract locks the public string forms of VJ identifiers produced by
`std.crypto.nanoid()` and `std.crypto.uuid()`. It does not add parse/validate
APIs, ULID/KSUID, or custom alphabets in this wave. Entropy ownership stays
with the cryptographic boundary from `017.3`.

## Public generators (authoritative)

| API | Kind | Engine | Serialization |
|---|---|---|---|
| `std.crypto.nanoid()` | NanoID | `modern-uuid` `muuid::nanoid::generate()` | 21-char URL-safe string |
| `std.crypto.uuid()` | UUID v4 | `modern-uuid` `muuid::uuid::generate_random()` | 36-char lowercase hyphenated |

C owners: `vj_nanoid_generate` / `vj_uuid_v4_generate` in
`src/stdlib/modern_uuid_bridge.cpp`, registered as `_crypto_nanoid` /
`_crypto_uuid`.

## NanoID serialization

1. **Length:** exactly `21` characters (ai/nanoid default).
2. **Alphabet:** the default URL-safe set  
   `useandom-26T198340PX75pxJACKVERYMINDBUSHWOLF_GQZbfghjklqvwyzrict`  
   (64 symbols: `A–Z`, `a–z`, `0–9`, `_`, `-`). No `/` or `+`.
3. **Encoding:** plain ASCII string; no braces, quotes, or whitespace.
4. **Entropy:** CSPRNG only; not seedable (`017.3`).
5. **Collision:** generators are thread-safe at the C++ library layer;
   products that need longer tokens may concatenate IDs (vjblog session
   tokens use two NanoIDs → 42 chars) rather than inventing a second alphabet.
6. Custom size/alphabet overloads are **out of scope** for the public
   `std.crypto.nanoid()` surface in this wave.

## UUID v4 serialization

1. **Version / variant:** RFC 9562 UUID version 4 (random), generated via
   `generate_random()`.
2. **Text form:** exactly 36 characters:  
   `xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx` where `x`/`y` are lowercase hex
   (`0-9a-f`), with fixed hyphens at positions 8, 13, 18, 23 (0-based).
3. **Case:** always lowercase (`muuid::uuid::lowercase`). Uppercase output is
   rejected as a product guarantee.
4. **Braces / URN:** not produced. No `{…}`, no `urn:uuid:` prefix.
5. **Binary / other versions:** no public VJ API for UUID bytes, NIL UUID, or
   v1/v7 generation in this wave.

## Serialization rules shared by both IDs

1. Return type is VJ `string` (NUL-terminated C string copied into the VM
   string heap). Failure to allocate returns empty / null per native failure
   path — not a fabricated identifier.
2. Identifiers are opaque product keys: do not encode wall-clock or host data
   into substitutes (`017.3` forbidden uses).
3. Logging may treat full IDs as correlators; secret-bearing tokens built from
   them remain subject to redaction policy (`016.3`) when products mark them
   secret.

## Rejected alternatives

1. Uppercase UUID as the default public form.
2. Base64url UUID without hyphens as the only shipped form.
3. Exposing seeded `math.random` IDs as `std.crypto` identifiers.
4. Shipping ULID/KSUID/Snowflake as required replacements in this wave.
5. Claiming parse/round-trip APIs (`parseUuid` / `parseNanoid`) while they are
   not exported from `stdlib/std/crypto.vj`.

## Relationship to adjacent owners

- Randomness class: `VJLANG-LT-017.3`
- Deterministic shape tests (length, alphabet charset, UUID regex): `017.5`
- Product session tokens: vjblog double-`nanoid()` evidence

## Verification

`scripts/checks/language/check_vj_identifier_serialization_contract.py` verifies NanoID length
and alphabet, UUID lowercase hyphenated form, C bridge ownership, and rejected
alternatives.
