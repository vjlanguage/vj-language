# Workflow Executor Protocol v1

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Boundary

`vj-executor` is the execution-side protocol participant. It never directly
changes workflow state: the orchestrator remains the single writer for task
leases, completions, and instance transitions.

## Versioning

Every message has an exact `protocolVersion`, `type`, and non-zero
`requestId`. Version 1 rejects a peer with any other protocol version. The
hello message also requires the exact Workflow IR ABI version; an executor
cannot silently run a different IR contract.

## Message types

| Message | Required identity | Purpose |
| --- | --- | --- |
| `HELLO` | executor ID, Workflow IR ABI | Capability/session handshake |
| `TASK_LEASE_CLAIM` | executor ID, instance ID, task ID, lease token, operation ID | Carries a lease identity to the executor boundary |
| `TASK_COMPLETION` | executor ID, instance ID, task ID, lease token, operation ID | Returns an effect outcome through the command boundary |
| `HEARTBEAT` | executor ID | Renews executor liveness through the orchestrator |

## Non-goals

v1 deliberately does not choose a network transport, perform remote dispatch,
or relax lease fencing. WFP-006 owns mTLS transport, remote/edge dispatch,
authentication, retry delivery, and distributed failure behavior. The v1 ABI
exists so those additions bind to a stable, strictly validated message contract
rather than an ad hoc CLI or database protocol.
