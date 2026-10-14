# VJBlog Operations Runbook

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Deployment scope

The supported deployment is one VJ API process with one SQLite database and
one persistent runtime root. Keep `VJBLOG_ROOT` outside the source checkout.
The root contains `data/`, `content/`, and `media/`.

Run the API under a process supervisor and expose only the React static site
and the JSON API through the reverse proxy. Use `GET /health` for readiness;
do not expose runtime files or debug logs.

Build the checked API package once during deployment with `npm run build:api`.
Runtime startup must execute that package through the ordinary `vj run` product
path; it must not compile `api.vj` in the serving process.

Migration is a separate control-plane action. Run `npm run migrate` after the
new artifacts are built and before the supervisor starts the API. The serving
process validates the schema and exits with code 78 when it is unprovisioned;
it never runs DDL or creates the administrator account itself.

```bash
VJ_ENV=production \
VJBLOG_ROOT=/srv/vjblog \
VJBLOG_JWT_ALGORITHM=EdDSA \
VJBLOG_JWT_ACTIVE_KID=release-2026-01 \
VJBLOG_JWT_ISSUER=https://blog.example.com \
VJBLOG_JWT_AUDIENCE=vjblog-api \
VJBLOG_JWT_PRIVATE_KEY_HEX='<128-hex-character-private-key>' \
VJBLOG_JWT_PUBLIC_KEY_HEX='<64-hex-character-public-key>' \
VJBLOG_JWT_ALLOW_EPHEMERAL=false \
VJBLOG_ADMIN_USERNAME=release-admin \
VJBLOG_ADMIN_PASSWORD_HASH='<bcrypt-hash-from-htpasswd>' \
npm run migrate

VJ_ENV=production \
VJBLOG_ROOT=/srv/vjblog \
npm start
```

Startup fails closed when explicit keys or administrator credentials are
missing or invalid. Keep private keys in the deployment secret manager.

## Backup and restore

Stop the API before restore. The backup includes the SQLite database,
`content/`, and `media/`, and verifies SQLite integrity:

```bash
scripts/product/vjblog/vjblog_backup.sh /srv/vjblog /srv/vjblog-backups
scripts/product/vjblog/vjblog_restore.sh \
  /srv/vjblog-backups/vjblog-<timestamp> /srv/vjblog
```

The restore command preserves prior paths with a `.pre-restore-...` suffix.
After restart, verify `/health` and an authenticated API request before
removing rollback data.

## Upgrade behavior

Back up the runtime, stop the old process, build the new artifacts, run
`npm run migrate` against the same `VJBLOG_ROOT`, then start the new API
candidate and verify `/health`. Migration is idempotent; the API itself is
read-only at startup. If migration, startup, or the smoke check fails, stop
the candidate and restore the last verified backup.

## Rehearsals and security checks

```bash
make check-vjblog-operations-recovery
make check-vjblog-jwt-migration-rehearsal
make check-vjblog-jwt-security
```

The migration-retirement rehearsal verifies that the removed legacy migration
route stays unavailable, JWT login/refresh/logout works, backup/restore keeps
the runtime usable, and a post-restore login succeeds. JWT refresh tokens are
opaque, rotated, stored server-side only as hashes, and never accepted from
cookies.

Before publishing, run `make check-vjblog-ga`; the final line must be
`vjblog GA gate: PASS`.
