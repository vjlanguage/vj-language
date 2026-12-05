# VJBlog Operations Runbook

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.

## Deployment scope

Run the checked VJBlog program under a service supervisor with one SQLite
database and one persistent runtime root. `VJBLOG_ROOT` contains `data/`,
`content/`, and `media/`. Keep those directories separate from the release.

Build the checked programs and React client on the build host. The Linux
deployment bundle includes the paired `vj-run` executable, checked API,
migration and worker programs, and the prebuilt `client/dist` directory. Install the
bundle for the server architecture and run these commands from its release
directory with the service environment:

```bash
./runtime/bin/vj-run --no-env .vjbuild/migrate.vjp
./runtime/bin/vj-run --no-env .vjbuild/api.vjp
```

Run migration before starting the new service. The serving process validates
the schema and JWT signing configuration at startup. Keep keys and initial
administrator credentials in the deployment secret manager.

API rate limiting is off by default. To enable a per-IP limit, set
`VJBLOG_RATE_LIMIT_ENABLED=1` and set
`VJBLOG_RATE_LIMIT_MAX_REQUESTS` to the requests allowed per minute. The
optional `VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS` sets a separate comment
submission limit per IP per minute. A missing switch or non-positive/invalid
limit leaves that limit disabled.

Set `VJBLOG_JWT_ALGORITHM=EdDSA`; the API accepts EdDSA JWTs only. Configure
`VJBLOG_JWT_PRIVATE_KEY_HEX` with the 128-character hexadecimal Ed25519 private
key and `VJBLOG_JWT_PUBLIC_KEY_HEX` with its 64-character hexadecimal public
key. Keep both values in the deployment secret manager. Set
`VJBLOG_JWT_ALLOW_EPHEMERAL=false` in production so startup rejects missing
keys instead of generating temporary signing keys.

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

### Same-origin public ingress

Set `VJBLOG_CLIENT_DIST` to the absolute path of the released `client/dist`
directory and set `VJBLOG_PUBLIC_ORIGIN` to the canonical HTTPS site origin.
Bind VJBlog to loopback and point the TLS reverse proxy at that listener.
VJBlog serves React assets, public page metadata and status codes, API and
discovery routes, and media from that listener.

Preserve the public `Host` header, cookies, and authorization. At the TLS
terminator, set `X-Forwarded-Proto` to the incoming scheme and `X-Real-IP` to
the client address seen by the terminator. VJBlog uses the forwarded scheme
and address only for the configured HTTPS origin on the loopback ingress. New
visitor comments store this client IP in the comment record for moderation and
abuse analysis. The administrator comment export includes the address. Public
comment responses omit it, and erasing comment data clears it.

Password login records failed credential checks by client IP. The third
failure within 15 minutes blocks password login from that IP across all accounts
and returns HTTP 429. The block remains in the site database until an operator
clears it. Upgrade with the database migration before starting the service.
Existing stored rows with three failures also count as blocks.

To unblock one IP, run the following as an operator with write access to the
site database. Substitute the deployed database path and the blocked address.

```bash
sqlite3 /var/lib/vjblog/data/vjblog.db "DELETE FROM login_ip_failures WHERE address = '192.0.2.21' AND failures >= 3;"
```

Check the deployed routes from the build host:

```bash
node scripts/check-public-ingress.mjs https://blog.example.com /posts/example-article
```

The check expects JSON health and navigation responses, RSS and sitemap XML,
and HTTP 404 for a missing article. Supply a published article path to also
check its canonical URL and Open Graph title in the initial HTML response.
Add `--paginated` with a published post or page containing at least two
body segments to check the second page's canonical URL and an invalid page
number. When checking a loopback ingress, set `VJBLOG_PUBLIC_ORIGIN` to its
configured public origin for canonical URL comparisons.
A failed route makes the check exit with a nonzero status.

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
reports whether OSS configuration is available. The connection test checks
whether that configuration can perform storage operations.

The WordPress importer is enabled by default on existing deployments. Its
switch in the Plugins screen is stored in the destination database. Disabling
it blocks new document staging and attachment upload requests. Operators can
still inspect the WXR preflight report, consult import history, and use
previously imported content and attachments. Requests already in progress
can finish. Re-enabling the plugin restores both import entry points.

## Media storage plugins

The Media library links to Upload history, a paged record of completed upload
attempts and storage or metadata failures. Search by filename or filter by
outcome and storage provider. A media ID opens the file's details directly.
Administrators can reach storage settings from a storage failure. The upload
form retains failed files and their metadata until navigation or reload.
Before retrying an attempt whose result could not be confirmed, check the
media library for the file. The application may have saved it already.

