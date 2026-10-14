# Stage 11 Temporary Exemptions

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

Stage 11 allows temporary VJ camelCase debt only when it is explicitly tracked.
These exemptions are debt records, not a second naming standard.

The machine-checked source of truth is:

- `scripts/loop/stage11_temporary_exemptions.txt`

The supporting manifests that still drive the gate are:

- `scripts/loop/stage11_vj_camelcase_allowlist.txt`
- `scripts/loop/stage11_deferred_vj_test_debt.txt`

The focused verifier for the documentation registry is:

- `python3 scripts/checks/stages/check_stage11_temporary_exemptions.py`

## Current Temporary Exemption Classes

### Deferred Example Debt

The remaining example allowlist is limited to the deferred `examples/modules/**`
lane plus two explicit long-tail helper names in non-canonical `examples/tests`
files.

Those entries stay allowed only because they remain outside the maintained
Stage11 teaching surface today.
Each one must carry:

- an owner
- a reason it is still deferred
- an exit criterion that removes it from the registry

### Deferred Fixture Buckets

The non-canonical test debt remains grouped by explicit buckets:

- `historical-repros`
- `stress-fixtures`
- `synthetic-large-files`
- `scratch-temp`

Those buckets are defined by `scripts/loop/stage11_deferred_vj_test_debt.txt`, and
the temporary-exemptions registry explains why each bucket exists and what must
happen before it can leave the deferred surface.

## Rule

If a Stage11 allowlist entry or deferred-fixture bucket exists, it must be
documented in `scripts/loop/stage11_temporary_exemptions.txt` with an owner, a
reason, and an exit criterion.

Raw allowlist lines or deferred bucket names are not enough by themselves.
If an entry is worth keeping, it must be justified as tracked debt.
