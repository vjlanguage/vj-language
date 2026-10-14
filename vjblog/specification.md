# Spec: VJ Blog CMS

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

> Historical specification. The current product is the separated React/Vite
> client plus `api.vj` JSON API described in `README.md`. This document is
> retained for design history; its former server-rendered route and template
> layout is not part of the maintained package.

## Assumptions I'm Making

1. The target product is a separated React SPA plus VJ Express JSON API; the
   existing SSR entry remains a bounded compatibility surface.
2. The project should use the canonical VJ Express framework path centered on `express/app`.
3. Storage should default to SQLite through existing VJ SQLite bindings.
4. Admin authentication should use EdDSA JWT access tokens sent through
   explicit `Authorization: Bearer` headers, with rotating opaque refresh
   tokens managed by a Web Worker in the React client.
5. The first target is a single-site CMS blog, not multi-tenant publishing.
6. Media files should live on local disk initially, with storage abstraction left open for later extension.
7. Modern browsers are the primary target; IE or legacy browser support is not required.

If any of these are wrong, correct them before implementation starts.

## Objective

Build a full-feature CMS blog system in VJ using VJ Express as the canonical web framework layer.

## V1 Locked Decisions

1. Authoring model: Markdown-only in v1, with `body_source` and `body_html` stored on posts so richer editors can be added later without changing the public rendering contract.
2. Role model: `admin` and `editor` only in v1.
3. API boundary: internal admin APIs stay in scope, but no public JSON API is committed in v1.
4. Scheduled publishing: request-time visibility only in v1. Public queries treat scheduled posts as published once `published_at <= now`.
5. Theme strategy: one default theme in v1, with a theme-ready directory layout but no runtime theme switching.

Primary users:
- Site visitors reading blog content.
- Editors creating, editing, previewing, and publishing posts.
- Administrators managing content, media, categories, tags, SEO metadata, and site configuration.

Success means:
- A developer can run one VJ application that serves public blog pages, an authenticated admin CMS, and content-management APIs.
- Editors can create drafts, preview them, publish them, schedule them, and manage media without direct database access.
- The system has a clear content model, secure admin boundaries, testable routing, and a maintainable project layout.

## Product Scope

### In scope
- Public blog frontend:
	- Home page
	- Post detail pages
	- Category pages
	- Tag pages
	- Archive pages
	- Search results
	- RSS feed
	- 404 page
- CMS admin:
	- Login/logout
	- Dashboard
	- Post list, create, edit, delete
	- Draft/published/scheduled states
	- Category CRUD
	- Tag CRUD
	- Media upload/list/delete
	- Basic site settings
- Content platform:
	- Markdown source with stored rendered HTML in v1
	- Slug generation and uniqueness checks
	- SEO metadata per post
	- Excerpt and cover image support
	- Revision timestamps and author fields
- API layer:
	- Internal admin CRUD endpoints
	- Optional public JSON API for headless use later
- Operational concerns:
	- SQLite persistence
	- File-based media storage
	- Basic caching and ETag support
	- Session-based authentication

### Out of scope for first release
- Multi-user roles beyond admin/editor split unless explicitly added later
- Multi-site hosting
- External object storage integration
- Full WYSIWYG editor implementation in VJ itself
- Realtime collaboration
- Comments system with moderation queue
- Analytics dashboard beyond minimal counters/logging

## Tech Stack

- Language: VJ
- HTTP: the component-native `std.http` and `std.httpRouter` modules
- Routing: typed `Route` values assembled by `vjblog/src/api/applicationRoutes.vj`
- Request/Response: typed `std.http` request and response values
- Middleware/Security: `vjblog/src/api/httpPolicies.vj` passed to the HTTP server
- Templates: application-owned rendering helpers under `vjblog/src/services/`
- Testing: ordinary `vj run` entry points and focused source-contract tests under `tests/`
- Storage: SQLite via VJ language SQLite bindings
- Media storage: local filesystem under `vjblog/media/`
- Config: environment-driven settings via `VJ_ENV` and app settings

## Commands

Build:
```bash
zig build
```

Run all tests:
```bash
zig build test
```

Run a bounded framework test safely:
```bash
perl -e 'alarm shift @ARGV; exec @ARGV' 20 $VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouter.vj
```

Run the VJ executable with a file:
```bash
$VJ_ARTIFACT_ROOT/bin/vj run path/to/file.vj
```

