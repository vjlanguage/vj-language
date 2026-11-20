# VJ Blog React client

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This directory is the frontend half of the VJ Blog starter. It is a React SPA
that consumes JSON from the VJ Express application; it does not use the VJ
template renderer and does not own blog data.

## Development

Run the VJ Blog API on port `3101`, then:

```bash
npm install
npm run dev
```

Vite listens on `5173` and proxies the API, health and discovery routes to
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

After `npm run build`, `npm run serve:same-origin` starts the zero-dependency
production fixture on `4173`. It serves `dist/` and proxies `/api`, `/health`,
`/rss.xml`, `/feed.xml`, `/sitemap.xml` and `/robots.txt` to
`VJBLOG_API_URL`. It falls back to `index.html` for extensionless React
deep links. Set `VJBLOG_ROOT` to the API's data root to serve its
`/media/uploads/` files, and `VJBLOG_CLIENT_PORT` to use another local port.
For published article and page URLs the Vite and same-origin servers add a
canonical URL and Open Graph metadata to the initial HTML using the public
API. A missing article or page produces HTTP 404. Set
`VJBLOG_PUBLIC_ORIGIN` to the deployed public HTTP(S) origin on the API and
frontend server for consistent article, feed and sitemap URLs. Development
defaults to `http://127.0.0.1:5173`.

For a separate-origin deployment, build with the API origin embedded and run
`npm run serve:separate-origin` (Vite preview, default `4173`):

```bash
VITE_API_BASE_URL=https://api.example.com npm run build
npm run serve:separate-origin
```

The public client can use a separate API origin configured in
`VJBLOG_CORS_ORIGIN`. For the CMS, serve the SPA and API through the same
origin and preserve the browser's Host header. The Worker keeps the access
token in memory and restores it through the browser's scoped HttpOnly refresh
cookie. Temporary API failures surface as retryable session errors.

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
- The API-only React/Vite boundary is the maintained product path.
