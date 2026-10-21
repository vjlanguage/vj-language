# Single product drive ownership

Date: 2026-10-17. Status: implemented and scoped qualification complete; full objective unproven.

## Baseline and confirmed owning cost

The qualified prelude generation79565248796a04a6699be9e07a8244475ed8bbfa835984bb66e2fa42e820d7fe
passes the current Fast/Safe and representative service gates. The product session
still contains two async execution owners. Only one is reachable: the entry plan's
asynchronous flag makes entry_has_http_effect return true, and the earlier async
branch always returns through ComponentHttpJobCoordinator. The later standalone
async signal handler, ProductWake, timer loop, task-result and cancellation code
cannot execute. The private effect-graph walk also cannot affect its callers,
which are guarded by the same asynchronous predicate.

This is control-flow attribution of duplicate maintenance and verification cost,
not a measured startup/runtime slowdown. The original source, executable identity
and branch proof are retained in the uniquely dated product-drive-owner cohort.
Do not fabricate runtime profiles or expected speedups for dead code.

## Mature implementation comparison and decision

Node's process lifetime follows pending event-loop work:
https://nodejs.org/api/process.html#event-beforeexit
libuv requires outstanding handles and requests to be closed before loop teardown:
https://docs.libuv.org/en/v1.x/loop.html#c.uv_loop_close

These support one lifecycle owner for pending work and loop teardown. VJ already
implements that owner in its common async coordinator, covering HTTP, one-shot
migration and background worker entries. Retaining an unreachable signal and
loop implementation creates a second contract to maintain without adding behavior.
Activating it for non-HTTP programs would reintroduce split ownership and is
rejected. Remove it; express the existing async decision directly.

## Boundaries and invariants before implementation

- Keep checked entry admission, type/Task completion validation, initializers,
  canonical result ownership and post-initializer promotion in their current order.
- Every async entry continues through the existing coordinator with the same
  generation lease, scheduler, GC/root set, host effects and cancellation owner.
  No new scheduler, event loop, resource scope, selector or adapter is introduced.
- The admitted entry restriction on async submissions remains; do not enable
  alternate async function submission as an accidental cleanup side effect.
- Synchronous entries retain their synchronous scheduler submission, quiescent
  collection boundary, root-specific completion callback, terminal diagnostic and
  retained result publication. Child terminal events must not complete the root.
- Standalone signals remain owned by ProcessShutdown inside the coordinator.
  Remove only the unreachable product-specific signal flag, handler and wake class.
- No lifespan/concurrency/failure/fallback change is intended: live native producers
  and background tier tasks remain governed by their existing owners; no implicit
  cancellation or forceful teardown is added. Existing failure diagnostics remain
  except diagnostics in unreachable branches.
- Migrate atomically in the product header; remove obsolete helper functions and
  dead async result handling rather than leave compatibility wrappers.

## Acceptance and product placement

Use the maintained Fast/Safe product/database/GC/scheduler/cost-profile/prelude
suites, CLI ownership78, source-authority10 and ordinary promotion6, followed by
fresh Express/Blog source/program/AOT services240 on the final producer. Preserve
failure logs, input identities and generated products. Existing worker and migration
cases qualify non-HTTP async behavior and standalone shutdown through the common
coordinator; retained managed result tests qualify the synchronous path.

No new tests that merely restate the removed predicate are needed. No Node
comparison is permitted before complete replacement correctness. Final G8/R4/I4/C12/P6
populations remain fixed; this cleanup alone cannot promote G1 or close the
historical reset observation. Record source line removal and current evidence,
not an overall completion percentage.

Backend/automation benefit: one lifecycle contract for HTTP, migrations and workers.
Agent benefit: one reachable owner to inspect and repair. Placement: existing
product session, not core language features or a platform package. Complexity
falls by deleting the duplicate unreachable owner. Numeric speedup remains unknown.

## Qualification outcome

The final product header has218 lines instead of401. C++ review and fresh
Fast/Safe suites, CLI78, source-authority10, ordinary promotion6 and representative
services240 pass. All87 declared Express/Blog inputs match the prior checkpoint.
Current evidence is retained in the product-drive-owner cohort; see
`docs/plan/vj-final-goal-audit-2026-10-17-product-drive.md` for exact scope and limits.
