# Stage12.2 Task 12: Implement Exported-API Dirty Closure

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Widen the dirty closure correctly when a dependency exported-API fingerprint changes so reverse dependents never execute stale bytecode.

## Deliverable

- one dirty-closure planner path that expands rebuild scope through reverse dependents on API change

## Verification

- one focused command proving an exported-signature change dirties the right reverse-dependent closure and leaves unrelated modules clean

## Evidence

A focused diamond-graph probe passed with:

```text
VJ_ARTIFACT_ROOT=<debug-artifact-root> python3 scripts/checks/stages/check_stage12_2_api_dirty_closure.py
verified exported-API dirty closure widens only across affected reverse dependents: changed=<apiDirtyLeaf.vj> dirty_closure_size=5 rebuilt_modules=5 reused_modules=56 relink_result=rewritten vm=0 native=0
```

The planner compares the changed module's persisted exported-API fingerprint,
then walks the persisted `rdep` graph with a separate visited set. The five
local modules in the affected closure are rebuilt; the two unrelated local
modules retain both their bytecode mtimes and SHA-256 bytes while the installed
split-pack modules account for the aggregate reuse count. The edited API leaf
does not retain its previous bytecode bytes, so the check also rejects a stale
artifact masquerading as a rebuild.

## Status

Closed on 2026-08-31 after the root-cause planner fix and VM/native evidence.

## Out Of Scope

- watch-mode integration
