# VJ Blog frontend architecture

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

VJ Blog is a separated React/Vite frontend backed by the component-native
`std.httpRouter` JSON API.

```text
React/Vite client  -- JSON/HTTP + Bearer JWT -->  VJ HTTP API  --> SQLite/files
```

## Release architecture

- `client/dist` is served as a static React SPA.
- `api.vj` is the only VJBlog runtime entrypoint.
- A same-origin reverse proxy serves the SPA and forwards `/api` and `/health`
  to the API, with extensionless routes falling back to `index.html`.
- Separate-origin deployments set `VITE_API_BASE_URL` at build time and an
  exact `VJBLOG_CORS_ORIGIN` at the API.

There is no server-rendered page or admin compatibility runtime in the
maintained package. The former SSR surface was removed as a breaking product
boundary; new features belong in React and the JSON API.

## Runtime ownership

React owns navigation, loading/empty/error/404 states, document title, public
presentation, and the rich-text display allowlist. The VJ HTTP layer owns SQLite,
content visibility, authorization, media policy, Markdown rendering/storage,
and migrations.

Protected resource calls send `Authorization: Bearer` using a short-lived
access token held in a Web Worker. In the same-origin deployment, a Secure,
HttpOnly refresh cookie scoped to `/api/auth` restores the session after
reload. Preserve the public Host header when proxying requests. In
separate-origin deployments the Worker holds both tokens in memory for the
lifetime of the page. See the [authentication contract](API_CONTRACT.md#authentication-contract-apiauth).

## Development

```bash
npm --prefix vjblog/client ci
make vjblog-dev
```

The launcher builds the native API, prepares the development database, and
starts the API on port `3101`, the scheduled publication worker, and Vite on
port `5173`. Set
`VJBLOG_PORT`, `VJBLOG_CLIENT_PORT`, `VJBLOG_ROOT`, or `VJBLOG_API_URL` to
override local defaults.

The architecture and execution status are tracked in the
[VJBlog SSR removal Matrix](../docs/plan/vjblog-ssr-removal-matrix-2026-08-25.md)
and [batch task list](../docs/plan/vjblog-ssr-removal-batch-tasks-2026-08-25.md).
