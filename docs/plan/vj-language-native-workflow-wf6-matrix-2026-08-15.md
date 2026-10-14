# WF-LANG-006 Quantified Matrix and Batch Queue

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Active execution baseline
**Date:** 2026-08-15
**Authority:** `docs/plan/vj-language-native-workflow-plan-2026-08-07.md`

## 1. Frozen measurement contract

WF-LANG-006 is measured independently from WF-LANG-004 and WF-LANG-005. A
fixture count, LSP case count, or platform smoke count is not itself a task.
The denominator is the matrix below, where each cell has one owner, one
positive/negative fixture boundary, and one required evidence bundle.

Required gates for a closed cell are:

```text
G0 native grammar/source ownership
G1 formatter round-trip or intentional negative formatting policy
G2 LSP diagnostics/navigation
G3 canonical fixture mapping
G4 Linux and macOS execution evidence where applicable
G5 documentation/evidence-index synchronization
```

The frozen metrics are:

```text
WF6 completion = closed cells / 18 total cells
Batch completion = closed batches / 6 total batches
Fixture mapping = mapped canonical fixtures / fixtures in the cell
Platform coverage = passed required platforms / required platforms
```

## 2. Frozen historical baseline

These historical slices are frozen and are not reopened or counted as new
tasks:

- the dynamic-fixture one-to-one checker for 74 workflow fixtures and 74
  native LSP fixtures;
- the tracked formatter corpus result of 2270 positive round-trips and 30
  explicitly parser-rejected fixtures across 2300 files;
- the native LSP corpus result of 310 cases;
- the Linux clean-profile editor/package gate already recorded by the
  authoritative LSP GA plan.

The historical records remain append-only in the parent plan. They establish
evidence for bounded slices, not completion of the whole WF-LANG-006 phase.

## 3. Frozen residual matrix

| Cell | Tooling/fixture boundary | Batch | Required closure | Status |
| --- | --- | --- | --- | --- |
| WF6-M01 | native grammar inventory vs lexer/parser controls | WF6-B01 | no missing or helper-call-only control surface | closed |
| WF6-M02 | positive grammar fixture parity | WF6-B01 | canonical source, AST/IR, formatter, LSP mapping | closed |
| WF6-M03 | negative grammar fixture parity | WF6-B01 | owning diagnostics before IR publication | closed |
| WF6-M04 | formatter canonical layout and round-trip | WF6-B02 | stable format/parse/format identity | closed |
| WF6-M05 | formatter policy for semantic-invalid sources | WF6-B02 | explicit valid-format vs rejected-format classification | closed |
| WF6-M06 | formatter source-span and recovery cases | WF6-B02 | indentation, braces, and recovery snapshots | closed |
| WF6-M07 | LSP diagnostics parity | WF6-B03 | parser/semantic diagnostics match native compiler | closed |
| WF6-M08 | LSP navigation and source spans | WF6-B03 | definition/reference/range ownership | closed |
| WF6-M09 | LSP recovery and incremental edits | WF6-B03 | stable diagnostics after incomplete edits | closed |
| WF6-M10 | canonical workflow documentation snippets | WF6-B04 | every accepted control uses native grammar | closed |
| WF6-M11 | public examples and tutorials | WF6-B04 | examples compile, format, and run on both platforms | closed |
| WF6-M12 | legacy helper-call absence gate | WF6-B04 | no retired recognizer, fixture, or compatibility path | closed |
| WF6-M13 | workflow-to-native-vjls fixture ownership | WF6-B05 | exact positive/negative one-to-one mapping | closed |
| WF6-M14 | VM/native fixture parity matrix | WF6-B05 | same terminal state and diagnostic identity | closed |
| WF6-M15 | macOS clean-profile tooling gate | WF6-B06 | clean build, package, formatter, LSP, fixture run | closed |
| WF6-M16 | Linux clean-profile tooling gate | WF6-B06 | clean build, package, formatter, LSP, fixture run | closed |
| WF6-M17 | release/evidence-index synchronization | WF6-B06 | commands, counts, hashes, and owners reconcile | closed |
| WF6-M18 | cross-platform final regression gate | WF6-B06 | no new drift across canonical corpus | closed |

Current frozen denominator: **18 cells, 18 closed, 0 open**. Historical
baseline evidence is intentionally excluded from these residual cells. The
first executable cell was `WF6-M01`; the frozen WF6 matrix is now complete.

