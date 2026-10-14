# VJ Runtime Compiler Worker State Enum Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This contract closes one compiler-state slice of P3-05: the lifecycle state of
the owner-thread compiler worker pool used by incremental module compilation.
It does not reinterpret the terminal status of an individual compiled module;
`VjCompiledModuleStatus` remains the separate artifact outcome contract.

## State contract

`VjCompilerWorkerState` is a closed public C++20 ABI enum:

| State | Discriminant | Meaning |
| --- | ---: | --- |
| `Idle` | `0` | No queued or active compiler jobs remain. |
| `Running` | `1` | At least one compiler job is queued or active. |
| `Invalid` | `2` | The queried pool handle is null. |

The declaration order and integer values are stable. Future states append to
the enum and must not reorder existing variants. Destroyed pool handles are no
longer queryable; callers must not use them after
`vj_compiler_worker_pool_destroy`.

## Owning implementation

`vj_compiler_worker_state` reads the worker pool's existing queue and active-job
counts while holding the pool mutex. This makes the observable state derive
from the real scheduler state instead of a second flag that could drift from
queue admission, cancellation, or worker settlement. The C++ view maps the ABI
enum without aliases or fallback state conversion.

## Verification

- `tests/compiler/test_compiler_worker.cpp` observes `Invalid`, `Idle`,
  `Running`, and the return to `Idle` around an actual blocking worker job.
- `tests/unit/test_cpp20_semantic.cpp` checks the public discriminants and
  null-handle mapping.
- `tests/misc/testCompilerWorkerState.vj` passes source-backed VM and native
  lanes; `tests/bugs/testCompilerWorkerStateInvalid.vj` is rejected in both
  lanes by `scripts/checks/runtime/check_vj_compiler_worker_state_vm_native.sh`.

This is one minimal compiler-state slice. Compiler-state exhaustiveness,
startup restore states, workflow outcomes, and persisted variant compatibility
remain separate P3-05 work.
