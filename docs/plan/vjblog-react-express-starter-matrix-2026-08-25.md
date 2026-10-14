# VJ Blog React + VJ Express Starter Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Active execution baseline
**Date:** 2026-08-25
**Authority:** [vjblog frontend architecture](../../vjblog/FRONTEND_ARCHITECTURE.md)
**Scope:** `vjblog/` React/Vite client, VJ Express API, SSR compatibility entry, package and deployment evidence

> Current decision: SSR and the server-rendered admin surface are being
> removed. Use the [SSR removal matrix](vjblog-ssr-removal-matrix-2026-08-25.md)
> and [SSR removal batch tasks](vjblog-ssr-removal-batch-tasks-2026-08-25.md)
> as the execution authority. The compatibility wording below is historical
> starter evidence and does not authorize retaining SSR.

## 1. Decision

The target architecture for `vjblog` is React SPA + VJ Express JSON API. SSR
is no longer the design center for the new frontend, but `app.vj` and the
existing SSR admin surface must remain as compatibility paths until React and
the API have independent acceptance evidence.

```text
React/Vite client  ->  JSON/HTTP  ->  VJ Express API  ->  SQLite/files
       |                                      |
       +-- static deployment                  +-- auth, visibility, content, media
```

This matrix does not treat “the page renders” as completion. Every closed cell
must have:

1. a clearly identified code owner;
2. one positive test and at least one failure/boundary test;
3. VM or real HTTP evidence;
4. macOS verification, with a Linux container substitute;
5. synchronized documentation, npm package, and deployment boundaries.

## 2. Status vocabulary

- `done`: the slice is implemented and has verification evidence;
- `partial`: a runnable base exists, but a contract or coverage gap remains;
- `open`: not executed yet;
- `blocked`: a prerequisite prevents execution.

## 3. Frozen batch matrix

| Batch | Scope | Matrix cells | Depends on | Exit result |
| --- | --- | --- | --- | --- |
| VJBLOG-B01 | package root, configuration, and API contract | M01-M03 | none | clean root, stable JSON contract, frozen error/pagination contract |
| VJBLOG-B02 | API dependency graph and public reads | M04-M06 | B01 | API no longer pulls in the SSR/admin handler closure; public data surface is complete |
| VJBLOG-B03 | React public site | M07-M09 | B01, B02 | home, detail, page, category, tag, and search experiences run independently |
| VJBLOG-B04 | authentication and React admin | M10-M12 | B02, B03 | login, sessions, CSRF, and CMS CRUD have JSON/API and React acceptance |
| VJBLOG-B05 | deployment, npm, and cross-platform release | M13-M15 | B02-B04 | source install, static deployment, API deployment, and package contents are reproducible |
| VJBLOG-B06 | parity, SSR retirement, and GA | M16-M18 | B05 | SSR has an explicit compatibility boundary and SPA/API is the default product path |

## 4. Frozen residual matrix

| Cell | Boundary | Batch | Required closure | Status |
| --- | --- | --- | --- | --- |
| M01 | package/runtime root and asset paths | B01 | source checkout, npm package, and clean runtime use one root-path policy | done |
| M02 | public JSON schema and pagination | B01 | response envelopes, nulls, error codes, pagination, and dates are fixed and tested | done |
| M03 | client/API environment contract | B01 | Vite dev proxy, production API base, port, and health contract documented | done |
| M04 | API handler dependency graph | B02 | the API entrypoint does not import the SSR/admin web handler closure | done |
| M05 | public read API coverage | B02 | posts, post, pages, categories, tags, search, archive, and feed boundaries owned | done |
| M06 | API security and transport surface | B02 | health, headers, CORS, and rate/error policy have explicit environment behavior | done |
| M07 | React application shell | B03 | routing, loading, empty, 404, network error, and document title | done |
| M08 | public content experience | B03 | list/detail/page/taxonomy/search and pagination use API only | done |
| M09 | content rendering safety | B03 | Markdown HTML policy, links/images, XSS and unsafe HTML tests | done |
| M10 | auth/session JSON contract | B04 | login/logout/session expiry and unauthorized responses are API-owned | done |
| M11 | admin API capability | B04 | posts/pages/taxonomy/media/settings CRUD and validation are covered | done |
| M12 | React admin application | B04 | admin workflows have independent React UI and end-to-end evidence | done |
| M13 | same-origin deployment | B05 | static SPA plus `/api` reverse proxy and SPA fallback are documented/tested | done |
| M14 | separate-origin deployment | B05 | CORS, credentials, CSRF and allowed-origin policy are explicit and tested | done |
| M15 | npm/source release boundary | B05 | package contains source starter, excludes runtime data/dependencies/build output | done |
| M16 | public SSR/SPA parity | B06 | canonical public scenarios produce equivalent visible/content contracts | done |
| M17 | admin SSR/React parity | B06 | admin scenarios retain authorization and mutation semantics | done |
| M18 | SSR retirement and GA gate | B06 | default docs/deployment use SPA/API; SSR removal or compatibility policy is recorded | done |

