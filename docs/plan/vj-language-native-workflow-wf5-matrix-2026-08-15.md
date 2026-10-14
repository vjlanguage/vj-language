# WF-LANG-005 Quantified Matrix and Batch Queue

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Active execution baseline
**Date:** 2026-08-15
**Authority:** `docs/plan/vj-language-native-workflow-plan-2026-08-07.md`

## 1. Measurement rule

This document turns the remaining WF-LANG-005 work into a frozen matrix of
atomic owner cells and executable batches. Historical evidence paragraphs in
the parent plan are immutable history. They are not re-counted, renamed, or
removed, and they do not silently expand the denominator.

The denominator is the set of matrix cells in §3. A cell is `closed` only when
all required evidence gates pass through the owning implementation:

```text
G0 source shape and negative rejection
G1 AST / semantic / Workflow IR ownership
G2 source-backed VM terminal-state behavior
G3 generated-native terminal-state behavior
G4 durable state, recovery, or explicit N/A contract
G5 formatter and native-vjls coverage
G6 cross-control regression and evidence-index update
```

`partial` means the implementation or one execution path is proven but at
least one required gate remains open. `rejected-by-contract` is closed only
when the unsupported form has an owning compiler diagnostic and negative
fixture. `not-applicable` is excluded from the denominator only when the
contract explicitly records why.

The completion metric is therefore:

```text
WF5 completion = closed cells / 20 total cells
Batch completion = closed batches / 7 total batches
Evidence completion = passed required gates / required gates for closed cells
```

## 2. Frozen historical baseline

The following are frozen as previously completed bounded slices. Their source
fixtures, commands, and evidence remain in the parent plan and evidence index;
future work must not reopen them under a new name:

- retry fixed/exponential backoff, predicate, mutation, and sequential once;
- timeout/wait execution and nested frame advancement;
- one-catch try/catch/finally and current-scope cancellation;
- static-key once claim, abrupt-termination claim durability, result replay,
  fail-closed in-flight behavior, and bounded parallel replay;
- single-owner durable compensation recovery, non-durable parallel
  compensation, and non-durable retry compensation;
- once suspension/compensation/cancellation rejection at lowering;
- native/VM parity, formatter, and native-vjls evidence already recorded for
  the above slices.

These historical records are frozen at `partial` or `ga-verified` exactly as
recorded. They are not counted as new open cells in §3.

## 3. Frozen residual matrix

| Cell | Capability × policy boundary | Batch | Required closure | Status |
| --- | --- | --- | --- | --- |
| WF5-M01 | retry × parallel composition | WF5-B01 | deterministic attempts, failure ordering, VM/native | closed |
| WF5-M02 | retry × suspension/timeout | WF5-B01 | durable attempt/frame restore, terminal parity | closed |
| WF5-M03 | retry × cancellation | WF5-B01 | cancellation ordering and cleanup | closed |
| WF5-M04 | retry × durable compensation | WF5-B01 | snapshot/replay without duplicate effects | closed |
| WF5-M05 | timeout × parallel children | WF5-B02 | child ownership, expiry, sibling terminal state | closed |
| WF5-M06 | timeout × durable replay | WF5-B02 | timer identity and restore | closed |
| WF5-M07 | try × multiple catch dispatch | WF5-B03 | ordered type matching and negative cases | closed |
| WF5-M08 | try × suspension/cancellation | WF5-B03 | scope recovery and cleanup parity | closed |
| WF5-M09 | try × durable replay | WF5-B03 | frame and handler restoration | closed |
| WF5-M10 | cancellation × parentScope | WF5-B04 | ownership, child ordering, VM/native parity | closed |
| WF5-M11 | cancellation × expression target | WF5-B04 | target resolution and invalid-target rejection | closed |
| WF5-M12 | cancellation × durable replay | WF5-B04 | durable cancellation snapshot and cleanup | closed |
| WF5-M13 | suspension × durable identity/resume | WF5-B05 | duplicate delivery and resume-source contract | closed |
| WF5-M14 | suspension × cancellation cleanup | WF5-B05 | cancellation hook and restored pending state | closed |
| WF5-M15 | once × external-effect recovery | WF5-B06 | explicit host recovery/compensation policy | closed |
| WF5-M16 | once × compensation replay | WF5-B06 | explicit rejection of ambiguous replay; no duplicate effect and deterministic undo are N/A | closed |
| WF5-M17 | compensation × durable parallel snapshot | WF5-B06 | branch-local merge and restore | closed |
| WF5-M18 | compensation × retry/parallel durability | WF5-B06 | composed snapshot and replay policy | closed |
| WF5-M19 | replay × cross-control policy | WF5-B07 | versioned result/choice/retry/once replay rules | closed |
| WF5-M20 | retry × exponential jitter | WF5-B07 | seeded replayable randomness and durable recovery | closed |

