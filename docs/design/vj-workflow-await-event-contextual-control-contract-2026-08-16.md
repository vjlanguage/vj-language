# Workflow awaitEvent contract

The parser accepts `awaitEvent` with a static event selector and optional timeout. Lowering stores the canonical selector and timeout in an `AWAIT_EVENT` operation. Runtime suspension is associated with an operation and suspension ID.

The durable state store persists event subscriptions and optional timer rows, records external events, and claims a matching event under a bounded lease. Durable dispatch restores the matching root suspension and completes the event claim only after runtime progress is durably handled. Timeout completion removes the event subscription and timer through a generation-checked transaction, so the event and timeout paths cannot both consume the same root suspension. Cancellation removes pending subscription/timer state with the terminal transition.

Owners: parser and AST construction in [`llstar_parser.cpp`](../../src/parser/llstar_parser.cpp) and [`ast_workflow.cpp`](../../src/parser/ast_workflow.cpp); Workflow IR/runtime in [`workflow_runtime.hpp`](../../include/vj/workflow_runtime.hpp) and `src/workflow`; subscription/event persistence in [`workflow_state_store.hpp`](../../include/vj/workflow_state_store.hpp) and `src/workflow/persistence/workflow_state_store.cpp`; durable dispatch in [`workflow_durable_runtime.hpp`](../../include/vj/workflow_durable_runtime.hpp) and `src/workflow/runtime/durable_runtime.cpp`.

Probe sources cover selector lowering, root snapshot/reopen/replay, wrong-key no-match, duplicate event identity, event delivery, timeout winning over a queued event, and cancellation in [`test_workflow_contextual_lowering.cpp`](../../tests/workflow/test_workflow_contextual_lowering.cpp) and [`test_workflow_contextual_event_durable.cpp`](../../tests/workflow/test_workflow_contextual_event_durable.cpp). Their registrations are currently in an unimported `build/tests/workflow.zig`; the standard build wrapper cannot run these steps.

The former arbitrary-correlation, cross-scope ordering, and detailed delivery/audit rules were design proposals beyond the current root-suspension API. They are not current implementation contracts.