Lint:
```bash
./scripts/quality/lint.sh
```

Format Zig files when needed:
```bash
make format
```

## Project Structure

Recommended initial layout for `vjblog/`:

```text
vjblog/
	specification.md          -> Source-of-truth project spec
	README.md                 -> Developer quick start for vjblog
	app.vj                    -> Main bootstrapping entrypoint
	config/
		app.vj                  -> App configuration loader
		routes.vj               -> Route registration entrypoint
	content/
		seeds/                  -> Initial demo content
		themes/                 -> Theme templates and assets
	media/
		uploads/                -> Uploaded media files
		derived/                -> Generated thumbnails or processed assets
	src/
		admin/
			handlers/             -> Admin route handlers
			views/                -> Admin templates
		public/
			handlers/             -> Public site handlers
			views/                -> Public templates
		api/
			handlers/             -> JSON API endpoints
		domain/
			post.vj               -> Post model rules
			category.vj           -> Category model rules
			tag.vj                -> Tag model rules
			media.vj              -> Media model rules
			user.vj               -> Admin user/auth rules
		db/
			schema.vj             -> Schema creation/bootstrap
			migrations/           -> Forward-only migration scripts
			repositories/         -> Persistence layer per aggregate
		services/
			auth.vj               -> Session auth logic
			slug.vj               -> Slug generation rules
			seo.vj                -> SEO metadata helpers
			markdown.vj           -> Content rendering helpers
			publish.vj            -> Publish/schedule workflow
		web/
			requestGuards.vj      -> Auth and validation guards
			middleware.vj         -> Blog-specific middleware
			routesPublic.vj       -> Public route map
			routesAdmin.vj        -> Admin route map
			routesApi.vj          -> API route map
	tests/
		unit/                   -> Domain and service tests
		integration/            -> DB + handler integration tests
		e2e/                    -> End-to-end blog flows
	docs/
		decisions/              -> ADR-style project decisions if needed
```

## Architecture

### Canonical application architecture

```text
HTTP Request
	-> express/app handleRequest
	-> blog middleware chain
	-> route module (public/admin/api)
	-> handler
	-> service layer
	-> repository layer
	-> SQLite / filesystem
	-> template or JSON response
```

### Layering rules

- `web/handlers` may call `services/` and `domain/`, but should not embed SQL directly.
- `services/` may call `repositories/` and filesystem helpers.
- `repositories/` own SQL and database mapping concerns.
- `domain/` owns validation and business invariants.
- `views/` must not contain business logic beyond simple rendering conditions.

### Content model

Core entities:
- Persisted SQLite/JSON keys may stay underscore-shaped at the storage boundary where they map directly to tables or serialized payloads, but VJ-facing source names stay camelCase.
- Post
	- id
	- title
	- slug
	- excerpt
	- body_source
	- body_html
	- status: `draft | scheduled | published | archived`
	- cover_media_id
	- seo_title
	- seo_description
	- author_id
	- published_at
	- created_at
	- updated_at
- Category
	- id
	- name
	- slug
	- description
- Tag
	- id
	- name
	- slug
- Media
	- id
	- storage_path
	- original_name
	- mime_type
	- size_bytes
	- alt_text
	- created_at
- User
	- id
	- username
	- password_hash
	- role
	- created_at

Relation tables:
- post_categories
- post_tags

## Routing Design

Public routes:
- `GET /`
- `GET /post/:slug`
- `GET /category/:slug`
- `GET /tag/:slug`
- `GET /archive/:year/:month`
- `GET /search`
- `GET /rss.xml`

Admin routes:
- `GET /admin/login`
- `POST /admin/login`
- `POST /admin/logout`
- `GET /admin`
- `GET /admin/posts`
- `GET /admin/posts/new`
- `POST /admin/posts`
- `GET /admin/posts/:id/edit`
- `POST /admin/posts/:id`
- `POST /admin/posts/:id/delete`
- Equivalent CRUD routes for categories, tags, media, and settings

API routes:
- `/api/admin/posts`
- `/api/admin/categories`
- `/api/admin/tags`
- `/api/admin/media`

## Security Design

- Use short-lived EdDSA JWTs through explicit `Authorization: Bearer` headers
  for API authentication.
- Keep refresh tokens opaque, rotating, revocable, and owned by the React Web
  Worker token manager; persist only their hashes server-side.
