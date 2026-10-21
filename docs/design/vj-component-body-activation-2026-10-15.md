# Component deferred body activation

Status: Implemented and scoped verified; full sharing/concurrency and replacement acceptance remain unknown.

## Evidence and architecture boundary

Canonical source publication and lowering job settlement are separate verified
boundaries. Component activation currently publishes its body map/certificate
before root and call-index allocations finish. Partial index arrays can be
mistaken for completion on retry. A canonical source body is not a component
activation certificate; plan admission must explicitly require the latter.
Stable site storage also appends an object before allocating its snapshot, and
initial resize copies the index for each added site.

This runtime-core correction supports backend/automation workloads and makes
agent verification follow one activation marker. It introduces no execution
selector, public language API, compatibility adapter or second runtime.

## Comparison, invariants and lifetimes

Use the content-preservation/reservation principle of
[Rust Vec::try_reserve](https://doc.rust-lang.org/std/vec/struct.Vec.html#method.try_reserve):
prepare allocations before a nonallocating commit. Retrying incremental writes
or rolling back exposed indices is rejected because readers may already hold
those identities. Stable pointees remain individually owned; vector ownership
storage can reserve while immutable pointer snapshots retain reader stability.
Batch site additions publish one snapshot, avoiding repeated whole-index copies
within a body or initial resize. Capacity may change after failed preparation;
visible indices, objects and function metadata must not.

Activation lock order is index, deferred-body, call-state, then direct/closure/
indirect table writers; artifact readers also acquire index before deferred-body.
Prepare all index/kind/publication/error vectors and direct/closure/indirect site
batches under the component index mutex. Table writer locks are acquired in
that fixed order and held until commit/destruction. Reserve storage and snapshot
indices before mutation. Site commits, vector swaps and scalar writes cannot
allocate. Component body-map allocation precedes the final metadata commit while
its mutex hides the inserted entry. Publish certificate body last, with release
ordering; plan admission must acquire that marker even if the source already
has a canonical body. Source owns complete relocated roots and resource pools;
reuse its immutable snapshot rather than making a second body copy or copying
root rows again. Lowering remains outside publication locks.

An OOM before commit leaves activation absent and retryable. A source body may
remain correctly published while component preparation fails; the next attempt
reuses that generation-owned body and never duplicates resources. Existing
component/source lifetimes retain every pointee/snapshot. Table iteration ends at the snapshot retained by begin, using a sentinel;
loading an unrelated newer snapshot for end could overrun the old vector.
Table readers retain immutable snapshots; no live element is moved or removed. Runtime values, GC,
host effects, cancellation and shutdown contracts are unchanged. Dynamic closure
ownership uses one shared atomic fact retained by descriptors, certificates and
plans, so activating a deferred caller does not race plain reads or leave an
already-admitted plan with a stale copied flag. The fact is allocated during
private metadata construction; commit only stores its value. Wider closure
semantics/concurrency remain separately unverified.

## Migration and checks

Replace the stable-site storage/append and component index publication directly.
Remove the unused separate call-index publication entry. Make
publish_deferred_body the activation commit and route both first/reused body
paths through it. Preserve eager-body idempotence and reject identity replacement.
Retain source canonical publication separately. Verify allocation sweeps, retry,
all three index kinds, stable reader references and batched initial resize; then
scoped component activation and ordinary compiler-owner/middleware/Blog GA,
source/artifact startup and GC-window acquisitions. Full replacement correctness
and new Node comparisons remain gated.

## Current evidence

Evidence: `../plan/evidence/component-body-activation-20261014T171204Z/`.
Red site tests detect retained unindexed objects; a separate red snapshot test
detects the old iteration bound before dereferencing out of bounds. An interim
void test fixture lacked an absent return-value marker; that failed acquisition
is retained and the fixture was replaced by actual checked deferred-call
projection. Intermediate pre-sentinel Fast/Safe outputs are historical.

Final always-active Fast/Safe recover 14 site allocation points and 50
activation/plan allocation points. The projected package fixture freezes a lazy
component, publishes an already-checked canonical body, and checks absent/full
activation, retry identity and duplicate prevention. Direct, closure and indirect
calls execute together and return 42. A target plan admitted before caller
activation observes the shared closure authority afterward. This is projection
and execution evidence, not AST lowering/package admission parity. C++ review
found a lock inversion, corrected to index-before-deferred ordering; final review
has no unresolved findings. Static analyzers/race-detector acceptance unavailable.

Guarded product, final-binary owner/compiler-owner/middleware, Blog GA and package
invalidation pass. Five ordinary source Blog rounds validate 325 responses;
a distinct GC-policy window validates 2048 successes and one expected denial
with four collection attempts. Required response/SQL/shutdown oracles pass.
Five source-cold and five fresh checked-artifact rounds pass scoped health/schema/
header/shutdown checks. Linked source/package/configuration/binary identities and
raw outputs are authenticated by SHA-256 manifests. Node comparisons remain off.

Next inspect ensure_shared_locals, which snapshots captures but reads raw mutable
source function instruction vectors without the body publication mutex. This
source audit identifies an incoherent read/race boundary; no reproduced race-
detector finding or complete closure/sharing acceptance is claimed here.
