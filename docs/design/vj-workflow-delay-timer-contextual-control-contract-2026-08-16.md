# VJ Workflow `delay` / `timer` Contextual-Control Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Owner:** `WF-POSTGA-008`  
**Status:** Accepted contract; implementation is owned by `WF-POSTGA-010`  
**Date:** 2026-08-16  
**Authority:** `docs/design/vj-workflow-language-grammar-specification-2026-08-07.md`

## 1. Purpose

This document freezes the language-level contract for the native workflow
contextual controls `delay` and `timer`. It defines their source spelling,
scope, duration normalization, durable identity, clock, persistence, resume,
duplicate-delivery, and cancellation behavior.

The contract is deliberately independent of the current C++ implementation.
The compiler must lower VJ source to the versioned Workflow IR first; the C++
runtime may provide scheduling, persistence, leases, and recovery, but must not
recognize helper-call names or infer a control from an ordinary function call.

## 2. Canonical source syntax

The accepted contextual forms are:

```ebnf
SuspensionStmt = DelayStmt | TimerStmt ;
DelayStmt     = "delay" Duration ;
TimerStmt     = "timer" Duration ;
Duration      = PositiveInteger DurationUnit ;
DurationUnit  = "ms" | "s" ;
```

Canonical examples:

```vj
delay 250ms
timer 5s
```

The unit is mandatory. Whitespace between the integer and the unit is not
accepted. `5s` normalizes to `5000` milliseconds in the AST and Workflow IR;
the original source span remains available for diagnostics and tooling.

`timer` is not a library call and must not be confused with the ordinary VJ
`std.task.timer(delayMs)` API. Inside a workflow body, the contextual parser
owns the control spelling. Outside a workflow production, `timer` remains an
ordinary identifier subject to normal VJ name resolution.

## 3. `delay` and `timer` semantics

Both controls suspend the current workflow scope and resume it once. They are
not busy waits and do not consume a worker while pending.

| Control | Language meaning | Runtime identity | External timer handle |
| --- | --- | --- | --- |
| `delay D` | Relative execution pause for `D` milliseconds | `DELAY` suspension operation | No user-visible handle |
| `timer D` | Explicit durable one-shot timer for `D` milliseconds | `TIMER` suspension operation | Runtime/audit-visible stable timer identity |

For the current syntax, both controls resume the immediately owning workflow
scope. The distinction is intentional: `delay` expresses an inline pause,
while `timer` expresses a durable timer registration that is observable by the
runtime, audit stream, and future event-gateway contracts. Neither form
continues execution immediately, and neither form creates a detached child
workflow.

The current contract does not provide a source-level timer variable,
`cancel timer <name>` syntax, or a timer callback block. Named timer handles,
timer fan-out, and event-gateway selection are separate future contracts and
must not be invented by lowering `timer D`.

## 4. Duration normalization and rejection

The parser/semantic owner must normalize the duration before Workflow IR
publication:

1. The integer must be strictly positive; `0ms`, `0s`, and negative values are
   rejected.
2. The normalized value is an unsigned millisecond count in `1..UINT64_MAX`.
3. `s` multiplies by `1000` using checked arithmetic. Overflow is rejected
   before IR publication.
4. Decimal, floating-point, arithmetic, interpolated, variable, and function
   expressions are rejected. A duration is a literal, not a runtime value.
5. Unsupported units (`us`, `ns`, `m`, `h`, and arbitrary suffixes), a missing
   unit, separated integer/unit tokens, and a bare control head are rejected
   with an owning workflow diagnostic.

The same normalized duration must be present in AST metadata, Workflow IR,
formatter output, native metadata, and VM/native runtime scheduling. No layer
may reinterpret the source unit independently.

## 5. Scope and nesting

`delay` and `timer` are legal only as statements in a workflow-owned body.
They may appear in the current workflow body and in a child body owned by an
accepted workflow control, including `parallel`, `race`, `join`, `foreach`,
`parallelFor`, `retry`, `timeout`, and `try` scopes.

They are rejected in:

- top-level VJ code and ordinary non-workflow function bodies;
- expressions, Activity arguments, conditions, or type declarations;
- `once` bodies, whose current contract is explicitly non-suspending;
- compensation bodies, until compensation suspension ownership is accepted;
- parser recovery output or a helper-call compatibility path.

Every accepted occurrence has one lexical operation identity and one owning
scope. A child suspension belongs to that child scope, not to the nearest
parent merely because the parent is also suspended.

## 6. Stable identity

The compiler derives identities from source and IR structure, never from wall
clock, process address, thread ID, or execution order alone:

```text
operation_id  = stable workflow operation identity
suspension_id = H(workflow identity, operation_id, lexical suspension ordinal)
timer_id      = H(workflow identity, suspension_id, control kind)
```

