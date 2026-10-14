# VJ-BOOT-025 — Self-hosting developer workflow

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Turn the stage0-to-stage1-to-stage2-to-test-to-release contributor flow into a reproducible, diagnosable, and relocatable guide with command entrypoints.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 025.1 | document fast stage1 loop | contributor commands | clean stage1 works |
| 025.2 | document full stage2/release loop | release commands | full matrix runs |
| 025.3 | document mismatch triage | troubleshooting guide | injected mismatch diagnosed |
| 025.4 | add workflow automation | VJ workflow/source | output captured |
| 025.5 | test new-contributor path | clean profile run | no undocumented path |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | stage/release/trust contracts |
| E1 | scripts, workflow, docs |
| E2 | missing stage0, mismatch, failed test negatives |
| E3 | macOS/Linux clean contributor run |
| E4 | release rehearsal consumes documented commands |
| E5 | docs reviewed against actual output |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Usable | new contributor builds stage1 | `planned` |
| Diagnosable | mismatch has guidance | `planned` |
| Honest | limitations/unavailable targets recorded | `planned` |
