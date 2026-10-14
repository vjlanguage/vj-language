# WF6-M17 Release/Evidence Synchronization — 2026-08-16

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## macOS arm64 reconciliation slice

The current macOS release and evidence records reconcile without a full
corpus run:

```text
M14 source-owner denominator: 695
M14 evidence-closed owners: 695/695
M14 unresolved inventory owners: 0
workflow source fixtures: 1213
native-vjls workflow fixtures: 1162
paired workflow fixtures: 1117
normalized owner groups: 683
unresolved LSP-only groups: 0
source VM targets: 431
native workflow scripts: 706
native C++ host tests: 572
```

The focused gates passed:

```text
check_workflow_vm_native_parity_inventory.py: PASS
check_workflow_evidence_index.py: PASS
check_vscode_package_contract.py: PASS
git diff --check: PASS
```

Current macOS artifact hashes:

```text
vj-language-0.2.156.vsix  9ef54846a41e5d00cfb57d3f1ee9b5741dc5028ab57b104b1f2953d6f9b338fe
$VJ_ARTIFACT_ROOT/bin/vj            a8dfade16668385ff78a5ac87f4024e14181e54ff131531447db5f12f9c4bcaa
$VJ_ARTIFACT_ROOT/bin/vjls          5662ad07202a4a942fa3c7db9ee562ac4c9cce7adbece37c828dd26a57e034f0
$VJ_ARTIFACT_ROOT/bin/vjfmt         cdc271192d778b5a8d1eef86b4f7ea0ea9ff4b604e347612b1a8b8baf994c81b
```

The VSIX is the TypeScript-backend package and contains no native runtime
dynamic library. The Linux M16 gate is now recorded separately in
`vj-language-native-workflow-wf6-m16-evidence-2026-08-16.md` and passed its
clean build, package, formatter, native LSP, VM fixture, and real editor
smoke gates. This document records the macOS reconciliation slice plus its
cross-platform dependency; M17 still requires final combined
release/evidence-index synchronization before closure, and M18 remains the
final cross-platform regression gate.

## Linux arm64 reconciliation

The Linux M16 evidence record supplies the second platform's clean-profile
results. The combined owner and evidence checks also passed after that run:

```text
check_workflow_native_grammar_inventory.py: PASS
check_workflow_fixture_ownership.py: PASS
check_workflow_dynamic_fixture_contract.py: PASS (110 mapped fixtures)
check_workflow_legacy_path_absence.py: PASS
check_workflow_evidence_index.py: PASS
check_workflow_vm_native_parity_inventory.py: PASS
```

Linux arm64 hashes are recorded in the M16 evidence document. They are kept
separate from the macOS hashes above because the binaries are target-specific;
the VSIX is platform-neutral but was independently packaged and contract-
checked in the Linux container.
