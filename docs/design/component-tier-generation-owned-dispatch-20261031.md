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

## Concurrency and failure modes

Compilation and native execution may overlap. Publication is serialized with
retirement, while catalog and trace construction remain outside the hot path.
An allocation failure before retention discards the candidate. A worker that
observes retirement does not publish. A reader that observes null or a retired
generation falls back to checked execution. Owner destruction waits for worker
completion before reclaiming code memory.

## Migration and acceptance

Replace atomic shared-owner reads in tier capability checks, frame-entry
dispatch, and trace selection with acquire-loads of generation-owned raw
pointers. Preserve shared ownership only in generation-owned retention
containers and construction APIs. Verify publication ordering, retirement,
concurrent publication, allocation-failure fallback, existing component tier
correctness, and the source/program/AOT service correctness lanes on ARM64.
Run x86 only for correctness if that isolated target is available. Do not run
Node comparisons or claim a speedup from diagnostic profiles; follow with a
matched ARM64 ReleaseFast workload and attribute its result to exact binary and
workload identities.
