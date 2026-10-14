# Source Frontend and Module Graph Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-27
Status: Selected; Rust graph loader, import-declaration parser, mounted resolver, cycle validation, dependency-first initialization plan, and read-only checked-program publication implemented; product integration incomplete
Scope: Source loading, module identity, declaration collection, and eager semantic validation for one ordinary `vj run app.vj` invocation

## Decision

Build the replacement frontend around one compilation session that owns a canonical static module graph. Within a cold invocation, each source module is loaded, lexed, and parsed once. The frontend collects declarations for the complete graph before checking any body, then checks every body and produces a fully validated program representation before user code or user-visible side effects can begin.

The static source-import graph must be acyclic. Source modules are evaluated exactly once in deterministic dependency-first order; when a module has multiple source imports, their source order breaks ties. Host-interface modules contribute declarations but have no source body to evaluate. Within a source module, top-level variable initializers and executable statements run in source order after imported source modules finish. Function and type declarations are available across the complete graph before evaluation. A module's explicit top-level call, such as `main()`, is ordinary module code; the launcher does not call a function by name implicitly. A value read before its module-level initializer runs is a runtime initialization error.

The checked-program boundary is independent of the eventual execution engine. It may feed a bytecode interpreter, a native-code backend, or another selected backend. This decision does not choose among those engines, implementation languages, memory managers, schedulers, artifact formats, or persistent-cache policies.

Static imports define the initial graph. Dynamic code loading and its validation semantics are not selected by this decision.

## Evidence and transfer from mature implementations

The legacy VJ cold profile found parsing below 1 ms, source-interface preparation around 92–96 ms, and semantic analysis around 118–124 ms, with overlapping intervals. A separate profile attributed much of interface time to publication and declaration collection, but the remaining declaration-collection cost was not isolated. These measurements identify a legacy cost center; they do not prove that a particular replacement data structure fixes it. See the [current reset baseline](../research/evidence/vj-reset-current-baseline-2026-09-27/README.md).

Three mature designs inform this boundary:

