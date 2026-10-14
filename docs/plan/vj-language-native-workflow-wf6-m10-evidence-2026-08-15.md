# WF6-M10 Documentation Snippet Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-15

## Scope

`WF6-M10` owns the canonical workflow documentation snippets. It verifies
that accepted examples describe native VJ grammar and do not present retired
helper-call syntax or unimplemented controls as accepted language features.

## Changes

`docs/plan/vj-workflow-vj-native-control-syntax-architecture-proposal-2026-08-07.md`
was reconciled with the accepted grammar:

- ordinary sequential code is shown as normal VJ statements;
- `race firstSuccess`, `retry ... backoff fixed`, `foreach`, `wait for`, and
  `cancel currentScope` use their accepted native headers;
- the retired `sequence:` example and helper-call-only examples were removed;
- retry backoff documentation now distinguishes accepted fixed,
  exponential, and deterministic exponential-jitter forms from deferred
  broader policies.

## Focused verification

- `git diff --check` passed for the documentation changes;
- the native grammar inventory gate passed, covering 14 accepted heads, 13 AST
  owners, the single LL(*) dispatcher, native lowering, and Workflow IR
  ownership;
- the focused repository search for retired control-call spellings returned no
  matches in active workflow design, plan, README, examples, blog, or test
  surfaces; internal `__vj.workflow.*` evaluator bindings were intentionally
  excluded from this search.

## Boundary

This closes documentation ownership only. Public examples and tutorials are
the separate `WF6-M11` cell; legacy-path absence remains `WF6-M12`.
