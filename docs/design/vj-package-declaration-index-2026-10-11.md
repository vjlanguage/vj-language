# VJ Package Declaration Index

Status: active migration seam on the ordinary source product path. The graph
and declaration-index implementation is owned by
`include/vj/package_compilation.hpp` and `src/module/package_compilation.cpp`.
The CLI attaches it to the existing `VJModuleLoader`, so discovery and later
semantic admission share one cache and one source lifetime. Application
dependencies now use an explicit interface-first/body-completion split: their
deferred bodies are materialized by the package session after root declaration
admission and before checked-graph publication. It is not yet a body-complete
immutable checked image and does not authorize Node.js parity claims.

Package admission consumes the loader modules retained by discovery through
their canonical package identities. It does not re-enter general import path
resolution or filesystem loading for an already discovered edge. Discovery
also records each importer/spelling pair in a session-local canonical path
index, so semantic binding is a table lookup rather than another resolver
walk. Re-export source edges are recorded in the same index, so type-owner
fallbacks do not reopen the general loader path either.

## Problem

The source entry path currently performs synchronous recursive semantic
compilation from `semantic_collect_decl(DECL_IMPORT)`. Each imported module
creates its own `TypeContext`, `SemanticAnalyzer`, symbol table, and semantic
ownership records before the importer can complete declaration collection.
The loader cache avoids repeated file loads but does not avoid repeated
compiler ownership or recursive semantic work.

The 2026-10-11 ReleaseFast diagnostic measured 12.857 ms in declaration
collection for `applicationRoutes.vj`. Eight direct business-module imports
performed 11.743 ms of semantic analysis in that same path. Path resolution and
cache lookup were approximately 0.01 ms per edge. The owning problem is the
compilation architecture, not filesystem lookup and not the native execution
backend.

## Replacement boundary

The replacement source compiler must eventually have one immutable package
graph per compilation. The current migration now uses the formal
`VJModuleLoader` as the single discovery/cache owner, but dependency bodies are
still checked by loader-owned analyzers. The package session is therefore a
cutover seam, not the final ownership boundary.

The session has four explicit phases:

1. **Discovery**: canonicalize the entry path, parse each reachable source
   exactly once, and record import edges. Discovery performs no semantic
   analysis and no user-visible effects.
2. **Declaration indexing**: assign stable module and declaration identities,
   collect exported names, signatures, type-parameter declarations, and import
   requirements into one package index. The index contains references into the
   session-owned AST arena and never clones a module symbol table.
3. **Type and body checking**: resolve the indexed identities, check every
   reachable body, construct checked function records, and publish one frozen
   checked graph. Independent strongly connected components may be checked in
   parallel only after their declaration interfaces are frozen.
4. **Execution-image production**: lower the frozen checked graph once into
   the shared package/runtime contract. `vj run` consumes this image; it does
   not re-enter recursive source loading or rebuild module-local semantic
   owners.

## Core data structures

```text
PackageCompilationSession
  arena                       session-owned AST, names, and type storage
  modules: ModuleIndex[]      canonical module identities
  imports: ImportEdge[]       importer, imported module, import form
  declarations: DeclIndex[]   stable declaration identities and signatures
  exports: ExportIndex[]      name -> declaration identity
  sccs: StrongComponent[]     dependency scheduling units
  checked_graph               frozen body/type/function ownership
  diagnostics                 source-owned errors with stable locations
```

`ModuleIndex` contains the canonical path, source revision/hash, AST pointer,
source span table, direct import range, exported declaration range, and phase
state. It does not contain a second semantic symbol table.

The prototype uses a canonical-path index for module identities and a
module/name index for exported bindings. Both indexes point back to stable
session records. The ordinary source path now also supplies one package-owned
`TypeContext` to application-module analyzers, so type identity is no longer
split by module. Semantic analyzers and symbol tables are still loader-owned
and remain the next replacement boundary.

`DeclIndex` contains a declaration identity, owner module identity, lexical
parent identity, source span, visibility, signature state, and body state.
Types refer to declaration identities or canonical primitive/layout IDs. They
do not point into a different module's `TypeContext`.

The index is immutable after declaration indexing. Body checking writes only to
the session's checked graph through preallocated identity slots. This removes
the current importer-to-owner rebinding and makes ownership auditable.

## Invariants

- Every reachable source file is parsed at most once per session.
- Every import edge resolves to one canonical `ModuleId` before type checking.
- Every exported name has exactly one `DeclId` or a deterministic diagnostic.
- No phase after discovery performs filesystem resolution for an already-known
  module.
- Application modules share one package type identity space during ordinary
  source compilation. The package session now also owns canonical module
  admission and de-duplicates owner publication across analyzers. Loader-owned
  analyzers still retain semantic state, but body completion and module
  admission are coordinated by the package session rather than triggered as
  independent recursive import-side operations.
- Complete static checking of all reachable function bodies finishes before
  listener publication, process effects, or user-visible requests.
- A failed phase publishes no partial checked graph or execution image.
- ASTs, names, declaration identities, and checked graph storage share the
  session lifetime; execution images own only their serialized/immutable data.
- Cycles are handled by SCC ordering, not recursive compiler re-entry.
- A source revision or dependency-interface revision invalidates the whole
  affected package graph; stale identities cannot be reused.

