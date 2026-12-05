# Generation-Owned Tier Dispatch

## Status

Approved implementation decision for the ARM64 tier-entry hot-read path.
This design removes atomic `shared_ptr` reads from dispatch and capability
checks. It does not claim a performance improvement until a matched ReleaseFast
workload demonstrates one.

## Boundary and ownership

`ComponentExecutionTiers` is the immutable checked-program generation owner.
Frames pin this owner for every native execution. The owner retains each
published native catalog and trace plan in ordinary `shared_ptr` storage;
atomic raw pointers publish only immutable objects already retained by that
owner. Native catalog versions retain executable allocations and trace plans
for the same generation.

The compiler worker may build candidates independently. Publication takes the
existing publication mutex, rejects a retired generation, appends the owner,
then release-stores the raw dispatch pointer. Readers acquire-load the raw
pointer and may use it only while they pin the generation. No reader performs
reference-count updates or takes an ownership lock.

## Invariants

- A non-null dispatch pointer always names an immutable object retained by its
  `ComponentExecutionTiers` generation before the pointer is published.
- A frame, scheduler, or background task using a raw pointer keeps the owning
  generation alive for the complete use.
- Retirement release-stores null to all dispatch pointers while holding the
  publication mutex. It does not reclaim published objects immediately.
- The generation destructor retires the owner, drains every compiler task, and
  only then destroys retained catalogs and traces.
- Failed allocation while retaining a candidate leaves the current dispatch
  untouched and follows the existing checked fallback.
- A stale or missing tier pointer selects the existing checked execution path;
  it never changes a checked cursor or repeats a host effect.
- Checked program identity, cancellation, GC roots, host effects, shutdown, and
  native deoptimization remain owned by their existing runtime boundaries.

## Dispatch and retention

Retirement clears dispatch pointers while retaining the catalogue for existing
owners. A published catalogue establishes availability. Source and program
entry normally still require feedback before native promotion, with an explicit
cold-entry allowance at selected call sites. Admitted AOT entries can enter
without crossing the feedback threshold.
[Tier owner](../../engine/cpp/include/vj/component_execution_tiers.hpp)

The retirement fixtures check that an old lease pins its generation, new
leases acquire the replacement, and a pending old job completes after trace
dispatch is disabled.
[Retirement fixtures](../../tests/doctest/engine/component_product_session_test.cpp)

## Migration and acceptance

Verify publication ordering, retirement,
concurrent publication, allocation-failure fallback, existing component tier
correctness, and the source/program/AOT service correctness lanes on ARM64.
Run x86 only for correctness if that isolated target is available. Do not run
Node comparisons or claim a speedup from diagnostic profiles; follow with a
matched ARM64 ReleaseFast workload and attribute its result to exact binary and
workload identities.
