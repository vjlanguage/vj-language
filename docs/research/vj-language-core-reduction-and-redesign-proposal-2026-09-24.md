# VJ Language Core Reduction and Redesign Proposal

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Initial evidence-based proposal; no syntax removals authorized by this document alone
**Date:** 2026-09-24
**Purpose:** Start a root-level review of VJ's language surface and implementation architecture against the active goal: ordinary `vj run app.vj` must reach Node.js-class startup and runtime performance on equivalent workloads.

## Decision premise

Do not add a feature merely because another mainstream language has it. Keep a feature only when it has a distinct user problem, a coherent semantic owner, implementation support across the complete pipeline, and evidence that its cost is justified. A syntax spelling, AST node, grammar rule, design contract, or completed checklist is not evidence of product value by itself.

The language should have one semantic mechanism for each concept. Where multiple surfaces encode the same concept, choose a canonical one and migrate callers instead of preserving aliases indefinitely. Keep compatibility decisions separate from target architecture decisions.

## Findings from the current repository

The current complexity budget records 51 lexer keywords, 46 operator-like tokens, 123 grammar tokens, 83 grammar rules, and three metaprogramming layers (`preprocessor`, `macro`, `comptime`). The AST separately represents nullable and union types, pointer and reference types, ordinary object literals and struct literals, destructuring and match patterns, and multiple loop forms. These are confirmed surface/implementation distinctions, not yet proof that every distinction is useless.

The foundation contract explicitly favors a small gradual GC language and says it does not promote borrow checking, HKT, or reflection-first APIs into the core. That makes a partial Rust ownership system, or pointer/reference syntax without safe VM semantics, especially suspect. The current standard-library design rules already prescribe a smaller, capability-oriented, demand-loaded library; the language core review should apply the same test to syntax, types, and runtime mechanisms.

### First-party source usage check (2026-09-24)

This is a bounded repository check over `stdlib/`, `examples/`, and `vjblog/`, not a claim about external downstream users:

- `undefined` occurs in zero `.vj` files across those three trees. Its only direct literal contract asserts `undefined == null`; historical grammar evidence says it is parsed to the existing null AST/runtime value, and missing fields also read/serialize as null. This is a high-confidence removal candidate, subject to checking external source compatibility and updating fixtures/tooling.
- Language-level `macro` declarations/invocations occur in tests, not the stdlib or vjblog. First-party examples instead include an old C-style `#define` preprocessor demo. Therefore three-layer metaprogramming is not a demonstrated production requirement. The preprocessor is the clearest candidate to move to build configuration or remove; language macros and `comptime` need a separate value/implementation-cost decision because their test contracts cover real distinct semantics.
- `comptime` occurs in zero VJ sources in `stdlib/`, `examples/`, and `vjblog/`. It has extensive test-only contracts, so lack of first-party use is evidence for optionality, not proof that its semantics are wrong.
- `fn` is not unused: eight example `.vj` files use it as a declaration spelling. The core library and vjblog use `func`. Its own token contract labels it an alias, so migrate the examples and retain one canonical declaration spelling if no external compatibility requirement appears. Function-type syntax must be inventoried separately; it currently accepts both `func(...)` and `fn(...)` too.
- Pointer and reference types are real compiler surface, not parser-only dead code: they flow through semantic/type checking, IR, module semantic serialization, reflection metadata, and type-composition tests. The stronger issue is scope mismatch: the grammar contract explicitly says value-level address/dereference are rejected and borrow checking is not part of the foundation. Candidate decision: remove the public `*T`/`&T` forms until a complete user-facing ownership/FFI model exists, while retaining only internal ABI metadata if required.
- The workflow controls have parser, semantic, formatter, and Workflow IR owners. They are substantial implementation, not unused syntax. Their placement in the always-on general-language core remains a strategic review question because they are domain-specific, but moving them would require an explicit language product decision and a separate grammar/tooling boundary.

The counts above come from current source searches and the corresponding normative tests/contracts. They are screening evidence only: repository examples are not customer telemetry, and no feature should be removed solely because a grep count is low.

## Removal and consolidation candidates

