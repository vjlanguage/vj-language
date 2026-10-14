# VJ Workflow Join-Policy Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted post-GA language contract for `WF-POSTGA-004`
**Date:** 2026-08-16
**Owner:** VJ workflow grammar, IR, and structured runtime

## 1. Scope

This contract adds one alternative join policy and completes the durable
contract for the existing first-success race:

```vj
join any:
    primary
    fallback

race firstSuccess:
    primary
    fallback
```

The existing `parallel:` and `join all:` wait-all behavior is unchanged.
Threshold joins (`join Integer of Integer:`) and discriminator joins are not
accepted by this contract and must continue to be rejected before Workflow IR
publication.

## 2. Policy meanings

| Source form | Policy | Completion | Losers |
| --- | --- | --- | --- |
| `parallel:` | `WAIT_ALL` | all children terminal; aggregate failure if any failed | no implicit cancellation |
| `join all:` | `WAIT_ALL` | same as `parallel:` | no implicit cancellation |
| `race firstSuccess:` | `FIRST_SUCCESS` | first successful child wins; all-failed is failure | unfinished children receive cancellation |
| `join any:` | `FIRST_TERMINAL` | first terminal child determines parent result | unfinished children receive cancellation |

Every policy records its explicit enum in Workflow IR. No policy is inferred
from a member call, child count, completion timing, or host callback.

## 3. Deterministic completion

1. Direct children are assigned source-order indices and stable operation IDs.
2. A terminal transition is linearized by the structured runtime.
3. If multiple child transitions are observed in one scheduler turn, the lowest
   source-order child wins.
4. `FIRST_SUCCESS` ignores failures while another child remains eligible. If
   all children fail, the lowest source-order failure is reported.
5. `FIRST_TERMINAL` accepts the first success or failure. A successful winner
   completes the parent successfully; a failed winner fails the parent with
   that child's failure identity.
6. A child that becomes terminal after a winner is selected is a late child. It
   cannot replace the winner, publish later workflow work, or change the parent
   result.

## 4. Cancellation and external effects

At winner selection, the runtime emits one scoped cancellation request for each
unfinished loser. The request contains the policy operation ID, child index,
winner index, and durable execution identity.

A host effect that cannot be cancelled may finish its current external call,
but its late result is discarded at the workflow boundary. It cannot execute a
new child operation or mutate a selected result. Such an effect still requires
the existing idempotency/compensation contract.

Wait-all never implicitly cancels siblings. Cancellation caused by an explicit
`cancel` statement, timeout, or parent-scope cancellation remains distinct from
policy cancellation in the audit record.

## 5. Suspension and durable replay

`FIRST_SUCCESS` and `FIRST_TERMINAL` may contain suspended children. The
serialized scope must include:

- policy enum and version;
- parent operation ID and child source-order indices;
- each child terminal/pending/cancelled state;
- winner index, if selected;
- pending suspension durable identities;
- emitted cancellation requests and late-child markers.

Restore must not register a pending wait or event twice. It resumes the pending
child through its durable identity, preserves completed child effects, and
replays the same winner/cancellation decision. A restored winner never permits
a late child to replace it.

## 6. Invalid source

The following remain rejected before IR publication:

- `join any` or `race firstSuccess` with fewer than two direct children;
- `join Integer of Integer` and `join discriminate`;
- malformed or unknown policy names;
- a policy block containing a non-workflow statement;
- ambiguous policy syntax without the required colon and layout block;
- a result or mutation that crosses a child boundary without an explicit
  policy-owned result contract.

Diagnostics must identify the policy header or offending child source span.

## 7. Required implementation evidence

`WF-POSTGA-004` is closed by this contract. Implementation cells must still
prove:

```text
AST policy enum and source span
Workflow IR policy and winner/cancellation metadata
semantic rejection of unsupported modes
VM/native deterministic transition parity
durable snapshot/restore parity
formatter and native vjls parity
macOS arm64 and Linux arm64 evidence
```
