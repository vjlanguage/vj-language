# VJBlog SSR Removal Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Complete — SSR-B06 complete
**Decision:** Remove the VJBlog SSR and server-rendered admin surface. The
maintained product becomes a React/Vite frontend backed by the VJ Express JSON
API.
**Scope:** `vjblog/` runtime, client, tests, package scripts, release checks,
and product documentation.

This matrix is the execution authority for SSR removal. It supersedes the
older compatibility wording in the React/API starter matrix for this removal
project. It does not change the VJ Express framework contract or the separate
JWT security matrix.

## 1. Inventory baseline

| Surface | Current baseline | Removal classification |
|---|---:|---|
| `vjblog/src/admin/` | 63 files, about 12,244 VJ lines | Remove completely |
| `vjblog/views/` | 128 templates, about 3,172 lines | Remove completely |
| SSR public/admin web modules | 5 files, about 904 VJ lines | Remove completely |
| SSR/full-app bootstrap and route glue | `app.vj`, `src/appBootstrap.vj`, `config/routes.vj` | Remove after API-only entry is proven |
| Legacy SSR session migration | `/api/auth/migrate-session`, legacy session repository/schema | Remove after migration shutdown gate |
| API transport/auth/repositories | Shared with React/API | Keep; refactor only where SSR-only code remains |
| React/Vite client and `api.vj` | Maintained target product | Keep and strengthen |

The baseline is an inventory estimate, not a deletion authorization. Every
cell below requires source inspection, focused verification, and a clean
dependency result before files are removed.

## 2. Removal matrix