| Candidate | Initial disposition | Evidence and decision test |
|---|---|---|
| `fn` alias beside `func` | Remove alias after migration | The complexity budget calls it a compatibility alias. Search source, examples, generated code, and external API fixtures; if it has no distinct semantics, keep one spelling. |
| `undefined` beside `null` | Remove the `undefined` spelling | The parser maps it to the existing null AST/runtime value; missing dynamic fields and JSON serialization also collapse it to null. No first-party source in `stdlib/`, `examples/`, or `vjblog` uses the spelling. Update tests/docs/tooling and check external compatibility before removal. |
| Nullable type syntax plus union types plus `Option<T>` | Consolidate | These can overlap in expressing absence/alternatives. Select one canonical typed sum/optional representation and lower it consistently. Keep general unions only if real code needs open, non-enum unions and the runtime can represent them without pervasive dynamic dispatch. |
| Preprocessor + language macros + `comptime` | Remove the C-style preprocessor from the language; separately review macro and comptime placement | The budget records three mechanisms. Shipped first-party language code has no language-macro or comptime users; the examples' preprocessor demo is tutorial/test material. C macros also duplicate constant/configuration work better owned by the build system. Macro and comptime contracts are real, so decide their fate only after measuring user value and compiler/tooling cost. |
| C-style `for (...)` | Remove; retain `while` and `for-in` | `while` expresses counted loops, while `for-in` has real stdlib/vjblog/example use. C-style syntax appears once in first-party examples and nowhere in stdlib/vjblog. Its syntax and parse branch do not establish unique expressiveness. |
| Pointer/reference type syntax in a GC language | Restrict to explicit unsafe/FFI boundary or remove | The AST can parse both, while the foundation contract defers borrow checking and VJ objects are GC-managed. No user-level raw pointer/reference should survive without a complete lifetime, aliasing, GC relocation, and VM/native parity contract. |
| Object/map literals versus struct literals | Clarify or consolidate construction syntax | Dynamic maps and typed records are useful different runtime values, but their syntax should not create ambiguous inference or parallel property semantics. Measure source usage and inspect lowering before deciding whether one syntax can serve both with explicit type context. |
| Operator overloading, accessors, and other convenience syntax | Demote or remove if they add no unique abstraction | Require ordinary library/operator implementations to compose predictably and compile without special semantic paths. Keep only if real clients gain material clarity and the cost model remains transparent. |
| Recoverable `Result` failures mixed with `throw/try` | Keep one public recoverable-error path | Existing stdlib rules say recoverable API failure uses `Result`/`Option`, while thrown/fatal errors cover invariants and programmer misuse. Audit current APIs and exceptions against that distinction; remove public APIs that report the same ordinary failure through multiple canonical forms. |
| Large native workflow control family in general AST | Reconsider language-core placement, not presumed deletion | Workflow syntax has an accepted language plan and must not be removed by generic taste. Audit whether its constructs are a coherent language capability or a domain DSL that belongs in a separately loaded compiler/runtime package; decide only with workload and user evidence. |
| Reserved but unsupported syntax (`new`, `delete`, `typeof`, `instanceof`, accessors, static declarations, value pointers) | Remove reservations unless a dated accepted proposal owns them | Dead reservations consume names and confuse the language contract without providing a working feature. |

Given the source-level evidence above, `undefined` should advance from “merge candidate” to “remove candidate”: the language already defines it as the `null` value and no first-party VJ source depends on the spelling. `fn` should advance to “migrate to canonical spelling,” not “unused.”

These are candidates, not a deletion list. Before any breaking change, produce a corpus inventory: compiler implementation, canonical standard library, examples, tests, docs, workflow grammar, and downstream application usage. Mark each row as `keep`, `merge`, `move above core`, `deprecate`, or `remove`, with owner and migration evidence.

## Target architecture direction

The target should combine mechanisms, not splice language identities together:

1. **Small syntax and one semantic model.** Parse into a source-spanned AST, resolve names and types once into a canonical typed HIR, and lower all execution lanes from that representation. Remove parallel parser/AST compatibility paths when they do not own unique semantics.
2. **A focused static/dynamic boundary.** Keep gradual typing only where it materially improves scripting and embedding. Statically known code should carry concrete layouts and call targets into code generation; dynamic values should stay at explicit interop/reflection boundaries rather than infecting ordinary calls and containers.
3. **One value/runtime ABI.** Define object, closure, error, resource, and async activation layouts once and consume them from interpreter, baseline/native code, startup image, and FFI. Do not duplicate ownership transitions in each subsystem.
4. **GC for language values; explicit scopes for external resources.** Do not imitate Rust's borrow checker halfway while retaining incompatible pointer semantics. Apply Rust's ownership clarity at native resource boundaries; use lexical close/defer or typed owner capabilities where they can be enforced without redefining all VJ values.
5. **One asynchronous execution contract.** Preserve `async`/`await` only if the measured product workloads need it, with one owner scheduler, one continuation representation, structured cancellation/shutdown, and no hidden blocking on the listener loop. Borrow Go's small concurrency vocabulary and Swift's isolation principle only if VJ can enforce the corresponding guarantees.
6. **Lua-inspired embeddable core, not Lua syntax.** Keep runtime initialization, host ABI, allocator, and module registration demand-driven. A minimal program should not initialize unused frameworks or providers.
7. **Resumable compilation and explicit tiers.** The ordinary launcher should restore the latest valid staged artifact, then execute a low-cost baseline; lazy optimization may follow off the request-critical path. Startup images, portable bytecode, baseline machine code, and optimized machine code must have distinct identity and invalidation.

