# VJ Native Workflow Language — GA Goal Prompt

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Goal

Complete a genuine GA release of the VJ Native Workflow Language.

VJ is the workflow language. C++20 is the implementation layer below the
Workflow IR. All workflow constructs must use the single maintained LL(*)
parser, the standard VJ AST, semantic analysis, one versioned Workflow IR,
and equivalent VM/native execution. Helper-call compatibility paths and a
second parser are forbidden.

## Authority and scope

Read and follow these documents in order:

1. `docs/plan/vj-language-native-workflow-plan-2026-08-07.md`
2. `docs/design/vj-workflow-language-grammar-specification-2026-08-07.md`
3. `docs/plan/vj-workflow-control-grammar-matrix-2026-08-07.md`
4. `docs/plan/vj-workflow-evidence-index-2026-08-13.md`
5. `docs/plan/vj-language-grammar-contract-audit.md`
6. `docs/plan/vj-language-native-lsp-ga-plan-2026-08-07.md`

Only the VJ language layer is in scope. Canvas, Siemens/WFC, ERPNext,
industrial connectors, physical devices, HIL, browser workflows, and
distributed-control products are retired and must not create tasks or evidence.
macOS arm64 is the current acceptance platform for the active execution loop.
Linux G8 is temporarily deferred and must not be selected as the next task or
used to block current macOS progress. Linux evidence must never be inferred
from macOS evidence; cross-platform GA remains unclaimed until Linux is
explicitly resumed and verified. Windows is non-standard and must not block
GA.

## Fixed execution order

### 1. Reconcile

- Read the canonical documents above.
- Run the focused evidence-index checker.
- Scan every `VJLANG-GRAMMAR-*` item in order.
- Map existing fixtures, parser/semantic/IR/VM/native tests, formatter checks,
  LSP cases, and documentation to the existing index rows.
- Do not create duplicate scenario rows.
- Separate `implemented`, `mapped`, `partial`, `unverified`, and `GA-verified`.

### 2. Select one next unit

- Select exactly the earliest unreconciled or incomplete unit in canonical
  order, starting with `WF-LANG-004`.
- First determine whether the gap is implementation, test, tooling, platform,
  or evidence mapping.
- Run only the smallest focused command that distinguishes those cases.
- If implementation already exists, map its evidence; do not rewrite it.

### 3. Implement only a confirmed gap

- Fix the owning lexer/parser, AST, semantic, IR, VM, native, formatter, or
  LSP layer directly.
- Add focused positive and negative VJ fixtures where required.
- Prove VM/native parity, formatter behavior, and native `vjls` behavior.
- Update the canonical plan and evidence index only after observing PASS.
- Create one focused commit for one completed implementation task.

### 4. Close GA

After all scenario units and canonical tasks are reconciled:

- close the macOS arm64 clean-environment and editor gates;
- resume and close the deferred Linux G8 gates before claiming cross-platform
  GA;
- verify native `vjls` and `vjfmt` are optional user-configured binaries;
- verify the VSIX does not bundle a mandatory native library;
- run full release suites only once at the release gate;
- publish reproducible artifacts, limitations, and immutable evidence.

## Quantification rules

The WF-LANG-004 matrix currently has 586 scenario units and 8 gates per unit:

```text
G1 LL(*) parse/semantic
G2 negative rejection
G3 Workflow IR/lowering
G4 VM
G5 native
G6 formatter
G7 native vjls
G8 clean macOS arm64 (Linux deferred for the active loop)
```

Always report these independently; never collapse them into one percentage:

```text
Existing implementation units discovered: N
Evidence bundles mapped to index:          N
Implementation gaps confirmed:             N
Evidence gaps confirmed:                   N
GA-verified units:                          N
Unmapped/unreconciled units:                N
```

Current reconciliation baseline:

```text
Scenario evidence mapped:       291 / 586
Scenario evidence unmapped:     295
GA-verified scenario units:       0
```

These are evidence-reconciliation counts, not feature-completion percentages.
The current loop reports macOS evidence independently; deferred Linux G8 is
not silently counted as passing.
Refresh them only after the index changes. Do not run the full corpus merely
to calculate progress.

## Mandatory report format

Every execution turn must end with exactly one next action and this report:

```text
Mode: mapping | verification | implementation | GA-closure
Index row / scenario unit: <exact identifier>
Existing implementation discovered: N
Evidence bundles mapped: N
Implementation gaps confirmed: N
Evidence gaps confirmed: <exact gates or none>
GA-verified units: N
Unmapped/unreconciled units: N
Focused verification: <command> -> PASS/FAIL/UNVERIFIED
Observed result: <brief factual result>
Next allowed action: <exactly one action>
```

## Completion rule

Do not claim GA while any canonical workflow task, grammar task, required
scenario gate, standard-platform editor gate, release gate, or evidence
reconciliation item remains open. If required evidence cannot be produced,
report `GA blocked` and name the exact missing evidence. Do not mark the goal
complete unless every required gate is observed and recorded.
