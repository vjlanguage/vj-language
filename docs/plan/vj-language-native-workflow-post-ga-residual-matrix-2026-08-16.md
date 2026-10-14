# VJ Native Workflow Post-GA Residual Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Active post-GA execution plan
**Date:** 2026-08-16
**Authority:** This document owns work accepted after the frozen WF-LANG-006 baseline.
**Parent plan:** `docs/plan/vj-language-native-workflow-plan-2026-08-07.md`

## 1. Boundary

The frozen native workflow baseline is complete:

```text
WF-LANG-004 accepted-owner denominator: 586/586
WF-LANG-005 frozen reliability matrix: 20/20
WF-LANG-006 tooling/fixture matrix: 18/18
```

This matrix does not reopen those denominators. It tracks only capabilities
that were deliberately deferred or discovered as separate release-profile
work after the baseline closed.

The implementation boundary remains:

```text
VJ source -> LL(*) parser -> AST -> semantic analysis -> Workflow IR
          -> C++20 VM/native runtime -> formatter/LSP -> release evidence
```

No product integrations, Canvas work, Siemens/WFC comparisons, industrial
connectors, ERPNext, distributed control, or compatibility helper paths may be
added to this matrix.

## 2. Measurement contract

Each cell has one owning seam, one focused positive/negative fixture boundary,
and one evidence bundle. A cell is closed only when all applicable gates pass:

```text
G0 accepted syntax/semantic contract
G1 owning parser, AST, semantic, IR, runtime, or build implementation
G2 positive and negative VJ source fixtures
G3 formatter round-trip or explicit rejection policy
G4 native vjls diagnostics/navigation parity
G5 source-backed VM execution
G6 generated native execution or an explicit non-native rationale
G7 durable replay/cancellation evidence where the feature is durable
G8 macOS arm64 and Linux arm64 clean-profile evidence
```

The default execution unit is a focused batch. Do not run the full workflow
corpus for every cell. A full canonical regression is reserved for the final
release batch.

## 3. Frozen residual matrix

| Cell | Residual boundary | Batch | Dependencies | Exit condition | Status |
| --- | --- | --- | --- | --- | --- |
| WF-POSTGA-001 | post-GA scope and release-profile inventory | B01 | none | residuals have one owner and no duplicate WF6 units | closed |
| WF-POSTGA-002 | Linux `single_file_native` dependency closure | B01 | 001 | static link resolves CAF, crypto, RE2, Abseil, and project libs | closed |
| WF-POSTGA-003 | Linux standalone native runtime execution | B01 | 002 | one real workflow object/link/run path passes in Linux arm64 | closed |
| WF-POSTGA-004 | alternative join-policy syntax contract | B02 | 001 | accepted policy names, defaults, invalid combinations, and cancellation rules are frozen | closed |
| WF-POSTGA-005 | join-policy AST/IR/runtime semantics | B02 | 004 | wait-all/race/any policy behavior is deterministic in VM and native execution | closed |
| WF-POSTGA-006 | join-policy durable replay and cancellation | B02 | 005 | SQLite close/reopen preserves policy identity, cancellation, and terminal state | closed |
| WF-POSTGA-007 | join-policy formatter/LSP/parity bundle | B02 | 005–006 | positive/negative source, formatter, vjls, VM/native, and platform gates pass | closed |
| WF-POSTGA-008 | `delay`/`timer` contextual-control contract | B03 | 001, 004 | syntax, scope, clock, persistence, and invalid-use rules are frozen | closed |
| WF-POSTGA-009 | `awaitEvent` contextual-control contract | B03 | 008 | event identity, timeout, cancellation, and replay rules are frozen | closed |
| WF-POSTGA-010 | contextual-control lowering/runtime | B03 | 008–009 | AST/IR/native metadata/VM/runtime preserve deterministic durable identity | open |
| WF-POSTGA-011 | contextual-control tooling/parity bundle | B03 | 010 | formatter, vjls, positive/negative fixtures, VM/native, and both platforms pass | open |
| WF-POSTGA-012 | standalone artifact selection and configuration | B04 | 002–003 | optional `vjls`, `vjfmt`, and `vj` paths are independently packaged and documented | open |
| WF-POSTGA-013 | clean installation and release matrix | B04 | 007, 011, 012 | macOS/Linux package and standalone combinations install and execute correctly | open |
| WF-POSTGA-014 | post-GA final regression and evidence archive | B05 | 001–013 | canonical corpus shows no drift and all hashes, commands, and owners reconcile | open |

Frozen post-GA denominator: **14 cells, 9 closed, 5 open**.

`WF-POSTGA-004` evidence: `docs/design/vj-workflow-join-policy-contract-2026-08-16.md`.

B01 closure evidence: `docs/plan/vj-language-native-workflow-post-ga-b01-evidence-2026-08-16.md`.

WF-POSTGA-005 closure evidence: `docs/plan/vj-language-native-workflow-post-ga-wfpostga005-evidence-2026-08-16.md`.

WF-POSTGA-006 closure evidence: `docs/plan/vj-language-native-workflow-post-ga-wfpostga006-evidence-2026-08-16.md`.

WF-POSTGA-007 closure evidence: `docs/plan/vj-language-native-workflow-post-ga-wfpostga007-evidence-2026-08-16.md`.

