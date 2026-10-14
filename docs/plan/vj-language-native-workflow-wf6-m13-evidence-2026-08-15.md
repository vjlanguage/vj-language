# WF6-M13 Fixture Ownership Closure Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Status: **closed on macOS arm64** (focused structural and representative
fixture gates; no full formatter or LSP corpus run).

## Owner boundary

WF6-M13 closes the mapping boundary between the native workflow source corpus
under `tests/workflow/` and the native `vjls` corpus under
`tests/lsp/corpus/`. A raw filename is a direct pair when it exists in both
roots. A normalized owner group may contain suffix variants such as
`Invalid`, `External`, `Local`, `DataSink`, `Sinks`, `Binding`, or `Argument`.
One-sided normalized groups are permitted only when the authoritative
resolution table explicitly owns the distinction:
`docs/plan/vj-workflow-evidence-index-resolutions-2026-08-13.tsv`.

This is an ownership gate, not a claim that every fixture must be byte-for-byte
identical. Positive and negative fixtures can have different source bodies
while still owning the same language boundary. The dynamic fixture contract is
stricter: every `workflow*Dynamic*.vj` filename must exist in both roots.

## Closure evidence

The ownership gate passed:

```text
workflow fixture ownership: PASS
(695 source groups, 698 LSP groups, 710 unique owners,
 683 direct, 27 explicitly reconciled, 0 unresolved)
```

The dynamic exact-name gate initially found two missing counterparts. The
missing counterparts were added at the owning fixture boundary:

- `tests/workflow/workflowDynamicSchemaResultMemberKeyInvalid.vj`
- `tests/lsp/corpus/workflowDynamicSchemaResultKeyIndexesSinksInvalid.vj`

After the correction:

```text
workflow dynamic fixture contract: PASS (109 mapped fixtures)
```

The representative fixture checks also passed:

- native `vjls`: `workflowDynamicSchemaResultMemberKeyInvalid.vj`, 1/1;
- native `vjls`: `workflowDynamicSchemaResultKeyIndexesSinksInvalid.vj`, 1/1;
- native `vjfmt --check`: `workflowDynamicSchemaResultMemberKeyInvalid.vj`;
- native object compilation rejected both invalid source fixtures at their
  owning workflow boundary;
- `python3 scripts/workflow/gates/check_workflow_evidence_index.py` passed with 1,204 source
  fixtures, 1,150 LSP fixtures, 1,107 raw direct pairs, and zero unresolved
  normalized owner groups;
- `zig fmt --check build/tests/lsp_contract.zig build/tests/aggregate.zig`;
- `python3 -m py_compile scripts/workflow/gates/check_workflow_fixture_ownership.py`;
- `git diff --check`.

The ownership gate is wired into both the `test-vjfmt-source-corpus` and
`test-vjls-lsp-corpus` build steps. It is a lightweight precondition and does
not itself launch either full corpus.

## Scope boundary

This closes fixture ownership and exact dynamic filename convergence. It does
not close WF6-M14 VM/native terminal-state and diagnostic parity, which is the
next owner cell.
