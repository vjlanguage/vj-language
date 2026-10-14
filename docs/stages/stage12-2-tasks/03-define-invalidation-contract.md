# Stage12.2 Task 03: Define Invalidation Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Freeze the exact rule that distinguishes local content changes from exported-API changes so later dirty-closure code has one canonical correctness contract.

## Deliverable

- one documented invalidation contract covering:
  - same-module rebuilds
  - reverse-dependent rebuilds
  - relink-only reuse conditions

## Contract

- direct-module rebuild only
  - if a module source fingerprint changes but its exported-API fingerprint does not change, rebuild only that canonical module
  - if a module compile-input fingerprint changes while its exported-API fingerprint stays stable, rebuild only that canonical module
- reverse-dependent closure rebuild
  - if a module exported-API fingerprint changes, rebuild that module and every reverse dependent reachable in the persisted entry-graph closure
  - if the previous or current exported-API fingerprint is unavailable for a changed module, treat it as an exported-API change
- relink-only reuse
  - if all required per-module manifests and `.vjbc` artifacts are still valid but `linked/entry.vjbc` is missing or stale, relink the entry artifact without recompiling any clean module source
- fully warm reuse
  - reuse `linked/entry.vjbc` directly only when the entry identity, `vj` binary stamp, required module manifests, fingerprints, and per-module artifacts all still match

## Notes

- missing per-module manifest or missing per-module `.vjbc` makes that module dirty
- reverse-dependent closure expansion must use canonical module identity from the persisted Stage12.2 entry graph
- unrelated clean sibling modules must not rebuild after a leaf implementation-only edit

## Verification

- one focused doc review proving the contract handles both leaf edits and exported-API edits

## Out Of Scope

- implementing fingerprints yet
