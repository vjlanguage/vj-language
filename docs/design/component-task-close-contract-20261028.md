# Shared Task Close Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> Applicability: implementation record for the Task close operation selected
> 2026-10-28. Current runtime behavior is defined by source and maintained tests.

## Selected policy

Close acknowledges a terminal Task; it does not consume aliases or outcomes.
Task storage is reclaimed by the existing collector when no roots or execution
owners retain it. This record makes no target-wide performance qualification.

## Current owners and coverage

- [`ComponentTaskStore::close`](../../engine/cpp/include/vj/component_task_store.hpp)
  returns `false` for a pending Task, `true` for a terminal Task, and no value
  with an error for invalid ownership. The operation does not mutate Task state.
- Checked CFG transfer and admission enforce the Task operand and Boolean result
  in [`checked_cfg_type_transfer.hpp`](../../engine/cpp/include/vj/checked_cfg_type_transfer.hpp)
  and [`checked_cfg_admission.hpp`](../../engine/cpp/include/vj/checked_cfg_admission.hpp).
  Frame execution requires the bound Task store in
  [`component_job_frames.hpp`](../../engine/cpp/include/vj/component_job_frames.hpp).
- [`component_task_store_test.cpp`](../../tests/doctest/engine/component_task_store_test.cpp)
  covers pending and terminal close, aliases, retained outcomes, invalid and
  stale handles, owner-thread access, and collection. The checked/native
  execution controls are in
  [`component_task_close_test.cpp`](../../tests/doctest/engine/component_task_close_test.cpp).
- [`taskClose.vj`](../../tests/integration/executableGenericRoots/taskClose.vj)
  is wired into source and artifact runs in
  [`runtime.zig`](../../build/runtime.zig).

These tests establish the listed paths only; they do not establish general
language lifecycle parity or performance.