Current denominator: **18 cells**. Current state: **18 done, 0 partial, 0 open**.

## 5. Batch task queue

### VJBLOG-B01 — Contract and root stabilization

- [x] `VJBLOG-B01-T01` Define one runtime-root resolver for source checkout,
  npm package and deployed API; add a clean-machine fixture that proves
  `data/`, `content/` and media paths do not resolve from the caller's cwd.
- [x] `VJBLOG-B01-T02` Freeze public JSON envelopes for list/detail/page and
  taxonomy responses, including string-vs-number pagination, absent values,
  dates, 404 and 500 responses.
- [x] `VJBLOG-B01-T03` Add machine-readable schema validation or generated
  client types on top of the versioned API contract. The React client must not
  silently drift from the checked-in contract.
- [x] `VJBLOG-B01-T04` Separate development proxy configuration from
  production `VITE_API_BASE_URL`; document port and health behavior.

**Required evidence:** `zig build`, client type/build gate, clean-machine API
smoke, contract test output, npm dry-run file inventory.

#### VJBLOG-B01-T01 evidence

The runtime now distinguishes `BlogConfig.packageDir` (immutable code/templates
and admin assets) from `BlogConfig.rootDir` (mutable data/content/media and
SQLite). `configForRuntime` passes the package directory explicitly even when
`VJBLOG_ROOT` points outside the package. SSR views and admin static assets are
registered from that package directory; `prepareBlogApplication` rejects a
package missing its templates or admin assets, and no route relies on the
caller's cwd.

The required gates passed on macOS:

- `zig build`;
- `make check-vjblog-clean-machine-onboarding` with a temporary copied package,
  temporary `HOME`, temporary `VJBLOG_ROOT`, and a temporary caller cwd;
- clean-machine app startup prewarmed `13` templates and created the database,
  content, media, uploads, and derived directories under the isolated runtime
  root;
- `tests/integration/testConfigPaths.vj` passed all package/runtime separation
  assertions directly in the VM;
- `git diff --check`.

### VJBLOG-B01-T02 evidence

`vjblog/API_CONTRACT.md` now records `public-read-v1`: exact envelopes and
fields for posts, post detail, pages, categories, and tags; `page`/`limit`
normalization; string serialization for IDs/counts/pagination; empty-value and
date rules; and the `400`/`404`/`500` error contract. The React API module now
exports matching `PostSummary`, `Post`, `Page`, `TaxonomyItem`, and
`PostsPayload` types plus typed accessors for all current public read endpoints.

The focused runner
`tests/integration/publicReadApiContract.vj` passed against a temporary npm
package layout with a real VJ Express dependency. Its HTTP dispatch coverage
passed list/detail/page/category/tag success responses, string wire fields,
stored HTML boundaries, and missing post/page `not_found` responses. The test
fixture was also corrected to use the runtime's canonical `server_id` and
`conn_id` event fields.

### VJBLOG-B01-T03 evidence

`client/api-contract.json` is the machine-readable `public-read-v1` schema
source for the public response envelopes and fields. The dependency-free
`client/scripts/generate-api-types.mjs` validates schema references and required
properties, then generates `client/src/api.generated.ts`. The React API module
imports and re-exports those generated types, and `npm run check:api-contract`
fails when the generated file is stale.

### VJBLOG-B01-T04 evidence

The Vite config keeps the development-only `VJBLOG_API_URL` proxy target for
`/api` and `/health`, while `src/api.ts` reads only the build-time
`VITE_API_BASE_URL` for production API origins. The VJ API port remains owned by
`VJBLOG_PORT` and defaults to `3101`; the client dev server defaults to `5173`.
The client README and package README document same-origin and separate-origin
behavior plus the `/health` `200` ready / `500` unhealthy contract.
`npm run check:runtime-config` verifies the proxy target, ports, and variable
separation against the loaded Vite config.

