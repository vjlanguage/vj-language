# Implementation Plan: VJ Blog CMS Decision Baseline

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

> Historical planning record. This document describes the pre-React/API
> implementation baseline and is not an execution authority. The maintained
> architecture is documented in `README.md`, `FRONTEND_ARCHITECTURE.md`, and
> the SSR removal Matrix; obsolete server-rendered routes and template files
> listed below have been removed.

## Overview

This plan converts the open product questions in `vjblog/specification.md` into a practical implementation baseline for v1. The goal is to reduce early architecture churn, keep the first release implementable on top of canonical VJ Express modules, and preserve extension points for later upgrades.

## Recommended Architecture Decisions

- Decision 1: Use Markdown-only content editing in v1.
  Rationale: Markdown is simpler to validate, store, preview, diff, and render inside the current VJ stack. It avoids introducing a richer editor model before the canonical CMS workflows are stable. The data model should still reserve `body_source` and `body_html` so rich text can be added later without redesigning the public rendering path.

- Decision 2: Use a two-role model in v1: `admin` and `editor`.
  Rationale: This covers the core permission split without creating premature complexity. `admin` manages users, settings, and all content. `editor` manages content and media, but not user management or system-wide settings.

- Decision 3: Exclude public JSON API from v1 scope.
  Rationale: The CMS already needs internal admin APIs and server-rendered public pages. Adding a public headless API expands compatibility and versioning commitments too early. Keep API boundaries clean so a read-only public API can be added later.

- Decision 4: Support scheduled publishing in v1 using request-time checks, not background jobs.
  Rationale: Scheduled content can be exposed as published when `published_at <= now` during normal request/query flows. This satisfies most content needs without introducing a scheduler, worker process, or cron-driven infrastructure in v1.

- Decision 5: Ship one default theme in v1, with theme-ready structure but no runtime theme switching.
  Rationale: Theme switching increases template configuration, asset management, and preview complexity. A single first-party theme with a clean directory structure gives the right extension point without slowing v1.

## Dependency Graph

```text
Spec decisions
    -> content model
    -> auth/role model
    -> publishing rules
    -> template structure
    -> API boundary

content model
    -> SQLite schema
    -> repositories
    -> admin handlers
    -> public handlers

role model
    -> auth/session service
    -> request guards
    -> admin route protection

publishing rules
    -> post repository queries
    -> preview flow
    -> public post visibility

single-theme strategy
    -> template layout structure
    -> asset pipeline conventions
    -> future theme abstraction boundary
```

## Task List

### Phase 1: Decision Lock and Foundation

## Task 1: Lock v1 content model to Markdown-only

**Description:**
Define post storage and rendering rules around Markdown source plus rendered HTML, and explicitly defer rich-text editor support to a later milestone.

**Acceptance criteria:**
- [ ] The project plan and spec both state that v1 uses Markdown-only authoring.
- [ ] The post model includes both `body_source` and `body_html` fields.
- [ ] Rich-text support is documented as a future extension, not a v1 dependency.

**Verification:**
- [ ] Manual check: spec and plan both reflect Markdown-only v1.
- [ ] Manual check: content model describes `body_source` and `body_html`.

**Dependencies:** None

**Files likely touched:**
- `vjblog/specification.md`
- `vjblog/implementation-plan.md`

**Estimated scope:** Small: 1-2 files

## Task 2: Lock v1 role model to admin/editor

**Description:**
Define the two-role permission model and map which CMS actions belong to each role.

**Acceptance criteria:**
- [ ] `admin` and `editor` are the only v1 roles.
- [ ] Permissions for posts, media, settings, and user administration are documented.
- [ ] Admin route protection model is described clearly enough to implement guards.

**Verification:**
- [ ] Manual check: role matrix is documented.
- [ ] Manual check: no v1 task assumes more than two roles.

**Dependencies:** None

**Files likely touched:**
- `vjblog/specification.md`
- `vjblog/implementation-plan.md`

**Estimated scope:** Small: 1-2 files

## Task 3: Lock v1 API boundary to internal admin API only

**Description:**
Define which endpoints are internal admin-facing and explicitly defer public JSON API commitments.

**Acceptance criteria:**
- [ ] v1 scope excludes a public read-only JSON API.
- [ ] Internal admin CRUD APIs remain in scope.
- [ ] Public API is documented as a future extension point.

**Verification:**
- [ ] Manual check: public JSON API is listed out of v1 in spec/plan.
- [ ] Manual check: admin API paths remain in routing design.

**Dependencies:** None

**Files likely touched:**
- `vjblog/specification.md`
- `vjblog/implementation-plan.md`

**Estimated scope:** Small: 1-2 files

