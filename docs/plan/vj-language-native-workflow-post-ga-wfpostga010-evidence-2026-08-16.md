# WF-POSTGA-010 Evidence — Contextual-Control Lowering and Runtime

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Implementation evidence updated; cell remains open pending the
standard Linux arm64 clean-profile gate.

**Owner:** `WF-POSTGA-010`

## Implemented boundary

The source path is now wired through the native VJ workflow boundary:

```text
delay/timer/awaitEvent source
  -> LL(*) parser and AST metadata
  -> Workflow IR operation and normalized duration/binding
  -> VM runtime suspension
  -> durable state store / claim lease / replay
  -> generated native operation metadata and native runtime seam
```

The durable `awaitEvent` path now enforces:

- exact workflow-instance correlation on recorded and claimed events;
- atomic subscription + timeout-timer persistence;
- generation compare-and-swap for event and timeout winners;
- timer cleanup when the event wins;
- subscription, timer, queued-event, and snapshot cleanup when timeout wins;
- the same cleanup boundary for cancellation; and
- persistent delivery-ID deduplication, including no-op replay after cleanup.

## Focused evidence

The reproducible focused gate is:

```text
scripts/workflow/gates/check_post_ga_010.sh
```

It runs the grammar-ownership check and the three build commands below in
order and prints each build summary; macOS arm64 currently completes the gate
with inventory `17 accepted heads / 16 AST owners`, then `21/21`, `44/44`, and
`49/49`.

On macOS arm64, with `-Dre2=false`:

```text
zig build test-workflow-contextual-lowering \
  test-workflow-structured-runtime \
  test-workflow-contextual-durable \
  test-workflow-contextual-event-durable \
  -Dre2=false --summary all
```

Result: **21/21 steps succeeded**.

The event durable fixture additionally proves:

- an event for another workflow instance is not claimable;
- close/reopen preserves the event subscription and suspension;
- duplicate delivery ID with identical data is an idempotent no-op;
- duplicate delivery ID with different data is rejected;
- event winner removes the pending timeout;
- timeout winner removes the subscription and queued event; and
- cancellation removes the subscription, timer, and queued event.

Generated source-backed native parity remains green in both isolated link
profiles:

```text
zig build test-workflow-native-contextual-controls -Dre2=false --summary all
=> 44/44 steps succeeded (dynamic)

zig build test-workflow-native-contextual-controls \
  -Dsingle_file_native=true -Dre2=false --summary all
=> 49/49 steps succeeded (static)
```

The generated native fixture validates the three contextual operations,
normalized values `5`, `7`, and `9`, binding `order.approved`, suspension IDs
`1`, `2`, and `3`, and terminal success.

Linux arm64 container evidence is now also available using the clean
`docker/linux-release` lane. The same focused lowering/durable command passed
`21/21`, the dynamic native gate passed `44/44`, and the static native gate
passed `49/49`. The dynamic verifier consumes the Linux namespace's
`libvj_core.so`; the static verifier consumes that namespace's
`libvj_core.a`. On the latest rerun, the exact shared entrypoint
`VJ_ZIG=/opt/zig/zig bash scripts/workflow/gates/check_post_ga_010.sh` passed all
three gates. This is container evidence only and is recorded separately from
hosted Linux-machine evidence. Full environment and namespace details are
recorded in
`vj-language-native-workflow-post-ga-wfpostga010-linux-arm64-container-evidence-2026-08-16.md`.

## Remaining closure gate

This evidence is not a closure claim. A standard hosted Linux arm64
clean-profile execution is still required before changing the cell to `closed`;
the container run does not substitute for that gate. Tooling parity remains
owned by `WF-POSTGA-011` and is not counted as a missing implementation inside
this cell.

The hosted candidate attempt on 2026-08-16 (`Native LLVM Release`, run
`31938383083`, commit `f2e2f7094`) is recorded as **non-evidence**: GitHub did
not start the runner because the repository account reported a failed recent
payment or an exceeded spending limit. No hosted Linux step executed, so this
run neither passes nor fails the WF010 implementation gate.
