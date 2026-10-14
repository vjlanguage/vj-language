# VJ Core Language Reset Proposal

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-24
**Status:** Evidence-backed design proposal; no source-level compatibility change is authorized by this document alone.
**Scope:** language semantics, compiler/runtime boundaries, and the mechanisms that determine ordinary `vj run app.vj` behavior.

## Why reconsider the design

VJ has accumulated a broad language and runtime surface, but breadth is not the
same as a coherent kernel. The current AST independently represents tuples,
dynamic objects, typed structs, interfaces, impl blocks, macros, comptime,
exceptions, and workflow controls. Runtime concurrency also has both a
`VjTask`/scheduler surface and a Promise/event-loop surface. These mechanisms
may each be defensible, but their combined semantic and implementation cost has
not been justified by a single product-level language model.

The current `vjblog` default-lane trace also shows that architecture, rather
than syntax count, is the immediate performance concern: it selected a linked
image, spent about 10 ms loading call-type graphs and async resume metadata,
then materialized hundreds of functions around listener readiness and the
first health request. The request benchmark subsequently failed with an
`ECONNRESET`; it does not establish a performance comparison. This is evidence
to redesign the artifact/runtime boundary before treating feature deletion as
a speed optimization.

## Design principles to adopt

Borrow mechanisms, not syntax or whole-language identities:

| Source | VJ design constraint |
|---|---|
| Rust | Make ownership, absence, and recoverable failure distinct at typed boundaries; do not import borrow checking into a GC language unless real VJ programs require it. |
| Go | Keep interfaces small and concurrency mechanisms understandable; avoid putting schedulers, I/O, and framework behavior into the core language. |
| Lua | Keep the embeddable kernel small, use a compact runtime value model, and make host extension a first-class boundary. |
| Swift | Scope child work and cancellation to an owning task; async suspension must preserve actor/event-loop ownership and value lifetime. |

The common design goal is a compact, composable kernel with explicit costs and
one implementation path per semantic operation. No source language is a
blueprint to copy wholesale.

## Feature triage: current disposition

These are review dispositions, not claims that a syntax form is worthless.
Before any removal, collect use evidence from shipped VJ code/examples and
representative products, then compare the feature's unique expressiveness and
maintenance/runtime cost.

| Feature/mechanism | Evidence in this checkout | Proposed disposition | Decision evidence still required |
|---|---|---|---|
| `comptime` and user macros | Separate AST/grammar and evaluation/expansion subsystems; grammar audit records incomplete comptime value kinds and an unexpanded macro call boundary. | **Merge or defer.** Keep one constrained compile-time facility initially; suspend general macros until hygiene, diagnostics, and artifact invalidation are complete. | Search real source usage; enumerate semantic/codegen owners; prove whether macros express anything comptime cannot. |
| `VjTask` scheduler and Promise/event-loop | Both are present in runtime headers/implementation; native I/O work settles Promise values while a separate scheduler/task ABI exists. | **Unify public async ownership.** Choose one task/future lifecycle and cancellation model; keep event loop and worker pool as scheduler backends, not competing public models. | Audit every public VJ API and embedding ABI; benchmark one representative async server and CPU worker task. |
| `throw`/`try` and `Result`/`Option` | Both language exception AST nodes and canonical typed outcomes exist. | **Clarify roles, then reduce overlap.** `Result`/`Option` for expected outcomes; reserve exceptions for propagation of exceptional failures, or retire exceptions if usage and interop prove they are unnecessary. | Audit throw/catch usage, error wrapping cost, VM/native parity, and foreign-function behavior. |
| dynamic object and typed struct | AST and documented semantics intentionally distinguish JSON-backed dynamic objects from typed nominal records. | **Keep distinct representations, unify interop.** This is a real gradual-typing boundary, not redundant syntax; eliminate accidental `any` widening and duplicate conversion paths. | Measure object/struct frequency and allocation/lookup costs in product paths. |
| tuple, array, struct | Different homogeneous, positional heterogeneous, and named nominal semantics are represented. | **Keep only if each has a stable type/runtime contract.** Prefer tuple lowering to a compact fixed aggregate; do not route it through dynamic object allocation. | Usage and layout audit; generic return ergonomics; allocation and GC cost. |
| C-style `for` and `for-in` | Both are distinct AST statement kinds alongside `while`. | **Candidate for syntax reduction.** Keep `while` and collection iteration as primitives; decide whether C-style `for` is only sugar after formatter, diagnostics, and migration usage are counted. | Source usage, parser/formatter complexity, loop lowering equivalence. |
| workflow control forms | AST currently has 17 workflow-control kinds alongside general control flow. | **Strongest domain-boundary candidate.** Move orchestration policy to a workflow package/DSL unless real language-level semantics require dedicated syntax; do not charge every VJ user for one product domain. | Identify production users, persistence/replay guarantees, and which controls cannot be expressed as library constructs. |
| language kernel vs stdlib/framework | Many APIs and effects currently cross compiler, runtime, stdlib, and framework layers. | **Keep the kernel minimal.** Core defines values, types, functions, modules, control flow, and task suspension; HTTP, DB, file/process, workflow and framework APIs stay in separately initialized packages. | Verify imports are side-effect-free and cold-start cost is paid only for used packages. |