Current frozen denominator: **20 cells, 20 closed, 0 partial, 0 open**. This is a new
residual denominator; it does not claim that previously implemented WF5 work
was undone. WF-LANG-005 is complete; the next phase-owned residual is
`WF6-M01` in the independent WF-LANG-006 matrix.

The twenty closed cells are evidenced by the bounded retry/parallel composition,
retry-owned timeout/suspension, retry cancellation, and durable retry
compensation closures, try recovery/replay, and bounded parent-scope
cancel/identity/cleanup, external-effect recovery, and explicit once/compensation
rejection and durable parallel-compensation closures in the parent plan and
evidence index. Broader
cross-control cancellation policy remains represented by the later ownership
cells and is not silently included in M03 or M10. The first executable residual
cell is now `WF6-M01` in the independent WF-LANG-006 matrix.

## 4. WF5-M02 closure evidence

`workflowRetryTimeoutSuspension` closes the retry-owned timeout boundary on
macOS arm64. The source-backed VM target proves a retry body that suspends in a
timeout body, persists the retry/frame/timeout state through SQLite close and
reopen, expires the restored timeout, schedules exactly one retry, re-registers
the same timeout operation identity for the second attempt, and reaches
`FAILED` after the second timeout without losing or duplicating the Activity
failure sequence. The generated-native host repeats the same sequence. The
source fixture compiles to native object form, `vjfmt --check` passes for the
source and matching LSP fixture, and the exact native `vjls` case passes.

## 5. WF5-M03 closure evidence

The retry cancellation owner covers root `retry`, retry nested under
`parallel`, retry nested under `foreach`, and retry-owned `timeout` scopes. The
source-backed VM and generated-native macOS arm64 hosts cancel while the retry
body is waiting; cancellation invokes each active wait/timeout hook exactly
once, clears the retry scope, schedules no further attempt, and executes no
Activity. Focused source fixtures compile, formatter and exact native `vjls`
cases pass, and the existing nested replay hosts remain green after the
cancellation assertions.

## 6. WF5-M05 closure evidence

`workflowParallelTimeout` closes the timeout-owned parallel-child boundary on
macOS arm64. A timeout branch and an independent sibling wait are started in
one `parallel`; expiring the timeout cancels only the timed wait, runs the
timeout handler, and leaves the sibling pending. Resuming the sibling then
reaches the parent `parallel` completion and executes the following parent
operation. Source-backed VM and generated-native hosts prove the same terminal
ordering, with native object emission, formatter, and exact native `vjls`
coverage passing.

## 7. WF5-M06 closure evidence

The timeout durable-replay owner uses the canonical `workflowParallelTimeout`
fixture and the public VM/native parallel snapshot adapters. Both adapters
persist the suspended timeout branch and sibling wait through SQLite close and
reopen, restore into a fresh instance, preserve the original timeout operation
identity, expire only the timeout branch, and resume the sibling to the same
parent terminal state. Source-backed VM and generated-native macOS arm64,
state-store, formatter, and exact native `vjls` gates pass.

## 8. WF5-M07 closure evidence

`workflowTryMultipleCatch` closes ordered Workflow catch dispatch on macOS
arm64. Lowering preserves all catch clauses and their optional type names in
the IR. The runtime selects the first matching typed clause, falls back to the
first untyped clause, and propagates an unmatched typed failure. The
source-backed VM gate covers a mismatch followed by a matching clause and an
unmatched typed failure. The generated-native host covers the same
`RuntimeError` dispatch. The source and paired LSP fixture pass `vjfmt --check`
and the exact native `vjls` case (`1/1`); the native adapter regression also
passes after the public ABI update.

## 9. WF5-M08 closure evidence

`workflowTrySuspension` closes the try-suspension/cancellation boundary on
macOS arm64. After a `wait` suspends the try body, resuming the same
suspension executes a failing Activity, dispatches to the typed catch, and
executes `finally` exactly once in both source-backed VM and generated-native
hosts. Cancelling while the wait is pending invokes the wait cancellation hook
once and executes neither catch nor finally. The root fix preserves the try
operation identity in the suspended root scope and routes post-resume failure
through the same ordered catch selector as immediate execution. Formatter and
paired native-vjls checks pass.

## 10. WF5-M09 closure evidence

`workflowTrySuspension` closes the bounded root `try` durable-replay owner on
macOS arm64. The opaque `VjWorkflowTrySnapshot` preserves the root frame stack,
active handler scope, pending suspension, and next-suspension identity. VM and
generated-native instances persist the serialized snapshot through the SQLite
state store, close and reopen the store, restore into fresh instances, and
resume to the same typed catch and `finally` order without replaying the
pre-snapshot wait. The state store records save, restore, and completion audit
transitions. Unsupported collection/retry/timeout nesting remains outside this
bounded root owner and is represented by later WF5 cells.

