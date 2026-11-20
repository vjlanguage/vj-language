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
VJBLOG_ADMIN_PASSWORD="${VJBLOG_ADMIN_PASSWORD:?Load the administrator password from the secret manager}" \
VJBLOG_ADMIN_PASSWORD_HASH='<bcrypt-hash-from-htpasswd>' \
npm run migrate

VJ_ENV=production \
VJBLOG_ROOT=/srv/vjblog \
npm start
```

Startup fails closed when explicit keys or administrator credentials are
missing or invalid. Keep private keys in the deployment secret manager.

### WAL on macOS ARM64

For a database on local APFS, a macOS ARM64 supervisor can select
`wal-full-local` when running the checked API package. With the same production
environment used for migration, verify the artifacts before starting the API:

```bash
npm run verify:artifacts
"$VJ_BIN" run --sqlite-profile=wal-full-local .vjbuild/api
```

Set `VJ_BIN` to the absolute path of the matching VJ runtime. When deploying
with a custom `VJBLOG_API_BINARY`, use that same path as the final argument.
Keep `data/` on local APFS so SQLite can manage the WAL and shared-memory
sidecars. This profile uses full synchronization. Keep the default rollback
profile on Linux deployments.

## Browser sessions

The same-origin admin restores its session through `POST /api/auth/restore`.
The HttpOnly session cookie retains the expiration assigned at login. A restore
issues a new access token without replacing the cookie, so navigating away
during the request cannot discard a replacement cookie. The endpoint checks
the request origin, active user, and session expiration. Sign-out and account
changes revoke the session through the existing token store. API clients that
submit a refresh token in JSON continue to use `POST /api/auth/refresh` with
token rotation.

## Built-in plugins

`GET /api/v1/admin/plugins` returns the administrator plugin catalog. Contract
version `1` identifies each built-in plugin by a stable `id` and `capability`.
Each item reports `enabled` and `ready` separately. Storage providers expose
the selection through `default_media_storage`. OSS also exposes non-secret
configuration and a separate connection test. The readiness flag for OSS
reports whether the adapter has configuration. The connection test checks
whether that configuration can perform storage operations.

The WordPress importer is enabled by default on existing deployments. Its
switch in the Plugins screen is stored in the destination database. Disabling
it blocks new document staging and attachment upload requests. Operators can
still inspect the WXR preflight report, consult import history, and use
previously imported content and attachments. Requests already in progress
can finish. Re-enabling the plugin restores both import entry points.

## Media storage plugins

The administrator Plugins screen manages provider enablement, the destination
for new uploads, and the OSS upload folder. Each existing media record keeps
its original provider and URL. Keep the OSS adapter running while published
content still references OSS media, including after disabling new OSS uploads
in the CMS.

Use the Node 24 server runtime and run `npm ci` in the `vjblog` package before enabling OSS. Configure the
`VJBLOG_OSS_*` values from `config/env.example` in the server environment.
Use credentials restricted to the VJ Blog bucket and prefix. The connection
test creates, reads, and deletes a small object inside that prefix. Both
`npm start` and the development launcher supervise the adapter when an OSS
bucket is configured.

Set `VJBLOG_OSS_ROLE_ARN` to use an STS role. The adapter refreshes temporary
credentials and limits each session to object reads, writes and deletes under
the configured bucket prefix. New uploads reserve a key before writing to OSS.
If the request ends before the database records ownership, the adapter
reclaims that expired key.

Serve `/media/uploads/` from the local uploads directory. Forward
`/media/oss/` to the adapter's loopback listener, which defaults to port
`3102`. Vite and the bundled same-origin server provide those routes already.
Set `VJBLOG_OSS_PUBLIC_ORIGIN` to an HTTPS origin that proxies the same bucket
and preserves the signed query string. The adapter issues a short-lived
redirect so the media origin serves the bytes. Stored Markdown keeps the
stable `/media/oss/` URL.
Create the `vjblog-thumb-320`, `vjblog-card-640`, `vjblog-cover-1280` and
`vjblog-article-1600` image styles in the OSS bucket before serving styled
media. The worker signs the requested style together with the object URL.
Article covers and body images use the card variant on viewports up to
640 CSS pixels, then use their respective cover and article variants on
wider viewports.

For a deployment check, upload a temporary landscape PNG at least 1600 pixels
wide through the OSS provider. Request its original URL and each of the four
styles through `/media/oss/`. Confirm that the redirects go to the configured
public origin and return the original bytes or an image with the intended
dimensions. Remove the test upload when finished. In a browser, check that an
article requests only the selected cover and body variants at each viewport
width.

The adapter sends a fresh short-lived signed redirect with `Cache-Control:
private, no-store`. For the public proxy, verify cache behavior by requesting
the same signed URL twice and checking its cache status or access logs. An
nginx `proxy_cache_valid` setting only sets freshness rules. An active
`proxy_cache` zone is also required. Keep the full signed query, including the
image style, in any cache key and ensure a cached response cannot outlive the
signature. Verify expiration with a previously warmed URL before relying on
proxy caching in production.

The bucket and deployment prefix define the storage namespace. Keep them
stable for existing media. The upload folder in the CMS can change freely
and applies to newly created objects. Rotate credentials in the server
environment and restart the adapter.

## Comment data

Guest submissions store a display name, plain-text message, article and
parent IDs, moderation state, and UTC creation time. The current submission
form does not ask for email or a website. Historical database rows may
contain email, website or IP fields. Access logs and backups have their own
retention settings.

Approved comments and replies are visible on the public article. Pending,
spam and trashed comments remain in the moderation queue. Closing discussion
prevents new guest submissions. Permanently deleting an article deletes its
comments and moderation records from the active database. SQLite backups
made before deletion can still contain those records.

Administrators can set the article filter in the comment queue and export
that article's comments as JSON. The export includes all moderation states
and may contain legacy contact data. The browser downloads the response
directly, so the application creates no export object.

An administrator can select comments in the queue and erase their author
details and message text. The placeholder remains in the discussion so
independent replies retain their context. Erasure applies to active database
records. Manage prior exports, logs, and backups under their own retention
schedule.

## Content export

Create and validate a versioned content manifest with the package's Node
runtime:

```bash
node vjblog/scripts/content-export.mjs export /srv/vjblog > content.json
node vjblog/scripts/content-export.mjs validate content.json
```

The manifest uses format `vjblog-content`, version `2`, and string source
IDs. Every post and page records its visibility as `is_private`, with
`0` for public and `1` for private. The validator also accepts version 1
manifests, where visibility can be absent.
The export includes posts and pages outside Trash, Markdown bodies, taxonomy,
author mapping fields, and media references. It includes unpublished content
and should be kept with the private migration files. The export omits
password hashes, sessions, settings, comments, and revision history.

The media manifest records MIME type, byte size, provider, stable path, and
OSS object key where applicable. Media bytes are carried separately. OSS
keys are relative to the configured deployment prefix, and the manifest
contains no credentials or temporary signed URLs. Validation checks the
format, collection IDs and relationships, and media reference shapes.

For a WordPress export, run the read-only preflight against the intended
destination runtime:

```bash
python3 vjblog/scripts/wxr-preflight.py wordpress.xml /srv/vjblog --authors authors.json
```

The optional mapping file is a JSON object from WordPress login to existing
VJ Blog username, for example `{"old-writer":"new-writer"}`. Review
destination slug collisions, unmapped authors, unsupported visibility and
block types, and attachment URLs before import. The preflight reads the
destination database without changing it and performs no network requests.
The XML fields follow the [WordPress WXR exporter](https://developer.wordpress.org/reference/functions/export_wp/).

To stage eligible articles and pages in a migrated destination, run:

```bash
python3 vjblog/scripts/wxr-preflight.py wordpress.xml /srv/vjblog \
  --authors authors.json --apply --source old-site --markdown reviewed-markdown