`H` is the existing canonical, versioned identity/hash contract. The exact
serialized fields and hash version belong to the contextual-control IR ABI
implementation, but the following invariants are already frozen:

- the same source/IR identity produces the same IDs after process restart;
- two lexical suspension occurrences cannot silently share an ID;
- changing the source anchor or control kind changes the identity;
- IDs are available in diagnostics, IR metadata, persistence rows, audit
  records, and native operation metadata;
- a recovered timer must match instance, generation, operation, suspension,
  and timer identity before it can resume a scope.

The timer registration seam receives the allocated suspension ID in the same
call that schedules the timer. This prevents an adapter from registering a
timer with one identity and persisting a different pending suspension.

## 7. Clock and due time

The authoritative durable clock is UTC Unix time in milliseconds. When a
suspension is entered, the runtime computes a checked due time:

```text
due_unix_ms = now_unix_ms + normalized_duration_ms
```

The due time is persisted before the workflow is reported as suspended. On
restart, the persisted due time is reused; the duration is never restarted
from zero. A monotonic clock may be used as an in-process optimization, but it
cannot replace the persisted UTC due time or change the externally observable
resume point.

Clock overflow, an invalid clock sample, or an unavailable durable clock
rejects scheduling and fails the workflow operation closed. Clock changes may
make a timer fire earlier or later according to the persisted UTC comparison;
they must not create a second timer or rewrite the original due time.

## 8. Persistence and resume protocol

Entering either control is one durable transaction consisting of:

1. validate the current instance generation and owning scope;
2. save the suspended Workflow IR/runtime snapshot;
3. upsert one timer row containing instance ID, timer ID, due time, operation
   ID, and suspension ID;
4. append the timer-scheduled audit record; and
5. commit the transaction before returning suspended status.

A timer worker claims only a due row whose instance is not terminal and whose
claim lease is absent or expired. The claim contains a lease token. Resume is
accepted only when the claim, instance, generation, operation, suspension, and
timer identities all match. Successful resume and timer-row/claim cleanup are
committed atomically with the next runtime transition.

Closing and reopening SQLite must preserve the row and due time. A recovery
worker must be able to claim and resume the same suspension without re-running
the preceding external effect.

## 9. Duplicate, stale, and late delivery

- A duplicate delivery with an already-consumed claim is a no-op and must not
  re-run the workflow statement or any preceding Activity.
- A stale generation, wrong scope, wrong operation, wrong suspension, or wrong
  timer ID is rejected as stale and must not mutate workflow state.
- An expired worker lease may be reclaimed once; two valid workers must never
  resume the same timer concurrently.
- A timer delivered after normal completion, timeout, or cancellation is
  discarded after claim validation and produces no user-visible transition.
- Rejection and discard are auditable, but they are not a second workflow
  failure and do not invoke compensation implicitly.

## 10. Cancellation and cleanup

Cancellation of the owning scope performs cleanup before publishing the
terminal/cancelled transition:

1. invalidate the current generation/claim;
2. delete pending timer claims for the scope;
3. delete pending timer rows owned by the scope;
4. append the cancellation/cleanup audit records; and
5. commit the terminal transition.

Parent-scope cancellation propagates to child-owned `delay`/`timer`
suspensions in source child order. A late timer cannot resurrect a cancelled
scope. Normal completion also removes pending timer state; timer cleanup is
not deferred to process shutdown.

## 11. Required rejection cases

The WF-POSTGA-010 implementation must add owning parser/semantic/lowering
fixtures for at least:

| Source shape | Required result |
| --- | --- |
| `delay 0ms` | reject positive-duration rule |
| `timer -1s` | reject signed/negative literal |
| `delay 1` | reject missing unit |
| `timer 1m` | reject unsupported unit |
| `delay 1.5s` | reject non-integer literal |
| `timer waitDuration` | reject runtime expression |
| top-level `delay 1s` | reject workflow scope rule |
| `once ...: delay 1s` | reject non-suspending `once` body |
| `compensate: timer 1s` | reject deferred compensation contract |
| `std.task.timer(1)` in a workflow | ordinary VJ call; never reinterpret as `TIMER` |

## 12. Closure evidence for WF-POSTGA-008

This document closes the contract cell only. It does not claim parser, AST,
IR, runtime, formatter, LSP, VM, native, or platform implementation.

The implementation owner sequence is:

1. `WF-POSTGA-010`: add AST/IR/runtime ownership and the durable protocol;
2. `WF-POSTGA-011`: add formatter/LSP/source fixture and VM/native parity;
3. Linux/macOS gates: verify the same identity, due-time, recovery, duplicate,
   stale, and cancellation results.

Until those cells close, `delay` and `timer` remain planned contextual heads
and must not be accepted by the parser or compiler.
