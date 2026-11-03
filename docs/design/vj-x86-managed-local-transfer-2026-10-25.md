# Managed local transfers in the rooted x86 baseline

## Baseline and root cause

Producer `d140c25b0cc9267d792115345374c3ae490efa9da30e8d5702fd21ff6ae60741`
passed the product suite and three coordinated source/program/AOT service rounds.
Source Blog still recorded 10,275 LOAD_LOCAL handoffs and 57,664 checked local
loads in the first round. The x86 emitter permits only scalar local copies;
strings, records and other managed layouts immediately leave native execution.
This is an eligibility attribution, not a causal CPU or latency measurement.

## Comparison and decision

[V8 Sparkplug](https://github.com/v8/v8/blob/main/docs/compiler/sparkplug/compiler-sparkplug.md)
shares interpreter storage and delegates complex operations to shared builtins.
[LLVM statepoints](https://llvm.org/docs/Statepoints.html) require managed values
to remain recoverable at collection boundaries. VJ's ARM emitter has a
noncollecting layout-copy primitive, but duplicating that raw managed-payload
implementation in x86 would add another proof surface. The existing checked
loop already handles nonshared LOAD_LOCAL and STORE_LOCAL with
`ComponentValueAccess::parallel` over its live lexical frame borrow.

Use the existing native synchronous-operation callback for those exact checked
Boundary plans. Authenticate the operation/frame/current instruction, reject
shared locals from this path, derive the same transfer as the checked loop and
invoke the existing checked transfer. Serialized images use the existing
operation relocation. Scalar local copies retain their existing direct code.

This belongs to the core execution owner: backend and automation code passes
strings and records through ordinary locals. The checked callback gives agents
one inspectable copy/root/failure contract. No public API, compatibility adapter,
second runtime, value representation, helper ABI or package format is added.

## Boundaries and invariants before implementation

* Only nonshared local LOAD/STORE is added. Captured/shared cells, host effects,
  suspension and cleanup remain on their existing owner boundaries.
* The plan is the exact immutable operation in the pinned function plan; its
  frame and instruction must match the active cursor. The source/destination
  ranges have the same checked shape, and the source must be initialized.
* Native code carries only plan/slot identities. Managed words never become
  native temporaries; the checked transfer stages the complete value before
  committing and marks the destination initialized using the existing tag.
* The callback cannot allocate or collect. The active frame borrow and source
  roots remain live throughout it; the committed cursor and initialized flags
  are visible before yielding or returning to the scheduler.
* One successful copy consumes one shared quantum unit. A missing or declining
  helper refunds its reservation and leaves the cursor unchanged. Rejection or
  an exception uses the existing native failure channel; checked transfer cannot
  partially publish a failing single-value copy.
* Callback register restoration follows SysV. Code/version ownership,
  asynchronous publication, invalidation and executable-memory sealing are
  unchanged. The strict borrowed-callee proof remains unchanged.
* Runtime and serialized/AOT emission share the same code. ARM emission,
  toolchains, caches, artifacts and evidence remain independently qualified.

## Migration and acceptance

First reproduce managed local handoff with runtime and image tests. Cover
one-word string and multiword record copies, exact callback identity, budget,
missing/declining helper, rejection and an uninitialized source. Add a real
scheduler regression that transfers a heap string/record across bounded quanta
and collections, retaining checked-versus-native result and cancellation checks.
Run the full product suite and unchanged Express/Blog source/program/AOT service
gates with GC stress. Retain current binary, package, workload and source hashes.

Compare checked operation counts with the three rooted-cursor baseline rounds.
Native counters currently represent charged quantum rather than the same
operation unit, so instruction shares stay unknown. Emulated x86 does not
qualify native speed, p95, CPU, memory or Node ratios. Full replacement correctness
and independent performance acceptance remain separate from this scoped repair.
