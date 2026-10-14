# VJ Package Typed Product Design

## Decision

A source package is compiled into one immutable `PackageTypedProduct`. The
product is the semantic owner for the package after discovery. It contains one
module product per reachable source module and one package export/type index.
Lowering, checked-artifact publication, tier promotion, and runtime loading
consume this product; they do not create a second semantic owner or reinterpret
module ASTs.

This is the replacement for the current admission model in which every module
creates a separate `SemanticAnalyzer`, performs direct AST validation, and then
publishes facts for a later lowering pass.

## Motivation

The diagnostic source trace for `vjblog/api.vj` records 19 application module
admissions totaling about 33.5 ms. Per-module semantic validation accounts for
about 23.7 ms. The largest costs are function-heavy route and service modules.
Loader setup and package graph ordering are small by comparison. The dominant
cost is therefore the unit of compilation: independent module ASTs are checked
one owner at a time, and their results are only assembled afterward.

## Product boundary

`PackageTypedProduct` owns:

- a package identity and source fingerprint;
- an immutable module table keyed by canonical module identity;
- exported declarations and resolved imported declaration identities;
- canonical type records in one package type arena;
- complete typed body records for every reachable function and initializer;
- expression, statement, pattern, call, conversion, capture, and control-flow
  IDs used by lowering;
- host-effect, cancellation, suspension, and shutdown metadata;
- source offsets only as diagnostic provenance.

The source loader owns source bytes and parser arenas until product publication.
After publication, execution owners retain the product, not mutable source AST
state.

## Invariants

1. Every reachable source module has exactly one module product.
2. Every declaration identity is canonical within the package product.
3. All imported types and callable targets resolve to package declaration IDs or
   authenticated host identities.
4. Every executable body has a complete typed product before package sealing.
5. A body product contains no unresolved AST-derived execution input.
6. Product publication is transactional: a failed module leaves no executable
   package owner or partially trusted index.
7. All five execution tiers consume the same product and value/ownership model.
8. Artifact serialization authenticates the product fingerprint, dependency
   identities, type layout, body IDs, and runtime contract version.
9. Source AST pointers may be retained for diagnostics only. Lowering and
   runtime execution cannot use them to repair missing records.
10. Warnings remain diagnostics; only actual semantic errors invalidate the
    product.

## Compilation phases

1. **Discovery** parses the reachable graph and assigns canonical module and
   declaration identities.
2. **Interface collection** publishes signatures and exports into one immutable
   package interface index.
3. **Body checking** checks module bodies against that index and emits typed
   body records. Independent modules may be scheduled concurrently only after
   their imported interfaces are immutable.
4. **Product sealing** validates all identities, body completeness, dependency
   closure, host contracts, and lifecycle metadata in one transaction.
5. **Lowering** consumes sealed IDs and emits checked CFG/native tier data.
6. **Artifact publication** serializes the sealed product and lowering outputs
   with authenticated fingerprints.

## Concurrency model

The first implementation keeps discovery and interface collection deterministic.
Body checking uses dependency levels: a module may run once all imported
interfaces are sealed. Each worker owns its mutable checker and temporary
builder. Shared package tables are immutable during body checking; publication
uses a single ordered commit phase. This avoids locking the type checker or
allowing worker order to affect declaration identity.

If a language feature requires a mutable package-wide constraint, it must be
represented as an explicit dependency edge and move the module to a later
level. It must not be solved through unsynchronized shared state.

## Failure and rollback

A body-check failure records the module identity, source location, and semantic
error, then aborts the product transaction. No product is exposed to lowering,
artifact publication, or runtime execution. A new compilation session is
required after failure; stale module owners and partial declaration indexes are
not reusable.

## Migration order

1. Introduce `PackageTypedProduct` and immutable module/interface indexes beside
   the current package session.
2. Move declaration and export identity publication into the product builder.
3. Make one module body checker emit `CheckedTypedBody` into the product.
4. Replace package admission's per-module executable owner publication with an
   ordered product commit.
5. Add dependency-level scheduling after sequential correctness matches.
6. Make lowering and artifact publication consume product IDs exclusively.
7. Remove the old per-module package owner path and its compatibility selectors
   after the product and full VJ Blog/Express correctness gates pass.

## Acceptance

Each migration step must pass the ReleaseFast build, package invalidation and
cycle checks, VJ Blog GA, owner contract tests, lifecycle/cancellation/GC/host
checks, and checked-artifact startup. A performance claim requires a fresh
source-cold and artifact-start acquisition with equivalent Node.js workload and
validated responses. Diagnostic profiles alone do not establish parity.