### VJBLOG-B02-T01 evidence

`api.vj` now owns a dedicated dependency chain through
`src/api/appBootstrap.vj`, `config/apiRoutes.vj`, `src/api/routes.vj`,
`src/api/handlers.vj`, and `src/api/readHandlers.vj`. The previous public
handler file is a compatibility wrapper; it no longer owns JSON business logic.
`scripts/checks/product/vjblog/check_vjblog_api_dependency_boundary.py` walks
the `api.vj` import closure and rejects the monolithic SSR/admin modules. It
passed with `32` VJ Blog modules and reported the SSR/admin handler closure
absent. `publicReadApiContract.vj` now boots the API-owned application so the
focused JSON contract test exercises this entry rather than the SSR app.

### VJBLOG-B02-T02 evidence

The API-owned read surface now covers posts, post/page detail, categories,
tags, search, archive index/year/month, JSON feed, and public site metadata.
Search and archive boundaries use explicit `400`/`404`/`500` JSON errors;
archive and search pagination keeps the contract's string wire fields. The
existing `/rss.xml` and `/feed.xml` XML routes remain discovery feeds while
`/api/feed` is the React JSON feed. `publicReadApiContract.vj` passed all
positive and invalid/missing cases for the new routes through the API-owned
application, and the client schema/types/build were regenerated and passed.

### VJBLOG-B02-T03 evidence

`src/api/appBootstrap.vj` now owns API error normalization and applies the
environment-specific security header policy. `src/api/transport.vj` defines the
same-origin default, explicit `VJBLOG_CORS_ORIGIN` behavior, 1 MiB request-body
limit, 100 requests/IP/minute rate limit, `Retry-After`, and request-id policy.
The API returns stable JSON errors for unmatched routes and includes
`X-Request-ID` plus the security headers on both success and error responses.
`GET /health` remains the readiness contract: `200` only when app and database
are ready, otherwise `500`. The focused API contract test passed these error,
request-id, JSON content-type, and security-header assertions.

### VJBLOG-B02-T04 evidence

`tests/integration/test_public_api_http.sh` starts `vjblog/api.vj` as a real
listener against an isolated runtime root and verifies `/health`, `/api/posts`,
unknown-route errors, invalid search input, unsupported methods, request-id and
security headers, then restarts the process with an explicit origin and checks
the CORS preflight response. `make check-vjblog-api-http` passed on macOS and
in the Ubuntu 22.04 `docker/linux-release` container after rebuilding the
Linux `vj` artifact; there is no local Linux build claim.

### VJBLOG-B03-T01 evidence

`client/src/App.tsx` now has explicit loading, empty, API failure with retry,
404 detail, unknown-route 404, and navigation states. `ApiError` preserves the
HTTP status and stable API error code so a missing post is not presented as a
generic network failure. The shell reads public metadata for the site title and
description while route-level effects keep home and post document titles
stable. `npm run build`, `npm run check:runtime-config`, and
`npm run check:api-contract` all passed.

### VJBLOG-B03-T02 evidence

The React client now consumes the frozen JSON API for post pagination, public
pages, category/tag indexes, search, archive index, year/month archive pages,
and archive pagination. `App.tsx` contains no VJ template imports or SSR data
access; route parameters and query strings are the only request inputs.
`npm run build`, `npm run check:runtime-config`, and
`npm run check:api-contract` passed after adding the routes and reusable
pagination boundary.

### VJBLOG-B03-T03 evidence

The backend Markdown contract removes raw HTML and executable URL schemes, then
adds the external-link and image policies. `tests/integration/
testMarkdownSecurityContract.vj` covers script tags, event attributes,
`javascript:` URLs, safe external links, `target="_blank"`, and
`rel="noreferrer"`. The React client no longer exposes direct rich-text sinks
from route components; `client/src/safeHtml.tsx` is the single allowlist-based
HTML boundary. It removes unknown elements, event attributes, unsafe URL
schemes, and non-allowlisted attributes, while preserving safe Markdown
structure and adding `noopener` to new-tab links.

### VJBLOG-B03-T04 evidence

