# VJBlog JWT Release Notes — 2026-08-25

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Authentication contract

VJBlog now uses short-lived EdDSA access JWTs and rotating opaque refresh
tokens for React/API authentication. Protected requests send an explicit
`Authorization: Bearer` header. Refresh tokens are held by the Web Worker and
persisted by the server only as hashes; browser cookies are not the API
authentication transport.

The SSR compatibility entry uses the same Bearer auth service and delegates its
login boundary to the API contract. A legacy session cookie is accepted only
by the dedicated migration path while the explicitly configured migration
window is open. Set `VJBLOG_SESSION_MIGRATION_DEADLINE_UNIX=0` after cutover.

## Deployment requirements

Production deployments must provision `VJBLOG_JWT_ALGORITHM=EdDSA`, an active
`kid`, issuer, audience, Ed25519 private/public keys, and administrator
credentials. `VJBLOG_JWT_ALLOW_EPHEMERAL=false` is required for production.
Private keys must come from the deployment secret manager and must not enter
the npm package, repository, logs, or client bundle.

## Upgrade and rollback

Back up the persistent `VJBLOG_ROOT` before cutover. If the candidate fails,
stop it, restore the verified backup with
`scripts/product/vjblog/vjblog_restore.sh <backup> <runtime-root>`, redeploy the
previous application bundle, and verify `/health` plus an authenticated smoke
flow before deleting rollback files.

## Key rotation

Deploy a new active key and `kid` while retaining the previous public key via
`VJBLOG_JWT_PREVIOUS_KID` and `VJBLOG_JWT_PREVIOUS_PUBLIC_KEY_HEX`. Set
`VJBLOG_JWT_ROTATION_STARTED_AT`, retain the old key for the access-token TTL
plus clock skew, then remove it after the overlap and an authenticated smoke
check.

## Acceptance evidence

The 2026-08-25 candidate passed `make check-vjblog-ga` on macOS ARM64 with the
authorized Linux container substitute. The gate included native build,
package/runtime checks, public and admin parity, real HTTP API integration,
JWT migration rehearsal, JWT security regression, and React client builds,
ending with `vjblog GA gate: PASS`.
