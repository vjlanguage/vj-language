# Canonical logical-global owner authority

Status: design checkpoint after the current ReleaseSafe component-product failure.
This document records the boundary before changing linker or runtime code.

## Confirmed failure

`CheckedProgramTablesLinker::link` currently carries every `Definition` row into
its flattened `global_bindings_`. `CheckedComponentProgram::build` then builds a
package view by selecting rows whose role is `Definition` and whose
`GlobalID.package` equals the view identity. The current logical-global product
test observes two rows in the owner view and one decoy row in an importer view,
while its contract requires one canonical owner and no importer owner rows.

This is a source-of-authority failure, not a runtime slot-offset failure. The
runtime projection may retain physical rows for construction, but the published
package capability must expose only authenticated canonical owners.

## Invariants

1. Every `GlobalID` has at most one canonical definition in a linked closure.
2. An import row never creates a package capability or runtime allocation.
3. A `Definition` is canonical only when its construction authority proves the
   declaration belongs to that package generation; a copied or decoy table row
   cannot establish ownership by repeating the identity.
4. Package views and runtime global domains derive from the same immutable owner
   map. They cannot independently filter rows.
5. The owner map is authenticated before executable publication and is preserved
   through checked-program and AOT artifact transport.
6. Rejection is atomic: duplicate owners, missing owners, generation mismatch,
   and type mismatch publish no executable component or runtime state.

## Required implementation boundary

Add an authenticated global-owner catalogue to the checked storage/link metadata
(or an equivalent source-construction capability). The linker must construct the
catalogue from that capability, validate every input row against it, and produce
one immutable logical-to-physical map. `CheckedPackageUnit::create_view` must
consume the derived owner map instead of reclassifying raw table rows.

Anonymous fixtures may use an explicit test owner capability. Named source units
must obtain the capability from sealed declaration construction; package IDs,
function placement, row order, or symbol spelling are insufficient evidence.

## Acceptance sequence

1. Add malformed and decoy-owner controls at the storage/link boundary.
2. Make the component-product logical-global test pass with owner-order changes.
3. Re-run program and AOT round trips, missing-owner, duplicate-owner, wrong-type,
   wire-corruption, and allocation-failure controls.
4. Rebuild the current producer and rerun the complete VJ-only correctness gate.
5. Only after that gate passes, rerun Node.js comparisons and update performance
   evidence for the new producer hash.

## Prototype rejection

A local prototype projected package views from import-bearing package IDs. It
made the logical-global fixture reach its owner/import assertions, but it broke
an ordinary single-source lazy global initializer with
`module transfer has no published package global owner`. Package count, import
presence, and body placement are therefore insufficient authority. The
prototype was reverted; the production boundary must carry an explicit owner
capability through storage transport instead of inferring it from flattened
rows.