## Scheduling algorithm

Discovery uses an explicit work queue keyed by canonical path. A module is
inserted into `modules` before its imports are visited, so cycles produce graph
edges rather than recursive compiler calls. After discovery, Tarjan or
iterative Kosaraju computes SCCs. Declaration indexing runs once over all
modules in deterministic module order. Type checking schedules SCCs in reverse
dependency order; within an acyclic frontier, body checking can use isolated
workers that write disjoint checked identity ranges. An SCC is checked with its
complete declaration interface visible, then published atomically.

The first implementation may use one worker for correctness and deterministic
diagnostics. Parallel scheduling is a later optimization over the same graph
contract, not a second semantic model.

The root source analyzer now has an explicit declaration/import phase boundary:
it records root import declarations during declaration collection and binds
them only after the root declaration interface is frozen. Dependency modules
still use the legacy owner during this migration slice. This is a structural
cutover seam, not a performance result; the package owner must replace that
binding operation before the legacy recursive owner can be retired.

## Migration steps

1. Add `PackageCompilationSession` and the declaration-index types without
   changing semantic behavior. **Implemented.**
2. Implement discovery using the existing resolver and parser, with the
   product loader cache and graph-cycle handling. **Implemented.** Standard
   library and intrinsic providers are excluded from application discovery and
   remain owned by their authenticated provider.
3. Implement declaration indexing and export lookup; add tests for aliases,
   re-exports, cycles, duplicate exports, and source revision invalidation.
   **The isolated prototype now stores export bindings in an indexed
   module/name map and retains all candidate record positions, while
   preserving source declaration identities across re-exports.** It is still
   metadata-only in the ordinary product loader; imported checked definitions
   remain owned by the compatibility semantic loader during this phase.
4. Route the ordinary source entry through declaration indexing and body
   checking. Keep the old module loader behind an explicitly non-product
   compatibility command while migration tests compare diagnostics and checked
   graph identities.
5. Lower the session's frozen checked graph into the existing checked
   execution-image producer, then remove recursive source loading from the
   product path.
6. Delete the compatibility owner after Express-shaped HTTP and VJ Blog pass
   the complete correctness gate.

The first isolated-loader integration was removed after a re-export correctness
check showed that it created a duplicate graph. The current integration uses
the product loader and restores the loader body policy before semantic
admission. Its correctness evidence is current; it is not a performance
result.

The package session is exposed to semantic import binding, and the ordinary
root source entry owns its lifetime. Closed-signature
named imports for functions, variables, structs, enums, interfaces, and type
aliases bind from the package index and admit their defining checked owner
after root declaration collection. Namespace imports still use the
compatibility owner path until the session can publish their checked identities
without mutating the loader cache.

The declaration index now also records a canonical structural signature key for
function and typed-variable declarations. The key preserves primitive, named,
generic-application, array, function, nullable, union, pointer, and reference
shape without allocating a `Type*` in a foreign module context. This is the
input to the next type-identity phase; it is deliberately not treated as a
checked type until the package type resolver authenticates every referenced
declaration identity.

Export lookup no longer scans every declaration record. The prototype key is
the session-local module index plus the exported spelling, and its value is an
ordered list of declaration-record positions. This keeps overload candidates
and aliased re-exports observable without confusing a public binding record
with its origin declaration identity. The compatibility `lookup_export` view
retains the previous first-record behavior until the type-binding phase owns
ambiguity diagnostics.

The first package type-resolver slice is implemented. It constructs closed
primitive and compound function signatures directly in the importing
`TypeContext`; named, generic, or otherwise cross-module identities remain
explicitly unresolved and use the authenticated owner fallback. This keeps the
static-checking contract intact while nominal identity resolution is migrated.
The ordinary VJ Blog source lane still validates 30 responses and clean
shutdown after this change; the run measured 9.076 ms package discovery and
10.228 ms root semantic analysis. These numbers are migration diagnostics, not
Node.js parity evidence.

Evidence: [`summary-package-type-resolver-v1.json`](../plan/evidence/vj-artifact-startup-20261011/summary-package-type-resolver-v1.json) (unavailable).

Named import binding support remains in the prototype. It is not a product
performance result and does not authorize a Node.js parity claim.

## Acceptance checks

The replacement is accepted only when:

- the representative source launch produces the same validated responses,
  headers, errors, database effects, cancellation, and shutdown behavior;
- instrumentation shows one parse and one declaration index per reachable
  source module;
- no ordinary source launch creates a module-local semantic analyzer;
- all body diagnostics still occur before listener publication;
- checked-image lowering receives one frozen package graph;
- source-cold startup is measured against the current equivalent Node.js lane
  only after correctness passes;
- the old recursive module compilation path is absent from the ordinary product
  entry, rather than hidden behind a selector or adapter.

## Expected impact

This design removes the confirmed 11.743 ms class of repeated module semantic
ownership from the entry declaration pass and removes the associated recursive
compiler setup. It does not assume that this alone reaches the Node.js target;
after implementation, the next measured owner may be checked-graph lowering,
execution-image loading, host binding, or runtime startup. Each subsequent
change must be selected from fresh phase attribution.
