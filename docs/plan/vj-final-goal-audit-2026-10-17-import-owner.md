# Final-goal audit: explicit import ownership

Date: 2026-10-17 Asia/Singapore. Scoped qualification complete. Overall RED.
The original full objective remains active. No Node comparison is authorized.

## Confirmed defect and implementation

Cohort: `docs/plan/evidence/package-owner-collision-20261017T140414Z/`.
The retained old producer 76705a2db33edbb56aa2b51395e57afe6bb5952507cfccdc7de590e36cc86fc0
accepts the manifest-owned custom `len` declaration when imported under an alias.
The unaliased import passes `check` but fails `run`: executable discovery receives
an ownerless builtin instead of the custom declaration. Raw stdout, stderr,
commands, source variants and the old binary are retained. The first diagnostic
entry was edited between aliased and unaliased acquisitions; its exact two source
variants and their recorded digests are separately retained. It is not represented
as one unchanged input generation. The initial checker predates provenance review;
its partial failure is diagnostic evidence, not a qualified complete acquisition.

Source inspection proves the owning branch: package import collection declines
an existing builtin, and general named-import binding silently skips it. The
observed error is not evidence that arbitrary same-name standard-library exports
hijack checked local functions: four other name controls pass. Do not attribute
that separate hypothesis from this result.

Design and invariants preceded implementation in
`docs/design/vj-explicit-import-prelude-binding-2026-10-17.md`.
One named-import publication helper now replaces only an importing scope's local
builtin after export resolution, clearing inherited host identity, effects, type
and linkage through the existing reset operation. Both package and module import
publication use it. Non-builtin duplicates and missing exports remain errors.
No dependency declaration, parent scope, runtime, package format or tier owner is
added or replaced by an adapter.

Backend/automation benefit is predictable dependency APIs without accidentally
reserved prelude names. Agent verification can follow the declared import to its
checked owner. Placement is the compiler semantic binder. Complexity is one
shared helper and removal of the silent skip. Numeric improvement is unknown;
this is a correctness repair.

## Accepted evidence so far

The installed producer is 37a52aebf5f78fd41fbfe940a90a849b8651a3f7c76709c925bf78c3cc72b26e.
`after-host-identity/acceptance.json` records all 36 checks passing with exact output,
empty success stderr, and specific semantic diagnostics for expected failures.
The five positive fixtures cover package, relative, aliased and standard imports,
plus replacement of the prelude Assert host identity,
direct calls, function values, sibling import isolation, check/source/program/AOT.
Three negative fixtures cover duplicate imports, repeated names in one import,
and a missing export aliased to a builtin. All negatives reject before effects.

The checker disables automatic .env loading, strips ambient VJ controls, retains
producer/checker copies and per-command input hashes before execution, and checks
producer and declared installed dependencies for drift. Failed launches and
unfinished checks are explicitly retained. A mocked launch failure executes no
subprocess and records failed acquisition/launch-failed/36 unobserved checks
(mock-launch-final/verification.json).
C++ and Python review have no remaining scoped findings. This proves only the
covered semantic contracts, not complete language acceptance.

The rebuilt executable rejects an old-generation Blog migration package with
`checked artifact producer is incompatible with this executable`, exit1 and no
stdout. New packages pass the above source/program/AOT cases. Fresh source-authority (10 cases) and ordinary single-invocation promotion
(6 cases) probes pass for this generation.

The existing textual component-owner guard passes. Main source, artifact and
adjacent-package branches enter ComponentProductSession and ComponentJobRuntime.
Initial symbol inspection of the old producer found component owner symbols and
no searched retired VM/strategy/GC symbols. This inspection is not an exhaustive
transitive ownership proof. G1 remains unproven; no final condition is promoted
from absence of selected names.

## Final conditions

| Original final condition | Disposition | Evidence required or acceptance limit |
|---|---|---|
| 1. Legacy ordinary-path retirement | Unproven | Complete transitive ownership/retirement audit remains open; named import bug now repaired. |
| 2. Express/Blog shared package/runtime | Scoped integration pass | Fresh source/program/AOT acquisition validates 240 responses. |
| 3. Five coordinated mechanisms | Unproven | Fresh narrow promotion probes do not cover full representative tier matrix. |
| 4. Packages/artifacts/invalidation | Unproven | Import cases close one defect; full semantic/package/artifact matrix remains incomplete. |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Historical failure unresolved | Original reset acknowledgement failure remains open; fresh Fast/Safe suites and C12 service observations pass. |
| 6. Source-cold/artifact startup | Unproven | Separate equivalent measurements absent. |
| 7. Throughput/p95/CPU/memory | Unproven | All independent performance categories and Node ratios unknown. |
| 8. Complete current equivalent evidence | Unproven | Scoped provenance cannot replace full acceptance. |

Do not reuse the old producer's application/performance results as current. All
fixed v1 populations remain unchanged. Remaining duration and overall completion
percentage are unknown. Shared .env configuration does not block runtime work.

## Newly confirmed remaining owner gap

`prelude-check.json` and `prelude-run.json` retain the same new-producer command
and source digest c15b31916c5601779e565d87f98647f1d8fde52476d1d602cd4fffc04ab34b2e.
Without an explicit len import, check exits0; run exits1 with the same ownerless
external-call diagnostic and produces no user stdout. This is a distinct open
defect, not a failed retry of the repaired import contract.

The component product still unconditionally registers legacy global len,
collection-handle and other prelude function declarations in semantic_register_builtins.
The len binding has no source declaration or compiler host identity. The current
execution owner cannot implement that advertised binding. Explicit std.string len
is executable and passes the new import matrix, but requiring an import as a
workaround does not close this registration defect.

Register `unowned-global-prelude-publication` as open. The next ownership repair
must reconcile the component prelude with the selected public language contract:
retire obsolete VM-only declarations and publish required behavior through checked
source or authenticated typed intrinsic owners. Do not add a name-based runtime
fallback or restore the old VM. Verify required public operations, shadowing,
missing/duplicate bindings, and before-effects errors across source/program/AOT.
The number of additional unsupported prelude entries is unknown; this one witness
must not be extrapolated into a fabricated complete defect count.

## Completed checkpoint and quantitative disposition

Fresh guarded Fast and Safe product/database/GC/scheduler/cost-profile runs all
exit0 (fast.json and safe.json). The install publishes one new producer with a
matching compiler alias; retained bytes match. services-final/acceptance.json
validates 8 Express and 72 Blog responses per lane across source/program/AOT,
including required output, headers, database effects, background progress,
cancellation and shutdown. All 240 pass; cancelled operations count zero.

The final contract keeps G8/R4/I4/C12/P6 populations unchanged. G remains one
scoped pass, one unresolved historical failed acquisition and six unproven.
R4/I4/C12 pass on fresh acquisitions. B rises from one to two because the newly
confirmed unowned-global-prelude defect remains open. The explicit-import defect
is closed with current evidence; neither discovery nor closure is represented as
a new final-condition pass. P remains zero accepted and six unknown. Prior
producer results remain historical. No duration or completion percentage is
estimated. No Node comparison was run. Next confirmed root is unowned prelude
publication; the historical reset failure remains separately unresolved.
