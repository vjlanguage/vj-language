# VJ Package Registry Ubuntu 24.04 deployment

This archive is the independent `packages.vjlang.com` service. It contains the
checked VJ API program, its Linux AMD64 runner, the React catalog build,
Nginx configuration, and a systemd unit. It contains no VJ source, compiler,
database snapshot, production secret, or TLS certificate.

## Prepare the host

Install the Ubuntu runtime packages and create a dedicated account:

```sh
sudo apt-get update
sudo apt-get install -y nginx libcurl4t64 ca-certificates
sudo useradd --system --home /var/lib/vj-registry --shell /usr/sbin/nologin vj-registry
```

Extract the archive outside the repository and install its application files:

```sh
sudo install -d -m 0755 /opt/vj-registry/bin /opt/vj-registry/program /opt/vj-registry/web
sudo install -m 0755 vj-registry/bin/vj-run /opt/vj-registry/bin/vj-run
sudo install -m 0644 vj-registry/program/registry-api.vjp /opt/vj-registry/program/registry-api.vjp
sudo cp -a vj-registry/web/. /opt/vj-registry/web/
sudo install -d -m 0755 /etc/vj-registry
sudo install -m 0644 vj-registry/deploy/vj-registry.service /etc/systemd/system/
sudo install -m 0644 vj-registry/deploy/nginx.conf /etc/nginx/sites-available/vj-registry
sudo ln -sfn /etc/nginx/sites-available/vj-registry /etc/nginx/sites-enabled/vj-registry
sudo install -d -o vj-registry -g vj-registry -m 0700 /var/lib/vj-registry /var/lib/vj-registry/oss
sudo install -m 0600 vj-registry/deploy/registry.env.example /etc/vj-registry/registry.env
sudoedit /etc/vj-registry/registry.env
```

Set `VJ_REGISTRY_OPERATOR_TOKEN` to a private random token shared only with the
operator publisher when publication is ready. Reuse the existing private OSS
bucket: copy its endpoint, bucket name, and region into the `VJ_REGISTRY_OSS_*`
settings. Set `VJ_REGISTRY_OSS_PREFIX=vj-packages` with the other OSS settings,
separate from the website's
`vj-website` prefix. Supply credentials authorized for signed upload, inspection,
copy, download, and cleanup under `vj-packages/`; set the absolute scratch
directory separately. Keep the environment
file and SQLite database outside the document root. When the OSS settings are
empty, public catalog reads still work and the catalog starts empty.

The Nginx site listens on port 8081 and proxies `/api/` to the API's loopback
port 8797. Configure the existing TLS ingress for `packages.vjlang.com` to
forward to this listener, preserving the Host header. The registry has its own
service account and SQLite database; it does not use the website CMS database.

## Start and verify

```sh
sudo systemctl daemon-reload
sudo nginx -t
sudo systemctl enable --now vj-registry.service nginx
curl --fail http://127.0.0.1:8081/api/health
curl --fail http://127.0.0.1:8081/api/v1/packages
curl --fail http://127.0.0.1:8081/
curl --fail http://127.0.0.1:8081/llms.txt
curl --fail http://127.0.0.1:8081/agent-install.txt
```

Review `journalctl -u vj-registry.service` if startup fails. Back up
`/var/lib/vj-registry/catalog.sqlite3` before replacing a running artifact.
The operator publisher is a separate private tool; no package is published by
installing this archive.
