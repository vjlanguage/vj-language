# Explicit logical function binding layout

Status: implemented and scoped Fast/Safe/source/artifact/AOT gates passed; semantic package runtime integration remains open.

## Confirmed boundary and comparison

Owner encoding emits logical function IDs in physical function-table order. Decode
retains only an unordered body set. Component publication reconstructs physical
indices from package order and contiguous symbol ranges, discarding the encoded
binding order. Equal signatures cannot authenticate this reconstruction. Interleaved
package functions require an exact logical ID to physical slot relation.

LLVM ORC separates symbol identity from its materialized address and resource owner:
https://llvm.org/docs/ORCv2.html
The JVM specifies checked resolution from symbolic references to concrete values:
https://docs.oracle.com/en/java/javase/26/docs/specs/jvms/jvms-5.html#jvms-5.4.3
VJ retains explicit binding rows as the immutable owner contract, rather than
reconstructing them from package counts. Table placement is a generation property;
package/symbol identities remain logical. Runtime slot binding and owner decoding
consume the same ordered rows. Package units reference those exact slots instead
of assuming each package occupies one contiguous interval.

## Invariants, lifetime and failure

Every physical function slot has one authenticated logical body identity; every
logical body occurs once. Metadata body insertion publishes the set and ordered
row atomically under allocation failure. Duplicate IDs and absent packages fail.
Component freeze requires exactly as many binding rows as function descriptors and
binds row ordinal to the physical slot without using package iteration order.

Package-local symbols are dense for current executable packages. A package view
owns a bounded immutable symbol-to-physical-slot vector, sharing the already admitted
source/table storage. Slots must be in bounds and unique. References validate their
logical caller/target, required signature and asynchronous contract through the one
frozen closure. No new resolver or copied runtime body is introduced. Shared table
storage and references remain retained by the source generation; each runtime tier
uses that same closure. Deferred source linking still has physical storage chunks;
this step does not claim semantic package partitioning is finished.

The owner codec uses one strict VJLK5 format. It preserves physical binding rows,
records an explicit primary package, and validates its total body count rather than
interpreting it as a prefix. Package catalog order cannot determine physical slots.
Reject VJLK4; rebuild checked artifacts and the installed std package. No compatibility
adapter is added. Primary owner must exist and have bodies; all rows and reference
records are bounded, duplicate-free, and exact, with no trailing bytes. A source
linker which changes physical table order must publish freshly ordered metadata
for its resulting generation. Dependency bodies copy their authenticated row order.

## Migration and acceptance

Retain current producer and red interleaved-package reproduction. Verify five
functions across three packages in physical order A0,B0,A1,C0,B1, exact function
identity maps and result44, codec round-trip and package-local signature lookup.
Check invalid primary counts, duplicate IDs, out-of-range/nonunique view slots,
truncation, old-version rejection and metadata allocation rollback. Preserve
existing table-input permutation, deferred publication/concurrency and unit-owner
gates. Run maintained Fast/Safe product suites, ordinary generic/monomorphic
source/artifact/AOT validation, compiler/product owner gates and artifact freshness.

This is a compiler/runtime identity-contract change, not a performance measurement.
Startup, ready/first response, throughput, p95, CPU, memory and Node ratios remain
unknown. The full replacement gate still requires semantic package identities to
own actual runtime functions/globals/lifetimes and Blog/Express workloads. Do not
run Node comparisons yet. The full goal stays active.

## Scoped acceptance

Evidence: `docs/plan/evidence/explicit-function-layout-20261015T004921Z/`.
The canonical red test passes table admission, then fails exact physical-slot owner
comparison. The final implementation passes interleaved five-body/three-package
result44, bidirectional slot maps, codec round-trip and optimized shared-table
republish. A single-package int/bool permutation retains distinct signatures.
Huge/sparse symbols, wrong primary counts, duplicate/out-of-range view slots and
VJLK4 reject. Nine body insertion/order replacement allocation failures roll back;
a frozen map contradicting the authenticated rows rejects.

The first two red acquisitions used an invalid direct-call test construction and
are diagnostic fixture failures, not proof of the owner defect. The corrected
fixture includes its required checked function operand and canonical type roots.
The initial green interleaved case passed, then the historical primary-selection
fixture failed because it expected a primary ID to rearrange physical rows. That
fixture now publishes its intended swapped order explicitly. Review found missing
bounds, single-package mapped views and direct primary-count validation; all were
fixed and checked before final acceptance.

Maintained Fast/Safe product suites, ten generic/concrete source/repeat/artifact/AOT
cases, monomorphic provenance, compiler/product owners and identity/freshness gates
pass on the current producer. The installed std package was rebuilt with VJLK5.
Clang-tidy/cppcheck were unavailable; vendor extension warnings remain in raw logs.

This verifies the shared binding-layout boundary. It does not prove the compiler's
semantic package catalog already owns runtime functions/globals: current ordinary
source metadata still synthesizes an aggregate application identity. Source storage
chunks and external export ownership also require migration. Async permutations,
all deferred-owner cases, full Blog/Express correctness and scored performance
remain unverified. Every scored metric and Node ratio remains unknown; no new Node
comparison ran. The full goal stays active.
