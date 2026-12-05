# Shared Task Close Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> Applicability: historical implementation record for Task close.

## Selected policy

Close acknowledges a terminal Task; it does not consume aliases or outcomes.
Task storage is reclaimed by reachability through the collector.

## Current owners and coverage

- Store and checked/native execution coverage lives in
  [`component_task_store_test.cpp`](../../tests/doctest/engine/component_task_store_test.cpp)
  and [`component_task_close_test.cpp`](../../tests/doctest/engine/component_task_close_test.cpp).
- [`taskClose.vj`](../../tests/integration/executableGenericRoots/taskClose.vj)
  is wired into source and artifact runs in [`runtime.zig`](../../build/runtime.zig).

These tests cover the named paths; they do not qualify general lifecycle parity
or performance.
