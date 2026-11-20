# VJ Blog CMS development backlog

2026-11-20

This backlog decomposes the [long-term CMS roadmap](vjblog-long-term-cms-roadmap-2026-11-20.md). Each row is one independently verifiable change. Batch related rows into a release after their dependencies are ready. Ordering is provisional and does not imply staffing or calendar commitments.

## List coverage in the current product

| Surface | Current behavior | Remaining work |
| --- | --- | --- |
| Public home, search and archives | Numbered links, bounded API results and resolved page URLs | Verify a representative dataset across the public pages and record navigation and request costs |
| Public category and tag directories | Paged directories and term-specific article lists | Include term navigation in the representative browser pass |
| Admin posts, pages and Trash | Bounded summaries, search, status counts, saved page size, direct page entry, Quick Edit and bulk actions | Audit supported callers before retiring unbounded collection responses |
| Admin categories and tags | Paged lists and searchable selection in the editor | Extend browser coverage for edits and deletion at page boundaries |
| Admin media and editor image pickers | Paged grid and list views, metadata search, provider and date filters, and selected-image lookup | Verify list and picker behavior with a large OSS-backed library |
| Post and page revisions | Paged summaries with revision detail loaded on selection | Extend browser coverage for comparison and restore |
| Team and moderation | Paged users, reviews, activity and comments | Provide operator-facing job status and safe retry for import and media work |

Source anchors are the [React lists](../../vjblog/client/src/App.tsx), [admin reads](../../vjblog/src/api/adminReadRoutes.vj), [public archives](../../vjblog/src/api/publicArchiveRoutes.vj), and [revision reads](../../vjblog/src/api/revisionReadRoutes.vj).

## WordPress follow-up research

