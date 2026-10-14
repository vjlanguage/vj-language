# WF6-M04 Formatter Canonical Layout Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-15

The 12-fixture accepted-control set used for WF6-M02 passed
`$VJ_ARTIFACT_ROOT/bin/vjfmt --check`. A temporary-copy round-trip harness then
performed two independent checks for every fixture:

1. AST JSON was identical before and after formatting.
2. Formatting the already formatted file produced identical bytes.

Result: **12/12** fixtures passed both checks.

The structural companion gate also passed:

```text
python3 scripts/checks/language/check_vjfmt_grammar_coverage.py $VJ_ARTIFACT_ROOT/bin/vj $VJ_ARTIFACT_ROOT/bin/vjfmt
vjfmt grammar coverage: PASS (83 grammar rules classified; 7 formatter owner paths and 14 workflow controls verified)
```

This closes canonical layout and round-trip identity for the accepted native
workflow grammar surface. Semantic-invalid formatting policy, recovery spans,
and the full corpus remain separate WF6 cells.
