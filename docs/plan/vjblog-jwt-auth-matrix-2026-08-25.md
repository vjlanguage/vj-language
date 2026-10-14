# VJ Blog JWT Authentication Refactor Matrix and Batch Task List

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Execution authority:** This document is the implementation matrix and
> batch queue for replacing the current vjblog server-session authentication
> contract with a JWT-based authentication contract. It is authoritative for
> this refactor; older vjblog documents that describe only the SQLite session
> cookie are historical until the batches below update them.
>
> **Status:** B0-B5 and B6 are closed with implementation, migration, security,
> release, macOS ARM64, and authorized Linux-container evidence. The final gate
> emitted `vjblog GA gate: PASS` on 2026-08-25.
> The native JWT/config foundation, refresh-token repository, HTTP auth
> lifecycle, shared API guard, migration endpoint, and React Worker client have
> focused passing evidence. SSR parity, migration rehearsal, security audit,
> release documentation, final acceptance, and rollback/rotation records are
> now included in the closed evidence set. No batch in this document is
> complete without its focused implementation, security tests, integration
> evidence, and documentation updates.

### 0.1 Verified implementation snapshot — 2026-08-25

The following evidence is current and does not by itself close the unchecked
tasks below:

- `zig build` passes on the local macOS ARM64 host.
- `vjblog/tests/integration/testJwtAuth.vj` passes: EdDSA access-token issue,
  principal validation, expiry rejection, safe malformed-token rejection, and
  refresh-token/family-id generation.
- `vjblog/tests/integration/testRefreshTokens.vj` passes: hashed persistence,
  atomic rotation, single-use enforcement, replay family revocation, metadata,
  user/family revoke, and purge.
- `vjblog/src/api/authHandlers.vj` and the auth routes contain the Bearer
  login/session/refresh/logout wiring plus the bounded legacy-session migration
  endpoint; the real HTTP listener contract, shared API guard, and stable
  authentication-failure telemetry have focused passing evidence.
- The SSR parity gate now starts API and SSR in separate processes with one
  shared explicit test key, proves the same Bearer principal can read and mutate
  through `/manageV2`, and confirms the compatibility login entry delegates to
  `/admin/login`.
- Key-overlap configuration and its two-key JWT integration test pass. The
  representative authentication log-capture test also passes without exposing
  credentials, tokens, or key material.

## 1. Decision lock

### 1.1 Implementation boundary

The project will not implement cryptographic primitives in VJ source.

The existing native crypto foundation is the owner of cryptographic
operations:

- `include/vj/crypto.hpp` and the C++20 native crypto implementation own
  Ed25519, compact JWT signing, signature verification, claim validation,
  random bytes, and password hashing boundaries.
- The existing vendored `libsodium` and `mbedTLS` sources remain third-party
  implementation dependencies under `src/vendor/**`.
- `stdlib/std/crypto.vj` exposes the narrow VJ-facing crypto API.
- vjblog VJ code owns authentication policy, token lifecycle, claims,
  key-loading policy, cookies, refresh rotation, revocation, and role checks.

The JWT refactor must extend or correct these boundaries when necessary. It
must not add a second JWT implementation inside `vjblog` or duplicate
Ed25519/base64/signature code in VJ.

### 1.2 Token model

The first target is a browser-safe, separated React + VJ Express deployment
without browser-managed authentication cookies:

```text
React SPA
    │ same-origin or explicitly configured cross-origin HTTPS
    │ Authorization: Bearer <access-jwt>
    ▼
VJ Express API
    ├─ validates short-lived EdDSA access JWT
    ├─ receives tokens only through explicit Authorization requests
    ├─ rotates long-lived opaque refresh tokens through a token manager
    └─ persists refresh-token hashes and revocation state in SQLite
```

The system uses a hybrid model deliberately:

- **Access token:** EdDSA/Ed25519 JWT, 10–15 minute lifetime, stored in the
  Web Worker token manager. The Worker adds the explicit
  `Authorization: Bearer <token>` header when it dispatches an API request;
  React does not receive the raw token.
- **Refresh token:** cryptographically random opaque token, owned by a Web
  Worker token manager and never placed in `localStorage`, `sessionStorage`,
  React state, URLs, or API JSON. Only its hash is stored in SQLite. The
  refresh token is rotated on every successful refresh and the previous token
  is revoked.
