# Final-goal audit: single product drive owner

Date: 2026-10-17 Asia/Singapore. Scoped qualification complete. Overall RED.
The complete original objective remains active.

## Confirmed boundary and implementation

Cohort: `docs/plan/evidence/product-drive-owner-20261017T144647Z/`.
The prior qualified producer79565248796a04a6699be9e07a8244475ed8bbfa835984bb66e2fa42e820d7fe
and product header are retained. Control-flow inspection proves the later async
standalone driver cannot run: both its predecessor checks call a predicate that
returns true for every admitted asynchronous plan, and the earlier coordinator
branch returns on all outcomes. The private HTTP effect-graph walk consequently
cannot affect either caller. This is structural cost attribution, not a sampled
runtime performance result.

The design preceded implementation in
`docs/design/vj-single-product-drive-owner-2026-10-17.md`.
The product header now directly selects its existing coordinator for asynchronous
entries. The unreachable standalone ProductWake, signal flag/handler, host loop,
cancellation/result logic and private effect walk are removed. The subsequent
synchronous branch directly submits its synchronous root and pumps until that
root completes; child completions still cannot complete the product. Managed
result words remain borrowed from the retained submission container until
ComponentProductResult publishes its own owned result.

Admission, canonical Task/completion validation, initializers and promotion retain
their order. Async submission still requires the admitted entry. Coordinator
signal/shutdown, generation leases, GC roots, host effects and cancellation are
unchanged. No compatibility adapter, runtime selector, alternative scheduler or
fallback owner is introduced. This is a maintenance reduction, not an expanded
language surface or a hidden behavior reduction.

The header moves401 to218 lines, a net removal of183 lines. Retained async drive
implementations move2 to1; reachable async owners remain1. Do not describe this
as removing an active second runtime or as an established speedup. C++ review
reports no remaining scoped blocker, including child completion and retained
result lifetimes. Existing acceptance gates remain required after this change.

## Original final conditions

| Condition | State | Evidence limit or missing acceptance |
|---|---|---|
| 1. Legacy ordinary-path retirement | Unproven | Removes a duplicate unreachable driver; complete transitive retirement audit remains absent. |
| 2. Express/Blog common package/runtime | Scoped integration pass | Fresh source/program/AOT acquisition validates240 responses under this producer. |
| 3. Five coordinated mechanisms | Unproven | Existing promotion cases cover only a narrow execution matrix. |
| 4. Packages/artifacts/invalidation | Unproven | Full semantic/package/artifact matrix remains incomplete. |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Historical failure unresolved | Original reset acknowledgement lacks a matching lifetime witness; passing retries cannot close it. |
| 6. Source-cold/artifact startup | Unproven | Separate equivalent measurements absent. |
| 7. Throughput/p95/CPU/memory | Unproven | All six performance categories and Node ratios remain unknown. |
| 8. Complete current equivalent evidence | Unproven | Scoped current evidence does not establish complete final acceptance. |

No fixed denominator or final-condition count improves from line removal. B remains
one registered historical observation. No Node comparison is permitted before
complete replacement correctness. Shared .env configuration is independent.

## Completed checkpoint

The final producer is
052530c06c1882c6efe082cef1c1eb2001593482d331c244771f66f39403f0c7.
Retained executable bytes and installed compiler alias match. Fresh guarded
Fast/Safe prelude/product/database/GC/scheduler/cost-profile suites pass. CLI78,
source-authority10 and ordinary single-invocation promotion6 pass. The owner guard
passes; an old-generation Blog package rejects before stdout. The native dependency18
qualification is retained only for its unchanged declared build/tool inputs;
it is not represented as a fresh execution this checkpoint.

Current services validate8 Express and72 Blog responses per lane across source,
program and AOT,240 total. Status/body/headers, database effects, background work,
cancellation and shutdown checks pass. All87 declared Express/Blog input identities
from the prior checkpoint match; this is input stability within the acquisition,
not proof of complete application equivalence. C12 passes on the final producer.

G remains one scoped pass, one unresolved historical failed acquisition and six
unproven conditions. R4/I4/C12 have current evidence. B remains1, the original
historical reset acknowledgement observation; this cleanup neither repairs nor
attributes it. P remains zero accepted and six unknown. All fixed denominators
remain unchanged. Research produced removal of a duplicate maintenance owner;
no quantified speedup or whole-runtime retirement is claimed.
