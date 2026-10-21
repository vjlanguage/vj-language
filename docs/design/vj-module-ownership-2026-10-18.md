# Module ownership across complete construction and linking

Decision recorded before implementation, 2026-10-18. B2 remains open. Baseline:
`module-generation-20261018T001425Z`; declaration v2 already binds outgoing checked
contexts, while the ordinary diamond still rejects after19 supporting commands.

## Boundary and design comparison

Follow the [module generation separation](vj-module-generation-2026-10-18.md).
Rust's stable crate identity separates persistent names and session placement;
LLVM ORC separates symbol namespaces from materialization/resource ownership.
VJ needs an independently stable package namespace and an explicit immutable
module-generation witness at both unit and root boundaries. Changing only a hash,
weakening exports, or slicing functions from an overlapping owner is rejected.

Each ordinary source construction unit carries one module record: package namespace,
SHA256 canonical physical-module-path identity, and admitted checked-context SHA256.
The path identity has a separate domain and does not depend on manifest/source
contents. Base and concrete generic units can share the same module record. A
closure may contain only one package/generation pair for a canonical module ID.
Equal records deduplicate; any differing generation or namespace rejects before
linking data, allocation, initialization or host effects. This restriction prevents
changed manifests or source revisions from creating two copies of one module's
state. Distinct physical installations remain distinct, regardless of name/version.

Keep explicit anonymous embedding units usable without a module witness. Ordinary
source plans always supply it; capture transports it rather than deriving ownership
from a first function. Such embedding units are not an ordinary product selector.
The source compiler does not use absence as a fallback for invalid ownership.

## Invariants, lifetime, concurrency and failure

- Module rows are compiler construction inputs copied by value. Source generations
  retain them through normal publication and optimization. Complete units own them
  independently of semantic arenas, loaders, initiating callers and runtime frames.
- Module-bearing units define bodies/globals only in their recorded package.
  Imported globals/references retain their own exact logical owners. Derived units
  cannot relabel source definitions as belonging to another module/package.
- Root linked metadata unions rows with exact duplicate equality and conflict
  rejection. Package/body/export/reference admission remains strict. Both ordinary
  source publication and canonical capture/restore must preserve the same row set.
- Metadata insertion is transactional under allocation failure: prepare vector
  capacity before map insertion; subsequent publication is nonallocating. No mutable
  global registry/cache or cross-thread borrowed state is introduced.
- VSU5 retains the64-byte header/table offset and uses header flags plus an optional
  final96-byte row. VJLK9 uses the header module count and final96-byte rows, sorted
  by canonical module identity for deterministic encoding. Bound counts/bytes before
  allocation; reject unknown flags, duplicates, zeros, unknown packages, truncation,
  mismatched root/catalog projections and trailing bytes. Artifact version22 rejects
  prior wire layouts; no compatibility decoder is retained.
- Root metadata does not authorize effects without full existing checked closure
  admission. No GC, scheduler, host, cancellation, fallback or shutdown model changes.
  Failure publishes no usable runtime owner. There is no legacy identity fallback.

## Namespace migration

Only after module-generation conflict transport is active, replace package digests
with namespace keys from their own canonical manifest location/name/version/bytes.
Unmanifested source modules receive their own canonical module-path namespace.
Exclude incoming entry/closure and selected module membership. Keep the whole-program
input acquisition digest unchanged and module declarations bound to outgoing contexts.
Do not check unimported exports or scan arbitrary package directories.

## Acceptance and remaining boundaries

Verify equal-module base/derived coexistence, full equal-unit dedup, same physical
module with different source/manifest/package rejection even when body IDs do not
overlap, wrong owned package, root/catalog ownership tampering, strict new wire
versions/flags/truncation/count bounds, optimization/capture retention, source-free
restore and sampled allocation retry. Then re-run the unchanged ordinary provider
composition oracle, provenance/generics, Fast/Safe core groups and real service lanes.
Preserve exact products, failures and source identities. No Node comparison runs.

B2 still requires the complete source/program/AOT/shared-state/initializer/invalidation
matrix, module initialization ownership/interleaving, and portable template authority.
Any newly exposed canonical resource-domain difference must be fixed at construction,
not hidden by relaxed deduplication. Partial controls cannot close B2 or an original
final requirement. Performance/expected improvement remains unknown.

Backend/automation benefit: independent package composition with one mutable module
state and explicit invalidation. Agent benefit: inspectable owner/generation conflicts
and deterministic transport. Placement: compiler construction and checked linking,
not syntax, platform or standard library. Complexity cost: one optional96-byte unit
record and bounded root maps/rows; actual startup/runtime impact remains unmeasured.
