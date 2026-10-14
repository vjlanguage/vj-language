# WF-POSTGA-005 Evidence — Join-Policy AST/IR/Runtime Semantics

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Closed for non-durable join-policy semantics
**Date:** 2026-08-16
**Owner:** LL(*) parser, Workflow IR, structured runtime, VM/native adapters
**Matrix:** `docs/plan/vj-language-native-workflow-post-ga-residual-matrix-2026-08-16.md`

## Scope

This cell implements the accepted `join any:` (`FIRST_TERMINAL`) policy while
preserving `join all:` (`WAIT_ALL`) and `parallel:` behavior. Durable policy
identity, close/reopen replay, and durable cancellation remain owned by
`WF-POSTGA-006` and are not claimed here.

## Implementation evidence

The owning path is now complete:

```text
VJ source
  -> LL(*) header recognition: join all / join any
  -> ASTWorkflowJoinMode
  -> semantic child-count and mode validation
  -> VjWorkflowJoinMode numeric IR (ALL=1, ANY=2)
  -> structured VM/native runtime
  -> formatter and native vjls
```

`join any` has a separate runtime cancellation callback slot. VM/native
adapters use a semantically neutral child-cancellation handler; JOIN is not
implemented by mapping it to RACE.

## Focused verification

| Gate | Result | Evidence |
| --- | --- | --- |
| source lowering | PASS | `zig build test-workflow-source-lowering --summary all`; `join any` IR numeric policy asserted as `VJ_WORKFLOW_JOIN_MODE_ANY` |
| structured runtime | PASS | `zig build test-workflow-join-any-runtime --summary all`; first-terminal success, first-terminal failure, two-child suspension/resume, and loser cancellation |
| macOS arm64 VM | PASS | `<isolated-prefix>/bin/vj run --workflow release tests/workflow/workflowJoinAny.vj` |
| macOS arm64 generated native | PASS | `scripts/workflow/tests/control/join/any.sh <isolated-prefix>`; native object, host link, and execution |
| macOS arm64 native vjls | PASS | fresh `vjls` build plus targeted `workflowJoinAny.vj` stdio diagnostics and formatting request |
| negative source | PASS | `tests/workflow/workflowJoinAnyInvalid.vj` rejects one-child `join any` during semantic analysis |
| fixture ownership | PASS | `python3 scripts/workflow/gates/check_workflow_fixture_ownership.py`; 0 unresolved groups |
| Linux arm64 source VM | PASS | clean Docker profile with `-Dsingle_file_native=false -Dllvm=false`, build and run of `workflowJoinAny.vj` |

## Explicit profile limits

The Linux editor-gate image does not provide LLVM native emission. Its focused
C++ test targets also stop at the pre-existing CAF shared-library link
boundary (`libvj_core.so` unresolved CAF symbols); this is recorded as an
environment/build-profile limitation, not as a join-policy pass. The Linux
source-backed VM gate is the accepted evidence for this cell's non-native
profile. Linux generated-native proof remains part of the release-profile
matrix when a target-compatible LLVM/link environment is available.

## Deferred boundary

The in-memory runtime carries the join policy through active scopes. Snapshot
serialization must add and validate policy identity, terminal child, and
cancellation state before durable close/reopen is accepted. That work is
`WF-POSTGA-006`; this evidence does not close it.
