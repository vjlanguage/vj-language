# Workflow Durable Runtime Owners

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

The standalone control-plane command entry is declared in [`workflow_state_store_cli_impl.hpp`](../../include/vj/workflow_state_store_cli_impl.hpp) and implemented in [`workflow_state_store.cpp`](../../src/workflow/persistence/workflow_state_store.cpp). Its current commands are `health`, `publish`, `start`, `observe`, and `cancel`; it is an internal C++ entry point, not a public C ABI.

The durable state-store C API and persisted record types are declared in [`workflow_state_store.hpp`](../../include/vj/workflow_state_store.hpp). Its implementation stores checkpoints and runtime snapshots and claims timers, events, and task results in SQLite. Runtime cancellation, snapshot replay, timer dispatch, and event dispatch are declared in [`workflow_durable_runtime.hpp`](../../include/vj/workflow_durable_runtime.hpp) and implemented in [`durable_runtime.cpp`](../../src/workflow/runtime/durable_runtime.cpp).

[`test_workflow_state_store.cpp`](../../tests/workflow/test_workflow_state_store.cpp) covers store persistence and timer claims; [`test_workflow_runtime_snapshot.cpp`](../../tests/workflow/test_workflow_runtime_snapshot.cpp) covers durable snapshot restore and generation transitions. This map records local implementation owners; it does not define remote transport or distributed ownership.