The administrator Plugins screen manages provider enablement, the destination
for new uploads, and the OSS upload folder. Before the first settings change,
complete OSS configuration makes OSS the default. Without OSS configuration
the initial default is local storage. Saved choices take precedence. Each existing media record keeps
its original provider and URL. Keep the OSS configuration available while
published content references OSS media, including after disabling new OSS uploads.

Configure the bucket, HTTPS endpoint, prefix, and credentials in the service
environment. On Ubuntu 24.04, install `libcurl4t64` and `ca-certificates` for
the VJ HTTPS runtime. VJBlog signs object operations and sends requests through
that runtime. The connection test creates, reads, and deletes a small object
inside the prefix.

Set `VJBLOG_OSS_ROLE_ARN` to use an STS role. Scope the role to object reads,
writes, and deletes under the configured bucket prefix. VJBlog reserves each
new object key before sending it to OSS. Expired reservations are available in
the cleanup queue.

The OSS plugin card links to the administrator cleanup queue. It lists
pending object keys, expired reservations, and the last failure time.
Select **Run cleanup now** after recovering the OSS connection to process
one batch of up to four objects. Manual and periodic batches share a cursor
and wrap to the start after reaching the end. The result shows the remaining full queue
and how many entries have a recorded failure. Use **Has recorded failure**
to find those objects. Select **Retry** on a failed row to process that
object. The VJ scheduled worker processes queued entries. Keep its timer
enabled when OSS is configured.

VJBlog serves local uploads at `/media/uploads/` and resolves OSS media at
`/media/oss/`. Set `VJBLOG_OSS_PUBLIC_ORIGIN` to the HTTPS proxy for the
same bucket. Preserve the signed query string at that proxy. VJBlog issues
a short-lived redirect so the media origin serves the bytes. Stored Markdown
keeps the stable `/media/oss/` URL.

The browser, sharing metadata, and worker read the style names from
[`config/oss-image-styles.json`](config/oss-image-styles.json). Create the
configured styles in the target bucket before deploying changes to those names.

For the VJ Lang deployment, use `https://oss.vjlang.com` as the public
origin. Verify a published image through the blog's `/media/oss/` route
with and without `?style=vjblog-thumb-320`. The styled redirect must carry
the signed `x-oss-process` parameter, and the final response should contain
the resized image. Compare decoded dimensions and response byte counts.
If the proxy caches responses, repeat the two requests and verify cache
status separately for the original and thumbnail. A successful proxy
health check only verifies the listener.

New and replaced public OSS images carry `Cache-Control: private, max-age=60`
for browser reuse. Replacement can take up to one minute to appear in a
browser that already cached the same signed URL.

Forward `/media/private/` and its `Authorization` header to VJBlog.
VJBlog checks attachment access before fetching the object and returns it
with `Cache-Control: private, no-store`. Disable proxy caching for that path.

Create the `vjblog-thumb-320`, `vjblog-card-640`, `vjblog-cover-1280` and
`vjblog-article-1600` image styles in the OSS bucket before serving styled
media. VJBlog signs the requested style together with the object URL.
Article covers and body images use the 320-wide variant up to 368 CSS
pixels at 1× density or less. The 640-wide variant applies up to 420 CSS
pixels at 2× density or less, and up to 640 CSS pixels at 1× or less.
Other mobile layouts up to 640 CSS pixels use the 1280-wide variant.
Wider viewports use the 1280-wide cover. Body images also use 1280 at 1×
or less and use 1600 at higher density.
Public article cards use the 320-wide variant at up to 418 CSS pixels on
screens at 1× density or less. They use the 640-wide variant up to 418 CSS
pixels at 2× or less, or up to 738 CSS pixels at 1× or less. Other layouts
use the 1280-wide variant. The media grid uses the 320-wide thumbnail.

For a deployment check, upload a temporary landscape PNG at least 1600 pixels
wide through the OSS provider. Request its original URL and each of the four
styles through `/media/oss/`. Confirm that the redirects go to the configured
public origin and return the original bytes or an image with the intended
dimensions. Remove the test upload when finished. In a browser, check that an
article requests only the selected cover and body variants at each viewport
width.

Run `npm run check:oss-image-styles` from the VJ Blog package to check the four
configured styles. The command uploads a temporary image, checks the returned
WebP width for each style through the configured proxy or the OSS endpoint,
and removes the probe object. An unsuccessful style makes the command exit
with a failure status. With a proxy configured, the command repeats each
signed request, checks that the response body agrees, and reports the
cache status, age and whether the OSS request ID changed. The probe object
uses `Cache-Control: no-store`. Use a CMS upload for a shared-cache
acceptance check so the response has the same cache policy as published media.

