# Stage12.3 Task 06: Integrate Cache And Relink

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

Status: complete

## Objective

Use worker artifacts as the only source for rebuilt modules while reusing
unchanged Stage12.2 cache artifacts.

## Output

- Parallel rebuild path in `vj run`
- Cache adoption only after successful artifact publication
- Main-thread deterministic relink

## Acceptance

- Leaf edits rebuild exactly the dirty closure.
- API edits rebuild reverse dependents according to the existing contract.
- Failed compilation leaves the previous valid cache and VM state intact.
- Incremental logs report worker count, queued, rebuilt, reused, and failed.

## Implemented So Far

- `vj run --prepare-module-cache` now uses worker artifacts for dirty modules
  and preserves clean Stage12.2 artifacts.
- Dirty artifacts are staged in memory and temporary files, then published
  only after all dependency levels succeed.
- Main-thread relink remains the publication boundary.
- A 204-module cold graph and a warm run (`reused=204`, `rebuilt=0`) pass.
- Leaf hot swap publishes rebuilt module artifacts directly without a full
  graph relink; full relink remains the startup/semantic-fallback boundary.
- Cache publication now stages the complete dirty generation first, backs up
  the prior artifacts, and rolls back the whole publication on filesystem
  failure.
- Non-entry exported-API edits now use the reverse-dependent dirty closure and
  publish the rebuilt closure directly to the live VM; the linked entry is not
  rewritten on that watch path.

`scripts/checks/stages/check_stage12_3_failed_generation.py` verifies that an invalid
generation preserves every previous cache artifact and leaves no transaction
files behind.

The API closure proof and failed-generation cache proof pass. The owner
compiler failure regression confirms that a failed live reload does not halt
or replace the VM.