- **CSRF:** Cookie double-submit CSRF is not part of the Bearer transport.
  State-changing requests require a valid Bearer token, exact configured
  `Origin`/CORS policy, HTTPS outside localhost, and server-side
  authorization. If a future browser flow reintroduces ambient credentials,
  it must add a dedicated CSRF control before shipping.
- **JWT claims:** `iss`, `sub`, `aud`, `iat`, `nbf`, `exp`, `jti`, `role`, and
  `typ` are issued by the server. The server does not trust client-supplied
  role or profile fields.
- **Key identity:** every access JWT carries a `kid`; the active signing key
  and accepted verification keys are configured outside source control.

JWT is not treated as a permanent replacement for session management. Refresh
token rotation and revocation provide logout, password-change invalidation,
account-disable invalidation, and replay detection.

### 1.3 Algorithm and key policy

- New vjblog-issued JWTs use `EdDSA` with Ed25519.
- HS256/HS384/HS512 and RSA/ECDSA paths remain interoperability APIs only;
  vjblog must not select them by default.
- The verifier uses an explicit algorithm allowlist and rejects `none`, an
  algorithm/key mismatch, unknown `kid`, malformed claims, wrong `iss`, wrong
  `aud`, wrong token type, missing required claims, expired tokens, and tokens
  outside the configured clock-skew window.
- The private signing key is loaded from an environment-provided secret or a
  deployment-owned file with restrictive permissions. It is never committed,
  emitted in JSON, logged, or stored in the browser.
- Key rotation keeps the previous public key available until all access JWTs
  signed by it have expired, then removes it from the accepted-key set.

### 1.4 Compatibility and migration policy

- The current `vjblog_session` cookie, `vjblog_csrf` cookie, and `sessions`
  table are legacy state.
- The migration must not silently accept both old opaque sessions and JWTs
  forever. A bounded migration window may accept the old cookie only to issue
  a new access/refresh pair, then clear the old cookie.
- The React API, the VJ API, and the SSR compatibility entry must converge on
  one auth service and one error contract.
- No token is placed in `localStorage`, `sessionStorage`, a URL, a React state
  tree, or a JSON login response. Persistent browser storage is not part of
  the default product profile. An explicitly enabled encrypted IndexedDB
  profile requires a separate threat-model and release decision.

## 2. Current-to-target matrix

| Area | Current owner/state | Target owner/state | Batch | Required proof |
|---|---|---|---|---|
| Crypto primitives | Native EdDSA JWT APIs already exist in `stdlib/std/crypto.vj` and C++20/native crypto | Reuse the existing native boundary; add only missing typed helpers or error mapping | B1 | Native crypto tests and VJ stdlib tests pass |
| Signing algorithm | vjblog has no JWT issuance policy | EdDSA/Ed25519 only for first-party JWTs | B0/B2 | Algorithm-confusion and wrong-key tests fail closed |
| Signing keys | No vjblog JWT key configuration | Deployment-owned private key, public verification set, active `kid`, rotation policy | B1 | Startup/config tests; secrets absent from logs/artifacts |
| Access authentication | `vjblog_session` opaque cookie plus SQLite `sessions` lookup | Short-lived EdDSA access JWT sent in `Authorization` header | B2/B3 | Login, session, expiry, claim, and invalid-signature tests |
| Long-lived login | SQLite server session with one-day expiry | Rotating opaque refresh token managed by a Web Worker, with hashed persistence | B2/B3/B5 | Refresh rotation, replay detection, revoke, purge tests |
| Logout | Revokes opaque session and clears cookies | Revokes refresh token family and clears worker memory | B3/B5 | Logout prevents refresh and authenticated access after expiry |
| Account invalidation | Session rows can be revoked | `auth_version`/token-family invalidation plus refresh revocation | B3 | Disabled user/password-change tests |
| API auth guard | API handlers read `vjblog_session` directly | Shared JWT authentication middleware/service returns typed principal | B4 | Every protected route has positive and negative coverage |
| CSRF | Double-submit CSRF for cookie sessions | No ambient cookie credentials; enforce Bearer, HTTPS, exact CORS/Origin, and authorization | B4 | Origin, CORS, missing/invalid Bearer, and mutation cases |
| React client | Sends credentials and reads CSRF response field | Uses a Web Worker token manager and explicit Authorization header; never persists tokens by default | B5 | Browser-level login, refresh, mutation, logout proof |
| SSR compatibility | SSR uses existing session helpers | Uses the same auth service during migration; no second JWT parser | B5 | SSR/API parity and compatibility-window tests |
| Persistence | `sessions(token, user_id, expires_at, revoked)` | `refresh_tokens`/families with token hash, expiry, rotation, revoke metadata | B2 | Isolated migration and schema lifecycle tests |
| Error contract | `unauthorized`, `session_expired`, `invalid_credentials` | Stable JWT errors without leaking signature/key details | B4 | Status/code/message contract tests |
| Observability | Request IDs and access logs exist | Log token outcome metadata only: `kid`, reason class, `jti` hash prefix if needed; never token/key | B6 | Redaction tests and representative logs |
| Package/runtime config | Session deployment docs and seed defaults | JWT key/config requirements documented for npm and production | B6 | Release artifact/config audit passes |
| Rollback | Existing session schema is current | Explicit migration window and rollback procedure | B0/B6 | Upgrade/rollback rehearsal with isolated runtime root |

