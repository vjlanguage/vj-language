# VJ Package Semantic Owner

## Decision

The application package is the semantic compilation unit. A module remains a
source and namespace unit, but it is not an independent semantic compilation
owner. The package owner owns one type identity space, one declaration graph,
one dependency-resolution graph, and one checked publication transaction.

The package owner publishes two immutable products:

1. a package interface graph containing every module declaration, exported
   identity, function signature, type identity, effect contract, and source
   location; and
2. a pointer-free execution image containing checked bodies, frame layouts,
   operation plans, call-site facts, root maps, and tier certificates.

Runtime code must consume the execution image. It must not recreate semantic
module owners or reconstruct executable metadata from source tables.

## Required invariants

- Every declaration has one package-stable identity. Re-exports refer to the
  origin identity and never create a second semantic owner.
- All modules in one package use the same `TypeContext` and package identity
  graph. A module scope is a namespace view, not a separate type universe.
- Interface publication completes before import binding. Import binding reads
  package declarations and never triggers recursive source compilation.
- Body checking runs after interface publication but before the package is
  committed. Failure discards the incomplete package atomically.
- A checked package is immutable after publication. Runtime state, host
  capabilities, schedulers, GC state, and cancellation state are separate.
- An artifact contains authenticated package and execution-image identities.
  Restore hydrates those identities directly; it does not call the source
  publication or module-admission pipeline.
- All five execution tiers consume the same image and declaration identities.
  Promotion can replace executable code, but cannot replace layouts, ownership,
  effects, or fallback semantics.

## Current violation

`PackageCompilationSession::admit_dependencies()` still calls
`module_loader_admit_parsed_module()` for every retained dependency. That
function still creates a separate `SemanticAnalyzer` for each module. The
admission order is now dependency-first and publishes each completed owner
inside one transaction, so authenticated imported types no longer re-enter the
generic loader. The declaration index is still layered over per-module owners;
the remaining replacement is to make the package owner perform the shared
interface and body checks itself.

## Replacement boundary

Introduce `PackageSemanticOwner` between source discovery and checked lowering.
It owns:

- the package `TypeContext` and declaration identity table;
- module namespace scopes and import edges;
- interface publication and re-export resolution;
- body-check work units and their diagnostics;
- the final checked package snapshot consumed by lowering.

`PackageCompilationSession` becomes discovery data owned by
`PackageSemanticOwner`, not a second admission path. `VJModule::semantic_analyzer`
and per-module semantic admission are removed from the ordinary product path
once the replacement owner can publish the same checked identities.

## Migration order

1. Move declaration and re-export identity publication into
   `PackageSemanticOwner`; keep source ASTs as inputs only.
2. Bind imports exclusively from the package interface graph and stop calling
   `admit_module()` from import checking.
3. Add package body-check work units that share the package type context and
   publish diagnostics into one transaction.
4. Lower the committed package directly to the pointer-free execution image.
5. Make artifact restore construct the image owner directly and remove runtime
   dependence on source-oriented construction.
6. Delete per-module admission, duplicate owner selectors, and compatibility
   adapters after Express-shaped HTTP and VJ Blog correctness gates pass.

## Acceptance

The replacement is complete only when source-cold and artifact paths both show
one package admission transaction, no per-module semantic owner construction
in the ordinary product path, and byte-equivalent responses for Express-shaped
HTTP and VJ Blog. Only then may the fixed equivalent Node.js comparisons be
repeated.
