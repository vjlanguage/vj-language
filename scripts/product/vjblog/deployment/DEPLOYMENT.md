# VJ Blog deployment on Ubuntu 24.04

This bundle upgrades the existing installation at `blog.vjlang.com`. It
contains a prebuilt React client, checked VJ programs, and the matching Linux
deployment runner, `vj-run`. VJ Blog signs and transfers OSS requests through its VJ plugin and
the runtime HTTPS client. The release uses neither Node.js nor Go on the server.
The server runs one VJ Blog service on port 3101. It serves the client, article
HTML, APIs, discovery documents, and media.
Nginx terminates TLS and forwards application requests to VJ Blog.

## Stage the release

1. Confirm the existing service account, service name, configuration and state
   directory. The examples use `vjblog`, `vjblog.service`,
   `/etc/vjblog/api.env`, and `/var/lib/vjblog`. The environment file and
   persistent state stay outside the release directory. Keep the existing
   public origin, JWT signing and verification keys, SQLite database, and
   OSS endpoint, bucket, prefix and credentials.
2. Extract the handoff. Select the architecture recorded by
   `dpkg --print-architecture`. Stage the matching archive in a fresh release
   directory. The commands below run from the extracted handoff directory.

   ```sh
   arch=$(dpkg --print-architecture)
   case "$arch" in amd64|arm64) ;; *) exit 1 ;; esac
   release=$(sudo mktemp -d /opt/vjblog-release.XXXXXX)
   sudo chmod 0755 "$release"
   sudo tar -xzf "linux-$arch.tar.gz" -C "$release" --strip-components=1 \
       --no-same-owner
   test "$(cat "$release/ARCHITECTURE")" = "$arch"
   test -x "$release/runtime/bin/vj-run"
   test -f "$release/client/dist/index.html"
   ```