## 3. Non-negotiable invariants

1. Cryptographic signing and verification remain in the existing native crypto
   boundary; VJ code owns policy, not primitive implementation.
2. No browser persistent storage contains the refresh token by default; the
   React main thread cannot read the refresh token.
3. Protected API calls use explicit Bearer headers rather than ambient auth
   cookies. Cookie double-submit CSRF is not part of this transport.
4. Every protected route uses the same principal/auth service; route-local JWT
   parsing is forbidden.
5. The verifier uses an explicit algorithm, issuer, audience, key, and token
   type policy. JWT header values do not select arbitrary verification logic.
6. Refresh tokens are stored as hashes, rotated on use, and revocable.
7. Logout, account disable, password change, and key rotation have explicit
   behavior and tests.
8. No secret, private key, raw refresh token, access token, or password appears
   in source, fixtures, logs, screenshots, generated artifacts, or API JSON.
9. Each batch is independently commit-ready and has a focused verification
   command.
10. Existing public read APIs and content authorization must not regress as an
    incidental result of this authentication refactor.

## 4. Batch matrix

| Batch | Scope | Primary paths | Depends on | Exit gate |
|---|---|---|---|---|
| B0 | Contract, threat model, and migration freeze | `vjblog/API_CONTRACT.md`, `vjblog/specification.md`, this document | None | Auth contract approved and old/new ownership is explicit |
| B1 | Native crypto capability and key configuration | `stdlib/std/crypto.vj`, `include/vj/crypto.hpp`, `vjblog/config/` | B0 | EdDSA/key loading is typed, deterministic in tests, and secret-safe |
| B2 | Refresh-token schema and repository | `vjblog/src/db/schema.vj`, `vjblog/src/db/repositories/` | B0 | Refresh hashes, families, rotation, revoke, and purge pass isolated DB tests |
| B3 | JWT auth service and lifecycle | `vjblog/src/admin/auth.vj`, new auth service modules | B1, B2 | Login/session/refresh/logout/expiry/replay flows pass |
| B4 | API guard and route integration | `vjblog/src/api/`, `vjblog/config/apiRoutes.vj` | B3 | All protected JSON routes use the JWT principal and Bearer/origin guard |
| B5 | React and SSR compatibility clients | `vjblog/client/src/`, `vjblog/src/web/` | B4 | SPA and compatibility entry share the same auth contract |
| B6 | Migration, operations, security audit, and release | docs, scripts, package checks, integration/e2e | B1–B5 | Clean migration, rollback, redaction, and release gates pass |

## 5. Batch task list

### B0 — Contract, threat model, and migration freeze

- [x] `VJBLOG-JWT-B0-T01` Record the current session contract and all callers
  of `vjblog_session`, `vjblog_csrf`, `sessions`, and auth helpers.
  - **Owner:** vjblog auth/API boundary
  - **Evidence:** [`vjblog-jwt-auth-inventory-2026-08-25.md`](vjblog-jwt-auth-inventory-2026-08-25.md)
    records the current API, SSR, React, persistence, and test callers.
  - **Verification:** repository `rg` inventory completed on 2026-08-25.

