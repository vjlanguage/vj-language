# VJ Blog Public JSON API Contract

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.

**Contract:** `public-read-v1`
**Transport:** JSON over HTTP
**Current base path:** `/api`
**Owner:** `vjblog/src/public/processes/readApi.vj`

The machine-readable source is `client/api-contract.json`. Run `cd client &&
npm run check:api-contract` to verify the generated React types in
`client/src/api.generated.ts`; do not edit that generated file by hand.

This is the contract consumed by the separated React client. The current URL
prefix remains `/api`; a breaking wire change requires a new contract version
and an explicit migration. Clients must ignore unknown response fields so
additive fields can be introduced without breaking older clients.

## Common wire rules

- Successful responses use the endpoint-specific envelopes below.
- Error responses use exactly `{ "error": string, "message": string }` for
  errors owned by these endpoints.
- IDs, counts, pagination values, and media sizes are JSON strings. This is
  intentional: the VJ database-to-JSON boundary currently serializes these
  values as strings.
- Nullable public text fields are normalized to `""`; public arrays are always
  arrays and use `[]` when empty. The client should not expect `null` for the
  documented fields.
- Date/time fields use the current SQLite wire form `YYYY-MM-DD HH:mm:ss` or
  `""` when absent. They are opaque strings to the client; this contract does
  not claim a browser-local timezone conversion.
- `body_html` is server-generated stored HTML. The backend Markdown contract
  removes raw HTML and executable URL schemes and applies the external-link and
  image policies. The separated React client applies a second allowlist
  boundary before inserting this field into the DOM; other clients must apply
  an equivalent sanitizer and must not treat arbitrary user input as safe
  merely because the field is named `body_html`.

## Transport and readiness policy

- `GET /health` is the readiness probe. It returns `200` with `status: "ok"`
  only when the application directories and SQLite schema are ready; otherwise
  it returns `500` with diagnostic `app` and `database` objects.
- API errors, including unmatched API routes, use the same JSON envelope. The
  transport maps framework failures to stable codes: `not_found`,
  `method_not_allowed`, `bad_request`, `request_too_large`, `rate_limited`,
  and `internal_error`.
- API request bodies are limited to 1 MiB. API rate limiting is disabled by
  default. Enable it with `VJBLOG_RATE_LIMIT_ENABLED=1` and set
  `VJBLOG_RATE_LIMIT_MAX_REQUESTS` to a positive number of requests per IP per
  minute. An optional `VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS` sets a separate
  per-IP-per-minute comment-submission limit. A missing or invalid threshold
  disables that limit. Rejected requests return `413` or `429`, and rate-limit
  responses include `Retry-After`.
- Every API response carries `X-Request-ID`. The server prefers incoming
  `X-Request-ID` or `X-Correlation-ID`, then generates a transport ID. Access
  logs include the same ID, status, and latency fields.
- Same-origin deployment is the default and sends no CORS allow-origin header.
  A separate frontend origin must explicitly set `VJBLOG_CORS_ORIGIN`; the
  value is echoed as the only allowed origin and wildcard CORS is not enabled
  by default.
- API responses inherit environment-aware security headers: nosniff,
  same-origin framing, strict cross-origin referrer policy, and a restrictive
  permissions policy. Production additionally emits HSTS.

## Authentication contract (`/api/auth`)

Authentication is server-owned and uses short-lived EdDSA access JWTs plus
rotating opaque refresh tokens. Protected resource requests require an access
token in the `Authorization: Bearer <access-jwt>` header. The server stores
only refresh token hashes and rotates the token on each refresh.

Same-origin browsers send `X-VJBlog-Auth: browser` on login, refresh, and logout.
These operations require an Origin matching the public Host. Preserve Host at
the reverse proxy. The login and refresh responses return the user and access
token in JSON, and deliver the refresh token in the `vjblog_refresh` cookie
with `HttpOnly`, `Secure`, `SameSite=Strict`, `Path=/api/auth`, and the
configured refresh lifetime. The Worker holds the access token in memory,
serializes cookie mutations across tabs with Web Locks, and restores the
session by refreshing on page load. A signed-in browser supplies its current
user ID as `expected_user_id` when refreshing or signing out. An account
mismatch returns `401 session_changed` and leaves the active cookie intact.
Sibling tabs prompt for sign-in after an account change. Resource requests
omit cookies.

API clients using the bearer JSON contract omit the browser header and receive
both tokens from login and refresh. The Worker uses that contract for a
separate-origin build and keeps both tokens in memory. Tokens belong in the
dedicated authentication exchange and the Bearer header. Auth responses are
uncacheable.

### `POST /api/auth/login`

The request must be JSON with non-empty `username` and `password` fields.

