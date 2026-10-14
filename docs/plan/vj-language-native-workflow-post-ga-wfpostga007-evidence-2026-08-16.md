# WF-POSTGA-007 Evidence — Join-Policy Formatter/LSP/Parity Bundle

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Closed
**Date:** 2026-08-16
**Owner:** Workflow source fixtures, formatter, native vjls, VM/native gates
**Matrix:** `docs/plan/vj-language-native-workflow-post-ga-residual-matrix-2026-08-16.md`

## Scope

This cell binds the accepted join-policy implementation to one repeatable
parity entry point. The gate uses one isolated `Debug-llvm-static` artifact
profile for `vj`, `vjfmt`, and `vjls`; it does not discover or consume the
legacy shared `$VJ_ARTIFACT_ROOT/bin` or `$VJ_ARTIFACT_ROOT/lib` paths.

Entry point:

```text
scripts/workflow/gates/check_workflow_join_policy_parity.sh <isolated-prefix-root>
```

The entry point runs seven focused gates and prints a quantified result.

## Focused verification

| Gate | Result | Evidence |
| --- | --- | --- |
| source lowering/runtime/durable snapshot | PASS | `zig build test-workflow-source-lowering test-workflow-join-any-runtime test-workflow-join-any-snapshot -Dsingle_file_native=true --summary all` — 18/18 steps |
| positive VM source | PASS | `workflowJoinAny.vj` executes successfully through isolated `vj` |
| negative VM source | PASS | `workflowJoinAnyInvalid.vj` rejects the one-child policy with the canonical child-count diagnostic |
| formatter | PASS | `check_vjfmt_grammar_combinations.py` — 5 merged AST cases, 20 fixture uses |
| native vjls | PASS | positive, negative, and native join fixtures — 3 LSP cases |
| fixture ownership | PASS | 697 source groups, 700 LSP groups, 712 owners, 0 unresolved |
| generated native | PASS | isolated static archive object/link/run gate — `workflow join any native gate: PASS` |

Aggregate result: **7/7 focused gates passed on macOS arm64**.

## Linux profile boundary

The available Linux arm64 editor-gate image has no target-compatible LLVM, so
it remains a source-backed VM/vjls/formatter profile rather than generated
native evidence. The Linux durable snapshot gate is independently recorded in
WF-POSTGA-006. Windows remains outside the standard acceptance matrix.

## Ownership result

The join-policy B02 batch is now closed. No helper-call parser path, duplicate
formatter parser, or native dynamic library embedded in the editor package was
introduced. The next ordered cell is WF-POSTGA-008.
