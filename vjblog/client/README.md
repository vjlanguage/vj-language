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

Vite listens on `5173` and proxies `/api` and `/health` to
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
production fixture on `4173`. It serves `dist/`, proxies `/api` and `/health`
to `VJBLOG_API_URL`, and falls back to `index.html` for extensionless React
deep links. Set `VJBLOG_CLIENT_PORT` to use another local port.

For a separate-origin deployment, build with the API origin embedded and run
`npm run serve:separate-origin` (Vite preview, default `4173`):

```bash
VITE_API_BASE_URL=https://api.example.com npm run build
npm run serve:separate-origin
```

The API must be started with the exact frontend origin in
`VJBLOG_CORS_ORIGIN`; it allows the `Authorization` header only for that
configured origin. The client sends `credentials: "omit"` and keeps the short-
lived access token plus rotated opaque refresh token inside a Web Worker. No
token is written to cookies, localStorage, sessionStorage, URLs, or ordinary
React state. A failed refresh clears Worker memory and returns the UI to the
signed-out state.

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
- VJ Express owns SQLite, content visibility, authentication, media, and JSON
  contracts.
- Production should put the SPA and API behind one public origin when possible;
  a cross-origin deployment needs an explicit API CORS policy.
- The API-only React/Vite boundary is the maintained product path.
