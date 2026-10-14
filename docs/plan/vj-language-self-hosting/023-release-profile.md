# VJ-BOOT-023 — Self-hosted release profile

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Define release profiles, archives, signatures, and user installation paths for development stage1, distributable stage2, and optional stage3.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 023.1 | define stage/profile metadata | release schema | stage/target/revision present |
| 023.2 | build bootstrap archives | archives | clean installation |
| 023.3 | publish checksums/signatures | release evidence | verification succeeds |
| 023.4 | document consumer/contributor commands | install guide | fresh user path |
| 023.5 | run promotion rehearsal | candidate report | stage2 user tests pass |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | stage and artifact contracts |
| E1 | archive builder and profile files |
| E2 | corrupt/signature/target mismatch negatives |
| E3 | clean install, relocation, compiler matrix |
| E4 | release workflow publishes manifest/artifacts |
| E5 | promotion and rollback record |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| User install | stage2 archive works cleanly | `planned` |
| Contributor build | documented stage1 path works | `planned` |
| Promotion | release profile decision recorded | `planned` |
