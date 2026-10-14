# VJ-BOOT-014 — First vj-bootstrap tool

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Create the smallest relocatable `vj-bootstrap` tool as the stage0 entrypoint, capable of compiling VJ-owned bootstrap sources.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 014.1 | select bootstrap executable contents | stage0 layout | manifest complete |
| 014.2 | wire module/stdlib loading | bootstrap loader | source tree absent |
| 014.3 | add stage identity | stage0 metadata | identity checked |
| 014.4 | add install/inspect commands | relocatable package | wrong target rejected |
| 014.5 | run bootstrap fixture | evidence bundle | clean environment succeeds |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | stage0 artifact contract |
| E1 | executable, loader, package scripts |
| E2 | missing stdlib, ABI mismatch, wrong target negatives |
| E3 | bootstrap output parity |
| E4 | later stage consumes exact archive |
| E5 | signed/hash-identified stage0 evidence |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Stage0 | declared artifact works | `planned` |
| Relocation | outside checkout works | `planned` |
| Trust | identity/input manifest checked | `planned` |
