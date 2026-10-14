# VJ Standard Library Design Philosophy Audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Normative rules extracted from this research are maintained in
> [`docs/standards/vj-standard-library-design-rules.md`](../standards/vj-standard-library-design-rules.md).
> This document is the evidence and source record; the standards document is
> the enforcement authority.

Date: 2026-09-22  
Status: Research baseline; implementation work must follow the rules in this document.

## Latest execution evidence — 2026-09-23

The native `/api/posts` path was profiled serially against the equivalent Node
workload at 100 requests and concurrency 16. The result was:

| Lane | Throughput | p50 | p95 | Ready time |
| --- | ---: | ---: | ---: | ---: |
| VJ native | 6,451 req/s | 1.93 ms | 4.08 ms | 39.6 ms |
| Node equivalent | 8,273 req/s | 0.97 ms | 6.03 ms | 82.5 ms |

The VJ profile proves that the database and typed-row lowering are already
active: 200 typed DB row direct-handle events, 100 typed DB row streams, 200
rows streamed, zero conversion calls, and about 0.219 ms total SQL query time
for the sample. The remaining cost is not a missing database worker or a
generic JSON array walk. The profile records 20 transport polls, 38 owner-ready
calls, an average owner-ready gap of 0.571 ms, and roughly 0.173 ms average
stringification time. This identifies the next owner task as completion
publication and owner-loop wakeup/response scheduling, not pool-size tuning or
whole-result detachment.

This evidence also refines the async standard-library rule: an API is not
conformant merely because it returns a task and eventually produces the right
value. The contract must specify how completion wakes the owner, how many
polling turns are allowed, when a response becomes writable, and how shutdown
observes the same transition. Repeated bounded polling is a safety guard; it is
not the final high-throughput completion mechanism.

## Async handle contract finding — 2026-09-23

The attempted repository-level narrowing exposed a deeper contract issue. The
database API currently declares `queryUrlParamsI64PairAsync(...) -> any`, while
the caller must preserve that same opaque task value long enough to call
`task.close(...)` after `await`. Changing only the local variable to `int` is
incorrect: it would hide the task ownership and make the public signature lie.
Changing only the repository code to direct-await would leak or ambiguously
transfer the task unless the standard library defines an await-consumes rule.

This is not an application inconvenience; it is evidence that VJ lacks a
first-class typed future/resource contract. The correct fix must therefore be
owned by the task/database API boundary:

```text
typed Future<ResultHandle>
  -> await transfers or consumes the future owner
  -> result handle has an independent close rule
  -> cancellation and shutdown are explicit
```

Until that contract exists, `any` in the repository is a symptom of a missing
language/runtime type, not a local annotation that can be safely removed. No
compatibility wrapper should be added merely to make this one call site look
typed.

## Cross-language philosophy review — 2026-09-23

This review was refreshed against current official documentation and the
checked-in VJ public library. The external review covered Rust, Go, Node.js,
Python, Java, and Zig. The repository review covered the `stdlib/std`,
`stdlib/express`, and native `src/stdlib` surfaces, with direct inspection of
database, task, bytes, HTTP, JSON, and result contracts.

The answer to "does VJ's standard library follow mainstream language design
philosophy?" is:

> **The architectural intention is aligned; the public contract is not yet
> consistently aligned.**

Mainstream languages do not define a standard library by the number of modules
or native functions. They define it by predictable contracts:

| Principle | Mainstream reference | VJ assessment |
| --- | --- | --- |
| Layered admission | Rust `core`/`std` and crates; Java `java.base`; Python importable modules | Partial. VJ has core/runtime/stdlib/driver/framework layers, but provider and framework surface can still enter startup-sensitive graphs too early. |
| Typed failure and absence | Rust `Result`/`Option`; Go value plus `error`; Zig error unions/optionals | Not conformant. VJ still exposes sentinel integers, `null`, empty values, booleans, exceptions, `Result`, and `any` as competing public conventions. |
| Visible resource lifetime | Rust ownership; Java `AutoCloseable`; Zig allocator discipline; Go explicit close/cancel conventions | Not conformant. Database, task, socket, process, and byte resources still cross public boundaries as integer handles or `any` in important paths. |
| Complete async effect | Node event loop/worker pool/Promise/streams; Go `context.Context` | Partial. The runtime mechanisms exist, but executor, blocking behavior, owner, cancellation, shutdown, and buffering are not one uniform public contract. |
| Small composable abstractions | Go `io.Reader`/`io.Writer`; Rust iterator traits; Java stream/resource interfaces | Partial. VJ has records, arrays, and module facades, but lacks one stable typed reader/writer/iterator/stream family. |
| Broad capability without mandatory startup cost | Python batteries-included modules; Java module boundaries; Rust dependency crates | Partial. Coverage is broad, but standard-library availability and framework/provider admission are not yet sufficiently decoupled from direct-run startup. |
| Compiler-visible specialization | Rust/Zig static shapes; Go concrete interfaces; JVM/V8 reusable metadata/code | Not conformant. Public `any` and raw handles force dynamic checks, ownership recovery, and materialization on canonical paths, limiting lowering and startup reuse. |

### Direct VJ evidence

The review found the following public-shape problems. These are contract
findings, not stylistic preferences:

- `stdlib/std/db.vj` mixes legacy `connect(...) -> int` with `-1` failure,
  `Result<int, object>` variants, integer result-set handles, and `any`
  asynchronous values. A caller cannot infer one canonical ownership or
  failure model from the type.
- `stdlib/std/task.vj` exposes task, cancellation, timer, and pool-result
  values as `any`. The implementation has lifecycle operations, but the public
  type does not express owner, transfer across `await`, or closed-state rules.
- `stdlib/std/bytes.vj` exposes the byte container and its operations through
  `any`, which prevents the compiler and native backend from treating bytes as
  a stable representation boundary.
- The native implementation may use opaque handles internally. The defect is
  allowing those handles to remain the application-level abstraction instead
  of hiding them behind typed resource values.

The repository inventory used for triage remains a signal rather than a final
classification: 57 public VJ library files, 1,570 exported declarations, 336
`any`-using exports, 102 possible integer-handle exports, 71 fallible-return
candidates, 12 explicit lifecycle operations, and 8 absence-contract
candidates. Each candidate still requires owner-specific implementation and
test evidence before migration or closure.

### What VJ should borrow, and what it should not copy

VJ should borrow the design constraints, not another language's syntax or
memory model:

1. Rust: make ownership, absence, and recoverable failure explicit and
   composable; keep opaque native handles behind typed VJ values.
2. Go: prefer small capability interfaces and value-plus-error contracts;
   propagate cancellation/deadlines through the complete call chain.
3. Node.js: define the event-loop/worker-pool boundary and stream
   error/backpressure semantics as part of the API, not as implementation
   folklore.
4. Java: provide deterministic close scopes for external resources; GC is not
   a substitute for shutdown or release.
5. Python: keep broad batteries-included coverage, but preserve import/module
   boundaries so breadth does not become mandatory startup work.
6. Zig: expose allocation and error effects where they affect correctness or
   performance; make reusable library code accept the caller's resource
   policy where appropriate.

The VJ canonical rule is therefore:

```text
typed value
  -> typed failure or absence
  -> explicit owner and transfer rule
  -> explicit async or blocking effect
  -> explicit close/cancel/shutdown rule
  -> VM/native parity
  -> focused positive, negative, lifecycle, and performance evidence
```

An existing compatibility path may remain only as explicitly classified debt;
it must not be presented as the canonical API, and no new wrapper may conceal
the underlying contract mismatch.

### Current decision

The standard-library program is **approved in direction but not complete in
conformance**. The next work is contract canonicalization in this order:

1. typed resource values and deterministic lifecycle for DB/task/socket/process
   surfaces;
2. one canonical typed failure/absence model, with sentinel and raw-handle
   APIs classified or retired;
3. explicit async owner, cancellation, shutdown, and backpressure semantics;
4. typed bytes/reader/writer/iterator boundaries that native lowering can
   specialize without public `any` materialization;
5. startup-safe module admission and reusable artifacts, so broad library
   coverage does not make `vj run` repeat frontend work.

This ordering is a hard product constraint: adding more modules before these
contracts are stable increases surface area without increasing language
quality.

Official references used for this review:

