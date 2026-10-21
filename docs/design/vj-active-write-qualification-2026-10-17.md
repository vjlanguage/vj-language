# Active transaction cancellation qualification

Status: implemented and verified in maintained Fast/Safe product/database gates; full goal remains incomplete.

## Scope and invariants

The unified native operation owner now propagates detached cancellation tokens.
The active-read fixture does not prove writer/transaction retirement. Qualify
both row-free ExecuteTransaction and row-producing QueryTransaction under the
same host/task/native owners using an actual SQLite statement execution barrier.
No runtime, execution selector, timeout or queue is added by this qualification.

Before the barrier, commit one baseline row outside the target transaction and
insert another row inside it. Admit the long write and a queued commit under one
execution scope. Admit an independent begin outside that scope. Confirm physical
entry, request scoped cancellation, drain the owner, and keep the worker blocked
while validating cancelled tasks and the independent pending task. Collect with
native work still outstanding to exercise pending capability/input roots.

After releasing the barrier, require native work to stop before processing all
million inputs, the queued commit to stay cancelled, and independent begin to
fulfil only after native/transaction cleanup. Commit a row through that independent
transaction. Validate exact row count and sum, absence of both prior uncommitted
and interrupted-write effects, then close without pending native work.

SQLite interruption can roll back explicit writes; resource retirement must also
release writer intent and connection leases, regardless of whether SQLite already
rolled back. Cancellation does not promise undo of already committed statements.
See the implemented token boundary and official SQLite API comparison in
vj-active-query-cancellation-2026-10-17.md. Do not bypass admission or inject a
fake database owner. Public SQLite extensions are test execution barriers only.

## Acceptance and limits

Run maintained guarded database suites in ReleaseFast and ReleaseSafe. Record
physical entry, actual native callback counts and semantic database values.
Review added C++ tests for races, root lifetimes and realistic owner sequencing.
If runtime source remains unchanged, retain its exact producer identity while
capturing fresh test/source identities; do not invent a binary rebuild identity.
The fixed G/R/I/C/B/P denominators remain unchanged; this qualification adds scoped
semantic evidence, not a completion percentage or a performance measurement.

If a real defect fails this gate, define its owning repair before changing runtime
code and rerun affected product and ordinary service gates with the new producer.
Active-query shutdown, finite native busy waits, blocking extensions and complete
five-tier lifecycle coverage remain separate. Overall goal remains active.

Backend/automation benefit is evidence that cancelled transactions cannot retain
uncommitted effects or prevent subsequent work. Agent benefit is an exact execution
barrier and semantic recovery oracle. Placement is maintained native product tests;
complexity is test-only and expected performance improvement remains unknown.

## Retained qualification

Evidence: docs/plan/evidence/active-write-cancellation-20261017T000347Z/. Stable Fast/Safe pass all four new
fixtures and existing product/database gates; ordinary services validate240
responses. Runtime and binary bytes remain unchanged. Read-only C++ review finds
no remaining scoped issues. The initial missing managed database root in the test
was corrected and its stale-handle failures retained separately. No performance
measurement or full lifecycle completion is claimed.
