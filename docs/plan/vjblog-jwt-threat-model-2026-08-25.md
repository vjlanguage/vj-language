# VJ Blog Bearer JWT Threat Model

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Scope:** React SPA, VJ Express JSON API, and the SSR compatibility entry
> during the session-to-Bearer-JWT migration.
>
> **Decision:** Access JWTs use EdDSA/Ed25519 and are sent only in an explicit
> `Authorization: Bearer` header. Refresh tokens are opaque, rotated, stored
> only by the Web Worker, and persisted server-side only as hashes.

## Threat and control matrix

| Threat | Control | Regression owner |
|---|---|---|
| XSS reads an access or refresh token | React never receives raw tokens; the Worker owns token memory; no localStorage, sessionStorage, URL, or ordinary React-state token storage | B5-T01 token-manager browser test; B6-T02 storage scan |
| Access-token replay after theft | Short access TTL; `jti`; server-side principal checks; password-change and account-disable invalidation | B3-T03 validation test; B6-T02 replay test |
| Refresh-token theft | Opaque high-entropy token; only a hash is stored; rotate on every use; reuse revokes the whole family | B2-T02 repository test; B3-T04 replay test |
| Signing-key theft | Keys are deployment-owned environment/secret inputs; private key is never logged or returned; production fails closed | B1-T02 config test; B1-T04 redaction test; B6-T02 secret scan |
| Clock skew causes premature expiry or indefinite validity | Bounded configured leeway; `exp` is mandatory; refresh TTL is bounded and independent | B1-T02 config test; B3-T03 expiry test |
| Authorization-header injection or malformed Bearer input | Parse one exact `Bearer <token>` scheme; reject duplicates, empty values, malformed tokens, and header-derived role data | B4-T01 guard test; B6-T02 malformed-header regression |
| Service-worker compromise | Worker is a narrow token owner, does not execute remote code, does not expose token APIs to page messages, and pins the API origin | B5-T01 worker message-boundary test; B6-T02 browser security test |
| Cross-origin deployment abuse | HTTPS outside localhost; exact configured Origin allowlist; explicit CORS methods/headers; no credentialed-cookie contract | B4-T02 origin/CORS test; B6-T04 Linux-container and macOS acceptance |
| Partial migration leaves a bypass | One shared auth service owns JWT/session interpretation; protected JSON routes reject legacy cookies after the migration cutover; SSR compatibility is explicit and bounded | B4-T01 route inventory; B5-T03 SSR parity; B6-T01 migration rehearsal |
| Algorithm/key confusion | EdDSA is the only first-party algorithm; `alg`, `kid`, issuer, audience, time claims, and signature are validated together | B1-T01 crypto status test; B3-T03 claim/key-selection test |
| Error or debug output leaks secrets | Stable public error classes; generic 5xx responses; token, password, key, and authorization values are redacted | B1-T04 log-capture test; B6-T02 security regression |

## Non-negotiable invariants

- No raw access JWT, refresh token, password, or private key appears in source,
  logs, URLs, HTML, JSON error details, or persistent browser storage.
- A protected state-changing request requires a valid Bearer principal,
  explicit authorization, and a trusted origin boundary.
- A refresh replay revokes its token family; it never silently creates a new
  session.
- Production startup fails closed when signing configuration is missing or
  malformed.
- Legacy session cookies may exist only inside the documented migration/SSR
  compatibility boundary and never authorize the new JSON API after cutover.

## Review sign-off

- [x] Token transport, storage, replay, key, browser, origin, and migration
      threats each have a named control and regression owner.
- [x] Public errors are deliberately coarser than internal JWT validation
      statuses.
- [x] The Matrix remains the execution authority; this document does not mark
      future implementation tests as already passing.