### Checkpoint: Foundation Decisions
- [ ] The five major scope decisions are explicitly documented.
- [ ] The spec and plan no longer conflict on v1 scope.
- [ ] Human review confirms these defaults before implementation.

### Phase 2: Core Product Workflow Plan

## Task 4: Define scheduled publishing as request-time visibility logic

**Description:**
Plan the publish workflow so scheduled posts become visible through query and handler logic without requiring background jobs in v1.

**Acceptance criteria:**
- [ ] Scheduled publishing rule is documented as `published_at <= now` visibility logic.
- [ ] Admin preview and public visibility rules are described separately.
- [ ] Background jobs are explicitly deferred as future infrastructure.

**Verification:**
- [ ] Manual check: publish workflow differentiates draft, scheduled, and published states.
- [ ] Manual check: no v1 task depends on cron, workers, or async scheduler infra.

**Dependencies:** Task 1

**Files likely touched:**
- `vjblog/specification.md`
- `vjblog/implementation-plan.md`

**Estimated scope:** Small: 1-2 files

## Task 5: Define single-theme v1 delivery with theme-ready layout

**Description:**
Plan one production theme for v1 while keeping templates and assets organized so multi-theme support can be added later without major rewrites.

**Acceptance criteria:**
- [ ] v1 scope includes one default public theme only.
- [ ] Theme directory structure supports future expansion.
- [ ] Runtime theme switching is explicitly out of scope for v1.

**Verification:**
- [ ] Manual check: project structure includes theme-ready directories.
- [ ] Manual check: no v1 task requires theme switching UX or settings.

**Dependencies:** None

**Files likely touched:**
- `vjblog/specification.md`
- `vjblog/implementation-plan.md`

**Estimated scope:** Small: 1-2 files

## Task 6: Produce the implementation baseline slices for v1

**Description:**
Translate the decision baseline into the first implementation slices so coding can proceed incrementally once the plan is approved.

**Acceptance criteria:**
- [ ] The first implementation slices are ordered by dependency.
- [ ] Each slice is small enough to implement and verify in one session.
- [ ] The baseline slices cover auth, posts, public rendering, media, and settings.

**Verification:**
- [ ] Manual check: each task has dependencies, acceptance criteria, and verification steps.
- [ ] Manual check: no task exceeds roughly 5 likely touched files.

**Dependencies:** Tasks 1-5

**Files likely touched:**
- `vjblog/implementation-plan.md`
- future task document or updated spec section

**Estimated scope:** Medium: 3-5 files

### Checkpoint: Core Product Baseline
- [ ] Content, roles, API boundary, scheduling, and theme scope are all stable.
- [ ] Human review approves proceeding to task-by-task implementation.

### Phase 3: Post-Approval Implementation Sequence

## Task 7: Foundation implementation slice

**Description:**
Create the initial app bootstrapping, config loader, route registries, and SQLite schema bootstrap.

**Acceptance criteria:**
- [ ] VJ Blog app boots using canonical `express/app`.
- [ ] SQLite schema bootstrap runs successfully.
- [ ] Public and admin route registries exist, even if handlers are minimal.

**Verification:**
- [ ] Build succeeds: `zig build`
- [ ] Manual run: app starts without route registration errors.
- [ ] Targeted tests pass for bootstrap modules.

**Dependencies:** Tasks 1-6

**Files likely touched:**
- `vjblog/app.vj`
- `vjblog/config/app.vj`
- `vjblog/config/routes.vj`
- `vjblog/src/db/schema.vj`
- `vjblog/src/web/routesPublic.vj`

**Estimated scope:** Medium: 3-5 files

## Task 8: Admin authentication slice

**Description:**
Implement admin login/logout, session validation, and role guard logic for `admin` and `editor`.

**Acceptance criteria:**
- [ ] Login and logout routes work.
- [ ] Authenticated session is required for admin routes.
- [ ] Role guard behavior is documented and testable.

**Verification:**
- [ ] Targeted auth tests pass.
- [ ] Manual check: unauthenticated admin request redirects or fails safely.
- [ ] Build succeeds: `zig build`

**Dependencies:** Task 7

**Files likely touched:**
- `vjblog/src/admin/auth.vj`
- `vjblog/src/admin/handlers/auth.vj`
- `vjblog/src/web/routesAdmin.vj`
- `vjblog/tests/integration/auth_*.vj`

**Estimated scope:** Medium: 3-5 files

## Task 9: Post CRUD and publish-state slice

**Description:**
Implement post repository, create/edit flows, draft/published/scheduled states, and public visibility logic.

**Acceptance criteria:**
- [ ] Editors can create and edit drafts.
- [ ] Published posts render publicly.
- [ ] Scheduled posts are hidden until request-time visibility condition is met.