### WF6-M01 closure evidence

The focused structural gate
`python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py` passed:
`14 accepted heads, 13 AST owners, single LL(*) dispatcher, native lowering,
and Workflow IR ownership verified`.

The inventory distinguishes the 13 currently executable AST controls from the
larger contextual-head proposal. It verifies every accepted head has a direct
LL(*) start/dispatch path, an AST owner, formatter ownership, native lowering,
and a Workflow IR kind where the control is represented as an operation.
`compensate` is explicitly checked as a lowering-owned child block because it
has no standalone IR operation. Planned `delay`, `timer`, `awaitEvent`,
alternative join policies, and other contextual words remain outside the
accepted set and are not counted as implemented. The parser and native
lowering sources contain no retired `workflow.<control>` helper-call spelling.

### WF6-M02 closure evidence

The focused positive control set covered `parallel`, `join all`, `race
firstSuccess`, `choose`, `foreach`, `parallelFor`, `map`, `reduce`, `retry`,
`timeout`/`wait`, `cancel`, `once`, and `compensate` through the canonical
source or shared LSP owner fixtures. The observed gates were:

- `vjfmt --check`: all 12 selected positive source/LSP fixtures passed;
- native object emission: all 11 selected source/LSP representatives passed;
- native `vjls` corpus: `11/11` positive cases passed;
- focused source-lowering/VM owners: all selected Zig targets passed, including
  fan-out, timeout, cancellation, choose, retry, once, and map compensation.

The exact fixture ownership is already present in the evidence index; no new
scenario denominator was created. This closes fixture parity for the accepted
native grammar surface, not the deferred control families listed in the
formal specification.

### WF6-M03 closure evidence

The focused negative set covered malformed and semantically invalid forms for
parallel, choose, fan-out, retry, cancellation, once, map/reduce,
compensation, and workflow `try`. Native `vjls` accepted the expected
diagnostic contract for `9/9` cases. Native object compilation rejected
`10/10` cases, and the focused source-lowering target passed its pre-IR
rejection assertions. No invalid fixture produced a successful native object,
and no diagnostic was accepted as a substitute for an IR-level rejection.

### WF6-M04 closure evidence

The 12-fixture accepted-control set passed `vjfmt --check`; a temporary-copy
round-trip harness then proved AST JSON identity after formatting and byte-level
format/format idempotence for `12/12` fixtures. The structural formatter gate
also passed with `83` grammar rules classified and `14` workflow controls
verified. No full source corpus was run for this cell.

### WF6-M05 closure evidence

The focused negative set is now explicitly classified. Six fixtures are
syntactically valid but semantically invalid; all six retain a stable AST and
pass `vjfmt --check` while the native build rejects them at the owning semantic
or lowering boundary. Four fixtures are parser-invalid; all four are rejected
by both AST parsing and `vjfmt --check`. This establishes the formatter policy:
format valid syntax even when later semantics reject it, and reject malformed
syntax without inventing a formatter output.

### WF6-M06 closure evidence

Three direct native-vjls recovery snapshots passed: an incomplete indented
workflow block, malformed indentation, and an incomplete brace block. Each
case emitted exactly one stable `vjls/llstar` diagnostic with a valid source
range, returned a non-error formatting response, and returned a non-error
document-symbol response. The recovery path remained alive through shutdown;
no crash, protocol truncation, or invalid edit range was observed.

### WF6-M07 closure evidence

Five representative negative controls were compared through the native `vjls`
stdio path and the native compiler: malformed retry jitter, invalid parallel
shape, invalid choose condition, invalid map input, and try without a handler.
All `5/5` were rejected by both paths, and each LSP owner message appeared
verbatim in the compiler diagnostic stream. Parser and semantic diagnostics
therefore share the same owner wording for this focused boundary.

### WF6-M08 closure evidence

The canonical `workflowControls.vj` fixture was exercised through native
`vjls` navigation. The server returned 3 document symbols, one Activity
definition target, exactly 2 references including the declaration, and 4
folding ranges. The definition range points to the declared `prepare` span
`line 0, characters 9..16`; every returned reference and folding range is
ordered and source-valid. This closes the focused workflow definition,
reference, symbol, and source-range ownership boundary.

### WF6-M09 closure evidence

