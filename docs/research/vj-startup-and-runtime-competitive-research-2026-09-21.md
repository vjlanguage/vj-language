# VJ Startup and Runtime Competitive Research

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Evidence-backed design input
**Date:** 2026-09-21
**Scope:** `vj run app.vj`, startup images, first request, steady-state execution,
and tiered optimization

## Executive conclusion

The current VJ problem is not the absence of one feature called JIT. It is the
absence of a complete execution product boundary. A fast runtime must make the
following path cheap and independently measurable:

```text
launcher -> validated artifact -> mapped runtime state -> ready listener
         -> fixed-frame request dispatch -> baseline execution -> tier-up
```

VJ now has pieces of this path, but the pieces were previously mixed together:
the public launcher also behaved like a compiler driver, the startup image still

## Exhaustive source-level cross-check — 2026-09-22

The research boundary was revalidated against current primary implementation
sources, not only explanatory articles. The following facts are now treated as
hard design constraints for the VJ redesign:

| Primary implementation | Verified mechanism | Required VJ consequence |
|---|---|---|
| Node single-executable snapshot path | The build-time entry initializes state, while a separate deserialize-main entry runs after restoration; a valid runtime launch does not execute the builder again. | `vj run` must enter a serialized runtime entry directly. A valid startup image must never re-enter `source-main`. |
| Node/V8 code-cache path | Snapshot state and code cache are separate products with different portability and validation rules. | VJ must validate image state, portable bytecode, and native code independently; one artifact hit must not implicitly trust the others. |
| Node module cache | Module identity is resolved-path based and prevents repeated module execution for the same identity. | VJ module identity must be canonical across source, linked, prepared, and native paths. Duplicate function identities are a correctness and performance defect. |
| V8 Maglev flags and tier controls | V8 explicitly separates baseline execution, feedback collection, and later optimizing tiers. | VJ tier-up must be asynchronous and measurable; native compilation cannot be placed on the listener/request critical path. |
| Rust query/incremental compiler | Query results are tracked through a dependency DAG and can remain green without re-executing unchanged queries. | VJ startup and recompilation need dependency/query-level invalidation, not whole-program source analysis on every launch. |

This confirms that the existing research is sufficient to choose the target
architecture. It does not by itself prove implementation completion. The next
work item is therefore an exhaustive owner audit: every startup phase, cache
admission check, handler frame transition, async continuation, scheduler wakeup,
and tier transition must be assigned a source location, a timing counter, a
correctness test, and a Node-equivalent benchmark. A mechanism remains open
until all four forms of evidence exist.

Primary sources used in this cross-check:

