# VJ final-goal audit: checked public execution roots

Observation: 2026-10-18 Asia/Singapore. **RED**. Goal active, zero complete original
conditions and two known open blockers. Producer `3e854382b589efb0f7cba21daeafde4e303f5095d420e5408db3545c2c1d6084`.
Cohort: `docs/plan/evidence/public-package-roots-20261017T205354Z`. 3860 current observed input identities and
2152 selected retained payload hashes; these are provenance counts.

## Implemented change

Ordinary source construction derives concrete public roots from admitted semantic
export surfaces, retaining the exact declaration owner and lexical overload set.
Named exports of private declarations, public overloads and public methods of
exported nominal types are preserved independently of the entry's call graph.
Private helpers and lambdas follow their checked roots. All global initializers
remain roots. Enclosing struct/impl generic parameters are checked by the same
ordered parameter authority used for actual instance admission. Generic/erased
signatures do not acquire fabricated concrete bodies. Impl targets resolve in the
retained impl lexical scope. All execution tiers still consume the same checked
owner and deferred body publisher.

The instance collector no longer reads VJ_PACKAGE_ALL_FUNCTIONS. Separate legacy
stdlib bootstrap consumers of that variable remain and require their own ownership
replacement. No claim that all selectors or generic template storage are retired.
No duplicate-export or overlapping-storage rejection is weakened.

## Measurable change and retained failure

Baseline ordinary provider builds and14 supporting commands pass, then consumption
of an imported but uncalled public subpath fails before effects. The new current
producer passes its source/program/AOT controls (five commands). The required shared
source diamond now reaches19 successful supporting commands, then still rejects
`dependency export identity is duplicated` before initialization or stdout.
This is one repaired construction defect and five newly passing control commands,
not 19/20 completion. The later shared program/AOT and mutation cases did not run.
The exact canonical common source still has different semantic package identities
in left/right providers, and each artifact retains a mixed local-package unit;
see diamond-root-cause-final.json. Independent package/declaration/data and generic
instance authority remains unimplemented. B2 is open; B1 original reset attribution
is also open. Do not change hashes alone, slice functions or prebuild C to avoid it.

## Current verification

- Fast/Safe prelude, product, database, GC, scheduler and cost-profile commands pass.
- Six new public-root catalogue cases pass in each configuration. They establish
  selection, not complete nested/shadowed/reexport/body coverage.
- Ordinary stdlib program/interface production succeeds during installation.
- Existing package54 cases pass:48 successes and six expected rejections.
- Dependency29/import78/initializer30/authority10 and maintained owner controls pass.
- Ordinary services240 and independent diagnostic services240 responses validate;
  computation nine cases/42 responses and six real promotion cases pass.
- Adjacent invalidation rejects two source mutations; explicit artifact is immutable.
- Reporter and provider witness oracle unit checks pass. Scoped C++/Python reviews
  found no remaining finding after the generic/scope fixes. No clang-tidy/cppcheck
  run is claimed. Intermediate failed invocations and oracle corrections remain.
- Runtime receipt is retained; formal release/source provenance is not accepted.

## Final goal audit

| Original condition | State / remaining proof |
|---|---|
| 1. Ordinary legacy ownership retired | Unproven; full transitive replacement inventory |
| 2. Express/Blog unified contract | Scoped integration; full semantic/effect equivalence unproven |
| 3. Five coordinated tiers | Scoped promotion passes; full transition/failure/fallback matrix missing |
| 4. Semantic packages/artifacts/invalidation | Shared-source construction failed; B2 open |
| 5. Lifecycle/cancellation/GC/host effects/shutdown | Original reset attribution unresolved; B1 open |
| 6. Separate source-cold/artifact startup | Unknown; no equivalent current performance acceptance |
| 7. Independent throughput/p95/CPU/memory | Unknown for every category |
| 8. Current reproducible equivalent evidence | Incomplete requirement-wide coverage |

All six performance values and Node ratios remain unknown. No new Node comparison
ran. Full acceptance remains0/8 and known blockers2, with zero closures since the
preceding checkpoint. No completion percentage, remaining effort or duration is
inferred. Next work is independent package-owned construction, logical global/data
references and once-only initialization under the original shared-source matrix.
Shared environment-file work remains independent of this critical path.