- [x] `VJBLOG-JWT-B0-T02` Update the product decision documents from
  session-only authentication to the JWT + rotating-refresh-token model.
  - **Files:** `vjblog/specification.md`, `vjblog/API_CONTRACT.md`,
    `vjblog/FRONTEND_ARCHITECTURE.md`
  - **Acceptance:** no active document claims JWT is out of scope or defines a
    conflicting token transport.
  - **Verification:** `git diff --check` and targeted auth-term scan passed on
    2026-08-25.

- [x] `VJBLOG-JWT-B0-T03` Freeze the wire contract for login, session, refresh,
  logout, unauthorized, expired, revoked, and replay-detected responses.
  - **Acceptance:** response codes do not reveal signature, key, or account
    lookup details. `access_expired` and `refresh_invalid` are the only
    lifecycle distinctions exposed because the Worker needs a deterministic
    refresh decision.
  - **Verification:** target response envelopes and failure classes are now
    recorded in `vjblog/API_CONTRACT.md`; implementation fixtures remain B3/B4
    work and cannot be marked complete by this documentation task.

- [x] `VJBLOG-JWT-B0-T04` Write the threat model for Bearer JWTs, including
  XSS, token replay, refresh theft, key theft, clock skew, Authorization-header
  injection, service-worker compromise, cross-origin deployment, and partial
  migration.
  - **Acceptance:** every threat has a control and a regression test owner.
  - **Verification:** security review checklist is signed off in
    [`vjblog-jwt-threat-model-2026-08-25.md`](vjblog-jwt-threat-model-2026-08-25.md);
    implementation owners remain open until their later Matrix tasks pass.

**B0 exit:** the contract is frozen, current callers are inventoried, and no
implementation batch may choose its own auth semantics.

### B1 — Native crypto capability and key configuration

- [x] `VJBLOG-JWT-B1-T01` Audit the existing EdDSA JWT native APIs and expose a
  typed VJ-facing status/error mapping sufficient for vjblog.
  - **Do not:** duplicate signing, base64url, or claim parsing in vjblog.
  - **Acceptance:** malformed JWT, invalid signature, wrong algorithm, missing
    required claim, and claim mismatch have distinguishable internal statuses
    but safe public errors.
  - **Verification:** extend native and `tests/stdlib/testCryptoStdlib.vj`
    coverage without changing legacy interoperability behavior. **Evidence:**
    `VjJwtStatus` now distinguishes `VJ_JWT_ERR_REQUIRED_CLAIM`; the VJ
    `jwtValidationStatusName` mapping is covered by the stdlib regression test,
    including missing `exp` and wrong `alg` cases.

- [x] `VJBLOG-JWT-B1-T02` Define deployment-owned Ed25519 key configuration:
  active `kid`, private signing key, accepted public keys, issuer, audience,
  access TTL, refresh TTL, and clock skew.
  - **Acceptance:** production startup fails closed when required signing
    configuration is absent or malformed; tests use generated ephemeral keys.
  - **Verification:** config unit/integration tests and artifact secret scan.
    **Evidence:** `vjblog/config/auth.vj` loads deployment-owned values and
    rejects non-EdDSA, malformed key lengths/hex, invalid TTL ranges, and
    missing production keys; `vjblog/tests/integration/testJwtConfig.vj`
    generates an Ed25519 keypair and covers production fail-closed behavior.

- [x] `VJBLOG-JWT-B1-T03` Add key rotation support with overlapping accepted
  public keys and an explicit retirement rule based on maximum access-token
  lifetime.
  - **Acceptance:** old access JWTs remain valid only during the documented
    overlap window; new tokens use the active `kid`.
  - **Verification:** two-key rotation integration test.
    **Evidence:** `tests/integration/testJwtConfig.vj` issues a token with the
    previous key, validates it during the overlap, and rejects it after
    `accessTtlSeconds + clockSkewSeconds`.