```

Keep the source identifier stable between runs. Already recorded source
IDs are skipped and existing content is preserved. The import preserves the
article's discussion setting. Imports enter the
destination as drafts. The source status and publication time remain in
the import ledger. Supply reviewed Markdown as `<source-ID>.md` for items
containing HTML or Gutenberg blocks. Review and publish drafts through
the CMS. Attachment transfer is a separate step.

Add `--comments` while staging new drafts to include supported historical
comments. Review eligible counts and skipped comment IDs in the read-only
preflight before applying. The import keeps plain-text comments with approved or pending
status, valid UTC timestamps and up to one reply level. It copies display
names and messages. Email addresses, IP addresses and author URLs are
excluded. The report counts imported comments and identifies skipped
comments by source post ID, comment ID and reason. The option
applies when a post is first staged under its source key.

Supported WordPress permalinks become pathname redirects after their
destination is public. The report counts created mappings, collisions,
and unsupported paths. Query-based WordPress links and paths reserved by
VJ Blog require a separate redirect rule. Use the full editor to publish
imported Markdown so the body is rendered.

### Transfer WXR attachments

Save the preflight JSON to a file and place each reviewed attachment in a
directory as `<source-ID>.<extension>`. Use its attachment ID from the report.
Run the transfer with an administrator access token in `VJBLOG_ACCESS_TOKEN`:

```bash
node vjblog/scripts/wxr-transfer-media.mjs preflight.json reviewed-files old-site https://blog.example > transfer.json
```

Choose a stable source key using lowercase letters, digits and hyphens. Use
the same key for draft import. Transfer attachments before applying the draft
import so WordPress featured images can be assigned as covers. An unresolved
featured image is reported in `pending_covers` and that draft can be imported
on a later run. For previously imported drafts, set the cover in the editor.

Run one transfer at a time per source key. If an upload times out, let the previous
request settle before rerunning. Reserve generated `wxr-` filenames for
migration records. New files use the destination's default
media storage provider. If OSS is configured as default, the normal upload
route applies its object prefix and delivery URL. The report records the
destination media ID, path and provider for each successful attachment.

The attachment transfer screen lists each attachment's latest result and
failure stage. To retry a specific attachment, add `--attachment <source-ID>`
to the transfer command. Repeat the option to retry several attachments.
Run the unfiltered command again when preparing a complete report for
rewriting Markdown links. Existing uploads are reused on that pass.

A partial failure exits with status 1 and still writes the per-attachment
report. Correct the failed inputs and rerun with the same source key.
Previously imported records are recognized by their generated
`wxr-<source-key>-<source-ID>.<extension>` filename. Preserve these filenames
while migrating. Source URLs are included in the report for reconciliation.
Captions over 500 characters are flagged in both reports. The file can still
be transferred. Review the original caption in the preflight JSON and save a
shorter caption through the media library.

To rewrite links and images before applying the draft import, install the
client dependencies and run the following command. The output directory
must be new. Pass it to `--markdown` after a successful run.

```bash
node vjblog/client/scripts/wxr-rewrite-markdown.mjs transfer.json reviewed-source reviewed-markdown
```

The command replaces exact source URLs in Markdown link and image
destinations, including reference definitions. It preserves code examples
and reports matching URLs that failed transfer or map to multiple objects,
grouped by source filename. Unresolved matches stop the batch before it creates
the output directory. Check the exit status before using the output. Review relative
links, alternate image sizes and URLs missing from the transfer report.

## Backup and restore

Stop the API and publish worker before restore. Restart both against the restored database. The backup includes the SQLite database,
`content/`, and `media/`, and verifies SQLite integrity:

```bash
scripts/product/vjblog/vjblog_backup.sh /srv/vjblog /srv/vjblog-backups
scripts/product/vjblog/vjblog_restore.sh \
  /srv/vjblog-backups/vjblog-<timestamp> /srv/vjblog
