# Managed Results Across Native Call Boundaries

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Decision context

### Evidence update: identity transfer is necessary but insufficient

The first implementation added monotonically increasing identities to returned
roots and transferred the newest root whose value bits matched a native return.
It passed the VM suite and reduced the ordinary 10,000-request post-GC Promise
root census from 16,636 to 6,664. That change is evidence that the matched
result root was one real retention source; it does not establish that the
remaining roots are leaks or that the ownership contract is complete.

An opt-in identity trace was then added to the ordinary default `vj run
app.vj` path. In a 10,000-request populated fixture run at concurrency 16, it
recorded 18,815 native callbacks that returned Promises and created roots.
`_call_fn2_value` commonly created two Promise roots while returning one of
them: 8,812 observed calls created two roots and exactly one matched the return
identity. `_promise_from_async_body` commonly created one Promise root whose
identity differed from the returned Promise: 8,805 observed calls had this
shape. After two forced full collections, 6,664 Promise values remained in the
returned-root table and 6,666 completed Future-result roots remained. The
Future registry showed 13,332 fulfilled records with one reference each and no
pending reactions, subscribers, native-Future bindings, or owned results.

This evidence changes the design question. A native callback can create roots
for nested results, task inputs, task results, and its own return value. A
single matching-result token cannot distinguish short-lived roots from roots
adopted by a Future or another owner. The next implementation must model root
ownership and transfer, not merely root identity. The trace run includes
diagnostics and is not performance evidence. The request run validated all
10,000 response bodies and exited gracefully; artifact selection remains
unverified. The VM suite passed 435/435 after the identity-transfer change.

### Evidence update: completed Future references remain unexplained

The ordinary 10,000-request run was repeated with diagnostics that cross-check
Future payload bits against the VM returned-root table and count Future release
hooks. All 10,000 response bodies passed and the process exited gracefully.
After two full collections, 6,665 Promise values remained in returned roots;
6,666 Future result values were Promise objects. The Future result list had no
duplicate Promise bits. Across all managed Future result values, every value
matched exactly one returned-root entry (13,333 matches and 13,333 distinct
values with a returned root; zero duplicate returned roots per Future result).
This establishes that the Future payload registry and returned-root table
refer to the same root entries by value, though root identity is still needed
to prove that each release consumes its own entry.

All 26,668 owner activations completed, with no live calls, parked Promise
values, deferred releases, pending Promise reactions, settle subscribers, or
native-Future bindings at the stats snapshot. Yet both the Future payload
release callback and the Future owner-release callback ran zero times. At
settlement, task Future reference counts were 2 for 1,452 calls, 3 for 16,659,
4 for 2,859, 5 for 5,690, and 6 for 8. Thus result-root retention is downstream
of completed Future references that have not reached their final release. The
remaining root count can no longer be attributed only to native result
publication. The source of these extra references is not yet established; the
next task is to map each retain site to its owner and matching release across
Promise binding, completion subscription, nested await, and task submission.
These instrumented measurements are lifecycle evidence only and are not
performance claims.

### Evidence update: reference operations are balanced only at the aggregate level

A diagnostic trace was added to Future retain/release operations and exercised
on the same 10,000-request populated workload. The trace captured 503,329
operations: 259,978 retains and 243,351 releases. It observed 26,668
owner-hook Futures. At the end of the run, these Futures had reference counts
of 1 (16,681 Futures), 3 (3,333 Futures), or 4 (6,654 Futures); no traced
owner-hook Future had reached final release. Per-Future examples began at one
reference, rose as high as five, then returned only to one. This confirms that
the owner callback cannot run until outstanding references are released, but
the counts alone do not identify which subsystem owns each remaining reference.

The trace recorded return addresses, but the current ReleaseFast executable
did not yield usable symbols from `atos` or its local symbol table for those
addresses. Therefore no retain/release site is attributed to a particular
Promise, waiter, task, or external caller yet. The next investigation must map
references to explicit owners at the point they are acquired and transferred,
or produce a symbolized diagnostic build with a verified load address. Until
then, treating any observed final count as a leak diagnosis would exceed the
available evidence. This diagnostic run is not valid performance evidence.

The 10,000-request Promise census exposed a mismatch between a narrow ownership
hypothesis and the production execution paths. A regression proves that the
interpreter transfers a re-entrant `vj_vm_call_value` result root when the
native result is pushed through `vj_vm_push`. The ordinary HTTP workload still
retains 16,636 Promise roots after that change, so this interpreter-only change
is not established as the workload fix.

Source inspection shows three native invocation mechanisms:

- The interpreter invokes `VjNativeFn` in `src/vm/interpreter.cpp` and pushes the
  result onto the VM stack.
- The baseline tier invokes `VjNativeFn` in
  `src/vm/baseline_compiler.cpp` and copies the result into baseline slots.
- The mid-tier invokes `VjNativeFn` in `src/vm/mid_tier_compiler.cpp` and returns
  the result to generated code for slot publication.

Each mechanism currently performs its own result publication. The baseline
path's `baseline_push` is a raw slot write. The mid-tier native helper writes
through a `VjValue*`. Neither path expresses whether the native result carries
a returned-value root created by a re-entrant public VM call. This is a stronger
candidate for the unchanged workload census than the interpreter-only path, but
must be confirmed with a tier-specific regression and root-count evidence.

## Reference mechanisms

