# VJ Standard Library Cross-Language Audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-23
**Status:** Evidence-backed audit; implementation work remains open
**Scope:** `stdlib/std`, native standard-library bindings, VM boundaries, and the
public HTTP/async surfaces

**Evidence refresh:** 2026-09-23. Official-source claims below were checked
against current official documentation during this refresh. Repository claims
are checkout snapshots and can become stale as the working tree changes. The
reviewed VJ files are part of a dirty working tree; this audit does not claim
that the same API surface is present in a released build.

**Audit snapshot:** repository `HEAD` was
`b6d1f1a8a518a22d6a5c2105d48dcb8fbb21c979`; the inspected source tree was dirty.
The API inventory command was
`python3 scripts/checks/language/stdlib/inventory_vj_stdlib_api.py --format markdown`.
Direct source inspection for this refresh covered `result.vj`, `db.vj`,
`fs.vj`, `task.vj`, `bytes.vj`, `net.vj`, `src/runtime/vj_native_bytes.cpp`,
and the boxed-object ownership/lookup code in `src/runtime/vj_native_runtime.cpp`.
This is a public-surface and owner-path audit, not an execution of every API.

**Date-integrity note:** older append-only sections in this working document
and its supporting research file contain headings dated 2026-09-24, which is
after this audit snapshot. Those future-dated headings and claims are not
evidence for this report and MUST NOT be used to support its conclusions.
Current cross-language claims rely on the official sources rechecked in §14;
current repository claims rely on the dated source snapshot and explicitly
listed direct source paths. Historical sections that cite a different export
count are superseded by the current 1,572-export heuristic scan and are retained
only as historical notes, not current metrics.

## 1. Executive conclusion

VJ has adopted several sound principles from Rust, Go, Java, Node.js, Python,
Swift, C++, and Zig. The repository already contains a normative rule set in
`docs/standards/vj-standard-library-design-rules.md`.

The implementation is not yet consistent with that rule set. The primary gap
is not missing module count. It is the coexistence of two incompatible API
families:

1. newer typed contracts using `Option`, `Result`, explicit cancellation, and
   opaque values; and
2. legacy contracts using integer handles, `any`, `false`, `null`, and `-1` as
   failure or absence signals.

The audit therefore recommends a contract-first refactor. New capability must
not be added to an old boundary merely to increase surface area. The owning
resource, error, async, and representation contracts must be corrected first.

## 1.1 Research scope, source quality, and limits

This is a design-philosophy and repository-contract audit, not a claim of
implementation parity or a complete line-by-line survey of every API in each
language. External evidence was restricted to official language/runtime
documentation and cited source repositories; the repository review inspected
public VJ module signatures, representative implementations, build/import
boundaries, and existing tests. The conclusions below distinguish verified
public shapes from heuristic inventory signals. A module or declaration count
is never treated as a quality metric. Research supports a design direction;
only owner-level implementation and behavioral evidence can establish VJ
conformance.

The comparison set is intentionally broad rather than syntax-driven:

| Ecosystem | Official design evidence used | Relevant question |
|---|---|---|
| Rust | `std`, `Option`, `Result`, ownership and module documentation | Can callers distinguish absence, recoverable failure, and ownership? |
| Go | Effective Go, error handling, `context` cancellation, `io` interfaces | Are errors contextual, capabilities small, and cancellation propagated? |
| Node.js | Event-loop/worker-pool guidance, filesystem API, streams | Are blocking effects and buffering/backpressure explicit? |
| Python | Standard-library reference and tutorial | Can broad batteries-included coverage remain separately usable? |
| Java | `java.base`, `AutoCloseable`, try-with-resources | Are foundational modules and deterministic resource scopes explicit? |
| Zig | Language reference, errors, allocator and ownership guidance | Are error/allocation effects visible and reusable across environments? |
| C++ | Standard library and RAII conventions (secondary comparison) | Are views and deterministic cleanup distinct from owning values? |
| Swift | Standard Library/Core Libraries and structured concurrency docs (secondary comparison) | Are core language facilities separated from higher-level services and task lifetimes? |

The first six are the primary direct comparison set for the findings in this
document. C++ and Swift provide corroborating design constraints, not extra
votes for a single universal API style. Languages deliberately differ: for
example, Rust commonly returns `Result`, Go returns values plus `error`, and
Java/Node/Python commonly use exceptions or rejection channels. VJ's choice of
one canonical `Result`/`Option` surface is a VJ consistency decision; the
cross-language invariant is that callers can understand failure, absence,
ownership, scheduling, and cost.

Repository evidence is a snapshot of the current checkout and can change. The
heuristic export scan must be re-run after API changes, then each flagged
operation must be reviewed at its owning implementation and tests. Its counts
cannot establish that a function is fallible, that a handle is unsafe, or that
an API should be removed. No external source establishes VJ conformance by
itself.

## 2. Cross-language principles and VJ adoption

| Reference | Principle | VJ status | Required action |
|---|---|---|---|
| Rust | `Option` and `Result` distinguish absence from failure | Partial | Remove sentinel APIs and make typed forms canonical |
| Rust | Iterators are lazy, composable, and allocation-aware | Weak | Add iterator/view contracts for collections, bytes, rows, and streams |
| Go | Small interfaces such as `Reader`, `Writer`, and `Closer` compose | Partial | Define portable capability interfaces below HTTP and database layers |
| Go | Errors are values with operation context | Partial | Replace boolean/error-global pairs with structured error values |
| Java | External resources have explicit close scopes | Partial | Replace public integer handles with resource wrappers and lifecycle rules |
| Node.js | Event-loop work is non-blocking and stream-oriented | Partial | Keep blocking filesystem/database work off the listener loop and expose backpressure |
| Python | Broad batteries-included coverage is separated by import/module boundaries | Partial | Make imports demand-driven and prevent unused provider registration |
| Swift | Protocols and structured concurrency encode safe composition | Weak | Define sendability, cancellation, and structured task ownership |
| C++ | Views and deterministic cleanup preserve cost transparency | Partial | Add borrowed/frame paths and keep ownership explicit at native boundaries |
| Zig | Allocation and low-level cost are explicit | Weak | Document allocation behavior and expose allocator/buffer ownership where needed |
| Go, Java, Python | Stable APIs evolve through explicit compatibility/deprecation policy | Not established | Define VJ stability levels, compatibility window, and migration/release-note requirements |
| Node.js | Machine-readable error codes are more stable than message text | Partial | Standardize stable error kinds/codes; do not make message parsing part of the API |

## 3. Current implementation evidence

The API inventory currently scans 57 VJ files across `stdlib/std` and
`stdlib/express`, finding 1,572 public exports: 466 require manual contract
review, 456 are provisional standard-library candidates, and 650 are
provisional framework candidates. This snapshot was rerun on 2026-09-23 with
`python3 scripts/checks/language/stdlib/inventory_vj_stdlib_api.py --format json`.
These are heuristic inventory counts, not a quality score or semantic verdict.
They are not a complete operation-by-operation audit: the script classifies
syntax patterns and cannot determine intended failure semantics, ownership,
blocking behavior, or whether a declaration is canonical. The DB, task, bytes,
filesystem, time, network, and JSON observations below are representative
source-verified examples, not a claim that every export has been individually
reviewed. Whole-library conformance therefore remains unverified.
The earlier 1,570-export count in this document is stale and is superseded by
this rerun; breadth alone does not establish a coherent standard library.

Observed legacy boundaries include:

- `std.db.connect`, `query`, `prepare`, and pool creation returning integer
  handles or `-1` on failure;
- `std.net.listen` returning an integer server id and documenting `-1` on
  failure;
- `std.time.parse` returning `-1` on parse failure;
- `std.promise`, `std.task`, `std.host`, `std.bytes`, and many network APIs
  accepting or returning `any` as their normal public representation;
- `std.net` combining transport, HTTP server state, request/response framing,
  WebSocket operations, rate limiting, and framework-facing helpers;
- `std.db` offering both sentinel APIs and newer `Result` APIs for the same
  domain;
- JSON/object helpers using `null` or `false` for missing fields, invalid
  input, and ordinary boolean values in overlapping families.

The public API lifecycle is also incomplete as a design contract: the reviewed
VJ standard-library surfaces do not consistently declare whether each package
or export is experimental, stable, or deprecated, nor do they attach a
compatibility window and migration point to breaking changes. This is an
evolution/governance gap, distinct from whether an individual operation is
correct today. The normative rule now requires explicit stability states and
documented migration ownership; it does not impose Go's exact compatibility
promise on VJ.

Error structure needs the same distinction. VJ has newer structured error
objects, but source declarations such as `Result<..., object>` alone do not
prove that callers can reliably classify errors or that native/async wrapping
preserves identity. Node.js explicitly treats `error.code` as the stable
identifier and permits `error.message` to change between releases. Therefore
VJ's rule now requires stable machine-readable kinds/codes and context, while
messages remain presentation text.

The newer direction is visible in:

- `stdlib/std/result.vj` defining `Option<T>` and `Result<T, E>`;
- `std.fs` exposing `Result` forms and chunk-level `Option` forms;
- `std.net` exposing checked HTTP forms with structured error objects;
- `std.task` defining explicit lifecycle states and cancellation tokens;
- `std.bytes` separating binary values from strings;
- the runtime resource and GC contracts in `docs/design/`;
- frame-oriented HTTP helpers intended to avoid public `Request`/`Response`
  materialization on hot paths.

This is a migration in progress, not a completed design.

### 2.1 What cross-language alignment does and does not mean

The languages surveyed do not share one error syntax or one rule that every
resource must be a wrapper. Rust makes absence and recoverable failure explicit
with `Option` and `Result`; Go commonly returns a value together with an
`error`; Java and Python commonly use exceptions; Node.js exposes synchronous
exceptions, callback errors, and Promise rejection. VJ's single canonical
`Result`/`Option` rule is a deliberate VJ consistency decision, not a claim that
all mainstream languages use that mechanism.

The stronger common ground is at the contract level: callers can tell success
from failure, errors retain useful context, resources have defined completion
and cleanup, and abstractions compose without hiding unbounded work. Go's
small `io.Reader`/`io.Writer` interfaces are one useful example; Java's
`AutoCloseable` plus try-with-resources is a different mechanism for predictable
cleanup. VJ should adopt those properties, not imitate their syntax.

The standard-library boundary itself also varies. Swift explicitly separates
its base standard library from higher-level Core Libraries that include
networking, persistence, scheduling, and filesystem support. That supports a
layered VJ package model, but also warns against calling every useful system
facility a minimal core. Node's `fs` intentionally offers synchronous,
callback, and Promise APIs; its documentation says synchronous calls block the
event loop, Promise APIs use the thread pool, and callback APIs may be more
efficient for allocation-sensitive use. Therefore VJ's rule should be
"blocking work must not run on the listener owner loop," not "all APIs must be
async" or "Promise syntax is automatically the fastest path."

Likewise, VJ's goal of explicit allocation and views is a design choice
informed by systems languages, not a universal property of JavaScript, Python,
or Java. The useful alignment is to make cost and ownership observable at
performance-sensitive boundaries while keeping ergonomic owning APIs for
ordinary callers.

## 4. Root causes of the inconsistency

### 4.1 One domain has multiple primary failure models

The database, network, filesystem, time, and socket modules often expose a
legacy function and a checked function side by side. This forces every caller
to remember which sentinel convention belongs to which spelling.

The standard library must select one primary public model per operation. A
compatibility function may exist only while an explicit removal task is active;
it must not remain the preferred example or implementation owner.

### 4.2 Resource identity is still encoded as an integer

An integer database connection or server id does not express ownership,
transfer, close state, cancellation, or domain. It also permits accidental
mixing of unrelated resources. Native integer handles may remain in the C ABI,
but the VJ boundary needs stable domain wrappers.

### 4.3 `any` is being used as a normal data model

Dynamic values are appropriate at reflection, JSON, foreign-function, and
untyped protocol boundaries. They are not an adequate canonical type for
Promise results, database rows, byte buffers, tasks, sockets, or response
frames. Widespread `any` also prevents the optimizer from proving call targets,
field layouts, ownership, and allocation behavior.

### 4.4 Capability layers are not yet hard boundaries