Rust, Go, Lua, and Swift do not offer interchangeable kernel parts. Rust ownership is coupled to a static type/borrow model; Go's scheduler is coupled to goroutines, channels, and runtime stack management; Lua's compact register VM is coupled to dynamic values and a deliberately small C embedding ABI; Swift actors rely on isolation and sendability checking. VJ must choose the invariants it can enforce end-to-end rather than adopt isolated syntax from each.

## Required investigation before architecture freeze

1. Profile equivalent real VJ/Node workloads by process startup, listener readiness, first request, steady-state request phases, allocation/GC, and tier transitions. Obtain request-level CPU stacks (or equivalent sampling profiles); wall-clock throughput alone does not explain which architecture to change.
2. Reproduce and fix the current mid-tier-enabled request stall before using that lane for performance conclusions. A runtime that can strand requests is not a valid baseline.
3. Inventory all syntax and runtime mechanisms against real first-party and downstream use. Include build complexity, code size, test matrix size, compile time, startup cost, and dynamic dispatch cost, not only source line counts.
4. Compare only the mechanisms relevant to measured bottlenecks against primary sources for V8/Node, Rust, Go, LLVM, JVM, Swift, Zig, LuaJIT, CPython, and .NET. Record the source, invariant, VJ adaptation, and evidence required; do not repeat broad surveys without changing an implementation decision.
5. Publish a target architecture and staged cutover plan only after the baseline profile and surface inventory. Then implement a vertical slice from `vj run` through artifact restore, runtime initialization, representative async work, and real request completion before expanding the migration.

## Primary references reviewed for the initial direction

- Go FAQ: design goals emphasize reducing clutter and keeping concepts orthogonal: <https://go.dev/doc/faq>
- Effective Go: small composable interfaces and its concurrency model: <https://go.dev/doc/effective_go>
- Swift Language Guide: actor isolation and sendability are enforced as part of its concurrency model: <https://docs.swift.org/swift-book/LanguageGuide/Concurrency.html>
- Lua 5.4 Reference Manual: compact bytecode VM, automatic memory management, and library embedding: <https://www.lua.org/manual/5.4/manual.html>
- Rust Book: ownership is the foundation for memory safety without a tracing collector: <https://doc.rust-lang.org/book/ch04-00-understanding-ownership.html>

## Current conclusion

There is enough evidence to start reducing duplicate or unsupported surface area, but not enough to publish a final delete list or freeze a replacement architecture. The largest immediate blocker to a defensible architecture decision remains an attributable production-path profile and a stable default-tier reproduction. Feature count is not the performance diagnosis; the inventory determines what VJ can simplify, and profiling determines which runtime boundary is currently costing the most.

## Cross-layer review correction — 2026-09-24

A follow-up source search confirms eight first-party example files contain 52
`fn` declarations; this is still confined to examples and supports a planned
canonical-spelling migration, not a claim that the spelling is unused. The same
search found no `undefined` or `comptime` token in `stdlib/`, `examples/`, or
`vjblog`, and one C-style `for` loop in a tutorial. These are source-usage
observations only; tests and downstream consumers remain separate compatibility
surfaces.

The pointer candidate needs a sharper boundary than “remove public pointer
syntax.” The standard library currently exports VJ declarations such as
`httpFrameMethod(frame: *any)` and `httpResponseText(sink: *any, ...)` in
`stdlib/std/net.vj`, and Express documents a native listener callback with
`(frame: *any, sink: *any)`. These are live interop-facing source contracts,
even though the grammar rejects ordinary value-level address/dereference
operations and the foundation defers general borrow checking. Therefore a
source-level grep that ignores framework and test contracts would give a false
“dead feature” result.

This exposes a more actionable architecture inconsistency: low-level pointer
types have leaked into a public standard-library surface despite the normative
stdlib rule that `any` and raw resource handles belong at the FFI boundary, not
in canonical APIs. The target review should decide whether these signatures
become compiler/runtime-owned callback ABI types behind a typed VJ-facing
abstraction, or whether VJ intentionally adopts a complete borrowed-value
contract. Do not remove pointer types from the type system until that ownership
and native-callback path has a replacement with VM/native parity. No performance
benefit is claimed from this cleanup decision.

