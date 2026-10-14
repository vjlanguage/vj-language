# WF6-M18 Cross-Platform Regression Evidence — 2026-08-16

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This record covers the final focused cross-platform regression for the current
WF6 residuals. It does not rerun unrelated historical full-corpus jobs.

## Repository-wide ownership and drift checks

The following checks were run against the current source tree on macOS arm64:

```text
check_workflow_native_grammar_inventory.py: PASS
check_workflow_fixture_ownership.py: PASS
  695 source groups, 698 LSP groups, 710 unique owners
  683 direct matches, 27 explicit reconciliations, 0 unresolved
check_workflow_dynamic_fixture_contract.py: PASS (110 mapped fixtures)
check_workflow_legacy_path_absence.py: PASS
  0 retired call spellings, 0 recognizer symbols, 21 retired paths absent
check_workflow_evidence_index.py: PASS
check_workflow_vm_native_parity_inventory.py: PASS
  M14 source-owner groups=695, unresolved owners=0
```

These checks cover the canonical grammar, source/LSP ownership, dynamic
fixture mapping, retired helper-call absence, evidence index, and VM/native
parity inventory. No new source implementation change was introduced between
the macOS M17 reconciliation and this regression run.

## Linux arm64 cross-platform slice

Inside `vj-linux-editor-gate:latest` on `linux/arm64`, the same M14 dynamic
index boundary passed through:

```text
formatter: 4/4 fixtures passed
native vjls corpus: 4/4 cases passed
VM workflow fixtures: 4/4 passed (42, 21, 212, 213)
real VS Code editor smoke: PASS
```

The editor smoke covered diagnostics before/after restart, unsaved overlay
diagnostics, symbols, completion, definition/reference navigation, highlights,
links, code lenses, inlay hints, code actions, refactor actions, organize
imports, type hierarchy, rename, and formatting. All assertions passed.

## Deliberate profile boundary

The Linux regression uses the shared-core clean profile with `-Dllvm=false`.
Native object emission is intentionally unavailable in that profile and
rejects `--emit obj`; this is the declared LLVM-disabled capability boundary,
not a regression in parsing, VM execution, LSP, formatting, or editor
behavior. The optional `single_file_native` Linux static link remains a
separate release-profile defect documented by M16.

## Result

No new cross-platform drift was observed in the canonical WF6 ownership,
grammar, formatter, LSP, VM fixture, or editor surfaces covered by this gate.
The remaining administrative action is to synchronize the authoritative WF6
matrix status rows for M16, M17, and M18 with these committed evidence
records.