The portable I/O concepts are not yet expressed as a small shared capability
layer. As a result, higher-level HTTP and framework concerns leak into `std.net`
and low-level operations often return framework-shaped or JSON-shaped values.

### 4.5 Contract evidence is uneven

A registered native symbol or a passing happy-path test is not enough. A
standard-library operation is complete only when its value, error, ownership,
lifecycle, VM/native parity, startup cost, and hot-path cost are all tested.

## 5. Required target architecture

```text
L0  language primitives
    string, bytes, array, option, result, scalar conversions

L1  portable capabilities
    reader, writer, closer, iterator, stream, cancellation, clock

L2  platform standard library
    fs, process, time, net, crypto, compression, database SPI

L3  provider and driver packages
    SQLite, PostgreSQL, MySQL, TLS providers, platform backends

L4  frameworks and products
    HTTP server, WebSocket, Express, vjblog
```

Rules for the target architecture:

1. L0 and L1 must not depend on Express, JSON-shaped request objects, or a
   provider-specific database implementation.
2. L2 operations must use typed resource values and one primary failure model.
3. L3 providers must implement driver contracts rather than expand the core
   language standard library with vendor-specific APIs.
4. L4 may provide ergonomic request/response objects, but the listener hot path
   must be able to use frame, buffer, and borrowed capability paths directly.
5. Imports must admit only the dependency closure used by the program.

## 6. Refactor priorities

### P0: Remove semantic ambiguity

- Define canonical `Result<T, E>` error shapes for filesystem, network,
  database, process, socket, and time operations.
- Mark every sentinel API with an owner and removal task.
- Stop adding new APIs that return `-1`, `false`, or `null` for recoverable
  failure.
- Make empty payload, zero, false, and absent values distinguishable.

### P1: Replace public integer handles

- Introduce domain-specific opaque resource types for file, directory, socket,
  listener, database connection, result set, statement, pool, process, and task.
- Specify creator, owner, close, transfer, borrow, cancellation, and shutdown
  semantics for each type.
- Keep integer ids only inside the native ABI or a documented compatibility
  removal lane.

### P2: Reduce dynamic representation

- Define typed Promise and Task result contracts.
- Define typed byte buffer and stream contracts.
- Define typed database row/column access and lazy row iteration.
- Define typed HTTP frame fields and response sinks.
- Restrict `any` to reflection, foreign data, JSON boundaries, and explicitly
  dynamic APIs.

### P3: Build the capability layer

- Add the smallest useful `Reader`, `Writer`, `Closer`, `Flush`, `Seek`,
  `AsyncReader`, `AsyncWriter`, `Stream`, and `Cancellation` contracts.
- Make collections and bytes expose lazy iteration and borrowed/view paths.
- Define backpressure and terminal states for streams.
- Ensure synchronous and asynchronous APIs preserve value and error identity.

### P4: Repair performance ownership

- Keep blocking filesystem/database work off the listener loop.
- Make frame-oriented HTTP dispatch the canonical hot path.
- Measure allocation and materialization counts for each public boundary.
- Ensure baseline feedback is collected before continuation optimization is
  published, and ensure optimized continuation code is keyed by its actual
  resume frame state.

### P5: Contract closure and migration

- Add positive and negative VM/native tests for every migrated operation.
- Add cancellation, close, shutdown, EOF, invalid-handle, and double-close
  tests.
- Add cold, prepared, warm, and native startup measurements.
- Remove old APIs only after downstream call sites and documentation have
  migrated; do not preserve them with helper aliases.
- Assign every public package/export a stability state and compatibility
  owner; define the VJ deprecation window and release-note/migration gates.
- Ensure errors are classified through stable codes/kinds, never message text,
  and preserve code/context across native and asynchronous boundaries.

## 7. Acceptance gates

A standard-library module is considered aligned only when all gates pass:

- no ambiguous sentinel for a new fallible operation;
- typed resource ownership is documented and tested;
- sync/async semantic parity is proven;
- cancellation and shutdown are terminal and observable;
- VM and native lanes agree on values and errors;
- hot paths have a non-materializing or streaming route where applicable;
- unused imports do not register unused providers;
- cold and prepared startup identify their artifact boundary;
- benchmark output separates startup, listener readiness, request latency, and
  steady-state throughput.
- stable exports have an explicit compatibility policy; experimental and
  deprecated exports are clearly marked with migration guidance.
- error classification uses stable machine-readable codes/kinds, and messages
  are not relied upon for program behavior.

## 8. External reference set

The audit used official documentation and language-maintainer material:

