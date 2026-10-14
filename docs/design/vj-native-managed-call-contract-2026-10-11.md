# Native-to-Managed Call Contract

Status: design contract for the next execution-boundary change. This document
does not claim that the direct-call transition is implemented.

## Problem

The native baseline currently stops at an ordinary `CALL_DIRECT`. The scheduler
then installs a child frame, runs it, retires it, and resumes the caller. The
same native function is entered again for the caller's next quantum. Profiles
show this boundary is a material cost: the leading direct targets are
`pathMatches`, `jsonField`, `integer`, `countFrom`, and `stringField`.

The native frame cannot solve this by retaining a pointer to the child frame or
by calling the child interpreter directly. `ComponentValueAccess` borrows the
current frame storage, and collection, failure, cancellation, and scheduler
reentrancy are owned by the job and scheduler layers. The previous direct-call
ABI experiment was removed after intermittent HTTP 500 responses because it
did not establish those ownership rules.

## Contract

### Boundary ownership

1. Native code may request a managed call, but it never owns a child frame,
   scheduler slot, task, root lease, or `ComponentValueAccess` after the native
   turn returns.
2. The scheduler remains the sole creator, queue owner, resumer, canceller, and
   retiree of child frames.
3. A call request contains only checked identities and immutable indices:
   caller frame handle, direct-site index, target function index, argument
   value indices, receiver index, result shape, and call kind. Raw storage
   pointers and borrowed references are not part of the request.
4. The request is accepted only when the caller is the deepest running frame,
   its cursor is at the exact admitted call site, and the checked package,
   reference owner, shape owner, and scheduler owner all match.

### Caller state transition

The native turn publishes a single pending `ManagedCall` boundary containing the
request identity. The caller changes from `Running` to `Calling` only inside the
scheduler after validation. The scheduler then:

1. allocates and initializes the child frame;
2. transfers arguments through typed `ComponentTransfer` entries;
3. installs closure captures through the environment owner when required;
4. records the parent edge and monotonically increasing call epoch;
5. queues or coalesces the child according to the normal scheduler policy.

The caller instruction is not advanced until the child has produced a checked
`Return`. `finish_call` remains the only operation that validates the returned
shape, initialized bit, receiver transfer, child retirement, and caller resume.

### Root and collection rules

The native invocation owns a collection lease for the duration of its borrowed
storage access. A managed-call request is copied out before that lease ends.
The scheduler may collect only after the native frame and its
`ComponentValueAccess` have returned. Child preparation must freeze the caller's
root source and publish all transferred references through the reference owner;
it must not retain a pointer into the caller's borrowed words.

Allocating targets are initially rejected by the native request path. They may
be admitted only after child preparation has a scheduler-owned root lease and a
collection-safe allocation protocol. Nonallocating, synchronous targets are
the first implementation scope.

### Async and effect separation

Synchronous managed calls and asynchronous calls are different contracts.
`CALL_DIRECT` to an asynchronous target continues through task publication,
continuation registration, cancellation, and shutdown handling. A native
managed-call request must not turn an async call or host effect into a
synchronous child frame. Native host operations that can suspend remain an
explicit `Effect` handoff.

### Failure and cancellation

Every rejected request leaves the caller in a failed state through the existing
settlement path and carries a diagnostic owned by the scheduler. Partial child
construction must retire its storage and release its root lease before failure
returns. Cancellation marks the parent edge failed, retires descendants, and
cannot resume the caller. Shutdown rejects new requests, drains owned slots,
and waits for no native callback or borrowed access to remain.

## Tier and package invariants

The request is valid only for the checked program that produced the native
code. Function, direct-site, signature, result-shape, value-layout, reference
owner, and scheduler identities are authenticated at the boundary. Promotion,
deoptimization, and fallback invalidate the native request capability rather
than silently reinterpreting it against another package.

The typed-slot interpreter remains the semantic authority. Native, JIT, trace,
and AOT tiers may issue the same request format and must return to the same
scheduler and `finish_call` rules. No tier receives a private child-frame ABI.

## Implementation sequence

1. Add an internal typed request/status record and validation helpers without
   changing execution behavior.
2. Add focused tests for identity rejection, argument transfer, result shape,
   root freezing, cancellation, and shutdown. Keep the current scheduler path
   as the oracle.
3. Admit only proven nonallocating synchronous direct targets and route them
   through the scheduler-owned request. Repeat the real HTTP correctness gate
   before measuring performance.
4. Extend admission to allocating targets only after collection and root
   behavior is proven. Async calls and host effects remain on their explicit
   paths until their contracts are separately implemented.
5. Attribute native re-entry and child-frame work again. A throughput result is
   valid only when status, body, headers, side effects, and shutdown all pass.

## Acceptance

The change is accepted only if repeated ordinary product requests have no
incorrect body or headers, no intermittent 500 responses, no leaked child
frames or root leases, and deterministic cancellation and shutdown. The design
does not authorize a new Node.js comparison until that correctness gate passes.

## Safe first step implemented

The native executor now recognizes a checked `CALL_DIRECT` handoff and emits
the existing scheduler `ManagedCall` or `Effect` boundary immediately. This
removes the redundant interpreter replay of the call instruction without
introducing a child-frame ABI or changing ownership. The full guarded test
gate passes after the change. Typed request transport for direct child
construction now carries the authenticated checked direct-site and target
indices through the same boundary. The scheduler validates those identities
before resolving the call site; child construction remains a separate,
scheduler-owned step. The ownership audit also rejects native indirect
callables from language-child preparation and retires scheduler slots after
failed result or producer completion, so malformed requests cannot leave a
borrowed or live slot behind.
