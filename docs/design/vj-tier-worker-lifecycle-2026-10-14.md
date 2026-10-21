# Promotion worker scheduling and lifetime boundary

Date: 2026-10-14. Status: implemented; scoped correctness gates and current VJ-only acquisitions pass. Full replacement acceptance remains incomplete.

Current JIT scheduling acquires the same mutex held throughout background catalog
construction. A scheduler request can wait for compilation despite asynchronous
promotion. Futures capture this, but default member destruction destroys counters
and mutexes before future fields join; tasks can use destroyed state. Native
catalog accessors return non-atomic references while publication/retirement use
atomic shared-pointer stores. A rooted frame dereferences the selected catalog
without handling retirement between its has check and acquisition. Native job
quota rejection also permanently marks baseline attempted before submitting work.

[V8's optimizing dispatcher](https://chromium.googlesource.com/v8/v8.git/+/HEAD/src/compiler-dispatcher/optimizing-compile-dispatcher.h)
separates queued optimization work from worker execution. [LLVM task-group lifetime](https://www.llvm.org/docs/doxygen/classllvm_1_1ThreadPoolTaskGroup.html)
waits for tasks before group destruction. Compare shared scheduling/compile locks
and implicit future member ordering with short task admission locks, a serialized
compiler catalog and explicit retirement/drain. Select the latter within the
existing bounded two-job coordinator; no second runtime or request compiler path.

## Invariants and lifetime

- JIT task registration holds only its task mutex. Worker/synchronous explicit
  preparation owns the catalog mutex; a worker never needs the task mutex. Only
  final publication holds the publication mutex. Scheduler admission must return
  while a worker is paused holding the catalog mutex.
- Job quota decline is retryable and does not become a compile attempt. Failed
  async submission restores baseline admission and releases its reservation.
  A genuine optional compiler failure keeps existing typed/native fallback. No
  compilation or waiting is moved onto the ordinary request path.
- Catalog reads are atomic shared-pointer snapshots. A selected owner remains
  pinned through native entry even after retirement clears the published pointer.
  If retirement wins acquisition, the rooted frame clears native choices and
  continues from the same checked cursor with its unspent quantum; no prefix,
  effect or input is replayed. Borrowed calls retain their strict proof.
- retire closes eligibility and discards future publication without waiting.
  The destructor retires then joins baseline/JIT/trace futures before any fields
  are destroyed and without holding locks needed by workers. Compiler tasks own
  only checked inputs; program, atomics, mutexes and trace context remain valid
  until drain completes. Trace callbacks are observation-only and must not
  destroy their invoking owner. Destruction belongs to the external runtime
  owner, never a compiler worker.
- Compilation is not forcibly interrupted; a retired job completes and its
  publication is discarded. Public callers pin the tier owner for method calls;
  concurrent last-owner destruction with unowned raw API calls is invalid. OOM
  or thread-submission failure cannot publish partial code or leak quota.
- Checked package/value/scheduler/GC/cancellation/native ABI and artifact formats
  stay unified. Current producers/artifacts are reacquired. No extra eligibility
  cache, selector or legacy adapter is introduced.

## Acceptance and disposition

Pause a genuine compilation using its existing diagnostic callback. Demonstrate
that another scheduling request waits before the repair; after repair it must
return before releasing the worker. Fill both compiler reservations and verify
baseline submission retries after pressure clears. Retire and destroy with a
paused worker; release it and prove drain completes without late publication.
Verify atomic catalog snapshots survive retirement. Run Fast/Safe product and
scheduler/GC, owner/compiler-owner, middleware, Blog GA and current ordinary
source/long-GC/startup acquisitions. No Node comparisons before full replacement.

Runtime-core placement supports HTTP/automation responsiveness and lifecycle
repair. Complexity is one task mutex and explicit drain/snapshot rules. Timing
acceptance remains unknown; the controlled pause is a correctness reproduction,
not a throughput benchmark.

The audit also finds compile_jit currently constructs another baseline-emitter
catalog. Distinct optimizing JIT semantics/code ownership remain an incomplete
five-tier requirement; this lifecycle repair does not claim to solve that gap.


The existing startup trace records background reservation release after the
atomic count update. This permits deterministic pressure tests to distinguish
published code from released worker capacity; release events also include failed
submission cleanup and must not be counted as successful compilation.


## Published native entry acquisition

The storage catalog also holds its mutex across code emission and relocation.
Both ensure_compiled and run acquire that mutex even for an existing executable
entry. A JIT worker compiling another function can therefore block execution
of already published code after task admission is repaired. Add a controlled
native invocation reproduction before changing this owning boundary.

Publish each function's sole entry word atomically after its allocation owner is
installed and executable memory is admitted. Readers acquire that entry directly;
only an absent entry enters serialized compilation. run uses the same atomic word
without a catalog lock. The code catalog pins allocation lifetime for execution.
Its fixed function vector is sized before publication; movable slot construction
is bootstrap-only and must not occur concurrently with readers. code_bytes and
allocation/image construction keep their existing mutex. Native ABI and emitted
instructions do not change. No second entry cache or executable owner is added.


## Verified checkpoint

Evidence: `../plan/evidence/tier-worker-lifecycle-20261014T133622Z/`.
Controlled compiler pauses reproduced blocking admission and published execution.
Repairs pass ReleaseFast/ReleaseSafe product checks, scheduler/GC, owner,
compiler-owner, middleware and full Blog GA. Five ordinary 65-response runs,
one distinct 2,049-response GC-policy run and five rounds per startup lane pass
body/header/database/shutdown validation. These are scoped correctness and startup
attribution acquisitions, not a complete replacement or Node performance gate.
Finite compilation must finish before destruction; worst-case drain latency and
all independent end-to-end performance thresholds remain unknown.