The production client was built with `VITE_API_BASE_URL=http://127.0.0.1:3101`
and served by `vite preview` on port 4173, while a real VJ API listener ran on
port 3101 with `VJBLOG_CORS_ORIGIN=http://127.0.0.1:4173`. Browser smoke against
that split deployment verified the home post list, `/search?q=Hello&page=1`
results, `/archive` month index, `/posts/hello-vjblog` detail rendering, and
the same detail URL after a full refresh. Unknown routes and missing post API
resources both rendered the React 404 state. The visible DOM exposed semantic
banner/navigation/main landmarks, headings, form textbox/button, article and
status regions. Client build, runtime-config, API-contract, and the existing
unsafe-content regression test all passed; no direct rich-text sink exists
outside `client/src/safeHtml.tsx`.

### VJBLOG-B04-T01 evidence

The API now owns `POST /api/auth/login`, `GET /api/auth/session`, and
`POST /api/auth/logout` in `src/api/authHandlers.vj`. The contract uses the
existing HttpOnly `vjblog_session` cookie and SQLite session repository;
successful responses expose only a public user profile. Invalid JSON/input,
invalid credentials, missing cookies, inactive users, revoked sessions, and
expired sessions have stable JSON error codes. Logout is idempotent and clears
the cookie. `tests/integration/testApiAuthContract.vj` exercises the real
routed app and verifies persistence, cookie issuance/revocation, no password
hash leakage, unauthorized behavior, and expiry behavior. The session
repository now formats expiry timestamps in UTC so SQLite `CURRENT_TIMESTAMP`
comparisons are correct across local time zones.

The first B04-T02 security primitive is also in place: API auth responses issue
the readable `vjblog_csrf` cookie and `csrf_token`, while
`src/api/mutationSupport.vj` rejects missing or mismatched double-submit tokens
with JSON `403 csrf_invalid`.

The mutation surface is now real and versioned: `POST`, `PATCH`, and `DELETE`
routes cover posts, pages, categories, tags, and media; the admin-only settings
PATCH covers site identity, theme, selected brand media, and author profile
fields; media upload/replacement, preview, and bulk operations are also
available. They reuse the
existing normalization, validation, Markdown rendering, taxonomy assignment,
and session ownership paths where applicable. The routed
`tests/integration/testApiPostMutations.vj` flow proves CSRF rejection and
create/update/delete persistence for all four resource groups, plus public
post visibility after publish and removal. The same flow proves multipart
upload/replacement, authenticated preview, bulk alt-text update, bulk delete,
stored-file cleanup, and CSRF protection through the real routed app.

The B04-T03 React admin slice is complete: `/admin/login` uses the session API,
`/admin/posts` reads the authenticated editor inventory, and
`/admin/posts/new` plus `/admin/posts/:id` provide a separate React editor for
title, slug, excerpt, Markdown body, and draft/published status. `npm run build`
passes, and `src/api.ts` preserves a successful login's CSRF token when an
older in-flight session check finishes and synchronizes the token to the
same-origin readable cookie when the browser permits it.

A real clean-profile browser run on the isolated `localhost` same-origin
fixture proved the complete workflow: login, HttpOnly session persistence,
authenticated post-list rendering, new draft creation, editor rehydration,
published status transition, public React post visibility, and sign-out back to
`/admin/login`. The browser control environment did not retain the separate
non-HttpOnly CSRF cookie, so the API now requires the custom `X-CSRF-Token`
header in all cases and compares the cookie when present; this preserves CSRF
protection for cookie-restricted separate-origin clients. The routed auth
contract test covers double-submit, header-only, mismatched, and missing-header
cases.

### VJBLOG-B05-T03 evidence

`scripts/checks/product/vjblog/check_vjblog_npm_package.py` runs
`npm pack --dry-run --json` from the package root and asserts that the starter
source, React lockfile, generated API types, and contract documents are
included while runtime data, databases, `node_modules`, and client build
output are excluded. `make check-vjblog-npm-package` passed with an inventory of
348 source files.

### VJBLOG-B05-T01 evidence

`client/scripts/serve-same-origin.mjs` is a zero-dependency production fixture:
it serves the built `dist/`, proxies `/api` and `/health` to the configured VJ
API, preserves response headers including repeated cookies, and falls back to
`index.html` for extensionless SPA routes. After `npm run build`, real HTTP
smoke against the running API returned `200` for `/health`, `/api/posts`, and
`/admin/posts/new`; the latter returned the React `index.html` rather than a
server 404.