VJBlog sends a short-lived signed redirect with `Cache-Control:
private, no-store`. For public images, including original images and GIFs,
the signature uses a shared expiry
within each three-minute signing window. A fresh redirect has about two to
five minutes left before expiry. This lets repeated requests for the
same image, style and HTTP method reuse a proxy cache key while the signing
credentials remain valid. Measure reuse through the application URL by
repeating a request within the same signing window and comparing the proxy
access-log cache status. Replay one redirect target within its validity
window to measure the proxy independently of signing. Run
`node scripts/check-oss-image-styles.mjs --require-shared-cache` to require
an explicit hit on each repeated style request. Add `--check-expiry` to
require HTTP 403 after a signature expires, while the fixture's cache
freshness window is still open. An
nginx `proxy_cache_valid` setting only sets freshness rules. An active
`proxy_cache` zone is also required. The deployed public images currently
send `Cache-Control: private, max-age=60`, which allows browser reuse and
instructs shared caches to skip storage. Scope any shared-cache policy to
eligible public blog media. Keep the full signed query, including the
image style, in any cache key and ensure a cached response cannot outlive the
signature. Verify expiration with a previously warmed URL before relying on
proxy caching in production. Media replacement overwrites the existing OSS object
key. A cache rollout must invalidate cached variants on replacement and
deletion. Warm each variant, replace the file through the CMS, and verify
that the same application URL serves the new bytes before the old
signature expires. For each variant, send the original response ETag in
`If-None-Match` before and after replacement. Expect 304 while the content
is unchanged and 200 with a new ETag after replacement.

