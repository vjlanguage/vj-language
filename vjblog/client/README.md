# VJ Blog React client

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This directory is the frontend half of the VJ Blog starter. It is a React SPA
that consumes JSON from the VJBlog HTTP service; it does not use the VJ
template renderer and does not own blog data.

## Development

Run the VJ Blog API on port `3101`, then:

```bash
npm install
npm run dev
```

Vite listens on `5173` and proxies API, health, discovery and media routes to
`http://127.0.0.1:3101`. Set the development-only `VJBLOG_API_URL` process
variable to use another API endpoint. The production client does not inherit
that proxy setting: set `VITE_API_BASE_URL` at build time for a separate API
origin, or leave it empty for same-origin `/api` requests.

The API server port is controlled independently by `VJBLOG_PORT` and defaults
to `3101`. `GET /health` is available through the same development proxy and
returns HTTP `200` with `status: "ok"` when application directories and the
database are ready; an unhealthy application returns HTTP `500` with the same
diagnostic envelope. Run `npm run check:runtime-config` to verify the
development/production variable boundary.

## Tests

Run `npm test` for the Vitest unit suite. For browser regression testing,
migrate a disposable development-mode VJ Blog database, apply the browser
fixtures, then start the instance and run the suite:

```bash
sqlite3 /path/to/disposable/vjblog.db < tests/browserFixture.sql
VJBLOG_BROWSER_URL=http://127.0.0.1:3101 \
VJBLOG_BROWSER_EXECUTABLE=/path/to/chromium \
npm run test:browser
```

For a real Android browser flow, run the VJ API on host port `3101` with a
disposable database and apply `tests/browserFixture.sql`. Start the Vite client
on host port `5173` with `VJBLOG_API_URL=http://127.0.0.1:3101`, then forward
both ports to the connected phone before running the mobile E2E suite:

```bash
VJBLOG_API_URL=http://127.0.0.1:3101 npm run dev -- --host 0.0.0.0
# In another terminal:
adb reverse tcp:3101 tcp:3101
adb reverse tcp:5173 tcp:5173
VJBLOG_MOBILE_E2E_URL=http://localhost:5173 npm run test:e2e:mobile
```

Vite serves the frontend and proxies `/api` requests to the VJ API; the API
remains the only backend service in this setup.

The mobile test targets the connected OPPO `PLD110` and its `com.heytap.browser`
browser by default. Set `VJBLOG_MOBILE_E2E_DEVICE` or
`VJBLOG_MOBILE_E2E_BROWSER` to select another Android device or browser, and
`VJBLOG_MOBILE_E2E_URL` to change the local fixture URL. The suite uses the
TesterArmy `e2e` Android engine and verifies comment submission, administrator
login persistence when reopening a protected route, moderation, and public
display in the device browser. Runner artifacts are written to `.e2e/mobile/`.

The browser suite creates and moderates fixture comments, uploads a clipboard
image, publishes and recovers a page, exercises public and administrative
pagination, changes storage settings, revokes user sessions, retries
a WordPress attachment, and schedules publication from a non-UTC timezone.
Run each browser test file against a freshly
migrated database and its own listener when collecting acceptance evidence. Set
`VJBLOG_BROWSER_ADMIN` and `VJBLOG_BROWSER_PASSWORD` if the local fixture
uses credentials other than the development defaults.

To run all browser specs against an Ubuntu x86_64 release archive, use
Docker, SQLite, and curl from the client directory:

```bash
VJBLOG_BROWSER_EXECUTABLE=/path/to/chromium \
bash scripts/test-browser-release.sh /path/to/vjblog.tar.gz
```

The runner creates a separate database and loopback-only listener for each
spec, waits for the health endpoint, and removes the fixtures when the suite
exits. It raises the general request limit for those listeners so shared
loopback traffic does not interrupt browser scenarios. The comment-specific
spam protections still apply.

Run the private attachment browser test with the local HTTPS OSS fixture:

```bash
VJBLOG_BROWSER_EXECUTABLE=/path/to/chromium \
python3 ../tests/integration/test_private_attachments_browser.py /path/to/vjblog.tar.gz
```

Pass `--cleanup` to run the OSS cleanup queue browser test with seeded
objects. It verifies that retrying a failed object and running a queue batch
delete the corresponding objects from the local HTTPS fixture.

## Interface languages

The homepage and article index controls, public navigation, search dialog and results page, pagination controls, article outline,
return links, category and tag directories, archives, article metadata labels,
not-found pages, and the comment interface use bundled
English, Simplified Chinese, Hindi, Spanish, Modern Standard Arabic, French,
and Bengali dictionaries in `src/i18n.ts`. Arabic uses right-to-left layout. The reader
can choose a language in the header. The browser stores that preference
locally and uses its language settings on the first visit. English is the
fallback. The CMS language menu also applies to sign-in, navigation, list
pagination, and the comment queue filters, status labels, moderation controls,
and result summaries. Article content uses the
language entered by its author.

## shadcn/ui

The Vite app uses the official Radix Vega preset. The vendor component
sources live in `src/components/ui`. Keep blog-specific composition and styling
in the consuming pages and stylesheets. The Vitest suite checks application
JSX for direct use of native controls covered by these components.
To refresh the full component set
from the registry, run from this directory:

```bash
npx shadcn@4.23.0 add --all --overwrite --yes
```

## Production build

Run `npm run build` on the build host and include `dist/` in the Linux
deployment bundle. Set `VJBLOG_CLIENT_DIST` to that directory on the server.
The VJBlog service serves its static files on the API listener. VJBlog sets the
initial HTML's canonical URL, Open Graph metadata, redirects, and HTTP status.

Leave `VITE_API_BASE_URL` empty for a same-origin CMS. The frontend keeps the
access token in memory and restores it through the scoped HttpOnly session
cookie. Temporary API failures surface as retryable session errors.

To preview a build using a separate API origin on the development machine:

```bash
VITE_API_BASE_URL=https://api.example.com npm run build
npm run serve:separate-origin
```

Set the exact frontend origin in `VJBLOG_CORS_ORIGIN` on that API.

The public routes are API-backed: `/`, `/posts/:slug`, `/pages/:slug`,
`/categories`, `/tags`, `/search`, `/archive`, `/archive/:year`, and
`/archive/:year/:month`. List, search, and archive responses use the API's
string pagination fields; the client keeps page changes in the URL so refresh
and deep links retain the current view.

## Boundary

- React owns navigation, loading/empty/error/retry/404 states, document title,
  public presentation, and the `safeHtml.tsx` rich-text allowlist boundary.
  API failures retain their HTTP status and stable error code so missing
  content can render a real 404 state.
- The VJ API owns SQLite, content visibility, authentication, media, and JSON
  contracts.
- Production routes the CMS, API, and uploads through the same public origin.
- The release bundles the React build and checked VJBlog programs together.