- [Rust `Result`](https://doc.rust-lang.org/std/result/) and
  [Rust modules](https://doc.rust-lang.org/book/ch07-00-managing-growing-projects-with-packages-crates-and-modules.html)
- [Effective Go](https://go.dev/doc/effective_go) and
  [Go cancellation](https://go.dev/doc/database/cancel-operations)
- [Node.js event loop and worker pool](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop) and
  [Node.js streams](https://nodejs.org/api/stream.html)
- [Python standard-library tour](https://docs.python.org/3/tutorial/stdlib.html)
- [Java `AutoCloseable`](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/AutoCloseable.html)
- [Zig language reference](https://ziglang.org/documentation/master/)

## Independent official-source verification — 2026-09-23

This verification used 11 official documentation pages from Rust, Go, Node.js,
Python, Java, and Zig. It was performed as a separate check of the repository
audit rather than as evidence borrowed from an existing VJ conclusion.

The sources converge on seven design properties:

1. The library is layered and intentionally scoped, rather than being a flat
   registry of native bindings.
2. Recoverable failure and absence are inspectable values: Rust uses
   `Result`/`Option`, Go uses explicit `error` values, and Zig uses error
   unions and optionals.
3. Resource lifetime is visible. Java's `AutoCloseable` is a direct example;
   Rust, Zig, and Go express the same concern through ownership, allocator,
   or lifecycle conventions.
4. Async execution is a complete contract. Node separates the event loop from
   the worker pool and treats stream buffering/backpressure as part of the API;
   Go propagates cancellation through `context.Context`.
5. Small composable interfaces are preferred to large framework-shaped
   abstractions. Go's `io.Reader`/`io.Writer` are the clearest reference point.
6. Broad coverage is compatible with a coherent design. Python's standard
   library demonstrates breadth, but its modules remain separately documented
   and importable rather than making every capability part of one hot path.
7. Performance and resource effects remain visible to the implementation.
   Zig explicitly exposes allocation and error effects; Node explicitly warns
   that event-loop and worker-pool blocking harms throughput.

The VJ conclusion is therefore unchanged but independently strengthened:
**VJ is directionally aligned with mainstream standard-library philosophy, but
its public contracts are not yet conformant.** The gap is contract coherence,
not a lack of module count. In particular, VJ must converge on typed failure,
typed resources, explicit async ownership/cancellation, bounded streaming, and
startup-safe layering before adding more public surface.

Official sources reviewed:

- [Rust `Result`](https://doc.rust-lang.org/std/result/) and
  [The Rust Programming Language](https://doc.rust-lang.org/book/)
- [Effective Go](https://go.dev/doc/effective_go) and
  [Go cancellation](https://go.dev/doc/database/cancel-operations)
- [Node.js event loop and worker pool](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop)
  and [Node.js streams](https://nodejs.org/api/stream.html)
- [Python standard library](https://docs.python.org/3.12/library/) and
  [Python standard-library tour](https://docs.python.org/3.12/tutorial/stdlib.html)
- [Java `AutoCloseable`](https://docs.oracle.com/en/java/javase/19/docs/api/java.base/java/lang/AutoCloseable.html)
  and [`java.base`](https://docs.oracle.com/en/java/javase/27/docs/api/java.base/module-summary.html)
- [Zig language reference](https://ziglang.org/documentation/master/)

These sources establish design principles only. They do not prove that VJ
matches the implementations or performance of those languages; VJ conformance
still requires repository-level signatures, lifecycle tests, VM/native parity,
and startup/hot-path measurements.

## Research and conformance refresh — 2026-09-23

This refresh answers the direct question: **does the current VJ standard
library follow the design philosophy of mainstream languages?** The answer is
precise: **the intended architecture is aligned, but the public contracts are
not yet conformant**.

The external comparison was rechecked against official Rust, Go, Node.js, Java,
Python, and Zig documentation. The repository comparison used the checked-in
stdlib inventory and direct inspection of the public VJ modules, native
registration boundaries, and focused database/task tests. The inventory result
is reproducible:

```text
files scanned:       57
public exports:      1570
review required:      466
canonical candidates: 456
framework candidates: 648
```

The decisive test is not whether VJ has a module named like another language's
module. It is whether each capability has one stable value contract, one
failure contract, one ownership contract, one async/blocking contract, and one
native implementation boundary.

| Design question | Mainstream philosophy | Current VJ evidence | Verdict |
| --- | --- | --- | --- |
| Is the core small and layered? | Rust `core`/`std`, Java `java.base`, Zig explicit modules | VJ has core/runtime/stdlib/driver layers, but framework and provider admission still overlaps with startup paths | Partial |
| Is failure explicit and inspectable? | Rust `Result`/`Option`, Go `error`, Zig error unions, Node documented rejection/error channels | `Result` exists, but `-1`, `null`, empty values, booleans, throws, and `any` remain public alternatives | Fail |
| Is resource ownership visible? | Rust ownership, Java `AutoCloseable`, Zig allocator discipline, C++ RAII | DB, task, socket, process, and byte resources frequently cross the public boundary as `int` or `any` | Fail |
| Is async a complete execution contract? | Node event loop + Promise + worker pool + streams/backpressure; Go explicit goroutine lifetime | VJ has Promise/task/libuv mechanisms, but owner, cancellation, shutdown, and await-crossing rules are inconsistent | Partial |
| Are abstractions composable? | Go small interfaces, Rust iterators, Java streams, Python coherent high-level modules | VJ has arrays/records and module facades, but no uniform typed reader/writer/iterator/stream contract | Partial |
| Is breadth separated from startup cost? | Python broad coverage, but layered import/runtime boundaries | VJ has broad stdlib/framework coverage, while startup-critical graph still admits too much provider/framework surface | Partial |
| Can the compiler specialize the API? | Rust/Zig static shapes; Go concrete interfaces; JVM/V8 reusable metadata/code | VJ's public `any`/handle paths force dynamic checks and materialization on canonical paths | Fail |

Therefore the standard library is **directionally aligned but contractually
non-conformant**. The highest-leverage work is contract canonicalization, not
adding more modules.

### Fresh end-to-end startup evidence

The ReleaseFast VJBlog comparison was rerun after the detached-result and
materialization-bound changes with one round, ten requests, concurrency `1,4`,
and the equivalent `/health,/api/metadata` workload. The direct source lane is
still far from Node-equivalent:

| Runtime/lane | Readiness c1 | Readiness c4 | Throughput c1 | Throughput c4 |
| --- | ---: | ---: | ---: | ---: |
| Node equivalent | 99.9 ms | 55.5 ms | 2,888 req/s | 4,473 req/s |
| VJ source-cold | 973.0 ms | 872.5 ms | 125 req/s | 137 req/s |

The VJ startup trace identifies the root cause rather than merely showing a
slow result: approximately 293 ms is spent in semantic analysis, 223 ms in IR
generation, and the VM/application execution region is roughly 370 ms. This
confirms that the remaining direct-run gap is dominated by source-main
frontend work and application initialization, not only by the SQLite request
path. The detached DB fix is necessary but cannot close the Node comparison by
itself.

This evidence changes the implementation order: the next startup task must
make the latest valid module artifact reusable by `vj run app.vj` without
repeating semantic analysis and IR generation, while preserving source-change
invalidation. A benchmark that only measures an already prepared image must
not be used to claim direct-run parity.

The default `vj run` lane was also measured with the same workload and a
larger 100-request sample. It automatically selected a prepared image and
reported 104.9 ms readiness / 2,633 req/s at concurrency 1 and 72.4 ms /
4,338 req/s at concurrency 4. The Node control reported 77.6 ms / 5,743 req/s
and 54.6 ms / 14,132 req/s respectively. The gap therefore persists after
startup compilation is removed.

An HTTP profile sample showed the request parser correctly receiving HTTP/1.1
`keep_alive=1` and reusing the same connection. Database worker time was about
0.001 ms and owner DB completion about 0.024 ms for the metadata query. The
remaining gap is in the VJ owner dispatch/transport scheduling path, including
poll/ready transitions and response completion, not connection churn or the
SQLite worker. The next performance slice must profile and reduce those owner
loop transitions while preserving fixed-frame response ownership.

### Request-frame promotion root-cause fix

The owner-dispatch audit found a more direct cause inside the Express bridge:
`dispatchRequestNative` promoted every request whenever the application had
any async route anywhere in its route table. A synchronous static `/health`
request therefore paid the full public `Request` materialization cost even
when its matched route was synchronous and frame-safe.

The bridge now keeps the borrowed native frame for ordinary dispatch and only
promotes after route selection when the selected route has middleware or an
async continuation that can outlive the owner activation. This removes the
global async-route condition from the hot path instead of adding another fast
path wrapper.

ReleaseFast VJBlog `/health`, 200 requests, showed the immediate source-lane
effect after the change: source-compiled throughput increased from roughly
2,910/5,224 req/s to 3,365/6,781 req/s at concurrency `1/4`. A subsequent
prepared-image run measured 2,969/5,112 req/s, so prepared-image variance must
be controlled in the next repeated benchmark; the source-lane improvement is
the direct evidence for eliminating eager request promotion. The async
`/api/metadata` path still completes through its selected-route promotion and
remains behaviorally valid.

### Direct contract evidence

The following public shapes explain the verdict:

- `stdlib/std/db.vj` exposes legacy `connect(...) -> int` with `-1` failure,
  checked `Result<int, object>` variants, integer result-set handles, and
  `any` asynchronous results. The caller cannot infer ownership or failure
  semantics from one canonical type.
- `stdlib/std/task.vj` exposes tasks, cancellation tokens, timers, and pool
  results as `any`. State and close/cancel operations exist, but the public
  type does not express owner, transfer across `await`, or closed-state rules.
- `stdlib/std/bytes.vj` exposes the byte container and every operation through
  `any`, preventing the type system and native backend from using bytes as a
  stable representation boundary.
- The native implementations can legitimately use handles internally. The
  problem is that those handles remain the application-level abstraction in
  the VJ surface instead of being hidden behind typed resource values.

### Hard conformance rule

For every new capability, and for every migrated capability before it is called
conformant, the public contract must satisfy:

```text
typed value
  -> typed failure or absence
  -> explicit owner and transfer rule
  -> explicit async or blocking effect
  -> explicit close/cancel/shutdown rule
  -> VM/native parity
  -> focused negative, lifecycle, and performance evidence
```

An existing compatibility path may remain only as explicitly classified debt;
it must not be presented as the canonical API, and no new wrapper may be added
to conceal the underlying contract mismatch. This is the same discipline
shared by Rust's typed absence/failure, Go's explicit errors and small
interfaces, Node's execution model, Java's resource boundaries, Python's
layered batteries-included approach, and Zig's explicit error/allocation
effects. It does **not** require copying any one language's syntax or memory
model.

## Research refresh — 2026-09-22

The design conclusion was rechecked against current primary documentation before
the rules were synchronized into `AGENTS.md`. The refresh covered the Rust
standard library, Effective Go, Go error guidance, Node.js event-loop and
stream documentation, Python's standard-library tour, Java `AutoCloseable` and
module documentation, and the Zig language/standard-library reference.

The refreshed evidence reinforces five non-negotiable conclusions:

1. **Layering is a product property.** Rust separates a minimal portable core
   from OS/runtime facilities; Java exposes a foundational `java.base`; Zig
   models compilation as explicit modules. VJ must keep core, runtime,
   standard-library capabilities, drivers, and frameworks separately admitted.
2. **Failure and absence are part of the type contract.** Rust `Option` and
   `Result`, Go's explicit error values, and Zig error unions make failure
   inspectable. VJ cannot treat `-1`, empty strings, `null`, or `any` as
   undocumented substitutes for a canonical error/absence type.
3. **Resource lifetime is explicit.** Java's try-with-resources and
   `AutoCloseable` establish deterministic close boundaries; Rust and Zig make
   ownership/allocation visible. VJ's GC does not replace close, cancel, drop,
   or owner-transfer contracts.
4. **Async APIs are execution contracts.** Node separates event-loop work,
   worker-pool work, Promise completion, stream errors, and backpressure. VJ
   must specify the executor, owner loop, blocking behavior, completion,
   cancellation, shutdown, and buffering semantics together.
5. **The frontend pipeline is not the startup contract.** Mainstream systems
   reuse module/build artifacts, class metadata, snapshots, or cached code.
   For VJ, `source -> parse -> semantic analysis -> IR -> bytecode/native
   artifact -> VM initialization` must be resumable at the latest valid stage;
   a valid startup artifact must not repeat earlier stages.

Primary references used in this refresh:

- [Rust standard library](https://doc.rust-lang.org/std/)
- [Effective Go](https://go.dev/doc/effective_go)
- [Go error handling](https://go.dev/doc/tutorial/handle-errors)
- [Node.js event loop and worker pool](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop)
- [Node.js streams and backpressure](https://nodejs.org/api/stream.html)
- [Python standard-library tour](https://docs.python.org/3.12/tutorial/stdlib.html)
- [Java try-with-resources](https://docs.oracle.com/javase/tutorial/essential/exceptions/tryResourceClose.html)
- [Java `java.base` API](https://docs.oracle.com/en/java/javase/26/docs/api/java.base/module-summary.html)
- [Zig language reference](https://ziglang.org/documentation/master/)

## Fresh verification record — 2026-09-22

This review was re-checked against current official documentation for Rust,
Go, Node.js, Python, Java, and Zig. The external evidence confirms the same
cross-language pattern: a standard library is a set of stable, composable
contracts, not a flat registry of functions. Rust describes `std` as a minimal
foundation for the ecosystem; Go rejects in-band sentinel errors and favors
small interfaces; Node separates event-loop callbacks, worker-pool work,
Promise rejection, and stream errors; Python deliberately chooses broad
"batteries included" coverage; Java separates `java.base` from higher modules
and gives resources a deterministic `AutoCloseable` scope; Zig exposes typed
error sets and allocator responsibility. These are primary design principles,
not a claim that VJ should copy any one language.

The repository side of this verification scanned 57 public VJ standard-library
files and 1,570 exported declarations. The screening inventory found 336
`any`-using exports, 102 possible integer-handle exports, 71 fallible-return
candidates, 12 explicit lifecycle operations, and 8 absence-contract
candidates. These counts are triage signals rather than final classifications;
the owning implementation and tests decide each migration.

Verified external references:

- [Rust standard library](https://doc.rust-lang.org/std/)
- [Effective Go](https://go.dev/doc/effective_go)
- [Go code review guidance](https://go.dev/wiki/CodeReviewComments)
- [Node.js errors](https://nodejs.org/api/errors.html)
- [Node.js event loop and worker pool guidance](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop)
- [Python standard-library tour](https://docs.python.org/3.12/tutorial/stdlib.html)
- [Java `java.base` module](https://docs.oracle.com/en/java/javase/27/docs/api/java.base/module-summary.html)
- [Java try-with-resources](https://docs.oracle.com/javase/tutorial/essential/exceptions/tryResourceClose.html)
- [Zig language reference](https://ziglang.org/documentation/master/)

The resulting decision is unchanged but now independently verified:
**VJ is directionally aligned with mainstream standard-library philosophy, but
contractually non-conformant today.** The highest-value correction is to make
the existing capabilities coherent, beginning with typed database/network
resources, async ownership and cancellation, and startup-safe layering. Adding
more surface area before those contracts converge would increase the gap.

## Scope and method

This audit compares the current VJ standard library with the design principles
documented by Go, Node.js, Rust, Python, Java, and Zig. The external evidence is limited to
official language/runtime documentation. The repository evidence comes from the
current `stdlib/std/*.vj`, `stdlib/express/*.vj`, the public runtime boundary,
and the startup/profile work already in this repository.

The comparison is about design philosophy and execution consequences, not about
whether VJ has an API with a similar name.

## Executive conclusion

VJ is partially aligned with mainstream language design, but it is not yet
coherent enough to claim alignment. It has several good foundations:

- a small `Option`/`Result` direction;
- explicit event-loop and Promise primitives;
- native implementations for I/O-heavy operations;
- a typed fast path for HTTP execution;
- a boundary between the language core and ecosystem database drivers;
- an ambition to keep framework code above the runtime.

The current standard library nevertheless combines incompatible generations of
API design:

1. sentinel returns such as `-1` and empty strings;
2. checked `Result<T, E>` wrappers;
3. `any`-typed asynchronous values;
4. integer handles for maps, sets, database objects, tasks, and result sets;
5. serialized compatibility paths next to typed/native paths;
6. framework modules in the same installed startup graph as foundational modules.

This is the root problem. VJ does not primarily need more standard-library
surface area. It needs one canonical semantic contract for values, errors,
ownership, asynchronous completion, and initialization.

## External design principles

### Go: small contracts, explicit errors, examples, and lifecycle clarity

[Effective Go](https://go.dev/doc/effective_go) treats simplicity,
reliability, efficiency, and idiomatic composition as language-level goals. It
uses small interfaces such as `Reader` and `Writer`, multiple return values for
errors, and a standard library that also serves as executable design guidance.
[Go's code review guidance](https://go.dev/wiki/CodeReviewComments) reinforces
that packages need examples and tests, errors must not be discarded, and the
lifetime of a goroutine must be obvious.

Implication for VJ: a public function must have one obvious result and error
contract, and asynchronous work must have an explicit owner and completion
lifetime. A compatibility wrapper must not be mistaken for the canonical API.

### Node.js: asynchronous I/O as the default runtime model

[Node's design overview](https://nodejs.org/en/about) defines an asynchronous,
event-driven runtime. The event loop is a runtime mechanism rather than an
application object that every user must construct. Synchronous operations are
explicitly named, while ordinary APIs are designed around asynchronous I/O,
callbacks, promises, and streams. The [Node API index](https://nodejs.org/api/)
shows the resulting first-class runtime modules: `fs`, `http`, `net`, streams,
workers, diagnostics, crypto, and database-related APIs.

Implication for VJ: `eventLoop`, Promise, task resumption, I/O ownership, and
streaming must be one coherent model. Merely exposing Node-shaped function names
does not provide Node's execution semantics or startup behavior.

### Rust: minimal stable core, explicit types, ownership, and ecosystem layering

[Rust's standard library documentation](https://doc.rust-lang.org/std/) calls
`std` a minimal, battle-tested foundation for the wider ecosystem. Its central
contracts are explicit types such as `Option`, `Result`, collections, slices,
iterators, and synchronization primitives. It also makes an important startup
boundary explicit: some standard-library operations depend on operating-system
or global state and are not guaranteed to work before or after `main`.

Implication for VJ: the standard library must be split into a small pure/core
layer, a runtime layer, and ecosystem packages. Resource ownership and failure
must be represented by types instead of untracked integer handles and sentinel
values.

### Python: broad batteries-included coverage, but a deliberate high-level API

[Python's standard-library tutorial](https://docs.python.org/3.12/tutorial/stdlib.html)
illustrates a broad, high-level batteries-included strategy: files, data
formats, email, SQLite, localization, and other common application tasks are
available without third-party installation.

Implication for VJ: breadth is a valid product choice, but it must not be
confused with putting every framework and runtime initializer into the language
core. VJ can provide batteries through separately loadable packages while
keeping the startup-critical core small.

### Java: stable contracts and layered APIs

The Java Language Specification makes checked exceptions part of a method
contract: callers must handle or declare checked failures. Java also separates
foundational `java.base` facilities from higher-level libraries and favors
composable collection and stream abstractions.

Implication for VJ: every fallible public operation must expose a stable,
machine-readable failure contract. VJ does not need Java checked exceptions,
but it must not make callers discover failure modes through `any`, empty
strings, negative handles, or undocumented throws. Framework conveniences must
remain above the foundational layer.

### Zig: explicit allocation and typed errors

Zig's language reference makes allocation an explicit API concern, uses
optionals and typed error unions, and discourages the global `anyerror` set when
a narrower error set is possible. Its standard library is designed to work
across environments without a hidden runtime or default allocator.

Implication for VJ: garbage collection does not remove the need for explicit
ownership contracts. VJ should make allocation-heavy and resource-owning
operations visible in signatures and lifecycle APIs, while keeping `any` and
unstructured errors out of canonical paths. VJ need not copy Zig's manual
memory model; it should copy the discipline of making hidden costs visible.

## Current VJ audit

### Repository evidence snapshot

The source audit confirms that the mismatch is visible in canonical public
modules, not only in legacy or native code. Representative examples are:

- `stdlib/std/db.vj` exposes both `connect(url) -> int` with `-1` failure and
  `connectResult(url) -> Result<int, object>`; database connections, pools,
  statements, and result sets remain integer-handle APIs.
- `stdlib/std/promise.vj`, `stdlib/std/task.vj`, and `stdlib/std/eventLoop.vj`
  use `any` for Promise, task, callback, cancellation-token, and scheduler
  values. This is acceptable at a deliberately dynamic interop boundary, but
  it is not yet a typed canonical contract or a stable optimization boundary.
- `stdlib/std/net.vj` contains typed `Result` APIs beside lower-level server
  polling and response operations that expose `any` and integer connection
  identifiers. The two layers are both public, so the migration boundary is
  not yet unambiguous.
- `stdlib/std/host.vj` documents `-1` for invalid/closed input coordinates,
  while its resource operations use opaque `any` handles and boolean close
  results. This is a concrete sentinel-plus-handle contract that conflicts
  with the typed failure rule.
- `stdlib/std/mailbox.vj` documents `null` for both empty and closed states;
  callers cannot distinguish absence from lifecycle termination through the
  return value alone.
- `stdlib/std/reflect.vj` necessarily has dynamic values, but its public
  reflection operations return `any` for values and failure payloads. These
  APIs need an explicit dynamic-boundary classification rather than being
  counted as ordinary typed library APIs.

These examples are not isolated style issues. They explain why the inventory
flags 336 `any`-using exports, 102 possible integer-handle exports, 71
fallible-return candidates, and 8 absence-contract candidates. The counts are
screening signals, but the examples show that the signals correspond to real
contract duplication in the public surface.

### Overall decision

**Decision: partially aligned, not yet conformant.** VJ matches the mainstream
direction at the architectural level, but its public standard-library surface
does not yet enforce the same philosophy consistently. The decisive mismatch
is not missing modules; it is the lack of one canonical value, error, resource,
and asynchronous-lifecycle contract.

| Dimension | VJ status | Mainstream reference | Decision |
| --- | --- | --- | --- |
| Core size and layering | Mixed; `std` and framework/runtime registration still overlap | Rust `std`, Java `java.base`, Zig modules | Must split and lazy-load |
| Error and absence | `Option`/`Result` exist, but sentinel and throwing APIs remain public | Rust `Result`, Zig error unions, Go `error`, Java declared exceptions | Not conformant |
| Resource ownership | Native contracts exist, public handles remain `any`/`int` | Rust ownership, Zig allocator discipline, Java closeable resources | Not conformant |
| Async model | Promise/event-loop/task primitives exist; async values are mostly `any` | Node event loop/streams, Go goroutine lifecycle | Partially conformant |
| Composability | Arrays and some generic APIs exist; iterator/typed stream contract is incomplete | Rust `Iterator`, Java Streams, Go small interfaces | Not conformant |
| Practical coverage | Broad application modules exist | Python batteries-included | Directionally conformant |
| Startup predictability | Startup-image work is progressing, but module graph still needs isolation | Go toolchain, Java class loading, Zig explicit modules | Not conformant |

This is a design decision, not a benchmark score. Runtime performance must be
measured separately: a clean API can still be slow, and a familiar API can
still impose avoidable boxing and lifecycle costs.

## Hard rules for standard-library design

The following rules are normative for new standard-library work and for any
migration that changes a public signature. They align VJ with the shared
design discipline found in Go, Node.js, Rust, Python, Java, and Zig while
preserving VJ's gradual typing and garbage-collected runtime.

1. **One canonical contract per capability.** Every public capability must
   identify one supported value shape, one failure shape, one ownership model,
   and one synchronous/asynchronous effect. Duplicate public paths are
   migration debt, not parallel product designs.
2. **Recoverable failure is typed.** New fallible APIs return `Result<T, E>`;
   absence returns `Option<T>`. New sentinel returns, undocumented throws,
   empty-string failure signals, negative-handle failure signals, and
   `Result<T, any>` are prohibited in canonical APIs.
3. **`any` is an explicit escape hatch.** It may cross a public boundary only
   when the boundary documents why a concrete or generic type is impossible,
   names an owner, supplies a migration target, and has a focused performance
   test. New standard-library APIs must not use `any` as a convenience return
   type.
4. **Handles are FFI details, not language abstractions.** Integer handles may
   be used inside native ABI layers, but public VJ APIs expose typed values,
   iterators, or owned resource objects. Native handles must validate lifetime
   and generation before dereference.
5. **Asynchronous work has an explicit lifecycle.** An async API must define
   its executor/owner, completion type, cancellation behavior, shutdown
   behavior, and transfer/borrow rule for every resource crossing an await.
   Blocking work must not execute on the listener or event-loop owner.
6. **Synchronous effects are conspicuous.** Synchronous APIs must carry an
   explicit `Sync`/blocking name or namespace. The default server and I/O
   path must remain asynchronous, Node-shaped, and non-blocking.
7. **Resources have deterministic boundaries.** GC is not a close protocol.
   Files, sockets, database connections, transactions, result sets, tasks,
   and native buffers must expose close/release/cancel semantics and document
   whether a value is borrowed, owned, moved, or retained.
8. **Core stays small and import-safe.** The foundational standard library is
   pure or metadata-only at import time. Framework registration, drivers,
   diagnostics, process resources, and live connections are lazy and
   separately loadable. Importing a module must not silently create a live
   resource or enlarge the startup graph.
9. **Frameworks sit above the core.** Express, database drivers, and other
   ecosystem packages may consume standard-library contracts but must not
   define or duplicate them. New framework convenience APIs cannot become
   hidden standard-library primitives.
10. **Types are the optimization boundary.** Canonical signatures must expose
    stable concrete/generic shapes so the compiler, VM, native backend, and
    startup image can specialize them. Compatibility materialization and
    boxed `any` paths must not be added to hot paths.
11. **Streaming is a first-class contract.** Network, file, process, and
    database APIs that can produce unbounded or large data must provide a
    typed streaming/chunked form with backpressure or bounded buffering. A
    whole-result convenience API may sit above it, but cannot be the only
    production path.
12. **Documentation and evidence are part of the API.** Each public module
    needs signatures, failure cases, ownership/lifecycle notes, positive and
    negative tests, VM/native parity evidence, and a benchmark when it affects
    startup or hot-path performance. A registration or wrapper alone is not
    completion evidence.
13. **Optional capabilities use explicit link closure.** A native image must
    link only the runtime backends required by its resolved module and feature
    graph. Actor systems, graphics, database drivers, and similar providers
    must not be transitively linked into every executable merely because their
    public facade exists. The VM/host image may retain a provider when it owns
    that capability; standalone images must request it explicitly.

These rules are deliberately stronger than “API names resemble Node” or
“types exist somewhere in the runtime”. A capability is aligned only when its
public VJ surface and its VM/native implementation obey the same contract.

The first implementation consequence is now recorded: the standalone native
runtime no longer receives `caf_build` unconditionally from `build/runtime.zig`.
Its core mailbox ABI remains available, while the VM/host path retains CAF.
This is an ownership correction, not a benchmark-only optimization; the
follow-up task is to make native capability closure explicit for a VJ module
that actually imports `std.mailbox`.

## Required conformance work

## Research verification addendum

This addendum records the second-pass verification against primary or
official documentation. The review covered eight language/runtime families
and ten official or primary documentation pages: Rust `std` and ownership/
lifetime guidance, Go Effective Go and error guidance, Node.js errors and API
index, Java SE API and try-with-resources, Python's standard-library tour,
Zig's standard-library/error model, and C++ RAII guidance. The repository
cross-check covered 57 public VJ standard-library files and 1,570 exported
items using the checked-in inventory script.

The source count is not a claim that ten pages are equivalent to ten language
implementations. It is an evidence boundary: the principles below are
supported by primary documentation, while the VJ classification comes from
the repository inventory and direct implementation inspection.

### Verified principles

| Principle | External evidence | VJ consequence |
| --- | --- | --- |
| The core must be small and stable | Rust describes `std` as a minimal, battle-tested foundation and separates dependency-free `core` from I/O and concurrency; Java exposes layered platform modules | VJ must keep a startup-safe core separate from live I/O, drivers, framework registration, and diagnostics |
| Fallible operations need one visible contract | Go rejects in-band `-1`-style errors in favor of an explicit error result; Rust uses `Result`/`Option`; Zig uses typed error unions; Node documents distinct Promise rejection, synchronous throw, and stream-error channels | VJ may choose `Result` plus exceptions for different effect classes, but each capability must document exactly one canonical path; current mixed sentinel/`any`/`Result` APIs are non-conformant |
| Resource lifetime must be explicit | C++ RAII binds resource lifetime to an object; Java try-with-resources closes `AutoCloseable` values at scope exit; Rust makes ownership and borrowing part of program structure | VJ GC cannot be the only database/socket/file/task cleanup mechanism; public integer handles are an abstraction leak |
| Async is a lifecycle contract, not only a return type | Node treats the event loop, Promise rejection, stream errors, and backpressure as related but distinct contracts; Go documents goroutine ownership and cancellation through composition | Every VJ async operation needs owner, completion, cancellation, shutdown, and await-crossing resource rules |
| Libraries teach the language | Go explicitly treats package source and executable examples as part of the language guidance; Python provides broad batteries-included modules | VJ modules need canonical examples and negative/error tests, not only native registration and compatibility wrappers |
| Abstraction must preserve cost visibility | Zig makes allocation and error effects visible; C++ RAII and zero-overhead abstractions keep ownership in types; Rust uses slices/iterators and ownership boundaries | VJ should retain GC ergonomics but make blocking, allocation-heavy, streaming, ownership, and dynamic `any` boundaries visible in signatures |

### What the evidence does not support

The survey does not support copying one language wholesale. Rust's ownership
model is not a reason to add borrow-checker syntax to VJ; Node's error events
are not a reason to add an unstructured global event channel; Python's broad
stdlib is not a reason to put every framework and driver in the startup graph;
and C++ RAII is not a substitute for an async cancellation model. The durable
common denominator is contract consistency, not API-name similarity.

### Updated decision

The standard library is **directionally aligned but contractually
non-conformant**. The next work must therefore be a capability-by-capability
migration, beginning with database and network resources because they combine
all of the observed faults: opaque handles, fallible operations, async
suspension, streaming, and hot-path materialization. No new public wrapper
should be added until its value shape, failure shape, owner, lifecycle,
blocking behavior, and VM/native parity are specified.

The audit does not authorize broad rewrites. Work must proceed by capability,
with the earliest incomplete item selected from the repository's authoritative
queue:

- replace public sentinel/`any`/integer-handle paths with canonical typed
  contracts, starting with the highest-traffic `fs`, `net`, `db`, and task APIs;
- define a transaction owner model that survives asynchronous suspension, or
  explicitly prohibit multi-await transactions at the type/semantic boundary;
- complete typed streaming and cancellation contracts for network, file, and
  process APIs;
- isolate framework/driver initialization from the startup-critical core;
- add per-capability VM/native parity, resource-lifecycle, and cold/warm
  startup evidence before marking a capability conformant.

Until those items are evidenced, the overall audit remains **partially
aligned, not conformant**. This prevents a fast benchmark lane or a large API
surface from being mistaken for a coherent standard library.

## Performance evidence and next leverage point

## Capability-level conformance review — 2026-09-23

This review goes one level below the language comparison. It checks whether
the public VJ modules actually enforce the design principles above. The
answer is **no, not yet**: VJ has the right direction, but several public
modules still expose multiple incompatible contracts for the same capability.

### Evidence boundary

The repository check covered the checked-in VJ modules under `stdlib/std` and
`stdlib/express`, their native registration/interop owners under `src/stdlib`,
and the corresponding standard-library tests. The external comparison was
refreshed against official Rust, Go, Node.js, Java, Python, and Zig
documentation. The review intentionally distinguishes public VJ contracts
from native implementation handles; a native handle is not a problem by
itself, but exposing it as the application-level abstraction is.

### Capability verdicts

| Capability | What VJ currently provides | Conformance verdict | Root issue |
| --- | --- | --- | --- |
| Values and errors | `Option`/`Result` in some modules, alongside `null`, `-1`, empty strings, booleans, and `any` | **Fail** | No single canonical failure/absence contract |
| Resource ownership | `close`, `cancel`, and type predicates exist, but sockets, processes, tasks, windows, and DB objects are often `any` or integer handles | **Fail** | Lifetime is documented procedurally rather than represented by the value contract |
| Async execution | Promise, task, event-loop, and libuv-backed operations exist | **Partial** | Executor and completion exist, but owner, cancellation, shutdown, and await-crossing resource rules are not uniform |
| Streaming/backpressure | HTTP frame paths and some channel operations exist | **Partial** | The public surface still favors whole values and `any`; typed stream/backpressure is not the default contract |
| Layering | Core, runtime, stdlib, DB SPI, and Express packages exist | **Partial** | Framework and provider surfaces still overlap with foundational runtime paths and startup admission |
| Composability | Structs, arrays, records, and module facades exist | **Partial** | Missing stable reader/writer/iterator-like contracts and too much dynamic payload crossing |
| Portability | Native backends cover useful platform capabilities | **Partial** | Capability/link closure and blocking-vs-async behavior are not consistently visible at the public boundary |
| Documentation as design | Many modules have comments and Express has extensive docs | **Partial** | Signature, lifecycle, negative-test, VM/native-parity, and benchmark evidence is not uniform |

### Direct repository findings

The following are public-contract findings, not style preferences:

1. `stdlib/std/db.vj` exposes legacy integer connections/pools/statements/
   result sets and also typed `Result` forms. Until one path is canonical, a
   caller cannot know whether failure, ownership, or release is represented by
   the return type or by an out-of-band handle convention.
2. `stdlib/std/net.vj` and `stdlib/std/socket.vj` expose low-level server and
   connection identifiers plus `any` request/response values next to typed
   frame helpers. This is useful as an internal/native boundary but is not a
   coherent application-facing standard-library model.
3. `stdlib/std/task.vj` and `stdlib/std/process.vj` expose `any` task/process/
   cancellation values. They provide close/cancel functions, but the type
   does not tell the caller whether the value is owned, borrowed, already
   closed, transferable across `await`, or still attached to an executor.
4. `stdlib/std/bytes.vj` uses `any` for the byte container and for nearly every
   operation. That prevents the compiler and native backend from treating the
   byte representation as a stable optimization boundary.
5. `stdlib/std/host.vj` and parts of `stdlib/express/request.vj` still use
   negative or `null` returns for invalid/absent values. This conflicts with
   the explicit `Option`/`Result` rule even where the operation is otherwise
   correctly isolated from the core.
6. `stdlib/std/collections.vj` exposes integer map/set identifiers and
   `[any]` entries. The native table may legitimately use an internal index,
   but the public collection should expose a typed value/iterator contract and
   validate generation/lifetime internally.

### Cross-language interpretation

The comparison does not imply that VJ should copy one language:

- Rust's lesson is not to add Rust ownership syntax; it is to make absence,
  failure, borrowing, and ownership explicit in types and module boundaries.
- Go's lesson is not to copy multiple returns; it is to eliminate in-band
  sentinel failures and keep interfaces small, composable, and documented by
  executable examples.
- Node's lesson is not to copy callback names; it is to make event-loop
  ownership, Promise rejection, stream errors, buffering, and blocking work
  one coherent execution contract.
- Java's lesson is not to add checked exceptions; it is to provide stable
  foundational modules and deterministic resource boundaries.
- Python's lesson is that broad batteries-included coverage is viable, but
  breadth must not enlarge the startup-critical core or hide expensive effects.
- Zig's lesson is to expose allocator/error effects and avoid turning dynamic
  escape hatches into the default API.

### Final assessment

**VJ standard library: directionally aligned, contractually non-conformant.**
The project has enough architectural material to become stronger than Node,
but it does not get there by adding more modules. The first requirement is to
finish one canonical contract per capability:

`typed value -> typed failure/absence -> explicit owner -> explicit async or
blocking effect -> explicit close/cancel -> VM/native parity evidence`.

The migration order remains database and network resources first, then tasks/
processes, bytes/collections, and finally framework-facing convenience APIs.
Each migration must remove the owning ambiguity rather than add a wrapper
around it. A capability is not complete until its public signature, native
boundary, tests, startup behavior, and hot-path representation agree.

### Sources refreshed for this review

- [Rust `std` and `Option`](https://doc.rust-lang.org/std/)
- [Effective Go](https://go.dev/doc/effective_go)
- [Go error handling](https://go.dev/doc/tutorial/handle-errors)
- [Node.js streams](https://nodejs.org/api/stream.html)
- [Java `java.base`](https://docs.oracle.com/en/java/javase/26/docs/api/java.base/module-summary.html)
- [Java try-with-resources](https://docs.oracle.com/javase/tutorial/essential/exceptions/tryResourceClose.html)
- [Python standard-library tour](https://docs.python.org/3.12/tutorial/stdlib.html)
- [Zig language reference](https://ziglang.org/documentation/master/)

## Comparative implementation sweep — startup and execution artifacts

The second research pass focused on implementation mechanisms rather than API
surface. The common pattern is a three-level artifact model:

1. **Stable runtime image:** built-in metadata, runtime support, and immutable
   library state are prepared once and mapped or deserialized directly.
2. **Application artifact:** the changed application dependency closure is
   parsed, checked, and compiled incrementally; unchanged packages are reused
   by identity and dependency metadata.
3. **Runtime specialization:** an interpreter, baseline compiler, or quick JIT
   starts execution immediately; feedback promotes only hot code to optimized
   native code and can deoptimize when assumptions fail.

This is visible in the primary implementations: V8 code cache serializes
compiled script data and can consume it instead of parsing and compiling again;
V8 startup snapshots deserialize an already initialized heap; Node's current
single-executable flow combines startup snapshots and code cache for the main
script; Java CDS maps prebuilt class metadata; .NET ReadyToRun loads AOT code
then tiered compilation replaces hot methods; Go's build cache keys package
outputs by sources, compiler, and options; and Cargo stores incremental crate
artifacts. These are different systems, but they all preserve a strict
identity/compatibility boundary rather than rerunning the whole frontend.

Primary references:

- [V8 code caching](https://v8.dev/blog/code-caching)
- [V8 improved code caching](https://v8.dev/blog/improved-code-caching)
- [V8 custom startup snapshots](https://v8.dev/blog/custom-startup-snapshots)
- [Node.js single-executable applications](https://nodejs.org/download/release/v26.8.1/docs/api/single-executable-applications.html)
- [Java Class Data Sharing](https://docs.oracle.com/en/java/javase/25/vm/class-data-sharing.html)
- [.NET application publishing and ReadyToRun](https://learn.microsoft.com/en-us/dotnet/core/deploying/)
- [.NET tiered compilation and dynamic PGO](https://learn.microsoft.com/en-us/dotnet/core/runtime-config/compilation)
- [Go build cache](https://go.dev/cmd/go/?m=old)
- [Cargo build cache](https://doc.rust-lang.org/cargo/reference/build-cache.html)
- [Cargo incremental profiles](https://doc.rust-lang.org/cargo/reference/profiles.html)

### Direct VJ implications

| External mechanism | VJ design requirement | Current VJ risk | Required correction |
| --- | --- | --- | --- |
| V8 code cache and snapshot | Source identity, compiler identity, ABI, and target identity must be checked before reuse | A valid-looking artifact can still cause source-owned module admission or duplicate compilation | Make the artifact manifest the only admission authority and reject stale/partial generations before execution |
| Java CDS | Runtime metadata must be shareable without rerunning class/module initialization | A broad aggregate can deserialize unrelated stdlib metadata on a tiny run | Split immutable runtime metadata from executable module bodies and load only the import closure |
| .NET ReadyToRun + tiering | Fast baseline code and optimized tier must coexist with explicit promotion/deoptimization | Native tier and VM tier can be selected by adjacent artifacts or broad defaults | Make tier selection a per-function artifact contract, with feedback evidence and no hidden fallback |
| Go package cache | Package outputs are independently keyed and reusable | A source entry still owns too much of the dependency graph | Persist per-module semantic/type/IR/bytecode artifacts and link only changed closure edges |
| Cargo incremental compilation | Dependency fingerprints and compiler settings invalidate precisely | Cache publication and startup-image publication can overlap incorrectly | Use transactional generation manifests; never expose an entry artifact before its dependency generation is complete |

The current tiny-program measurement is a useful falsification: a ReleaseFast
`vj run --no-cache examples/demos/hello.vj` completed its internal phases in
about 2.56 ms and the process in about 20 ms. Therefore “VJ's frontend is
intrinsically slow” is not an adequate root cause. The remaining gap is the
large-application closure: vjblog still has too much source/module/DB/value
state crossing the startup boundary, and the next work must measure and remove
each crossing.

### Root-cause fix validated in this pass

The source Express trace exposed two independent legacy paths:

- the aggregate initializer filter was disabled and retained the whole
  standard-library initializer set;
- VM global publication republished every function whose name merely ended in
  `::__vj_module_init`, ignoring the authenticated initializer list.

The first path was replaced with an import-graph walk over already resolved
semantic modules. The second now publishes a qualified module initializer only
when its exact name is present in the admitted artifact list. On the same
5-request source Express benchmark, qualified stdlib initializer materialization
fell from 55 to 0, while the requests remained successful. The baseline-tier,
startup-lazy-dependency, and startup-trace gates all passed after the change.
This is the required implementation direction: eliminate the duplicate owner
and make the artifact admission list authoritative throughout VM loading.

The follow-up matrix benchmark (shape workload, 20 requests, two rounds) now
shows source Express throughput of approximately 2.9k/4.3k/4.0k/3.8k requests
per second at concurrency 1/4/16/64, versus approximately
2.4k/3.5k/3.2k/3.4k for the Node control on the same host. VJ source readiness
remains approximately 150 ms versus Node's approximately 124/104/93/94 ms.
This separates the remaining deficit: request execution is no longer the
dominant problem in this workload; process/source admission is still about
25–55 ms slower and must be reduced through artifact reuse, not by changing
the handler API or adding another compatibility path.

The next startup correction removes a confirmed duplicate at the launcher
boundary: producer identity is now computed once per `vj run` admission and
reused when validating both the application-owned and installed dependency
semantic packs. The two packs still decode their own type-reference spaces;
that separation is required until a format-level merged-pack contract exists.
This change removes only duplicated identity/fingerprint work and does not
pretend that independent type graphs are safely interchangeable.

The following source-entry correction removes another confirmed duplicate:
when the authenticated installed aggregate already owns every direct entry
interface, the launcher now skips the source-interface graph walk instead of
scanning the graph and preparing zero modules. On the Express source fixture,
the cold run decreased from about 71.07 ms to 63.97 ms; a repeated run using
the generated complete linked entry artifact measured about 35.06 ms. A
source-owned dependency still selects the full preparation path, so this is an
ownership test rather than a correctness bypass.

The refreshed shape benchmark (20 requests, two rounds, concurrency 1/4/16/64)
shows that the request hot path is already ahead of the Node control on this
fixture: VJ measured approximately 2.87k/4.38k/4.03k/3.72k requests per
second versus Node's 2.28k/3.91k/3.29k/3.26k. VJ readiness remained about
147--150 ms while Node measured about 91--124 ms. The remaining competitive
gap is therefore startup readiness, not listener throughput; future work must
not trade away the already faster request path while reducing entry admission.

The split-cache trace then exposed and fixed the next admission defect: the
cached dependency image was loaded with all 55 aggregate initializers even
when the entry import closure did not require them. The manifest loader now
applies the same authenticated import-closure initializer filter used by the
foreground source path. On the Express split warm trace, dependency
initialization fell from about 25.8 ms to 1.48 ms, and the listener became
ready at about 5.1 ms into VM startup. This is a direct removal of redundant
module initialization, not a disabled-initializer compatibility path.

The latest two-round shape benchmark also shows the corrected boundary is
stable under comparison: VJ throughput measured about
2.96k/4.34k/4.20k/4.13k requests per second at concurrency 1/4/16/64,
versus Node's 2.38k/3.83k/3.47k/3.33k. VJ readiness measured about
123/152/149/93 ms versus Node's 125/95/92/92 ms. The variance at low
concurrency is now mostly startup scheduling and producer state; the request
path remains ahead, while the remaining work is to make the warm/source
admission path deterministic rather than to alter HTTP execution.

Benchmark measurement boundary: the HTTP harness allocates a separate
`source-cache-c<concurrency>-<round>` directory for each VJ sample, so its
`timeToApplicationReadyMs` is a cold source-process measurement. The VJ
startup trace separately reports runtime listener admission at roughly
44--46 ms on the same samples. Reports must therefore keep process spawn,
runtime listener admission, application readiness, and warm artifact startup
as separate metrics; combining them would attribute client scheduling and
readiness polling variance to the compiler.

The startup trace contract now also records `cumulative_duration_ms` and
`exclusive_duration_ms` for bytecode-deserialization phases under the
`bytecode-deserialize` category. The existing `duration_ms` field remains the
cumulative value for compatibility with current gates. This distinction is
required before selecting the next rewrite: a later phase's cumulative value
must not be reported as the cost of that phase alone. The corresponding build,
lazy-dependency gate, startup-trace gate, and whitespace check passed after the
change.

The first real vjblog artifact attempt after this diagnostic change exposed a
separate correctness defect in the lazy semantic boundary. The temporary
source/cache benchmark reaches database schema provisioning, then promotion of
`vjblog/src/db/repositories/users.vj::migrateLegacyDevPasswords` fails while
resolving the local object field `password_hash`. The same migration succeeds
from the repository source path, and disabling lazy bodies also succeeds. The
failure is therefore not a database or schema problem and is not evidence for
turning lazy compilation off. It indicates that targeted body promotion is not
retaining or rebuilding the body-local object-shape information needed by a
deferred function when the source graph is relocated into a temporary cache.
The correct next fix is in semantic body promotion/type ownership; the
benchmark must remain red until that owner is repaired.

That owner defect is now fixed. Lazy semantic promotion no longer treats a
module-level `semantic_materialized_modules` mark as proof that every deferred
function in the module has been materialized. It checks the requested function
body and excludes only function declarations whose own semantic body state is
complete. The same temporary source/cache vjblog provisioning path then passed,
and a one-request run-cache sample returned HTTP 200 with `timeToReadyMs` of
108.975 ms. The startup trace also confirmed the new exclusive deserialization
fields; in that sample the largest exclusive phase was function-table loading
at 0.112 ms, not call-type-graph loading. This is a correctness fix that also
removes a false performance diagnosis.

The repaired run-cache lane was then measured with 20 requests, two rounds,
and concurrency 1/4/16/64. Every cell returned HTTP 200 and exited cleanly.
Throughput by concurrency was approximately 1.82--1.94k, 2.21--2.73k,
2.30--2.49k, and 2.43--2.47k requests per second; readiness was
approximately 80--115 ms. This is a valid application-path baseline after the
semantic fix, not a claim of Node parity: the next comparison must use the
same populated workload and distinguish prepared-image startup from direct
source `vj run` startup.

The first fair populated-fixture comparison is now available. Node's
throughput was approximately 3.48--3.64k, 5.43--5.54k, 4.33--4.96k, and
4.29--4.59k requests per second at concurrency 1/4/16/64. VJ prepared-image
throughput was approximately 2.42--2.90k, 3.80--4.03k, 3.87--4.12k, and
3.34--3.84k. VJ readiness was faster (about 35--49 ms versus Node's 55--100
ms), but VJ request throughput remained roughly 20--35 percent behind Node.
All 16 cells returned and validated HTTP 200 responses. The VJ profile shows
database worker execution itself is small, while connection-pool acquisition
and owner-resume delays grow under concurrency (several milliseconds at
concurrency 64). The next root-cause slice is therefore the async database
completion/owner wake-up and row/value materialization path, not startup image
deserialization or listener admission.

An attempted generic detached-result migration was evaluated and rejected.
It moved result copying into the DB worker, but the populated fixture regressed
from roughly 3.5--3.8k to 0.8--1.2k requests per second at concurrency 64.
The change was reverted after the A/B run; the existing i64-pair detached path
remains unchanged. This falsifies “detach every result” as a general solution:
the next design must avoid both connection retention and whole-result copying,
for example through bounded streaming or owner-side row cursors with explicit
connection lease transfer.

A controlled pool-capacity experiment also falsified “increase the pool” as the
next fix. Raising the URL pool limit from 8 to 16 for the prepared populated
c64 run did not produce a valid measurement: the listener started but the
first health request ended in a socket hang-up. The capacity experiment was
removed and the default pool contract restored. The remaining owner is the
completion/lease protocol itself, which must be redesigned and tested with
bounded cursor semantics rather than tuned by a larger integer.

Pool wait instrumentation was added to make this distinction measurable.
In the c64 populated profile, observed `pool_waiting` remained zero while
`owner_after_ms` reached roughly 1--1.5 ms for sampled queries. The profile
run itself encountered a benchmark socket failure before producing a valid
throughput cell, so it is not a performance result; however, the successful
trace records falsify a simple “pool wait queue is the bottleneck” explanation.
The next investigation must follow completion scheduling and response/value
publication after the worker has already acquired a connection.

The owner bridge inspection falsified another suspected cost: `complete_promise`
does not synchronously pump the event loop. It resolves and destroys the
Promise, then leaves continuation execution to the owner checkpoint, matching
the V8-style publication/checkpoint split already documented in the runtime.
Therefore the next cost is not repeated microtask execution from the DB
callback. The remaining per-completion work is the owner VM entry, the DB
`after` callback, result-handle publication, and the later owner checkpoint;
these must be profiled separately before attempting another batching change.

An owner-entry batching experiment was also rejected. Entering the VM once for
an entire DB completion drain and skipping per-record owner entry caused a
populated c64 `/api/posts` socket hang-up. This proves that Promise settlement
or the owner event-loop pump can change the active VM context between records;
the current per-record enter/leave boundary is a correctness invariant until a
new batch settlement protocol explicitly preserves that context. The batching
attempt was reverted. Performance work must therefore introduce a dedicated
batch publication API rather than weakening the existing per-Future context
boundary.

### Mandatory next forensic slices

- Record every file read, artifact admission, semantic module visit, metadata
  registration, and native link input for one cold and one warm vjblog run.
- Partition the graph into immutable runtime, installed stdlib, application
  modules, and request-time resources; no partition may be loaded through a
  wildcard aggregate.
- Compare the resulting graph against Node's single-entry/code-cache lane and
  Java/.NET precompiled-image lanes using the same phase timestamps.
- Delete any legacy path that performs the same frontend or registration work
  after a validated artifact has been admitted; do not hide it behind a flag.
- Keep VM baseline, native baseline, and optimized JIT/OSR artifacts separate,
  with explicit ownership and invalidation rules.

The 2026-09-22 benchmark separates the runtime boundary from the application
library boundary:

| Workload | VJ evidence | Interpretation |
| --- | --- | --- |
| VJBlog prepared-image, cold cache, concurrency 1 | about 2.2k requests/s; about 76 ms ready | Startup artifact loading is working, but the DB/application path remains expensive. |
| VJBlog prepared-image, warm cache, concurrency 1/4/16/64 | about 2.4k/3.2k/3.0k/2.9k requests/s | The bottleneck is in the application/DB/value path, not source parsing on every request. |
| Node Express control, concurrency 1/4/16/64 | about 7.4k/15.9k/19.5k/17.7k requests/s | The application workload exposes a real gap that the HTTP-only test hides. |
| VJ native route-plan/raw-frame controls | above the Node controls at the tested concurrency levels | The listener and native frame path are not the first repair target. |

Therefore the next performance-critical standard-library migration is the
database asynchronous value path: replace opaque `any` task results and
integer result handles at the application boundary with one typed, row/stream
contract, while preserving the native fast path. This must include an
allocation/materialization profile and a vjblog-vs-Node workload comparison;
an HTTP-only benchmark is insufficient evidence for this goal.

### Where VJ is aligned

| Principle | Current VJ evidence | Assessment |
| --- | --- | --- |
| Explicit absence and failure | `stdlib/std/result.vj` defines `Option<T>` and `Result<T,E>` | Correct direction, incomplete adoption |
| Async runtime primitives | `stdlib/std/eventLoop.vj` exposes next-tick, microtask, timer, immediate, and drain operations | Good Node alignment at the API boundary |
| Native I/O boundary | `fs`, `net`, `db`, `task`, and Promise operations delegate to runtime intrinsics | Good performance direction |
| Ecosystem database boundary | `db.vj` reserves PostgreSQL/MySQL for Driver SPI packages | Correct layering decision |
| Framework above core | `stdlib/express` is conceptually separate from `stdlib/std` | Correct product boundary, currently weakened by startup aggregation |
| Typed HTTP fast path | Native request/response frame work exists beside compatibility materialization | Correct hot-path direction, canonicality is not finished |

### Where VJ diverges

#### 1. The error model is not canonical

`db.vj`, `fs.vj`, and `net.vj` expose ordinary functions that return sentinel
values, checked functions that return `Result`, and asynchronous functions that
return `any`. For example, database connections and query results can be
represented as an integer or as a `Result<int, object>`, while asynchronous
operations are opaque `any` values.

This is not merely an ergonomics issue. It creates duplicate control-flow
graphs, prevents the compiler from specializing one stable result shape, and
encourages callers to mix unchecked and checked paths.

Rule: the canonical public API returns `Result<T, E>` for recoverable failure
and `Option<T>` for absence. Sentinel functions may remain only as explicitly
internal native ABI functions until their callers are migrated; they must not be
the documented standard-library path.

#### 2. Runtime resources are exposed as integer handles

`collections.vj` exposes typed maps and sets through `int` handles, and similar
patterns appear in database connections, result sets, and task objects. This is
acceptable at a narrow FFI boundary, but it is not a satisfactory language-level
collection or ownership model.

Rule: canonical VJ APIs must expose typed `Map<K,V>`, `Set<T>`, `Vec<T>`,
iterators, and owned resource types. Integer handles may exist only inside the
native boundary and must carry generation/lifetime validation there.

#### 3. `any` is carrying semantic work that should belong to types

Async database operations, Promise callbacks, collection values, and several
compatibility APIs use `any`. This keeps prototypes moving, but it moves type
checking, boxing, metadata lookup, and error discovery into runtime hot paths.

Rule: `any` is an escape hatch, not the canonical signature for standard-library
operations. New APIs must use concrete or generic types. Every retained `any`
surface needs an owner, a migration target, and a benchmark showing why it is
necessary.

#### 4. Synchronous and asynchronous effects are not separated strongly enough

VJ has synchronous and asynchronous variants, but they share handles and data
shapes and are not yet organized around an explicit effect/lifecycle contract.
Node makes synchronous operations conspicuous in names and keeps ordinary I/O
asynchronous.

Rule: synchronous operations must be explicit in their names or namespaces;
asynchronous operations must state the owner loop, cancellation behavior,
completion type, and resource transfer rule. Blocking work must never execute on
the listener loop.

#### 5. The standard-library initialization graph is too large

The runtime currently admits many installed initializers and framework-related
metadata during source-cold startup. This makes a semantically small program pay
for more of the standard library than it uses and makes startup-image work harder
than it should be.

Rule: standard-library modules must be side-effect free at import time unless
they are explicitly part of the runtime prelude. Framework registration,
database drivers, diagnostics, and process resources must be lazy and separately
loadable. Pure immutable metadata may be compiled into a startup image; live
resources may not be hidden in one.

#### 6. Compatibility paths are competing with the product path

`net.vj` contains serialized/compatibility forms beside typed/native frame
forms. `array.vj` and `collections.vj` also contain overlapping convenience
operations. This is useful during migration but currently obscures which API is
the design center.

Rule: every public module must label one canonical API. Compatibility functions
must be isolated, deprecated, measured, and excluded from new examples and
startup dependencies. No new feature may extend a compatibility path.

#### 7. The Node-shaped async surface is incomplete as a semantic system

VJ has Promise and event-loop names, but a production-grade async standard
library also needs coherent streams/bytes, cancellation, async context, task
lifetime, backpressure, and error propagation. Node's advantage is the
composition of these pieces, not any single `setTimeout`-like function.

Rule: define one VJ async contract covering Promise, task, cancellation,
stream/backpressure, owner-loop resumption, and resource cleanup before adding
more Node-compatible names.

## Target architecture

VJ should combine the strongest compatible ideas rather than imitate one
language wholesale:

```text
vj.core
  Option, Result, Error, String, Bytes, Vec, Map, Set, Iterator
  pure value semantics; no OS handles; no framework registration

vj.runtime
  event loop, Promise jobs, task scheduler, cancellation, GC, diagnostics
  one process/runtime owner; snapshot-safe immutable metadata only

vj.std
  path, json, math, time, regex, fs, net, socket, crypto, process
  explicit sync/async contracts; typed results; lazy OS resources

vj.db / vj.drivers
  typed connection, query, row, transaction, and async executor contracts
  SQLite in-tree; other engines as ecosystem drivers

vj.express and other ecosystem packages
  routing, HTTP framework, templates, middleware, views
  never required by a minimal VJ program or core startup image
```

The startup rule is as important as the type rule: `vj run hello.vj` must not
initialize `express`, database drivers, framework routers, or unused native
registries merely because they are installed.

## Hard rules and execution queue

These are the next standard-library tasks. They are ordered by dependency.

- `STDLIB-PHIL-001`: inventory every public function and mark it canonical,
  compatibility, native-only, or deprecated.
- `STDLIB-TYPE-002`: define typed `Vec`, `Map`, `Set`, `Iterator`, `Bytes`, and
  owned resource contracts; move integer handles behind the FFI boundary.
- `STDLIB-ERR-003`: make `Result<T,E>`, `Option<T>`, and structured `Error`
  the sole canonical failure/absence model; remove sentinel APIs from examples.
- `STDLIB-IO-004`: separate sync and async namespaces/names and document
  blocking, owner-loop, cancellation, and resource-transfer behavior.
- `STDLIB-ASYNC-005`: finish one Promise/task contract with cancellation,
  backpressure, cleanup, and owner-loop resumption; eliminate unowned `any` async
  values from canonical APIs.
- `STDLIB-STARTUP-006`: split core, runtime, std, driver, and framework startup
  layers; make imports side-effect free and startup-image safe.
- `STDLIB-NET-007`: make bytes/streams/request frames/backpressure one typed
  network model and retire serialized hot-path APIs.
- `STDLIB-DB-008`: define typed Driver SPI, connection ownership, rows,
  transactions, and async worker handoff; keep SQLite as the reference driver.
- `STDLIB-DOC-009`: add package contracts, examples, negative tests, lifecycle
  tests, and cold/warm startup measurements for every canonical module.

## Acceptance metrics

The audit is considered resolved only when all of the following are measurable:

1. New canonical standard-library APIs do not return sentinel values.
2. `any` and integer handles are absent from canonical signatures except at an
   explicitly documented FFI boundary.
3. Every live resource has a documented owner, close/drop rule, and cancellation
   behavior.
4. A minimal program does not initialize Express, database drivers, or unrelated
   framework metadata.
5. Source-cold and warm-start profiles separately report frontend, runtime
   admission, module initialization, and first-request costs.
6. Each package has positive examples, negative tests, and at least one
   lifecycle/error-path test.
7. VJ's Node comparison measures semantic equivalents: HTTP throughput,
   streaming/backpressure, async I/O, database handoff, cold start, warm start,
   and memory—not only a matching function name.

## Research boundary

This is an architecture audit, not a claim that VJ should become Go, Node,
Rust, Python, Java, or Zig. The target is a VJ-specific combination: Go-like
small contracts and package discipline, Node-like asynchronous I/O, Rust-like
typed ownership and minimal core boundaries, Zig-like explicit failure and
allocation contracts, Java-like stable layered APIs, and Python-like practical
coverage where that coverage does not contaminate startup or type semantics.

## Runtime evidence that changes the priority

The current VJBlog comparison identifies a concrete standard-library boundary
failure, not merely a missing optimizer. With the prepared VJ image and the
same `/api/posts` fixture, 100 requests produced the following one-round
measurements:

| concurrency | VJ prepared | Node control | VJ native executable |
| ---: | ---: | ---: | ---: |
| 1 | 4,348 req/s | 4,710 req/s | 4,272 req/s |
| 4 | 7,677 req/s | 10,175 req/s | 7,875 req/s |
| 16 | 7,698 req/s | 9,369 req/s | 8,553 req/s |
| 64 | 6,813 req/s | 7,257 req/s | 7,027 req/s |

All lanes returned 100/100 HTTP 200 responses. The native executable does not
remove the gap, so the primary owner is not simply bytecode dispatch. The VJ
route performs `async handler -> Promise/continuation resume -> worker query ->
owner-side integer result handle -> per-column VM loads -> VJ row projection`.
The Node control uses a prepared synchronous `DatabaseSync` statement and gets
rows directly in the handler. Database worker time itself is small; the extra
activation, resume, handle iteration, and projection boundaries dominate the
remaining difference.

This changes the implementation order: `STDLIB-DB-008` and `STDLIB-ASYNC-005`
must precede further VM tier-up tuning. The canonical async database contract
must return a typed detached row/record sequence (or a typed streaming cursor
with a single owner-side resume boundary), while retaining worker execution for
blocking SQLite work. A general typed API is required; a vjblog-specific fused
handler is not an acceptable fix.

The implementation audit found an even more specific backend split. The LLVM
native runtime already has `NativeDbDetachedResult`: the worker fully detaches
rows and the owner publishes one handle. The VM implementation of the same
async query family still publishes a live `VjDbResult`, leaving `next` and
`get*` calls on the owner loop. Therefore the two backends do not implement the
same async standard-library contract. The next root-cause task is to introduce
one detached-result representation shared by VM and native execution, with
owner-side publication and identical NULL/string/blob/type semantics.

## Evidence inventory

The external review used six official documentation families and eight primary
documentation pages: Go Effective Go and code-review guidance; Node.js API and
error documentation; Rust Book/std/iterator documentation; Python's standard
library tutorial; the Java Language Specification and Java Streams API; and
Zig's language reference. The local review covered the public modules under
`stdlib/std`, the Express package, the native stdlib registration layer, the
existing Result/ownership/startup contracts, and current startup/HTTP evidence.
This is sufficient to establish design direction and the present VJ gaps; it
is not a claim that every individual API has completed `STDLIB-PHIL-001`.

## Direct source re-audit — 2026-09-22

The public VJ surface was rechecked after the external-principle review. The
following findings are from the checked-in VJ source, not from naming inference:

| Surface | Observed contract | Philosophy result |
| --- | --- | --- |
| `stdlib/std/db.vj` | `connect`/query APIs expose `int` handles and sentinel-style paths next to `Result` variants; async queries return `any` | Not conformant: one database capability has multiple public failure, value, and ownership models |
| `stdlib/std/promise.vj` | Promise creation, callbacks, aggregation, and await helpers are predominantly `any`-typed | Partially conformant: dynamic interop is valid, but it is currently also the canonical async path and therefore the optimization boundary is unstable |
| `stdlib/std/task.vj` | Tasks, cancellation tokens, timers, and wait results are opaque `any` values with boolean lifecycle operations | Not conformant: owner, completion type, cancellation result, and close semantics are not represented as one stable contract |
| `stdlib/std/net.vj` | Typed `Result` HTTP convenience APIs coexist with low-level `any` request/response frames, integer server/connection identifiers, and compatibility materialization | Partially conformant: the native frame direction is correct, but the canonical layer is not yet unambiguous |
| `stdlib/std/mailbox.vj` | `tryReceive` returns `any`, with `null` serving as an empty/closed signal | Not conformant: absence and lifecycle termination are conflated |
| `stdlib/std/host.vj` | Window/audio resources use `any` handles, boolean close results, and sentinel-like coordinate behavior | Not conformant for a language-level resource API; acceptable only as an explicitly scoped host/FFI boundary |

This source audit confirms that the external comparison is actionable. VJ is
not failing because it selected the wrong language family. It is failing because
the same capability is published at several abstraction levels without marking
which one is authoritative. The immediate standard-library design task is
therefore contract convergence, not adding another wrapper or another alias.

The re-audit also establishes a useful distinction for future reviews:

1. `any` in reflection, FFI, or a deliberately dynamic host boundary can be
   legitimate when the boundary is named and documented.
2. `any` in the normal Promise, task, database, or network path is a semantic
   and performance debt because it hides completion, ownership, and failure
   shape from both callers and the optimizer.
3. An integer handle can be legitimate inside a native ABI, but it is not a
   satisfactory public VJ resource abstraction unless lifetime and generation
   validation remain entirely below that boundary.
4. A `Result` variant does not make a module conformant if the same capability
   still advertises a sentinel or unchecked sibling as the ordinary path.

Accordingly, the answer to “does the VJ standard library follow mainstream
language design philosophy?” is: **architecturally yes in several intentions,
contractually no in the current public surface**. The conformance bar is the
hard rules above, applied per capability and proven by source, tests, VM/native
parity, lifecycle evidence, and startup profiles.

## Follow-up verification after the VM detached-result repair

The VM path was then brought to the same detached-result ownership model as
the native path. The repair covered the baseline and mid-tier database field
helpers, which had still rejected detached handles even though the generic VM
helpers accepted them. A ReleaseFast build completed, and the prepared
`/api/posts` lane validated all 100 response bodies in each run:

| concurrency | VJ prepared after repair | validated bodies | HTTP status |
| ---: | ---: | ---: | ---: |
| 1 | 4,483 req/s | 100/100 | 100 x 200 |
| 16 | 7,899 req/s | 100/100 | 100 x 200 |

The result confirms that the previous empty/zero response data was an
optimized-entry consistency bug, not evidence that the startup image was
stale. It also confirms the architectural rule: an async standard-library
operation must preserve the same value and ownership semantics across the
interpreter, baseline, mid-tier, and native execution paths.

## Normative standard-library rules — 2026-09-22

This section is normative for new VJ standard-library work. Existing APIs are
migration debt; they are not evidence that a new API may repeat the old design.

### Rule 1 — One public semantic contract per operation

Every public operation has exactly one canonical signature and one documented
failure model. Native ABI entries, serialized compatibility paths, and
framework adapters may exist, but they must not compete with the canonical API
in examples, new code, or startup dependencies. Each operation must document
its types, absence and error model, blocking/async effect, owner, close/cancel
rule, VM/native parity test, and migration status. This reflects Go's small
composable contracts, Rust's explicit `Option`/`Result`, Node's visible
sync/async split, and .NET's explicit exception/cancellation behavior.

### Rule 2 — Core is minimal; practical coverage is layered

VJ has five public layers: `core` for pure values and collections; `runtime`
for GC, Promise jobs, event-loop ownership, tasks, cancellation, and
diagnostics; `std` for portable system facilities; `driver` for DB/transport/
plugin shapes; and `framework`/`ecosystem` for HTTP frameworks, ORMs, vendor
drivers, and integrations. Installing or importing a framework, driver, or
diagnostics package must not add it to a minimal program's startup graph.
Imports must be side-effect free unless explicitly marked as a runtime prelude.

### Rule 3 — No new sentinel-based public APIs

Recoverable failure returns `Result<T, E>`. Absence returns `Option<T>`. New
public APIs must not use `-1`, empty string, `null`, or a magic integer as an
undocumented failure signal. Native sentinels may remain inside a documented
ABI boundary during migration, but must be converted before reaching canonical
VJ code.

### Rule 4 — `any` and integer handles are escape hatches

Canonical signatures use concrete or generic types. `any` is permitted only at
a deliberate dynamic boundary such as reflection, plugin loading, JSON-shaped
input, or a compatibility adapter, and requires a migration owner. Integer
handles are permitted only inside native/FFI ownership tables. A VJ-facing
resource must be typed and document validation, owner, close/drop behavior,
cancellation, and invalid-after-close semantics. GC does not make lifecycle
semantics optional.

### Rule 5 — Synchronous and asynchronous effects must be visible

Blocking work must not run on the listener/owner loop. Synchronous operations
must be explicitly named or namespaced. Asynchronous operations must document
completion, rejection/error, owner loop, worker boundary, cancellation,
backpressure, resource transfer, and cleanup. `Promise`, `Task`, `Stream`,
`Bytes`, and cancellation form one contract; a new Node-shaped timer or
callback API is not accepted in isolation.

### Rule 6 — Value shapes are backend invariant

The interpreter, baseline compiler, optimizing tier, LLVM/native path, and
startup image must expose identical standard-library value and ownership
semantics. An async row, stream chunk, error, or cancellation result must not
change representation merely because execution tier changed. Each async or
resource-owning operation needs VM/native parity, multi-resume, close/cancel,
and product-shaped tests.

### Rule 7 — Composability is a product requirement

Collections and I/O APIs must compose through typed sequences/iterators, bytes,
reader/writer or equivalent stream contracts, structured errors, and explicit
resource lifetimes. A module must not force callers to serialize to JSON,
materialize all rows, or convert through `any` merely to cross a standard
library boundary. Lazy iteration is preferred when it preserves backpressure;
eager materialization must document its memory cost.

### Rule 8 — Naming and documentation are part of the API

VJ-facing names use lowerCamelCase and one canonical term per concept. Do not
add a second spelling such as `size`/`len` or `free`/`close` unless the semantic
distinction is explicit. Every module must ship runnable positive examples,
negative/error examples, lifecycle tests, and VM/native evidence. Documentation
must identify canonical, compatibility-only, native-only, and deprecated
surfaces.

## Conformance result

The VJ standard library is **architecturally aligned but contractually
non-conformant** as of this audit. It has the right ingredients—typed
`Option`/`Result`, Promise/event-loop primitives, `Bytes`, filesystem handles,
a DB Driver SPI, native I/O boundaries, and a layered framework direction—but
legacy sentinel APIs, integer handles, broad `any` signatures, duplicated
compatibility paths, and startup-wide registration remain visible as public or
semi-public design centers.

The first remediation is canonicalization, not adding more modules: inventory
every public operation, standardize error/resource signatures, finish
async/backend parity, and isolate startup layers. Until then, claims that VJ's
standard library follows Rust, Go, Node, Python, Java, Zig, or Swift philosophy
must be stated as partial alignment only.

## Source inventory and confidence

The investigation used repository evidence from `stdlib/std`,
`stdlib/express`, native registration and VM-facing headers, foundation/layering
contracts, and startup/HTTP/DB profile evidence. External evidence was checked
against official documentation from Go, Node.js, Rust, Python, Java/.NET, and
Swift/Zig. Confidence is high for the architectural findings and medium for
per-function coverage; the latter remains open until `STDLIB-PHIL-001`
inventories every public operation.

## Research refresh — official-source verification — 2026-09-22

The design comparison was rechecked against current primary documentation,
not third-party summaries:

- Go: [Effective Go](https://go.dev/doc/effective_go) and [Go code review comments](https://go.dev/wiki/CodeReviewComments).
- Node.js: [event-loop and worker-pool guidance](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop) and [Web Streams/backpressure](https://nodejs.org/api/webstreams.html).
- Rust: [`std`](https://doc.rust-lang.org/std/), [`Option`](https://doc.rust-lang.org/std/option/), [`Result`](https://doc.rust-lang.org/std/result/), and [collection iterators](https://doc.rust-lang.org/std/collections/).
- Python: [standard-library overview and batteries-included philosophy](https://docs.python.org/3.12/tutorial/stdlib.html).
- Java: [`java.base`](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/module-summary.html) and [module resolution](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/module/package-summary.html).
- Zig: [language reference sections on error unions and allocators](https://ziglang.org/documentation/master/).

The comparison is not “VJ lacks the features other languages have.” VJ has
many of the same named features. The gap is that mainstream libraries make a
small number of contracts composable across the whole library, whereas VJ
currently exposes several contracts for the same operation.

| Reference | Verified design principle | VJ implication |
| --- | --- | --- |
| Go | Small interfaces, detailed errors, explicit goroutine lifetime, and no in-band `-1` error convention | Replace sentinel public APIs and make task/resource lifetime explicit |
| Node.js | Event loop for orchestration, worker pool for expensive work, streams with cancellation/backpressure | Promise, task, stream, bytes, cancellation, and owner-loop resumption must be one contract |
| Rust | Minimal `std`, typed `Option`/`Result`, lazy generic iterators, no unnecessary collection materialization | VJ needs typed core collections/iterators and must not force JSON/`any` conversion |
| Python | Broad batteries-included coverage is a valid product choice | Keep breadth, but load it through layers; breadth must not enlarge minimal startup |
| Java | Foundational `java.base` separated from other modules and resolved through a dependency graph | VJ must distinguish core/runtime/std/driver/framework and admit only reachable capabilities |
| Zig | Explicit error sets and allocator/resource visibility; avoid global unstructured error sets | VJ GC does not excuse hidden ownership, unstructured errors, or invisible allocation costs |

### Current measured VJ surface

The reproducible inventory command is:

```text
python3 scripts/checks/language/stdlib/inventory_vj_stdlib_api.py
```

The current result is 57 source files, 1,567 public exports, and 463 exports
requiring contract review. A raw text cross-check finds 384 `any` occurrences
in `stdlib/std` and 274 integer/bool/string signatures in the collection,
filesystem, network, and database modules; these are screening signals, not
proof that every occurrence is wrong. Reflection, JSON, plugin boundaries, and
native adapters are legitimate dynamic boundaries, but they must be labelled
as such and must not silently become the canonical application API.

### Final research judgment

**VJ is directionally aligned but not contractually aligned.** It has the
right ingredients from the surveyed languages: typed absence/failure values,
event-driven I/O, broad practical modules, layered runtime intent, and native
performance boundaries. It does not yet have their defining discipline:

1. one canonical result/error contract per operation;
2. one typed value/resource representation across VM, optimized, and native
   execution;
3. a minimal core plus explicit module dependency resolution;
4. lazy/composable iterators and streams with backpressure;
5. visible blocking, ownership, cancellation, and cleanup effects.

Therefore the answer to “does the current VJ standard library follow the
design philosophy of mainstream languages?” is **not yet**. It follows the
direction at the architecture level, but legacy sentinel APIs, integer
handles, broad `any` signatures, duplicate compatibility surfaces, and
startup-wide registration make the public contract non-conformant. The next
work should be contract inventory and canonicalization, not another wave of
module-count expansion.

## Route-plan artifact follow-up — 2026-09-22

The current route artifact is a relocatable description of route strings,
handler identities, middleware fingerprints, and registration order. It is not
yet a startup input. `src/runtime/vj_native_net.cpp` currently writes it after
building `NativeIntegratedRoutePlan` from live VM objects and later reads it
only to validate that the already-built plan matches the file.

This distinction is an important root-cause result. `NativeIntegratedRoutePlan`
contains process-local VM handler values, middleware call targets, generation
metadata, and native worker state. Those values cannot be restored by copying
the route artifact into a new process. The correct design is a two-part
artifact:

1. restore stable route topology and handler identities from disk;
2. relink each identity to the current VM/native callable and rebuild only the
   process-local middleware and ownership fields.

Until that relink phase exists, the route artifact must remain validation-only.
Treating it as an executable snapshot would violate the standard-library and
startup-image rules: process-local resources, callbacks, sockets, timers, and
VM pointers must be reacquired during restore. The next startup task is
therefore `STDLIB-PHIL-STARTUP-001`: add an authenticated, relocatable route
topology restore path with explicit handler relinking and no live-pointer
serialization. Acceptance requires a source-first run to consume the artifact
before route-plan construction, preserve handler/middleware semantics, and
prove HTTP 200 plus clean shutdown against a no-artifact control.

## Initial exhaustive inventory result — 2026-09-22

The first reproducible inventory pass is available at
`scripts/checks/language/stdlib/inventory_vj_stdlib_api.py`. It scanned 57 VJ
source files and found 1,567 public exports. Of those, 463 require an explicit
contract review because their signatures expose `any`, probable integer
handles, explicit lifecycle operations, or fallible operations whose return
shape is not obviously `Result`/`Option`.

This is an audit signal, not a claim that all 463 APIs are incorrect. It is
strong evidence that the standard-library contract cannot be repaired by adding
isolated wrappers. The inventory must become the owner table for
`STDLIB-PHIL-001`, with each row assigned a canonical status and migration
owner.

### Inventory refresh — 2026-09-23

The same inventory command was rerun against the current worktree after the
standard-library and runtime changes already present in this checkout:

```text
python3 scripts/checks/language/stdlib/inventory_vj_stdlib_api.py --format json
```

The current authoritative screening result is 57 VJ source files, 1,570
public exports, and 466 rows requiring explicit contract review. The
provisional status counts are 456 `canonical-candidate`, 466
`review-required`, and 648 `framework-candidate`. These are screening counts,
not conformance decisions; the increase from the previous snapshot must be
treated as newly visible audit scope, not as evidence that the implementation
regressed.


The same pass confirms a startup-critical implementation fact: the VM
registration function has capability gates for 26 groups, but
`vj_vm_default_config()` and the application/startup preparation defaults still
set `stdlib_capabilities` to `VJ_VM_STDLIB_ALL`. Capability gating exists but
is not being used as demand-driven startup selection. The next performance
owner must replace default-all behavior with artifact-derived capability
selection, while preserving an explicit all-capabilities mode for tooling and
compatibility tests.

### Inventory contract hardening — 2026-09-22

The inventory tool now supports a machine-readable form:

```text
python3 scripts/checks/language/stdlib/inventory_vj_stdlib_api.py --format json
```

It emits schema `vj.stdlib-api-inventory.v1` with one row per public export,
including source location, complete signature, layer, heuristic risk flags, and
a provisional status. The current output is 57 files, 1,570 exports, and 466
rows requiring review. The provisional counts are:

| Provisional status | Count | Meaning |
| --- | ---: | --- |
| `review-required` | 466 | `any`, handle, lifecycle, or fallible-return signal; no conformance claim |
| `canonical-candidate` | 456 | no screening signal; still requires owner review |
| `framework-candidate` | 648 | Express-layer export; framework ownership, not core-stdlib conformance |

These statuses are deliberately not the final four-way contract status. A
heuristic scanner must never mark an API `canonical`, `compatibility`,
`native-only`, or `deprecated` without an owner decision and focused evidence.
The JSON output is the stable input for `STDLIB-PHIL-001`; migration work must
consume this inventory and replace provisional statuses with signed-off
ownership decisions rather than creating a second task list.

### Startup owner measurement refresh — 2026-09-22

An explicit ReleaseFast source-cold run was repeated after the inventory pass:

### Build-graph evidence refresh — 2026-09-23

The repository-wide `scripts/maintenance/vj_build.sh test` run was observed
for more than seven hours without a terminal result. This was not a deadlock:
the Zig build runner continuously had multiple `zig build-exe` children and
the `.zig-cache` continued to receive thousands of updates per minute. The
active targets included independent semantic, stdlib, parser, VM, and runtime
test executables, each carrying large overlapping C++ source graphs.

This establishes a separate engineering finding: the test build graph has the
same overly broad reuse boundary as the old source-cold run path. A live cache
does not make the graph efficient when every test executable owns a duplicate
frontend/runtime compilation closure. The performance plan must therefore
split shared compiler/runtime artifacts from thin test harnesses and provide
bounded test-family steps; increasing compiler parallelism is not an adequate
fix.

```text
BENCHMARK_VJBLOG_LANE=source
BENCHMARK_SOURCE_LAZY_BYTECODE=1
BENCHMARK_SOURCE_CACHE=0
BENCHMARK_ROUNDS=1 BENCHMARK_REQUESTS=1 BENCHMARK_CONCURRENCIES=1
VJ_ARTIFACT_ROOT=<ReleaseFast artifact root>
node scripts/benchmarks/run_vjblog_api_baseline.mjs
```

The run succeeded with HTTP 200 and measured approximately 399 ms to listener
readiness. The startup trace separated the cost into approximately 35 ms for
parse, semantic analysis, IR, and bytecode generation, while
`vm.top-level.run` accounted for approximately 210 ms. The trace also showed
about 59 first-use function materializations during application bootstrap and
route registration. Standard-library module initializer materialization was
effectively zero-cost in this run.

This changes the owner priority: capability registration is not the dominant
source-cold bottleneck for this workload. The immediate runtime owner is the
startup-critical application closure—route registration and bootstrap calling
through many individually lazy-compiled functions and repeatedly reaching the
source-owner promotion boundary. The next implementation must build and reuse
one authenticated startup-critical function closure (or an equivalent
prepared-image payload) before listener readiness. It must preserve lazy
materialization for request-only handlers, so the fix cannot simply eagerly
compile the entire application graph.

The automatic artifact resolver was also tested without an explicit artifact
root and selected a Debug artifact, where schema provisioning failed in a lazy
function. That is an artifact-selection correctness issue, not valid
performance evidence. Performance claims must pin a compatible ReleaseFast
artifact until the resolver's configuration selection is independently fixed.

### Startup function profile closure experiment — 2026-09-22

The feedback loop was tested with a correctly shared run root and a four-request
observation window. The first run wrote `startup-functions.v2`; the second run
accepted the profile and selected two entry-owner eager bodies. Readiness still
remained approximately 401 ms, so profile persistence and entry-body selection
are working but do not yet represent the complete cross-module startup closure.

An explicit `VJ_RUN_PREHYDRATE_APPLICATION=1` control then hydrated 50 source
modules before execution. It reduced VM execution to approximately 96 ms but
increased readiness to approximately 3,707 ms and total runtime to approximately
8,005 ms. This is a negative control: whole-graph prehydration is not an
acceptable fix. The required design is a batched, authenticated closure of only
the functions needed before listener readiness, with request-only bodies still
lazy. The evidence rules out both extremes—one-function-at-a-time promotion
and full application graph eager hydration.

### Provider-loop prewarm negative control — 2026-09-22

An explicit experiment invoked the existing lazy-module provider once for each
profile identity before initializer execution. This was rejected and removed:
the provider is an on-demand owner admission mechanism, not a batch compiler.
The control reduced measured VM execution to roughly 130 ms but made readiness
unacceptable (about 9.6 seconds in the same run). Calling it repeatedly also
reintroduced per-owner cache, module-load, and initializer work. This rules out
implementing startup closure by looping over `run_provide_lazy_module`.

The closure must therefore be produced below the provider boundary: one
compiler/IR/bytecode operation must resolve the authenticated set of startup
function identities, compile their owning modules in batches, and publish a
single relocatable startup artifact. The lazy provider remains the fallback for
request-only functions and must not be repurposed as a startup preloader.

### Listener-hook producer experiment — 2026-09-22

Moving the existing detached module-cache producer directly into the
`listener.ready` phase hook was also tested and removed. In the shared-cache
control, readiness grew to approximately 11.2 seconds, and the child observed
profile-generation mismatch and fell back to full-graph prewarm. The producer
uses process/fork, cache locks, source-generation validation, and a separate
compiler lifecycle; invoking it from the listener callback couples those
operations to the event-loop readiness boundary.

The producer must instead be scheduled by an independent runtime owner after
readiness, such as a dedicated detached scheduler or an owner-thread handoff,
with no fork, lock, or compiler work on the listener callback stack. The
experiment is not part of the runtime implementation.

## Final research decision

The standard library is **not yet conformant as one coherent design**, although
its intended direction is compatible with mainstream languages. The hard
conclusion is not to copy one language's module list. It is to enforce these
semantic rules:

1. `vj.core` is small, pure, typed, and startup-safe; Rust's minimal,
   battle-tested `std` is the closest reference for this boundary.
2. Recoverable failure and absence have one canonical representation. VJ uses
   `Result` and `Option`; sentinel values remain only inside native
   compatibility boundaries. This follows the explicit error discipline of Go,
   Rust, and Zig.
3. I/O is asynchronous by default at the runtime layer, but the async contract
   includes ownership, cancellation, backpressure, cleanup, and resumption.
   Node's strength is this composition, not event-loop names alone.
4. Resource handles are typed at the VJ boundary. Integer IDs are ABI
   representations, not the public resource model; this adapts Rust ownership
   and Zig's explicit lifetime discipline.
5. Practical breadth is allowed, including Python-like batteries, but it is
   layered and lazy. A framework or driver must not enlarge a minimal
   program's startup graph.
6. APIs are small and composable, and every package ships examples and
   lifecycle tests. Go's library-as-executable-guidance principle is a VJ
   quality requirement.

The immediate implementation consequence is `STDLIB-PHIL-001`: inventory every
public operation, designate one canonical contract, and assign a migration
owner for every sentinel, `any`, integer handle, compatibility path, and
import-time side effect. Adding more Node-shaped aliases is not an acceptable
substitute for this canonicalization.

### Evidence boundary

The external review used current official documentation for Go, Node.js v26,
Rust, Python, Java, and Zig. It establishes design principles, not performance
parity. The local conclusion is based on current VJ source and runtime
contracts; function-by-function conformance remains intentionally open until
the public inventory is complete.

## Repository inventory refresh -- 2026-09-22

The repository inventory tool scanned 1,567 public VJ-facing declarations. It
classified 456 standard-library declarations as canonical candidates and 419 as
requiring review; the framework surface contained 648 candidate declarations
and 44 review-required declarations. The risk scan found 333 declarations
using `any`, 102 integer-handle candidates, 71 fallible-return reviews, 8
absence-contract reviews, and 12 explicit-lifecycle reviews.

This is direct evidence that the previous standard-library surface is not a
finished design. The quantity of review debt is too large for alias-by-alias
cleanup. The rebuild must first establish a smaller canonical surface, then
retire the old declarations by ownership layer. No new public API should be
added to a review-required category without a contract decision and a migration
owner.

## Standards conformance re-audit -- 2026-09-22

This re-audit was performed against the current working tree after the earlier
research baseline. It is intentionally a source-level contract audit, not a
claim that the heuristic inventory has proven every individual declaration.

### Current measured surface

The checked-in inventory command was run as follows:

```text
python3 scripts/checks/language/stdlib/inventory_vj_stdlib_api.py --format json
```

The current result is:

| Measure | Current result |
| --- | ---: |
| Public VJ files scanned | 57 |
| Public exports scanned | 1,570 |
| Review-required exports | 466 |
| Canonical candidates | 456 |
| Framework candidates | 648 |
| `any` risk flags | 336 |
| Integer-handle candidates | 102 |
| Fallible-return reviews | 71 |
| Explicit lifecycle reviews | 12 |
| Absence-contract reviews | 8 |

The counts are screening evidence. They do not mean that every flagged export
is wrong; they mean that the public contract is not yet self-proving and needs
an owner decision. The count changed from the previous snapshot because the
inventory reflects the current working tree and its classification logic. The
latest machine-readable output is authoritative for this audit date.

### Direct contract evidence

The current public surface shows the design mismatch in concrete form:

- `stdlib/std/fs.vj` exposes legacy direct-return functions such as `read` and
  `write`, checked variants such as `readChecked`, and `Result` variants such
  as `readResult`. It also exposes file and directory resources as `any`.
- `stdlib/std/db.vj` exposes integer connection and result handles, `Result`
  variants, asynchronous functions returning `any`, and manual `resultFree`.
  This is four overlapping contracts for errors, ownership, and completion in
  one capability family.
- `stdlib/std/net.vj` mixes synchronous string-returning HTTP helpers,
  `Result` helpers, cancellation tokens typed as `any`, integer server and
  connection identifiers, and dynamic request/response frame values.
- `stdlib/std/task.vj` exposes task creation, waiting, cancellation, and
  cleanup through `any`, so the task's result shape and owner are not visible
  in its public signature.
- `stdlib/express` is a substantial framework layer, while the standard-library
  inventory still classifies many framework exports beside foundational APIs.
  This is acceptable as a repository organization, but it must not be treated
  as evidence that the framework belongs in the minimal language core.

These examples confirm the earlier root cause: VJ's problem is semantic
contract fragmentation, not a missing set of familiar module names.

### Alignment verdict by design philosophy

| Philosophy | What VJ should adopt | Current verdict |
| --- | --- | --- |
| Rust: explicit ownership, `Option`/`Result`, small core | Typed resource values, one failure model, layered core | Directionally aligned; public handles and duplicate forms still violate it |
| Go: small composable interfaces and visible errors | Reader/writer/closer/stream capabilities and contextual errors | Incomplete; framework and handle APIs are still too wide and dynamic |
| Node.js: async event-loop and streaming composition | Non-blocking defaults, Promise/task ownership, backpressure, cancellation | Mechanisms exist; lifecycle and typed completion are not uniform |
| Java: stable layered contracts and deterministic close scopes | Stable modules, closeable resources, predictable failure boundaries | Layering is intended; resource scope is not yet a single public convention |
| Python: practical batteries included | Broad capability coverage without forcing all capabilities into startup | Broad coverage exists; startup/import isolation is still being completed |
| Zig: explicit cost and typed errors | Visible blocking/allocation/error effects and narrow contracts | Error/cost visibility is incomplete because of `any` and compatibility APIs |
| C++: zero-cost abstractions and deterministic ownership | Views/streams, native ownership, no forced materialization | Native work is progressing; public APIs still leak representation handles |

### Hard conclusion

The standard library is **not currently conformant with the design philosophy
of the mainstream languages surveyed**. It is aligned in ambition and in some
runtime mechanisms, but not in the public contract. The blocking issue is that
VJ has not yet selected one canonical answer for each of these questions:

1. What is the value shape returned on success?
2. How is recoverable failure represented?
3. Who owns the resource and when is it released?
4. Which executor/owner resumes an asynchronous operation?
5. Can the operation block, allocate, stream, or apply backpressure?
6. What is the typed VM/native boundary used by the optimizer and startup image?

Until every capability answers those questions, adding more APIs increases
surface area without increasing language quality. Therefore the next standard
library work is canonicalization, not expansion:

1. Freeze new review-required public APIs.
2. Convert the inventory into an owner table with one canonical contract per
   capability.
3. Migrate database, filesystem, network, task, and collection resources from
   public `any`/integer handles to typed managed values or typed iterators.
4. Make sync/async pairs share value and error semantics, with explicit owner,
   cancellation, shutdown, and backpressure rules.
5. Separate a startup-safe core from framework, driver, process, and live-I/O
   packages; import must not create live resources.
6. Retire duplicate direct/checked/`Result` forms only after VM/native parity,
   negative lifecycle tests, and workload evidence pass.

This is the binding interpretation of the survey. “Node-compatible” means
compatible execution and lifecycle semantics, not merely Node-shaped names;
“Rust-inspired” means explicit contracts and ownership boundaries, not copying
Rust syntax into VJ.

### Runtime evidence added after the surface inventory

The standard-library contract audit must be connected to actual startup and
request behavior. A ReleaseFast VJBlog comparison on macOS arm64 recorded the
following results with 30 requests per round and the same mixed workload
(`/health`, `/api/posts`, and `/api/metadata`):

| Execution mode | Readiness | Throughput at c1 | Throughput at c16 | Throughput at c64 |
| --- | ---: | ---: | ---: | ---: |
| VJ source-compiled | approximately 900 ms | 372 req/s (static) or 212 req/s (database) | 408 req/s (static) or 225 req/s (database) | not used in this focused source probe |
| VJ prepared image | 66–72 ms | 2,095–2,169 req/s | 2,950–3,080 req/s | 2,804–2,838 req/s |
| Node equivalent process | 52–96 ms | 3,822–4,342 req/s | 6,391–6,453 req/s | 5,783–5,815 req/s |

The source trace attributes approximately 282 ms to semantic analysis, 210 ms
to IR generation, 47–55 ms to bytecode generation, and approximately 420 ms to
VM/application initialization. This proves that the current gap is not only a
network or database-library problem. The source command still pays a complete
frontend and VM initialization path, while Node starts from a compact runtime
and loads JavaScript directly. The prepared-image path removes most frontend
cost, but its request execution is still materially slower than Node at every
tested concurrency.

This evidence changes the implementation priority: standard-library API
canonicalization and runtime startup work are coupled. A dynamic or duplicated
stdlib contract prevents stable compiler caching, while repeated object
materialization and untyped resource boundaries remain visible in the prepared
request path. The next acceptance gate therefore requires both a canonical
typed stdlib contract and source-mode measurements proving that a second
`vj run app.vj` consumes a validated source-free artifact without parsing,
semantic analysis, IR generation, or bytecode generation.

## Direct launcher verification -- 2026-09-22

The artifact-selection claim was verified with the current ReleaseFast binary,
using `examples/demos/hello.vj` and launcher argument tracing. The first source
run took approximately 0.91 seconds and produced the adjacent linked startup
image. A subsequent identical run took approximately 0.02--0.04 seconds. The
trace for the warm run was:

```text
[vj launcher argv] argv[1]=run
[vj launcher argv] argv[2]=examples/demos/hello.vj
[vj server argv] argv[0]=.../vj-server
[vj server argv] argv[1]=.../examples/demos/hello.linked.9b26163e6b72f51c.vjimg
```

No `vj-compiler` process was launched on the warm run. This proves that the
launcher can skip source parsing, semantic analysis, IR generation, and
bytecode generation when a validated adjacent image exists. It does not prove
that every application has a valid image, nor that steady-state VJ execution
matches Node.js. Those remain separate acceptance gates.

Future startup investigations must therefore classify a slow run as
`artifact-miss`, `artifact-admission`, `runtime-restore`, or
`application-steady-state`. A benchmark that does not record the selected
artifact and compiler-process boundary is insufficient evidence for a startup
regression.

## VJBlog launcher verification -- 2026-09-22

The same boundary was checked against the real VJBlog entrypoint:

```text
[vj launcher argv] argv[1]=run
[vj launcher argv] argv[2]=vjblog/api.vj
[vj server argv] argv[0]=.../vj-server
[vj server argv] argv[1]=.../vjblog/api.linked.9b26163e6b72f51c.vjimg
[run-cache] vm_load_module source=<none> functions=2781 graphs=106
```

The process did not start `vj-compiler` and did not parse `api.vj`. It restored
the linked image and reached application bootstrap. The observed failure after
restore was `libuv listener admission failed` because port 3101 was already
held by an existing `vj-server`; that is an environment/process-ownership
collision, not a source compilation or cache-admission failure. The existing
listener was intentionally not terminated during this verification.

This proves the source-free startup boundary for the actual application, while
leaving the remaining performance work in runtime restore, handler execution,
database/async value transfer, and response completion. Those paths must be
profiled independently from compiler startup.

## Prepared VJBlog steady-state profile -- 2026-09-22

A fresh ReleaseFast prepared-image run used 100 validated requests per
concurrency and the same benchmark harness for VJ and the Node control:

| Runtime | Concurrency | Ready | Throughput | p50 | p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| VJ prepared image | 1 | 42.2 ms | 3,675 req/s | 0.232 ms | 0.465 ms |
| VJ prepared image | 16 | 37.2 ms | 6,069 req/s | 2.208 ms | 4.203 ms |
| Node control | 1 | 118.1 ms | 3,507 req/s | 0.194 ms | 0.736 ms |
| Node control | 16 | 70.1 ms | 7,488 req/s | 1.286 ms | 6.374 ms |

The VJ profile is not dominated by SQLite execution. Database worker samples
were approximately 0--0.006 ms for queue/acquire and 0--0.001 ms for worker
execution; owner-after samples ranged from approximately 0.01 to 0.22 ms.
The transport profile showed no pending write polls, average write state polls
of 1.0, and an owner transport-poll average of approximately 0.182 ms at
concurrency 1 and 0.570 ms at concurrency 16.

The native route counters also reported 101 borrowed-frame entries, zero
managed materializations, zero dynamic-boundary entries, zero managed handler
calls, and 101 request-method boxed-cache misses. This rules out public
Request/Response materialization and the SQLite worker as the primary remaining
owner for this workload. The next implementation experiment must target the
request-frame method representation and owner-loop scheduling, and must compare
end-to-end cost rather than merely changing where the first boxing allocation
is performed.

## Per-route steady-state split -- 2026-09-22

The mixed workload was decomposed into one-route runs to prevent route mix from
hiding the actual owner. One round of 100 validated requests produced:

| Route | Runtime | C1 | C16 |
| --- | --- | ---: | ---: |
| `/health` | VJ prepared | 3,486 req/s | 4,902 req/s |
| `/health` | Node control | 5,511 req/s | 11,894 req/s |
| `/api/posts` | VJ prepared | 4,419 req/s | 8,198 req/s |
| `/api/posts` | Node control | 1,384 req/s | 8,219 req/s |
| `/api/metadata` | VJ prepared | 4,145 req/s | 6,905 req/s |
| `/api/metadata` | Node control | 5,646 req/s | 12,805 req/s |

These are single-round diagnostic measurements, not a final language score, but
they invalidate the claim that VJ is uniformly slower. The database-heavy
`/api/posts` path is already competitive and even wins the single-client Node
control in this run. The largest repeatable target class is the lightweight
handler path: fixed request-frame entry, owner-loop scheduling, and response
completion overhead dominate when application work is small. Future changes
must therefore include isolated static/health, metadata, and database lanes;
one mixed average is insufficient to select an implementation owner.

## Fixed-frame default correction -- 2026-09-22

Source inspection found that the ordinary-handler fixed-frame ABI was guarded
by an opt-in environment variable. When `VJ_NATIVE_FIXED_FRAME` was absent,
the listener could fall back to the legacy aggregate path even though the
frame implementation was available. The owner was corrected in
`src/runtime/vj_native_net.cpp`: fixed-frame entry is now the default, while an
explicit `VJ_NATIVE_FIXED_FRAME=0` remains a diagnostic A/B control.

ReleaseFast build and the same 100-request `/health,/api/metadata` comparison
produced:

| Frame mode | C1 | C16 | HTTP status | Forced shutdown |
| --- | ---: | ---: | --- | --- |
| Explicit fixed-frame off | 3,137 req/s | 5,173 req/s | 100/100 x 200 | no |
| Default fixed-frame on | 3,573 req/s | 5,275 req/s | 100/100 x 200 | no |

This is approximately a 14% C1 improvement and a smaller but positive C16
improvement in the lightweight-handler lane. The result is evidence that the
legacy aggregate fallback was a real product-path cost. It does not yet prove
that all middleware/handler combinations are frame-safe; those combinations
remain subject to the explicit fallback and require route-level parity tests.

## Fixed-frame route parity smoke checks -- 2026-09-22

The ReleaseFast VJ executable was run directly against the focused source
contracts that exercise native static middleware, middleware error propagation,
explicit middleware/handler throws, HEAD/OPTIONS handling, and mixed async route
registration. All five runs exited successfully with the fixed-frame default
enabled. This is useful semantic evidence, but it is not a substitute for an
HTTP-level response-body matrix or for proving every managed middleware shape.

The repository-wide `zig build test` aggregate is not green. The component
tests that reached execution passed in the observed run, but several test
targets failed to link because their target-specific source closure did not
provide symbols such as `vm_http_direct_request_frame`,
`vm_http_direct_response_sink`, `startup_trace_process_event`, and the DB/arena
interop functions. The language-contract lane also reported two independent
semantic failures: a VM nested-module/inheritance contract unexpectedly failed,
and a circular-import contract was unexpectedly accepted. These are separate
acceptance blockers and must be fixed at their owning build or language
implementation boundaries before the overall performance milestone can be
closed.

## Standalone test-link closure repair -- 2026-09-22

The missing fixed-frame provider was repaired in the shared standalone VM test
source helper, and the C++20 VM target now links and executes all 187 tests.
The FFI target also links and executes all 31 tests after restoring its
bytecode-retention and arena ownership sources. This confirms that the first
link failures were build-graph omissions rather than runtime ABI failures.

The concurrency target remains intentionally open. Adding the entire VM
implementation to that narrow runtime test exposes a much larger compiler/VM
closure (154 unresolved symbols), so that is not an acceptable fix. Its source
ownership must be redesigned around a proper shared runtime target or a
strictly defined concurrency-only dependency boundary; no partial symbol
stubs should be added.

The C++20 runtime target's arena ownership gap was also repaired, allowing the
target to execute its full suite. That execution now reaches 10,256 runtime
checks; 10,247 pass and 9 fail in the libuv HTTP transport/reply contract
(slow-consumer high-water handling, duplicate/delayed reply admission, buffered
request routing, and HEAD body suppression). These are now concrete transport
behavior failures rather than link failures and are the next native networking
owner to investigate.

The transport contract was then repaired at its owners. Reply admission now
accepts only `WaitingReply`; `ReplyPending` is an already-admitted write and
cannot receive a second owner response. The listener connection ceiling is now
`MAX_PENDING_REQUESTS + 1`, allowing the documented final over-capacity request
to be rejected by the pending queue rather than by an unrelated connection
limit. The resulting C++20 runtime verification passed all `10,533/10,533`
checks, including slow-consumer saturation, exactly-once replies, buffered
keep-alive requests, delayed facade replies, and HEAD body suppression.

The focused acceptance rerun also passed the bytecode suite (`62/62`), the
C++20 VM wrapper (`187/187`), the FFI suite (`31/31`), and the runtime wrapper
(`10,377/10,377` in the current target). The standalone stdlib target still
does not link because `value.cpp` directly owns references to typed DB-row
materialization/destruction that are currently provided only by the full VM
implementation. This is the remaining stdlib build-boundary issue; adding
local symbol stubs would conceal a real ownership defect and is explicitly not
acceptable.

## Execution-model findings that affect the standard library

The standard library cannot be audited independently from the execution model.
The primary implementations reviewed for this decision were V8's Ignition,
Sparkplug, Maglev, and TurboFan pipeline; HotSpot's interpreter/C1/C2 tiered
model; Go's escape analysis and inlining model; and rustc's incremental and
LLVM-backed code-generation model.

The common design pattern is not "always JIT" and not "always ahead-of-time
compile". It is a staged cost model: make the first executable representation
cheap, preserve a stable frame and metadata contract, collect feedback at real
call sites, compile only code that pays back compilation cost, optimize in the
background, and cache artifacts with dependency identity.

V8 introduced Sparkplug because a peak optimizer alone does not pay back its
compile cost for short-lived programs; Maglev then fills the gap between a
baseline compiler and a peak optimizer. HotSpot applies the same principle with
an interpreter and C1 for startup/profiling followed by C2 for hot code. Go and
Rust demonstrate the complementary static side: escape analysis, inlining,
incremental compilation, and LLVM are useful only with narrow, stable compiler
ownership boundaries.

VJ must therefore treat the VM, native JIT, startup image, and standard library
as one product path. A public API that forces `any`, boxing, materialization, or
opaque dynamic calls makes every execution tier pay the same cost and removes
the feedback needed for tier-up.

### Execution hard rules

- Parsing, semantic analysis, IR construction, and bytecode generation must be
  reusable artifacts. A normal run must not repeat them when source and
  compiler identity are unchanged.
- The first execution tier must have a stable interpreter-compatible frame ABI.
  Baseline native code, OSR, deoptimization, stack walking, debugging, and
  exceptions must consume the same logical frame contract.
- Baseline compilation must be cheaper than the work it replaces. Full
  optimization is forbidden on the cold startup path.
- Feedback must be recorded by function, call site, value shape, allocation
  class, and native boundary. Aggregate request counts are insufficient for
  tier-up decisions.
- Tier-up compilation must not block the owner loop. The current version stays
  valid until a replacement is published atomically.
- OSR and deoptimization are correctness mechanisms. Every optimized entry must
  have a reconstructible interpreter state and a tested deoptimization path.
- Hot standard-library calls must provide typed, frame-oriented, or borrowed
  variants. Generic `any` is only an explicit dynamic boundary.
- Startup images must record compiler/runtime ABI, dependency identity, source
  or module hashes, and invalidation reasons. A silent stale cache hit is
  invalid.
- Benchmarks must separate cold source startup, warm artifact startup, baseline
  execution, tier-up time, and steady-state throughput.

### Legacy implementation retirement matrix

These shapes are migration debt, not permanent API designs:

| Legacy shape | Why it must be removed | Canonical replacement |
| --- | --- | --- |
| Public integer DB/socket/process handles | Type confusion and unclear ownership | GC-managed typed resource values with explicit close/cancel state |
| `any` task, timer, token, and socket APIs | Dynamic dispatch and invalid-use checks on every call | Typed `Task<T>`, `Timer`, `CancellationToken`, `TcpConnection`, `UdpSocket` |
| `-1`, empty string, or `false` as failure | Valid values become indistinguishable from failure | `Result<T, E>` or `Option<T>` |
| JSON-shaped internal records | Repeated parse, materialization, and boxing | Typed records, byte buffers, views, and iterators |
| Full `Request`/`Response` materialization | Allocates objects ordinary handlers may never inspect | Fixed request-frame and response-sink ABI |
| Blocking I/O on the listener loop | Couples latency to unrelated connections | Worker operation plus owner-loop continuation |
| Typed DB-row sidecars hidden in `vm.cpp` | Breaks target ownership and standalone closure | Maintained value/runtime module with explicit GC hooks |
| Recompiling source on every `vj run` | Startup scales with project size | Content-addressed prepared artifact and startup image |

Compatibility wrappers do not satisfy retirement. Each row is complete only when
the old public path is removed or confined to an internal ABI, the replacement
is used by the real VJBlog and ordinary `vj run` paths, and VM/native parity is
verified.

## Latest conformance refresh — 2026-09-22

The inventory script was rerun against the current worktree after the runtime
and standard-library changes in this investigation. Its current machine output
is authoritative for this snapshot: 57 public files, 1,570 exported
declarations, and 466 exports requiring provisional contract review. The risk
breakdown is 336 `any` flags, 102 integer-handle candidates, 71
fallible-return candidates, 12 explicit-lifecycle candidates, and 8
absence-contract candidates. Earlier sections that report 1,567 exports or 463
review candidates are historical snapshots from before the latest source
inventory refresh; they must not be used as the current baseline.

### Research judgment

VJ's standard library is **architecturally promising but contractually
inconsistent**. It already contains the right ingredients found across major
language ecosystems: typed result/absence values, native I/O, asynchronous
execution, layered framework code, and a path toward startup-safe artifacts.
It does not yet apply those ingredients as one language-wide philosophy.

The decisive gap is not missing feature count. It is that the same capability
often has multiple public contracts: a checked `Result` API beside a sentinel
API, a typed framework value beside an `any` value, and a native resource
represented as an integer or opaque dynamic object. This prevents users,
optimizers, and library authors from reasoning about failure, ownership,
blocking, or lifetime in one consistent way.

### Conformance decision

The standard library is not yet conformant to the design discipline of Rust,
Go, Node.js, Java, Zig, or Python. The target is not to copy any one of them:

| Area | Current VJ position | Required philosophy |
| --- | --- | --- |
| Core | Broad surface with framework and runtime-adjacent exports | Small import-safe core; higher layers load explicitly |
| Failure | `Result` exists beside sentinels and dynamic failure payloads | One typed recoverable-failure contract per capability |
| Resources | Native ownership exists, public handles remain exposed | Typed owned/borrowed resources with close/cancel semantics |
| Async | Promise/event-loop/task mechanisms exist, but many values are `any` | Explicit executor, owner, cancellation, completion, and shutdown contract |
| Data traversal | Arrays and ad-hoc row/result APIs exist | One composable typed iterator/stream model |
| Dynamic boundary | Used in reflection and some runtime bridges, but broadly | `any` only where unavoidable, documented, measured, and temporary |
| Frameworks | Express is useful but overlaps the core review surface | Framework APIs remain above the foundational standard library |

### Immediate consequence for implementation

### Request-frame promotion root-cause fix — 2026-09-23

The Express native entrypoint was still promoting every request whenever the
application contained global middleware or error middleware. VJBlog always has
both: the API transport guard is global and the application installs an error
handler. That application-wide condition defeated the fixed-frame design even
for synchronous static routes.

The entrypoint now passes the borrowed native `Request` capability directly
through the owner-loop middleware and route-selection path. Promotion remains
owned by the selected route when an async continuation or retaining boundary
actually requires it. This is a direct lifecycle fix, not a compatibility
branch.

ReleaseFast verification completed successfully. A prepared-image VJBlog
`/health` run with 200 requests measured 4,045 requests/s at concurrency 1
and 6,616 requests/s at concurrency 4, with all responses returning HTTP 200.
The earlier source-lane comparison before this latest entrypoint fix measured
3,365/6,781 requests/s at concurrency 1/4, versus 2,910/5,224 before route
localization. These measurements are workload-sensitive; the stable result is
that global middleware no longer forces unconditional request promotion. A
follow-up repeated Node/VJ comparison is still required before claiming parity.

The async database-backed `/api/metadata` route also remained functional after
the change: a prepared-image ReleaseFast run completed 50/50 HTTP 200 responses
at 3,616 requests/s at concurrency 1 and 6,092 requests/s at concurrency 4,
with clean shutdown and no forced termination. This verifies that route-local
promotion still preserves the Promise/DB continuation path. The benchmark
harness did not validate response bodies in this run, so these numbers are
transport/status evidence only, not full application-semantic acceptance.

### Typed DB lowering verification — 2026-09-24

Direct bytecode inspection of `vjblog/src/db/repositories/posts.vj` resolves
the typed-row uncertainty: both the synchronous and asynchronous public-summary
loops contain `a_push_db_row` (`BC_A_PUSH_DB_ROW`) in the generated bytecode.
The compiler intentionally recognizes the single-use helper shape
`array.push(posts, rowToPostSummary(rows))` and folds the helper's field loads
into the typed-row instruction. Inlining the struct at the call site would
bypass that lowering, so that attempted change was discarded.

The summary projection is therefore already using compact typed-row storage.
The remaining high-cost database boundary is the async result contract itself:
Promise `any`, integer result publication, and owner-side cursor iteration.
The next DB migration must remove that boundary instead of re-optimizing the
already-lowered row append.

### VM await bridge elimination — 2026-09-24

`promise_from_task_value()` now binds the task's original `VjFuture` to the
created language Promise before installing the settlement callback. VM `await`
can therefore park directly on the retained future through
`js_promise_lookup_native_future_impl()`; the old Promise-to-future bridge is
still reserved for ordinary user-created Promises. This is an ownership
correction: the callback remains responsible for settling the public Promise,
while the awaiter no longer creates a duplicate suspension object.

ReleaseFast passed the DB async typed-state, URL pair, multi-await aggregate,
and native tail-await fusion fixtures. A prepared-image VJBlog metadata run
with 100 requests returned 100/100 HTTP 200 responses at 4,511 requests/s at
concurrency 1 and 8,513 requests/s at concurrency 4. The previous comparable
50-request run measured 3,616/6,092 requests/s; this is encouraging evidence,
but repeated paired rounds are still required before attributing the complete
delta to this change.

A three-round follow-up at 100 requests per round kept the same behavior: all
six samples returned 100/100 HTTP 200 responses with clean shutdown. Throughput
ranges were 4,636–5,209 requests/s at concurrency 1 and 7,802–8,395 requests/s
at concurrency 4. This is repeatable post-change evidence, but it is not a
strict before/after experiment because the earlier baseline was collected in a
different run and the benchmark process is not pinned to a CPU set.

### Native task-to-Promise parity fix — 2026-09-24

The same native-future association was added to the native
`native_promise_from_task_handle()` conversion path. VM and native task-to-
Promise conversions now both retain the original future on the Promise record;
their completion callbacks remain responsible for settling the public Promise.
This removes an execution-model asymmetry where native `await` could still
allocate a second bridge after a task conversion.

ReleaseFast passed the DB async typed-state, native tail-await fusion, and
Promise reaction/error cleanup fixtures after this change. The build initially
exposed an include-boundary conflict in the self-contained native runtime; it
was corrected with a narrow forward declaration rather than importing the
full VM value header.

New modules must not increase the public surface until the owning capability
has a canonical contract. The next standard-library work should therefore be
ordered as follows: (1) typed database driver/connection/row ownership, (2)
typed async task and cancellation lifecycle, (3) typed network/file resources,
(4) streaming and iterator contracts, and only then (5) broader convenience
APIs. Each migration must remove the old public contract after callers and
tests move; adding an alias or wrapper would preserve the design defect.

## Direct implementation queue derived from the research

### New runtime evidence — database result ownership under burst concurrency

### Build evidence — standard-library portability includes the toolchain contract

The ReleaseFast build was re-run with Zig 0.16 on macOS after the source-level
math-header check. The remaining failure is not a VJ standard-library semantic
error: Zig's bundled libc++ sub-compilation of its own `random.cpp` reaches
`__random/clamp_to_integral.h`, which refers to the global `INFINITY` macro
without defining it. The same bundled-header failure appears in Abseil random
sources. Including `<cmath>` or `<math.h>` in VJ translation units cannot fix
that sub-compilation. The standard-library portability rule is therefore
expanded: a supported build toolchain must provide a conforming C++ standard
library, and build acceptance must include a clean native/VM build rather than
only VJ-source tests. This is a build-layer root cause to fix or isolate; it is
not permission to add per-module compatibility macros.

An isolated Zig-library overlay then patched only the bundled libc++ header to
provide its missing floating-point infinity definition. With that overlay, the
complete `install-vj-release` target passed (69/69 build steps), and a ReleaseFast
`vj run` executed a VJ program successfully. The first source run measured
approximately 0.35 seconds including artifact publication; subsequent startup-
image runs measured approximately 0.01 seconds. This confirms both the toolchain
root cause and that the existing startup-image path can materially remove repeat
front-end work. The guarded `scripts/maintenance/vj_build.sh` entrypoint now
creates and cleans this overlay automatically for Darwin Zig 0.16, and the same
ReleaseFast `install-vj-release` command passed through that entrypoint. The
overlay remains outside the repository after the command exits.

The owner-completion diagnostic was rebuilt and exercised against the populated
VJBlog API at concurrency 64. The measurement separates database worker time,
owner callback time, and Promise publication time. The normal samples were
approximately 0.001--0.005 ms for `after_ms` and
`promise_publish_ms`; the observed long sample was about 0.181 ms for Promise
publication. This is not large enough to explain the request failure by
itself.

The decisive samples instead showed `pool_active=8` with
`pool_waiting=6` and then `pool_waiting=7`, followed by a `/api/posts` socket
hang-up. The current async query contract keeps the SQLite result, prepared
statement, and physical connection attached to the Future until the owner
continuation publishes the result handle. Therefore a burst of result-bearing
requests consumes all eight pool leases before the owner can drain them.

This changes the implementation priority: increasing the pool size is not a
contract fix, and blindly detaching complete results already caused a severe
throughput regression in an earlier experiment. The correct standard-library
design is an explicit bounded result/connection lease: either a worker-owned
detached result with a measured transfer cost, or a typed streaming cursor that
retains one lease and applies backpressure. The implementation must choose one
canonical ownership model, expose exhaustion/cancellation, and prove that a
64-way burst cannot silently hang. Compatibility wrappers or a larger hidden
pool are not acceptable substitutes.

### Rejected implementation attempt — ordinary URL-query detachment

An implementation that reused the existing detached-result path for ordinary
`queryUrlAsync` was tested and immediately rejected. It caused `/api/posts` to
hang even at concurrency 1, so it was reverted completely. This proves that
the existing `I64Pair` detached path is not a generic result-ownership
contract: ordinary query publication, result iteration, or handle consumption
has an additional invariant that must be specified and tested before any
generalization. The failed experiment is retained as negative evidence, not as
a compatibility path.

### Cross-language ownership requirements confirmed — 2026-09-22

The implementation target is now constrained by primary runtime/library
contracts rather than by the existing VJ shape:

- Node's `Readable` stops pulling from the underlying resource at its
  `highWaterMark`, and async iteration can destroy the stream when iteration
  exits. VJ needs the same explicit bounded-consumption and early-close
  semantics for database rows. See the [Node stream contract](https://nodejs.org/api/stream.html).
- Go's `database/sql` returns pooled connections only through `Conn.Close`,
  while `Rows` and context cancellation define query completion and cleanup.
  VJ must not hide a physical connection lease inside an unbounded integer
  result handle. See the [Go database/sql contract](https://pkg.go.dev/database/sql).
- Java's `AutoCloseable` and try-with-resources establish deterministic,
  scope-bound cleanup. VJ's GC cannot be the only cleanup mechanism for a
  result cursor or connection lease. See [Java try-with-resources](https://docs.oracle.com/javase/tutorial/essential/exceptions/tryResourceClose.html).

The next DB redesign therefore has three explicit objects, even if the final
VJ syntax later presents them more compactly: `DbQuery` (cancelable async
operation), `DbCursor` (bounded row producer with EOF/error state), and
`DbLease` (connection ownership released by cursor close or terminal
completion). A complete-result convenience function may exist only as a
separate operation with a bounded materialization budget; it must not be the
implicit representation of every query.

SQLite's own contract reinforces this boundary: in multi-thread mode, a
connection and objects derived from it, including prepared statements, must not
be used by two threads at the same time; a statement must be stepped, reset or
finalized, and finalized objects must never be reused. Therefore VJ cannot
solve the current problem by moving a live `VjDbResult` between worker and
owner threads. The worker must either finish and copy the result into an
independent owned representation, or keep the entire cursor and its lease on
one executor with explicit pull/backpressure. See [SQLite threading modes](https://sqlite.org/threadsafe.html),
[prepared-statement lifecycle](https://www.sqlite.org/c3ref/stmt.html), and
[finalization rules](https://www.sqlite.org/c3ref/finalize.html).

1. **VJ-EXEC-001 — prepared-artifact identity and invalidation.** Include the
   source/module graph, compiler identity, runtime ABI, target, optimization
   mode, and dependency fingerprints.
2. **VJ-EXEC-002 — separate baseline from optimizing compilation.** Baseline
   code must preserve the interpreter frame contract and be measured alone.
3. **VJ-EXEC-003 — first-class feedback and tier-up.** Record call-target
   stability, value representation, allocation, and deoptimization reason per
   function/call site.
4. **VJ-EXEC-004 — move typed DB-row ownership out of `vm.cpp`.** The standalone
   standard-library target must link the real owner, never stubs or the whole VM.
5. **VJ-STDLIB-001 — replace typed DB resources and result rows.** Raw integer
   handles remain only behind the native ABI.
6. **VJ-STDLIB-002 — replace task/socket/filesystem `any` APIs.** Cancellation,
   close, and terminal state become typed and observable.
7. **VJ-STDLIB-003 — remove duplicate sentinel APIs.** Migrate callers by domain,
   then delete the old public exports.
8. **VJ-HTTP-001 — make fixed-frame entry universal for ordinary handlers.**
   Aggregate materialization remains only for explicitly dynamic boundaries.

No item is complete because a helper exists or a narrow test links. Completion
requires source ownership, VM/native parity, cold/warm startup evidence, and a
real application benchmark.

## Official-source refresh and repository audit — 2026-09-23

This refresh used primary documentation only. It covered Rust `std`, `Option`,
and `Result`; Go's library and error guidance plus `context` cancellation;
Node.js event-loop/worker-pool and stream contracts; Python's standard-library
and module boundaries; Java `AutoCloseable`; and Zig's language reference.
The web search returned 24 result pages across four query groups, and the
following 11 official pages were read or directly inspected. Search results are
not treated as implementation evidence; they establish design constraints.

The repository inventory was rerun with:

```text
python3 scripts/checks/language/stdlib/inventory_vj_stdlib_api.py --format json
```

It scanned 57 files and 1,570 public exports: 456 canonical candidates, 648
framework candidates, and 466 review-required exports. The review-required
count is not a claim that every entry is defective; it is the set requiring
owner, failure, lifetime, effect, and performance classification before it can
be called canonical.

The cross-language evidence and the repository evidence agree on the same
root cause: VJ has breadth, but not one stable contract per capability.

| Constraint established by primary sources | Current VJ evidence | Required interpretation |
| --- | --- | --- |
| Rust uses `Option` for absence and `Result<T, E>` for expected recoverable failure. | `std.db` still exposes `int` plus `-1`, `Result<int, object>`, and unchecked integer parsing/iteration paths. | `Result` and `Option` must become the only canonical recoverable-failure/absence boundary; old sentinel exports are migration debt, not a second design. |
| Go prefers explicit value-plus-error returns, small interfaces, and propagated cancellation context. | VJ has small useful pieces, but task, cancellation, socket, and DB values commonly cross the public boundary as `any` or integer handles. | The public type must carry operation result, cancellation relationship, and ownership; native handles remain ABI internals. |
| Node separates event-loop orchestration from worker-pool work and makes stream buffering, drain, destroy, and error behavior observable. | VJ has libuv, Promise, task, and event-loop mechanisms, but their owner-loop, backpressure, and shutdown rules are not uniform across APIs. | Async APIs must specify executor, wakeup owner, cancellation, bounded buffering, terminal state, and shutdown behavior together. |
| Python provides broad batteries-included coverage while keeping modules separately importable and documented. | VJ's surface is broad, but framework/provider registration and startup-sensitive aggregate loading have historically leaked into direct-run paths. | Capability breadth must not imply eager initialization or front-end work; import closure and startup admission are part of stdlib design. |
| Java's `AutoCloseable` and try-with-resources make prompt release explicit. | VJ documents `close` for many resources, but task, DB, socket, process, and host resource types are often `any` or handles. | GC is not a resource protocol. Every live external resource needs a typed close/drop rule, terminal state, and negative lifecycle tests. |
| Zig makes error effects and allocation/resource policy visible to library users. | VJ's `any` and sentinel APIs hide representation, allocation, and ownership effects from the compiler and caller. | Dynamic interop is allowed only at an explicit boundary; canonical APIs must expose the effects needed for lowering and performance. |

### Conformance verdict

VJ is **aligned in intent but not conformant in public design**. The failure is
not that VJ lacks a standard library or that it needs to copy another
language's syntax. The failure is that the same capability currently has
multiple incompatible answers to these questions:

1. What is the value representation?
2. How is absence distinguished from failure?
3. Who owns the resource and when does ownership transfer?
4. Is the operation synchronous, asynchronous, or blocking?
5. Which executor and owner loop resume it?
6. How are cancellation, backpressure, shutdown, and use-after-close handled?
7. Can VM and native execution preserve the same representation without
   materialization?

Until all seven answers are stable, replacing one native function or adding
another convenience wrapper is not a standard-library improvement. It merely
adds another competing contract and makes startup and optimization harder.

### Immediate root-cause order

The implementation order is now hard, not advisory:

1. Canonicalize typed `Result`, `Option`, `Error`, and resource values in the
   database/task/socket/process families; remove old public sentinel and raw
   handle variants after their callers migrate.
2. Define one async ownership protocol: future transfer through `await`, owner
   loop wakeup, cancellation propagation, bounded result lifetime, and
   shutdown observation. The current DB `any` task return is a symptom of this
   missing protocol, not a local annotation problem.
3. Introduce typed bytes and reader/writer/iterator/stream contracts with
   explicit backpressure and early-close semantics. Do not materialize a JSON
   or `any` aggregate merely to cross a public boundary.
4. Make standard-library import closure and native capability admission lazy so
   broad coverage does not reintroduce source parsing, semantic analysis,
   compilation, or initializer work into `vj run`.
5. Re-run VM/native parity, negative lifecycle, cancellation, burst, cold-start,
   warm-start, and Node comparison benchmarks for each migrated capability.

This is the current research conclusion, not a completion claim. The audit
remains open until these contracts are implemented and the evidence gates pass.

Official pages inspected in this refresh:

- [Rust standard library](https://doc.rust-lang.org/std/),
  [`Option`](https://doc.rust-lang.org/std/option/), and
  [`Result`](https://doc.rust-lang.org/std/result/)
- [Effective Go](https://go.dev/doc/effective_go),
  [error handling](https://go.dev/doc/tutorial/handle-errors), and
  [cancellation](https://go.dev/doc/database/cancel-operations)
- [Node.js event loop and worker pool](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop)
  and [streams](https://nodejs.org/api/stream.html)
- [Python standard library](https://docs.python.org/3.12/library/) and
  [standard modules](https://docs.python.org/3.12/tutorial/modules.html)
- [Java `AutoCloseable`](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/AutoCloseable.html)
- [Zig language reference](https://ziglang.org/documentation/master/)
## Current owner-audit finding — database resource objects are not yet canonical

The runtime already defines `VJ_OBJ_DB_CONNECTION` and a GC-managed
`VjDbConnectionObject`, including finalizer cleanup. This does **not** mean the
database standard library satisfies the ownership rule: `stdlib/std/db.vj`
still exposes connections, results, and statements as integer IDs, while both
the bytecode VM and native backend maintain separate integer registries. The
managed connection object is therefore an unused partial implementation rather
than the public ownership boundary.

This is a root architectural gap, not a missing compatibility wrapper. The
canonical migration must move all three resource classes through typed managed
values, make async result transfer typed, and remove the registry-backed public
integer path only after VM/native, GC/shutdown, cancellation, and vjblog
evidence passes. Adding another `connectValue` alias would preserve the
existing defect and is explicitly rejected.
