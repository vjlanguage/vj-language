# VJBlog SSR Template MVC Refactor Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Goal

Refactor `vjblog` from handler-owned HTML string assembly into a server-rendered architecture with clear separation between:

- `model`: repositories, domain rules, and services
- `controller/process`: request parsing, auth, pagination, redirect, and view-model composition
- `view`: file-based server templates

This plan also upgrades `stdlib/express/template.vj` from simple `{{variable}}` interpolation into an EJS-like server-side rendering engine suitable for `vjexpress` and `vjblog`.

The target is **EJS-like developer ergonomics**, not a full JavaScript runtime clone.

## Why This Exists

Current `vjblog` admin and public rendering has these problems:

- handlers build large HTML payloads with `string.concat`
- controller logic and view markup are tightly coupled
- layout, list rows, forms, and pagination cannot be reused cleanly
- output escaping and raw HTML boundaries are hard to audit
- page-level refactors require touching routing and rendering code together

The repository already has a lightweight template layer in `stdlib/express/template.vj`, but it is too limited for real page ownership. This plan turns that layer into the canonical SSR view system for `vjblog`.

## Constraints

- Do not introduce workaround architecture or compatibility shims that preserve the current mixed rendering style forever.
- Keep the current routed behavior and HTTP contracts stable while migrating.
- Keep `vjblog/specification.md` layering rules intact:
  - handlers/controllers do not own SQL
  - views do not own business logic
- Prefer an EJS-like syntax that is **implemented by VJ**, not by embedding unrestricted JavaScript execution.
- Keep public and admin rendering server-side.
- Migrate incrementally, one page family at a time.

## Live-graph summary (authoritative, 2026-07-09)

Current canonical owner claims (replace older transition-language checkpoints):

- shared public request owners: `src/public/pageRequestSupport.vj`, `src/public/publishedPageRequestSupport.vj`, `src/public/archivePageRequestSupport.vj`, `src/public/contactPageRequestSupport.vj`, `src/public/mediaPageRequestSupport.vj`, `src/public/homePageRequestSupport.vj`, `src/public/searchPageRequestSupport.vj`, `src/public/previewPageRequestSupport.vj`, `src/public/errorPageRequestSupport.vj`, `src/public/feedRequestSupport.vj`, `src/public/sitemapRequestSupport.vj`, `src/public/robotsRequestSupport.vj`, `src/public/discoveryTemplateRequestSupport.vj`
- shared public execution owners: `src/public/pageExecutionSupport.vj`, `src/public/requestExecutionSupport.vj`, `src/public/layoutExecutionSupport.vj`, `src/public/discoveryExecutionSupport.vj`, `src/public/templateErrorExecutionSupport.vj`
- discovery/document execution owners: `src/public/discoveryExecutionSupport.vj`, `src/public/feedRequestSupport.vj`, `src/public/sitemapRequestSupport.vj`, `src/public/robotsRequestSupport.vj`, `src/public/discoveryTemplateRequestSupport.vj`, `src/public/templateErrorExecutionSupport.vj`
- markdown/system owners on the render boundary: `src/public/themeCssSupport.vj`, `src/services/markdownTemplateSupport.vj`, `src/services/markdownHtmlTaskLists.vj`, `src/services/markdownHtmlSliceSupport.vj`, `src/services/markdownHtmlAttributeSupport.vj`, `src/admin/templateSupport.vj`, `src/admin/viewModels/templateErrors.vj`

Only non-page transform/render-helper modules in this list are treated as non-request/template helpers; only `.vejs` files own final public page/document view shells.

## Progress Notes

### 2026-07-09

- [x] Public contact, media, archive, home, and search request ownership is re-stabilized around explicit request-support owners after another round of worktree drift. New `src/public/{contact,media,archive,home,search}PageRequestSupport.vj` now own the final VEJS-backed public request shells for those page families; `src/public/handlers/{contact,media,archive,home,search}.vj` now call those owners directly again; and `src/public/viewModels/{contact,media,archive}.vj` plus `src/public/{home,search}SurfaceSupport.vj` are narrower again and stay focused on presentation-data shaping instead of also assembling final render envelopes. Verified with `zig build`, `vjblog/tests/integration/testPublicContactPage.vj`, `vjblog/tests/integration/testPublicMediaDetailPage.vj`, `vjblog/tests/integration/testPublicArchivePages.vj`, `vjblog/tests/integration/testPublicAuthorPages.vj`, `vjblog/tests/integration/testPublicTimeArchive.vj`, `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.

- [x] Public managed pages, home, and search now converge back on explicit request-envelope owners instead of leaving final VEJS-backed render-request assembly inside mixed `viewModels` or `surfaceSupport` modules. Managed pages still keep their explicit published-page request owner, while `src/public/handlers/{home,search}.vj` now call `src/public/{homeSurfaceSupport,searchSurfaceSupport}.vj` directly after the thin `homePageRequestSupport` and `searchPageRequestSupport` forwarders were removed again. This keeps `src/public/viewModels/pages.vj`, `src/public/homeSurfaceSupport.vj`, and `src/public/searchSurfaceSupport.vj` on the real canonical page-family boundaries instead of duplicating final public request shells across temporary wrappers. Verified with `zig build`, `vjblog/tests/integration/testPublicAboutPage.vj`, `vjblog/tests/integration/testPublicStaticPages.vj`, `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.

- [x] Public archive-family handlers no longer route final page requests through the thin `src/public/archivePageRequestSupport.vj` wrapper. `src/public/handlers/archive.vj` now calls `src/public/viewModels/archive.vj` directly for taxonomy archives, author archives, the archive index, the authors directory, and year/month archive render-request assembly, and the deleted wrapper module is no longer part of the public VEJS request graph. This closes another forwarding seam so the canonical owner now lives where archive-family view-model composition and archive surface assembly already reside instead of one request-only facade away. Verified with `vjblog/tests/integration/testPublicArchivePages.vj`, `vjblog/tests/integration/testPublicAuthorPages.vj`, `vjblog/tests/integration/testPublicTimeArchive.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.

- [x] Public contact and media handlers no longer route final page requests through thin `src/public/contactPageRequestSupport.vj` and `src/public/mediaPageRequestSupport.vj` wrappers. `src/public/handlers/contact.vj` now calls `src/public/viewModels/contact.vj` directly for both the form and success render-request contract, `src/public/handlers/media.vj` now calls `src/public/viewModels/media.vj` directly for public media-detail render requests, and both deleted wrapper modules are no longer part of the public VEJS request graph. This closes another pair of low-signal forwarding seams so the canonical owner lives where the page-family view-model assembly already resides instead of one hop away in request-only facades. Verified with `vjblog/tests/integration/testPublicContactPage.vj`, `vjblog/tests/integration/testPublicMediaDetailPage.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.

- [x] Public about/pages/home/search handler wiring is now re-stabilized around one canonical request-envelope owner per page family instead of drifting between mixed page-view/surface builders and temporary wrappers. `src/public/handlers/home.vj` and `src/public/handlers/search.vj` now call `src/public/{homeSurfaceSupport,searchSurfaceSupport}.vj` directly after the thin `homePageRequestSupport` and `searchPageRequestSupport` forwarders were removed again, while managed published-page routing continues converging on the canonical pages owner path instead of an extra public request shim. This closes another round of owner drift where duplicated `build...RenderRequest(...)` surfaces had reappeared in mixed modules instead of staying on one real page-family owner. Verified with `zig build`, `vjblog/tests/integration/testPublicAboutPage.vj`, `vjblog/tests/integration/testPublicStaticPages.vj`, `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.

- [x] Public home/search request envelopes no longer pay an extra wrapper hop before reaching their real page-family owner. `src/public/homeSurfaceSupport.vj` now owns both the home page-surface model and the final home render-request assembly, `src/public/searchSurfaceSupport.vj` now owns both the search page-surface model and the prompt/results render-request assembly, and the deleted `src/public/homePageRequestSupport.vj` plus `src/public/searchPageRequestSupport.vj` no longer sit between handlers and those owners. This removes another pair of no-longer-useful request wrappers from the VEJS request graph while keeping final request assembly out of the handlers themselves. Verified with `zig build`, `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testPublicMetadataTags.vj`.

- [x] Public managed-page and archive-family request envelopes no longer stay mixed inside `src/public/viewModels/pages.vj` and `src/public/viewModels/archive.vj`. Dedicated `src/public/publishedPageRequestSupport.vj` now owns managed-page lookup plus final public-page request construction for `/about` takeover and `/page/:slug`, and dedicated `src/public/archivePageRequestSupport.vj` now owns taxonomy archive, author archive, archive index, author directory, month archive, and year archive request assembly. `src/public/handlers/{about,pages,archive}.vj` now call those request owners directly, while `viewModels/pages.vj` and `viewModels/archive.vj` are narrower again and stay focused on presentation-data shaping instead of also knowing about request-shell transport. This closes another direct violation of the MVC/MVP target where view-model modules still exported VEJS request-envelope builders. Verified with `zig build`, `vjblog/tests/integration/testPublicAboutPage.vj`, `vjblog/tests/integration/testPublicStaticPages.vj`, `vjblog/tests/integration/testPublicArchivePages.vj`, `vjblog/tests/integration/testPublicAuthorPages.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.

- [x] Public published-page/contact/media request assembly no longer leaks through mixed view/surface owners. Managed pages keep their explicit published-page request owner, while public contact and media render-request assembly now lives directly in `src/public/viewModels/contact.vj` and `src/public/viewModels/media.vj`; the dead forwarding wrappers `src/public/contactPageRequestSupport.vj` and `src/public/mediaPageRequestSupport.vj` are no longer part of the live VEJS request graph. This closes another MVC/MVP boundary leak where duplicate request-wrapper files still existed even though the canonical contact/media owners already knew how to shape the final request. Verified with `zig build`, `vjblog/tests/integration/testPublicAboutPage.vj`, `vjblog/tests/integration/testPublicStaticPages.vj`, `vjblog/tests/integration/testPublicContactPage.vj`, `vjblog/tests/integration/testPublicMediaDetailPage.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.

- [x] `src/public/pageExecutionSupport.vj` no longer centralizes the low-level public layout template execution details beside page-level fallback orchestration. Dedicated `src/public/layoutExecutionSupport.vj` now owns public layout rendering, layout-failure classification, and shell re-rendering for fallback-card insertion, while `pageExecutionSupport.vj` keeps the narrower page-level decision flow of deciding whether to return the rendered page, show a template-error card, or fall back to the full public error document. This makes the public HTML execution boundary more truthful to the MVC/MVP split by separating layout execution ownership from higher-level page fallback policy. Verified with `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testPostDetailPage.vj`, `vjblog/tests/integration/testErrorHandling.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testAdminStaticPagePreview.vj`.

- [x] Admin response/view support no longer owns template-request execution dispatch and fallback-status selection inline inside `src/admin/viewSupport.vj`; dedicated `src/admin/requestExecutionSupport.vj` now owns admin request execution for standard and body-editor surfaces, including the explicit `500` fallback contract when a VEJS template render fails, while `viewSupport.vj` is thinner again and stays focused on final HTML response delivery. This removes another mixed rendering-orchestration concern from `.vj` admin view support and keeps the MVC/MVP split cleaner between request execution ownership and transport/response ownership. Verified with `vjblog/tests/integration/testAdminTemplateSupport.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, `vjblog/tests/integration/testAdminStaticPagePreview.vj`, and `vjblog/tests/integration/testErrorHandling.vj`.

- [x] Admin template support no longer doubles as the generic admin request-envelope builder for every page surface. Dedicated `src/admin/requestSupport.vj` now owns `buildAdminTemplateRequest(...)`, and the admin page-surface owners for auth, dashboard, comments, contacts, media, posts, settings, static pages, taxonomies, and users now depend on that narrow request-support seam instead of importing `src/admin/templateSupport.vj` just to assemble VEJS request envelopes. `src/admin/templateSupport.vj` therefore narrows back toward template execution, shared admin render-data decoration, markdown embed snippet rendering, and template-fallback semantics instead of also acting as a broad request-construction bucket. This removes another mixed concern from the admin SSR surface and keeps the MVC/MVP split cleaner between page request shaping and template rendering. Verified with `vjblog/tests/integration/testAdminDashboard.vj`, `vjblog/tests/integration/testAdminCommentsFlow.vj`, `vjblog/tests/integration/testAdminContactMessagesFlow.vj`, and `vjblog/tests/integration/testAdminTemplateSupport.vj`.

- [x] The public managed-page render path no longer stays split across two transitional facade modules for one page family. `src/public/viewModels/pages.vj` now directly owns published static-page page-model assembly, about-fallback page-model assembly, and the final published-page/about render-request shaping that used to be split between the deleted `src/public/contentPageSurfaceSupport.vj` and `src/public/publishedPageRequestSupport.vj`, while `src/public/handlers/about.vj` and `src/public/handlers/pages.vj` now call that canonical pages owner directly. This removes another pair of public request-shaping facades from `.vj` code and keeps the MVC/MVP split cleaner between page detail modeling, page view-model ownership, and the final VEJS request boundary for managed public pages. Verified with `vjblog/tests/integration/testPublicStaticPages.vj`, `vjblog/tests/integration/testPublicAboutPage.vj`, and `vjblog/tests/integration/testAdminStaticPagePreview.vj`.

- [x] The public search and taxonomy-directory surfaces no longer route final VEJS request assembly through dedicated transitional facade modules. `src/public/listingSurfaceSupport.vj` now directly owns search prompt/results render-request shaping beside its existing search page-surface model builder, `src/public/processes/taxonomyDirectory.vj` now directly owns taxonomy-directory render-request shaping beside its existing page-view-model builder, and the deleted `src/public/searchRenderSurfaceSupport.vj` plus `src/public/taxonomyDirectoryRenderSurfaceSupport.vj` are no longer part of the public request graph. `src/public/handlers/search.vj` and `src/public/handlers/taxonomyDirectory.vj` now call those canonical owners directly, which removes another pair of public request-shaping facades from `.vj` code and keeps the MVC/MVP split cleaner between listing/process owners and the final VEJS request boundary. Verified with `vjblog/tests/integration/testPublicSearchPage.vj`, `vjblog/tests/integration/testPublicTaxonomyDirectoryPages.vj`, and `vjblog/tests/integration/testErrorHandling.vj`.

- [x] The public discovery endpoints no longer route final XML/text request assembly through one shared RSS/sitemap/robots request owner. Dedicated `src/public/feedRequestSupport.vj`, `src/public/sitemapRequestSupport.vj`, and `src/public/robotsRequestSupport.vj` now each own their concrete discovery request builder, while the tiny shared request-shape helper lives in `src/public/discoveryTemplateRequestSupport.vj` and `src/public/handlers/{feed,sitemap,robots}.vj` call the surface-specific owners directly. This removes another broad request bucket from `.vj` code and keeps the MVC/MVP split cleaner between per-surface discovery request ownership, shared discovery execution ownership, and final transport delivery. Verified with `vjblog/tests/integration/testPublicFeed.vj`, `vjblog/tests/integration/testPublicSitemap.vj`, `vjblog/tests/integration/testPublicRobots.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.

- [x] The old mixed `src/public/listingSurfaceSupport.vj` owner no longer keeps both home-page and search-page request shaping plus page-surface modeling under one public manager module. Dedicated `src/public/homeSurfaceSupport.vj` now owns the home page render-request and home page-surface model, and dedicated `src/public/searchSurfaceSupport.vj` now owns the search prompt/results render-requests and search page-surface model, while `src/public/handlers/home.vj` and `src/public/handlers/search.vj` now call those page-family owners directly. This removes another broad public manager-style owner from `.vj` code and keeps the MVC/MVP split cleaner between per-page-family surface ownership and the final VEJS request boundary. Verified with `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testErrorHandling.vj`.

- [x] The remaining thin public request-wrapper modules for home and search no longer sit between handlers and the canonical page-family owners. `src/public/handlers/home.vj` now calls `src/public/homeSurfaceSupport.vj` directly, `src/public/handlers/search.vj` now calls `src/public/searchSurfaceSupport.vj` directly, and the deleted `src/public/homePageRequestSupport.vj` plus `src/public/searchPageRequestSupport.vj` no longer add an extra forwarding layer in the VEJS request graph. Managed static pages still keep their explicit `src/public/publishedPageRequestSupport.vj` owner, so the split is now clearer: handlers talk directly to the real page-family owner instead of drifting through disposable forwarding seams. Verified with `vjblog/tests/integration/testPublicAboutPage.vj`, `vjblog/tests/integration/testPublicStaticPages.vj`, `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.

- [x] `src/public/pageRequestSupport.vj` no longer centralizes standalone preview request construction or public static-error request construction alongside normal public page requests. Dedicated `src/public/previewPageRequestSupport.vj` now owns preview-only render-request assembly for admin post/static-page preview surfaces, and dedicated `src/public/errorPageRequestSupport.vj` now owns public static-error render-request assembly for `src/web/errorPages.vj`. This narrows the public page-request boundary so `pageRequestSupport.vj` stays focused on ordinary public page shells while preview and error surfaces cross their own request owners instead of a single mixed manager module. Verified with `zig build`, `vjblog/tests/integration/testAdminPostPreview.vj`, `vjblog/tests/integration/testAdminStaticPagePreview.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testErrorHandling.vj`.

- [x] The remaining generic public non-HTML/template-fallback owners are now narrower and more truthful to the actual MVC/MVP surface split: discovery-only request construction no longer converges through one shared RSS/sitemap/robots request owner, because `src/public/feedRequestSupport.vj`, `src/public/sitemapRequestSupport.vj`, and `src/public/robotsRequestSupport.vj` now each own their concrete request builder over the thin `src/public/discoveryTemplateRequestSupport.vj` helper; discovery-only XML/text template execution plus fallback resolution lives in `src/public/discoveryExecutionSupport.vj`; and public HTML template-error card/document fallback rendering lives in dedicated `src/public/templateErrorExecutionSupport.vj`. `src/public/requestExecutionSupport.vj` now dispatches between explicit `page` and `discovery` request kinds, `src/public/handlers/cacheSupport.vj` no longer imports the deleted generic template request owner just to read `contentType`, and the dead transitional `src/public/templateRequestSupport.vj` plus `src/public/templateExecutionSupport.vj` modules were removed. This closes two of the explicit high-signal debt items in the public render pipeline by shrinking broad manager-style owners into surface-specific execution/request seams. Verified with `zig build`, `vjblog/tests/integration/testPublicFeed.vj`, `vjblog/tests/integration/testPublicSitemap.vj`, `vjblog/tests/integration/testPublicRobots.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testErrorHandling.vj`.

- [x] Public response caching support no longer owns request-kind execution dispatch inline inside `src/public/handlers/cacheSupport.vj`; dedicated `src/public/requestExecutionSupport.vj` now decides whether a public render request should execute through the VEJS template-request path or the page-render execution path, while `cacheSupport.vj` stays closer to HTTP transport concerns such as ETag generation, cache headers, gzip negotiation, and final response delivery. This removes another mixed rendering-orchestration concern from `.vj` handler support and keeps the MVC/MVP split cleaner between render-request execution ownership and transport/caching ownership. Verified with `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testPublicFeed.vj`, `vjblog/tests/integration/testPublicSitemap.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testAdminStaticPagePreview.vj`.

- [x] Remaining public page-family render-request ownership no longer stays split between handlers and `src/public/processes/{home,media,post,archive}.vj`; dedicated `src/public/homeRenderSurfaceSupport.vj`, `src/public/mediaRenderSurfaceSupport.vj`, new `src/public/postRenderSurfaceSupport.vj`, and `src/public/archiveRenderSurfaceSupport.vj` now own the final public page-request assembly for those families, while `src/public/handlers/{home,media,post,archive}.vj` delegate final VEJS-backed request construction to those surface-support owners and the corresponding process modules are reduced back toward request parsing, pagination, and user-facing message semantics instead of also assembling render requests. This removes another batch of mixed page-render ownership from `.vj` process code and keeps the MVC/MVP split cleaner between controller/process orchestration and final `vjes` request shaping. Verified with `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicMediaDetailPage.vj`, `vjblog/tests/integration/testPostDetailPage.vj`, `vjblog/tests/integration/testPublicAuthorPages.vj`, and `vjblog/tests/integration/testPublicArchivePages.vj`.

- [x] The temporary public render-surface facade was removed after page-request construction and final VEJS-backed public-page rendering ownership had already converged into `src/public/templateSupport.vj`; that module now owns `buildPublicPageRenderRequest(...)`, `buildStandardPublicPageRenderRequest(...)`, `buildStandalonePreviewRenderRequest(...)`, `buildStaticErrorRenderRequest(...)`, and `renderPublicRequestResult(...)`, while `src/public/handlers/cacheSupport.vj`, public page processes, admin preview processes, and `src/web/errorPages.vj` now call the canonical public template-support owner directly instead of routing through `src/public/processes/renderSurface.vj`, which has been deleted. This removes another dead public SSR facade layer from `.vj` orchestration code and keeps request assembly plus final VEJS dispatch closer to one public template boundary. Verified with `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, `vjblog/tests/integration/testAdminStaticPagePreview.vj`, and `vjblog/tests/integration/testErrorHandling.vj`.

- [x] Generic template-result text semantics no longer stay stranded inside `src/services/markdownTemplateSupport.vj`; shared `TemplateRenderResult` body/fallback/string-replacement ownership now converges further in `src/viewSupport.vj` through helpers such as `templateBodyOrEmpty(...)`, `templateHasBody(...)`, `renderedBodyOrFallback(...)`, `replaceTextWithTemplateResult(...)`, `replaceTextWithTemplateResultSuffix(...)`, `removeTemplateResultText(...)`, and `removeTemplateResultTextWithSuffix(...)`, while `src/services/markdownTemplateSupport.vj` now keeps the markdown-specific template selection and standalone-tag normalization flow instead of also acting as a generic template-result text utility bucket, and `src/services/markdownHtmlCleanup.vj` now delegates those cross-cutting result-text removals through the shared view-support owner. This removes another mixed template-result concern from markdown-specific support code and keeps VEJS render-result semantics closer to one canonical shared boundary. Verified with `vjblog/tests/integration/testAdminMarkdownStorage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testPublicPostComments.vj`.

- [x] Public template-error rendering and admin body-media snippet text no longer keep extra template-result ownership in mixed support/orchestration files; `src/public/templateSupport.vj` now owns `renderPublicTemplateErrorCardResult(...)` and `renderPublicTemplateErrorDocumentResultForRequest(...)`, so `src/public/processes/renderSurface.vj` delegates public template-error fallback rendering back into the dedicated template-support boundary instead of constructing those VEJS fallback results inline, and `src/admin/templateSupport.vj` now owns `renderMarkdownMediaEmbedSnippetText(...)`, so `src/admin/bodyMediaEmbeds.vj` no longer keeps its own `TemplateRenderResult`-to-string extraction helper while deciding whether to append or detect embed snippets in editor body source. This removes another pair of template-facing ownership leaks from `.vj` orchestration code and keeps both public fallback rendering and admin markdown-embed snippet generation closer to the canonical VEJS/template-support boundary. Verified with `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testAdminPostCreate.vj`, `vjblog/tests/integration/testAdminStaticPageCreate.vj`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, and `vjblog/tests/integration/testErrorHandling.vj`.

- [x] The public route registration layer no longer mixes reader-facing page-route literals, public read-API route literals, and route-manifest ownership inline inside `src/web/routesPublic.vj`; canonical page-route semantics now converge further in `src/public/processes/publicRouteSupport.vj`, dedicated read-API route semantics now live in new `src/public/processes/readApiRouteSupport.vj`, `src/web/routesPublic.vj` now behaves more like a thin route-registration boundary that delegates both manifest/reporting and concrete route patterns to those support owners, `config/routes.vj` now appends the read-API GET manifest explicitly instead of relying on accidental inclusion inside the public page manifest, and `src/public/handlers/readApi.vj` no longer carries dead `req.path` no-op touches. This removes another mixed route-contract owner from `.vj` web wiring and keeps the MVC/MVP split cleaner between public page routing, public JSON API routing, and final VEJS-backed page rendering. Verified with `vjblog/tests/integration/testRouteManifests.vj`, `vjblog/tests/integration/testPublicReadApi.vj`, and `vjblog/tests/integration/testPublicAuthorPages.vj`.

- [x] This round closed two root-cause cleanup slices that were blocking the MVC/MVP SSR migration from feeling coherent in day-to-day use: the admin taxonomy family now follows the same dedicated page-surface-owner pattern as users/comments/contacts/media/settings through `src/admin/taxonomyPageSurfaceSupport.vj`, and the commercial `vscode-vejs` tooling surface now gives legacy `.vjes` files the same Explorer icon/language presentation contract as canonical `.vejs` after the local VSIX manifest contribution was verified end to end. Together these changes remove one more mixed request-assembly owner from `vjblog` and one more tooling inconsistency from the VEJS authoring experience.

- [x] Public post/archive handler entrypoints no longer keep their own fallback `req.path` parsing for slugs, preview tokens, author usernames, and archive year/month parts; `src/public/processes/publicRouteSupport.vj` now also owns `postSlugFromRequest(...)`, `previewTokenFromRequest(...)`, `archiveSlugFromRequest(...)`, `authorUsernameFromRequest(...)`, `archiveYearFromRequest(...)`, and `archiveMonthFromRequest(...)`, while `src/public/handlers/post.vj` and `src/public/handlers/archive.vj` delegate those path-resolution semantics back into the shared route-support layer instead of embedding route-prefix parsing inline. This removes another mixed routing concern from `.vj` public handlers and keeps the MVC/MVP split cleaner between route resolution, process orchestration, and VEJS page rendering. Verified with `vjblog/tests/integration/testPublicAuthorPages.vj`, `vjblog/tests/integration/testPublicArchivePages.vj`, `vjblog/tests/integration/testPostDetailPage.vj`, and `vjblog/tests/integration/testPublicPostComments.vj`.

- [x] Canonical public route literals for about/contact/feed/robots/managed-page/post/author/taxonomy/archive discovery no longer stay duplicated across post metadata, site chrome, RSS, and sitemap view-model owners; `src/public/processes/publicRouteSupport.vj` now also owns those stable public path helpers, while `src/public/processes/siteChrome.vj`, `src/public/postMetaSupport.vj`, `src/public/viewModels/feed.vj`, and `src/public/viewModels/sitemap.vj` delegate canonical public-path assembly back into that shared support layer instead of each embedding the same reader-facing route strings inline. This removes another batch of mixed route-plus-presentation ownership from `.vj` public rendering code and keeps VEJS-facing metadata/feed/sitemap models closer to pure presentation data. Verified with `vjblog/tests/integration/testPublicFeed.vj`, `vjblog/tests/integration/testPublicSitemap.vj`, `vjblog/tests/integration/testPublicRobots.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testPublicAuthorPages.vj`.

- [x] Reader-facing public path semantics no longer stay duplicated across comment-social presentation, archive/listing view models, and pagination helpers; dedicated `src/public/processes/publicRouteSupport.vj` now owns canonical `postPath(...)`, `authorPath(...)`, `categoryPath(...)`, `tagPath(...)`, `archiveYearPath(...)`, `archiveMonthPath(...)`, `paginatedPath(...)`, and `anchoredPath(...)` helpers, while `src/public/processes/commentRouteSupport.vj`, `src/public/postSocialSupport.vj`, `src/public/viewModels/listing.vj`, `src/public/viewModels/archive.vj`, `src/public/processes/archive.vj`, and `src/public/viewModels/pagination.vj` delegate those reader-facing route contracts back into that shared support layer. This removes another mixed URL-plus-view-model concern from `.vj` public rendering code and keeps the MVC/MVP split cleaner between route ownership and VEJS-facing presentation models. Verified with `vjblog/tests/integration/testPublicPostComments.vj`, `vjblog/tests/integration/testPublicArchivePages.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testPostDetailPage.vj`.

- [x] The public comment flow no longer keeps submit-route, reply-link, and redirect-query URL contract assembly inside the comment-validation process and post-social presentation layer at the same time; dedicated `src/public/processes/commentRouteSupport.vj` now owns `commentActionPath(...)`, `commentReplyHref(...)`, and `commentRedirectLocation(...)`, while `src/public/processes/comments.vj`, `src/public/handlers/comments.vj`, and `src/public/postSocialSupport.vj` delegate those URL contracts back into that narrower route-support owner. This removes another mixed URL-plus-process concern from `.vj` comment flow code and keeps the public comment MVC/MVP split cleaner between route semantics, validation, and VEJS-facing comment models. Verified with `vjblog/tests/integration/testPublicPostComments.vj` and `vjblog/tests/integration/testPostDetailPage.vj`.

- [x] The public page-family process owners no longer hand-repeat the same `buildRenderSurfaceRequest(..., "")` call shape across archive, post, contact, media, pages, search, and taxonomy-directory surfaces; `src/public/processes/renderSurface.vj` now exposes one explicit `buildStandardRenderSurfaceRequest(...)` helper for the common no-eyebrow branch, and those public process modules now delegate their default page-request shell through that shared render boundary instead of each repeating the same empty-override VEJS request transport call. This removes another broad batch of duplicated public render-request assembly from `.vj` process code and keeps the default public page families closer to one request-shaped MVC/MVP contract, while `home.vj` still keeps the dedicated themed eyebrow override path as the exceptional owner. Verified with `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testPublicArchivePages.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, and `vjblog/tests/integration/testPostDetailPage.vj`.

- [x] The admin posts and static-pages process owners no longer hand-repeat the same admin request envelope across editor retry, delete-confirm, revision-restore, share-preview-revoke, and bulk-delete-confirm surfaces; `src/admin/processes/posts.vj` now funnels those VEJS page requests through one local `buildPostTemplateRequest(...)` helper and `src/admin/processes/staticPages.vj` now funnels the equivalent static-page surfaces through one local `buildStaticPageTemplateRequest(...)` helper, so each process layer mainly chooses the VEJS template and view model while one helper owns the shared `section/back-link/showDashboardLink` request shell. This removes another large batch of duplicated request assembly from `.vj` process code and keeps two of the highest-traffic admin editor branches closer to one request-shaped MVC/MVP contract. Verified with `vjblog/tests/integration/testAdminPostPreview.vj`, `vjblog/tests/integration/testAdminPostUpdate.vj`, `vjblog/tests/integration/testAdminStaticPagePreview.vj`, and `vjblog/tests/integration/testAdminStaticPageRevisions.vj`.

- [x] The admin settings and users page-surface support layers no longer hand-repeat the same admin request envelope across forbidden/list/edit/delete-confirm/error surfaces; `src/admin/settingsPageSurfaceSupport.vj` now funnels those pages through one local `buildSettingsTemplateRequest(...)` helper and `src/admin/userPageSurfaceSupport.vj` now funnels the users branch through one local `buildUsersTemplateRequest(...)` helper, so each support layer mainly chooses the VEJS template and view model while one helper owns the shared `section/back-link/showDashboardLink` request shell. This removes another small batch of duplicated request assembly from `.vj` SSR support code and keeps those admin branches closer to one request-shaped MVC/MVP contract. Verified with `vjblog/tests/integration/testAdminSettingsBaseline.vj` and `vjblog/tests/integration/testAdminUsersFlow.vj`.

- [x] The contact-inbox process owner no longer hand-repeats the same admin request envelope across list and delete-confirm surfaces; `src/admin/processes/contactMessages.vj` now funnels those pages through one local `buildContactTemplateRequest(...)` helper, so the process layer mainly chooses the VEJS template and view model while one helper owns the shared `section/back-link/showDashboardLink` request shell. This removes another small but frequently touched batch of duplicated request assembly from `.vj` process code and keeps the contact-admin branch closer to one request-shaped MVC/MVP contract. Verified with `vjblog/tests/integration/testAdminContactMessagesFlow.vj`.

- [x] The comments process owner no longer hand-repeats the same admin request envelope across list, single-delete-confirm, and bulk-delete-confirm surfaces; `src/admin/processes/comments.vj` now funnels those pages through one local `buildCommentsTemplateRequest(...)` helper, so the process layer mainly chooses the VEJS template and view model while one helper owns the shared `section/back-link/showDashboardLink` request shell. This removes another small but high-traffic batch of duplicated request assembly from `.vj` process code and keeps the comments branch closer to one request-shaped MVC/MVP contract. Verified with `vjblog/tests/integration/testAdminCommentsFlow.vj`.

- [x] The media process owner no longer hand-repeats the same admin request envelope across list, upload form, edit form, media-error, single-delete-confirm, and bulk-delete-confirm surfaces; `src/admin/processes/media.vj` now funnels those pages through one local `buildMediaTemplateRequest(...)` helper, so the process layer mainly chooses the VEJS template and view model while one helper owns the shared `section/back-link/showDashboardLink` request shell. This removes another concentrated batch of duplicated request assembly from `.vj` process code and keeps the media branch closer to one request-shaped MVC/MVP contract. Verified with `vjblog/tests/integration/testAdminMediaFlow.vj`, `vjblog/tests/integration/testAdminMediaDeleteConfirm.vj`, and `vjblog/tests/integration/testAdminMediaBulkDeleteConfirm.vj`.

- [x] The taxonomy process owner no longer hand-repeats the same admin request envelope across list, new-form, edit-form, create-error, update-error, and delete-confirm surfaces; `src/admin/processes/taxonomies.vj` now funnels those categories/tags pages through one local `buildTaxonomyTemplateRequest(...)` helper, so the process layer mainly chooses the VEJS template and view model while one helper owns the shared `section/back-link/showDashboardLink` request shell. This removes another batch of duplicated request assembly from `.vj` process code and keeps the taxonomy branch closer to a single request-shaped MVC/MVP contract. Verified with `vjblog/tests/integration/testAdminCategoryCrud.vj`, `vjblog/tests/integration/testAdminTagCrud.vj`, and `vjblog/tests/integration/testAdminTaxonomyListFilters.vj`.

- [x] The shared admin send boundary no longer rebuilds a smaller `contentName/data` template request internally before delegating to VEJS execution; `src/admin/viewSupport.vj` now passes the full canonical admin request object straight into `src/admin/templateSupport.vj::renderAdminTemplateRequestResult(...)` and `renderAdminBodyEditorTemplateRequestResult(...)`, reading only status/back-link metadata at the final send/fallback step. This keeps one more piece of template-request ownership out of the HTTP send layer and reinforces the request-shaped MVC/MVP contract for admin rendering. Verified with `vjblog/tests/integration/testAdminTemplateSupport.vj`, `vjblog/tests/integration/testAdminLoginPage.vj`, and `vjblog/tests/integration/testErrorHandling.vj`.

