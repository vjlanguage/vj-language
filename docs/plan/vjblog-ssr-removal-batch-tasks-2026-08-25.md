# VJBlog SSR Removal Batch Tasks

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** SSR-B06 complete.

**Matrix authority:**
[`vjblog-ssr-removal-matrix-2026-08-25.md`](vjblog-ssr-removal-matrix-2026-08-25.md)

The batches are ordered. Each batch must finish its focused verification before
the next batch starts. A batch is not complete because files were deleted; its
negative dependency, package, and runtime evidence must also pass.

## Batch overview

| Batch | Scope | Matrix cells | Depends on | Exit gate |
|---|---|---|---|---|
| SSR-B01 | Freeze API-only target and inventory | M01-M03 | None | API boundary and route inventory are explicit |
| SSR-B02 | Prove React/API product parity | M04-M05 | B01 | React admin/public flows work without SSR |
| SSR-B03 | Retire legacy SSR authentication | M06, M11 | B02 | No legacy session or SSR CSRF path is accepted |
| SSR-B04 | Delete SSR runtime and templates | M07-M10, M12 | B03 | Source/package contain no SSR runtime |
| SSR-B05 | Migrate tests, launchers, and docs | M13-M16 | B04 | All maintained commands and docs are API-only |
| SSR-B06 | Security and GA closure | M17-M18 | B05 | API-only GA gate passes |

## SSR-B01 — Freeze API-only target and inventory

### SSR-B01-T01 — Record the API-only product decision

- Update active VJBlog README/package documentation to state React/Vite + VJ
  Express JSON API as the only maintained architecture.
- Mark `app.vj`, `/manageV2`, SSR templates, and legacy session migration as
  removal scope rather than supported compatibility surfaces.
- Verification: documentation scan finds no contradictory active guidance.

### SSR-B01-T02 — Re-run the API dependency boundary

- Run the API import-closure checker from a clean artifact/runtime context.
- Record every remaining API dependency on `src/web`, `src/admin`, templates,
  or full-app bootstrap.
- Verification: API closure is independent of SSR/admin modules.
- Current evidence: API-owned support modules now replace the former admin
  process imports. The dependency checker reports `status=OK`, with 52 modules
  in the `api.vj` closure and no SSR/admin handler closure.

### SSR-B01-T03 — Freeze the maintained JSON route matrix

- Enumerate public reads, auth, admin reads, admin mutations, media, and health
  routes from `api.vj`.
- Add missing real-listener checks before deleting equivalent SSR routes.
- Verification: unauthenticated, authenticated, wrong-method, and unknown-route
  behavior is explicit for each route family.
- Current evidence: public reads, health, unknown-route, wrong-method, request
  ID, security-header, and configured-origin CORS checks pass through a real
  API listener. `make check-vjblog-jwt-http` adds real-listener coverage for
  Bearer auth, post/page/category/settings/media route families, while
  `testApiPostMutations.vj` covers tag and multipart/bulk media contracts.
  This closes the route-family evidence for B01-T03.

## SSR-B02 — Prove React/API product parity

### SSR-B02-T01 — Complete React admin flow coverage

- Cover login, refresh, session restoration, list, editor read, create, update,
  publish state, media upload, logout, and expired-token recovery.
- Use real API HTTP where the client build cannot prove behavior.
- Verification: React build plus API-backed browser/client smoke suite.
- Current evidence: API-backed auth and post flows exist, and the API now has
  authenticated reads for pages, taxonomy, media, and settings. The React
  client now has page editing, taxonomy CRUD, media upload/replacement/delete/
  bulk controls, and a complete settings form. `npm run build`, API contract/
  runtime checks, the real-listener JWT HTTP suite, and
  `testApiPostMutations.vj` pass, and the React posts screen now exposes
  authenticated post deletion. Browser smoke against the API-only launcher
  verifies login, the Posts list, the post editor, and the visible Delete
  control. The API mutation suite and real-listener JWT HTTP suite cover the
  destructive mutation contract. SSR-B02-T01 is complete.

### SSR-B02-T02 — Close the legacy migration window

- Choose and document the cutoff policy for existing SSR sessions.
- Run the migration rehearsal with the migration window open and closed.
- Verification: after the cutoff, old SSR sessions are rejected without
  affecting JWT access/refresh flows.
- Decision: the SSR removal release permanently closes legacy migration.
  The API endpoint has now been removed rather than retained behind a
  deadline. `make check-vjblog-jwt-migration-rehearsal` verifies the 404 route
  boundary, JWT login/refresh/logout, backup/restore, and post-restore login.
  This task is complete.

## SSR-B03 — Retire legacy SSR authentication

### SSR-B03-T01 — Remove legacy session acceptance

- Remove API migration endpoint, legacy session lookup, and legacy session
  cookie behavior only after the cutoff is recorded.
- Preserve refresh-token family rotation, revocation, and account-version
  invalidation.
- Verification: JWT security suite passes; cookie-only requests remain rejected.

- Current evidence: the API migration endpoint, API cookie helpers, `sessions`
  schema table, and API legacy session path are removed. `make
  check-vjblog-jwt-security` and `make check-vjblog-jwt-migration-rehearsal`
  pass. SSR admin ownership is now deleted in B04.

### SSR-B03-T02 — Remove SSR CSRF middleware

- Remove `/manageV2` CSRF middleware and SSR-only CSRF fixtures.
- Keep API Origin/CORS and Bearer transport checks.
- Verification: API mutation tests prove Origin/Bearer behavior independently.

## SSR-B04 — Delete SSR runtime and templates

