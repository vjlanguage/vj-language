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
uploads and file reads go through same-origin Website API routes; configure no
OSS CORS rule for the admin browser. The API accepts files up to 63 MiB. After
restarting the API, upload a test image in Resource library, wait for Ready and
compare the downloaded file with the original.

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