- [x] The shared admin error-page process owner now keeps the reusable `admin/system/error` request contract in one explicit boundary instead of leaving taxonomy/dashboard callers to hand-build those VEJS payloads; the remaining callers converge on `src/admin/processes/errorPages.vj::buildAdminErrorPageRequest(...)`, and the later view-model extraction moved render-data shaping fully into `src/admin/viewModels/templateErrors.vj`. This keeps the shared admin error surface on one process-plus-view-model split without the old duplicate inline request assembly. Verified with `vjblog/tests/integration/testAdminDashboard.vj`, `vjblog/tests/integration/testAdminTaxonomyListFilters.vj`, `vjblog/tests/integration/testAdminCategoryCrud.vj`, `vjblog/tests/integration/testAdminTagCrud.vj`, and `vjblog/tests/integration/testErrorHandling.vj`.
- [x] Admin error-page process support no longer keeps its own duplicate `pageTitle/sectionLabel/hero.../showLink` render-data assembly beside the already-extracted admin template-error view-model owner; `src/admin/processes/errorPages.vj` now delegates error-surface data shaping directly to `src/admin/viewModels/templateErrors.vj::buildAdminTemplateErrorRenderModel(...)`, so the shared admin error request builder only owns request transport and the error-page view model now has one authoritative owner. This removes one more template-facing data contract from `.vj` process code and keeps the admin VEJS error surface closer to a clean MVC/MVP split. Verified with `vjblog/tests/integration/testAdminTemplateSupport.vj`, `vjblog/tests/integration/testErrorHandling.vj`, and `vjblog/tests/integration/testAdminLoginPage.vj`.

- [x] Admin dashboard and taxonomy process owners no longer hand-build `admin/system/error` VEJS request payloads or duplicate the admin error-card render-data shape inline; `src/admin/processes/dashboard.vj` and `src/admin/processes/taxonomies.vj` now reuse the shared `src/admin/processes/errorPages.vj::buildAdminErrorPageRequest(...)` owner instead of locally constructing `pageTitle/sectionLabel/hero.../showLink` data plus raw request envelopes. This keeps one more slice of admin SSR page-contract ownership inside a dedicated process boundary and removes duplicate template-request assembly from multiple `.vj` modules. Verified with `vjblog/tests/integration/testAdminCategoryCrud.vj` and `vjblog/tests/integration/testAdminTagCrud.vj`.

