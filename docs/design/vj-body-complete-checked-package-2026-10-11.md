# Body-Complete Checked Package

## Problem

Source-cold `vj run` currently loads each transitive application module during
declaration collection. The loader parses and checks every body in the process
that starts the application. A recent VJBlog trace measured 106.796 ms for
`applicationRoutes.vj`, including its recursive dependencies. The existing
semantic pack stores declarations and type metadata only, so the compiler must
promote it back to source before lowering.

## Decision

Introduce one authenticated, body-complete checked package for a transitive
package graph. The package is an input to the same `CheckedCompilationGraph`,
`CheckedSourceProgram`, and `ComponentExecutionTiers` owners used by source
compilation. It is not a second compatibility AST, a declaration cache, or a
benchmark-only fast path.

The package contains:

- package, source, compiler, host-contract, ABI, and value-layout identities;
- canonical module and declaration identities with deterministic graph order;
- complete checked function bodies, CFG blocks, type facts, captures, globals,
  host signatures, and initialization order;
- executable operation plans and root-liveness inputs required by the checked
  component program;
- dependency fingerprints and invalidation metadata;
- an integrity digest covering every record and the manifest.

## Admission rules

1. Validate the manifest, compiler identity, host-contract identity, ABI, and
   dependency fingerprints before reading executable records.
2. Validate record bounds, canonical identities, graph topology, CFG
   invariants, type identities, captures, host capabilities, and initialization
   order using the same admission functions as source compilation.
3. Require every function body and every transitive module body to be present.
   A declaration-only or partially deferred package is rejected.
4. Publish one immutable `CheckedCompilationGraph` generation. All runtime
   tiers must point to that exact generation.
5. If any identity or record is stale, discard the package and use canonical
   source checking. Never mix package declarations with source-owned bodies.

## Runtime contract

The package path and source path produce the same checked program identity,
value layouts, scheduler ownership, host-effect boundaries, GC roots,
cancellation behavior, shutdown protocol, and five execution-tier contract.
Package loading may avoid parsing and semantic passes, but it may not skip
admission or execute before admission completes.

## Implementation order

1. Extract a versioned manifest and bounded record reader from the current
   checked-program artifact format.
2. Add body-complete graph serialization and round-trip tests for a small
   multi-module program, including an uncalled invalid body that must be
   rejected during package creation.
3. Add package admission to the ordinary artifact owner and prove source and
   package generations have identical canonical identities.
4. Make `vj run` select a package only through the normal product resolver,
   with explicit source/package trace phases and invalidation diagnostics.
5. Requalify lifecycle, host effects, cancellation, GC, and shutdown before
   measuring startup or sustained performance.

## Acceptance

The package is accepted only when all transitive bodies are statically checked,
the ordinary product path uses the unified runtime owner, source and package
outputs are semantically identical, stale packages are rejected, and separate
source-cold and package-start traces are reproducible. No Node.js comparison
is valid until the complete replacement correctness gate passes.
