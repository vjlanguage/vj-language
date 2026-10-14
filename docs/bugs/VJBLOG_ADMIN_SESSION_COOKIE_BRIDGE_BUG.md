# VJ Blog admin session cookie bridge bug

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Date

- 2026-07-04

## Symptoms

- `POST /admin/login` with `admin / admin` returned `302 Found` and emitted `Set-Cookie`.
- The `sessions` table contained fresh non-revoked rows with future `expires_at` values.
- A follow-up request to `/admin` with the returned cookie still redirected back to `/admin/login`.

## Root cause

- This was not a VJ Blog handler bug and not a SQLite/session-repository bug.
- In libhv, the inbound `Cookie` header is parsed into `req->cookies` and is not guaranteed to remain inside `req->headers`.
- net_backend_libhv.cpp (unavailable retained target: `/Users/linkworld01/lab/vj/src/vm/net_backend_libhv.cpp`) only copied `req->headers` into the VJ event payload.
- [As a result, request.vj](../../stdlib/express/request.vj) received no `Cookie` header to parse, so `getCookie(req, "vjblog_session")` always returned `""`.
- Session creation succeeded, but session lookup during protected admin requests always behaved as unauthenticated.

## Fix

- Bridge libhv parsed cookies back into the event header payload inside net_backend_libhv.cpp (unavailable retained target: `/Users/linkworld01/lab/vj/src/vm/net_backend_libhv.cpp`).
- When `req->headers` lacks `Cookie`, the backend now synthesizes a standard `Cookie` header from `req->cookies` before building the VJ-side request event JSON.

## Expected behavior

- `admin / admin` logs in successfully in local development.
- The returned `vjblog_session` cookie is visible to VJ Express request parsing.
- `/admin` resolves the active session and renders the dashboard instead of bouncing back to `/admin/login`.