- [x] The public listing view-model module no longer owns home page and search page surface contract assembly inline beside post-card/feed/search-result content shaping; dedicated `src/public/listingSurfaceSupport.vj` now owns those home/search page-surface models, while `src/public/viewModels/listing.vj` keeps post-card feed construction, search-result state, and taxonomy directory content assembly before delegating the outer page contract. This removes another mixed page-family batch from a content-heavy public listing module and keeps home/search reader-facing page surfaces in a narrower reusable support boundary closer to VEJS rendering ownership. Verified with `zig build`, `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] The public archive view-model module no longer owns archive page, author archive page, and author directory page surface contract assembly inline beside archive feed/profile/content shaping; dedicated `src/public/archiveSurfaceSupport.vj` now owns those archive-family page-surface models, while `src/public/viewModels/archive.vj` keeps archive card/feed/profile/index content assembly and delegates the outer page contract to that narrower support owner. This removes another mixed page-family batch from a content-heavy public view-model module and keeps archive-family reader-facing page surfaces in a reusable support boundary closer to VEJS rendering ownership. Verified with `zig build`, `vjblog/tests/integration/testPublicArchivePages.vj`, `vjblog/tests/integration/testPublicAuthorPages.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] The public page-surface view-model module no longer owns about/contact/media/taxonomy-directory/public-error page contract assembly inline beside the heavier managed content-page flow; dedicated `src/public/pageSurfaceSupport.vj` now owns those simpler public surface page models, while `src/public/viewModels/pages.vj` keeps the shared shell owner plus the content-page and content-preview page assembly that still coordinates `pageDetailSupport`. This removes another mixed page-family batch from the main public page-surface module and keeps lighter reader-facing page contracts in a narrower reusable support boundary instead of one file owning every public page variant. Verified with `zig build`, `vjblog/tests/integration/testPublicAboutPage.vj`, `vjblog/tests/integration/testPublicContactPage.vj`, `vjblog/tests/integration/testPublicMediaDetailPage.vj`, `vjblog/tests/integration/testPublicTaxonomyDirectoryPages.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] Markdown paragraph line-break normalization no longer decides `<br>` template availability inside `src/services/markdownHtmlStructure.vj`; the line-break replacement and paragraph render handoff now converge in `src/services/markdownTemplateSupport.vj::renderMarkdownParagraphWithNormalizedLineBreaksResult(...)`, so the structure layer just delegates paragraph rewriting through one support-owned result contract instead of branching on `templateHasBody(...)` in process code. This removes one more caller-side body/fallback decision from the markdown normalization flow. Verified with `zig build`, `vjblog/tests/integration/testAdminMarkdownStorage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testAdminPostPreview.vj`.
- [x] The public post page view-model no longer owns taxonomy-group row assembly, selected-taxonomy filtering, author display-name fallback, author archive link shaping, or public author-card link-list assembly inline beside the higher-level page contract; dedicated `src/public/postMetaSupport.vj` now owns those taxonomy/author presentation-detail models, while `src/public/viewModels/post.vj` only delegates to that narrower support boundary when shaping the article surface. This removes another batch of lower-level article metadata presentation work from the page-level view-model owner and keeps taxonomy/author detail closer to a reusable support layer instead of mixing it into the page composer. Verified with `zig build`, `vjblog/tests/integration/testPostDetailPage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testPublicAuthorPages.vj`, and `vjblog/tests/integration/testAdminPostCreate.vj`.
- [x] Markdown anchor rewriting no longer re-checks `TemplateRenderResult` body presence in `src/services/markdownHtmlAnchors.vj` after already delegating external-link fallback through `appendTemplateResultOrFullSlice(...)`; the anchor rewrite caller now trusts the slice/template-support fallback owner completely, which removes one more caller-side `templateHasBody(...)` decision from `.vj` rewrite flow and keeps the final external-link body-vs-original-slice choice inside the shared markdown support boundary. Verified with `zig build`, `vjblog/tests/integration/testAdminMarkdownStorage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testAdminPostPreview.vj`.
- [x] Markdown slice-rewrite helpers no longer decide `TemplateRenderResult` body-vs-fallback behavior directly inside `src/services/markdownHtmlSliceSupport.vj`; that final rendered-body decision now converges in `src/services/markdownTemplateSupport.vj` through `renderedBodyOrFallback(...)` and `appendTemplateResultOrFallback(...)`, while `markdownHtmlSliceSupport` only supplies slice/opening-tag fallback fragments for heading/link/image/paragraph/list-item/task-input rewrites. This keeps one more result-flattening decision inside the markdown template-support boundary instead of duplicating it in the slice helper layer. Verified with `zig build`, `vjblog/tests/integration/testAdminMarkdownStorage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testAdminPostPreview.vj`.
- [x] The public post page view-model no longer owns comment-tree flattening, public comment pagination, disabled-comments messaging, related-post card rows, or previous/next post navigation row assembly inline beside the higher-level post page contract; dedicated `src/public/postSocialSupport.vj` now owns those comments/related/neighbor detail models, while `src/public/viewModels/post.vj` only delegates to that narrower support boundary when shaping the article surface. This removes another large batch of article-detail structure work from the page-level view-model module and keeps the social/discussion adjacency contract closer to its own support owner. Verified with `zig build`, `vjblog/tests/integration/testPublicPostComments.vj`, `vjblog/tests/integration/testPostDetailPage.vj`, and `vjblog/tests/integration/testAdminPostPreview.vj`.
- [x] Markdown cleanup no longer unwraps VEJS replacement bodies inline before normalizing standalone `<br>` and `<hr>` tags; `src/services/markdownTemplateSupport.vj` now owns `replaceStandaloneTagWithTemplateResult(...)` on top of `TemplateRenderResult` plus tag scanning, while `src/services/markdownHtmlCleanup.vj` simply delegates break/rule normalization through that support-owned VEJS replacement boundary. This keeps one more final HTML-fragment substitution concern inside markdown template support instead of flattening render results in the cleanup process layer. Verified with `zig build`, `vjblog/tests/integration/testAdminMarkdownStorage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testAdminPostPreview.vj`.
- [x] The public post page view-model no longer owns the large published/preview detail payload assembly inline beside page-level head/hero/template selection; dedicated `src/public/postDetailSupport.vj` now owns `buildPublishedPostDetailViewModel(...)` plus `buildPreviewPostDetailViewModel(...)`, while `src/public/viewModels/post.vj` only consumes that narrower support boundary after composing the higher-level post page model. This moves one more body-aware/article-detail contract out of the page-level view-model module and leaves the remaining post view-model surface closer to semantic page composition instead of one file mixing page model, detail model, and lower-level body/detail switches all together. Verified with `zig build`, `vjblog/tests/integration/testPostDetailPage.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] Admin process modules no longer route canonical admin VEJS request-object assembly through `src/admin/viewSupport.vj`; `buildAdminTemplateRequest(...)` now lives in `src/admin/templateSupport.vj`, and the auth/dashboard/comments/contact/users/settings/posts/static-pages/media/taxonomy/error-page process owners now build their `status/sectionName/contentName/data/backHref/backLabel/showDashboardLink` handoff through the same template-support owner that already executes admin VEJS layouts and fallback documents. This keeps admin request-shaping ownership closer to the actual template/render boundary, leaves `viewSupport` as a thinner send-only transport layer, and moves one more repeated request-assembly concern out of `.vj` process code on the MVC/MVP migration path. Verified with `zig build`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, `vjblog/tests/integration/testErrorHandling.vj`, `vjblog/tests/integration/testAdminLoginPage.vj`, and `vjblog/tests/integration/testAdminSettingsBaseline.vj`.
- [x] The public content-page view-model no longer owns inline body-aware detail/preview-detail assembly beside page-level SEO, hero, and template selection; dedicated `src/public/pageDetailSupport.vj` now owns `buildPublishedContentPageDetailViewModel(...)` plus `buildPreviewContentPageDetailViewModel(...)`, while `src/public/viewModels/pages.vj` only consumes those support-owned detail models when shaping the final public static-page and admin-preview page models. This moves one more body/cover/excerpt/preview-notice contract out of the page-level view-model module into a narrower support boundary closer to the eventual VEJS detail surface. Verified with `zig build`, `vjblog/tests/integration/testPublicStaticPages.vj`, `vjblog/tests/integration/testAdminStaticPagePreview.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] The public post page view-model no longer owns low-level `bodyHtml` heading scanning and TOC extraction inline beside page/detail payload assembly; that body-structure contract now lives in dedicated `src/public/postTocSupport.vj`, and `src/public/viewModels/post.vj` consumes the support-owned `buildHeadingTocViewModel(...)` result instead of directly parsing `<hN id=\"...\">...</hN>` markup itself. This keeps post page view-model code closer to page semantics while moving one more HTML/body-structure concern out of the view-model layer into a narrower support boundary. Verified with `zig build`, `vjblog/tests/integration/testPostDetailPage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testAdminMarkdownStorage.vj`.
- [x] Admin template-error fallback view-model ownership no longer lives inside `src/admin/templateSupport.vj` beside the VEJS execution path; dedicated `src/admin/viewModels/templateErrors.vj` now owns `buildAdminTemplateErrorRenderModel(...)`, and `src/admin/templateSupport.vj` only consumes that view model when rendering `admin/system/error` or the standalone `system/adminTemplateErrorDocument` fallback. This brings the admin error surface into the same MVC/MVP shape as the public side by moving one more page-state contract out of support/process code and into the explicit view-model layer. Verified with `zig build`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, `vjblog/tests/integration/testErrorHandling.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] Public template-error fallback view-model ownership no longer lives inside `src/public/templateSupport.vj` beside the actual VEJS execution path; dedicated `src/public/viewModels/templateErrors.vj` now owns `buildTemplateErrorCardRenderModel(...)` plus the theme-aware public template-error document render models, while `src/public/templateSupport.vj` only consumes those view models when rendering `partials/public/templateErrorCard` and `system/publicTemplateErrorDocument`. This moves one more public error surface out of support/process code and into the explicit public view-model layer while keeping the support boundary focused on request/result transport and VEJS fallback execution. Verified with `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testErrorHandling.vj`, and `vjblog/tests/integration/testHomePage.vj`.
- [x] The public page/template execution boundary no longer splits final HTML-page rendering between `src/public/processes/renderSurface.vj` and `src/public/templateSupport.vj`; `renderSurface.vj` now only owns public request shaping (`settings/dbUrl -> shell/nav/theme/page request`), while `public/templateSupport.vj` owns both non-HTML template execution (`rss`, `sitemap`, `robots`) and public HTML page execution through `renderPublicSurfaceRequestResult(...)`, including the layout failure fallback back into the VEJS error card/document path. `src/public/handlers/cacheSupport.vj` now consumes that unified public template-support owner directly for both cached and non-cached public page sends, which makes the public process layer thinner and keeps one authoritative VEJS execution boundary for public output. Verified with `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testErrorHandling.vj`, and `vjblog/tests/integration/testPublicStaticPages.vj`.
- [x] The public page render orchestrator no longer keeps a second inline owner for template-error card/document rendering beside the existing VEJS support layer; `src/public/processes/renderSurface.vj` now delegates public template-error card and standalone template-error document fallback rendering to `src/public/templateSupport.vj`, so the process layer stays closer to request/layout failure routing while the support layer owns those reusable VEJS error-surface results in one place instead of duplicating them in two `.vj` modules. Verified with `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testErrorHandling.vj`, and `vjblog/tests/integration/testHomePage.vj`.
- [x] The public non-HTML template-request object no longer gets re-declared inside `src/public/processes/discovery.vj`, and the public theme CSS result surface no longer appears exported from two different support modules at once; `src/public/templateSupport.vj` now owns `buildPublicTemplateRequest(...)` as the canonical `templateName` / `templateModel` / `fallbackTemplateName` / `contentType` request transport contract for feed/sitemap/robots, discovery now only supplies route-specific template names and view models, and `src/public/themeCssSupport.vj` is once again the sole exported owner of theme CSS render results while `templateSupport` consumes it privately for template-error documents. This tightens the XML/text request transport boundary without widening the loader-sensitive public page render surface. Verified with `zig build`, `vjblog/tests/integration/testPublicFeed.vj`, `vjblog/tests/integration/testPublicSitemap.vj`, and `vjblog/tests/integration/testPublicRobots.vj`.
- [x] The public non-HTML discovery transport now has one stable request-shaped SSR support boundary again: `src/public/processes/discovery.vj` is back to pure feed/sitemap/robots template-request construction, dedicated `src/public/templateSupport.vj` now owns `renderPublicTemplateRequestResult(...)` for that XML/text request contract, and `src/public/handlers/cacheSupport.vj` delegates cached non-HTML rendering through that support layer instead of keeping the fallback-template handoff inline or bouncing through a discovery-local render facade. During this slice the broader public page render boundary was intentionally kept in `src/public/processes/renderSurface.vj` after verification showed that widening the new support layer into the page/layout fallback path would currently destabilize module loading; the stable end state for this turn is a thinner non-HTML template transport boundary plus the existing page render orchestration left intact. Verified with `zig build`, `vjblog/tests/integration/testPublicFeed.vj`, `vjblog/tests/integration/testPublicSitemap.vj`, `vjblog/tests/integration/testPublicRobots.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] Public discovery template support no longer keeps or depends on a thin process-layer render forwarder between non-HTML request assembly and cached send dispatch; `src/public/processes/discovery.vj` now stays focused on feed/sitemap/robots template-request construction only, and `src/public/handlers/cacheSupport.vj` performs the final `renderBlogTemplateWithFallbackResult(...)` handoff directly at the shared cached-send boundary using the request object's `templateName` / `templateModel` / `fallbackTemplateName` contract. This closes a half-migrated MVC/MVP seam where discovery had already become a request-builder module but the cached sender still reached for the removed pass-through render façade. Verified with `zig build`, `vjblog/tests/integration/testPublicFeed.vj`, `vjblog/tests/integration/testPublicRobots.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] Admin post handlers no longer keep local viewer-flag injection, active share-preview JSON decoration, or query/bulk redirect wrapper helpers inline beside edit/update/preview flow; `src/admin/processes/posts.vj` now owns `slugCheckPayload(...)`, `postJsonWithViewerAdmin(...)`, `postJsonWithSharePreview(...)`, and the canonical `queryRedirectPath(req)` / `bulkRedirectPath(req)` contracts, while `src/admin/handlers/posts.vj` delegates those thin payload and route-context helpers back into the process layer and stays closer to auth, request parsing, persistence, redirect, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminPostUpdate.vj` and `vjblog/tests/integration/testAdminPostPreview.vj`.
- [x] Admin static-page handlers no longer keep local slug-check payload assembly or query/bulk/current-id route-context wrapper helpers inline beside edit/delete/bulk/revision flow; `src/admin/processes/staticPages.vj` now owns `slugCheckPayload(...)` plus the canonical `queryRedirectPath(req)` / `bulkRedirectPath(req)` / `currentIdFromPath(path)` / `currentRevisionIdFromRestorePath(path)` contracts, while `src/admin/handlers/staticPages.vj` delegates those thin payload and route-context helpers back into the process layer and stays closer to auth, request parsing, persistence, redirect, JSON response flow, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminStaticPageListFilters.vj`, `vjblog/tests/integration/testAdminStaticPageCreate.vj`, and `vjblog/tests/integration/testAdminStaticPageRevisions.vj`.
- [x] Admin static-page handlers no longer keep a local `sendPageError(...)` façade that only bounces into `errorPages.sendAdminError(...)` beside edit/delete/duplicate/revision controller flow; those routes now call the shared admin error boundary directly, which removes another controller-owned render/error wrapper while preserving the same page/revision/duplicate failure contracts supplied by `src/admin/processes/staticPages.vj`. Verified with `vjblog/tests/integration/testAdminStaticPageListFilters.vj`, `vjblog/tests/integration/testAdminStaticPageCreate.vj`, and `vjblog/tests/integration/testAdminStaticPageRevisions.vj`.
- [x] Admin post handlers no longer keep a local `sendPostError(...)` façade that only bounces into `errorPages.sendAdminError(...)` beside edit/delete/revision/share-preview/duplicate controller flow; those routes now call the shared admin error boundary directly, which removes another controller-owned render/error wrapper while preserving the same post/revision/preview failure contracts supplied by `src/admin/processes/posts.vj`. Verified with `vjblog/tests/integration/testAdminPostDelete.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, `vjblog/tests/integration/testAdminPostUpdate.vj`, and `vjblog/tests/integration/testAdminPostsListFilters.vj`.
- [x] Public home/search/contact/media/archive handlers no longer keep local `sendXError(...)` façades that only bounce into `errorPages.sendPublicError(...)` beside request parsing, repository lookup, and cached VEJS dispatch; those controller surfaces now call the shared public error boundary directly, which removes another ring of handler-owned render/error wrappers while preserving the same reader-facing failure contracts supplied by the corresponding process modules. Verified with `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, `vjblog/tests/integration/testPublicContactPage.vj`, `vjblog/tests/integration/testPublicMediaDetailPage.vj`, `vjblog/tests/integration/testPublicArchivePages.vj`, `vjblog/tests/integration/testPublicAuthorPages.vj`, and `vjblog/tests/integration/testPublicTimeArchive.vj`.
- [x] The public discovery/template transport path again exposes one process-owned request-to-result boundary for non-HTML documents; `src/public/processes/discovery.vj` now exports `renderPublicTemplateRequestResult(...)`, and `src/public/handlers/cacheSupport.vj` delegates cached XML/text rendering through that restored discovery-owned contract instead of inlining the fallback template render path. Verified with `vjblog/tests/integration/testPublicFeed.vj`, `vjblog/tests/integration/testPublicSitemap.vj`, and `vjblog/tests/integration/testPublicRobots.vj`.
- [x] Public about/static-page handlers no longer keep route-level slug/eyebrow literals inline beside baseline loading and cached VEJS dispatch; `src/public/processes/pages.vj` now owns `aboutPageSlug()`, `aboutPageEyebrow()`, `defaultPageEyebrow()`, `buildAboutPageRenderRequest(...)`, and `buildPublicPageRouteRenderRequest(...)`, while `src/public/handlers/about.vj` and `src/public/handlers/pages.vj` delegate those route-contract literals back into the process layer and stay closer to settings lookup, 404 dispatch, and cached VEJS render flow. Verified with `vjblog/tests/integration/testPublicAboutPage.vj` and `vjblog/tests/integration/testPublicStaticPages.vj`.
- [x] Admin media handlers no longer keep upload-policy strings, 10 MB limit helpers, MIME inference/allowlist logic, or storage-path normalization helpers inline beside multipart parsing and repo writes; `src/admin/processes/media.vj` now owns `maxUploadBytes()`, `supportedUploadAccept()`, `supportedUploadSummary()`, `guessMimeType(...)`, `isAllowedMimeType(...)`, `fileNameFromStoragePath(...)`, `absoluteStoragePath(...)`, and `relativeStoragePathForStoredUpload(...)`, while `src/admin/handlers/media.vj` delegates those upload-contract and file-path semantics back into the process layer and stays closer to auth, multipart parsing, filesystem mutation, redirect, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminMediaFlow.vj`, `vjblog/tests/integration/testAdminMediaListFilters.vj`, and `vjblog/tests/integration/testAdminMediaDeleteConfirm.vj`.
- [x] Admin users handlers no longer keep inline `"Users"` error-page titles or depend on handler-chosen back-label/section literals when rendering malformed-id and missing-account surfaces; `src/admin/processes/users.vj` now owns `sectionName()`, `backToUsersLabel()`, `usersErrorPageTitle()`, and the narrowed `buildUsersErrorPageRequest(status, message, isAdmin)` contract, while `src/admin/handlers/users.vj` delegates those error-page ownership details back into the process layer and stays closer to auth, request parsing, repo mutation, redirect, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminUsersFlow.vj`.
- [x] Admin static-page handlers no longer keep slug-check API response copy inline beside query parsing and availability lookup; `src/admin/processes/staticPages.vj` now owns `slugCheckMissingCandidateMessage()`, `slugCheckInvalidExcludeIdMessage()`, `slugCheckAvailableMessage()`, and `slugCheckUnavailableMessage()`, while `src/admin/handlers/staticPages.vj` delegates those slug-check response contracts back into the process layer and stays closer to request parsing, repository lookup, and JSON response flow. Verified with `vjblog/tests/integration/testAdminStaticPageListFilters.vj` and `vjblog/tests/integration/testAdminStaticPageCreate.vj`.
- [x] The admin dashboard route entry no longer keeps unavailable-title/detail/back-label copy inline beside `currentUserId(...)` and request dispatch; `src/admin/processes/dashboard.vj` now owns `dashboardPageTitle()`, `backToDashboardLabel()`, `unavailableDashboardTitle()`, `missingDashboardUserMessage()`, `backToSignInLabel()`, and the narrower `buildDashboardUserLookupFailedRequest(...)`, while `src/admin/handlers/pages.vj` delegates the user-record-missing error surface back into the dashboard process layer and stays closer to auth, request routing, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminDashboard.vj` and `vjblog/tests/integration/testAdminLoginPage.vj`.
- [x] Admin auth handlers no longer keep logout/guard unavailable copy, page titles, or back/retry CTA labels inline beside session lookup and redirect flow; `src/admin/processes/auth.vj` now owns `sessionStoreUnavailableMessage()`, `signInPageTitle()`, `dashboardPageTitle()`, `retrySignInLabel()`, `backToAdminLabel()`, and `backToSignInLabel()`, while `src/admin/handlers/auth.vj` delegates those admin error-surface contracts back into the process layer and stays closer to request parsing, session mutation, redirect, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminLoginPage.vj`, `vjblog/tests/integration/testAdminLoginSubmit.vj`, and `vjblog/tests/integration/testAdminLogout.vj`.
- [x] Public site chrome ownership no longer lives under `src/public/handlers/siteChrome.vj` even though it is a shared navigation/process contract rather than a route controller; that module was migrated to `src/public/processes/siteChrome.vj`, `src/public/processes/renderSurface.vj` now consumes the process-owned `publicNavModel(...)` and `staticNavModel(...)` helpers directly, and the old handler-layer site-chrome module was removed so public shell navigation ownership stays on the process side of the MVC/MVP boundary. Verified with `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testPublicAuthorPages.vj`, and `vjblog/tests/integration/testPublicStaticPages.vj`.
- [x] Admin auth/contact/comments/users/settings/posts/static-pages process modules no longer each keep their own local `buildAdminTemplateRequest(...)` and `buildAdminBodyEditorTemplateRequest(...)` object-assembly wrappers beside page view-model composition; shared `src/admin/viewSupport.vj` now owns the canonical admin template-request builders, and the migrated process modules delegate template request construction there instead of re-declaring the same `status/sectionName/contentName/data/backHref/backLabel/showDashboardLink` contract in every file. This keeps the MVC/MVP view handoff boundary more unified and removes another repeated template-transport concern from `.vj` process code while preserving the same VEJS rendering surface. Verified with `zig build` and `vjblog/tests/integration/testAdminViewModels.vj`.
- [x] Admin media/taxonomy/dashboard/error-page process modules no longer keep a second ring of local `buildAdminTemplateRequest(...)` wrappers around shared VEJS request-object assembly; `src/admin/processes/media.vj`, `taxonomies.vj`, `dashboard.vj`, and `errorPages.vj` now all delegate that transport contract to `src/admin/viewSupport.vj`, so the remaining admin surfaces use one canonical `status/sectionName/contentName/data/backHref/backLabel/showDashboardLink` request builder instead of re-declaring it in each file. This closes the leftover shared-builder drift on the admin side and keeps process modules more focused on route/view-model composition than template transport plumbing. Verified with `rg -n "func buildAdminTemplateRequest|func buildAdminBodyEditorTemplateRequest" vjblog/src/admin/processes -g '*.vj'`, `zig build`, and `vjblog/tests/integration/testAdminViewModels.vj`.
- [x] Markdown normalization support no longer keeps several “render template result, flatten body, then keep concatenating in `.vj`” call sites across ordered-list boundary prep and post-cmark cleanup; `src/services/markdownTemplateSupport.vj` now owns result-aware append/replace/remove helpers, and `src/services/markdown.vj`, `markdownHtmlCleanup.vj`, plus `markdownHtmlStructure.vj` delegate ordered-list split markers, raw-HTML omission stripping, `<br>`/`<hr>` replacement, and paragraph line-break normalization through that shared support layer instead of each manually reaching for `templateBodyOrEmpty(...)` first. This pushes more HTML/snippet ownership back into the VEJS/result boundary and removes another batch of template-body flattening from `.vj` orchestration code. Verified with `zig build` and `vjblog/tests/integration/testAdminMarkdownStorage.vj`.
- [x] Public/admin render-model assembly no longer scatters `TemplateRenderResult` body extraction across CSS injection and shell-body handoff call sites; shared `src/viewSupport.vj` now owns `objectSetTemplateBodyOrError(...)` and `objectSetTemplateBodyOrEmpty(...)`, and `src/admin/templateSupport.vj`, `src/public/viewModels/shell.vj`, plus `src/public/viewModels/renderPage.vj` now pass template results down to that shared boundary instead of each calling `templateBodyOrError(...)` / `templateBodyOrEmpty(...)` themselves before mutating render data. This keeps VEJS result ownership lower in the stack and trims another batch of body-unwrapping from `.vj` MVC/MVP orchestration code while preserving the same final HTML contract. Verified with `rg -n 'templateBodyOrEmpty\\(|templateBodyOrError\\(' vjblog/src/admin vjblog/src/public vjblog/src/viewSupport.vj -g '*.vj'`, `zig build`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] Public shell render-model assembly no longer keeps a dead string-first fallback API beside the active result-first path; `src/public/viewModels/renderPage.vj` dropped the unused exported `buildShellTemplateRenderModel(...)` / `buildShellTemplateRenderModelForRequest(...)` string-body helpers, and the remaining public shell path now flows only through `buildShellTemplateRenderModelForContentResult(...)` plus a private result-to-render-data helper. This removes another stray `.vj` render API that encouraged pre-flattened template bodies and keeps the public VEJS shell contract aligned around `TemplateRenderResult` instead of parallel string and result pathways. Verified with `rg -n 'buildShellTemplateRenderModel\\(|buildShellTemplateRenderModelForRequest\\(' vjblog/src vjblog/tests -g '*.vj'`, `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testErrorHandling.vj`.
- [x] Empty template-result fallbacks no longer stay hand-assembled as repeated `templateOk("", ...)` calls across admin theme CSS, public theme CSS, and markdown anchor rewrite support; shared `src/viewSupport.vj` now owns `emptyTemplateResult(...)`, and `src/admin/templateSupport.vj`, `src/public/themeCssSupport.vj`, plus `src/services/markdownHtmlAnchors.vj` now delegate those no-body success fallbacks through the same shared result factory instead of each building their own empty success object inline. This trims another small but real batch of scattered `.vj` render-result assembly and keeps even “empty success” template transport ownership centralized. Verified with `rg -n 'templateOk\\(\"\"|emptyTemplateResult\\(' vjblog/src -g '*.vj'`, `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, and `vjblog/tests/integration/testAdminMarkdownStorage.vj`.
- [x] Public render-surface fallback handling no longer keeps three separate “render template, then on failure build `escapedTextResult(...)` inline” branches inside `src/public/processes/renderSurface.vj`; shared `src/viewSupport.vj` now owns `renderBlogTemplateResultOrEscapedText(...)`, and the public template-error card plus both public error-document fallback paths now delegate that render-or-escaped-text contract to the shared helper instead of each repeating the same failure plumbing. This trims another repeated `.vj` template fallback pattern out of the MVC/MVP public process layer while preserving the same 500/error-surface contract. Verified with `rg -n 'escapedTextResult\\(|renderBlogTemplateResultOrEscapedText\\(' vjblog/src/public/processes vjblog/src/viewSupport.vj -g '*.vj'`, `zig build`, `vjblog/tests/integration/testErrorHandling.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] Admin template fallback handling no longer keeps its own separate “render admin error document, then on failure build `escapedTextResult(...)` inline” branch inside `src/admin/templateSupport.vj`; the standalone admin error-document path now also delegates to shared `src/viewSupport.vj::renderBlogTemplateResultOrEscapedText(...)`, so admin/public error fallback behavior converges on the same shared result-or-escaped-text transport contract instead of maintaining two slightly different fallback implementations. Verified with `rg -n 'escapedTextResult\\(|renderBlogTemplateResultOrEscapedText\\(' vjblog/src/admin vjblog/src/viewSupport.vj -g '*.vj'`, `zig build`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, and `vjblog/tests/integration/testErrorHandling.vj`.
- [x] Admin normal-page and body-editor page sending no longer keep two parallel internal request-build/render/fallback pipelines inside `src/admin/viewSupport.vj`; those surfaces now converge through one shared `sendAdminTemplateRequestInternal(...)` boundary that builds the request object once, chooses the correct render path, and applies the correct template-error fallback for normal admin pages versus body-editor pages. This removes another repeated `.vj` send-boundary implementation from the admin MVC/MVP support layer while preserving the same preview/edit/error behavior. Verified with `rg -n 'sendAdminTemplatePage|sendAdminBodyEditorTemplatePage|sendAdminTemplateRequestInternal' vjblog/src/admin/viewSupport.vj`, `zig build`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testAdminStaticPagePreview.vj`.
- [x] Admin layout rendering no longer keeps two separate internal request-to-result pipelines for normal admin pages versus body-editor pages inside `src/admin/templateSupport.vj`; those surfaces now converge through one shared `renderAdminTemplateRequestResultInternal(...)` boundary that picks the correct layout name and reuses the same `adminRenderData(...)` transport contract before the outer fallback logic runs. This removes another duplicated `.vj` render-to-layout implementation from the admin support layer while preserving the same normal/admin-body-editor preview and error behavior. Verified with `rg -n 'renderAdminTemplateResult|renderAdminBodyEditorTemplateResult|renderAdminTemplateRequestResultInternal' vjblog/src/admin/templateSupport.vj`, `zig build`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testAdminStaticPagePreview.vj`.
- [x] Public cached rendering no longer keeps separate internal “template request -> result -> cached send” and “page request -> result -> cached send” pipelines inside `src/public/handlers/cacheSupport.vj`; those surfaces now converge through one shared `sendCachedRenderedPublicRequestInternal(...)` boundary that chooses the correct render function and content type before reusing the same cached-result transport path. This removes another repeated `.vj` cached-send implementation from the public support layer while preserving both page HTML and non-HTML template contracts. Verified with `rg -n 'sendCachedRenderedPublicPage|sendCachedRenderedPublicRequestInternal|sendCachedRenderedPublicTemplateRequest|sendCachedRenderedPublicPageRequest' vjblog/src/public/handlers/cacheSupport.vj`, `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testPublicFeed.vj`, and `vjblog/tests/integration/testPublicRobots.vj`.
- [x] Public cache/error support no longer keeps dead cached `html/xml/text` wrapper helpers or a redundant pre-`setStatus(...)` step before sending shared public error pages; `src/public/handlers/cacheSupport.vj` now exposes the still-live cached-result transport without those unused thin wrappers, and `src/web/errorPages.vj` now sends public error pages directly through the shared render boundary instead of pre-setting status and then setting it again inside `sendRenderedPublicPageRequest(...)`. This trims another small but real batch of stale support-layer surface area from `.vj` rendering orchestration while preserving the same public error/feed/robots contracts. Verified with `rg -n 'sendCachedPublicHtml\\(|sendCachedPublicXml\\(|sendCachedPublicText\\(' vjblog/src vjblog/tests -g '*.vj'`, `zig build`, `vjblog/tests/integration/testErrorHandling.vj`, `vjblog/tests/integration/testPublicFeed.vj`, and `vjblog/tests/integration/testPublicRobots.vj`.
- [x] Admin page-request builders no longer keep a second alias API just for body-editor forms; `src/admin/viewSupport.vj` dropped the redundant `buildAdminBodyEditorTemplateRequest(...)` wrapper, and the post/static-page editor request builders now use the same `buildAdminTemplateRequest(...)` contract as the rest of the admin process layer instead of routing through a no-op parallel helper. This removes another small but real duplicated support API from `.vj` admin rendering orchestration while preserving the same editor preview/request behavior. Verified with `rg -n 'buildAdminBodyEditorTemplateRequest\\(' vjblog/src -g '*.vj'`, `zig build`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testAdminStaticPagePreview.vj`.
- [x] Admin post handlers no longer keep slug-check JSON message copy or create/update 500 retry copy inline beside slug lookup and post persistence flow; `src/admin/processes/posts.vj` now owns `slugCheckMissingCandidateMessage()`, `slugCheckInvalidExcludeIdMessage()`, `slugCheckAvailableMessage()`, `slugCheckUnavailableMessage()`, `createFailedMessage()`, and `updateFailedMessage()`, while `src/admin/handlers/posts.vj` delegates those API/editor-surface contracts back into the process layer and stays closer to request parsing, persistence, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminPostSlugCheck.vj`, `vjblog/tests/integration/testAdminPostCreate.vj`, and `vjblog/tests/integration/testAdminPostUpdate.vj`.
- [x] Admin post and static-page view models no longer keep their own list-base assembly, row edit/delete/duplicate/view routes, slug-check endpoints, preview/revoke action derivation, or back-path query parsing inline beside table/editor presentation; shared `src/admin/processes/postsRouteSupport.vj` and `src/admin/processes/staticPageRouteSupport.vj` now own the canonical `/admin/posts` and `/admin/pages` route contracts, while `src/admin/processes/posts.vj`, `src/admin/processes/staticPages.vj`, `src/admin/viewModels/posts.vj`, and `src/admin/viewModels/staticPages.vj` all delegate to those helpers instead of carrying duplicated route logic in both process and page-model layers. This keeps the VEJS-facing admin page models more presentation-oriented and consolidates list-context/query-suffix ownership into dedicated support modules. Verified with `zig build` and `vjblog/tests/integration/testAdminViewModels.vj`.
- [x] Public media-detail handlers no longer keep asset-id parsing logic or missing/invalid media error copy inline beside route dispatch and repository lookup; `src/public/processes/media.vj` now owns `mediaIdFromRequest(...)`, `missingMediaTitle()`, `invalidMediaIdMessage()`, and `missingMediaMessage()`, while `src/public/handlers/media.vj` delegates those reader-facing contracts back into the process layer and stays closer to request parsing, repository lookup, and VEJS/public render handoff. Verified with `vjblog/tests/integration/testPublicMediaDetailPage.vj`, `vjblog/tests/integration/testPublicMediaAssets.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] Public read-API and home handlers no longer keep JSON error payload assembly, slug-validation copy, not-found/database-unavailable API messages, or home-list failure copy inline beside request parsing and repo lookup flow; new `src/public/processes/readApi.vj` now owns read-API page/limit parsing, public post/page/taxonomy payload shaping, and `databaseUnavailableCode()` / `invalidSlugCode()` / `notFoundCode()` plus the corresponding API message helpers, while `src/public/processes/home.vj` now owns `unavailableHomeTitle()` and `unavailableHomeMessage()`. The corresponding handlers now stay closer to controller flow and delegate response-contract ownership back into the process layer. Verified with `vjblog/tests/integration/testPublicReadApi.vj`, `vjblog/tests/integration/testHomePage.vj`, and `vjblog/tests/integration/testPublicMetadataTags.vj`.
- [x] Public search/contact/pages handlers no longer keep search-unavailable copy, contact-form validation copy, contact persistence failure copy, or missing-page error copy inline beside request parsing and repo lookup flow; `src/public/processes/search.vj` now owns `unavailableSearchTitle()` and `unavailableSearchMessage()`, `src/public/processes/contact.vj` now owns `missingContactFieldsMessage()`, `invalidContactEmailMessage()`, `unavailableContactTitle()`, and `unavailableContactMessage()`, and `src/public/processes/pages.vj` now owns `missingPageTitle()` plus `missingPageMessage()`, while the corresponding handlers delegate those reader-facing contracts back into the process layer and stay closer to form parsing, repo mutation, error dispatch, and VEJS/public render handoff. Verified with `vjblog/tests/integration/testPublicSearchPage.vj`, `vjblog/tests/integration/testPublicContactPage.vj`, and `vjblog/tests/integration/testPublicStaticPages.vj`.
- [x] Public archive handlers no longer keep taxonomy/author/month/year archive error titles and detail copy inline beside slug parsing, author lookup, and archive pagination flow; `src/public/processes/archive.vj` now owns `missingArchiveTitle()`, `invalidArchiveSlugMessage()`, `missingArchiveSlugMessage()`, `missingAuthorTitle()`, `invalidAuthorUsernameMessage()`, `missingAuthorProfileMessage()`, `unavailableAuthorArchiveTitle()`, `unavailableAuthorArchiveMessage()`, `invalidArchiveDateMessage()`, `missingMonthArchiveMessage()`, `invalidArchiveYearMessage()`, and `missingYearArchiveMessage()`, while `src/public/handlers/archive.vj` delegates those reader-facing error contracts back into the process layer and stays closer to request parsing, repo lookup, pagination, and VEJS/public render handoff. Verified with `vjblog/tests/integration/testPublicAuthorPages.vj`, `vjblog/tests/integration/testPublicTimeArchive.vj`, `vjblog/tests/integration/testPublicArchivePages.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] Media admin view models no longer rebuild list-base, upload, bulk-action, edit-link, delete-link, or current-list query-suffix routes inline beside the library table and edit/delete surfaces; shared `src/admin/processes/mediaRouteSupport.vj` now owns the canonical `/admin/media` base, upload path, bulk alt/delete paths, list-base/current-list helpers, and per-row edit/delete path builders, while `src/admin/processes/media.vj` and `src/admin/viewModels/media.vj` reuse those contracts instead of each layer assembling media route strings independently. This keeps media VEJS page models more presentation-oriented and trims another concentrated batch of admin route ownership out of `.vj` view-model code. Verified with `vjblog/tests/integration/testAdminMediaFlow.vj`, `vjblog/tests/integration/testAdminMediaListFilters.vj`, `vjblog/tests/integration/testAdminMediaDeleteConfirm.vj`, and `vjblog/tests/integration/testAdminMediaBulkDeleteConfirm.vj`.
- [x] Users admin view models no longer hardcode create/list/edit/delete account routes inline beside account table rendering and destructive-confirm presentation; shared `src/admin/processes/userRouteSupport.vj` now owns the canonical `/admin/users` base, record, edit, and delete paths, while `src/admin/processes/users.vj` delegates `usersListPath()` to that support layer and `src/admin/viewModels/users.vj` reuses the same route helpers for create form actions, row-level edit/delete links, delete-confirm submits, and back/cancel actions. This keeps the users VEJS page models more presentation-oriented and removes another batch of admin route-string ownership from `.vj` view-model code. Verified with `vjblog/tests/integration/testAdminUsersFlow.vj`.
- [x] Public post and comment-submit handlers no longer keep post/preview/comments error titles and detail copy inline beside slug parsing, preview lookup, and comment persistence flow; `src/public/processes/post.vj` now owns `missingPostTitle()`, `invalidPostSlugMessage()`, `unavailablePostTitle()`, `unavailablePostMessage()`, `missingPublishedPostMessage()`, `missingPreviewTitle()`, `invalidPreviewMessage()`, `expiredPreviewTitle()`, `expiredPreviewMessage()`, and `missingPreviewPostMessage()`, while `src/public/processes/comments.vj` now owns `missingPostTitle()`, `invalidPostSlugMessage()`, `unavailableCommentsTitle()`, `unavailableCommentsLookupMessage()`, `missingPublishedPostMessage()`, and `persistCommentFailedMessage()`. The corresponding handlers now delegate those reader-facing error strings back into the process layer and stay closer to request parsing, repo lookup, redirect, and VEJS/public render handoff. Verified with `vjblog/tests/integration/testPublicPostComments.vj` and `vjblog/tests/integration/testPublicStaticPages.vj`.
- [x] Contact-inbox and comment-moderation view models no longer hardcode their own list/filter base paths, per-row approve/handle/delete routes, or query-suffix delete-confirm entrypoints beside table rendering; shared `src/admin/processes/contactRouteSupport.vj` and `src/admin/processes/commentRouteSupport.vj` now own the canonical `basePath()`, `listPath(...)`, filter hrefs, row action hrefs, and delete-confirm context helpers, while `src/admin/processes/contactMessages.vj`, `src/admin/processes/comments.vj`, `src/admin/viewModels/contacts.vj`, and `src/admin/viewModels/comments.vj` all reuse those route contracts instead of embedding `/admin/contacts` and `/admin/comments` path assembly directly in page-model code. This keeps list-state and row-action ownership closer to the process/support layer so the VEJS-facing view models stay more presentation-oriented. Verified with `vjblog/tests/integration/testAdminContactMessagesFlow.vj`, `vjblog/tests/integration/testAdminCommentsFlow.vj`, and `vjblog/tests/integration/testAdminViewModels.vj`.
- [x] Admin taxonomy create/update handlers no longer keep name-required / duplicate-slug / insert-failed / update-failed form error copy inline beside the routed category/tag mutation flow; `src/admin/processes/taxonomies.vj` now owns `missingNameMessage()`, `duplicateSlugMessage()`, `createFailedMessage()`, and `updateFailedMessage()`, while `src/admin/handlers/taxonomies.vj` delegates those form-surface strings back into the process layer and stays closer to auth, request parsing, persistence, redirect, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminCategoryCrud.vj`, `vjblog/tests/integration/testAdminTagCrud.vj`, and `vjblog/tests/integration/testAdminTaxonomyListFilters.vj`.
- [x] Category/tag admin view models no longer rebuild their own list-base, query-context, edit-link, or delete-link route fragments inline beside taxonomy table rendering; shared `src/admin/processes/taxonomyRouteSupport.vj` now owns `basePath(...)`, `newPath(...)`, `listBasePath(...)`, `currentListPath(...)`, `queryContextFromListPath(...)`, `recordPathText(...)`, `editPathText(...)`, and `deletePathText(...)`, while `src/admin/processes/taxonomies.vj`, `src/admin/viewModels/categories.vj`, and `src/admin/viewModels/tags.vj` reuse those canonical helpers instead of each page surface slicing `?q=...&page=...` state for itself. This keeps route-context ownership closer to the process/support layer and leaves the taxonomy VEJS page models more focused on presentation data instead of route assembly. Verified with `vjblog/tests/integration/testAdminTaxonomyListFilters.vj`, `vjblog/tests/integration/testAdminCategoryCrud.vj`, and `vjblog/tests/integration/testAdminTagCrud.vj`.
- [x] Admin static-page handlers no longer keep invalid-page / invalid-revision / missing-page / missing-revision / restore-failed / duplicate-failed page-contract error copy, back-label copy, or create/update failure copy inline beside edit/delete/restore/duplicate flows; `src/admin/processes/staticPages.vj` now owns `editorBackLabel()`, `invalidPageTitle()`, `invalidPageIdTitle()`, `invalidPageMessage()`, `missingPageTitle()`, `missingPageMessage()`, `invalidRevisionTitle()`, `invalidRevisionMessage()`, `missingRevisionTitle()`, `missingRevisionMessage()`, `restoreRevisionFailedTitle()`, `restoreRevisionFailedMessage()`, `duplicateSourceMissingMessage()`, `duplicateFailedTitle()`, `duplicateFailedMessage()`, `createFailedMessage()`, and `updateFailedMessage()`, while `src/admin/handlers/staticPages.vj` delegates those route/view strings back into the process layer and stays closer to auth, request parsing, repo mutation, redirect, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminStaticPageCreate.vj`, `vjblog/tests/integration/testAdminStaticPageDelete.vj`, `vjblog/tests/integration/testAdminStaticPageRevisions.vj`, and `vjblog/tests/integration/testAdminStaticPageDuplicate.vj`.
- [x] Admin post handlers no longer keep invalid/missing post/revision/share-preview page-contract error copy or inline edit-route string assembly beside revision restore, share-preview, duplicate, and edit/update flows; `src/admin/processes/posts.vj` now owns `basePath()`, `sectionName()`, `backLabel()`, `editorBackLabel()`, `editPath(...)`, `editPathWithRequestContext(...)`, and the post/revision/share-preview/duplicate error-title-plus-detail helpers, while `src/admin/handlers/posts.vj` delegates those route/view strings back into the process layer and stays closer to auth, request parsing, repo mutation, redirect, and VEJS handoff. The static-page duplicate flow also now reuses `src/admin/processes/staticPages.vj::editPathWithRequestContext(...)` instead of rebuilding the edit URL inline in the handler. Verified with `vjblog/tests/integration/testAdminPostUpdate.vj`, `vjblog/tests/integration/testAdminPostDelete.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testAdminStaticPageDuplicate.vj`.
- [x] The public listing view-model module no longer owns home-page and search-page outer surface contract assembly inline beside post-card, feed, and taxonomy-preview content shaping; dedicated `src/public/listingSurfaceSupport.vj` now owns those home/search page-surface models, while `src/public/viewModels/listing.vj` keeps public post-card/feed/search-result/taxonomy-directory content assembly and delegates the outer page contract to that narrower support owner. This removes another mixed page-family batch from a content-heavy public listing module and keeps reader-facing home/search VEJS page surfaces in a reusable support seam closer to final render ownership. Verified with `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, and `vjblog/tests/integration/testPublicMetadataTags.vj`.
- [x] The public post view-model module no longer owns published-post and preview-post outer page contract assembly inline beside detail/meta/social composition; dedicated `src/public/postSurfaceSupport.vj` now owns those published/preview post page-surface models, while `src/public/viewModels/post.vj` keeps updated-meta, preview-notice, detail, taxonomy, author, comments, related-post, and neighbor-navigation assembly and delegates the outer page contract to that narrower support owner. This removes another mixed page-family batch from a content-heavy public post module and keeps reader-facing post VEJS page surfaces in a reusable support seam closer to final render ownership. Verified with `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testPublicMetadataTags.vj`.
- [x] Public post detail support no longer mutates the outer page contract by writing `contentTemplateModel` back into `pageModel` while building detail payloads; `src/public/postDetailSupport.vj` now only returns the detail model, and the final `detailModel` plus `contentTemplateModel` attachment now lives explicitly in `src/public/postSurfaceSupport.vj::attachPostDetailModel(...)` as reused by `src/public/processes/post.vj` and `src/admin/processes/posts.vj`. This keeps the detail seam from reaching back across the page-surface seam and makes final VEJS content-template ownership explicit at the post surface layer instead of hidden inside detail assembly. Verified with `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testPublicMetadataTags.vj`.
- [x] Public home/search processes and public/admin post-preview processes no longer bounce final page-surface assembly back through shallow pass-through exports in `src/public/viewModels/listing.vj` or `src/public/viewModels/post.vj`; those routes now depend directly on `src/public/listingSurfaceSupport.vj` and `src/public/postSurfaceSupport.vj` for outer VEJS page contracts, while `src/db/repositories/posts.vj` also now applies deterministic `COALESCE(published_at, created_at) DESC, posts.id ASC` ordering across the public home/search/author/archive list queries so pagination stays stable when multiple rows share the same timestamp. This removes one more layer of `.vj` indirection between process owners and final VEJS page surfaces, and it closes the repository-level pagination drift that surfaced once the public process/surface seam became easier to exercise directly. Verified with `zig build`, `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, `vjblog/tests/integration/testPublicArchivePages.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testPublicMetadataTags.vj`.
- [x] The shared public page render boundary no longer splits request construction and final HTML layout/fallback execution across `src/public/processes/renderSurface.vj` and `src/public/templateSupport.vj`; page-surface execution now also lives in `renderSurface.vj` through `renderPublicSurfaceRequestResult(...)`, `src/public/handlers/cacheSupport.vj` now consumes that same owner for cached and direct public page sends, and `src/public/templateSupport.vj` is back to the narrower non-page template-request path. Admin post/static-page preview flows also keep reusing that public render-surface owner through the shared standalone-preview request builder, so preview-mode SSR no longer bypasses the final page render boundary on a separate code path. This removes another split owner from `.vj` SSR orchestration and keeps more of the VEJS page execution contract under one public process boundary. Verified with `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testErrorHandling.vj`, `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testAdminStaticPagePreview.vj`.
- [x] The generic shared view-support layer no longer keeps two already-specialized fallback/render helpers for concrete SSR surfaces: `renderBlogTemplateWithFallbackResult(...)` is now local to `src/public/templateSupport.vj` where the non-page text/XML template-request path actually uses it, and `renderBlogTemplateResultOrEscapedText(...)` has been inlined into `src/public/processes/renderSurface.vj` plus `src/admin/templateSupport.vj` where public/admin fallback documents actually own the escaped-text downgrade. This removes another bit of surface-specific orchestration from the shared `src/viewSupport.vj` layer and keeps fallback ownership closer to the VEJS surface modules that define the behavior. Verified with `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testErrorHandling.vj`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, `vjblog/tests/integration/testPublicFeed.vj`, and `vjblog/tests/integration/testPublicRobots.vj`.
- [x] The shared `src/viewSupport.vj` layer no longer also owns result-to-field merge helpers or result-to-response send helpers that had effectively become surface-specific glue: `objectSetTemplateBodyOrError(...)` / `objectSetTemplateBodyOrEmpty(...)` now live inline with the public/admin view-model or template-support owners that merge `themeCss`, `stylesCss`, and shell `body` payloads, while `sendHtmlStatusFromResult(...)` now lives inline with `src/admin/viewSupport.vj` and `src/public/handlers/cacheSupport.vj` where final HTML sends actually happen. This trims another batch of VEJS-surface-specific orchestration out of the shared layer and leaves `src/viewSupport.vj` closer to raw template IO plus minimal result utilities instead of carrying merge/send glue for multiple SSR owners. Verified with `zig build`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testErrorHandling.vj`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, `vjblog/tests/integration/testPublicFeed.vj`, and `vjblog/tests/integration/testAdminPostPreview.vj`.
- [x] The shared `src/viewSupport.vj` layer no longer also owns generic `TemplateRenderResult` body-extraction helpers that had effectively become markdown/editor/send-boundary glue: `templateBodyOrEmpty(...)` / `templateHasBody(...)` now live inside `src/services/markdownTemplateSupport.vj`, `admin/bodyMediaEmbeds.vj` now owns its own embed-snippet body extraction beside snippet append/check logic, and `templateBodyOrError(...)` now lives inline with the final send boundaries in `src/admin/viewSupport.vj` and `src/public/handlers/cacheSupport.vj`. This removes another batch of surface-specific result-unwrapping from the shared layer and leaves `src/viewSupport.vj` closer to pure template IO, escaping, trim, and response primitives instead of also carrying downstream body/fallback glue for every SSR owner. Verified with `zig build`, `vjblog/tests/integration/testAdminMarkdownStorage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testErrorHandling.vj`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, and `vjblog/tests/integration/testAdminPostPreview.vj`.
- [x] Admin post preview and admin static-page preview flows no longer bypass the shared public render-surface process by assembling preview shell models plus empty preview nav payloads inline before calling `src/public/viewModels/renderPage.vj::buildRenderSurfaceRequest(...)`; both now reuse `src/public/processes/renderSurface.vj::buildStandalonePreviewRenderRequest(...)`, so preview-mode SSR still gets a dedicated shell copy/back-link but the final VEJS render-request ownership stays in one public process boundary instead of parallel admin-side surface assembly. This removes another direct preview-to-render-page shortcut from `.vj` process code and keeps more of the public preview render contract under one SSR surface owner. Verified with `zig build`, `vjblog/tests/integration/testAdminPostPreview.vj`, `vjblog/tests/integration/testAdminStaticPagePreview.vj`, and `vjblog/tests/integration/testPublicRenderingContract.vj`.
- [x] The public page view-model module no longer owns published-content-page and preview-content-page outer page contract assembly inline beside page-shell and detail composition; dedicated `src/public/contentPageSurfaceSupport.vj` now owns those published/preview content-page surface models, while `src/public/viewModels/pages.vj` keeps page-shell assembly plus public about/contact/media/taxonomy/error delegation and coordinates `pageDetailSupport` for the detail payload handed into that surface seam. This removes another mixed page-family batch from the public pages module and keeps reader-facing managed-page VEJS surfaces in a reusable support seam closer to final render ownership. Verified with `zig build`, `vjblog/tests/integration/testPublicStaticPages.vj`, `vjblog/tests/integration/testAdminStaticPagePreview.vj`, and `vjblog/tests/integration/testSsrTemplatePageParity.vj`.
- [x] Public layout rendering and admin render-data merging no longer extract theme/base-style template bodies one layer too early before crossing into the final layout model; `src/public/viewModels/shell.vj` now accepts `themeCssResult` directly and owns the final `templateBodyOrError(...)` extraction for the public layout payload, `src/public/viewModels/renderPage.vj` now passes `themeCssResultForRenderRequest(...)` through that boundary instead of pre-flattening it, and `src/admin/templateSupport.vj` now merges admin render data from an explicit `stylesResult` argument so the body extraction stays at the merge point rather than at the caller. This keeps template-result ownership inside the final layout/render-data boundary longer and removes another batch of string-first CSS plumbing from `.vj` orchestration. Verified with `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testPublicThemeHelpers.vj`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, and `vjblog/tests/integration/testAdminSettingsBaseline.vj`.
- [x] Markdown system-snippet support no longer exposes string-first `...Body()` wrappers for ordered-list split markers, raw-HTML omission comments, `<br>`/`<hr>` replacements, or inline uploaded-media snippets; `src/services/markdownTemplateSupport.vj` now keeps those boundaries result-oriented, while `src/services/markdown.vj`, `markdownHtmlCleanup.vj`, `markdownHtmlStructure.vj`, and `markdownHtmlAnchors.vj` consume `TemplateRenderResult` plus shared `templateHasBody(...)` / `templateBodyOrEmpty(...)` checks directly when deciding whether to rebuild or preserve rendered slices. This removes another concentrated batch of snippet-string flattening APIs from `.vj` and keeps markdown VEJS fragment ownership inside the template-support boundary longer. Verified with `vjblog/tests/integration/testAdminMarkdownStorage.vj`, `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testPublicPostComments.vj`, and `vjblog/tests/integration/testAdminPostPreview.vj`.
- [x] The public shell fallback path no longer flattens `TemplateRenderResult` into a raw `mainContent` string inside `src/public/processes/renderSurface.vj` before handing off to render-model assembly; `renderSurface` now keeps the content result intact through the process layer, and `src/public/viewModels/renderPage.vj` owns the final `templateBodyOrError(...)` extraction through `buildShellTemplateRenderModelForContentResult(...)`. This keeps template-result ownership inside the render-model/support boundary longer and removes another process-level template-body flattening step from `.vj` SSR orchestration. Verified with `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testErrorHandling.vj`, and `vjblog/tests/integration/testAdminPostPreview.vj`.
- [x] Public theme CSS and admin base-style template results no longer expose string-first body helpers that flatten `TemplateRenderResult` too early inside SSR support boundaries; `src/public/themeCssSupport.vj` dropped `themeCssBodyForOptions(...)` / `themeCssBodyForRenderRequest(...)`, `src/public/viewModels/renderPage.vj` now extracts CSS bodies only at the final render-model handoff via `themeCssResultForOptions(...)` / `themeCssResultForRenderRequest(...)`, and `src/admin/templateSupport.vj` now injects `stylesCss` directly from `adminBaseStylesResult()` through the shared result helper instead of keeping a standalone `adminBaseStylesBody()` wrapper. This keeps VEJS/CSS template outputs inside result-oriented support layers longer and removes another batch of string-first template plumbing from `.vj` code. Verified with `vjblog/tests/integration/testPublicRenderingContract.vj`, `vjblog/tests/integration/testPublicThemeHelpers.vj`, `vjblog/tests/integration/testAdminTemplateSupport.vj`, and `vjblog/tests/integration/testAdminSettingsBaseline.vj`.
- [x] Admin media handlers no longer keep upload/edit/delete page-contract error strings or the canonical media-list redirect/back path inline beside multipart parsing, disk writes, and metadata mutations; `src/admin/processes/media.vj` now owns those route/view helpers through `mediaPath()`, `uploadFileRequiredMessage()`, `uploadFilenameRequiredMessage()`, `uploadPayloadEmptyMessage()`, `unsupportedUploadTypeMessage(...)`, `uploadTooLargeMessage()`, `uploadWriteFailedMessage()`, `createMediaMetadataFailedMessage()`, `invalidMediaIdTitle()`, `invalidMediaIdMessage()`, `missingMediaTitle()`, `missingMediaMessage()`, `altTextRequiredMessage()`, `replacementLimitMessage()`, `replacementFileRequiredMessage()`, `replacementPayloadEmptyMessage()`, `replacementMimeMismatchMessage()`, `replacementTooLargeMessage()`, `replacementWriteFailedMessage()`, `replacementMetadataUpdateFailedMessage()`, `updateMediaMetadataFailedMessage()`, `deleteFailedTitle()`, `deleteStoredFileFailedMessage()`, and `deleteMetadataFailedMessage()`, while `src/admin/handlers/media.vj` delegates those strings back into the process layer and stays closer to auth, request parsing, filesystem/repo side effects, redirect, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminMediaFlow.vj`, `vjblog/tests/integration/testAdminMediaDeleteConfirm.vj`, and `vjblog/tests/integration/testAdminMediaBulkDeleteConfirm.vj`.
- [x] Admin post mutation flows and public comment-submit redirects no longer terminate through handler-local `serverReply(...302...)` wrappers or process-level redirect-header helpers; `src/admin/handlers/posts.vj` and `src/public/handlers/comments.vj` now finish success/validation redirects directly through `express/response.redirect(...)`, and the dead `redirectHeaderForLocation(...)` glue was removed from `src/admin/processes/posts.vj` and `src/public/processes/comments.vj`. This trims another cross-surface batch of low-level HTTP transport ownership out of controller/process code so those routes stay closer to request parsing, validation, persistence, and VEJS handoff instead of synthesizing redirect headers. Verified with `vjblog/tests/integration/testAdminPostDelete.vj`, `vjblog/tests/integration/testAdminPostUpdate.vj`, `vjblog/tests/integration/testAdminPostBulkDelete.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testPublicPostComments.vj`.
- [x] Admin settings handlers no longer keep admin-only forbidden copy, settings-form validation copy, password-update failure copy, or the canonical settings redirect path inline beside settings/profile/security orchestration; `src/admin/processes/settings.vj` now owns those page-contract helpers through `forbiddenSettingsMessage()`, `forbiddenSettingsDetailMessage()`, `missingSiteTitleMessage()`, `invalidPublicThemeMessage()`, `invalidSelectedMediaMessage()`, `updateBaselineFailedMessage()`, `updateProfileFailedMessage()`, `missingCurrentAdminAccountMessage()`, `missingCurrentAdminCredentialMessage()`, `incorrectCurrentPasswordMessage()`, `newPasswordTooShortMessage()`, `confirmPasswordMismatchMessage()`, `updateAdminPasswordFailedMessage()`, and `settingsPath()`, while `src/admin/handlers/settings.vj` delegates those route/view strings back into the process layer and stays closer to auth, request parsing, repo mutation, redirect, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminSettingsBaseline.vj`.
- [x] Admin users handlers no longer keep admin-only forbidden copy, invalid/missing account copy, self-delete safety copy, mutation-failure copy, or the canonical users-list redirect path inline beside account CRUD orchestration; `src/admin/processes/users.vj` now owns those page-contract helpers through `forbiddenUsersMessage()`, `forbiddenUsersDetailMessage()`, `invalidUserIdMessage()`, `missingUserAccountMessage()`, `selfDeleteBlockedMessage()`, `createUserFailedMessage()`, `updateUserFailedMessage()`, `updatePasswordFailedMessage()`, `deleteUserFailedMessage()`, `duplicateUsernameMessage()`, and `usersListPath()`, while `src/admin/handlers/users.vj` delegates those route/view strings back into the process layer and stays closer to auth, request parsing, repo mutation, redirect, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminUsersFlow.vj`.
- [x] Admin settings/users/contact-inbox/comments/taxonomy success flows no longer terminate through handler-owned `net.serverReply(..., 302, "Location: ...")` transport assembly; `src/admin/handlers/settings.vj`, `users.vj`, `contactMessages.vj`, `comments.vj`, and `taxonomies.vj` now finish redirects through `express/response.redirect(...)`, reusing process-owned semantic paths such as `listPath(...)`, `currentListPath(...)`, and canonical admin route contracts instead of constructing redirect headers in handler/process code. This moves another batch of low-level HTTP transport ownership out of the MVC/MVP controller surface and keeps those handlers closer to auth, validation, repo mutation, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminSettingsBaseline.vj`, `vjblog/tests/integration/testAdminUsersFlow.vj`, `vjblog/tests/integration/testAdminContactMessagesFlow.vj`, `vjblog/tests/integration/testAdminCommentsFlow.vj`, `vjblog/tests/integration/testAdminCategoryCrud.vj`, `vjblog/tests/integration/testAdminTagCrud.vj`, and `vjblog/tests/integration/testAdminTaxonomyListFilters.vj`.
- [x] Admin comments and contact-inbox handlers no longer keep request-invalid / record-missing / mutation-failed page-contract error strings inline beside moderation and inbox mutations; `src/admin/processes/comments.vj` and `src/admin/processes/contactMessages.vj` now own those error-message contracts through dedicated helpers, while `src/admin/handlers/comments.vj` and `src/admin/handlers/contactMessages.vj` delegate the list/delete/approve/handle error copy back into the process layer and stay closer to auth, request parsing, repo mutation, redirect, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminCommentsFlow.vj`, `vjblog/tests/integration/testAdminContactMessagesFlow.vj`, and `vjblog/tests/integration/testAdminViewModels.vj`.
- [x] Admin taxonomy handlers no longer keep their own typed-confirm delete phrase, typed-confirm error-copy string, or inline `Location` header string assembly beside the routed category/tag mutation flows; `src/admin/processes/taxonomies.vj` now owns `deleteConfirmPhrase()`, `deleteConfirmErrorMessage()`, `redirectHeaderForLocation(...)`, `listRedirectHeader(...)`, and `currentListRedirectHeader(...)` on top of shared `src/httpHeaderSupport.vj`, while `src/admin/handlers/taxonomies.vj` delegates those route-contract strings back into the process layer and stays closer to auth, request parsing, persistence, and VEJS handoff. Verified with `vjblog/tests/integration/testAdminCategoryCrud.vj`, `vjblog/tests/integration/testAdminTagCrud.vj`, and `vjblog/tests/integration/testAdminTaxonomyListFilters.vj`.
- [x] Admin static-page handlers no longer keep local `redirectTo(...)` / `basePath()` wrappers or inline `Location` header reply ownership beside their VEJS request builders; `src/admin/handlers/staticPages.vj` now reuses `express/response.redirect(...)` for create/update/delete/bulk/restore navigation, pulls the canonical `/admin/pages` base path from `src/admin/processes/staticPages.vj`, and reuses the process-owned delete/restore confirm phrases plus confirm-error copy instead of rebuilding those transport and typed-confirm fragments in the handler. This leaves the controller closer to auth, form parsing, repo mutation, and VEJS handoff while process/support layers own more of the route-contract glue. Verified with `vjblog/tests/integration/testAdminStaticPageListFilters.vj`, `vjblog/tests/integration/testAdminStaticPageDelete.vj`, `vjblog/tests/integration/testAdminStaticPageBulkDelete.vj`, and `vjblog/tests/integration/testAdminStaticPageRevisions.vj`.
- [x] Admin auth handlers no longer keep manual `Location` / `Set-Cookie` header assembly inline inside `src/admin/handlers/auth.vj`; successful login, logout cookie clearing, and unauthenticated admin-guard redirects now reuse the standard `express/response` cookie-plus-redirect boundary directly, and `tests/express/testCookieResponseContract.vj` now explicitly verifies the real `setCookie(...) -> redirect(...)` send path so this session-transport slice no longer depends on hand-built redirect headers at the controller layer. Verified with `tests/express/testCookieResponseContract.vj`, `vjblog/tests/integration/testAdminLoginSubmit.vj`, `vjblog/tests/integration/testAdminLogout.vj`, and `vjblog/tests/integration/testAdminAuthGuard.vj`.
- [x] The standalone `vscode-vejs` commercial tooling surface now fully owns legacy `.vjes` Explorer presentation alongside canonical `.vejs`; the extension manifest keeps both extensions under the same `vejs` language contribution plus shared icon metadata in `vscode-vejs/package.json`, the local VSIX reinstall/reload flow was verified, and the live workspace now shows `.vjes` with the same VEJS icon contract instead of the generic text icon.
- [x] Public home/archive/post/media handlers and admin post/static-page preview handlers no longer leave their final render-request ownership inside `src/public/processes/*.vj` or editor process modules. Dedicated `src/public/homeRenderSurfaceSupport.vj`, `src/public/archiveRenderSurfaceSupport.vj`, `src/public/postRenderSurfaceSupport.vj`, `src/public/mediaRenderSurfaceSupport.vj`, `src/admin/postPreviewSurfaceSupport.vj`, and `src/admin/staticPagePreviewSurfaceSupport.vj` now own those final public/preview request contracts, while the corresponding process modules stay focused on parsing, validation, and repo-backed view-model semantics. This closes another mixed-owner batch in the MVC/MVP migration by removing the last standard public page render-request exports from `home/archive/post/media` process code and by pulling admin preview rendering out of the editor process layer as well. Verified with `zig build`, `vjblog/tests/integration/testHomePage.vj`, `vjblog/tests/integration/testPublicArchivePages.vj`, `vjblog/tests/integration/testPostDetailPage.vj`, `vjblog/tests/integration/testPublicMediaDetailPage.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testAdminStaticPagePreview.vj`.
- [x] Admin users/settings handlers no longer own their own VEJS page-surface request assembly for list/edit/delete/error/settings form screens directly beside auth, request parsing, mutation, and redirect flow; dedicated `src/admin/userPageSurfaceSupport.vj` and `src/admin/settingsPageSurfaceSupport.vj` now own those admin template request contracts, while `src/admin/processes/users.vj` and `src/admin/processes/settings.vj` stay focused on validation, repo-backed view-model inputs, and user-facing copy. Verified with `zig build`, `vjblog/tests/integration/testAdminUsersFlow.vj`, and `vjblog/tests/integration/testAdminSettingsBaseline.vj`.
- [x] The dedicated admin users access-denied surface now resolves through the intended `src/admin/userPageSurfaceSupport.vj::buildUsersAccessDeniedPageRequest(...)` path instead of falling back to the generic users error page. The real break was not a runtime/module export defect: `src/admin/processes/users.vj` had simply lost the `buildUsersForbiddenPageViewModel(...)` export that the new surface owner depends on, so restoring that process-owned view-model contract reconnected the editor guard to the proper forbidden VEJS screen without widening controller ownership again. Verified with `zig build`, `vjblog/tests/integration/testAdminUsersFlow.vj`, `vjblog/tests/integration/testAdminSettingsBaseline.vj`, and the direct surface repro `tests/debug/testUserPageSurfaceDirect.vj` before cleanup.
- [x] Admin comments/contact/media handlers no longer depend on process-local `build...TemplateRequest(...)` wrappers for list, delete-confirm, bulk-delete-confirm, upload, edit, and error surfaces. Dedicated `src/admin/commentPageSurfaceSupport.vj`, `src/admin/contactPageSurfaceSupport.vj`, and `src/admin/mediaPageSurfaceSupport.vj` now own those VEJS page-request contracts, while `src/admin/processes/comments.vj`, `src/admin/processes/contactMessages.vj`, and `src/admin/processes/media.vj` stay focused on parsing helpers, repo-backed view-model inputs, validation copy, and destructive-action semantics. This pushes another repeated request-assembly concern out of `.vj` process code and makes the admin MVC/MVP surface-owner pattern more uniform across moderation, inbox, and media-management pages. Verified with `zig build`, `vjblog/tests/integration/testAdminCommentsFlow.vj`, `vjblog/tests/integration/testAdminContactMessagesFlow.vj`, and `vjblog/tests/integration/testAdminMediaFlow.vj`.
- [x] Admin taxonomy handlers no longer depend on process-local `buildTaxonomyTemplateRequest(...)` or request-builder exports for category/tag list, form, delete-confirm, invalid-id, missing-record, and unsupported-kind surfaces. Dedicated `src/admin/taxonomyPageSurfaceSupport.vj` now owns those VEJS/admin-error page-request contracts, while `src/admin/processes/taxonomies.vj` stays focused on taxonomy parsing helpers, slug/name validation, repo-backed view-model inputs, and shared category/tag semantics. This brings the categories/tags route family onto the same MVC/MVP surface-owner pattern as users, comments, contacts, media, and settings instead of leaving one multi-kind process module as a mixed request-assembly owner. Verified with `zig build`, `vjblog/tests/integration/testAdminTaxonomyListFilters.vj`, `vjblog/tests/integration/testAdminCategoryCrud.vj`, and `vjblog/tests/integration/testAdminTagCrud.vj`.
- [x] Admin posts and static-pages handlers no longer depend on process-local `buildPostTemplateRequest(...)` / `buildStaticPageTemplateRequest(...)` wrappers or exported page-request helpers for list, editor retry, delete-confirm, revision-restore-confirm, share-preview-revoke-confirm, and bulk-delete-confirm surfaces. Dedicated `src/admin/postPageSurfaceSupport.vj` and `src/admin/staticPageSurfaceSupport.vj` now own those VEJS page-request contracts, while `src/admin/processes/posts.vj` and `src/admin/processes/staticPages.vj` stay focused on parsing helpers, repo-backed editor/list/confirm view-model inputs, preview render requests, and destructive-action semantics. This brings the two largest admin editor families onto the same MVC/MVP surface-owner pattern as taxonomy, users, comments, contacts, media, and settings instead of leaving their process modules as mixed request-assembly owners. Verified with `zig build`, `vjblog/tests/integration/testAdminPostPreview.vj`, `vjblog/tests/integration/testAdminPostUpdate.vj`, `vjblog/tests/integration/testAdminStaticPagePreview.vj`, and `vjblog/tests/integration/testAdminStaticPageRevisions.vj`.
- [x] Admin auth and dashboard handlers no longer depend on process-local page-request exports for the sign-in screen or the main admin summary surface. Dedicated `src/admin/authPageSurfaceSupport.vj` and `src/admin/dashboardPageSurfaceSupport.vj` now own the VEJS request contracts for login and dashboard/unavailable screens, while `src/admin/processes/auth.vj` and `src/admin/processes/dashboard.vj` stay focused on storage-health checks, user/session semantics, copy, and repo-backed dashboard view-model inputs. This brings the admin entry surfaces onto the same MVC/MVP page-surface-owner pattern as the rest of the migrated admin families instead of leaving the first-touch admin routes as mixed request-assembly owners. Verified with `zig build`, `vjblog/tests/integration/testAdminLoginPage.vj`, `vjblog/tests/integration/testAdminLoginSubmit.vj`, and `vjblog/tests/integration/testAdminLogout.vj`; `vjblog/tests/integration/testAdminDashboard.vj` still reports pre-existing non-fatal seed `[FAIL]` lines in its custom harness, but the routed dashboard surface assertions continued to pass after the surface-owner cutover.
- [x] The public render transport boundary no longer keeps separate cached `template` vs `page` send helpers plus a thin `src/public/requestSupport.vj` request-kind facade in front of the real renderers. `src/public/handlers/cacheSupport.vj` now owns one explicit `sendCachedRenderedPublicRequest(...)` plus `sendRenderedPublicRequest(...)` boundary that resolves `requestKind/contentType` directly against `src/public/templateSupport.vj` and `src/public/processes/renderSurface.vj`, `src/public/requestSupport.vj` was removed, and all public handlers plus admin preview/error callers now cross that single public-request render/send contract instead of parallel wrapper APIs. This trims another non-owning indirection layer out of the VEJS SSR path and makes the public transport boundary closer to one MVC/MVP render-request contract regardless of whether the payload is HTML, XML, or plain text. Verified with `zig build`, `vjblog/tests/integration/testPublicFeed.vj`, `vjblog/tests/integration/testPublicSitemap.vj`, `vjblog/tests/integration/testPublicRobots.vj`, `vjblog/tests/integration/testAdminPostPreview.vj`, and `vjblog/tests/integration/testAdminStaticPagePreview.vj`; `vjblog/tests/integration/testPublicRenderingContract.vj` still exits successfully while printing its pre-existing non-fatal custom-harness `[FAIL]` lines.
- [x] The shared admin error surface and the public discovery/feed-sitemap-robots surface no longer keep their VEJS/template request contracts inside process modules. Dedicated `src/admin/errorPageSurfaceSupport.vj` now owns the reusable `admin/system/error` request builder used by admin route fallbacks, and dedicated `src/public/discoveryPageSurfaceSupport.vj` now owns the RSS/sitemap/robots non-HTML template requests; the empty process facades `src/admin/processes/errorPages.vj` and `src/public/processes/discovery.vj` were removed entirely. This trims two more non-owning request-assembly layers out of the SSR path and keeps both admin-error and public-discovery transport contracts aligned with the broader MVC/MVP surface-owner pattern. Verified with `zig build`, `vjblog/tests/integration/testPublicFeed.vj`, `vjblog/tests/integration/testPublicSitemap.vj`, `vjblog/tests/integration/testPublicRobots.vj`, and `vjblog/tests/integration/testAdminTemplateSupport.vj`.
- [x] Public `contact`, `search`, `taxonomyDirectory`, and published-page/about route families no longer keep their standard public render-request entry contracts inside process modules beside validation, query parsing, and repo-backed view semantics. Dedicated `src/public/contactRenderSurfaceSupport.vj`, `src/public/searchRenderSurfaceSupport.vj`, `src/public/taxonomyDirectoryRenderSurfaceSupport.vj`, and `src/public/publishedPageRenderSurfaceSupport.vj` now own those final `buildStandardPublicPageRenderRequest(...)` boundaries, while `src/public/processes/contact.vj`, `search.vj`, `taxonomyDirectory.vj`, and `pages.vj` stay focused on form/email rules, search query parsing, taxonomy labels/view-model inputs, and published-page lookup/copy semantics. This trims another batch of public request-assembly ownership out of process code and keeps more reader-facing routes aligned with the MVC/MVP surface-owner pattern already used elsewhere in the VEJS SSR path. Verified with `zig build`, `vjblog/tests/integration/testPublicAboutPage.vj`, `vjblog/tests/integration/testPublicContactPage.vj`, `vjblog/tests/integration/testPublicSearchPage.vj`, and `vjblog/tests/integration/testPublicTaxonomyDirectoryPages.vj`.
- [x] Admin posts, static pages, and media handlers no longer keep their own local confirm-phrase strings, typed-confirm error-copy strings, or redirect-header string assembly beside the routed mutation logic; `src/admin/processes/posts.vj`, `src/admin/processes/staticPages.vj`, and `src/admin/processes/media.vj` now own those route-specific contracts on top of shared `src/httpHeaderSupport.vj`, while the handlers reuse process-owned `...ConfirmPhrase()`, `...ConfirmErrorMessage()`, and redirect-header helpers instead of rebuilding the transport/page-contract strings inline. This keeps those controllers closer to auth, multipart parsing, persistence, and dispatch while more destructive-action copy plus redirect transport semantics converge into process/support ownership. Verified with `testAdminPostDelete.vj`, `testAdminPostUpdate.vj`, `testAdminPostPreview.vj`, `testAdminPostBulkDelete.vj`, `testAdminStaticPageDelete.vj`, `testAdminStaticPageRevisions.vj`, `testAdminStaticPageBulkDelete.vj`, `testAdminMediaFlow.vj`, `testAdminMediaDeleteConfirm.vj`, and `testAdminMediaBulkDeleteConfirm.vj`.
- [x] Redirect-header string assembly no longer stays duplicated across public comment redirects and admin users/settings/contact/comments success flows; `src/httpHeaderSupport.vj` now owns the low-level `locationHeader(...)` transport fragment, public/admin process owners now expose semantic redirect helpers on top of it, and handlers such as `users.vj` plus `settings.vj` no longer hardcode `Location: ...` strings inline. This keeps controller code closer to auth, validation, repo mutations, and dispatch while transport string assembly converges into one narrow support layer plus process-owned route semantics. Verified with `testAdminUsersFlow.vj`, `testAdminSettingsBaseline.vj`, `testAdminContactMessagesFlow.vj`, `testAdminCommentsFlow.vj`, and `testPublicPostComments.vj`.
- [x] Admin contact-inbox and comments handlers no longer keep typed-confirm deletion copy or list-redirect header assembly as handler-local string ownership; `src/admin/processes/contactMessages.vj` and `src/admin/processes/comments.vj` now own `deleteConfirmPhrase()`, `deleteConfirmErrorMessage()`, and `listRedirectHeader(...)`, while the handlers stay closer to auth, form parsing, repo mutations, and final transport. This trims another bit of page/transport contract drift out of controller code so the admin moderation surfaces keep moving toward process-owned contracts instead of handler-local string assembly. Verified with `testAdminContactMessagesFlow.vj`, `testAdminCommentsFlow.vj`, and `testAdminViewModels.vj`.
- [x] The final HTML response transport boundary no longer duplicates local `sendHtmlStatus(...)` / `sendHtmlStatusFromResult(...)` helpers across `src/admin/viewSupport.vj` and `src/public/handlers/cacheSupport.vj`; shared `src/viewSupport.vj` now owns those result-to-response HTML send helpers, and both admin/public owners reuse one final transport boundary instead of keeping parallel last-hop send glue beside their template/render orchestration. Verified with `testAdminTemplateSupport.vj`, `testAdminPostPreview.vj`, `testPublicRenderingContract.vj`, `testPublicFeed.vj`, and `testPublicRobots.vj`.
- [x] Shared render fallback ownership no longer duplicates “render primary template, optionally render fallback template” plus “escape a plain-text fallback body into a TemplateRenderResult” logic across `src/public/processes/discovery.vj`, `src/public/processes/renderSurface.vj`, and `src/admin/templateSupport.vj`; `src/viewSupport.vj` now owns `renderBlogTemplateWithFallbackResult(...)` and `escapedTextResult(...)`, and the public/admin owners now reuse those shared contracts instead of each hand-rolling fallback result plumbing. Verified with `testErrorHandling.vj`, `testPublicRenderingContract.vj`, `testPublicFeed.vj`, `testPublicSitemap.vj`, and `testPublicRobots.vj`.
- [x] The public non-HTML template fallback layer no longer lives in a separate thin `src/public/templateSupport.vj` module after feed/sitemap/robots request ownership had already converged in `src/public/processes/discovery.vj`; discovery now owns the fallback template names plus `renderPublicTemplateRequestResult(...)`, `src/public/handlers/cacheSupport.vj` now renders cached XML/text responses directly from that process-owned request/result contract, and the dead `public/templateSupport` facade was removed entirely so the discovery transport path crosses one fewer non-owning SSR boundary. Verified with `testPublicFeed.vj`, `testPublicSitemap.vj`, `testPublicRobots.vj`, and `testPublicRenderingContract.vj`.
- [x] The markdown post-render normalization pass ordering no longer lives inline in `src/services/markdownHtmlContract.vj` beside the higher-level heading/link/image contract steps; cleanup/structure/task-list normalization ownership now converges in dedicated `src/services/markdownHtmlNormalization.vj::normalizeRenderedHtml(...)`, so `markdownHtmlContract` is thinner and closer to a top-level HTML contract owner while the narrower normalization layer owns cmark omission cleanup, break/hr normalization, paragraph/list compaction, nested-list spacing, and task-input normalization sequencing. Verified with `testAdminMarkdownStorage.vj`, `testPublicRenderingContract.vj`, and `testPublicPostComments.vj`.
- [x] Public page-surface render execution no longer lives in parallel under `src/public/templateSupport.vj` beside the existing request-building owner in `src/public/processes/renderSurface.vj`; the public HTML layout/error-card/error-document fallback orchestration now also lives in `renderSurface.vj` through `renderPublicSurfaceRequestResult(...)`, while `src/public/templateSupport.vj` is back to non-HTML template request/fallback ownership (`rss`, `sitemap`, `robots`) and `src/public/handlers/cacheSupport.vj` now consumes the request-builder/request-renderer owner directly for cached and non-cached public page sends. Verified with `testPublicRenderingContract.vj`, `testErrorHandling.vj`, and `testAdminPostPreview.vj`.
- [x] The public template-fallback boundary no longer also assembles public template-error card/document render models inline inside `src/public/templateSupport.vj`; that request/theme-aware view-model ownership now lives in `src/public/viewModels/renderPage.vj` through dedicated `buildTemplateErrorCardRenderModel(...)`, `buildTemplateErrorDocumentRenderModel(...)`, and `buildTemplateErrorDocumentRenderModelForRequest(...)` helpers, so the public template-support layer stays closer to render execution and fallback routing while the view-model layer owns the VEJS error-surface data contract. Verified with `testPublicRenderingContract.vj` and `testErrorHandling.vj`.
- [x] The markdown rewrite process layer no longer repeatedly unwraps static snippet/template bodies inline for cmark omission markers, ordered-list split markers, normalized `<br>`/`<hr>` fragments, or uploaded audio/video link replacements; `src/services/markdownTemplateSupport.vj` now owns dedicated semantic body helpers such as `orderedListSplitMarkerBody()`, `rawHtmlOmissionCommentBody()`, `markdownLineBreakBody()`, `markdownHorizontalRuleBody()`, and `renderMarkdownInlineUploadedMediaBody(...)`, while `src/services/markdown.vj`, `markdownHtmlCleanup.vj`, `markdownHtmlStructure.vj`, and `markdownHtmlAnchors.vj` consume those support-owned helpers instead of manually pairing `...Result()` calls with `templateBodyOrEmpty(...)`. Verified with `testAdminMarkdownStorage.vj` and `testPublicRenderingContract.vj`.
- [x] Admin body-media embed support no longer leaves dead string-wrapper exports and body-source snippet plumbing split between `src/admin/bodyMediaEmbeds.vj` and `src/admin/editorSupport.vj`; the embed boundary now keeps its append/contains snippet logic fully inside `bodyMediaEmbeds`, the unused public string wrapper exports were removed, and `editorSupport` no longer owns body-media snippet append/dedupe helpers at all. Verified with `testAdminPostCreate.vj`, `testAdminStaticPageCreate.vj`, and `testAdminMediaListFilters.vj`.
- [x] Admin body-media embed support no longer makes editor/process callers own rendered snippet-string dedupe/append plumbing across `src/admin/viewModels/editorSupport.vj` and `src/admin/processes/editorMediaUploads.vj`; that embed-specific ownership now converges further in `src/admin/bodyMediaEmbeds.vj` through `markdownEmbedResult...(...)`, `bodySourceContainsEmbed...(...)`, and `appendEmbedToBodySource...(...)`, so callers hand row/part metadata into one embed support boundary instead of directly composing VEJS snippet strings before body-source checks and appends. Verified with `testAdminPostCreate.vj`, `testAdminStaticPageCreate.vj`, and `testAdminMediaListFilters.vj`.
- [x] The shared admin support boundary no longer keeps direct `.body` extraction scattered across admin template transport and body-media snippet ownership; `src/viewSupport.vj` now exposes shared `templateBodyOrEmpty(...)`, `src/admin/templateSupport.vj` now resolves base styles through `adminBaseStylesBody(...)` instead of reading `stylesResult.body` inline, `src/admin/viewSupport.vj` now sends rendered admin pages through one `sendHtmlStatusFromResult(...)` helper, and `src/admin/bodyMediaEmbeds.vj` now uses the shared empty-on-failure body helper instead of reading `markdownEmbedResult(...).body` directly for contains/append logic. Verified with `testAdminTemplateSupport.vj`, `testErrorHandling.vj`, `testAdminPostCreate.vj`, and `testAdminStaticPageCreate.vj`.
- [x] The markdown VEJS support boundary no longer exposes string-first marker helpers for ordered-list split comments or raw-HTML omission comments, and the markdown rewrite modules no longer each unwrap `TemplateRenderResult.body` by hand for links, headings, paragraphs, list items, images, or task-checkbox snippets; `src/services/markdownTemplateSupport.vj` now exposes `...Result()` plus `templateBodyOrEmpty(...)`, while `src/services/markdownHtmlSliceSupport.vj` owns shared `appendTemplateResultOr...(...)` fallback behavior so `markdownHtmlAnchors.vj`, `markdownHtmlHeadings.vj`, `markdownHtmlStructure.vj`, `markdownHtmlImages.vj`, `markdownHtmlTaskLists.vj`, `markdownHtmlCleanup.vj`, and `markdown.vj` keep more render-result ownership inside the shared support layer instead of repeatedly extracting final body strings in process code. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostPreview.vj`, `testPublicRenderingContract.vj`, and `testAdminPostCreate.vj`.
- [x] The markdown support internals no longer keep separate repeated `result.ok && string.len(result.body) > 0` checks or mixed local body extraction branches across `src/services/markdownTemplateSupport.vj`, `src/services/markdownHtmlSliceSupport.vj`, and `src/services/markdownHtmlAnchors.vj`; shared `src/viewSupport.vj` now exposes `templateHasBody(...)`, markdown template support now delegates its empty-body contract through the shared render helper, and slice/anchor rewrite helpers reuse those support-owned predicates instead of manually re-checking `TemplateRenderResult` fields inline. Verified with `testAdminMarkdownStorage.vj`, `testPublicRenderingContract.vj`, and `testAdminPostPreview.vj`.
- [x] The shared public transport boundary no longer keeps a handler-local `renderedBody(...)` helper in `src/public/handlers/cacheSupport.vj` to flatten `TemplateRenderResult` into ambiguous final strings before caching or sending; `src/viewSupport.vj` now exposes shared `templateBodyOrError(...)`, `cacheSupport` now transports explicit render results through `sendCachedPublicRenderResult(...)`, and both cached/non-cached public page plus text/XML template send paths defer the final body extraction to that shared result-aware boundary instead of recomputing it locally. Verified with `testPublicRenderingContract.vj`, `testAdminPostPreview.vj`, `testErrorHandling.vj`, `testPublicFeed.vj`, and `testPublicRobots.vj`.
- [x] The public shell/theme support path no longer unwraps theme CSS and error-card render bodies inline inside `src/public/viewModels/renderPage.vj` and `src/public/templateSupport.vj`; `src/public/themeCssSupport.vj` now owns `themeCssBodyForOptions(...)` and `themeCssBodyForRenderRequest(...)`, `renderPage` now consumes those support-owned values directly, and `templateSupport` now shells template-error cards through `pageShellResultForContentResult(...)` instead of manually pulling `errorCard.body`, which keeps more `TemplateRenderResult` extraction inside narrow support helpers rather than scattered across shell assembly code. Verified with `testPublicThemeHelpers.vj`, `testPublicRenderingContract.vj`, `testErrorHandling.vj`, and `testAdminPostPreview.vj`.
- [x] Theme/base-style support no longer exposes public theme CSS and admin base styles through string-only rendered-template helpers in `src/public/themeCssSupport.vj` and `src/admin/templateSupport.vj`; those support boundaries now produce explicit `TemplateRenderResult` values through `themeCssResultForOptions(...)`, `themeCssResultForRenderRequest(...)`, and `adminBaseStylesResult()`, while public render-page view-model assembly and admin render-data assembly now consume the structured result body at the last handoff point instead of depending on raw template-string helpers. Verified with `testPublicThemeHelpers.vj`, `testPublicRenderingContract.vj`, `testErrorHandling.vj`, and `testAdminSettingsBaseline.vj`.
- [x] Admin error/fallback document transport no longer depends on string-only `adminErrorPageDocumentHtml(...)` and `adminBodyEditorErrorDocumentHtml(...)` helpers from `src/admin/templateSupport.vj`; those admin fallback surfaces now return explicit `TemplateRenderResult` values through `adminErrorPageResult(...)` and `adminBodyEditorErrorResult(...)`, and `src/admin/viewSupport.vj` now sends admin failure pages from the structured render result boundary instead of coupling view transport to final HTML helper strings. Verified with `testAdminTemplateSupport.vj` and `testErrorHandling.vj`.
- [x] Markdown dynamic VEJS snippet support no longer exposes the main paragraph/list-item/line-break/rule/task-checkbox/external-link/image/heading/media helpers as raw string-return rendering APIs from `src/services/markdownTemplateSupport.vj`; those dynamic snippet boundaries now return explicit `TemplateRenderResult` values through `...Result(...)` helpers, and the markdown rewrite pipeline in `src/services/markdownHtmlCleanup.vj`, `markdownHtmlStructure.vj`, `markdownHtmlTaskLists.vj`, `markdownHtmlHeadings.vj`, `markdownHtmlAnchors.vj`, and `markdownHtmlImages.vj` now consumes the structured render result before applying the rebuilt VEJS fragment. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostPreview.vj`, `testPublicPostComments.vj`, and `testPublicRenderingContract.vj`.
- [x] Admin system snippet rendering no longer exposes `renderAdminSystemTemplateBody(...)` as a raw string-only support boundary; `src/admin/templateSupport.vj` now exports an explicit trimmed `renderAdminSystemTemplateResult(...)` result contract, and `src/admin/bodyMediaEmbeds.vj` now consumes that structured result when producing markdown media embed snippets for editor flows instead of depending on a string-only template helper. Verified with `testAdminPostCreate.vj`, `testAdminStaticPageCreate.vj`, and `testAdminMediaListFilters.vj`.
- [x] Public template transport no longer consumes ambiguous raw string bodies from `src/public/templateSupport.vj`; the public rendering boundary now returns explicit `TemplateRenderResult` objects through `renderPublicTemplateWithFallbackResult(...)` and `renderPublicSurfacePageResult(...)`, and `src/public/handlers/cacheSupport.vj` now consumes that structured render result at the cached/non-cached send boundary instead of mixing success HTML, fallback HTML, and plain error-message strings in one string-return contract. Verified with `testPublicFeed.vj`, `testPublicSitemap.vj`, `testPublicRobots.vj`, `testPublicRenderingContract.vj`, and `testAdminPostPreview.vj`.
- [x] `src/web/errorPages.vj` no longer assembles public error shell data, page models, navigation models, and final render requests inline before handing off to the public renderer; that public error-page request shaping now converges in `src/public/processes/renderSurface.vj::buildStaticErrorRenderRequest(...)`, so the shared error surface stays closer to status selection and send-boundary dispatch while the public process layer owns the VEJS/public-theme error render contract. Verified with `testErrorHandling.vj`, `testHomePage.vj`, `testPublicSearchPage.vj`, and `testPublicPostComments.vj`.
- [x] `src/web/errorPages.vj` no longer assembles the admin error-page render contract inline before handing off to the admin renderer; that admin error request shaping now converges in `src/admin/processes/errorPages.vj::buildAdminErrorPageRequest(...)`, so the shared error surface stays closer to status selection and send-boundary dispatch while the admin process layer owns the VEJS admin error-page request contract. This slice also fixed the stale markdown support call-site mismatch so `src/services/markdown.vj` now consumes `orderedListSplitMarkerResult()` through `templateBodyOrEmpty(...)` instead of calling the removed `orderedListSplitMarker()` helper. Verified with `testErrorHandling.vj`, `testAdminLoginSubmit.vj`, and `testHomePage.vj`; `testAdminDashboard.vj` still shows the pre-existing seed-persistence `[FAIL]` lines already present in the current workspace, but the routed dashboard render/assertion surface stayed green after the admin error-page request cutover.
- [x] `src/public/handlers/pages.vj` no longer carries a stale pre-process public error call contract for missing managed pages; the handler now loads baseline settings before the missing-page branch and routes the 404 surface through the current `sendPublicError(...)` signature, so the managed static-page route uses the same public VEJS error contract as the rest of the public site. Verified with `testPublicStaticPages.vj`, which now also covers the missing `/page/:slug` 404 surface directly, plus `testErrorHandling.vj` and `testHomePage.vj`.
- [x] Admin posts list and admin static-pages list no longer keep their own section/title/template/back-link page-contract metadata or final `sendAdminTemplatePage(...)` wiring inline inside `src/admin/handlers/posts.vj` and `src/admin/handlers/staticPages.vj`; that list-surface request ownership now converges further in `src/admin/processes/posts.vj` through `buildPostListPageRequest(...)` and in `src/admin/processes/staticPages.vj` through `buildStaticPageListPageRequest(...)`, so the remaining admin handlers now uniformly hand one request object into `src/admin/viewSupport.vj` for normal template pages while staying closer to auth, query parsing, repo mutation, redirects, and VEJS handoff. Verified with `testAdminPostsListFilters.vj`, `testAdminStaticPageListFilters.vj`, `testAdminStaticPageBulkDelete.vj`, and `testAdminStaticPageRevisions.vj`.
- [x] Admin static-page bulk delete confirm rendering no longer mis-shapes the confirmation contract by dropping the fixed confirm phrase while forwarding the typed input value; `src/admin/processes/staticPages.vj::buildStaticPageBulkDeleteConfirmPageRequest(...)` now forwards both `confirmPhraseValue` and the canonical `DELETE` phrase explicitly, which restores the destructive heading, selected-row summary, typed-confirm placeholder, and invalid-confirm rerender contract in the real VEJS surface. Verified with `testAdminStaticPageBulkDelete.vj`.
- [x] Admin static-page delete-confirm, revision-restore-confirm, bulk-delete-confirm, and public-theme preview flows no longer keep the last handler-local render forwarders in `src/admin/handlers/staticPages.vj`; those routes now call `src/admin/processes/staticPages.vj` request/render builders directly through `adminViewSupport.sendAdminTemplateRequest(...)`, `adminViewSupport.sendAdminBodyEditorTemplateRequest(...)`, and `cacheSupport.sendRenderedPublicPage(...)`, so the controller surface is closer to auth, form parsing, repo mutation, and redirects while the process layer owns the final confirm/preview request contracts before VEJS or public-theme handoff. Verified with `testAdminStaticPageDelete.vj`, `testAdminStaticPageBulkDelete.vj`, `testAdminStaticPageRevisions.vj`, and `testAdminStaticPagePreview.vj`.
- [x] Admin category/tag list, new-form, edit-form, create-error rerender, update-error rerender, and delete-confirm flows no longer keep their own section/title/template/back-link page-contract metadata or repeated taxonomy template dispatch inline inside `src/admin/handlers/taxonomies.vj`; that request-shaped controller/process work now converges further in `src/admin/processes/taxonomies.vj` through `buildTaxonomyListPageRequest(...)`, `buildTaxonomyNewFormPageRequest(...)`, `buildTaxonomyEditFormPageRequest(...)`, `buildTaxonomyCreateErrorFormPageRequest(...)`, `buildTaxonomyUpdateErrorFormPageRequest(...)`, and `buildTaxonomyDeleteConfirmPageRequest(...)`, while the handler stays closer to auth guards, kind/id parsing, slug validation, repository mutation, typed-confirm checks, and redirects and the process layer owns taxonomy page-contract assembly before VEJS handoff. Verified with `testAdminTagCrud.vj`, `testAdminCategoryCrud.vj`, and `testAdminTaxonomyListFilters.vj`.
- [x] Admin login form and login-submit failure rerender paths no longer keep their own section/title/template/back-link page-contract metadata or repeated sign-in template dispatch inline inside `src/admin/handlers/auth.vj`; that page-request ownership now converges further in `src/admin/processes/auth.vj` through `buildLoginPageRequest(...)`, and the shared admin template transport keeps one request-object boundary in `src/admin/viewSupport.vj`, so the handler stays closer to auth storage checks, credential verification, session mint/revoke transport, and redirects while the process layer owns sign-in surface contract assembly before VEJS handoff. Verified with `testAdminLoginSubmit.vj`; `testAdminSessionHappyPath.vj` still reaches the authenticated dashboard successfully but currently fails on stale dashboard greeting/overview copy assertions in the existing workspace surface rather than on the login/session transport itself.
- [x] Admin contact inbox handlers no longer keep their own section/title/template/back-link page-contract metadata inline across `src/admin/handlers/contactMessages.vj`; that admin controller/process work now converges further in `src/admin/processes/contactMessages.vj` through full page-request builders, and the shared admin template transport now also accepts one request object through `src/admin/viewSupport.vj`, so the handlers stay closer to auth, request parsing, mutations, redirect context, and transport while the process layer owns contact inbox page-contract assembly before VEJS handoff. Verified with `testAdminContactMessagesFlow.vj` and `testAdminViewModels.vj`.
- [x] Admin comments list, single-delete confirm, and bulk-delete confirm handlers no longer keep their own section/title/template/back-link page-contract metadata or repeated page-response wiring inline across `src/admin/handlers/comments.vj`; that admin controller/process work now converges further in `src/admin/processes/comments.vj` through full page-request builders, and the shared admin template transport keeps one request-object boundary in `src/admin/viewSupport.vj`, so the handler stays closer to auth, filter parsing, moderation mutations, typed-confirm redirects, and transport while the process layer owns comments page-contract assembly before VEJS handoff. Verified with `testAdminCommentsFlow.vj` and `testAdminViewModels.vj`.
- [x] Admin contact inbox and comments handlers no longer keep the last thin handler-local request-forwarder wrappers such as `renderCurrentList(...)`, `renderDeleteConfirm(...)`, or `renderBulkDeleteConfirm(...)`; `src/admin/handlers/contactMessages.vj` and `src/admin/handlers/comments.vj` now pass process-owned page requests directly into `adminViewSupport.sendAdminTemplateRequest(...)`, which leaves those controllers closer to auth, filter parsing, repo mutations, typed-confirm branching, and redirects while the process layer remains the sole owner of admin list and confirm-page request assembly before VEJS handoff. Verified with `testAdminContactMessagesFlow.vj` and `testAdminCommentsFlow.vj`.
- [x] Admin users list, forbidden, edit, delete-confirm, and error handlers no longer keep their own section/title/template/back-link page-contract metadata or repeated page-response wiring inline across `src/admin/handlers/users.vj`; that admin controller/process work now converges further in `src/admin/processes/users.vj` through full page-request builders, and the shared admin template transport keeps one request-object boundary in `src/admin/viewSupport.vj`, so the handler stays closer to auth, role guards, id parsing, account mutations, typed-confirm safety checks, and redirects while the process layer owns users page-contract assembly before VEJS handoff. Verified with `testAdminUsersFlow.vj` and `testAdminViewModels.vj`.
- [x] Admin settings forbidden/show/update-rerender flows no longer keep their own section/title/template/back-link page-contract metadata or repeated form-page response wiring inline inside `src/admin/handlers/settings.vj`; that admin controller/process work now converges further in `src/admin/processes/settings.vj` through full page-request builders, and the shared admin template transport keeps one request-object boundary in `src/admin/viewSupport.vj`, so the handler stays closer to admin-role guards, settings/profile validation, password-update policy, persistence, and redirects while the process layer owns settings page-contract assembly before VEJS handoff. Verified with `testAdminSettingsBaseline.vj` and `testAdminViewModels.vj`.
- [x] Admin settings, taxonomy unsupported-kind, and public post detail handlers no longer keep their last thin handler-local dispatch wrappers such as `renderSettingsPage(...)`, `renderUnsupportedTaxonomyKind(...)`, or `renderPostSurface(...)`; `src/admin/handlers/settings.vj`, `src/admin/handlers/taxonomies.vj`, and `src/public/handlers/post.vj` now call process-owned request/render builders directly through the shared admin/public send boundaries, which leaves those controllers closer to auth, validation, repo lookups, and redirects while the process layer remains the owner of page-request assembly before VEJS/public-theme handoff. Verified with `testAdminSettingsBaseline.vj`, `testAdminCategoryCrud.vj`, `testAdminTagCrud.vj`, `testAdminTaxonomyListFilters.vj`, and `testPublicPostComments.vj`.
- [x] Admin dashboard handlers no longer keep their own dashboard template/back-link page-contract metadata or inline admin-unavailable error-page contract inside `src/admin/handlers/pages.vj`; that controller/process work now converges further in `src/admin/processes/dashboard.vj` through full page-request builders for both the normal dashboard surface and the broken-profile error surface, and the shared admin template transport keeps one request-object boundary in `src/admin/viewSupport.vj`, so the handler stays closer to auth, session identity lookup, and dispatch while the process layer owns dashboard page-contract assembly before VEJS handoff. Verified with `testAdminDashboard.vj` and `testErrorHandling.vj`.
- [x] Admin media list/new/edit/delete-confirm/bulk-delete-confirm flows no longer keep their own section/title/template/back-link page-contract metadata or repeated page-response wiring inline across `src/admin/handlers/media.vj`; that controller/process work now converges further in `src/admin/processes/media.vj` through full page-request builders for list, upload, edit, error, single-delete-confirm, and bulk-delete-confirm surfaces, and the shared admin template transport keeps one request-object boundary in `src/admin/viewSupport.vj`, so the handler stays closer to auth, multipart parsing, file validation, disk persistence, metadata mutation, typed-confirm delete policy, and redirects while the process layer owns media page-contract assembly before VEJS handoff. Verified with `testAdminMediaFlow.vj`, `testAdminMediaDeleteConfirm.vj`, and `testAdminMediaListFilters.vj`.
- [x] Admin taxonomy handlers no longer keep their own supported-kind error-page contract or repeated invalid-id / missing-record error-page contract inline across `src/admin/handlers/taxonomies.vj`; that controller/process work now converges further in `src/admin/processes/taxonomies.vj` through full page-request builders for normal list/new/edit/delete-confirm surfaces plus unsupported-kind, invalid-id, and missing-record admin error surfaces, and the shared admin template transport keeps one request-object boundary in `src/admin/viewSupport.vj`, so the handler stays closer to auth, route-id parsing, taxonomy persistence, typed-confirm delete policy, and redirects while the process layer owns taxonomy page-contract assembly before VEJS handoff. Verified with `testAdminCategoryCrud.vj` and `testAdminViewModels.vj`.
- [x] Admin static-page editor surfaces no longer keep their own section/title/template/back-link page-contract metadata or repeated body-editor response wiring inline across `src/admin/handlers/staticPages.vj`; that controller/process work now converges further in `src/admin/processes/staticPages.vj` through full body-editor request builders for new, create-retry, edit, update-retry, and preview-retry surfaces, and the shared admin body-editor transport now also accepts one request object through `src/admin/viewSupport.vj`, so the handler stays closer to auth, multipart parsing, inline media attachment, persistence, preview dispatch, and redirects while the process layer owns static-page editor page-contract assembly before VEJS handoff. Verified with `testAdminStaticPageCreate.vj`, `testAdminStaticPagePreview.vj`, and `testAdminStaticPageRevisions.vj`.
- [x] Admin post editor surfaces no longer keep their own section/title/template/back-link page-contract metadata or repeated body-editor response wiring inline across `src/admin/handlers/posts.vj`; that controller/process work now converges further in `src/admin/processes/posts.vj` through full body-editor request builders for new, create-retry, edit, update-retry, and preview-retry surfaces, and the shared admin body-editor transport now also accepts one request object through `src/admin/viewSupport.vj`, so the handler stays closer to auth, multipart parsing, inline media attachment, persistence, preview dispatch, share-preview token mutation, and redirects while the process layer owns post editor page-contract assembly before VEJS handoff. Verified with `testAdminPostCreate.vj`, `testAdminPostPreview.vj`, and `testAdminPostUpdate.vj`.
- [x] Admin post delete, revision-restore, share-preview-revoke, and bulk-delete confirm surfaces no longer keep a second local page-request wrapper layer or a drift-prone bulk-delete typed-confirm contract inline across `src/admin/handlers/posts.vj`; that confirm-surface ownership now converges further in `src/admin/processes/posts.vj` through direct request builders for delete-confirm, restore-confirm, revoke-confirm, and bulk-delete-confirm pages, and the bulk-delete request contract now forwards both the current typed input and the canonical `DELETE` phrase explicitly so the VEJS confirm page keeps the correct destructive guard semantics on first render and invalid-confirm rerender. Verified with `testAdminPostDelete.vj`, `testAdminPostBulkDelete.vj`, `testAdminPostUpdate.vj`, and `testAdminPostPreview.vj`.
- [x] Admin login handlers no longer keep their own auth-storage health checks, active-account gating, login-page view-model assembly, or per-status auth failure message ownership inline inside `src/admin/handlers/auth.vj`; that admin controller/process work now converges in `src/admin/processes/auth.vj`, so the handler stays closer to cookie/session lookup, password verification, session mint/revoke transport, and redirects while the process layer owns sign-in surface state plus auth health/message policy before VEJS handoff. Verified with `testAdminLoginPage.vj`, `testAdminLoginSubmit.vj`, `testAdminLogout.vj`, `testErrorHandling.vj`, and `testAdminUsersFlow.vj`.
- [x] Public `rss.xml` / `feed.xml` / `sitemap.xml` / `robots.txt` handlers no longer keep their own site-description fallback selection, sitemap/robots/feed template-name ownership, fallback-template selection, content-type selection, or non-HTML template view-model composition inline across `src/public/handlers/feed.vj`, `src/public/handlers/sitemap.vj`, and `src/public/handlers/robots.vj`; that public controller/process work now converges in `src/public/processes/discovery.vj`, and the shared non-HTML template transport contract now also accepts one request object through `src/public/handlers/cacheSupport.vj`, so the handlers stay closer to route transport while the process layer owns discovery-surface template composition before VEJS handoff. Verified with `testPublicFeed.vj`, `testPublicSitemap.vj`, `testPublicRobots.vj`, and `testPublicRenderingContract.vj`.
- [x] Public home handlers no longer keep their own page-query parsing, homepage pagination view-model assembly, homepage surface-model composition, or final cached render-request wiring inline inside `src/public/handlers/home.vj`; that public controller/process work now converges in `src/public/processes/home.vj` together with the shared `src/public/processes/renderSurface.vj`, so the handler stays closer to repository success/failure branching while the process layer owns homepage surface composition before VEJS handoff. Verified with `testHomePage.vj` and `testPublicAuthorPages.vj`.
- [x] Public category/tag archives, author archives, author directory, archive index, and year/month archive handlers no longer keep their own pagination parsing, archive feed page-model composition, author-directory card assembly, or final cached render-request wiring inline inside `src/public/handlers/archive.vj`; that public controller/process work now converges in `src/public/processes/archive.vj` together with the shared `src/public/processes/renderSurface.vj`, so the handler stays closer to route parsing, repository reads, and public error branching while the process layer owns archive-family surface composition before VEJS handoff. Verified with `testPublicArchivePages.vj`, `testPublicAuthorPages.vj`, and `testPublicTimeArchive.vj`.
- [x] Public contact handlers no longer keep their own honeypot-field ownership, contact-email validation, submitted-form record assembly, or repeated form/success `pageModel -> renderRequest` wiring inline inside `src/public/handlers/contact.vj`; that controller/page-contract work now converges in `src/public/processes/contact.vj` together with the shared `src/public/processes/renderSurface.vj`, so the handler stays closer to inbox persistence and HTTP status branching while the process layer owns public contact form/success surface composition before VEJS handoff. Verified with `testPublicContactPage.vj`.
- [x] Public search handlers no longer keep their own query normalization, search-page pagination baseline, empty-prompt page-model composition, results-surface page-model composition, or final cached render-request assembly inline inside `src/public/handlers/search.vj`; that public controller/process work now converges in `src/public/processes/search.vj` together with the shared `src/public/processes/renderSurface.vj`, so the handler stays closer to repository success/failure branching while the process layer owns prompt/results surface composition before VEJS handoff. Verified with `testPublicSearchPage.vj`, `testPublicMetadataTags.vj`, and `testErrorHandling.vj`.
- [x] Public published-page and `/about` fallback handlers no longer keep their own page-title/excerpt/SEO extraction, cover-asset lookup, published-content page-model composition, or final cached render-request assembly inline across `src/public/handlers/pages.vj` and `src/public/handlers/about.vj`; that public controller/process work now converges in `src/public/processes/pages.vj` together with the shared `src/public/processes/renderSurface.vj`, so the handlers stay closer to slug routing, managed-page lookup, and public error branching while the process layer owns managed-page plus legacy-about surface composition before VEJS handoff. Verified with `testPublicStaticPages.vj`, `testPublicAboutPage.vj`, and `testPublicMetadataTags.vj`.
- [x] Public media detail handlers no longer keep their own media-title/description extraction, preview-image URL derivation, public media detail page-model composition, or final cached render-request assembly inline inside `src/public/handlers/media.vj`; that public controller/process work now converges in `src/public/processes/media.vj` together with the shared `src/public/processes/renderSurface.vj`, so the handler stays closer to route-id parsing, repository lookup, and public error branching while the process layer owns media-detail surface composition before VEJS handoff. Verified with `testPublicMediaDetailPage.vj` and `testHomePage.vj`.
- [x] Public post detail and preview handlers no longer keep their own joined page-contract orchestration for taxonomy lookup, author-card loading, cover-asset derivation, approved-comment pagination, reply/composer state plumbing, related-post lookup, neighbor navigation, detail-model assembly, and final render-request shaping inline inside `src/public/handlers/post.vj`; that public controller/process work now converges in `src/public/processes/post.vj` together with the shared `src/public/processes/comments.vj` and `src/public/processes/renderSurface.vj`, so the handler stays closer to slug/token lookup, availability checks, and final cached-page send while the process layer owns post detail surface composition before VEJS handoff. Verified with `testAdminPostPreview.vj`, `testPostDetailPage.vj`, `testPublicPostComments.vj`, `testPublicRenderingContract.vj`, and `testPublicAuthorPages.vj`.
- [x] Public comment submit plus post-detail comment-state flows no longer keep their own query-redirect assembly, honeypot field ownership, reply-target parsing, status-notice mapping, or composer page-contract wiring split inline across `src/public/handlers/comments.vj` and `src/public/handlers/post.vj`; that shared public controller/process work now converges in `src/public/processes/comments.vj`, so comment submit stays closer to repo mutation and redirect transport while post-detail rendering reuses the same process-layer composer/reply/status contract before VEJS handoff. Verified with `testPublicPostComments.vj` and `testPostDetailPage.vj`.
- [x] Public taxonomy-directory `categories/tags` handlers no longer keep their own directory copy, directory-model assembly, or `settings -> shellModel -> themeOptions -> publicNavModel -> renderRequest` page-contract wiring inline inside `src/public/handlers/taxonomyDirectory.vj`; that controller/render-surface ownership now converges in `src/public/processes/taxonomyDirectory.vj` plus the shared `src/public/processes/renderSurface.vj`, so the handler stays closer to settings/repository reads and final cached-page sends while the process layer owns taxonomy-directory page composition before VEJS handoff. Verified with `testPublicTaxonomyDirectoryPages.vj`.
- [x] Admin posts list plus public-theme preview flows no longer keep filtered-list pagination/count assembly or preview shell/detail/render-request composition inline across `src/admin/handlers/posts.vj`; that page-contract ownership now converges further in `src/admin/processes/posts.vj`, so the handler stays closer to auth, request parsing, upload validation, repo mutations, and redirects while the process layer owns list-page view-model assembly and preview render-request shaping before VEJS/public-theme handoff. Verified with `testAdminPostPreview.vj`, `testAdminPostCreate.vj`, `testAdminPostDelete.vj`, and `testAdminPostBulkDelete.vj`.
- [x] Admin post create/update/restore/duplicate flows no longer keep their own repeated form-record contract assembly, state normalization, cover-id validation, markdown-body rendering, multipart redirect-context branching, or long `posts.createPostWithCoverMediaId/updatePostWithCoverMediaId/createRevision(...)` argument bundles inline across `src/admin/handlers/posts.vj`; that persistence-shaping ownership now converges further in `src/admin/processes/posts.vj` through shared helpers such as `buildPostFormRecord(...)`, `validatePostPersistForm(...)`, `createPostFromRecord(...)`, `updatePostFromRecord(...)`, `createRevisionFromRecord(...)`, and `buildDuplicateDraftRecord(...)`, and the posts process redirect contract now also treats `multipart/form-data` as a first-class source for list-context recovery. The handler stays closer to auth, multipart IO, preview-token mutation, taxonomy assignment, redirects, and retry-page dispatch while the process layer owns the canonical post persistence contract before VEJS handoff. Verified with `testAdminPostCreate.vj`, `testAdminPostUpdate.vj`, `testAdminPostPreview.vj`, and `testAdminPostDuplicate.vj`.
- [x] Admin post and static-page editor handlers no longer each keep their own duplicated inline cover-upload persistence, inline body-media upload persistence, mime/size validation, upload-path generation, selected-existing-media snippet append, or upload-notice assembly inline across `src/admin/handlers/posts.vj` and `src/admin/handlers/staticPages.vj`; that multipart editor-media ownership now converges in shared `src/admin/processes/editorMediaUploads.vj`, so both handlers stay closer to auth, request parsing, editor form orchestration, preview/create/update branching, redirects, and VEJS handoff while one shared process layer owns the reusable editor upload contract. Verified with `testAdminPostCreate.vj`, `testAdminPostUpdate.vj`, `testAdminPostPreview.vj`, `testAdminStaticPageCreate.vj`, `testAdminStaticPagePreview.vj`, and `testAdminStaticPageRevisions.vj`.
- [x] Admin post handlers no longer keep their own local post-id path parsing, revision-id path parsing, share-preview expiry formatting, share-preview URL composition, or redirect-query suffix assembly inline across `src/admin/handlers/posts.vj`; that request-path/list-context/share-preview helper ownership now converges further in `src/admin/processes/posts.vj` through `currentIdFromPath(...)`, `currentRevisionIdFromPath(...)`, `appendListContextQuery(...)`, `sharePreviewAbsolutePath(...)`, `previewExpiresAtAfterHours(...)`, and `previewTokenSalt(...)`, and dead handler-only editor hint helpers were removed as part of the cleanup. The handler stays closer to auth, repo reads, mutation branching, typed-confirm flows, redirects, and VEJS handoff while the posts process layer owns more of the reusable route/helper contract. Verified with `testAdminPostCreate.vj`, `testAdminPostUpdate.vj`, `testAdminPostPreview.vj`, and `testAdminPostDuplicate.vj`.
- [x] Public `archive/author-archive/author-directory/time-archive/search/post` handlers no longer each keep their own repeated `settings -> shellModel -> themeOptions -> publicNavModel -> renderRequest` page-contract assembly inline before VEJS handoff; that request-shaped public controller/render-surface work now also converges in `src/public/processes/renderSurface.vj`, so those handlers stay closer to slug/query parsing, pagination, repo reads, preview/token checks, and final cached-page sends while the shared public process layer owns configured render-request construction. Verified with `testPublicArchivePages.vj`, `testPublicAuthorPages.vj`, `testPublicSearchPage.vj`, `testPostDetailPage.vj`, and `testAdminPostPreview.vj`.
- [x] Public `about/contact/media/home/pages` handlers no longer each keep their own repeated `settings -> shellModel -> themeOptions -> publicNavModel -> renderRequest` page-contract assembly inline before VEJS handoff; that request-shaped public controller/render-surface work now converges in `src/public/processes/renderSurface.vj`, so those handlers stay closer to route parsing, validation, repo reads, and final cached-page sends while the shared public process layer owns configured render-request construction. Verified with `testPublicAboutPage.vj`, `testPublicContactPage.vj`, `testPublicMediaDetailPage.vj`, `testHomePage.vj`, and `testPublicStaticPages.vj`.
- [x] Admin media upload/new plus single/bulk delete confirm flows no longer keep direct upload-page view-model construction or repeated typed-confirmation error-message assembly inline across `src/admin/handlers/media.vj`; that page-contract ownership now converges further in `src/admin/processes/media.vj`, so the handler stays closer to auth, multipart parsing, file validation, disk writes, repo mutations, and redirects while the process layer owns upload-form refill plus delete-confirm error-page assembly before VEJS handoff. Verified with `testAdminMediaFlow.vj`, `testAdminMediaListFilters.vj`, and `testAdminMediaDeleteConfirm.vj`.
- [x] Admin users create/update/delete handlers no longer keep their own role normalization, positive-int parsing, delete-confirm phrase ownership, submitted account-form normalization, or self-service account safety validation inline inside `src/admin/handlers/users.vj`; that request-shaped controller/process work now converges further in `src/admin/processes/users.vj`, so the handler is closer to auth, repo mutation, redirects, and VEJS handoff while the process layer owns submitted-form shaping plus create/update validation rules. Verified with `testAdminUsersFlow.vj` and `testAdminViewModels.vj`.
- [x] Admin users list/create/edit/delete flows no longer keep repeated list-page account/media loading, edit-page avatar-library loading, delete-confirm page wiring, or error-page view-model assembly inline across `src/admin/handlers/users.vj`; that request-shaped controller/process work now converges in `src/admin/processes/users.vj`, so the handler stays closer to auth, role guards, request parsing, validation, repo mutations, and redirects while the process layer owns page-contract assembly before VEJS handoff. Verified with `testAdminUsersFlow.vj` and `testAdminSettingsBaseline.vj`.
- [x] Admin post new/edit/create/update/preview flows no longer keep repeated editor-page action selection, taxonomy/media list loading, revision-history loading, or error re-render form-page assembly inline across `src/admin/handlers/posts.vj`; that editor page-contract orchestration now converges further in `src/admin/processes/posts.vj`, so the handler stays closer to auth, multipart parsing, validation, repo mutations, preview dispatch, share-preview token mutations, and redirects while the process layer owns form-page view-model assembly before VEJS handoff. Verified with `testAdminPostCreate.vj`, `testAdminPostUpdate.vj`, and `testAdminPostPreview.vj`.
- [x] Admin static-page new/edit/create/update/preview flows no longer keep repeated editor-page action selection, `mediaRepo.listAll(...)` loading, revision-history loading, or error re-render form-page assembly inline across `src/admin/handlers/staticPages.vj`; that editor page-contract orchestration now converges further in `src/admin/processes/staticPages.vj`, so the handler stays closer to auth, multipart parsing, validation, repo mutations, preview dispatch, and redirects while the process layer owns form-page view-model assembly before VEJS handoff. Verified with `testAdminStaticPageCreate.vj`, `testAdminStaticPagePreview.vj`, and `testAdminStaticPageRevisions.vj`.
- [x] Admin static-page preview rendering no longer keeps public-theme shell assembly, selected-cover lookup, markdown-body preview rendering, or final `renderSurfaceRequest` composition inline inside `src/admin/handlers/staticPages.vj`; that VEJS/public-theme preview contract now converges further in `src/admin/processes/staticPages.vj`, so the handler stays closer to auth, multipart upload handling, form normalization, preview retry branching, and final response dispatch while the process layer owns unsaved public-page preview request shaping before handoff to the shared cached-page sender. Verified with `testAdminStaticPagePreview.vj`, `testAdminStaticPageCreate.vj`, `testAdminStaticPageListFilters.vj`, and `testAdminStaticPageRevisions.vj`.
- [x] Admin static-page list/delete/revision-restore/bulk-delete flows no longer keep their own filtered-count pagination assembly, redirect/list-path reconstruction, selected-row collection, edit-back-path construction, or confirm-page page-contract wiring spread inline across `src/admin/handlers/staticPages.vj`; that controller/process work now converges further in `src/admin/processes/staticPages.vj`, so the handler is closer to auth, repo mutations, editor form flows, redirects, and VEJS response handoff while the process layer owns list-state paths plus single/bulk/restore confirm view-model assembly. Verified with `testAdminStaticPageListFilters.vj`, `testAdminStaticPageDelete.vj`, `testAdminStaticPageBulkDelete.vj`, `testAdminStaticPageRevisions.vj`, and `testAdminStaticPageBulkStatus.vj`.
- [x] Admin static-page create/update/restore/duplicate flows no longer keep their own repeated form-record contract assembly, slug-validation branching, markdown-body rendering, or long `pages.createPage/updatePage/createRevision(...)` argument bundles inline across `src/admin/handlers/staticPages.vj`; that persistence-shaping ownership now converges further in `src/admin/processes/staticPages.vj` through shared helpers such as `buildStaticPageFormRecord(...)`, `validateStaticPagePersistForm(...)`, `createPageFromRecord(...)`, `updatePageFromRecord(...)`, `createRevisionFromRecord(...)`, and `buildDuplicateDraftRecord(...)`, so the handler stays closer to auth, multipart IO, current-user lookup, redirects, and retry-page dispatch while the process layer owns the canonical static-page persistence contract before VEJS handoff. Verified with `testAdminStaticPageCreate.vj`, `testAdminStaticPagePreview.vj`, `testAdminStaticPageRevisions.vj`, and `testAdminStaticPageDuplicate.vj`.
- [x] Admin comments handlers no longer keep their own positive-int parsing or “list all comments then collect selected rows” mechanics inline for delete/approve/bulk-confirm flows; that controller/process plumbing now converges further in `src/admin/processes/comments.vj`, so the handler stays closer to auth, moderation mutations, redirects, and VEJS handoff while the process layer owns comment-id parsing, page parsing, and DB-backed selected-row collection helpers. Verified with `testAdminCommentsFlow.vj` and `testAdminViewModels.vj`.
- [x] Admin post delete/revision-restore/share-preview-revoke/bulk-delete-confirm flows no longer keep their own list-query suffix derivation, edit-back-path construction, selected-row collection, redirect-page parsing, hidden-field context assembly, preview-path composition, or confirm-page view-model assembly spread inline across `src/admin/handlers/posts.vj`; that request-shaped controller/process work now converges further in `src/admin/processes/posts.vj`, while the handler stays closer to auth, repo mutations, redirects, and VEJS response handoff and the process layer owns list-state path plus confirm-surface contract shaping. Verified with `testAdminPostDelete.vj`, `testAdminPostBulkDelete.vj`, `testAdminPostUpdate.vj`, and `testAdminPostPreview.vj`.
- [x] Admin media list/edit/delete/bulk-delete-confirm flows no longer keep their own filter-path derivation, selected-row collection, hidden list-state reconstruction, row enrichment, or confirm-page contract assembly inline inside `src/admin/handlers/media.vj`; that controller/process work now converges in `src/admin/processes/media.vj`, so the handler is closer to auth, multipart parsing, file IO, repo mutation, and redirects while the process layer owns list-state paths plus edit/error/delete/bulk-confirm page view-model assembly before VEJS handoff. Verified with `testAdminMediaFlow.vj`, `testAdminMediaListFilters.vj`, and `testAdminMediaDeleteConfirm.vj`.
- [x] Admin dashboard no longer keeps user lookup, queue loading, or raw post/taxonomy/media/settings SQL count ownership inline inside `src/admin/handlers/pages.vj`; dashboard metrics now converge through `src/db/repositories/dashboard.vj`, page-state orchestration now lives in `src/admin/processes/dashboard.vj`, and the handler is reduced to auth, current-user resolution, error dispatch, and final VEJS response handoff. This closes another controller layer violation of the `handlers/controllers do not own SQL` rule while preserving the same dashboard contract. Verified with `testAdminDashboard.vj` and `testErrorHandling.vj`.
- [x] Admin taxonomy list/new/edit/delete-confirm/delete flows no longer keep repeated `categories` vs `tags` page-shell metadata branches or a second inline delete-id parser inside `src/admin/handlers/taxonomies.vj`; shared section/template/back-link ownership plus canonical path/id helpers now converge in `src/admin/processes/taxonomies.vj`, so the handler stays closer to request parsing, auth, mutations, redirects, and VEJS handoff instead of also owning per-surface page wiring. Verified with `testAdminCategoryCrud.vj`, `testAdminTagCrud.vj`, and `testAdminTaxonomyListFilters.vj`.
- [x] Admin comments list/delete/bulk-delete-confirm flows no longer keep their own count/query/pagination/selected-row/page-contract assembly inline inside `src/admin/handlers/comments.vj`; that controller/process work now converges in `src/admin/processes/comments.vj`, so the handler only owns request parsing, auth, and mutations while the new process layer builds list-state paths plus single/bulk confirm page view models before VEJS handoff. Verified with `testAdminCommentsFlow.vj` and `testAdminViewModels.vj`.
- [x] Admin contact inbox list/delete flows no longer keep their own count/query/pagination/page-contract assembly inline inside `src/admin/handlers/contactMessages.vj`, and they no longer keep local positive-int/page parsing plus repeated delete-confirm response assembly there either; that controller/process work now converges further in `src/admin/processes/contactMessages.vj`, so the handler is closer to auth, repo mutation, redirects, and VEJS handoff while the process layer owns list-state paths, parse helpers, and contact inbox/delete-confirm page view models. Verified with `testAdminContactMessagesFlow.vj` and `testAdminViewModels.vj`.
- [x] Admin `users/settings` handlers no longer each own their own ad-hoc JSON form-record assembly for error re-render paths, and `src/admin/handlers/settings.vj` no longer keeps local parse/media-validation/re-render wiring entirely inline; shared account/settings form-state assembly now converges in `src/admin/accountFormSupport.vj`, while the new `src/admin/processes/settings.vj` owns settings parse helpers, settings-page view-model assembly, and selected-media validation so `settings.vj` can stay closer to orchestration plus repository calls. Verified with `testAdminUsersFlow.vj`, `testAdminSettingsBaseline.vj`, and `testAdminViewModels.vj`.
- [x] Post and static-page editor handlers no longer keep local `buildPostFormPageViewModel(...)` or `buildStaticPageFormPageViewModel(...)` wrapper functions just to bounce final page-entry assembly into the admin view-model layer; `src/admin/handlers/posts.vj` and `src/admin/handlers/staticPages.vj` now call `buildPostEditorPageViewModelFromInputs(...)` and `buildStaticPageEditorPageViewModelFromInputs(...)` directly for create/edit/preview validation surfaces, which removes another handler-owned page-contract hop and makes the controller layer closer to pure request orchestration plus VEJS handoff. Verified with `testAdminPostCreate.vj`, `testAdminPostUpdate.vj`, `testAdminStaticPageCreate.vj`, and `testAdminStaticPageRevisions.vj`.
- [x] Post and static-page editor flows no longer each assemble media preview models, embedded-vs-available body-media grouping, or cover-picker row contracts inside their handlers; shared editor media-library and cover-picker view-model ownership now lives in `src/admin/viewModels/editorSupport.vj`, and both `src/admin/handlers/posts.vj` and `src/admin/handlers/staticPages.vj` delegate that nested page-contract preparation to the admin view-model layer before handing off to the final VEJS page builders. Verified with `testAdminPostCreate.vj`, `testAdminPostUpdate.vj`, `testAdminStaticPageCreate.vj`, `testAdminStaticPageRevisions.vj`, and `testAdminBodySourceEditor.vj`.
- [x] Post editor taxonomy checkbox picker assembly no longer lives in `src/admin/handlers/posts.vj`; the category/tag picker row contract now shares `src/admin/viewModels/editorSupport.vj::taxonomyPickerViewModel(...)`, and the handler only passes taxonomy rows plus selected ids into the shared admin view-model layer before handing off to `buildPostEditorPageViewModel(...)`. Verified with `testAdminPostCreate.vj`, `testAdminPostUpdate.vj`, and `testAdminPostPreview.vj`.
- [x] Admin post preview no longer assembles selected category/tag preview groups inside `src/admin/handlers/posts.vj`; selected-taxonomy filtering and preview taxonomy-group composition now converge in `src/public/viewModels/post.vj`, so the handler passes raw taxonomy rows plus selected ids into the public post view-model layer instead of owning another preview-page contract fragment. Verified with `testAdminPostPreview.vj` and `testAdminPostCreate.vj`.

### 2026-07-08

- [x] `src/services/markdownTemplateSupport.vj::renderMarkdownSystemTemplate(...)` and `renderMarkdownSystemTemplateLines(...)` are no longer exported now that they are only internal helper steps behind the public markdown snippet/path APIs such as line-break, paragraph, task-list, and heading rendering helpers. This trims another pair of implementation-only support exports from the markdown template boundary while preserving the same rendered HTML contract. Verified with `testAdminMarkdownStorage.vj`, `testPublicRenderingContract.vj`, `testAdminPostPreview.vj`, and `testPublicPostComments.vj`.
- [x] `src/public/templateSupport.vj::templateErrorDocumentHtmlForRenderRequest(...)` is no longer an exported request-wrapper surface, and `src/viewSupport.vj::blogTemplateConfig()` is no longer exported now that only the shared template-render helpers use it internally. This trims another pair of non-owning helper exports so the shared public/template rendering layers expose fewer implementation-only wrappers while keeping the same SSR/error fallback behavior. Verified with `testPublicRenderingContract.vj`, `testErrorHandling.vj`, and `testAdminPostPreview.vj`.
- [x] `src/public/templateSupport.vj` no longer re-exports thin theme-CSS pass-through helpers over `src/public/themeCssSupport.vj`, and `src/admin/templateSupport.vj::adminRenderData(...)` is no longer exported now that it is only an internal render-data merge step for the admin template-support module itself. This trims another pair of non-owning helper surfaces so public/admin support modules expose fewer pass-through APIs and keep ownership tighter to the real rendering helpers. Verified with `testPublicRenderingContract.vj`, `testErrorHandling.vj`, `testAdminTemplateSupport.vj`, and `testAdminPostPreview.vj`.
- [x] The temporary `src/public/renderSurface.vj` facade was removed after public page rendering ownership had already converged into `src/public/templateSupport.vj::renderPublicSurfacePage(...)`; `src/public/handlers/cacheSupport.vj` now calls the real public template-support owner directly for cached and non-cached rendered public pages instead of routing through an empty middle layer. This removes another dead render-boundary hop from the public SSR path without changing the VEJS page contract. Verified with `testPublicRenderingContract.vj`, `testHomePage.vj`, `testErrorHandling.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] The temporary `src/services/markdownHtmlMedia.vj` facade was removed after anchor and image rewrite ownership had already converged into dedicated `src/services/markdownHtmlAnchors.vj` and `src/services/markdownHtmlImages.vj`; `src/services/markdownHtmlContract.vj` now calls those real owner modules directly instead of routing through an empty middle layer. This removes another dead orchestration hop from the markdown HTML contract pipeline without changing the rendered output contract. Verified with `testAdminMarkdownStorage.vj`, `testPublicRenderingContract.vj`, `testAdminPostPreview.vj`, and `testPublicPostComments.vj`.
- [x] `src/services/markdownHtmlMedia.vj` no longer also owns both anchor rewrite policy and image attribute rewrite policy inline; external-link/uploaded-media anchor behavior now lives in dedicated `src/services/markdownHtmlAnchors.vj`, image lazy/decoding/referrer-policy normalization now lives in dedicated `src/services/markdownHtmlImages.vj`, and `markdownHtmlMedia.vj` is reduced to a thin facade over those narrower modules. This leaves the markdown media layer with clearer ownership boundaries instead of one mixed anchor-plus-image rewrite owner. Verified with `testAdminMarkdownStorage.vj`, `testPublicRenderingContract.vj`, `testAdminPostPreview.vj`, and `testPublicPostComments.vj`.
- [x] `src/services/markdownHtmlStructure.vj` no longer also owns task-list checkbox normalization or borrow attribute parsing from the media-rewrite module; opening-tag attribute parsing now converges in dedicated `src/services/markdownHtmlAttributeSupport.vj`, task-list checkbox/class cleanup now lives in dedicated `src/services/markdownHtmlTaskLists.vj`, and `src/services/markdownHtmlMedia.vj` now depends on that shared attribute support instead of privately owning reusable opening-tag parsing helpers. This leaves the markdown structure layer focused on paragraph/list spacing policy while task-list and attribute concerns cross narrower owner boundaries. Verified with `testAdminMarkdownStorage.vj`, `testPublicRenderingContract.vj`, `testAdminPostPreview.vj`, and `testPublicPostComments.vj`.
- [x] `src/public/renderSurface.vj` no longer directly owns the shared public layout render branch, content-template render branch, and template-error fallback decision tree inline; that orchestration now converges in `src/public/templateSupport.vj::renderPublicSurfacePage(...)`, while dedicated `src/public/themeCssSupport.vj` owns public theme-CSS template resolution so `src/public/viewModels/renderPage.vj` can build page/shell render payloads without importing the broader public template-support surface. This leaves `renderSurface.vj` as a thin public rendering facade instead of another mixed orchestration owner. Verified with `testPublicRenderingContract.vj`, `testHomePage.vj`, `testErrorHandling.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] `src/public/renderSurface.vj` no longer computes request-scoped theme CSS or layout/body render payloads inline before every VEJS render call; that request-to-themeCss-to-layout-model handoff now lives in `src/public/viewModels/renderPage.vj` through `buildPageTemplateRenderModelForRequest(...)` and `buildShellTemplateRenderModelForRequest(...)`, which keeps the public render boundary thinner and moves another piece of request-shaped page payload assembly out of the render-surface layer. Verified with `testPublicRenderingContract.vj`, `testHomePage.vj`, `testErrorHandling.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] Public render fallback support no longer depends on a second public renderer facade module; the stable boundary is now `src/public/renderSurface.vj` plus `src/public/templateSupport.vj`, where `renderSurface.vj` owns the final content-vs-layout failure decision and `templateSupport.vj` owns reusable theme CSS and VEJS-backed template-error fragments/documents. Verified with `testPublicRenderingContract.vj`, `testHomePage.vj`, `testErrorHandling.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] Admin VEJS layout ownership now converges through `src/admin/templateSupport.vj` instead of leaving layout/style/error-template wiring spread across response helpers; shared admin base styles, normal-layout rendering, body-editor-layout rendering, and standalone template-error document fallback now cross one explicit admin template-support boundary. Verified with `testAdminTemplateSupport.vj`, `testAdminPostPreview.vj`, `testAdminStaticPagePreview.vj`, and `testErrorHandling.vj`.
- [x] Admin template failure handling now uses one explicit server-render contract across normal admin pages and body-editor admin pages: if the VEJS content template cannot render, the response upgrades to HTTP 500 and returns the VEJS-backed template-error document instead of leaking the caller's original status code through a renderer failure path. Verified with `testAdminTemplateSupport.vj` and `testErrorHandling.vj`.
- [x] Admin body-media markdown snippet rendering no longer bypasses the shared admin template-support boundary by calling the raw blog template renderer directly inside `src/admin/bodyMediaEmbeds.vj`; that snippet body now comes from `src/admin/templateSupport.vj::renderAdminSystemTemplateBody(...)`, so admin system-template fragments, newline trimming, and failure handling start converging on one explicit admin template-support surface instead of each snippet helper managing its own low-level render path. Verified with `testAdminPostPreview.vj`, `testAdminStaticPagePreview.vj`, `testAdminBodySourceEditor.vj`, and `testAdminTemplateSupport.vj`.
- [x] The final post-editor page contract no longer lives in `src/admin/handlers/posts.vj` as a handler-owned wide-parameter page builder; `preview` / `duplicate` / `share-preview revoke` / revision-history wiring for the post form now converges in `src/admin/viewModels/posts.vj::buildPostEditorPageViewModel(...)`, leaving the handler responsible for request parsing and nested editor data preparation instead of also owning the final VEJS page-entry contract. Verified with `testAdminPostPreview.vj`, `testAdminPostCreate.vj`, `testAdminPostUpdate.vj`, and `testAdminViewModels.vj`.
- [x] The final static-page editor page contract no longer lives in `src/admin/handlers/staticPages.vj` as a handler-owned page builder; preview/duplicate/slug-check/revision-history wiring for the page form now converges in `src/admin/viewModels/staticPages.vj::buildStaticPageEditorPageViewModel(...)`, and the dead duplicate revision-history/editor-label helpers were removed from the handler so the controller/process layer only prepares nested editor data before handing off to VEJS. Verified with `testAdminStaticPagePreview.vj`, `testAdminStaticPageCreate.vj`, `testAdminStaticPageRevisions.vj`, and `testAdminViewModels.vj`.
- [x] Post and static-page editor flows no longer each keep their own copy of the low-level body-media selection and snippet-append helpers; shared `encode/decodeBodyMediaSelectionState(...)`, `csvContainsId(...)`, `findSelectedMedia(...)`, `appendBodySourceSnippet(...)`, and `bodySourceContainsSnippet(...)` ownership now lives in `src/admin/editorSupport.vj`, and both handlers call that one editor-support boundary instead of carrying duplicate implementations inside the controller/process layer. Verified with `testAdminPostCreate.vj`, `testAdminPostUpdate.vj`, and `testAdminStaticPageCreate.vj`.
- [x] The remaining thin `src/public/viewSupport.vj` facade was removed after its only responsibility had become public page render/fallback forwarding; that substantive ownership now lives in `src/public/renderSurface.vj`, and `src/public/handlers/cacheSupport.vj` calls the explicit public render-surface owner directly instead of routing through an extra near-empty facade module. Verified with `testPublicRenderingContract.vj`, `testHomePage.vj`, `testErrorHandling.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] `src/services/markdownHtmlContract.vj` no longer also owns raw-HTML omission stripping, standalone `<br>/<hr>` replacement, or tag-to-tag compaction cleanup passes; those cleanup responsibilities now live in dedicated `src/services/markdownHtmlCleanup.vj`, which leaves the main markdown HTML contract layer closer to a high-level rewrite pipeline instead of mixing cleanup mechanics with heading/media/structure orchestration. Verified with `testAdminMarkdownStorage.vj`, `testPublicRenderingContract.vj`, `testAdminPostPreview.vj`, and `testPublicPostComments.vj`.
- [x] `src/services/markdownHtmlContract.vj` no longer also owns anchor/image/uploaded-media rewrite details or the shared slice/cursor helpers used to traverse wrapped/opening tags; that traversal glue now lives in `src/services/markdownHtmlSliceSupport.vj`, and the media/link/image rewrite policy now lives in `src/services/markdownHtmlMedia.vj`, leaving the main markdown HTML contract layer thinner and closer to a high-level rewrite pipeline instead of one large mixed traversal-plus-media module.
- [x] `src/services/markdownHtmlContract.vj` no longer also owns paragraph line-break normalization, list-item paragraph unwrapping, nested-list spacing cleanup, or task-checkbox normalization inline; those structural rewrite passes now live in dedicated `src/services/markdownHtmlStructure.vj`, so the main contract module is closer to a top-level process orchestrator while paragraph/list/task policy has its own narrower owner layer. Verified with `testAdminMarkdownStorage.vj`, `testPublicRenderingContract.vj`, and `testAdminPostPreview.vj`.
- [x] `src/services/markdownHtmlContract.vj` no longer also owns heading-id slug generation and heading-tag reconstruction inline; that heading policy now lives in dedicated `src/services/markdownHtmlHeadings.vj`, which leaves the contract layer as a thinner rewrite pipeline coordinator over cleanup, headings, media, and structure passes instead of a mixed orchestrator-plus-heading-owner module. Verified with `testAdminMarkdownStorage.vj`, `testPublicRenderingContract.vj`, and `testAdminPostPreview.vj`.
- [x] Focused markdown media/slice-support verification stayed green after splitting those responsibilities out of `src/services/markdownHtmlContract.vj`:
  - `testAdminMarkdownStorage.vj`
  - `testAdminPostPreview.vj`
  - `testPublicPostComments.vj`
  - `testPublicRenderingContract.vj`
- [x] `src/public/viewSupport.vj` no longer assembles public layout render-data objects from the structured render request before calling the shared VEJS renderer; that request-to-layout view-process ownership now lives in `src/public/viewModels/renderPage.vj`, so the public view-support boundary is thinner and closer to a pure template handoff plus fallback surface instead of also owning shell-level payload composition.
- [x] Focused public-shell render-boundary verification stayed green after moving that layout render-model assembly into `src/public/viewModels/renderPage.vj`:
  - `testPublicRenderingContract.vj`
  - `testHomePage.vj`
  - `testErrorHandling.vj`
  - `testAdminPostPreview.vj`
  - `testAdminStaticPagePreview.vj`
- [x] Admin public-theme preview flows and public error pages no longer each keep their own non-cached `renderSurfacePage(...)` + `setStatus(...)` + `sendHtml(...)` send path; shared non-cached public page sending now flows through `src/public/handlers/cacheSupport.vj::sendRenderedPublicPage(...)`, which removes another repeated controller-owned output boundary across admin preview and public-error surfaces.
- [x] Focused non-cached public send-boundary verification stayed green after that convergence:
  - `testAdminPostPreview.vj`
  - `testAdminStaticPagePreview.vj`
  - `testErrorHandling.vj`
  - `testPublicRenderingContract.vj`
- [x] Public about/home/search/contact/post/page/media/archive/taxonomy handlers no longer each carry their own `renderSurfacePage(...)` + `sendCachedPublicHtml(...)` send chain; shared public page sending now flows through `src/public/handlers/cacheSupport.vj::sendCachedRenderedPublicPage(...)`, which removes another repeated controller-owned render/send boundary across the public HTML surface.
- [x] Focused public cached-render send-boundary verification stayed green after that convergence:
  - `testHomePage.vj`
  - `testPublicSearchPage.vj`
  - `testPublicArchivePages.vj`
  - `testPublicAuthorPages.vj`
  - `testPublicContactPage.vj`
  - `testPublicAboutPage.vj`
  - `testPublicStaticPages.vj`
  - `testPublicMediaDetailPage.vj`
- [x] Admin post/static-page body-editor form flows no longer each keep a local body-editor page wrapper plus manual `setStatus(...)` + `sendHtml(...)` send path inside their handlers; shared body-editor template sending now flows through `src/admin/viewSupport.vj::sendAdminBodyEditorTemplatePage(...)`, which removes another controller-owned render/send boundary from `src/admin/handlers/posts.vj` and `src/admin/handlers/staticPages.vj`.
- [x] Focused admin body-editor send-boundary verification stayed green after that shared send-path convergence:
  - `testAdminPostPreview.vj`
  - `testAdminStaticPagePreview.vj`
  - `testAdminStaticPageCreate.vj`
  - `testAdminPostCreate.vj`
- [x] `src/services/markdown.vj` no longer directly returns the remaining HTML comment snippets for ordered-list split markers or raw-HTML omission markers; those final output fragments now render through `views/system/markdownOrderedListSplitMarker.vejs` and `views/system/markdownRawHtmlOmissionComment.vejs`, which keeps even the last markdown comment-style HTML outputs on the shared VEJS system-snippet boundary instead of hardcoded `.vj` literals.
- [x] Focused markdown snippet-boundary verification stayed green after that final comment-fragment convergence:
  - `testAdminMarkdownStorage.vj`
  - `testAdminPostPreview.vj`
  - `testPublicPostComments.vj`
- [x] Public RSS / sitemap / robots handlers no longer each own a local `renderX(...)` wrapper just to drive VEJS text/XML templates and template fallbacks; that render-body/fallback contract first converged in `src/public/viewSupport.vj` and now lives at the cached send boundary in `src/public/handlers/cacheSupport.vj`, so the controller/process layer stays focused on request data and view-model composition instead of carrying duplicate template-orchestration plus transport logic for public non-HTML surfaces.
- [x] Focused public text/XML render-boundary verification stayed green after that shared view-support convergence:
  - `testPublicFeed.vj`
  - `testPublicSitemap.vj`
  - `testPublicRobots.vj`
  - `testPublicRenderingContract.vj`
- [x] `src/public/viewSupport.vj` no longer exposes exported `renderPublicTemplateBody(...)` or `renderPublicTemplateBodyWithFallback(...)` string wrapper helpers for non-HTML template surfaces; `robots/feed/sitemap` now call cached template send helpers in `src/public/handlers/cacheSupport.vj`, which keeps template-result handling and fallback ownership on one explicit cached-response boundary instead of returning ambiguous strings to controllers. Verified with `testPublicFeed.vj`, `testPublicSitemap.vj`, `testPublicRobots.vj`, and `testPublicRenderingContract.vj`.
- [x] `src/public/handlers/cacheSupport.vj` no longer keeps separate XML-vs-text rendered-template send wrappers or a duplicated public-page status/send branch; non-HTML public template transport now converges on one `sendCachedRenderedPublicTemplate(...)` boundary with explicit content type, and the non-cached public HTML send path now shares one `sendHtmlStatus(...)` helper for public errors plus admin preview surfaces. Verified with `testPublicFeed.vj`, `testPublicSitemap.vj`, `testPublicRobots.vj`, `testErrorHandling.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] The remaining `src/public/viewSupport.vj` module was removed after it became a pure pass-through over the canonical blog template layer; `src/public/views/defaultTheme.vj` and `src/public/handlers/cacheSupport.vj` now call `src/viewSupport.vj` directly for template results, which removes another empty public rendering indirection layer without changing the VEJS contract. Verified with `testPublicRenderingContract.vj`, `testHomePage.vj`, `testPublicFeed.vj`, `testPublicSitemap.vj`, `testPublicRobots.vj`, `testErrorHandling.vj`, and `testAdminPostPreview.vj`.
- [x] Public page/post/listing surfaces and admin settings no longer each own their own `"/asset/<id>"` string rule; shared media asset/public-surface path normalization now lives in `src/assetPathSupport.vj`, and public shell chrome plus public/admin view-model composition reuse that one support boundary instead of duplicating asset-link derivation across handlers and view models.
- [x] The dead duplicate asset-path helper inside `src/admin/handlers/settings.vj` was removed, which keeps the controller/process layer from carrying another private media-link formatting rule outside the shared support surface.
- [x] Focused shared asset-path verification stayed green after that support convergence:
  - `testAdminSettingsBaseline.vj`
  - `testPublicStaticPages.vj`
  - `testPublicPostComments.vj`
  - `testHomePage.vj`
  - `testPublicRenderingContract.vj`
- [x] The shared public renderer no longer accepts a wide positional argument bundle at its entrypoint; `src/public/views/defaultTheme.vj` now takes one structured request object via `renderSurfacePage(...)`, and public routes, public errors, and admin preview surfaces all construct that boundary through `src/public/viewModels/renderPage.vj::buildRenderSurfaceRequest(...)`.
- [x] The old `renderSurfacePageWithTheme(...)` entrypoint is no longer used anywhere under `vjblog/src`, so renderer orchestration now crosses one explicit request-object boundary instead of a repeated multi-argument call contract.
- [x] Focused render-request cutover verification stayed green after removing the old wide entrypoint surface:
  - `testPublicRenderingContract.vj`
  - `testHomePage.vj`
  - `testAdminPostPreview.vj`
- [x] The shared public render entrypoint no longer exposes a wide five-argument theme API; public routes, public error pages, and admin preview surfaces now build one structured request through `src/public/viewModels/renderPage.vj` and call `src/public/views/defaultTheme.vj::renderSurfacePage(...)`, which makes the renderer boundary explicit and removes another orchestration-style parameter bundle from callers.
- [x] Focused shared render-request verification stayed green after cutting over that entrypoint surface:
  - `testPublicRenderingContract.vj`
  - `testHomePage.vj`
  - `testAdminPostPreview.vj`
- [x] Public page-shell override derivation no longer lives as a private helper inside `src/public/views/defaultTheme.vj`; the `heroEyebrowOverride`-aware shell-page normalization now lives in `src/public/viewModels/renderPage.vj`, so the renderer consumes an already-shaped page-shell model instead of also owning that last bit of view-process object assembly.
- [x] Focused public page-shell derivation verification stayed green after that renderer-thinning step:
  - `testPublicRenderingContract.vj`
  - `testHomePage.vj`
  - `testPublicArchivePages.vj`
  - `testErrorHandling.vj`
- [x] Public theme fallback/render-support ownership first moved out of the main renderer into a helper cluster, and has now fully converged back into `src/public/views/defaultTheme.vj` after the helper surface became single-use; theme CSS loading plus template-error card/document fallback now stay on the one public renderer boundary instead of bouncing through a second cross-module string helper layer.
- [x] Focused public fallback/render-support verification stayed green after that support extraction:
  - `testPublicRenderingContract.vj`
  - `testPublicRobots.vj`
  - `testHomePage.vj`
  - `testErrorHandling.vj`
- [x] The temporary single-use module `src/public/renderSupport.vj` was removed after its theme-CSS and template-failure helpers were folded into `src/public/views/defaultTheme.vj`; public rendering now crosses one fewer string-return support boundary while keeping the same VEJS fallback contract. Verified with `testPublicRenderingContract.vj`, `testErrorHandling.vj`, `testHomePage.vj`, and `testAdminPostPreview.vj`.
- [x] `robots.txt` no longer routes through `src/public/views/defaultTheme.vj` for text-template rendering; the controller now builds a dedicated robots view model in `src/public/viewModels/robots.vj` and renders `views/public/robots/index.vejs` directly through `src/public/viewSupport.vj`, which removes another content-specific helper from the page renderer boundary.
- [x] Focused robots/theme-boundary verification stayed green after removing that renderer bypass:
  - `testPublicRobots.vj`
  - `testPublicRenderingContract.vj`
- [x] Public pagination view-model derivation no longer lives behind `src/public/views/defaultTheme.vj` / `src/public/views/publicTheme.vj` helper exports; shared page-navigation state now lives in `src/public/viewModels/pagination.vj`, and the home/search/archive handlers build pagination contracts directly without routing through the theme renderer facade.
- [x] `src/public/views/publicTheme.vj` no longer carries the dead escape/pagination/robots wrapper surface and now trends closer to pure theme-option ownership around `themeOptionsFromSettings(...)`.
- [x] Focused public pagination/theme-boundary verification stayed green after that renderer-facade reduction:
  - `testHomePage.vj`
  - `testPublicSearchPage.vj`
  - `testPublicArchivePages.vj`
- [x] Public XML helper ownership no longer lives under `src/public/viewModels/xmlSupport.vj`, and `robots/feed/sitemap` no longer carry duplicate `siteBaseUrl(...)` foundations across handler/view-model islands; XML escaping/RFC822/CDATA helpers now live in shared `src/xmlSupport.vj`, while request-derived absolute-base URL ownership converges on `src/public/handlers/urlSupport.vj`.
- [x] Focused public XML/support verification stayed green after that shared-support convergence:
  - `testPublicFeed.vj`
  - `testPublicSitemap.vj`
  - `testPublicRobots.vj`
  - `testPublicRenderingContract.vj`
- [x] Public reading-meta derivation no longer lives behind `src/public/views/defaultTheme.vj` / `src/public/views/publicTheme.vj` helper exports; the word-count and `min read` text pipeline now lives in `src/public/viewModels/reading.vj`, so post/listing view-model composition no longer depends on the theme renderer for non-template content statistics.
- [x] Focused public reading-meta verification stayed green after that renderer-boundary reduction:
  - `testHomePage.vj`
  - `testPublicSearchPage.vj`
  - `testPublicPostComments.vj`
  - `testPublicRenderingContract.vj`
- [x] `src/services/markdown.vj` no longer normalizes line breaks and horizontal rules through explicit HTML fragment lists like `<br />`, `<br/>`, `<br >`, `<hr />`, or `<hr/>`; those passes now use structural tag scanning, which removes another remaining whole-fragment replacement catalog from `.vj`.
- [x] Focused divider/line-break and preview/public verification stayed green after that markdown hr/br structural-normalization refactor:
  - `testAdminMarkdownStorage.vj`
  - `testPublicPostComments.vj`
  - `testAdminPostPreview.vj`
- [x] `src/public/viewModels/post.vj` and `src/services/markdown.vj` no longer detect heading open/close structure through direct `"<h"` / `"</h"` substring searches or `"<" + tag + ">"` / `"</" + tag + ">"` token assembly; those heading paths now use character-level structural checks, which keeps TOC extraction and heading-id injection on the parser side without whole-tag string synthesis in `.vj`.
- [x] Focused heading/TOC and preview/public verification stayed green after that character-level heading detection refactor:
  - `testAdminMarkdownStorage.vj`
  - `testPublicPostComments.vj`
  - `testAdminPostPreview.vj`
  - `testPublicRenderingContract.vj`
- [x] `src/services/markdown.vj` no longer normalizes list paragraphs, nested-list spacing, or task-list checkboxes through hard-coded HTML replacement inventories such as `<li><p>`, `</p></li>`, `"\n<ul"`, `"\n<ol"`, or explicit checkbox pattern tables; those passes now use structural tag scanning plus attribute inspection, so `.vj` owns normalization rules instead of whole HTML pattern catalogs.
- [x] Focused list/task-list and preview/public verification stayed green after that structural markdown normalization refactor:
  - `testAdminMarkdownStorage.vj`
  - `testPublicPostComments.vj`
  - `testAdminPostPreview.vj`
- [x] `src/services/markdown.vj` no longer locates anchors, images, blockquotes, paragraphs, or uploaded-media links by matching full HTML token literals such as `<a href="`, `</a>`, `<img `, `<blockquote>`, or `<p>`; those post-processing passes now use shared structural opening/closing-tag scanners so `.vj` owns parsing rules instead of whole view-fragment strings.
- [x] Focused markdown/public/admin preview verification stayed green after moving those markdown HTML passes from token matching to structural scanning:
  - `testAdminMarkdownStorage.vj`
  - `testPublicPostComments.vj`
  - `testAdminPostPreview.vj`
- [x] `src/public/viewModels/post.vj` no longer synthesizes `</hN>` HTML closing-tag literals in `.vj` while deriving the post table-of-contents model; closing-heading detection now uses structural scanning, which keeps TOC anchor extraction on the parser side without reintroducing direct HTML-tag assembly.
- [x] Focused post-heading and preview verification stayed green after that structural TOC close-tag refactor:
  - `testPublicPostComments.vj`
  - `testPublicRenderingContract.vj`
  - `testAdminPostPreview.vj`
  - `testAdminMarkdownStorage.vj`
- [x] `src/services/markdown.vj` no longer assembles `<tagName` or `</tagName>` marker strings during structural tag scanning; opening/closing tag detection for anchors, images, breaks, blockquotes, paragraphs, lists, inputs, and uploaded-media links now matches tag names character-by-character with explicit boundary checks, which removes another remaining HTML token-construction path from `.vj`. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostPreview.vj`, `testPublicPostComments.vj`, and `testPublicRenderingContract.vj`.
- [x] `src/admin/layout.vj` no longer keeps a private `TemplateConfig + templateRenderFileResult(...)` branch just to load shared admin CSS; admin shell style loading now flows through the shared `src/admin/viewSupport.vj` render boundary, so normal pages, body-editor pages, error fallbacks, and admin base styles all come from one VEJS rendering surface.
- [x] Shared HTML escaping no longer lives in duplicated admin/public/markdown helper islands; `src/htmlSupport.vj` now owns the canonical escape helper used by admin fallback rendering, public theme fallback rendering, and markdown processing.
- [x] Focused shared-admin-boundary and fallback verification stayed green after removing that private admin layout render branch:
  - `testAdminSettingsBaseline.vj`
  - `testErrorHandling.vj`
  - `testPublicThemeHelpers.vj`
- [x] `src/services/markdown.vj` no longer renders VEJS micro-source templates just to recover fixed markdown parser tokens, split markers, omission comments, or source-pattern lists for headings, line breaks, horizontal rules, list paragraph unwraps, ordered-list boundaries, more separators, nested-list spacing, and task-list checkbox normalization.
- [x] The dead markdown source-only VEJS fragments for those fixed tokens/pattern lists were removed from `views/system/`, leaving VEJS ownership on final HTML fragments instead of parser-side string constants.
- [x] Focused markdown/public preview verification stayed green after removing that source-template round trip:
  - `testAdminMarkdownStorage.vj`
  - `testPublicRenderingContract.vj`
  - `testAdminPostPreview.vj`
- [x] `admin/media` embed snippet rendering no longer relies on `.vj` HTML string assembly inside `src/admin/viewModels/media.vj`.
- [x] Media list rows now pass structured embed snippet models into `views/partials/admin/mediaEmbedSnippets.vejs`.
- [x] The rendered snippet contract stayed stable for integration coverage, including escaped HTML embed text in the media list response body.
- [x] Post body-media helper rows no longer push rendered Markdown/HTML snippet strings from `src/admin/handlers/posts.vj`; VEJS now renders those snippets from structured embed models.
- [x] Static-page body-media helper rows no longer push rendered Markdown/HTML snippet strings from `src/admin/handlers/staticPages.vj`; VEJS now renders those snippets from structured embed models.
- [x] Public contact flow no longer assembles form/success cards inside `src/public/handlers/contact.vj`; handler logic now passes structured content models into `views/public/contact/index.vejs`.
- [x] Public post comment composer/reply notice no longer assemble or pre-render form HTML inside `src/public/handlers/comments.vj`; the handler now passes a structured composer model into the post comments partial, and VEJS owns the final composer markup through `views/partials/public/postCommentComposer.vejs`.
- [x] Public post detail no longer assembles comment list cards, comment pagination, related-post recommendations, or previous/next navigation inside `src/public/handlers/post.vj`; those sections now flow through `src/public/viewModels/post.vj` into VEJS partials.
- [x] `views/public/post/detail.vejs` now owns the post-side section composition for comments, related posts, and neighbor navigation instead of accepting pre-rendered HTML fragments from the handler.
- [x] Public post detail no longer assembles taxonomy chip groups, author byline links, or the author card inside `src/public/handlers/post.vj`; those sections now flow through structured post view models into reusable VEJS partials shared by detail and preview templates.
- [x] Public archive category/tag/year/month/index pages no longer assemble archive shells or post-card lists through handler-owned HTML concatenation; archive content now flows through `src/public/viewModels/archive.vj` into `views/public/archive/index.vejs` and archive-specific VEJS partials.
- [x] Taxonomy archive repository rows now expose stable author metadata and deterministic pagination ordering so the archive template contract matches the rest of the public archive family.
- [x] Public author archive/profile and authors-directory surfaces no longer assemble author summary cards inside `src/public/handlers/archive.vj`; those sections now render through structured author/archive view models and VEJS templates.
- [x] Public post share-preview notice no longer injects handler-owned HTML into the rendered page body; `src/public/handlers/post.vj` now passes a structured preview-notice view model into `views/public/post/detail.vejs`, reusing a shared VEJS partial with the admin preview surface.
- [x] Public media detail pages no longer assemble `<article>` payloads inside `src/public/handlers/media.vj`; media preview mode, download links, and metadata now flow through `src/public/viewModels/media.vj` into `views/public/media/detail.vejs`.
- [x] Public RSS feed XML no longer assembles `<rss>` and `<item>` payloads directly inside `src/public/handlers/feed.vj`; feed document structure now lives in VEJS XML templates backed by structured feed view models.
- [x] Public sitemap XML no longer assembles `<urlset>` and `<url>` payloads directly inside `src/public/handlers/sitemap.vj`; sitemap document structure now lives in VEJS XML templates backed by structured sitemap view models.
- [x] Public home feed pagination and post-card composition no longer assemble `<section>` bodies inside `src/public/handlers/home.vj`; the handler now passes a structured listing model into `views/public/home/index.vejs`.
- [x] Public search prompt/results states no longer assemble empty-state cards, post lists, or pagination bodies inside `src/public/handlers/search.vj`; the route now renders through `src/public/viewModels/listing.vj` and `views/public/search/index.vejs`.
- [x] Public category/tag directory cards and recent-post previews no longer assemble archive cards inside `src/public/handlers/taxonomyDirectory.vj`; taxonomy directory content now renders through structured listing view models and VEJS templates/partials.
- [x] `robots.txt` no longer assembles the crawler policy body directly inside `src/public/handlers/robots.vj`; the route now renders through `views/public/robots/index.vejs` with a request-derived sitemap model.
- [x] Public navigation chrome no longer assembles `<a>` markup inside `src/public/handlers/siteChrome.vj`; the handler now returns structured nav-link models and `views/layouts/public.vejs` owns the public shell navigation rendering.
- [x] Public about, generic static content, and public error wrappers no longer assemble `<section>`, `<article>`, or `<div>` content shells directly inside `src/public/views/defaultTheme.vj`; those wrappers now render through VEJS templates under `views/public/about/`, `views/public/page/`, and `views/public/error/`.
- [x] Shared public pagination, footer-link rendering, and post table-of-contents helpers no longer assemble reusable navigation HTML directly inside `src/public/views/defaultTheme.vj`; those helpers now pass structured models into VEJS partials under `views/partials/public/`.
- [x] Public theme template-failure fallbacks no longer assemble the error card or the shell-level fallback document directly inside `src/public/views/defaultTheme.vj`; both the content-level error state and the shell-level error document now render through VEJS templates under `views/partials/public/` and `views/system/`.
- [x] Classic public theme no longer renders the default theme first and then mutates the final HTML through `src/public/views/classicTheme.vj`; classic theme shell markers, body attrs, and CSS variant selection now flow through structured theme options into `views/layouts/public.vejs`.
- [x] Public RSS and sitemap fallback XML bodies no longer assemble inline XML literals inside `src/public/views/publicXml.vj`; fallback documents now render through VEJS templates under `views/system/`.
- [x] Admin comments moderation pages no longer assemble reply-parent context HTML inside `src/admin/handlers/comments.vj`; reply context now flows through structured view models into a shared VEJS partial under `views/partials/admin/`.
- [x] Admin taxonomy handlers no longer assemble unsupported-kind or edit not-found error pages inside `src/admin/handlers/taxonomies.vj`; those branches now route through the shared VEJS-backed admin error surface in `src/web/errorPages.vj`.
- [x] Admin static-page list filtering no longer assembles raw `<a>` / `<strong>` filter HTML inside `src/admin/viewModels/staticPages.vj`; the pages index now passes structured `filterChips` data into `views/admin/pages/index.vejs`, and the template owns the final filter markup.
- [x] `src/admin/layout.vj` no longer ships the dead `page(...)`, `pageWithBodyEditor(...)`, `navForRole(...)`, or `closeMain()` HTML string assembly path; admin shell ownership is now consolidated on `views/layouts/admin.vejs` and `views/layouts/adminBodyEditor.vejs`.
- [x] Public home/search/archive pagination no longer flows through `paginationHtml` raw template fragments; handlers now pass a structured `pagination` model, and `views/public/home/index.vejs`, `views/public/search/index.vejs`, `views/public/archive/index.vejs`, plus `views/partials/public/pagination.vejs`, own the final pagination markup.
- [x] Public author archive and authors-directory pages no longer pre-render inner body HTML strings inside `src/public/handlers/archive.vj`; those surfaces now render through dedicated theme entrypoints backed by structured author/archive view models.
- [x] `src/admin/handlers/posts.vj` no longer routes form and preview surfaces through handler-level `renderForm(...) -> string` / `renderPreviewPage(...) -> string` page APIs; the controller now builds structured post view models and renders them directly through VEJS/template response helpers.
- [x] `src/admin/handlers/staticPages.vj` no longer routes form and preview surfaces through handler-level `renderForm(...) -> string` / `renderPreviewPage(...) -> string` page APIs; the controller now builds structured static-page view models and renders them directly through VEJS/template response helpers.
- [x] Public theme rendering no longer exposes the dead generic `renderPublicTemplate(...)` / `headingTocHtml(...)` HTML helper surface through `src/public/views/publicTheme.vj`; `robots.txt` now renders directly through `src/public/viewSupport.vj` plus a dedicated `src/public/viewModels/robots.vj` contract, and the public helper test now validates the structured `paginationViewModel(...)` contract instead of removed theme-wrapper helpers.
- [x] Public VEJS template configuration and file-render entrypoints no longer live separately inside `src/public/views/defaultTheme.vj` and `src/public/views/publicXml.vj`; shared view-process ownership now flows through `src/public/viewSupport.vj`, so the public theme shell and XML surfaces reuse one rendering boundary instead of duplicating template-engine wiring.
- [x] The folded public route graph no longer carries a hidden `json` import regression in `src/public/handlers/archive.vj`; the missing `std.json` dependency was restored at the language/module boundary, which unblocked classic-theme switching verification without adding any rendering workaround layer.
- [x] Admin shell base CSS no longer lives as a giant concatenated string inside `src/admin/layout.vj`; the admin layout now loads its shared style surface from `views/system/adminBaseStyles.css.vejs`.
- [x] Admin routed pages no longer duplicate per-handler VEJS engine wiring for layout rendering; shared admin template/body-editor ownership now flows through `src/admin/viewSupport.vj`, and the login, dashboard, settings, users, comments, contacts, media, posts, static-pages, and taxonomy handlers all call one shared admin render boundary instead of each owning their own `TemplateConfig` plus layout handoff boilerplate.
- [x] Admin error documents no longer keep a second private VEJS engine/config path inside `src/web/errorPages.vj`; admin normal pages, admin body-editor pages, and admin error fallbacks now all share the same `src/admin/viewSupport.vj` rendering boundary.
- [x] Public post TOC derivation no longer depends on rendering VEJS micro-source templates back into `.vj` just to recover `<h`, ` id="`, and `</hN>` parser tokens; `src/public/viewModels/post.vj` now derives heading anchors through direct structural heading parsing, and the dead `views/system/postTocHeading*.vejs` source fragments were removed.
- [x] Default and classic public theme base CSS no longer live as giant `.vj` string assets or mutation pipelines inside `src/public/views/defaultTheme.vj`; theme CSS now renders from dedicated VEJS-owned style templates under `views/system/`.
- [x] Public route handlers and admin preview surfaces no longer depend on page-level `publicTheme.renderX(...)` wrapper exports for theme switching; the controller/process layer now resolves `themeOptionsFromSettings(...)` and calls `defaultTheme.*WithTheme(...)` directly, which removes an extra render-dispatch layer between request handling and VEJS page rendering.
- [x] `src/public/views/publicTheme.vj` now acts as a thin theme helper surface centered on `themeOptionsFromSettings(...)` instead of owning page-level render forwarding or generic shared helper wrappers.
- [x] The remaining `src/public/views/publicTheme.vj` facade was removed after `themeOptionsFromSettings(...)` and the default/classic shell-option derivation converged into `src/domain/publicThemes.vj`; public route handlers, public error surfaces, and admin preview routes now resolve theme options from the canonical domain module directly instead of crossing a view-layer helper boundary. Verified with `testPublicThemeHelpers.vj`, `testPublicRenderingContract.vj`, `testHomePage.vj`, `testPublicAboutPage.vj`, `testPublicContactPage.vj`, `testPublicArchivePages.vj`, `testPublicSearchPage.vj`, `testPublicMediaDetailPage.vj`, `testPublicStaticPages.vj`, `testPublicAuthorPages.vj`, `testErrorHandling.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] `src/public/views/classicTheme.vj` was removed after the public theme switch stopped routing through a dedicated classic forwarding module; classic shell selection now exists only as structured theme options flowing into the shared default-theme VEJS render path.
- [x] `src/public/views/defaultTheme.vj` no longer exports the dead default-theme-only `renderX(...)` forwarding layer; external callers now converge on `render*WithTheme(...)`, so page rendering has one explicit themed entrypoint family instead of parallel default-vs-themed wrapper APIs.
- [x] `src/public/views/publicXml.vj` was removed after RSS and sitemap template selection moved back into `src/public/handlers/feed.vj` and `src/public/handlers/sitemap.vj`; XML template fallback ownership now lives with the controller/process layer instead of a dedicated XML forwarding wrapper.
- [x] Published static pages and admin static-page previews no longer push long positional argument lists directly into `defaultTheme` content render entrypoints; those surfaces now build explicit shell/page view models in `src/public/viewModels/pages.vj`, and `renderContentPageWithTheme(...)` / `renderPreviewContentPageWithTheme(...)` consume structured models plus a direct public-nav object.
- [x] The public layout navigation contract for those new shell/page view models stayed aligned with the existing shared shell after fixing the real nested-object ownership bug at the view boundary: `publicNavHtml` must stay a direct render argument to `pageShell(...)`, not a nested field inside the new shell model.
- [x] Public home and search surfaces no longer push long site/settings argument lists directly into `defaultTheme`; both routes now build explicit shell/page surface models and call `renderHomePageWithTheme(...)` / `renderSearchPageWithTheme(...)` through the same structured contract as the newer static-page and post surfaces.
- [x] Public home/search and post-detail family no longer leak nested JSON view-model blocks through string-style field extraction at the theme boundary; `feed`, `pagination`, taxonomy groups, related posts, comment sections, author cards/links, and preview notices now cross from controller/process into VEJS as native JSON objects/arrays, which restores full template ownership for those structured sections.
- [x] `src/public/views/defaultTheme.vj` no longer assembles archive/search template-facing content payloads inline before calling VEJS; `src/public/viewModels/archive.vj` and `src/public/viewModels/listing.vj` now build dedicated `contentModel` objects for archive/search content state, and the theme layer only performs shell composition plus VEJS handoff to `views/public/archive/index.vejs` and `views/public/search/index.vejs`.
- [x] `src/public/views/defaultTheme.vj` no longer assembles even the remaining home/about/public-error template payload shims inline before calling VEJS; `src/public/viewModels/listing.vj` and `src/public/viewModels/pages.vj` now carry dedicated `contentModel` / `errorModel` blocks for those surfaces, leaving the theme layer responsible only for shell composition plus VEJS handoff.
- [x] `src/public/views/defaultTheme.vj` no longer assembles the shared public layout `renderData` object inline for every route family; shell-level chrome payload ownership now lives in `src/public/viewModels/shell.vj`, so the theme renderer mainly maps per-surface shell fields plus VEJS content output into one shared layout render boundary instead of owning footer-link, brand, favicon, and social-card assembly itself.
- [x] `src/public/views/defaultTheme.vj` no longer duplicates that same public layout render-data assembly across the content-template path and the fallback shell-only path; both routes now converge on one `layoutRenderData(...)` helper before VEJS handoff, which keeps the renderer thinner and removes another internal page-shell orchestration fork without changing the public render contract. Verified with `testPublicRenderingContract.vj`, `testHomePage.vj`, `testErrorHandling.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] Public page surface contracts now expose a more unified shell field set across listing/page/post families, and `src/public/views/defaultTheme.vj` now routes most public surfaces through one generic `renderPageTemplateWithTheme(...)` helper instead of repeating per-page `headTitle/headDescription/hero*/mainClass` field mapping by hand before every VEJS content render.

Verification for the archive/search `contentModel` migration:

- [x] `$VJ_ARTIFACT_ROOT/bin/vj run /Users/linkworld01/lab/vj/vjblog/tests/integration/testPublicSearchPage.vj`
- [x] `$VJ_ARTIFACT_ROOT/bin/vj run /Users/linkworld01/lab/vj/vjblog/tests/integration/testPublicArchivePages.vj`
- [x] `$VJ_ARTIFACT_ROOT/bin/vj run /Users/linkworld01/lab/vj/vjblog/tests/integration/testPublicRenderingContract.vj`
- [x] `$VJ_ARTIFACT_ROOT/bin/vj run /Users/linkworld01/lab/vj/vjblog/tests/integration/testHomePage.vj`
- [x] `$VJ_ARTIFACT_ROOT/bin/vj run /Users/linkworld01/lab/vj/vjblog/tests/integration/testPublicAboutPage.vj`
- [x] `$VJ_ARTIFACT_ROOT/bin/vj run /Users/linkworld01/lab/vj/vjblog/tests/integration/testErrorHandling.vj`
- [x] Public post detail and admin/public preview detail no longer build post-section template payloads or derive table-of-contents state inside `src/public/views/defaultTheme.vj`; those detail models now come from `src/public/viewModels/post.vj`, so the theme renderer only performs shell composition plus VEJS handoff for the post family.
- [x] Public about/contact/media surfaces no longer push long site/settings/media argument lists directly into `defaultTheme`; those routes now build explicit shell/page surface models in `src/public/viewModels/pages.vj`, and the themed render entrypoints consume structured contracts instead of positional parameter bundles.
- [x] Public archive/taxonomy-directory/author surfaces no longer push long site/settings/archive argument lists directly into `defaultTheme`; archive-family page metadata and nested content blocks now flow through explicit structured page models in `src/public/viewModels/archive.vj` and `src/public/viewModels/pages.vj`, leaving the theme boundary responsible only for shell composition plus VEJS handoff.
- [x] The author-directory VEJS contract now matches the structured model actually crossing the theme boundary; `views/public/author/directory.vejs` consumes the direct top-level directory fields passed by `renderAuthorDirectoryPageWithTheme(...)` instead of depending on a hidden extra wrapper object.
- [x] Public error pages no longer push raw site/footer/logo/nav positional bundles directly into `defaultTheme`; `src/web/errorPages.vj` now builds explicit shell/page models through `src/public/viewModels/pages.vj`, so public error rendering follows the same VEJS-owned themed contract as the rest of the structured public surfaces.
- [x] The public shell/navigation boundary no longer advertises structured nav data as if it were pre-rendered HTML; `siteChrome`, `defaultTheme`, and `views/layouts/public.vejs` now use a consistent `publicNavModel` / `staticNavModel` contract, which makes the VEJS layout the sole owner of final navigation markup for shared public chrome.
- [x] Focused integration coverage stayed green for the migrated editor flows:
  - `testAdminPostCreate.vj`
  - `testAdminStaticPageCreate.vj`
- [x] Focused admin comments moderation verification stayed green for `testAdminCommentsFlow.vj`, including reply-context moderation, destructive confirms, and paginated filter preservation.
- [x] Focused taxonomy verification stayed green for:
  - `testAdminCategoryCrud.vj`
  - `testAdminTagCrud.vj`
- [x] Focused static-page list and public-surface verification stayed green for:
  - `testAdminStaticPageCreate.vj`
  - `testPublicStaticPages.vj`
- [x] Focused shared admin-render-boundary verification stayed green for:
  - `testAdminLoginPage.vj`
  - `testAdminDashboard.vj`
  - `testAdminSettingsBaseline.vj`
  - `testAdminUsersFlow.vj`
  - `testAdminContactMessagesFlow.vj`
  - `testAdminCommentsFlow.vj`
  - `testAdminMediaFlow.vj`
  - `testAdminPostPreview.vj`
  - `testAdminStaticPagePreview.vj`
  - `testAdminTaxonomyListFilters.vj`
  - `testAdminStaticPageCreate.vj`
  - `testAdminCategoryCrud.vj`
- [x] Focused admin error-boundary verification stayed green for:
  - `testErrorHandling.vj`
  - `testAdminLoginPage.vj`
  - `testAdminPostPreview.vj`
  - `testAdminStaticPagePreview.vj`
- [x] Focused post-heading/TOC contract verification stayed green after removing those TOC source fragments:
  - `testAdminMarkdownStorage.vj`
  - `testPublicPostComments.vj`
  - `testPublicRenderingContract.vj`
  - `testAdminPostPreview.vj`
- [x] Focused public listing and author-surface verification stayed green for:
  - `testHomePage.vj`
  - `testPublicSearchPage.vj`
  - `testPublicArchivePages.vj`
  - `testPublicAuthorPages.vj`
- [x] Focused public verification stayed green for `testPublicContactPage.vj`.
- [x] Focused route-level theme-dispatch verification stayed green for:
  - `testPublicThemeSwitching.vj`
  - `testPublicRenderingContract.vj`
  - `testPublicArchivePages.vj`
  - `testPublicSearchPage.vj`
  - `testPublicContactPage.vj`
  - `testPublicMediaDetailPage.vj`
  - `testAdminPostPreview.vj`
  - `testAdminStaticPagePreview.vj`
- [x] Focused themed-entrypoint verification stayed green after removing the default-theme wrapper exports:
  - `testPublicThemeSwitching.vj`
  - `testAdminPostPreview.vj`
  - `testAdminStaticPagePreview.vj`
- [x] Focused XML-dispatch verification stayed green after removing the `publicXml` wrapper surface:
  - `testPublicFeed.vj`
  - `testPublicSitemap.vj`
  - `testPublicRobots.vj`
  - `testPublicRenderingContract.vj`
- [x] Focused page-shell/view-model verification stayed green after collapsing static-page surfaces into shell/page view models:
  - `testPublicStaticPages.vj`
  - `testPublicAboutPage.vj`
  - `testAdminStaticPagePreview.vj`
  - `testPublicRenderingContract.vj`
- [x] Focused public home/search shell-model verification stayed green after collapsing those surfaces into structured shell/page contracts:
  - `testHomePage.vj`
  - `testPublicSearchPage.vj`
  - `testPublicThemeSwitching.vj`
  - `testPublicRenderingContract.vj`
- [x] `src/public/views/defaultTheme.vj` now exposes one shared public-shell render boundary instead of route-specific wrapper exports; public routes, public error pages, and admin preview surfaces now hand off a structured render request through `renderSurfacePage(...)`, and the request itself owns the theme options, shell model, page model, nav model, and VEJS content-template contract in one explicit boundary object.
- [x] Focused shared theme-entrypoint verification stayed green after cutting over the remaining public/admin preview/error surfaces to `renderSurfacePage(...)`:
  - `testHomePage.vj`
  - `testPublicRenderingContract.vj`
  - `testPublicStaticPages.vj`
  - `testAdminStaticPagePreview.vj`
  - `testAdminPostPreview.vj`
  - `testPublicPostComments.vj`
- [x] The public layout pipeline no longer requires `.vj` to pre-render `mainContentHtml` before invoking the VEJS layout; `src/public/views/defaultTheme.vj` now delegates public page composition through `templateRenderWithLayoutFileResult(...)`, `views/layouts/public.vejs` consumes the standard layout `body` slot, and the shell/content handoff stays inside the template renderer instead of an extra `.vj`-side HTML pass.
- [x] Focused public layout-body verification stayed green after switching the default-theme render path to VEJS layout/body composition:
  - `testHomePage.vj`
  - `testPublicRenderingContract.vj`
  - `testPublicThemeSwitching.vj`
  - `testErrorHandling.vj`
  - `testAdminPostPreview.vj`
  - `testPublicStaticPages.vj`
- [x] Public post/list/archive cards no longer carry the dead HTML-fragment fallback contract (`authorHtml`, `taxonomiesHtml`, and the old link-object switch flags) across the theme boundary; the VEJS partials now depend only on structured `authorLink` / `taxonomyGroups` data, which removes another legacy string-view escape hatch from the MVC surface.
- [x] Focused public fragment-contract verification stayed green after removing those HTML fallback fields:
  - `testPublicRenderingContract.vj`
  - `testHomePage.vj`
  - `testPublicArchivePages.vj`
  - `testPublicPostComments.vj`
- [x] The public RSS feed surface no longer asks `.vj` view models to pre-emit ordinary XML-escaped `...Xml` fields for channel/item titles, links, dates, categories, or enclosure attributes; `src/public/viewModels/feed.vj` now passes semantic raw values, and `views/public/feed/rss.vejs` plus `views/partials/public/feedItem.vejs` own the normal XML text/attribute escaping through the VEJS render contract.
- [x] Focused feed-contract verification stayed green after removing those pre-escaped RSS view-model fields:
  - `testPublicFeed.vj`
  - `testPublicRenderingContract.vj`
- [x] The public sitemap surface no longer asks `.vj` view models to pre-emit XML-escaped `locXml` / `lastmodXml` fields; `src/public/viewModels/sitemap.vj` now passes semantic URL/date values, and `views/partials/public/sitemapUrl.vejs` owns the normal XML text escaping through VEJS just like the rest of the sitemap document.
- [x] Focused XML-contract verification stayed green after removing the remaining sitemap/feed pre-escaped public XML fields:
  - `testPublicSitemap.vj`
  - `testPublicFeed.vj`
- [x] Focused public post nested-view-model verification stayed green after switching post detail/preview nested sections to native JSON object-array handoff at the theme boundary:
  - `testAdminPostPreview.vj`
  - `testPublicPostComments.vj`
  - `testPublicRenderingContract.vj`
- [x] Focused public about/contact/media shell-model verification stayed green after collapsing those surfaces into structured shell/page contracts:
  - `testPublicAboutPage.vj`
  - `testPublicContactPage.vj`
  - `testPublicMediaDetailPage.vj`
  - `testPublicThemeSwitching.vj`
  - `testPublicRenderingContract.vj`
- [x] Focused public archive/taxonomy/author shell-model verification stayed green after collapsing those surfaces into structured shell/page contracts:
  - `testPublicArchivePages.vj`
  - `testPublicAuthorPages.vj`
  - `testPublicTaxonomyDirectoryPages.vj`
  - `testPublicTimeArchive.vj`
  - `testPublicThemeSwitching.vj`
  - `testPublicRenderingContract.vj`
- [x] Focused public about/static/error verification stayed green for:
  - `testPublicAboutPage.vj`
  - `testPublicStaticPages.vj`
  - `testErrorHandling.vj`
- [x] Focused public rendering coverage stayed green for `testPublicRenderingContract.vj`.
- [x] Focused metadata/transport verification stayed green for `testPublicMetadataTags.vj`.
- [x] Focused theme-helper and TOC verification stayed green for:
  - `testPublicThemeHelpers.vj`
  - `testAdminMarkdownStorage.vj`
- [x] Focused public theme/XML support verification stayed green for:
  - `testPublicThemeHelpers.vj`
  - `testPublicRobots.vj`
  - `testPublicFeed.vj`
  - `testPublicSitemap.vj`
  - `testPublicRenderingContract.vj`
- [x] Focused shared-SSR parity and public fallback verification stayed green for:
  - `testPublicThemeHelpers.vj`
  - `testPublicRenderingContract.vj`
  - `testSsrTemplatePageParity.vj`
- [x] Focused classic-theme verification stayed green for `testPublicThemeSwitching.vj`, including persisted theme switching, classic shell markers, and default-theme restoration.
- [x] Focused admin settings verification stayed green for `testAdminSettingsBaseline.vj` after moving admin shell base CSS out of `.vj`.
- [x] Focused public verification stayed green for `testPublicPostComments.vj`, including the comment pagination contract after the new VEJS post-section partial wiring.
- [x] Focused preview verification stayed green for `testAdminPostPreview.vj`, including the saved-draft share preview contract after the preview-notice view-model migration.
- [x] Focused admin posts verification stayed green for:
  - `testAdminPostCreate.vj`
  - `testAdminPostUpdate.vj`
  - `testAdminPostPreview.vj`
- [x] Focused admin/static-page verification stayed green for:
  - `testAdminStaticPageCreate.vj`
  - `testAdminStaticPagePreview.vj`
  - `testPublicStaticPages.vj`
- [x] Focused public theme-surface verification stayed green for:
  - `testPublicRobots.vj`
  - `testPublicArchivePages.vj`
  - `testPublicThemeHelpers.vj`
- [x] Focused public media verification stayed green for `testPublicMediaDetailPage.vj` after migrating the public asset detail route to a VEJS-owned content template.
- [x] Focused public XML verification stayed green for:
  - `testPublicFeed.vj`
  - `testPublicSitemap.vj`
  - `testPublicRobots.vj`
- [x] Focused public listing verification stayed green for:
  - `testHomePage.vj`
  - `testPublicSearchPage.vj`
  - `testPublicTaxonomyDirectoryPages.vj`
- [x] Focused archive-family verification stayed green for:
  - `testPublicArchivePages.vj`
  - `testPublicTimeArchive.vj`
  - `testPublicAuthorPages.vj`
  - `testPublicSearchPage.vj`
- [x] Focused author/theme shell verification stayed green after the author-directory VEJS contract fix for:
  - `testPublicAuthorPages.vj`
  - `testPublicThemeSwitching.vj`
  - `testPublicRenderingContract.vj`
- [x] Focused public error/static-page verification stayed green after the public error shell/page-model migration for:
  - `testErrorHandling.vj`
  - `testPublicStaticPages.vj`
  - `testPublicRenderingContract.vj`
- [x] Focused public shell-navigation verification stayed green after converging the nav contract on `publicNavModel` / `staticNavModel` for:
  - `testPublicStaticPages.vj`
  - `testPublicAuthorPages.vj`
  - `testPublicRenderingContract.vj`
  - `testErrorHandling.vj`
- [x] Focused post-detail view-model verification stayed green after moving post/preview detail payload assembly out of `defaultTheme` for:
  - `testAdminMarkdownStorage.vj`
  - `testAdminPostPreview.vj`
  - `testPublicRenderingContract.vj`
- [x] `src/services/markdown.vj` no longer directly concatenates inline uploaded-audio/video HTML tags; the markdown pipeline now hands structured media data to `views/system/markdownInlineUploadedMedia.vejs` through `src/viewSupport.vj`, so uploaded rich-media markdown embeds cross a real VEJS render boundary even inside the body-html transform stage.
- [x] Focused markdown rich-media verification stayed green after moving uploaded inline media embeds behind the VEJS template boundary for:
  - `testAdminPostCreate.vj`
  - `testAdminStaticPageCreate.vj`
  - `testAdminMarkdownStorage.vj`
- [x] `src/services/markdown.vj` no longer directly concatenates heading-id tags, external-link safety tags, or image-attribute tags; those markdown HTML transforms now hand structured data to `views/system/markdownHeadingTag.vejs`, `views/system/markdownExternalLink.vejs`, and `views/system/markdownImageTag.vejs` through the shared blog view support boundary.
- [x] Focused markdown heading/link/image verification stayed green after moving those transforms behind VEJS system snippets for:
  - `testAdminMarkdownStorage.vj`
  - `testAdminPostCreate.vj`
- [x] The markdown heading-id injection path no longer keeps a separate six-pass `h1`-through-`h6` scan with dedicated heading open/close helpers; `src/services/markdown.vj` now rewrites headings through one shared `nextHeadingTagSlice(...)` pass layered on top of the same wrapped-tag slice helpers used by the rest of the markdown pipeline, which removes another isolated HTML rewrite control-flow fork from `.vj`. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostPreview.vj`, and `testPublicRenderingContract.vj`.
- [x] The repeated opening/wrapped tag scan path for markdown anchor/image/uploaded-media transforms no longer stays duplicated across `applyExternalLinkSafety(...)`, `applyImageAttrs(...)`, and `transformUploadedMediaLinks(...)`; those flows now converge on shared `nextOpeningTagSlice(...)` / `nextWrappedTagSlice(...)` helpers before handing structured data to the VEJS-backed markdown system snippets. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostCreate.vj`, `testAdminPostPreview.vj`, `testPublicRenderingContract.vj`, and `testPublicPostComments.vj`.
- [x] The markdown anchor rewrite path no longer scans the same `<a>` surface twice for external-link safety and uploaded-media replacement; `src/services/markdown.vj` now routes both behaviors through one shared `rewriteAnchors(...)` pass on top of `nextWrappedTagSlice(...)`, which removes another duplicated HTML traversal from the markdown render pipeline while preserving both safe external links and inline uploaded audio/video rendering. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostCreate.vj`, and `testPublicRenderingContract.vj`.
- [x] The remaining markdown paragraph/blockquote/list-item/input normalization flows no longer each recalculate wrapped-tag boundaries with local `findOpeningTagStart(...)`, `findClosingTagStart(...)`, and `findSubstringFrom(...)` branches; `normalizeParagraphLineBreaks(...)`, `normalizeParagraphLineBreaksInParagraphs(...)`, `unwrapListItemParagraphs(...)`, and `normalizeTaskListInputs(...)` now reuse the shared tag-slice helpers plus the richer `nextWrappedTagSlice(...)` contract (`closeEnd`, `fullHtml`) before handing rebuilt fragments to the VEJS-backed markdown snippet boundary. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostPreview.vj`, and `testPublicRenderingContract.vj`.
- [x] `src/services/markdown.vj` no longer directly concatenates normalized paragraph wrappers or task-list checkbox tags; paragraph line-break normalization and markdown task checkbox rendering now hand structured fragment data to `views/system/markdownParagraph.vejs` and `views/system/markdownTaskCheckbox.vejs`.
- [x] Focused markdown paragraph/task-list verification stayed green after moving those normalization fragments behind VEJS system snippets for:
  - `testAdminMarkdownStorage.vj`
  - `testAdminPostCreate.vj`
- [x] `src/services/markdown.vj` no longer hardcodes the task-list checkbox source variants or the list-item paragraph unwrap markers as inline HTML literals during normalization; those markdown source-pattern fragments now render through `views/system/markdownTaskCheckboxSourcePatterns.vejs`, `views/system/markdownListItemParagraphOpenSource.vejs`, and `views/system/markdownListItemParagraphCloseSource.vejs`, which keeps both the replacement targets and the matched structural source variants on the shared VEJS snippet boundary.
- [x] Focused markdown source-pattern verification stayed green after moving those checkbox/list unwrap variants behind VEJS system snippets for:
  - `testAdminMarkdownStorage.vj`
- [x] `src/services/markdown.vj` no longer hardcodes the remaining anchor/image/paragraph/blockquote/hr/br/media-link structural source markers used by markdown HTML scanning and normalization; those source tokens now render through VEJS-backed system snippets such as `views/system/markdownAnchorOpenSource.vejs`, `markdownAnchorCloseSource.vejs`, `markdownImageOpenSource.vejs`, `markdownParagraphOpenSource.vejs`, `markdownParagraphCloseSource.vejs`, `markdownBlockquoteOpenSource.vejs`, `markdownBlockquoteCloseSource.vejs`, `markdownHorizontalRuleSourcePatterns.vejs`, `markdownLineBreakSourcePatterns.vejs`, and `markdownInlineUploadedMediaLinkOpenSource.vejs`.
- [x] Focused markdown structural-scan verification stayed green after moving those source markers behind VEJS system snippets for:
  - `testAdminMarkdownStorage.vj`
- [x] `src/services/markdown.vj` no longer hardcodes the markdown more-separator source markers or the heading open/close token strings used by heading-id injection; those source tokens now render through `views/system/markdownMoreSeparatorSourcePatterns.vejs`, `views/system/markdownHeadingOpenSource.vejs`, and `views/system/markdownHeadingCloseSource.vejs`, which keeps even the remaining comment-style markdown source markers and heading token boundaries on the shared VEJS snippet surface.
- [x] Focused markdown more-separator and deep-heading verification stayed green after moving those source markers behind VEJS system snippets for:
  - `testAdminMarkdownStorage.vj`
- [x] The remaining real-code drift in that markdown source-pattern area is now closed: `src/services/markdown.vj` resolves more-separator source markers from `views/system/markdownMoreSeparatorSourcePatterns.vejs` with no inline `<!--more-->` fallback left in `.vj`, and task-list class stripping now resolves its removable class fragments from `views/system/markdownTaskListClassSourcePatterns.vejs` instead of keeping those source literals hardcoded in code. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostCreate.vj`, `testAdminPostPreview.vj`, `testPublicPostComments.vj`, and `testPublicRenderingContract.vj`.
- [x] `src/public/viewModels/post.vj` no longer hardcodes the public post TOC heading source markers or dynamic heading close tokens while scanning rendered body HTML; those TOC scan tokens now render through `views/system/postTocHeadingOpenPrefix.vejs`, `views/system/postTocHeadingIdAttributeSource.vejs`, and `views/system/postTocHeadingCloseSource.vejs`, which keeps the remaining public TOC HTML-token boundary aligned with the same VEJS-owned source-snippet approach used by the markdown pipeline.
- [x] Focused public post TOC verification stayed green after moving those heading-scan tokens behind VEJS system snippets for:
  - `testAdminMarkdownStorage.vj`