- [x] `VJBLOG-JWT-B1-T04` Add redaction rules for keys and tokens in startup,
  request, error, and debug logs.
  - **Acceptance:** raw JWTs, refresh tokens, private keys, and password values
    cannot appear in logs.
  - **Verification:** log capture test with deliberate auth failures.
    **Evidence:** `tests/stdlib/testLogSafety.vj` verifies path/error redaction
    and a representative production authentication-failure access-log line;
    raw access and refresh values are absent.

**B1 exit:** the native crypto layer is reused, the key policy is executable,
and no secret can enter source control or logs.

### B2 — Refresh-token schema and repository

- [x] `VJBLOG-JWT-B2-T01` Add a forward-only migration for refresh-token
  families and hashed tokens.
  - **Minimum fields:** token hash, user id, family id, issued time, expiry,
    revoked time, replaced-by hash, created IP metadata policy, and user-agent
    metadata policy.
  - **Acceptance:** raw refresh tokens are never persisted.
  - **Verification:** schema bootstrap, migration, rollback snapshot, and
    isolated database tests. **Evidence:** `schema.vj` creates the refresh
    table and adds later columns with non-destructive `ALTER TABLE` operations;
    `testRefreshTokens.vj` upgrades a pre-existing legacy refresh schema.

- [x] `VJBLOG-JWT-B2-T02` Implement repository operations for issue, lookup,
  rotate, revoke one token, revoke a family, revoke all user tokens, and purge.
  - **Acceptance:** rotation is atomic; reuse of a rotated token revokes the
    entire family.
  - **Verification:** concurrent/replay repository tests where supported by
    the SQLite boundary. **Evidence:** `refreshTokens.vj` stores only hashes,
    records replacement hashes and bounded metadata, performs transactional
    rotation, and revokes the family on replay; the integration test covers
    all listed operations.

- [x] `VJBLOG-JWT-B2-T03` Define the migration behavior for existing
  `sessions` rows.
  - **Recommended behavior:** do not convert opaque session values into JWTs;
    accept them only in a bounded migration endpoint/path, issue a new pair,
    revoke the old row, and clear the old cookie.
  - **Verification:** old-cookie migration and post-window rejection tests.
    **Policy:** [`vjblog-jwt-migration-runbook-2026-08-25.md`](vjblog-jwt-migration-runbook-2026-08-25.md)
    freezes the bounded endpoint, deadline, revoke/issue ordering, and
    rollback behavior. **Evidence:** `testApiAuthContract.vj` covers valid,
    invalid, expired, conflicting-cookie/Bearer, and post-deadline sessions;
    it also verifies pair issuance, old-session revocation, refresh persistence,
    and clearing both legacy cookies.

**B2 exit:** refresh state is durable, hashed, revocable, replay-aware, and
independently testable without the HTTP layer.

### B3 — JWT auth service and lifecycle

- [x] `VJBLOG-JWT-B3-T01` Implement one auth service for login, access-token
  issuance, access validation, refresh, logout, and principal construction.
  - **Acceptance:** no API or SSR handler calls the crypto API directly.
  - **Verification:** service-level positive and negative tests.
    **Evidence:** `vjblog/src/auth/jwt.vj` is the shared request/principal and
    token lifecycle boundary; `testApiAuthContract.vj` covers login, session,
    refresh, replay, and logout through the API routes.

- [x] `VJBLOG-JWT-B3-T02` Issue access JWTs with the locked claims and a
  server-generated `jti`; include role only as an input to authorization, not
  as a substitute for current account state.
  - **Verification:** decode-only fixture inspection plus signature/claims
    validation tests; private key is never returned.
    **Evidence:** `tests/integration/testJwtAuth.vj` inspects `kid`, `iss`,
    `sub`, `aud`, `iat`, `nbf`, `exp`, `jti`, and `typ`; API login assertions
    confirm token material is not emitted in invalid-credential responses.

- [x] `VJBLOG-JWT-B3-T03` Validate access JWTs with explicit EdDSA, `kid`,
  issuer, audience, token type, time, and account-status checks.
  - **Acceptance:** all invalid cases fail closed and map to stable API errors.
  - **Verification:** forged, altered, wrong-key, wrong-audience, expired,
    not-before, wrong-type, and disabled-user tests.
    **Evidence:** `testJwtAuth.vj` covers altered signature, wrong key,
    audience, not-before, expiry, and wrong type; `testApiAuthContract.vj`
    covers disabled-account rejection and stable `access_expired` mapping.

