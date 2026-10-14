# VJ Package Declaration Owner Design

## Problem

The source launcher currently lets `semantic_collect_decl` execute
`module_loader_load` for every import. Each cache miss recursively creates a
module semantic analyzer, symbol table, type context, and finalized semantic
owner while the importing module is still collecting declarations. The
application route profile measured 12.651 ms in this boundary alone.

The existing `PackageCompilationSession` discovers syntax in an isolated
loader, but it does not own declaration identities or publish symbols to the
authoritative semantic loader. The existing parallel source hydration helper
also assumes an authenticated interface loader and defers function bodies. It
cannot be connected to the ordinary source path without changing the static
checking contract.

## Target boundary

One `PackageCompilationSession` becomes the owner of the source package graph
for a compilation session. It owns immutable module identities, import edges,
declaration records, export records, and dependency fingerprints. The ordinary
module loader remains the owner of source bytes and AST allocation; it must not
create a second declaration identity for a module already registered by the
package session.

The package session publishes a declaration interface only after all reachable
modules have been parsed successfully. An interface record contains:

- canonical module identity and source fingerprint;
- declaration identity and source location;
- visibility, export, alias, and re-export information;
- a signature expression or canonical type reference;
- dependency interface identities;
- a state indicating indexed, type-resolved, body-checked, or rejected.

An indexed interface is not executable and cannot authorize user effects. It is
only an input to the unified semantic checker.

The first implementation slice now gives each indexed declaration a stable
origin identity composed from its canonical defining module, source offset, and
declaration kind. Re-exports retain that origin identity instead of creating a
new declaration owner. The current migration slice uses these records to bind
closed-signature named imports for functions, variables, structs, enums,
interfaces, and type aliases before the legacy owner path, then admits the
defining checked owner after the root declaration interface is frozen.
Namespace imports and qualified-member publication still use the compatibility
owner path until their package identities and checked records are migrated.

Owner admission is keyed by canonical module identity within one root
compilation. Multiple bindings from the same module reuse one admission result;
they do not invoke the module loader once per imported name.

## Required invariants

1. Every reachable source path has exactly one package module identity.
2. Every import edge resolves against the package graph before type checking.
3. Declaration lookup never loads or semantically analyzes source recursively.
4. A type identity includes its defining module identity, not only its spelling.
5. Re-exports preserve the original declaration identity and dependency chain.
6. A package cannot enter execution admission until every reachable body has
   passed static checking, including uncalled functions.
7. Any source fingerprint or dependency-interface mismatch invalidates the
   package and returns to the source compiler; it never executes a partial
   interface.
8. Failure releases the package owner, module arenas, worker loaders, and
   temporary source storage exactly once.

## Compilation phases

### 1. Graph discovery

Parse the entry and all reachable source modules with one package resolver.
Record canonical identities and import edges. Detect cycles and unresolved
imports without constructing semantic analyzers. No user code or host effect
is allowed.

### 2. Declaration publication

Index top-level declarations and re-exports from the complete graph. Publish a
package-owned interface table. Imports bind to interface records by identity;
they do not call `module_loader_load`.

### 3. Type resolution

Create one package type context. Resolve signatures and named types against the
interface table in dependency order. Reject ambiguous, missing, cyclic, or
incompatible identities before any body is executed.

### 4. Body checking

Run complete body checking over every reachable declaration using the published
interfaces and resolved type identities. Body checking may use independent
workers only after the immutable interface table is published. Diagnostics are
merged by canonical module path and source location.

### 5. Checked package publication

Freeze the package into the checked execution image already consumed by the
component runtime. The image records the package identity, interface
fingerprints, checked bodies, host contracts, and entry metadata. Runtime
startup performs bounded validation and never reconstructs declaration
ownership.

## Migration order

1. Move `PackageCompilationSession` declaration and re-export indexing from
   syntax-only metadata to package-owned interface records.
2. Add one package type context and canonical type identity table.
3. Add semantic import binding against interface records and make recursive
   `module_loader_load` unreachable from declaration collection.
4. Move complete body checking behind the package session and retain the
   existing static-check-before-effects rule.
5. Adapt checked program lowering to consume the package owner directly.
6. Delete the old recursive import owner path after source, artifact, and
   invalidation tests pass.

## Acceptance gates

- Existing module, re-export, recursive-type, diagnostic, and invalidation
  tests pass.
- A deliberately invalid uncalled imported function is rejected before the
  listener or any user-visible effect.
- A fresh package and a stale dependency package select the correct path.
- The async HTTP product fixture returns identical validated responses.
- Source-cold and checked-artifact traces show no recursive semantic owner
  construction during runtime startup.
- The source declaration phase is remeasured with the same workload before any
  performance conclusion is made.

This design is the implementation boundary for the confirmed source-cold root
cause. It does not claim that the package owner or the five coordinated tiers
are implemented yet.
