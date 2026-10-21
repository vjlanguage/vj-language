# Initialization authority in complete checked artifacts

Status: proposed next integration boundary; not implemented or accepted.
The storage-binding candidate is separately qualified. This decision does not
close ordinary source initialization, B2, or the replacement correctness gate.

## Confirmed cost and root cause

The ordinary failing probes show extra factory-only effects and reversed
local/provider effects. The compiler still merges flat provider lists. Complete
storage publication now distinguishes all owned initializers from the selected
launch schedule, but VCU3 catalog validation requires every stored initializer
in that schedule. Capture, VJLK9 and artifact22 therefore refuse graph-bearing
programs explicitly. Removing those refusals without retaining authority would
reintroduce the diagnosed loss of ownership.

The existing comparison of module records and dependency traversal in
`vj-module-initialization-graph-2026-10-18.md` remains the semantic decision.
This step implements that checked representation through artifact publication;
it does not change evaluation order or introduce another execution tier.

## Selected design and alternatives

Carry the admitted VJIG1 section, exact launch root and entry through the complete
unit catalog. Upgrade the catalog and enclosing artifact versions; retire their
old decoders rather than accepting both formats. Keep all unit bodies and raw
initializer inventories, including dormant modules, unchanged. Derive the runtime
schedule through the existing graph admission and storage linker.

Root linked metadata must authenticate the identical graph projection. It must
not independently manufacture a runnable graph capability from serialized rows.
Decode the complete unit catalog and derive its canonical program first. Then
parse root linked metadata with the derived immutable binding as required
authority for a graph-bearing projection. Compare the exact canonical graph
section and catalogs before retaining that same binding. A standalone graph-bearing
linked decode without derived authority must reject. Upgrade VJLK and its exact
format consumers together. This avoids a second graph owner, pending runnable
metadata state, or an unauthenticated digest-only promise.

Rejected alternatives: permit arbitrary initializer subsets; infer ownership from
selected root tables; restore source analyzers; deserialize an independent root
capability; introduce another selector. Each loses independent complete unit
authority or adds a second owner.

## Boundaries and invariants

* Catalog framing bounds the graph extent and aggregate unit extents before
  allocation. Unknown flags, reserved words, old versions, truncation and trailing
  bytes reject. Shared byte and module limits remain enforced.
* Graph admission receives initializer ownership derived from every actual unit,
  not from the graph's own claimed membership. Body-free module rows survive.
* The root witness is exact; the logical entry belongs to its reachable closure.
  The serialized schedule must equal the graph-derived schedule. Dormant raw
  initializers remain stored and authenticated without executing.
* Capture of a catalog-backed program retains complete original units and
  compares graph/module inventories rather than selected root initializer tables.
  Source capture needs a later sealed source-catalog admission path; it must not
  force ordinary source startup to materialize all lazy function bodies.
* Baseline and optimized artifact tables must equal their complete catalog
  derivation, and root linked metadata must equal the derived metadata, including
  graph/root/entry. Equality must cover edge order and module generations.
* The source-free restored program retains the same immutable binding before any
  component or runtime can observe it. No source fallback repairs a bad artifact.
* Full framing and ownership checks precede effects. OOM publishes no partial
  program. Temporary buffers die on rejection; accepted graph values are owned.
  No worker, GC-root, cancellation or shutdown ownership changes are introduced.
* Native/AOT images remain tier data over the identical checked program. They
  cannot supply an alternate initializer schedule.

## Migration and acceptance

First integrate catalog transport and exact derivation. Next root linked
projection, capture and complete artifact publication/restore. Remove the
intermediate transport refusals only after that complete route passes. Update
strict format tests and invalidate old generated products through version and
producer identities. No permanent compatibility decoder remains.

Require consumer101/102 behavior after baseline/optimized program restore and AOT
package restore, factory terminal failure, dormant body retention and body-free
module retention. Check encode/decode/re-encode equality and exact selected root.
Reject altered root, ordered edges, initializer ownership, stale generations,
missing semantic-only rows, mismatched root/catalog graph, missing graph authority,
stripped graph records and rehashed root tampering. Exercise bounded allocations,
all fixture truncation prefixes and ordinary graph-free embedding controls.
Run guarded product/database Fast/Safe suites and current Express/Blog lanes.

Ordinary graph construction and provider composition remain the subsequent
required integration: public export roots, empty modules, external semantic
witnesses and full catalog merging must be authenticated before replacing flat
list merging. Do not mark the existing ordinary differential fixed by artifact
roundtrips alone. Portable templates and the full invalidation/tier/lifecycle
matrix remain required. No Node comparison before full replacement correctness.

Benefit: backend startup effects remain reproducible across source-free artifact
restore, and agents can diagnose a mismatch at a precise admission boundary.
Placement: checked compiler/artifact contract. Complexity: one bounded section in
the existing catalog and root projection plus equality checks; no new runtime.
Expected time, memory and throughput improvement remain unknown.

## Concrete framing decision

VCU4 uses a112-byte header: existing primary/entry/schedule fields remain at their
logical offsets; graph byte length occupies88..95, full module-witness count
96..99, and100..111 are reserved zero. Flag4 denotes graph transport. After the
schedule come canonical full module witnesses, the bounded VJIG1 section, then
length-prefixed complete units. Graph-free embedding has no module projection or
graph extent. Graph-bearing catalogs carry the independent full module projection
needed to authenticate body-free rows; actual unit initializer ownership remains
the independent authority for executable membership. Decode derives graph
admission from these retained witnesses and actual units before selecting order.
VJLK10 carries a bounded terminal graph projection with its length in a fixed
footer. Decode requires the already-derived binding and compares the exact
canonical section before retaining that same capability. Artifact23 enforces the
new catalog/root layout; old enclosing and nested versions reject.

## Body-free package admission

The new independent body-free package fixture exposed body-count assumptions in
the table linker and component freeze. A package may own only authenticated graph
modules, so the semantic package catalog can exceed the executable package-view
catalog. Permit this only with a complete binding that matches all metadata.
Keep body ownership exact; create executable package views only for actual bodies.
Always validate primary entry and all real package views/relocations, even when
semantic-only packages make the two catalog counts unequal. Do not fabricate a
function, entry or runtime capability for a body-free module/package.

## Canonical execution-image publication

The strict graph artifact roundtrip exposed a history-dependent execution-image
section: emitting a native image before ordinary artifact encoding populated all
function plans, while re-encoding a restored ordinary program retained only its
entry/initializer plans. Checked tables, type facts, root metadata and VCU4 bytes
were identical; only EXI2 shrank5492 to1372 bytes in the fixture.

Explicit artifact encoding must construct the complete canonical execution image
for every retained function, independently of prior execution or native emission.
It already materializes all checked bodies for complete unit capture; require all
execution plans at this explicit serialization boundary too. Ordinary source
startup remains lazy and unchanged. Restored startup can still defer runtime plan
objects while validating owned records. No cached section bypass or alternate
encoding selector is introduced. Retain exact byte roundtrip and actual restored
execution controls; artifact preparation cost and startup effects remain unknown
until representative quantitative acceptance is permitted.

Completing plans restored the EXI2 extent but the strict oracle still found changed
EXI2 fields. Hydration currently remaps aggregate_shape for every operation,
including literal/string/boundary records whose source resolver does not assign
an aggregate shape. Restrict aggregate-frame remapping to actual aggregate
operations, matching the source plan contract. Result/native frame checks remain;
no admission check or byte-roundtrip oracle is removed.
