# Stage12.2 Task 07: Persist Exported-API Fingerprint

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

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
