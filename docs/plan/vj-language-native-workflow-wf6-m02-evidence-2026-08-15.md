# WF6-M02 Positive Grammar Fixture Parity Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-15

## Scope

This is the focused evidence record for `WF6-M02` in the local WF-LANG-006
matrix. It covers the accepted native grammar surface only; deferred controls
and alternative policy forms are not promoted by this record.

## Observed evidence

The selected positive fixtures cover `parallel`, `join all`, `race
firstSuccess`, `choose`, `foreach`, `parallelFor`, `map`, `reduce`, `retry`,
`timeout`/`wait`, `cancel`, `once`, and `compensate`.

| Gate | Result |
| --- | --- |
| `vjfmt --check` | 12 positive source/LSP fixtures passed |
| native object emission | 11 representative fixtures passed |
| native `vjls` | 11 positive cases passed |
| source-lowering/VM | selected fan-out, timeout, cancellation, choose, retry, once, and map-compensation targets passed |

The canonical source/LSP ownership remains in
`docs/plan/vj-workflow-evidence-index-2026-08-13.md`; no new scenario
denominator was created. The native object builds establish that the positive
forms reach the AST/semantic/Workflow IR/native emission path, while the LSP
cases establish the editor-side mapping for the same accepted forms.

## Commands

The focused commands used for this closure were:

```text
$VJ_ARTIFACT_ROOT/bin/vjfmt --check <12 selected positive fixtures>
$VJ_ARTIFACT_ROOT/bin/vj build --workflow release --emit obj <11 selected fixtures> -o /tmp/wf6-m02-*.o
python3 scripts/tests/editor/test_vjls_lsp_corpus.py /Users/linkworld01/lab/vj/$VJ_ARTIFACT_ROOT/bin/vjls <11 absolute fixture paths>
zig build test-workflow-source-lowering test-workflow-source-vm-fanout test-workflow-source-vm-timeout test-workflow-source-vm-cancel --summary all
zig build test-workflow-source-vm-choose-mutable-object-member test-workflow-source-vm-retry test-workflow-source-vm-once test-workflow-source-vm-map-compensation --summary all
```

All commands passed on macOS arm64. This is fixture-parity evidence, not a
claim that the entire WF-LANG-006 phase or cross-platform WF GA is complete.
