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

The combined `dist/` contains the public site, admin assets, and upstream license.
The manually dispatched [Website Build workflow](../.github/workflows/website-build-manual.yml)
runs the same frontend checks and uploads `vj-website-web`. It builds assets and
does not deploy a running service.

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

- `/admin/*` uses `dist/admin/index.html`.
- Public page routes use `dist/index.html`.
- `/api/admin/`, `/api/public/`, and exact `/api/health` go to the VJ process.
- Exact `/api` remains the language and API documentation page.

[deploy/nginx.conf](deploy/nginx.conf) supplies the static routes and reverse
proxy to loopback port 8787. Set its root to the installed web artifact. Preserve
Host and overwrite `X-Real-IP` at the trusted proxy boundary. Configure HTTPS
for the production host and allow that admin origin in the OSS CORS rule.

A static-only host cannot run this application. The language/API documentation
body is the separate surface intended for a future generated documentation site.
