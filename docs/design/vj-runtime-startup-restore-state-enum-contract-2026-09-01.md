# VJ Runtime Startup Restore State Enum Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This document records the startup-restore state slice of the first `P3-05`
checkbox in `docs/plan/vj-runtime-node-competitive-batch-tasks-2026-08-26.md`.
It does not close exhaustive matching, persisted-state version compatibility,
or the remaining workflow outcome slice.

## State contract

`VjStartupStateStatus` is the closed public host state returned by the startup
state serializer and restore codec:

| State | Discriminant | Meaning |
| --- | ---: | --- |
| `VJ_STARTUP_STATE_OK` | 0 | The operation completed and the state is usable. |
| `VJ_STARTUP_STATE_INVALID_ARGUMENT` | 1 | A required VM, buffer, or output argument is absent. |
| `VJ_STARTUP_STATE_UNSUPPORTED_VALUE` | 2 | A value cannot cross the relocatable-state boundary. |
| `VJ_STARTUP_STATE_MALFORMED` | 3 | The state bytes fail the format or bounds contract. |
| `VJ_STARTUP_STATE_OUT_OF_MEMORY` | 4 | The operation could not allocate its result or restored value. |
| `VJ_STARTUP_STATE_GLOBAL_RESTORE_FAILED` | 5 | A selected global is not an existing writable binding. |

The declaration order and integer values are the host ABI contract. The type
is a C++20 scoped enum, so startup-state results cannot be silently mixed with
integers or unrelated status types. New states append only after an accepted
contract change. There is no in-flight restore state exposed by this
synchronous codec; `OK` means the operation completed, not that a process
resource has been rehydrated.

## Owning implementation

The existing serializer and restore codec now return the scoped enum directly.
The application runner compares the typed state before entering
`__vj_deserialize_main`, and the preparation path rejects non-`OK` state
results before publishing an image. No second flag, string status, fallback,
or compatibility conversion was added.

## Evidence

- `tests/unit/test_cpp20_semantic.cpp` checks all six stable discriminants and
  the compile-time non-convertibility of the scoped enum to `uint32_t`.
- `scripts/checks/stages/check_vj_startup_restore_order.py` passed prepared
  state restore through VM, native source control, and missing deserialize-hook
  rejection.
- `scripts/checks/stages/check_vj_startup_failure_injection.py` passed changed
  environment restore and rejected missing database, unavailable port, and
  interrupted initialization in deterministic repeated VM runs, with native
  source control.
- `scripts/checks/stages/check_vj_startup_state_relocation_boundary.py` passed
  primitive restore and rejected array, object, function, and boxed-integer
  state before image publication.
- `zig build test-cpp20-semantic` passed `142/142`; a fresh `zig build`
  completed successfully on the host target.

This closes only the startup-restore state slice of P3-05. Workflow outcomes,
exhaustive handling, and persisted old/new state compatibility remain open.
