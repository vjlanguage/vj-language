# Stage12.2 Task 07: Persist Exported-API Fingerprint

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Persist a stable exported-API fingerprint per module so reverse dependents can be invalidated only when the semantic contract actually changes.

## Deliverable

- cache records that store and compare exported-API fingerprints per canonical module path

## Verification

- one focused command proving a private implementation-only edit keeps the API fingerprint stable while an exported-signature change updates it

## Status

Implemented and verified by
`VJ_ARTIFACT_ROOT=<debug-artifact> python3
scripts/checks/stages/check_stage12_2_export_api_fingerprints.py`. The real
fixture keeps exported-API fingerprints stable for implementation-only edits
and changes only the edited module after an exported signature edit.

## Out Of Scope

- dirty-closure rebuild planning
