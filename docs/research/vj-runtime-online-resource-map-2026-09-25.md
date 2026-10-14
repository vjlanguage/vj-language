# VJ Runtime Redesign: Online Resource Map

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This page organizes authoritative design documents and source code by the VJ architecture questions they can help answer. It is a research index, not a porting checklist. Every adopted mechanism must be justified against VJ semantics and measured on the ordinary `vj run` product path. The broader existing study is [VJ Startup and Runtime Competitive Research](vj-startup-and-runtime-competitive-research-2026-09-21.md).

## Questions to answer before selecting mechanisms

1. **Process startup:** Which state should be prebuilt or snapshotted, which state must be restored per process, how can a valid artifact bypass the source frontend, and how can non-startup code remain lazy?
2. **Request execution:** How much VM, Promise, value-conversion, and dispatch work does the owner loop perform per request? Which work can move to a compact queue, batching boundary, or native boundary without changing semantics?
3. **Values and memory:** Can one owner heap and collector own objects? How are roots, handles, and identity represented across the C ABI? What are the measured costs of allocation, barriers, and scanning?
4. **Compilation and tiering:** Which inputs drive cold baseline execution, lazy materialization, and optimization? Can feedback update compiler-assigned slots instead of hashing or growing containers on hot paths?
5. **Experiments:** Under identical HTTP/DB behavior, startup state, request count, and machine conditions, measure readiness, first request, CPU, throughput, tail latency, and RSS separately. Keep diagnostic profiles separate from timing runs.

## A. Node.js, V8, and Express: direct performance controls

