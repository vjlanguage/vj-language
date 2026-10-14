# VJ Blog Public JSON API Contract

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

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
- API request bodies are limited to 1 MiB. The default rate limit is 100
  requests per IP per minute; rejected requests return `413` or `429`, and
  rate-limit responses include `Retry-After`.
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
rotating opaque refresh tokens. The default React/API transport is explicit
Bearer authentication:

```http
Authorization: Bearer <access-jwt>
```

The Web Worker token manager owns both token values. The React main thread does
not receive or persist them. Access JWTs are short-lived; refresh tokens are
stored only as hashes in the server database and are rotated on every use.
Legacy session cookies, the `sessions` table, and the session migration route
are not part of this API contract. JWT access tokens and rotating opaque
refresh tokens are the only supported authentication transport.

The API never returns access or refresh tokens from ordinary resource
responses. Only the dedicated login and refresh responses return token
material, and the React client may consume those responses only inside the
Worker token manager.

Bearer requests do not use Cookie Double Submit CSRF. State-changing requests
require a valid Bearer token, HTTPS outside localhost, an exact configured
Origin/CORS policy, and normal server-side authorization. Bearer tokens must
never appear in URLs, redirects, logs, or cacheable responses.

### `POST /api/auth/login`

The request must be JSON with non-empty `username` and `password` fields.

- `200`: `{ "user": User, "access_token": string, "refresh_token": string }`;
  the token values are consumed only by the Worker token manager;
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

The Worker sends the opaque refresh token in the request body over HTTPS. The
server validates its hash, rotates the token family, and returns:

- `200`: `{ "user": User, "access_token": string, "refresh_token": string }`;
- `401 refresh_invalid`: missing, expired, revoked, or replayed refresh token;
- `503 service_unavailable`: refresh storage or key configuration is
  unavailable.

### `POST /api/auth/logout`

Logout is idempotent. The Worker sends the refresh token to revoke its token
family, clears its in-memory state, and returns `200 { "ok": true }`. Missing
or already-revoked refresh tokens do not turn logout into an error.

### Versioned admin mutations: posts, pages, and taxonomies

The React admin reads authenticated editor data from:

- `GET /api/v1/admin/posts` returning `{ "items": object[] }`;
- `GET /api/v1/admin/posts/:id` returning `{ "post": object }` or
  `404 not_found`.
- `GET /api/v1/admin/pages` returning `{ "items": object[] }`;
- `GET /api/v1/admin/pages/:id` returning `{ "page": object }` or
  `404 not_found`;
- `GET /api/v1/admin/categories` and `GET /api/v1/admin/tags` returning
  `{ "items": object[] }`;
- `GET /api/v1/admin/media` returning `{ "items": object[] }`;
- `GET /api/v1/admin/settings` returning `{ "settings": object }`.

These reads expose draft/editor fields only to an active session and are
separate from the public published-post API.

The first versioned admin mutation surface is `/api/v1/admin/posts`:

- `POST /api/v1/admin/posts` creates a draft or published post and returns
  `201 { "post": { "id": string, "slug": string, "status": string } }`;
- `PATCH /api/v1/admin/posts/:id` updates the same editor fields and returns
  `200` with the same envelope;
- `DELETE /api/v1/admin/posts/:id` removes the post and returns
  `200 { "ok": true, "id": string }`.

The page surface follows the same contract:

- `POST /api/v1/admin/pages` creates a static page and returns
  `201 { "page": { "id": string, "slug": string, "status": string } }`;
- `PATCH /api/v1/admin/pages/:id` updates the page editor fields;
- `DELETE /api/v1/admin/pages/:id` removes the page.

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
- `POST /api/v1/admin/media/bulk` supports `update_alt_text` and `delete`
  operations over an `ids` array.

All these routes require a valid Bearer access JWT and the shared authorization
guard. Invalid editor input returns `400 validation_error`, duplicate slugs
return `409`, missing records return `404 not_found`, and persistence failures
return `500 internal_error`. State-changing requests also require the trusted
Origin/HTTPS transport policy and are covered by the routed integration flow.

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
endpoint for the full post.

## `GET /api/posts/:slug`

Response `200` is `{ "post": PostDetail }`:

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
    "updated_at": "2026-08-25 10:00:00",
    "body_html": "<p>...</p>",
    "created_at": "2026-08-25 10:00:00",
    "cover_original_name": "",
    "cover_size_bytes": "0",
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

## `GET /api/pages/:slug`

Response `200` is `{ "page": Page }`:

```json
{
  "page": {
    "id": "3",
    "title": "About",
    "slug": "about",
    "excerpt": "...",
    "body_html": "<p>...</p>",
    "show_in_nav": "1",
    "nav_order": "10",
    "nav_label": "About",
    "cover_media_id": "0",
    "cover_storage_path": "",
    "cover_alt_text": "",
    "cover_mime_type": "",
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
for both categories and tags in these top-level list endpoints.

## Search and archive JSON routes

`GET /api/search?q=<query>&page=<page>&limit=<limit>` returns a
`SearchPayload` with the normalized query, `PostSummary` items, and the same
string pagination fields as `/api/posts`. A missing query returns `400`
`invalid_query`; an unavailable database returns `500` `database_unavailable`.

`GET /api/archive` returns `{ "items": ArchivePeriod[] }`. Year and month
archives use `/api/archive/:year` and `/api/archive/:year/:month`; they return
`ArchivePayload` with string pagination and `ArchivePost` summaries. Invalid
date segments return `400` `invalid_archive`; periods with no public posts
return `404` `not_found`.

## Feed and metadata policy

`GET /api/feed` is the JSON feed consumed by the separated React client. It
returns the latest 20 public post summaries plus `site_title` and
`site_description`. The existing `/rss.xml` and `/feed.xml` routes remain the
canonical XML discovery feeds and are not duplicated as JSON responses.

`GET /api/metadata` returns public site metadata used for document titles and
social/navigation chrome. It contains only public settings fields; admin-only
settings and credentials are never exposed.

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