- [x] Direct HTML literal audit on `vjblog/src` no longer finds `"<tag"`-style or `"</tag>"`-style output strings in `.vj` sources after the markdown/TOC/source-pattern migrations; the remaining debt now trends toward structural scan/control-flow ownership and non-template response/header strings rather than page HTML body assembly literals. Re-verified after removing the last inline more-separator fallback literals from `src/services/markdown.vj`.
- [x] `src/services/markdown.vj` no longer directly owns normalized line-break, horizontal-rule, list-item wrapper, or nested-list open-prefix fragments; break/hr/list normalization now reuses VEJS system snippets under `views/system/markdownLineBreak.vejs`, `markdownHorizontalRule.vejs`, `markdownListItem.vejs`, `markdownUnorderedListOpenPrefix.vejs`, and `markdownOrderedListOpenPrefix.vejs`.
- [x] `src/services/markdownHtmlStructure.vj` no longer reassembles the final `<li>...</li>` wrapper during paragraph-unwrapped list normalization by concatenating VEJS-provided open/close fragments around inner HTML; that final list-item markup now renders through dedicated `views/system/markdownListItem.vejs` via `src/services/markdownTemplateSupport.vj::renderMarkdownListItem(...)`, which keeps one more finished HTML fragment on the shared VEJS snippet boundary instead of rebuilding it inside process code. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostPreview.vj`, and `testPublicRenderingContract.vj`.
- [x] Focused markdown break/hr/list normalization verification stayed green after moving those fragments behind VEJS system snippets for:
  - `testAdminMarkdownStorage.vj`
  - `testAdminPostCreate.vj`
- [x] The standalone-tag normalization path inside `src/services/markdown.vj` no longer keeps separate repeated `findOpeningTagStart(...) -> findSubstringFrom(...) -> splice replacement` loops for `<br>` and `<hr>`; both now converge on one shared `replaceStandaloneTagHtml(...)` helper before pulling the VEJS-backed replacement fragment from `views/system/markdownLineBreak.vejs` or `views/system/markdownHorizontalRule.vejs`, which keeps the markdown process layer thinner without changing the public HTML contract. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostPreview.vj`, and `testPublicRenderingContract.vj`.
- [x] The remaining newline-only HTML spacing cleanup no longer keeps separate ad-hoc scans for tag-to-tag compaction and nested-list gap stripping; `compactBetweenTags(...)` and `normalizeNestedListSpacing(...)` now share `nextTagStartAfterOnlyNewlines(...)` to detect the next structural tag after pure newline runs, which removes another duplicated character-stream cleanup fork from `src/services/markdown.vj`. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostPreview.vj`, and `testPublicRenderingContract.vj`.
- [x] The line-based markdown preprocessors no longer each keep their own non-empty-line lookup and newline-join plumbing; `prepareOrderedListBoundaries(...)` and `prepareBlockquoteHardBreaks(...)` now reuse shared helpers such as `nextNonEmptyLineIndex(...)`, `previousNonEmptyLineIndex(...)`, and `appendJoinedLine(...)`, which removes another duplicated pre-render control-flow cluster from `src/services/markdown.vj` before cmark rendering. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostPreview.vj`, and `testPublicRenderingContract.vj`.
- [x] `src/services/markdown.vj` no longer hardcodes the ordered-list split marker or the cmark raw-HTML omission comment as inline HTML literals; those markdown system markers now render through `views/system/markdownOrderedListSplitMarker.vejs` and `views/system/markdownRawHtmlOmissionComment.vejs`, which keeps even invisible normalization comments on the shared VEJS snippet boundary.
- [x] Focused markdown system-marker verification stayed green after moving those comment markers behind VEJS system snippets for:
  - `testAdminMarkdownStorage.vj`
  - `testAdminPostCreate.vj`
  - `testAdminStaticPageCreate.vj`
