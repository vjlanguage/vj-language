# VJ Blog Authentication Migration Inventory

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Evidence date:** 2026-08-25
>
> **Owner:** `docs/plan/vjblog-jwt-auth-matrix-2026-08-25.md`

This inventory is the B0 baseline for the JWT migration. It records current
legacy ownership; it does not claim that any JWT migration task is complete.

## Current authentication boundaries

| Boundary | Current implementation | Migration owner |
|---|---|---|
| API login/session/logout | `vjblog/src/api/authHandlers.vj` | B3/B4 auth service and API contract |
| SSR/admin login/logout/session | `vjblog/src/admin/handlers/auth.vj` | B5 shared compatibility client |
| Session policy and token generation | `vjblog/src/admin/auth.vj` | B1/B3 key and JWT policy |
| Opaque session persistence | `vjblog/src/db/repositories/sessions.vj` and `sessions` schema | B2 refresh-token repository and B6 migration |
| API mutation authorization | `vjblog/src/api/mutationSupport.vj` and `mutationHandlers.vj` | B4 Bearer/origin guard |
| React auth transport | `vjblog/client/src/api.ts` and `App.tsx` | B5 Web Worker token manager |
| API contract | `vjblog/API_CONTRACT.md` | B0 freeze, then B4 implementation evidence |

## Current caller inventory

The repository scan found:

- 54 vjblog source, test, script, or documentation files referencing the old
  session cookie or session-cookie helper.
- 11 files referencing the old CSRF cookie or `X-CSRF-Token` contract.
- 5 VJ source files calling the `sessions` repository directly or indirectly.
- 3 files mentioning an explicit `Authorization`/Bearer contract; these are
  planning or native capability references, not a completed vjblog transport.

The main implementation callers are:

- API: `src/api/authHandlers.vj`, `src/api/mutationSupport.vj`,
  `src/api/mutationHandlers.vj`.
- SSR compatibility: `src/admin/handlers/auth.vj`, `src/admin/auth.vj`,
  and admin route guards.
- React: `client/src/api.ts`, `client/src/App.tsx`.
- Persistence: `src/db/repositories/sessions.vj`, `src/db/schema.vj`.

## Legacy test surface

The following integration areas currently assert the session-cookie contract
and must be migrated or explicitly retained as SSR compatibility tests:

- API auth contract and API post mutations;
- admin login, logout, session security, bcrypt auth, dashboard, settings,
  user, post, page, taxonomy, media, comments, and static-page flows;
- SSR template/page parity;
- public static-page and theme flows that construct authenticated fixtures.

The complete file-level baseline is reproducible with:

```bash
rg -l 'sessionCookieName|sessions\.|X-CSRF-Token|vjblog_csrf' \
  vjblog/tests --glob '*.vj'
```

## Target removal checks

The migration can remove this legacy boundary only after the Matrix B6 gate
proves all of the following:

- no React/API production path reads or writes `vjblog_session` or
  `vjblog_csrf`;
- no API route parses JWTs outside the shared auth service;
- direct `sessions` repository use is limited to the documented migration or
  compatibility window;
- all legacy tests are either migrated to Bearer fixtures or explicitly marked
  as SSR compatibility coverage;
- no access/refresh token appears in logs, URLs, ordinary API responses, or
  persistent browser storage.