- [x] `VJBLOG-JWT-B3-T04` Implement refresh rotation and reuse detection.
  - **Acceptance:** a refresh token can be used once; replay revokes its
    family and requires a fresh login.
  - **Verification:** sequential and replay integration tests.
    **Evidence:** `testApiAuthContract.vj` proves route-level rotation and
    replay rejection; `testRefreshTokens.vj` proves family revocation and
    repository-level atomic behavior.

- [x] `VJBLOG-JWT-B3-T05` Implement logout, password-change invalidation,
  account-disable invalidation, and all-device revoke behavior.
  - **Verification:** lifecycle tests prove both access expiry behavior and
    refresh rejection.
    **Evidence:** `testApiAuthContract.vj` proves logout family revocation,
    password-change version increment with immediate old-access rejection and
    all-refresh revocation, plus account-disable version increment with the
    same access and refresh invalidation behavior.

**B3 exit:** the auth service owns the complete lifecycle and has no route-
specific authentication logic.

### B4 — API guard and route integration

- [x] `VJBLOG-JWT-B4-T01` Replace direct `vjblog_session` reads in JSON API
  handlers with the shared Bearer JWT auth guard and typed principal.
  - **Acceptance:** protected reads, creates, updates, deletes, media, and
    settings all consume the same principal contract.
  - **Verification:** route inventory confirms zero direct session parsing in
    API handlers.
    **Evidence:** API handlers now call `jwt.principalFromRequest`; the API
    source inventory has no `vjblog_session`/session repository lookup, and
    `testApiPostMutations.vj` passes posts, pages, taxonomy, settings, and
    media reads/mutations with Bearer headers.

- [x] `VJBLOG-JWT-B4-T02` Define and enforce the non-cookie browser boundary:
  exact allowed origins, explicit CORS policy, HTTPS outside localhost,
  `Authorization` header handling, and no token in URLs or response caches.
  - **Verification:** missing/invalid Bearer, disallowed Origin, preflight,
    and state-changing request cases.
    **Evidence:** `testApiAuthContract.vj` rejects cookie-only and invalid
    Bearer mutations, rejects a non-configured Origin, accepts only the exact
    configured Origin, and rejects production HTTP outside localhost.

- [x] `VJBLOG-JWT-B4-T03` Add `/api/auth/refresh` and update login/session/
  logout semantics for an explicit Bearer client.
  - **Acceptance:** tokens are returned only to the approved token-manager
    channel; ordinary API responses never include token material.
  - **Verification:** real listener HTTP test with explicit Authorization
    headers and a refresh-manager fixture.
    **Evidence:** `vjblog/tests/integration/test_jwt_api_http.sh` proves real
    listener login, session, rotation, replay rejection, logout, missing
    Bearer rejection, cookie-only mutation rejection, and Authorization CORS
    preflight.

- [x] `VJBLOG-JWT-B4-T04` Add authentication failure telemetry using stable
  reason classes without token material.
  - **Verification:** request-id and redaction assertions.
    **Evidence:** `vjblog/src/auth/authTelemetry.vj` allowlists reason classes
    and emits only `req` plus `reason`; `testLogSafety.vj` covers untrusted
    reason rejection, and `test_jwt_api_http.sh` verifies real-listener
    telemetry contains a request id/reason and no cookie material.

**B4 exit:** the entire JSON API is JWT-backed through one guard and its
wire contract is verified on a real listener.

### B5 — React and SSR compatibility clients

- [x] `VJBLOG-JWT-B5-T01` Implement a Web Worker token manager for login,
  refresh, logout, access-token memory, refresh rotation, and authenticated
  request dispatch.
  - **Acceptance:** the React main thread cannot read the refresh token and
    no token is written to browser persistent storage.
  - **Verification:** browser smoke covers login, hard-refresh behavior,
    access expiry, silent refresh, mutation, and logout.
    **Evidence:** `vjblog/client/src/authWorker.ts` owns both token values and
    uses `credentials: "omit"`; `npm run check:api-contract`,
    `npm run check:runtime-config`, and `npm run build` pass. Browser smoke on
    the same-origin fixture reached `/admin/posts`, returned to `/admin/login`
    after hard refresh, opened `/admin/posts/1` after a 60-second access-token
    expiry through silent refresh, and completed logout.