- `200`: `{ "user": User, "access_token": string }` with a browser cookie, or the same JSON with an additional `refresh_token` field for API clients;
- `403 invalid_origin`: the browser request failed the same-origin check;
- `400 invalid_request`: missing fields or a non-JSON body;
- `401 invalid_credentials`: unknown, inactive, or incorrect credentials;
- `503 service_unavailable`: authentication storage, key configuration, or
  refresh-token creation is
  unavailable.

The `User` object contains the public account profile (`id`, `username`,
`role`, display/profile fields, avatar id, and active state) and never includes
`password_hash` or storage paths.

### `GET /api/auth/session`

- Requires a valid `Authorization: Bearer <access-jwt>` header.
- `200`: `{ "user": User }` for an active, unexpired access JWT;
- `401 unauthorized`: no Bearer token or an invalid token;
- `401 access_expired`: the access JWT is expired and the Worker should call
  `/api/auth/refresh` once;
- `403 forbidden`: the account is inactive or lacks the required role.

### `POST /api/auth/refresh`

The browser sends the refresh cookie and a JSON object with the current
`expected_user_id` when known. API clients send
`{ "refresh_token": string }`. The server validates the token hash, rotates the
token within its family, and returns:

- `200`: the login response shape with a replacement refresh credential;
- `403 invalid_origin`: the browser request failed the same-origin check;
- `401 refresh_invalid`: missing, expired, revoked, or replayed refresh token;
- `503 service_unavailable`: refresh storage or key configuration is
  unavailable.

### `POST /api/auth/logout`

Logout is idempotent. The server uses the refresh cookie or JSON refresh token
to revoke its family and returns `200 { "ok": true }` even when the credential
is missing or revoked. The browser response expires the cookie. The Worker
clears its access token and notifies sibling tabs after the response succeeds.
Previously issued access JWTs retain their short expiration time.

### User administration

Administrators can query `GET /api/v1/admin/users` with `q`, `status`
(`active` or `inactive`), `role` (`admin` or `editor`), `sort` (`newest`
or `oldest` by account creation time), `page`, and `page_size`. The default
order is by username. Summaries contain account identity, display name,
role, status, and creation time.
`POST /api/v1/admin/users` provisions an `admin` or `editor` with a
username, display name, and a cost-12 bcrypt `password_hash`. The browser
creates the hash locally from the initial password. A duplicate username
returns 409.
`PATCH /api/v1/admin/users/:id/active` takes `is_active` as `"0"` or
`"1"`. Deactivation revokes the user's sessions. Reactivation requires
a fresh login. The acting administrator cannot deactivate their own account.

`GET /api/v1/admin/authors` provides a bounded lookup of accounts associated
with existing articles. Authenticated editors can use `q` to search or
`id` to resolve an existing filter. Inactive accounts remain available for
filtering historical articles. The lookup exposes only author identity and
display fields.

### Public comment threads

`GET /api/posts/:slug/comments?page=N` lists approved top-level threads
newest first. The `public_comment_page_size` site setting accepts 1 through 50
and defaults to 20. Each thread includes its direct approved replies,
oldest first. The API returns the thread count, clamps an out-of-range page,
and returns 404 for a nonpublic article. A comment exposes only its ID,
display name, plain-text body, and UTC creation time. The public article
uses `comments_page` and `#comments` for navigation. A link with
`#comment-<id>` sends `focus=<id>` to resolve the current page of an
approved comment or reply. If the comment is unavailable, the API uses the
ordinary requested page.

`PATCH /api/v1/admin/posts/:id/discussion` takes an `accepting_comments`
string of `"0"` or `"1"`. It accepts `expected_updated_at` to reject a
stale list action and advances the post version when the setting changes.
The site setting `default_accepting_comments` uses
the same values and defaults to `"0"`. It initializes posts created in the
editor. Changes to the site default leave existing post settings in place.
The post editor detail includes `accepting_comments`. Post creation and
full-editor updates accept an optional `accepting_comments` override using the
same values. Omitting it uses the site default on creation and preserves the
post's discussion setting on update.
Closing discussion leaves approved threads readable. The public comments
response includes the setting for the current article.

`POST /api/posts/:slug/comments` accepts JSON strings `author_name`
(up to 80 characters), `body` (up to 4000), and optional `parent_id`.
A reply must target an approved top-level comment on that article. Accepted
submissions return HTTP 201 and `{"status":"pending"}`. A closed discussion
or unavailable parent returns 409. This endpoint does not collect email or
address metadata in the comment record.

The authenticated `GET /api/v1/admin/comments` queue supports `page`,
`page_size`, `status`, `post_id`, and a literal search `q`. A
`PATCH /api/v1/admin/comments/moderate` request applies one of
`pending`, `approved`, `spam`, or `trash` to up to 100 distinct items,
each with an `id` and the row's opaque `version` as `expected_version`.
Each result includes the comment ID and an `outcome` message. The message
is empty on success. A failed result can also include an `error` code, such
as `comment_conflict` when the supplied version is stale.