### SSR-B04-T01 — Remove full-app bootstrap and route composition

- Remove `vjblog/app.vj`, `vjblog/src/appBootstrap.vj`, and SSR-only route glue.
- Simplify configuration to the API entrypoint and React launcher.
- Verification: `api.vj` starts cleanly from an isolated runtime; `app.vj` is
  absent from the package manifest.
- Current evidence: `app.vj`, `src/appBootstrap.vj`, and `config/routes.vj` are
  deleted; API dependency-boundary and native build checks pass.

### SSR-B04-T02 — Remove public and admin SSR modules

- Delete `vjblog/src/admin/` and the SSR-only `vjblog/src/web/` modules.
- Move any still-used security/header helper into an API-owned module before
  deletion.
- Verification: API dependency checker and C++/VJ build pass with no SSR
  imports.
- Current evidence: `src/admin/` and SSR `src/web/` modules are deleted, and
  the API closure reports `status=OK`. Markdown support now uses API-owned
  pure string rendering and no longer imports the template engine.

### SSR-B04-T03 — Remove server-rendered templates and admin assets

- Delete `vjblog/views/` and assets used only by `/manageV2`.
- Retain assets required by the React client or API media responses.
- Verification: npm package and release archive contain no `.vejs` template or
  SSR-only admin route asset.
- Current evidence: public/admin templates and admin assets are deleted. The
  `views/` tree is deleted; Markdown rendering is verified without template
  files.

### SSR-B04 completion evidence

- `zig build`, API dependency-boundary check, npm package inventory,
  `testMarkdownSecurityContract.vj`, `testApiPostMutations.vj`, and the real
  listener JWT HTTP suite pass after the deletion.
- A source scan finds no `app.vj`, `/manageV2`, `src/admin`, `src/web`,
  `src/viewSupport`, `.vejs`, or template-engine dependency in the maintained
  VJBlog source/package surface.

## SSR-B05 — Migrate tests, launchers, and docs

### SSR-B05-T01 — Classify and remove SSR tests

- Delete tests whose only contract is server-rendered HTML, `/manageV2`, or
  cookie-session admin behavior.
- Port any still-required authorization, media, validation, and state tests to
  API/React tests before deletion.
- Verification: test manifest diff explains every removed test and no coverage
  loss is hidden by a broad test skip.
- Current evidence: SSR-only HTML/admin/public parity tests and harnesses are
  deleted. Retained `testJwtAuth.vj`, `testRefreshTokens.vj`,
  `testApiAuthContract.vj`, `testApiPostMutations.vj`,
  `testMarkdownSecurityContract.vj`, `test_public_api_http.sh`, and
  `test_jwt_api_http.sh` pass; no broad test skip replaces them.

### SSR-B05-T02 — Simplify local and CI launchers

- Remove SSR branches from `run_local.sh`, `run_local_full.sh`, parity scripts,
  Make targets, and package scripts.
- Keep one API + React development command.
- Verification: clean-machine local startup and shutdown test passes.
- Current evidence: `make vjblog-dev-full` is the supported API + React
  launcher, and clean-machine onboarding passes from a staged package layout.

### SSR-B05-T03 — Rewrite active documentation in English

- Remove active instructions for `app.vj`, `/manageV2`, SSR parity, and legacy
  SSR migration after their corresponding code is gone.
- Keep historical evidence only in clearly labeled archival documents.
- Verification: repository documentation scan reports no active SSR instructions.
- Current evidence: active VJBlog README, operations, frontend architecture,
  API contract, and client documentation are English and API-only. Historical
  planning/specification documents are labeled archival context.

### SSR-B05 completion evidence

- M13-M16 are complete. The API-only launcher, package manifest, release
  validation, tests, and active documentation no longer depend on SSR.

## SSR-B06 — Security and GA closure

### SSR-B06-T01 — Run the API-only security audit

- Re-run JWT, route, Origin/CORS, HTTPS, upload, rate-limit, error-redaction,
  and package-secret checks against the API-only product.
- Add real listener checks for every destructive API route family.
- Verification: security report has no unclassified findings.

### SSR-B06-T02 — Run API-only GA closure

- Run `make check-vjblog-ga` after updating the gate to remove SSR assumptions.
- Run the Linux container substitute and macOS host checks.
- Verification: terminal output ends with `vjblog GA gate: PASS`.

### SSR-B06 completion evidence

- `make check-vjblog-jwt-security`, `make check-vjblog-api-http`,
  `make check-vjblog-jwt-http`, API mutation, Markdown security, and package
  secret checks pass.
- The independent real-listener migration retirement rehearsal passes backup,
  permanently closed legacy migration, JWT login/refresh/logout,
  shutdown/restore, restart, and post-restore authentication with
  `vjblog_jwt_migration_rehearsal_status=OK`.
- `make check-vjblog-ga` passes on macOS and the Linux container substitute;
  terminal output ends with `vjblog GA gate: PASS`.

### SSR-B06-T03 — Clean generated artifacts and finalize the removal record

- Run `make clean-vjblog-local`.
- Confirm no generated `.vj-run-cache`, client build output, database, media,
  or package staging directory is included in the change.
- Record final deleted files, retained shared modules, and verification limits.

## Definition of done

- React/Vite + JSON API is the only maintained VJBlog architecture.
- No SSR entrypoint, `/manageV2` route, SSR template, or legacy SSR session is
  shipped.
- All retained authentication and media behavior is covered by API/React
  tests.
- `make check-vjblog-ga` passes on the supported macOS path and Linux container
  substitute.
