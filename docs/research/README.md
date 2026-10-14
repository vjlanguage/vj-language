# VJ Research Resource Index

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This directory is the entry point for research on the VJ language, compiler, and runtime. Choose resources from measured VJ problems, study mature implementations, and turn findings into VJ decisions and validation work. Do not collect links merely to maximize cross-language coverage.

## Current focus: startup and request performance

| Question | Start here | Expected output |
|---|---|---|
| What is the largest measured cost? | [Startup and request performance root-cause checkpoint](../design/vj-startup-and-request-performance-root-cause-2026-09-25.md) | A production-path profile with self-time and call-relationship boundaries, including tools, symbolization coverage, and sampling limitations. |
| Which external implementations are relevant? | [Primary performance and runtime resources](vj-performance-primary-resources-2026-09-25.md) | Exact upstream source files, symbols, version or commit, and one falsifiable VJ hypothesis. |
| Is the feedback offset hash worth replacing? | [Cross-language feedback-site layout audit](../design/vj-runtime-feedback-site-layout-2026-09-25.md) | A comparison of V8, CPython, .NET, and LuaJIT mechanisms; decide the data layout only after linked-workload site and payload counts are measured. |
| Where are network backend, HTTP parser, event loop, and resource-lifecycle references? | [Network stack resource index](vj-network-resources-index-2026-09-25.md) | Current libuv pin, network layering contract, upstream source entry points, and unresolved questions. Migration-batch records are historical evidence only. |
| What historical evidence exists for startup and execution? | [Startup and runtime competitive research](vj-startup-and-runtime-competitive-research-2026-09-21.md) | Findings still applicable to current code and benchmarks; recheck historical experiments against the current implementation. |
| How should value representation, ownership, and FFI boundaries change? | [Runtime value-boundary redesign](../design/vj-runtime-value-boundary-redesign-2026-09-25.md) | ABI and trust-boundary decisions, migration order, and VM/native consistency evidence. |
| Should the language core be reduced or redesigned? | [Language-core reduction and redesign proposal](vj-language-core-reduction-and-redesign-proposal-2026-09-24.md) | Semantic and runtime-core decisions. Do not treat a feature comparison table as an implementation request. |

## Primary-source shelf

### Runtime, startup, modules, and event loops

- [Node.js source](https://github.com/nodejs/node), [V8 source](https://github.com/v8/v8), [V8 startup snapshots](https://v8.dev/blog/custom-startup-snapshots), and [V8 code caching](https://v8.dev/blog/code-caching-for-devs): bootstrap, snapshots, module loading, tiering, and GC.
- [libuv source](https://github.com/libuv/libuv) and [libuv design](https://docs.libuv.org/en/v1.x/design.html): pollers, owner loops, and blocking-worker boundaries.
- [Go runtime source](https://go.dev/src/runtime), [scheduler source](https://go.dev/src/runtime/proc.go), and [netpoll source](https://go.dev/src/runtime/netpoll.go): scheduling, network waits, allocation, and GC.
- [OpenJDK HotSpot](https://github.com/openjdk/jdk/tree/master/src/hotspot) and [JEP 310 CDS](https://openjdk.org/jeps/310): tiered compilation, class-data sharing, and startup restoration.
- [.NET runtime](https://github.com/dotnet/runtime/tree/main/src/coreclr) and [compilation configuration](https://learn.microsoft.com/en-us/dotnet/core/runtime-config/compilation): ReadyToRun, tiered compilation, and PGO.

### VMs, compilers, types, and value representation

- [Lua 5.4 source](https://www.lua.org/source/5.4/) and [LuaJIT source](https://github.com/LuaJIT/LuaJIT/tree/v2.1/src): compact VMs, `TValue`, trace JIT, guards, and exits.
- [CPython source](https://github.com/python/cpython/tree/main/Python) and [PEP 659](https://peps.python.org/pep-0659/): interpreter dispatch and adaptive specialization.
- [rustc-dev-guide](https://rustc-dev-guide.rust-lang.org/) and [rustc incremental queries](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation.html): dependency-granular compilation caching and invalidation.
- [LLVM ORC v2](https://llvm.org/docs/ORCv2.html) and [JITLink](https://llvm.org/docs/JITLink.html): lazy materialization, symbol resolution, and concurrent JIT linking.
- [Swift compiler and runtime source](https://github.com/swiftlang/swift), [Swift concurrency model](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/concurrency/), and [Zig compiler source](https://github.com/ziglang/zig): ownership and isolation, async resumption, explicit allocation, and error propagation.

### Performance diagnosis and benchmarking

- [Node.js diagnostics](https://nodejs.org/en/learn/diagnostics) and [Node flame graphs](https://nodejs.org/en/learn/diagnostics/flame-graphs): production-path sampling.
- [Go diagnostics and pprof](https://go.dev/doc/diagnostics) and [Linux perf](https://perf.wiki.kernel.org/index.php/Main_Page): CPU, heap, blocking, lock, and sampling tools.
- Keep VJ measurement evidence separate from the external-source shelf: HTTP and Node comparison data (unavailable retained target: `evidence/vj-default-http-node-runtime-2026-09-25/`) and [JIT symbol-mapping experiment](evidence/vj-jit-code-map-2026-09-25/). Raw profiles and benchmark files are evidence attachments, not conclusions; link conclusions to the relevant analysis document.

## Resource governance

The network index is the single entry point for network-stack material. The general performance index should retain cross-domain mechanisms and current VJ bottlenecks without duplicating migration records. Keep raw evidence under `docs/plan/evidence/` or `docs/research/evidence/`, and explain how to locate it from the relevant topic index.

1. Prefer official documentation, source code, and papers. Use third-party articles only as search leads.
2. `main`, `master`, and `latest` are rolling references. Record the exact version or tag, commit, file, and symbol used for every design conclusion; a rolling URL is not versioned evidence.
3. Map every adopted external mechanism to a current VJ code path, cost assumption, semantic or ownership constraint, and reproducible experiment. If it cannot change a VJ decision, keep it on the background shelf rather than the active work queue.
4. Track each resource as `candidate` (unread), `checked` (source or document and version verified), `adapted` (a VJ design decision recorded), or `validated` (implementation and equivalent benchmark verified). Reading is not adaptation; completing a design is not a performance improvement.
5. Preserve old research and benchmarks as historical records. Recheck conclusions affected by code, toolchain, or Node/V8 version changes before reusing them.

## Current reading order

1. Complete owner/worker attribution and CPU self-time for the matched workload; select the largest real hotspot first.
2. Read official source code for the runtime relevant to that hotspot instead of surveying languages without a concrete question.
3. Write a falsifiable VJ architecture proposal and cost model before selecting implementation boundaries.
4. Verify correctness, VM/native consistency, and the default product path, then run a counterbalanced equivalent benchmark.
5. Record evidence, reasons for adopting or rejecting external mechanisms, and the next root cause in the root-cause checkpoint. This file remains a navigation index.
