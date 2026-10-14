# Stage12.2 Task 13: Add Incremental Run Statistics

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Print incremental run statistics so developers can see changed modules, dirty closure size, rebuilt modules, reused modules, and relink results.

## Deliverable

- one developer-facing stats log for incremental `vj run`
- focused proof command: `$VJ_ARTIFACT_ROOT/bin/vj run --prepare-module-cache vjblog/app.vj`

## Verification

- one focused command proving the new stats appear and distinguish rebuild vs reuse on a representative incremental run

## Evidence

The command prints the ready, changed, dirty, rebuilt, and reused module counts. VM graph startup also reports dependency initializer count.

## Machine-readable reason contract

When `VJ_RUN_CACHE_REASON_FILE` names an output path, the incremental planner
writes one JSON object per planned local module using the
`vj.module-cache-reason.v1` schema:

```json
{"schema":"vj.module-cache-reason.v1","module":"/path/module.vj","cache_result":"hit|miss","action":"reuse|rebuild","reason":"valid-artifact|source-changed|exported-api-changed|reverse-dependent-api-change|artifact-missing-or-invalid"}
```

The file is rewritten for each materialization. A cache hit may still have a
`rebuild` action when a changed exported API invalidates a reverse dependent;
the explicit fields keep cache validity separate from the planner decision.
An explicitly requested file that cannot be opened fails the materialization.

## Out Of Scope

- correctness policy changes
