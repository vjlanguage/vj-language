# VJ Seeded versus Cryptographic Randomness Boundaries

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-017.3`  
**Status:** Contract defined on top of `VJLANG-LT-017.1`/`017.2`. Identifier
string formats remain `VJLANG-LT-017.4`. Deterministic/platform tests remain
`VJLANG-LT-017.5`.

## Scope

This contract locks which randomness sources are seeded and reproducible, which
are cryptographic and OS-backed, and which product uses are forbidden. It does
not ship new VJ exports in this define step beyond naming the required public
surfaces and rejecting category confusion.

## Inventory (honest baseline)

| Source | Class | Public today | Engine / notes |
|---|---|---|---|
| `std.math.seed` / `std.math.random` / `std.math.randomInt` | Seeded PRNG | **yes** (`std.math` exported) | Process-global `srand`/`rand`; `[0,1)` via `RAND_MAX+1`; auto-seeds from `time(nullptr)` |
| `std.crypto.nanoid()` / `std.crypto.uuid()` | Cryptographic IDs | yes | modern-uuid over CSPRNG; no seed API |
| `std.crypto.randomBytes(length)` | Cryptographic bytes | **yes** (returns `Bytes`) | CSPRNG via libsodium `randombytes_buf` |
| C `vj_secure_random_*` | Cryptographic helpers | C API only | OS CSPRNG; not a VJ module |

## Definitions

### Seeded PRNG (non-cryptographic)

A process-global pseudo-random generator that:

1. Accepts an explicit integer `seed` for reproducible sequences.
2. May auto-seed from wall time when first used without `seed`.
3. Is suitable for games, Monte Carlo, fuzz shuffle, and deterministic tests.
4. Is **not** suitable for tokens, session IDs, keys, nonces, passwords, or
   lottery-style security decisions.

Public product surface (exported from `std.math`):

| API | Behavior |
|---|---|
| `seed(value: int)` | Sets the PRNG state; same seed → same subsequent sequence on the same platform libc |
| `random() -> float` | Uniform in `[0, 1)` |
| `randomInt(min: int, max: int) -> int` | Inclusive range; swaps if `min > max` |

Properties:

- One process-global stream (not per-handle generators in this wave).
- Cross-platform bit-identical streams are **not** promised (`rand` quality
  differs by libc). Deterministic tests pin seed + platform or assert
  statistical/range properties only (`017.5`).
- Seeding after other modules have consumed auto-seeded draws is racy; tests
  that need reproducibility must `seed` before first draw.

### Cryptographic randomness (CSPRNG)

OS/libsodium-backed entropy that:

1. Has **no** public seed / reseed API (no VJ-facing seed for CSPRNG).
2. Must fail closed when the OS source is unavailable (implementation detail of
   C helpers; VJ wrappers must not silently fall back to `rand()`).
3. Is required for security-sensitive values.

Public product surfaces:

| API | Status | Use |
|---|---|---|
| `std.crypto.uuid()` | shipped | UUID v4 string |
| `std.crypto.nanoid()` | shipped | URL-safe NanoID |
| `std.crypto.randomBytes(length: int) -> any` | **shipped** (returns `Bytes`) | Raw entropy for tokens/nonces |

`vj_random_bytes` / `vj_secure_random_*` remain the C owners behind those
exports. Identifier serialization details (hex case, NanoID alphabet length)
are owned by `VJLANG-LT-017.4`.

## Forbidden uses

1. Using seeded `std.math` PRNG (or C `rand`) for session tokens, CSRF tokens,
   API keys, password salts, JWT secrets, lottery draws with money at stake, or
   UUID/NanoID substitutes.
2. Seeding or reseeding the cryptographic generator from VJ source.
3. Deriving “secure” IDs from `std.time.now` / `nowMs` alone.
4. Claiming docs-only `randomBytes` as shipped while `stdlib/std/crypto.vj`
   lacks the export.
5. Treating seeded PRNG cross-platform equality as a language guarantee.

## Rejected alternatives

1. A single unified `std.random` that mixes seedable and crypto APIs without
   a hard boundary.
2. Exposing `srand`/`rand` under `std.crypto`.
3. Per-isolate cryptographic seed injection for production apps.
4. Silent fallback from CSPRNG failure to libc `rand`.

## Relationship to adjacent owners

- Identifiers (`uuid` / `nanoid` string form): `VJLANG-LT-017.4`
- Deterministic tests / platform checks: `VJLANG-LT-017.5`
- Logging redaction of secrets: `VJLANG-LT-016.3`
- Product session tokens already use `std.crypto.nanoid()` (vjblog evidence)

## Verification

`scripts/checks/language/check_vj_randomness_boundaries_contract.py` verifies the two-class
split, shipped crypto ID exports, required missing PRNG/`randomBytes`
surfaces, and rejected alternatives.
