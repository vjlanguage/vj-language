# Runtime generation lease linearization

Status: decision before implementation.

## Boundary and baseline

The generation owner promises atomic publication for new consumers while existing
leases keep the old runtime alive. `acquire` currently copies `current_` under the
owner mutex, drops that mutex, then locks the state and increments its lease count.
A publisher can retire that copied state between those steps. Acquisition then
reports a draining generation even though a new current generation is available.
The HTTP coordinator creation boundary propagates that failure directly.

This is an admission race, not a use-after-free: the copied shared_ptr retains
memory. It is not attribution of the historical HTTP reset observation. Ordinary
source/program/AOT execution and generation ownership remain the product paths.

## Comparison and decision

Linux's kref lookup example keeps lookup and reference acquisition in the same
critical section: https://www.kernel.org/doc/html/latest/core-api/kref.html.
VJ already has safe shared_ptr memory lifetime; the analogous missing atomicity
is between selecting a generation and registering its logical lease.

Retrying on a retired snapshot would add a retry protocol and possible starvation
under continuous publication. A lock-free generation/counter redesign is larger
than the confirmed boundary defect. Retain the existing owner lock through state
validation and lease increment. Both publication and acquisition then use the
existing owner-mutex-before-state-mutex order.

## Invariants and failure modes

- Once a current runtime exists, concurrent successful replacement alone cannot
  make acquisition report a missing/draining runtime. It returns a lease belonging
  to a generation current at some instant during that acquisition.
- Before first publication, acquisition still fails with the existing diagnostic.
- Selection and lease registration linearize under the owner mutex. Publication
  cannot retire the selected state before its lease has been registered.
- Release and drain waits acquire only the state mutex; they never acquire the
  owner mutex. No reverse lock dependency, callback, allocation or compilation is
  added inside acquisition. Lease movement/destruction and condition notification
  retain their existing contract.
- Existing leases retain old runtime/GC/tier/host owners. Retirement still disables
  optional tiers; checked-loop fallback and drain completion are unchanged.
- This changes no language semantics, wire format, selector, cancellation state,
  host effect or shutdown policy. Empty-owner errors and exception propagation are
  unchanged. Migration consists solely of moving the owner-lock release boundary.
- This core correctness repair benefits backend runtime handoff and agent diagnosis.
  Complexity is one lock scope, not a new subsystem. Speedup is unknown.

## Acceptance

Before the repair, run four acquiring threads against bounded publication rounds,
using barriers rather than sleeps. Validate every returned epoch/runtime pair and
record any transient failure after initial publication. Use distinct runtimes,
retain old leases and test drain behavior; do not republish retired runtime owners.
The race test's invariant is deterministic even though its old-code trigger is
scheduler-dependent. A passing old-code run is not proof that the race is absent.

After a reproduced failure, apply the owning lock-scope repair and run Fast/Safe
product/database suites, including existing HTTP generation handoff, tier
retirement, bounded-budget and GC/root tests. Requalify applicable ordinary
Express/Blog source/program/AOT behavior and active computation cancellation.
Do not infer full G3-G5 closure, historical reset attribution or performance parity.