| ID | Area | Owner surface | Required outcome | Evidence | Status |
|---|---|---|---|---|---|
| SSR-M01 | Product decision | README, package metadata, release docs | React/Vite + JSON API is the only supported VJBlog product path | Documentation scan and package manifest review | partial |
| SSR-M02 | API independence | `vjblog/api.vj`, `scripts/checks/product/vjblog/check_vjblog_api_dependency_boundary.py` | API import closure contains no SSR/admin handler or template module | Dependency-boundary gate | done |
| SSR-M03 | API route completeness | `vjblog/config/apiRoutes.vj`, `vjblog/src/api/routes.vj` | All maintained public/auth/admin JSON routes are registered by `api.vj` | Route inventory plus real HTTP matrix | done |
| SSR-M04 | React admin parity | `vjblog/client/src/`, API HTTP tests | React covers login, session, list, read, create, update, publish, media, and logout flows required by the product | Real API and browser/client build checks | done: API mutation suite plus API-only browser login/list/editor smoke |
| SSR-M05 | Migration decision | JWT migration docs and runtime config | Legacy SSR session migration has a documented cutoff and upgrade policy | Migration rehearsal with closed-window proof | done |
| SSR-M06 | Session retirement | auth handlers, sessions repository/schema | Remove legacy session acceptance and migration without removing JWT refresh-token behavior | JWT security gate and schema migration test | done: API migration route, API cookie helpers, sessions schema, and API legacy session path are removed; JWT security and retirement rehearsal pass |
| SSR-M07 | Full-app retirement | `vjblog/app.vj`, `src/appBootstrap.vj`, `config/routes.vj` | No SSR/full-app entry remains in the maintained package | Package file inventory and negative path checks | done: full-app entry/bootstrap/routes deleted; `api.vj` is the maintained entry |
| SSR-M08 | Public SSR removal | `vjblog/src/web/handlers.vj`, `routesPublic.vj`, `errorPages.vj` | No server-rendered public pages, feeds, or template error pages are shipped by VJBlog | API/public React parity replaced by API/client checks | done: public SSR handlers, routes, view models, and page templates are deleted |
| SSR-M09 | Admin SSR removal | `vjblog/src/admin/`, `routesAdmin.vj` | No `/manageV2` route or server-rendered admin handler remains | Route absence gate and source dependency scan | done: admin handlers, view models, route tree, CSRF middleware, and admin assets deleted |
| SSR-M10 | Template removal | `vjblog/views/` | No `.vejs` SSR template is included in the npm package or release archive | Package/archive manifest checks | done: all VJBlog `.vejs` templates and the `views/` package surface are deleted |
| SSR-M11 | CSRF retirement | `vjblog/src/web/csrf.vj`, admin CSRF tests | Remove SSR cookie/CSRF middleware; retain Origin and Bearer protections required by JSON API | Negative cookie/CSRF tests and API security gate | done: SSR CSRF middleware and fixtures deleted; JWT/Origin/Bearer security gates pass |
| SSR-M12 | Shared config simplification | `vjblog/config/app.vj`, API bootstrap/config | Remove `viewsDir`, template extension/cache, admin asset, and SSR-only config fields | API-only clean runtime boot | done: API config has no view/template/admin-asset fields and boots without a template tree |
| SSR-M13 | Test migration | `vjblog/tests/integration/`, parity scripts | Delete obsolete SSR tests and replace required product contracts with API/React tests | Test manifest review; no silent test loss | done: SSR-only parity/admin/public tests were deleted; retained JWT, API auth, mutation, Markdown security, refresh, public API HTTP, and JWT API HTTP suites pass |
| SSR-M14 | Launcher cleanup | `scripts/product/vjblog/`, Makefile | One supported local command starts the API and React client; no SSR launcher remains | Local startup smoke test | done: API-only `run_local_full.sh` and `make vjblog-dev-full` are retained; clean-machine onboarding passes |
| SSR-M15 | Release/package cleanup | npm/package and release checkers | Package contains React client, `api.vj`, API resources, and no SSR/admin templates | npm package and release artifact gates | done: npm inventory and release boundary pass; package has 84 source files and no runtime/build output or `.vejs` templates |
| SSR-M16 | Documentation cleanup | `vjblog/README.md`, API contract, plans, runbooks | No active docs instruct users to start `app.vj`, use `/manageV2`, or depend on SSR | English documentation scan | done: active VJBlog README, operations, frontend architecture, API contract, and client docs are English and API-only; historical docs are labeled |
| SSR-M17 | Security re-audit | JWT, upload, route, origin, proxy boundaries | Security tests target only the maintained API/React product path | Full security and HTTP regression suite | done: JWT security, real-listener JWT/API HTTP, mutation, Markdown XSS, CORS, HTTPS, telemetry, and package-secret checks pass |
| SSR-M18 | GA closure | GA gate and clean-machine/container checks | API-only React/Vite VJBlog passes GA without SSR compatibility code | `make check-vjblog-ga` | done: `make check-vjblog-ga` ends with `vjblog GA gate: PASS`; macOS host and Linux container substitute pass |

## 3. Keep/delete boundary

### Keep

- `vjblog/api.vj`
- `vjblog/config/apiRoutes.vj`
- `vjblog/src/api/`
- JWT access/refresh-token implementation
- API repositories used by React
- media storage and upload policy used by JSON API
- `vjblog/client/`
- API contract and API-only integration tests
- shared security headers after moving them out of SSR-owned modules if needed

### Delete after the prerequisite gates

- `vjblog/app.vj`
- `vjblog/src/appBootstrap.vj`
- `vjblog/config/routes.vj`
- `vjblog/src/admin/`
- `vjblog/views/`
- SSR-only `vjblog/src/web/` modules
- `/manageV2` route and handler tests
- legacy session migration code and tests

Do not delete `vjblog/src/api/authHandlers.vj`, `transport.vj`, or database
repositories until the API-only dependency scan proves which symbols remain.

## 4. Completion rule

SSR removal is complete only when all matrix cells are checked, the package
contains no SSR entry/templates, legacy migration behavior is intentionally
closed, and the API-only GA gate passes on macOS plus the Linux container
substitute.

## 5. SSR-B05/B06 final evidence

- Test migration retained focused API contracts instead of silently skipping
  coverage: `testJwtAuth.vj`, `testRefreshTokens.vj`,
  `testApiAuthContract.vj`, `testApiPostMutations.vj`,
  `testMarkdownSecurityContract.vj`, `test_public_api_http.sh`, and
  `test_jwt_api_http.sh` pass. SSR-only HTML/admin/cookie parity tests and
  harnesses are deleted.