## 11. WF5-M10 closure evidence

`workflowCancelParentScope` closes the bounded `cancellation × parentScope`
owner on macOS arm64. The LL(*) parser accepts `cancel parentScope` only as a
native cancellation target; lowering admits it only inside a `parallel` child
and rejects root-level use. The source-backed VM and generated-native host
start a sibling wait, execute the parent cancellation, invoke the wait cleanup
hook in child order, skip the remaining child Activity, and continue with the
outer `after` Activity. The positive and root-negative fixtures pass formatter
and exact native `vjls` checks, and the existing `currentScope` native
regression remains green. Expression-selected targets, join/race/collection
owners, and durable cancellation replay remain later WF5 cells.

## 12. WF5-M11 closure evidence

`workflowCancelExpression` closes the bounded `cancellation × expression
target` owner on macOS arm64. The LL(*) parser now admits a cancellation
target expression, while semantic analysis requires a statically resolvable
declared Activity reference and rejects undeclared names, calls, and dynamic
expressions before IR publication. The canonical binding is preserved in the
`CANCEL` Workflow IR operation. Source-backed VM and generated-native hosts
execute the Activity target and then reach `CANCELLED` without executing the
following Activity. Positive and two negative fixtures pass formatter and
exact native `vjls` checks. Durable cancellation replay is closed separately
by WF5-M12.

## 13. WF5-M12 closure evidence

The bounded `cancellation × durable replay` owner now claims the persisted root
runtime snapshot under a lease before loading it. The cancellation path restores
the pending wait/event through the normal C++20 runtime, invokes the host
cancellation hook, and atomically consumes the claim, root snapshot, timer
claims, and timers while advancing the instance to `CANCELLED`. Timer dispatch is
blocked while the runtime snapshot claim is held, and an expired claim remains
retryable rather than permitting duplicate cancellation. The dedicated SQLite
test proves claim contention, lease expiry, host hook delivery, terminal audit,
snapshot removal, timer cleanup, and no-snapshot behavior after completion.

## 14. WF5-M13 closure evidence

The bounded `suspension × durable identity/resume` owner now carries the exact
pending `suspension_id` on source-bound durable timers. Timer claims return that
identity, and root timer dispatch rejects a mismatched `(operation_id,
suspension_id)` before restoring runtime state. The compatibility timer API
automatically binds a root timer to the current runtime snapshot when possible;
retry timers remain independent because they use the retry snapshot contract.
The focused macOS arm64 test proves mismatched delivery fails closed without
executing the continuation, matching delivery resumes exactly once, and a
second delivery sees no due timer.

## 15. WF5-M14 closure evidence

The bounded `suspension × cancellation cleanup` owner closes the race between a
durable timer delivery claim and cancellation of the restored pending
suspension. A live timer claim prevents cancellation from taking the runtime
snapshot claim; once that timer claim lease expires, cancellation takes the
runtime claim, restores the pending wait through the normal C++20 runtime,
invokes the wait cancellation hook exactly once, and atomically removes the
snapshot, timer claim, and timer while advancing the instance to `CANCELLED`.
The focused macOS arm64 test proves the live-claim rejection, expired-claim
handoff, hook delivery, no continuation execution, cleanup, and idempotent
`NO_SNAPSHOT` result after completion.

## 16. WF5-M15 closure evidence

The bounded `once × external-effect recovery` owner now fails closed when a
durable idempotency claim exists without a committed result and without an
explicit host recovery loader. The runtime never executes the external body a
second time and never reports the unresolved effect as successful. A host may
resolve the effect explicitly by persisting a succeeded or failed result; only
then can a duplicate load that result and complete according to the recorded
outcome. The focused C++20 runtime/state-store test proves unresolved duplicate
failure, one body execution, explicit receipt persistence, and successful
duplicate completion without replay. Existing source-backed VM once, native
once host, and idempotency-result targets pass on macOS arm64.

## 17. WF5-M16 closure evidence

The `once × compensation replay` interaction is explicitly rejected by the
native lowering contract. A `compensate` block inside `once` is rejected before
Workflow IR publication, so the runtime cannot create an ambiguous pair of
external-effect claim and compensation ownership. Consequently there is no
replay or undo path to execute, and no duplicate external effect can be
produced by this form. The canonical
`tests/workflow/workflowOnceCompensationInvalid.vj` negative build reports the
unsupported lowering error, the paired native `vjls` negative case reports the
diagnostic, and the existing once VM/native recovery tests prove that accepted
once forms never replay the external body. This is a closed
`rejected-by-contract` owner, not an implementation of once compensation.

## 18. WF5-M17 closure evidence