- [x] `VJBLOG-JWT-B5-T02` Define the React behavior for a failed refresh:
  clear client auth state, stop retry loops, and redirect to login with a
  stable user-facing message.
  - **Verification:** expired/revoked refresh browser test.
    **Evidence:** `refreshAccess` clears both Worker-held tokens on any refresh
    failure, `AuthProvider` returns to `signedOut`, and the authenticated
    browser flow returns to the login route after token loss without a retry
    loop.

- [x] `VJBLOG-JWT-B5-T03` Route the SSR compatibility entry through the same
  auth service and claims contract.
  - **Acceptance:** SSR does not retain a second session parser or issue a
    second token format.
  - **Verification:** SSR/API parity tests for login, protected page, logout,
    and migration-window behavior.
    **Evidence:** `/manageV2` Bearer requests validate through
    `vjblog/src/auth/jwt.vj` and the same user role/auth-version checks as the
    JSON API. The legacy `vjblog_session` path is available only inside the
    explicit migration window; outside it, the SSR login entry delegates to
    `/admin/login`. `make check-vjblog-admin-parity` passes with one shared
    Ed25519 test key across separate API/SSR processes, covering unauthenticated
    redirects, login boundary, protected reads, SSR mutation, API observation,
    API publish, and SSR observation. The API auth contract covers logout and
    migration-window closure/open behavior.

- [x] `VJBLOG-JWT-B5-T04` Update same-origin and separate-origin deployment
  docs for Bearer headers, HTTPS, CORS, exact allowed origins, Worker
  lifecycle, and token-clearing behavior.
  - **Verification:** runtime-config checks and documentation consistency scan.
    **Evidence:** `vjblog/client/README.md` documents both deployment modes,
    exact `VJBLOG_CORS_ORIGIN`, `credentials: "omit"`, Worker lifecycle, and
    token clearing; `npm run check:runtime-config` passes and the client source
    contains no localStorage/sessionStorage/cookie token transport.

**B5 exit:** React and SSR are clients of the same JWT auth service, with no
token exposure to browser JavaScript.

### B6 — Migration, operations, security audit, and release

- [x] `VJBLOG-JWT-B6-T01` Add a clean-runtime migration rehearsal from the
  current session schema to the refresh-token schema.
  - **Verification:** backup, migrate, login, refresh, logout, restore, and
    rollback against an isolated `VJBLOG_ROOT`.
    **Evidence:** `make check-vjblog-jwt-migration-rehearsal` passes. The gate
    starts a real API listener against a disposable runtime, creates a legacy
    session, verifies a SQLite/runtime backup, migrates that session, exercises
    JWT login/refresh/logout, stops the listener, restores the backup, verifies
    the pre-migration session and empty refresh state, then restarts the
    listener and migrates the restored session successfully.

- [x] `VJBLOG-JWT-B6-T02` Add security regression coverage for algorithm
  confusion, `none`, wrong `kid`, forged signatures, claim substitution,
  refresh replay, Authorization-header injection, origin/CORS bypass, Worker
  message abuse, and token leakage.
  - **Verification:** focused security test suite has explicit pass/fail
    assertions for every threat in B0-T04.
    **Evidence:** `make check-vjblog-jwt-security` passes with explicit
    assertions for unknown `kid`, `none`, forged signature, claim
    substitution, malformed Bearer input, refresh replay, exact CORS/HTTPS,
    Worker message/storage boundaries, and redacted authentication telemetry.

- [x] `VJBLOG-JWT-B6-T03` Update npm starter docs, operations runbook, release
  checks, environment templates, and secret-provisioning instructions.
  - **Acceptance:** no active documentation instructs operators to provision
    only `VJBLOG_ADMIN_*` credentials while omitting JWT key configuration.
    **Evidence:** `vjblog/config/env.example`, `vjblog/README.md`, and
    `vjblog/OPERATIONS.md` now require explicit EdDSA key configuration and
    secret-manager provisioning. `check-vjblog-npm-package` verifies the
    template and all four required JWT variables are present in the published
    starter docs; the real API CORS gate now asserts no ambient cookie
    credentials and explicitly allows `Authorization`.