WF-POSTGA-008 closure evidence: `docs/plan/vj-language-native-workflow-post-ga-wfpostga008-evidence-2026-08-16.md`.

WF-POSTGA-009 closure evidence: `docs/plan/vj-language-native-workflow-post-ga-wfpostga009-evidence-2026-08-16.md`.

`WF-POSTGA-010` implementation progress evidence (not closure evidence):
`docs/plan/vj-language-native-workflow-post-ga-wfpostga010-evidence-2026-08-16.md`.
The focused macOS arm64 gates now cover
`test-workflow-contextual-lowering`, `test-workflow-structured-runtime`,
`test-workflow-contextual-durable`, and
`test-workflow-contextual-event-durable` all pass with `-Dre2=false`. Remaining
source-backed native evidence is now registered as
`test-workflow-native-contextual-controls`; it passes in both dynamic and
static isolated profiles. The generated object exposes the three contextual
operations with their normalized durations/event binding, and the native
instance registers and resumes suspension IDs 1, 2, and 3 to terminal
success. The durable event fixture now covers instance correlation, duplicate
delivery IDs, event-vs-timeout winner cleanup, and cancellation cleanup. The
remaining closure gate for this cell is the Linux arm64 clean-profile run; the
separate tooling bundle is owned by `WF-POSTGA-011`.

The denominator may change only through an append-only revision that records
the old cell, reason, and replacement. A proposal does not count as an
implementation, and a fixture count does not count as a closed cell.

## 4. Ordered batch plan

### B01 — Release-profile foundation — CLOSED (`3/3`)

Scope: `WF-POSTGA-001..003`.

First freeze the distinction between the accepted shared-core profile and the
optional standalone native profile. Then fix the Linux static dependency
closure at the build/link owner. The batch ends only after a real Linux arm64
standalone workflow is built, linked, and executed.

Required evidence:

```text
clean Linux arm64 build
link map or equivalent dependency evidence
standalone vj --help and workflow execution
negative missing/unsupported dependency behavior
artifact hash and reproducible invocation
```

### B02 — Alternative join policies — CLOSED (`4/4`)

Scope: `WF-POSTGA-004..007`.

This is a language-contract batch, not a runtime-only patch. The contract must
define policy spelling, default behavior, child completion semantics, failure
propagation, cancellation, timeout interaction, and durable replay before
implementation begins.

Required focused scenarios include wait-all, race/first-terminal, any/first-
successful, empty-child rejection, mixed failure, cancellation, timeout, and
SQLite restore.

### B03 — Contextual workflow controls

Scope: `WF-POSTGA-008..011`.

`delay`, `timer`, and `awaitEvent` are not added by keyword registration alone.
Their clock/event identity, scope ownership, cancellation, persistence, and
replay semantics must be explicit before parser or runtime work is accepted.

Each control receives its own positive/negative fixtures and must use the
shared LL(*) parser and native VJ language tooling.

`WF-POSTGA-008` is closed by the normative contract
[`vj-workflow-delay-timer-contextual-control-contract-2026-08-16.md`](../design/vj-workflow-delay-timer-contextual-control-contract-2026-08-16.md).
The contract deliberately does not claim parser, IR, runtime, or tooling
implementation; those remain owned by `WF-POSTGA-010` and `WF-POSTGA-011`.

### B04 — Release and distribution matrix

Scope: `WF-POSTGA-012..013`.

This batch keeps native binaries optional. The VS Code package may use the
TypeScript backend; standalone `vjls`, `vjfmt`, and `vj` are independently
selected and configured by the user. No native dynamic library is embedded in
the VSIX.

Windows remains outside the standard acceptance matrix.

### B05 — Final post-GA regression

Scope: `WF-POSTGA-014`.

Run the full canonical regression only here, after B01–B04 are closed. Archive
the source revision, platform, commands, artifact hashes, fixture counts,
diagnostic counts, and known non-standard profiles.

## 5. Execution rules

1. Execute batches in order; do not start B02 before B01 is closed.
2. Select the earliest open cell in the current batch.
3. Fix the owning implementation directly; no compatibility shim or helper
   call may satisfy a native-language cell.
4. Use focused tests after each change and update evidence immediately.
5. Commit one coherent cell or tightly coupled batch at a time.
6. Keep Linux and macOS evidence separate; do not infer one platform from the
   other.
7. Keep the optional Linux single-file defect separate from the accepted
   shared-core GA profile until its own cells close.

## 6. First executable task

The next task is `WF-POSTGA-010`: implement contextual-control lowering and
runtime. `WF-POSTGA-004` through `WF-POSTGA-009` are closed and must not be
reselected.

## 7. Current quantitative status

```text
Post-GA denominator:       14 cells
Closed:                     9 / 14 = 64.29%
Open or next:               5 / 14 = 35.71%
Closed batches:             B01 = 3 / 3
Active batch:               B03 = 2 / 4
Next executable cell:       WF-POSTGA-010
```

The 57.14% figure is the post-GA residual-matrix completion rate only. It is
not a replacement for the frozen WF-LANG-004, WF-LANG-005, or WF-LANG-006
baseline metrics, and it does not claim that the final post-GA release is
complete.