The bounded `compensation × durable parallel snapshot` owner now persists the
branch-merged compensation stack together with the parallel child frames and
pending suspension ownership. Parallel snapshot serialization is version 3;
deserialization remains compatible with versions 1 and 2, while restored
compensation entries are validated against the workflow and rejected if they
could suspend. After SQLite close/reopen, the restored parallel workflow
resumes both pending waits, fails at the downstream Activity, and executes the
previously completed branch's `undo` exactly once without replaying `prepare`.
The focused macOS arm64 target and the existing parallel/runtime/state-store
snapshot targets pass.

## 19. WF5-M18 closure evidence

The bounded `compensation × retry/parallel durability` owner now preserves a
retry snapshot whose body has an active nested `parallel` scope. Retry
snapshot capture accepts the nested parallel owner and validates that every
pending suspension belongs to a parallel scope reachable from the retry body;
the previous root-retry guard no longer rejects this valid composition. Retry
snapshot serialization is version 9: it records pending-suspension owner and
child metadata, while versions 1 through 8 remain readable with their legacy
retry-owned pending contract. The focused
`test-workflow-retry-parallel-compensation-snapshot` target persists two
parallel waits and a branch-merged compensation through SQLite close/reopen,
restores them, resumes both waits, fails at `explode`, and executes `undo`
exactly once without replaying `prepare`. The parallel compensation,
runtime-snapshot, source-backed retry-compensation, and state-store targets
pass on macOS arm64. This closes `WF5-M18`; `WF5-M19` is the next residual
cell.

## 20. WF5-M19 closure evidence

The bounded `replay × cross-control` owner now preserves returning Activity
results across a nested retry scope. Child-frame TASK execution uses the same
typed result path as root execution, stores the copied result in
`operation_results`, and retry snapshot version 10 serializes the deterministic
operation-result map after the owner-aware parallel/foreach scope payloads.
Retry snapshot versions 1 through 9 remain readable without a result map.
`test-workflow-retry-result-replay` proves on macOS arm64 that result `7`
survives SQLite close/reopen and restore, the completed Activity is not replayed,
the pending wait resumes, and the runtime succeeds. The existing runtime,
choice/race, parallel-compensation, source-backed retry, and state-store gates
remain the supporting replay evidence. This closes `WF5-M19`; `WF5-M20` is the
next residual cell.

## 21. WF5-M20 closure evidence

The bounded `retry × exponential jitter` owner is now accepted as a
deterministic replay policy. The native grammar accepts
`backoff exponential jitter Duration`; the AST, Workflow IR, artifact identity,
formatter, VM, and native operation metadata preserve the new backoff kind.
Jitter uses a deterministic full-jitter delay in the inclusive range
`1..min(base * 2^(attempt-1), UINT64_MAX)`, seeded from the stable retry
operation identity and failed-attempt index. The seeded public calculation is
shared by VM/native hosts and the durable dispatcher, so closing and reopening
the SQLite store does not change the next timer delay.

`test-workflow-retry-exponential-jitter` proves deterministic bounds and
repeatability plus durable timer recovery and rescheduling on macOS arm64.
The source-backed VM retry target proves positive jitter parsing, VM execution,
snapshot serialization/restore, and terminal parity. The generated-native retry
host proves the same positive metadata and terminal state; positive source
object emission, formatter checks, and native `vjls` coverage pass. This closes
`WF5-M20` and completes the frozen WF5 matrix.

## 22. Batch queue

| Batch | Cells | Task boundary | Exit condition |
| --- | --- | --- | --- |
| WF5-B01 | M01–M04 | retry composition and durable compensation | 4 cells closed |
| WF5-B02 | M05–M06 | timeout composition and durable timer replay | 2 cells closed |
| WF5-B03 | M07–M09 | try recovery, cancellation, and replay | 3 cells closed |
| WF5-B04 | M10–M12 | expanded cancellation ownership | 3 cells closed |
| WF5-B05 | M13–M14 | durable suspension and cleanup | 2 cells closed |
| WF5-B06 | M15–M18 | once/compensation external-effect recovery | 4 cells closed |
| WF5-B07 | M19–M20 | cross-control replay and jitter policy | 2 cells closed |

Batch execution is sequential. Within a batch, cells may be implemented in
parallel only when they have separate owning code and fixtures. A batch is not
closed by aggregate test counts: every listed cell must have its own evidence
record and status transition.

## 9. Change control

The denominator may change only through an explicit matrix revision that:

1. adds, splits, merges, or removes a cell with a written reason;
2. preserves the old cell and batch IDs in an append-only revision log;
3. updates the denominator before implementation begins; and
4. does not mark a cell closed from a supporting document alone.

WF-LANG-006 and later WF phases require their own frozen matrix. They must not
reuse the WF5 denominator.