The WordPress REST handbook documents bounded collections with page size, ordering, and matching totals. In the admin UI, its list-table implementation also provides first/last navigation and direct page entry. Page size comes from a user option, with a default per screen. [REST pagination](https://developer.wordpress.org/rest-api/using-the-rest-api/pagination/), [admin pagination source](https://developer.wordpress.org/reference/classes/wp_list_table/pagination/), [page-size preferences](https://developer.wordpress.org/reference/classes/wp_list_table/get_items_per_page/).

The Posts screen combines status views, filters, configurable columns, row-level Quick Edit and explicitly selected bulk actions. The Media Library adds grid and list views, type and date filters, an attachment relationship and an unattached view. VJ Blog can adopt the useful interactions through its existing JSON contract, with narrower scopes for inline editing and reference tracking. [Posts screen](https://wordpress.org/documentation/article/posts-screen/), [Media Library](https://wordpress.org/documentation/article/media-library-screen/), [WordPress source repository](https://github.com/WordPress/WordPress).

## Lists and pagination

WordPress 7.1 defaults to continuous loading in the media grid and lets individual users restore pagination. Evaluate this interaction separately from the media list and editor picker. Keep a bounded request per batch in either view. WordPress also derives responsive candidates from attachment dimensions. VJ Blog currently chooses named OSS variants by display slot and uses a viewport breakpoint for covers and article images. Image delivery work should validate the dimensions actually returned by each style before using width descriptors. [WordPress 7.1 field guide](https://make.wordpress.org/core/2026/08/05/wordpress-7-1-field-guide/) · [Responsive image source](https://developer.wordpress.org/reference/functions/wp_calculate_image_srcset/) · [OSS image styles](https://www.alibabacloud.com/help/en/oss/user-guide/image-styles).

Use numbered pages for reader navigation and ordinary admin lists. Use deterministic ordering with a stable ID tie-breaker. Filter, sort, page and page size travel in the URL for navigable lists. Use bounded local state for picker dialogs. Suggested defaults are 10 public items and 20 admin items, with admin sizes of 20, 50 and 100 subject to verified request cost. Audit current callers before agreeing any wire format changes or retiring existing response shapes.

| ID | Work item | Acceptance |
| --- | --- | --- |
| LIST-01 | Inventory list clients and document request/response contracts | Identify consumers of queryless post, pages, taxonomy, media, picker and history endpoints; record supported filters and sorts for each |
| LIST-02 | Add shared server paging and filter conventions | SQL applies filters before count and limit; page sizes are bounded; repeated sort keys have deterministic order; empty and out-of-range pages have documented behavior |
| LIST-03 | Add shared frontend page state and controls | Previous/next, current page, totals and appropriate page-size controls are keyboard accessible; refresh, deep links and back/forward restore state |
| LIST-04 | Handle result changes and request races | Filter or size change starts on page one; rapid navigation shows the latest response; deleting the last item on a page lands on a valid page with the same filters |
| LIST-05 | Complete admin post and Trash paging | Post filters and sort survive navigation and retries; trash/recover keeps the active query; list data excludes article bodies |
| LIST-06 | Retire the unbounded post-list response after caller migration | All supported callers request bounded summaries and use the detail endpoint for body content |
| LIST-07 | Add admin page paging | Search title/slug, filter status, sort and page rows; saving a page returns to the relevant list |
| LIST-08 | Add admin category paging | Search and order categories; CRUD retains the query and handles empty pages |
| LIST-09 | Add admin tag paging | Search and order tags; CRUD retains the query and handles empty pages |
| LIST-10 | Add taxonomy editor lookup | Category/tag assignment can search across pages and keeps existing selections outside the visible result page |
| LIST-11 | Add media library paging and search | Search filename/alt text and filter provider/MIME before SQL paging; retain stable file references |
| LIST-12 | Page the editor media picker and cover selector | A large library loads one result page; the editor shows an already selected media item via lookup even when it is outside the current page |
| LIST-13 | Define cross-page selection and bulk mutations | Selection is explicit, with visible selected count and clear/reset; result reports the outcome for each selected item; filters cannot silently widen the mutation |
| LIST-14 | Page revision summaries | Revisions older than the initial 30 remain discoverable; only selected revisions fetch the body for comparison and restore |
| LIST-15 | Align homepage, search and archive pagination | Public page links preserve relevant query and path; empty and out-of-range requests have consistent canonical and rendering behavior |
| LIST-16 | Add category/tag article lists | Only matching public articles appear; term links resolve and article counts agree with results |
| LIST-17 | Bound public category/tag directories and archive index | Establish directory ordering, URL and paging behavior with multiple pages of populated and empty terms/periods |
| LIST-18 | Validate list behavior on representative data | Check zero rows, one page, exact page-size boundary, later pages, duplicate sort values and selective filters through both API and browser; inspect query behavior before adding indexes |
| LIST-19 | Add first/last and direct page navigation | On a many-page admin list, jump directly from page 2 to 8 and then to the last page; preserve search, filters, order and size; label controls and disable unavailable directions |
| LIST-20 | Persist page size per user and screen | Explicit URL size takes precedence; opening the list without a size restores the account preference; posts and media can retain different sizes |
| LIST-21 | Add configurable admin table columns | Persist each user's visible optional columns per screen; title, selection and required actions stay available; loading and empty rows span the visible columns |
| LIST-22 | Add status tabs and scope-aware counts | Posts and pages show supported status views; counts respect permissions and active non-status filters; choosing another status resets the page |
| LIST-23 | Add author, date and taxonomy filters | Filters compose on the server; totals use the same conditions as the page query; author filtering becomes visible where author management is supported |
| LIST-24 | Add inline Quick Edit to post and page lists | Edit supported title, slug and status fields without loading the body; stale writes return conflicts and successful changes refresh the affected result |
| LIST-25 | Distinguish select current page and selected IDs | Changing filters clears the explicit selection or asks to keep it; selection summary identifies the current scope before mutation; selected records stay bounded |
| LIST-26 | Add Media Library grid and list preferences | Switching views preserves the same result query and selected IDs; the list shows MIME, size, provider and upload date |
| LIST-27 | Add media date filtering and reference visibility | Date filters use the site timezone contract; reference status accounts for supported cover and body references; unreferenced labels do not imply deletion safety for external consumers |
| LIST-28 | Add compatibility checks for list API changes | Pin existing parameter, item and totals behavior for supported callers; provide a documented replacement before retiring a response shape |
| LIST-29 | Verify list return after editing and deletion | Open a filtered later page, edit one result, return with the same query, then delete its last row and land on the preceding valid page |
| LIST-30 | Verify media browsing and insertion at library scale | Find an image beyond page one, switch views, insert it into a draft, reload the editor and confirm the selected image remains accessible through its detail lookup |
| LIST-31 | Evaluate continuous loading for the media grid | Measure request count and transfer size against the existing pager and verify keyboard navigation, retry after a failed batch and return to the prior position after opening an image |

## Public delivery and site management

| ID | Work item | Acceptance |
| --- | --- | --- |
| PUB-01 | Define public origin and visibility rules | Direct, archive, term, search and discovery routes agree on published, scheduled and trashed content |
| PUB-02 | Add RSS XML and HTML discovery link | Readers receive parseable XML with canonical item links, publication dates and valid media references |
| PUB-03 | Add sitemap XML and robots discovery | Include only eligible URLs, bound sitemap size and verify through the public serving path |
| PUB-04 | Complete direct article metadata and missing-page behavior | Initial HTML has article canonical and sharing metadata; missing content returns HTTP 404 |
| PUB-05 | Verify OSS variant delivery, caching and replacement | Record bytes on a representative page and article; exercise first and repeat requests and verify no stale variant after replacement |
| PUB-06A | Verify image requests by display slot | Capture the media library, list cards, cover and article body on narrow and wide viewports. Record the requested style, returned dimensions, transfer bytes and cache result through the configured proxy |
| PUB-06B | Evaluate width-based responsive images | Use measured attachment and variant widths to test `srcset` and `sizes` for card and article layouts. Verify the browser picks a suitable variant and that local and external images still render |
| SITE-01 | Connect site identity to public output | Admin title, tagline, logo and supported footer changes appear in public HTML and visible pages |
| SITE-02 | Add managed navigation | Add, reorder and disable links; enforce public page visibility and render the same order on mobile and desktop |
| SITE-03 | Add homepage and layout presets | Select a published homepage or article index and document route behavior; preview presets and revert settings |
| SITE-04 | Add site settings preview and publish flow | Preview changes as an admin without changing public pages, then publish the selected settings |
| SITE-05 | Configure public article list page size | A site-wide setting applies to the homepage article index, search and archive article results. Invalid settings are rejected and existing page links follow the documented canonical and out-of-range rules. |
| EDIT-01 | Add page trash and recovery | Recover content and metadata; trashed pages disappear from public navigation and discovery |
| EDIT-02 | Add scoped post/page batch actions | Status and taxonomy changes follow permissions, selection and per-row outcome contracts from LIST-13 |
| EDIT-03 | Improve media metadata and insert controls | Manage alt text, captions and reuse; changes preserve object ownership and existing article references |

## Portability, team publishing and extensions

| ID | Work item | Acceptance |
| --- | --- | --- |
| MIG-01 | Define export schema and media manifest | A fresh instance can validate the version and inspect content, taxonomy and object references |
| MIG-02 | Implement WXR dry-run and author mapping | Report supported items, collisions, unsupported blocks and attachment URLs before publishing imported content |
| MIG-03 | Implement repeatable WXR import | Preserve supported metadata and relationships; reruns match stable source IDs and avoid duplicates |
| MIG-04 | Add attachment transfer and retry | Failed attachments can be retried independently; successful assets get durable VJ Blog media references |
| MIG-05 | Map legacy URLs to canonical links | Supported old slugs redirect, unresolved mappings are reported, and redirect loops are rejected |
| MIG-06 | Exercise export/import and restore | Validate a representative migration with linked media and reconcile counts; verify deployment restore separately |
| TEAM-01 | Define [author and editor capabilities](../design/vjblog-team-capabilities.md) | Document create, edit-own, edit-others, publish, manage accounts and moderation permissions |
| TEAM-02 | Add admin user lifecycle and list | Administrators can list, search, invite or provision and deactivate users; deactivation invalidates applicable sessions |
| TEAM-03 | Enforce content ownership in API | Direct requests enforce role and owner permissions for reads, writes, preview, trash and restore |
| TEAM-04 | Add a review queue | Submit, return, approve and publish transitions are explicit; queue paging and filters use LIST-01 through LIST-04 |
| TEAM-05 | Add publication activity | Record actor, action and timestamp with a paged history; exclude secrets and draft content from public output |
| TEAM-06 | Add private publication | Unauthorized users cannot see private content through direct page, API, search, feeds, sitemap or shared caches |
| COM-01 | Define and implement comments and replies | Publish per-post setting and submission API; pending comments remain private; support documented reply depth |
| COM-02 | Add a paged moderation queue | Filter by status or post, approve, reply, mark spam and move to trash with scoped bulk actions |
| COM-03 | Define comment retention and account-data handling | Document data collected and verify permitted export, erasure and recovery behavior |
| COM-04 | Page approved replies on public articles | Count only visible top-level threads, keep their approved replies attached, and provide stable links to each page and its comments anchor. |
| OPS-01 | Expose publication, import and media error status | Admin sees paged task history, failed state and safe retry where supported |
| OPS-02 | Rehearse unified recovery | Restore application data and verify local/OSS objects, publication jobs and public links on an isolated instance |
| EXT-01 | Define versioned extension contracts | Describe storage lifecycle, config ownership, startup behavior and disable/upgrade outcomes |
| EXT-02 | Exercise a second extension capability | An importer or notification provider uses the contract independently of OSS/local storage |
| EXT-03 | Add reusable publishing patterns | Create and reuse Markdown templates with clear copy-versus-update semantics and preview |
| EXT-04 | Evaluate custom content types | A real second content model justifies field schema, visibility, rendering, search and export changes |
| EXT-05 | Decide third-party installation and multisite separately | Proceed only after documented extension trust or tenant isolation requirements justify each capability |

## Implementation evidence

- Local Chromium verified that settings previews stay private until publication and that discarding edits restores the last published values. Navigation tests reordered, hid, and restored numbered external links in the preview and on the published homepage. Nested links remained in the same order at 390 and 1440 CSS pixels.
- Chromium measured article image requests through the production OSS proxy with a local CMS fixture and two temporary objects. At 390 CSS pixels it requested two 640-wide variants totaling 40,648 body bytes and 41,393 encoded bytes reported by Chrome DevTools. At 1440 CSS pixels it requested the 1280-wide cover and 1600-wide body image, totaling 111,268 body bytes and 112,104 encoded bytes. Each viewport issued one media request per image. These totals cover the two images on the fixture article. They exclude the page shell and assets.
- A scoped production probe through `oss.vjlang.com` measured one 1920 × 1050 PNG at 271,451 bytes. The four WebP responses were 320 × 175 at 9,384 bytes, 640 × 350 at 20,324 bytes, 1280 × 700 at 47,128 bytes, and 1600 × 875 at 64,140 bytes. Each pair of immediate requests to the same signed URL returned distinct OSS request IDs and exposed neither an `Age` header nor a cache-status header. The temporary object was removed. These are object response sizes. Representative browser page totals and proxy cache-hit evidence remain open.
- A local Chrome run opened a filtered article list on page two, saved its only item and returned to the same query. Moving that item to Trash clamped the list to page one and preserved the other parameters.
- A local Chrome run seeded 61 OSS media records. Switching between grid and list on page four preserved the selected row and query. The editor selected that image as a cover and inserted it into Markdown from page four. After saving and reloading, the editor displayed the cover through its detail lookup and retained the Markdown reference. This fixture exercised media metadata and navigation. Image delivery and proxy transfer measurements are covered by separate acceptance items.
- The HTTP integration fixture covers filtered totals, clamping, author scoping, review transitions, attachment import, content export, and database restore. Its portability stage uses a fresh API process and the existing fixture database. [Admin integration test](../../vjblog/tests/integration/test_admin_lists_http.py)
- The public discovery fixture checks private content against direct routes, search, archives, navigation, RSS and sitemap. The review fixture checks private creation, filtered admin lists and switching visibility. [Discovery test](../../vjblog/tests/integration/test_public_discovery_http.py) · [Review and visibility test](../../vjblog/tests/integration/test_post_reviews_http.py)
- Two-author HTTP coverage checks ownership for draft editing, working copies, review, revisions and Trash. Role changes revoke access and refresh tokens. A Chrome session exercised author login, clipboard upload, draft recovery and review submission. [Role and media integration test](../../vjblog/tests/integration/test_media_plugin_control_http.py)
- Scoped production OSS checks through `oss.vjlang.com` verified all four WebP dimensions, browser clipboard upload and replacement along a previously used signed URL. Cache hit status, representative transfer sizes and the full production WXR migration still need evidence. [OSS operations](../../vjblog/OPERATIONS.md)

## Remaining delivery priorities

1. Finish PUB-05 with representative article measurements and proxy cache evidence. Rehearse production OSS migration under MIG-06 with an isolated target.
2. Keep private document delivery and attachment delivery explicit under TEAM-06. Private text and metadata are behind staff access. Existing media paths remain accessible independently of the document.
3. Finish OPS-01 and OPS-02 with operator-visible job outcomes and a recovery exercise that verifies current OSS objects as well as restored application data.
4. Extend site navigation and site settings preview under SITE-02 and SITE-04. Exercise the extension contract with the second capability in EXT-02.

Every item needs an observable change in the API, UI or CLI that owns it. Test supported legacy data, navigation and permissions where an item can affect them. Measure counts, request sizes and query behavior on representative lists when they determine a design change.
