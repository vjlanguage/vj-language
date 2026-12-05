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
| `GET, PUT /api/admin/pages/:page/:locale` | Stored page document. Save publishes the locale's document immediately. |
| `GET, PUT /api/admin/site/:locale` | Stored site shell. Save publishes the locale's shell immediately. |
| `GET, POST /api/admin/destinations` | List as `{items}` or create a destination |
| `GET, PUT, DELETE /api/admin/destinations/:id` | Read, replace, or delete a shared HTTPS destination |
| `GET, POST /api/admin/posts` | List as `{items}` or create an editorial post |
| `GET, PUT, DELETE /api/admin/posts/:id` | Read, replace, or delete a post |
| `GET, POST /api/admin/releases` | List as `{items}` or create a release draft |
| `GET, PUT, DELETE /api/admin/releases/:id` | Read or edit a release. A draft can be deleted. |
| `POST /api/admin/releases/:id/{publish,withdraw}` | Change publication status and return the saved release |
| `GET, POST /api/admin/assets` | List as `{items}` or issue a browser upload ticket |
| `POST /api/admin/assets/:id/complete` | Verify the uploaded object and return the ready asset |
| `GET, HEAD /api/admin/assets/:id/download` | Redirect to a ready asset for the signed-in administrator |
| `DELETE /api/admin/assets/:id` | Remove an unreferenced asset and retire its final object |
| `GET /api/public/pages/:page/:locale` | Localized page document with resolved actions |
| `GET /api/public/site/:locale` | Localized site shell with resolved actions |
| `GET /api/public/{posts,releases}` | Published summaries as `{items}` |
| `GET /api/public/{posts,releases}/:slug` | Published detail with rendered `bodyHtml` |
| `GET /api/public/downloads/:product` | Published releases with confirmed files as `{items}` |
| `GET, HEAD /api/public/releases/:slug/assets/:assetId` | Short-lived redirect for a published release association |
| `GET, HEAD /api/public/assets/:assetId` | Short-lived redirect for a media asset referenced by a public CMS document |

Use `Content-Type: application/json` for writes. The API accepts JSON bodies
up to 1 MiB. Page and site payloads use the [shared content contract](../content/contracts.ts).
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
conflicts 409, expired upload tickets 410, excessive login attempts 429, and
object storage failures 503.

## Configure object storage

Set the following variables in the website API process environment to enable
asset upload, preview and download. Use `--no-env` when invoking VJ with
service-managed environment variables.

| Variable | Value |
| --- | --- |
| `WEBSITE_OSS_ENDPOINT` | Browser-reachable HTTPS OSS regional endpoint, such as `https://oss-cn-hangzhou.aliyuncs.com`. The API derives the bucket host. |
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

For a customer-managed KMS key, CopyObject also needs `kms:GenerateDataKey`
and `kms:Decrypt` on that key. Supply a credential pair, or externally issued
temporary credentials, with those permissions and omit `WEBSITE_OSS_ROLE_ARN`.
The built-in AssumeRole session policy restricts access to OSS object actions;
adding KMS permissions to the role alone does not expand that session policy.

On the bucket, configure a CORS rule for the exact admin browser origin. Allow
`PUT` and the request headers `content-type` and `x-oss-object-acl`.
The browser sends the selected file directly to the signed URL and calls
the API once the PUT finishes. A new ticket is available for failed or expired
uploads. Each PUT supports up to 5 GiB. The API checks the staged object via
HEAD and uses an ETag-conditioned same-bucket copy to produce the final object.
Final objects live at `<prefix>/objects/`; upload URLs authorize only their
single key under `<prefix>/staging/`. Media downloads preserve the original
filename, including spaces and Unicode. Use the release producer's bundle
filenames and manifest for release publication.

Set a lifecycle rule on `<prefix>/staging/` to expire temporary uploads
after one day. In a versioned bucket include noncurrent versions of staged
objects. The API records abandoned final copy cleanup before copying.
It retries owned cleanup at startup and while issuing new tickets.
On a versioned bucket, normal object deletes create delete markers.
Configure noncurrent-version retention for the website's object prefix
according to the bucket's recovery policy.

A stable website download URL checks the current publication and issues a
signed URL valid for two minutes. Withdrawal stops issuance immediately.
A previously issued link remains usable until its signed expiry.

## Verify

Run the TCP, SQLite and loopback TLS OSS checks with `htpasswd` and
`openssl` installed.

```sh
python3 website/api/tests/check_http.py "$vj"
```

The test exercises both source and independently emitted VJP launches with
disposable databases. Its local TLS fixture verifies signed headers, STS
credential scope, a direct upload over 64 MiB, conditional copy, exact
download bytes, asset references and release withdrawal.
