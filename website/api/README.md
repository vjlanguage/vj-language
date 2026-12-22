# VJ website API

The official website uses this VJ application for administrator sessions,
localized page and site content, destinations, blog posts, and release
publication. Backend Boot serves HTTP, SQLite stores the content and publication
records, and Alibaba Cloud OSS stores files. The website and VJ Blog use
separate databases and storage scopes.

## Run locally

Use a VJ executable that supports the current `backendBoot` package and the
public SQLite, crypto, and Markdown modules. From the repository root, set
`vj` to the executable path and point the API at a persistent SQLite file:

```sh
vj=/path/to/vj
mkdir -p "$HOME/.local/share/vj-website"
chmod 700 "$HOME/.local/share/vj-website"
export WEBSITE_API_DB="$HOME/.local/share/vj-website/website.sqlite3"
export WEBSITE_API_ADMIN_USERNAME=editor
export WEBSITE_API_ADMIN_PASSWORD_HASH="$(htpasswd -nBC 12 editor | cut -d: -f2-)"
"$vj" run --no-env website/api/server.vj
```

`htpasswd` prompts for the administrator password. Use a strong password that
fits bcrypt's 72-byte limit. The API accepts bcrypt hashes with costs 10 through
14. At startup the API seeds the English and Chinese site and page documents
and the shared destinations. An upgrade carries over saved branding, passwords,
sessions, posts, and release notes. The import runs once, so later starts preserve
CMS edits. A fresh database starts with empty publication feeds and downloads.
Provide the same username and hash on subsequent starts to preserve unexpired
sessions. Changing either value revokes existing sessions on the next start.

The listener binds to `127.0.0.1:8787`. Set `WEBSITE_API_PORT` to use a different
loopback port. The website and admin Vite servers proxy their API requests to
the listener. Go to the admin frontend's `/admin/` URL and sign in with the
configured credentials.

Build and run a checked program with the same environment:

```sh
"$vj" build website/api/server.vj --emit program -o /path/to/website.vjp
"$vj" run --no-env /path/to/website.vjp
```

## Serve behind HTTPS

Use the [website deployment guide](../DEPLOYMENT.md) to serve the frontend and
API on one browser origin. Keep the API on loopback and preserve the origin's
Host header in the proxy. Configure the VJ process with
`WEBSITE_API_SECURE_COOKIE=1` and set `WEBSITE_API_ORIGIN` to the exact HTTPS
browser origin, such as `https://example.com`, without a trailing slash.
For local HTTP, the origin defaults to the request's Host header. The public
site and admin can use separate development ports with their own same-origin
Vite proxies.

Restrict database directory and file access to the service account. Use a 0700
directory so session tokens, the password hash, and drafts stay private.
Use one API process per database and keep the database outside the static root.
The session cookie is HttpOnly, SameSite=Strict, and scoped to `/api/admin`.
Sessions expire after eight hours. Logout revokes the session immediately.
Login rate limits use `X-Real-IP` from the loopback reverse proxy, or the TCP
peer address when that header is absent. The proxy must overwrite `X-Real-IP`
with its client's address, as the supplied Nginx configuration does. Keep the
listener on loopback so remote clients cannot bypass that trusted boundary.

## API

| Method and endpoint | Response |
| --- | --- |
| `GET /api/health` | Readiness object |
| `POST /api/admin/login` | Accepts `username` and `password`, sets the cookie, and returns `{id, username}` |
| `GET /api/admin/session` | Current administrator identity |
| `POST /api/admin/logout` | Revokes and expires the cookie, returning 204 |
| `GET /api/admin/pages` | Page and locale index as `{items}` |
| `DELETE /api/admin/pages/:page` | Unpublish a custom page in every locale and remove its navigation entries. |
| `GET, PUT /api/admin/pages/:page/:locale` | Stored page document. Save publishes the locale's document immediately. |
| `GET, PUT /api/admin/site/:locale` | Stored site shell. Save publishes the locale's shell immediately. |
| `GET, POST /api/admin/destinations` | List as `{items}` or create a destination |
| `GET, PUT, DELETE /api/admin/destinations/:id` | Read, replace, or delete a shared HTTPS destination |
| `GET, POST /api/admin/posts` | List as `{items}` or create an editorial post |
| `GET, PUT, DELETE /api/admin/posts/:id` | Read, replace, or delete a post |
| `GET, POST /api/admin/releases` | List as `{items}` or create a release draft |
| `GET, PUT, DELETE /api/admin/releases/:id` | Read or edit a release. A draft can be deleted. |
| `POST /api/admin/releases/:id/{publish,withdraw}` | Change publication status and return the saved release |
| `GET /api/admin/assets` | List as `{items}` |
| `POST /api/admin/assets` | Accept a multipart file and store it in private OSS from the API process |
| `GET, HEAD /api/admin/assets/:id/download` | Stream a ready asset through the authenticated API |
| `DELETE /api/admin/assets/:id` | Remove an unreferenced asset and retire its final object |
| `GET /api/public/pages/:page/:locale` | Localized page document with resolved actions |
| `GET /api/public/site/:locale` | Localized site shell with resolved actions |
| `GET /api/public/{posts,releases}` | Published summaries as `{items}` |
| `GET /api/public/{posts,releases}/:slug` | Published detail with rendered `bodyHtml` |
| `GET /api/public/downloads/:product` | Published releases with confirmed files as `{items}` |
| `GET, HEAD /api/public/releases/:slug/assets/:assetId` | Redirect to signed OSS when configured or serve the published file through the API |
| `GET, HEAD /api/public/assets/:assetId` | Stream a referenced media asset through the API |

