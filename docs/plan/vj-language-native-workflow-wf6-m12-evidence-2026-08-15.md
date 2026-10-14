# WF6-M12 Legacy Helper-Call Absence Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-15  
**Cell:** `WF6-M12`  
**Batch:** `WF6-B04`  
**Status:** Closed on macOS arm64

## Boundary

`WF6-M12` proves that the retired workflow namespace controller is not an
active language, compiler, runtime, or fixture path. The forbidden form is
`workflow.<control>(...)`; ordinary VJ helper calls used as workflow data-flow
values remain valid and are not searched as legacy controls.

The cleanup removed the owning `SUBWORKFLOW` IR operation, registry-backed VM
and native child dispatch, public registry API, build registrations, and the
historical source-document/subworkflow fixture paths. No compatibility wrapper
was introduced.

## Focused evidence

| Gate | Command | Result |
| --- | --- | --- |
| absence | `python3 scripts/workflow/gates/check_workflow_legacy_path_absence.py` | `0` retired call spellings; `0` recognizer symbols; `21` retired paths absent |
| ownership | `python3 scripts/workflow/gates/check_native_grammar_inventory.py` | `PASS`, 14 accepted heads, 13 AST owners, single LL(*) dispatcher |
| lowering regression | `zig build test-workflow-source-lowering --summary all` | `12/12` build steps succeeded |
| VM regression | `zig build test-workflow-source-vm-host --summary all` | `12/12` build steps succeeded |
| native regression | `zig build test-workflow-native-adapter --summary all` | `12/12` build steps succeeded |
| hygiene | source-only retired-identifier search; `git diff --check` | passed |

The parser-negative messages emitted by the lowering target are expected
negative fixtures; the target completed successfully.

## Changed ownership

- `include/vj/workflow.hpp`: removed the retired IR operation kind.
- `include/vj/workflow_vm.hpp` and `include/vj/workflow_native.hpp`: removed
  registry/subworkflow execution APIs and options.
- `include/vj/workflow_runtime.hpp`: removed the registry callback field.
- `src/workflow/runtime/structured_runtime.cpp`: removed child-runtime
  creation, suspension, cancellation, and root dispatch for subworkflows.
- `src/workflow/runtime/workflow_vm.cpp` and `workflow_native.cpp`: removed
  registry-backed child dispatch and validation.
- artifact registry headers/sources and their build/test registrations were
  deleted because they had no remaining language-owned consumer.
- `scripts/workflow/gates/check_workflow_legacy_path_absence.py` is the repeatable M12 gate.

No full formatter/LSP/workflow corpus was run for this cell.
