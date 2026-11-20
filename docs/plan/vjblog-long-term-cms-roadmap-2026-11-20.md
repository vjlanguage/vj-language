# VJ Blog long-term CMS roadmap

2026-11-20

VJ Blog should become a self-hosted, Markdown-first CMS for technical publishers. The first release target is a site that readers can discover and follow, whose navigation an administrator can manage, and whose content can be moved in and out. Team publishing, community features, and an extension platform follow when their underlying contracts are ready.

This roadmap builds on the [editorial CMS plan](vjblog-cms-development-plan-2026-11-20.md) and [media storage plugin plan](vjblog-media-storage-plugins-2026-11-20.md). The sequence describes release dependencies. Calendar estimates require scoped work items and staffing.

## WordPress capability research

| Area | WordPress reference | VJ Blog baseline and gap |
| --- | --- | --- |
| Writing and publication | WordPress provides posts and pages, draft and review states, scheduled publication, private and password-protected content, trash, and revisions. Its block editor supports structured rich content. [Core features](https://wordpress.org/about/features/), [post status](https://wordpress.org/documentation/article/post-status/), [revisions](https://wordpress.org/documentation/article/revisions/). | React and the VJ API expose Markdown editing, private working copies, scheduled posts, revisions, and post trash. The page API supports direct deletion. Review, author ownership, private publication, and a page trash workflow need product contracts. |
| Site composition | With an active block theme, the Site Editor manages identity, styles, navigation, templates, and patterns. Pattern and template-part reuse permit centralized updates. [Site Editor](https://wordpress.org/documentation/article/site-editor/), [patterns](https://wordpress.org/documentation/article/site-editor-patterns/). | Site and page settings exist. The public React shell renders fixed navigation, and templates are code-owned. Navigation, site-wide presentation settings, and preview offer a smaller first release than a full-site editor. |
| Media | The media library exposes attachment metadata, browsing, filtering and bulk operations. Responsive images let browsers choose suitable sizes. [Media Library](https://wordpress.org/documentation/article/media-library-screen/), [responsive images](https://developer.wordpress.org/apis/responsive-images/). | Upload, paste, alt text, cover selection, provider selection, stable media IDs, and OSS WebP styles are implemented. Media search and bounded listing, richer attachment metadata, CDN behavior, and measured responsive selection remain opportunities. |
| Discovery | WordPress exposes feeds and a core XML sitemap index that can include eligible public types and taxonomies and be discovered through robots.txt. [Feeds](https://developer.wordpress.org/advanced-administration/wordpress/feeds/), [core sitemaps](https://make.wordpress.org/core/2020/07/22/new-xml-sitemaps-functionality-in-wordpress-5-5/). | Search, archives and JSON feed are registered. Local requests for XML feeds and sitemaps returned the Vite HTML fallback or a 404 on the serving fixtures. The existing API contract's XML claim needs correction when discovery routes ship. Article Open Graph HTML is present in the same-origin fixture. Production ingress behavior requires its own verification. |
| Migration | The core export UI produces WXR XML for content and metadata. The official importer plugin handles WXR and can fetch attachments as a separate step. [WXR export](https://wordpress.org/documentation/article/tools-export-screen/), [official importer](https://wordpress.org/plugins/wordpress-importer/). | Existing backup/restore concerns the deployment database and files. Content portability needs a documented interchange format, a WXR importer and explicit handling of unsupported content, URLs and external media. |
| Accounts and community | WordPress associates capabilities with roles and supports account administration. Comments support per-item controls, threaded replies and a moderation queue. [Users screen](https://wordpress.org/documentation/article/users-screen/), [roles and capabilities](https://developer.wordpress.org/plugins/users/roles-and-capabilities/), [comments](https://wordpress.org/documentation/article/comments-in-wordpress/). | VJ Blog authenticates admin and editor accounts. Users have schema fields and comments have a table. The current route graph has no account administration, comment submission, or moderation flows. |
| Operations and privacy | Site Health reports configuration and runtime status. WordPress also provides verified personal-data export and erasure workflows. [Site Health](https://wordpress.org/documentation/article/site-health-screen/), [privacy tools](https://wordpress.org/documentation/article/wordpress-privacy/). | VJ Blog provides a health endpoint, migration tooling and operational backup procedures. The admin has an overview and OSS probe. Release health, job visibility and retention/export policies need development before collecting more user data. |
| Extension | WordPress exposes action/filter hooks, REST resources, custom post types and plugin lifecycle operations. Multisite adds a network administration layer. [Hooks](https://developer.wordpress.org/plugins/hooks/), [REST API](https://developer.wordpress.org/rest-api/), [custom content types](https://developer.wordpress.org/rest-api/extending-the-rest-api/adding-rest-api-support-for-custom-content-types/), [Multisite](https://developer.wordpress.org/advanced-administration/multisite/). | Current plugins are built-in local and OSS storage providers. Versioned capability contracts, plugin lifecycle and failure isolation are distinct future work. Multisite would change site identity, access, storage, and recovery. |

Baseline sources are the [React route tree](../../vjblog/client/src/App.tsx), [registered VJ routes](../../vjblog/src/api/applicationRoutes.vj), [schema](../../vjblog/src/db/schemaTyped.vj), [public discovery routes](../../vjblog/src/api/publicFeedRoutes.vj), [same-origin server](../../vjblog/client/scripts/serve-same-origin.mjs), and [operations guide](../../vjblog/OPERATIONS.md). Research used WordPress.org documentation, its developer handbooks and core announcements. Local HTTP probes establish the checked development behavior. They do not establish external deployment behavior.

## Release sequence

### 1. Public discovery and reliable serving

- Establish the canonical public origin, real 404 responses, and one public-content eligibility contract for details, search, archives, XML and metadata. Define the transition at the scheduled publication timestamp.
- Deliver RSS XML, sitemap XML and robots discovery through the real public ingress, with correct content types and canonical URLs. Add feed autodiscovery to public HTML. Emit canonical and share metadata from the initial article response.
- Verify published image delivery through the configured OSS proxy. Measure byte transfer and request behavior on one representative home page and article, including cold and repeat reads. Confirm that redirect and proxy cache behavior preserves correct images when the same source changes.
- Release gate: parser-valid XML on production-shaped ingress. Drafts, future-scheduled records, working copies and trashed content stay out of all public surfaces. Direct article links, RSS clients and share fetches work without a JavaScript-dependent fallback.

### 2. Site organization and editorial operations

- Make site identity, navigation and footer settings drive the public shell. Define ordering, supported link types and page visibility. Add an admin preview before publishing site-level changes.
- Add site homepage selection, article and page layout presets, and reusable presentation settings. Preserve stable URLs and content-owned Markdown.
- Make page trash/recovery consistent with post handling. Add bounded media listing, filename/alt-text search, basic attachment metadata, and scoped bulk actions. Consider responsive image candidates after documenting their actual browser and delivery cost.
- Release gate: an administrator builds and revises a complete site structure from the UI. Reordering shows up on desktop and mobile. Retiring a page leaves a predictable navigation and discovery result. Existing article media and linked URLs still work.

### 3. Content portability and WordPress migration

- Define a versioned VJ Blog content export for posts, pages, taxonomy, authorship references, and media manifests. Specify how stable links and media ownership are recovered on a fresh instance.
- Implement WXR dry-run/import with per-item source identity, author mappings, URL and attachment remapping, and reports for unsupported blocks, custom fields, content types and link failures. Give the importer a bounded job with visible counts, retry and an isolated preview.
- Start with posts, pages, categories, tags, dates, statuses and supported Markdown-convertible markup. Run the next slice against a representative WordPress export containing attachments, legacy URLs and duplicate slugs. Expand mapping when fixtures show a real need.
- Release gate: a repeated import produces no duplicates. A failed attachment import remains retryable. Original dates and supported taxonomy relationships survive. Redirects preserve supported old public links. Export and restore on a fresh VJ Blog instance produce the expected content and media counts.

### 4. Team publishing and review

- Introduce account management and capability checks for editing own content, editing others' content, publishing, moderation, import and site administration. Add account deactivation and session invalidation.
- Introduce pending review with explicit submit, return, approve and publish transitions. Preserve per-account working copies and define simultaneous edit behavior. Expose a content activity trail with actor, action and timestamp.
- Add private content when access rules are applied consistently to API responses and rendered pages. Schedule password-protected articles only if a publishing workflow needs shared-link access.
- Release gate: an author can draft and submit, an editor can review and publish, and direct HTTP requests enforce the same ownership and capability rules. Disabling an account removes access according to the session contract. Review and private records remain outside public caches and discovery.

### 5. Community and operations

- Add per-post comments, reply threads, pending/approved/spam/trash moderation, and controls for accepting or closing discussion. Deliver a default moderation policy and rate limits before enabling anonymous posting.
- Provide moderation and operational visibility for scheduled publishes, imports and media errors. Connect notifications through a provider only when delivery semantics and task ownership are explicit.
- Define retention, export and deletion boundaries for commenter and account data. Rehearse restore across SQLite, filesystem assets and OSS object references on an isolated copy.
- Release gate: unapproved content stays private, moderator actions work through the UI and API, and restore preserves documented publication, comment and media states.

### 6. Extensible CMS platform

- Evolve the current storage registry into versioned, capability-specific extension contracts. Start with storage plus one independently useful integration such as an importer or notification provider. Document configuration ownership, lifecycle, upgrade behavior and failure visibility.
- Add reusable Markdown authoring patterns and versioned site templates based on demonstrated editorial needs. Evaluate custom content types after a second distinct content model requires shared support for fields, visibility, search and export.
- Consider third-party package installation after two independent extensions exercise the API and its trust and rollback model. Consider multisite after an identified operator needs multiple sites on one deployment and tenant isolation has its own design and acceptance.
- Release gate: upgrade, disable and restore the supported extensions with compatible data intact. Demonstrate that provider changes preserve references and that extension failures are observable through supported admin or CLI paths.

## First implementation batch

1. Capture a production-shaped baseline for article, missing article, public JSON feed, XML paths and robots discovery.
2. Make eligibility and the canonical public origin explicit and implement RSS and sitemap on the owning VJ routes.
3. Wire those routes through Vite and the built-site ingress and correct the API contract. Validate the XML with independent document fixtures.
4. Add initial-response canonical and Open Graph metadata and verify existing OSS variants and original URLs through the configured delivery path.

Keep the publication policy, HTTP resources and migration semantics in VJ Blog. React owns the editorial interaction and site controls. The storage adapter owns outbound OSS operations. This work gives backend and automation users durable publishing, portability and automation endpoints. Agents can verify each feature through public contracts and independent workflows. Changes to the VJ language, standard library or runtime require a measured blocker from a representative application workload.

## Detailed development backlog

The [CMS development backlog](vjblog-cms-development-backlog-2026-11-20.md)
defines individual work items and acceptance conditions for lists and pagination,
public delivery, site management, portability, collaboration, and extensions.