`POST /api/v1/admin/comments/:id/reply` takes a plain-text `body` and
`expected_version` for an approved top-level comment on a public article.
It publishes the reply under the authenticated editor's display name or
username. Closing guest submissions does not prevent moderator replies.

`GET /api/v1/admin/comments/export/:postId` returns one article's
comments and replies, including all moderation statuses and legacy contact
fields. It requires an administrator and returns `Cache-Control: private,
no-store`. The admin UI downloads the response as JSON.

`PATCH /api/v1/admin/comments/erase` requires an administrator and accepts
the same versioned item list as moderation. It clears the selected comments'
author details and text, replaces them with a placeholder, and preserves
thread relationships and moderation status. Outcomes are returned per item.

### Versioned admin mutations: posts, pages, and taxonomies

`PATCH /api/v1/admin/{posts|pages}/:id/quick-edit` accepts `title`,
`slug`, `status`, and `expected_updated_at` as strings. It updates the
selected fields and appends a revision in one transaction, returning
`{ "id": string }`. A stale version returns `409 content_conflict`.
Posts already scheduled can retain their schedule. Setting a new schedule
requires the full editor. Changing a post to published sets its publication
time to the current UTC time.

`PATCH /api/v1/admin/{posts|pages}/batch-status` applies a status to 1–100
distinct items in one HTTP request. Each item supplies a string `id` and
`expected_updated_at`. The response lists each ID in request order with an
empty `outcome` on success or an error message. Each successful item writes
its own revision and preserves unrelated fields.

`POST /api/v1/admin/posts/batch-trash` accepts the same versioned item
list plus an `operation` of `trash` or `recover`. It returns one outcome
per requested post and uses the same transitions as the single-post routes.

`PATCH /api/v1/admin/posts/batch-taxonomy` accepts the same item list,
`kind` of `category` or `tag`, a string `term_id`, and `operation` of
`add` or `remove`. It applies one term without replacing other terms and
records a revision for each changed post. A matching version with an
already-applied association change succeeds without creating a revision.

The React admin reads authenticated editor data from:

- `GET /api/v1/admin/posts` returning paged summaries, including when no
  query parameters are provided. Use the post detail route to fetch bodies.
- `GET /api/v1/admin/posts/:id` returning `{ "post": object }` or
  `404 not_found`. Post detail includes `category_ids` and `tag_ids` as
  arrays of string IDs.
- `GET /api/v1/admin/pages` returning `{ "items": object[] }`;
- `GET /api/v1/admin/pages/:id` returning `{ "page": object }` or
  `404 not_found`;
- `GET /api/v1/admin/categories` and `GET /api/v1/admin/tags` returning
  `{ "items": object[] }`;
- `GET /api/v1/admin/media` returning `{ "items": object[] }`;
- `GET /api/v1/admin/settings` returning `{ "settings": object }`.

These reads expose draft/editor fields only to an active session and are
separate from the public published-post API.

The `public_article_page_size` site setting defaults to `"10"`. Admins may
set it to an integer string from `"1"` to `"50"` using the settings endpoint.
An update that omits the setting preserves its current value. The setting
controls public homepage, search, year and month archive results, and
category and tag article results. A valid explicit `limit` still takes
precedence on endpoints that accept it. Directory pages retain their own
limits.

Admin settings accept `home_page_id` as a string. Use `"0"` for the article
index or the ID of a published page for a static homepage. Omitting the
field preserves the current selection. Public metadata exposes the
published homepage's `home_page_slug` and the `public_theme`. A deleted or
unpublished selection is cleared and falls back to the article index. The
React article index also remains available at `/posts`. The public frontend
server uses the selected page's title, description, and cover for homepage
sharing metadata.

Admin settings responses include the authenticated user's author profile.
Omitted author fields preserve their stored values when updating site
settings.

Managed navigation uses `PATCH /api/v1/admin/pages/:id/navigation` with
`show_in_nav`, `nav_order`, `nav_label`, and `expected_updated_at` strings.
The page must be published to enable its link. Navigation changes preserve
the body and append a page revision. Admin page lists accept
`navigation=visible&sort=navigation` to mirror the public navigation.
A child appears only while its top-level parent is visible. Hiding a parent
preserves the child's saved menu assignment.
Use `navigation=top-level` for a paginated parent picker. This scope only
includes visible top-level pages and also searches the navigation label.

#### Admin collection pagination

`GET /api/v1/admin/overview` returns counts for draft and scheduled articles,
submitted and approved reviews of current drafts, pending comments, and
storage failures recorded in upload history. Editors and administrators can
access the overview.

The posts, pages, categories, tags, and media collections always return a
bounded response, including requests without query parameters.

- `page` defaults to 1, and `page_size` defaults to 20 with a maximum of 100.
  The response contains `items` and string-valued `page`, `page_size`,
  `total_items`, and `total_pages`. A requested page beyond the filtered
  collection is clamped to its last page. An empty collection reports page 1
  of 1 and zero items.