### VJBLOG-B05-T02 evidence

The separate-origin fixture is `npm run serve:separate-origin`, which serves
the built client with `vite preview` after `VITE_API_BASE_URL` is embedded at
build time. `src/api/transport.vj` requires an explicit
`VJBLOG_CORS_ORIGIN` and now advertises only that origin, cookie credentials,
the API mutation methods, and `X-CSRF-Token`. `make check-vjblog-api-http`
passed the real preflight contract and also confirmed that same-origin mode
does not emit CORS headers by default. The client sends credentials and the
double-submit CSRF header for authenticated mutations.

### VJBLOG-B05-T04 evidence

`make check-vjblog-linux-container` builds the React client on macOS and then
rebuilds it from a read-only repository copy inside the `node:22-bookworm`
Linux container. Both deterministic `dist/` manifests produced the same hash:
`31de8066937942a9e7c852dfddf64ae385486e3f307211b6a3e369a93837c446`.
This records Linux-container verification as the supported substitute for a
local Linux build; it does not claim a locally produced Linux native package.

### VJBLOG-B02 — API ownership and public read surface

- [x] `VJBLOG-B02-T01` Move JSON handlers into an API-owned module. The API
  entry must no longer import the monolithic SSR/admin handler module.
- [x] `VJBLOG-B02-T02` Complete public read routes needed by the starter:
  post list/detail, pages, categories, tags, search, archive and feed/metadata
  policy. Each route gets a positive and not-found/invalid-input case.
- [x] `VJBLOG-B02-T03` Define API error middleware, security headers, health
  readiness, request limits and observability fields for development and
  production.
- [x] `VJBLOG-B02-T04` Add real HTTP integration coverage for the API entry;
  in-process handler tests alone do not close this batch.

**Required evidence:** API dependency inventory, route matrix, real HTTP
responses, macOS and Linux-container runs.

### VJBLOG-B03 — React public product

- [x] `VJBLOG-B03-T01` Finish public shell states: loading, empty, 404,
  network failure, retry, navigation and document metadata.
- [x] `VJBLOG-B03-T02` Implement page, taxonomy, archive/search and pagination
  screens against the JSON API without importing VJ templates.
- [x] `VJBLOG-B03-T03` Establish the trusted-content rendering boundary:
  sanitized HTML or a narrowly specified safe renderer, external-link/image
  rules, and regression cases for unsafe content.
- [x] `VJBLOG-B03-T04` Add browser-level or equivalent built-client evidence
  against a running VJ API, including refresh/deep-link behavior.

**Required evidence:** client build, API-backed browser smoke, route/content
matrix, accessibility and unsafe-content regression results.

### VJBLOG-B04 — Authenticated API and React admin

- [x] `VJBLOG-B04-T01` Define login, logout, current-session, expiry and
  unauthorized JSON semantics; preserve server-side authorization ownership.
- [x] `VJBLOG-B04-T02` Expose post/page/category/tag/media/settings mutations as
  versioned JSON endpoints with validation and CSRF protection.
- [x] `VJBLOG-B04-T03` Implement React admin workflows incrementally, beginning
  with login, post list/editor and publish state transitions.
- [x] `VJBLOG-B04-T04` Port media upload, preview, bulk operations and settings
  only after their API contracts and authorization tests exist.

**Required evidence:** authenticated real HTTP flow, session/security tests,
mutation parity tests, React admin clean-profile smoke.

### VJBLOG-B05 — Deployment and npm release

- [x] `VJBLOG-B05-T01` Add a same-origin deployment fixture serving the built
  SPA and proxying `/api`, including client-side deep-link fallback.
- [x] `VJBLOG-B05-T02` Add a separate-origin fixture only after explicit CORS,
  credentials and CSRF policy is implemented and tested.
- [x] `VJBLOG-B05-T03` Verify npm package contents from a clean directory:
  starter source and lockfiles included; database, uploads, derived media,
  `node_modules` and build output excluded.
- [x] `VJBLOG-B05-T04` Document Linux container verification as the Linux
  substitute and record macOS plus container artifact hashes.

**Required evidence:** npm pack inventory, clean install/build, same-origin
smoke, separate-origin security smoke if enabled, macOS/Linux records.

