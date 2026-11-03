# Rooted x86 aggregate and literal kernels

## Baseline, attribution and decision

The frozen `250333ee48cff789de5a038983f348dd89f5c4b96f2292c5b68ca5511d11658f`
producer passed the complete product suite and three coordinated source/program/AOT
service rounds. `current-native-cursor-reentry-20261025T1/remaining-checked-work.json`
attributes remaining checked operations to record/array primitives, literals,
host operations and managed calls. The x86 emitter has no record/array/literal
cases, while the rooted synchronous owner already authenticates plans and uses
the shared noncollecting or capacity-bounded checked kernels. This is an emitter
coverage defect, not a missing second runtime. CPU dominance remains unmeasured.

[V8 Sparkplug](https://v8.dev/blog/sparkplug) motivates direct bytecode emission,
interpreter-compatible state and shared runtime helpers. Its architecture-specific
emission also supports keeping target qualification independent.
[LLVM statepoints](https://llvm.org/docs/Statepoints.html) motivate explicit root
and lifetime boundaries across collection. VJ will retain its existing stronger
restriction here: no collection while native operand views are borrowed.

The implementation comparison also reads the pinned V8
[`baseline-compiler.cc` at12.4.254](https://github.com/v8/v8/blob/12.4.254/src/baseline/baseline-compiler.cc):
`VisitCreateArrayLiteral` and `VisitCreateObjectLiteral` select shared creation
builtins/runtime calls rather than embedding a second object semantics owner.
VJ applies that ownership boundary through existing authenticated operation plans
and its synchronous kernel ABI. This is an architectural adaptation, not copied
V8 code or a claim that VJ implements LLVM statepoint lowering.

Duplicating aggregate semantics in generated code would add a second validation,
publication and GC owner. Adding one wrapper per opcode would duplicate the same
SysV save/restore and image relocation protocol. Instead generalize the existing
managed-local helper emission and call the same synchronous operation ABI for
immutable admitted record, array and literal plans. Trace admission and strict
borrowed-callee proofs remain unchanged. This core change benefits ordinary
backend/automation execution without a public API or selector.

## Invariants and boundaries defined before implementation

* The generated helper receives the exact immutable function operation plan,
  frame and current instruction. Source pointers and serialized Operation
  relocations retain the same lifetime and loader checks.
* Baseline record/array/literal operations use the existing rooted synchronous
  helper only. Boundary effects and unsupported host operations stay checked.
  Trace regions do not acquire allocating or managed aggregate capabilities.
* All value words and references remain in checked slots; the existing value
  access and kernel owners validate shape, initialization and publication.
  No raw managed reference survives in a native register across a helper.
* Capacity demand is inspected before allocation/publication. Temporary capacity
  decline returns a new Capacity handoff reason with the same uncommitted cursor
  and refunded quantum. It must not enter the permanent Operation site cache.
  Missing helper remains OperationHelperMissing; rejection/exception remains
  terminal for the native invocation through the current checked owner.
* Each successful operation consumes one quantum unit and advances once. A
  decline consumes no unit or result; rejection consumes its attempted unit.
  Zero budget yields without invoking a helper. SysV register preservation and
  serialized relocation use the existing implementation.
* Scheduler-thread ownership, code publication, GC quiescence, cancellation,
  host effects and shutdown remain unchanged. All helpers return synchronously
  and cannot retain operand views. Deoptimization keeps the existing activation
  boundary and checked recovery contract.
* Runtime and AOT use one emitter/helper contract. Linux x86 evidence does not
  qualify ARM. New reason numbering appends to the internal diagnostic enum and
  preserves existing values and machine-frame layout.

## Migration and acceptance

Replace the narrow private local-copy emitter helper with shared checked-operation
emission; add record/array/literal cases and Capacity reason without adapters.
First reproduce missing callbacks using raw runtime/image ABI tests, including
success, missing helper, rejection, capacity handoff, quantum exhaustion and
exact cursor/budget. Keep real reentry coverage by using a managed variant copy
that intentionally remains outside host emission, and force literal capacity
fallback before checking its native suffix. Existing real array build/update/
append, per-step roots, cancellation and exhausted-heap tests must execute native
operations and preserve their precise collection boundaries. Add native image
coverage for real managed kernels and exact per-op counters.

Run targeted cursor tests, complete product tests and the canonical Linux x86
release build. Freeze implementation and test identities only after they pass.
Then run three unchanged service cohorts with coordinated tiers and GC stress,
check all tier receipts, validate lifecycle, compare completed checked operations
against all three frozen baseline rounds, authenticate/deduplicate completed
immutable data within256 MiB, and seal evidence. Native charged quantum and
checked operations have different units: instruction shares, Node ratios, timing,
CPU, memory and performance confidence intervals remain unknown until their
independent admission. No new Node comparisons before complete correctness.
