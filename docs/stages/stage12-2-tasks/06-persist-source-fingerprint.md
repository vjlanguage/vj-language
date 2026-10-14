# Stage12.2 Task 06: Persist Source Fingerprint

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Persist a stable per-module source fingerprint keyed by canonical module path.

## Deliverable

- cache records that store and later compare one stable source fingerprint per module

## Verification

- one focused command proving an unchanged module keeps the same fingerprint while a source edit changes only that module fingerprint

## Status

Implemented and verified by
`VJ_ARTIFACT_ROOT=<debug-artifact> python3
scripts/checks/stages/check_stage12_2_source_fingerprints.py`. The real
five-module fixture preserves all fingerprint keys across a warm run and
changes only the edited leaf fingerprint after a content edit.

## Out Of Scope

- dependent invalidation rules