## Whole-kernel redesign recommendation — 2026-09-24

The requested direction is a coherent redesign of the language kernel, not a
feature-by-feature attempt to match other languages. The proposal is to make
VJ a small gradual, GC-managed language with a statically compiled fast path,
an explicit dynamic/FFI boundary, and one resumable execution model. This is a
target design to validate against profiles and compatibility evidence; it is
not an assertion that each mechanism below is already the measured bottleneck.

### Proposed core surface

Keep the concepts that form a useful general-purpose kernel: modules and
functions, lexical bindings, records and tagged sum types, closures, ordinary
control flow, iteration over collections, gradual typing at dynamic boundaries,
and `async`/`await` for nonblocking work. Keep GC for ordinary VJ values and
typed `Option`/`Result` APIs for absence and recoverable failure. Preserve
these only with one semantics and one complete VM/native implementation.

Advance these items as actual removal/consolidation proposals, each requiring
the documented corpus, downstream-compatibility, and migration checks:

| Proposed change | Reason | Required guard |
|---|---|---|
| Remove `undefined` as a distinct spelling/value | Current evidence says it collapses to `null`; it adds no third semantic state | Verify serialized artifacts, reflection, diagnostics, docs, and downstream sources before deleting the spelling |
| Canonicalize `func`/`fn` to one spelling | The alias has no separate semantics and duplicates grammar/tooling surface | Migrate all examples/tests/docs and verify generated/embedded VJ source |
| Remove the C-style preprocessor from VJ source | Build configuration and constants should have one owner; `#define` is a separate metaprogramming route | Replace the tutorial fixture with supported build-time configuration or ordinary VJ constants |
| Choose at most one compile-time metaprogramming system | `macro` and `comptime` overlap with each other and the preprocessor while multiplying parser, diagnostics, IDE, and serialization work | Compare real users/tasks and compiler cost; if retained, specify one hygienic model and delete the other mechanisms rather than aliasing them |
| Remove C-style `for` if corpus/downstream use confirms no unique need | `while` and collection iteration already cover the two common loop intents | Migrate the tutorial and verify `continue`, scope, and desugaring semantics |
| Remove source-visible raw pointer/reference forms from ordinary VJ APIs | They promise ownership/lifetime behavior that the GC language does not currently enforce | First move native callback/resource contracts behind a typed ABI boundary and prove VM/native parity; never strand `stdlib/std/net.vj` callers |
| Collapse overlapping nullable, union, and optional representations | Multiple absence/alternative encodings create type-checker and value-layout branches | Choose one typed `Option<T>` representation; retain general tagged unions only if corpus use proves they are distinct and lowering is uniform |
| Remove unsupported reserved words and syntax | Names reserved for unimplemented concepts burden the contract without working behavior | Check external parser compatibility and the accepted grammar task queue |

I recommend **not** deleting gradual typing, GC, async/await, closures, or
workflow controls by taste. Dynamic typing and GC define VJ's product identity;
async/await is part of the accepted concurrency contract; workflow controls
have an active grammar queue. They may move behind optional layers only through
their owning evidence and task gates. Likewise, do not import Rust borrow
checking, Go goroutine syntax, or Swift actors as decorative partial features.

### Proposed implementation kernel

1. **One frontend meaning:** source + module graph -> parser AST -> name/type
   resolution -> canonical typed HIR. HIR owns resolved call targets, value
   layouts, effects, and source locations. Bytecode, baseline code, native
   code, diagnostics, and reflection consume that same meaning; no product
   entry point gets a second semantic pipeline.
2. **One execution ABI:** define canonical function frames, closure captures,
   dynamic values, records, errors, async activations, and GC root metadata.
   Interpreter and generated code share frame identity and runtime builtins.
   This avoids each tier inventing its own object/call/await rules.
3. **Two value lanes, explicit at boundaries:** statically resolved code uses
   concrete layouts and direct calls; unknown/dynamic values use one tagged
   representation and checked boundary operations. Do not let `any` leak
   through normal typed library APIs. Keep GC for language objects; use
   explicit owner/close/cancel rules for sockets, database handles, tasks, and
   other external resources.
