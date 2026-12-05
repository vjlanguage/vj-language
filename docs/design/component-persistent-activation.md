# Persistent Request Activation

Status: Historical design checkpoint, first recorded 2026-10-14. The handoff
counts below describe that measured sequence, not the current baseline. Current
owners are [ComponentJobFrames](../../engine/cpp/include/vj/component_job_frames.hpp)
and [ComponentJobScheduler](../../engine/cpp/include/vj/component_job_scheduler.hpp).

## Problem

The checked artifact boundary is now effective for ordinary `vj run`: the package path loads a frozen program image instead of rebuilding the source graph. It improves startup, but it does not solve sustained execution. The current component profile records 66,570 native runs and 66,570 native handoffs for 1,000 sequential requests. The same request graph repeatedly crosses native code, checked frames, and the scheduler. This is the dominant architectural cost currently supported by evidence.

## Design direction

The current `ComponentJobFrames::frames_` deque is already a partial call stack,
but it is still driven by repeated native-to-scheduler boundaries. Promote that
storage to a persistent request activation as the unit of execution. An
activation owns:

- the authenticated checked image identity;
- a contiguous logical call stack for direct language calls;
- the typed value storage and GC root set for that stack;
- one resumable program cursor;
- pending host operations and their completion slots.

A direct synchronous call extends the activation call stack. It does not create a scheduler job or rediscover a managed-call boundary. Native code and the checked fallback use the same cursor and frame records.

The scheduler owns activations, not every language-level call. It dequeues an
activation, runs a compiled continuation segment, and receives a suspension
record only for an explicit asynchronous operation, an allocation/collection
point, an effect that cannot be completed inline, or a fairness budget boundary.
Host completion resumes the saved activation directly. A checked helper used
for a native operation must resume the same activation; it must not force a
return to the outer scheduler merely because the native emitter lacks a local
instruction implementation.

## Required invariants

1. A published activation references exactly one immutable checked image identity.
2. A value is published to the GC root map before any operation that may allocate, suspend, or invoke host code.
3. A suspension record contains the activation, cursor, live root map, and host token; it is sufficient to resume without rebuilding call metadata.
4. Native and checked execution advance the same cursor and cannot both commit the same instruction.
5. Direct synchronous calls cannot enqueue child scheduler jobs.
6. Package loading, image authentication, and dependency resolution occur once per process or image load, never once per request.

## Migration order

1. Add an activation object and move the existing deepest frame cursor/root ownership into it without changing language semantics.
2. Route synchronous direct calls and nonallocating checked helpers through the activation stack; retain the current scheduler only for genuine suspension records.
3. Make native and checked continuations consume and produce the activation cursor directly, without re-entering the outer pump for each unsupported native opcode.
4. Convert host completion and async fusion to resume the activation in place.
5. Remove the old per-call managed boundary after correctness and representative workload gates pass.

## Acceptance evidence

The change is successful only if the same ordinary package-path workload passes response equivalence and shows a material reduction in native handoffs and scheduler turns per request. Startup, throughput, p95 latency, CPU per validated response, and memory remain separate gates against the Node.js baseline. No benchmark result is accepted from a special prepared path.

The first implementation slice keeps admitted global-slot transfers inside the
activation through a typed module-state helper. It reduced profiled native
handoffs from 66,570 to 65,916 on the 1,000-request workload and removed all
654 opcode-16 handoffs. The result is a verified boundary reduction, not yet a
material product-level throughput improvement; the remaining operation classes
must be migrated under the same contract.

The next slice applies the same rule to bounded array allocation. Array build,
update, and append operations stay in the native activation when the typed heap
has enough capacity; capacity exhaustion is an ordinary GC safepoint. This
reduced handoffs from 65,916 to 50,085 and removed all 15,831 opcode-24
handoffs on the same workload. It is a measurable execution improvement, but
the Node parity gates remain open until a fresh paired comparison is completed.

The following slice emits explicit native `Return` and `Await` exits for terminal
blocks. It reduced cause-level handoffs from 50,085 to 5,285 and eliminated
44,800 terminator handoffs. This confirms that the previous opcode histogram
contained cursor labels, not only operation causes. The remaining causes are
1,990 ordinary operation handoffs and 3,295 asynchronous direct-call handoffs.

The cause-level result narrows the next architectural boundary: indirect-call
admission and asynchronous direct-call suspension. Both must preserve the same
activation and authenticated target contract; they cannot be removed by
changing the opcode histogram or by adding a benchmark-specific fast path.
