# VJ Node-Class Acceptance Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: contract registry; capability results remain the `observed`,
`partial`, or `open` statuses in the baseline inventory.

The executable registry is
`scripts/checks/runtime/check_vj_node_capability_acceptance_matrix.py`. It
contains exactly one row for each P0-02 baseline capability. Every row names a
primary owner, a positive fixture/command, a negative fixture/invariant, and
whether VM/native parity applies. Rows whose positive fixture is still marked
`open:` are intentionally not capability passes; the registry makes their
missing gate explicit for the later owning task.

Run the registry audit from the repository root:

```bash
python3 scripts/checks/runtime/check_vj_node_capability_acceptance_matrix.py --list
```

The registry is the single acceptance-row source. The baseline inventory holds
the explanatory Node boundary and observed status. The former P1–P7 sequence
that once followed this matrix is retired; the matrix remains a historical
capability registry. Current runtime/backend validation is tracked in the
[active validation plan](../plan/vj-runtime-backend-validation-reset-2026-11-23.md).

## Row contract

| Field | Rule |
|---|---|
| ID | Stable `N01`…`N22` identifier, exactly once |
| Primary owner | One of language, stdlib, runtime, framework, toolchain, package, deployment |
| Positive | Real command/fixture, or explicit `open:` pending gate |
| Negative | Failure/rejection invariant that must be covered |
| VM/native | `true` when both execution lanes apply; otherwise the owning lane records why |
| Status | `observed`, `partial`, or `open`; never inferred from registry shape |