4. **A deliberately small tier pipeline:** validated startup image or linked
   artifact -> runtime restore -> low-overhead baseline execution -> optional
   lazy optimization. Use portable bytecode as a stable semantic baseline and
   consider a fast compiler from bytecode only if profiles show interpreter
   dispatch is material. Share one frame layout and builtin implementation
   across interpreter and compiled tiers. Optimizer work stays off startup and
   first-request critical paths.
5. **One async ownership model:** one canonical continuation/activation format
   and one owner scheduler per VM. IO completion may arrive from workers but
   resumes on the VM owner boundary. Cancellation, shutdown, and resource
   transfer are part of the contract, not separate callback conventions.
   Borrow Swift's enforced isolation principle only where VJ's checker can
   state the same invariant; borrow Go's scheduler decomposition only where
   the profile shows scheduling/stack costs justify it.
6. **Incremental build products:** dependency-granular compiler queries feed
   separately versioned module artifacts, startup images, portable bytecode,
   and native tiers. A regular unchanged `vj run` resumes from the latest
   valid product and never reparses merely to rediscover it.
7. **Small host/runtime boundary:** follow Lua's library-first embedding
   discipline: core VM initialization, host ABI, allocator, and module loading
   remain small; optional standard-library providers initialize only when
   selected. Separate language core, runtime, stdlib, drivers, and frameworks.

This is a **single destination architecture**, not a proposal to maintain two
production runtimes indefinitely. Migration should cut over in vertical slices
with differential correctness checks; once a slice has equivalent semantics,
remove its obsolete owner and compatibility path.

### What the reference implementations actually contribute

| System | Mechanism worth adapting | Mechanism not to cargo-cult into VJ |
|---|---|---|
| Rust | Ownership clarity at native-resource boundaries; query-based incremental compiler work; errors/contracts that make invalid states hard to express | Borrow checker or raw-pointer semantics without redesigning VJ's GC and gradual type model |
| Go | Simple orthogonal concepts, small interfaces, explicit runtime/GC costs, scheduler separated from OS threads | Goroutine/channel syntax or Go's all-AOT assumptions without demonstrating VJ workload need |
| Lua | Compact register VM, shared C embedding boundary, focused core and table-oriented dynamic values | Register bytecode as a guaranteed speedup; VJ's static/gradual values and optimized tiers have different costs |
| Swift | Isolation and sendability as checkable concurrency contracts; async suspension distinct from blocking | Actor syntax without compile-time isolation enforcement or cross-task value rules |
| V8/Node | Cheap baseline tiers and shared frame/builtin semantics; real-world startup work matters even when peak JIT is excellent | Adding tiers as independent subsystems without a measured tier gap and a single deoptimization/frame contract |

Go emphasizes reducing clutter and orthogonal concepts and describes the
runtime as GC/concurrency/stack support around AOT code; Rust ownership is a
compile-time memory model rather than a drop-in runtime feature; Lua deliberately
combines a compact register VM with an embeddable library; Swift actors rely on
enforced isolation/sendability. V8's Sparkplug is relevant because it compiles
existing bytecode quickly and preserves interpreter frame layout, targeting
real-world startup and short-lived code rather than adding a benchmark-only
lane.

Primary sources: [Go FAQ](https://go.dev/doc/faq), [Rust Book: ownership](https://doc.rust-lang.org/stable/book/ch04-01-what-is-ownership.html), [Rust compiler incremental queries](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation.html), [Lua 5.4 source](https://www.lua.org/source/5.4/), [Lua 5.4 manual](https://www.lua.org/manual/5.4/manual.html), [Swift concurrency guide](https://docs.swift.org/swift-book/LanguageGuide/Concurrency.html), [Swift Sendable](https://docs.swift.org/latest/documentation/swift/sendable/), [V8 Sparkplug](https://v8.dev/blog/sparkplug), and [V8 Maglev](https://v8.dev/blog/maglev).

### Decision sequence

1. Freeze no public deletion yet. Complete the surface inventory, including
   downstream applications, generated source, serialized artifacts, grammar
   gates, and test-only semantics; publish keep/merge/move/remove decisions
   with an owner and migration path.
2. Establish a trustworthy ordinary-launch benchmark and request-level CPU
   profile. Correctness/stall failures invalidate a performance comparison;
   resolve those before using the workload as a speed baseline.
3. Select the largest measured cost and build one vertical slice through the
   proposed HIR/ABI/artifact/runtime path. Measure cold source, warm artifact,
   startup readiness, first request, steady-state throughput and latency,
   allocations/GC, and CPU stacks against the equivalent Node application.
4. Retain architecture changes only when the normal `vj run` path shows
   repeatable gains or when they close a demonstrated correctness contract.
   A syntax deletion alone is not counted as a performance win.
