# VJ Blog Root Route 404 Bug

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-04  
**Status:** Fixed  
**Severity:** High  
**Surface:** `vjblog` + `express` HTTP runtime on the libhv backend

## Summary

`vjblog` started successfully and several routes worked, but the public home page `GET /` returned the libhv default `404 Not Found` page instead of entering the VJ Express dispatch path.

At the same time:

- `GET /health` could succeed after runtime-root fixes
- `GET /admin/login` could succeed after runtime-root fixes
- only bare root `/` stayed broken

This made the failure look like a `vjblog` route-registration problem at first, but the real root cause was lower in the C++ HTTP backend glue.

## Symptoms

Observed runtime behavior:

- startup logs showed:
  - `Listening on http://localhost:3101`
  - `GET routes: /, /post/:slug, /health, ...`
  - `Server listening at http://0.0.0.0:3101`
- `curl -i http://localhost:3101/` returned the libhv built-in HTML 404 page
- `curl -i http://localhost:3101/health` returned a VJ-generated JSON response
- `curl -i http://localhost:3101/admin/login` returned a VJ-generated HTML response

Key diagnostic clue:

- the failing `404` body for `/` was the libhv stock page, not the VJ Express error path

That proved the request never reached the VJ route dispatcher for the root path.

## Root Cause

This bug had three separate issues discovered in sequence:

### 1. Wrong server lifecycle call in `vjblog/app.vj`

`vjblog` originally used `express/appServer.listen(...)`, which only starts the server and returns a handle.
It does not run the request event loop.

That was corrected to `express/appServer.run(...)`, which actually polls and dispatches HTTP requests.

This was an application/framework usage bug, not a language/runtime bug.

### 2. Wrong runtime-root resolution in `vjblog/src/web/handlers.vj`

The request-time config path was resolving the runtime root incorrectly, causing:

- wrong `root_dir`
- missing `content/`
- missing `media/`
- wrong SQLite location

That broke `/health` and `/admin/login` until the handler-side root calculation was aligned with the app entrypoint.

This was an application-layer ownership bug, not a C++ runtime bug.

### 3. Final root cause: libhv backend did not capture bare `/`

The actual remaining `GET /` failure lived in the C++ HTTP backend:

- file: src/vm/net_backend_libhv.cpp (unavailable retained target: `/Users/linkworld01/lab/vj/src/vm/net_backend_libhv.cpp`)
- the backend only registered:

```cpp
svr.service.Any("/*", ...)
```

In libhv, that catch-all route does **not** match the bare root path `/`.

So:

- `/health` and `/admin/login` were captured and queued into the VJ Express dispatch path
- `/` fell through to libhv's own default 404 page

This is the true final root cause for the home-page 404.

## Fixes Applied

### Fix 1: run the real event loop

File:

- vjblog/app.vj (unavailable retained target: `/Users/linkworld01/lab/vj/vjblog/app.vj`)

Change:

- switched from `listen(app, port)` to `run(app, port)`

### Fix 2: align request-time runtime root

File:

- handlers.vj (unavailable retained target: `/Users/linkworld01/lab/vj/vjblog/src/web/handlers.vj`)

Change:

- aligned `configForRuntime(...)` with the same root resolution contract used by the entrypoint

### Fix 3: register root path explicitly in libhv backend

File:

- net_backend_libhv.cpp (unavailable retained target: `/Users/linkworld01/lab/vj/src/vm/net_backend_libhv.cpp`)

Change:

- introduced one shared enqueue handler
- registered both:
  - `"/"`
  - `"/*"`

So the bare root request now enters the same VJ dispatch queue as every other route.

## Final Classification

This bug is **not** a VJ language semantics bug.

It is also **not** a VM/parser/type-checker/runtime core bug.

Final classification:

- `vjblog` application-layer lifecycle misuse: fixed
- `vjblog` runtime-root ownership bug: fixed
- **true final home-page 404 root cause:** C++ HTTP backend glue bug in the libhv route capture layer

## Verification Shape

Expected fixed behavior after rebuild:

```bash
zig build
$VJ_ARTIFACT_ROOT/bin/vj run vjblog/app.vj
curl -i http://localhost:3101/
curl -i http://localhost:3101/health
curl -i http://localhost:3101/admin/login
```

Expected result:

- `/` returns the VJ Blog public home page
- `/health` returns `200 OK`
- `/admin/login` returns `200 OK`

## Lessons

1. `express/appServer.listen(...)` is non-blocking and easy to misuse from app entrypoints.
2. `vjblog` must keep one authoritative runtime-root contract across bootstrap and request handlers.
3. Catch-all HTTP backend route registration must be checked against the actual backend matcher semantics; `"/*"` is not equivalent to `"/"` on libhv.
