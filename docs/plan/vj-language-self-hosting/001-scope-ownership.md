# VJ-BOOT-001 — Scope and ownership

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Freeze the self-hosting component boundaries, owners, prerequisites, and rollback responsibilities. Code volume must not substitute for bootstrap evidence.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 001.1 | inventory compiler/runtime/tooling/build/release | component inventory | every tracked owner path classified |
| 001.2 | classify VJ-candidate/C++-owned/shared/deferred | ownership matrix | no unclassified production path |
| 001.3 | map ABI and test dependencies | dependency graph | each boundary has consumer and fallback |
| 001.4 | define rollback owner | rollback table | every migration candidate has fallback |
| 001.5 | freeze acceptance vocabulary | status/evidence schema | planned is distinct from verified |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | architecture and foundation/workflow authority references |
| E1 | checked-in ownership matrix and dependency graph |
| E2 | script detects unclassified or duplicate owners |
| E3 | owner table matches build targets and test gates |
| E4 | review of stage0, C++ fallback, and release boundaries |
| E5 | plan update, evidence index, independent commit |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Scope frozen | matrix covers compiler, runtime, tools, build, release | `planned` |
| Ownership frozen | every path has one owner | `planned` |
| Rollback | every candidate has fallback | `planned` |
| No scope drift | retired product work excluded | `planned` |

## Failure and rollback

If a component cannot be classified without implementation work, record it as
`shared-contract` and stop. Do not start migration inside this task.
