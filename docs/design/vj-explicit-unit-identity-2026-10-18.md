# Explicit complete-unit construction identity

Status: implementation in progress. The independent package-construction blocker
remains open; this change replaces the function-derived unit owner, not the mixed
source resource construction boundary.

## Baseline and owning defect

The function-construction checkpoint retains the ordinary shared-source diamond:
19 supporting commands pass, then duplicate dependency export identity rejects
before effects. Common declarations and function symbols match, but package IDs
still depend on incoming importers and resources remain mixed. Separately,
CheckedStorageUnit::link identifies a complete unit through its first function.
That is an ownership error: functions are members, while the unit also owns data,
initializers, types, literal pools and capture tables. A changed first function can
hide a conflicting construction owner. The current unit format has no explicit
construction identity at all.

## Compared designs and decision

Do not partition already lowered functions or rename package hashes alone. Keep
independent package plans as the required next boundary. Give their eventual data
owners an explicit construction identity now and retire first-function inference
throughout capture, linking and artifact transport. Existing source aggregates use
their already sealed compilation-generation identity, assigned before lowering;
this names their actual current construction scope without claiming independence.

Rust's monomorphization collection/partitioning separates concrete items from
codegen units [official guide](https://rustc-dev-guide.rust-lang.org/backend/monomorph.html).
Swift separates interface and implementation ownership [official account](https://www.swift.org/blog/library-evolution/).
The selected VJ consequence is that a callable identity cannot also serve as its
containing resource-owner identity. This does not adopt either language's runtime.

## Invariants and boundaries

- CheckedStorageUnitId is a separate value type, not a FunctionID or PackageID.
  Its nonzero 256-bit generation comes from immutable construction authority.
- Ordinary compiler lowering receives its sealed source generation before any
  CFG/resource construction. Linked and optimized programs retain the same unit
  identity; decoded artifacts retain the persisted identity.
- Anonymous embedding fixtures have no source generation. Their identity binds
  complete canonical tables and exact logical member/reference/export catalogs.
  They never obtain the identity of a first function and are not the product path.
- Equal unit IDs may deduplicate only when the complete immutable snapshots agree.
  Different snapshots with the same ID reject even if their body catalogs are
  disjoint. Different unit IDs with overlapping function ownership also reject.
- The persisted catalog contains each unit ID once. Explicit primary package and
  entry selection remain separate execution properties.
- VSU4 persists unit identity; VCU2 records the revised catalog contract. Artifact20
  rejects preceding formats. There is no compatibility decoder or selector.
- Unit IDs do not authenticate untrusted input or authorize execution. Existing
  artifact integrity/producer checks and full linked admission remain mandatory.
- Construction is private and synchronous, with value-owned IDs and immutable
  snapshots. Allocation or malformed input failure publishes no owner; existing
  generations remain usable. No mutable global registry or runtime state is added.
- Value, scheduler, GC, cancellation, host effects, fallback and tier contracts are
  unchanged. Units with no executable bodies still require a later explicit
  semantic/runtime representation; this change does not invent a launchable body.

## Acceptance and migration

Require an exact-ID positive duplicate and wire roundtrip; same-ID changed first
function/disjoint member catalogs must reject. Distinct-ID overlapping bodies,
changed data/reference/export payload, malformed or zero ID, old wire versions,
partial catalogs and byte/row limits must reject. Existing source/program/AOT,
initialization-once and shared-mutation behavior must remain correct. Sample
allocation rollback/retry and retain a successful generation after failed inputs.

Run guarded Fast/Safe component gates and ordinary provider/artifact regressions on
the exact producer, then rerun the original diamond without weakening its oracle.
Mark prior checkpoint results historical after source changes. Do not count a full
original condition or close B2 from this intermediate boundary. Subsequent work must
construct independent complete package/data owners before lowering, with generic
instance imports and package identity independent of incoming importers.

Backend/automation benefit is reliable unit composition and conflict diagnostics;
agent benefit is inspectable construction provenance. Placement is compiler/checked
artifact ownership. Complexity and performance improvement are unknown pending
measurements; no new Node comparison is permitted before complete correctness.