**Verification:**
- [ ] Repository and service tests pass.
- [ ] Manual check: draft is not public, published post is public.
- [ ] Manual check: scheduled post visibility follows the documented rule.

**Dependencies:** Tasks 1, 4, 7, 8

**Files likely touched:**
- `vjblog/src/domain/post.vj`
- `vjblog/src/db/repositories/posts.vj`
- `vjblog/src/services/publish.vj`
- `vjblog/src/admin/handlers/posts.vj`
- `vjblog/src/public/handlers/post.vj`

**Estimated scope:** Medium: 3-5 files

## Task 10: Public theme rendering slice

**Description:**
Implement the single default theme for home page, post page, category page, and archive/tag pages.

**Acceptance criteria:**
- [ ] One default theme renders the primary public views.
- [ ] Theme assets and templates follow the agreed layout.
- [ ] No runtime theme switching is required.

**Verification:**
- [ ] Manual check: public pages render through template layer.
- [ ] Build succeeds: `zig build`
- [ ] Targeted rendering tests pass.

**Dependencies:** Tasks 5, 7, 9

**Files likely touched:**
- `vjblog/content/themes/default/*`
- `vjblog/src/public/views/*`
- `vjblog/src/public/handlers/*`
- `vjblog/src/services/seo.vj`

**Estimated scope:** Medium: 3-5 files

## Task 11: Media management slice

**Description:**
Implement file upload metadata persistence and admin media browsing using local disk storage.

**Acceptance criteria:**
- [ ] Media metadata is stored in SQLite.
- [ ] Uploaded files are written to `vjblog/media/uploads/` with unique sanitized names.
- [ ] Editors can reference media from posts.

**Verification:**
- [ ] Integration tests pass for media repository and upload path.
- [ ] Manual check: uploaded file is persisted and listable.
- [ ] Build succeeds: `zig build`

**Dependencies:** Tasks 2, 7, 8

**Files likely touched:**
- `vjblog/src/domain/media.vj`
- `vjblog/src/db/repositories/media.vj`
- `vjblog/src/admin/handlers/media.vj`
- `vjblog/media/uploads/`
- `vjblog/tests/integration/media_*.vj`

**Estimated scope:** Medium: 3-5 files

## Task 12: Settings and polish slice

**Description:**
Implement basic site settings, RSS generation, and final verification boundaries for v1.

**Acceptance criteria:**
- [ ] Basic settings can be read and updated through admin flows.
- [ ] RSS feed renders from published content.
- [ ] The system verification story is documented.

**Verification:**
- [ ] Manual check: settings affect public rendering where expected.
- [ ] Manual check: RSS feed renders valid content.
- [ ] Build and targeted tests pass.

**Dependencies:** Tasks 7-11

**Files likely touched:**
- `vjblog/src/admin/handlers/settings.vj`
- `vjblog/src/public/handlers/rss.vj`
- `vjblog/src/db/repositories/settings.vj`
- `vjblog/tests/integration/settings_*.vj`
- `vjblog/tests/e2e/rss_*.vj`

**Estimated scope:** Medium: 3-5 files

### Checkpoint: Ready for Implementation
- [ ] Decisions are approved.
- [ ] Foundation tasks are dependency-ordered.
- [ ] No task exceeds manageable session scope.
- [ ] Implementation can proceed incrementally.

## Risks and Mitigations

| Risk | Impact | Mitigation |
|------|--------|------------|
| Rich-text pressure appears mid-v1 | High | Keep dual-field content model (`body_source`, `body_html`) and defer editor UX |
| Session middleware limitations in framework | High | Start with minimal admin auth path and keep store abstraction isolated in auth service |
| File upload complexity in VJ runtime | Medium | Use local-disk MVP with strict MIME/size validation and unique filenames |
| Template/theme churn | Medium | Lock one default theme for v1 and keep theme boundary file-based only |
| Public API requests expand scope early | Medium | Explicitly defer public JSON API until after canonical CMS workflows stabilize |
| Scheduler requests add infrastructure | Medium | Implement request-time scheduling first; add cron/worker later only if needed |

## Parallelization Opportunities

Safe after approval:
- Theme template scaffolding and content seed drafting
- Documentation and ADRs
- Unit tests for domain helpers after contracts are defined

Must stay sequential:
- Schema bootstrap before repositories
- Auth model before admin route protection
- Publish-state rules before public visibility handlers

## Open Questions for Human Approval

1. Approve Markdown-only for v1, with rich-text deferred?
2. Approve exactly two v1 roles: `admin` and `editor`?
3. Approve deferring public JSON API until after v1?
4. Approve request-time scheduled publishing for v1, with no background job requirement?
5. Approve one default theme in v1, with no runtime theme switching?