## Target architecture

1. **One semantic IR as the contract boundary.** Parsing, semantic analysis,
   optimization, bytecode, baseline code, native tiers, and startup images must
   consume versioned semantic identities and layouts. AST shapes and legacy
   ABI structs are not runtime contracts.
2. **One canonical value representation per semantic type.** Scalars and small
   fixed aggregates are unboxed where safe; dynamic values use an explicit
   tagged boundary; managed references have one GC-visible layout descriptor
   shared by interpreter, JIT, async continuation, and native ABI.
3. **Artifact restore is the ordinary execution path.** Source is compiled to
   a validated module graph/image. A normal unchanged `vj run` validates and
   restores that artifact without whole-program semantic analysis, eager
   function-body loading, or first-request compilation. Invalid artifacts
   fail closed to source compilation.
4. **Cheap baseline, lazy optimized code.** Every callable gets a small stable
   entry; unrelated bodies stay unmaterialized. Startup closure is explicit.
   Optimization is guided by measured hotness and has complete deoptimization
   and continuation maps.
5. **One async model.** Public async values have one ownership/cancellation/
   completion contract. Event-loop and blocking worker-pool execution are
   implementation services. Structured child work cannot outlive its scope
   unless explicitly detached.
6. **Packages own effects.** Importing types/functions does not start listeners,
   workers, database connections, or filesystem work. Core, runtime, package,
   and framework initialization are explicit layers.

## Migration and validation sequence

1. Build usage inventory from all first-party `.vj` sources and public API
   examples, classifying grammar, semantic rule, runtime representation,
   VM/native owner, test obligations, and artifact impact for each feature.
2. Freeze additions to candidate-overlap features during the review. Do not
   change released syntax until each candidate has a usage count and a
   smallest-core replacement proposal.
3. Resolve correctness blockers first: shared hydration ownership, async root
   maps, and the observed HTTP reset. Add reproductions at the owning layer.
4. Rebuild the ordinary-run artifact contract, then rerun the exact populated
   `vjblog` and Node-equivalent benchmark with identical routes, database,
   payloads, concurrency, process lifetime, and complete response validation.
5. For each feature removal/merge, provide a migration diagnostic and run
   parser, semantic, VM/native, module, formatter, product, startup-image, and
   benchmark checks relevant to that feature. Remove dead compiler/runtime
   owners in the same migration rather than retaining hidden compatibility
   paths.

## Research sources

- Rust ownership: <https://doc.rust-lang.org/book/ch04-00-understanding-ownership.html>
- Go Effective Go (small interfaces and concurrency): <https://go.dev/doc/effective_go>
- Lua 5.0 implementation paper (register VM, table layout, closures, coroutines): <https://www.lua.org/doc/sblp2005.pdf>
- Swift structured concurrency: <https://docs.swift.org/swift-book/LanguageGuide/Concurrency.html>
- Swift task groups: <https://docs.swift.org/latest/documentation/swift/taskgroup/>

These sources support design constraints, not claims of VJ conformance. Only
VJ source changes, parity tests, startup traces, and equivalent product
benchmarks can establish outcomes.
