# Final-goal audit: product prelude ownership

Date: 2026-10-17 Asia/Singapore. Scoped qualification complete. Overall RED.
The full original objective remains active. No Node comparison has been run.

## Root cause, design and implementation

Cohort: `docs/plan/evidence/product-prelude-20261017T142002Z/`.
The previous producer37a52aebf5f78fd41fbfe940a90a849b8651a3f7c76709c925bf78c3cc72b26e
advertises global len during checking without any checked declaration or executable
host identity. Initial product registration exposes40 functions: Assert and39
legacy VM declarations. The selected runtime cannot execute that legacy surface.
The design and invariants preceded implementation in
`docs/design/vj-product-prelude-ownership-2026-10-17.md`.

The product now publishes implicit callables from the maintained host contract,
with one shared typed declaration publisher for prelude and source intrinsics.
The 39 obsolete VM-only declarations no longer enter product registration.
The legacy registration block remains outside this product branch; no runtime
name fallback, adapter, implicit std import or parallel execution owner is added.
Required existing operations use checked standard-library imports and typed arrays.
This retirement is an explicit source compatibility change, not an implementation
of all general-purpose collection or console features.

The first implementation exposed five core symbols because the old boolean mixed
compiler-private string operations with public Assert. The structural gate caught
this even though78 CLI checks passed. Its failed Fast acquisition and diagnostic
are retained. Replacing that ambiguous field with explicit CompilerPrivate,
SourceIntrinsic and CorePrelude roles repairs the metadata boundary. All98 rows
retain their prior execution/admission distinction:93 source intrinsics, four
compiler-private string operations, one core prelude callable. Every old boolean
consumer has been migrated. The four private names remain absent from the initial
scope; Assert's exact bool/string/void signature and host identity come from the
same descriptor. Review has no remaining scoped blockers.

Publisher storage borrows the analyzer/arena/type context on the compiler thread;
nominal dependencies are checked before existing lexical bindings are preserved.
No new runtime roots, scheduler, effect, cancellation or shutdown owner is added.
Explicit user imports retain their canonical owner and clear inherited builtin
identity through the previously qualified import binder.

Backend and automation benefit is a callable surface with executable ownership.
Agent verification can distinguish an owned contract from a before-effects error.
Placement is compiler metadata and semantic publication. Complexity is one shared
publisher and a three-way role replacing one ambiguous boolean. Numeric speedup
is unknown. Shared .env configuration is independent of this runtime mainline.

## Retained acquisition sequence

- Initial baseline test link failed for missing compiler crypto/JSON dependencies;
  that is test setup evidence, not a semantic baseline failure. The maintained
  compiler dependencies were then linked through existing build owners.
- The linked old-source structural test fails on an ownerless global callable.
- The first implementation passes78 CLI checks but fails the one-public-callable
  structural invariant; its producerdb80 and logs remain historical.
- The role-corrected producer is
  79565248796a04a6699be9e07a8244475ed8bbfa835984bb66e2fa42e820d7fe.
  Retained producer bytes and installed compiler alias match this identity.
- Current Fast and Safe prelude/product/database/GC/scheduler/cost-profile gates
  pass. Current CLI78, source-authority10 and ordinary single-invocation promotion6
  pass. Native dependency18 and representative service acquisitions also pass.

The independent public API fixture is byte-identical across old and new producer
acquisitions (70d3cb18c3acd4e2b2593ad2ed6dba03e45db4b713e6b2fafa736a4bed561350).
Independent guards validate typed array append/length/index, Unicode scalar and
byte lengths, integer formatting and monotonic time before direct and first-class
successful Assert calls. Direct and first-class failing Assert cases require
exit1, the exact message and no subsequent stdout, across source/program/AOT.
Six representative retired names in uncalled static dependencies reject under
check, run, program build and AOT build before user effects. The structural unit
covers all39 retired names and all four private operations. Neither oracle alone
proves complete language or whole-program ownership acceptance.

## Original final conditions

| Condition | State | Missing evidence or acceptance limit |
|---|---|---|
| 1. Legacy ordinary-path retirement | Unproven | Prelude repair is local; exhaustive transitive retirement audit remains absent. |
| 2. Express/Blog common package/runtime | Scoped integration pass | Fresh source/program/AOT service acquisition validates240 responses under this producer. |
| 3. Five coordinated mechanisms | Unproven | Narrow promotion probes cannot prove the complete representative transition/fallback matrix. |
| 4. Packages/artifacts/invalidation | Unproven | Prelude/import checks cover part of the semantic/package/artifact matrix. |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Historical failure unresolved | Original reset acknowledgement lacks a matching lifetime/completion witness; passing retries do not close it. |
| 6. Source-cold/artifact startup | Unproven | Separate equivalent measurements absent. |
| 7. Throughput/p95/CPU/memory | Unproven | Six independent metric categories and Node ratios remain unknown. |
| 8. Complete current equivalent evidence | Unproven | Scoped provenance and testing do not replace full acceptance. |

## Completed checkpoint

Fresh guarded Fast/Safe prelude/product/database/GC/scheduler/cost-profile
acquisitions exit0. Native dependency qualification passes18 cases, including
ordinary incremental private/shared/generated/header-namespace changes, unchanged
reuse and a fresh-build comparison. Current source-authority10 and ordinary
single-invocation promotion6 acquisitions pass. The old-generation Blog migration
package rejects before stdout with producer incompatibility; newly built packages
pass source/program/AOT checks. The textual product owner guard passes, without
claiming exhaustive ownership proof.

services-final/acceptance.json records8 validated Express and72 validated Blog
responses per lane across source/program/AOT:240 total. Required status, body,
headers, database effects, background work, cancellation and shutdown checks pass.
These are correctness acquisitions, not performance measurements. The12 current
cancellation controls pass; the original historical reset failure remains open.

Close unowned-global-prelude-publication with this scope: implicit function
publication is bounded to the one owned typed capability;39 VM-only declarations
and four compiler-private operations are absent; existing required public
operations, explicit shadowing, failure-before-effects and representative workloads
pass under the final producer. The removal does not prove all required language
features implemented, exhaustive legacy retirement or complete semantic parity.

B moves2 to1. G remains one scoped pass, one historical failed acquisition and
six unproven conditions. R4/I4/C12 are freshly qualified. P remains zero accepted
and six unknown. All fixed-v1 denominators remain unchanged. No overall completion
percentage or remaining duration is estimated. Retain all failed/intermediate
acquisitions as historical evidence; do not reuse their producer identities for
this generation. The next work must preserve the historical reset observation and
establish complete remaining correctness coverage before any Node comparison.
