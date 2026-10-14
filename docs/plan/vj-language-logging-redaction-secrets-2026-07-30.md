# VJ Logging Redaction and Secret Handling

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-016.3`  
**Status:** Contract defined on top of `VJLANG-LT-016.1` and
`VJLANG-LT-016.2`. Product examples and deterministic test output remain
`VJLANG-LT-016.4`–`016.5`.

## Scope

This contract locks how secret-bearing values are classified and redacted
before a log sink writes a record. It does not ship `std.log`, does not add a
secrets vault, and does not claim cryptographic erasure of process memory.

## Product decision

Redaction is **explicit and field-oriented**, applied **before sink write**:

1. Structured `fields` keys that match the secret key set are replaced.
2. Free-text `message` strings are not auto-scanned for password-shaped
   substrings in this wave (too brittle and false-positive prone).
3. Callers remain responsible for not putting secrets into `message`.
4. There is no silent global “redact everything that looks like a token”
   heuristic as the foundation default.

## Secret key set (case-insensitive field names)

A field key is secret-bearing when its final path segment, compared
case-insensitively, equals one of:

| Key | Examples / notes |
|---|---|
| `password` | `password`, `adminPassword` final segment still matches only exact `password` — see matching rule |
| `passwd` | legacy alias |
| `secret` | generic secret material |
| `token` | API/session tokens |
| `accessToken` | camelCase access tokens |
| `refreshToken` | refresh tokens |
| `authorization` | header-shaped credentials |
| `apiKey` | API keys |
| `privateKey` | asymmetric private keys |
| `clientSecret` | OAuth client secrets |
| `cookie` | raw Cookie header material |
| `setCookie` | Set-Cookie header material |

Matching rule:

1. Keys are matched on the **leaf name** after `.` path segments in nested
   objects (`user.password` → leaf `password`).
2. Matching is case-insensitive (`Password` ≡ `password`).
3. Substring matches inside longer identifiers are **not** enough
   (`passwordHash` is not automatically secret unless listed). Products that
   store digests under non-secret names must choose names deliberately.
4. Arrays of objects apply the same leaf rule per element object.

Future `std.log` may allow an additive allow/deny list; the table above is the
**minimum denylist** that first-party sinks must honor once structured logging
ships.

## Redaction representation

| Concern | Rule |
|---|---|
| Replacement value | Exact string `[REDACTED]` |
| Type after redaction | Always string in the emitted record for that key |
| Nested objects | Redact matching leaves; preserve non-secret siblings |
| Missing keys | No action |
| `null` secret fields | Still emit `[REDACTED]` if the key is present |
| Empty string secrets | Still emit `[REDACTED]` |

Records must not include both the cleartext and the redacted form under
alias keys for the same secret.

## When redaction runs

1. After context merge into `fields`, before formatter + sink write
   (`VJLANG-LT-016.2`).
2. Console, file, rotating-file, and callback sinks all see the redacted
   record. Callback test sinks must not receive a parallel cleartext channel
   unless a future debug API is explicitly opted into and documented as unsafe.
3. Null sink still “accepts” redacted records (discard after redaction is fine).
4. `print` / `println` / `eprint` are outside this contract; they never claim
   redaction.

## Configuration and environment

1. `std.env` values used only to configure logger level/path are not
   automatically logged.
2. If a product copies env values into `fields`, the secret key set applies.
3. Loading secrets from files via `std.fs.read` into config objects does not
   redact the file on disk; redaction applies only to log emission
   (`VJLANG-LT-015` configuration boundary).
4. Express/basic-auth password comparisons must not log the presented or
   expected password fields.

## Error and correlation interaction

1. `causeMessage` / thrown string payloads are **not** auto-redacted. Callers
   must avoid embedding secrets in error messages.
2. `correlationId` is never secret by default and must not be redacted.
3. IOError `domain` / `code` / `operation` are never secret by default.

## Rejected alternatives

1. Regex-scanning every message for JWT/credit-card shapes as the only control.
2. Claiming secure memory wipe of redacted values.
3. Logging cleartext “for debug” on console while redacting only files, as a
   default.
4. Encrypting log files as a substitute for field redaction.
5. Putting redaction ownership in `std.env` or `std.fs` instead of logging.

## Relationship to adjacent owners

- Levels/fields/context: `VJLANG-LT-016.1`
- Sinks/ownership: `VJLANG-LT-016.2`
- Product examples: `VJLANG-LT-016.4`
- Deterministic tests: `VJLANG-LT-016.5`
- Config ingress (no secret vault): `VJLANG-LT-015.1`

## Verification

`scripts/checks/language/check_vj_logging_redaction_secrets_contract.py` verifies the secret
key set, `[REDACTED]` representation, pre-sink timing, and rejected
alternatives.
