# VJBlog Admin System Next Slice

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Capability

Turn the current vjblog foundation from a read-only public blog plus placeholder admin into a working server-rendered blog management system. After this slice, a single admin user can sign in, manage posts, manage categories and tags, and use a real admin dashboard while the public site continues to render published content.

## Scope

This slice includes:

- Cookie-based admin login/logout
- Session persistence in SQLite
- Auth guard for all `/admin/*` routes except login
- Admin post list
- Create, edit, publish/unpublish, archive, and delete posts
- Category CRUD
- Tag CRUD
- Post-to-category and post-to-tag assignment
- Real dashboard counts and recent-post visibility

This slice does not include:

- Rich text editor
- Media upload management
- Multi-user permissions
- CSRF tokens
- JSON admin API
- Site settings management
- Scheduled publishing UI polish beyond existing status support

## Constraints

- SQLite remains the only datastore for this slice.
- Reuse the current VJ Express app structure and server-rendered HTML approach.
- Keep route registration in the runnable app path; avoid depending on cross-module struct field inspection.
- Prefer JSON-string repository payloads across module boundaries.
- Existing public routes `/`, `/post/:slug`, and `/health` must continue to work.
- Existing admin routes `/admin` and `/admin/login` are the canonical starting points.

## Assumptions

- Single admin user is sufficient for this slice.
- Password security can start with a minimal safe-enough local-dev implementation and should be hardened in a follow-up if crypto builtins are still missing.
- HTML forms and server-side redirects are preferred over introducing a frontend framework.
- Markdown/rich editor support is deferred; textarea editing is sufficient.

## Implementation Contract

### Actors

- Public reader
- Admin editor

### Surfaces

- Public site: `/`, `/post/:slug`, `/health`
- Admin auth: `/admin/login`, `/admin/logout`
- Admin dashboard: `/admin`
- Admin posts: `/admin/posts`, `/admin/posts/new`, `/admin/posts/:id/edit`
- Admin taxonomy: `/admin/categories`, `/admin/tags`

### Required Data Additions

- `sessions` table with token, user_id, created_at, expires_at
- Repository helpers for users, sessions, posts write paths, categories, and tags

### Required States

- Post statuses: `draft`, `scheduled`, `published`, `archived`
- Session states: active, expired, revoked

### Request/Response Expectations

- Successful login sets an HTTP-only cookie and redirects to `/admin`
- Unauthenticated access to protected admin routes redirects to `/admin/login`
- Successful create/update/delete actions redirect to the relevant admin list or edit page
- Unknown post/category/tag targets return clear not-found responses

## Phased Plan

### Phase 1: Auth Foundation ✅ COMPLETE

- Add `sessions` table in schema bootstrap
- Add `users` and `sessions` repository helpers
- Implement login page, login submit, logout handler
- Add admin auth guard helper

Verification:

- `GET /admin/login` renders
- Valid login redirects to `/admin`
- Invalid login shows error
- Protected admin routes redirect when unauthenticated

### Phase 2: Admin Route Wiring ✅ COMPLETE

- Expand admin routes to include GET/POST endpoints for auth, posts, categories, and tags
- Update `vjblog/app.vj` handler exports to delegate to new admin modules

Verification:

- All registered admin routes resolve
- Existing public routes still return expected responses

### Phase 3: Post Management ✅ COMPLETE

- Add post repository write helpers
- Implement post list, create form, edit form, update, delete
- Extract shared admin layout/render helpers

Verification:

- Admin can create a draft post
- Admin can publish/unpublish a post
- Published posts appear on the public home page and detail page
- Deleted posts disappear from admin and public views

### Phase 4: Category and Tag Management ✅ COMPLETE

- Add taxonomy repositories
- Implement category and tag list/create/delete handlers
- Support assigning categories/tags on post create/edit

Verification:

- Admin can create/delete categories and tags
- Assignments persist through post edits

### Phase 5: Dashboard and Integration Tests ✅ COMPLETE

- Replace placeholder dashboard with real counts and recent content
- Add integration coverage for login, guarded admin access, post CRUD, and taxonomy CRUD

Verification:

- Dashboard reflects DB state
- Login/logout flow passes end-to-end
- Public and admin regressions remain green

Result: 62/62 integration tests pass (`vjblog/tests/integration/test_admin_http.sh`)

## Risks

- Auth hardening may be limited by current crypto/runtime capabilities.
- Admin handlers can become too large if rendering helpers are not extracted early.
- Form parsing behavior must be validated early to avoid rework across all admin forms.

## Recommended Build Order

1. Auth foundation
2. Route wiring
3. Post CRUD
4. Taxonomy CRUD
5. Dashboard and tests

## Status: ✅ SLICE COMPLETE (2026-05-01)

All five phases implemented and verified. 62/62 integration tests pass.
See `vjblog/tests/integration/test_admin_http.sh` for the full test suite.