| Resource | Question it answers | Mechanism or boundary relevant to VJ |
|---|---|---|
| [Node.js: Don't Block the Event Loop or Worker Pool](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop) | How are socket readiness, JavaScript callbacks, and blocking work separated? | Keep owner-loop callbacks small and bounded; use workers only for genuinely blocking or expensive work. Having eight workers does not prove the owner loop is efficient. |
| [libuv design overview](https://docs.libuv.org/en/v1.x/design.html) | What are the responsibilities and lifetimes of loops, handles, requests, and pollers? | Separate long-lived I/O handles from one-shot requests. Network I/O is driven by the loop thread; blocking file and DNS work uses a pool. |
| [Node.js llhttp source](https://github.com/nodejs/llhttp) | How is the HTTP parser generated, validated, and represented as a state machine? | Study generated state machines and verification strategy. Parser results alone do not explain whole Express application performance. |
| [Express middleware model](https://expressjs.com/en/guide/using-middleware/) | What do Express routing and middleware actually compose? | An app is an ordered middleware chain. A valid comparison must match middleware, route matching, response, and error behavior. |
| [Node.js bootstrap source](https://github.com/nodejs/node/blob/main/lib/internal/bootstrap/node.js) | What built-in state does Node initialize, and how does it use the embedded V8 snapshot? | Compare startup dependency graphs and eager closures. `main` is a rolling discovery link; pin the inspected commit for a design decision. |
| [V8 snapshot architecture](https://chromium.googlesource.com/v8/v8/+/refs/heads/main/docs/snapshot/architecture.md) | How are snapshots serialized and restored to initialize an isolate? | Snapshot immutable runtime-independent state. Do not restore process resources as serialized state. |
| [V8 lazy deserialization](https://v8.dev/blog/lazy-deserialization) | How can built-ins and bytecode handlers be materialized only when used? | Publish function identities or dispatch stubs before materializing bodies. The technique depends on V8's snapshot object layout. |
| [V8 improved code caching](https://v8.dev/blog/improved-code-caching) | Why can code caches be generated after execution, and how are lazy functions covered? | Treat compiled code as a versioned, disposable artifact and keep runtime feedback separate from reusable code. |
| [V8 Sparkplug](https://v8.dev/blog/sparkplug), [Maglev](https://v8.dev/blog/maglev), and [TurboFan](https://v8.dev/blog/turbofan-jit) | How do compilation tiers balance startup and hot-code cost? | Tiering alone does not establish low startup. Measure source build, image restore, baseline execution, and tier-up independently. |

## B. Other runtimes: scheduling, concurrency, and I/O

| Resource | Question it answers | Mechanism or boundary relevant to VJ |
|---|---|---|
| [Go scheduler source: `runtime/proc.go`](https://go.dev/src/runtime/proc.go) | How does the M/P/G scheduler distribute goroutines over OS threads? | Compare runnable queues, work stealing, and blocking system call handling. Go's multi-threaded user-task model is not a drop-in replacement for Node's owner loop. |
| [Go `net/http` server source](https://go.dev/src/net/http/server.go) | Where do connection lifetime, per-connection state, and handler calls live? | Compare ownership, connection loops, errors, and shutdown semantics instead of comparing route dispatch alone. |
| [Tokio runtime](https://docs.rs/tokio/latest/tokio/runtime/) and [cooperative task budget](https://docs.rs/tokio/latest/tokio/task/coop/) | How do local/global queues, work stealing, I/O drivers, and cooperative yielding interact? | Evaluate queue locality and fairness. Add scheduler complexity only when profiles show owner-loop saturation or queue delay. |
| [libuv thread pool](https://docs.libuv.org/en/v1.x/threadpool.html) | What are the pool capacity, queue, submission, and completion paths? | Measure queue wait, task execution, and owner-loop completion separately. |

## C. Value representation, garbage collection, and host boundaries

| Resource | Question it answers | Mechanism or boundary relevant to VJ |
|---|---|---|
| [V8 tagged values](https://github.com/v8/v8/blob/main/src/objects/tagged.h) and [pointer compression](https://v8.dev/blog/pointer-compression) | How are immediates, heap references, and compressed pointers distinguished on hot paths? | A compact tagged representation may reduce loads, branches, and cache misses. Pointer compression has address-space assumptions and is not stale external-handle validation. |
| Go [heap spans](https://go.dev/src/runtime/mheap.go), [heap bitmaps](https://go.dev/src/runtime/mbitmap.go), and [write barriers](https://go.dev/src/runtime/mbarrier.go) | How do pages, spans, object metadata, and barriers work together? | Study page/slot lookup and allocator metadata. Go's bitmaps assume runtime-controlled object layout and do not validate arbitrary host pointers. |
| Lua 5.4 [`TValue` and GC source](https://github.com/lua/lua/blob/master/lobject.h), [`lgc.c`](https://github.com/lua/lua/blob/master/lgc.c), and [GC manual](https://www.lua.org/manual/5.4/manual.html#2.5) | How does a small VM combine value tags, object traversal, and incremental/generational collection? | Study compact VM ABI and collector state machines. Validate against VJ reachability and object semantics. |
| [Rust pointer safety and provenance](https://doc.rust-lang.org/std/ptr/) | Which invariants govern raw-pointer validity, provenance, aliasing, and lifetime? | Use it to specify the C ABI trust boundary. A GC language does not acquire Rust borrow-checker guarantees by documenting pointers. |
| [V8 embedder handles](https://chromium.googlesource.com/v8/v8/+/refs/heads/lkgr/docs/heap/handles.md) and [Lua registry](https://www.lua.org/manual/5.4/manual.html#4.3) | How are temporary callback roots separated from references retained across calls? | Study scope-local roots and persistent handles. Internal VM hot paths should not perform a generation-table or host-handle lookup for every value. |

## D. Embedding boundaries, root scopes, and lifetime contracts

| Resource | Question it answers | Mechanism or boundary relevant to VJ |
|---|---|---|
| [JNI local/global references](https://docs.oracle.com/en/java/javase/20/docs/specs/jni/functions.html#global-and-local-references) and [JNI design overview](https://docs.oracle.com/en/java/javase/11/docs/specs/jni/design.html#referencing-java-objects) | How does a moving collector keep native-held objects alive, and which references are thread- and call-scoped? | Local references are bounded by the native-call/thread scope; global references have explicit release. This directly informs VJ local roots vs persistent handles. The JVM pays tracking cost at boundary transitions rather than pretending arbitrary native pointers are roots. |
| [.NET native interop lifetime guidance](https://learn.microsoft.com/en-us/dotnet/standard/native-interop/best-practices#keeping-managed-objects-alive) and [`GCHandle<T>`](https://learn.microsoft.com/en-us/dotnet/api/system.runtime.interopservices.gchandle-1) | How do native callbacks retain managed objects, and when is pinning required? | Distinguish rooting from pinning. A stable root handle need not imply a pinned address; VJ should not add pinning or non-moving constraints to values that only need reachability. Explicit release and callback lifetime remain part of the ABI. |
| [CPython reference-counting C API](https://docs.python.org/3/c-api/refcounting.html) and [extension-module ownership](https://docs.python.org/3/extending/extending.html#reference-counts) | How are borrowed and owned object references transferred across C calls? | Every returned/stored reference has a named ownership rule. VJ can borrow the ownership discipline without copying CPython's reference-count operations or GIL architecture. |
| [Swift temporary pointers](https://docs.swift.org/latest/documentation/diagnostics/temporary-pointers/) and [memory safety](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/thebasics/#Memory-Safety) | Which foreign pointers are valid only during a call, and how is escape treated? | Make callback-local borrows visibly scoped and reject storing or suspending them past that scope unless they are promoted to an owned representation. |
| [Zig allocator and memory model](https://ziglang.org/documentation/master/#Memory) | Where does allocation policy enter APIs, and how are arena lifetimes chosen? | Keep VJ allocator identity/effects explicit in low-level runtime design. Per-request arenas are only appropriate when every surviving reference is detached or promoted before request teardown. |
| [LuaJIT `lj_gc.c`](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_gc.c) and [`lj_obj.h`](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_obj.h) | How do tagged GC references, root registries, stack frames, and incremental phases fit together in a compact JIT VM? | Compare root enumeration and type/tag invariants as one VM contract. LuaJIT's specific GC64 representation and collector assumptions are not a drop-in replacement for VJ's public raw-value ABI. |

These references expose a common design rule, not a common implementation:
temporary foreign access, retained references, and address pinning are three
different contracts. VJ's candidate `LocalValue` and `PersistentValue` split
follows that rule, but the implementation must additionally account for VJ's
GC roots in generated frames, futures, promises, feedback, and runtime caches.

## E. Compilation, artifacts, and startup restore

| Resource | Question it answers | Mechanism or boundary relevant to VJ |
|---|---|---|
| [LLVM ORC v2](https://llvm.org/docs/ORCv2.html) | How are symbol lookup, materialization, concurrency, and lazy compilation represented? | Make function/symbol materialization units, dependency tracking, and code reclamation first-class instead of requiring whole-module recompilation. |
| [Rust query and incremental compilation](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation.html) | How are query results reused and invalidated precisely? | Cache dependency-fingerprinted query results. Unchanged source must select an artifact before entering the frontend. |
| [Go build cache](https://go.dev/cmd/go/#hdr-Build_and_test_caching) and [Cargo build cache](https://doc.rust-lang.org/cargo/reference/build-cache.html) | How are build products keyed by stable input identity? | Include source, toolchain, and dependency identity. A build cache is not a substitute for a runtime startup image. |
| [OpenJDK Class Data Sharing](https://docs.oracle.com/en/java/javase/17/vm/class-data-sharing.html) and [Project Leyden](https://openjdk.org/projects/leyden/) | How can class metadata or heap state be archived to reduce JVM startup work? | Study reusable archived state, address/version constraints, and restore. Do not archive external resources that require per-process initialization. |
| [V8 code cache](https://v8.dev/blog/code-caching) and [Node single-executable snapshots](https://nodejs.org/api/single-executable-applications.html) | How can an embedder carry validated code-cache or snapshot data? | Use these as validation and compatibility references. VJ must independently prove artifact completeness and source fallback after invalidation. |

## Reading and application order

1. Read A1–A4 to define the Node/Express-equivalent request and thread boundaries. Profile that workload to identify the dominant owner.
2. Read C and D when CPU profiles or allocation counts implicate value movement, roots, native transitions, or GC; compare mechanisms only after documenting VJ's current ownership graph.
3. Read B when owner-loop saturation or completion queue delay is material; use that evidence to decide whether scheduling architecture should change.
4. Read E and the V8 snapshot sources to distinguish cold source, warm artifact, startup image, and lazy body costs.
5. Pin upstream commit/tag identifiers, record the exact symbols and invariants, state VJ ownership and semantic risks, then implement and measure.

## Source governance

- Prefer official design documents, source repositories, and specifications. Use search results and third-party articles only to discover primary sources.
- `main`, `latest`, and `master` links move over time. Pin the inspected upstream commit or release and record the access date before relying on a mechanism.
- Link volume is not progress. Every adopted mechanism must name its VJ owner module, changed invariant, semantic risks, focused verification, and ordinary product-path benchmark.
- A CPU profile is diagnostic evidence, not a timing result. Do not combine instrumented trace timings with Release benchmark results.