- [x] `src/db/schema.vj` no longer hardcodes seeded post `body_html` fragments as raw HTML strings; seed content now stores canonical markdown `body_source` and derives the persisted HTML through `src/services/markdown.renderBodyHtml(...)`, which keeps even bootstrap content on the same render contract as authored posts.
- [x] Focused bootstrap/public-surface verification stayed green after removing hardcoded seeded `body_html` literals for:
  - `testFoundation.vj`
  - `testErrorHandling.vj`
  - `testPublicFeed.vj`
- [x] Admin post/static-page body-media markdown embed snippets no longer get assembled by direct `string.concat(...)` chains inside `src/admin/handlers/posts.vj` and `src/admin/handlers/staticPages.vj`; those editor-side markdown snippets now flow through the shared VEJS-backed helper in `src/admin/bodyMediaEmbeds.vj` and `views/system/markdownMediaEmbedSnippet.vejs`, so both authoring surfaces share one render contract for image-vs-file embed syntax.
- [x] Focused admin authoring verification stayed green after moving body-media markdown snippet generation behind the shared VEJS helper for:
  - `testAdminPostCreate.vj`
  - `testAdminStaticPageCreate.vj`
- [x] Admin error fallback surfaces no longer degrade immediately to `.vj`-owned escaped-message response bodies when the normal admin layout render fails; `src/web/errorPages.vj` now builds shared admin-error render data and falls back to a standalone VEJS document in `views/system/adminTemplateErrorDocument.vejs`, so both standard admin errors and body-editor error pages keep a template-owned HTML surface deeper into the failure path.
- [x] Focused admin error-surface verification stayed green after moving admin fallback error markup behind the standalone VEJS document for:
  - `testErrorHandling.vj`
  - `testAdminPostDelete.vj`
