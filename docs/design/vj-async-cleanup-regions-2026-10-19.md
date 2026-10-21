# Checked asynchronous cleanup regions

Status: selected design for the observed cancellation defect; semantic sealing,
body-image/catalogue transport, joined typed-slot cleanup, producer-child
cancellation, and authenticated cleanup-entry root metadata are implemented and
focused-tested. Native/JIT/trace/AOT integration and the exhaustive acceptance
matrix remain incomplete. Existing parser support is not
acceptance.

## Counterexample and owning boundary

An ordinary authenticated Blog upload first creates an exclusive file and then
awaits an INSERT into media. Three external SQLite busy probes establish active
native writer ownership; the newly created file is byte-checked against the
uploaded PNG before client reset. Both direct client cancellation and cancellation
after SIGTERM roll back the database. VJ leaves the file; Node removes it.

The checked scheduler requests cancellation of a shared execution scope and
releases all its job frames immediately. Compensation written after the suspended
database operation cannot execute. The filesystem service correctly retires its
native inputs; it cannot infer ownership of a file after its write operation
has completed. This is missing execution cleanup, not a filesystem worker leak.

The current checked CFG rejects a required asynchronous defer fixture with
`direct CFG statement kind is not implemented`, before user effects. The source
parser's existing defer node does not provide a replacement-runtime solution.

Evidence: `docs/plan/evidence/media-cancellation-20261019T083430Z/`.
Current Node comparison admission is suspended until this counterexample closes.

## Compared designs

| Design | Consequence | Disposition |
|---|---|---|
| Delete every file written by a canceled scope | Deletes intentionally published output and can break committed database references | Reject |
| Disable cancellation around the whole upload | Forces accepted native work to commit and changes the verified cancellation contract | Reject |
| Add a media-specific host operation or post-shutdown orphan sweep | Moves application knowledge into core and cannot guarantee cleanup before acknowledgement | Reject |
| File staging capability alone | Useful library ownership, but does not cover arbitrary async resource compensation or uncertain database commits | Insufficient as the execution mechanism |
| Fire-and-forget cancellation callback | Cleanup can outlive its roots, database or host loop | Reject |
| Checked lexical cleanup regions, with joined async execution | Preserve local ownership and execute cleanup through the existing runtime before terminal acknowledgement | Select |

