# VJ Retention and Release Fixtures

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-025.3`  
**Status:** Focused VM/native fixtures for the caller-owned retention shapes
identified in `025.1` and `025.2`. Finalizer/pin/barrier verification remains
`025.4`. Unresolved ownership issues remain `025.5`.

## Scope

Add executable retention → release evidence for:

1. Typed Map/Set int-slot registries (forgotten free was the primary **C** risk
   in `025.1`).
2. Closure capture of a map handle (`=>` closure) across free (fail-closed).
3. Task handle + future result roots with `wait` then `task.close`, and abandon
   then `task.close` (`025.2`).

Does not invent VM suspend checkpoints, claim portable heap-byte drops after
free, or treat GC as the product cleanup path (`019.3`, `FOUNDATION-012`).

## Fixture

`tests/misc/testRetentionReleaseFixtures.vj`

| Step | Expected |
|---|---|
| Map store array/string values | Len 2; capturing closure reads `"held"` |
| `typedMapFree` | Idempotent second free false; set/len/closure fail-closed |
| Set add/has then `typedSetFree` | Has false after free |
| `task.spawn` → `waitFor` → `close` | Result 42; handle not live; close idempotent |
| Abandon spawn → `close` + `pump` | Handle not live |
| `gc.liveObjects` / `isCollecting` | Fail-soft; not left collecting |

Markers: `RETENTION_MAP_FREED`, `RETENTION_SET_FREED`,
`RETENTION_TASK_CLOSED`, `RETENTION_ABANDONED_CLOSED`,
`RETENTION_RELEASE_OK`.

Related existing coverage kept as supporting evidence (not substitutes):

- `tests/misc/testTaskCloseAbandoned.vj` — close matrix
- `tests/misc/testTypedCollectionsNegativeContract.vj` — use-after-free map/set

## Verification

```text
scripts/checks/language/check_vj_retention_release_fixtures_vm_native.sh
```

Runs the fixture on VM and native and requires every marker. No hard-real-time
or RSS claims from diagnostic reads.

## Boundary

| Owner | Responsibility |
|---|---|
| `025.1` / `025.2` | Audits that named these risks |
| `025.3` (this doc) | Fixtures proving release |
| `025.4` | Finalizers, pinning, write barriers, root set |
| `025.5` | Finite follow-up tasks for remaining gaps |
| `019.*` | Product `defer` close/`*Free` protocol |

## Fixture limitation (for `025.5`)

The map-capturing closure uses a `string` parameter, not `any`. On native,
`func(any) -> any` closures currently fail to marshall the `any` argument into
`typedMapGet` (returns null) while the same shape works on VM and while
`string`/`int` parameters work on native. That is a root-cause native ABI gap,
not covered by this fixture’s pass criteria; `025.5` must open a finite owner
task for it.