The bucket and deployment prefix define the storage namespace. Keep them
stable for existing media. The upload folder in the CMS can change freely
and applies to newly created objects. Rotate credentials in the server
environment and restart VJBlog.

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
The `private_attachments` collection records OSS object keys, byte lengths,
and owning document IDs. OSS backup and restore copy these objects with
private ACLs. Keep content manifests with private data in restricted storage.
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
attachment URLs before import. Each post or page marked `requires_markdown`
needs a reviewed Markdown file. The `blocks` field lists detected Gutenberg
block types. Classic HTML can require conversion with an empty block list.
Pass `--extract-html source-html` during preflight to write source bodies as
`<source-ID>.html` in a new directory. The report names each extracted file.
Convert and review those bodies before supplying the corresponding
`<source-ID>.md` files to the importer.
With [Pandoc](https://pandoc.org/MANUAL.html) available on PATH, use
`--convert-markdown markdown-candidates` to generate the candidate files
directly. Review the output against the original, especially embeds,
shortcodes and blocks that depend on WordPress plugins.
For missing or conflicting slugs, supply `--slugs slugs.json` to both
preflight and apply. The file maps WordPress source IDs to reviewed
destination slugs, for example `{"1164":"recovered-draft"}`. Overrides must be
lowercase, hyphen-separated ASCII letters or digits and at most 200
characters. The same uniqueness and visibility checks apply. An override
does not rename an item already staged under the same source key.

The preflight reads the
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
the import ledger. The apply report includes per-item results under `items`.

Preflight records each child page's WordPress parent source ID and resolves
the parent's slug when it is present in the export. The apply report's
`navigation_review` list retains those relationships on replay and includes the destination IDs
for pages already staged. After
publishing the imported pages, use this list to configure the site's
navigation. WordPress page ancestry and VJ Blog navigation are independent.

The `menu_review` report lists WordPress menu membership, labels, order,
parent menu item IDs, and destination type for each menu item. Page entries
include the target slug when available and the apply report adds the ID of
the staged VJ Blog page. Use the report to choose and configure navigation
after publishing, including reviewing custom URLs. Category and tag entries
include the resolved source slug, an accepted internal path where available,
and the destination term ID if the term exists. A taxonomy link becomes
publicly usable after the term has a publicly published article.
WordPress private articles and pages become private drafts. Password-protected
entries still require manual review. Attachment transfer uses the shared
media library and skips attachments whose WXR parent is private or password
protected. Drafts with one of these featured images are staged without a
cover and the report lists the deferred image. Upload restricted files from
the saved private draft.
Use the source ID to identify entries awaiting conversion, cover transfer,
or manual review. Imported and previously imported entries include the
destination content ID. Supply reviewed Markdown as `<source-ID>.md` for items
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

After addressing a failed or interrupted batch, pass its report with
`--resume-from transfer.json` and write the result to a different file.
The resumed run selects only failed or unprocessed IDs from that report and
carries forward successful entries. Use the final report as the attachment
map for Markdown rewriting.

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
WordPress attachment transfers accept files up to 32 MiB when OSS is the
default storage provider. Transfers to the local filesystem accept up to 10 MiB.

The attachment transfer screen lists each attachment's latest result and
failure stage. To retry a specific attachment, add `--attachment <source-ID>`
to the transfer command. Repeat the option to retry several attachments.
Run the unfiltered command again when preparing a complete report for
rewriting Markdown links. Existing uploads are reused on that pass.

When the CMS returns HTTP 429 with a numeric `Retry-After` of up to
60 seconds, the transfer command waits and retries that request once.
This applies to attachment lookups, uploads, and history updates.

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
node vjblog/client/scripts/wxr-rewrite-markdown.mjs transfer.json reviewed-source reviewed-markdown --preflight preflight.json
```

The command replaces exact source URLs in Markdown link and image
destinations, including reference definitions. It also maps WordPress.com
image URLs with a single `?w=<width>` parameter to a transferred original
when the export lists that exact original URL. It preserves code examples
and reports matching URLs that failed transfer or map to multiple objects,
grouped by source filename. With `--preflight`, it also detects known
attachments omitted from a partial transfer report. Unresolved matches stop
the batch before it creates the output directory. Review relative links and
alternate image sizes separately.

## Backup and restore

Stop the API and publish worker before restore. Restart both against the restored database. The backup includes the SQLite database,
`content/`, and `media/`, and verifies SQLite integrity:

Run the site backup and restore scripts from the VJ source checkout.
The npm package includes the standalone OSS export and recovery commands
under `scripts/content-export.mjs`.

```bash
scripts/product/vjblog/vjblog_backup.sh /srv/vjblog /srv/vjblog-backups
scripts/product/vjblog/vjblog_restore.sh \
  /srv/vjblog-backups/vjblog-<timestamp> /srv/vjblog
```

The restore command preserves prior paths with a `.pre-restore-...` suffix.
After restart, verify `/health` and an authenticated API request before
removing rollback data.

For a deployment that uses OSS, stop media writes while taking the snapshot
and add `--with-oss` to both commands. The backup command exports references
from the copied SQLite database, saves the OSS backup ID and report alongside
it, and exits unsuccessfully if any object could not be copied. The restore
command restores those OSS objects and compares their contents with the selected
backup before replacing local data.

Use `--with-oss --private-acl` on both commands to require explicit private
ACLs on private attachments and their backup copies. The OSS credentials
must grant `oss:GetObjectAcl` within the deployment prefix.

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
Use the manifest from the same database snapshot to copy its OSS objects
before reopening the site to media changes. Pick a fresh backup ID for each
snapshot and retain that ID with the manifest and database backup.

```bash
node vjblog/scripts/content-export.mjs backup-oss restored-content.json 2026-11-21-nightly
node vjblog/scripts/content-export.mjs restore-oss restored-content.json 2026-11-21-nightly
node vjblog/scripts/content-export.mjs verify-oss restored-content.json 2026-11-21-nightly
```

Pass a backup ID to `verify-oss` for a read-only comparison of live objects
with that backup. It reports missing backup objects, size mismatches, and
different contents. Without a backup ID it checks live object presence and
the sizes recorded in the manifest.

Add `--private-acl` to `verify-oss`, `backup-oss`, or `restore-oss` to require
an explicit private ACL on private attachments and their backup copies.
Backup and restore check the source and the destination, including reused
objects. This check needs the OSS `oss:GetObjectAcl` permission. A denied ACL lookup returns
`private_acl_unavailable` for the affected object.

The backup is stored under `.backups/<backup-id>/` inside the configured OSS
prefix. A fresh backup refuses to reuse existing backup objects. Keep the
site's media writes stopped during restore. The restore command copies missing
objects back to their original keys and compares existing objects to the
selected backup. It reports size or content mismatches for operator review
and leaves existing objects intact. If the sizes agree and the ETags differ
or are absent, the command compares the bytes. An incomplete backup exits with a failure and lists the
affected objects. A `source_changed` result means the source changed
between inspection and copy. `backup_already_exists` or
`restore_target_already_exists` identifies a destination conflict.
Use a fresh backup ID for a new snapshot. To continue an interrupted backup
while media writes are still stopped, run
`scripts/product/vjblog/vjblog_backup.sh --resume-oss <backup-directory>`.
Pass `--private-acl` again if the original backup required it. The command
reuses the saved database, archive, and OSS manifest, then marks the backup
complete after all objects verify. For a standalone manifest, rerun
`backup-oss` with the same manifest and backup ID plus `--resume`.
The report counts matching objects
as `reused` and copies missing objects. It reports mismatches without
overwriting the backup.

Same-bucket copies support
object recovery. A separate bucket or account is needed to recover from loss
of the source bucket or account.

## Upgrade behavior

The admin posts, pages, categories, tags, and media endpoints return paged lists,
including when called without query parameters. The default is page one with
20 items. Scripts that need all records should follow the pagination totals.
Use the individual post or page endpoint for Markdown and rendered HTML.
Post and page revision collections follow the same 20-item default.
Fetch the individual revision to read its Markdown.
The public category, tag, and archive directories also default to page one,
with 10 items. Their `page` and `limit` parameters apply to directory entries.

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