### VJBLOG-B06 — Parity and SSR retirement

- [x] `VJBLOG-B06-T01` Freeze a canonical public scenario corpus and compare
  SSR and SPA/API content contracts, not only screenshots.
- [x] `VJBLOG-B06-T02` Compare admin authorization and mutation outcomes across
  SSR and React/API paths.
- [x] `VJBLOG-B06-T03` Choose and record one explicit policy: remove SSR, keep
  it as a documented compatibility package, or keep only a bounded admin
  fallback. No implicit dual product path is allowed.
- [x] `VJBLOG-B06-T04` Update README, package metadata, deployment examples and
  GA checklist; run the final clean-machine release gate.

**Required evidence:** parity matrix, legacy-route absence/presence gate,
release artifact inventory, final macOS/Linux-container acceptance.

### VJBLOG-B06-T01 evidence

`vjblog/tests/parity/public_scenarios.json` freezes six public scenarios:
home, post detail, categories, tags, search, and archive. The paired checker
`scripts/checks/product/vjblog/check_vjblog_public_parity.py` reads each API
response, then verifies the required content fields are present in the real
SSR HTML response, including visible text and rendered link attributes.

`make check-vjblog-public-parity` passed on macOS with the isolated artifact
root and two real VJ HTTP servers:

```text
[PASS] home: SSR and API content contract agree
[PASS] post-detail: SSR and API content contract agree
[PASS] categories: SSR and API content contract agree
[PASS] tags: SSR and API content contract agree
[PASS] search: SSR and API content contract agree
[PASS] archive: SSR and API content contract agree
public parity passed (6 scenarios)
```

The task also fixed the request-time configuration owner: public handlers now
resolve `configForRuntime` directly, preserving the configured package root
instead of re-entering `configFromRoot` and falling back to the checkout root.

### VJBLOG-B06-T02 evidence

`scripts/checks/product/vjblog/check_vjblog_admin_parity.py`, launched by
`make check-vjblog-admin-parity`, runs against isolated API and SSR HTTP
servers. It proves, in one disposable SQLite root:

- unauthenticated API admin reads return `401 unauthorized`, while SSR admin
  reads redirect to `/manageV2/login`;
- both login paths establish independent sessions and expose the same seeded
  admin post state;
- an API mutation without `X-CSRF-Token` returns `403 csrf_invalid`;
- SSR creates a draft post, the API observes it, the API publishes it, and SSR
  observes the published state;
- the API removes the fixture post after the comparison.

The real gate passed all eleven checks, ending with `admin parity passed`.

### VJBLOG-B06-T03 evidence

The explicit release policy is React SPA + VJ Express JSON API as the default
product path. Same-origin deployment is the default; separate-origin clients
must set an explicit API base and exact allowed CORS origin. `app.vj` and
`/manageV2` remain bounded legacy compatibility entries in this release and
are not expanded with new product features. Their eventual removal requires a
separately versioned breaking release.

The policy is recorded in `vjblog/FRONTEND_ARCHITECTURE.md` and
`vjblog/README.md`, so the package has one documented default instead of two
implicit frontend products.

### VJBLOG-B06-T04 evidence

`make check-vjblog-ga` passed on macOS with the isolated artifact root. The
gate covered native build, release artifact boundary, npm package inventory,
React API/runtime/build checks, clean-machine onboarding, real HTTP API,
public and admin parity, and Linux container client verification. The Linux
container is the accepted substitute for a locally unavailable native Linux
package; the client artifact hash matched the macOS build:

```text
vjblog_macos_client_dist_sha256=b7d73546b68c6b1a3e7e0095881252db9134e9a8885cc6225fe8c5121f60541d
vjblog_linux_container_client_dist_sha256=b7d73546b68c6b1a3e7e0095881252db9134e9a8885cc6225fe8c5121f60541d
vjblog_linux_container_status=OK
vjblog GA gate: PASS
```

## 6. Execution rules

1. Execute batches in order; within a batch execute tasks in listed order.
2. One task must have one owner, one focused test, one evidence record and one
   independent commit.
3. A partial cell cannot be marked done because a route or UI happens to work;
   its full closure condition must pass.
4. SSR code may remain during migration, but new React work must not add new
   SSR coupling.
5. Do not add compatibility aliases or duplicate business rules in React; fix
   the owning VJ/API boundary.