1. [Rust standard library](https://doc.rust-lang.org/std/) — minimal portable
   foundation including collections, I/O, and concurrency.
2. [Rust `Result`](https://doc.rust-lang.org/std/result/) — typed success and
   failure composition.
3. [Rust collections and iterators](https://doc.rust-lang.org/std/collections/)
   — lazy, allocation-aware iteration.
4. [Effective Go](https://go.dev/doc/effective_go) — small interfaces and
   contextual error values.
5. [Go error handling](https://go.dev/doc/tutorial/handle-errors) — explicit
   error returns and checking.
6. [Java try-with-resources](https://docs.oracle.com/javase/tutorial/essential/exceptions/tryResourceClose.html)
   — deterministic resource closure.
7. [Node.js file-system API](https://nodejs.org/api/fs.html) — synchronous,
   callback, Promise, and thread-pool-backed asynchronous forms.
8. [Swift standard library](https://www.swift.org/documentation/standard-library/)
   — protocols, collections, runtime layering, and compiler coupling.
9. [Swift concurrency](https://docs.swift.org/swift-book/LanguageGuide/Concurrency.html)
   — structured suspension, task isolation, and typed throwing behavior.
10. [Zig design rationale](https://ziglang.org/learn/why_zig_rust_d_cpp/) —
    explicit allocation and cost transparency.
11. [Node.js v26.10.0 file-system API](https://nodejs.org/api/fs.html) — the
    current API's sync/callback/Promise families, event-loop blocking behavior,
    thread-pool use, and documented callback-versus-Promise cost distinction.
12. [Node.js v26.10.0 streams](https://nodejs.org/api/stream.html) — stream
    lifecycle and explicit backpressure contracts.
13. [Swift standard-library design](https://www.swift.org/documentation/standard-library/)
    and [Swift Core Libraries](https://www.swift.org/documentation/core-libraries/)
    — the boundary between the base standard library and higher-level,
    cross-platform system capabilities.
14. [Python asyncio tasks](https://docs.python.org/3/library/asyncio-task.html)
    and [asyncio streams](https://docs.python.org/3/library/asyncio-stream.html)
    — task cancellation/failure and stream lifecycle APIs.
15. [Python iterator and container protocols](https://docs.python.org/3/library/collections.abc.html)
    — composable `Iterable`, `Iterator`, `Sequence`, `Mapping`, and async
    protocol families; conformance is behavioral, not just naming.
16. [Go database cancellation](https://go.dev/doc/database/cancel-operations)
    — `context.Context` propagates cancellation and deadlines through database
    operations.
17. [Java `java.base`](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/module-summary.html)
    and [`AutoCloseable`](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/AutoCloseable.html)
    — the foundational Java SE module and deterministic close contract.
18. [Zig language reference](https://ziglang.org/documentation/master/)
    — error sets, caller-selected allocators, and ownership documentation.
19. [C++ Core Guidelines: resource management](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#S-resource)
    — RAII and resource-lifetime guidance (corroborating comparison).
20. [Go 1 compatibility promise](https://go.dev/doc/go1compat) and [Go FAQ on standard-library compatibility](https://go.dev/doc/faq) — predictable source evolution, its exceptions, and the maintenance cost of a stable standard library.
21. [Node.js v26 error documentation](https://nodejs.org/api/errors.html) — machine-readable `error.code` stability versus changeable human-readable messages.
22. [Java `Deprecated` API contract](https://docs.oracle.com/en/java/javase/24/docs/api/java.base/java/lang/Deprecated.html) — replacement guidance and explicit deprecation semantics.

### Source verification notes

All links above point to language-maintainer, standards-project, or official
platform documentation, not third-party opinion articles. The primary
cross-language principles were checked against Rust, Go, Node.js, Python,
Java, and Zig; Swift and C++ are corroborating references. The comparison is
about public contract design, not a ranking of languages or a claim that their
mechanisms are interchangeable. Node.js explicitly offers multiple filesystem
styles and documents different blocking/performance properties; therefore VJ
must specify effect and cost honestly rather than force every operation into
one async spelling. Python demonstrates breadth, while Java demonstrates a
foundational module boundary; neither implies that VJ should copy their module
packaging exactly.

The source set listed in §14 checks Go compatibility guidance, Node.js v26
error-code stability, Java deprecation guidance, Python structured task
cancellation, and Go request-scoped cancellation. These sources motivated
explicit VJ rules for API stability and machine-readable errors; they do not
imply that VJ should copy any one runtime's syntax or release promise.

The repository checks supporting this audit are:

```text
python3 scripts/checks/language/stdlib/inventory_vj_stdlib_api.py --format json
direct signature and implementation review of std.db, std.task, std.bytes,
std.result, std.fs, std.net, plus module/build admission and focused tests
```

The inventory utility is heuristic. A row flagged `any`, integer-handle, or
fallible-return is a prompt for owner review, not a proven violation. Conversely,
an unflagged declaration is not certified conformant. For each actual migration,
the owner must establish semantics from implementation, tests, and VM/native
behavior.

### Conclusions by confidence

- **High confidence:** the checked-in DB/task/bytes signatures expose raw
  integers and/or `any` as ordinary public representations, and the database
  module exposes overlapping sentinel and `Result` forms. These are visible
  directly in source declarations.
- **High confidence:** VJ's `Result`/`Option` policy is a deliberate language
  consistency choice, not a universal mainstream-language convention.
- **Medium confidence:** startup admission is not yet consistently demand
  driven. This requires ongoing import-graph and cold-run verification because
  build behavior changes over time.
- **Medium confidence:** the full public surface has more candidate API debt
  than the representative modules inspected. The 57-file/1,570-export scan is
  a triage map, not exhaustive semantic review.
- **Not established by this audit:** performance parity with Node, complete
  resource safety, complete typed errors, or universal VM/native parity. Those
  require per-operation acceptance evidence and cannot be inferred from the
  philosophy comparison.
16. [Python standard-library tour](https://docs.python.org/3/tutorial/stdlib.html)
    — broad batteries-included coverage behind separately imported modules.
17. [Java SE 26 API modules](https://docs.oracle.com/en/java/javase/26/docs/api/)
    and [Java `AutoCloseable`](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/AutoCloseable.html)
    — explicit platform/module boundaries and deterministic close semantics.
18. [Rust ownership](https://doc.rust-lang.org/book/ch04-00-understanding-ownership.html)
    — ownership and borrowing as compile-time resource and aliasing contracts.
19. [Zig 0.15.1 language reference](https://ziglang.org/documentation/0.15.1/)
    — typed error sets/unions and caller-visible allocation failure/policy.
20. [Swift language reference](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/aboutthelanguagereference/)
    — the standard library supplies many types and operators used like language
    primitives while remaining a distinct specification layer.
21. [V8 `ArrayBuffer` and `BackingStore` embedder API](https://github.com/v8/v8/blob/main/include/v8-array-buffer.h)
    — byte allocation ownership, shared backing-store lifetime, external-memory
    accounting, and a pointer-validity contract tied to the live `ArrayBuffer`.
22. [Node.js `Buffer` API](https://nodejs.org/api/buffer.html) — `Buffer` as a
    `Uint8Array`, explicit copy-versus-share construction, and the distinction
    between copying typed-array `slice()` and sharing `subarray()`.
23. [Rust `Vec<T>`](https://doc.rust-lang.org/std/vec/struct.Vec.html) — a
    contiguous allocation whose pointer, initialized length, capacity, and
    ownership govern direct access and deallocation.
24. [Java SE 26 `ByteBuffer`](https://docs.oracle.com/en/java/javase/26/docs/api/java.base/java/nio/ByteBuffer.html)
    — copy, shared slice, duplicate, and read-only view operations with explicit
    buffer state.

These sources are design evidence, not a request to copy another language's
surface syntax. VJ should combine the principles while preserving its own
gradual typing and runtime goals.

## 9. Audit status

This document is an audit and migration authority for the standard-library
alignment work. It does not claim that the migration is complete. The next
implementation work must begin with the earliest incomplete P0/P1 contract,
not with another high-level module addition.

## 9.1 Independent conformance refresh — 2026-09-23

This refresh distinguishes three claims that must not be conflated:

1. VJ has adopted a coherent target philosophy in its normative design rules.
2. The current public standard-library API consistently implements those rules.
3. The runtime meets the operational and performance properties of the
   compared implementations.

Only the first claim is currently true. The second is demonstrably incomplete;
the third requires separate workload-specific evidence and cannot be inferred
from API shape.

### Method and evidence boundary

The repository check ran
`python3 scripts/checks/language/stdlib/inventory_vj_stdlib_api.py --format json`
against the default `stdlib` root. It scanned 57 files and 1,570 public
exports: 466 were provisionally marked for contract review, 456 as
canonical-candidates, and 648 as framework-candidates. The inventory uses
signature heuristics; these are triage counts, not correctness findings or
certified conformance totals. Direct source checks in `stdlib/std/result.vj`,
`db.vj`, `net.vj`, `fs.vj`, and `bytes.vj` confirm representative issues:

- `std.db` exposes legacy `int` handles and `-1` failure conventions beside
  `Result<int, object>` variants; its async calls and parameter values use
  `any`.
- `std.net` similarly keeps integer server IDs and sentinel listener results,
  while checked operations coexist under separate names. Cancellation tokens
  are dynamically typed.
- `std.fs` offers `Result` variants but also boolean/sentinel forms; file and
  directory resources and asynchronous completions are exposed as `any`.
- `std.bytes` represents its fundamental binary value as `any` throughout the
  public API.
- `std.result` declares `Option` and `Result`, but the existence of these types
  alone does not canonicalize consumers or provide typed resource ownership.

These examples establish a present-day divergence between the target rules and
the public API. They do not imply that every flagged export is defective; each
needs owning-module classification and tests.

### Cross-language interpretation

The comparison was checked against official language-maintainer documentation:
Rust's `Result` describes recoverable failure as a typed value; Go emphasizes
small behavior interfaces and contextual errors; Java's `AutoCloseable` gives
resources a predictable close scope; Node.js explicitly documents the
event-loop/thread-pool boundary and stream backpressure; Python demonstrates
broad but separately documented modules; Swift distinguishes its low-level
standard library from higher-level Core Libraries; Zig makes error sets and
allocation policy visible. Their mechanisms differ, so VJ should align on
properties rather than copy syntax.

The current VJ design rules correctly select a deliberate hybrid: typed
`Result`/`Option`, explicit resource contracts, small capabilities, async
cancellation and shutdown, cost-aware views/streams, and demand-driven module
admission. That is a defensible design philosophy. It is not yet realized
uniformly in VJ's public APIs. In particular, `Result<T, object>` remains only
partially typed: it separates success from failure but does not provide a
stable error taxonomy; integer handles wrapped by `Result` remain untyped
resources; and `any`-typed async values leave Future/task ownership transfer
unspecified.

Node.js also demonstrates that alignment does not mean "everything async" or
"Promise is always fastest": its official fs docs describe synchronous,
callback, and Promise families, state that the latter two use libuv's
threadpool, and note callback APIs may be preferable for maximal performance.
VJ's enforceable invariant is therefore that blocking work must not run on an
event-loop owner thread, with explicit sync APIs permitted outside such a loop.

### Verdict

**VJ's intended standard-library philosophy is aligned with important
mainstream design principles; VJ's current public standard library is not yet
consistently aligned in practice.** The largest concrete gap is contract
coherence, not breadth: parallel sentinel/checked APIs, untyped resource and
async values, incomplete ownership/transfer rules, and inconsistent
fallible-operation models. The standards document is a target contract, not
evidence that this migration has finished.

This is a documentation/source audit, not a complete behavioral audit. It did
not execute every API, certify VM/native parity across all modules, or
independently re-benchmark all library paths. Those remain acceptance work for
each owning contract migration.

### Priority update: remove legacy implementations

The earlier ordered P0/P1 list is refined by the owner-level evidence in
`vj-db-result-ownership-rebuild-plan-2026-09-22.md`. The database public
connection contract is first because the current representation is split
across the VJ DB API/VM integer slots, LLVM's `i64` ABI, and native token
registry. Current source has no `VJ_OBJ_DB_CONNECTION`, `VjDbConnectionObject`,
or `vj_db_connection_wrap`; an earlier draft's claim that such a wrapper was
available was stale. This mismatch propagates into queries, tasks,
transactions, statements, pools, and results. The native token hardening does
not repair the public VM/native contract.

The requirement is a cleanup, not additive modernization: establish one typed
DB resource/outcome contract across VJ, VM, baseline/tiered, native ABI and
startup-image lanes; migrate all callers; then delete old integer/sentinel
public functions, registrations and lowering. Do not preserve both families as
permanent compatibility APIs. That plan now has explicit removal gates and is
the P0 owner task.

The bytes surface is a useful second candidate, but not the first ABI target:
the VM already has `VJ_OBJ_BYTES`; `stdlib/std/bytes.vj` erases it to `any`,
while current conversion and indexing operations use `null`, `-1`, and
`false`. Its focused VM test passes. The native verification blocker observed
earlier in this audit has since been repaired at its owners: standalone native
network builds no longer reference VM-only scheduler symbols, and the macOS
native linker path uses the compatible system linker for the installed SDK.
On 2026-09-23, `testStdBytes.vj` compiled to a native executable and printed
`BYTES_OK`; `test_native_runtime_strings` passed 383/383. These checks remove
the old build blocker but do not establish typed Bytes API conformance. The
Bytes representation/error migration still needs positive and negative VM and
native contract tests.

### 9.2 Fixed-frame semantic divergence discovered during verification

The source/native HTTP query contract gate exposed a real cross-lane standard
library violation. `stdlib/express/request.vj:getQuery` explicitly returns the
last value for repeated keys and decodes parsed query values. The native
fixed-frame shortcut had its own parser that returned immediately on the first
key match and left percent-escapes undecoded. The ordinary source path and
structured `queryParams` path therefore agreed, while the optimized direct
frame path did not.

The owner fix consolidates direct and managed frame lookup on the shared native
query parser. The parser decodes key/value components and scans all occurrences
so the last one wins, matching the public standard-library contract. The
acceptance script
`scripts/checks/product/check_vj_source_http_query_contract.sh` now passes for
source VM and native execution, covering repeated keys, percent decoding,
missing keys, invalid integer input, and non-positive values. This is direct
evidence that conformance rules must cover optimizer/runtime fast paths, not
only public VJ declarations and ordinary VM execution.

### 9.3 Representation and lifecycle divergence confirmed in Bytes and DB

The inventory's `any` and integer-handle flags lead to different implementation
problems and must not be collapsed into a single type-annotation cleanup.

For Bytes, `src/vm/vm_stdlib_bytes.cpp` constructs GC-managed `VjBytes` objects
(`VJ_OBJ_BYTES`) in the VM. The current native path in
`src/runtime/vj_native_bytes.cpp` also allocates inline `VjBytes` objects and
registers them through the native boxed-object owner in
`src/runtime/vj_native_runtime.cpp`; it is not a separate vector of integer
byte records. Request-local objects use a thread-local registry and are
destroyed at request-scope teardown. Escaped/persistent objects use the
process-wide boxed-object vector protected by a mutex. Resolving an escaped
pointer scans that vector, and unregistering an object also scans it before
swap-removal. Therefore the verified issue is narrower and more precise than
the earlier description: resource destruction exists, but persistent native
value validation/reclamation has linear registry lookup and a shared lock.
The public `any` signature still erases Bytes identity, and invalid access is
still represented by values such as `0`, `-1`, `false`, or empty text. Replacing
`any` alone would not remove the native lookup/locking cost or establish
cross-lane lifecycle semantics. The owner task must define typed Bytes identity,
bounded lookup, escape ownership, and VM/native lifetime parity, then measure
creation, access, escape, and destruction under request churn and concurrency.

For DB connections, current source inspection finds no
`VJ_OBJ_DB_CONNECTION`, `VjDbConnectionObject`, or `vj_db_connection_wrap`.
The only live DB resource identity is an integer slot in the VM and a validated
native ABI token resolving to a registry entry. Public `std.db` returns integer
IDs. A DB object/finalizer experiment documented in an earlier draft was
removed because direct close is incorrect for pooled leases; that experiment
is historical and is not available to extend. The DB owner must therefore
build and prove one logical connection/lease owner across VM/native, rather
than adopt a supposedly existing wrapper.

Together these findings add a performance-relevant standard-library rule:
measure the owner representation and hot operation complexity, not only the
surface signature. A claimed typed/opaque API is not aligned if native values
still pass through a global linear registry or leak-producing handle table.

### 9.4 Bytes redesign constraints derived from implementation study

The cross-language evidence does not support copying one `slice` spelling or
one allocator. It supports explicit storage and lifetime contracts:

- Rust's `Vec<T>` makes contiguous storage and ownership of deallocation
  fundamental; its slice is a view whose lifetime is bounded by the owner.
- Node's `Buffer` makes copy-versus-share construction observable. Its legacy
  `Buffer.slice()` shares memory, unlike `TypedArray.slice()`, and the docs
  recommend `subarray()` for an explicit shared view.
- Java `ByteBuffer.slice()` and `duplicate()` share content but keep cursor
  state independent; a read-only view is separately expressible.
- V8 keeps backing storage in a `BackingStore`; ArrayBuffer references keep it
  alive, the allocator is thread-safe, and external memory is accounted for by
  the engine/embedder boundary. The raw data pointer is only valid while its
  ArrayBuffer remains live.

VJ must therefore replace the current native boxed-object linear validation
path with a bounded owner lookup, rather than introduce or optimize a second
integer Bytes handle table. The replacement must define one typed `Bytes`
owner and separate APIs/semantics for an owning copy and a shared view; every
view must retain the backing allocation, and mutable sharing must have an
explicit concurrency rule. VM GC and native artifact lifetime must release the
same backing allocation exactly once. The VJ, semantic builtin contract, VM
value, native object/ABI, serialization, and diagnostics must preserve Bytes
identity. No global per-operation lock or registry scan may remain on the
canonical byte access path.

The first implementation gate is not a source alias change. It is a backing
owner usable by both execution lanes, plus allocation/free accounting and
positive/negative tests for empty buffers, bounds, copy isolation, view
aliasing, mutation, GC/shutdown release, cross-thread handoff, and native/VM
parity. Performance acceptance must separately measure create/len/get/set,
copy, and shared-view paths with many live buffers; this will demonstrate that
lookup remains O(1) and that no process-global lock serializes unrelated
buffers. Until these gates exist, the Bytes surface remains non-conformant.

## 10. Current performance evidence

### 10.1 Verified runtime-boundary finding

The launcher-link audit found and fixed one independent defect: the lightweight
`vj` launcher linked the native host archive, but linker dead-stripping removed
the provider symbols that the VM discovers through `dlsym(RTLD_DEFAULT, ...)`.
The launcher now retains the provider entrypoints explicitly. After rebuilding,
the executable contains `vj_net_set_host_backend`,
`vj_net_server_run_native_workers`, and `vj_net_promote_http_request`, and a
prepared-image run no longer emits `vm_host_backend_unavailable` or
`vm_native_provider_unavailable`.

That fix is necessary but not sufficient. The first diagnostic label for the
same prepared-image run reported `entry=managed_aggregate`, but the detailed
`VJ_NATIVE_ASYNC` trace proved that `/health` actually entered
`native_integrated_async_frame_entry`: the VM frame handler was invoked, the
Promise was subscribed, and the request did not enter the ordinary aggregate
dispatcher. The label was itself incomplete because it did not count an async
frame entry as a frame plan; that diagnostic is now corrected. The remaining
Node gap is therefore not currently explained by a missing native provider or
by unconditional Request/Response materialization. The next owning task is to
measure and reduce the VM continuation/owner-checkpoint and database-await
resume cost, while retaining the typed frame/sink ABI as the canonical route.

This distinction is now a hard audit rule: link presence, provider discovery,
route-plan construction, handler-frame eligibility, and actual native dispatch
must be measured as separate facts. A benchmark that reports only a native
binary or a prepared image must not be described as native request execution.

The next owner-loop measurement found another concrete cost: the integrated
listener entered the VM task scheduler on every transport turn, including turns
with no runnable VM continuation. The listener now checks
`vj_vm_task_has_pending` before crossing that scheduler boundary. A release
build passed, and the prepared `/health` lane at concurrency 16 measured 4,606.85
requests/second with p50 3.294 ms and p95 4.642 ms for 60 requests. This is a
directional result rather than a final Node comparison because the prior
baseline used a different request mix; the full 1/4/16/64 matrix must be rerun
with identical paths and rounds before claiming a final improvement.

The same vjblog workload was run against the prepared VJ artifact and the
Node.js control on 2026-09-23. This is a current diagnostic snapshot, not a
release claim; it uses 60 requests per concurrency level and the benchmark's
`/health`, `/api/posts`, and `/api/metadata` workload.

After the owner-task admission fix, an identical single-endpoint matrix using
only `/health` and 60 requests per concurrency level measured:

| Concurrency | VJ prepared | Node control |
|---:|---:|---:|
| 1 | 3,063 req/s | 6,166 req/s |
| 4 | 4,565 req/s | 11,493 req/s |
| 16 | 4,878 req/s | 11,811 req/s |
| 64 | 4,062 req/s | 8,689 req/s |

The profile for the VJ concurrency-16 run recorded 61 borrowed-frame entries,
zero managed materializations, 19 owner transport polls, approximately 13.3 ms
of aggregate poll time, and approximately 0.003 ms average owner checkpoint
time. This rules out public HTTP object construction and the checkpoint lock as
the dominant cost for this route. The remaining comparison must therefore
focus on the VM continuation body, its repeated database await boundaries, and
the amount of work performed per resumed task.

The `/health` owner was then traced to its source implementation. A successful
health response performs two sequential `db.queryUrlAsync` operations: one
schema-table probe and one aggregate-count probe. Each operation creates a
separate Future/task, parks the async activation, publishes a completion, and
resumes the same VM continuation before the next query can be submitted. This
is evidence of a real continuation-amplification case, not proof that the
database worker itself is slow. The next runtime/library task is to support an
explicit structured async batch or driver-level compound-query contract so
independent database reads can be submitted together while preserving typed
ownership and cancellation; changing the application to synchronous I/O would
violate the listener non-blocking contract.

The first implementation of this correction is now active in
`vjblog/src/db/schema.vj`: the successful health probe uses one asynchronous
compound SQLite query and one continuation resume. With the same prepared
`/health`, 60-request, concurrency-16 benchmark, throughput increased from
4,878 req/s to 5,725 req/s and p95 latency decreased from 5.509 ms to 3.763
ms. The child profile recorded 61 `db_completion` events for 60 requests,
including the startup/readiness boundary, instead of the previous two query
completion streams per request. This is a validated continuation-amplification
reduction, not a synchronous-I/O shortcut.

A full post-change matrix (same runner, 60 requests, `/health`) measured:

| Concurrency | VJ prepared | Node control |
|---:|---:|---:|
| 1 | 3,344 req/s | 5,014 req/s |
| 4 | 5,787 req/s | 11,749 req/s |
| 16 | 5,752 req/s | 9,986 req/s |
| 64 | 3,981 req/s | 8,309 req/s |

These values are noisy short-run measurements, but the VJ improvement is
repeatable at concurrency 4 and 16 relative to the pre-change matrix. They do
not establish parity with Node; the remaining gap is now primarily the cost of
the single resumed VM continuation and the VJ HTTP/VM scheduling model.

The mixed application workload (`/health`, `/api/posts`, and `/api/metadata`)
was also rerun after the change:

| Concurrency | VJ prepared | Node control |
|---:|---:|---:|
| 1 | 3,347 req/s | 4,482 req/s |
| 4 | 5,932 req/s | 10,345 req/s |
| 16 | 5,932 req/s | 9,409 req/s |
| 64 | 4,263 req/s | 6,772 req/s |

This confirms the change is not limited to a synthetic health-only result, but
it also shows that database-backed list/metadata routes retain a substantial
gap. Their query composition and continuation count are now the next product
and standard-library owners to profile.

| Concurrency | VJ throughput | Node throughput | VJ p50 | Node p50 |
|---:|---:|---:|---:|---:|
| 1 | 2,392 req/s | 4,613 req/s | 0.354 ms | 0.184 ms |
| 4 | 3,719 req/s | 10,532 req/s | 0.943 ms | 0.277 ms |
| 16 | 3,479 req/s | 8,867 req/s | 3.938 ms | 0.757 ms |
| 64 | 3,228 req/s | 6,413 req/s | 12.681 ms | 6.237 ms |

The result confirms that startup-image loading is no longer the only problem.
The prepared VJ server is approximately 1.9x slower at concurrency 1 and
approximately 2.0x slower at concurrency 64 in this run. The next performance
investigation must therefore profile request execution and allocation, not
only source parsing, module initialization, or artifact loading.

The diagnostic run also observed continuation tier-up, but not uniformly for
all handlers. This supports the current runtime rule that continuation code
must not be published before real suffix feedback exists; it also identifies
feedback collection and dynamic standard-library boundaries as active owners
of the remaining gap.

An endpoint-isolation run at concurrency 16 produced the following additional
evidence:

| Workload | VJ throughput | Node throughput | VJ p50 | Node p50 |
|---|---:|---:|---:|---:|
| `/health` only | 4,222 req/s | 14,051 req/s | 2.903 ms | 0.678 ms |

The static endpoint is already more than three times slower in throughput even
without a database result set. This moves the next owner below the database
worker: route matching, managed handler dispatch, response-frame construction,
and the VM-owner transport boundary. The database path remains a separate
investigation, but it is not sufficient to explain the baseline gap.

The continuation-owner trace for a single `/api/posts` route exposed the next
runtime bottleneck. Resume durations split into a fast group of roughly
0.002--0.006 ms and a slow group of roughly 0.04--0.11 ms. The slow resumes
correlate with `continuation_not_scheduled` for
`handlePostsListAsync$asyncBody`, reason `continuation_feedback_insufficient`;
the repository query body did obtain a continuation mid-tier entry, while the
outer request handler repeatedly fell back to baseline/interpreter recovery.
This is direct evidence that continuation tier admission, not the database
worker or HTTP frame boundary, is leaving hot request code unoptimized. The VM
now has gated `VJ_NATIVE_ASYNC_TRACE` timing around `vm.resume` and
`vm.process` so the next change can be evaluated against this exact split.

### 10.2 Continuation feedback ownership findings

The continuation admission investigation found two implementation defects that
violated the feedback contract rather than a database or transport bottleneck:

1. `BC_O_GET` on an authenticated native HTTP frame returned immediately after
   loading the frame field and skipped runtime field-feedback recording. Ordinary
   heap-object field loads recorded the same observation. This made an HTTP
   handler appear to have no field-layout evidence even though the field had
   executed successfully.
2. Admission scanned from the current resume offset to the end of the whole
   async function. A later await segment therefore contributed unobserved call
   and field sites to the current resume entry and could permanently prevent
   tier-up for multi-await handlers.

The owning fixes are now in the VM/interpreter source: native frame field loads
record the same feedback as ordinary object loads, and admission bounds its
feedback walk at the next compiler-recorded `suspend_offset`. The HTTP sink is
not used as a substitute for feedback and no generic continuation is published
merely because a request has a native frame.

At the time this finding was first recorded, Release rebuild and benchmark
confirmation were pending because the host was below the build guard's free-
space watermark. The later verification is recorded below.

### 10.3 Verified continuation tier-up and clean benchmark

After the host recovered sufficient space, ReleaseFast rebuilt successfully.
The feedback trace then showed `handlePostsListAsync$asyncBody` producing a
`continuation_mid_tier_compiled` event with 21,480 bytes of optimized code;
subsequent activations reported `continuation_code_already_current`. The
repository continuation also continued to tier up. This proves the segment
boundary fix is active in the built artifact rather than only present in source.

A clean prepared-image run without diagnostic tracing used 60 requests at each
concurrency level. All 240 responses returned HTTP 200:

| Concurrency | VJ throughput | p50 | p95 |
|---:|---:|---:|---:|
| 1 | 2,376.6 req/s | 0.366 ms | 0.788 ms |
| 4 | 4,128.9 req/s | 0.798 ms | 2.542 ms |
| 16 | 6,855.6 req/s | 1.664 ms | 7.601 ms |
| 64 | 5,538.2 req/s | 8.568 ms | 9.029 ms |

This is a verified VJ improvement over the earlier c16 snapshot near 3.5k
req/s. The initial source-cold/Node mixed run below used only 200 requests per
round. Later longer and isolated runs supersede its throughput and latency
interpretation; retain the row as historical evidence only.

| Concurrency | VJ source ready | Node ready | VJ req/s | Node req/s | VJ p95 | Node p95 |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1,568 ms | 90 ms | 389 | 6,160 | 1.68 ms | 0.26 ms |
| 4 | 1,457 ms | 62 ms | 533 | 12,242 | 4.88 ms | 0.76 ms |
| 16 | 1,274 ms | 80 ms | 758 | 9,822 | 216.75 ms | 4.18 ms |
| 64 | 1,274 ms | 64 ms | 650 | 11,504 | 273.59 ms | 16.25 ms |

The same-process harness isolated a temporary database per lane and used the
same route mix, request count, keep-alive/client settings, and concurrency.
Because 200 requests per round were too few to characterize startup-time tier
transitions and tail latency, this table is not a stable throughput baseline.
Its 12–23x throughput ratio and extreme p95 values are superseded by the
longer, per-route measurements in section 10.4.

### 10.4 Node.js 26 source-run and route-isolation measurements

The Node control was upgraded from the previously installed Node 24.14.1 to
[Node 26.10.0](https://nodejs.org/en/blog/release/v26.10.0), the current
release on the measurement date. The measured runtime reports V8
14.6.202.34-node.34 and libuv 1.52.1. All VJ measurements use the ReleaseFast
artifact and the `source` lane (`vj run app.vj`, adjacent images and run cache
disabled). All listed rounds returned HTTP 200 and exited gracefully.

For isolated VJBlog routes, each lane used a fresh child process and temporary
database. The 2,000-request results below are the mean of two rounds. VJ values
are from the matching source-lane runs; Node values are from Node 26.10.0.

| Route | Concurrency | VJ req/s | Node 26 req/s | Node/VJ | VJ p95 | Node p95 |
|---|---:|---:|---:|---:|---:|---:|
| `/health` | 1 | 6,247 | 13,411 | 2.15x | 0.203 ms | 0.115 ms |
| `/health` | 16 | 9,174 | 28,472 | 3.10x | 2.616 ms | 1.009 ms |
| `/health` | 64 | 9,433 | 28,676 | 3.04x | 8.520 ms | 3.223 ms |
| `/api/posts` | 1 | 5,019 | 10,195 | 2.03x | 0.166 ms | 0.146 ms |
| `/api/posts` | 16 | 6,424 | 15,693 | 2.44x | 1.907 ms | 1.694 ms |
| `/api/posts` | 64 | 6,516 | 15,573 | 2.39x | 6.117 ms | 4.080 ms |
| `/api/metadata` | 1 | 5,661 | 11,979 | 2.12x | 0.179 ms | 0.145 ms |
| `/api/metadata` | 16 | 7,777 | 28,096 | 3.61x | 1.885 ms | 0.922 ms |
| `/api/metadata` | 64 | 7,746 | 28,038 | 3.62x | 9.238 ms | 3.032 ms |

The larger 10,000-request `/api/posts`, concurrency-64 run averaged 7,082 req/s
for VJ (two rounds) and 18,164 req/s for Node 26 (three rounds), a 2.57x
difference. Mean p50/p95/p99 were 8.16/11.73/14.02 ms for VJ versus
3.36/3.84/6.89 ms for Node. The earlier 160 ms p99 from a 2,000-request round
was not stable; the 10,000-request sample puts p99 near 14 ms, while each
runtime still had occasional single-request maxima above 50 ms. The remaining
posts gap is real, but the evidence does not support describing it as a
12–23x sustained throughput deficit.

The vjblog Node control is a route-level approximation, not yet strict semantic
parity. In particular, the Node `/health` handler performs fewer schema checks
than VJ's `schemaHealthStateAsync`; it holds prepared SQLite statements on one
connection, while VJ uses the URL-backed async pool; and it does not recreate
all VJ Express application middleware, response headers, and error policy.
Therefore the per-route table is diagnostic, not a language-only ranking.

The strongest current comparison uses the repository's populated response
fixture. It seeds the same deterministic two-post database independently for
each process, validates every measured response against a literal JSON oracle,
and exercises `/health`, `/api/posts`, and `/api/metadata`. The 2,000-request
results (two rounds per cell) are:

| Concurrency | VJ req/s | Node 26 req/s | Node/VJ | VJ p95 | Node p95 | Validated bodies per round |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 4,488 | 11,984 | 2.67x | 0.202 ms | 0.129 ms | 2,000 |
| 16 | 5,653 | 22,081 | 3.91x | 2.214 ms | 1.177 ms | 2,000 |
| 64 | 5,764 | 22,045 | 3.82x | 6.943 ms | 3.703 ms | 2,000 |

A longer populated mixed run at concurrency 64 used 10,000 requests per round
and two rounds per runtime. Every one of the 10,000 response bodies in each
round passed the independent oracle:

| Runtime | Mean ready | Mean throughput | Mean p50 | Mean p95 | Mean p99 |
|---|---:|---:|---:|---:|---:|
| VJ source | 883 ms | 6,377 req/s | 9.024 ms | 12.538 ms | 16.064 ms |
| Node 26.10.0 | 56 ms | 26,138 req/s | 2.318 ms | 3.200 ms | 4.878 ms |

This is a reproducible approximately 4.10x VJBlog application-path throughput
gap, with an approximately 3.9x request p50/p95 latency gap. The VJ maximum
latency was 176–198 ms in the two rounds, compared with 15–46 ms for Node;
these maxima are rare outliers, but unlike the earlier 2k-only result the p99
gap also persists at 10k requests. The source-to-ready difference remains
approximately 15.7x. The route implementation caveats above still apply, so
this is a product-path gap, not a clean language-only attribution.

To isolate the HTTP/runtime layer without database or full-product policy
differences, the repository's paired Express benchmark was also run with
identical `/health`, `/api/items/:id`, and `/api/echo` handlers, including
request-body validation, shape workload and middleware workload, 1,000
requests per round, and two rounds at each concurrency. Node ran under 26.10.0.
At concurrency 16, source VJ averaged 47.1k req/s versus Node Express 27.8k;
at concurrency 64 it averaged 46.6k versus 27.4k. Middleware results were
similar (47.3k versus 29.0k at c16; 46.3k versus 28.6k at c64). VJ p95 was
comparable or lower in those rows. Thus the generic source HTTP path is not
intrinsically slower than Node Express on this small workload. The large
VJBlog gap is concentrated in product/application execution and/or its data,
database, response, and middleware path; the custom Node vjblog control must be
made semantically equivalent before assigning the ratio to the language.

The paired benchmark's startup-to-application-ready mean was about 146 ms for
source VJ and 91 ms for Node at c16/c64. This small app is roughly 1.6x slower
to ready, not the 14–16x of the large VJBlog source entry. VJBlog source ready
was about 0.90 s in the route-isolation runs. This separates a modest generic
launcher/compiler gap from the much larger VJBlog dependency/configuration
startup cost; it does not excuse either gap.

### 10.5 Tier-up impact and remaining compiler coverage gap

A paired `/api/posts` source A/B at 2,000 requests per round (two rounds for
each cell) measured mid-tier off versus on:

| Concurrency | Mid-tier off | Mid-tier on | Throughput change | p95 off/on |
|---:|---:|---:|---:|---:|
| 1 | 4,933 req/s | 5,245 req/s | +6.3% | 0.165/0.159 ms |
| 16 | 6,476 req/s | 7,008 req/s | +8.2% | 1.875/1.651 ms |
| 64 | 6,675 req/s | 6,602 req/s | -1.1% | 6.162/7.977 ms |

Mid-tier contributes at low and medium concurrency but does not improve the
64-concurrency product case. In a separate instrumented 500-request c64 trace,
the two main posts async bodies did obtain continuation mid-tier code, but
many executed helpers were rejected (`invalid_fallthrough`,
`unsupported_graph_size`, or `unsupported_frame_size`). `invalid_fallthrough`
is produced when a block without a branch/return terminator does not have
exactly one successor or cannot emit its edge transfer. The current trace does
not yet distinguish those subcases, so the precise compiler defect remains
unproven. Instrumentation also records `continuation_code_already_current` on
subsequent resumes; it does not mean every hot helper was optimized.

This evidence narrows the next implementation task: establish why hot helper
CFGs reach the invalid-fallthrough rejection, then fix the generic CFG/SSA
lowering or terminator contract and add focused compiler regressions. Do not
paper over the issue with HTTP-specific inline helpers. The populated fixture
closes exact body parity for the tested posts/metadata routes, while health
checks and application middleware/headers still need to be mirrored before
calling the whole application ratio a pure language/runtime comparison.

The external compiler design reference matters here. V8 describes Sparkplug as
a deliberately fast, non-optimizing tier that mirrors interpreter-compatible
frames to remove bytecode decode/dispatch overhead; Maglev uses a deliberately
small SSA/CFG pipeline between that tier and TurboFan rather than attempting
to make one expensive optimizing compiler serve every workload. See the V8
[Sparkplug design](https://v8.dev/blog/sparkplug) and
[Maglev design](https://v8.dev/blog/maglev). VJ already has interpreter,
baseline, and mid-tier machinery, so the lesson is not “add a JIT label”; it is
to make tier admission reliable for real hot regions, keep frame/deopt contracts
cheap enough for rapid tier-up, and prove whether a higher optimization tier
is needed only after the current mid-tier reaches the hot request code. The
paired tiny-HTTP benchmark also cautions against blaming the listener wholesale:
on that route set VJ source is faster than Node Express, while the full
database-backed VJBlog path reverses the result.

### 10.6 Request-query conformance defect found during row-scaling audit

An attempted result-cardinality experiment used the same temporary SQLite
database and requested `/api/posts?limit=1` and `/api/posts?limit=50`. The Node
control returned `page_size=1` with one row and `page_size=50` with fifty rows.
The VJ source server returned `page_size=10` and ten rows for both requests.
This was reproduced with the baseline tier both enabled and disabled. The
experiment is invalid as a VJ-versus-Node row-scaling comparison and its
throughput figures must not be used to explain the performance gap.

The currently visible VJ ownership chain is `readApi.requestedPageSize` ->
`vj-express/request.getQueryPositiveInt` -> `getQuery`/`getQueryValue` ->
`std.object.get` -> `Request.queryParams`. Native listener-created lazy
Requests populate that field through `request_string_multimap` (VM listener)
or the HTTP frame query-object loader (native listener).

The differential has been reproduced over a real source `vj run` HTTP
listener on an isolated port. For one request with
`q=first&q=Ada%20Q&limit=50`, `req.query` retains the exact raw query, while
`getQuery(req, "q")` returns empty and `getQueryPositiveInt` uses its fallback.
In the same handler, `json.objectGetString(req.queryParams, "q")` returns
`Ada Q`, but `json.objectGet(req.queryParams, "q")` returns null and
`json.nodeType(req.queryParams)` reports `invalid`. A separate source test
proves `std.object.get` works for VM-owned JSON wrappers created by
`json.parseValue`; the failure is specific to the listener/frame-owned query
object boundary, not generic object access for all values. The Node control
returns the requested limit, so the row-scaling experiment remains invalid.

The VM getter had a dispatch-order defect: it classified every non-VM
`VJ_THROWN_VALUE_OBJECT` as a native dynamic struct before asking the owning
JSON ABI. Native JSON wrappers also cross this boundary as object-like values,
so `std.object.get` sent a JSON wrapper to `vj_rt_object_get_field_by_name`
instead of the JSON owner. The native JSON value getter already performs the
owner-safe dispatch between dynamic fields and JSON wrappers. The VM now tries
that owner getter first and only falls back to the HTTP frame/dynamic struct
lookup when the owner returns no value. Foreign `json.nodeType` similarly
delegates classification to the owning native JSON runtime, which has a
registry-validated wrapper path.

The independent source HTTP contract gate passes repeated-key selection, URL
decoding, missing keys, invalid limits, and non-positive limits using
`vj run --no-cache`. It asserts `std.object.get`, typed `json.objectGetString`,
and `json.nodeType == "object"` on the same lazy frame-owned query object.
The VM-owned JSON wrapper control also passes. Run the source-only phase with
`VJ_SOURCE_HTTP_ONLY=1`; the default gate continues with a paired
native-executable phase.

That native phase is currently blocked before requests execute: native
compilation on this host reports an undefined `vj_vm_task_has_pending` symbol,
and ld64.lld rejects architecture labels in the installed macOS 27 SDK `.tbd`
files. These linker failures are separate from the verified source-lane fix;
native parity therefore remains unverified. Do not close the broader query
contract until the native build boundary is repaired and the native phase
passes.

## 11. Independent standard-library philosophy research — 2026-09-23

### Official-source refresh — future-dated note, excluded from the 2026-09-23 audit

The principal cross-language claims were rechecked against official
documentation. The review verified: Rust's standard-library purpose and
`Result` for recoverable errors; Go's small `io.Reader`/`io.Writer` composition,
contextual errors, and cancellation propagation; Node's event-loop/worker-pool
separation and stream early-exit/backpressure behavior; Python's breadth of
portable, separately documented standard modules; Java `AutoCloseable` prompt
release; and Zig's explicit error sets, allocator choices, and ownership
documentation conventions. These sources confirm distinct mechanisms rather
than a universal API shape. They inform VJ's intended contract properties and
do not establish implementation conformance.

Primary pages checked in this refresh:

- [Rust standard library](https://doc.rust-lang.org/std/) and
  [`Result`](https://doc.rust-lang.org/std/result/)
- [Effective Go](https://go.dev/doc/effective_go) and [Go cancellation](https://go.dev/doc/database/cancel-operations)
- [Node.js event loop and worker pool](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop)
  and [streams](https://nodejs.org/api/stream.html)
- [Python 3.12 standard library](https://docs.python.org/3.12/library/)
- [Java SE 21 `AutoCloseable`](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/AutoCloseable.html)
- [Zig language reference](https://ziglang.org/documentation/master/)

This is a documentation-source refresh, not a newly completed line-by-line
survey of every VJ export. Current representative declarations still directly
show the contract split: `stdlib/std/db.vj` exposes both `connect() -> int`
with `-1` failure and `connectResult() -> Result<int, object>`; `task.vj`
uses `any` for task/future values; `bytes.vj` uses `any` for byte containers;
and `fs.vj` offers overlapping unchecked and `Result<..., object>` variants.
These inspected examples are sufficient to reject a claim of whole-library
conformance, but not to classify every standard-library operation.

The standard MUST therefore report today's conclusion as: **design-aligned,
surface-audited in representative high-risk families, but not owner-verified or
whole-library conformant**. Further work must inventory operations by owner
and lifecycle/failure contract before declaring a module complete. No blanket
“complies with mainstream languages” claim is permitted.

This section answers whether the current VJ standard library conforms to the
design philosophy of mainstream languages. The short answer is **not yet**.
The target principles are defensible, but implementation conformance is
uneven. This conclusion is based on current source inspection and a fresh
official-documentation review; it does not treat the inventory's heuristic
flags as proven defects.

### Research method and reference set

The comparison used primary language-maintainer documentation for Rust, Go,
Node.js 26, Python, Java, Swift, and Zig, plus the C++ RAII reference. It
compared observable API properties rather than syntax: failure and absence,
resource lifetime, composability, async scheduling, backpressure, allocation,
and module boundaries. Repository evidence was checked directly in
`stdlib/std/result.vj`, `db.vj`, `fs.vj`, `bytes.vj`, `task.vj`, `promise.vj`,
`net.vj`, and the checked-in public-API inventory script.

The official sources support these narrower conclusions:

- Rust `Option` and `Result` make absence and recoverable failure explicit;
  Rust also gives `Result` propagation/combinator operations, not merely the
  two enum variants.
- Go favors small behavior interfaces and contextual error values, and
  carries cancellation/deadlines through a request context. It does not use
  Rust's single-result shape as a universal rule.
- Node.js defines a small event-loop/worker-pool architecture. Streams make
  buffering and backpressure observable; filesystem callback and Promise APIs
  are both intentional, and the callback form can be cheaper for
  allocation-sensitive use. Therefore “make everything async” is not the
  cross-language lesson.
- Java's `AutoCloseable` plus try-with-resources gives deterministic scope
  cleanup, while Java's module graph demonstrates explicit platform layering.
- Python demonstrates broad standard-library coverage with documented,
  separately importable modules; breadth alone does not require one eager
  aggregate runtime path.
- Swift's structured concurrency gives tasks parent/child relationships,
  cancellation and isolation semantics; it explicitly warns against unsafe
  synchronous waiting on async work.
- Zig makes error sets and allocation policy visible, including allocator
  choice and out-of-memory handling. This is evidence for cost transparency,
  not a requirement that a GC language expose allocators on every API.
- C++ RAII binds resource release to object lifetime and handles early returns
  and exceptions; VJ must provide equivalent lifecycle guarantees through its
  own GC/resource model, not copy C++ syntax.

### Fresh VJ source findings

The earlier same-day inventory snapshot recorded **57 public VJ files, 1,570
exports, and 466 heuristic review flags**. A fresh rerun during this
revalidation scanned **57 files and 1,572 exports**: 456 canonical candidates,
650 framework candidates, and 466 review-required entries. The inventory is
heuristic and does not classify conformance; the change in total does not
establish that any API was added or repaired. Its risk flags are triage signals
only; manual inspection confirms the following representative contract
violations:

1. `stdlib/std/result.vj` currently defines only `Option<T>` and `Result<T,E>`
   variants. It does not yet provide the propagation/composition surface that
   makes those types practical as a coherent standard contract.
2. `stdlib/std/db.vj` exposes `connect -> int` with `-1`, checked
   `Result<int, object>` beside it, integer statement/result handles, and
   async functions returning `any`. The error payload is not a stable error
   taxonomy and wrapping the integer in `Result` does not type the resource.
3. `stdlib/std/fs.vj` keeps `bool`/sentinel APIs next to `Result` variants;
   file and directory handles and async results remain `any`. In particular,
   `readChunk` conflates empty data with EOF/error, while its checked sibling
   uses `Option<string>` for EOF and `Result` for error.
4. `stdlib/std/bytes.vj` exposes the core binary value as `any`; invalid
   indexing, conversion, and allocation still use `-1`, `false`, or `null`
   conventions at the native boundary. A currently edited native implementation
   now constructs registered `VJ_OBJ_BYTES` values rather than the previously
   audited process-global vector of numeric handles. That is a representation
   and lifetime improvement under active work, but does not make the public
   signature typed or establish VM/native ownership parity; do not retain the
   old vector diagnosis as the current source state.
5. `stdlib/std/task.vj` and `promise.vj` expose task/promise values, completion
   values and callback handlers as `any`; lifecycle operations often return
   booleans without a typed distinction between an already-terminal state,
   invalid value, cancellation, and operational failure.
6. `stdlib/std/net.vj` mixes client, listener, HTTP/frame, WebSocket, and
   rate-limit surfaces and uses integer server/connection IDs alongside
   `Result`/`Option` and `any` APIs. These concerns need owner-level layering;
   a blanket ban on convenient server APIs would not follow from the research.

The source supports a strong verdict for the inspected modules, but not a
claim that every inventoried export is defective. The audit must classify each
contract with its owning implementation and tests before migration.

### Hard-rule interpretation update

The normative rules are now version 1.1. They clarify two points from the
cross-language evidence:

- A single canonical failure/absence contract is a VJ design decision; the
  compared languages do not all use `Result`. Distinct synchronous,
  asynchronous, or streaming APIs may coexist only when their semantics are
  genuinely distinct and explicitly documented.
- `Result<T, object>` is not automatically a typed error contract. Error kind
  and actionable context must survive VJ/native/async boundaries. Likewise,
  adding `Reader`, `Stream`, structured tasks, or explicit allocator parameters
  is justified only by composition, ownership, bounded transfer, or measured
  cost—not by API imitation.

The cross-language goal is therefore **property alignment, not API cloning**:
one unsurprising contract per operation, observable error and resource
semantics, composable capabilities, bounded async transfer, deliberate module
admission, and cost-preserving implementation paths.

### Official sources reviewed

- Rust [`Option`](https://doc.rust-lang.org/std/option/) and
  [`Result`](https://doc.rust-lang.org/std/result/)
- Go [Effective Go](https://go.dev/doc/effective_go),
  [database cancellation](https://go.dev/doc/database/cancel-operations),
  and [database resource/query guidance](https://go.dev/doc/database/querying)
- Node.js 26 [event loop and worker pool](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop),
  [streams](https://nodejs.org/api/stream.html), and
  [iterable streams/backpressure](https://nodejs.org/api/stream_iter.html)
- Python [standard library](https://docs.python.org/3/library/) and
  [standard modules](https://docs.python.org/3/tutorial/modules.html)
- Java [`AutoCloseable`](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/AutoCloseable.html)
  and [module runtime API](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/Module.html)
- Swift [structured concurrency](https://docs.swift.org/swift-book/LanguageGuide/Concurrency.html)
  and [standard-library scope](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/aboutthelanguagereference/)
- Zig [language reference](https://ziglang.org/documentation/master/)
- C++ [RAII](https://en.cppreference.com/w/cpp/language/raii)

This remains an API/source audit. It does not certify runtime behavior,
whole-library VM/native parity, or performance conformance. Those require
owner-specific migration and acceptance evidence.

## 12. Independent targeted verification — 2026-09-23

The primary-source comparison and representative source findings were
independently rechecked against the current working tree after the first audit
pass. The check directly reopened `result.vj`, `db.vj`, `fs.vj`, `bytes.vj`,
`task.vj`, `promise.vj`, `array.vj`, the layer-closure plan, and the focused
stdlib test inventory. Official Rust, Go, and Java documentation was also
requeried. The conclusions below are limited to those observable facts.

Confirmed current facts:

- `Result<T,E>` and `Option<T>` are currently only enum declarations in
  `stdlib/std/result.vj`; common query, mapping, chaining, and error-propagation
  operations are not supplied there. Rust's official `Option` API documents
  such transformations and propagation as part of the usable abstraction.
- DB and filesystem modules visibly preserve old sentinel/boolean APIs beside
  checked forms. For example, `connect` returns `int`/`-1` while
  `connectResult` returns `Result<int, object>`; FS `readChunk` maps empty
  output to `None` while the checked form separately reports errors. Existing
  focused tests cover many checked cases, so this is not evidence that the
  whole FS/DB surface is untested; it is evidence that coexistence has not yet
  converged to a single canonical contract.
- `Bytes`, tasks, and promises expose core values, callbacks, and async
  completions as `any`. `stdlib/std/array.vj` also retains a throwing indexed
  accessor alongside `at`, whose optional return makes its absence behavior
  materially different. This is a classification candidate, not enough by
  itself to call both spellings redundant.
- The layering tasklist records `VJLANG-STDLIB-LAYER-001..003` as complete.
  Those milestones establish module classification and layer deliverables;
  they do not prove that every current public signature meets the newer
  contract rules. Queue completion and present-day conformance are separate
  claims and must not be substituted for one another.
- Go's `Effective Go` documents small behavior interfaces and errors carrying
  operation/path/cause context; Java's official try-with-resources guidance
  documents deterministic close scope. These support contract properties,
  not a requirement to reproduce Go or Java syntax.

Therefore the verdict remains: **VJ's chosen philosophy is defensible and
property-aligned, but the inspected implementation is not yet consistently
conformant.** The gap is supported by source, not inferred from inventory
counts. This pass did not classify every inventoried export, run every focused test,
prove all VM/native paths, or establish performance parity. No implementation
or migration status should be changed based on this research refresh alone.

## 13. Normative authority and queue ownership

The single hard-rule authority is
`docs/standards/vj-standard-library-design-rules.md`. This audit supplies
evidence and owns the ordered migration queue below; it does not independently
change normative rules. Historical research in
`docs/research/vj-standard-library-design-philosophy-audit-2026-09-22.md` is
supporting evidence only. The heuristic inventory at
`scripts/checks/language/stdlib/inventory_vj_stdlib_api.py` is a triage tool,
not a conformance checker: an entry marked `review-required` is not a confirmed
defect, and totals are not pass/fail rates.

### Ordered migration queue

Execute one item at a time, beginning at the earliest unclosed owner contract.
The DB resource contract is the current P0 owner slice and is governed by
`vj-db-result-ownership-rebuild-plan-2026-09-22.md`; it subsumes the DB rows of
PHIL-001 and PHIL-003. Do not start an independent general sentinel-removal
batch ahead of that cross-lane owner repair. Every item requires owning-source
inspection, consumer inventory, focused positive and negative tests, VM/native
parity where applicable, lifecycle evidence, and removal of superseded public
contracts. Do not create a parallel queue or mark a row complete from research
or inventory output alone.

| ID | Priority | Scope | Exit evidence |
|---|---|---|---|
| STDLIB-PHIL-001 | P0 | Classify sentinel, boolean, null, throwing, and checked API pairs by operation and choose one canonical absence/failure contract; DB connection/resource rows are owned by the DB rebuild plan | Owner-reviewed matrix; no ambiguous new API; migration owner for each legacy signature |
| STDLIB-PHIL-002 | P0 | Define stable typed error kinds and contextual payloads across sync, async, VM, and native boundaries; close with the current DB resource migration | Error identity/context parity tests for not-found, invalid input, closed, cancelled, timeout, and I/O failure |
| STDLIB-PHIL-003 | P1 | Migrate resource ownership by domain, beginning with the existing DB owner plan `vj-db-result-ownership-rebuild-plan-2026-09-22.md`; do not create a competing DB task | Per-resource lifecycle matrix and close/cancel/shutdown tests; integer identifiers hidden from canonical VJ signatures |
| STDLIB-PHIL-004 | P1 | Canonicalize typed Future/Task results and `await` consumption/transfer semantics | No `any` on canonical task completion path; success/error/ownership parity across VM/native |
| STDLIB-PHIL-005 | P1 | Establish portable small capability contracts for read/write/close/iteration/stream/cancellation | Independent implementations compose without framework/provider dependencies; allocation and buffering documented |
| STDLIB-PHIL-006 | P2 | Canonicalize byte buffers, borrowed views, and typed database row/stream access | Copy-vs-view, backing-owner, mutation, close, bounded-memory tests; no canonical `any` representation |
| STDLIB-PHIL-007 | P2 | Audit blocking effects, event-loop ownership, cancellation propagation, and stream backpressure in standard I/O | Owner-loop nonblocking tests; bounded queue/backpressure and terminal-state tests |
| STDLIB-PHIL-008 | P2 | Enforce demand-driven module/provider admission and artifact reuse | Minimal-import tests prove unused providers/frameworks are not admitted; source/prepared/native phase evidence |
| STDLIB-DOC-009 | P3 | Publish canonical module contracts and migration/deprecation notes after API convergence | Docs/examples use canonical signatures; migration status links to passing owner tests |

These IDs are the only active cross-language stdlib migration queue. Existing
foundation milestones remain historical completion records and do not prove
present-day conformance. Task completion requires updating this table with
evidence; change the normative rules only when the accepted contract itself
changes.

### PHIL-001 owner evidence: database boundary

Current direct source evidence for `stdlib/std/db.vj` shows that the checked
functions are not yet canonical typed resource contracts: `connect()` returns
`int` with `-1`, while `connectResult()` returns `Result<int, object>`; `exec`,
`query`, `prepare`, and pool APIs also retain sentinel/boolean forms. Their
consumers include the VM registration/lowering, native runtime ABI, LLVM
lowering, standard tests, examples, and vjblog production code. This makes the
database the earliest high-impact owner slice, but it does not authorize a
signature-only rename or an `int`-inside-`Result` cleanup.

The accepted DB end state and removal gates are owned by
`docs/plan/vj-db-result-ownership-rebuild-plan-2026-09-22.md`: first unify the
logical resource lifetime and representation across VM/native/LLVM, then
migrate consumers and delete integer/sentinel public forms and their
registrations/lowerings. Accordingly, PHIL-001 is **in progress, not complete**;
the audit queue records scope and authority but does not duplicate that owner
plan's implementation checklist. No legacy DB public operation may be marked
removed until the plan's consumer inventory and cross-lane lifecycle gates
pass.

### Design transfer: what the source implementations imply for VJ DB

Official implementation evidence narrows the DB repair; it does not justify
copying another language's syntax or memory model:

- Rust separates ownership from access through owned values and borrows. VJ is
  GC-managed and gradual, so it should not pretend to have Rust's compile-time
  affine guarantees. It can still make the connection a non-forgeable opaque
  runtime value, define aliasing explicitly, and make `close` invalidate every
  alias deterministically. GC finalization is a safety net, not the advertised
  cleanup scope.
- Go `database/sql` separates the concurrently shareable `DB` pool from a
  connection-bound `Tx`/`Conn`; commit or rollback releases that connection
  lease back to the pool. VJ's URL query path must likewise represent pool
  ownership separately from a physical SQLite connection and must never make a
  result cursor secretly keep a pooled lease alive after publishing to another
  executor.
- Java `AutoCloseable` and try-with-resources make deterministic cleanup
  lexical and exception-safe. VJ should expose a structured close scope only if
  the language can guarantee cleanup on return, throw, and cancellation; until
  then explicit close plus idempotent terminal state remains required.
- Node's event-loop/worker-pool rule makes blocking work and completion
  handoff part of the public async contract. VJ DB await must document which
  executor owns the SQLite operation, how cancellation reaches it, when the
  lease returns, and how the owner is woken; returning a task-shaped value by
  itself is not an async contract.
- Go's error return and Rust's typed `ErrorKind` show complementary properties:
  an error is inspectable and carries stable category/context, while callers
  can preserve the cause. VJ `Result<T, object>` is not sufficient until DB
  callers can distinguish invalid URL, unsupported driver, closed connection,
  busy/timeout, cancellation, and SQL failure without parsing message text.

The concrete VJ root cause is not just "we need resource wrappers": current
source has no DB-specific GC object/owner. The VM native registration returns
integer slots; LLVM lowers public connection parameters as `i64`; and the
native ABI resolves tagged tokens to a registry entry. `i64` is not inherently
wrong as a transport word; the defect is that the public source type is `int`,
so the type system cannot distinguish a resource from an ordinary number and
the VM/native values are not governed by one owner contract. The root fix is
one VJ-level opaque resource type across source/VM and native lowering, followed
by deleting both integer public signatures; do not add a third
`connectResource` spelling. A tagged 64-bit token may remain as native
transport if VJ source cannot forge or confuse it with `int` and every native
owner boundary validates domain, kind, and lifetime. The ABI representation is
not itself the public API contract. The current type guide describes
`type Name = T` as an alias, so merely renaming `int` is insufficient.

The existing database owner plan remains authoritative for implementation
order and acceptance. The first implementation checkpoint is not "introduce a
wrapper"; it is to make one connection value type flow through connect, close,
sync query, async query submission, transactions, baseline/tiered code,
LLVM-native calls, GC/shutdown, and startup-image validation, with invalid-kind
and closed-state errors identical across lanes. Then proceed to statement and
cursor ownership and bounded row transfer.

Official primary sources:

- [Rust ownership and borrowing](https://doc.rust-lang.org/book/ch04-00-understanding-ownership.html)
- [Rust `std::io::Error`](https://github.com/rust-lang/rust/blob/main/library/std/src/io/error.rs)
- [Go `database/sql` implementation](https://github.com/golang/go/blob/master/src/database/sql/sql.go)
- [Go `Effective Go`: interfaces and error returns](https://go.dev/doc/effective_go)
- [Java `AutoCloseable` contract](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/AutoCloseable.html)
- [Node.js event loop and worker-pool contract](https://nodejs.org/learn/asynchronous-work/dont-block-the-event-loop)

## 10. Independent design-philosophy refresh — 2026-09-23

This refresh asks a narrower question than API inventory: does the *normative
VJ design* reflect mainstream standard-library philosophy, and does the
*checked-in public API* actually obey that design? These are separate claims.

### Finding

VJ's target philosophy is defensible and substantially aligned with mainstream
practice at the level of engineering properties. The current API surface is
not yet conformant to that target. The largest proven gap remains inconsistent
contracts, not missing feature breadth.

The comparison does **not** reveal one universal mainstream standard-library
philosophy. In particular:

- Rust uses `Option`/`Result` and ownership/borrowing; Go commonly returns a
  value plus `error` and composes small behavioral interfaces; Java and Node.js
  commonly surface exceptions/rejections; Python uses exceptions. Therefore
  VJ's mandatory `Result`/`Option` policy is a coherent VJ language choice,
  not a direct consensus rule of all mainstream languages.
- Node.js deliberately has sync, callback, and Promise filesystem families.
  Its current v26 documentation says the sync family blocks the event loop and
  says callbacks may use less time and memory than Promise forms in
  performance-critical cases. VJ should require honest effect/cost semantics
  and protect the listener owner loop, not require every API to have an async
  spelling or claim Promise is intrinsically faster.
- Python and Java show that broad capability coverage can coexist with package
  boundaries. Swift makes the distinction especially explicit: its base
  standard library is separate from higher-level Core Libraries. VJ should
  decide which packages are guaranteed portable language/runtime foundation,
  which are platform services, and which are providers/frameworks; a large
  `std` namespace alone is not evidence of a well-layered library.
- Rust-like ownership guarantees cannot be claimed by VJ merely by wrapping
  native IDs. VJ is gradual and GC-managed. Its achievable contract is a
  non-forgeable domain value, explicit aliasing/transfer rules, deterministic
  close invalidation, and cross-lane enforcement. Any stronger static
  borrowing claim is blocked on type-system support.

The current VJ API concretely violates its own target in representative owners:

| Surface | Checked-in shape | Assessment |
|---|---|---|
| `std.db` | `connect -> int` with `-1`, plus `connectResult -> Result<int, object>`; result handles are `int`; async tasks and parameters include `any` | Not conformant: duplicate failure APIs, untyped resource identity and task result |
| `std.fs` | `write -> bool`, `writeChunk -> int` with error sentinel, and `Result` alternatives; handles and async results are `any` | Not conformant: operation contract and resource type remain split |
| `std.task` | task, timer, cancellation token, and awaited result are exposed as `any` | Not conformant: lifecycle exists in implementation but the public type does not establish ownership/transfer |
| `std.bytes` | constructors, storage, views, and operations use `any` | Not conformant: the binary representation and copy/view ownership are not statically visible |
| `std.net` | sentinel `listen -> int` coexists with checked network forms; cancellation token is `any`; the facade spans multiple layers | Not conformant: mixed failure/resource contracts and unclear foundational boundary |

These are direct source observations, not heuristic-inventory classifications.
They do not establish that every export is defective or that every module has
been exhaustively reviewed. The current inventory run reports 57 VJ files and
1,572 exported declarations; its 466 `review-required` labels remain triage
signals, not confirmed defects or a conformance percentage.

### Additional philosophy dimensions to govern

The existing hard rules cover failure, ownership, async, cost, and layering
well. The comparative review highlights four dimensions that should also be
made explicit during API convergence:

1. **Compatibility and evolution.** Every public module needs a stated
   stability level, deprecation/removal policy, and source-breaking-change
   release note. Removing duplicate legacy APIs is the target, but the
   migration itself must be versioned and deliberate.
2. **Portability and capability availability.** Each API should state whether
   it is portable core, platform-specific, provider-backed, or optional, and
   how unavailable capability is reported. Python's documented platform
   variation and Java's module boundaries show why package presence must not
   imply universal runtime availability.
3. **Behavioral, not nominal, abstraction.** A `Reader`, `Stream`, or typed
   resource declaration is not enough. EOF, partial progress, ordering,
   buffering, cancellation, close races, error identity, and alias behavior
   need observable tests. Node streams make backpressure semantics explicit;
   Go's small interfaces work because operations have established behavior.
4. **Core/runtime coupling and admission.** Foundational types often require
   compiler/runtime coordination (Swift documents this explicitly), while
   higher-level services can remain modular. VJ's type, VM, native ABI,
   startup-image, and provider contracts must be versioned and tested together
   without admitting unrelated modules into minimal programs.

These are audit requirements and recommendations, not a claim that the
normative rules document already contains a complete compatibility or platform
policy. Before declaring an API module conformant, its owner should record
these policies alongside the rules already in §13 of the normative standard.

### Evidence refreshed in this pass

This pass directly reviewed the VJ signatures in `result.vj`, `db.vj`,
`fs.vj`, `task.vj`, `bytes.vj`, and `net.vj`, reran the heuristic inventory,
and checked official primary documentation from Rust, Go, Node.js, Python,
Java, Zig, and Swift. The current Node.js v26 filesystem reference confirms
the three API families and their distinct event-loop/performance properties;
the current stream reference specifies backpressure behavior. The language
sources support the principles above but do not prove VJ parity or runtime
performance. No implementation migrations were performed by this research.

References checked directly in this refresh:

- [Rust `Result`](https://doc.rust-lang.org/std/result/) and
  [ownership](https://doc.rust-lang.org/book/ch04-00-understanding-ownership.html)
- [Go `Effective Go`](https://go.dev/doc/effective_go)
- [Node.js v26 filesystem](https://nodejs.org/api/fs.html) and
  [streams](https://nodejs.org/api/stream.html)
- [Python 3.14 standard library](https://docs.python.org/3.14/library/index.html)
- [Java SE 26 API modules](https://docs.oracle.com/en/java/javase/26/docs/api/)
  and [`AutoCloseable`](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/AutoCloseable.html)
- [Zig 0.15.1 language reference](https://ziglang.org/documentation/0.15.1/)
- [Swift standard library](https://www.swift.org/documentation/standard-library/),
  [Core Libraries](https://www.swift.org/documentation/core-libraries/), and
  [structured concurrency](https://docs.swift.org/swift-book/LanguageGuide/Concurrency.html)

### Verdict

**Design intent: broadly aligned, with explicit VJ-specific choices. Current
implementation: not yet aligned consistently.** VJ should borrow shared
properties—predictable contracts, typed identity where possible, explicit
lifecycle/effects, composable boundaries, and honest cost—without claiming
that mainstream languages agree on one error syntax, ownership model, or
sync/async surface. The next work remains the existing ordered P0/P1 owner
queue; adding more API breadth before those contracts converge would deepen
the inconsistency.

## 14. Independent research refresh — 2026-09-23

This refresh rechecked the question against official language documentation
and current source in the working tree. It is research and diagnosis only: no
API, queue status, or implementation was changed.

### Reference philosophy, stated narrowly

- Rust's `Option` and `Result` make absence and recoverable failure explicit;
  `Result` is also a usable composition surface with mapping and propagation,
  not only two enum variants.
- Go's `io.Reader`/`io.Writer` demonstrate small behavioral capabilities, and
  its error values can retain operation, path, and cause context. This does
  not imply every language should copy Go's multiple-return syntax.
- Node.js documents an event-loop/worker-pool split and warns against blocking
  either owner; streams make buffering and backpressure part of behavior.
- Python demonstrates broad batteries-included coverage through documented
  modules. Breadth need not mean one monolithic API or mandatory eager use.
- Java groups foundational platform APIs in `java.base` and uses
  `AutoCloseable` for resources that require explicit closure.
- Zig makes error effects and allocator policy visible, including allowing a
  library caller to choose an allocator. These are useful cost principles,
not a requirement that VJ expose allocator parameters everywhere.

VJ's requirement that compilation resume from the latest valid cache, linked
artifact, or startup image is a product/runtime performance contract derived
from VJ's direct-run goal. It is not a shared standard-library design rule
demonstrated by the comparison languages and must be labeled as a VJ-specific
policy, not as a borrowed consensus principle.

The common design philosophy is therefore not a single syntax or memory
model. It is coherent, documented behavior at module boundaries: callers can
understand failure/absence, composition, ownership, effects, and costs. VJ's
single canonical `Result`/`Option` decision is VJ-specific and must not be
misrepresented as universal mainstream practice.

### Current VJ evidence confirmed

The inventory was rerun and reports 57 VJ source files and 1,572 public
exports, of which 466 receive heuristic review flags. These figures are only
triage counts and do not measure a conformance percentage. Direct inspection
confirmed the previously identified high-risk shapes:

| Owner | Directly observed shape | Finding |
|---|---|---|
| `std.db` | `connect -> int` with `-1` beside `connectResult -> Result<int, object>`; query/result resources are integer handles; async completion is `any` | Failure, error typing, resource identity, and async ownership have not converged |
| `std.fs` | boolean/sentinel operations beside `Result<..., object>` forms; file/directory and task values are `any`; `readChunk` treats empty text as EOF while the checked form separates EOF from error | Overlapping contracts and ambiguous empty/EOF semantics remain |
| `std.task` | task, cancellation token, and completion surfaces accept/return `any` | Lifecycle operations exist, but public type contracts do not encode domain or transfer |
| `std.bytes` | byte storage, constructors, views, and operations accept/return `any` | Copy/view ownership and representation are not expressed by the public type |
| `std.net` | integer listener/connection identifiers coexist with `Result`/`Option` and `any` | Public failure/resource forms and layer boundaries are mixed |
| `std.result` | public `Option` and `Result` enums exist, but the common composition/propagation operations are not established as a complete standard contract | The vocabulary exists; usability and consistent adoption remain incomplete |
| `std.time` | `parse` is documented as Unix-only and returns `-1` on failure | Per-operation platform availability and typed failure are not consistently expressed |

These observations establish that the inspected families are not conformant
to VJ's own normative target. They do not establish that every export is
wrong. The inventory script classifies signature patterns only; it cannot
infer intent, ownership, platform support, native behavior, or test coverage.

### Answer

VJ's **chosen design direction is broadly consistent with properties valued by
mainstream languages**, but the **current public standard library does not
consistently implement that direction**. The largest demonstrated gaps are
contract convergence (not module count), statically identifiable resource and
async values, structured errors, explicit empty/EOF/partial-progress
semantics, module/cost boundaries, and platform-capability disclosure.
Compatibility/evolution policy and per-export platform guarantees still need
owner-level evidence before a module can be called conformant.

This is a high-confidence diagnosis for the inspected DB, FS, task, bytes, net,
and result families, but it is not an exhaustive audit of all 1,572 exports,
nor proof of VM/native semantic parity or performance. The already ordered
`STDLIB-PHIL-001..008` and `STDLIB-DOC-009` queue remains authoritative; this
refresh does not reorder or mark it complete.

Official sources directly checked in this refresh:

- [Rust `Result`](https://doc.rust-lang.org/std/result/) and
  [standard library](https://doc.rust-lang.org/std/), plus the official
  [ownership](https://doc.rust-lang.org/book/ch04-00-understanding-ownership.html)
  and [`Vec<T>`](https://doc.rust-lang.org/std/vec/struct.Vec.html) contracts
- [Go Effective Go](https://go.dev/doc/effective_go),
  [database cancellation](https://go.dev/doc/database/cancel-operations), and
  [Go 1 compatibility](https://go.dev/doc/go1compat)
- Node.js v26 [filesystem](https://nodejs.org/api/fs.html),
  [streams](https://nodejs.org/api/stream.html),
  [errors](https://nodejs.org/api/errors.html), and
  [event-loop/worker-pool guidance](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop)
- Python 3.14 [standard-library reference](https://docs.python.org/3/library/index.html)
  and [asyncio tasks/cancellation](https://docs.python.org/3/library/asyncio-task.html)
- Java SE 26 [`java.base`](https://docs.oracle.com/en/java/javase/26/docs/api/java.base/module-summary.html),
  [`AutoCloseable`](https://docs.oracle.com/en/java/javase/26/docs/api/java.base/java/lang/AutoCloseable.html),
  and [`Deprecated`](https://docs.oracle.com/en/java/javase/26/docs/api/java.base/java/lang/Deprecated.html)
- [Zig 0.15.1 language reference](https://ziglang.org/documentation/0.15.1/)
- Swift [standard library](https://www.swift.org/documentation/standard-library/)
  and [Core Libraries boundary](https://www.swift.org/documentation/core-libraries/)

This refresh verified reference-language properties; it did not execute every
VJ standard-library operation. Repository source evidence is limited to the
explicitly listed modules, direct owners, and inventory scan described above.
The inventory reports 57 files, 1,572 public exports, and 466 heuristic review
flags. Those numbers are not conformance totals. The current source review
confirms representative DB, FS, task, Bytes, and network contract divergence;
whole-library behavioral and cross-lane conformance remain unverified.

## 15. Research conclusion and next action

The comparative research is sufficient to set VJ's standard-library design
constraints; more broad philosophy surveys are not the next bottleneck. The
remaining uncertainty is repository-local and must be resolved by auditing
each public operation against its owning implementation, consumers, tests, and
supported execution lanes.

Current evidence level:

- **Design-aligned:** yes. The normative rules deliberately combine shared
  contract properties with clearly labeled VJ-specific choices.
- **Surface-audited:** partial. Representative DB, FS, task, Bytes, network,
  result, and time surfaces were inspected; the 57-file/1,572-export scan is
  heuristic triage, not a completed per-export review.
- **Owner-verified / cross-lane-verified:** not established for the library as
  a whole. A handful of targeted runtime tests do not close every public
  operation's behavior, lifecycle, VM/native parity, or startup impact.
- **Performance-verified:** workload-specific only; no global standard-library
  performance claim follows from this design audit.

Therefore, VJ's **chosen philosophy is broadly aligned**, but its current
standard library **is not consistently conformant**. Do not conduct another
unbounded language-survey phase before execution. Continue with the existing
`STDLIB-PHIL-001..008` and `STDLIB-DOC-009` queue, starting at the earliest
incomplete owner task, and record evidence at the operation level. The primary
root cause remains accumulated public contracts without a single convergence
owner and enforceable closure gates—not insufficient module breadth.

## 16. Focused standard-library conformance answer — 2026-09-23

### Verdict

VJ's chosen design philosophy is directionally aligned with mainstream
languages, but the inspected public standard-library families are not yet
consistently conformant. This conclusion is deliberately narrower than a
whole-library verdict: the inventory covers 57 source files and 1,572 public
exports heuristically, while direct owner inspection in this audit covers
representative result, filesystem, database, task, byte, collection, JSON,
process, and network surfaces. Counts are not a conformance score.

The sources support engineering properties, not a single universal API style:
Rust documents `Result`/`Option` as typed outcomes; Go emphasizes small
behavioral interfaces and contextual errors; Node.js documents its event-loop
and worker-pool boundary plus stream behavior; Python and Java demonstrate
broad but separately discoverable standard-library modules; Java also gives
deterministic resource closing a first-class contract. VJ's choice to make
`Result`/`Option` canonical is a deliberate VJ design, not a claim that every
reference language uses those types.

### Module-level surface scorecard

Status describes only source-surface/design review unless a stronger evidence
level is explicitly stated. `not verified` means the required owner behavior
or lane tests were not run as part of this audit; it is not an implicit pass.

| Module/family | Contract coherence | Errors/absence | Ownership/lifecycle | Composition/ergonomics | Parity/cost | Evidence and representative source |
|---|---|---|---|---|---|---|
| `std.result` | partial | partial | not applicable | partial | not verified | `Option<T>` and `Result<T,E>` exist, but the module currently consists of enum declarations without an established operation/propagation toolkit (`stdlib/std/result.vj`) |
| `std.fs` | nonconformant | nonconformant | nonconformant | partial | not verified | Sentinel/bool and `Result` spellings coexist; handles/tasks are `any`; `readChunk` conflates empty content with EOF while `readChunkResult` separates error (`stdlib/std/fs.vj`) |
| `std.db` | nonconformant | nonconformant | nonconformant | partial | not verified | Integer IDs and `-1` coexist with `Result<int,object>`; async results are `any`; prepared statements, pools, connections, and result sets use integer identities (`stdlib/std/db.vj`) |
| `std.task` | partial | not verified | nonconformant | partial | not verified | Lifecycle enum and cancel/close operations exist, but task and cancellation values are `any`; no static domain/transfer contract (`stdlib/std/task.vj`) |
| `std.bytes` | partial | not verified | partial | partial | not verified | Binary/string distinction exists, but all byte values and slices are `any`, obscuring the representation/ownership boundary (`stdlib/std/bytes.vj`) |
| `std.collections` | nonconformant | nonconformant | nonconformant | nonconformant | not verified | Integer IDs and `any` values, `[found,value]` tuple lookup, and duplicate `Len`/`Size` spellings remain (`stdlib/std/collections.vj`) |
| `std.jsonValue` | partial | partial | not applicable | partial | not verified | A JSON-specific recursive union is a better boundary than unconstrained `any`, but `fromAny` maps invalid/non-JSON kinds to `null`; detailed parse/validation behavior needs owner tests (`stdlib/std/jsonValue.vj`) |
| `std.process` | partial | partial | nonconformant | partial | not verified | Process objects and wait results are `any`; close/terminate/kill exist but resource type and exit/error semantics require owner verification (`stdlib/std/process.vj`) |
| `std.net`/`std.http` | nonconformant | nonconformant | nonconformant | partial | not verified | Integer server/connection IDs and bool/sentinel APIs coexist with `Option`/`Result`; frame APIs expose `any`; `net` mixes client, listener, HTTP-frame, WebSocket and rate-limit surfaces (`stdlib/std/net.vj`) |

This is a representative surface audit, not an operation-by-operation audit of
all 1,572 exports. In particular, the scorecard does not claim VM/native,
optimized-tier, startup-image, platform, or performance conformance. Those
dimensions remain unverified until their owners supply focused evidence.

### Root-cause diagnosis

The demonstrated root cause is API accumulation without an enforced
convergence owner: checked forms were added beside old sentinel/bool forms,
while opaque runtime values and integer handles remained public. The repository
has a target philosophy and a growing module inventory, but lacks a complete
per-operation mapping from public API to canonical contract, implementation
owner, consumer migration, and lane-specific acceptance evidence. This is why
the library can look feature-rich while remaining difficult to use uniformly.

The existing ordered `STDLIB-PHIL-001..008` and `STDLIB-DOC-009` queue remains
authoritative. This scorecard does not re-order tasks, mark implementation
complete, or authorize parallel wrappers. The next task must follow the
authoritative queue and close one owning contract end-to-end.

### Primary-source cross-checks

- Rust [`Result`](https://doc.rust-lang.org/std/result/): recoverable failures are represented by `Ok`/`Err`; [`Option`](https://doc.rust-lang.org/std/option/) represents optional values.
- Go [Effective Go](https://go.dev/doc/effective_go): small interfaces are composable; errors may retain operation/path context.
- Node.js v26 [streams](https://nodejs.org/api/stream.html) and [event-loop/worker-pool guidance](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop): streaming and not blocking the event loop are explicit API/runtime concerns.
- Python 3.14 [module index](https://docs.python.org/3.14/py-modindex.html): broad capabilities remain separately discoverable as modules.
- Java SE 26 [`AutoCloseable`](https://docs.oracle.com/en/java/javase/26/docs/api/java.base/java/lang/AutoCloseable.html): external resource close behavior is a public lifecycle contract.

### Audit limits

This pass re-inspected VJ declarations for the families in the scorecard and
checked the official primary-source references above. It did not execute
standard-library tests or inspect every native implementation in those
families, so it does not elevate any row to `owner-verified`,
`cross-lane-verified`, or `performance-verified`. The answer is sufficient to
say that current design intent is aligned but representative public surfaces
are not yet conformant; it is not sufficient to certify the whole library.
