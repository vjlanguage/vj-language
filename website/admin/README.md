# VJ Site Admin

The admin at `/admin/` uses the VJ website API for sign-in and editing.

- **Pages** edits English and Simplified Chinese documents, search metadata, and their ordered content. Preview shows local edits. Publishing replaces the selected locale's public document.
- **Site settings** edits localized site identity, navigation, footer, notices, and editorial labels.
- **Destinations** controls the shared URLs and visibility used across the site.
- **Blog posts** edits and publishes the site's editorial articles.
- **Releases** manages toolchain and VS Code extension versions and localized notes. Save a draft, attach ready files from the resource library, then publish or withdraw the release.
- **Resource library** sends the selected file directly to OSS using a signed upload. Wait until the API verifies the resource and marks it ready before attaching it to a release or website link.

## Development

Start the [website API](../api/README.md), then run these commands from this directory.

```sh
npm ci
npm run dev
```

Open `http://localhost:5173/admin/` and use the credentials configured for the API. The development server proxies `/api/admin/` and `/api/public/` to `http://127.0.0.1:8787`. Set `VJ_WEBSITE_API_TARGET` when developing against another local port.

## Build

```sh
npm run lint
npm run build
```

Serve `dist/` at `/admin/` and use `dist/index.html` as the fallback for admin routes. Reverse proxy `/api/admin/` and `/api/public/` to the VJ service on the same origin so the browser can use its session cookie.

## Browser verification

Build the public site and admin and serve the combined bundle with a disposable
Website API database and the loopback TLS fixture in
[`../api/tests/oss_fixture.py`](../api/tests/oss_fixture.py). Configure fixture
CORS for the browser origin and signed PUT headers. Run
`node tests/check-cms-browser.cjs` with `ADMIN_ORIGIN`, `ADMIN_PASSWORD`, and
`OSS_FIXTURE_ORIGIN`. The test uses a synthetic `editor` account and writes
test-only content and objects. Set `PLAYWRIGHT_PATH` and `CHROME_PATH` to use a
local Playwright and Chrome installation.

## Upstream

The shadcn UI primitives, responsive sidebar, mobile hook, Tailwind theme, and TypeScript setup are adapted from [satnaing/shadcn-admin](https://github.com/satnaing/shadcn-admin/tree/de00d9aecf83d50a2aba9770fdf25c4811b39281). The [MIT license](public/shadcn-admin-LICENSE.txt) is included in the source and static build.
