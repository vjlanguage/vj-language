# Source Interface Ownership Redesign (2026-09-26)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Decision Status

This document records an architecture decision for the source interface and implementation hydration boundary. It is a design artifact, not an accepted performance result and not authorization to change runtime behavior before the listed correctness contracts are understood.

**Decision:** VJ must stop using a mutable `VJModule` as both the source parse owner, semantic interface, and executable implementation identity. Introduce a separately owned, immutable, loader-independent `ModuleInterface` in-memory product, and make implementation hydration consume that product without reparsing or recollecting dependency declarations. Keep source ASTs and implementation compiler state in separately owned products. Do not make finalized `VJModule` objects appear shallow again, and do not make `semantic_interface_only` double as an artifact-kind and lifecycle-state flag.

Do not create a second parallel interface file format. VJ already has semantic pack version 10 with indexed module records, a serialized type graph, import edges, exported symbols, source metadata, producer/compiler identity, and interface/dependency fingerprints. Evolve that representation only where its current coupling prevents independent interface ownership or invalidation.

The exact import-declaration CPU sub-operation remains unresolved. This design addresses a demonstrated ownership and duplicate-work defect; it does not claim that this defect accounts for the full source-cold startup gap. Its direct scope is source-cold compilation and artifact rebuilds. An unchanged ordinary `vj run` that selects a valid linked image should already bypass this frontend; this redesign is not evidence of faster no-op launch or sustained request execution. The remaining import-binding cost must be measured independently before assigning additional optimization scope.

## Evidence From the Current Implementation

The source-cold profile prepared 50 source interfaces across 112 dependency edges in 90.64 ms, with 117.41 ms reported for semantic analysis including that interval. A subsequent instrumented run found 22 source-load records across 18 paths during implementation hydration. Their per-module diagnostic durations summed to 15.74 ms, including 2.33 ms of parsing and 9.64 ms of semantic binding. This is overlapping instrumented work, not a separate wall-time delta or proof of the total cold-start gap. Reproduction and full evidence boundaries are in [`vj-source-interface-profile-2026-09-26`](../research/evidence/vj-source-interface-profile-2026-09-26/README.md).

The code establishes these ownership facts:

1. Parse-only loading creates a module arena, source string, AST, shallow `TypeContext`, placeholder `SymbolTable`, and `VJModule` together. Promotion reuses and mutates this same module and AST.
2. Promotion runs the ordinary semantic analyzer. Macro expansion mutates the program, async preparation can inject an import, and async/await desugaring rewrites function declarations and bodies. The source AST is therefore not a read-only parsed representation after promotion.
3. A hydration worker separately reads and parses a module to retain its own body AST. It clones symbols from the interface module, but the clone is shallow for semantic payloads: `Type*`, declaration pointers, module pointers, names, and metadata remain borrowed pointers into other owners. The worker then prepares its own AST and recollects import declarations.
4. A worker's interface lookup returns an interface module directly only if `semantic_interface_only` is true. Promotion sets that flag to false. Thus the same loader state bit currently controls both lifecycle and interface product identity, and a promoted module may be missed by hydration lookup.
5. Worker loaders and arenas are retained by the source-implementation map until the parent loader is freed. This currently keeps borrowed pointers alive by extending owner lifetimes, rather than by expressing dependencies in a typed immutable interface contract.
6. Multiple hydration workers may read the same promoted semantic objects. `Type` and `Symbol` expose mutable fields, and no freeze or thread-safe read-only contract is enforced at the interface boundary. Existing code therefore does not prove safe concurrent sharing of all those objects.

These facts establish an architectural coupling and repeated frontend work. They do not establish that every semantic object is mutated concurrently, nor that all measured duplicate work can be removed without semantic changes.

## Existing Semantic Pack Boundary

`src/module/module_semantic_pack.cpp` already implements a serialized semantic interface graph, so the redesign should build on its codec and validation rather than duplicate them. The current version records module identity, source size/write-time metadata, interface and dependency fingerprints, imports, symbol/type roots, export metadata, producer identity, and type graph edges. The loader indexes records, selects an entry dependency closure, marks reachable types, and decodes those types before publishing module records. This is useful evidence that the file format can represent a module API separately from function bodies.

