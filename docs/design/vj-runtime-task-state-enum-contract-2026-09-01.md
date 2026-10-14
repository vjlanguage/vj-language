# VJ Runtime Task-State Enum Contract — 2026-09-01

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This document records the task-lifecycle slice of the first `P3-05` checkbox in
`docs/plan/vj-runtime-node-competitive-batch-tasks-2026-08-26.md`. It does not
close HTTP lifecycle, compiler states, startup restore states, workflow
outcomes, exhaustive-handling policy as a general language gate, or persisted
state-version compatibility.

## Public contract

`std.task.state(handle)` returns the closed public enum `TaskState`:

| Variant | Discriminant |
| --- | ---: |
| `Pending` | 0 |
| `Running` | 1 |
| `Ready` | 2 |
| `Failed` | 3 |
| `Cancelled` | 4 |
| `Invalid` | 5 |

The declaration order is the public discriminant contract. Existing variants
must not be reordered; future variants are appended only after an accepted
contract change. The private `_task_state` builtin and native ABI carry the
same integer codes. Native code `5` is the internal invalid/unknown mapping;
the public result is `TaskState::Invalid`. There is no string compatibility
path.

## Root-cause implementation

- `stdlib/std/task.vj` owns the public enum and maps the private integer ABI to
  typed variants.
- The semantic builtin signature and native task ABI now use `int`, so VM and
  native receive the same stable discriminant representation.
- The semantic-pack format is version 4 and persists exported enum variant AST
  declarations. Version 3 artifacts are rejected by the existing version
  guard and must be regenerated; an installed pack can no longer erase the
  match surface of an imported closed state type.
- Imported enum symbols retain their enum declaration metadata.
- VM enum equality checks type identity, discriminant, and payload. LLVM native
  enum equality uses the existing native dynamic-object comparator instead of
  comparing raw object handles.

These are direct fixes at the owning semantic-pack, semantic-import, VM value,
and LLVM lowering paths. No workaround, compatibility shim, fallback, or
alias was added.

## Evidence

- Positive source fixture: `tests/misc/testTaskTypedState.vj` covers all six
  variants and observes pending, ready, failed, cancelled, and invalid task
  lifecycle states.
- Negative source fixture:
  `tests/bugs/testTaskStateStringAssignmentInvalid.vj` proves a typed task
  state cannot be assigned to `string`.
- VM/native checker:
  `scripts/checks/runtime/check_vj_task_typed_state_vm_native.sh` passed the
  installed semantic-pack VM lane, separately built native O2 lane, and both
  negative compiler lanes.
- W15 midend: `143 total, 280 passed, 3 known baseline failures`; the new
  `test_w15_public_task_state_enum_contract` passed and verified six variants,
  declaration-order discriminants, and the `task::state` return type.
- Full runtime: `10152/10152` tests passed.
- Build: `63/63` steps succeeded on the host target.
