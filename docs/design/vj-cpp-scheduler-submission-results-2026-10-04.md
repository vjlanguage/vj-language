# Persistent scheduler submission admission

Status: C++ scheduler component implemented and reviewed. Typed-slot diagnostics
pass. Public session routes, compiled strategy qualification and equivalent
application performance remain incomplete.

## Contract and implementation

`vj_cpp_task_scheduler_submit` admits an ordinary materialized function into the
existing scheduler. The previous root must be fulfilled, failed or cancelled,
and the serialized owner must be between drive/admission turns. Closures and
registered module initializers are rejected. Argument and state-layout validation
remain owned by execution preparation.

The candidate shares the existing globals and arenas and copies its arguments.
Preparation skips the initializer list. Frame roots are prepared before task
publication. Existing task insertion rolls back failed slot/queue allocation;
the root slot and returned handle change only after insertion succeeds. Admission
does not execute user code. Successful admission means queued, not fulfilled.

The host registration, heap attachment, callable validator, collection thresholds,
background tasks and external operations remain owned by the same scheduler.
Pending external operations and runnable background work do not prohibit a new
submission once the previous root is terminal. RAII driving/submitting guards
reject recursive owner operations. Host task creation during normal driving
continues through its existing boundary.

The previous root becomes an ordinary historical task, without immediate
retirement. Callers retaining its result or handle must publish those values
through the existing root mechanisms before later collection. The scheduler does
not retain every historical result automatically.

## Diagnostic verification

The reviewed acquisition records eight successful compiler/test commands:

- Submission fixture normally and under ASan/UBSan.
- Existing typed-slot interpreter suite.
- Checked function append fixture.

The fixture checks initialization once, accumulating globals over submissions,
invalid entry/argument rejection with untouched output and previous result,
module-initializer rejection, external-task survival and settlement, subsequent
submission after cancellation, and retained host binding. A background host
callback runs after the root is terminal and verifies rejection of nested submit
and run. This isolates owner reentrancy from nonterminal-root rejection.

Review found that the first API draft could explicitly queue a registered
initializer again. The current preflight rejects that entry before preparation.
The earlier diagnostic acquisition is retained and is not current acceptance.
The initial fixture's invalid integer-returning initializer was also retained;
the fixture now uses the existing parameterless void contract.

[Reviewed commands, outputs and explicit source identities](../plan/evidence/cpp-scheduler-submission-2026-10-04/reviewed-diagnostics.json) (unavailable)
are component diagnostics only. This acquisition is unsealed and does not cover
the complete header dependency closure. Both code reviews approve the scoped
owner after correction. All 3,399 pinned Rust/Cargo inputs match the baseline.

## Remaining acceptance

- Allocation failure injection across execution, root preparation and queue
  publication; failed-root recovery and closure-entry rejection.
- Heap and historical-result rooting, collection and stale task generations
  across submissions; new roots awaiting retained background tasks.
- Actual Native/AOT owners and coordinated Tiered/Trace catalogue growth.
- Incremental source, type, literal and global-layout admission; public REPL/debug
  routing through the selected engine.
- Source-bound product acquisition and equivalent application measurements.

Backend/automation benefit: runtime and service continuity across accepted work.
Agent benefit: explicit admission, completion and lifetime contracts. Placement:
engine/scheduler infrastructure. Complexity cost: transactional root admission and
serialized owner guards. No new language syntax or standard-library API is added.

No startup, throughput or latency improvement is claimed. The full goal remains
active; these tests do not establish five-strategy product cutover.
