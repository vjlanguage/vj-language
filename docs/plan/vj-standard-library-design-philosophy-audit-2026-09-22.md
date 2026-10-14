# VJ Standard Library Design Philosophy Audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-22
**Scope:** `stdlib/std`, `stdlib/express`, and their native runtime owners under `src/stdlib`
**Status:** Superseded summary; the normative hard rules are maintained in
`docs/standards/vj-standard-library-design-rules.md`, while detailed evidence
and external sources remain in
`docs/research/vj-standard-library-design-philosophy-audit-2026-09-22.md`.
This file remains a concise planning summary and must not define a conflicting
rule set.

**Repository inventory snapshot:** the checked-in inventory currently scans 57
public VJ files and 1,570 exports. Its heuristic flags 466 exports for owner
review: 336 use `any`, 102 look like integer-handle candidates, 71 need a
fallible-return review, 12 expose explicit lifecycle operations, and 8 need an
absence-contract review. These are screening signals, not API classifications;
each public operation still requires owner review before migration.

The detailed source evidence and cross-language re-audit are maintained in
`docs/research/vj-standard-library-design-philosophy-audit-2026-09-22.md`.
This plan is subordinate to that research record for current counts and
external design principles.

## Executive conclusion

VJ has a substantial standard-library surface and already contains several sound
ideas: typed `Option`/`Result`, explicit resource handles, asynchronous database
and filesystem operations, a Node-shaped event loop, structured errors, and a
clear separation between language-level APIs and native backends.

It does not yet have one coherent standard-library philosophy. The public API is
a transition system combining four models:

1. sentinel returns (`-1`, empty strings, `null`, and `bool` status);
2. exceptions and implicit runtime error state;
3. typed `Option`/`Result` values;
4. opaque integer or `any` handles with manual lifecycle rules.

That mixture is the principal design problem. It makes API behavior harder to
predict than the standard libraries of Rust, Go, Java, C++, or Node.js, and it
also prevents the runtime from specializing the common path consistently.

The target is not to copy one language. VJ should adopt a deliberately layered
philosophy:

- Rust-inspired explicit ownership and failure boundaries for resources and
  fallible operations;
- Go-inspired small interfaces, composable package boundaries, and simple
  concurrency primitives;
- Java-inspired uniform resource-scope semantics and mature library contracts;
- C++-inspired zero-cost abstractions, views, RAII-equivalent cleanup, and
  deterministic native ownership;
- Node-inspired event-loop scheduling, streaming, and asynchronous I/O;
- VJ-specific gradual typing and value ergonomics only at explicit dynamic
  boundaries.

## Research sources

The comparison uses official or primary documentation where available:

