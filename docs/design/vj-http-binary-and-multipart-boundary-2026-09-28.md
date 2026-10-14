# HTTP Binary Body and Multipart Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: Selected design partially implemented. This replaces the current
UTF-8-only request-body assumption for binary HTTP entities. It is a generic
Runtime capability, not a VJBlog upload adapter.

## Problem and evidence

`engine/src/http_runtime.rs` currently buffers `hyper::body::Incoming` into a
`BytesMut`, then requires `String::from_utf8`. Any request body containing
arbitrary binary bytes is rejected before the VJ handler runs. The replacement
HTTP ABI exposes only `Request.body: string`. VJBlog's Node control uses
Busboy, receives file content as byte buffers, validates binary signatures,
and writes those bytes to disk. Mapping file data through UTF-8 would corrupt
valid files or reject them, so the media mutation routes cannot be migrated
correctly on the current boundary.

## Decision

Add a generic immutable `std.bytes.Bytes` value backed by shared Rust byte
storage. Add a generic multipart representation to HTTP requests:

- `MultipartPart` contains `fieldName`, `fileName`, `contentType`, `text`, and
  `bytes`.
- Text fields have no file name, their decoded field value, and their exact
  encoded field bytes. File fields retain their filename and content type and
  carry exact file bytes; their text field is absent. Optional fields represent
  the source distinction directly, matching multipart parser metadata.
- `Request.body` remains the UTF-8 convenience view for JSON and ordinary text
  handlers. Multipart handlers use `Request.multipartParts` and never decode
  file bytes as text. For non-UTF-8 entities the convenience view is empty and
  `bodyBytes` remains authoritative.
- The transport parses multipart only when the request media type is
  `multipart/form-data`. Malformed multipart is rejected before handler
  interpretation but its stable error code is carried in `Request.multipartError`
  so each application owner can map it to its response contract. Parser
  internals are not exposed to application code.

The HTTP listener receives a configurable maximum entity size. The initial
replacement listener default remains 1 MiB for ordinary requests; VJBlog's
upload listener sets a documented 64 MiB total cap. Multipart parser limits
also bound file count, field count, part count, per-file size, and field size.
VJBlog retains its 10 MiB per-file validation. Exact defaults and overflow
responses are part of the HTTP design tests.

## Ownership and lifetime

Hyper owns network frames until the parser consumes them. Parsing builds
owned `Bytes` values. The host event queue transfers the request DTO by
ownership to the interpreter callback. VJ `Bytes` values share immutable
storage through reference-counted ownership; retaining one in a VJ value
extends the allocation lifetime safely past the callback. No VJ value borrows
from a Hyper frame or parser buffer. Dropping the final `Bytes` releases its
storage. Byte-to-string conversion is explicit and validates UTF-8; it never
lossily decodes.

## Behavior and failure rules

- Binary bytes are preserved exactly, including NUL and invalid UTF-8.
- Multipart field order and repeated fields are preserved.
- Request and per-part limits are checked before handing a complete part to
  VJ. Limit errors have typed transport outcomes so handlers can distinguish
  malformed input from size rejection.
- Cancellation or connection failure drops parser state and all owned partial
  buffers. No temporary file or database record is created by the generic
  parser.
- Multipart parsing occurs only on matching content types; JSON and ordinary
  text requests retain current behavior.
- VJBlog writes validated files with create-new semantics, persists metadata,
  and removes a newly written file if metadata insertion fails.

## Mature implementation mechanisms considered

Rust `bytes::Bytes` provides immutable, cheaply cloneable, sliceable shared
storage, matching the ownership and queue-transfer requirements. Rust `multer`
accepts asynchronous streams of `Bytes` and supports bounded multipart
parsing. Go's `mime/multipart.Reader` provides an iterator over parts and
explicitly applies part/header limits. The selected VJ boundary takes the
shared immutable buffer and bounded streaming parser ideas, while keeping
network and parser internals in the Runtime instead of exposing transport
objects to VJ.

The tradeoff is bounded buffering of each accepted upload before VJ receives
the callback. A streaming file capability could reduce peak memory for larger
files, but it would add async stream lifetimes and cancellation semantics to
the VJ language. With a 10 MiB per-file cap and a 64 MiB request cap, immutable
owned parts are the simpler first design. Measure memory under concurrent
uploads before increasing either cap.

## Implementation sequence

1. Add immutable byte values to the typed host ABI and VM value representation;
   define UTF-8 conversion, equality, display rejection, artifact encoding, and
   lifetime tests. `Bytes`, UTF-8 construction, indexing, slicing, prefix and
   containment operations, and filesystem byte writes now exist.
2. Add the multipart part type and typed `Request.multipartParts` field. Done.
3. Add bounded multipart parsing in the HTTP task before callback dispatch. Done;
   listener limits are configurable and malformed/oversized payloads map to 400/413.
4. Add ordinary TCP tests for boundaries split across Hyper frames, repeated
   fields, NUL/invalid UTF-8 payloads, malformed boundaries, all limits,
   cancellation, and exact byte equality. Current evidence covers ordinary
   binary multipart delivery, exact parser byte retention, and parser size/type
   failures; remaining transport cases are open.
5. Implement all four VJBlog media mutation routes in VJ and compare their
   real product-path responses, SQL state, and stored file bytes with the Node
   control.
6. Remove the four routes from the legacy Express owner after the replacement
   process tests pass. Run the complete route oracle before qualifying the
   application benchmark.

## Acceptance

The boundary is accepted only when exact binary round trips pass, every limit
is enforced without an unbounded allocation, malformed input fails before VJ
dispatch, normal text/JSON request tests remain unchanged, and Node/VJ media
mutation fixtures agree on status, JSON, SQL state, and file bytes. This design
does not claim current route parity or a performance result.

## Sources

- [Rust `bytes::Bytes`](https://docs.rs/bytes/latest/bytes/struct.Bytes.html)
- [Rust `multer` async multipart parser](https://docs.rs/multer/latest/multer/)
- [Go `mime/multipart` reader and limits](https://pkg.go.dev/mime/multipart)
