# C++ HTTP Host Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: B ordinary-source HTTP listening and filesystem execution are implemented and have correctness evidence. Complete application execution and equivalent application performance remain incomplete.

The following sections record successive checkpoints. Earlier statements about missing capabilities describe their checkpoint; the latest sections and evidence determine current qualification.

## Host signature representation blocker

The ordinary B `cppCapturedAsyncHandler.vj` probe passes: a captured handler stored in a Route returns Task<int>, and main awaits that task with Int(42). This establishes the callable/task component, not HTTP transport.

`VJCompilerHostContract` now refers to stable type IDs backed by a compiler-owned static type graph for primitive, Array, and Nullable shapes. Its previous three-parameter array has been replaced by exact-length static parameter ranges with derived arity. Host publication now follows declaration signature resolution; its resolver now also supports canonical public nominal records and Function/Task edges. The graph now expresses public nominal records, a Function whose result is Task<Response>, and a Task<void> service result. Real host declarations and the four-parameter rate-limit operation are not registered. The intrinsic.http source provider remains absent. Removing the parameter limit does not resolve nominal and callable types.

The parameter-range change is implemented in the registry, semantic builtin publication, and product signature matching. Semantic registration reuses temporary parameter storage across declarations. A constexpr four-parameter contract check and consistency checks for every existing contract pass. Fresh B product/frontend and CMake builds pass; all eight CTests and the ordinary std.bytes source fixture pass. This does not register an HTTP host or establish four-parameter source execution. No Rust code changed.

The replacement host-signature representation must be an owned type-expression graph: primitive leaves, public nominal declaration references, array/nullable/Task constructors, and Function edges. Parameters use an exact-length range. Contract publication occurs after canonical module declarations and nominal identities are available, before body checking or side effects. Resolve public records from their canonical std.httpTypes declaration owner; do not duplicate nominal structs in intrinsic.http or substitute anonymous lookalikes. Validate every required declaration, type edge, arity, and capability identity before publishing a host callable. The execution-facing result uses the same owned checked type graph as source functions.

Keep the transport gate explicit until a real implementation binds and listens. No completed fake Task, dummy intrinsic.http service, or benchmark-specific source module is permitted. Acceptance must cover unused-body type errors, wrong nominal records, wrong handler signatures, source-name spoofing, actual bind failure, request/response semantics, and shutdown lifecycle. Post-declaration publication and semantic nominal/Function/Task resolution are implemented. Binding those signatures to real execution hosts remains incomplete. No Rust changes were made.

## Shared host type graph checkpoint

The compiler-owned graph now defines the existing nine host type identities, including nested string arrays and nullable primitives. Semantic publication constructs types from its edges; product binding matches IR using the same edges. The former duplicated switches for composite shapes are removed. Compile-time graph validation rejects invalid edges and cycles, keeping recursive traversal bounded. ABI IDs remain unchanged.

Fresh B product/frontend and CMake builds pass. Eight CTests pass, and ordinary source probes cover query-pair nested arrays, Bytes with nullable Int, nullable environment lookup, and the task-returning captured handler. The nullable environment probe establishes an optional return path, not an independent payload-content assertion. [Commands, source/binary hashes, expected traces, and raw output](../plan/evidence/cpp-host-type-graph-2026-09-30.json).

The graph currently owns static primitive and unary-constructor descriptors only. It is not yet the complete nominal/Function/Task signature graph required by HTTP, nor a dynamically constructed program type graph. Real HTTP and every complete-application performance result remain unqualified. Read-only review found no actionable issues. No Rust code was edited or built.

## Canonical HTTP declaration owner

The protocol records and Handler alias now live in `std.httpTypes`, a source module with no host imports. `std.http` imports and reexports these declarations and implements the service API; it no longer redeclares their shapes. The intended dependency graph is `std.http -> intrinsic.http -> std.httpTypes`, with `std.http -> std.httpTypes` for the public exports. Only the final edge and the public facade refactor exist today; intrinsic.http remains absent.