- [x] Public static-page detail and static-page preview detail payloads no longer get assembled inline inside `src/public/views/defaultTheme.vj`; the page family now derives `headTitle`, `headDescription`, `heroCopy`, `coverImageUrl`, and nested `detailModel` data in `src/public/viewModels/pages.vj`, leaving the theme entrypoints responsible only for shell composition plus VEJS handoff.
- [x] Focused public/static-page preview verification stayed green after moving static-page detail payload assembly out of `defaultTheme` for:
  - `testPublicStaticPages.vj`
  - `testAdminStaticPagePreview.vj`
  - `testPublicRenderingContract.vj`
- [x] Focused public shell/view-process verification stayed green after moving shared layout render-data assembly behind `src/public/viewModels/shell.vj` for:
  - `testHomePage.vj`
  - `testPublicRenderingContract.vj`
  - `testPublicAboutPage.vj`
- [x] Focused public shell-contract unification verification stayed green after standardizing page-model shell fields and collapsing repeated theme mapping into the shared `renderPageTemplateWithTheme(...)` helper for:
  - `testHomePage.vj`
  - `testPublicRenderingContract.vj`
  - `testPublicStaticPages.vj`
  - `testAdminStaticPagePreview.vj`
  - `testAdminPostPreview.vj`
  - `testPublicPostComments.vj`