V8 scopes local handles by C++ call lifetime. A handle created in a local scope
is released with that scope; a result crossing the scope boundary must be
explicitly escaped. This makes the lifetime transfer part of the embedding
contract, rather than an inference from the returned object's bits. See the
[V8 embedding guide](https://v8.dev/docs/embed) and
[V8 handle implementation](https://github.com/v8/v8/blob/main/src/handles/handles.h).

Lua's C API places callback arguments and results on the VM stack. A C function
pushes its results onto that stack and returns the result count; its frame
lifetime is managed by the VM. See the [Lua 5.4 C API stack contract](https://www.lua.org/manual/5.4/manual.html#4.1).

VJ should preserve its stable C ABI and gradual value representation, but adopt
the shared principle: native invocation must have one explicit managed-result
ownership contract, and every execution tier must implement that contract
identically.

## Revised runtime contract

1. Every managed root has one explicit owner identity and lifetime. A root may
   be owned by a host call, a native invocation scope, a VM frame, a task call,
   or a Future result. The value bits are payload, never the owner identity.
2. Re-entrant VM calls made during a native callback create roots in that
   callback's local scope by default. The local scope keeps them alive across
   allocations and collections while native code is using them.
3. A root that escapes the callback must be explicitly adopted by exactly one
   longer-lived owner. The native return value escapes to its receiving VM
   frame; task inputs escape to the task call; a completed task result escapes
   to its Future. Adoption changes the root owner without creating a duplicate
   root.
4. On callback exit, unadopted local roots are released as a scope operation.
   This includes nested VM-call results that were only temporary. Roots adopted
   by tasks or Futures survive until those owners complete or are released.
5. Publication failure leaves the value owned by the active scope until the
   error path unwinds it. Discarded results do not escape and are released with
   the scope.
6. The collector traces roots by owner lifetime. A VM frame, task, or Future
   must not rely on a root that its creating native scope will release.
7. Interpreter, baseline, and mid-tier use one shared native-scope and
   adoption contract. Tiers may differ in how a result slot is published, but
   may not define separate root ownership rules.
8. The public C ABI remains stable unless implementation evidence proves that
   it cannot express the required owner transfer. Internal C++ ownership
   tokens may change without changing the public ABI.

## Root-transfer mechanism

The current returned-root table stores duplicate `VjValue` bits as separate
entries and supports value-based release. That is not enough to distinguish a
root acquired by the active native callback from an older host-owned root for
the same object. Releasing by value at a tier boundary can consume the wrong
owner's entry.

Keep a monotonically increasing root identity, but replace the current
sequence-only interpretation with owner-aware entries. A native invocation
scope records the roots it creates, including roots created by nested re-entrant
VM calls. Nested scopes must be explicit so a child result adopted by its
parent is not also released by the child. A root table entry contains at least
the value, stable root identity, and current owner identity. The root table
supports adoption and release by identity while retaining an efficient value
lookup only where the public API requires it.

The scope has two distinct exit operations: publish-and-adopt a result root into
the receiving VM frame, and unwind all remaining local roots. Task submission
adopts its callee and arguments into the task-call owner. Task completion adopts
its managed result into the Future owner before settling it. Future release
consumes that exact root identity. These transitions must be allocation-free
on the ordinary native-call path after root storage is available; failure to
create the root itself must fail closed before exposing an unrooted value.

The receiver then publishes the result before adopting its root:

- The interpreter pushes onto the VM operand stack, then adopts the matching
  result identity to the frame only if the push succeeded.
- Baseline publishes into its VM-visible frame/stack window, then adopts the
  identity. Its `stack_top` and the GC-visible stack range must agree before
  the scope is unwound.
- Mid-tier writes the value into its result spill, publishes that node as a
  precise temporary JIT root, adopts the identity, then clears or refreshes
  the temporary root map at the same safepoint boundary used by generated code.

If publication fails, the scope retains its roots until the error/unwind path
releases them. If the native return is borrowed from an older owner, the frame
must acquire an appropriate frame root before the local scope exits. A
discarded result is never adopted. These rules avoid both retained temporary
roots and accidental release of unrelated host roots.

Before implementation, define the owner graph for native scopes, VM frames,
task calls, and Future results. Verify root-table growth, swap removal,
nested/re-entrant scopes, errors, callbacks that create and discard managed
results, cancellation, cross-thread completion, and both x86_64 and ARM64
generated call emitters. The ordinary native call path must not allocate a
separate heap record per root transfer; use preallocated root entries and
allocation-free owner tokens or an equivalent design.

## Required proof before implementation is accepted

- Add regressions for interpreter, baseline, and mid-tier invocation of a native
  bridge that re-enters `vj_vm_call_value` and returns a managed value.
- Add a same-bits control proving that transferring the callback's result does
  not consume an unrelated pre-existing returned-value root.
- Add discarded-result, failed-publication, task adoption, Future-result
  adoption, cancellation, and exact owner-release cases.
- Verify GC between native return and slot publication, where the tier permits
  such a collection point, and confirm the result remains valid.
- Run VM and native parity checks for the affected call forms.
- Repeat the ordinary default VJBlog 10k mixed-route census with identical
  fixture, concurrency, body validation, and graceful shutdown. After task and
  Future completion and two full collections, temporary returned roots must be
  zero; roots still owned by live application values must be enumerated by
  owner, not inferred from aggregate counts.
- Collect counterbalanced, repeated, uninstrumented startup and throughput
  measurements separately. Diagnostic timing is not performance evidence.

Until these gates pass, the interpreter handoff test and the identity-level
root census are ownership diagnostics. They are not evidence that the Future
reference leak is fixed or that VJ performance has improved.
