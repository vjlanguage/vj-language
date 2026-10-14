# VJBlog Media Mutation Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: First implementation integrated; full Node/VJ route equivalence is not
yet established.

## Owner and interface

`mediaMutationRoutes.vj` owns `POST /api/v1/admin/media`,
`PATCH /api/v1/admin/media/:id`, `DELETE /api/v1/admin/media/:id`, and
`POST /api/v1/admin/media/bulk`. It receives the application-owned database,
storage root, and validated login configuration. It calls the authentication
owner before examining request content or resource identifiers. It does not
import the retired Express mutation handler, legacy repository, or upload path
helpers.

The Runtime owns bounded HTTP body collection and multipart syntax. It transfers
immutable file bytes and parser error codes in the typed `Request` DTO. The
application maps those errors into route-specific JSON responses. The Runtime
does not decide VJBlog error bodies or expose parser objects to VJ.

## Invariants

- Multipart file bytes are never decoded as text. MIME and signature checks
  operate on `Bytes`; suspicious ASCII markers use a case-insensitive byte
  search.
- The listener caps total request size at 64 MiB; each multipart part is bounded
  to 10 MiB. The handler checks the same 10 MiB file contract before storage.
- Stored names are generated from a sanitized base name, extension, and random
  UUID. Upload creation uses exclusive file creation. Database `storage_path`
  values stay under `/media/uploads/`; reads and deletes reject traversal names.
- Metadata updates use parameterized SQL. An upload whose metadata insert fails
  removes the newly created file. Update/delete validation ordering follows the
  Node oracle.
- The four routes are registered by one replacement route constructor. Their
  ordinary product-path test covers successful upload, metadata update, file
  replacement, bulk update/delete, direct deletion, stored bytes, and unique
  upload paths.

## Error and side-effect behavior

Authentication precedes content-type, multipart, ID, and body validation.
Malformed multipart becomes `invalid_request`; a per-file limit becomes
`payload_too_large` with the operation-specific message. Unsupported extension,
MIME disagreement, suspicious script content, and invalid signatures become
`unsupported_media_type`. Missing metadata returns 404 before parsing a PATCH
body. Bulk operations retain the Node order and count only existing records.

Filesystem and SQLite cannot participate in one atomic transaction. Upload
creation therefore writes a unique file first and compensates by removing that
file if the metadata insert fails. Replacement writes the existing file before
the size/alt-text update, matching the oracle's observable ordering. Delete
removes the stored file before detaching references and deleting metadata, also
matching the current control. Any claim beyond those tested failure paths stays
unverified.

## Research decision

The design uses Rust's immutable shared `Bytes` ownership and bounded multipart
parsing, then transfers owned data through the HTTP callback boundary. File
creation uses the standard exclusive-create invariant (`create_new`) rather
than a check-then-write race. These mechanisms fit VJ because they preserve
binary data, bound parser work, and make collision behavior explicit without
exposing Rust transport types in the language API. Buffering uploads trades
streaming peak memory for simpler cancellation and lifetime rules; concurrent
upload memory must be measured before the limits are raised.

## Acceptance

The ordinary `vj run` VJBlog entry now exercises successful upload,
metadata-only update, replacement, deletion, and both bulk operations. Exact
replacement bytes, returned metadata, and unique file paths are checked. This
product-path test also verifies authentication before content validation,
missing-row validation before malformed PATCH JSON, malformed multipart
mapping, and rejection of an invalid PNG signature. Remaining negative cases
include the per-file limit, duplicate replacement files, traversal inputs, SQL
write failures, filesystem failures, and media-reference cleanup. The focused
Node handler suite passes, but no full differential run compares both runtimes.
No performance result is claimed.
