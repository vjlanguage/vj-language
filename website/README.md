# VJ Website

The VJ website covers the language, toolchain, release status, and VJ Blog.
Its content follows the [product direction](../README.md#direction-and-status)
and the [toolchain and deployment overview](../docs/design/vj-executable-ownership-2026-11-21.md).

Run `npm ci` and `npm run dev` from this directory. See
[Deployment](DEPLOYMENT.md) to build the web assets and connect the VJ API.

The [React admin](admin/README.md) manages editorial posts, release notes, and
site settings through the [dedicated VJ API](api/README.md). The API is a
`backendBoot` application with SQLite persistence and cookie sessions.
`npm run build:all` creates independent public and admin build trees at
`dist/frontend/` and `dist/admin/` after both projects' dependencies have been
installed.

## Public and CMS navigation checks

Use Node 24 for the resource tests. Run the browser checks against an isolated
deployment with both web applications and a seeded API. Set `PLAYWRIGHT_PATH`
and `CHROMIUM_EXECUTABLE_PATH` if the container provides Playwright Core and
system Chromium. Supply `ADMIN_USERNAME` and `ADMIN_PASSWORD` through the
environment.

```sh
node --test scripts/public-resource.test.mjs
WEBSITE_ORIGIN=http://localhost:8080 node scripts/check-public-browser.cjs
ADMIN_ORIGIN=http://localhost:8080 node admin/tests/check-cms-navigation.cjs
```

The public checks compare public and admin HTML, missing assets, API errors,
all localized page documents, deep links, mobile navigation and retry states.
The CMS checks cover drafts, destination filtering and language selection.
Run the same checks through a proxy forwarding all requests to the bundled
VJ process to verify its embedded web root independently of Nginx static files.
A source-only API process serves the API without bundled web assets.