- Enable security headers via canonical middleware helpers.
- Enable CSP with project-specific policy.
- Require HTTPS outside localhost, exact configured Origin/CORS policy, and
  server-side authorization for state-changing API requests.
- Validate all admin input at handler boundary before database writes.
- Restrict media uploads by MIME type and size.
- Never trust filenames from uploaded content.
- Store password hashes only, never plaintext passwords.

## Performance Design

- Use slug and status indexes in SQLite.
- Cache rendered public templates where appropriate.
- Use ETags and cache-control headers for public pages.
- Use gzip for large public responses on supported routes.
- Keep admin pages uncached by default unless explicitly safe.

## Code Style

Use explicit, descriptive VJ functions and immutable return-style app configuration where possible.

```vj
export func publishPost(post: Post, publishedAt: string) -> Post {
		return Post {
				id: post.id,
				title: post.title,
				slug: post.slug,
				excerpt: post.excerpt,
				bodySource: post.bodySource,
				bodyHtml: post.bodyHtml,
				status: "published",
				coverMediaId: post.coverMediaId,
				seoTitle: post.seoTitle,
				seoDescription: post.seoDescription,
				authorId: post.authorId,
				publishedAt: publishedAt,
				createdAt: post.createdAt,
				updatedAt: publishedAt
		};
}
```

Conventions:
- Files: `lowerCamelCase.vj`
- Functions: `lowerCamelCase`
- Types: `PascalCase`
- Use small focused modules with one dominant responsibility.
- Prefer canonical express modules over alternate router experiments.
- Avoid hidden mutation in handlers; prefer explicit transformed return values where practical.

## Testing Strategy

Test levels:
- Unit tests
	- domain validation
	- slug logic
	- markdown rendering helpers
	- SEO helper rules
- Integration tests
	- repository CRUD against SQLite test database
	- route handler behavior through request/response helpers
	- Bearer JWT login, refresh, logout, and authorization flow
- End-to-end tests
	- login flow
	- create draft
	- publish post
	- render public post page
	- upload media and reference it in content

Test locations:
- `vjblog/tests/unit/`
- `vjblog/tests/integration/`
- `vjblog/tests/e2e/`

Coverage expectations:
- Critical domain and repository logic must have direct tests.
- Every bug fix must include a regression test.
- Public routing and admin auth flows must have integration or e2e coverage.

Execution guidance:
- Prefer timeout-guarded test commands when running noisy VJ runtime scenarios.

## Boundaries

Always:
- Use canonical VJ Express modules for the main blog framework.
- Validate external input at route boundaries.
- Write tests for domain logic and bug fixes.
- Keep SQL inside repository modules.
- Use unique, sanitized filenames for uploaded media.

Ask first:
- Adding third-party dependencies or external services.
- Changing the storage engine away from SQLite.
- Introducing client-side framework dependencies.
- Adding background job infrastructure.
- Changing the JWT algorithm, token storage boundary, or refresh-token policy.

Never:
- Commit secrets, admin credentials, or production database files.
- Write raw SQL in route handlers.
- Edit vendor or generated artifacts to implement blog features.
- Remove failing tests instead of fixing root causes.
- Treat experimental express router variants as the canonical framework path.

## Success Criteria

- A developer can start the VJ Blog app and serve both public pages and admin CMS routes from one VJ Express application.
- Posts, categories, tags, media, and settings are persisted in SQLite with clear repository APIs.
- Admin login protects all CMS routes.
- Editors can create, edit, save draft, preview, and publish posts.
- Public readers can browse homepage, post pages, categories, tags, archives, and RSS.
- Media uploads are stored on disk with metadata tracked in SQLite.
- Canonical route, service, and repository structure is documented and followed.
- Unit, integration, and end-to-end tests exist for the main workflows.

## Open Questions

1. Should first release support Markdown only, or both Markdown and HTML/rich text editing?
2. Is the admin role model just `admin` and `editor`, or do you want more granular permissions?
3. Should scheduled publishing be handled only on request-time checks, or do you want a background publish job model later?
4. Should the public JSON API be part of v1, or remain admin-internal only for the first milestone?
5. Do you want theme switching in v1, or just one default blog theme with clean extension points?

## Next Phase

After you review this spec, the next step is to produce:
- a technical implementation plan
- then a sequenced task list
- then incremental implementation slices