- `q` matches a case-insensitive literal substring of title or slug for
  posts and pages, name or slug for categories and tags, and filename or alt
  text for media.
- Media accepts inclusive UTC calendar bounds `uploaded_from` and
  `uploaded_through` in `YYYY-MM-DD` form. Both bounds are optional.
  Request `references=1` to include `reference_status` on returned items.
  `referenced` identifies a current CMS reference, including saved working
  copies and templates. `revision_only` identifies use exclusively by saved
  revisions. `no_current_reference` identifies files with neither kind of CMS
  reference. External use is outside this scope.
- Posts support `status` including `trash`, and `sort=title|oldest` with
  recent updates as the default. Pages support `status` and
  `sort=title|oldest|recent` with navigation order as the default.
  Both paged collections omit bodies. Their detail routes serve the editor.
  Request `status_counts=1` for a map of status to string count across the
  current search, independent of the selected status and page. Missing
  statuses have zero matches. The default post list excludes Trash.
- Posts also support `category_id`, `tag_id`, and `author_id` as positive
  IDs, plus inclusive UTC `published_from` and `published_through` dates
  in `YYYY-MM-DD` form. All supplied filters must match. Publication date
  filtering excludes posts without a publication timestamp.
- Categories and tags sort by name and support `sort=name_desc`. Use
  `ids=1,2,3&page_size=100` to look up previously selected terms by ID
  independently of the current search page. A lookup accepts at most 100
  positive IDs. Missing terms are omitted.
- Media supports `provider`, an exact MIME type or top-level type in
  `mime`, and `sort=name|oldest` with newest uploads as the default.
  Publishing staff can filter by any of the three reference status values.
  This filter applies before paging and counts.

The administrator OSS cleanup list at `GET /api/v1/admin/oss-cleanup`
accepts object-key search and `status=queued|expired|failed`. The failed
filter includes pending objects with a recorded failure in either state.
`POST /api/v1/admin/oss-cleanup` processes one batch from the worker's current queue position and returns
`ok`, `queue_remaining`, and `queue_failed`. The two string counts
describe the complete pending queue after the pass.

`POST /api/v1/admin/oss-cleanup/retry` accepts `{ "object_key": string }`
and retries that pending entry. It returns `{ "ok": true }` when the object
has been cleaned up, 404 if it is no longer in the pending queue when
requested, and 503 if the worker cannot complete the retry.

Authenticated list preferences are available at
`GET /api/v1/admin/preferences/:collection` and
`PATCH /api/v1/admin/preferences/:collection` for `posts`, `pages`,
`categories`, `tags`, `media`, `comments`, `users`, and `activity`. Both return `{ "page_size": string }`.
PATCH accepts the same shape with `"20"`, `"50"`, or `"100"` and returns
`400 invalid_page_size` for other values. Preferences are stored per account
and collection, with a default of `"20"`. An unknown collection returns 404.

`GET` and `PATCH` at `/api/v1/admin/preferences/:collection/columns`
read and update hidden optional columns for `posts`, `pages`, and `media`.
Both return `{ "hidden_columns": string }`. PATCH takes the same shape.
The string contains comma-separated column names, with an empty string
showing every column. Unknown or duplicate names return `400 invalid_columns`.
This preference is independent of page size.

`GET` and `PATCH` at `/api/v1/admin/preferences/media/view` use
`{ "media_view": "grid" | "list" }`. The default is `"grid"`.
An unsupported value returns `400 invalid_media_view`. This account
preference is independent of media columns and page size.

`GET /api/v1/admin/activity` lists recorded post and page publication changes,
including successful scheduled publications. It supports `kind=post|page`, `status`,
`q` for content title or account, inclusive UTC date bounds
`recorded_from` and `recorded_through` in `YYYY-MM-DD`, `page`, and
`page_size`. Items contain the
content ID and title, revision ID, recorded and previous status, editor
username or scheduled publisher, and UTC revision time. An empty previous
status denotes creation in a non-draft state. Editor revisions created
before previous status was recorded remain available in the revision history.

The shared Markdown template library is available to administrators and
editors. `GET /api/v1/admin/templates` returns paginated summaries with
`id` and `name`. Search by name with `q`. GET on `/templates/:id`
returns the summary and `body_source`. POST on the collection accepts
`name` and `body_source`. PATCH on the item accepts those fields along with
`expected_name` and `expected_body_source`. DELETE on the item accepts the
two expected fields. An outdated edit or delete returns 409. Insertion
copies Markdown into a document independently of the template.