The selection follows the distinction between requesting cancellation and joining
cleanup. Python recommends [try/finally for coroutine cleanup](https://docs.python.org/3.12/library/asyncio-task.html).
Go's [context.AfterFunc implementation](https://go.dev/src/context/context.go)
starts cancellation work asynchronously and documents that stopping registration
does not wait for callback completion. .NET's
[cancellation registration](https://learn.microsoft.com/en-us/dotnet/api/system.threading.cancellationtoken.register)
also has explicit registration lifetime. These are design inputs, not VJ acceptance
or claims that VJ already implements their semantics.

## Selected semantic boundary

`defer { ... }` registers a cleanup region when control reaches it. Regions run
in reverse registration order on lexical scope exit, return, propagated failure
or cancellation. Locals are read from the retained checked activation at cleanup
execution; no source AST lookup or untyped callback is permitted at runtime.

An async function may await inside its cleanup. The existing scheduler executes
that cleanup with cancellation masked for the cleanup continuation. Masking
applies only to unwinding, not to the original operation. New ordinary child
work cannot be admitted into the canceled original scope. Cleanup tasks still
use the same canonical values, roots, scheduler and native host services.

Cleanup completion is joined. An original Task must not publish its final
canceled/result/failure state and release its cleanup-live values before its
registered cleanup and dependent native retirement have settled. A repeated
cancel request does not restart a region. Failure in cleanup is retained and
must prevent a successful cleanup acknowledgement; it cannot be silently
converted into cancellation success.

Return values and primary failures remain rooted while cleanup runs. Cleanup
cannot return from the enclosing function or jump into its ordinary body.
Nested lexical regions unwind inside out. Attached asynchronous children retain
their existing execution-family ownership; parent resource retirement must join
child cleanup rather than destroy a still-used resource.

## Runtime, lifetime and concurrency invariants

1. Preserve a single checked program and one job/frame owner. Extend the existing
   frame/scheduler states with unwinding; do not create a cleanup interpreter.
2. Cancellation first prevents ordinary resumption and requests native
   interruption. It then schedules cleanup using the retained typed activation.
   Native operations keep their exact lease/input ownership until acknowledgement.
3. Cleanup-live local slots are explicit checked metadata and part of safepoint
   liveness. GC must retain them before cancellation, during cleanup awaits and
   across child calls, native promotion and fallback.
   Until the checked cleanup cursor is materialized, the frame owner uses a
   bounded conservative rule: an `Unwinding` frame retains every initialized
   managed value, and exact CFG pruning resumes only after cleanup settlement.
   This is a safety bridge, not the final cleanup-live metadata contract.
4. Cancellation scopes retain logical provenance. Managed cleanup values remain
   owned by registered frame/root records, not raw callbacks inside the scope.
   Each registration receives an activation-local token in addition to its
   checked defer-site identity. The site identity describes the checked body;
   the token distinguishes repeated registrations such as loop iterations and
   is required for completion, so stale completion cannot match a later
   registration at the same source site.
5. Cleanup continuations use the same owner thread and ready queue. Native
   workers never inspect managed slots or invoke language cleanup.
6. Allocation failure while registering cleanup must fail before ownership is
   transferred to work that requires that cleanup. Publication is transactional.
7. Listener drain, runtime close and process exit include outstanding cleanup and
   native retirement. An empty socket set does not prove resource retirement.
8. Synchronous cleanup obeys the same execution model without requiring a Task
   allocation. Async cleanup preserves its checked Task completion shape.

## Checked package and tier integration

Semantic publication must seal cleanup body topology, lexical scope identities,
checked expressions and legal exits before main or user-visible effects. The
checked body now emits canonical cleanup-region rows, and authenticated body
image/catalogue transport carries and validates their owner/child/parent
topology. Checked CFG metadata still must encode registration, normal unwind and
cancellation edges.
Artifact readers validate those edges, register/slot shapes and cleanup entry
ownership; malformed or old incompatible packages are rejected explicitly.

Typed-slot execution is the correctness baseline. Native baseline, JIT, trace
and AOT use the same unwind metadata and frame state. Unsupported cleanup
instructions return through the existing recoverable typed cursor. Borrowed
whole-function execution requires proof that it cannot bypass registration,
unwind or cleanup safepoints. Do not add another whole-function eligibility cache.

## Required checked-CFG/runtime contract before implementation

The first runtime cut-in must add one authenticated record to the existing
checked function representation; it must not introduce a second cleanup
interpreter or a source-AST callback. Each record contains:

| Field | Owner | Invariant |
|---|---|---|
| `site_identity` | checked body image | Matches exactly one sealed `CleanupRegion.statement_index` |
| `body_function` | checked CFG | Is the admitted function containing the cleanup body |
| `body_block` | checked CFG | Is an authenticated entry block for the lowered cleanup body |
| `parent_block` | checked CFG | Is the lexical registration block; registration is reached before ordinary effects |
| `registration_token` | frame activation | Is allocated only when execution reaches the registration record; completion requires this token |

The ordinary cursor advances past a registration record without entering
`body_block`. Cancellation, return, and failure replace the ordinary terminal
cursor with a cleanup cursor containing `(site_identity,
registration_token, body_block, parent_block, terminal_outcome)`. An awaited
cleanup restores that exact cleanup cursor before publishing another scheduler
boundary. A cleanup body cannot branch into the ordinary cursor or publish the
enclosing outcome directly.

The wire codec must authenticate all five fields and reject missing, duplicate,
out-of-owner, or parent/child-inconsistent rows. Native baseline, JIT, trace,
and AOT admission must reject the record until their deoptimization state can
materialize the same cleanup cursor. This section is an implementation
contract only; the current source still lacks these CFG/runtime records and
must not be counted as cleanup support until the positive and malformed tests
for this contract pass.
Source/artifact identities and format versions must invalidate incompatible
packages and native images; do not retain a compatibility runtime.

## Application compensation and late commit

The upload must register cleanup before publishing its file. Cancellation cleanup
must reconcile the durable media row by the exact owned storage path before
removing the file. A native INSERT can commit before a cancellation notification
reaches the language continuation; a canceled Task value alone does not prove
rollback. If that row exists, retain the committed file. If absence is established,
remove the provisional file. A database/cleanup failure is an uncertain outcome
and must be reported instead of deleting blindly or declaring successful cleanup.

This general mechanism also applies to automation resources, connections and
temporary output. Application-specific reconciliation stays in Blog; checked
cleanup semantics belong in compiler/runtime core because public composition
cannot run code after its owning frame has been destroyed. Standard-library
filesystem operations remain ordinary host effects.

The current host boundary now provides an explicit `fs.commitFileAsync(path)`
operation. It removes a successfully created path from the provisional scope
ledger and is tested against cancellation after commit. This closes the native
ledger race and prevents blind deletion of a path already committed by the
application, but it does not replace the required checked cleanup region or
the Blog-side durable-row reconciliation proof.

The current VJBlog upload observer now passes both client-cancel and drain-cancel
for the source, checked-program, and `--aot` entry lanes. This is bounded product
evidence for the file/database host-effect contract; it does not qualify nested
cleanup, forced collection, tier promotion/fallback, or arbitrary application
cleanup bodies.

## Migration and required acceptance

## Runtime cut-in order

The next implementation cut-in is deliberately ordered at the existing owners:

1. `checked_expression_cfg.hpp` must lower each sealed `defer` site to an
   authenticated registration record containing the cleanup entry block and
   lexical parent; the ordinary path must skip that block.
2. `component_job_frames.hpp` must retain the original terminal outcome while
   an activation-local registration token is unwound, and must restore the
   exact cleanup cursor after an awaited cleanup body.
3. `component_job_scheduler.hpp` now admits frame cleanup before cancelling
   the task store; it must run the returned region through the same
   checked cursor, join its `Await`/`Return` boundary, then request the next
   region or publish the retained terminal outcome. Cancellation preflights
   every frame in the shared scope before mutating any producer, and frame
   retirement rejects an unsettled cleanup stack.
4. `component_root_liveness.hpp` and the admitted block maps must mark
   cleanup-live values across the cleanup cursor and every suspension.
5. Native, JIT, trace and AOT entry paths must reject or deopt at the same
   registration/unwind boundary until they can preserve this state exactly.

Each step requires a positive and malformed test before the next step is
accepted. A registration record without scheduler execution is metadata only;
it must not be counted as checked cleanup support.

- Seal defer topology in the semantic product and encode checked cleanup regions.
  **Completed for checked body sealing, authenticated body image/catalogue
  transport, and typed-slot registration/runtime execution.**
- Preserve cleanup-live roots through authenticated cleanup-entry metadata and
  introduce joined frame unwinding in the existing scheduler, including
  cancellation and propagated execution failure. **Implemented for typed-slot,
  native, trace, fallback, and AOT lanes in the retained 512-iteration probe;
  the exhaustive cleanup matrix remains open.**
- Update package/artifact validation and all five tier boundaries together.
- Apply the general contract to upload compensation, including the late-commit
  reconciliation case, without a route-specific runtime selector.
- Verify normal exit, early return, nested LIFO, break/continue, thrown failure,
  repeated cancellation, async cleanup, cleanup failure, allocation failure,
  child ownership and stale notification rejection.
- Verify forced GC and promoted/fallback/AOT state during cleanup suspension.
- Pass the real PNG upload cancellation counterexample and database/file effects
  through source/program/AOT on Fast/Safe. Add an actual commit-before-language-
  delivery race; a long-running rollback case alone is insufficient.
- Rebuild/requalify changed owners and publish fresh authenticated correctness
  admission before any new Node comparison. Earlier positive bounded results
  remain historical evidence, not override authority for the counterexample.

No performance improvement or final-goal completion is inferred from this design.
