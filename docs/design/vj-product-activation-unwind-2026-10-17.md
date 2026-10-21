# Accepted product activation unwind contract

Date: 2026-10-17. Status: implemented and scoped qualification complete; full objective unproven.

## Baseline and attribution

The current producer8502ddfc11afd03edfaa74164fa4e21b52b4695614ff0d31b6cd9dfd023a5767
passes the previous initializer repair checkpoint. Inspection identifies a broader
boundary gap: drive marks busy for an admitted activation but its guard restores
only busy on exception. Outside ensure_initializers, an allocation exception can
leave phase New or Ready, allowing execute or submit to repeat accepted work.
This is a lifecycle hypothesis until the new regression proves it; no runtime
performance claim is made.

The regression uses a valid counter program and the existing startup phase hook.
It arms the existing allocation injector only after initialization and a real
scheduler advance for the accepted main/submission. It requires bad_alloc and
one accepted-activation observation before checking retry rejection. Execute and
submit are distinct cases; a previously retained result must survive failed later
submission and close. No production instrumentation or selector is added.

## Mature comparison and selected design

Rust documents logical-invariant failures observable after unwinding:
https://doc.rust-lang.org/std/panic/trait.UnwindSafe.html
.NET documents finally cleanup that runs regardless of normal or exceptional exit:
https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/statements/exception-handling-statements

VJ needs its lifecycle state restored at the complete accepted activation boundary,
not only within one initializer helper. Select one drive guard that always clears
busy and marks the session Faulted when unwinding escapes the accepted operation.
Remove the narrower initializer-only exception-state guard; do not accumulate a
separate guard for each host, tier, initializer or result-publication function.
Existing explicit false-return paths continue to set Faulted. No exception is
converted into successful execution or silently swallowed.

## Boundaries and invariants before implementation

- Keep function/type/Task admission and its existing pre-effect rejection before
  the activation guard. Invalid parameterized or non-entry submissions retain
  their current rejection behavior; this change does not turn validation into
  execution or require every pre-admission allocation failure to be terminal.
- The guard begins where the existing busy guard begins: before initialization,
  promotion and root submission. A raised exception leaving this scope faults the
  session before the caller can attempt another operation and clears busy.
- Detect unwinding against the exception count on guard construction, including
  calls made while a caller is itself unwinding. Guard destruction is noexcept
  and requires no allocation. Preserve the original exception.
- One guard covers initialization, synchronous drive, async coordinator creation/run,
  collection and retained result admission. Initializer root matching/diagnostic
  capture remains intact; normal failures still prevent main and session retries.
- Successful canonical result publication retains Ready and existing repeat-submit
  behavior. Existing incoming Ready is preserved while the activation runs so
  quiescent collection behavior does not change. Ownership remains single-threaded;
  busy still rejects re-entry while execution is in progress.
- Do not roll back previously committed globals or host effects. Prevent implicit
  replay after an accepted activation fails. Existing close/destructor, scheduler
  scopes, GC roots, native services and tiers remain their respective owners.
- Failed sessions remain closable. Published results retained from earlier successful
  submissions remain valid. No new cancellation, fallback or runtime owner is added.

## Acceptance and placement

First require the regression to fail on retry rejection after a confirmed injected
post-admission exception. After repair require execute/submit retry rejection,
unchanged accepted count, surviving prior result and idempotent close. Preserve all
initializer/OOM regressions and existing successful repeated-submit/GC behavior.
Run final Fast/Safe prelude/product/database/GC/scheduler/cost-profile gates,
initializer CLI30, existing CLI78, authority10, ordinary promotion6 and representative
source/program/AOT services240. Preserve exact source, binary, commands and failures.

Backend/automation benefit: accepted work is not silently replayed after failure.
Agent benefit: one activation state contract instead of subsystem-specific unwind
patches. Placement is the existing product lifecycle boundary. Complexity is a
wider guard replacing the narrower one. Numeric speedup remains unknown. Fixed
progress populations and no Node comparisons remain unchanged. Full lifecycle
acceptance cannot follow from this scoped regression alone.

## Qualification outcome

The baseline confirms post-admission bad_alloc followed by accepted execute re-entry;
the submit baseline is unobserved because the first assertion aborts. The final
owner passes both execute/submit regressions and retained-result/close checks.
Fresh Fast/Safe suites, initializer CLI30, existing CLI78, authority10, promotion6
and services240 pass. See `docs/plan/vj-final-goal-audit-2026-10-17-activation.md`
for the exact producer, acquisition scope and remaining final-goal gaps.