- Go separates syntax parsing, type checking, construction of its compiler IR, and package import/export representation. Its compiler documentation describes type-checked source being converted into Unified IR. This demonstrates that semantic checking and backend-oriented IR need not share one mutable representation. VJ should not inherit Go's package format or compiler internals. See [Go compiler phases](https://go.dev/src/cmd/compile/README) and [Go Unified IR](https://go.dev/src/cmd/compile/internal/noder/README).
- Swift describes semantic analysis as producing a fully type-checked AST safe for code generation, then lowers it into SIL. This supports a hard checked-program boundary before execution and a separate lowering step. Its AST/SIL pipeline does not establish the best VJ backend. See the [Swift compiler architecture](https://www.swift.org/documentation/swift-compiler/).
- V8's Ignition uses compact register-oriented bytecode, and Sparkplug removes bytecode decode and dispatch overhead while keeping a compatible frame layout. This shows that frontend validation, compact executable representation, and a later execution tier can be separate concerns. VJ has selected eager static checking, so V8's lazy parsing/checking policy is not transferable. These sources do not select a VJ VM or tiering plan. See [Ignition](https://v8.dev/blog/ignition-interpreter) and [Sparkplug](https://v8.dev/blog/sparkplug).
- Go initializes imported packages before importers and rejects import cycles; Node evaluates static module dependencies before the importing module and specifies cycle behavior through module records and strongly connected components. VJ adopts dependency-first evaluation but rejects cycles for a smaller, deterministic initialization contract. It does not copy Go's package-level dependency analysis or Node's cyclic-module machinery. See the [Go initialization specification](https://go.dev/ref/spec#Program_initialization_and_execution) and [Node ECMAScript module documentation](https://nodejs.org/api/esm.html).

## Rejected first-step alternatives

### Per-import interface promotion

The legacy design repeatedly exposed interfaces through import relationships and publication steps. Its measured profile makes this a poor default for the replacement's first owner: it risks retaining the same cross-module work and ownership shape that must be investigated. It is not a proven root-cause fix to merely replace the container or memoize the old promotion pipeline.

### Independent module frontends without a graph owner

Parsing and validating each file through separate module-local entry points makes canonical identity, cycles, import diagnostics, and whole-program validation harder to enforce. Parallelism can be added after graph and declaration invariants are fixed; it is not the first ownership model.

### Execution before all checking completes

This conflicts with the selected language rule: a semantic error in an uncalled body in the static import graph must prevent `main` and all user-visible effects.

These alternatives may be reconsidered only with evidence and without reintroducing a permanent duplicate frontend path.

## Component contract

### Inputs

- One entry source path supplied to ordinary `vj run app.vj`.
- A source resolver that maps each static import to one canonical source identity or a deterministic diagnostic.
- The selected VJ language-semantics version and target configuration.

### Output

A `CheckedProgram` containing the complete validated static import graph, semantic facts, and initialization plan required by a backend. It is immutable after publication and borrows the owning `CompilationSession`, keeping source, syntax, and semantic identities alive without self-referential storage. The current publisher accepts only language forms whose semantics are implemented and diagnoses unsupported forms. No backend may receive a partially checked graph.

### Ownership and lifetime

- One compilation session owns source buffers, source spans, module records, syntax trees, interned names, symbol/type identities, diagnostics, and checked-program data until lowering or execution has consumed them.
- Cross-module references use compilation-session IDs or stable indices, not pointers into containers that may reallocate.
- Module resolvers return a canonical source-path value. Canonicalization and mount-boundary validation happen once during resolution; graph identity lookup, source loading, and parsing consume that canonical value without repeating path normalization.
- Source bytes and syntax data are immutable after parsing. Mutation is confined to explicit phase-owned tables.
- Session-local identifiers are not persisted across invocations. A future artifact format must define independent stable identity and validation rules.
- `CheckedProgram` borrows its `CompilationSession`; graph, semantic analysis, and type identities therefore share one lifetime. Consumers receive shared references only, and cannot mutate the published result through this API.
- Parallel work is permitted only where each task has disjoint mutable ownership; shared declarations become read-only after the declaration barrier.

### Required phase barriers and invariants

1. **Load:** resolve the transitive static-import closure; canonical identity deduplicates aliases to the same source. Reject source-import cycles before checking or evaluation.
2. **Parse:** each canonical module is parsed at most once in this cold session. Syntax errors stop before semantic analysis or execution.
3. **Declare:** collect module declarations and establish symbol identities for the complete graph before checking bodies. Duplicate or ambiguous declarations receive deterministic source diagnostics.
4. **Check:** check every body in every module in the graph, including bodies never called at runtime. Unresolved names, invalid types, or other selected static errors stop the invocation.
5. **Plan:** compute one deterministic dependency-first initialization order. A failed cycle check or any later phase failure prevents publication.
6. **Publish:** only a fully checked graph and its initialization plan become a `CheckedProgram`. Runtime initialization and effects happen after this boundary.
7. **Lower/execute:** backend work may be deferred by function only if it cannot change static diagnostics or allow user code to run before validation completes. Evaluate source modules in the published order and their top-level items in source order.

Diagnostic order is deterministic by canonical source identity, source span, and diagnostic kind. Module-initialization semantics are fixed by the dependency-first plan above; the runtime must not evaluate a partial graph.

## Failure model

- Missing imports, ambiguous module identities, syntax errors, duplicate declarations, and semantic errors are compile failures with source locations.
- Static source-import cycles are compile failures with a deterministic cycle path and source location.
- I/O failures while loading source are distinct from language diagnostics.
- Cancellation or resource exhaustion aborts the compilation session; it cannot publish a partial checked program.
- A backend rejection or lowering failure is not reclassified as a source semantic error.
- No runtime listener, database mutation, module initializer, or other user-visible effect may occur after a failed load/parse/declaration/check phase.

## Replacement and deletion sequence

1. Preserve legacy behavior only as a differential oracle; do not call its parser, symbol tables, interface pack, or VM from the replacement.
2. Implement the replacement session and graph contract as a separately owned component.
3. Route fixtures through the ordinary product command only after source semantics and deterministic diagnostics pass.
4. Add the first representative application only after its required language/runtime capabilities are defined and implemented.
5. Remove each superseded production owner only after the replacement component passes the corresponding semantic and application gates. No permanent compatibility adapter or parallel product frontend is allowed.

## Acceptance gates

### Correctness gate

A shared fixture set must establish:

- transitive static imports are resolved deterministically;
- aliases to the same canonical source do not parse or declare it twice;
- declarations across modules are available before body checking;
- errors in called and uncalled function bodies fail before the entry function and before effect sentinels;
- a valid checked program is immutable after publication;
- diagnostics are byte-for-byte stable across supported frontend worker counts;
- cancellation or any phase failure never publishes a partial `CheckedProgram`.
- A diamond dependency initializes its shared dependency once and before both importers.
- Import-cycle fixtures fail before module initialization or effects.
- Top-level executable statements receive the same name/type checking as function bodies; an invalid top-level call fails before module execution.

### Structural gate

A diagnostic build must report one source-load and one parse event per canonical module for a cold invocation. Resolver output must be canonical before it enters the graph, so the graph does not canonicalize the same import path again. Declaration collection may visit each declaration once per owning module; it may not rebuild and republish a module interface at each import edge. These structural checks verify the intended owner boundary; they are not performance claims.

### Performance gate

The component is not accepted on structural counters alone. Measure source-to-first-valid-result and source-to-application-ready on a representative, request-equivalent application through ordinary `vj run app.vj`. Use the same application/Node oracle, at least ten interleaved pairs, and the active per-metric statistical gates. Attribute time without instrumentation in scored runs. If the graph/session redesign does not reduce the measured dominant cost or causes another metric to fail, profile the new path and revise the design.

## Open decisions deliberately left open

- The host implementation language/build graph are selected as Rust/Cargo in the [implementation-language decision](vj-replacement-implementation-language-decision-2026-09-27.md). The full language parser and checked-program representation remain unimplemented.
- Exact static type system, inference boundary, and generic semantics.
- Checked-program representation and whether it is directly executable.
- Interpreter, baseline compiler, optimizing compiler, and their required tiers.
- Value representation, object model, ownership/GC strategy, and FFI boundary.
- Async/task semantics, scheduler topology, and blocking-I/O policy.
- Standard-library implementation language and package distribution.
- Artifact format, validation, and ordinary `vj run` hot-path behavior.
- Cross-platform/profile/test parity requirements for the replacement toolchain.

Each open decision must be selected by a workload that can distinguish its alternatives, not by familiarity with the legacy implementation.
