# Background tier task completion and retry

Status: Implemented and scoped verified. Full replacement correctness and performance acceptance remain incomplete.

## Root cause and contract

Baseline, JIT and trace tasks currently retain `future<void>` for draining, but
also use its validity as a permanent admission veto. Worker allocation failure
therefore consumes promotion forever. A JIT/trace worker arriving while the
baseline catalog is being prepared can likewise consume its only attempt.
This is runtime-core availability for backend services and automation; explicit
outcomes improve agent verification without adding language APIs or selectors.

## Design comparison

Use task outcomes `Retryable` and `Settled` in shared futures. Publication flags
and immutable catalog/trace snapshots remain the actual success authority.
Settled includes successful publication, retirement, structural rejection and
unprofitable compilation. Allocation exceptions and transient baseline
prerequisites are retryable. Keep structural/no-profit tasks valid and terminal
rather than repeatedly launching work for every hot invocation.

Reap only ready retryable tasks under the existing admission mutex. Zero-time
readiness checks never wait for compilation. A still-running task vetoes a new
one even after its quota counter was released. Shared futures permit observing
an outcome without consuming terminal state. Reset the baseline attempt bit only
when reaping its completed retryable task, under the baseline mutex. Determine
baseline retry eligibility under that same mutex, including a pending task,
retryable result, currently unattempted catalog, or newly published snapshot.
Read the publication snapshot after observing completed task state: publication
can race a previously failed prerequisite check, and success must not be
misclassified as terminal failure.

[V8 background compilation](https://v8.dev/blog/background-compilation) separates
background construction from publication and keeps workers away from runtime
heap objects. VJ retains that separation: workers use checked immutable input and
private native versions, never task values or heap roots. This research informs
implemented boundaries, not a claim that V8 uses this particular retry policy.
Replacing futures with detached threads or clearing running tasks was rejected:
both weaken generation lifetime/drain guarantees.

## Invariants, failure modes and lifetimes

The owner snapshots task futures under each admission mutex and drains the
snapshot without that mutex before member destruction. A hot-tier worker may
reap the baseline future, so teardown must not read that mutable future unlocked. Retirement still
serializes with final publication and prevents new promotion. No new frame,
value, scheduler, GC or fallback owner is introduced. Compiler/catalog locks
remain outside task admission locks. Each reserved worker releases its quota
exactly once before reporting completion. Retry cannot start until the old future
is ready. Submission failure restores quota and leaves no task installed.

Worker allocation exceptions return Retryable. Other compilation exceptions and
non-throwing structural/no-profit rejection return Settled. Native-memory failures
reported only as untyped error strings remain an unverified retry classification
scope; do not infer complete resource-pressure recovery. No diagnostic string
matching determines the new outcome. Unexpected future observation exceptions remain terminal. Workers catch their
own allocation failures; a broken task protocol is not guessed to be retryable.
Running workers are always retained and drained.

## Acceptance and migration

Inject one C++ allocation failure on a foreign worker using the existing test
allocator, independently for baseline, JIT and trace. Require consumed injection,
no publication, quota release, successful subsequent admission, original checked
program/catalog identity, two completed jobs, and retirement rejection. Verify
terminal no-profit JIT/empty trace regions do not launch more jobs. Preserve
existing paused compilation, shared quota and destructor-drain fixtures. Add
pending-baseline prerequisite coverage. Run final Fast/Safe product checks,
ordinary owner/compiler-owner/middleware/Blog GA and current multi-round VJ-only
workload/startup acquisitions. Retain failures and all actual binary identities.
Full replacement correctness remains required before Node comparisons.

## Final evidence

Evidence: `docs/plan/evidence/background-tier-retry-20261014T155354Z/`.
Pre-change Fast fails baseline recovery. Final Fast/Safe verify worker allocation
recovery in all three tiers, pending-baseline JIT/trace recovery, terminal
suppression, original catalog identity, quota releases and retirement. Existing
paused/drain tests and 64 retry/destruction stress rounds pass. Manual review
found no unresolved findings after mutex-snapshotted drain and completion-before-
publication observation fixes; no race-detector claim. Final product build,
final-binary owner/compiler-owner/middleware and Blog GA pass. Current five-round
Blog, long GC-policy and separate source/artifact startup acquisitions pass.
Intermediate pre-drain and pre-publication-recheck cohorts remain historical,
with exact source/output identities. Final acquisition hashes authenticate the
GA-produced binary, separately from the pre-GA build. No new Node comparisons.
