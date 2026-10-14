# VJ Workflow `awaitEvent` Contextual-Control Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Owner:** `WF-POSTGA-009`  
**Status:** Accepted contract; implementation is owned by `WF-POSTGA-010`  
**Date:** 2026-08-16  
**Authority:** `docs/design/vj-workflow-language-grammar-specification-2026-08-07.md`

## 1. Purpose

This document freezes the native VJ workflow contract for waiting on one
external event. It covers the event selector, default correlation, timeout,
durable subscription identity, delivery claims, duplicate/stale handling,
cancellation, and replay.

`awaitEvent` is a language-level suspension. It is not a call to an event
library and must never be recognized through a helper-call or member-name
pattern. The parser and semantic phase own the source construct; the C++20
runtime owns subscription storage, delivery claims, leases, and cleanup.

## 2. Canonical source syntax

The accepted source shape is:

```ebnf
AwaitEventStmt = "awaitEvent" EventSelector TimeoutClause? ;
EventSelector = StringLiteral | QualifiedName ;
TimeoutClause = "timeout" Duration ;
```

Canonical examples:

```vj
awaitEvent "order.approved"
awaitEvent "order.approved" timeout 5s
awaitEvent payments.orderApproved timeout 30s
```

The selector must resolve to one non-empty canonical event key before
Workflow IR publication:

- a string literal is used as-is after UTF-8 validation and canonicalization;
- a qualified name must resolve to a declared static string event key;
- arbitrary expressions, function calls, concatenation, interpolation,
  variables, object values, and runtime-computed selectors are rejected;
- the selector is not an event payload, a user callback, or a subscription
  handle.

The optional timeout uses the `Duration` contract frozen by
[`vj-workflow-delay-timer-contextual-control-contract-2026-08-16.md`](vj-workflow-delay-timer-contextual-control-contract-2026-08-16.md).
Without a timeout, the subscription remains pending until a matching event or
scope cancellation. `awaitEvent` remains a contextual head outside ordinary
workflow productions and does not reserve a global VJ identifier.

## 3. Correlation and event identity

The default correlation key is the durable workflow instance ID. An incoming
event must match both:

```text
event_key      = canonical selector key
correlation    = workflow instance ID
```

This first contract intentionally does not expose arbitrary source-level
correlation expressions. Tenant, business-key, authorization, and broadcast
correlation clauses are separate event-platform contracts; they must not be
smuggled into `EventSelector`.

The compiler records the following stable values in Workflow IR/native
metadata:

```text
operation_id          = source/IR operation identity
subscription_id       = H(workflow identity, operation_id, lexical ordinal)
event_key             = canonical UTF-8 selector bytes
correlation_namespace = workflow instance
```

The identity is independent of process address, worker identity, wall clock,
delivery order, and event payload contents. A recovered subscription must
reuse the persisted `subscription_id`; it must not receive a new identity on
restart.

The runtime registration seam receives the persisted suspension ID directly.
The durable store keys the subscription and claim by the exact tuple
`(instance_id, event_key, operation_id, suspension_id)`; an adapter must not
derive a new ID from a process-local callback or worker address.

## 4. Timeout race

When a timeout is present, the implementation owns one composite suspension:
the event subscription and its timer share the same operation, suspension, and
generation identity. The timeout does not become an unrelated sequential
`delay` after the event subscription.

The first valid transition wins:

1. a matching event delivery resumes the workflow with event payload metadata;
2. a due timeout resumes the workflow through the timeout path; or
3. cancellation terminates the owning scope.

The state store performs the winner transition with a generation compare-and-
swap. If event and timeout are both eligible, the first transaction that
commits the generation transition wins. The losing delivery is stale, is
audited, and cannot execute workflow code. No implementation may use host
thread scheduling order as an undocumented tie-breaker.

## 5. Persistence protocol

Entering `awaitEvent` is committed as one durable transition:

1. validate instance generation and owning scope;
2. canonicalize and persist the event key and correlation namespace;
3. persist subscription identity and pending suspension identity;
4. if a timeout exists, persist its due UTC Unix millisecond value;
5. append the subscription/timer scheduled audit record; and
6. commit before reporting the workflow as suspended.

The required persistence owner is an event-subscription record containing at
least instance ID, subscription ID, operation ID, suspension ID, event key,
correlation namespace/key, generation, and optional timeout timer identity.
Delivery claims must carry a lease token and the external delivery ID.

SQLite close/reopen must preserve the subscription, event key, due time, and
generation. Recovery must resume the same suspension without re-running the
preceding Activity or creating a second subscription.

## 6. Delivery and deduplication

An external event delivery must contain a non-empty stable delivery ID. A
delivery is eligible only when its event key, correlation, subscription,
operation, suspension, and generation all match the pending record.

- The first committed delivery for an eligible subscription is accepted.
- A repeated delivery ID is a no-op and must not rerun workflow code.
- A different delivery ID after the subscription is consumed is stale and
  must not mutate the workflow.
- A wrong event key, correlation, generation, operation, or suspension ID is
  rejected before payload decoding or user-code execution.
- A malformed or unauthorized event fails closed and is auditable; it does not
  implicitly cancel or advance the workflow.
- The accepted event payload is copied/validated according to the existing
  workflow value contract before the next operation is resumed.

The event claim, subscription deletion, optional timer deletion, payload
recording, and generation transition commit atomically. A crashed worker can
be reclaimed only after its lease expires, and reclamation must preserve the
same delivery deduplication rules.

## 7. Cancellation and cleanup

Cancellation of the owning scope invalidates the current generation and then
removes the event subscription and any associated timeout claim/timer in the
same durable cleanup boundary. Parent-scope cancellation reaches child-owned
subscriptions in source child order.

Normal event completion and timeout completion perform the same cleanup before
publishing the next runtime transition. A late event or timeout cannot
resurrect a completed, timed-out, or cancelled scope. No event handler or
compensation action is inferred from a late delivery.

## 8. Scope and invalid use

`awaitEvent` is legal only in workflow-owned executable bodies and may be
nested in accepted child scopes. It is rejected in:

- top-level VJ code and ordinary non-workflow functions;
- expressions, Activity arguments, conditions, and type declarations;
- `once` bodies, whose current contract is non-suspending;
- compensation bodies until compensation suspension ownership is accepted;
- a helper-call compatibility path;
- an empty selector, dynamic selector, or invalid timeout.

The event subscription belongs to the lexical owning scope. A child event
cannot resume its parent or a sibling merely because they share an instance.

## 9. Required rejection and replay cases

`WF-POSTGA-010`/`011` must add focused owners for at least:

| Source or delivery case | Required result |
| --- | --- |
| `awaitEvent ""` | reject empty selector |
| `awaitEvent eventName()` | reject runtime selector call |
| `awaitEvent "order" timeout 0ms` | reject non-positive timeout |
| `awaitEvent "order" timeout 1m` | reject unsupported duration unit |
| top-level `awaitEvent "order"` | reject workflow scope rule |
| wrong event key/correlation | stale, no workflow transition |
| duplicate delivery ID | idempotent no-op |
| stale generation | reject before payload execution |
| close/reopen before delivery | same subscription and suspension resume |
| event and timeout both due | one generation winner; loser stale |
| cancellation followed by event | cleanup wins; event cannot resurrect |

## 10. Closure evidence for WF-POSTGA-009

This document closes the contract cell only. It does not claim parser, AST,
IR, event-store, VM/native, formatter, LSP, or platform implementation. Those
are owned by the ordered `WF-POSTGA-010` and `WF-POSTGA-011` cells.
