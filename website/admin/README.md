# VJ Site Admin

The admin at `/admin/` uses the VJ website API for sign-in and editing.

- **Pages** edits English and Simplified Chinese documents, search metadata, and their ordered content. Preview shows local edits. Publishing replaces the selected locale's public document.
- **Site settings** edits localized site identity, navigation, footer, notices, and editorial labels.
- **Destinations** controls the shared URLs and visibility used across the site.
- **Blog posts** edits and publishes the site's editorial articles.
- **Releases** manages toolchain and VS Code extension versions and localized notes. Save a draft, attach ready files from the resource library, then publish or withdraw the release.
- **Resource library** sends the selected file to the same-origin Website API. The API stores the file in private OSS and returns it through same-origin routes.

Uploads accept 1 byte through 4 GiB. The request times out after 60 seconds
without progress. For files over 128 MiB, the storage step after browser upload allows 1900 seconds. **Retry upload** resends the file to the Website API. The
browser does not connect to OSS. See [OSS setup](../api/README.md#configure-object-storage)
for the server-side endpoint and credential settings.

Changing the version keeps attached files visible and blocks saving until
their names match the version again or the files are detached. A checksum
manifest can be saved in a draft. Publishing it requires a toolchain bundle.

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

The Website build writes this app to `website/dist/admin/`. The release keeps it at `web/admin/`, separate from `web/frontend/`, and maps `/admin/` plus `/admin/assets/` to that tree. Reverse proxy `/api/admin/` and `/api/public/` to the VJ service on the same origin so the browser can use its session cookie.

## Browser verification

Build the public site and admin and serve both independent asset trees with a
disposable Website API database and the loopback TLS fixture in
[`../api/tests/oss_fixture.py`](../api/tests/oss_fixture.py). Run
`node tests/check-cms-browser.cjs` with `ADMIN_ORIGIN` and `ADMIN_PASSWORD`.
The test uses a synthetic `editor` account, writes test-only content and
objects, and checks browser uploads remain same-origin. Set `PLAYWRIGHT_PATH`
and `CHROME_PATH` to use a local Playwright and Chrome installation.

Run `node --test tests/release-files.test.mjs` on Node 24 to check artifact
eligibility and version changes. With the admin preview running, set
`ADMIN_ORIGIN` to its origin and run `node tests/check-upload-recovery.cjs`.
The test starts a local Website API mock to exercise API failures, stalled
uploads and retry behavior without browser requests to OSS.

## Upstream

The shadcn UI primitives, responsive sidebar, mobile hook, Tailwind theme, and TypeScript setup are adapted from [satnaing/shadcn-admin](https://github.com/satnaing/shadcn-admin/tree/de00d9aecf83d50a2aba9770fdf25c4811b39281). The [MIT license](public/shadcn-admin-LICENSE.txt) is included in the source and static build.
