# VJBlog Public and Admin Workflow Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

- Candidate binary: `/Users/linkworld01/lab/vj/$VJ_ARTIFACT_ROOT/bin/vj`
- Candidate version: `vjlanguage v0.2.0-beta.3
A modern, expressive programming language`
- Candidate commit: `96fe86d638a5715ce09c9201e07f70f46e3c3d15`
- Command: `VJ_CANDIDATE_BIN=/Users/linkworld01/lab/vj/$VJ_ARTIFACT_ROOT/bin/vj bash vjblog/tests/integration/test_admin_http.sh`

## Captured output

```text
==========================================
 vjblog admin integration tests
==========================================
Server PID=83337, waiting for readiness...
Server ready after 13s

--- Public routes ---
[PASS] GET /health (HTTP 200)
[PASS] GET / public home (HTTP 200)
[PASS] / has <html> (body contains '<html')
[PASS] GET /post/:slug seeded post (HTTP 200)
[PASS] seeded post renders its title (body contains 'Hello VJ Blog')
[PASS] GET /categories public taxonomy/archive (HTTP 200)
[PASS] GET /tags public taxonomy/archive (HTTP 200)
[PASS] GET /category/general public taxonomy/archive (HTTP 200)
[PASS] GET /tag/foundation public taxonomy/archive (HTTP 200)
[PASS] GET /archive public taxonomy/archive (HTTP 200)
[PASS] GET /archive/2026 public discovery (HTTP 200)
[PASS] GET /archive/2026/7 public discovery (HTTP 200)
[PASS] GET /search?q=Hello public discovery (HTTP 200)
[PASS] GET /rss.xml public discovery (HTTP 200)
[PASS] GET /feed.xml public discovery (HTTP 200)
[PASS] GET /sitemap.xml public discovery (HTTP 200)
[PASS] GET /robots.txt public discovery (HTTP 200)
[PASS] GET unknown public route (HTTP 404)

--- Auth guard (no session) ---
[PASS] GET /manageV2 unauthenticated → redirect (Location: /manageV2/login)
[PASS] GET /manageV2/posts unauthenticated → redirect (Location: /manageV2/login)
[PASS] GET /manageV2/categories unauthenticated → redirect (Location: /manageV2/login)
[PASS] GET /manageV2/tags unauthenticated → redirect (Location: /manageV2/login)

--- Login / logout ---
[PASS] POST /manageV2/login bad password (HTTP 401)
[PASS] POST /manageV2/login success redirect (Location: /manageV2)
[PASS] login sets session cookie
[PASS] GET /manageV2/posts after login (HTTP 200)
[PASS] POST /manageV2/logout redirect (Location: /manageV2/login)
[PASS] GET /manageV2/posts after logout (HTTP 302)

--- Post CRUD ---
[PASS] POST /manageV2/posts create (Location: /manageV2/posts)
[PASS] new post persisted in DB (id=3)
[PASS] GET /manageV2/posts list (HTTP 200)
[PASS] post list has IT_CreateTest (body contains 'IT_CreateTest')
[PASS] GET /manageV2/posts/:id/edit (HTTP 200)
[PASS] POST /manageV2/posts/:id update (Location: /manageV2/posts)
[PASS] post title updated in DB
[PASS] POST /manageV2/posts/:id/preview renders unsaved post (body contains 'IT_UpdatedTest')
[PASS] POST /manageV2/posts/schedule-selected (Location: /manageV2/posts)
[PASS] bulk schedule persists status and publish timestamp
[PASS] GET /manageV2/posts/:id/revisions/:revisionId/restore (HTTP 200)
[PASS] POST /manageV2/posts/:id/revisions/:revisionId/restore (Location: /manageV2/posts/3/edit)
[PASS] revision restore restores the saved post state
[PASS] POST /manageV2/posts/:id/delete (Location: /manageV2/posts)
[PASS] post deleted from DB
[PASS] duplicate slug rejected (not a silent second insert)
[PASS] only one post with duplicate slug in DB
[PASS] missing title shows error (not redirect)

--- Category CRUD ---
[PASS] POST /manageV2/categories create (Location: /manageV2/categories)
[PASS] category persisted in DB (id=2)
[PASS] GET /manageV2/categories list (HTTP 200)
[PASS] category list has IT_CategoryA (body contains 'IT_CategoryA')
[PASS] GET /manageV2/categories/:id/edit (HTTP 200)
[PASS] POST /manageV2/categories/:id update (Location: /manageV2/categories)
[PASS] category name updated in DB
[PASS] POST /manageV2/categories/:id/delete (Location: /manageV2/categories)
[PASS] category deleted from DB
[PASS] duplicate category slug rejected
[PASS] missing category name shows error (not redirect)

--- Tag CRUD ---
[PASS] POST /manageV2/tags create (Location: /manageV2/tags)
[PASS] tag persisted in DB (id=2)
[PASS] GET /manageV2/tags list (HTTP 200)
[PASS] tag list has IT_TagA (body contains 'IT_TagA')
[PASS] GET /manageV2/tags/:id/edit (HTTP 200)
[PASS] POST /manageV2/tags/:id update (Location: /manageV2/tags)
[PASS] tag name updated in DB
[PASS] POST /manageV2/tags/:id/delete (Location: /manageV2/tags)
[PASS] tag deleted from DB
[PASS] duplicate tag slug rejected
[PASS] missing tag name shows error (not redirect)

--- Association round-trip ---
[PASS] association test setup (cat=3, tag=3)
[PASS] association post created (id=4)
[PASS] post_categories row exists after create
[PASS] post_tags row exists after create
[PASS] edit page pre-fills category_ids
[PASS] edit page pre-fills tag_ids
[PASS] associations cleared after update with empty ids
[PASS] two category associations persisted
[PASS] tag association persisted after re-set

--- Media upload ---
[PASS] GET /manageV2/media/new has file input (body contains 'type='file'')
[PASS] GET /manageV2/media/new has multipart form (body contains 'multipart/form-data')
[PASS] GET /manageV2/media/new shows upload policy (body contains 'PNG, JPEG, WEBP, GIF, PDF, ZIP, TXT, JSON, CSV, MP3, WAV, OGG, MP4, WEBM, MOV up to 10 MB')
[PASS] POST /manageV2/media multipart upload (HTTP 302)
[PASS] media upload persisted metadata row
[PASS] media upload persisted alt text
[PASS] media upload persisted mime type
[PASS] media upload persisted byte size
[PASS] media upload wrote file to disk
[PASS] media upload preserved file bytes
[PASS] GET /asset/:id public media detail (HTTP 200)
[PASS] GET /media static asset returns stored bytes
[PASS] GET /manageV2/media shows uploaded filename (body contains 'HttpUpload-83330.png')
[PASS] GET /manageV2/media shows uploaded type (body contains 'Image')
[PASS] GET /manageV2/media shows uploaded alt text (body contains 'HTTP upload hero')
[PASS] GET /manageV2/media shows edit action (body contains '/edit')
[PASS] GET /manageV2/media shows delete action (body contains '/delete')
[PASS] GET /manageV2/media shows image preview (body contains '<img src='/media/uploads/')
[PASS] POST /manageV2/media multi-file upload (HTTP 302)
[PASS] multi-file upload persisted metadata rows for every file
[PASS] multi-file upload applied alt text to every stored file
[PASS] multi-file upload wrote all files to disk
[PASS] multi-file upload preserved all file bytes
[PASS] GET /manageV2/media shows first batch filename (body contains 'HttpBatchA-83330.png')
[PASS] GET /manageV2/media shows second batch filename (body contains 'HttpBatchB-83330.pdf')
[PASS] GET /manageV2/media shows open-file link for non-image (body contains 'Open asset')
[PASS] GET /manageV2/media/:id/edit shows edit screen (body contains 'Edit media metadata')
[PASS] GET /manageV2/media/:id/edit pre-fills alt text (body contains 'HTTP upload hero')
[PASS] GET /manageV2/media/:id/edit shows replacement input (body contains 'replacement_file')
[PASS] POST /manageV2/media/:id update (HTTP 302)
[PASS] media update persisted alt text
[PASS] media replacement preserved mime type metadata
[PASS] media replacement preserved original file name metadata
[PASS] media replacement updated byte size
[PASS] media replacement overwrote stored bytes
[PASS] POST /manageV2/media/:id/delete (HTTP 302)
[PASS] media delete removed metadata row
[PASS] media delete removed stored file
[PASS] POST /manageV2/media PDF fallback upload (HTTP 302)
[PASS] PDF upload guessed the canonical mime type
[PASS] POST /manageV2/media rejects HTML upload (HTTP 415)
[PASS] HTML upload rejection shows policy message (body contains 'Unsupported upload type.')
[PASS] HTML upload did not persist metadata row
[PASS] POST /manageV2/media rejects upload larger than 10 MB (HTTP 413)
[PASS] oversize upload did not persist metadata row
[PASS] POST /manageV2/media isolates traversal filename (HTTP 302)
[PASS] traversal filename stored only under media uploads
[PASS] POST traversal fixture delete (HTTP 302)

--- Dashboard ---
[PASS] dashboard has Total posts row (body contains '<th>Total posts</th>')
[PASS] dashboard Total posts = 4 (body contains '<td>4</td>')
[PASS] dashboard Taxonomy card label (body contains 'Categories / tags')
[PASS] dashboard Taxonomy = 4 / 3 (body contains '4 / 3')
[PASS] dashboard has Recent posts (body contains 'Recent posts')

--- Public regression ---
[PASS] GET /health still 200 (HTTP 200)
[PASS] GET / still 200 (HTTP 200)

==========================================
 Results: 132 passed, 0 failed
==========================================
```