Editors and administrators can submit a draft for review with
`PATCH /api/v1/admin/posts/:id/review`. Send `action` as `submit`,
`return`, or `approve` and `expected_updated_at` as the current draft
version. Return and approval require a submitted revision. Return accepts
an optional plain-text `return_note` of up to 1,000 characters. The note
remains visible in the queue until the next submission. Edits invalidate
the review of the previous version. A conflicting action returns 409.
`GET /api/v1/admin/reviews` lists draft reviews with search, status,
and pagination. `POST /api/v1/admin/posts/:id/review/publish` publishes the
approved draft version and accepts `expected_updated_at`. It checks approval
in the publication transaction. Editors and administrators can also publish
directly through the post editor under their existing permissions.
The paginated `GET /api/v1/admin/posts/:id/review/history` lists recorded
submissions, returns, approvals and queue publications, including the
reviewed draft version, account, UTC timestamp and any return note.

`POST /api/v1/admin/pages/:id/trash` and `POST /api/v1/admin/pages/:id/recover`
accept `expected_updated_at` and return the page ID. Use `status=trash` on
the paginated admin page collection to retrieve trashed pages and their
current versions. Trash hides the page from public routes and ordinary
admin page lists. Recovery restores its previous status and preserves its
content, media references and navigation settings.
`POST /api/v1/admin/pages/batch-trash` accepts `operation` as `trash` or
`recover` and up to 100 items with `id` and `expected_updated_at`.
The response reports the outcome for each selected item.

`POST /api/v1/admin/content/preview` accepts `{ "body_source": string }` and
returns `{ "body_html": string }` using the same Markdown renderer as publish.
It requires bearer authorization and leaves stored content untouched.

The first versioned admin mutation surface is `/api/v1/admin/posts`:

- `POST /api/v1/admin/posts` creates a draft or published post and returns
  `201 { "post": { "id": string, "slug": string, "status": string, "updated_at": string } }`;
- `PATCH /api/v1/admin/posts/:id` updates the same editor fields and returns
  `200` with the same envelope. Pass `expected_updated_at` from the last
  successful load or save to enforce optimistic concurrency. A stale version
  returns `409 content_conflict`;
- `DELETE /api/v1/admin/posts/:id` permanently removes a post in Trash and
  returns `200 { "ok": true, "id": string }`. Send its current
  `expected_updated_at`. A changed or recovered post returns 409.

The page surface follows the same contract:

- `POST /api/v1/admin/pages` creates a static page and returns
  `201 { "page": { "id": string, "slug": string, "status": string, "updated_at": string } }`;
- `PATCH /api/v1/admin/pages/:id` updates the page editor fields, supports
  the same optional `expected_updated_at` check and returns the page envelope;
- `DELETE /api/v1/admin/pages/:id` permanently removes a page in Trash.
  Send its current `expected_updated_at`. A changed or recovered page
  returns 409.

### Revisions and post Trash

Successful post and page creates and edits save their revisions in the same
transaction. The revision content reflects the saved state at that point.

- `GET /api/v1/admin/posts/:id/revisions` and the equivalent page resource
  return the paginated admin collection envelope, newest revision first.
  The default page size is 20 and the maximum is 100. Each summary includes
  `id`, `title`, `slug`, `status`, `created_at`, `editor_display_name`,
  `editor_username` and `excerpt`.
- `GET /api/v1/admin/posts/:id/revisions/:revisionId` and the equivalent
  page resource return `{ "item": revision }`, including `body_source`.
  A revision must belong to the specified content item.
- `POST /api/v1/admin/posts/:id/revisions/:revisionId/restore` and the
  equivalent page action accept `{ "expected_updated_at": string }`. Restore
  validates and saves the selected snapshot as a new revision. The response
  uses the normal post or page save envelope. A post revision that references
  deleted categories or tags returns `409 revision_dependencies_missing`.
- `POST /api/v1/admin/posts/:id/trash` and
  `POST /api/v1/admin/posts/:id/recover` use the same expected version
  and post response envelope. A trashed post appears under `status=trash`
  in the admin collection and is hidden from public routes. Recovering it
  restores the previous publication state. The post cannot be edited while
  it is in Trash.

### Editorial working copies

Working copies store private, unpublished form state for the authenticated
account. The resource is `/api/v1/admin/working-copies/:kind/:id`, where
`kind` is `posts` or `pages` and `id` is an existing positive document ID or
`new`. Each account has one new-document working copy per kind.

- `GET` returns `200 { "draft": null }` when no copy exists, or
  `200 { "draft": { "content": object, "version": string, "updated_at": string } }`.
- `PATCH` accepts `{ "version": string, "content": object }` and returns the
  saved copy in the same envelope. Send version `"0"` for the initial save
  and the latest returned version for each update.
- `DELETE` accepts `{ "version": string }` and returns
  `200 { "ok": true }` when that copy is discarded.

Stale versions return `409 draft_conflict`. Versions are opaque. Draft
content never updates the public post or page. Publishing uses the existing
content APIs. Rerun the package migration before starting the updated API
against an existing data root.

