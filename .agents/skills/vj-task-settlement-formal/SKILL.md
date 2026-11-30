---
name: vj-task-settlement-formal
description: "Model-check host-owned Task settlement, dependency detachment, cancellation wakeup, and waiter scheduling in the Rust engine. Use when changing these state transitions or their owning host callbacks."
---

# VJ Task Settlement Verification

Use this check when changing the Rust Task settlement or cancellation paths. It
checks a bounded state machine against the owner-thread transitions in
`engine/src/execution.rs`.

## Property and user impact

Once a dependency Task becomes terminal, no async waiter may remain attached to
it; otherwise an awaited operation can be stranded, retained, or resumed twice.

The model also checks that a waiter owns a dependency exactly while it is in
`Waiting`, each wake schedules it at most once, and a scheduled waiter carries a
settlement or cancellation outcome.

## Code covered

- `ExecutionState::settle_task_with_native_value`: marks the task terminal,
  drains `RuntimeTask.waiters`, clears each matching waiter's `waiting_on`,
  writes its continuation outcome, marks it `Runnable`, and enqueues it.
- `Interpreter::settle_task`: admits only externally settleable `Pending`
  tasks, applies scope cancellation and type validation, settles, then pumps the
  ready queue.
- `Interpreter::process_cancellations`: detaches cancelled waiters from their
  dependency before marking them `Runnable` and enqueuing them.
- `native_task_continuation_is_root_safe_and_receives_dependency_outcome` in
  `engine/src/execution.rs`: real-code counterexample replay for a missing
  dependency-detachment transition.

The model has one externally owned pending dependency and one async waiter. It
abstracts result payloads to success, failure, or cancellation. It does not
verify multi-waiter iteration, result type validation, native value encoding,
GC rooting, continuation contents, scheduler fairness, or HTTP callback
ownership. Those require their own scoped contracts.

## Run the model

Read the pstack `/statechart` skill before each run and use its current TLA+
workflow with `models/TaskSettlement.tla`, `models/TaskSettlement.cfg`, and
`models/view.mjs`. Write output to a new temporary directory outside the
checkout. Read `report.md` and `chart.mmd`. Every invariant must be checked; a
state limit, tool error, or unchecked rule is not a pass. Let `/statechart`
prepare or locate TLC and Java; its commands and install paths are machine-
specific and are intentionally not copied here.

## Replay a missing-detachment counterexample against Rust

The model's `DependencyDetachedOnSettlement` invariant fails when its
`ClearWaiterDependency` constant is set to `FALSE`. To check the model's
counterexample sensitivity, copy the normal config to a scratch directory,
change only that constant to `FALSE`, and run `/statechart` with the same model
and view. The shortest path is: the
waiter starts running, it awaits the pending host Task, the host Task settles,
and the waiter still points at that now-terminal dependency.

The real-code replay is the isolated unit test named
`native_task_continuation_is_root_safe_and_receives_dependency_outcome`. It
asserts that settlement clears `waiting_on`, makes the waiter `Runnable`, queues
it, and delivers the value. If checking an intentional scratch mutation, change
only the `record.waiting_on = None` assignment in the settlement waiter loop,
run the isolated test and the model with the faulty constant, then restore the
source and require both checks to pass again. Never keep the mutation.

Use the repository's guarded Cargo cache and run the single isolated test:

```sh
python3 scripts/lib/maintenance/with_vj_build_lock.py -- env CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-native-baseline '/Users/linkworld01/Library/Application Support/mbx/bin/cargo' test --locked --manifest-path engine/Cargo.toml --target aarch64-apple-darwin --release --lib --no-default-features --features solution-native-baseline native_task_continuation_is_root_safe_and_receives_dependency_outcome
```

The test runs in its own child process through `isolate_test!`. Keep its HOME,
XDG cache, TMPDIR, working directory, and fixtures module-owned as defined by
that helper. A failure before the assertion is reached is not a counterexample
replay.

## Coverage sync

- Source: `engine/src/execution.rs`, the three functions and test listed above.
- Last checked: 2026-11-30, checkout HEAD `b5263b7184b56eaa48b917a6b33c061628408cd8`.
- The source file was modified in the working tree at that time. The model was
  checked against that working-tree implementation; the checkout commit alone
  does not contain the full checked source. Recheck the listed transitions and
  update this sync record only after the model and test still describe the code
  at the new source revision.

## Interpret the result

This is a finite-state safety check of one dependency and one waiter. A pass
does not prove all Task scheduling, GC, native continuation, callback, or
service behavior. If TLC reports a violation, replay its shortest path against
the real code before changing the model. If the path cannot occur in the code,
the abstraction is wrong and must be corrected without weakening the property.