- [Node single-executable applications](https://github.com/nodejs/node/blob/main/doc/api/single-executable-applications.md)
- [Node startup snapshot embedder contract](https://github.com/nodejs/node/blob/main/src/node.h)
- [Node module caching contract](https://github.com/nodejs/node/blob/main/doc/api/modules.md)
- [V8 compiler tier flags](https://github.com/v8/v8/blob/main/src/flags/flag-definitions.h)
- [Rust incremental compilation query DAG](https://github.com/rust-lang/rustc-dev-guide/blob/main/src/queries/incremental-compilation.md)

left mapped bodies for the first request, and the request path could still
materialize high-level objects. The first of these has been split into `vj`,
`vj-compiler`, and `vj-server`; the second is now prewarmed before listener
entry. The remaining work is to make the request frame, async suspension, code
cache, and tier-up contracts equally explicit.

### Controlled HTTP baseline after launcher/cache fixes — 2026-09-22

A small controlled matrix (`50` requests, one round, concurrency `1` and `4`)
was run through the repository's Node/VJ HTTP harness. It is directional, not
the final statistical benchmark, but it separates the remaining startup issue
from handler execution:

| Lane | c1 throughput | c1 application-ready | c4 throughput | c4 application-ready |
|---|---:|---:|---:|---:|
| Node Express | 1,631 req/s | 116 ms | 7,211 req/s | 57 ms |
| VJ source | 2,836 req/s | 113 ms | 13,348 req/s | 83 ms |
| VJ native | 6,384 req/s | 994 ms | 19,927 req/s | 28 ms |

The VJ source and native request paths are already faster than the Node
control in this small sample, but the native c1 startup is approximately one
second while c4 is approximately 28 ms. This is not a handler hot-path result:
it identifies a first-process native initialization/build/publication cost that
must be isolated before claiming startup parity. The next benchmark must repeat
the same matrix with cold process, warm artifact, and prebuilt native artifact
labels, and must report artifact-build time separately from listener readiness.

### Native readiness PID boundary probe — 2026-09-22

The benchmark now records the process ID that writes startup trace events. A
native c1 probe showed the benchmark child PID and the trace PID were identical
(for example, both were `61885`), while external readiness was approximately
412 ms and the internal listener event was approximately 10 ms. This rules out
the hypothesis that the discrepancy came from a worker process or a trace file
owned by another process. The remaining interval is before the runtime trace
begins in the same process: dynamic loader work, native static initialization,
executable page-in, or generated-entry initialization. The next probe must add
an entry marker before runtime initialization and use platform loader evidence
where available; listener-loop and handler changes are not justified by this
result.

### Exhaustive follow-up: runtime product paths and cache ownership — 2026-09-22

The follow-up search widened from language VMs to complete runtime products.
This matters because a fast `run` command is not produced by one compiler
feature; it is produced by the ownership boundary between the launcher,
artifact loader, runtime bootstrap, and execution tiers.

| System | Direct implementation evidence | VJ action |
|---|---|---|
| Deno | Its worker configuration separates a V8 startup snapshot, residual lazy JavaScript, V8 code cache, bundled modules, and compiled WebAssembly state. Internal JavaScript is snapshotted so it is not parsed on every worker start. | Split VJ runtime bootstrap from application source, record residual lazy modules explicitly, and reject duplicate snapshot inputs. |
| Bun | Its bytecode cache is tied to the JavaScriptCore framework version and falls back when incompatible. Its fast CLI path is a native runtime/product integration, not only an engine benchmark. | Give every VJ artifact a target/runtime/compiler identity and make rejection a normal fast path. Measure launcher, filesystem, module resolution, and runtime bootstrap separately. |
| V8 serializer | Startup snapshots use a versioned serializer/deserializer rather than raw process memory. Snapshot and code-cache products have different loaders and compatibility checks. | Keep VJ image metadata, immutable graph data, portable bytecode, and native code in separately validated sections. |
| JavaScriptCore | LLInt and Baseline collect profiles; DFG and FTL optimize, with OSR and speculation guards connecting the tiers. | Freeze one VJ frame/continuation ABI before adding more optimization. Record tier transitions and guard exits as trace events. |
| .NET CoreCLR | ReadyToRun supplies a fast Tier0 body; tiered compilation and Dynamic PGO promote hot methods asynchronously. OSR permits cheap initial execution followed by later transition. | Treat a prepared VJ native body as Tier0, not final code. Add asynchronous promotion, profile ownership, and invalidation separately. |
| OpenJDK Leyden/CDS | Class metadata and application state can be archived and memory-mapped; AOT-cache work combines archived state with cached code and profiles. | Define a build-time/runtime state audit. Exclude or rebind clocks, descriptors, sockets, threads, database handles, and request-local data. |
| Wasmtime/Wasm engines | Runtimes distinguish portable modules, fast baseline compilation, optimizing compilation, and AOT artifacts; startup and steady-state are separate trade-offs. | Add a compiler-free VJ deployment artifact and benchmark baseline compilation independently from optimized native code. |

Primary sources for this follow-up:

- [Deno worker snapshot and code-cache configuration](https://github.com/denoland/deno/blob/main/runtime/worker.rs)
- [Bun runtime design and startup path](https://github.com/oven-sh/bun/blob/main/docs/runtime/index.mdx)
- [Bun bytecode cache compatibility contract](https://bun.com/docs/bundler/bytecode)
- [V8 snapshot and serializer architecture](https://chromium.googlesource.com/v8/v8.git/+/refs/heads/main/docs/snapshot/architecture.md)
- [JavaScriptCore speculation and tiering](https://webkit.org/blog/10308/speculation-in-javascriptcore/)
- [.NET tiered compilation](https://github.com/dotnet/runtime/blob/main/docs/design/features/tiered-compilation.md)
- [.NET OSR and Dynamic PGO](https://github.com/dotnet/runtime/blob/main/docs/design/features/OsrDetailsAndDebugging.md)
- [OpenJDK Leyden startup and AOT direction](https://openjdk.org/projects/leyden/slides/leyden-heidinga-devnexus-2024-03.pdf)
- [Wasmtime and WebAssembly startup/runtime trade-offs](https://cister-labs.pt/rtns24/JRWRTC2024-paper3.pdf)

### Official tiering cross-check — 2026-09-22

The upstream implementation guidance was cross-checked again against the
current V8 and OpenJDK descriptions. V8 documents Sparkplug as a deliberately
fast baseline compiler between the interpreter and the optimizing compiler,
and Maglev as an SSA-based middle tier whose compile cost is materially lower
than the peak optimizer. OpenJDK describes the same product constraint as
tiered compilation: an early compiled tier both improves startup execution and
collects profile data for later optimization. V8's WebAssembly pipeline makes
the startup/steady-state split explicit through baseline compilation followed
by background optimization.

These are not arguments for adding an isolated JIT to VJ. They establish three
non-negotiable contracts:

1. `vj run` needs a compiler-free path when a validated linked/prepared
   artifact exists.
2. The first executable tier must be cheap enough to admit aggressively and
   must preserve exact frame/continuation state.
3. Optimizing compilation must run asynchronously, publish only after identity
   validation, and never block the listener or request owner.

The current repository now has a passing artifact-selection matrix and a
measured prepared VJ small-program process launch of approximately 16--17 ms;
the equivalent Node process launch measured approximately 21--24 ms on the
same host. This does not close the product goal: the source-cold path still
reconstructs runtime/module state and the HTTP database matrix remains open.

Sources: [V8 Sparkplug](https://v8.dev/blog/sparkplug), [V8 Maglev](https://v8.dev/blog/maglev),
[V8 dynamic tiering](https://v8.dev/blog/wasm-dynamic-tiering), and
[OpenJDK tiered compilation](https://cr.openjdk.org/~naoto/idna2008/docs_www/technotes/guides/vm/performance-enhancements-7.html).

### Isolated prepared database endpoint matrix — 2026-09-22

The mixed `/health,/api/posts` invocation was rejected as incomplete because
the harness stopped after the health workload. The database endpoint was then
run alone with two rounds, 100 validated requests per cell, and the same
populated SQLite fixture for both runtimes:

| concurrency | VJ prepared round 1 | VJ prepared round 2 | Node round 1 | Node round 2 |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 4,140 | 4,837 | 4,792 | 5,339 |
| 4 | 8,034 | 8,043 | 9,206 | 8,416 |
| 16 | 8,432 | 8,459 | 7,223 | 8,606 |
| 64 | 7,024 | 5,935 | 7,543 | 7,087 |

Every cell validated 100/100 response bodies and returned HTTP 200. VJ was
faster to application readiness (approximately 35--42 ms versus Node's
54--108 ms), but remained behind Node in the low-concurrency steady-state
database path and showed more variance at concurrency 64. This isolates the
remaining gap away from source parsing and startup-image restore: the next
owner is the async database continuation, row projection, and scheduler
contention path. The result is evidence for implementation work, not a
completion claim.

## Exhaustive research expansion: execution tiers and incremental ownership - 2026-09-22

The additional primary-source review adds four implementation constraints that
are directly actionable for VJ. These are not claims that VJ should copy an
entire foreign runtime. They identify the smallest mechanisms that VJ is
currently missing.

### 1. V8 separates fast code generation from peak optimization

V8's Sparkplug compiler is deliberately non-optimizing and mirrors interpreter
state so that it can compile aggressively without introducing a second complex
frame model. Its bytecode-to-code mapping also makes interpreter/Sparkplug OSR
cheap. Maglev then adds a small SSA/CFG compiler between Sparkplug and the
heavier top tier, using feedback collected during earlier execution.

VJ consequence: a single ``native`` tier is the wrong product boundary. VJ
needs a baseline body with the same logical frame and continuation identity as
the interpreter, followed by a separate feedback-driven mid tier. The current
native path must not be treated as final optimized code merely because it is
machine code.

Sources: [V8 Sparkplug](https://v8.dev/blog/sparkplug), [V8 Maglev](https://v8.dev/blog/maglev), and the current [Node/V8 builtin tier entry definitions](https://github.com/nodejs/node/blob/main/deps/v8/src/builtins/builtins-definitions.h).

### 2. OSR is a frame contract, not only a compiler feature

The .NET OSR design explicitly treats an active Tier0 frame as the source of
live values and transfers execution at a loop or patchpoint into a new code
version. It requires eligibility checks, liveness, frame layout rules, PGO
ownership, and deoptimization/debugging support. Tiered compilation is useful
because Tier0 or ReadyToRun code is available quickly, while Tier1 compilation
is performed asynchronously.

VJ consequence: `JIT-004` cannot be closed by showing a compiled function. VJ
must specify bytecode offset, live-slot map, continuation identity, guard
failure, deoptimization target, and cancellation behavior. The listener path
must continue using Tier0 while Tier1/native optimization runs elsewhere.

Sources: [.NET tiered compilation](https://github.com/dotnet/runtime/blob/main/docs/design/features/tiered-compilation.md), [.NET OSR details](https://github.com/dotnet/runtime/blob/main/docs/design/features/OsrDetailsAndDebugging.md), and [.NET Dynamic PGO](https://github.com/dotnet/runtime/blob/main/docs/design/features/DynamicPgo.md).

### 3. Feedback must be cheap and selective

The .NET Dynamic PGO design and V8's tiering model both avoid paying full
instrumentation cost for code that never becomes hot. Feedback is collected in
low-cost execution tiers, then consumed by a later compiler. Dynamic tiering
also avoids compiling functions that are never executed or are not hot enough
to repay compilation cost.

VJ consequence: startup profiling must have a bounded observation window and
must distinguish startup handler admission from steady-state hotness. A first
request profile is insufficient for a server with multiple routes; an
unbounded profile is a startup regression. The profile needs route/function
identity, invocation counts, type/shape facts, invalidation identity, and a
publication policy.

Sources: [V8 dynamic WebAssembly tiering](https://v8.dev/blog/wasm-dynamic-tiering), [.NET Dynamic PGO instrumented tiers](https://github.com/dotnet/runtime/blob/main/docs/design/features/DynamicPgo-InstrumentedTiers.md), and [.NET compilation configuration](https://github.com/dotnet/docs/blob/main/docs/core/runtime-config/compilation.md).

### 4. Incremental compilation must be query-granular

Rust's incremental compiler persists query results and the dependency DAG. A
query can remain green without re-executing when its dependencies and result
fingerprint are unchanged; changing one branch does not imply re-running the
whole compilation graph.

VJ consequence: a startup image or module cache is not a substitute for
incremental compilation. VJ needs explicit query keys and fingerprints for
lexing, parsing, name resolution, semantic typing, IR, bytecode, native code,
module loading, and startup-function admission. Artifact validation must reject
only the invalidated layer and reuse the rest.

Source: [Rust incremental compilation and query DAG](https://github.com/rust-lang/rustc-dev-guide/blob/main/src/queries/incremental-compilation.md).

### Research-derived VJ owner actions

The research now changes the implementation order rather than merely adding
background reading:

1. Freeze one interpreter/baseline/native frame and continuation ABI.
2. Split baseline code admission from optimizing tier-up.
3. Add a bounded multi-request startup profile window and persist it separately
   from hot steady-state feedback.
4. Define OSR/deoptimization metadata before enabling more aggressive native
   optimizations.
5. Introduce query-level artifact fingerprints so source analysis is not
   repeated when only a downstream artifact is stale.
6. Benchmark each tier independently against cold, warm, and steady-state Node
   controls.

This expansion is sufficient to constrain the redesign. It is not completion
evidence: each action remains open until its owner code, trace, correctness
test, and equivalent benchmark are present.

This follow-up does not change the conclusion that external research alone
cannot prove VJ performance. It does change the implementation backlog. The
first VJ design review must answer, with code and traces, four ownership
questions: who produces each artifact, who validates it, who may publish it,
and what state is deliberately left for runtime initialization.

The highest-leverage VJ work items derived from this review are:

1. A single artifact manifest schema with independent identities for source
   graph, semantic pack, bytecode, startup image, baseline native code, and
   profile data.
2. A compiler-free `vj run` loader that can reject incompatible artifacts
   without entering the source frontend.
3. A canonical interpreter/baseline/OSR frame contract covering exceptions,
   async suspension, and deoptimization.
4. An asynchronous Tier0-to-Tier1 pipeline with durable feedback and no
   listener-loop compilation.
5. A benchmark matrix reporting cold startup, warm startup, first request,
   steady-state throughput, latency percentiles, RSS, code-cache size, and
   compilation work at concurrency 1/4/16/64.

## External implementation evidence

### Additional implementation models: Go, Rust, GraalVM, QuickJS, and JavaScriptCore

The second research pass adds implementation evidence that fills the gaps in
the first pass. These sources are useful only when converted into VJ design
constraints:

| System | Observed mechanism | VJ implication |
|---|---|---|
| Go runtime | The scheduler and integrated network poller exchange runnable work through explicit readiness lists, waiter accounting, wakeups, and platform-specific pollers. | VJ must measure and separate listener polling, ready-queue transfer, handler execution, and wakeup overhead. A single listener-loop queue must not become the concurrency bottleneck. |
| Rust/Cargo | Incremental compilation persists dependency-aware intermediate state and reuses unchanged units; release compilation can use a different optimization policy. | VJ needs a dependency-keyed source artifact graph, not only a whole-program source hash. Fast `vj run` and optimized server artifacts must be separate products with explicit invalidation. |
| GraalVM Native Image | Reachability analysis, build-time initialization, image heap state, and optional profile-guided optimization move work from process startup into image construction. | VJ startup images need a strict build-time/runtime state boundary. File descriptors, threads, clocks, sockets, and request-local state must never cross that boundary. |
| QuickJS | The compiler emits compact bytecode directly, `qjsc` can embed bytecode in a native executable, and the runtime can execute it without shipping the compiler. | VJ should support a compiler-free prepared runtime path for deployment. The bytecode/image format must be versioned, target-specific, validated, and safe to reject. |
| JavaScriptCore | LLInt, Baseline, DFG, and FTL use distinct execution strategies with a stable bytecode source of truth and compatible tier transitions. | VJ should not force the interpreter, baseline native tier, and optimizing tier to share one implementation. They need an explicit frame/ABI contract, cheap feedback, and deoptimization/OSR at instruction boundaries. |

Primary references for this pass:

- [Go runtime network poller](https://go.dev/src/runtime/netpoll.go)
- [Go runtime scheduler](https://go.dev/src/runtime/proc.go)
- [Cargo incremental compilation profiles](https://doc.rust-lang.org/cargo/reference/profiles.html)
- [Cargo build cache](https://doc.rust-lang.org/cargo/reference/build-cache.html)
- [GraalVM Native Image](https://www.graalvm.org/dev/reference-manual/native-image/)
- [GraalVM build-time class initialization](https://www.graalvm.org/dev/reference-manual/native-image/optimizations-and-performance/ClassInitialization/)
- [GraalVM profile-guided optimization](https://www.graalvm.org/latest/reference-manual/native-image/optimizations-and-performance/PGO/)
- [QuickJS internals and executable generation](https://bellard.org/quickjs/quickjs.html)
- [JavaScriptCore speculation and tiering](https://webkit.org/blog/10308/speculation-in-javascriptcore/)
- [JavaScriptCore bytecode format and tiers](https://webkit.org/blog/9329/a-new-bytecode-format-for-javascriptcore/)

These sources do not prove that VJ can copy any one runtime. They establish
five non-negotiable design requirements: dependency-keyed artifacts, a
compiler-free prepared launch path, a safe image-state boundary, a real
poller/scheduler contract, and independently implementable execution tiers.

The research inventory now contains 44 unique directly linked external sources across
V8/Node.js, HotSpot/OpenJDK, WebAssembly, LuaJIT, Go, Rust, GraalVM, QuickJS,
and JavaScriptCore. It is sufficient for the comparative design baseline. It
is not a substitute for VJ-specific profiling; every remaining redesign item
must be selected from measurements of the current runtime.

### Startup-state and compiler-cache boundary — 2026-09-22

The additional primary-source review closes an important ambiguity: a startup
snapshot, a code cache, a module cache, and an optimized native-code cache are
different products with different invalidation and portability rules.

| Reference implementation | Verified mechanism | Required VJ boundary |
|---|---|---|
| Node.js/V8 user-land snapshot | Node can execute a builder script at image-build time, serialize the initialized heap, and invoke a deserialize-main function at runtime. | VJ must serialize only runtime-independent reachable state and must resume through an explicit runtime entry; source-main must not be re-entered on a valid image hit. |
| Node.js/V8 code cache | Node can compile the main script while preparing a single-executable blob and reuse the generated code cache at launch; the cache is distinct from the snapshot. | VJ must keep portable bytecode, startup state, and native code as separate artifacts with separate compatibility checks. |
| Node.js module cache | Resolved modules execute once per cache identity and subsequent loads reuse the cached module record. | VJ module identity must be canonical and stable across source, linked, and prepared modes; duplicate canonical function identities are a cache-correctness failure. |
| Rust query/incremental compilation | Compiler queries are demand-driven, cached, and dependency-graph aware; release and incremental policies are intentionally different. | VJ invalidation must be dependency keyed, and the fast launcher must not invoke the release optimizer or whole-program semantic pipeline on a cache hit. |
| HotSpot tiered compilation | Lower tiers collect feedback while keeping startup responsive; profile data can be preserved independently from a later optimizing compilation. | VJ must admit functions to baseline execution before optimization, publish feedback independently, and validate profile/codegen identity before reuse. |

Primary sources added in this review:

- [Node.js single-executable applications: snapshots and code cache](https://github.com/nodejs/node/blob/main/doc/api/single-executable-applications.md)
- [Node.js CLI snapshot and code-cache documentation](https://github.com/nodejs/node/blob/main/doc/api/cli.md)
- [Node.js snapshot configuration and embedder boundary](https://github.com/nodejs/node/blob/main/src/node.h)
- [Node.js module caching contract](https://github.com/nodejs/node/blob/main/doc/api/modules.md)
- [Node.js embedded V8 startup snapshot bootstrap](https://github.com/nodejs/node/blob/main/lib/internal/bootstrap/node.js)
- [Rust compiler incremental codegen option](https://doc.rust-lang.org/rustc/codegen-options/)
- [Rust compiler query system and dependency caching](https://doc.rust-lang.org/stable/nightly-rustc/rustc_middle/queries/index.html)
- [HotSpot profile caching in the multi-tier compilation system](https://cr.openjdk.org/~thartmann/papers/2017-ManLang-Profile_Caching.pdf)

These sources also expose constraints that VJ must not hide behind the word
"snapshot": Node documents that snapshots may capture environment-dependent
state, that user-land modules have serialization limits, and that code cache
portability can differ from snapshot portability. Therefore VJ needs an
explicit build-time/runtime state audit, environment refresh boundary, and
rejection path. Declaring an artifact prepared because it links successfully
is not sufficient evidence that it is safe or complete.

### Additional runtime models: .NET, PyPy, and BEAMAsm — 2026-09-22

The next implementation pass added three runtime families that expose gaps not
covered by the earlier V8, HotSpot, Go, Rust, and JavaScriptCore comparison:

| System | Verified mechanism | VJ design consequence |
|---|---|---|
| .NET CoreCLR | ReadyToRun supplies a fast initial body, tiered compilation replaces it asynchronously, and Dynamic PGO gathers low-overhead feedback before Tier 1 recompilation. | VJ must make prepared native code a valid Tier 0 input, keep feedback separate from the code artifact, and promote asynchronously without blocking the request or listener path. |
| PyPy/RPython | A meta-tracing JIT observes the interpreter, records hot loops, specializes traces from runtime types, and retraces when guards fail. | VJ should compare method-based promotion with trace-based promotion for handler loops and continuation-heavy code; a trace tier may be cheaper than prematurely generalizing the whole object model. |
| Erlang/BEAMAsm | The JIT translates BEAM instructions while leaving most of the runtime scheduler and process model intact; code loading, tracing, and runtime integration remain explicit boundaries. | VJ can improve execution without rewriting the scheduler first, but its bytecode-to-native ABI, code replacement, and async frame boundaries must be stable before adding another tier. |

Primary sources added in this pass:

- [.NET tiered compilation design](https://github.com/dotnet/runtime/blob/main/docs/design/features/tiered-compilation.md)
- [.NET Dynamic PGO design](https://github.com/dotnet/runtime/blob/main/docs/design/features/DynamicPgo.md)
- [.NET OSR details and startup rationale](https://github.com/dotnet/runtime/blob/main/docs/design/features/OsrDetailsAndDebugging.md)
- [.NET compilation configuration and ReadyToRun](https://github.com/dotnet/docs/blob/main/docs/core/runtime-config/compilation.md)
- [PyPy papers and implementation references](https://doc.pypy.org/extradoc.html)
- [PyPy JIT controls](https://doc.pypy.org/jit_help.html)
- [Tracing the Meta-Level: PyPy's Tracing JIT Compiler and related papers](https://doc.pypy.org/extradoc.html)
- [Erlang/OTP BeamAsm JIT](https://www.erlang.org/doc/apps/erts/beamasm.html)

These sources do not justify adding another speculative tier immediately. They
justify a concrete decision gate: first publish a stable VJ Tier 0 artifact and
feedback contract, then measure whether handler loops and async continuations
benefit more from method-based mid-tier compilation or trace specialization.
The selected tier must be judged by startup cost, steady-state throughput,
deoptimization rate, code size, and continuation correctness together.

### Cross-check against current Node.js, V8, Java, Rust, Go, and LuaJIT sources — 2026-09-22

The latest primary-source cross-check adds a sharper distinction between
mechanisms that are often incorrectly grouped together as "JIT" or
"snapshot":

| Source system | Verified fact | VJ action required |
|---|---|---|
| Node.js/V8 | A user-land snapshot executes the builder entry while producing the blob, then restores the heap and enters a deserialize-main function. The runtime launch does not re-execute the builder entry. | Define a hard `build-time state -> runtime state` boundary and make `vj run` enter a serialized runtime entry directly. A valid image hit must never call `source-main`. |
| Node.js/V8 | Code cache, snapshot, and module cache are separate mechanisms with different portability and invalidation constraints. | Store separate artifact kinds and reject each independently on target, compiler, ABI, module graph, or source fingerprint mismatch. |
| V8 Sparkplug | Baseline native frames mirror interpreter frames, allowing existing OSR logic to transfer execution with little frame translation. | Freeze one canonical VJ bytecode frame layout before expanding baseline or OSR work. The interpreter and baseline tier must agree on slots, continuation state, and exception metadata. |
| V8 Maglev | The fast optimizing tier uses a cache-friendly SSA/CFG IR between baseline and the higher optimizing tier. | Introduce a measurable mid-tier IR boundary rather than sending every hot function directly through the expensive optimizer. |
| OpenJDK CDS | Shared class metadata is memory-mapped and reused between processes; AppCDS extends the archive to application classes. | Prefer mmap-friendly immutable VJ metadata and relocation tables for startup artifacts. Do not deserialize a large graph through per-object allocation on the critical path. |
| Rust compiler | Queries are demand-driven, dependency-keyed, cached, and reused through an incremental dependency graph. | Replace whole-program invalidation with module/query-level invalidation. A source change in one module must not force semantic analysis and code generation for the entire application. |
| Go toolchain | Build outputs are keyed by source, compiler, and build configuration and are safely reused across concurrent invocations. | Make cache publication atomic and concurrency-safe, with explicit producer/consumer ownership and no partial artifact visibility. |
| LuaJIT/PyPy | Trace compilation is driven by hot-loop thresholds and side exits/guards, not by eagerly optimizing every function. | Measure whether VJ handler loops and async suffixes benefit from trace specialization before adding broad speculative optimization. Guard failure must have a tested interpreter/baseline exit. |

Primary sources for this cross-check:

- [Node.js single-executable applications](https://github.com/nodejs/node/blob/main/doc/api/single-executable-applications.md)
- [Node.js CLI snapshot and code-cache documentation](https://github.com/nodejs/node/blob/main/doc/api/cli.md)
- [V8 Sparkplug](https://v8.dev/blog/sparkplug)
- [V8 Maglev](https://v8.dev/blog/maglev)
- [Oracle Java Class Data Sharing](https://docs.oracle.com/en/java/javase/25/vm/class-data-sharing.html)
- [Rust compiler query system](https://doc.rust-lang.org/stable/nightly-rustc/rustc_middle/queries/index.html)
- [Go build cache documentation](https://go.dev/cmd/go/?m=old)
- [LuaJIT runtime controls](https://luajit.org/running.html)
- [PyPy meta-tracing thesis](https://buildbot.pypy.org/misc/antocuni-thesis.pdf)

This pass brings the directly linked external-source inventory in this document
to 41 entries. It is sufficient to establish the comparative architecture and
to rule out several false fixes, but it is not sufficient to claim that VJ is
already competitive. The remaining evidence must come from VJ source-level
profiles and controlled experiments. In particular, the following claims are
still unproven until measured: zero source-main work on every valid server
image hit, no duplicate compilation during first launch, safe async suspension
across every tier, and Node-level throughput at concurrency 64.

### Run-cache and automatic-image interaction — 2026-09-22

The startup trace acceptance gate exposed a VJ-specific product bug. Automatic
startup-image publication disabled the detached split run-cache producer. At
the same time, a lazy source entry could not publish its final entry cache
because lazy bodies were intentionally deferred. The two policies therefore
left a valid source run with neither a reusable image nor a reusable run-cache
manifest, forcing the next `vj run` to parse and semantically analyze the
source again.

The root fix keeps both products eligible. The startup-image publisher and the
run-cache producer have separate ownership and publish through their own
validated lock/atomic-rename boundaries. After the change, the real startup
trace acceptance passed, including cold source execution, warm cache reuse,
content-addressed invalidation, and VM/native trace checks. A focused manual
run also produced the expected split cache artifacts (`entry.manifest`, the
linked entry, and the complete linked graph) under an isolated
`VJ_RUN_CACHE_DIR`.

This is an important design constraint: a startup image is not a replacement
for an incremental run cache. The image is the fastest source-free launch
artifact when complete; the dependency-keyed cache is the fallback and the
producer for the next complete image. Their lifecycle must compose rather than
mutually disable one another.

### Lightweight launcher artifact admission — 2026-09-22

The artifact-selection acceptance exposed a product-boundary distinction that
must remain explicit in future measurements. The installed `vj` executable is
now a lightweight launcher; `vj-compiler` owns source compilation, while
`vj-server`/the runtime owns execution of validated `.vjbc` and `.vjimg`
artifacts. A valid adjacent artifact therefore does not print the compiler-era
`Linked artifact:` banner. The authoritative proof is that the launcher
computes the same compiler identity as the artifact manifest, validates the
artifact, execs the runtime directly, produces the program result, and emits
no source parse or semantic-analysis phase.

The focused acceptance now passes for automatic linked-image publication,
compiler/source invalidation, linked and prepared selection, split run-cache
reuse, source fallback, invalid-manifest rejection, and the native control
path. This closed a real false-negative in the old test: it asserted an
implementation banner rather than the source-free execution contract.

The same acceptance found and fixed a separate policy error. Default lazy
baseline execution had disabled consumption of an already-published split
run-cache manifest. Lazy compilation is an execution policy, not an artifact
invalidator: an existing dependency-keyed cache must be admitted before the
source frontend, while explicit `VJ_RUN_CACHE=0` must still disable it. Image
invalidation is likewise independent from run-cache validation because the
cache performs its own graph and source-stamp checks.

### Cold source startup experiment: interface-preparation lane — 2026-09-22

The source startup trace was split into a controlled comparison rather than
assuming that lazy loading automatically improves startup. In the current
VJBlog source lane, the normal path prepared 50 source interfaces across 112
dependency edges in approximately 81.9 ms; semantic analysis then took about
88--95 ms. A temporary, reverted control build disabled the interface-preparation
lane. It reduced neither the user-visible startup nor the semantic work: the
same one-request run reached readiness in approximately 441 ms instead of about
400 ms, and semantic analysis increased to approximately 146 ms.

This rejects the simplistic fix "remove interface preparation". The work is
necessary for the current semantic pipeline, but it is in the wrong execution
model: it is a serial, whole-graph source operation. The replacement target is
not another manifest format: the existing entry manifest already records
module artifacts and the cached-graph loader consumes those records. The
missing capability is an authenticated, dependency-keyed interface object that
can be restored before source semantic analysis. The next experiment must
preserve the current correctness result while measuring:

1. first-level entry interface load;
2. transitive interface loads that are actually required by entry semantic
   checks;
3. duplicate path-resolution and module-loader work;
4. parallel source-interface hydration time; and
5. listener readiness before non-reachable function bodies are materialized.

The experiment is evidence against removing the lane, not evidence that the
lane is efficient. The current source cold path remains materially slower than
the prepared path and still does not meet the Node startup target.

### Default `vj run` source-free verification — 2026-09-22

After the cache/image policy repair, a normal second invocation of
`vj run examples/demos/hello.vj` selected the linked startup image without any
special cache flags. Its startup trace contained artifact mapping, module
restore, feedback restore, and execution phases, but no `source.parse` or
`semantic.analysis` phase. The outer process completed in approximately
10--30 ms in the local ReleaseFast build. This is direct evidence that the
default launcher path now reaches the intended source-free boundary; it is not
yet evidence of Node parity for a server workload.

### Current VJBlog async-list profile — 2026-09-22

The current ReleaseFast prepared-image profile shows that the posts handler is
already admitted into a continuation-specific compiled body, but the short
single-route sample did not record continuation-tier execution for the
multi-await handler. A 100-request c16 run returned 100/100 HTTP 200 responses
at approximately 2,302 requests/second, with 406 resume dispatches, 31 async
mid-tier compilations, 53 ordinary mid-tier rejections, and zero deoptimizations.
The mixed c16 route run recorded 20 continuation-tier executions, proving that
the tier is usable, but not yet that every posts suffix reaches it.

The profile's materialization tail contains the posts async body, the database
row projection, paging, `listSummaryPayload`, and the response JSON/frame
helpers. This makes the next implementation gate explicit: measure and reduce
the result-handle-to-typed-row and typed-row-to-wire-frame boundaries while
preserving the multi-await continuation safety rule. A first broad matrix also
hit a request timeout, so long mixed-route and repeated c64 runs remain a
correctness/stability gate rather than accepted performance evidence.

### VJ-specific high-concurrency finding — 2026-09-22

The first controlled route-plan isolation was not a valid performance win. With
the same ReleaseFast VJBlog source process, `/health`, 80 requests, concurrency
64, and keep-alive enabled, setting `VJ_NATIVE_ROUTE_PLAN=0` caused an
`ECONNRESET` at request 63 and produced no accepted result set. The listener
started, but the fallback path did not satisfy the same real-listener contract.
This is a correctness gap, not evidence that the fallback is faster.

The source confirms why the experiment matters. The integrated owner loop in
`src/runtime/vj_native_net.cpp` currently performs, per batch, transport polling,
native task pumping, VM owner-task pumping, event-loop draining, a libuv pump,
follow-up checkpoints, and a second non-blocking transport drain. The route-plan
disabled path also bypasses the immutable dispatch plan and returns to the
general VM/aggregate path. These are separate costs and must be profiled as
separate counters before any scheduler rewrite.

The next root-cause gate is therefore:

1. make route-plan-disabled mode correct at c1/c4/c16/c64;
2. record per-loop counts and nanoseconds for transport poll, each owner
   checkpoint, VM task pump, native task pump, and response commit;
3. compare route-plan enabled and disabled only after both return identical
   status/body results; and
4. remove redundant checkpoint passes only when the event-loop ownership
   contract and async continuation tests remain green.

### Prepared-launch acceptance evidence — 2026-09-22

The formal VJBlog launcher checker passed with an isolated runtime root and a
real schema migration. The first launch reached backend readiness in about
32.0 seconds because it included module preparation, migration, and initial
publication. A second unchanged launch reached backend readiness in about
0.608 seconds and reused the compiler-service prepared image. The checker also
verified that an unchanged launch did not rewrite the linked artifact or the
prepared image, that stale compiler/backend identity caused service
replacement, and that an owned compiler-service termination was recoverable.

This proves the prepared artifact path is functional; it does not prove Node
parity. The first-launch cost remains a P0 gap, and the warm result still
contains process/runtime initialization that must be measured against Node
under the same lifecycle. The next measurements must attribute the first
launch across migration, compiler-service work, module graph preparation,
image publication, process creation, VM restoration, and listener readiness.

### Rejected experiment: eager metadata-file admission before semantic analysis — 2026-09-22

An experiment attempted to read the existing entry-manifest module records,
validate each source fingerprint, and register every matching bytecode metadata
file before the source semantic pass. It was reverted after measurement. A
module-pack build admitted 56 metadata files in approximately 289 ms and still
required approximately 550 ms of semantic analysis; the VJBlog cold source run
had no usable module records and gained nothing.

This rejects per-file metadata registration as the interface-cache solution.
The cost is repeated artifact parsing, and registration alone does not create
the module-loader semantic objects needed by type checking. The correct future
boundary must restore one authenticated semantic graph/object store, or use a
single packed interface artifact, rather than replaying metadata admission for
each module.

### Application semantic-pack hit — 2026-09-22

After rebuilding a fresh application semantic pack for `vjblog/api.vj`, the
source launcher loaded 85 authenticated application and dependency interfaces
in 19.12 ms. The launcher did not emit `source.interface-prepare`, and semantic
analysis fell to 25.50 ms instead of the stale-pack path's approximately 89.43
ms. The same one-request `/health` probe reached readiness in approximately
290 ms, compared with approximately 381 ms before the fresh application pack
was available.

This is the first direct proof that the packed semantic graph removes a real
whole-graph startup phase. It is not yet Node parity: VM initialization,
application initialization, and repeated one-module source-implementation
hydration still dominate the remaining startup path. Pack freshness and
publication must therefore become a normal build/run contract, and source
hydration must be deduplicated before startup-image work can be evaluated fairly.

### Source-hydration admission audit — 2026-09-22

The source-implementation map already had a completed-module cache and an
`in_flight` set, but the admission loop checked only the completed map. A
second concurrent hydration request could therefore create another worker for
the same canonical path while the first worker was still parsing it. The
admission check now treats an existing in-flight key as owned work and skips
duplicate worker creation. A fresh `/health` probe still showed distinct
first-use owners being hydrated, but no duplicate path admission; the dominant
remaining cost is VM/application execution rather than repeated parsing of the
same owner. This is a correctness and contention fix, not yet a startup-parity
claim.

### Prepared-image versus Node-equivalent readiness — 2026-09-22

The controlled one-request `/health` benchmark produced a decisive boundary
result. The current prepared VJBlog image reached readiness in 37.92 ms and
returned HTTP 200. The paired Node-equivalent process reached readiness in
46.51 ms and also returned HTTP 200. Shutdown was approximately 27 ms for both
processes. The prepared run selected `prepared-image`; it did not parse or
semantically analyze the application source on the execution path.

This demonstrates that the VJ VM and native HTTP path can already reach the
Node-class startup range when the full prepared-state contract is used. The
remaining product failure is therefore the default source command: ordinary
`vj run app.vj` must automatically produce, validate, select, and refresh the
prepared image without making the user invoke a separate preparation command.
That contract must preserve source correctness and development freshness while
keeping the steady-state path near the measured 38 ms.

### Ordinary source command selecting the prepared image — 2026-09-22

After provisioning an isolated SQLite runtime, the ordinary command
`vj run vjblog/api.vj` was executed with no explicit image argument. The
launcher selected the adjacent authenticated prepared image before parsing the
source. The startup trace recorded `startup.image.prepared.mmap` at 0.181 ms
and `listener.ready` at 8.378 ms; it recorded no source parse or semantic
analysis phase. The `/health` request returned HTTP 200 with the expected
database and filesystem readiness fields.

This closes an important gap in the previous diagnosis: the default launcher
selection contract is already capable of reaching the prepared path when a
fresh adjacent image exists. The remaining work is to make image publication
and invalidation automatic and dependable for every ordinary source workflow,
then measure source edits, dependency edits, missing images, and concurrent
launches as separate acceptance cases.

### Prepared-manifest publication race — 2026-09-22

The prepared and linked image writers previously wrote the final manifest path
directly with `wb` after replacing the image. A concurrent launcher could open
that path while it was truncated or partially written, creating a false cache
miss or accepting an inconsistent image/manifest pair. Both writers now emit a
unique temporary manifest and publish it with rename after the complete file is
closed. The selector therefore observes either the previous complete manifest
or the new complete manifest, never an intermediate byte stream. ReleaseFast
LLVM compilation and whitespace validation passed after this change.

### External implementation evidence for the snapshot worker — 2026-09-22

The authoritative V8 material confirms that the correct boundary is layered,
not a single all-or-nothing compilation step. V8 uses lazy compilation for
functions that are not immediately executed, produces reusable code cache data
after top-level execution, and deserializes startup snapshots lazily. Its
background-compilation design also keeps heap finalization and the short
execution-boundary step on the main thread while moving most compilation away
from it. See [V8 improved code caching](https://v8.dev/blog/improved-code-caching),
[V8 lazy deserialization](https://v8.dev/blog/lazy-deserialization), and
[V8 background compilation](https://v8.dev/blog/background-compilation).

OpenJDK and GraalVM reinforce the same ownership rule from a different
direction: CDS archives store validated application state for later processes,
while Graal Native Image initializes only classes proven safe at build time and
keeps resource-sensitive classes for runtime initialization. See [OpenJDK
Leyden CDS material](https://openjdk.org/projects/leyden/slides/leyden-premain-petclinic-2023-09-12.pdf)
and [GraalVM class initialization](https://www.graalvm.org/dev/reference-manual/native-image/optimizations-and-performance/ClassInitialization/).

The VJ consequence is concrete: the future snapshot worker must consume an
immutable, versioned linked graph after a safe execution checkpoint; it must
not inspect a live mutating VM or reuse a source loader's arenas. Runtime
resources, sockets, promises, and event-loop handles stay outside the image;
only relocatable module state and validated startup globals enter it. V8's
post-top-level cache production supports doing this after the first useful
execution, while its lazy deserialization model supports restoring only the
objects/functions needed before the first request.

### Lazy baseline as the default source-run policy — 2026-09-22

The ordinary source path previously enabled lazy bytecode only when
`VJ_RUN_LAZY_BYTECODE=1` was supplied. That made eager compilation the product
default and prevented the detached cache/image producer from overlapping a
long-lived server's startup. The launcher now defaults ordinary non-watch,
non-preparation runs to lazy baseline execution; an explicit
`VJ_RUN_LAZY_BYTECODE=0` remains the eager/debug control. Internal module and
entry preparation commands retain their previous eager contract.

ReleaseFast LLVM compilation passed after the change. With adjacent artifacts
disabled and cache disabled, an isolated VJBlog source launch reached the
listener and server lifecycle at approximately 69 ms of startup trace time,
while preserving the existing HTTP application behavior. The source benchmark
control explicitly sets lazy bytecode to zero so historical eager cold-source
measurements remain comparable. This is the first direct application of the
V8 lazy-baseline principle to the default VJ launcher policy.

The default-lazy path was then exercised with adjacent images and run cache
disabled. VJBlog reached its listener at approximately 77 ms in the startup
trace, accepted the first `/health` request, and returned HTTP 200 with the
expected SQLite schema and filesystem readiness fields. The first request
materialized the handler and asynchronous database path successfully. This
closes the correctness gate for enabling lazy baseline by default; the
remaining cost is artifact publication and process shutdown, not handler
correctness.

### Detached prewarm enabled for lazy foreground execution — 2026-09-22

The first default-lazy run with an explicit cache directory exposed a policy
coupling: lazy foreground execution had set `run_cache_enabled` false, which
also disabled the detached producer. The policies are now separated. Normal
lazy execution does not consume the entry cache, but it may produce validated
module and prepared-image artifacts in the configured cache directory; an
explicit `VJ_RUN_CACHE=0` still disables both.

The live-server experiment then showed the producer starting before VM
execution (`Entry/module cache prewarm started in background`), while the
listener remained available. The detached process rebuilt 51 application
modules, published the semantic pack, linked the entry, and emitted both
`Auto-published linked startup image` and `Auto-published prepared startup
image`. The foreground process was not required to wait for this work. This
closes the main lifecycle gap for ordinary long-running `vj run app.vj`: the
first process can serve through lazy baseline execution while the next process
receives the prepared image.

The next ordinary command was then run without an explicit image argument. The
launcher selected the adjacent prepared image, recorded
`startup.image.prepared.mmap` at 0.323 ms, reached `listener.ready` at 13.802
ms, emitted no `source.parse` or `semantic.analysis` phase, and returned HTTP
200 from `/health` with the expected SQLite and filesystem state. This proves
the complete first-run-to-next-run handoff rather than only proving that the
background producer wrote files.

### Dependency invalidation cannot downgrade to stale linked code — 2026-09-22

An invalidation probe touched `vjblog/src/api/handlers.vj` without changing
its contents. The prepared selector correctly reported a graph stamp mismatch,
but the launcher then accepted an older linked image. That was unsafe because
the linked image could contain the same stale dependency closure. The launcher
now propagates the prepared-image rejection through both artifact-selection
boundaries: once the adjacent prepared graph is rejected, linked fallback is
also disabled and source admission must rebuild the authenticated closure.

ReleaseFast LLVM compilation and whitespace validation passed after this fix.
The probe's source timestamp was restored immediately after the experiment.

### Prepared-image admission identity repair — 2026-09-22

The source-free launcher audit found a concrete cross-language contract bug.
The C++ launcher validated the producer identity generated from the resolved
`libvj_core.a` path and file metadata, while the Python compiler service wrote
a different fixed-string fingerprint into the prepared-image manifest. As a
result, `vj run` rejected an otherwise valid `api.vjimg` and selected an older
`api.linked.*.vjimg` candidate instead. That fallback reintroduced application
top-level execution and made the prepared-image result look slower than it
was.

The repair makes the service consume the `binaryfp` already emitted by the
C++ entry manifest instead of reimplementing the platform-specific hash. It
also handles the intentional `vj` dispatcher versus `vj-compiler` executable
name difference and honors an externally configured `VJ_RUN_CACHE_DIR`.
After regeneration, the launcher selected `vjblog/api.vjimg` directly, with
no source parse or semantic-analysis output. The formal VJBlog launcher check
then passed again, including first launch, warm reuse, stale identity
replacement, unchanged artifact timestamps, and service recovery.

This is a root-cause cache-admission fix, not a benchmark workaround. It also
shows why artifact identity must be produced once by the owning compiler and
consumed by every launcher, service, and runtime validator.

### ReleaseFast prepared-runtime comparison — 2026-09-22

The first post-repair VJBlog comparison accidentally used the Debug artifact.
That lane reported roughly 207--282 requests/second and 186--245 ms to
readiness, while the Node control reported roughly 3.8k--6.3k requests/second.
This was not a valid language-performance conclusion because the artifact
optimization mode differed.

The same benchmark was rerun with the ReleaseFast VJ artifact, the prepared
image lane, identical request paths, one round, 30 requests, keep-alive, and
concurrency 1/4/16/64. VJ measured:

| Concurrency | VJ readiness | VJ throughput | VJ p95 |
|---:|---:|---:|---:|
| 1 | 43.8 ms | 3,242 req/s | 0.64 ms |
| 4 | 36.6 ms | 4,895 req/s | 1.77 ms |
| 16 | 36.3 ms | 4,986 req/s | 4.21 ms |
| 64 | 37.3 ms | 3,980 req/s | 7.05 ms |

The paired Node-equivalent control measured 37--48 ms readiness, 3.8k--6.3k
requests/second, and 0.55--5.52 ms p95 across the same concurrency values.
This does not close the full Node parity goal: the sample is short, uses the
prepared VJ lane, and database/error/long-run workloads remain open. It does
prove that a correctly selected ReleaseFast prepared runtime is in the same
performance class as Node for this HTTP workload. All future comparisons must
record artifact configuration and reject mixed Debug/ReleaseFast samples.

### Isolated handler matrix — 2026-09-22

The next two-round ReleaseFast prepared-image sweep isolated the three public
paths instead of averaging them into one mixed result. It used 40 requests per
round, keep-alive, and concurrency 1/4/16/64. Mean throughput was:

| Path | c1 VJ/Node | c4 VJ/Node | c16 VJ/Node | c64 VJ/Node |
|---|---:|---:|---:|---:|
| `/health` | 3,062 / 3,893 | 4,557 / 6,549 | 4,203 / 5,871 | 3,825 / 4,824 |
| `/api/posts` | 3,450 / 4,609 | 5,527 / 8,654 | 5,033 / 7,229 | 5,137 / 6,267 |
| `/api/metadata` | 3,753 / 5,294 | 5,933 / 10,605 | 5,483 / 8,828 | 4,873 / 7,923 |

Readiness remained approximately 36--42 ms for both runtimes. Therefore the
remaining gap is handler execution and request/response work, not source
compilation or startup-image restoration. `/api/metadata` is the current
worst relative path and should own the next profile: database result handling,
continuation resume, object/JSON materialization, and fixed-frame dispatch must
be measured separately before changing representation or scheduling.

### Metadata continuation-tier evidence — 2026-09-22

An additional ReleaseFast c16 profile of 40 `/api/metadata` requests enabled
the existing baseline-tier trace. It recorded 166 continuation resume
dispatches, 43 ordinary mid-tier rejections with reason
`continuation_owned_activation`, and only 5 continuation-specific mid-tier
compilations. The two application bodies on this path,
`loadPublicMetadataAsync$asyncBody` and `handleMetadataAsync$asyncBody`, were
both admitted as continuation-owned activations. Database timing did not
produce a dominant profile signal in this run.

This changes the next implementation owner: the metadata gap is primarily an
async continuation execution problem. The runtime must improve the
continuation-specific compiled resume entry and its frame handoff, while
preserving the safety rule that a suspend-capable activation cannot enter the
ordinary non-continuation optimizing ABI. The next acceptance must compare
resume dispatch count, continuation-tier execution count, rejection reasons,
and response correctness before/after the change.

### Mid-tier NOP graph support and controlled retest — 2026-09-22

The continuation compiler had a direct implementation gap: the bytecode
decoder and SSA builder treated `BC_NOP` as unsupported even though the
interpreter and baseline compiler already handled it. The fix preserves the
instruction offset and emits no SSA node, which is the correct no-state
semantics for NOP. ReleaseFast LLVM compilation passed.

The first traced retest confirmed 80/80 metadata responses and exposed the
remaining continuation admission decisions without changing the async frame
contract. Because full tier tracing writes a large event stream from the
runtime, it was not used for throughput conclusions. A separate two-round,
80-request-per-concurrency, untraced prepared-image matrix measured mean
throughput of approximately 3,533/5,899/5,932/5,454 requests per second at
concurrency 1/4/16/64, with all responses HTTP 200. The traced run and the
untraced run are intentionally recorded as different evidence classes.

The NOP fix removes one graph-builder rejection class, but it does not by
itself complete continuation optimization. The remaining high-value work is
the async suffix frame contract and the request/response representation path.

### Multi-await continuation frame guard — 2026-09-22

The feed route provided a deterministic VM correctness reproduction. It has two
sequential awaits in one async activation: metadata loading followed by the
posts query. Repeated keep-alive requests could complete the first metadata
query but fail to dispatch the second query and never submit a response. The
profile showed the sequence stopping after `db_query_url owner_after`, before
`db_i64_pair` and `reply.submit`.

The cause was an incomplete continuation contract. The runtime only tracked
whether the current resume suffix had a later suspend boundary. On a later
resume point in the same activation, that flag became false and a single-entry
continuation code path could be reused even though the activation had already
crossed another await. The VM now records that the owner function has multiple
resume boundaries and keeps all such activations on the interpreter restore
path until segmented frame maps are implemented. This is a safety correction to
the frame contract, not a retry or connection workaround.

ReleaseFast LLVM compilation passed. After the guard, feed completed five
sequential keep-alive requests at c1 and 40/40 requests at c16 with HTTP 200;
the c16 run measured approximately 4,471 requests/second, 38.5 ms readiness,
and 4.98 ms p95 latency. The profile showed every request completing both DB
awaits and a response submission.

The follow-up split the safe path further: multi-await activations continue to
reject the mid-tier single-segment cache, but a final suffix with no later
suspend boundary may use the exact baseline entry for its own resume offset.
The multi-resume regression still passed, and the feed c16 run completed 40/40
responses at approximately 4,137 requests/second with 5.52 ms p95 latency.
This recovers a compiled baseline segment without reintroducing the invalid
cross-await mid-tier reuse. Full segmented mid-tier frame maps remain the next
optimization step.

### Typed async metadata result contract — 2026-09-22

The metadata route contained a language-level representation regression: the
async repository returned `any`, the handler converted it to a dynamic object,
and every response field was read through dynamic object access. The synchronous
route already used a typed settings aggregate. The async route now returns an
explicit `PublicMetadata` struct and the handler reads typed fields directly;
the wire response object remains unchanged.

ReleaseFast compilation passed. A populated-response contract run at
concurrency 16 completed 40/40 HTTP 200 responses with all 40 response bodies
validated. The measured result was approximately 5,508 requests/second, with
41.7 ms readiness and 4.10 ms p95 latency. Two-round untraced migration-only
results were intentionally kept separate from this body-validation result;
they remain directional because the route's database and transport costs vary
with the seeded state and process warmup.

The first measurement hook for this gate is now implemented in
`src/runtime/vj_native_net.cpp` under `VJ_HTTP_PROFILE`. It records transport
poll count/time, owner checkpoint count/time, and libuv pump count/time. The
instrumentation is opt-in and compiled successfully with the ReleaseFast LLVM
configuration. It intentionally does not yet change scheduling behavior; the
next benchmark must use these counters to justify the first scheduler change.

### Baseline-disabled continuation control rerun — 2026-09-22

The earlier 80-request baseline-disabled run ended with a client-side `socket
hang up`, so it was not treated as a performance result. The control was
repeated with an explicit 30-second per-request timeout and the same prepared
ReleaseFast image, metadata workload, and concurrency 16. The repeat completed
with 80/80 HTTP 200 responses, approximately 1,778 requests/second, and a
45.6 ms readiness time. A smaller 40-request run also completed with 40/40
HTTP 200 responses.

The repeat establishes that disabling baseline tier is not, by itself, a
deterministic correctness failure. It does establish a much slower execution
path: the 80-request trace contained 326 resume dispatches, 83
`continuation_not_handled` events, five published continuation mid-tier
compilations, and 79 continuation mid-tier executions. The earlier socket
failure is therefore retained as a stability investigation item, not used as
proof of an ABI defect. The next implementation investigation remains the
continuation code-cache admission and resume-entry coverage; ordinary mid-tier
compilation must not be enabled for suspend-capable activations until its frame
map and deoptimization contract are complete.

The same 80-request c16 run with baseline enabled completed 80/80 responses at
approximately 2,165 requests/second. It produced 326 resume dispatches, 80
continuation mid-tier executions, 43 ordinary continuation-owned rejections,
and no deoptimizations. With `VJ_HTTP_PROFILE=1`, the integrated-native path
reported 15 event-loop polls, 15 owner checkpoints, 19.4 ms total poll time,
64 request-reuse hits, 17 reuse misses, and a 1.28 ms average owner-to-network
readiness gap. Reply write completion averaged 2.25 ms and reached a 6.03 ms
maximum. This shifts the immediate optimization target away from libuv pump
frequency: the continuation dispatch and response-write ownership boundary
still consumes a substantial part of the measured request latency.

The execution-mode probe added on 2026-09-22 proved that the ordinary source
benchmark enters `source-entry -> runtime-entry: integrated-native`; it does
not use the VM owner fallback for this fixture. This removes the previous
ambiguity. The remaining instrumentation issue is narrower: the integrated
native loop's phase counters are not yet emitted in the captured child report,
so the next task is to make that report observable before changing its loop.

That report path is now repaired by keeping counters local to the integrated
listener instance and printing them at loop exit. A ReleaseFast source run
with 40 requests at c16/c64 returned `40/40` HTTP 200 at approximately
`2578` and `3935` requests per second, with p95 latency of `8.51ms` and
`9.32ms`. The captured integrated-native sample reported 21 transport polls
(`11.343ms` total), 21 owner checkpoints (`0.003ms` total), and 21 libuv
pumps (`0.203ms` total). This rules out owner checkpoint draining as the
dominant cost for that sample; startup and transport scheduling remain the
next measured targets. The shutdown gate was also clean for the c16/c64 run.

### V8 and Node.js

V8 separates startup snapshot state, code cache, lazy function compilation,
baseline execution, and optimizing compilation. Its code-cache documentation
states that only functions expected to execute immediately are compiled during
top-level compilation; other functions remain lazy. A later run can deserialize
cached Ignition bytecode instead of parsing and compiling the source again.

Node's current single-executable documentation exposes two relevant deployment
modes: a startup snapshot with a deserialize-main handoff, and a code-cache
blob for the main script. These are separate mechanisms with separate validity
boundaries. VJ should preserve the same separation: an image restores immutable
runtime/compiler state, while process-local sockets, file descriptors, and
event-loop ownership are recreated after restore.

V8's snapshot architecture also distinguishes startup serialization from code
caching. This matters for VJ: mapping bytecode is not equivalent to restoring a
live heap, and restoring bytecode is not equivalent to restoring optimized
machine code.

Authoritative references:

- [V8 improved code caching](https://v8.dev/blog/improved-code-caching)
- [V8 code caching](https://v8.dev/blog/code-caching)
- [V8 snapshot architecture](https://chromium.googlesource.com/v8/v8.git/+/refs/heads/main/docs/snapshot/architecture.md)
- [V8 custom startup snapshots](https://v8.dev/blog/custom-startup-snapshots)
- [V8 explicit compile hints](https://v8.dev/blog/explicit-compile-hints)
- [Node.js single executable applications](https://github.com/nodejs/node/blob/main/doc/api/single-executable-applications.md)
- [Node.js reproducible snapshots and code-cache compatibility](https://joyeecheung.github.io/blog/2024/09/28/reproducible-nodejs-builtin-snapshots-2/)

### HotSpot and OpenJDK

OpenJDK's CDS/AppCDS provides a second important model. A shared archive is
memory-mapped in a format already understood by the VM, reducing startup work
and allowing read-only data to be shared between processes. The archive is
specific to the JDK build and is rejected when the runtime identity or relevant
launch configuration does not match. JDK 24 also documents an AOT cache that
can contain classes, heap objects, and eventually execution profiles.

The lesson for VJ is not to copy Java class loading. It is to make artifact
identity strict and to distinguish three cache classes:

1. immutable bytecode and metadata cache;
2. relocatable startup state cache;
3. profile and optimized-code cache.

They need different invalidation rules and should not be serialized as one
opaque blob.

Authoritative references:

- [OpenJDK java launcher CDS documentation](https://github.com/openjdk/jdk/blob/master/src/java.base/share/man/java.md)
- [Oracle Java 25 CDS and AppCDS](https://docs.oracle.com/en/java/javase/25/vm/class-data-sharing.html)
- [Oracle Java 25 VM guide](https://docs.oracle.com/en/java/javase/25/vm/java-virtual-machine-guide.pdf)

### WebAssembly and tiered compilation

V8's WebAssembly pipeline makes the tier boundary unusually clear: a fast
baseline compiler gets code running quickly, while hot functions are compiled
again by TurboFan. Liftoff code is cheap enough that it is generally not cached;
expensive optimized compilation is the part worth reusing. This supports a VJ
policy of keeping baseline bytecode cheap and reserving persistent native-code
cache work for measured hot functions.

Reference:

- [V8 WebAssembly compilation pipeline](https://v8.dev/docs/wasm-compilation-pipeline)
- [V8 WebAssembly code caching](https://v8.dev/blog/wasm-code-caching)

### LuaJIT

LuaJIT demonstrates a different tradeoff: a very small, highly tuned
interpreter feeds a trace compiler. The JIT is automatic, traces are retained
in a code cache, and hot-loop/hot-exit thresholds control when compilation
starts. This model is attractive for VJ's server handlers because a request
route often has a short, repeatable control-flow trace. It is not a substitute
for the fixed-frame baseline: trace recording must be able to start after the
first request without pausing the listener.

Authoritative references:

- [LuaJIT project overview](https://luajit.org/luajit.html)
- [LuaJIT runtime controls and thresholds](https://luajit.org/running.html)
- [LuaJIT JIT control API](https://luajit.org/ext_jit.html)

## What this proves about VJ

The current evidence identifies four independent cost classes. They must not be
collapsed into a single benchmark number:

| Cost class | VJ symptom | Correct owner | Required proof |
| --- | --- | --- | --- |
| Source entry | lexer, parser, semantic analysis, IR, bytecode | launcher/compiler | `vj run` cache miss trace |
| Artifact restore | mapping, validation, VM/module admission | runtime image | clean-process trace |
| First request | lazy body publication, handler frame/object creation | VM/HTTP boundary | first-request trace |
| Warm throughput | dispatch, allocation, GC, async I/O, tiering | runtime/native backend | concurrency matrix |

The recent VJBlog trace showed the first-request class, not a missing startup
image. Before the fix, mapped bodies were materialized during the first request.
After the fix, 2040 mapped bodies were prewarmed before listener entry in about
0.675 ms, and the first HTTP request completed in about 12.5 ms. This is strong
evidence for the root cause and does not yet prove overall Node competitiveness.

The current checked-in HTTP harness adds another important distinction. On the
2026-09-21 local ReleaseFast run with 40 requests and concurrency 1/4, the
public-handler VJ source lane measured about 5.67k/10.53k requests per second,
versus Node Express at about 2.72k/5.90k. The VJ native route-plan lane measured
about 6.19k/17.00k, but its first external preparation round reported about
1.08 s before the process was ready while the runtime trace itself reached its
listener in about 9 ms. That gap proves that artifact preparation is still being
charged to the `vj run` product path in at least one lane. It is now a concrete
P0 investigation item, not a reason to mix process startup and artifact-build
time into one unexplained number.

The same short run at concurrency 16/64 measured VJ source at about
11.74k/12.58k requests per second and Node Express at about 6.67k/7.29k. The
native lane measured about 13.98k/13.91k, with p95 latency below 5 ms in this
small workload. These results are directional rather than release claims: they
use one round and 80 requests, and the native build/preparation phase must be
reported separately from process startup.

## VJ redesign requirements

### Launcher contract

`vj` must remain a small dispatch binary. It may validate identity and select a
ready artifact, but it must not contain the compiler or run source semantic
analysis on an artifact hit. `vj-compiler` owns source compilation and cache
generation. `vj-server` owns restored execution.

### Artifact contract

Every artifact must carry compiler identity, runtime ABI, standard-library ABI,
target, pointer width, endianness, module graph fingerprint, and source/interface
fingerprints. Bytecode, startup state, profile data, and optimized native code
must have separate validity records.

### Request contract

The hot HTTP path must use a fixed native frame containing transport slices,
route identity, parameter spans, continuation state, and response state. Public
`Request` and `Response` objects may be materialized only when user code asks for
an operation requiring them. The default health/static path must not construct
the full object graph.

### Tiering contract

The baseline path must execute immediately from mapped bytecode. Feedback must be
collected per stable function identity and call shape. Tier-up must happen away
from the listener owner, publish atomically, and retain an OSR/deoptimization
boundary. Optimized code must be rejected when the codegen, runtime, ABI, or
target identity changes.

### I/O contract

Blocking filesystem and database operations must never run on the listener owner.
The operation must capture a relocatable continuation frame, submit work to the
appropriate worker or native async backend, and resume on the VM owner queue.
Cancellation, shutdown, error, and resource lifetime must be explicit in the
continuation contract.

## Exhaustive execution queue

The following is the implementation order. A later item is not considered
complete because an earlier item has a plausible design.

1. **Launcher and artifact path**
   - prove source miss, linked hit, prepared hit, and stale-artifact rejection;
   - record process, compiler, mapping, VM-create, and listener timestamps;
   - ensure no source-main or duplicate compilation occurs on a hit.
2. **Startup and first request**
   - prewarm authenticated mapped bodies;
   - prepublish reachable handler metadata and route identities;
   - remove request-time lazy compilation and public-object allocation from the
     fixed-frame path;
   - add a clean-process first-request gate.
3. **Baseline VM**
   - make fixed-frame handler entry the canonical server path;
   - measure bytecode dispatch, calls, branches, allocation, and GC separately;
   - establish VM/native result parity.
4. **JIT and OSR**
   - verify feedback sampling on real handlers;
   - compile hot functions asynchronously;
   - publish optimized code with deoptimization and OSR tests;
   - persist profile data separately from bytecode and validate it strictly.
5. **Async I/O**
   - audit every listener-loop syscall and database operation;
   - add continuation-frame tests for success, error, timeout, cancellation, and
     shutdown;
   - prove the listener remains responsive while I/O is pending.
6. **Memory and data representation**
   - measure request/response allocations and GC pauses;
   - use borrowed slices and arenas where ownership permits;
   - add escape/ownership evidence before introducing representation changes.
7. **Benchmark certification**
   - compare Node and VJ with identical payloads and process lifecycle;
   - test cold startup, warm startup, static, dynamic, database, and error paths;
   - run concurrency `1/4/16/64` and report p50, p95, p99, throughput, CPU,
     RSS, and startup-to-first-byte;
   - archive raw results and command lines.

## Decision

The external research is sufficient for the next redesign phase. More reading
is only justified when it answers a concrete unresolved VJ question. The next
work must therefore be evidence-producing runtime changes and a repeatable
Node/VJ benchmark, not another unbounded literature inventory.

## New implementation evidence: native-tier payload boundary

The first native-tier acceptance run exposed a concrete VJ-specific failure.
The retained IR contained `hotValue` and `managedValue`, but the LLVM payload
contained only declarations for those functions because the source compiler's
lazy-body boundary was carried directly into native payload generation. MCJIT
therefore had no function body to promote.

The corrected boundary is now explicit:

- native-tier source compilation uses an eager IR boundary so the portable
  payload contains the bodies that feedback may later promote;
- the portable payload is serialized at unoptimized IR rather than `O1`, so
  tier candidates are not erased by inlining before feedback exists;
- defined functions in the private payload receive a linkable identity;
- MCJIT resolves the function through its engine-owned `LLVMValueRef` and
  `LLVMGetPointerToGlobal`, with name lookup retained for ordinary exported
  symbols.

The current acceptance result is positive for correctness: both `hotValue` and
`managedValue` promote successfully, and the 100,000-call steady-state sample
reaches approximately 5.5--6.1 million calls per second on the local machine.
It is not yet a startup win. The same benchmark measured approximately 962 ms
for the native-tier cold source lane versus approximately 23 ms for Node. The
trace attributes that gap to rebuilding portable LLVM bitcode during every
native-tier source run. The next P0 is therefore a persistent portable-tier
cache with compiler/runtime/target identity validation; no native-tier result
is considered startup-competitive until that build cost is removed from the
source-free and warm-start paths.

The follow-up experiment moved portable LLVM generation out of the first
instruction path. Source execution now starts from the eager baseline and the
feedback worker compiles retained IR after the hot threshold; portable LLVM
input is produced for artifact publication rather than as a precondition for
execution. The same one-round local benchmark measured approximately 31 ms for
the VJ native-tier cold lane versus approximately 18 ms for Node, while
promotion remained successful and steady-state remained approximately 5.7
million calls per second. The remaining gap is artifact publication and warm
reuse, not an unavoidable JIT pause before execution.

A same-cache two-process check then confirmed the source-free path. The second
`vj run` selected the mapped startup image directly, showed no source parse,
semantic analysis, IR generation, or LLVM portable-input generation, and
reached the end of startup in approximately 49 ms on the local machine. The
first run's startup trace was approximately 143 ms because it also performed
artifact publication and native promotion work. This confirms that the image
hit is real, but it also identifies the next optimization boundary: reduce
first-run publication cost and bring the eager native-tier cold lane closer to
the ordinary lazy baseline.

The one-round HTTP shape workload was extended to concurrency 16 and 64 with
80 requests. The VJ source lane measured approximately 15.3k and 12.9k
requests per second, versus Node Express at approximately 7.9k and 7.1k.
Source process-ready remained approximately 77--81 ms for VJ and 53--60 ms for
Node. VJ source p95 latency was approximately 3.3 ms and 5.2 ms, versus Node
approximately 6.1 ms and 10.0 ms. These are directional one-round samples,
but they show no concurrency collapse in the current fixed-frame/source lane.

The database-backed VJBlog API exposed a separate fixed-frame correctness
defect. With the default integrated route plan, repeated `/api/metadata`
requests failed with `socket hang up` after the first successful request. The
database trace showed balanced acquire/release counts for every completed
query, so the failure was not connection-pool exhaustion. Running the same
source workload with `VJ_NATIVE_ROUTE_PLAN=0` completed four sequential
metadata requests successfully. This is diagnostic evidence only: disabling
the route plan is not an acceptable fix because it removes the target fast
path. The remaining root-cause boundary is
`fixed-frame async handler -> VM task owner queue -> Promise settlement ->
response sink commit -> connection reuse`.

The owning VM defect was then reproduced with frame diagnostics: after an
async continuation resumed, a direct Response value saw no active response
sink (`active_res=0`, `task_sink=0`) and failed with `Cannot get field from
non-object`. The VM task record already retained the response sink, but the VM
task executor did not reinstall its response capability scope when executing
or resuming a task. The fix adds the same owner-local response-sink scope used
by native tasks to both VM task execution and VM await resumption. ReleaseFast
build passed, and the fixed-frame source VJBlog database workload completed
12/12 metadata requests with HTTP 200 at concurrency 1 and 4, with keep-alive
enabled. This closes the previously observed fixed-frame correctness failure;
broader concurrency and latency comparisons remain outstanding.

The repaired fixed-frame database path also completed 80/80 requests at both
concurrency 16 and 64 with keep-alive enabled. The one-round source samples
measured approximately 923 and 891 requests per second, with all responses
HTTP 200. These are correctness and shape samples rather than final
statistical benchmarks; p95 latency was approximately 81.5 ms and 88.7 ms,
and source process-ready time was approximately 372 ms and 337 ms.

The non-database `/health` control path also completed 80/80 HTTP 200 at
concurrency 16 and 64. VJ measured approximately 3,955 and 2,388 requests
per second, with p95 latency of 6.2 ms and 29.7 ms. The Node equivalent
measured approximately 5,128 and 5,963 requests per second, with p95 latency
of 6.1 ms and 11.9 ms. This exposes a remaining high-concurrency VJ listener
or scheduler bottleneck: correctness is stable, but the VJ source lane still
falls behind Node at concurrency 64 and its source-ready time is much higher.

### Cold-start phase attribution — 2026-09-22

The VJBlog source-cache run's startup trace separates process setup from
application lifetime. Excluding the long-lived `vm.execute.end` interval, the
largest compiler-owned phases were approximately 90.9 ms of semantic analysis,
76.7 ms of source interface preparation, 21.1 ms of dependency initialization,
20.0 ms of aggregate filtering, and 13.6 ms of semantic-pack loading and
publication. The source lane still reached readiness in approximately
438--470 ms because application top-level initialization and the compiler
boundary are also included in the process lifecycle.

This rules out a single-loop micro-optimization as the cold-start solution.
The next redesign must move semantic/interface work into a dependency-keyed
prepared artifact and ensure that top-level application state is restored from
the image without re-entering source-owned initialization. The prepared-image
experiment already reaches approximately 41 ms, so the implementation target
is to make that artifact the default valid warm product and reduce the first
source-to-artifact publication cost independently.

### Native first-response transport attribution — 2026-09-22

A one-request, one-round HTTP probe was instrumented with process identifiers,
request phases, and the native HTTP transport profile. The native integrated
listener reported approximately 4--10 ms to listener readiness. Its first
request phases were approximately 25.7 ms for dispatch entry, 26.2 ms for
response commit, 26.3 ms for handler return, and 26.3 ms for first-request
completion. The native handler and response commit therefore completed before
the benchmark observed the readiness response at approximately 401--1,025 ms
in the affected samples.

The transport profile independently reported approximately 0.04--0.09 ms per
completed write and approximately 0.2 ms for the managed dispatch path. The
owner transport poll showed a maximum ready-work gap of approximately 60--74
ms in the same samples. This evidence does not support attributing the full
readiness delay to JIT compilation, handler execution, response materialization,
or response serialization. The remaining investigation must compare the
transport write completion timestamp with the client socket receive timestamp,
audit the readiness probe's connection and agent lifecycle, and inspect
owner-loop blocking transitions after a response has been submitted.

This is an attribution result, not a performance acceptance result. The
benchmark harness and native transport boundary remain unclosed until the same
request carries a monotonic request identifier through callback entry, write
submission, write completion, kernel send, and client response completion.

A separately spawned copy of the same generated native executable, queried by
an independent Node HTTP client with the same integrated environment, returned
the first `/health` response in approximately 7.6 ms after the client began
its retry loop. Its transport profile showed approximately 0.08 ms from write
submission to completion and approximately 0.2--0.3 ms between owner ready
events. This result proves that the generated executable and the native HTTP
path can serve the first response quickly; the 401--1,025 ms benchmark samples
are therefore not a universal native-runtime lower bound. They require a
reproduction that preserves the exact benchmark launch sequence, port lane,
readiness agent, and child lifecycle before any runtime redesign is justified.

### Cross-runtime design implications — 2026-09-22

The primary-source comparison makes the required VJ split explicit:

* V8 startup snapshots restore an already initialized heap, while V8 code
  caches independently avoid parsing and compiling a script. Node's current
  snapshot documentation also distinguishes build-time initialization from the
  deserialize-time main function. VJ's prepared image must preserve the same
  distinction: immutable runtime/module state belongs in the image, while
  process-specific handles, ports, and user entry effects belong in the
  deserialize entry.
* V8's code-cache sanity checks include source and build identity. VJ's
  compiler/source/module/metadata closure must remain part of the artifact key;
  accepting an image solely because its file exists would reproduce the class
  of cache corruption that V8 explicitly rejects.
* Sparkplug demonstrates that a fast baseline tier is valuable before an
  optimizing compiler finishes, and that low-cost OSR can remove interpreter
  dispatch without waiting for the highest optimization tier. VJ should make
  baseline execution the guaranteed first tier, use feedback-driven promotion
  for real handler loops, and treat OSR as an independently measurable feature
  rather than a label on an unused compiler path.
* .NET's documented model combines ReadyToRun or quick tier-0 code with
  background optimizing tier-1 compilation and dynamic PGO. The VJ analogue
  is a prepared bytecode/native baseline artifact plus background native
  promotion, with deoptimization and feedback ownership explicit at the
  handler entry boundary.

These sources do not justify copying V8 or .NET wholesale. They establish four
non-negotiable VJ product requirements: source-free warm startup, validated
artifact identity, immediately executable baseline code, and asynchronous
feedback-driven optimization. The current VJ work has evidence for the first
two in selected paths and partial evidence for the third; the fourth remains
unproven until a real handler shows a feedback sample, promotion, OSR or a
measurable replacement, and stable post-promotion throughput.

### Real-handler tier-up audit — 2026-09-22

A 1,300-request `/health` run with the native-tier and baseline-tier trace
files enabled provides the first direct audit of a real Express handler. The
handler reached the native-tier threshold at 1,000 invocations, but native
promotion was rejected with `managed_parameter_type` because the public
`Request` and `Response` signature is not an admitted scalar native ABI.

The baseline/mid-tier trace independently recorded `health` at 1,024
executions with `mid_tier_executions=0` and `osr_executions=0`. Its mid-tier
attempt was rejected as `feedback_unstable`; the relevant object feedback site
reported 1,024 observations and 1,024 misses. This is a concrete explanation
for the missing JIT advantage: the current tiering machinery observes the
managed aggregate boundary, cannot promote the public handler signature, and
then cannot specialize the repeated object access site.

The correct fix is not to lower the threshold or suppress the rejection. The
handler must be admitted through the borrowed HTTP frame ABI already used by
the native route path, and the frame's stable request/response field metadata
must feed the same feedback and guard machinery used by the mid-tier compiler.
The resulting promotion must prove a real replacement or OSR execution and
must retain a deoptimization path when the frame shape or callable target
changes.

### VM frame-tier redesign contract — 2026-09-22

The VM path requires a separate tier contract from the native executable
sidecar. The existing `vj_vm_invoke_http_frame_entry_discard_impl` is only a
capability bridge: it creates VM values for the source-level `Request` and
`Response` parameters and then invokes the ordinary two-argument handler tier.
That bridge cannot make the ordinary aggregate signature a native frame ABI.

The replacement contract is:

1. The compiler authenticates a synchronous two-parameter `Request, Response`
   handler and emits a frame-entry descriptor containing the function identity,
   request-shape identity, response-sink capability requirements, and the
   lowering map for every supported request/response operation.
2. The VM owns a `VjHttpFrameTierEntry` alongside the ordinary baseline entry.
   Its call signature is logically `(VjHttpRequestFrame*, VjHttpResponseSink*)`,
   even when its machine code uses the VM's internal activation convention.
   It must not construct public aggregate values on the fast path.
3. Request field operations lower to frame accessors with shape/version guards.
   Response operations lower to sink operations with the active capability
   scope. Unsupported operations reject the frame tier at compile time and
   retain the canonical managed entry.
4. Feedback is recorded against frame field IDs and sink operations, not
   against the transient boxed aggregate values used by the compatibility
   bridge. A stable frame shape must therefore produce hits rather than the
   current all-miss object site.
5. Publication is owner-thread-only. A background compiler may build a
   candidate, but the owner validates function identity, frame shape version,
   module generation, and sink ABI before installing it. A mismatch
   deoptimizes to the ordinary baseline entry without re-parsing source.
6. OSR is admitted only at a verified loop backedge whose live values have a
   frame-tier representation. The first acceptance test is a real handler
   with `mid_tier_executions > 0`; the stronger test requires
   `osr_executions > 0`, zero correctness regressions, and a stable throughput
   improvement against the existing frame baseline.

This contract deliberately does not reinterpret the existing aggregate native
tier as a frame tier. That would pass the wrong ABI through a type check and
would make deoptimization and response-sink lifetime unsound. The first code
implementation must therefore add the descriptor and entry ownership in the
VM/compiler boundary, then route one synchronous handler through it before
expanding coverage to middleware, async continuations, and database handlers.

### Correction: VM frame recognition versus frame-tier promotion — 2026-09-22

The VM already recognizes the integer-tagged request and response capabilities:
`vm_http_direct_request_value` and `vj_vm_is_http_frame_value_impl` preserve the
frame identity, and the mid-tier compiler contains HTTP-frame field operations.
The missing capability is narrower and more important: those recognized frame
values are still passed through the ordinary aggregate `VjFunction` tier, so
the native promotion gate rejects the handler signature before a frame-native
entry can be selected. In addition, a handler such as `health` contains a
dynamic JSON object construction/set path; its frame access can be recognized
without making the entire function optimizable.

A minimal control handler was then tested for 1,200 requests:

```vj
func health(req: Request, res: Response) -> void {
    let _ = req.path;
    let _ = sendText(res, "ok");
}
```

Removing JSON object creation did not change the tier outcome. Native
promotion still rejected `health` as `managed_parameter_type`, and the
mid-tier still rejected it as `feedback_unstable` with 1,024 observations and
1,024 misses; `mid_tier_executions` and `osr_executions` remained zero. The
failure is therefore not caused by JSON construction alone.

The remaining boundary is the frame capability across helper calls. The entry
value is recognized as a frame token, but the ordinary `health -> sendText`
call is not currently retained as a frame-specialized call edge. At the helper
boundary, the optimizer observes the managed response field path again and
loses the frame-specific representation. The next owner to inspect is the
frame-preserving call classifier and its propagation through response helpers;
fixing only JSON shape feedback would leave this minimal control failing.

The implementation order is therefore revised. First add a frame-specific
promotion/entry selection that can compile the already-recognized frame values
without applying the ordinary aggregate ABI gate. Then split the function at
unsupported dynamic object operations or retain a guarded managed call for
those operations, instead of rejecting the whole frame handler. The split must
preserve the response capability and deoptimization state. Only after that
entry works should JSON object shape specialization be attempted; otherwise a
JSON feedback fix would still leave the top-level handler unable to promote.

### VM frame-tier vertical slice — implementation order

The first implementation slice is limited to one synchronous handler and one
terminal helper:

1. Add a VM-owned frame-entry descriptor beside `VjVmHandlerEntry`, retaining
   authenticated handler identity, Request/Response parameter positions,
   request shape ID, and terminal-effect metadata.
2. Populate it from the trusted IR call-effect metadata already used by the
   LLVM classifier; do not duplicate function-name or stdlib-path heuristics.
3. Propagate the descriptor through `health -> sendText`, preserving the
   response capability as a frame argument and recording the terminal sink
   effect.
4. Add a frame-specific tier invocation entry whose admission uses the
   frame/sink ABI rather than `native_tier_scalar_safety_failure`.
5. Keep guarded managed calls for unsupported helper operations. A failed guard
   must deopt to baseline while retaining the active response capability.
6. Verify this slice with the static handler fixture before expanding to JSON,
   async handlers, middleware, or database routes.

The acceptance gate is concrete: 1,200 requests remain HTTP-correct; the
top-level handler has no `managed_parameter_type` rejection; at least one
`mid_tier_executions` record is nonzero; and unsupported helpers show an
explicit guarded fallback rather than silent aggregate rematerialization.

## Cross-runtime primary-source expansion — 2026-09-22

This section records a second evidence pass focused on implementation
mechanisms rather than language marketing. The sources are official runtime
documentation, official runtime engineering articles, or primary source
repositories. The purpose is to translate each mechanism into a VJ engineering
requirement.

### V8: startup and tiering are separate products

V8's published execution model is deliberately multi-tiered. Ignition first
executes bytecode and collects runtime behavior; Sparkplug quickly compiles
bytecode to machine code without attempting expensive optimization; Maglev is a
fast SSA-based optimizing tier between Sparkplug and TurboFan; TurboFan remains
the peak-optimization tier. Sparkplug is useful specifically because short-lived
programs often finish before a heavyweight optimizing compiler can pay for
itself. Maglev uses feedback and attaches interpreter frame state so speculative
code can deoptimize back to the interpreter. See the primary descriptions in
the [Sparkplug article](https://v8.dev/blog/sparkplug) and
[Maglev article](https://v8.dev/blog/maglev).

The direct VJ implication is that a single aggregate native-tier admission gate
is insufficient. VJ needs a cheap baseline that accepts ordinary handlers, a
frame-compatible optimizing tier, and a separate peak tier. Each tier must
share a frame/state contract and a tested deoptimization path. A counter that
only records invocations is not a tiering system if the handler is rejected
before baseline or mid-tier execution.

V8 also treats startup caching as a first-class mechanism. Its custom startup
snapshot deserializes an already initialized heap, reducing context creation
from tens of milliseconds to low single-digit milliseconds in the documented
example ([custom startup snapshots](https://v8.dev/blog/custom-startup-snapshots)).
Its serialized code cache avoids repeating parse and compilation work; the
documented cache path distinguishes cold, warm, and hot loads
([improved code caching](https://v8.dev/blog/improved-code-caching),
[code caching for developers](https://v8.dev/blog/code-caching-for-devs)).

VJ must therefore distinguish three artifacts instead of one ambiguous cache:

1. a runtime/startup image containing initialized runtime state;
2. a source-fingerprint-validated bytecode and metadata image; and
3. optional profile/native artifacts whose ABI and runtime identity are
   validated independently.

The image must be loadable without reopening `source-main`, while invalidation
must be based on all semantic/compiler/runtime inputs rather than only the root
source timestamp.

V8's current direction is also relevant to compiler design. Its public account
of moving from Sea-of-Nodes toward CFG-based Turboshaft explains that an IR is
not valuable merely because it is sophisticated; compile latency, cache
behavior, and maintainability are part of the optimization objective
([leaving the Sea of Nodes](https://v8.dev/blog/leaving-the-sea-of-nodes)). VJ
should prefer a small, cache-friendly frame-aware IR for fast tiers and reserve
expensive whole-program optimization for code that has demonstrated value.

### JVM: startup archives and tiered compilation complement each other

The JDK's Class Data Sharing maps a prebuilt archive of class metadata into new
VM processes. Oracle documents that a default CDS archive is packaged with the
JDK and enabled by default, reducing both startup time and memory by avoiding
reloading and reconstructing shared class data ([Class Data Sharing](https://docs.oracle.com/en/java/javase/17/vm/class-data-sharing.html)).
This is not a replacement for JIT compilation; it removes repeated runtime
initialization so the JIT can spend its budget on application behavior.

The VJ analogue is a memory-mappable, versioned runtime image for immutable
stdlib/module state. It should not contain mutable process state, file handles,
request objects, or pointers whose addresses are process-specific. Those must
be relocated or recreated through explicit image fixups.

### .NET: quick code, precompiled code, and dynamic PGO form one ladder

Microsoft documents a tiered model in which a quick first tier or ReadyToRun
precompiled code serves startup, while an optimizing tier runs later. Dynamic
PGO gathers behavior in the lower tier and feeds the optimizing tier
([.NET compilation configuration](https://learn.microsoft.com/en-us/dotnet/core/runtime-config/compilation)).
ReadyToRun and tiered compilation are therefore complementary, not competing
choices. Native AOT is a separate deployment mode that removes runtime JIT and
is explicitly targeted at workloads where publish-time compilation is
acceptable ([Native AOT deployment](https://learn.microsoft.com/en-us/dotnet/core/deploying/native-aot)).

For VJ this yields two product modes with different contracts:

- `vj run`: load validated bytecode/image immediately, execute a fast baseline,
  collect profile data, and optimize asynchronously;
- `vj build` or publish mode: emit a self-contained native artifact with a
  stronger static ABI contract and no source compilation at process startup.

Trying to make `vj run` synchronously perform the work of publish-time native
compilation is the wrong tradeoff. Conversely, calling a bytecode path
"native" without proving its ABI does not provide the ReadyToRun guarantee.

### Rust: incremental compilation is a dependency graph, not a timestamp cache

Rust's compiler is organized around queries and a dependency graph. The
incremental compiler persists query results and reuses results whose dependency
nodes remain valid; the compiler documentation describes the red-green
algorithm, cache promotion, and the fact that backend work products need their
own validity tracking ([incremental compilation](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation.html),
[incremental compilation in detail](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation-in-detail.html)).
Cargo separately maintains build artifacts and dependency information
([Cargo build cache](https://doc.rust-lang.org/cargo/reference/build-cache.html)).

The VJ implication is that source-main avoidance requires a dependency graph
for modules, compiler configuration, grammar/stdlib ABI, and runtime image
version. A root-file hash alone cannot prove that a cached semantic result,
bytecode body, frame contract, or native code artifact is valid. VJ needs
explicit artifact classes and dependency edges, with atomic publication of a
complete valid cache generation.

### Deno: an embedding runtime demonstrates the full startup split

Deno's current runtime source exposes both a V8 startup snapshot and V8 code
cache, while retaining residual lazy-loaded sources for code not included in the
snapshot ([Deno worker runtime source](https://github.com/denoland/deno/blob/main/runtime/worker.rs)).
Its design discussion describes separate runtime and compiler snapshots and a
cache for transpiled modules ([Deno TypeScript compiler discussion](https://github.com/denoland/deno/issues/5432)).
This is important because it demonstrates that snapshotting does not mean
"put every user source into one immutable blob". A runtime snapshot, compiler
cache, module cache, and lazy source path can coexist with explicit boundaries.

VJ should adopt the same separation: snapshot the stable runtime and standard
library substrate; cache compiled user modules by dependency fingerprint; keep
rarely used modules lazy; and never make a cold `vj run` pay for a full
compiler/bootstrap path when a valid artifact already exists.

### Evidence status and remaining gaps

This pass materially strengthens the architecture decision, but it does not
yet prove that VJ can meet the Node.js startup target. The remaining evidence
must come from VJ itself:

- a phase-by-phase cold/warm/hot startup trace with one clock source;
- a bytecode/image cache hit and invalidation matrix;
- a real handler that reaches VJ baseline, frame mid-tier, and deoptimization;
- independent HTTP client measurements separated from server readiness;
- equivalent Node, Java, .NET, Go, Rust, Deno, and Bun workload runs;
- memory-map, relocation, and ABI validation tests for the startup image.

Until those artifacts exist, external research is sufficient to choose the
architecture and reject the current assumptions, but not sufficient to claim
completion or superiority. The next implementation gate is the smallest
vertical slice that preserves an authenticated frame contract from compiler
metadata through bytecode loading, VM handler entry, helper calls, and a
frame-aware baseline/mid-tier transition.

## VJ source-level evidence after the external comparison — 2026-09-22

The source audit now identifies the exact current boundary rather than only a
general missing feature.

`BCFuncDef` already carries serialized parameter call constraints, and the
bytecode serializer already writes and reads a per-function contract record.
The record includes an owner identity, parameter count, and stable runtime
type kinds. `IRFunction` and `IRInstruction` already carry function effects,
including HTTP request and response effects. The semantic resolver authenticates
the Express standard-library export by resolved module path, and the LLVM
backend already follows authenticated frame-preserving helper calls.

However, the bytecode emitter currently uses those effects to build ordinary
call constraints only. It does not emit a serialized per-function HTTP frame
entry descriptor. The VM's `VjFunction` consequently has native, baseline, and
mid-tier pointers but no authenticated Request/Response parameter positions or
terminal-effect contract. `VjVmHandlerEntry` stores only the VM, closure, and
ordinary `VjBaselineChildPlan`. Handler preparation therefore enters the
aggregate ABI path, where the real handler is rejected as
`managed_parameter_type` before a frame-specific tier can run.

This proves the current failure is a representation/ownership omission, not
the absence of a JIT compiler. The shortest root-cause repair is a versioned
frame contract in the existing function-table record, populated from IR effect
metadata, copied through linking and cloning, validated on deserialization, and
consumed by a VM-owned frame entry. It must not be inferred from function
names, arity, or a public module path at runtime.

The implementation must also preserve the contract through helper edges. The
existing LLVM classifier is evidence that this analysis exists in one backend,
but `vj run` consumes bytecode and VM metadata, not the LLVM-side sidecar.
Therefore the classifier must move to a shared IR-level contract producer, or
the bytecode emitter must consume the same authenticated effect graph. Copying
the LLVM predicate into VM code would create two authorities and eventually
reintroduce the mismatch.

The first code slice is now unambiguous:

1. Define a compact, versioned `BCHttpFrameContract` with Request/Response
   positions, frame shape identity, request-read mask, response-terminal mask,
   and helper-preservation identity.
2. Serialize it beside the existing call contract with strict validation and a
   feature/version bit; old artifacts must remain ordinary aggregate handlers.
3. Emit it from shared IR effect/type information only when the full frame
   contract is authenticated.
4. Preserve it in linker aliases, module clones, and lazy-body materialization.
5. Extend `VjVmHandlerEntry` and baseline invocation to accept the frame
   contract without materializing public Request/Response objects.
6. Add one deoptimization/guard path for an unsupported helper instead of
   rejecting the whole handler.

The acceptance evidence is not a compile-only check: a 1,200-request static
handler must remain correct, the previous `managed_parameter_type` rejection
must disappear, at least one frame-aware baseline or mid-tier execution must be
observed, and a forced guard failure must recover through the ordinary VM path.

### First frame-contract execution result — 2026-09-22

The first implementation slice was rebuilt with ReleaseFast and LLVM. The
build completed with `76/76` steps successful. The existing artifact-selection
check then passed, including linked-image publication, source/compiler
fingerprint invalidation, deserialization, and source fallback.

The real static handler fixture was executed with the native-tier controller
enabled and served 1,200 independent HTTP requests. All 1,200 responses were
correct. The native promotion trace contained no `health` rejection and no
`managed_parameter_type` rejection for the top-level handler; only ordinary
Express helper functions without retained IR were rejected by the separate
aggregate native promotion controller.

The baseline trace proves that `health` was compiled and executed through the
planned baseline entry. The same run also recorded `mid_tier_executions=1023`
for the `sendText` path, proving that the VM still performs tier-up for a
frame-related helper rather than remaining entirely in the interpreter.

This is a real improvement, but not completion. Several deeper response
helpers still report `feedback_unstable` with repeated field misses. The next
root-cause slice is to make authenticated response-frame field accesses use the
frame field contract in feedback collection and mid-tier graph construction;
silently treating those misses as generic managed objects would preserve the
old performance cliff.

### Single-capability helper feedback result — 2026-09-22

The next slice extended the contract from a top-level Request/Response pair to
an authenticated single capability. Helpers that receive only `Response` (or
only `Request`) now retain a versioned frame contract. Runtime feedback treats
the capability token as a stable frame shape instead of an invalid ordinary
object shape; actual reads remain guarded by the HTTP frame accessor.

After rebuilding ReleaseFast + LLVM, the same fixture served 1,200 successful
requests with the native-tier controller enabled. No top-level `health`
promotion rejection was recorded. The baseline trace reported the following
final counters:

- `health`: `mid_tier_executions=896`, `executions=1024`;
- `response.vj::sendText`: `mid_tier_executions=1023`;
- `responseCore.vj::sendText`: `mid_tier_executions=1023`;
- `responseCore.vj::sendResponse`: `mid_tier_executions=1023`;
- `responseCore.vj::responseIsHeadRequest`: no `feedback_unstable`
  rejection in the selected terminal events.

This closes the previously observed response-frame feedback cliff for the
static text path. It does not yet prove JSON, database, async, or cold-start
parity; those remain separate acceptance lanes.

### JSON handler execution result — 2026-09-22

The JSON benchmark server was then run through the same VM/native-tier path.
Three real routes were exercised 400 times each (1,200 total responses):

- `/health` returned `{"status":"ok"}` 400/400 times;
- `/api/items/7` returned `{"id":"7","status":"ok"}` 400/400 times;
- `POST /api/echo` returned `{"echo":"vj","status":"ok"}` 400/400 times.

The baseline trace showed the user handlers progressing through the mid-tier
without a selected `feedback_unstable` rejection: `health`, `item`, and `echo`
each reached `mid_tier_executions=128` in the final sampled window. This proves
that dynamic JSON construction and request parameter/body reads do not force the
top-level handler back to the old aggregate-only path for this workload.

The result is still a workload-specific execution proof. Database routes,
async suspension/resumption, cold startup, warm startup, and Node comparison
remain open acceptance gates.

### Unified Node/VJ HTTP benchmark result — 2026-09-22

The maintained benchmark was run with 400 requests per round, two rounds per
concurrency, and concurrency levels 1, 4, 16, and 64. The workload was the
Express-shaped JSON server with a separate Node and VJ raw-frame control lane.
The important result is that VJ source execution is not universally slower than
Node in this workload; the source VM lane exceeded Node Express throughput at
all four tested concurrency levels. The current numbers were:

| Concurrency | Node Express req/s | VJ source req/s | VJ native req/s |
|---:|---:|---:|---:|
| 1 | 9,026 | 11,978 | 10,859 |
| 4 | 20,662 | 36,363 | 25,240 |
| 16 | 19,629 | 37,654 | 25,974 |
| 64 | 18,053 | 38,245 | 23,366 |

VJ source application readiness averaged about 83 ms, compared with about 87
ms for Node Express. The native lane reached about 28 ms readiness in the
multi-concurrency rounds, but its throughput declined relative to the source
VM lane as concurrency increased. This is evidence of a native transport or
ownership bottleneck, not evidence that the VJ language execution tier is
intrinsically slower. The raw-frame control lane remained faster than the
full Express-shaped lane, so the next investigation must isolate native
listener scheduling, response ownership, and per-request synchronization.

These figures are one machine/workload sample and are not a universal Node
benchmark claim. They do establish the next root-cause target: preserve the
fast source-VM frame path while removing the native lane's concurrency
regression, then repeat the same matrix for cold process startup, warm image
startup, database, and async workloads.

### Native generic-versus-route-plan audit — 2026-09-22

The previous matrix was not a valid product-default comparison: the benchmark
explicitly set `VJ_NATIVE_ROUTE_PLAN=0`, forcing the generated native listener
through the generic aggregate-handler fallback. A focused 300-request,
single-round audit at concurrency 1, 16, and 64 compared that fallback with the
immutable route/frame plan on the same machine and build.

| Concurrency | Generic native req/s | Route-plan native req/s | Node Express req/s |
|---:|---:|---:|---:|
| 1 | 9,815 | 13,607 | 5,560 |
| 16 | 24,876 | 46,312 | 10,758 |
| 64 | 20,926 | 41,107 | 13,474 |

With the generic fallback, the profile recorded 301 dynamic-boundary entries
and 301 managed value materializations for 301 responses. With the route plan,
the request path uses the authenticated frame entry and avoids that aggregate
materialization boundary. The result changes the diagnosis: the observed
native concurrency regression was substantially caused by measuring the wrong
execution path, although response transport and startup still require their
own acceptance tests.

The maintained benchmark now defaults to the product route-plan setting and
requires an explicit `BENCHMARK_NATIVE_ROUTE_PLAN=0` to measure the generic
fallback. The route-plan first-run readiness outlier (about 0.93 s in one
round) is a separate startup-cache/build-admission issue and must not be hidden
by averaging it into request throughput.
### First-readiness outlier reproduction — 2026-09-22

A three-round, concurrency-one reproduction separated the first readiness
request from subsequent request latency. In the first native route-plan round,
the benchmark's successful readiness response was delayed to about 1,014 ms,
while the runtime trace recorded `native.listener.ready` at 5.2 ms,
`application.dispatcher.ready` at 5.3 ms, and the first request commit at
12.1 ms. Its measured first successful request latency was 0.62 ms. Rounds
two and three reported readiness at about 28.2 ms and first-request latency
below 0.5 ms.

This rules out route-plan compilation as the source of the one-second sample.
It identifies a connection-acquisition/readiness-harness anomaly (the retry
loop did not obtain a successful client connection until the later sample),
while the runtime itself was already listening and committing requests within
the first 20 ms. The benchmark must report both runtime listener readiness and
client-observed readiness, and must not use the outlier as VJ language startup
time. A separate macOS socket/port lifecycle audit remains before treating the
benchmark harness as final.

### Direct `vj run` artifact-path audit — 2026-09-22

The command-level path was tested directly with `examples/demos/hello.vj`.
With `VJ_RUN_CACHE=0` and auto-image publication disabled, the trace included
`source.parse`, `semantic.analysis`, `ir.generate`, and `bytecode.generate`,
and the measured VJ runtime was 1.50 ms (the process wall clock was about
20 ms). The first cache-enabled run followed the same source compilation path
and published a linked image. The next run selected the linked image without
source parsing or semantic analysis; its trace began with
`startup.image.prepared.mmap` and completed VM execution in about 2.4 ms.

One first linked-image process showed a 0.96 s wall-clock sample while its
process trace completed in 2.4 ms; an immediate repeat completed in about
10 ms. This is another process-launch/platform outlier, not hidden compiler
work: the trace proves source-main and semantic analysis were skipped. The
remaining startup work is therefore to eliminate or explain the platform
outlier and to repeat this audit with a server workload, not to reintroduce
source compilation into the hot command path.

### Direct HTTP `vj run` artifact-path audit — 2026-09-22

The same command-level audit was repeated with
`benchmarks/http/vjExpressBenchmarkServer.vj` and a real `/health` request.
The source control was forced to disable adjacent-artifact selection; the
following two runs used the automatically published image:

| Run | Process wall time | First HTTP response | Trace evidence |
|---|---:|---:|---|
| source control | 94.8 ms | 2.09 ms | `source.parse`, `semantic.analysis`, `bytecode.generate` |
| prepared image warm 1 | 47.8 ms | 2.40 ms | `startup.image.prepared.mmap` only |
| prepared image warm 2 | 45.5 ms | 2.16 ms | `startup.image.prepared.mmap` only |

All three responses were HTTP 200 with `{"status":"ok"}`. This is stronger
than the hello fixture: a real HTTP listener starts and serves successfully,
while warm `vj run` skips source compilation entirely. The remaining roughly
45 ms process wall time is runtime/listener startup and must be compared with
Node using the same server and readiness definition; it is not semantic
analysis or repeated bytecode compilation.

### Startup-image owner deduplication — 2026-09-22

The first complete VJBlog source-to-image publication reproduced a linker
failure with the concrete identity
`/Users/linkworld01/lab/vj/vjblog/config/app.vj::isTruthyFlag`. The same source
module had been admitted once from the semantic-graph cache walk and again as
an independently allocated lazy-provider module. Pointer-based de-duplication
could not recognize that these were the same canonical owner.

The linker admission boundary now de-duplicates executed lazy modules by
canonical source identity and, for legacy artifacts without `source_file`, by
canonical function identity. This is an ownership correction, not a fallback:
the authenticated per-module artifact remains the single executable owner.
ReleaseFast reproduction then linked 52 modules and 2,763 functions without a
duplicate-identity error. A subsequent ordinary `vj run vjblog/api.vj` selected
the published startup image directly and emitted no parse, semantic-analysis,
IR, or bytecode phase. The source run still needs full HTTP and invalidation
acceptance, but the publication blocker is closed for this reproduction.

### Prepared VJBlog versus Node-equivalent baseline — 2026-09-22

The ReleaseFast prepared-image lane was rerun against the repository's
Node-equivalent VJBlog server with ten requests at concurrency 1, 16, and 64.
All responses were HTTP 200.

| Concurrency | VJ prepared readiness | VJ throughput | VJ p95 | Node readiness | Node throughput | Node p95 |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 37.6 ms | 1,948 req/s | 0.99 ms | 44.8 ms | 2,360 req/s | 0.89 ms |
| 16 | 34.5 ms | 3,030 req/s | 3.08 ms | 57.0 ms | 3,690 req/s | 2.46 ms |
| 64 | 33.0 ms | 2,953 req/s | 3.22 ms | 40.1 ms | 3,715 req/s | 2.49 ms |

This baseline changes the priority order. Prepared startup is already faster
than the Node control in this sample; the remaining gap is in the real VJBlog
request path under concurrency, not source parsing or repeated compilation.
The next audit must attribute handler dispatch, database await/resume, response
frame construction, and transport write time separately before changing the
runtime architecture.

### Isolated health-path stress result — 2026-09-22

To remove route and database-workload mixing, the prepared VJBlog image and
the Node-equivalent server were run with 100 `/health` requests at concurrency
64. VJ completed all 100 responses with HTTP 200 at 5,702 req/s and p95
latency 15.91 ms. Node completed all 100 responses with HTTP 200 at 6,746
req/s and p95 latency 12.20 ms. The remaining gap is approximately 15.5%.

The standalone native lane was also tested with the same workload, but it
returned HTTP 500 on request 63 even though its response reported a healthy
database and schema. That lane is therefore currently a correctness failure,
not a valid performance control. It must be fixed before native results are
used to guide further optimization.

### Current Node/V8 compile-cache and lazy-deserialization evidence — 2026-09-22

The current primary-source comparison was refreshed against Node.js v26.9.0,
Node's module documentation, and the V8 main branch. Node's module compile
cache persists compiled CommonJS and ECMAScript-module results on disk and
reuses them when the module contents and runtime cache identity still match.
Node also exposes a read-only cache mode for processes that must never publish
new cache entries. This is the closest current Node analogue to the VJ
prepared-startup lane.

V8's current build configuration keeps lazy source positions enabled, while
the V8 embedding path separates source compilation from later materialization.
The practical design lesson is not to make every `node file.js` invocation
ahead-of-time native compilation: it is to make source identity, cache
versioning, lazy materialization, and invalidation explicit, then keep the
common process path on the smallest reusable representation.

VJ implications:

1. `vj run` needs a first-class immutable read-only startup-cache mode, with
   source/module graph identity, compiler/runtime ABI version, target triple,
   and dependency fingerprints in the cache header.
2. Cache publication must be a build/prewarm operation. A request-serving or
   ordinary prepared-image process must never compile the source graph merely
   because it cannot publish a new cache entry synchronously.
3. The current lazy-body table should remain lazy after image restore; only
   the entry and its authenticated initialization closure should be restored.
4. Native tier input and startup image payloads must remain separate cache
   layers. A valid bytecode/startup image must not imply that native machine
   code is portable across compiler ABI or host changes.

Primary sources:

- Node.js v26.9.0 module compile-cache documentation:
  https://nodejs.org/api/module.html#module-compile-cache
- Node.js v26.9.0 environment variables and read-only compile cache:
  https://nodejs.org/dist/latest/docs/api/all.html#node_compile_cache_dir
- V8 main build configuration and lazy-source-position control:
  https://github.com/v8/v8/blob/main/BUILD.gn
- V8 official repository and embedding boundary:
  https://github.com/v8/v8

### Cross-runtime implementation survey for the exhaustive redesign — 2026-09-22

This survey is used to derive VJ implementation work, not as a catalog of
language trivia.

#### V8 and Node.js: three execution speeds, not one JIT

V8 deliberately separates Ignition interpretation, Sparkplug fast baseline
compilation, Maglev medium-cost SSA optimization, and TurboFan peak
optimization. Sparkplug is intentionally cheap enough to enter aggressively;
Maglev fills the gap between fast compilation and peak optimization. The
lesson for VJ is that a single expensive native tier cannot serve both startup
and steady state. VJ needs a genuinely cheap baseline/native lane before its
existing optimizing lane, with independent thresholds and background work.

Sources:

- https://v8.dev/blog/sparkplug
- https://v8.dev/blog/maglev
- https://v8.dev/blog/liftoff

#### HotSpot and modern Java: startup is an artifact problem plus tiering

HotSpot's tiered compilation uses an interpreter and profiling client compiler
before the optimizing compiler. Modern JDK documentation also treats CDS/AOT
artifacts as startup inputs, with identity tied to the application, JDK, OS,
and architecture. The lesson for VJ is to make the startup image a supported
deployment artifact rather than an incidental cache, and to preserve profile
and code-version compatibility explicitly.

Sources:

- https://cr.openjdk.org/~naoto/idna2008/docs_www/technotes/guides/vm/performance-enhancements-7.html
- https://cr.openjdk.org/~dlsmith/jep401/jep401-20260717/specs/man/java.html
- https://cr.openjdk.org/~thartmann/papers/2014-Code_Cache_Optimizations-thesis.pdf

#### .NET: ReadyToRun plus quick JIT plus dynamic PGO

.NET uses ReadyToRun code when available, quick JIT for fast first execution,
and a later optimizing tier driven by runtime feedback and dynamic PGO. The
lesson for VJ is that precompiled startup code must be allowed to run even when
it is not peak quality; hot functions can later replace it. VJ should not force
all application code through the same source-to-native path before serving the
first request.

Source:

- https://learn.microsoft.com/en-us/dotnet/core/runtime-config/compilation

#### Go: content-addressed package/build caching

The Go command caches compiled package outputs using source content, compiler
options, and metadata, and separates the build cache from the module source
cache. This is a strong model for VJ's module artifacts: cache keys should be
content and dependency identity based, concurrency-safe, and independent of
the current source-tree location. It also reinforces that cache creation is a
toolchain concern, while execution should consume a validated artifact.

Sources:

- https://go.dev/cmd/go/
- https://go.dev/doc/go1.10
- https://go.dev/ref/mod

#### Rust: dependency-graph and incremental work products

Rust's incremental compiler persists dependency-graph state and codegen work
products, then reloads only reusable results. This is applicable to VJ's
semantic and IR layers: a source edit should invalidate the smallest affected
module/function set, not rebuild the complete semantic pack. Rust also makes a
useful distinction between development incremental compilation and release
optimization; VJ needs an equivalent explicit fast-run profile rather than
silently mixing debug-like and production-like compilation policies.

Sources:

- https://doc.rust-lang.org/rustc/codegen-options/
- https://doc.rust-lang.org/stable/nightly-rustc/rustc_incremental/

#### LuaJIT and PyPy: tracing, exits, and meta-tracing

LuaJIT exposes hot-loop and side-trace thresholds, trace limits, snapshots,
and exit behavior. PyPy's meta-tracing model traces the interpreter while it
runs the guest program. These systems show why VJ's tier-up work must measure
loop heat, call heat, side exits, deoptimization, and trace/code memory rather
than only counting function calls. The direct VJ action is to add a stable
feedback schema and make every optimized entry deoptimizable to a known VM
frame.

Sources:

- https://luajit.org/running.html
- https://luajit.org/ext_jit.html
- https://buildbot.pypy.org/misc/antocuni-thesis.pdf

#### Resulting VJ redesign requirements

The combined evidence produces six non-optional VJ workstreams:

1. A source-free startup artifact with immutable identity and lazy body
   materialization.
2. A no-write execution mode whose lowest path helper cannot create cache
   directories or publish artifacts.
3. A cheap baseline execution tier, followed by feedback-driven optimized JIT
   and OSR/deoptimization.
4. A content-addressed incremental dependency graph for lexer/parser,
   semantics, IR, bytecode, and native tier inputs.
5. A fixed-frame handler ABI that does not materialize public Request/Response
   objects on the hot path.
6. A measurement harness that separates launcher, image restore, module load,
   handler dispatch, I/O await/resume, serialization, transport write, and
   application/database time.

These are implementation requirements derived from the surveyed runtimes. They
are not claims that VJ has completed them.

### Read-only startup-cache invariant and native-tier regression — 2026-09-22

The read-only cache contract was tested after a fresh ReleaseFast build. A
source run with `VJ_RUN_CACHE_READONLY=1`, an empty temporary cache directory,
and adjacent startup-image use disabled completed successfully and produced no
cache artifact files. A second run with the prepared VJBlog startup image
restored through mmap, header validation, checksum validation, deserialization,
and lazy function materialization, with no source-parse phase.

The residual write was traced to `run_module_cache_paths()`: path discovery
called `run_ensure_dir()` even when cache production had been disabled. The
guard now belongs to that owner, so every caller inherits the no-create
contract. `run_cache_paths()` received the same treatment for its entry,
module, and linked directories.

The native-tier benchmark still passes its promotion contract after this
change. In the current one-iteration sample, `hotValue` promoted successfully
after 1,000 invocations, reached approximately 5.43 million steady-state calls
per second, and reported no promotion failure. `managedValue` remained
correctly rejected because its managed return type is outside the current native
tier ABI. The benchmark's process-level hot workload remained slower than Node,
so the JIT and handler ABI work remains open.

### Integrated-native request profile — 2026-09-22

### CLI source-cold versus artifact-warm boundary — 2026-09-22

An additional direct measurement separates the command-line problem from the
server request problem. The ReleaseFast `vj run examples/demos/hello.vj` lane
completed in approximately 10--20 ms with the run cache disabled, so the VM
launcher and basic runtime bootstrap are not universally slow. The same
source-cold measurement for `vjblog/api.vj` took approximately 1.17 seconds
end-to-end: semantic analysis was approximately 399 ms, IR generation was
approximately 243 ms, bytecode generation was approximately 53 ms, and the
remaining time was source loading, startup, and listener setup.

This changes the next CLI optimization target. The dominant source-cold cost
is rebuilding a large application module graph, especially semantic and IR
state; it is not the HTTP listener and it is not the steady-state VM dispatch
loop. `vj run` must therefore make the compatible linked/startup artifact the
normal fast path and must make source compilation incremental or avoidable for
unchanged application graphs. A benchmark that only measures a tiny source
file or only measures a prepared image cannot prove the product-default CLI
goal.

### Prepared-image rejection incorrectly disabled linked-image selection — 2026-09-22

The selector audit found a concrete root-cause defect in the product-default
path. When an adjacent prepared image failed its dependency graph fingerprint
check, `src/main.cpp` set the global `run_force_image_rebuild` flag before the
independent linked-image selector ran. That flag prevented a valid linked image
from being considered, even though the linked image performs its own complete
graph validation. A stale snapshot therefore forced a full semantic/IR rebuild
on every run until the snapshot was manually removed.

The fix removes that premature global invalidation. A rejected prepared image
now falls through to linked-image admission; only a linked-image rejection can
force source rebuild. The existing artifact-selection checker passes, and the
VJBlog reproduction now reports the stale prepared graph as rejected while
starting from the current linked image without printing the source frontend
phases. This is the required V8-style cache hierarchy: each artifact validates
its own dependency identity, and an invalid higher-level cache does not poison a
valid lower-level executable cache.

A one-round prepared `/health` run with the HTTP diagnostic profile enabled
confirmed that this benchmark lane enters `integrated-native` route-plan mode,
not the ordinary VM owner loop. Therefore VM-owner timing fields must not be
used to explain this lane's remaining gap. The transport profile showed eleven
completed writes, no pending write polls, average write state polls of 1.0,
and average write completion time of approximately 0.063 ms. Database URL
queries had sub-millisecond queue/acquire/worker components; the first owner
completion was approximately 0.243 ms and later completions were below 0.1 ms.

The next performance action is consequently to instrument the integrated-native
route-plan path itself: route match, handler ABI entry, database result
materialization, JSON serialization, and response submission. Optimizing the VM
owner loop before collecting those fields would target the wrong execution lane.

### Route-plan middleware classification cache — 2026-09-22

The integrated-native route plan now computes app-level and route-level
frame/VM/managed middleware classifications once when the immutable plan is
published. The request path consumes those booleans instead of repeatedly
scanning middleware vectors with `std::any_of`. This preserves the existing
dispatch decisions while removing repeated classification work from every
request.

The ReleaseFast prepared `/health` smoke benchmark remained correct (20/20
HTTP 200) and measured 2,640 requests/second at concurrency 1 in the current
sample, compared with 2,145 requests/second in the preceding 10-request
profile run. This is not yet a controlled before/after claim because the sample
size and profiling configuration differ; the change therefore remains an
optimization candidate pending the full matrix.

### Controlled prepared health comparison after route-plan caching — 2026-09-22

The same ReleaseFast binary and one-round harness were run with 100 keep-alive
`/health` requests at concurrency 1. VJ prepared-image execution returned 100
HTTP 200 responses, reached readiness in 36.87 ms, and sustained 3,764 req/s
(p50 0.208 ms, p95 0.446 ms). The Node-equivalent control returned 100 HTTP
200 responses, reached readiness in 36.98 ms, and sustained 4,712 req/s (p50
0.169 ms, p95 0.393 ms). VJ is therefore approximately 20.1% behind this
control on the isolated async health route, while startup readiness is already
effectively equal.

The route-plan debug trace confirms `/health` uses the async-frame entry and
the VM middleware path. The remaining gap is consequently request execution,
not source compilation or startup-image restore. The next root-cause target is
the async-frame entry's middleware/Promise/token path and response completion,
with the generic managed Request/Response path kept out of this route.

### Async Promise settlement allocation experiment — 2026-09-22

The async-frame investigation found that request/response frame token creation
already uses fixed thread-local slots in the common non-nested case. An
experiment that stored one Promise settlement subscriber inline was reverted:
ordinary Promise tests passed, but the real HTTP async continuation stopped
committing responses and could leave the owner loop alive without a reply.
This is a useful negative result: Promise subscriber storage is coupled to the
native settlement lifetime and cannot be optimized by changing only the record
layout. The original vector implementation is restored and the HTTP contract
is again correct.

After the revert, the controlled prepared `/health` run returned 100/100 HTTP
200 responses at 3,803 req/s, p50 0.218 ms and p95 0.465 ms. This is close to
the earlier 3,764 req/s sample and is not evidence of a material change.
Future Promise optimization must preserve the full native settlement contract,
including callback ownership, response-sink retention, and owner-thread wakeup.

### Controlled HTTP startup/throughput probe — 2026-09-22

A fresh ReleaseFast probe used the maintained Node/VJ HTTP harness with one
round, 20 requests, and concurrency 1 and 4. The sample is intentionally
small and is not a final statistical claim, but it separates the important
boundaries. At concurrency 1, Node Express reached application readiness in
approximately 118 ms and the VJ integrated native route-plan lane in
approximately 415 ms, while measured throughput was approximately 2,007 and
7,158 requests per second respectively. At concurrency 4, readiness was
approximately 58 ms for Node and 28 ms for the VJ native lane, while measured
throughput was approximately 3,790 and 14,856 requests per second. The direct
raw-frame lane showed the same pattern: VJ throughput exceeded the Node raw
control, but its first readiness sample was inflated by native process-start
conditions.

This evidence changes the next engineering decision. VJ's hot native handler
path is not the dominant remaining gap in this probe; startup variance and
artifact/runtime initialization are. The benchmark must therefore report
compile/build time, process-to-port time, runtime listener time, first request,
and steady-state throughput as independent dimensions. The next required
sample is multi-round concurrency 1/4/16/64 with cold source, warm cache,
prepared image, and prebuilt native lanes, followed by a trace correlation
between the inflated readiness interval and launcher/runtime initialization.

The same one-round probe was extended to concurrency 16 and 64. At
concurrency 16, Node Express measured approximately 2,986 requests per second
versus 11,095 for the VJ native route-plan lane; at concurrency 64, the values
were approximately 3,494 versus 11,260. VJ p95 latency was also lower in this
specialized native lane in the sample. The native readiness interval remained
variable (approximately 326 ms at concurrency 16 and 28 ms at concurrency 64),
which reinforces that process/startup scheduling is a separate unresolved
problem. These are directional one-round observations, not release claims;
multi-round variance and a source-free prepared lane remain mandatory.

### Two-round ReleaseFast Node comparison after selector and route-plan fixes — 2026-09-22

A fresh same-host ReleaseFast run used the maintained HTTP harness, two rounds,
100 requests per round, and concurrency 1 and 4. The benchmark compiled the
native VJ controls once before measurement and kept the source lane explicitly
source-only. The result was:

| Lane | c1 throughput | c1 spawn-to-ready | c4 throughput | c4 spawn-to-ready |
|---|---:|---:|---:|---:|
| Node Express | 5,420 req/s | 86.1 ms | 11,583 req/s | 57.7 ms |
| VJ source | 7,213 req/s | 71.0 ms | 16,209 req/s | 55.8 ms |
| VJ native route-plan | 9,705 req/s | 501.5 ms | 37,475 req/s | 28.6 ms |

The native lane's internal listener trace was approximately 6.5 ms at c1 and
3.4 ms at c4. The per-round harness record must be read carefully: its c1
first round reached the listener trace in about 9.7 ms, but the first
successful `/health` response was not observed until about 974.9 ms. The
discrepancy is therefore after listener publication and before the first
application response, not necessarily in the process loader or pre-main
boundary.
This is still a small two-round sample and is not a final competitiveness
claim, but it is strong enough to reject the wrong next optimization target.
The next owner must trace the first request from accept through route-plan
lookup, middleware/handler entry, Promise settlement, and response write. A
pre-main marker remains useful, but it is no longer the leading hypothesis.

The per-round records sharpen the result: the native c1 application-ready
values were about 974.9 ms and 28.0 ms, while native c4 values were 29.0 ms
and 28.2 ms. A direct three-start probe of a small generated native fixture
reached its external ready marker in 12–13 ms and its listener trace in about
3.4–3.6 ms on the same host. This rules out a general native executable
startup penalty as the explanation for the 974.9 ms sample. The current
working hypothesis is a one-time first-request/application path cost in the
larger VJBlog native artifact; it must be measured at accept, route, handler,
and response boundaries before any loader redesign is justified.

### Exhaustive follow-up: adaptive interpreters, BEAM scheduling, and baseline compilation — 2026-09-22

The next source-level pass added implementation evidence for three missing
classes of runtime. These sources do not justify copying another runtime, but
they close design questions that the earlier V8/Node/HotSpot material left
open.

| System | Verified implementation mechanism | VJ consequence |
|---|---|---|
| CPython adaptive interpreter and experimental JIT | Generic bytecode instructions rewrite themselves into specialized forms using inline-cache data; CPython 3.13 then lowers hot specialized bytecode into Tier 2 IR and uses copy-and-patch for machine-code translation. | VJ can obtain a useful first win before a large optimizing compiler: make bytecode operations adaptive, attach compact feedback to instruction sites, and specialize the fixed request frame without materializing managed objects. The specialization must carry guards and revert to the generic instruction on mismatch. |
| V8 current tier controls | V8 exposes distinct Ignition, Sparkplug, Maglev, and TurboFan limits; Maglev code and deoptimization data can be built on background threads, and OSR is treated as a tier transition rather than a separate execution model. | VJ's current native islands must become an explicit Tier0/Tier1 contract. Compilation, publication, and destruction cannot occur on the listener loop. OSR is useful only after frame maps, async boundaries, and deoptimization metadata are complete. |
| BEAM/OTP scheduler and dirty work model | BEAM separates scheduler work from dirty CPU and dirty I/O work, tracks runnable processes, and uses reduction-based scheduling to preserve fairness. | VJ must classify handler work and blocking operations before dispatch. A worker pool alone is insufficient unless wakeup ownership, cancellation, fairness, and backpressure are measured. |
| Wasmtime/Cranelift baseline path and cache | Baseline compilation is deliberately simple and independently selectable from optimizing compilation; compiled artifacts are accepted only when their internal cache identity and target assumptions match. | VJ prepared native code must be treated as a validated optional Tier0 artifact, not as the startup image itself. Portable bytecode, startup state, baseline code, and optimizing code require independent identities and rejection paths. |

Primary implementation sources added in this pass:

- [V8 tier and OSR flags](https://github.com/v8/v8/blob/main/src/flags/flag-definitions.h)
- [CPython interpreter and adaptive specialization](https://github.com/python/cpython/blob/main/InternalDocs/interpreter.md)
- [CPython 3.13 JIT architecture](https://github.com/python/cpython/blob/main/Doc/whatsnew/3.13.rst)
- [PEP 659 specializing adaptive interpreter](https://peps.python.org/pep-0659/)
- [Wasmtime baseline compilation RFC](https://github.com/bytecodealliance/rfcs/blob/main/accepted/wasmtime-baseline-compilation.md)
- [Wasmtime compilation cache design discussion](https://github.com/bytecodealliance/wasmtime/issues/4155)

This pass changes the implementation order, not merely the bibliography. The
next VJ work must first complete adaptive fixed-frame dispatch and background
Tier0 publication, then measure whether those changes reduce the remaining
prepared `/health` gap. A large optimizing JIT or additional OSR surface must
not be selected while the frame, scheduler, and publication contracts remain
unproven.

### Readiness-probe correlation correction — 2026-09-22

The preserved native c1 probe added the existing first-request trace events to
the benchmark artifact. In the slow sample, the native trace recorded
`startup.request.dispatch.begin`, `startup.request.response.commit`,
`startup.request.handler.return`, and `startup.request.first.complete` at about
3.2–3.3 ms after native trace start, while the parent benchmark observed the
first successful `/health` response at about 853.7 ms. Route-plan profiling
reported 21/21 route-plan hits, zero managed materializations, zero managed
handler calls, and average dispatch/total times of about 0.010/0.021 ms.

This mismatch means the old spawn-to-application-ready number cannot be used
as VJ runtime cost without correlating the parent request attempt with the
runtime first-complete event. The benchmark now records request-attempt and
failed-attempt counts in its readiness phases and preserves the native build
root under an explicit diagnostic environment switch. The next benchmark
change must make the readiness record identify the exact successful request
and compare its client-side completion with the runtime commit/write events.

### Exhaustive research sufficiency audit — 2026-09-22

This audit distinguishes research coverage from implementation proof. The goal
is not to copy one runtime. It is to identify every mechanism that can affect
`vj run app.vj`, then map each mechanism to an owner and a falsifiable VJ test.

| Area | Implementations inspected | VJ consequence |
|---|---|---|
| Source and dependency caching | Node/V8 snapshots, Go build cache, Rust query DAG, Swift incremental frontend, Wasmtime cache | Warm startup must load a validated content-addressed artifact; source parsing and semantic analysis cannot be on the normal warm path. |
| Fast first execution | V8 Ignition/Sparkplug, Wasmtime Winch, CPython adaptive bytecode, HotSpot interpreter tiers | A small baseline tier is valuable before a large optimizer, but it requires a stable frame contract and cheap publication. |
| Optimizing execution | V8 Maglev/TurboFan, .NET tiered JIT and Dynamic PGO, HotSpot C1/C2, LuaJIT trace JIT, PyPy meta-tracing | Optimization is feedback-driven and guarded; OSR and deoptimization are part of the frame contract. |
| Specialization | CPython PEP 659, LuaJIT FFI specialization, V8 inline caches | Specialization can remove dynamic overhead before a large optimizer, but every specialization needs a guard and invalidation rule. |
| Async and blocking work | Node/libuv, BEAM dirty schedulers, .NET async state machines, Rust async runtimes | Event-loop ownership, worker execution, wakeup, cancellation, and fairness are separate contracts. A worker pool alone is not proof. |
| Memory and GC | V8, HotSpot, .NET, LuaJIT, and Rust ownership designs | Managed object materialization and lifetime boundaries dominate dynamic-server cost; native islands need explicit ownership. |
| Distribution and native execution | Go static binaries, Rust native binaries, Java CDS/AppCDS, Wasmtime precompiled modules | A native executable alone does not prove fast startup; artifact loading and runtime initialization remain measurable costs. |
| Benchmark methodology | V8/Node benchmarks, Wasmtime Sightglass, compiler incremental-build measurements | One throughput number hides first-use compilation, readiness probes, cache state, and teardown failures. |

#### Coverage count and confidence boundary

The repository research set now contains 8 major runtime families, 20+ primary
implementation repositories or official design documents, and 10+ academic or
technical papers/design reports. The current pass directly inspected more than
30 distinct official URLs or repository documents, including V8, Node.js,
HotSpot/OpenJDK, .NET, Go, Rust, Swift, CPython, LuaJIT, PyPy, BEAM/OTP, and
Wasmtime/Cranelift. This is a research inventory, not a claim that every
implementation has equal depth.

The coverage is sufficient for architectural decisions because the same patterns
recur independently: validated artifact identity, a cheap baseline tier,
feedback-guided specialization, explicit continuation ownership, and separate
lifecycle management for compiled code. It is not sufficient to claim that VJ
is fixed. That claim requires VJ-owned proof for every boundary below.

#### VJ proof gaps that remain mandatory

1. Produce a minimum failing cold-cache program smaller than VJBlog and capture
   an in-process backtrace for its post-native-call `SIGSEGV`.
2. Trace the interpreter instruction immediately after the final
   `interpreter.native.stack-restored` event and identify the invalid object,
   frame, or continuation owner.
3. Build a source-free image containing one static handler and prove zero lexer,
   parser, semantic, or source-main compilation work in the child.
4. Add a cache schema verifier and reject stale target/ABI/runtime/schema
   combinations before executable code is entered.
5. Demonstrate a true Tier0-to-Tier1 transition on a real handler, including
   feedback publication, guarded entry, deoptimization, and code retirement.
6. Repeat the Node comparison after the cold teardown owner is fixed, using
   client-side readiness correlated with runtime commit timestamps.

Until these six proofs exist, further external reading has diminishing value;
the limiting evidence is inside VJ. New research should be triggered only by a
specific unresolved owner in this list, not used as a substitute for fixing it.

Additional primary sources used for this audit:

- [CPython adaptive interpreter internals](https://github.com/python/cpython/blob/main/InternalDocs/interpreter.md)
- [PEP 659: specializing adaptive interpreter](https://peps.python.org/pep-0659/)
- [CPython 3.13 experimental JIT](https://github.com/python/cpython/blob/main/Doc/whatsnew/3.13.rst)
- [PyPy meta-tracing discussion](https://pypy.org/posts/2025/01/musings-tracing.html)
- [LuaJIT FFI integration](https://luajit.org/ext_ffi.html)
- [Wasmtime baseline compilation RFC](https://github.com/bytecodealliance/rfcs/blob/main/accepted/wasmtime-baseline-compilation.md)
- [Wasmtime/Cranelift compilation-cache design](https://github.com/bytecodealliance/wasmtime/issues/4155)
- [Cranelift code-generator design and measurements](https://github.com/bytecodealliance/wasmtime/blob/main/cranelift/README.md)
- [V8 tier and OSR controls](https://github.com/v8/v8/blob/main/src/flags/flag-definitions.h)

### Exhaustive pass 2: compiler-query and artifact-reuse implications - 2026-09-22

The external review is now being used as an implementation decision table, not
as a bibliography. The Rust compiler sources add an important constraint that
was not explicit enough in the earlier V8-focused analysis: incremental reuse
must be demand-driven and dependency-granular. Rust's query system records the
dependency DAG, fingerprints query results, and can mark an unchanged query
green without deserializing or recomputing the full result. Its code-generation
units are also tracked separately because backend products have different
reuse and invalidation costs.

The direct VJ implications are:

| External mechanism | VJ owner to inspect | Required proof |
|---|---|---|
| Query DAG with stable fingerprints | `src/semantic/`, module identity, cache key construction | A no-source warm launch must validate only the requested artifact graph and must not rerun whole-program semantic analysis. |
| Separate query results from backend products | `src/ir/`, `src/codegen/`, startup-image writer | A changed handler invalidates only dependent IR/code products; unchanged handlers retain their cache identity. |
| Stable cross-session identifiers | module/function identity and serialized image schema | Moving or adding an unrelated declaration must not silently bind a cached body to a different function. |
| Fast baseline before expensive optimization | `src/vm/`, baseline compiler, native entry ABI | The first request enters a stable baseline body while optimization runs off the listener loop. |
| Continuation-specific tier ownership | async activation and continuation compiler | An async handler must show a real continuation-tier compile and execution event, not only ordinary-tier rejection. |

This pass therefore changes the implementation priority. The next redesign is
not “add a larger JIT”; it is to make compilation products query-addressable,
source-free, and independently invalidatable, then make the runtime consume
the cheapest valid tier. A large optimizer before those identities are stable
would only move work onto startup or create unsafe stale-code paths.

Primary implementation sources reviewed for this pass:

- [Rust compiler query overview](https://rustc-dev-guide.rust-lang.org/overview.html)
- [Rust incremental compilation](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation.html)
- [Rust incremental compilation in detail](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation-in-detail.html)
- [Rust code generation architecture](https://rustc-dev-guide.rust-lang.org/backend/codegen.html)
- [Rust query definitions and cache integration](https://doc.rust-lang.org/stable/nightly-rustc/rustc_middle/queries/index.html)

The research count is now explicitly separated from proof status: the set
covers eight major runtime families, more than twenty primary implementation
repositories or official design documents, more than ten papers or technical
reports, and more than thirty distinct official URLs/documents. Those numbers
justify the architecture search space; they do not close any VJ requirement.
The remaining work is VJ-owned instrumentation and root-cause implementation.

## 2026-09-22 tiering evidence refresh

The current primary-source pass adds four implementation constraints that must
shape the VJ redesign:

1. V8 does not rely on one expensive optimizing compiler. Sparkplug mirrors
   interpreter frames and is deliberately cheap enough to deploy broadly;
   Maglev adds a small SSA/CFG middle tier; TurboFan is reserved for code that
   justifies its compilation cost. The direct VJ consequence is a three-tier
   callable contract: bytecode/interpreter, frame-compatible baseline native,
   and speculative optimizing code. The baseline tier must preserve the same
   frame map so OSR and deoptimization do not require a second request object
   or a generic continuation rebuild.
2. V8's WebAssembly dynamic-tiering design explicitly avoids optimizing every
   function at startup and lets execution frequency select the expensive tier.
   VJ must therefore record per-handler invocation, suspension, exit, and
   invalidation feedback, and compile only selected handlers. Prepared startup
   must restore metadata and baseline entry addresses, not eagerly compile all
   source functions.
3. HotSpot's profile-caching and OSR work separates lightweight profiling from
   full profiling and supports OSR for methods that become hot inside a loop.
   VJ's current continuation mid-tier is insufficient evidence until the same
   mechanism is proven for a hot request handler that starts in the ordinary
   dispatcher, crosses an await, resumes, and then invalidates safely.
4. LuaJIT's trace/side-trace model demonstrates that unstable paths should
   branch into separately compiled side traces rather than repeatedly
   recompiling one monolithic function. For VJ this suggests route-plan
   guards, handler-shape guards, and async-state guards should have explicit
   side-entry identities and bounded invalidation, instead of being hidden in
   a general callable fallback.

The actionable synthesis is now fixed: first repair the shared runtime build
boundary and make focused generation-stale tests executable; then implement
frame-compatible baseline entry and feedback-driven tier-up; only after those
are measured should VJ add more aggressive speculative optimization. This is
not a reduction of scope: it is the dependency order required to make the
eventual `vj run app.vj` startup and steady-state result attributable.

Additional primary sources reviewed in this refresh:

- [V8 Sparkplug](https://v8.dev/blog/sparkplug)
- [V8 Maglev](https://v8.dev/blog/maglev)
- [V8 WebAssembly dynamic tiering](https://v8.dev/blog/wasm-dynamic-tiering)
- [V8 TurboFan](https://v8.dev/blog/turbofan-jit)
- [HotSpot profile caching and tiered compilation](https://cr.openjdk.org/~thartmann/papers/2017-ManLang-Profile_Caching.pdf)
- [HotSpot code cache optimizations](https://cr.openjdk.org/~thartmann/papers/2014-Code_Cache_Optimizations-thesis.pdf)
- [LuaJIT runtime and trace parameters](https://luajit.org/running.html)
- [LuaJIT trace flushing API](https://luajit.org/ext_c_api.html)

## Blocking executor implication from Node.js and libuv

The current DB queue diagnosis is consistent with the primary runtime
documentation. libuv documents its worker pool as process-global and shared
across event loops, with a default size of four. Node.js documents that work
submitted to this pool can make unrelated asynchronous APIs degrade when one
class of work occupies the fixed pool. Node.js also documents that changing
`UV_THREADPOOL_SIZE` from inside the process is not guaranteed because the
pool may already have been created during runtime initialization.

These sources support two VJ requirements: worker-pool sizing must be decided
at process startup, and database blocking work must not depend exclusively on
the shared libuv pool when VJ owns several independent blocking workloads.
The final VJ design therefore needs an explicitly bounded DB executor with
owner-loop completion and observable queue delay, rather than a hidden
environment-variable tuning rule.

Additional primary sources reviewed:

- [libuv thread pool documentation](https://docs.libuv.org/en/v1.x/threadpool.html)
- [Node.js v26 API documentation: `UV_THREADPOOL_SIZE`](https://nodejs.org/dist/latest/docs/api/all.html)
- [Node.js guidance on avoiding event-loop and worker-pool blocking](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop)

## Startup snapshot evidence refreshed — 2026-09-22

The current V8 and Node sources make the startup boundary explicit. V8's
startup serializer captures an initialized heap and restores it through a
deserializer rather than reparsing and rebuilding builtins for every isolate:

- [V8 snapshot architecture](https://chromium.googlesource.com/v8/v8.git/%2B/refs/heads/main/docs/snapshot/architecture.md)
- [Node.js bootstrap and embedded V8 snapshot](https://github.com/nodejs/node/blob/main/lib/internal/bootstrap/node.js)
- [Node.js startup snapshot CLI contract](https://github.com/nodejs/node/blob/main/doc/api/cli.md)
- [Node.js single-executable snapshot and code-cache contract](https://github.com/nodejs/node/blob/main/doc/api/single-executable-applications.md)

The implementation consequence for VJ is not to optimize source parsing first.
The ordinary `vj run app.vj` selector must admit a validated prepared image or
compiled module graph before the frontend. Environment-dependent state belongs
in the deserialize/main handoff, while immutable route/module state belongs in
the image. Current VJ measurements confirm this: the prepared image is close
to the Node control, while the source lane pays for application implementation
hydration and VM materialization on every cold process.

## Cross-language design evidence refreshed — 2026-09-22

The next comparison set reinforces a two-layer cache rather than a single
compiler switch. Go's official command documentation describes a content-
addressed build cache that reuses package outputs while checking source,
compiler, and option inputs. Rust exposes incremental compilation through a
dependency graph and reusable codegen-unit work products. LLVM ORC separates
lazy symbol stubs from materialization and supports concurrent compilation.
OpenJDK Leyden/AppCDS archives class metadata and selected pure heap objects to
reduce process startup. These are different mechanisms, but they converge on
the same boundary: immutable identity and dependency state must be reusable,
while executable bodies can be materialized on demand and promoted later.

Primary references:

- [Go build cache documentation](https://go.dev/cmd/go/?m=old)
- [Rust incremental compilation codegen option](https://doc.rust-lang.org/nightly/rustc/codegen-options/index.html)
- [Cargo build cache](https://doc.rust-lang.org/cargo/reference/build-cache.html)
- [LLVM ORC v2 design](https://llvm.org/docs/ORCv2.html)
- [OpenJDK Leyden startup and CDS material](https://openjdk.org/projects/leyden/slides/leyden-heidinga-devnexus-2024-03.pdf)

For VJ this yields four concrete requirements: a content-addressed semantic
identity cache, a startup-state archive, lazy call-through stubs with
concurrent body materialization, and a separately persisted tiering artifact.
The current source path has the first pieces but still performs synchronous
module initialization and serial source-backed materialization inside the
startup critical path. That is the measured gap to remove.

## Mainstream language design philosophy — mandatory VJ alignment

The target is not “make the current source compiler a little faster.” VJ must
adopt the mainstream separation between authoring, compilation, startup state,
and steady-state execution:

1. **Source is an input, not the default runtime artifact.** Go's build cache
   and Rust's incremental compilation reuse authenticated dependency outputs.
   VJ must resolve `vj run app.vj` to a content-addressed runnable artifact
   before performing a full frontend pass whenever the source identity is
   unchanged.
2. **Startup state is serializable.** JVM CDS and V8 startup snapshots restore
   initialized runtime state instead of recreating it for every process. VJ's
   prepared image must contain immutable module identity, route metadata,
   constants, and safe initialized application state; environment, sockets,
   database handles, and process identity must be reconstructed at the
   deserialize boundary.
3. **Execution begins before optimization finishes.** V8 uses lazy function
   compilation and background compilation, while LLVM ORC separates lazy
   symbol stubs from later materialization. VJ must publish callable handler
   identities immediately, materialize bodies concurrently, and never block
   listener readiness on unrelated cold bodies.
4. **Feedback is an artifact, not a mutable side effect.** V8 code caches and
   HotSpot profile data are versioned and validated. VJ startup feedback must
   be atomically published only after its bounded observation window completes;
   an incomplete run must never replace a complete profile.
5. **The runtime has explicit tiers.** The interpreter/baseline tier is for
   immediate execution, optimized native code is for hot regions, and startup
   images/cache artifacts are for process creation. JIT tier-up must not be
   used to hide source parsing, semantic analysis, module initialization, or
   first-request compilation.

This is the architectural acceptance rule for the remaining work. A change is
not a startup fix if it only improves a benchmark lane that bypasses the
ordinary `vj run app.vj` selector, or if it moves compilation from listener
startup to the first request. The required end state is a source edit aware,
content-addressed launcher that restores valid startup state first and leaves
only a small environment-dependent handoff on the critical path.

### Artifact-selection and startup-trace verification — 2026-09-22

After the ReleaseFast rebuild, the authoritative focused checks passed:

- `check_vj_run_artifact_selection.py`: linked/prepared selection, automatic
  linked-image publication, compiler/source fingerprint invalidation, run-cache
  reuse, source fallback, invalid-manifest rejection, and the native control.
- `check_vj_startup_lazy_dependency.py`: cold private-helper compilation,
  dependency restoration, native control, and corrupt-artifact rejection.
- `check_vj_startup_trace.py`: VM and native JSONL startup traces.

This proves that the current artifact-selection product path is functional and
that a valid warm artifact can avoid the source compiler path in the focused
fixture. It does not yet prove the full objective: VJBlog cold-to-warm startup,
all standard-library ownership boundaries, and steady-state Node parity still
require separate evidence. The next execution owner is therefore baseline
startup and tier promotion, not another cache-format branch.

### Direct-run cold frontend measurement — 2026-09-23

The ReleaseFast binary was measured with the explicit `run --no-cache` path on
`examples/demos/hello.vj`. The complete source pipeline finished in 1.61 ms:
parse 0.30 ms, semantic analysis 0.27 ms, IR generation 0.25 ms, bytecode
generation 0.05 ms, and VM execution 0.53 ms. A cached startup-image run
measured approximately 0.01 s wall time and reached startup end at about
1.03 ms in the JSONL trace.

This rules out the small source frontend as the primary explanation for the
previous multi-second first-run observation. That observation belongs to the
surrounding artifact/build or filesystem cold state and must be measured with
an isolated artifact root and process-level trace before changing parser or
semantic architecture. The next benchmark must therefore separate executable
loader, artifact discovery/production, source frontend, and VM execution.

### Direct `vj run` source-main exclusion check — 2026-09-23

A current ReleaseFast binary was run directly against
`examples/demos/hello.vj` with `VJ_STARTUP_TRACE=1`.

- The valid cached-image path emitted `startup.image.prepared.mmap` and
  completed at approximately 1.17 ms.
- That trace contained no `source.parse`, `semantic.analysis`, `ir.generate`,
  or `bytecode.generate` event.
- The explicit `run --no-cache` control emitted all four source frontend phases
  and completed at approximately 3.19 ms.

This is direct evidence that a valid startup image enters the restored runtime
path without re-entering source-main or recompiling the source. It also keeps
the control honest: source compilation remains available when cache use is
explicitly disabled. The remaining startup work is to reproduce this same
source-main exclusion and response validation on the complete VJBlog graph,
including database initialization and environment-dependent handoff.

### VJBlog direct source-entry phase breakdown — 2026-09-23

A populated VJBlog source-lane run with three validated HTTP responses was
captured separately from the prepared-image lane. The process completed
successfully, but source startup reached readiness at approximately 988 ms.
The startup trace attributed the time as follows:

| Phase | Approximate time | Interpretation |
|---|---:|---|
| Source parse | 1 ms | Not the dominant gap. |
| Semantic analysis | 324 ms | Full application graph analysis. |
| IR generation | 217 ms | Full graph lowering. |
| Bytecode generation | 41 ms | Code generation and publication. |
| VM execution and lazy materialization | 605 ms | Top-level/module initialization and first runtime work. |
| Listener ready | 915 ms elapsed | The application becomes externally ready before final teardown tracing. |

The same VJBlog prepared-image lane reached listener readiness at about 12 ms
and passed response-body validation. This establishes the current root cause
for direct source startup: semantic/IR compilation plus top-level application
initialization, not lexical parsing. The next optimization must make the
ordinary `vj run app.vj` path publish and consume the prepared image after the
first valid build, while preserving a source control lane for invalidation and
correctness; parser micro-optimizations would not address this gap.

### Source-build to ordinary-run handoff — 2026-09-23

The same populated VJBlog cache was exercised sequentially. The first
explicit source-lane run compiled the application graph in approximately
930 ms, returned a validated response, and exited cleanly. The immediately
following ordinary default-lane run selected `prepared-image` rather than
`source-compiler`, returned a validated response, and reached readiness in
approximately 127 ms on a cold filesystem process.

This confirms the intended product boundary: source compilation is a build
event, while subsequent ordinary runs consume the generated startup image.
The remaining cold-start variance is process/filesystem and application
environment work, not repeated source-main compilation.

### Cross-runtime artifact boundary confirmation — 2026-09-23

The primary V8 and JVM references reinforce the current VJ redesign. V8's
lazy-deserialization design uses independently addressable serialized code
objects and an index of offsets, rather than eagerly restoring every builtin;
its code-cache design separately restores compilation results and validates
source/build compatibility. Node's single-executable snapshot contract runs
the builder only at preparation time and invokes an explicit deserialize-main
at runtime. JVM CDS likewise memory-maps a read-only archive containing data
in the form used by HotSpot instead of repeatedly loading original class data.

The VJ consequence is strict: standard-library semantic metadata, call-type
graphs, executable bytecode/native bodies, and startup state must be separate
authenticated products. A metadata-only artifact must have an index and
identity checks, while executable ownership must remain independently
loadable. This rules out both the current full-aggregate fallback and an
incomplete raw-metadata sidecar as final designs.

Sources: [V8 lazy deserialization](https://v8.dev/blog/lazy-deserialization),
[V8 improved code caching](https://v8.dev/blog/improved-code-caching),
[Node.js single executable applications](https://nodejs.org/download/release/latest-jod/docs/api/single-executable-applications.html),
and [Java Class Data Sharing](https://docs.oracle.com/en/java/javase/17/vm/class-data-sharing.html).

### Metadata sidecar transaction and remaining owner boundary — 2026-09-23

The metadata sidecar loader was audited as a correctness boundary. The prior
implementation registered each record before validating the container checksum;
a truncated or modified sidecar could therefore partially mutate the metadata
registry before being rejected. `src/main.cpp` now reads and checks every
record and the container checksum first, then performs registry admission as a
second transaction. A rejected sidecar leaves no partial metadata admission.

The forced fallback experiment also exposed an important measurement boundary:
`VJ_STDLIB_SEMANTIC_PACK=missing` and `VJ_STDLIB_MODULE_PACK_DIR=missing` do not
by themselves prove that the source lane is active, because an existing startup
image can still win artifact selection. Any aggregate-versus-sidecar benchmark
must disable automatic image publication and verify the trace contains
`source.parse` and `semantic.analysis` before attributing the result to source
startup. When the source lane is genuinely selected, the remaining aggregate
cost is the executable standard-library owner, not metadata registration alone.
The sidecar is therefore an intermediate correctness improvement, not the final
performance design. The next owner task is to publish an independently indexed,
authenticated executable-body artifact that can be mapped and materialized on
demand without loading the full aggregate container.

The next experiment changed the sidecar admission from eager registry parsing to
the existing deferred-metadata registry. With a fresh cache, automatic images
disabled, adjacent artifacts disabled, and the semantic pack deliberately
missing, the authenticated sidecar remained valid while
`run.dependency-metadata-admission` fell from approximately `235 ms` to
`15.5 ms`. The same source process reached `listener.ready` at approximately
`34 ms`, and `GET /` returned HTTP 200 with the expected JSON body. This is a
real startup improvement, not a benchmark shortcut: the trace contained
`source.parse` and `semantic.analysis`, and the run did not select a prepared
image. The remaining deferred-materialization cost must now be measured on the
first request and reduced with an exported-type index; otherwise the latency is
merely moved from startup to the first public type lookup.

That follow-up audit found a second root cause in `src/runtime/types.cpp`:
`type_find_public_impl()` treated a public-name miss as permission to call
`metadata_flush_deferred_impl()`. A lookup for an unrelated or private name
therefore parsed every deferred standard-library artifact. The implicit flush
has been removed. Public lookup now materializes only the authenticated
artifact whose export scan matches the requested name; a miss remains a miss,
while callers that genuinely need the complete registry must use an explicit
flush boundary. The same forced-source HTTP probe still returned HTTP 200,
retained `source.parse` in the trace, and reached `listener.ready` at about
`37.5 ms`, with no startup-wide deferred flush observed. This closes the
startup-to-first-request regression at its owner rather than hiding it with a
larger cache or a framework-specific fast path.

An independent language-layer defect found during the capability sweep was
fixed in `src/semantic/semantic_analyzer.cpp`. Default/module imports such as
`process.waitFor()` and `time.sleep()` are represented as a module symbol plus
a member expression, not as the qualified symbol used by named imports. The
async effect checker only handled the qualified-symbol form, so it silently
lost blocking effects after source lowering. The checker now resolves the
module owner and applies the trusted std.process/std.time effect contracts at
the member boundary. The complete VM/native async-effect gate now passes,
including positive cases and all blocking negative fixtures. The test harness
also disables automatic and adjacent artifacts so diagnostics cannot be
masked by a prepared image.

The follow-up capability sweep kept the focused JSON and request/response
fixtures green and the SQLite driver/runtime tests green (31 database tests,
62 VM/native assertions). The broader async-effect contract script still fails
at its pre-existing negative fixture `testAsyncPublicProcessBlockingCallInvalid`
because the VM accepts an async blocking call; this is an independent language
effect-checking defect, not evidence that deferred metadata is incomplete. The
database SPI inventory checker also reports a stale expected public/builtin
symbol list: the implementation already exposes the newer async/url database
APIs. These two failures are recorded as separate follow-up owners rather than
being hidden inside the startup benchmark.

The focused Express semantic/runtime checks also remain green after the change:
`testResponseRequestContextContract.vj` and `testJsonTypedGettersRuntime.vj`
both completed successfully, including the ordinary request/response type
boundary and typed JSON access. This confirms that removing the implicit global
flush did not trade startup speed for a broken public-type contract.
### Async continuation segmentation finding — 2026-09-23

The real VJBlog `handlePostsListAsync` workload exposed a structural limit in
the current continuation implementation. `VjVMTaskCall` stores one
`continuation_resume_offset`, one parked frame index, and one continuation code
cache key. The mid-tier decoder rejects a continuation when the suffix contains
another suspension-capable call. Removing that rejection was tested and did
not produce a valid optimized async body; it only preserved a small wrapper
graph and the VM/native async regression suite still passed.

The required redesign is therefore a segmented continuation chain, not a
threshold or gate change. Each await segment needs its own resume offset,
parked slot/exception/defer state, code-cache identity, and fallback target.
The segment must end before the next suspension point and publish the next
segment only after its own feedback is available. A single-offset continuation
cannot represent this safely and must not be used as evidence of async handler
tier-up.
