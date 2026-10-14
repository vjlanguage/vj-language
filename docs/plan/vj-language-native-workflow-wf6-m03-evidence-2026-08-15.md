# WF6-M03 Negative Grammar Fixture Parity Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-15

The focused negative set covered malformed or semantically invalid native
forms for parallel, choose, fan-out, retry, cancellation, once, map/reduce,
compensation, and workflow `try`.

| Gate | Result |
| --- | --- |
| native `vjls` diagnostics | 9/9 cases passed |
| native object rejection | 10/10 cases rejected |
| source-lowering owner | focused target passed pre-IR rejection assertions |

The invalid cases were rejected before successful native object emission. The
source-lowering assertions prove that semantic/shape failures are not merely
editor diagnostics and do not publish a usable Workflow IR. The canonical
positive/negative fixture ownership remains in the workflow evidence index;
this cell adds no scenario denominator.

Focused commands:

```text
python3 scripts/tests/editor/test_vjls_lsp_corpus.py <vjls> --allow-diagnostics <9 negative fixtures>
<vj> build --workflow release --emit obj <10 negative fixtures>
zig build test-workflow-source-lowering --summary all
```

All commands passed on macOS arm64. This closes WF6-M03 only; it does not
claim the remaining formatter, LSP, platform, or release cells.
