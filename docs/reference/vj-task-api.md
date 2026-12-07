# VJ Task API

This page describes the explicit `std.task` module. It is separate from the
language `async`/`await` surface. The language reference and Promise API own
that surface; this page makes no product acceptance claim for it.

## Current owners

- Public module: [`engine/vj/rust/std/task.vj`](../../engine/vj/rust/std/task.vj)
- Task settlement, aliases, and collection: [`component_task_store.hpp`](../../engine/cpp/include/vj/component_task_store.hpp)
- Checked `Task.close` admission and execution: [`component_task_close_test.cpp`](../../tests/doctest/engine/component_task_close_test.cpp)
- Task store regressions: [`component_task_store_test.cpp`](../../tests/doctest/engine/component_task_store_test.cpp)
- Product registration: [`build/runtime.zig`](../../build/runtime.zig)

The current public VJ module exports generic `close<T>(Task<T>) -> bool`.
Other task operations are owned by runtime and host bindings; their public
surface is defined by the corresponding registered source and product fixtures,
not by a copied signature table here.

## Focused product checks

`test-component-task-generics` exercises concrete Task inference, alias
forwarding, checked source and artifact execution, and rejection of forged
access to the private close builtin. `test-component-task-store` and
`test-component-task-close` select the store and close doctest modules. These
are focused checks; they do not establish complete language or application
acceptance.

For current product routing and the boundary between the C++ product and
separate Rust package, see the [current architecture map](../design/vj-current-architecture-2026-11-09.md).