Use `Content-Type: application/json` for JSON writes. The API accepts JSON
bodies up to 1 MiB and multipart files up to 4 GiB. Page and site payloads use
the [shared content contract](../content/contracts.ts).
Each document uses locale `en` or `zh`. Posts use the existing Markdown editor
and return their English content. Release queries accept `?locale=en` or
`?locale=zh`; English is the default and the returned `locale` identifies
the translation served. Release notes can publish on their own. The Download
list shows a release once it has a confirmed toolchain bundle or VSIX.
Publication dates use UTC.

Use canonical artifact identities from the build. For example, the toolchain's
`v1.0.0-rc.1` for `macos-aarch64` accepts
`vj-v1.0.0-rc.1-macos-aarch64.tar.gz` and can include `SHA256SUMS`.
The extension's `0.2.156` accepts `vj-language-0.2.156.vsix`.
Select each bundle's actual target. The asset check confirms that OSS received
the declared bytes and MIME type and matches the producer's filename.
The publisher supplies build evidence and the checksum manifest.

All API errors use `{error, message}`. Invalid input returns 400, missing
authentication 401, rejected origins 403, missing public resources 404, state
conflicts 409, excessive login attempts 429, and object storage failures 503.

Post images use Markdown such as `![Cover](/api/public/assets/<id>)`.
A rendered image in a draft or published post prevents deletion. Only published
references or public CMS documents enable public access. Code examples and
ordinary links do not grant access. Unpublishing removes the post's authorization
for new requests. The browser receives media and release bytes from the Website
origin; OSS credentials and object URLs remain on the API process.

## Configure object storage

Set the following variables in the website API process environment to enable
asset upload, preview and download. Use `--no-env` when invoking VJ with
service-managed environment variables.

| Variable | Value |
| --- | --- |
| `WEBSITE_OSS_ENDPOINT` | HTTPS OSS endpoint reachable by the API process, preferably through the deployment's private network. The API derives the bucket host. |
| `WEBSITE_OSS_BUCKET` | Private OSS bucket name |
| `WEBSITE_OSS_PREFIX` | Website-owned prefix, such as `vj-website` |
| `WEBSITE_OSS_REGION` | Region, such as `cn-hangzhou` |
| `WEBSITE_OSS_ACCESS_KEY_ID`, `WEBSITE_OSS_ACCESS_KEY_SECRET` | Server-only Aliyun credential pair |
| `WEBSITE_OSS_ROLE_ARN`, `WEBSITE_OSS_STS_ENDPOINT` | Optional role and STS endpoint. The default endpoint is `sts.aliyuncs.com`. |
| `WEBSITE_OSS_STS_TOKEN` | Optional session token for a supplied temporary credential pair. Rotate that pair before it expires. |
| `WEBSITE_OSS_SCRATCH_DIR` | Website-only absolute directory for temporary credentials and HTTP metadata. Restrict it to the service account. |

Grant `oss:GetObject`, `oss:PutObject`, and `oss:DeleteObject` for the
website prefix. The API uses the same V4 signing and AssumeRole protocol as
VJ Blog with a website-specific credential scope and cache.

The browser sends a multipart request to the same-origin Website API. The API
validates the filename, MIME type and size, then writes the object with private
ACL using its server-side credentials. Set `WEBSITE_OSS_PUBLIC_ORIGIN=https://oss.vjlang.com` for the VJLang bucket.
The public release endpoint checks publication and ownership before issuing
a 307 redirect signed for the requested method for 30 minutes. Without a
public origin, the API serves the file itself. Media and admin reads use the API. No OSS CORS rule is needed. Keep the API's OSS
endpoint private to the deployment network where available. Release files and
media are limited to 4 GiB per upload.

On a versioned bucket, normal object deletes create delete markers. Configure
noncurrent-version retention for the website's object prefix according to the
bucket's recovery policy. The release producer's bundle filenames and manifest
remain the source for release publication.

## Verify

Run the TCP, SQLite and loopback TLS OSS checks with `htpasswd` and
`openssl` installed.

```sh
python3 website/api/tests/check_http.py "$vj"
```

The test exercises source and independently emitted VJP launches with
disposable databases. Its loopback TLS fixture verifies server-signed private
PUT/GET operations, STS credential scope, exact upload and download bytes,
absence of presigned browser requests, asset references and release withdrawal.