Taxonomy surfaces are parallel:

- `POST|PATCH /api/v1/admin/categories[/:id]` manages categories;
- `POST|PATCH /api/v1/admin/tags[/:id]` manages tags;
- the corresponding `DELETE .../:id` routes remove the item.

Site settings use an admin-only endpoint:

- `PATCH /api/v1/admin/settings` updates site identity, public theme, selected
  brand media ids, and the public author profile, returning
  `200 { "settings": object }`;
- missing titles, unknown themes, and missing selected media return
  `400 validation_error`; non-admin sessions return `403 forbidden`.
- The settings object includes the string `settings_revision`. Pass it as
  `expected_settings_revision` on publication to reject stale edits with
  `409 settings_conflict`. Successful writes advance the revision.
- `navigation_links` accepts up to 20 entries. A destination can be an
  HTTPS URL, `/categories/<slug>`, or `/tags/<slug>`. Internal destination
  slugs accept ASCII letters, digits, hyphens, underscores, and percent-encoded
  Unicode characters. Encoded path separators and dot segments are rejected.


Media plugin routes require an administrator access JWT:

- `GET /api/v1/admin/plugins` returns `default_media_storage` and `items`.
  Each item has `id`, `name`, `capability`, `enabled`, and `ready`.
  Local readiness reports the upload directory status. OSS readiness reports
  server configuration presence. OSS `configuration` contains `region`,
  `endpoint`, `bucket`, `prefix`, and `upload_folder`.
- `PATCH /api/v1/admin/plugins` takes boolean `oss_enabled` and
  `default_media_storage` of `local` or `oss`. Optional boolean `local_enabled`
  and string `oss_upload_prefix` retain their current values when omitted.
  The upload folder accepts an empty string or one segment of up to 64 ASCII
  letters, digits, underscores, or hyphens. A successful update returns the
  same payload as GET. A disabled default or a conflicting concurrent change
  returns `409`. Configuration and probe failures return `503 storage_unavailable`.
- `POST /api/v1/admin/plugins/oss/test` returns `200 { "ok": true }` after the
  adapter writes, reads object metadata, and deletes its test object.

The default provider and upload folder apply to new media only. Media lookup,
replacement, and deletion use the stored provider and object identity, with
local ownership inferred for legacy media. Public media URLs retain their path
across plugin settings changes. Treat the configured OSS bucket and base prefix
as persistent storage identity while existing OSS media reference them.

Media metadata has a JSON slice:

- `PATCH /api/v1/admin/media/:id` updates required `alt_text` and returns
  `200 { "media": object }`;
- `DELETE /api/v1/admin/media/:id` removes the metadata row and its stored
  file, returning `200 { "ok": true, "id": string }`.

The media JSON contract also includes:

- `POST /api/v1/admin/media` accepts multipart `file` fields and returns
  `201 { "media": object[] }`;
- multipart `PATCH /api/v1/admin/media/:id` accepts `replacement_file` and
  `alt_text` while preserving the existing media MIME type;
- `GET /api/v1/admin/media/:id/preview` returns authenticated preview metadata
  and the stored resource path;
- `GET /api/v1/admin/media/:id/references` lists current references and groups
  references in saved revisions by parent article or page. These groups use
  `post_history` or `page_history` with the parent ID. Both single and bulk
  deletion protect attachments used by saved revisions;
- deleting OSS media removes the CMS record and queues object cleanup in
  the same transaction. A successful deletion response confirms retirement
  from the media library. The stable public route returns 404 after retirement.
  Previously issued signed URLs can remain usable until the object is cleaned
  up or the signature expires;
- `POST /api/v1/admin/media/bulk` supports `update_alt_text` and `delete`
  operations over an array of 1 to 100 distinct IDs. It returns one
  `results` entry per ID in input order, with a status of `updated`,
  `deleted`, `referenced`, `not_found` or `failed`. The success count records completed
  mutations and `ok` is true when all IDs succeeded.

All these routes require a valid Bearer access JWT and the shared authorization
guard. Invalid editor input returns `400 validation_error`, duplicate slugs
return `409`, missing records return `404 not_found`, and persistence failures
return `500 internal_error`. State-changing requests also require the trusted
Origin/HTTPS transport policy and are covered by the routed integration flow.

### Private attachments

These endpoints require an Administrator or Editor. New private files are
stored in OSS and belong to exactly one saved private post or page.

