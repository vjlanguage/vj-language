# Canonical unit capture at the shared body boundary

Status: implementation contract before code. Package acceptance remains failed.
The complete-unit foundation is verified separately; this change captures real
source owners rather than constructing units only in fixtures.

## Evidence and design choice

The retained storage-unit package acquisition fails on overlapping flat providers.
A linked source body publisher closes its parent tables while raw compiler leaves
retain lazy placeholders. Its registry currently caches already relocated bodies,
which cannot become reusable canonical units at a different placement. Copying
those leaves or slicing an optimized table loses resources or original references.

Use one placement-independent private lowering result per compiler leaf/function.
Linked generation registries retain that same immutable result; relocation occurs
after the registry, in the existing shared publication transaction. Capture fills
private unit table snapshots from those completed private results. It does not
walk the AST again, execute initializers, or mutate an exposed checked program.

This applies the preservation of symbol decisions through optimization described
in [LLVM LTO](https://llvm.org/docs/LinkTimeOptimization.html), and the indivisible
group principle in [LLVM COMDAT](https://llvm.org/docs/LangRef.html#comdats).
Selecting functions independently or choosing a larger flat provider remains
rejected. VJ uses complete checked units with strict equality, not permissive
linker symbol selection.

## Boundaries, lifetimes and concurrency

- The compiler leaf owns the one private lowering job. The linked registry may
  reference its result but cannot assign placement-specific meaning to it.
- Retire the lowering overload that embeds storage bases in the cached result.
  Both normal publication and explicit tests use the same raw result contract.
- Component publication relocates function/global/pool/type indices once using
  the authenticated storage location, before checked frame/body publication.
- Capture first demands all bodies through the ordinary shared publisher. It
  takes a table snapshot under the existing publication lock and releases it
  before waiting for a private job; no compiler callback runs under that lock.
- A missing/failed private result for a still-lazy leaf is an error. Capture
  cannot fall back to another lowerer or relabel a placeholder as complete.
- Private pools append in local function order. Preserve globals, initializers,
  captures and capture types, literals, local type graph and host anchors.
- References carry exact logical function IDs. External numeric lowering tokens
  normalize to one unresolved transport sentinel; the logical relocation row is
  authoritative. Final complete linking validates actual target shapes/types.
- Already captured units retain their canonical generation through optimization.
  Capture creates an immutable catalog and a new checked program; it never writes
  the catalog field of an already exposed generation.
- Allocation or validation failure discards private candidates. Existing owners,
  jobs and runtime state survive. Units retain no AST, callback or runtime heap.
- Ordinary artifact writing captures and links complete units before optional
  AOT optimization. All tiers still consume the same checked publication boundary.

## Migration and acceptance

First wire source capture into ordinary artifact writing and verify nested lazy
closures, globals and nonzero pool/type/function placements, reuse at different
placements, no duplicate lowering, and analyzer lifetime independence. Library
and product entry ABI rules remain distinct at their existing checked boundary.
Then replace the flat-only artifact storage proof with authenticated unit
persistence/restoration and compose providers by complete units. No compatibility
adapter or benchmark selector is planned. Until that integration passes, the
ordinary shared-provider blocker remains open.

Backend/automation benefit: reusable packages preserve once-only state and resource
ownership. Agent verification benefit: explicit missing-private-result and exact
reference errors expose owning boundaries. Placement is the checked compiler /
artifact core. Complexity is one canonical private job and bounded snapshot
construction; construction cost and performance improvement are unknown.

## Deterministic reconstruction refinement

A source owner records initial literal/capture prefix counts and the original
deferred-function mask before publication. Capture rebuilds every originally
deferred body from its existing private job in local function order, including
bodies already demanded at runtime. Copying only remaining lazy bodies would
encode demand order into generation identity. No second full source-table copy
is retained. Baseline publication transfers this immutable boundary metadata.
Optimized compiler owners without a canonical catalog reject capture; ordinary
artifact writing must capture before optimization. For embedding owners without
logical metadata, the fallback identity hashes reconstructed canonical tables.
Retained catalogs are revalidated under the caller's current wire and nested
limits, even when their original construction used wider bounds.
