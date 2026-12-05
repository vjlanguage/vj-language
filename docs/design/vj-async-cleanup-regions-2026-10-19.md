# Checked asynchronous cleanup regions

Status: selected runtime design for cancellation cleanup. Typed-slot joined
cleanup and VJBlog source/program/AOT upload cancellation have bounded
verification. Language failure unwind, cross-tier cursor preservation, and the
full upload late-commit race remain open. This is not full semantic or
performance acceptance.

## Decision

Cleanup is owned by the checked activation and scheduler. Cancellation must
join registered cleanup and dependent native retirement before terminal
acknowledgement releases cleanup-live values. Fire-and-forget callbacks and
scope-wide cancellation suppression cannot provide that ownership or join.
Application-specific compensation stays in Blog; the compiler/runtime owns
execution of cleanup after the suspended frame would otherwise be retired.

The motivating upload failure is a file created before an awaited media INSERT.
A native INSERT may commit before cancellation reaches the language
continuation, so a canceled Task does not prove rollback. Cleanup must reconcile
the durable media row by its exact storage path before deleting the file. A
database or cleanup error is an uncertain result and must not be treated as
successful cleanup. Historical reports cite an acquisition that is absent from
this checkout, so its measurements are not independently verifiable here.

## Implemented boundary

The C++ checked body carries canonical cleanup-region rows through authenticated
body images and CFG admission. The typed-slot scheduler joins registered cleanup
on return and cancellation; producer-side asynchronous failures queue cleanup
before rejection. `fs.commitFileAsync(path)` removes committed output from the
provisional scope ledger. Current source and focused test owners are recorded
in the [claim audit](../plan/evidence/architecture-source-audit-2026-12-04/reviewed.tsv).

The maintained VJBlog observer passes client-cancel and drain-cancel cases in
source, checked-program, and `--aot` lanes. These cases cover the file/database
host-effect contract only; they do not establish arbitrary cleanup behavior,
forced-GC safety, or tier fallback.

## Open semantic and acceptance gaps

- A language `FAILURE` terminator currently aborts the remaining cleanup stack.
  Route it through joined cleanup before publishing terminal rejection.
- Requalify native, JIT, trace, and AOT paths for registration, cleanup
  suspension, and exact fallback-cursor preservation. The previously reported
  512-iteration probe has no retained artifact in this checkout.
- Add maintained coverage for source throw through awaited cleanup, nested
  LIFO, break/continue, repeated cancellation, cleanup failure, allocation
  failure, child ownership, stale notifications, and forced collection during
  suspension.
- Re-run the PNG upload counterexample through source/program/AOT on Fast/Safe
  with a retained commit-before-language-delivery race and durable-row
  reconciliation. The existing cancellation cases do not establish this race.

No workload-wide correctness or performance conclusion follows from the
bounded cases above. Historical results do not override the current source
boundary.