| Method and path | Behavior |
| --- | --- |
| `POST /api/v1/admin/private-attachments/:kind/:id` | Accepts one multipart `file` up to 10 MiB. Kind is `post` or `page`. Returns 201 with string fields `id`, `storage_path`, and `mime_type`. |
| `GET /api/v1/admin/private-attachments/:kind/:id` | Returns a paged list ordered by descending attachment ID. Items include `id`, `original_name`, `mime_type`, `size_bytes`, and `storage_path`. |
| `GET /api/v1/admin/private-attachments/:id/access` | Provides the OSS worker with the authorized `object_key`. Returns 404 if the file or its private document is unavailable. |
| `GET /media/private/:id` | Accepts a bearer token and delivers the file bytes with `Cache-Control: private, no-store`. A request without access receives 404. |
| `HEAD /media/private/:id` | Uses the same authorization and cache policy. Returns content type and byte length without downloading the object body. |
| `DELETE /api/v1/admin/private-attachments/:id` | Removes the attachment record and queues OSS cleanup. Returns 409 if a current document, revision, working copy, or Markdown template still references the file. |

Moving the owning document to Trash suspends access. Permanent deletion
queues cleanup of its private objects. Public publication of content
rendered with private attachment links is rejected. Shared media retains
its existing URL and delivery policy.

## `GET /api/posts?page=<page>&limit=<limit>`

Query behavior:

- `page` defaults to `1`. Non-positive or malformed values fall back to `1`.
- `limit` defaults to `10` and is capped at `50`. Non-positive or malformed
  values fall back to `10`.
- A page above the last page is clamped to the last page.
- An empty collection still reports `page`, `page_size`, and `total_pages` as
  `"1"`.

Response `200`:

```json
{
  "items": [
    {
      "id": "12",
      "title": "Hello VJ Blog",
      "slug": "hello-vjblog",
      "excerpt": "...",
      "published_at": "2026-08-25 10:00:00",
      "author_username": "admin",
      "author_display_name": "Admin",
      "cover_media_id": "0",
      "cover_storage_path": "",
      "cover_alt_text": "",
      "cover_mime_type": "",
      "updated_at": "2026-08-25 10:00:00"
    }
  ],
  "page": "1",
  "page_size": "10",
  "total_items": "1",
  "total_pages": "1"
}
```

List items intentionally omit `body_html` and `created_at`. Fetch the detail
endpoint for the post body. Public list and detail responses that include
cover metadata also include `cover_intrinsic_width`, a decimal string in
pixels. An empty string indicates that the attachment width is unknown.

## `GET /api/posts/:slug?body_page=N`

Response `200` is `{ "post": PostDetail }`. Published post details include
`seo_title` and `seo_description` for article metadata and share previews.

Both public detail endpoints return one body segment at a time. Omit
`body_page` for the first segment. A positive decimal integer selects a
later segment. Invalid, repeated, or out-of-range values return HTTP 404
with `error: "body_page_not_found"` for otherwise visible content. The
response includes `body_page` and `body_total_pages` as decimal strings.
Content with no page breaks has one segment. Private, missing, and
unpublished content retain their usual visibility rules for every segment.

`body_image_widths` maps recognized OSS media paths in the returned
segment to positive integer widths in pixels. The map is empty when the
segment has no known widths. Readers can use those widths to select
responsive image variants and fall back to the original image on failure.

`PostDetail` example:

```json
{
  "post": {
    "id": "12",
    "title": "Hello VJ Blog",
    "slug": "hello-vjblog",
    "excerpt": "...",
    "published_at": "2026-08-25 10:00:00",
    "author_username": "admin",
    "author_display_name": "Admin",
    "cover_media_id": "0",
    "cover_storage_path": "",
    "cover_alt_text": "",
    "cover_mime_type": "",
    "cover_caption": "",
    "cover_intrinsic_width": "",
    "updated_at": "2026-08-25 10:00:00",
    "body_html": "<p>...</p>",
    "body_page": "1",
    "body_total_pages": "1",
    "body_image_widths": {},
    "created_at": "2026-08-25 10:00:00",
    "cover_original_name": "",
    "cover_size_bytes": "0",
    "seo_title": "Hello VJ Blog",
    "seo_description": "",
    "categories": [
      { "id": "1", "name": "General", "slug": "general", "description": "" }
    ],
    "tags": [
      { "id": "1", "name": "foundation", "slug": "foundation", "description": "" }
    ]
  }
}
```

`categories` and `tags` are always arrays. Their nested items do not include
`public_post_count`.

## `GET /api/pages/:slug?body_page=N`

Response `200` is `{ "page": Page }`:

```json
{
  "page": {
    "id": "3",
    "title": "About",
    "slug": "about",
    "excerpt": "...",
    "body_html": "<p>...</p>",
    "body_page": "1",
    "body_total_pages": "1",
    "body_image_widths": {},
    "show_in_nav": "1",
    "nav_order": "10",
    "nav_label": "About",
    "cover_media_id": "0",
    "cover_storage_path": "",
    "cover_alt_text": "",
    "cover_mime_type": "",
    "cover_caption": "",
    "cover_intrinsic_width": "",
    "seo_title": "",
    "seo_description": "",
    "created_at": "2026-08-25 10:00:00",
    "updated_at": "2026-08-25 10:00:00"
  }
}
```

