# VJ website deployment

The public website and React admin require the VJ CMS API. Serve the application
at `/`, the admin at `/admin/`, and the API on the same browser origin.

## Build the web application

Run these commands from `website/`:

```sh
npm ci
npm --prefix admin ci
npm run lint
npm --prefix admin run lint
npm run build:all
mkdir -p ../dist
tar -czf ../dist/vj-website-web.tar.gz -C dist .
tar -tzf ../dist/vj-website-web.tar.gz
```

`dist/frontend/` and `dist/admin/` contain independent public and admin builds.
The manually dispatched [Website Build workflow](../.github/workflows/website-build-manual.yml)
runs the same frontend checks and uploads `vj-website-web`. It builds assets and
does not deploy a running service.

To produce the Ubuntu 24.04 full deployment archive, use
[`scripts/product/website/package_single_linux.sh`](../scripts/product/website/package_single_linux.sh)
with an AMD64 build root and the `dist/` build output. The package includes the
standalone API runtime, public and admin assets, Nginx and systemd configuration,
and a host installation guide. The shared
[artifact release SOP](../docs/guides/product-artifact-release-sop.md) covers
both this website and VJ Blog.

## Run the API

Follow the [API setup guide](api/README.md) to configure the persistent SQLite
database, administrator credentials, and website-owned OSS prefix. Use a VJ
executable qualified for the deployment host. Build the checked program with
the same producer used to run it, or run the source application from its package.
Deploy the web assets and API source from the same repository revision.
Keep the database, credential cache, and API program outside the static root.

Configure `WEBSITE_API_SECURE_COOKIE=1` and `WEBSITE_API_ORIGIN` for the exact
HTTPS browser origin. Keep the API on loopback. Page content, navigation,
release availability, and asset access come from this running process.

## Route browser requests

Extract the web archive into the static document root. Configure the server to
serve existing files and use these fallbacks:

- `/admin/*` uses `dist/admin/index.html`, including nested routes and refreshes.
- Public page routes use `dist/frontend/index.html`.
- `/assets/*` and public root files come from `dist/frontend/`; `/admin/assets/*` comes from `dist/admin/`.
- `/api/admin/`, `/api/public/`, and exact `/api/health` go to the VJ process.
- `/api` and `/api/` serve the language and API documentation page.
- Missing files under `/assets/` and `/admin/assets/` return HTTP 404.

The release package installs the public site at `web/frontend/` and the admin
at `web/admin/`. The standalone executable embeds those same independent trees
and serves each from its matching route. A proxy forwarding all traffic to the
executable may preserve the original path and query string. For a separate
API-only deployment, serve both web entry points and assets from the static
document root.

[deploy/nginx.conf](deploy/nginx.conf) supplies the static routes and reverse
proxy to loopback port 8787. Its public and admin roots point to separate
`frontend/` and `admin/` directories under the web artifact. Preserve Host and
overwrite `X-Real-IP` at the trusted proxy boundary. Configure HTTPS for the
production host. The browser uses same-origin API routes for uploads, media and
downloads; the API process alone accesses private OSS.

A static-only host cannot run this application. The language/API documentation
body is the separate surface intended for a future generated documentation site.
