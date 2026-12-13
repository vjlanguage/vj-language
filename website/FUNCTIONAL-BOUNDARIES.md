# Website functional boundaries

The website has 41 explicit API operations. Counts use method and route pairs, excluding implicit HEAD, automatic OPTIONS and static file fallback. Each row pairs an operator action with its reader-visible effect. Test results belong to the specific revision and runtime under test.

| Area | Operations | Contract and verification |
| --- | ---: | --- |
| Process | 1 | GET /api/health. Start with persistent SQLite, stop cleanly, restart with the same DB and rotate credentials. |
| Identity | 3 | POST login and logout, GET session. Reject wrong credentials and origins, enforce throttling, expire sessions and clear cached data when switching accounts. |
| Posts | 8 | Admin list, create, detail, update, delete and preview. Public list and detail. Markdown and Unicode, invalid slugs, duplicate conflicts, draft isolation, image references, publication and removal. |
| Pages | 4 | Admin list, read and update, public read. Preserve per-locale drafts and order, validate links, reject invalid references, isolate preview from publication. |
| Site | 3 | Admin read and update, public read. Localized navigation, footer, identity and mobile menu share the same destinations. |
| Destinations | 5 | List, create, read, update and delete. Propagate changes to consumers and reject deletion while referenced. |
| Assets | 6 | List, reserve, complete, preview, delete and public access. Browser PUT goes directly to OSS. Verify content, timeouts, retry, expiry, reference protection and session ownership. |
| Releases | 11 | Admin list, create, read, update, delete, publish and withdraw. Reader list, detail, release asset and product download. Enforce product, channel, version, target, manifest and stable file identity. |

## Browser surfaces

- Both locales cover /, /getting-started, /download, /releases, /vscode-vj, /api, /blog, /roadmap, /contributing, /features and /examples. Check links, anchors, deep reload, locale switch, missing data, retry, desktop and mobile. Read articles at /blog/:slug and releases at /releases/:slug.
- Admin entry points are /admin/, index.html and media. Test authenticated refresh on posts, posts/new, posts/:id, pages, pages/:page/:locale, settings, destinations, resources, releases, releases/new and releases/:id. Unauthenticated requests must preserve the intended screen through sign-in.
- Direct VJ and Nginx must preserve origin, query and port. Check missing API routes, missing static files, /api documentation, /admin redirects, document caching and client fallback separately.

## Verification owners

- API persistence and lifecycle: api/tests/check_http.py in source and standalone program modes with a local TLS object store.
- Public routes: scripts/public-resource.test.mjs and scripts/check-public-browser.cjs.
- Administration: admin/tests/check-posts.cjs, check-cms-navigation.cjs, check-cms-browser.cjs, check-upload-recovery.cjs and release-files.test.mjs.
- Deployment: scripts/product/website/test_ubuntu24_package.sh from the repository root. A successful browser run does not establish graceful shutdown or archive acceptance.