Only published pages are public. Draft, scheduled, archived, missing, or
unknown page slugs use the `not_found` response below.

## `GET /api/categories` and `GET /api/tags`

Both endpoints return `{ "items": TaxonomyItem[] }`:

```json
{
  "items": [
    {
      "id": "1",
      "name": "General",
      "slug": "general",
      "description": "Default category",
      "public_post_count": "1"
    }
  ]
}
```

`public_post_count` counts only currently public posts. The field is present
for both categories and tags in these top-level list endpoints. Adding either
`page` or `limit` returns a `TaxonomyDirectoryPayload` with those items and
string-valued `page`, `page_size`, `total_items`, and `total_pages` fields.

`GET /api/categories/:slug` and `GET /api/tags/:slug` return a
`TaxonomyPostsPayload` with a `term` object, paginated `ArchivePost` summaries,
and the same pagination fields. Terms with no public posts and unknown slugs
return `404` `not_found`.

The taxonomy directories, taxonomy post lists, and archive index accept
positive integer `page` and `limit` values. The defaults are page 1 and a page
size of 10, and the largest page size is 100. A request beyond the last page
returns the last page. Empty directories report page 1 and zero total pages.

## Search and archive JSON routes

`GET /api/search?q=<query>&page=<page>&limit=<limit>` returns a
`SearchPayload` with the normalized query, summaries of matching public
articles and pages with `kind` set to `post` or `page`, and the same
string pagination fields as `/api/posts`. A missing query returns `400`
`invalid_query`; an unavailable database returns `500` `database_unavailable`.
Use `kind=post` or `kind=page` to filter the results before counting and paging.
Search matches literal substrings in titles, excerpts, and content.

`GET /api/archive` returns `{ "items": ArchivePeriod[] }`. Adding either
`page` or `limit` returns the `ArchiveDirectoryPayload` with string pagination
fields. Year and month
archives use `/api/archive/:year` and `/api/archive/:year/:month`; they return
`ArchivePayload` with string pagination and `ArchivePost` summaries. Invalid
date segments return `400` `invalid_archive`; periods with no public posts
return `404` `not_found`.

## Public discovery and site identity

`GET /api/feed` is the JSON feed consumed by the separated React client. It
returns the latest 20 public post summaries plus `site_title` and
`site_description`. `GET /rss.xml` and its alias `GET /feed.xml` return the
latest 20 public posts as RSS 2.0 with canonical links and optional cover images.
The public frontend redirects former slugs of published posts and pages
to their current public URL with HTTP 301. An existing public URL takes
precedence over a redirect. Unpublished destinations return 404.

`GET /sitemap.xml` lists public index routes, public posts and pages, plus
categories, tags, and archive periods containing public posts.
Over 5,000 URLs, it returns a sitemap index with child documents at
`/sitemap.xml?page=N`. An invalid page number returns `400` and a page beyond
the last returns `404`. `GET /robots.txt` advertises the sitemap and excludes
admin and API paths from crawling.

Discovery documents use absolute URLs from `VJBLOG_PUBLIC_ORIGIN`. Set it to
the public HTTP or HTTPS origin in production. Development defaults to
`http://127.0.0.1:5173`. Discovery requests return `503`
`public_origin_unavailable` when the required origin is missing or invalid.

`GET /api/metadata` returns string fields `site_title`, `site_tagline`,
`site_description`, `site_about_url`, `site_github_url`, `site_x_url`,
`site_footer_text`, `site_logo_storage_path`, `site_logo_alt_text`, and
`site_favicon_storage_path`. Unset settings and media fields resolve to empty
strings. Site logo and favicon paths use the public media routes.

`GET /api/navigation` returns `{ "items": [{ "slug": "...", "label": "..." }] }`
with published pages opted into navigation. Items are ordered by `nav_order`
then page ID, both ascending. A blank navigation label uses the page title.
An empty menu returns `{ "items": [] }`.

## Error contract

| HTTP status | `error` | Meaning |
| --- | --- | --- |
| `400` | `invalid_slug` | The requested slug is missing or invalid at the handler boundary |
| `400` | `invalid_query` | The search query is missing |
| `400` | `invalid_archive` | The archive year or month is malformed |
| `404` | `not_found` | The post/page does not exist or is not public |
| `500` | `database_unavailable` | The backend could not read the required database data |

Examples:

```json
{ "error": "not_found", "message": "Post not found." }
```

The message is human-readable and may be localized or refined in a future
version; clients should branch on `error`, not on `message` text.

## Source and verification owners

- Payload construction: `src/public/processes/readApi.vj`
- HTTP handlers: `src/api/readHandlers.vj`
- Route paths: `src/public/processes/readApiRouteSupport.vj`
- Focused integration coverage: `tests/integration/testPublicReadApi.vj`
- React wire types/client: `client/src/api.ts`
