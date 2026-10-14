# VJ Native Continuation Frame Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-16

Status: Active implementation contract. The existing native fiber remains an
interim execution mechanism and does not satisfy this contract by itself.

## Purpose

Native async execution must preserve the same logical continuation model as
the VM execution path. Suspension must store an owner-controlled heap record,
not make the native call stack the only copy of live program state. This is
the prerequisite for reducing per-request stack allocation, making startup
state serializable, and allowing a continuation to resume after a worker or
transport completion without re-entering an arbitrary native stack.

## Reference boundary

The design is informed by the Node.js v26.8.2 release and its bundled V8
14.6.202.34 source. The relevant source boundaries are:

- [V8 interpreter](https://github.com/nodejs/node/tree/v26.8.2/deps/v8/src/interpreter)
  for bytecode-owned initial execution and resumable entry points.
- [V8 optimizing compile dispatcher](https://github.com/nodejs/node/tree/v26.8.2/deps/v8/src/compiler-dispatcher)
  for immutable compilation input and owner-controlled publication.
- [V8 snapshot subsystem](https://github.com/nodejs/node/tree/v26.8.2/deps/v8/src/snapshot)
  for separating relocatable execution state from process addresses.

VJ adopts these ownership boundaries, not V8's JavaScript object layout,
garbage collector implementation, or embedder ABI.

## Logical frame

Every suspended async activation is represented by one
`VjContinuationFrame`-equivalent record owned by the VM or native task owner.
The record must contain:

1. owner identity: VM, realm, task, and response-sink ownership;
2. continuation identity: function identity, module identity, bytecode resume
   offset, and frame index;
3. resume state: pending, fulfilled, rejected, cancelled, or closed;
4. owned values: only values retained by the continuation's ownership table;
5. representation metadata: tagged/scalar slot bitmap and recovery metadata;
6. borrowed-value policy: borrowed Request/Response views are invalid across
   suspension unless reconstructed from the owner frame at resume time;
7. cancellation and deadline state;
8. publication generations for the awaited future, route plan, runtime ABI,
   and continuation code cache.

The native machine stack may be used while executing a frame, but it is an
execution cache. It must not be the authority for any field above.

## State transitions

```text
Created -> Running -> Suspended -> Queued -> Running -> Settled
                              \-> Cancelled
Running -> Failed
Suspended -> Failed
Settled/Failed/Cancelled -> Closed
```

Only the owner may transition `Suspended` to `Queued` and `Queued` to
`Running`. Worker and libuv callbacks may publish completion and wake the
owner, but may not inspect or mutate VJ frame slots, Request/Response state,
or the VM heap.

## ABI rules

- A suspension point publishes a complete frame record before returning to the
  owner loop.
- A resume entry receives the frame record and an explicit settlement result;
  it does not recover locals from a stale C stack.
- A continuation code entry is accepted only when function, module, runtime
  ABI, dependency generation, resume offset, slot bitmap, and CPU target all
  match.
- A failed guard or stale entry returns to the baseline/VM resume entry with
  no duplicated external side effect.
- Response ownership is attached to the frame record and is installed only
  during the owner turn that executes the resume entry.
- Closing a frame releases each owned value exactly once and never releases a
  borrowed view.

## Migration sequence

1. Add the native frame record and lifecycle counters beside the current task
   record; assert that every suspension has an explicit owner and resume PC.
2. Move await result, error, cancellation, response sink, and representation
   state out of `VjNativeTaskFiber` into the frame record.
3. Introduce a stackless resume entry for async bodies whose generated code
   has a valid continuation map.
4. Keep the fiber path only for unsupported native bodies, with an explicit
   diagnostic reason and no silent fallback for supported bodies.
5. Remove fiber allocation from the supported path and measure allocations,
   live continuation bytes, resume latency, and request p95.
6. Verify VM/native parity for fulfilled, rejected, cancelled, aborted, timed
   out, allocation-failure, and shutdown-pending cases.

## First compiler slice: single-await native body

Before this stackless slice lands, no-await async bodies may use the existing
direct-drive fast path. This is only an activation classification optimization:
the compiler records actual await boundaries separately from async identity,
and the runtime keeps the fiber path for every body that can suspend. It does
not make a body with an await stackless, and it does not change the contract
below.

The first stackless implementation is intentionally a compiler contract, not
a runtime heuristic. It covers a native-lowered async body with exactly one
`await` boundary, no loop backedge crossing that boundary, and no borrowed
value or exception handler whose lifetime crosses suspension. The compiler
must reject the contract for all other bodies until their state maps exist;
the runtime must report the rejection reason and use the existing fiber only
for that explicitly unsupported body.

The generated body has two stable entries:

1. `start(frame, arguments)`: allocates or receives the heap frame, sets
   `state = 0`, executes the prefix, and either completes or stores the
   awaited future and returns `SUSPENDED`.
2. `resume(frame, settlement)`: accepts only `state = 1`, writes the resolved
   value or rejection into the designated slot, sets the state to `CLOSED` on
   completion, and executes the suffix exactly once.

The frame layout is compiler-described and runtime-owned:

```text
header: owner, function identity, module generation, state, flags
await: future, subscription, settlement kind, cancellation/deadline
slots: live tagged values at the suspend boundary
response: owner token and response-sink capability
guards: resume PC, slot-map identity, runtime ABI, CPU target
```

`await` lowering must branch to the suspend return instead of calling a
blocking wait or relying on a native stack. Promise settlement queues the
frame on its original owner, and the owner invokes `resume` from the normal
microtask checkpoint. The response sink is installed only around `start` or
`resume`; no worker callback may invoke either entry.

The first implementation slice is accepted only when a compiler-generated
fixture proves: one immediate fulfilled await, one genuinely pending await,
rejection, cancellation, and stale-resume rejection; zero calls to
`native_task_fiber_create`; exactly one heap frame per in-flight activation;
VM/native result parity; and no change to the ordinary synchronous ABI. This
slice is a bridge to the full multi-await lowering, not permission to treat a
fiber pool or a forced blocking wait as stackless execution.

## Acceptance evidence

This contract is not complete until a real VJBlog async database route proves:

- zero native stack allocation for the supported continuation path;
- correct response and error publication after worker completion;
- no late response after client abort;
- no cross-owner heap or response mutation;
- stable memory under concurrency `1/4/16/64`;
- no regression in synchronous native handler throughput; and
- a paired Node comparison with cold startup, prepared startup, and warm
  execution reported separately.

The current fiber implementation is therefore recorded as an interim
compatibility state, while the heap-owned continuation frame is the target
state.

## Implemented compiler slice: stackless single-await entry

The first compiler slice is now present for a deliberately narrow candidate:
one await boundary, one linear IR block, no captures, and no control-flow edge
crossing the boundary. The generated native body has a start/resume dispatcher
and uses a heap-owned task continuation record to park the future and queue
owner-thread recovery. The continuation also owns expandable word slots so the
lowering has a stable home for compiler-generated activation storage.
Slot stores now publish the value through the native async ownership registry,
so managed values held by an admitted slot remain rooted until the continuation
is destroyed or the slot is overwritten.

The existing fiber path remains the required fallback for multiple awaits,
branches, loops, exception handlers, and other activation state that is not
represented by a verified continuation map. The current stackless admission
is still an experimental boundary: the ownership registry protects slot
values, but a complete compiler-emitted precise slot map and multi-state resume
map are still required for the GA contract.

The semantic lowering now evaluates an awaited call before entering the await
boundary and passes its result to `awaitValue`, matching V8's call-then-Await
ordering. The generated native metadata carries a separate stackless bit;
async identity alone does not admit the path. Slot writes now publish managed
values through the native async ownership registry, and the managed-slot
fixture covers a string surviving a pending await. The rejection fixture also
proves that a synchronously rejected stackless await publishes the rejection
to the outer Promise and runs a later rejection handler through the owner
microtask queue. This slice is not the full acceptance gate above: settled
Promise ordering across all resume states, forced-GC evidence, cancellation,
reload, and the VJBlog database route still require dedicated continuation-frame
work and evidence.

## Implemented compiler slice: linear multi-await resume states

The stackless compiler path now supports multiple sequential await boundaries
in one linear basic block. Each boundary receives a stable resume-state number;
the heap continuation stores that number before parking, and the next native
entry dispatches directly to the corresponding resume block. The resumed value
is merged with the initial settled value at that block, so a later await does
not reuse the previous await's state or require a native fiber stack.

This is deliberately narrower than general V8 generator lowering. The current
admission rule still rejects branches, loops, exception handlers, and values
that are not represented by verified continuation slots. Those shapes must
gain a complete compiler-emitted frame-state and deoptimization map before
they can use the stackless path. The multi-await fixture proves two pending
timer boundaries and a managed local surviving both boundaries; it does not
yet prove cancellation, forced-GC relocation, reload, or database-response
ownership.