One native-vjls session applied the same workflow document through three
versions: valid, incomplete `parallel` block, and restored valid source. The
diagnostic transition was exactly `0 -> 1 -> 0`; the final document-symbol
request returned all 3 symbols, stderr remained empty, and shutdown completed
without restarting the server. This closes the focused incremental recovery
boundary.

### WF6-M10 closure evidence

The canonical workflow architecture proposal was audited against the accepted
native-control grammar. Sequential examples now use ordinary VJ statements;
accepted structured controls use their native headers, including `race
firstSuccess`, `retry ... backoff fixed`, `foreach`, `wait for`, and
`cancel currentScope`. The proposal no longer presents the retired
`sequence:` form or helper-call-only examples as accepted syntax. A focused
repository search found no `workflow.<control>` or `workflowControl(...)`
examples in the active workflow design, plan, README, examples, blog, or test
surfaces. The exact focused search excluded internal `__vj.workflow.*`
evaluator bindings and matched only retired control-call spellings; it returned
no matches. The architecture proposal diff passed `git diff --check`, and the
native grammar inventory gate remained green. This closes the documentation
snippet ownership cell; public examples and tutorials remain the separate
WF6-M11 owner.

### WF6-M11 closure evidence

The public surface now includes `examples/tutorial/13Workflow.vj`,
`examples/workflow/nativeComposition.vj`, and the workflow README links and
commands. On macOS arm64 and Linux arm64, formatter, VM execution, native
executable build/execution, and native `vjls` checks pass for both files
(`2/2` per focused gate). The Linux run uses the LLVM-enabled verification
prefix and the corrected focused dependency closure. This closes M11; the
legacy helper-call absence gate was the separate WF6-M12 owner.

### WF6-M12 closure evidence

The retired workflow namespace controller path was removed at its owning
boundaries. The implementation no longer contains the historical
`workflow.<control>(...)` recognizer surface, the `SUBWORKFLOW` IR operation,
the registry-backed VM/native child dispatch, or the corresponding build
registration. The deleted registry API and 21 historical fixture/path names
remain absent.

Focused gates passed:

- `python3 scripts/workflow/gates/check_workflow_legacy_path_absence.py`: 0 retired call
  spellings, 0 recognizer symbols, 21 retired paths absent;
- `python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py`: inventory ownership passed
  heads and the single LL(*) ownership chain passed;
- `zig build test-workflow-source-lowering --summary all`: 12/12 build/test
  steps passed;
- `zig build test-workflow-source-vm-host --summary all`: 12/12 build/test
  steps passed;
- `zig build test-workflow-native-adapter --summary all`: 12/12 build/test
  steps passed;
- the source-only retired-identifier search and `git diff --check` passed.

This is a focused absence and regression gate, not a full workflow corpus run.

### WF6-M13 closure evidence

The source and native-vjls fixture ownership gate passed with `695` source
owner groups, `698` LSP owner groups, `710` unique owners, `683` direct
matches, `27` explicitly reconciled one-sided groups, and `0` unresolved
groups. The exact dynamic fixture gate also passed after adding the two
missing counterparts, for `109` mapped dynamic fixtures. Representative
native `vjls`, formatter, and invalid native-object checks passed for both
corrected fixtures. The build graph now runs the lightweight ownership gate as
a dependency of both source-formatter and LSP corpus steps. Full corpus runs
remain outside this cell; VM/native terminal-state parity is the separate
WF6-M14 owner.

## 4. Batch queue

| Batch | Cells | Task boundary | Exit condition |
| --- | --- | --- | --- |
| WF6-B01 | M01–M03 | grammar and positive/negative source ownership | 3 cells closed |
| WF6-B02 | M04–M06 | formatter contract and recovery behavior | 3 cells closed |
| WF6-B03 | M07–M09 | LSP diagnostics, navigation, and recovery | 3 cells closed |
| WF6-B04 | M10–M12 | docs, examples, and retired-path cleanup | 3 cells closed |
| WF6-B05 | M13–M14 | fixture mapping and VM/native parity | 2 cells closed |
| WF6-B06 | M15–M18 | clean profiles, release evidence, and final drift gate | 4 cells closed |

Batches run in order. A batch cannot close from a full-corpus pass alone; each
cell must have its own owner, fixture mapping, command result, and status
transition.

## 5. Change control

The denominator can change only through an append-only matrix revision that
records the old cell ID, the reason for the change, and the new denominator.
WF-LANG-006 must never borrow denominator units from WF-LANG-004 or
WF-LANG-005.
