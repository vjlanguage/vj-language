# Deferred body job settlement and publication

Status: Implemented and scoped verified; component activation and full replacement acceptance remain unknown.

## Evidence, boundary and alternatives

The canonical source transaction is verified separately. Current lowering jobs
convert bad_alloc into permanently cached diagnostic results. Registry body and
resource maps commit independently; insertion failure can publish a body without
resources and escape before settling its shared promise. Source jobs copy their
result into a promise, adding a failing allocation after lowering. Existing job
lookup also constructs an unused Job for every duplicate registry request.

This runtime-core correction supports long-lived backend and automation programs
and gives agents one typed resource-failure boundary. No public API, execution
selector, compatibility adapter or second runtime is introduced. Net healthy
workload performance improvement remains unknown.

[Go singleflight](https://pkg.go.dev/golang.org/x/sync/singleflight) separates
in-flight duplicate suppression from forgetting a completed request. VJ retains
successful and structural outcomes for its immutable generation, but evicts a
resource-failed job after settling every existing waiter with the original
exception. Unconditional forgetting would repeat structural failures; retaining
all results prevents recovery. Busy waiting, detached work and a second retry
cache are rejected. Body/resources become one registry entry, rather than two
maps with compensating rollback.

## Invariants and lifetime

The source and package registry share the same job representation: a promise,
shared future and (for authenticated registries) generation epoch. Exactly one
owner lowers outside the index mutex. Duplicate callers retain that job and wait
without the mutex. Success and structural errors settle once and remain cached.
Original bad_alloc, including diagnostic/publication preparation failure, settles
as a shared exception before identity-matched job eviction under the index mutex.
New admission cannot race ahead of settlement. Old waiters retain their failed
job; a new caller may retry only after it settles. Other unexpected exceptions
settle and remain terminal; no waiter is abandoned. Promise result moves are
non-allocating; shared state is allocated at job admission. No automatic retry
loop masks sustained resource exhaustion.

The registry publishes one body/resource record under its generation mutex.
Allocation failure leaves no body/resource entry. Existing immutable body
identity checks remain. If a matching body was published while a job lowered,
that job returns the already-canonical resource record, not its private pools. Registry invalidation prepares the new generation entry
before deleting prior indices, then advances the epoch without further
allocation. Old jobs retain their own futures, fail generation checks, and may
never erase a replacement job. The registry/source must outlive method calls;
there are no background tasks introduced here. Frame, heap, scheduler, host
ownership, effects, cancellation and shutdown contracts remain unchanged.

## Migration and acceptance

Replace both source/registry job indices directly, remove the separate resource
map, and retain authenticated publication APIs. Add always-active regressions
for original OOM propagation, successful retry, structural-result caching,
publication allocation failures with no partial resources, generation invalidation,
and duplicate callers. Sweep registry admission and generation changes as needed.
Run guarded Fast/Safe, ordinary owners/middleware/Blog GA and fresh source,
artifact and GC-window acquisitions. Retain red failures and exact identities.
Component call-index/body activation remains a separate owning boundary. Complete
replacement correctness and Node comparisons remain gated and unknown.

## Current verification

Evidence: `../plan/evidence/deferred-job-settlement-20261014T165341Z/`.
Pre-change original-OOM assertion fails because OOM becomes a cached error.
Review identified a matching-body resource mismatch; its concurrent red fixture
fails before returning canonical resources. Both failures and exact test/source
snapshots are retained. Final Fast/Safe recover two publication allocation points
and ten whole-job admission points across source and registry. Long diagnostic
allocation failure, structural caching, 16 four-reader recovery rounds, epoch ABA
eviction and canonical resource identity pass. No unresolved C++ review findings;
static analyzers and race-detector acceptance are unavailable.

Guarded product, final-binary owner/compiler-owner/middleware, full Blog GA and
package invalidation pass. Invalidation sources, produced artifacts, logs and
traces are retained; only acquisition location and cleanup differ from the
product script. Five ordinary source Blog rounds validate 325 responses. A
distinct GC-policy window validates 2048 successes and one expected denial,
with four collection attempts. Required response/SQL/shutdown oracles pass.
Five source-cold and five fresh checked-artifact rounds pass scoped health/schema/
header/shutdown checks. Current producer and linked acquisitions are authenticated
by SHA-256 manifests. These are scoped correctness and internal attribution
results, not complete performance acceptance or Node comparisons.
