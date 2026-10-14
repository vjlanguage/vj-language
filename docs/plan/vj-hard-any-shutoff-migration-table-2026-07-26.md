# Hard `any` shutoff migration table (2026-07-26)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Supporting evidence for `VJLANG-GRAMMAR-045`. Status authority remains
`docs/plan/vj-language-grammar-contract-audit.md`.

## Contract

| Rule | Result |
|------|--------|
| `T → any` | Allowed |
| `any → any` | Allowed |
| `any → T` (T ≠ any) | Forbidden without `as T` / narrow helper |
| `object <: any` | Allowed |
| Bare `any` `.` / `?.` / field write | Forbidden |
| DB bind `[any]` | Keep |
| JSON unions (`sendJson`, `bodyValue`, `parseValue`) | Keep `any` |

Inventory command:

```bash
python3 scripts/checks/language/check_vj_any_hard_shutoff_inventory.py
```

## Express priority

| Tier | Files | Action |
|------|-------|--------|
| 1 | `request.vj`, `responseModelCore.vj`, `app.vj` | Bags → `object`; CRUD → `std.object` |
| 2 | `errorCore.vj`, `testing.vj`, `responseCore.vj` | Details returns → `object` where always maps; keep loose inputs `any` |
| 3 | `appServer.vj`, `router.vj`, `middlewareChainCore.vj` | Align dispatch bags |
| 4 | `radixRouter.vj`, `template.vj` | Internal object CRUD → `std.object` |
| 5 | Facades (`response.vj`, `middleware.vj`, …) | Signature sync |

Keep `any`: `bodyValue`, `sendJson`/`sendJsonp` data, `createRequest(event)`, template `data`, error `details` inputs, `headersSent` arrays, middleware entry arrays.

## vjblog priority

| Slice | Scope |
|-------|-------|
| 0 | settings repo + public `settings`/`pageModel` (done baseline) |
| 1 | `users` repo → admin users VM/process/surface |
| 2 | `contactMessages` |
| 3 | `comments` |
| 4 | `pages` / staticPages |
| 5 | `media` |
| 6 | `taxonomies` |
| 7 | `posts` (largest hub) |
| 8 | Render request returns → `object` |
| 9 | shared viewModel helpers |
| 10 | settings admin VM |
| 11 | integration tests |
| Defer shape | markdown HTML slice AST — migrate to `object` when bags, not bind |

Keep `[any]`: `buildAdminFilterParams`, `buildPostValues`, `buildFilterParams`, `listParamsFor`, `listParamsWithLimit`, schema seed bind helpers.