- The API-only launcher is `make vjblog-dev-full`, backed by
  `scripts/product/vjblog/run_local_full.sh`. Clean-machine onboarding passes
  from a staged package layout.
- `make check-vjblog-npm-package` passes with 84 source files, React source and
  lockfile included, and runtime data, `node_modules`, client build output, and
  templates excluded. Release validation now targets the JWT API HTTP suite.
- Active VJBlog documentation is English and API-only. Historical planning and
  specification documents are explicitly labeled as archival context and are
  not execution authority.
- `make check-vjblog-jwt-security`, `make check-vjblog-api-http`,
  `make check-vjblog-jwt-http`, mutation and Markdown security contracts pass.
  The independent real-listener retirement rehearsal verifies backup, closed
  legacy migration, JWT login, refresh, logout, shutdown/restore, restart, and
  post-restore authentication; it ends with
  `vjblog_jwt_migration_rehearsal_status=OK`.
- `make check-vjblog-ga` passes on the macOS host path and the Linux container
  substitute, ending with `vjblog GA gate: PASS`.

## 5. SSR-B01 evidence log

- `make check-vjblog-api-http` passed on the macOS host artifact. It verified
  health readiness, public reads, unknown routes, unsupported methods, stable
  JSON errors, request IDs, security headers, and configured-origin CORS.
- API-owned auth, post, page, taxonomy, settings, and media support now live
  under `vjblog/src/api/`; `src/api` no longer imports `vjblog/src/admin`.
- `python3 scripts/checks/product/vjblog/check_vjblog_api_dependency_boundary.py`
  now reports `status=OK`, `api.vj import closure modules=52`, and
  `SSR/admin handler closure is absent`.
- `make check-vjblog-jwt-security` passed, including Bearer login/session,
  refresh rotation, logout, migration behavior, protected mutation transport,
  Origin/CORS, HTTPS, and secret-safe telemetry.
- `make check-vjblog-full-app-http` passed the real listener readiness, JWT
  login, Bearer session, and authenticated admin post-list checks. The full
  dual-process admin parity script remains a separate B02 check; its current
  concurrent API/SSR run hit the existing module-metadata registration race
  before the parity assertions ran.
- `make check-vjblog-jwt-http` passed on the real API listener with 37 checks:
  Bearer login/session/refresh/logout, protected admin post CRUD, page CRUD,
  category CRUD, settings update, media preview, cookie-only rejection, exact
  CORS preflight, and secret-safe auth telemetry.
- `testApiPostMutations.vj` passed its API contract coverage for tag CRUD,
  media metadata, multipart upload/replacement, media preview, and bulk media
  update/delete. Together these checks close SSR-M03 route-family evidence.

## 6. SSR-B02 evidence log

- The API now exposes authenticated editor reads for pages, page detail,
  categories, tags, media, and settings. These routes are registered directly
  by `api.vj` and covered by the real-listener route gate.
- `vjblog/client/src/api.ts` now has typed transport functions for those admin
  reads and settings updates. `npm run build` passed after the API client
  expansion.
- The React application now has independent routes for posts, pages,
  categories, tags, media, and settings, backed by the Worker JWT transport.
  Taxonomy create/update/delete, media replacement/delete/bulk operations,
  post deletion, and the complete settings form are now wired to the JSON API.
  The real listener JWT flow and native mutation suite pass. Browser smoke
  against the API-only launcher has verified login, the authenticated Posts
  list, the post editor, and the visible Delete control; the destructive
  Delete click remains unverified, so SSR-B02-T01 remains partial.
- The legacy API migration route is now removed: `/api/auth/migrate-session`
  returns `404 not_found`, API auth no longer imports the legacy sessions
  repository or cookie helpers, and the API schema no longer creates or
  requires the `sessions` table. JWT access/refresh/logout behavior remains
  intact.
- `make check-vjblog-jwt-migration-rehearsal` now verifies the removed route,
  JWT login/refresh/logout, backup/restore, and post-restore JWT login. The
  remaining SSR admin session handler and repository are scheduled for B04.