3. Ensure the service environment uses `VJ_ENV=production`,
   `VJBLOG_ROOT=/var/lib/vjblog` (or your existing state path), and
   `VJBLOG_PUBLIC_ORIGIN=https://blog.vjlang.com`. For an OSS installation,
   fill in the [OSS configuration](#oss-config) before restarting the service.
   Set `VJBLOG_HOST=127.0.0.1` if the environment file overrides the bind address.
   Check the existing unit and its drop-ins for old frontend, transport or
   executable path overrides.

## Upload and download settings

Set these values in `/etc/vjblog/api.env`. The recommended production values below are also the defaults for unset or empty variables. Earlier builds used 128 MiB files, 129 MiB requests and 300-second signatures. Existing explicit values take precedence after upgrade.

```ini
VJBLOG_MAX_UPLOAD_MB=4096
VJBLOG_MAX_REQUEST_BODY_MB=4097
VJBLOG_OSS_SIGN_EXPIRES=1800
```

- `MAX_UPLOAD_MB` uses MiB, from 1 through 4096 per file (4,294,967,296 bytes).
- `MAX_REQUEST_BODY_MB` covers all files and multipart fields together. Allow at least 1 MiB above the file limit, up to 4097 MiB. Invalid or conflicting settings stop startup.
- `OSS_SIGN_EXPIRES` is the signed URL lifetime in seconds, from 1 through 3300. The default is 30 minutes. Role-based STS requests use one-hour sessions. An externally supplied session token must remain valid for the whole download window.

These limits cover regular media uploads and replacements. Private attachments retain their 10 MiB cap. WordPress imports retain 10 MiB locally and 32 MiB on OSS. Set `VJBLOG_OSS_PUBLIC_ORIGIN=https://oss.vjlang.com` for signed public media redirects.

Set `client_max_body_size 4097m;` and `proxy_read_timeout 1900s;` on the API location of each Nginx proxy, including the external TLS proxy. Allow enough temporary disk for buffered requests. The API buffers multipart bodies in memory and may hold multiple copies. Size RAM for concurrent uploads and test the intended maximum before allowing large transfers. Lower both limits on constrained hosts.

Run `sudo nginx -t && sudo systemctl reload nginx` and `sudo systemctl restart vjblog.service` after editing the files. Confirm a representative upload and compare the downloaded bytes. Inspect the public redirect for the configured host and `x-oss-expires=1800`. Keep signed URLs out of logs.

## OSS config

Both the API and publishing worker read `/etc/vjblog/api.env`. Merge these
lines into the existing file and retain its service configuration and JWT keys.
Replace the two credential placeholders with the VJ Blog RAM credentials from
the server's secret store. Keep the environment file owned by root with mode
`0600`.

```ini
VJBLOG_OSS_REGION=oss-cn-shanghai
VJBLOG_OSS_BUCKET=vjlang
VJBLOG_OSS_PREFIX=vjblog
VJBLOG_OSS_ENDPOINT=https://oss-cn-shanghai-internal.aliyuncs.com
VJBLOG_OSS_PUBLIC_ORIGIN=https://oss.vjlang.com
VJBLOG_OSS_ACCESS_KEY_ID=REPLACE_WITH_VJBLOG_ACCESS_KEY_ID
VJBLOG_OSS_ACCESS_KEY_SECRET=REPLACE_WITH_VJBLOG_ACCESS_KEY_SECRET
```

Keep the original bucket and prefix if this installation already has OSS media.
The API adds the bucket to the regional endpoint, so this example signs
requests to `vjlang.oss-cn-shanghai-internal.aliyuncs.com`. The server needs
VPC access to that endpoint. Public image requests use `oss.vjlang.com`,
whose existing Nginx proxy forwards to the internal bucket host. Preserve
the object path and query string, including `x-oss-process` for image styles.
The bundled units point `VJBLOG_OSS_IMAGE_STYLES_FILE` at
`/opt/vjblog/config/oss-image-styles.json`. The style names in that file
must exist on the selected bucket.

If the installation uses an STS role, also set
`VJBLOG_OSS_ROLE_ARN` to the existing RAM role ARN. The source RAM
credentials must be allowed to assume that role. The plugin defaults to
`sts.aliyuncs.com`. Preserve `VJBLOG_OSS_STS_ENDPOINT` only if the
installation uses a custom STS endpoint. Leave `VJBLOG_OSS_STS_TOKEN` unset
when using a role so VJ Blog can refresh credentials itself. Grant the
identity used for OSS object requests read, write, and delete access under
the configured prefix. Remove the retired `VJBLOG_OSS_TRANSPORT` variable.

Install TLS support and verify server-side connectivity before enabling uploads.

```sh
sudo apt-get install libcurl4t64 ca-certificates
getent hosts vjlang.oss-cn-shanghai-internal.aliyuncs.com
sudo systemctl restart vjblog.service
sudo journalctl -u vjblog.service -u vjblog-publish.service -n 100 --no-pager
```

Run the restart after installing and migrating the release. Sign in at
`/admin/plugins` and click **Check Alibaba Cloud OSS**. The check uploads a
probe, verifies it can be read, and deletes it. When it succeeds,
under **Storage settings**, select **Enable Alibaba Cloud OSS for new uploads**,
choose **Alibaba Cloud OSS** under **Default for new uploads**, and click
**Save storage settings**. An upgrade keeps the previous selection in SQLite,
so complete this step if the old installation defaulted to local storage.
Keep the local provider enabled if the site also uses it for new uploads.

Upload a small test image in a draft and verify its preview. Once the image
is public, confirm the browser loads it via `https://oss.vjlang.com`.
Draft image access continues through VJ Blog's authenticated media route.
If the plugin reports missing configuration, check the API unit's
`EnvironmentFile`, the required values above, and whether it was restarted.
If the connection check fails with configuration present, check VPC routing,
TLS trust, the RAM or STS role permissions, and the bucket prefix. If uploads
succeed and public images fail, check the Nginx proxy and the configured OSS
image styles.

## Switch and migrate

1. Enter a maintenance window. Record whether the existing publishing schedule
   is enabled. If it uses systemd, stop `vjblog-publish.timer` before stopping
   `vjblog-publish.service`. Pause any existing cron schedule. Stop the VJ Blog
   and client units and any separate legacy writer. Back up the complete
   persistent state once writes have stopped, including the SQLite files and
   local media. Back up the current unit definitions, configuration and Nginx
   site. Keep permissions on all backups that contain credentials.
2. Preserve the existing application directory or symlink and point
   `/opt/vjblog` at the staged release.

   ```sh
   backup=/opt/vjblog-before-$(date -u +%Y%m%dT%H%M%SZ)
   sudo mv /opt/vjblog "$backup"
   sudo ln -s "$release" /opt/vjblog
   sudo install -m 0644 /opt/vjblog/deploy/vjblog.service /etc/systemd/system/vjblog.service
   sudo install -m 0644 /opt/vjblog/deploy/vjblog-migrate.service /etc/systemd/system/vjblog-migrate.service
   sudo systemctl daemon-reload
   sudo systemctl start vjblog-migrate.service
   sudo systemctl enable --now vjblog.service
   curl -fsS http://127.0.0.1:3101/health
   ```

   The migration and API units run checked `.vjp` programs with `vj-run` as the
   service user. The application bundle supplies the runner, precompiled
   programs, frontend assets, and service configuration.
   The `curl` command is an optional local readiness check. Resolve any failure
   before allowing traffic. Inspect
   `journalctl -u vjblog-migrate.service -u vjblog.service` for diagnostics.
3. In the HTTPS virtual host, point the application upstream to 3101. If a
   previous release already uses that port, keep that upstream. Preserve the TLS
   settings, HTTP-to-HTTPS redirect, ACME webroot, and upload limits. Forward the
   canonical public host, cookies and authorization.

   ```nginx
   location / {
       proxy_pass http://127.0.0.1:3101;
       proxy_set_header Host $host;
       proxy_set_header X-Forwarded-Proto $scheme;
       proxy_set_header X-Real-IP $remote_addr;
       client_max_body_size 4097m;
       proxy_read_timeout 1900s;
   }
   ```

   Run `sudo nginx -t` before reloading Nginx. Disable
   `vjblog-client.service` once the proxy and release have passed the checks
   below. Keep its previous definition and runtime available through your
   agreed rollback window if the previous release used them. After that window,
   remove the retired client unit. Node.js can be removed from the server if
   other applications on the host have no dependency on it.

## Public-read throughput with multiple API processes

For a read-heavy deployment with many client addresses, run three API
processes on distinct loopback ports. Give each process the same application
root, SQLite database and configured Ed25519 signing key pair, with a
separate runtime scratch directory. Run migrations and scheduled publication
once against the shared database. On Linux ARM64, give each process a distinct
CPU affinity mask containing one CPU from the service's effective CPU set. The
tested floating processes migrated frequently and accumulated more runnable
wait as replica count increased; per-replica affinity removed those migrations
and reduced runnable wait. The same placement raised Rust four-process scaling
from 1.154 to 1.305 for the interpreter and from 1.229 to 1.260 for Cranelift.
For the tested C++ producer, it improved absolute four-process throughput by
3.6% and reduced CPU cost, while the four-to-three scaling ratio did not
significantly change. Treat these as deployment results for the measured Linux
ARM64 workload, not guarantees for other CPU topologies.

Install the API instance template and create one environment file per port.
The instance files contain only per-process settings; keep credentials in the
shared `/etc/vjblog/api.env` file.

```sh
sudo install -m 0644 /opt/vjblog/deploy/vjblog-api@.service /etc/systemd/system/vjblog-api@.service
sudo install -d -m 0755 /etc/systemd/system/vjblog-api@3101.service.d
sudo install -d -m 0755 /etc/systemd/system/vjblog-api@3102.service.d
sudo install -d -m 0755 /etc/systemd/system/vjblog-api@3103.service.d
sudo install -d -m 0755 /etc/vjblog
```

Create `/etc/vjblog/api-3101.env`, `/etc/vjblog/api-3102.env`, and
`/etc/vjblog/api-3103.env`. Set `VJBLOG_PORT` to the file's port and
`VJBLOG_OSS_SCRATCH_DIR` to `/run/vjblog-oss-api-<port>`. Keep these files
root-owned with mode `0600`. In each instance drop-in, set a different
`CPUAffinity` CPU chosen from the service's effective CPU set. The service
threads inherit that affinity. Do not assign the same CPU to multiple
instances when at least one distinct eligible CPU is available per process.

```ini
[Service]
CPUAffinity=2
```

Use a different eligible CPU in each instance drop-in, then enable the
instances and point Nginx at their ports. Stop the single-instance service
first so it does not compete for the same requests or CPU allocation.

```sh
sudo systemctl daemon-reload
sudo systemctl disable --now vjblog.service
sudo systemctl enable --now vjblog-api@3101.service vjblog-api@3102.service vjblog-api@3103.service
```

Use the following configuration in Nginx's `http` context and point the HTTPS
virtual host at this upstream.

```nginx
upstream vjblog_api {
    hash $remote_addr consistent;
    server 127.0.0.1:3101;
    server 127.0.0.1:3102;
    server 127.0.0.1:3103;
    keepalive 32;
}
```

Set `proxy_pass http://vjblog_api;`, `proxy_http_version 1.1;`, and
`proxy_set_header Connection "";` in the API location. Preserve the public
Host, scheme and client IP forwarding shown above. Behind a trusted ingress,
configure Nginx to derive its client address from that ingress only.

In eight native macOS ARM64 public-read comparisons at concurrency 16,
the unchanged C++ runner with three processes reached 26,457 requests/s
through Nginx. The single-process Rust interpreter and Cranelift reached
22,865 and 24,175 requests/s through the same entry. This is a service
throughput result for 16 client identities. A separate resource capture
with three C++ processes measured about 685 MiB summed RSS and
0.159 ms CPU per validated response.

Client affinity preserves the application's per-client counters while the
upstream set is healthy and stable. Process restarts, failover, or membership
changes can reset a client's local counter. Deployments requiring quota
continuity across those events need a shared quota owner. A workload
dominated by one client IP is assigned to one upstream.

## Schedule publication and OSS cleanup

The checked worker publishes due posts and reclaims retired OSS objects.
Run it regularly when OSS is enabled. If an existing timer or cron entry
runs the worker, update its command to
`/opt/vjblog/runtime/bin/vj-run --no-env /opt/vjblog/.vjbuild/worker.vjp`.
Use the API service account and environment. For a one-shot scheduler, set
`VJBLOG_WORKER_INTERVAL_MS=0` in the environment file or leave it unset.

After migration, resume the established publication schedule or install the
bundled timer. Enable only one schedule. The bundled timer runs the worker
once per minute.

```sh
sudo install -m 0644 /opt/vjblog/deploy/vjblog-publish.service /etc/systemd/system/vjblog-publish.service
sudo install -m 0644 /opt/vjblog/deploy/vjblog-publish.timer /etc/systemd/system/vjblog-publish.timer
sudo systemctl daemon-reload
sudo systemctl enable --now vjblog-publish.timer
sudo systemctl start vjblog-publish.service
```

## Verify

- Check `/health`, `/api/navigation`, `/rss.xml` and `/sitemap.xml` over HTTPS.
- Load the homepage and verify its hashed JS and CSS requests succeed.
- Use a published article URL to check the canonical URL and Open Graph title
  in the initial HTML. Confirm that a missing article gives HTTP 404 and that
  an existing legacy URL redirects to its current article.
- Sign in and reload the admin page. Paste a disposable image into the editor
  and verify it appears in the preview. If OSS is active, check that style
  requests use the configured public OSS domain. Remove the disposable
  upload with the media manager after verification.

## Upgrade and roll back

Stage every update in a fresh release directory. A VJ runner upgrade
requires a set of API, migration, and scheduled publishing programs from its
paired compiler. Switch the whole archive together and keep the previous release
and pre-migration state until the new release is accepted.

To roll back, pause the publishing schedule before stopping the worker and
application. Keep a separate copy of the current state and restore the
previous application path and systemd/Nginx configuration. If the previous
program cannot use the migrated state, restore the backup taken before
migration and reconcile any writes made since that backup. Verify the
restored services before accepting traffic, then resume the previous
publishing schedule if it was enabled.