The remaining ownership gap is in the decoded runtime representation. Selected types, synthesized declaration nodes, imports, `VJModule` shells, and their symbol tables are currently allocated into the shared loader arena (primitive types come from the caller's `TypeContext`). Thus the public product is still a loader-owned mutable object graph, not an independently owned immutable interface. Installed-dependency semantic-pack admission currently checks the associated aggregate bytecode file identity; application packs bypass that aggregate check. This co-admission may be required for executable closure correctness, so the redesign must preserve an authenticated manifest binding the interface and executable artifacts. It should give each product an independent identity and invalidation rule, allowing a valid interface to remain reusable for compilation when executable code is stale, while refusing to execute an incomplete or mismatched artifact set. The pack stores a source content hash, size, and write time, but the loader normally checks size and write time and checks the full content hash only when `VJ_SEMANTIC_PACK_STRICT_SOURCE_CHECK` is enabled. The redesigned interface admission must establish the required source-identity guarantee on the ordinary path; a stored-but-unchecked hash is not proof of content identity.

The target is therefore **separate in-memory ownership and artifact compatibility**, not a new serializer. Preserve and strengthen the existing indexed type/module encoding where it is correct; place decoded records behind an immutable `ModuleInterfaceStore` with its own arena or compact indexed storage and explicit lifetime. Separate interface identity and dependency invalidation from executable aggregate identity. A format-version change is required only if the current encoding cannot validate those independent contracts; do not bump or fork it merely to rename the owner type.

## Mature Implementation Mechanisms

The design adopts mechanisms, not language-specific implementation details:

| System | Relevant mechanism | Benefit | Cost or limitation for VJ |
|---|---|---|---|
| Go compiler | Indexed export data separates package API/type information from ordinary implementation compilation and permits lazy decoding. | Importers request semantic declarations without reparsing imported source bodies. | Deep export data may duplicate transitive API data; shallow data may cause dependency reads. VJ must choose based on measured graph shape. VJ already has indexed semantic records, so the target is to correct their ownership and invalidation boundaries. |
| Swift compiler | Serialized modules have compatibility/control metadata, dependency inputs, indexes, and lazily materialized declarations; public declarations can be represented without function bodies. | A compact, versioned interface is independently loadable and implementation bodies need not be deserialized for every client. | Serialization compatibility and AST-context coupling are real design costs. VJ must map its existing producer, source, dependency, and format identities to independent interface/body validity. |
| Rust compiler | Query results are keyed by stable identities and dependency edges; red-green validation reuses unchanged results while invalidating dependent queries. | Fine-grained invalidation is based on actual semantic dependencies rather than whole-program rebuilds. | Query tracking and fingerprints cost time and complexity; unstable identities or impure queries break reuse. |
| JVM | Class files separate method descriptors/metadata from each method's `Code` attribute and validate an artifact format before execution. | Interface and executable code have explicit boundaries in a versioned artifact. | VJ's gradual types, module initialization, and native/VM parity require richer interface and validation rules than JVM method descriptors alone. |

Primary sources: [Go compiler export data](https://go.dev/src/cmd/compile/README), [Swift binary serialization](https://github.com/swiftlang/swift/blob/main/docs/Serialization.md), [Rust incremental query system](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation.html), and [JVM class file format](https://docs.oracle.com/javase/specs/jvms/se25/html/jvms-4.html).

## Proposed Product Boundaries

The compiler pipeline should publish four explicit products:

1. **Parsed source unit:** immutable source bytes plus an immutable parsed syntax tree and source map. Parsing and source-level transforms must not mutate this product. Macro expansion and async lowering produce later derived representations.
2. **Module interface:** immutable exported names, visibility, type graph, overload sets, generic constraints, effects, re-export edges, initialization metadata, and stable declaration identities. It contains no pointers into mutable ASTs, analyzers, loaders, arenas, or process memory.
3. **Implementation unit:** source identity plus independently owned body representation, body-local semantic state, and generated IR/bytecode/native products. It refers to interfaces through stable module/declaration IDs, never borrowed `Symbol*` or `Type*` addresses.
4. **Runtime module instance:** process-owned mutable state created from a validated executable artifact. Sockets, event loops, mutable globals, handles, allocator ownership, and process-specific identities remain here.

The runtime instance is not a compiler cache, and an interface is not an executable body. Source, interface, implementation artifact, and runtime instance receive separate format/ABI and invalidation rules.

## Ownership, Lifetime, and Thread Contract

| Object | Owner | Mutability | Lifetime |
|---|---|---|---|
| Source bytes and parsed syntax | `ParsedSourceUnit` | Immutable after publication | Until all derived diagnostics and implementation products release their source identity |
| Expanded/lowered syntax | A compilation query or implementation worker | Private mutable construction; immutable after publication | Query/artifact owner lifetime |
| `ModuleInterface` and interface type graph | Interface artifact owner | Immutable after validation/publication | Shared reference-counted or arena-backed artifact lifetime; must outlive every importer |
| Importer's symbol bindings | Importing compilation unit | Private mutable | Importer compilation lifetime |
| Function body/type-check state | Implementation unit | Worker-private until published | Implementation artifact lifetime |
| Loader resolution cache and in-flight state | One loader | Mutable, synchronized | Loader lifetime; not embedded in semantic interfaces |
| Runtime globals and external resources | Runtime module instance | Mutable under explicit runtime ownership | Process/runtime lifecycle |

Workers may share a validated immutable `ModuleInterface`, source identity, and content-addressed immutable artifact data. They may not share mutable `SemanticAnalyzer`, `SymbolTable`, `TypeContext` caches, AST nodes undergoing transforms, loader cache mutation, or untracked arena-owned pointers. Publication must be atomic: consumers observe either no product or a fully validated, immutable product. Failure discards the unpublished product and retains the last valid artifact where applicable.

## Required Invariants

- An interface's stable identity includes canonical module identity, source fingerprint, compiler identity, language/stdlib ABI, dependency interface fingerprints, and interface-format version.
- Every interface type/declaration reference resolves through stable IDs within the interface graph or an explicitly fingerprinted dependency.
- No published interface points to `ASTDecl`, `SemanticAnalyzer`, `Symbol`, `TypeContext`, `Arena`, `VJModuleLoader`, or other mutable process objects.
- Interface publication occurs only after semantic validation of the exported surface and re-exports. An incomplete/shallow interface cannot masquerade as a validated interface.
- Body parsing, macro expansion, async lowering, body type checking, and code generation are deterministic derived queries with explicit dependencies. Repeating an unchanged query cannot mutate its immutable source or interface inputs.
- An implementation may be hydrated only against the exact validated interface fingerprints used by its semantic analysis. A dependency API change invalidates its dependent semantic/code-generation closure; an implementation-body-only edit does not invalidate unrelated dependents.
- Module cycles are represented and diagnosed at the module graph layer; interface publication and import binding must not recurse by reparsing dependencies.
- VM and native compilation consume the same interface and declaration identities and retain equivalent diagnostics and visibility rules.
- Loader shutdown cannot destroy an interface while any worker or artifact references it; ownership must be explicit, not inferred from keeping an entire worker loader alive.

## Data Flow

```text
source bytes
  -> immutable ParsedSourceUnit
       -> interface queries -> validated immutable ModuleInterface
       -> body queries -> private lowered body -> IR -> bytecode/native artifact

validated startup artifact + runtime ABI
  -> runtime handoff -> process-owned RuntimeModuleInstance
```

For a source-cold build, parsing and interface computation happen only for missing or invalid products. Hydration resolves the module identity and attaches its validated interface by stable ID, then compiles only the requested body closure. For unchanged ordinary `vj run`, a validated startup image or linked artifact resumes at runtime handoff and must not enter source parsing, semantic analysis, or implementation hydration.

## Failure Modes and Recovery

- **Fingerprint, version, or dependency mismatch:** reject the interface or implementation artifact and recompute from source. Never use stale semantic data.
- **Malformed/truncated serialization:** fail validation before publication; do not expose partially decoded symbols or types.
- **Missing implementation body:** return to source compilation for that module only, then publish a new body artifact after semantic and codegen validation.
- **Concurrent duplicate query:** one owner computes a query; other callers join its publication boundary and receive the same immutable result or the same failure. No caller may report success before publication completes.
- **Worker failure/cancellation:** discard worker-private state and release its resources; preserve prior valid interfaces/artifacts and report the owning module plus source location.
- **Cycles or re-export ambiguity:** report deterministic module-graph diagnostics before an invalid interface becomes visible.

## Migration Sequence

1. Add read-only assertions/instrumentation in a focused diagnostic harness to enumerate cross-owner pointers in cloned symbols and interface types. Determine which payloads are mutated by each importer and which are read-only in practice. Do not claim thread safety from a single successful run.
2. Specify stable module and declaration IDs, the immutable interface schema, type graph encoding, cycle representation, and compatibility fingerprints. Compare deep/indexed dependency materialization using the measured 50-module and 112-edge graph and a larger representative graph.
3. Prototype semantic-pack decode into the independent interface owner, without publishing `VJModule` shells as interface records. Verify semantic identity, overloads, generics, visibility, effects, re-exports, macro-generated exports, diagnostics, async signatures, and circular dependency behavior against source compilation. Keep the existing on-disk codec unless the compatibility contract requires a format change.
4. Route one real module graph through the new product boundary while retaining the existing implementation only as a temporary comparison harness. Do not add a permanent compatibility execution lane.
5. Migrate hydration to consume immutable interface IDs, remove recursive dependency source loads where a valid interface exists, then delete `semantic_interface_only` lifecycle overloading, shallow-clone cross-owner semantic pointers, and the loader-lifetime ownership workaround. Give semantic interfaces and aggregate bytecode independent fingerprints and invalidation while retaining a manifest that authenticates the executable pair and fails closed when the pair is incomplete.
6. Remove the temporary old path after parity tests. Do not preserve it as a user-selectable runtime mode.

## Acceptance and Evidence Gates

### Correctness

- Source and interface imports produce identical exported names, types, overload resolution, diagnostics, effects, visibility, and initialization behavior.
- Interface pack round-trip plus dependency invalidation matrix covers source, compiler, language ABI, stdlib ABI, transitive API, and implementation-body changes.
- Concurrent import/hydration stress and sanitizer checks show no data races, use-after-free, stale pointers, duplicate publication, or leaked worker ownership.
- VM and native outputs pass the same source fixtures and observable-result checks.
- A valid interface path performs no source parse or semantic declaration recollection for that dependency. An invalidated product deterministically re-enters the correct source query.

### Performance

- Use ordinary `vj run app.vj` as the product selector and report separately: cold source, warm validated artifact/image, listener readiness, first request, steady-state throughput/latency, and shutdown.
- Compare the same populated VJBlog fixture and observable responses against the Node.js control, with identical SQLite schema/data, database execution model, request order, concurrency, output validation, and graceful-shutdown requirement.
- Interleave repeated runs and report distributions and raw records. Keep diagnostic/profile runs separate from uninstrumented timing runs.
- Show ordinary selector traces: unchanged invocation selects the validated artifact before the frontend; deliberate invalidation re-enters source compilation; restored app serves a real HTTP request.
- Attribute measured wall-time and CPU changes to the replaced phases. The 15.74 ms overlapping hydration sum is not accepted as a projected speedup.
- Do not call this design implemented or performance-improving until these checks pass on the default path.

## Open Decisions Before Code Migration

1. Choose an arena-backed immutable interface store versus retaining compact indexed records with lazy type materialization after measuring memory duplication and lookup cost. Both must obey the same stable-ID and immutability contract; neither choice creates a second wire format.
2. Determine whether macro expansion and async lowering belong in parsed-source normalization or in keyed derived queries. Their current AST mutation means the parsed source cannot be reused as if it were immutable.
3. Define how generic instantiation caches are importer-local while canonical generic declarations/types remain interface-owned.
4. Define interface behavior for macros, compile-time evaluation, re-exports, module initialization, and imports whose API exposes transitive types.
5. Resolve the remaining measured `DeclCollection` cost with focused phase evidence. Existing traces cover export lookup, owner lookup, effect metadata, and imported function-signature construction, but leave type/alias materialization and imported struct/enum metadata paths unattributed. The next profile must split module resolution, named export lookup, owner resolution, signature reuse/reconstruction, struct field-type resolution, impl-method discovery, enum variant import, and namespace setup.
6. Inspect `semantic_import_impl_methods_for_struct`: for each imported struct it walks every top-level declaration in the owner AST to discover matching `impl` blocks. This is an O(imported-structs * owner-declarations) candidate, not yet a measured contribution. If profiling proves it material, an interface-owned impl-method index is a root-level data-model candidate; do not add an importer-local cache or special path first.
7. Define a source identity check that is both complete and affordable for normal admission; record whether dependency content hashes can be validated from existing build manifests without reopening every source file.

## Source Pointers

- `src/module/module.cpp`: `module_loader_prepare_shallow_source_interface`, `module_loader_promote_source_interface`, `module_bind_source_declarations_to_interface`, `module_loader_load`, and `module_loader_hydrate_source_implementations`.
- `src/semantic/semantic_analyzer.cpp`: `semantic_analyze`, `async_await_prepare_imports`, `async_await_desugar_program`, and `semantic_prepare_deferred_source_program_impl`.
- `src/semantic/symbol_table.cpp`: `symbol_table_clone_for_worker` and its shallow semantic-payload copying behavior.
- `include/vj/module.hpp`: current overloaded `VJModule` state and loader ownership fields.
- `include/vj/type.hpp`: mutable `Type` and arena-owned `TypeContext` layout.