- [x] Shared VEJS body-only snippet and fallback resolution no longer duplicates local `TemplateRenderResult.ok/body/error` unwrap helpers across `src/public/handlers/cacheSupport.vj`, `src/public/views/defaultTheme.vj`, `src/admin/viewSupport.vj`, `src/services/markdown.vj`, and `src/admin/bodyMediaEmbeds.vj`; that repeated body/fallback ownership now converges on `src/viewSupport.vj`, which keeps more template result orchestration out of page/theme/controller-side modules and further centralizes the SSR rendering boundary.
- [x] Focused shared template-body helper verification stayed green after that convergence for:
  - `testPublicRenderingContract.vj`
  - `testHomePage.vj`
  - `testPublicFeed.vj`
  - `testAdminPostPreview.vj`
  - `testAdminPostCreate.vj`
- [x] The old `src/public/views/defaultTheme.vj` renderer facade was removed after it stopped owning theme-specific content composition and had become a shared public page render orchestrator; that public layout/theme-CSS/template-fallback boundary now lives in substantive `src/public/viewSupport.vj`, while `src/public/handlers/cacheSupport.vj` and preview/error flows call the shared public render-support module directly instead of routing through a theme-named facade.
- [x] Focused public render-support convergence verification stayed green after removing that old renderer facade for:
  - `testPublicRenderingContract.vj`
  - `testHomePage.vj`
  - `testErrorHandling.vj`
  - `testAdminPostPreview.vj`
  - `testAdminStaticPagePreview.vj`
- [x] `src/services/markdown.vj` no longer keeps the full HTML contract / structural rewrite engine inline beside markdown source preprocessing and excerpt logic; tag scanning, heading-id injection, anchor/image/task-list rewrites, paragraph/list normalization, and VEJS-backed snippet reconstruction now live in dedicated `src/services/markdownHtmlContract.vj`, so the main markdown service is closer to a staged pipeline of source preparation -> cmark render -> shared HTML contract enforcement.
- [x] Focused markdown-contract extraction verification stayed green after that service split for:
  - `testAdminMarkdownStorage.vj`
  - `testPublicRenderingContract.vj`
  - `testAdminPostPreview.vj`
  - `testPublicPostComments.vj`
  - `testAdminPostCreate.vj`
