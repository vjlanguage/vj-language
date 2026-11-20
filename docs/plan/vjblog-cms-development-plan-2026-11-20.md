# VJ Blog CMS development plan

2026-11-20

Deliver a public technical blog and a dedicated editorial workspace on the existing React/Vite client and VJ HTTP API. The first release must let an editor sign in, reload the current editing URL, recover a draft, preview it, insert media, and publish it. SQLite and the VJ renderer remain the owners of saved content and publication.

## Current state

The inventory reflects source at HEAD `544aa9a08` plus working-tree changes present during review. Browser and deployed-instance behavior remain to be verified against an isolated instance.

| Area | Source findings |
| --- | --- |
| Session | The [auth worker](../../vjblog/client/src/authWorker.ts) stores both tokens in module memory, omits credentials, and reports a new worker with empty tokens as signed out. Reload recreates the worker. The [React provider](../../vjblog/client/src/App.tsx#L162) also maps transport and server errors to sign-out, and login sends users to the posts list. The [API](../../vjblog/src/api/authLoginRoutes.vj#L456) accepts a refresh token in JSON and rotates it server-side. |
| Editorial workspace | [Posts](../../vjblog/client/src/App.tsx#L197) show title, status and update time. Search, filters and pagination are absent. The [list query](../../vjblog/src/api/adminReadRoutes.vj#L194) selects the detail projection, including body fields, with a fixed limit of one million. Post deletion currently removes the row. |
| Editing and publication | [Post](../../vjblog/client/src/App.tsx#L259) and [page](../../vjblog/client/src/App.tsx#L217) editing use plain textareas. Post save returns to the list. Scheduled is selectable, but the form never sends the `published_at` required by the [mutation handler](../../vjblog/src/api/postMutationRoutes.vj#L198). The mutation API supports categories, tags, cover media and SEO fields beyond the form. It writes best-effort [revision snapshots](../../vjblog/src/api/postMutationRoutes.vj#L317), and the registered admin routes expose no revision or draft preview workflow. |
| Media and settings | The admin has separate media, taxonomy and settings screens. Media upload and replacement pass a FormData object directly through [Worker.postMessage](../../vjblog/client/src/api.ts#L54). FormData has no structured serialization contract, so that path fails at the browser boundary. The editor has no media picker. |
| Public site | The [public shell and homepage](../../vjblog/client/src/App.tsx#L91) expose reading, search, taxonomy and archive routes. The homepage still presents starter and API copy, and the admin shares the public shell. |

Browser message serialization follows the [HTML Standard](https://html.spec.whatwg.org/multipage/structured-data.html) and the [FormData interface](https://xhr.spec.whatwg.org/#interface-formdata).

## Workflow and editor selection

WordPress provides a reference for searchable content lists, clear publication status, a dedicated writing workspace, preview, recoverable autosaves, revision comparison, reusable media, and permission-based actions. Its browser authentication pairs cookies with CSRF controls and checks capabilities at the server. [Posts screen](https://wordpress.org/documentation/article/posts-screen/), [Block Editor](https://wordpress.org/documentation/article/wordpress-block-editor/), [Post status](https://wordpress.org/documentation/article/post-status/), [Revisions](https://wordpress.org/documentation/article/revisions/), [Media Library](https://wordpress.org/documentation/article/media-library-screen/), [Roles and capabilities](https://wordpress.org/documentation/article/roles-and-capabilities/), [REST authentication](https://developer.wordpress.org/rest-api/using-the-rest-api/authentication/).

### GitHub popularity snapshot

Ranked by GitHub Stars on 2026-11-20 among embeddable browser Markdown editors found through repository topic, name and description searches. Repository metadata was checked directly through the GitHub API. The scope includes archived editors for popularity comparison and excludes standalone apps, renderers and general-purpose editing engines.

| Rank | Editor | Stars | CMS relevance |
| --- | --- | ---: | --- |
| 1 | [TOAST UI Editor](https://github.com/nhn/tui.editor) | 17,985 | Markdown and visual modes. GitHub marks the repository archived. |
| 2 | [Editor.md](https://github.com/pandao/editor.md) | 14,312 | Source and preview with jQuery integration. |
| 3 | [Milkdown](https://github.com/Milkdown/milkdown) | 12,074 | Extensible visual Markdown editing based on ProseMirror. Verify round-trip fidelity. |
| 4 | [Vditor](https://github.com/Vanessa219/vditor) | 11,454 | Source split view, inline rendering and visual editing. Prototype the source mode. |
| 5 | [SimpleMDE](https://github.com/sparksuite/simplemde-markdown-editor) | 10,135 | Embeddable source editor and toolbar. Compare its successor EasyMDE for a new integration. |
| 6 | [mavonEditor](https://github.com/hinesboy/mavonEditor) | 6,553 | Vue editor with a framework integration cost for the React client. |
| 7 | [Cherry Markdown](https://github.com/Tencent/cherry-markdown) | 4,931 | Markdown editing and preview. Prototype toolbar and media integration. |
| 8 | [HashMD](https://github.com/pd4d10/hashmd) | 4,342 | Extensible editor and viewer. The repository describes the project as work in progress. |
| 9 | [EpicEditor](https://github.com/OscarGodson/EpicEditor) | 4,210 | Embeddable editor and live preview. Last repository push reported by GitHub was in 2020. |
| 10 | [MDXEditor](https://github.com/mdx-editor/editor) | 3,726 | React component integration and visual Markdown authoring. Verify round-trip fidelity and keep MDX features outside the content contract. |

### Selected editor

Use [@uiw/react-md-editor](https://github.com/uiwjs/react-md-editor) for the shared post and page editor. The published 4.2.4 package declares React and React DOM peer ranges that include React 19.2. It supplies a controlled Markdown string, a highlighted textarea, keyboard commands, and a configurable toolbar. The CMS can use its edit mode with a separate preview driven by VJ. The package ships with preview dependencies even in edit mode, so load it only on editor routes.

Vditor and Cherry Markdown provide more editing modes and upload integration, with additional instance configuration and preview behavior to integrate. CodeMirror 6 provides direct source editing and a richer editing foundation, with more toolbar and application UI to build. Milkdown and MDXEditor fit a visual authoring workflow whose Markdown round-trip behavior would need its own acceptance criteria. For the current source-first workflow, UIW provides the toolbar and React integration with a smaller implementation surface.

Keep `body_source` as the source of truth. Use a toolbar action and textarea paste handling to send images through the CMS media API and insert Markdown at the selection. Use an authenticated VJ render operation for preview and apply the public detail page's rendering policy and styles. The CMS owns persisted draft recovery and publication. During implementation, verify React 19.2 integration, unchanged-source saves, Chinese IME, keyboard and touch behavior, and existing fenced code, tables, task lists, links and image alt text. Package metadata and API inspection establish the selection. Browser integration remains to be verified.

## Delivery sequence

| Order | Frontend and API work | Acceptance |
| --- | --- | --- |
| 1. Session recovery | Serve the CMS and browser auth endpoints through the same origin. Keep the short-lived bearer access token in memory and put the browser refresh credential in an HttpOnly, Secure cookie with an explicit lifetime and SameSite policy. Reuse server-side rotation and revocation. Keep existing bearer clients working and define the browser contract explicitly. Validate origin for cookie-authenticated mutations and scope cookie delivery to auth endpoints. Restore the session before deciding route access, preserve the internal destination, and show retryable errors for API outages. Coordinate refresh within and across tabs so a normal race cannot revoke a valid family. | Login, hard reload on a deep editing link, open another tab, expire an access token during concurrent reads, simulate API downtime, and log out. Verify session recovery, destination retention, no spurious logout, and revocation according to the documented logout contract. Run through the production-shaped reverse proxy. |
| 2. Writing and publishing | Add a shared post/page Markdown workspace with UIW, a toolbar, preview mode, save status and unsaved-change handling. Separate save draft, publish and schedule. Expose category, tag, cover, excerpt and slug controls. Make publish time and timezone explicit. Repair multipart transport by passing cloneable file entries and constructing FormData in the worker, then add upload and media selection from the editor. Add persisted autosave/recovery with stale-write detection. Autosaves against published content must stay in an unpublished working copy. | Create and recover a draft, paste/upload and reuse a photo, compare preview with the public rendering, publish immediately and schedule through the existing publish worker. A network failure or a stale tab retains the user's text. Drafts and autosaves stay out of public routes, search and feeds. |
| 3. CMS workspace | Add a dedicated admin layout, overview, and consistent list and form states. Introduce bounded admin list queries and summary payloads with search, status filters, sorting and pagination. Improve pages, taxonomy, media and settings screens. Add revision history and restore through the existing mutation boundary, making the revision guarantee match what the UI promises. Add trash and restore for posts and update public visibility queries. Map admin/editor permissions to routes and actions. | Lists stay usable across pages and support direct links to filtered views. An editor can restore a revision or trashed article with its expected metadata and associations. Verify permitted and forbidden operations against the API as well as the UI. |
| 4. Public reading and release | Give the public site an editorial homepage, clear nav and search, readable article typography, responsive code blocks, taxonomy and archive navigation, and site branding from settings. Verify metadata and link previews on deployed article URLs before choosing whether route-specific HTML is needed. Update the API contract, generated client types and deployment notes alongside the affected slices. | Verify desktop/mobile reading, existing URLs, feed and visibility, production proxy refresh, and editorial workflows on a disposable copy of existing-format content. Use independent browser/API test modules and isolated mutable data. |

Milestones 1 and 2 form the minimum editorial release. Stages 3 and 4 complete the CMS and public-site upgrade. The schedule is dependency-ordered and has no staffing or calendar estimate yet. WordPress plugin, theme-builder and multisite capabilities are outside this release.

These are VJ Blog application changes. Browser editing belongs in the React client, while persistence, authorization and publication stay in the VJ Blog API. Retaining those boundaries keeps the project useful as a backend application workload and makes failure paths reproducible through API contracts and browser scenarios. The primary added costs are browser session coordination and durable draft state. A platform or language feature should require a demonstrated application blocker.
