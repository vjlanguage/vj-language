# VJ Website Ubuntu 24.04 deployment

This `amd64` archive contains separate `web/frontend` and `web/admin` trees,
the standalone VJ API executable, Nginx site configuration, systemd unit, and
this guide.
The API listens on loopback port 8787. Nginx serves the assets and proxies the
API on port 8080. Terminate HTTPS at the deployment's existing TLS proxy or
configure Nginx TLS for the public hostname.

## Install

Install the runtime packages and create the service account:

```sh
sudo apt-get update
sudo apt-get install -y nginx libcurl4t64 ca-certificates apache2-utils
sudo useradd --system --home /var/lib/vj-website --shell /usr/sbin/nologin vj-website
```

Extract the archive, then install its files:

```sh
sudo install -d -o root -g root -m 0755 /opt/vj-website
sudo install -m 0755 vj-website/vj-website /opt/vj-website/vj-website
sudo install -d -m 0755 /opt/vj-website/web/frontend /opt/vj-website/web/admin
sudo cp -a vj-website/web/frontend/. /opt/vj-website/web/frontend/
sudo cp -a vj-website/web/admin/. /opt/vj-website/web/admin/
sudo install -d -m 0755 /etc/vj-website
sudo install -m 0644 vj-website/deploy/vj-website.service /etc/systemd/system/
sudo install -m 0644 vj-website/deploy/nginx.conf /etc/nginx/sites-available/vj-website
sudo ln -sfn /etc/nginx/sites-available/vj-website /etc/nginx/sites-enabled/vj-website
```

On upgrades, merge the packaged `location ^~ /pages/` into any customized
website origin configuration and reload Nginx. Public custom-page requests must
reach the website service so withdrawn URLs return HTTP 404.

Create the administrator password hash and `/etc/vj-website/api.env` as root.
Set the public HTTPS origin exactly, with no path or trailing slash. Store the
environment file with mode `0600` and ownership `root:root`.

```sh
sudo htpasswd -nBC 12 editor
sudo install -m 0600 vj-website/deploy/api.env.example /etc/vj-website/api.env
sudoedit /etc/vj-website/api.env
sudo chmod 0600 /etc/vj-website/api.env
```

Replace the hash and origin placeholders in this environment file:

```ini
WEBSITE_API_ADMIN_USERNAME=editor
WEBSITE_API_ADMIN_PASSWORD_HASH=$2y$12$REPLACE_WITH_HTPASSWD_HASH
WEBSITE_API_ORIGIN=https://www.example.com
WEBSITE_OSS_ENDPOINT=
WEBSITE_OSS_PUBLIC_ORIGIN=https://oss.vjlang.com
WEBSITE_OSS_BUCKET=
WEBSITE_OSS_PREFIX=
WEBSITE_OSS_REGION=
WEBSITE_OSS_ACCESS_KEY_ID=
WEBSITE_OSS_ACCESS_KEY_SECRET=
WEBSITE_OSS_ROLE_ARN=
WEBSITE_OSS_STS_ENDPOINT=
WEBSITE_OSS_STS_TOKEN=
WEBSITE_OSS_SCRATCH_DIR=
```

Leave the OSS settings empty until the website-owned bucket, credentials, and
server-side endpoint are configured. Keep the database, environment file, and
temporary OSS credentials outside the static document root.

Uploads require a private bucket, region, credentials and an HTTPS endpoint
reachable by the API, preferably over the deployment's private network. The API
adds the bucket to the hostname. Set `WEBSITE_OSS_PREFIX=vj-website` and
`WEBSITE_OSS_SCRATCH_DIR=/var/lib/vj-website/oss`. Grant the service account
`oss:GetObject`, `oss:PutObject` and `oss:DeleteObject` on that prefix. Browser
uploads and admin previews use same-origin Website API routes. Public release
downloads redirect to a signed URL valid for 30 minutes. Bind the public HTTPS
host to the same bucket and forward the path and query unchanged. Configure no
OSS CORS rule for the admin browser. The API accepts files up to 4 GiB. After
restarting the API, upload a test image in Resource library, wait for Ready and
compare the downloaded file with the original.

## Upload and download settings

Set these values in `/etc/vj-website/api.env`. The recommended production values below are also the defaults for unset or empty variables. Earlier builds used 128 MiB files, 129 MiB requests and 300-second signatures. Existing explicit values take precedence after upgrade.

```ini
WEBSITE_MAX_UPLOAD_MB=4096
WEBSITE_MAX_REQUEST_BODY_MB=4097
WEBSITE_OSS_SIGN_EXPIRES=1800
```

- `MAX_UPLOAD_MB` uses MiB, from 1 through 4096 per file (4,294,967,296 bytes).
- `MAX_REQUEST_BODY_MB` covers all files and multipart fields together. Allow at least 1 MiB above the file limit, up to 4097 MiB. Invalid or conflicting settings stop startup.
- `OSS_SIGN_EXPIRES` is the signed URL lifetime in seconds, from 1 through 3300. The default is 30 minutes. Role-based STS requests use one-hour sessions. An externally supplied session token must remain valid for the whole download window.

The admin resource library reads the current limit from the API. Set `WEBSITE_OSS_PUBLIC_ORIGIN=https://oss.vjlang.com` to enable signed redirects for published releases.

Set `client_max_body_size 4097m;` and `proxy_read_timeout 1900s;` on the API location of each Nginx proxy, including the external TLS proxy. Allow enough temporary disk for buffered requests. The API buffers multipart bodies in memory and may hold multiple copies. Size RAM for concurrent uploads and test the intended maximum before allowing large transfers. Lower both limits on constrained hosts.

Run `sudo nginx -t && sudo systemctl reload nginx` and `sudo systemctl restart vj-website.service` after editing the files. Confirm a representative upload and compare the downloaded bytes. Inspect the public redirect for the configured host and `x-oss-expires=1800`. Keep signed URLs out of logs.

## Publish VJ Agent downloads

In the website admin resource library, upload the documentation MCP and Skills
archives using the Toolchain bundle category. Use the files from the matching VJ
toolchain release, for example `vjlanguage-docs-mcp-1.0.0-rc.3.tgz` and
`vj-skills-v1.0.0-rc.3.tar.gz`. In that toolchain release, attach the ready
files and publish the release. When adding assets to a published release,
withdraw it before editing its attachments, then publish it again.

Verify the two links on the public Downloads page and release details. Each
link should download the original archive. Upload the release's matching
`SHA256SUMS` when available.

## Start and verify

```sh
sudo systemctl daemon-reload
sudo nginx -t
sudo systemctl enable --now vj-website.service nginx
curl --fail http://127.0.0.1:8080/api/health
curl --fail http://127.0.0.1:8080/
curl --fail http://127.0.0.1:8080/admin/
```

Configure the public TLS proxy to forward to this Nginx listener and preserve
the browser `Host` header. Nginx overwrites `X-Real-IP` for API rate limiting.
The admin origin must match `WEBSITE_API_ORIGIN`. Review
`journalctl -u vj-website.service` after startup. Back up
`/var/lib/vj-website/website.sqlite3` before replacing the executable.

The archive does not contain production secrets or a database snapshot. It is
an installable application bundle; extracting it does not modify a running
server.