- [The Rust Programming Language: Error Handling](https://doc.rust-lang.org/book/ch09-00-error-handling.html)
- [The Rust Programming Language: Ownership](https://doc.rust-lang.org/book/ch04-00-understanding-ownership.html)
- [Effective Go](https://go.dev/doc/effective_go)
- [Go Code Review Comments](https://go.dev/wiki/CodeReviewComments)
- [Java Tutorials: Exceptions and try-with-resources](https://docs.oracle.com/javase/tutorial/essential/exceptions/)
- [Node.js v26 Errors](https://nodejs.org/api/errors.html)
- [Node.js v26 API index](https://nodejs.org/api/)
- [cppreference: RAII](https://en.cppreference.com/cpp/language/raii)
- [cppreference: C++20 ranges](https://en.cppreference.com/w/cpp/ranges/)

The repository evidence is the public VJ modules under `stdlib/std`, the
Express modules, and their native owners under `src/stdlib`.

## Design principles extracted from mainstream languages

### Rust: make ownership and recoverable failure visible

Rust makes many error paths explicit in the type system and separates expected
failure from unrecoverable failure. Its ownership model makes resource
lifetime a property of program structure rather than a convention. The lesson
for VJ is not to add Rust syntax indiscriminately. The lesson is that a public
fallible operation must have one obvious failure representation and that an
owned resource must have one obvious owner.

### Go: keep interfaces small and composition practical

Go's standard library favors small behavioral interfaces such as readers,
writers, and handlers. It also treats errors as values carrying operation
context, and it distinguishes concurrency from parallelism. The lesson for VJ
is to avoid framework-specific mega-objects and to expose small capability
interfaces at package boundaries.

### Java: make resource scopes and exceptional failure predictable

Java's `try-with-resources` gives a uniform lexical cleanup rule. Its exception
hierarchy is not perfect, but it is consistent enough that callers know which
operations throw and how cleanup behaves. The lesson for VJ is that every
resource class needs one deterministic scope/close contract, including failure
and cancellation paths.

### C++: abstractions must preserve cost transparency

C++ RAII ties resource acquisition and release to object lifetime, while C++20
ranges emphasize composable lazy views and algorithms. The lesson for VJ is to
keep fast paths allocation-light, avoid forcing materialization for simple
operations, and make ownership cleanup deterministic in the native boundary.

### Node.js: asynchronous APIs need one event-loop story

Node exposes synchronous exceptions, Promise rejection, callback errors, and
EventEmitter errors, but each individual API documents its chosen mechanism.
Streams and event emitters model operations that continue over time. The lesson
for VJ is not to duplicate every Node surface; it is to ensure that an async
operation has a single continuation, cancellation, and error-propagation
contract and never silently blocks the listener loop.

## Current VJ assessment

| Area | Current VJ evidence | Alignment | Root issue |
|---|---|---:|---|
| Fallible filesystem APIs | `std.fs` has `Result` variants but also legacy/sentinel helpers | Partial | Two public contracts for the same operation |
| Database APIs | `connectResult`, `execResult`, query `Option` accessors coexist with integer handles and `-1` conventions | Partial | Error and ownership semantics are split across layers |
| Network APIs | Result-based clients, polling APIs, raw server IDs, and frame helpers coexist | Partial | Client, transport, and HTTP framework abstractions are not uniformly separated |
| Resource ownership | Explicit `close` functions and native cleanup contracts exist | Partial/strong | Ownership is documented but handles are frequently `any` or integers |
| Async model | Promise, task, event loop, libuv worker operations exist | Partial/strong | Multiple async abstractions expose different cancellation and result shapes |
| Collections | Typed arrays and typed map operations exist | Partial | Several APIs are handle-based rather than value/iterator based |
| Errors | Structured error contracts exist for many new APIs | Partial | Legacy `bool`, empty string, null, and global error state remain public |
| Naming | Public VJ source is moving toward camelCase | Strong direction | Older names and underscore parameters remain in active modules |
| Layering | L0/L1/L3/L4 and driver boundaries are documented | Strong direction | Some public modules still reveal backend/runtime mechanics |
| Composability | `Option`, `Result`, Promise combinators, and helper modules exist | Partial | `any` and JSON-shaped transport values break static composition |
| Performance | Native fast paths, lazy startup, and async offload are being built | Partial | API materialization and dynamic dispatch remain common in hot paths |

## Hard rules for the VJ standard library

These rules are the design baseline for new APIs and migrations.

### 1. One operation, one primary failure model

Every new fallible operation must choose exactly one primary public result:

- `Result<T, E>` for an operation that can fail with actionable error data;
- `Option<T>` only when absence is a normal, non-error outcome;
- a direct value only when failure is impossible under the documented contract;
- a thrown/fatal error only for violated invariants, programmer misuse, or
  process-level failure.

New APIs must not add a second sentinel or global-error version of an operation.
Legacy forms remain only while an explicit migration task owns their removal.

### 2. Do not encode failure in ordinary values

`-1`, empty string, `false`, null, and an out-of-band global error slot must not
represent failure when the operation can return `Result` or `Option`. A valid
zero, empty payload, false value, or empty collection must remain distinguishable
from failure.

### 3. Resource ownership must be explicit and typed at the public boundary

Opaque native resources need a stable VJ resource type or a domain-specific
wrapper. Integer handles may remain in the native ABI, but new VJ APIs must not
make callers reason about raw handle ranges. Every resource type must define:

- creator/owner;
- close semantics and idempotence;
- invalid-use behavior;
- transfer or borrowing rules;
- cancellation behavior;
- cleanup behavior on VM shutdown and native failure.

### 4. Sync and async variants must be mechanically related

An asynchronous operation must preserve the same value and error meaning as its
synchronous counterpart, while adding explicit scheduling, cancellation, and
continuation behavior. Async database/filesystem/network work must not execute
blocking operations on the listener/owner loop.

### 5. Keep the core small; build higher-level APIs from capabilities

Core packages should expose small capabilities such as reader, writer,
closer, stream, handler, and cancellation interfaces. Framework modules may
compose them, but the standard library must not require Express-style request or
response objects for ordinary I/O.

### 6. Preserve cost transparency

A convenience function may allocate or materialize, but the lower-level API
must expose a borrowing, streaming, iterator, or frame-oriented path when the
operation is used in a hot loop. JSON and `any` are boundary tools, not the
default representation for internal data movement.

### 7. Make cancellation and shutdown first-class

Every long-running async operation must document cancellation, completion,
failure, and shutdown. Cancellation must not silently close unrelated resources
or leave worker operations detached. The owner must be able to observe terminal
state.

### 8. Separate language primitives from ecosystem packages

The language standard library owns portable primitives and stable contracts.
HTTP frameworks, database drivers, templates, logging backends, and vendor
integrations should build on those contracts. A backend must not leak its
implementation type into the portable API.

### 9. Prefer composable values over JSON protocol objects

JSON remains correct at serialization boundaries. Within the standard library,
use typed structs, enums, `Option`, `Result`, byte buffers, and iterators. A
JSON-shaped object is acceptable only when the shape is itself the documented
external protocol.

### 10. Every API contract needs VM/native parity

A public standard-library operation is incomplete until its semantics match in
the bytecode VM and native execution, including errors, resource cleanup,
cancellation, and empty/zero/null values. Performance claims must identify the
execution lane and whether startup or steady-state cost is measured.

## Highest-priority gaps

1. **Finish the failure-model migration.** Inventory all public sentinel and
   global-error APIs, mark canonical Result/Option replacements, then remove
   duplicate public forms in coherent domain batches.
2. **Replace raw public integer handles.** Start with database, sockets, regex,
   and process resources; retain integer IDs only in internal/native contracts.
3. **Unify async contracts.** Define one public cancellation/terminal-state
   protocol shared by Promise-backed filesystem, database, network, and task
   operations.

## Database resource migration task

### DB-RESOURCE-001 — expose database resources as managed VJ values

**Status:** open; owner is the VM value/semantic/native database boundary.

The repository already has the required runtime pattern for files, sockets,
tasks, and promises: a dedicated `VjObjType`, a GC-managed object carrying
the native owner, type predicates, explicit close behavior, and VM/native
registration. Database connections and result sets must use the same pattern.

The task is not to add another `connectValue` compatibility wrapper. The
canonical database surface must be migrated so that:

- connection, pool, statement, and result values are distinct managed types;
- close/release/transfer rules are enforced by the owning runtime type;
- invalid cross-kind or closed-resource use fails through the typed DB error
  contract rather than a registry lookup or `-1` sentinel;
- async query completion transfers an owned detached result or a typed row
  stream, never a raw integer registry ID;
- bytecode VM and native execution use the same value checks and cleanup;
- vjblog's hot read paths stop using `any` tasks plus integer result handles.

**Required implementation order:** add the VM object kinds and GC ownership;
add semantic/native builtin contracts; migrate synchronous `Result` operations;
migrate async result transfer; migrate vjblog callers; then delete the old
public integer/sentinel paths after VM/native and workload evidence passes.

**Acceptance evidence:** resource-kind misuse tests, closed-resource tests,
GC/shutdown cleanup tests, VM/native parity, async cancellation tests, and the
same vjblog-vs-Node benchmark used by the research audit. No task is complete
because a new wrapper compiles while the old registry remains the canonical
application path.
4. **Introduce capability interfaces.** Add the minimum reader/writer/closer and
   stream abstractions needed for zero-copy or low-materialization paths.
5. **Reduce `any` in core paths.** Keep it at dynamic framework and reflection
   boundaries; add typed wrappers for common standard-library operations.
6. **Add a standard-library conformance matrix.** Each module must report its
   primary result model, ownership model, sync/async pairing, cancellation,
   VM/native parity, and benchmark evidence.

## Decision

VJ's standard library is directionally aligned with mainstream language design,
but it is not yet philosophically coherent. The next work should be a
contract-convergence program, not another broad feature expansion. The success
criterion is that a developer can predict the result type, error path, resource
owner, scheduling behavior, and performance cost of a new API without reading
native implementation details.

For implementation authority, use the detailed research document. Its hard
rules are normative for new standard-library APIs and migrations; this summary
is explanatory only.
