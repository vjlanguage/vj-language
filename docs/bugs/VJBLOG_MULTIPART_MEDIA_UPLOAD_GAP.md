# VJ Blog multipart media upload gap

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Date

- 2026-07-04

## Symptoms

- `/admin/media/new` rendered a text-entry form instead of a browser file picker.
- Operators had to type `original_name`, `mime_type`, and `file_contents` by hand.
- The checked-in Stage 10 media flow looked complete in app-local tests, but the real browser/admin experience was still missing actual file upload behavior.

## Root cause

- The active `vjblog` media slice had only shipped a simplified text-write flow in media.vj (unavailable retained target: `/Users/linkworld01/lab/vj/vjblog/src/admin/handlers/media.vj`), not a real multipart upload contract.
- [The deeper blocker lived in the VJ Express request layer: request.vj](../../stdlib/express/request.vj) did not expose a supported `multipart/form-data` parsing path, so the app surface fell back to a fake textarea-based upload form.
- Stage 10 verification also leaned too heavily on `dispatchRequest(...)` proofs and did not require a live HTTP multipart gate, which let the simplified flow pass as “good enough”.

## Fix

- [Added real multipart parsing to request.vj](../../stdlib/express/request.vj), including file/field helpers for browser file uploads.
- Fixed a framework-layer multipart bug where lowercasing the full `Content-Type` header also lowercased the multipart boundary token and broke part matching.
- Replaced the fake textarea upload form in media.vj (unavailable retained target: `/Users/linkworld01/lab/vj/vjblog/src/admin/handlers/media.vj`) with a real browser file input and `multipart/form-data` submission path.
- Upgraded the live HTTP admin regression script test_admin_http.sh (unavailable retained target: `/Users/linkworld01/lab/vj/vjblog/tests/integration/test_admin_http.sh`) so it now proves `curl -F` upload, disk write, SQLite metadata persistence, and admin list rendering through the real server.

## Expected behavior

- `/admin/media/new` renders `<input type='file'>`.
- Browser and `curl -F` multipart uploads both persist a real media row and a real disk file.
- Media upload is now a product-grade admin flow rather than a text-entry stand-in.