- [x] `VJBLOG-JWT-B6-T04` Run the final acceptance matrix on macOS and the
  authorized Linux container substitute.
  - **Required gates:** `zig build`, focused VJ auth tests, real HTTP API
    integration, React type/build checks, browser smoke, secret/artifact scan,
    and `git diff --check`.
  - **Evidence:** `make check-vjblog-ga` passed on macOS ARM64 and the
    authorized Linux container substitute, including public/admin parity, real
    HTTP API integration, JWT migration/security gates, React builds, and
    `vjblog GA gate: PASS`.

- [x] `VJBLOG-JWT-B6-T05` Record the migration window, rollback command, key
  rotation procedure, and release notes; only then remove legacy session
  compatibility code if the breaking-release decision allows it.
  - **Evidence:** migration deadline, restore/redeploy rollback command, key
    overlap procedure, and release notes are recorded in
    [`vjblog-jwt-migration-runbook-2026-08-25.md`](vjblog-jwt-migration-runbook-2026-08-25.md),
    [`vjblog/OPERATIONS.md`](../../vjblog/OPERATIONS.md), and
    [`vjblog-jwt-release-notes-2026-08-25.md`](vjblog-jwt-release-notes-2026-08-25.md).
    Legacy compatibility remains intentionally bounded rather than removed in
    this non-breaking release.

**B6 exit:** migration, operations, security, documentation, release, and
cross-platform acceptance evidence are complete; the JWT refactor is eligible
for release review.

## 6. Dependency and critical-path view

```text
B0 contract/threat model
 ├─> B1 native/key configuration
 └─> B2 refresh schema/repository
       └─> B3 auth lifecycle
             └─> B4 API guard/contract
                   └─> B5 React + SSR clients
                         └─> B6 migration/security/release
```

Parallel work is allowed only inside a batch when it does not change the
frozen wire contract. B1 and B2 can proceed in parallel after B0. B5 cannot
start until B4 has a stable login/session/refresh/logout contract.

## 7. Completion gates

The JWT refactor is complete only when all of the following are true:

- [x] All `VJBLOG-JWT-*` tasks are checked with evidence.
- [x] No vjblog route parses JWTs or legacy sessions outside the shared auth
  service.
- [x] EdDSA is the only first-party signing algorithm.
- [x] Private keys and raw tokens are absent from source, logs, JSON, and
  release artifacts.
- [x] Access tokens are short-lived and refresh tokens rotate and revoke.
- [x] Logout, password change, account disable, refresh replay, key rotation,
  and rollback are tested.
- [x] React never persists refresh tokens and the main thread cannot read the
  refresh token.
- [x] Protected requests use explicit Bearer headers and exact origin/TLS
  controls; no ambient authentication cookie is required.
- [x] macOS and Linux-container acceptance evidence is recorded.
- [x] `vjblog/API_CONTRACT.md`, `vjblog/specification.md`,
  `vjblog/FRONTEND_ARCHITECTURE.md`, `vjblog/README.md`, and
  `vjblog/OPERATIONS.md` agree with this document.

## 8. Related authority and implementation surfaces

- [`docs/design/crypto-selection.md`](../design/crypto-selection.md)
- [`include/vj/crypto.hpp`](../../include/vj/crypto.hpp)
- [`stdlib/std/crypto.vj`](../../stdlib/std/crypto.vj)
- [`vjblog/API_CONTRACT.md`](../../vjblog/API_CONTRACT.md)
- [`vjblog/FRONTEND_ARCHITECTURE.md`](../../vjblog/FRONTEND_ARCHITECTURE.md)
- [`vjblog/OPERATIONS.md`](../../vjblog/OPERATIONS.md)
- `vjblog/src/admin/auth.vj` (unavailable retained target: `../../vjblog/src/admin/auth.vj`)
- [`vjblog/src/api/authHandlers.vj`](../../vjblog/src/api/authHandlers.vj)
- [`vjblog/src/db/repositories/sessions.vj`](../../vjblog/src/db/repositories/sessions.vj)