```

The restore command preserves prior paths with a `.pre-restore-...` suffix.
After restart, verify `/health` and an authenticated API request before
removing rollback data.

For a restore that includes comments, check a known discussion through the
public article and the admin moderation queue. Confirm that the expected
approved replies remain attached, hidden statuses remain private, and any
erasure already present in the backup remains visible as a placeholder.
When restoring an older backup, reapply any later erasure decisions before
making the restored site public.

Verify scheduled posts against their stored UTC publication times. The
publish worker promotes due posts and leaves future posts scheduled. Run it
twice in the restored environment to verify that a second pass has no
additional work when no other posts become due.

The SQLite backup contains provider ownership records. Retain OSS objects
referenced by those records under their original keys as part of the backup
and restore process. Export the restored database and check its OSS object
references against the configured bucket and prefix.

```bash
node vjblog/scripts/content-export.mjs export /srv/vjblog > restored-content.json
node vjblog/scripts/content-export.mjs verify-oss restored-content.json
```

The command reports missing objects, size mismatches, and failed requests.
It exits with a nonzero status when any reference could not be verified.
On the restored instance, open an article with an OSS
cover or body image. Verify that its stable `/media/oss/` URL redirects to the
configured media origin and returns the expected image. Repeat with a file
from local storage when the installation uses both providers.
If an OSS object is missing, restore it from the object backup to the
original deployment prefix and object key before reopening the site.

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

Before publishing, run each required module with `make check-vjblog-ga
MODULE=<id>` and confirm its isolated receipt is accepted for the selected
producer.