This supersedes the earlier requirement that std.http itself define the nominal records. Reexports expose the original defining identity instead of introducing duplicate nominal records. [Rust's use declarations](https://doc.rust-lang.org/reference/items/use-declarations.html) illustrate this separation between public paths and defining items; VJ implements it through its existing checked source reexports. The design trades one small source module for acyclic declaration ownership. No startup benefit has been measured.

The C++ graph preparation in `src/main.cpp` promotes declarations in dependency-first order and rejects cycles. An intrinsic module importing std.http would create a cycle once std.http imports that intrinsic. Splitting the protocol owner removes that proposed cycle at the source architecture boundary rather than weakening cycle checks or publishing anonymous lookalike types.

Ordinary B validates a facade reexporting the real protocol types, a Request containing headers and binary data, a captured Handler stored in a Route, and an awaited Task<Response>. The result is Int(42). The fixture facade has no service declarations: it verifies reexport identity without pretending to provide HTTP. A separately declared Response-shaped record with the same field types is rejected inside an unused function before stdout effects. [Raw evidence and hashes](../plan/evidence/cpp-http-protocol-types-2026-09-30.json).

## Typed absence at record initialization

The protocol fixture exposed a checked IR boundary defect: an explicit null record initializer remained a legacy void-pointer constant despite its nullable field declaration. In the C++ product path, a null initializer now produces `IR_OPTIONAL_NONE` with the field's exact nullable type. Literal refinement preserves that context-derived type. Lowering admits reference absence for String and Bytes; the runtime returns canonical Null without allocation. Reference wrapping and unwrapping remain separate handle operations and are not admitted through primitive boxing.

A Bytes? field initialized with null returns canonical Null (tag 1, payload 0) through ordinary B execution. Unit coverage rejects arguments to None and rejects reference wrapping through the primitive optional host. Instruction ownership transfers to the block before temp allocation, including failure paths. These are record-construction gates, not evidence of arbitrary null expressions, HTTP host publication, or full application performance. Fresh B product/frontend builds and all eight CTests pass. Review found an allocation-failure ownership leak, which was fixed before final verification. The evidence retains an initial test failure caused by shared test sentinel state and the passing rerun after test isolation. Final review found no further issues.

## Host publication phase

C++ compiler hosts are no longer registered in the initial primitive builtin environment. The type-resolution pass first collects imported identities and resolves declaration signatures, then publishes compiler hosts, validates interface conformance, infers global initializers, and checks bodies. This establishes the phase needed for a nominal host resolver; the current resolver still has no nominal or Function/Task nodes.

The former declaration-resolution walk mixed variable annotations with initializer checking and lambda-body analysis. Moving publication after that walk alone was insufficient. C++ signature-only resolution now suppresses those initializer checks, including through exported declarations. A subsequent full-program global-variable inference walk runs after host publication. Deferred body materialization keeps existing capabilities and does not repeat global initializer inference.

Existing source declarations and imported aliases retain their names. Publication skips occupied names and cannot convert an ordinary source function into a host capability. An ordinary-source function with both the exact host spelling and the exact String-to-String signature executes its source body, not environment lookup. This is stronger provenance evidence than a different-signature spoof alone.

Frontend regressions cover a direct typed global initializer and both annotated and inferred global host-calling lambdas. These use an actual standard-module source context and perform semantic checking without executing I/O. Fresh B product/frontend builds pass. Seven ordinary B probes pass, including the expected unused-body nominal rejection before effects. [Commands, hashes, outputs, and acceptance checks](../plan/evidence/cpp-host-publication-phase-2026-09-30.json).

Review caught the premature initializer check and the implementation was split accordingly. The initial new frontend test used a virtual path without a filesystem project root; its source context was corrected and the test passed. HTTP listener execution and complete-application performance remain unqualified. No Rust code was edited or built.

## Canonical nominal and callable resolution checkpoint

The compiler-owned static graph now contains 18 stable IDs. IDs 1–9 preserve existing host ABI identities; additional nodes reference the six std.httpTypes records, Task<Response>, Task<void>, and Function(Request) -> Task<Response>. Function parameter edges and result edges share the same graph. Compile-time DFS validates child IDs, parameter cycles, nominal metadata, and node kinds. This graph describes host signature requirements; it does not register transport capabilities.

`vj::semantic::resolve_compiler_host_type` requires an already finalized defining module in the compilation session. It does not load source, accept a source-scope lookalike, or reconstruct records. Nominal resolution checks the public module symbol, struct declaration, exact defining module path, declaration byte offset, and declaration name, then returns the defining owner's Type pointer. Array, Nullable, Task, and Function constructors allocate in the analyzer context and borrow those canonical leaves for the session lifetime. Per-resolution memoization shares repeated nodes.

Host publication now stops before body checking if a required type or symbol cannot be published. Existing contracts still use the original primitive shapes. The product execution matcher rejects new nominal/Function/Task cases until a compiler-owned resolved IR contract is supplied; accepting spelling or path suffixes at execution would weaken the canonical boundary.

Frontend tests establish canonical pointer reuse despite a local Request name, rejection before module readiness, rejection of altered declaration origins, exact Handler equality, Task<void>, and ownership of converted IR metadata after source analyzers and modules are destroyed. Invalid-kind, invalid-child, invalid nominal metadata, and parameter-cycle tests exercise the graph validator. Fresh B product/frontend and CMake builds pass; eight CTests and four ordinary-source checks pass, including expected unused-body rejection. [Raw evidence and hashes](../plan/evidence/cpp-host-nominal-resolution-2026-09-30.json).

The initial build exposed a declaration namespace mismatch, which was corrected. Review identified acceptance of an invalid node kind; the validator and its negative test were corrected. Final review found no remaining actionable issue. Real intrinsic.http, external task settlement, listener lifecycle, complete applications, and all A–E performance qualification remain incomplete. No Rust edits or builds occurred.

## Required application contract

`std.http` requires a typed `ServerConfig`, a callable `Handler` returning `Task<Response>`, buffered requests, ordered headers, exact binary body bytes, multipart file bytes, nullable multipart metadata, and a process-local rate limiter. `std.httpRouter` stores captured handlers and invokes them after route matching. These are requirements of the representative application, not optional benchmark features.

The C++ frontend publishes the distinct Bytes type and std.bytes source APIs. The shared ValueStore owns immutable binary buffers. Request bytes must remain binary; text decoding is separate from wire ownership. Source integration evidence is recorded below.

## Ownership and lifecycle

- One runtime owner holds the checked program, value store, scheduler, and I/O loop. Socket callbacks run on that owner. Worker completions publish messages to the owner and never mutate VJ values directly.
- Transport callbacks borrow parser input only during the callback. Requests passed to VJ must own their method, target, headers, and body. The raw body remains binary; decoding a text field is an explicit operation.
- A handler closure and request are roots while dispatch is pending. The completed response remains rooted until the transport has consumed or copied its bytes. Aborted clients invalidate the connection generation and release transport roots; later handler completion must not access an aborted response pointer.
- `serve` returns a real externally pending `Task<void>`. Bind failure rejects that task with its cause. Successful readiness follows a successful listen operation. Returning a fabricated completed task cannot establish readiness.
- Destruction closes listeners and connections, cancels pending I/O, drains close callbacks, then destroys the scheduler and values. Host callbacks must never retain destroyed owners.

## Binary storage decision

The shared C++ ValueStore now has a distinct immutable Bytes heap kind backed by contiguous `uint8_t` storage. Construction copies the supplied span. Copying an immutable value shares its stable handle; there is no public mutation operation. A borrowed byte view expires on collection of the value or destruction of the owner. Typed records and arrays distinguish Bytes from String, and nullable Bytes accepts only canonical null or a valid binary handle.

Binary buffers use the checked arena/slot/generation handle and collector. Their payload has no VJ references, so marking reaches the buffer through request/record/array roots and performs no payload scan. No UTF-8 validation, replacement, or conversion occurs. Semantic types, IR/CFG descriptors, host construction, and std.bytes source APIs are connected; HTTP request construction is still incomplete.

## Mature implementation comparison

[libuv's design](https://docs.libuv.org/en/v1.x/design.html) uses single-threaded nonblocking network I/O with platform pollers. Its loop and handle APIs are owner-thread APIs except where documented. This fits the C++ scheduler's existing single-owner model; thread-per-request execution would introduce concurrent VJ mutation and a second scheduling owner.

[Node's HTTP API](https://nodejs.org/api/http.html) separates message parsing from application handling and exposes framing and header behavior. [Node's llhttp declarations](https://github.com/nodejs/node/blob/main/deps/llhttp/include/llhttp.h) retain strict framing checks. VJ must delegate incremental HTTP framing to a mature parser and preserve limits, duplicate-header behavior, chunked bodies, malformed-message rejection, and connection lifecycle.

The repository's vendored uWebSockets/uSockets is another eligible transport, independently of legacy VJ wrappers. Its borrowed request/response callbacks, aborted-response lifecycle, thread-local loop, and write backpressure must be reconciled with the ownership rules above before selection. Reusing third-party transport code does not authorize retaining the legacy VM or host bridge. The transport implementation choice remains pending this comparison; no throughput benefit is assumed from library selection.

## Work order and acceptance

1. Admit Bytes through complete static checking, checked IR, CFG representation, layouts, all five execution strategies, and `std.bytes`; preserve binary data across calls and suspension.
2. Resolve HTTP nominal types and callable signatures through their defining owner without circular synthetic declarations or Any signatures.
3. Connect real nonblocking transport to the scheduler, including handler spawn, external task settlement, pending roots, errors, disconnects, backpressure, and shutdown.
4. Verify ordinary-source listeners against Node for valid and malformed framing, duplicate headers, binary bodies, multipart uploads, async handlers, and aborted clients.
5. Run the complete equivalent application and measure cold/hot startup, valid requests, throughput, p95, CPU per response, and memory separately for flags A–E. Unit tests and transport-only experiments cannot satisfy this gate.

Every A–E full-application metric remains Unknown. Rust source, FFI, Cargo configuration, and Rust build paths are outside the authorized implementation scope.

## Historical binary type admission checkpoint

The C++ frontend now reserves Bytes as a compiler-owned leaf, captures it in the owned checked type graph, and maps Bytes/NullableBytes aggregate fields to exact runtime descriptors. Nullable wrappers and two-member Null unions preserve binary versus text identity. Lowering validates every load, store, phi input, and non-Void direct-call result against its checked type rather than only checking machine representation. Immutable binary parameters and returns share handles without invoking record or array copy helpers.

The static source fixtures validate binary signatures, including Task<Bytes>, and reject an unused function returning Bytes as String before effects. These fixtures do not construct a binary value or prove async binary transport. Standard bytes hosts, explicit binary source operations, optional integer representation for byteAt, and real HTTP services remain incomplete. See the binary type bridge evidence file for fresh A–E correctness runs; application performance remains unmeasured.

## Ordinary binary source prerequisite update

The public std.bytes module now executes through all five ordinary C++ product flags for synchronous correctness fixtures. B additionally validates Bytes and optional Int task results across two awaits. This supersedes the earlier checkpoint's source-registration limitation. See [source integration evidence and limits](vj-cpp-bytes-source-integration-2026-09-30.md). Real HTTP services remain absent; a fresh VJBlog API probe still fails on intrinsic.http during static graph preparation. No HTTP or full-application performance claim is made.

## Checked IR nominal anchor checkpoint (2026-09-30)

The C++ compiler now publishes canonical nominal declaration anchors into owned checked IR. The execution boundary uses a shared matcher for declaration provenance, function signatures, and task results. Regression coverage includes missing anchors, duplicate anchors with a null first entry, variadic handlers, changed declaration offsets, idempotent publication, and matching after source owners are destroyed. The frontend build and eight C++ CTests pass.

This is component correctness evidence. Real HTTP host capabilities and externally pending service task lifecycle remain incomplete. Runtime aggregate layout validation is a separate requirement. All equivalent complete-application startup and runtime metrics remain **Unknown**. No Rust source or Cargo build was used in this checkpoint. Evidence: `docs/plan/evidence/cpp-host-ir-nominal-anchors-2026-09-30.json`.

## Owner-thread host callable dispatch checkpoint (2026-09-30)

The B scheduler exposes `vj_cpp_task_scheduler_spawn_callable` and `vj_cpp_task_scheduler_task_result`. Host dispatch and source async calls share one activation creation path with the same closure globals and capture installation. Dispatch requires an exact checked callable signature, matching live value owner, valid arguments, and a nonterminal root. It enqueues the invocation rather than running a second executor. Polling preserves output on pending and failed reads; a fulfilled result is borrowed while its scheduler and value owner remain alive.

A synchronous callable returning a Task produces that Task as the invocation result. The host must read the invocation result and then observe the returned Task explicitly. The API does not flatten source Task semantics. Both this shape and directly asynchronous captured code pass regression coverage while an external Task<void> service is parked. A host-retained callable survives coordinated collection when supplied as a host root. Transport owners must keep such roots until their callbacks can no longer dispatch.

Task publication now rolls back when ready-queue allocation fails. Read-only review identified this failure path and the initial async-only restriction; both were resolved. The C++ product/frontend build and eight CTests pass. Ordinary captured-handler and HTTP protocol-type fixtures still execute. These fixtures contain no sockets. This checkpoint provides the dispatch boundary only; real transport, checked host aggregate marshalling, error/abort/backpressure lifecycle, and task reclamation remain incomplete. A, C, D, and E have not gained this scheduler capability. All complete-application performance metrics remain **Unknown**.

The single-owner dispatch boundary follows [libuv's loop ownership and nonblocking network I/O model](https://docs.libuv.org/en/v1.x/design.html). This is a design fit, not evidence of measured performance. Evidence: `docs/plan/evidence/cpp-host-callable-dispatch-2026-09-30.json`. No Rust code or Cargo build was used.

## Real C++ transport checkpoint (2026-09-30)

The C++ implementation now owns a buffered HTTP transport over the vendored uWebSockets/uSockets sources. This supersedes the pending transport choice above. The transport uses mature framing and socket eventing directly, without calling legacy VJ networking wrappers. It owns request metadata, duplicate headers, binary body bytes, pending output, and callback request identities. Parser and response pointers do not cross its public boundary. The owner thread creates, drives, closes, and destroys the transport. One live transport owns the thread-local uWebSockets loop; multi-listener/multiple independent loops are not supported by this component yet.

The alternative was a new libuv plus llhttp integration. Both fit single-owner I/O; the selected implementation already has vendored framing, body callbacks, aborted responses, and write-offset retry machinery. A separate parser/socket integration would require maintaining those joins before the same application gates. This is an implementation and ownership decision, not a measured performance advantage. Official examples demonstrate the [request/listen/run API](https://github.com/uNetworking/uWebSockets/blob/master/examples/HelloWorld.cpp); the checked-in source is authoritative for this implementation.

Request dispatch occurs after the buffered body finishes and stays within the configured byte limit. Response output is retained until `tryEnd` completes or the peer aborts. Writable callbacks resume from the reported write offset. HEAD and 204/304 suppress body bytes. The transport owns length/framing headers and rejects caller-supplied Content-Length or Transfer-Encoding. Closing is deferred until the active callback has flushed its corked output; destruction drains that callback before destroying contexts and the loop. Close cancels active connections; it does not promise graceful draining of unfinished responses.

Real socket regression tests cover embedded NUL bytes in chunked requests, duplicate headers, bodyless responses, bind failure, request body limits, abort invalidation, and exact completion of an 8 MiB output to a delayed reader. The delayed-reader test does not count writable retries and is not a benchmark. The B product/frontend build and all nine CTests pass on macOS ARM64. Constructor owner publication and bodyless framing issues found during review were fixed. The initial immediate-close test failure is retained as evidence of the corked-output lifetime defect.

`intrinsic.http`, checked VJ aggregate marshalling, multipart interpretation, handler settlement integration, task reclamation, and application lifecycle are still incomplete. The source is included in the C++ product build and the Unix CMake build, but no VJ host calls it yet. Other strategy/platform builds require their own validation. No complete-application metric is qualified; all A–E startup and runtime results remain **Unknown**. Evidence: `docs/plan/evidence/cpp-http-transport-2026-09-30.json`. No Rust code was edited or built.

## Checked HTTP response extraction checkpoint (2026-09-30)

`HttpResponseValues` binds compiler-published Response declaration anchors to the program-owned checked graph and store-local layouts. It verifies Response provenance, the nested Header declaration provenance, exact field schemas, dynamic header arrays, and the live value owner. Field positions come from checked names rather than fixed offsets. Extraction validates handles and layouts, accepts final statuses 200 through 599, preserves duplicate header order, and copies body/header bytes into a transport-owned response. Transport framing/header checks remain the transport owner's responsibility.

`ValueStore::inspect_record_field` and `inspect_array_element` perform read-only host inspection without creating source value-semantic copies. Borrowed aggregates must remain rooted through their parent, must not be mutated, and must not be published into source execution as copies. Existing source getters continue to create COW copies. A regression confirms extraction does not increase ValueStore allocation_count; this is an allocation invariant, not measured application speedup.

The component test uses synthetic checked IR with explicit declaration anchors and reordered field layouts. It covers duplicate headers, embedded NUL body bytes, absent anchors, altered declaration offsets, foreign owners, mismatched layouts, invalid statuses, expired handles, and source COW preservation. The B product/frontend build and ten CTests pass. Read-only C++ review found no actionable issues. Evidence: `docs/plan/evidence/cpp-http-response-values-2026-09-30.json`.

The extractor is not yet called by a product HTTP host. Request construction, multipart interpretation, intrinsic.http capability publication, scheduler/transport settlement and lifecycle integration, and task reclamation remain incomplete. All complete-application startup/runtime metrics for A–E remain **Unknown**. No Rust code was edited or built.

## Checked listener configuration checkpoint (2026-09-30)

`HttpServerConfigValues` binds the compiler-published ServerConfig declaration to the owned checked graph and store-local layout. It verifies the exact host/port/maxRequestBodyBytes schema and derives positions from field names. Read-only extraction copies the host, accepts ports 0 through 65535 and nonnegative body limits representable by size_t, and rejects empty or NUL-containing hosts. Address syntax/resolution and bind failure remain transport responsibilities. Zero port requests an ephemeral listener; zero body limit admits only empty bodies.

Response and configuration binding now share nominal anchor uniqueness, provenance, and field-index validation through `checked_host_record.hpp`. Source value semantics are unchanged. Tests use reordered synthetic checked fields, feed extracted configuration into a real transport listener, and verify invalid values, schemas, owners, anchors, layouts, offsets, and expired handles. Extraction adds no ValueStore allocations. The B CMake build and eleven CTests pass, including the response regression after shared-helper extraction. Read-only C++ review found no actionable issue.

This validates component integration into the transport listen API, not a VJ source server. The product HTTP host, request/multipart conversion, scheduler/transport lifecycle, and task reclamation remain incomplete. No Node.js-relative application performance result is established. All A–E complete-application metrics remain **Unknown**. No Rust source or Cargo build was used. Evidence: `docs/plan/evidence/cpp-http-server-config-values-2026-09-30.json`.

## Checked Request construction checkpoint (2026-09-30)

`HttpRequestValues` binds the compiler-published Request declaration, its Header and MultipartPart fields, and their store-local layouts. A shared `CheckedHostRecordBinding` validates canonical provenance, exact field names/types, and conflicting layout identities. Request binding additionally verifies dynamic array element identities and nullable String metadata.

Construction requires explicit decoded text, raw body bytes, decoded multipart fields/file bytes, and an optional multipart error. It does not parse wire data. UTF-8 text and multipart result consistency are checked before allocations. All fields are initialized through checked layouts before publishing a Request. Raw body/file bytes use Bytes without text conversion. Construction is synchronous and contains no GC safepoints; on allocation failure, intermediates remain collectible and no complete Request is published. The caller must root the returned Request before a collection point.

Synthetic checked-IR tests cover reordered fields, duplicate headers, NUL/high-byte binary values, nullable multipart metadata, independent body text/bytes, tracing through a retained Request root, invalid text/result combinations, foreign owners, and altered nested declaration offsets. The B CMake build and twelve CTests pass. Read-only C++ review found no actionable correctness issue. Evidence: `docs/plan/evidence/cpp-http-request-values-2026-09-30.json`.

Inspection of the vendored uWebSockets Multipart.h found that its boundary parsing is explicitly simplified, body input is modified, and completion/errors share nullopt. It is not selected for the product multipart decoder. No claim is made that raw multipart requests are supported. Actual text decoding, multipart interpretation, intrinsic.http publication, scheduler/transport lifecycle integration, and task reclamation remain incomplete. All complete-application A–E performance results remain **Unknown**. No Rust code was edited or built.

## HTTP text decoding checkpoint (2026-09-30)

`http_utf8_text` implements replacement decoding using the [Encoding Standard's UTF-8 byte-state rules](https://encoding.spec.whatwg.org/#utf-8-decoder). Invalid prefixes emit U+FFFD, the offending byte is reprocessed, and a truncated valid prefix emits one replacement. BOM is preserved to match the tested Node Buffer conversion. `http_latin1_text` maps every metadata octet to its Unicode code point and emits UTF-8. Raw body/file Bytes remain separate and unchanged.

An exact differential comparison with local Node v24.14.1 matched 72,192 framed outputs totaling 373,204 bytes. The corpus includes every one-byte input in UTF-8 and Latin-1, every two-byte UTF-8 input, and restricted continuation-boundary cases for E0/ED/F0/F4. Tests also cover BOM, NUL, supplementary characters, invalid suffixes, and truncated prefixes. This is correctness evidence, not a benchmark or a proof covering all arbitrarily long byte strings. The B CMake build and thirteen CTests pass. Read-only C++ review found no actionable issue. The evidence JSON includes the exact reproduction script and source/corpus hashes: `docs/plan/evidence/cpp-http-text-decoding-2026-09-30.json`.

The [multipart-parser-c upstream](https://github.com/iafonov/multipart-parser-c) describes callback-based streaming parsing derived from node-formidable. It is a candidate under evaluation, not a selected or qualified product dependency. Binary data, completion versus truncation, parameter grammar, limits, and malformed inputs require validation before adoption.

The text helpers are not yet called by a product HTTP host. Raw multipart parsing, intrinsic.http capability publication, scheduler/transport lifecycle, and task reclamation remain incomplete. All complete-application performance metrics for A–E remain **Unknown**. No Rust code was edited or built.


## C++ multipart framing checkpoint (2026-09-30)

The multipart-parser-c candidate at revision `772639cf10db6d9f5a655ee9b7eb20b815fab396` is rejected. A reproducible binary payload containing `\r\n--boundaryX` returns only 4 of 20 payload bytes and stops at byte 75 of 95. Its state machine notifies part completion before validating the delimiter suffix. The probe and source hash are preserved in `docs/plan/evidence/cpp-http-multipart-framing-2026-09-30.json`; the dependency was not vendored.

`engine/cpp/include/vj/http_multipart_framing.hpp` implements buffered raw-part framing. It follows the complete delimiter-line validation principle in [Go mime/multipart](https://go.dev/src/mime/multipart/multipart.go). Prefix lookalikes remain binary data. Preamble and epilogue are accepted; the final delimiter is mandatory, errors return no partial result, and returned views borrow the unchanged body. Boundary length, part count and header byte limits are checked. This component uses CRLF framing; MIME header syntax and parameter interpretation belong to the subsequent decoding layer. A malformed part cannot swallow another part's delimiter into its headers.

The B CMake build and 14 CTests pass, including binary NUL, prefix lookalikes, empty and multiple parts, truncations, malformed headers, and limits. C++ review identified the intervening-delimiter case, which was fixed and covered. This is component correctness evidence, not a performance benchmark. Header/disposition decoding, product HTTP host integration, lifecycle/task reclamation, and full-application qualification remain incomplete. All A-E complete-application performance metrics remain **Unknown**. No Rust code was edited or built.


## C++ multipart and wire request decoding checkpoint (2026-09-30)

`http_multipart_decoding.hpp` now converts buffered raw parts into owned field/file metadata, text, and binary bytes. MIME parsing follows the token, quoted-string and duplicate-parameter principles in [Go mime.ParseMediaType](https://go.dev/src/mime/mediatype.go): names are case insensitive, values preserve case, quoted escapes are consumed, equal duplicates are accepted and conflicting duplicates are rejected. The implemented HTTP subset is explicit; it does not claim full Go MIME compatibility.

`http_decode_request` connects transport request bytes to `HttpRequestValueInput`. Metadata uses Latin-1 octet mapping, bodies/text use the verified UTF-8 replacement decoder, and body/file bytes remain unchanged. Ordered duplicate headers are preserved. Duplicate request Content-Type is reported as a decoding error. A multipart failure produces `multipartError` and an empty parts array; it never publishes a successfully decoded prefix. Filenames remove directory components using both slash conventions. Non-UTF-8 text charsets, the `_charset_` default-charset field, extended disposition parameters, and transfer encodings are explicitly rejected. These are current coverage gaps, not completed multipart compatibility.

Tests exercise raw multipart decoding followed by checked Request allocation, malformed multipart error allocation, binary NUL/high bytes, quoted/escaped parameters, duplicate headers/parameters, late-part errors, and unsupported encodings. The B build and 15 CTests pass; after extending rejection coverage, both affected tests pass again. Read-only C++ review found no actionable issue in this declared subset. Evidence: `docs/plan/evidence/cpp-http-multipart-decoding-2026-09-30.json`.

The conversion is not yet invoked by an ordinary product HTTP host. Intrinsic capability publication, socket/scheduler ownership, async handler settlement, and task reclamation remain incomplete. All A-E complete-application startup/runtime results remain **Unknown**. No Rust code was edited or built.


## C++ scheduler host ownership checkpoint (2026-09-30)

The B scheduler now accepts one product host owner's complete retained root set through `set_scheduler_host_roots`. Publication copies and validates before swapping: foreign/stale heap handles, invalid callable owners, and invalid Task handles cannot replace the previous set. Constants and retained host roots enter both automatic coordinated GC and host-call root snapshots. The owner must publish the complete set and remove completed/aborted request roots; the API does not itself implement request lifecycle.

A lifecycle defect was corrected: fulfilled Function results now enter scheduler root tracing. Scheduler-created executions may return captured closures because shared globals remain alive; they use Task-result roots instead of adding returned closures to the direct-execution permanent external-root list. Independent execution APIs retain their existing escape restrictions. Task objects and results still remain retained until scheduler destruction; task reclamation is a separate unfinished requirement.

Tests verify captured handlers while the service Task is pending, atomic rejection of foreign/stale roots, retained heap readability through GC, reclamation after removing host roots, and a settled captured callable result surviving coordinated GC. Initial fixture failures exposed missing exact-result metadata and the standalone escape rule; both were resolved before final verification. The B CMake suite passes 15/15; the affected scheduler test passes again after adding the release assertion. The ordinary C++ compiler build and `test-cpp-frontend` pass with `-Dcpp-solution=cpp-typed-slot-interpreter`. Read-only C++ review found no remaining actionable issue. Evidence: `docs/plan/evidence/cpp-scheduler-host-roots-2026-09-30.json`.

Actual HTTP host publication, scheduler/socket ownership and Task reclamation remain incomplete. No complete application is qualified and all A-E startup/runtime metrics remain **Unknown**. No Rust source or Cargo build was used.


## C++ fixed-window HTTP policy checkpoint (2026-09-30)

`HttpRateLimitStore` implements the process-local fixed-window state required by `std.http.rateLimitConsume`. Scope, remote address and window duration form an exact tuple key. The first request starts a window; expiry is inclusive at the deadline. Denied requests do not increase the count. Maximum zero denies all; negative maximum and nonpositive windows reject. Product calls use `steady_clock`, with monotonicity and deadline overflow checks. An ordered deadline index reclaims expired clients without scanning all live buckets per request. Tree operations cost O(log n); processing k expired clients costs O(k log n). No measured performance claim is made.

`HttpRateLimitValues` binds the canonical compiler-published `RateLimitDecision` declaration and constructs checked VJ records, deriving field positions from the owned layout. It validates argument kinds, string owners, store owner and declaration provenance. The store and value conversion are implemented components, not a registered product intrinsic. HTTP service ownership and capability publication remain unfinished.

The B CMake build and 17 CTests pass. Coverage includes exact rollover, client/scope isolation, zero limits, integer extremes, malformed inputs, 1000-client expiry reclamation, tuple-key collisions and reordered checked fields. Evidence: `docs/plan/evidence/cpp-http-rate-limit-2026-09-30.json`.

A current benchmark equivalence gap was identified in `nodeVjblogExpressEquivalentServer.mjs`: its denial response always reports Retry-After 60, while the VJ policy rounds the remaining-window delay. Response semantics must be aligned before application scores are qualified. No benchmark or Rust build was run. All A-E complete-application metrics remain **Unknown**.

C++ review identified acceptance of noncanonical Int auxiliary metadata in the value adapter. Both numeric arguments now require auxiliary zero before store mutation; negative tests confirm no bucket is created. Both rate-limit tests pass after the correction.


## C++ checked HTTP request dispatch checkpoint (2026-09-30)

`HttpRequestDispatch` connects wire request decoding, checked Request allocation, scheduler callable invocation, settlement polling, checked Response extraction and owned transport output. Async handlers complete directly with Response; synchronous wrappers return one Task<Response> layer, which is polled explicitly. Duplicate request identities and mismatched callable signatures fail without an untracked runnable invocation. Tracking storage is reserved before spawning. Failed sends retain pending state; abort detaches the socket while the hot handler continues without sending its result. The product owner must merge `retained_roots()` into its complete root set before each scheduler dispatch or collection.

Send callbacks may synchronously abort sockets. C++ review identified iterator invalidation across that callback. Drain now copies request/task identities, re-finds the entry after send, removes only the same task, and resumes via an ordered lookup. A regression aborts the current request from inside send.

Synthetic checked-IR fixtures run both a captured async handler and a captured synchronous wrapper, validate GC roots, failed-send retry, invalid signature rejection, duplicate identities and aborted-request discard. On Unix, the same fixture receives a binary request over real loopback TCP, drives the B scheduler, marshals the checked Response, and sends HTTP 200 with body `checked` to the client. The captured constant response is a component correctness fixture, not an equivalent business application or performance workload. The B build and 18 CTests pass. The A shared Request conversion target also builds and passes; B scheduler integration is explicitly excluded there. Evidence: `docs/plan/evidence/cpp-http-request-dispatch-2026-09-30.json`.

Ordinary product host registration, listener/service Task lifecycle, general host-I/O wakeups and Task reclamation remain incomplete. Other execution strategies still need their own async service qualification. All A-E complete-application startup/runtime metrics remain **Unknown**. No Rust source or Cargo build was used.


## C++ listener/service owner checkpoint (2026-09-30)

`HttpService` owns one real transport and request dispatcher while borrowing the checked value store and B scheduler. The service must be destroyed first. Start checks the exact live callable signature and canonical configuration before binding a socket. The listener is represented by a pending external Task<void>, not an immediately completed placeholder. Close shuts the listener and settles that Task; bind failure rejects the service and fails the start call. Request callbacks decode checked values, publish the complete retained host root set, run the scheduler, and drain owned transport responses. This is currently a sole-host-owner boundary; multiple independent I/O owners will require root merging. Close is not graceful draining of unfinished requests.

Synthetic checked-IR lifecycle tests call the real service from a scheduled host call, verify pending Task state, send a binary request through the service callback, receive the captured checked Response over TCP, and close on the owner thread after the client has consumed it. A test-owned uSockets timer performs shutdown; it changes no product request processing. The root and service Task then settle. A separate occupied-port case fails the root and preserves the listener error. Invalid callable startup has no listener side effect and leaves its output untouched. The B build and 20 CTests pass. The A shared Request conversion target also rebuilds and passes. Review and final evidence are recorded in `docs/plan/evidence/cpp-http-service-lifecycle-2026-09-30.json`.

Ordinary source registration remains unfinished. Source inspection found a publication dependency that must be resolved before adding nominal HTTP contracts: `semantic_publish_compiler_hosts` currently iterates every source builtin in every analyzer, while nominal resolution requires a finalized canonical owner. Registering HTTP unconditionally would force unrelated applications and the defining module itself to resolve std.httpTypes too early. Product integration must publish nominal host contracts only when their checked defining modules are available, without loading extra source or manufacturing substitute nominal types. This is a pending design requirement, not an implemented fix.

`intrinsic.http`, the ordinary product runtime owner, general I/O wakeups, Task reclamation and A/C/D/E async service qualification remain incomplete. All A-E complete-application startup/runtime metrics remain **Unknown**. No Rust code was edited or built.

### Listener lifecycle review corrections (2026-09-30)

The C++ owner now rejects a pending service Task during destruction before scheduler teardown. Transport closure catches deferred-callback allocation failure and closes sockets synchronously; destruction uses the same closure mechanism. The B build and all 21 CTest cases passed, including a real TCP request, occupied-port failure, and pending-service destruction. Allocation fault injection has not been exercised. Follow-up review is pending. These are component correctness results; ordinary product integration and all complete-application performance metrics remain unqualified. No Rust source was changed and no Cargo build was run.

Final follow-up: closure marks the transport stopping before any socket callback can reenter it. The rebuilt B suite passed 21/21; follow-up review reported no remaining actionable findings.

## Nominal host publication decision (2026-09-30)

Compiler host signatures may depend on canonical checked source types. Publication must inspect the contract type DAG before resolving a signature. A contract whose nominal defining module is not semantic-ready is unavailable in that analyzer; publication neither loads its owner nor synthesizes a nominal substitute. Once every owner is ready, resolution must validate its canonical declaration and fail on corrupt or missing metadata. Primitive contracts remain available without importing HTTP. The intrinsic module explicitly imports its nominal owners before its body is checked.

The first product connection is the real fixed-window rate-limit owner. It borrows the compiled program's checked graph/layouts and ValueStore, owns process-local buckets for that execution, and returns the canonical decision record. No HTTP listener is implied by that connection. Ordinary source execution, invalid source rejection, and unrelated application startup are its acceptance checks; complete application performance remains Unknown.

### Rate-limit product connection results

The B product now executes `intrinsic.http.rateLimitConsume` through ordinary source parsing, complete semantic checking, checked IR, typed CFG lowering, and the execution-owned C++ host. Five source acceptance cases passed from `/private/tmp`: inclusive quota handling with scope isolation; rejection of an uncalled function's incorrect nominal return before stdout; runtime rejection of a zero window before stdout; and existing HTTP protocol and Bytes regressions. The C++ frontend test target passed and B CTest passed 21/21. The implementation review reported no actionable findings.

`docs/plan/evidence/cpp-http-rate-limit-product-2026-09-30.json` records source and executable hashes, exact build/run commands, outputs, and acceptance expectations. Diagnostic phase durations in those outputs are not benchmark results. The intrinsic currently exports only the real rate-limit operation. `serveHttp`, the `std.http` facade, service ownership in the product runner, and complete-application performance are still incomplete.

## Product listener integration decision (2026-09-30)

The checked program owns host signature nodes keyed by compiler host identity. These are indices into its owned graph, not borrowed frontend pointers. The service owner obtains the exact handler signature and Void completion identity from those nodes. Contract metadata declares nested nominal records needed by host construction; the IR publisher anchors those canonical checked declarations explicitly.

For B, the product runner creates one HttpService after its scheduler and before first execution, and lends it to scheduled host dispatch. This declaration order destroys the service before the scheduler on every exit, including exceptions. A successful serve call returns its actual pending external Task; the product runner keeps the transport loop alive even when main has already returned. Request callbacks drive the same checked scheduler. Bind/handler failures propagate to the program. Other backends retain explicit rejection until their scheduler integration is implemented. No alternate command, prepared artifact, legacy VM adapter, or Rust translation is involved.

Acceptance requires ordinary source serving a real TCP request through a checked handler, bind failure, static rejection of an incorrect handler before listener creation, and existing component regressions. Signal-driven graceful shutdown, general host-I/O wakeups, and Task reclamation remain separate incomplete lifecycle work.

### Entry completion and service lifetime

Source review found that host dispatch incorrectly treated fulfilled main as a dead scheduler. Pending external operations now keep host admission alive independently of fulfilled main. The scheduler maintains an exact count of WaitingExternal tasks: successful publication increments it; settlement, rejection, and cancellation decrement it when leaving that state. Admission is constant time and still rejects failed or cancelled roots. No HTTP-specific scheduler branch is introduced.

This borrows the separation between entry execution and loop liveness from [libuv's loop contract](https://docs.libuv.org/en/v1.x/loop.html): active referenced handles and requests keep the loop alive. [Its Unix core implementation](https://github.com/libuv/libuv/blob/v1.x/src/unix/core.c) checks loop work independently of application entry completion. VJ uses explicit external Task ownership for this currently checked subset; it does not yet implement libuv's handle reference/unreference or general closing-handle model. The counter avoids scanning accumulated Task history at each new request. This establishes lifecycle correctness, not a measured throughput improvement.

### Ordinary-source listener acceptance results

The B product served real TCP requests through `std.http.serve`, `intrinsic.http`, checked CFG and C++ dispatch. The captured async wrapper returned 201 twice with exact binary body `61 00 62` and the expected Content-Type, then the real rate-limit store returned 429. A main that starts the service and returns also served three 200 responses with the same exact body. An occupied port failed startup; an incompatible handler signature failed semantic checking before stdout or listener creation. The frontend target passed; B CTest passed 21/21 after signature lookup and external admission/rejection/cancellation regressions. Follow-up review reported no actionable findings.

Evidence is recorded in `docs/plan/evidence/cpp-http-service-product-2026-09-30.json`, including executable/source hashes, build commands, wire requests/responses, and error output. The harness stops successful listeners with SIGTERM; this does not qualify graceful shutdown. Full VJBlog services, general I/O wakeups, Task reclamation, A/C/D/E service support, equivalent Node workloads, and full-application performance remain incomplete. Earlier entries describing missing product listener integration are historical checkpoints superseded by this B acceptance result.

## Full-application filesystem host prerequisite (2026-09-30)

The ordinary B run of VJBlog currently stops while preparing static imports because `std.fs` requires the absent `intrinsic.fs`. This is a missing product capability, not measured filesystem startup cost. The selected host owns a captured process directory and the source entry directory passed explicitly by the product command; compiled IR module names are not paths. Paths reject embedded NUL. Metadata follows symlinks and propagates errors. Missing entries return false only for existence/kind queries and true for removal. Exclusive writes use the OS create-exclusive operation, never check-then-create; writes handle partial progress and interruption and report close errors. Existing destinations for exclusive creation return false without truncation.

FileMetadata moves to a dependency-free `std.fsTypes` owner, imported and re-exported by `std.fs`, so the intrinsic can import its canonical type without a circular dependency on the public facade. The product host binds that exact record to the checked graph/layouts. The initial implementation qualifies POSIX hosts; Windows file operations remain explicitly unsupported until their owning API is implemented. Tests require real files, exact binary data, directory/path identity, exclusive-write non-truncation, not-found and hard-error behavior. Full VJBlog and performance remain incomplete until subsequent capabilities are implemented and measured.

### Program entry ownership correction

A primitive optional regression exposed that the C++ runner selected user main directly and omitted checked global initialization. The frontend will publish an explicit compiler-owned program entry in IRModule. That entry executes checked initializer code, top-level statements, and main in source order, preserving main's result and awaiting an async main in the same scheduler. Calls to user main from other functions do not repeat initialization. Backend selection consumes this owned entry rather than inferring privileged behavior from an initializer's name. Synthetic IR without a published program entry retains its explicitly requested function contract.


## Program entry and filesystem qualification checkpoint

The C++ compiler now publishes an explicit program entry that runs global
initialization, top-level statements, and the source main in order. The runtime
selects this owned entry for ordinary main execution. An async main is awaited
using its checked completion type. A source regression initializes state through
a function, executes a top-level mutation, and verifies main observes the expected
state; its final result is Int(42). The nullable comparison fixture checks zero and
false as present payloads and checks single evaluation of operand calls.

The filesystem provider is real C++ execution: captured entry/current directories,
path resolution, metadata, file/directory predicates, directory creation, binary
writes, exclusive creation, and removal. The positive source fixture returns 42,
and independent inspection finds bytes 61 00 62. Missing metadata and NUL paths
fail before the subsequent source stdout sentinel. These are correctness gates;
phase timings are not application startup benchmark results.

Fresh B product/frontend builds and the 22-test CMake suite pass. Real awaited
and detached HTTP probes were rechecked after entry ownership changed, preserving
binary response bodies and the expected 201/201/429 or 200/200/200 statuses.
[Source/binary hashes and current program/filesystem results](../plan/evidence/cpp-program-entry-filesystem-2026-09-30.json)
record the ordinary product path. The current complete VJBlog application is
rejected because intrinsic.db is absent. A real native SQLite connection component
exists, but does not yet supply that source capability. No complete application
performance result is qualified. No Rust code was modified or built.