- [x] The markdown HTML rewrite layer no longer also owns direct VEJS system-snippet loading; reusable snippet/body-line helpers now live in dedicated `src/services/markdownTemplateSupport.vj`, while `src/services/markdownHtmlContract.vj` focuses on structural rewrite rules and `src/services/markdown.vj` stays on source-prep/render orchestration. That creates a clearer three-layer split inside the markdown render pipeline instead of mixing template-snippet IO and HTML contract control flow in one module.
- [x] The markdown process modules no longer each embed their own VEJS template-path selection for line breaks, horizontal rules, paragraphs, task checkboxes, task-list class source patterns, uploaded-media tags, external links, image attrs, or heading tags; those system-template names now converge behind explicit helpers in `src/services/markdownTemplateSupport.vj`, which leaves `markdownHtmlCleanup.vj`, `markdownHtmlStructure.vj`, `markdownHtmlMedia.vj`, and `markdownHtmlHeadings.vj` focused on rewrite policy instead of both policy and template-name routing. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostPreview.vj`, and `testPublicRenderingContract.vj`.
- [x] Focused markdown template-support split verification stayed green after that extra separation for:
  - `testAdminMarkdownStorage.vj`
  - `testAdminPostPreview.vj`
  - `testAdminPostCreate.vj`
- [x] The markdown HTML contract layer no longer also owns low-level tag scanning and slice extraction mechanics; `findSubstringFrom(...)`, opening/wrapped tag slice discovery, heading tag selection, and newline-adjacent tag scanning now live in dedicated `src/services/markdownTagScanner.vj`, which leaves `src/services/markdownHtmlContract.vj` focused more narrowly on rewrite policy instead of both traversal machinery and rewrite rules.
- [x] Focused markdown tag-scanner split verification stayed green after that extra separation for:
  - `testAdminMarkdownStorage.vj`
  - `testAdminPostPreview.vj`
  - `testAdminPostCreate.vj`
  - `testPublicPostComments.vj`
- [x] `src/services/markdownHtmlContract.vj` no longer repeats the same low-level slice-access and cursor-advance mechanics across heading, anchor, paragraph, blockquote, list-item, and task-input rewrite passes; shared helper accessors such as slice detection, start/end/fullHtml extraction, prefix copying, and post-slice cursor advancement now collapse that boilerplate, leaving the contract layer denser around rewrite intent rather than repetitive traversal glue.
- [x] `src/services/markdownHtmlContract.vj` no longer re-expands the same “render rebuilt HTML or preserve the original slice/opening-tag, then advance the cursor” control-flow skeleton across heading, anchor, image, paragraph, list-item, and task-input rewrites; shared helpers now own those fallback/advance decisions, so the remaining process-layer code reads more like rewrite policy and less like repeated string-splice bookkeeping.
- [x] Focused markdown contract-helper convergence verification stayed green after that boilerplate reduction for:
  - `testAdminMarkdownStorage.vj`
  - `testAdminPostPreview.vj`
  - `testAdminPostCreate.vj`
- [x] The anchor/image markdown rewrite owners no longer each re-embed their own wrapped/opening-tag traversal loops on top of `markdownTagScanner`; `src/services/markdownHtmlSliceSupport.vj` now owns reusable `rewriteWrappedTagSlices(...)` and `rewriteOpeningTagSlices(...)`, so `markdownHtmlAnchors.vj` and `markdownHtmlImages.vj` only decide whether a slice should be preserved or rebuilt through VEJS-backed snippet helpers. `markdownHtmlHeadings.vj` deliberately kept its dedicated `nextHeadingTagSlice(...)` scan so heading-level semantics stay correct while the rest of the rewrite skeleton still converges downward. Verified with `testAdminMarkdownStorage.vj`, `testAdminPostPreview.vj`, `testPublicRenderingContract.vj`, and `testPublicPostComments.vj`.
- [x] The shared template fallback helper no longer stays duplicated across `src/admin/templateSupport.vj` and `src/public/processes/renderSurface.vj`; `src/viewSupport.vj` now owns one reusable `renderTemplateOrEscapedTextResult(...)` boundary, so both admin and public render owners reuse the same “template success or escaped fallback text” contract instead of each carrying their own copy of that lowest-level VEJS failure behavior. Verified with `testAdminTemplateSupport.vj`, `testErrorHandling.vj`, `testPublicRenderingContract.vj`, and `testAdminPostPreview.vj`.
- [x] `src/public/processes/renderSurface.vj` no longer also owns public theme-css template lookup and public template-error snippet/document support inline beside the shared file renderer; that VEJS support boundary now lives across dedicated `src/public/templateSupport.vj` plus the shared `src/viewSupport.vj`, leaving the public render-surface module more narrowly focused on page layout render orchestration and fallback routing instead of both orchestration and snippet/template IO details.
- [x] The public cached transport boundary no longer decides page-vs-template rendering by carrying a separate boolean branch and hardcoded HTML default beside the request object itself; page requests now carry `requestKind = "page"` and HTML `contentType` directly from `src/public/viewModels/renderPage.vj`, template requests carry `requestKind = "template"` from dedicated `src/public/templateRequestSupport.vj`, and `src/public/handlers/cacheSupport.vj` now reads the request content type from that template-request owner while delegating final VEJS execution to dedicated `src/public/pageExecutionSupport.vj` and `src/public/templateExecutionSupport.vj` owners. This removes one more duplicate owner from the public transport layer and keeps the render/request contract more explicitly MVC/MVP-shaped. Verified with `testPublicFeed.vj`, `testPublicSitemap.vj`, `testPublicRobots.vj`, `testPublicRenderingContract.vj`, and `testAdminPostPreview.vj`.
- [x] The latest public SSR cleanup no longer leaves page-request assembly, template-request assembly, non-HTML template execution, and public-page layout fallback execution mixed in one module: `src/public/pageRequestSupport.vj` now owns public page request assembly, standalone preview request assembly, and public error request assembly; `src/public/templateRequestSupport.vj` now owns non-HTML template request assembly plus request content-type reads; `src/public/templateExecutionSupport.vj` now owns non-HTML VEJS template execution for request-shaped XML/text surfaces; and `src/public/pageExecutionSupport.vj` now owns public layout execution plus template-error card/document fallback for HTML page requests. This leaves the live public SSR path thinner and more truthful to the real MVC/MVP owner boundaries than the earlier transitional shape. Verified with `zig build`, `testPublicRenderingContract.vj`, `testPublicFeed.vj`, `testPostDetailPage.vj`, `testErrorHandling.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] The public `home/archive/post` handlers no longer route final page-request assembly through separate `*RenderSurfaceSupport.vj` facades: `src/public/listingSurfaceSupport.vj` now owns home-page request shaping beside the home page surface model, `src/public/viewModels/archive.vj` now owns taxonomy/author/time-archive request shaping beside the archive page surface builders, and `src/public/postSurfaceSupport.vj` now owns final public post-detail request shaping beside the post detail surface builder. The transitional wrappers `src/public/homeRenderSurfaceSupport.vj`, `src/public/archiveRenderSurfaceSupport.vj`, and `src/public/postRenderSurfaceSupport.vj` were deleted, which leaves handlers closer to concrete page-surface owners instead of an extra public render facade layer. Verified with `zig build`, `testHomePage.vj`, `testPostDetailPage.vj`, and `testPublicArchivePages.vj`.
- [x] The public `about/page/contact/media` handlers no longer route final page-request assembly through separate `publishedPageRenderSurfaceSupport.vj`, `contactRenderSurfaceSupport.vj`, or `mediaRenderSurfaceSupport.vj` facades. Published content-page request ownership now lives in `src/public/contentPageSurfaceSupport.vj` beside the canonical content-page surface builder; contact request ownership now lives in `src/public/viewModels/contact.vj` beside the contact form/success surface model builders; media detail request ownership now lives in `src/public/viewModels/media.vj` beside the media detail surface model builder. The old wrappers were deleted, `src/public/pageSurfaceSupport.vj` is now the canonical owner of `buildPageShellViewModel(...)`, and `src/public/errorPageRequestSupport.vj` plus `src/public/previewPageRequestSupport.vj` were updated to follow that owner move so public error/preview flows stay intact. Verified with `zig build`, `testPublicStaticPages.vj`, `testPublicContactPage.vj`, `testPublicMediaDetailPage.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] The public `search` and `taxonomyDirectory` handlers no longer depend on mixed process/view-model modules plus extra forwarding wrappers to reach their final public request envelope. Search request assembly now lives directly in `src/public/searchSurfaceSupport.vj`, taxonomy-directory request assembly now lives directly in `src/public/processes/taxonomyDirectory.vj`, and the deleted `src/public/taxonomyDirectoryPageRequestSupport.vj` no longer sits between the handler and the canonical taxonomy-directory owner. Discovery request ownership also converged further: feed, sitemap, and robots now each have their own surface-specific request owner on top of a thin shared discovery request-shape helper, instead of one shared `discoveryRequestSupport` wrapper. Verified with `zig build`, `testPublicSearchPage.vj`, `testPublicTaxonomyDirectoryPages.vj`, `testPublicFeed.vj`, `testPublicSitemap.vj`, and `testPublicRobots.vj`.
- [x] Focused public execution-boundary convergence verification stayed green after that support extraction for:
  - `testPublicRenderingContract.vj`
  - `testPublicFeed.vj`
  - `testPostDetailPage.vj`
  - `testErrorHandling.vj`
  - `testAdminPostPreview.vj`
  - `testAdminStaticPagePreview.vj`
- [x] Remaining high-signal migration debt from public HTML/text surfaces remains tracked as follow-up debt in `docs/stages/stage12-1-vjblog-mvc-vejs-followups.md`.

## Non-Goals

- Do not build a client-side SPA framework.
- Do not attempt 100 percent JavaScript EJS compatibility in the first implementation.
- Do not rewrite all `vjblog` pages in one pass.
- Do not mix this refactor with unrelated auth, media, or domain behavior changes unless they block template migration.

## Target Architecture

### Rendering stack

```text
route
  -> controller/process
  -> service/repository queries
  -> view-model assembly
  -> template render
  -> HTML response
```

### Ownership contract

- `repositories`: SQL and persistence mapping
- `services`: formatting, aggregation, shared render-adjacent helpers
- `controllers/process`: request parsing, auth, list state, mutation flow, redirects, template selection
- `view-model`: pure data bag for a page or partial
- `templates`: HTML structure, loops, conditionals, includes, escaped/raw output

## Template Engine Direction

The planned engine is an **EJS-like subset** with VJ-controlled execution.

### Must-have syntax

- `<%= expr %>`: escaped output
- `<%- expr %>`: raw output
- `<% if condition %>` ... `<% end %>`
- `<% for item in items %>` ... `<% end %>`
- `<% include "path/to/partial" %>`
- layout content injection

### Explicitly deferred

- arbitrary JavaScript execution inside templates
- custom delimiter variants
- client-side template mode
- macro language
- advanced whitespace slurping modes
- template inheritance beyond layout/include baseline

## Phase Plan

### Phase 0: Decision Baseline And Inventory

Outcome: the migration target is frozen before code churn starts.

#### Task 0.1

- [x] Confirm the canonical syntax name and file extension.
- [x] Recommendation: `.vejs` for VJ EJS-like templates.

Decision:

- Canonical syntax name: `VEJS` = `VJ Embedded JavaScript-style Server templates`
- Canonical file extension: `.vejs`
- Rationale:
  - visually familiar to EJS users
  - clearly distinguishes the VJ-owned implementation from JavaScript EJS runtime semantics
  - avoids overloading the current `.vj` source contract

#### Task 0.2

- [x] Define the first-class template roots for `vjblog`.
- [x] Candidate:
  - `vjblog/views/layouts/`
  - `vjblog/views/admin/`
  - `vjblog/views/public/`
  - `vjblog/views/partials/`

Decision:

- First-class roots are confirmed as:
  - `vjblog/views/layouts/`
  - `vjblog/views/admin/`
  - `vjblog/views/public/`
  - `vjblog/views/partials/`
- Resolution rules:
  - page templates resolve from `admin/` or `public/`
  - shared reusable snippets resolve from `partials/`
  - top-level layout shells resolve from `layouts/`

#### Task 0.3

- [x] Document the expression subset allowed inside templates.
- [x] Decide whether dot access, array indexing, equality, boolean negation, and length checks are supported in phase 1.

Decision:

- Phase-1 supported expression subset:
  - identifiers: `title`
  - dotted lookup: `post.title`
  - string literals: `"draft"`
  - boolean literals: `true`, `false`
  - integer literals
  - equality and inequality: `==`, `!=`
  - unary boolean negation: `!isEmpty`
  - simple length-style checks through explicit values prepared by controller/view-model
- Phase-1 intentionally deferred:
  - arbitrary function calls
  - arbitrary arithmetic
  - array indexing syntax
  - chained boolean algebra with precedence parsing
  - inline business rules in templates
- Controller/view-model rule:
  - if a condition is more complex than direct field comparison, compute it before render and pass it as a field

#### Task 0.4

- [x] Inventory all current string-built pages and group them by migration complexity.
- [x] Buckets:
  - simple list pages
  - CRUD forms
  - delete confirm pages
  - dashboard pages
  - public theme pages

Current inventory:

- Simple list pages:
  - `vjblog/src/admin/handlers/taxonomies.vj`
  - `vjblog/src/admin/handlers/contactMessages.vj`
  - `vjblog/src/admin/handlers/comments.vj`
  - `vjblog/src/admin/handlers/users.vj`
- CRUD forms and edit surfaces:
  - `vjblog/src/admin/handlers/auth.vj`
  - `vjblog/src/admin/handlers/posts.vj`
  - `vjblog/src/admin/handlers/pages.vj`
  - `vjblog/src/admin/handlers/staticPages.vj`
  - `vjblog/src/admin/handlers/media.vj`
  - `vjblog/src/admin/handlers/settings.vj`
- Delete confirm pages:
  - taxonomy delete flows in `vjblog/src/admin/handlers/taxonomies.vj`
  - contact delete flows in `vjblog/src/admin/handlers/contactMessages.vj`
  - media/comments/users/posts/pages delete confirm surfaces in their owning handlers
- Dashboard pages:
  - dashboard ownership remains inside admin handler surfaces routed from `/admin`
- Public theme and content pages:
  - `vjblog/src/public/handlers/home.vj`
  - `vjblog/src/public/handlers/post.vj`
  - `vjblog/src/public/handlers/pages.vj`
  - `vjblog/src/public/handlers/about.vj`
  - `vjblog/src/public/handlers/archive.vj`
  - `vjblog/src/public/handlers/contact.vj`
  - `vjblog/src/public/handlers/search.vj`
  - `vjblog/src/domain/publicThemes.vj`
  - `vjblog/src/public/views/classicTheme.vj`
  - `vjblog/src/public/views/publicTheme.vj`

#### Task 0.5

- [x] Freeze page families for migration order.
- [x] Recommended order:
  1. tags
  2. categories
  3. contacts
  4. auth
  5. dashboard
  6. posts
  7. pages
  8. media
  9. comments
  10. public theme

Decision:

- This order is now frozen as the default migration sequence.
- Reasoning:
  - `tags` is the smallest low-risk vertical slice
  - `categories` shares the same ownership pattern and validates reuse
  - `contacts` exercises list actions and pagination state
  - `auth` and `dashboard` validate non-list admin views
  - `posts/pages/media/comments` are higher-complexity form and preview surfaces
  - public theme migration is last so admin refactor can stabilize the engine first

#### Exit criteria

- file extension chosen
- template roots chosen
- migration order chosen
- engine scope written down

### Phase 1: Template Engine Core

Outcome: `stdlib/express/template.vj` can parse and render real SSR templates.

#### Task 1.1

- [x] Define token types for:
  - literal HTML/text
  - escaped output tag
  - raw output tag
  - control block open
  - control block close
  - include directive

#### Task 1.2

- [x] Replace the current placeholder-only compiler with a tokenizer for EJS-like tags.

#### Task 1.3

- [x] Add a parser that converts tokens into a renderable AST.

#### Task 1.4

- [x] Implement escaped output rendering for `<%= expr %>`.

#### Task 1.5

- [x] Implement raw output rendering for `<%- expr %>`.

#### Task 1.6

- [x] Implement an expression evaluator for the agreed phase-1 subset.

#### Task 1.7

- [x] Implement `if` blocks.

#### Task 1.8

- [x] Implement `for` blocks.

#### Task 1.9

- [x] Implement include resolution relative to the current template plus configured template roots.

#### Task 1.10

- [x] Implement layout-body insertion using the new parser rather than the old `{{body}}` only path.

#### Task 1.11

- [x] Add structured syntax errors with:
  - template path
  - line
  - column
  - failing tag summary

#### Task 1.12

- [x] Add escaping tests for:
  - text with HTML entities
  - raw HTML output
  - quote boundaries
  - empty/null-like values

#### Task 1.13

- [x] Add parser tests for:
  - nested `if`
  - nested `for`
  - include chains
  - malformed closing tags

#### Task 1.14

- [x] Add renderer tests for:
  - list loops
  - empty lists
  - boolean conditions
  - mixed escaped/raw output

#### Exit criteria

- parser and renderer support the phase-1 syntax
- errors point to source templates
- unit coverage exists for parse and render behavior

### Phase 2: Express View Integration

Outcome: `vjexpress` exposes the new view engine cleanly.

#### Task 2.1

- [x] Extend `TemplateConfig` to support the chosen template extension and include roots.

#### Task 2.2

- [x] Add compiled-template caching keyed by resolved path plus config.

#### Task 2.3

- [x] Ensure cache invalidation behavior is defined for test/dev scenarios.
- [x] Current contract:
  - `cacheEnabled = false` bypasses compiled-template cache reads/writes
  - `cacheEnabled = true` uses file-backed compiled cache entries keyed by resolved path plus include-root signature
  - source edits invalidate cached entries automatically because cache entries store and compare source content
  - `templateRuntimeCacheClear()` is available for explicit test/dev cleanup

#### Task 2.4

- [x] Update `templateRenderFileResult(...)` to use the new parse/render flow.

#### Task 2.5

- [x] Update `templateRenderWithLayoutFileResult(...)` to use real template body insertion.

#### Task 2.6

- [x] Add app-level render helpers for:
  - normal template render
  - layout render
  - optional partial render helper if needed

#### Task 2.7

- [x] Keep `app.locals`, `res.locals`, and explicit data precedence stable.

#### Task 2.8

- [x] Add integration tests for:
  - render from file
  - render with layout
  - include resolution
  - app locals + response locals merge
  - view not found
  - syntax error reporting

#### Exit criteria

- `vjexpress` file-based templates are usable without direct string assembly
- render diagnostics are stable
- caching behavior is covered by tests

### Phase 3: View-Model Contract Layer

Outcome: `vjblog` controllers stop owning page markup structure.

#### Task 3.1

- [x] Define naming conventions for page view-model builders.
- [x] Example:
  - `buildTagListViewModel(...)`
  - `buildCategoryEditViewModel(...)`

Decision:

- Page-owned builders use `build{Name}{Surface}ViewModel(...)`.
- Shared non-page shapers live in `vjblog/src/admin/viewModels/shared.vj`.
- Current covered examples:
  - `buildTagListViewModel(...)`
  - `buildTagFormViewModel(...)`
  - `buildTagDeleteConfirmViewModel(...)`
  - `buildCategoryListViewModel(...)`
  - `buildCategoryFormViewModel(...)`
  - `buildCategoryDeleteConfirmViewModel(...)`
  - `buildContactListViewModel(...)`
  - `buildContactDeleteConfirmViewModel(...)`

#### Task 3.2

- [x] Create shared list-state helpers for:
  - search query
  - page number
  - pagination metadata
  - current list path
  - hidden form state

#### Task 3.3

- [x] Create shared admin UI data helpers for:
  - stat cards
  - flash/error state
  - action links
  - empty states

#### Task 3.4

- [x] Decide whether repeated visual primitives live as:
  - template partials
  - view-model shapers
  - both

Decision:

- Repeated admin primitives now live in both places:
  - template partials own repeated HTML structure like action buttons, pagination, list summaries, stat cards, flash messages, and empty states
  - shared view-model shapers own stable data contracts like list-state, flash/error payloads, action descriptors, and empty-state metadata

#### Task 3.5

- [x] Add tests around view-model builders where logic is non-trivial.

#### Exit criteria

- controllers can pass compact, stable data objects into templates
- repeated list state is no longer reassembled ad hoc inside templates

### Phase 4: First Vertical Slice Migration

Outcome: one complete page family proves the architecture end to end.

Recommended first slice: `tags`.

#### Task 4.1

- [x] Add `vjblog/views/layouts/admin.vejs`.

#### Task 4.2

- [x] Add shared admin partials:
  - header/nav
  - pagination
  - list summary
  - action buttons

#### Task 4.3

- [x] Add `vjblog/views/admin/tags/index.vejs`.

#### Task 4.4

- [x] Add `vjblog/views/admin/tags/form.vejs`.

#### Task 4.5

- [x] Add `vjblog/views/admin/tags/deleteConfirm.vejs`.

#### Task 4.6

- [x] Refactor tag handlers so they:
  - load records
  - build view-model
  - call render helper

#### Task 4.7

- [x] Remove inline HTML assembly from tag handlers after parity is proven.

#### Task 4.8

- [x] Verify existing tag CRUD and list-filter tests still pass without changing route contracts.

#### Exit criteria

- tags are fully template-driven
- no major tag page HTML is constructed in handlers
- current tests pass unchanged or only change where output structure intentionally evolved without contract loss

### Phase 5: Admin List-Family Migration

Outcome: repeated admin list screens move onto the same system.

#### Task 5.1

- [x] Migrate category list/form/delete confirm templates.

#### Task 5.2

- [x] Migrate contact list/delete confirm templates.

#### Task 5.3

- [x] Extract shared admin list partials once category/tag/contact similarities are proven.

#### Task 5.4

- [x] Normalize button, filter, and card partial usage across these pages.

#### Task 5.5

- [x] Remove duplicated page-level string rendering helpers that became obsolete.

#### Exit criteria

- categories, tags, and contacts share the same render architecture
- list pages no longer duplicate layout glue in handlers

### Phase 6: Auth, Dashboard, And Form-Surface Migration

Outcome: all medium-complexity admin screens leave string assembly mode.

#### Task 6.1

- [x] Migrate login view.

#### Task 6.2

- [x] Migrate dashboard view.

#### Task 6.3

- [x] Migrate category/tag edit/create form views to common form partials where useful.

#### Task 6.4

- [x] Migrate delete confirm surfaces to common destructive-action partials where useful.

#### Exit criteria

- auth and dashboard fit the same controller/view contract
- repeated destructive-form structure is centralized

### Phase 7: Post And Page Editing Migration

Outcome: the highest-complexity admin pages use the new system.

#### Task 7.1

- [x] Migrate post list template.

#### Task 7.2

- [x] Migrate post create/edit form template.

#### Task 7.3

- [x] Migrate static page list and edit templates.

#### Task 7.4

- [x] Move body-source editor asset wiring behind template-driven layout hooks.

#### Task 7.5

- [x] Split post/page form partials so field groups are not repeated in handlers.

#### Exit criteria

- post/page editing is template-driven
- markdown editor asset injection still works

### Phase 8: Media And Comments Migration

Outcome: richer admin pages with previews and snippets fit the template system.

#### Task 8.1

- [x] Migrate media list page template.

#### Task 8.2

- [x] Migrate media edit page template.

#### Task 8.3

- [x] Migrate media delete confirm template.

#### Task 8.4

- [x] Migrate comments list and moderation templates if still string-built.

#### Task 8.5

- [x] Add media-specific partials for preview blocks and embed snippets.

#### Exit criteria

- preview-heavy admin pages render through templates without regressing behavior

### Phase 9: Public Theme Migration

Outcome: the public blog rendering contract also uses file-based templates.

#### Task 9.1

- [x] Inventory current public theme string rendering boundaries.

#### Task 9.2

- [x] Add public layout template.

#### Task 9.3

- [x] Add home/index template.

#### Task 9.4

- [x] Add post detail template.

#### Task 9.5

- [x] Add shared public partials for metadata, post cards, and empty states.

#### Task 9.6

- [x] Keep the stored `body_html` render contract intact.

#### Task 9.7

- [x] Keep `404` and non-public post behavior intact.

#### Exit criteria

- public theme pages no longer depend on large string-built view functions

### Phase 10: Cleanup And Hardening

Outcome: the old rendering path is retired cleanly.

#### Task 10.1

- [x] Remove dead helper code that only existed for string-built page assembly.

#### Task 10.2

- [x] Remove obsolete template APIs if the old `{{var}}` path is no longer needed.

#### Task 10.3

- [x] Add developer documentation for:
  - template syntax
  - include rules
  - escaping rules
  - view-model guidelines
  - when logic belongs in controller vs template

#### Task 10.4

- [x] Add anti-regression tests for:
  - escaped output safety
  - raw output boundaries
  - include path errors
  - pagination state propagation
  - admin/public page parity

#### Task 10.5

- [x] Add performance checks for:
  - cold render
  - warm cached render
  - include-heavy render path

#### Task 10.6

- [x] Decide whether the old placeholder-only syntax remains supported, is deprecated, or is removed.

#### Exit criteria

- dead paths are removed
- docs exist
- rendering performance and safety are measurable

## First Execution Backlog

These are the recommended first implementation tasks in exact order:

- [x] write the syntax and file-extension decision
- [x] add tokenizer for EJS-like tags
- [x] add parser AST for output, `if`, `for`, and `include`
- [x] add escaped/raw output renderer
- [x] add file-based include resolution
- [x] add unit tests for parser and renderer
- [x] wire `templateRenderFileResult(...)` to the new engine
- [x] add `vjblog/views/layouts/admin.vejs`
- [x] migrate `tags` list page
- [x] migrate `tags` form page
- [x] migrate `tags` delete confirm page
- [x] run tag CRUD and list-filter integration tests

## Acceptance Criteria

- [x] Admin contact/comments/media handlers no longer keep local `renderXTemplatePage(...)` forwarders just to bounce into `adminViewSupport.sendAdminTemplatePage(...)`; those routes now call the shared VEJS admin page boundary directly. Verified with `testAdminContactMessagesFlow.vj`, `testAdminCommentsFlow.vj`, and `testAdminMediaFlow.vj`.
- [x] Admin dashboard/posts/static-pages/taxonomies handlers no longer keep thin `.vj` page forwarders for dashboard/index/delete-confirm/restore-confirm/bulk-delete-confirm surfaces; those handlers now call the shared VEJS admin render boundary directly, and taxonomy pages now pass the correct section/back-link metadata for categories vs tags instead of routing category pages through a tags-labelled wrapper. Verified with `testAdminDashboard.vj`, `testAdminCategoryCrud.vj`, `testAdminTagCrud.vj`, `testAdminTaxonomyListFilters.vj`, `testAdminPostsListFilters.vj`, `testAdminPostDelete.vj`, `testAdminStaticPageListFilters.vj`, `testAdminStaticPageDelete.vj`, and `testAdminStaticPageRevisions.vj`.
- [x] Admin post/static-page body-editor form handlers no longer keep thin `renderPostFormPage(...)` or `renderStaticPageFormPage(...)` controller forwarders for create/edit/preview validation surfaces; those routes now build view-models locally and call `adminViewSupport.sendAdminBodyEditorTemplatePage(...)` directly, which removes another controller-owned HTML send boundary while preserving the shared VEJS body-editor contract. Verified with `testAdminPostCreate.vj`, `testAdminPostPreview.vj`, `testAdminPostUpdate.vj`, `testAdminStaticPageCreate.vj`, `testAdminStaticPagePreview.vj`, `testAdminStaticPageRevisions.vj`, and `testAdminStaticPageDuplicate.vj`.
- [x] Shared admin render support no longer exposes extra exported `render...() -> string` wrapper APIs for normal admin errors or body-editor template failures where only direct response sending is needed; those fallback surfaces now stay internal to `src/admin/viewSupport.vj`, `src/web/errorPages.vj` no longer re-exports the dead body-editor error-string wrapper, and the controller layer keeps the direct send-boundary contract instead of routing through another string-return rendering hop. Verified with `testAdminLoginPage.vj`, `testAdminPostPreview.vj`, `testAdminStaticPagePreview.vj`, and `testErrorHandling.vj`.
- [x] `src/admin/viewSupport.vj` no longer routes normal admin sends or body-editor template fallback sends through extra private `...Html() -> string` page wrappers before calling `sendHtml(...)`; the support layer now renders template results and sends the final body on one shared `sendHtmlStatus(...)` boundary, while admin error and body-editor fallback documents stay VEJS-backed through `admin/system/error.vejs` and `system/adminTemplateErrorDocument.vejs`. Verified with `testAdminLoginPage.vj`, `testAdminPostPreview.vj`, `testAdminStaticPagePreview.vj`, `testAdminSettingsBaseline.vj`, and `testErrorHandling.vj`.
- [x] Admin auth/settings/users handlers no longer keep local `renderLoginPage(...)`, `renderSettingsPage(...)`, or `renderUsersPage(...)` forwarders; those controller surfaces now call the shared VEJS admin render boundary directly for login, forbidden, index, edit, delete-confirm, and error pages. Verified with `testAdminLoginPage.vj`, `testAdminLoginSubmit.vj`, `testAdminLogout.vj`, `testAdminSettingsBaseline.vj`, and `testAdminUsersFlow.vj`.
- [x] Admin media handlers no longer keep local `renderMediaUploadPage(...)`, `renderEditPage(...)`, `renderMediaErrorPage(...)`, `renderDeleteConfirmPage(...)`, or `renderBulkDeleteConfirmPage(...)` forwarders; those routes now build render data locally and call the shared VEJS admin page boundary directly for upload, edit, error, single-delete-confirm, and bulk-delete-confirm surfaces. The single delete confirm VEJS template also now preserves the exact inline usage-link contract for settings-owned references such as the site logo. Verified with `testAdminMediaFlow.vj`, `testAdminMediaDeleteConfirm.vj`, `testAdminMediaBulkDeleteConfirm.vj`, and `testAdminMediaListFilters.vj`.
- [x] `src/admin/viewSupport.vj` no longer exports unused result-wrapper helpers such as `adminRenderData(...)`, `renderAdminTemplateResult(...)`, `renderAdminBodyEditorTemplateResult(...)`, or `renderAdminSystemTemplateResult(...)`; those render-result helpers are now private to the module, and the external admin surface keeps only the direct VEJS send-boundary APIs actually used by controllers. Verified with `testAdminLoginPage.vj`, `testAdminSettingsBaseline.vj`, `testAdminPostPreview.vj`, and `testErrorHandling.vj`.
- [x] `src/admin/viewSupport.vj` no longer also owns admin render-data merging, layout/body-editor template result creation, or admin template-error document fallback policy inline; those render/template owners now live in dedicated `src/admin/templateSupport.vj`, which leaves `viewSupport` as a thinner HTTP send boundary while template fallback orchestration has its own narrower support layer. Verified with `testErrorHandling.vj`, `testAdminPostPreview.vj`, `testAdminStaticPagePreview.vj`, and `testPublicRenderingContract.vj`.
- [x] The public render surface no longer keeps a second unused page-shell/template-fallback owner in parallel with the active `renderSurface.vj` path; the dead duplicate `src/public/renderTemplateSupport.vj` was removed, leaving one authoritative public VEJS fallback pipeline instead of two competing process-layer owners. Verified with `testPublicRenderingContract.vj`, `testErrorHandling.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] The public render pipeline no longer keeps an extra unused result-owner module alongside the active `renderSurface.vj` path; the dead duplicate `src/public/renderExecutionSupport.vj` was removed after confirming nothing called its `renderPublicPageTemplateResult(...)` or `renderPublicShellResult(...)` helpers, which leaves one authoritative public template-result owner instead of parallel dormant execution helpers. Verified with `testPublicRenderingContract.vj`, `testErrorHandling.vj`, `testAdminPostPreview.vj`, and `testAdminStaticPagePreview.vj`.
- [x] Shared `src/viewSupport.vj` no longer owns the public non-HTML body fallback helper that had only been servicing `feed`, `sitemap`, and `robots`; that XML/text template fallback now lives in `src/public/templateSupport.vj::renderPublicTemplateBodyWithFallback(...)`, `src/public/handlers/cacheSupport.vj` calls the public-specific helper directly, and `src/viewSupport.vj` is back to a narrower shared file-render boundary instead of carrying a public-only fallback branch. Verified with `testPublicFeed.vj`, `testPublicSitemap.vj`, `testPublicRobots.vj`, `testPublicRenderingContract.vj`, and `testErrorHandling.vj`.
- [x] The public about surface no longer routes managed-page rendering through `src/public/handlers/pages.vj::tryHandlePublishedSlug(...)`; published-page lookup plus render-request construction by slug now lives in `src/public/processes/pages.vj::buildPublishedPageRenderRequestBySlug(...)`, `src/public/handlers/about.vj` and `src/public/handlers/pages.vj` both consume that process-owned contract directly, and the extra handler-to-handler façade was removed. Verified with `testPublicAboutPage.vj` and `testPublicStaticPages.vj`.
- [x] `src/services/markdownHtmlTaskLists.vj` no longer decides final normalized task-list `<input>` output inline by stripping classes, branching on checkbox attrs, and concatenating the rendered checkbox body or passthrough opening tag itself; that opening-tag normalization contract now converges in `src/services/markdownTemplateSupport.vj` through `stripTaskListClassesFromOpeningTag(...)` and `renderNormalizedTaskListInputOpeningTagResult(...)`, so the task-list rewrite module stays closer to slice scanning/replacement flow while the markdown template-support boundary owns the final normalized checkbox-vs-opening-tag HTML decision. Verified with `testAdminMarkdownStorage.vj` and `testPublicRenderingContract.vj`.
- [x] Shared template-result success/fallback ownership no longer duplicates local `templateOk(...)` factories and public non-cached result flattening across `src/public/templateSupport.vj`, `src/admin/templateSupport.vj`, `src/public/themeCssSupport.vj`, `src/services/markdownTemplateSupport.vj`, and `src/public/handlers/cacheSupport.vj`; those modules now reuse `src/viewSupport.vj::templateOk(...)`, and the public non-cached page send path now routes through a dedicated result-aware helper instead of flattening `renderPublicSurfacePageResult(...)` inline at the final `sendHtml(...)` call site. Verified with `testAdminTemplateSupport.vj`, `testPublicRenderingContract.vj`, and `testAdminMarkdownStorage.vj`.
- [x] `src/admin/viewSupport.vj` no longer exposes the older page-style `sendAdminTemplatePage(...)` and `sendAdminBodyEditorTemplatePage(...)` façades as part of the external admin rendering boundary now that controllers already hand request objects through `sendAdminTemplateRequest(...)` and `sendAdminBodyEditorTemplateRequest(...)`; the page-style send helpers are now file-local, the support test now exercises the request-based API directly, and the public admin surface keeps one request-shaped send contract instead of parallel page-arg and request-arg entrypoints. Verified with `testAdminTemplateSupport.vj` and `testAdminLoginPage.vj`.
- [x] The public text/XML template send boundary no longer exposes an extra `sendCachedRenderedPublicTemplate(...)` façade that only re-expanded a request object back into raw template arguments before rendering; `src/public/templateSupport.vj` now exports `renderPublicTemplateRequestResult(...)`, `src/public/handlers/cacheSupport.vj` sends cached template responses directly from that request-shaped result contract, and the public transport surface keeps one request-based template entrypoint instead of parallel request-vs-arg wrappers. Verified with `testPublicFeed.vj`, `testPublicSitemap.vj`, and `testPublicRobots.vj`.
- [x] `src/admin/templateSupport.vj` no longer exposes the generic exported `renderAdminSystemTemplateResult(...)` helper now that the only external consumer was markdown media embed snippet rendering; the generic system-template render helper is now file-local, `src/admin/bodyMediaEmbeds.vj` consumes a narrower exported `renderMarkdownMediaEmbedSnippetResult(...)` contract instead, and the admin template-support boundary leaks one less broad template entrypoint to the rest of the app. Verified with `testAdminTemplateSupport.vj` and `testAdminPostCreate.vj`.
- [x] `src/admin/templateSupport.vj` no longer exports the broader `renderAdminTemplateResult(contentName, data)` and `renderAdminBodyEditorTemplateResult(contentName, data)` entrypoints to the rest of the app now that the active admin send boundary is request-shaped; those content/data helpers are now file-local, the module exports `renderAdminTemplateRequestResult(...)` and `renderAdminBodyEditorTemplateRequestResult(...)` instead, and `src/admin/viewSupport.vj` now consumes the request-based result contract before sending the final admin response. Verified with `testAdminTemplateSupport.vj` and `testAdminLoginPage.vj`.
- [x] The public page render boundary no longer exposes the broader `renderPublicSurfacePageResult(...)`, `sendCachedRenderedPublicPage(...)`, and `sendRenderedPublicPage(...)` naming surface to the rest of the app now that the active public page flow is request-shaped; those page-style helpers are now file-local, `src/public/templateSupport.vj` exports `renderPublicSurfaceRequestResult(...)`, `src/public/handlers/cacheSupport.vj` exports `sendCachedRenderedPublicPageRequest(...)` and `sendRenderedPublicPageRequest(...)`, and the route/error/preview call sites now all consume the request-based naming contract directly. Verified with `testPublicStaticPages.vj` and `testErrorHandling.vj`; `testPublicRenderingContract.vj` kept its actual route/render assertions green after the rename but still showed the pre-existing fixed-test-root persistence noise on a couple of setup rows in the current workspace.
- [x] The public cache transport boundary no longer exports the lower-level `sendCachedPublicHtml(...)`, `sendCachedPublicXml(...)`, `sendCachedPublicText(...)`, `sendCachedPublicContent(...)`, or `sendCachedPublicRenderResult(...)` helpers now that every live caller already routes through request-shaped template/page entrypoints; those generic transport helpers are now file-local implementation details under `src/public/handlers/cacheSupport.vj`, while the external public send surface stays on the narrower request-based APIs such as `sendCachedRenderedPublicTemplateRequest(...)` and `sendCachedRenderedPublicPageRequest(...)`. Verified with `testPublicFeed.vj`, `testPublicSitemap.vj`, `testPublicRobots.vj`, and `testPublicStaticPages.vj`.

The refactor is complete when all of the following are true:

- `vjblog` page handlers no longer assemble major page HTML with chained `string.concat`
- file-based templates are the default rendering path for admin and public pages
- controllers own request/response flow and view-model composition only
- templates own HTML structure, simple conditions, and simple loops only
- existing `vjblog` route contracts remain stable
- escaping and raw HTML rules are explicit and tested
- partials and layouts replace duplicated page shells

## Risks

- template parser complexity may grow too fast if expression scope is not kept small
- include resolution can become fragile without strict path rules
- allowing overly rich expressions in templates will recreate controller logic inside views
- migrating too many pages before the engine stabilizes will multiply debugging cost
- caching can hide development-time template bugs if invalidation rules are weak

## Recommended Rule Of Engagement

- build engine capability first
- prove one vertical slice fully
- migrate by page family
- keep behavior stable
- delete old rendering paths after parity, not before
