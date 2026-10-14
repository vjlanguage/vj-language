# VJ-BOOT-008 — VJ shadow lexer

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Implement a second lexer in VJ against the canonical token contract; the C++ lexer remains the production path.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 008.1 | implement character/source reader | VJ lexer module | EOF/unicode/error tests |
| 008.2 | implement identifiers/keywords/literals | token emitter | corpus token parity |
| 008.3 | implement layout/comments/operators | INDENT/DEDENT handling | workflow layout parity |
| 008.4 | implement diagnostics/spans | error artifact | negative corpus parity |
| 008.5 | integrate differential runner | comparison command | no unexplained mismatch |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | token contract and corpus inventory |
| E1 | VJ source and subset dependencies |
| E2 | literal/comment/layout negative fixtures |
| E3 | C++/VJ token and span comparison |
| E4 | formatter/parser consumer run |
| E5 | mismatch ledger closed or explicitly deferred |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Token parity | full canonical corpus matches | `planned` |
| Error parity | expected rejects match | `planned` |
| Shadow-only | production owner unchanged | `planned` |
