# VJ Blog Session-to-JWT Migration Runbook

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Migration boundary

Legacy `sessions` rows are opaque session credentials. They are not JWTs and
must never be copied into `refresh_tokens`, hashed into refresh state, or
treated as JWT claims. The new JSON API uses Bearer JWTs only after the
cutover.

During the bounded migration window, the compatibility entry may accept one
legacy session cookie only at the dedicated migration endpoint. That endpoint
must:

1. validate the old session against the existing `sessions` repository and the
   active user record;
2. issue a new short-lived access JWT and a new refresh-token family;
3. revoke the old `sessions` row;
4. expire `vjblog_session` and `vjblog_csrf` in the response; and
5. return the same safe login response envelope without returning the old
   credential.

The migration endpoint must not be reachable through ordinary protected API
routes, must not accept a legacy cookie and a conflicting Bearer token in the
same request, and must be disabled after the configured migration deadline.

## Cutover and rollback

- The deadline is deployment-owned and recorded with the release. A missing
  deadline keeps the endpoint disabled in production.
- Before enabling the endpoint, take the normal SQLite backup/snapshot. The
  migration is additive; rollback restores the snapshot and redeploys the
  previous application version. It never reconstructs raw tokens from hashes.
- After the deadline, old session cookies return `401 session_migration_closed`
  and are not refreshed or silently accepted by the JSON API.
- A failed migration is fail-closed: it does not revoke the old row unless the
  new refresh family and access JWT have both been issued successfully.

The production migration window is enabled only by setting an explicit future
`VJBLOG_SESSION_MIGRATION_DEADLINE_UNIX`. Keep it at `0` (or unset) after the
window closes. The normal rollback sequence is:

```bash
# Stop the candidate before restoring mutable runtime state.
scripts/product/vjblog/vjblog_restore.sh \
  /srv/vjblog-backups/vjblog-<timestamp> /srv/vjblog

# Redeploy the previously verified application bundle, then verify readiness.
<previous-release-bundle>/bin/vj run <source-checkout>/vjblog/app.vj
curl --fail http://127.0.0.1:<port>/health
```

The restore command preserves pre-restore paths with a `.pre-restore-...`
suffix. Keep the backup and those paths until the previous version has passed
health and authenticated smoke checks.

## Signing-key rotation

Rotation is an overlap, not an in-place replacement. Generate a new Ed25519
pair, set its identifier as `VJBLOG_JWT_ACTIVE_KID`, and deploy the matching
`VJBLOG_JWT_PRIVATE_KEY_HEX` and `VJBLOG_JWT_PUBLIC_KEY_HEX`. Keep the prior
public key in `VJBLOG_JWT_PREVIOUS_PUBLIC_KEY_HEX`, set its identifier in
`VJBLOG_JWT_PREVIOUS_KID`, and record the deployment time in
`VJBLOG_JWT_ROTATION_STARTED_AT`. The previous key must remain accepted for at
least `VJBLOG_JWT_ACCESS_TTL_SECONDS + VJBLOG_JWT_CLOCK_SKEW_SECONDS` after the
last old-key token could have been issued. Remove the previous-key variables
only after that overlap and a health/authenticated smoke check have passed.
Never put private keys in the npm package, source tree, logs, or client build.

## Required proof

The implementation must add focused tests for:

- valid old-cookie migration issues a new pair and revokes the old row;
- invalid/expired/revoked old cookies do not issue tokens;
- a conflicting cookie plus Bearer request is rejected;
- the disabled/missed deadline rejects old cookies; and
- rollback leaves the pre-migration `sessions` table usable by the previous
  application version.

The endpoint, deadline configuration, and executable proof are maintained by
the JWT Matrix. Run `make check-vjblog-jwt-migration-rehearsal` before a
cutover and keep the resulting backup until the new listener has passed its
health and authenticated smoke checks.
