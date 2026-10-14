# VJ Language Change Proposal Process

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner tasks:** `VJLANG-LT-042.1`, `VJLANG-LT-042.2`, `VJLANG-LT-042.3`,
`VJLANG-LT-042.4`, `VJLANG-LT-042.5`  
**Status:** Stage Five language-evolution proposal process locked.  
**Authority gate:** [`vj-language-foundation-change-gate-2026-07-29.md`](vj-language-foundation-change-gate-2026-07-29.md)
(`VJLANG-FOUNDATION-016`).

## Purpose

Every future language or VJ-facing runtime change must enter as a finite owner
task with a product problem. Completed foundation buckets
(`VJLANG-FOUNDATION-001..016`, Stage One–Four LT items) must not be silently
reopened.

## Audit — process establishment (`VJLANG-LT-042`)

| Subtask | Establishment status | Evidence |
|---|---|---|
| `042.1` Product problem + fixture requirement | **Complete** | § below + template §1 |
| `042.2` Library/API alternative analysis | **Complete** | § below + template §2 |
| `042.3` Cross-cutting impact table | **Complete** | § below + template §3 |
| `042.4` Required tests | **Complete** | § below + template §4 |
| `042.5` Foundation change gate connection | **Complete** | § below + template §5 + gate doc |

Verification (process lock, not a specific language feature):

```text
python3 scripts/checks/stages/check_vj_stage_five_change_proposal_process_contract.py
make check-vj-stage-five-change-proposal-process
```

Observed 2026-07-31: both commands report
`PASS: Stage Five language change proposal process locked` /
`PASS: completes VJLANG-LT-042`.

The checklist items under each `042.*` section are **required fields on every
new proposal**, not unfinished LT-042 work. LT-042 itself is complete when this
process document, template, gate link, and checker are green.

Published example proposals (library bridges; no `async`/`await` syntax):

- `vj-language-prop-2026-07-30-libuv-async-bridge.md`
- `vj-language-prop-2026-07-30-caf-actor-mailbox.md`
- `vj-language-prop-2026-07-30-raylib-sdl-host.md`

Active syntax proposal under this process:

- `vj-language-prop-2026-07-31-async-await.md` (`async` / `await`)

Independent deferred capability proposal:

- `vj-language-prop-2026-08-06-l5-runtime-evaluation-codegen.md` (L5 runtime
  evaluation and code generation; investigation only)

## Required proposal checklist

Copy these into each proposal via
[`vj-language-change-proposal-template-2026-07-30.md`](vj-language-change-proposal-template-2026-07-30.md).
A proposal is incomplete until every applicable box is addressed and evidenced.

### 042.1 Product problem and reproducing fixture
(`VJLANG-LT-042.1`)

Required on every proposal:

- [ ] State the concrete product problem (server / game / tool / desktop /
  native), not a syntax wishlist.
- [ ] Attach at least one reproducing `.vj` fixture (or negative compiler
  fixture) that fails before the change and passes after.

### 042.2 Library/API alternative analysis
(`VJLANG-LT-042.2`)

Required on every proposal:

- [ ] Explain why `stdlib`, an existing construct, or a host API cannot solve
  the problem without new language surface.
- [ ] Reject “add syntax for convenience” without product pressure.

### 042.3 Cross-cutting impact analysis
(`VJLANG-LT-042.3`)

Document impact for each surface that applies:

| Surface | Required analysis |
|---|---|
| Syntax / grammar | Inventory + editor grammar contract if public syntax changes |
| Types / semantics | Value/type boundary and complexity budget |
| Runtime | Ownership, errors, resources, scheduling |
| VM / native | Parity matrix row or focused compare |
| Diagnostics | Actionable messages; no secret leakage |
| Formatter (`vjfmt`) | Formatting rules / no silent rewrites that hide breaks |
| Editor | Grammar/highlighting/completion impact |
| Documentation | Guides, claim wall, camelCase examples |
| Migration | Deprecation window or hard break rationale (`043`) |

### 042.4 Required tests
(`VJLANG-LT-042.4`)

Required on every proposal:

- [ ] Positive behavior tests
- [ ] Negative / rejection tests
- [ ] Cross-module tests when exports/imports are involved
- [ ] VM/native parity evidence for supported features
- [ ] Product-shaped fixture when the change is justified by a product lane

### 042.5 Foundation change gate connection
(`VJLANG-LT-042.5`)

Every proposal must cite and satisfy
`docs/plan/vj-language-foundation-change-gate-2026-07-29.md`:

1. product problem + reproducing fixture;
2. library/API alternative analysis;
3. syntax/type/runtime complexity cost;
4. VM and supported native impact;
5. diagnostics / formatter / editor / docs / naming;
6. compatibility and rejected alternatives;
7. positive, negative, cross-module, VM/native, product tests;
8. owning contract, focused verification command, independent change record.

## Proposal template

Use [`vj-language-change-proposal-template-2026-07-30.md`](vj-language-change-proposal-template-2026-07-30.md).

## Forbidden

1. Compatibility shims or alias wrappers that hide root-cause defects.
2. Reopening completed foundation buckets without a new owner task.
3. Claiming acceptance from docs-only or parser-only changes.
4. Web-default design when the product problem is not web-specific.

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_five_change_proposal_process_contract.py
make check-vj-stage-five-change-proposal-process
```
