# VJ Typed Package Product Design

**Status:** Design contract, implementation pending
**Date:** 2026-10-14

## Problem

The source package path now admits each reachable module once and publishes one
body-complete owner. The remaining measured admission cost is the required
module body type check. Removing another loader call would not remove this
cost: the checker walks the source AST to produce types, conversions, call
facts, statement structure, and ownership certificates that later lowering
consumes.

The missing architectural boundary is a durable typed package product. The
current semantic pack is primarily declaration metadata. It cannot replace
body checking because it does not contain the checked body product needed by
the execution engine.

## Decision

VJ will have two explicit package lanes:

1. **Source-cold lane:** parse and statically validate the complete reachable
   graph. This lane must not read or trust a prior body product.
2. **Artifact-start lane:** load an authenticated typed package product and
   checked execution product. It must not reopen source AST semantics or create
   a second body owner.

A package artifact is valid only when all records share one package identity,
compiler/runtime contract, TypeContext generation, dependency identity set, and
source/dependency fingerprints.

## Typed package product

The product contains immutable records for every reachable module:

- canonical module identity and source/dependency fingerprints;
- exported declarations, nominal type identities, aliases, and effect masks;
- function signatures and body identities;
- expression and statement IDs with checked types and conversions;
- checked call targets, host identities, captures, control-flow structure, and
  global initializer roots;
- ownership, cancellation, resource, and shutdown contracts;
- artifact format version and compiler/runtime compatibility identity.

The product is built transactionally. A failed module, dependency, fingerprint,
identity, or certificate check aborts the complete package. A sealed product is
read-only to lowering and runtime consumers.

## Invariants

- One canonical owner exists for each module identity.
- No artifact consumer may call the source semantic checker.
- No source fallback may repair an invalid or incomplete artifact.
- Typed records are immutable after sealing and carry stable IDs rather than
  execution-time AST lookups.
- Package invalidation is atomic: any source, dependency, compiler contract, or
  format change rejects the artifact and selects the source-cold lane.
- The source-cold lane performs complete static validation, including uncalled
  bodies, before user-visible effects.
- Lowering consumes the typed product once and publishes one checked execution
  product shared by all five coordinated tiers.

## Mature-language mechanisms to borrow

- Go export data and package identity: dependency interfaces are serialized and
  validated by package identity instead of reparsing dependency bodies.
- Rust metadata and crate fingerprints: typed dependency products are tied to
  compiler and dependency fingerprints and rejected when incompatible.
- Swift module files: module interfaces are separate from source and can be
  loaded without rebuilding dependency declarations.
- JVM class files: verified immutable method/type descriptors form the runtime
  loading boundary.
- V8 snapshots/code caching: startup artifacts are accepted only with matching
  source and engine identity; cache hits never redefine source-cold results.

These mechanisms are used as design constraints, not copied as implementation.

## Migration

1. Define a versioned typed-product schema and deterministic package identity.
2. Serialize the existing sealed summaries and owner records without changing
   source-cold semantics.
3. Add a strict reader that reconstructs immutable typed records and rejects
   incomplete or foreign owners before lowering.
4. Change C++ lowering to consume the reader's records only; remove source AST
   fallback from the artifact lane.
5. Add package invalidation and atomic replacement tests for source, dependency,
   compiler identity, and format changes.
6. Measure source-cold and artifact-start independently, then compare each
   against Node.js only after the complete product correctness gate passes.

## Acceptance

The design is implemented only when:

- a valid artifact starts without module body type checking;
- an invalid or stale artifact fails closed and source-cold compilation remains
  correct;
- Express-shaped HTTP and VJ Blog use the same package/artifact contract;
- all five tiers consume the same sealed typed product;
- correctness, cancellation, GC, host effects, and shutdown gates pass;
- source-cold and artifact-start measurements are retained separately with
  reproducible commands and current evidence.
