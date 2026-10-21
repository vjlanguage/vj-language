# Generation-owned lazy native call plans

Date: 2026-10-14. Status: implemented; scoped gates and representative evidence pass.

The current ordinary Blog profile has 13,879 native runs and 5,160 owned managed
activations, but no borrowed direct completions. DirectSite construction computes
native transfers only during image hydration. A source site's immutable Managed
classification permanently prevents the existing borrowed proof from running.

## Comparison and decision

[.NET MethodDesc](https://github.com/dotnet/runtime/blob/main/docs/design/coreclr/botr/method-descriptor.md)
separates a stable method identity from execution state and lazy entry allocation.
[V8 Liftoff](https://v8.dev/blog/liftoff) uses validated function state and a common
calling convention while tiers change generated code. These historical mechanism
references do not establish current VJ performance.

Eager callee planning would restore source/image consistency at startup cost.
Mutating semantic sites after promotion would race readers and conflate identity
with capability. Instead, keep synchronous/asynchronous call identity immutable
and lazily publish a separate immutable native transfer plan owned by the exact
checked generation. Source and artifact consume the same builder. Runtime-specific
borrowed whole-body safety proofs remain in the existing runtime cache; structural
transfer metadata is not another whole-body eligibility cache.

## Boundaries and invariants

- Semantic site publication authenticates caller, signature, arguments, receiver
  and resolved package identity without demanding an uncalled callee's frame.
  Semantic classification contains only synchronous/asynchronous behavior.
- Native transfer plans are demanded at a promoted direct call or its transitive
  borrowed proof, after semantic site publication. They retain immutable caller
  and target plans and checked offsets/bindings/word widths; they contain no heap
  handles, effects, roots, scheduler state or process environment dependencies.
- Each stable semantic site has one generation-owned publication state. Atomic
  shared-pointer acquire/release provides immutable reads; a per-site mutex
  serializes construction. No consumer observes a half-built plan. Native state
  may acquire function-plan locks; function builders never acquire native state.
  No native-plan construction recursively holds another native-state mutex.
- Metadata allocation failure unwinds with RAII and propagates bad_alloc through
  the existing producer exception boundary. An unpublished plan remains absent;
  valid already-published function metadata is retained. Invalid targets return
  admission failure. Structural rejection publishes a negative plan, not a
  partially initialized transfer table.
- Synchronous borrowed execution still requires the existing strict transitive
  proof before any instruction executes. Allocating, reference-producing,
  effectful, asynchronous, recursive and unsupported boundaries use the rooted
  child and its cursor. Async edges are not borrowed synchronous calls. Collection
  cannot occur inside a borrow; native activation roots/lifetimes stay unchanged.
- Promotion chooses code for the same checked generation. Retained old plans
  cannot authorize a new generation, and no plan is copied from a serialized
  native capability flag. Remove that obsolete field and its construction paths.
  Use an EXI2 execution-section identity; reject EXI1 rather than adapt it. Fresh
  artifacts are rebuilt with the current producer/runtime identities.
- Unsupported native execution falls back through existing authenticated owned
  frames. Committed caller effects are not replayed. Cancellation and shutdown
  stay scheduler-owned. No new execution selector or independent runtime exists.

## Migration and acceptance

Replace the semantic native classification/transfers with the lazy plan owner,
route every borrowed direct consumer and proof through it, and retire serialized
capability state. Test uncalled-callee laziness, repeated/concurrent publication,
parameter transfers, source/image agreement, failed allocation, old-section
rejection, pure scalar native completion, and managed fallback after committed
effects. Run Fast/Safe product, compiler/product owner, scheduler/GC, middleware
and Blog GA gates. Reacquire source/artifact startup and validated real Blog
diagnostics. Instrumented counts prove execution only; all Node ratios and full
independent acceptance metrics remain unknown until complete correctness passes.

This runtime-core change reduces source/artifact divergence for backend and
automation programs and gives agents one publication contract. Its complexity
cost is one lazy state per reached semantic site and immutable transfer metadata
per native-demanded site. Expected sustained improvement is unquantified.

## Artifact parameter-target mismatch

The active round-trip fixture fails target restoration: one formal has both a
parameter value destination and a local destination. Source freeze verifies
every destination and requires each formal to be bound, while the separate
artifact target restorer incorrectly requires one destination per formal.
This contradicts the shared frame contract and is a confirmed owning-boundary
defect, not a native eligibility rejection. Use the same target constructor and
formal/range/shape/duplicate checks for both inputs. Retire the unused target
restorer rather than wrap it. Retain the failing artifact evidence and require
the original dual-destination fixture to execute correctly after round-trip.

## Verified scope and remaining boundaries

Fast/Safe active product tests validate absent cold callee/native plans, three
metadata-allocation failures with no partial publication and successful retry,
concurrent callers receiving the same plan, dual parameter/local transfers,
source/artifact agreement, promoted result 42, and a re-signed EXI1 rejection.
The diagnostic fixture proves nine borrowed scalar-leaf completions, not merely
a native catalog. Committed globals followed by unsupported scalar continuation
remain managed and execute once. Scheduler and GC gates, compiler/product owner,
middleware and complete Blog GA pass. C++ review has no scoped findings; static
analyzers remain unavailable. No independent acceptance percentage is inferred.

The ordinary source Blog diagnostic validates 65 responses, complete headers and
health/posts bodies, unchanged logical database and exit zero. It records 1,281
borrowed direct completions, 3,036 owned managed activations, 9,889 rooted native
runs and 3,721 handoffs. Counters have different scopes: nested linear body
completions must not be added to top-level direct completions. Logical external
targets currently escape the per-function completion-counter array, so total
completion counts are valid but per-target attribution is incomplete.

Current remaining direct handoffs are 175: 129 borrowed host declines and 46
owned activation misses. The borrowed proof currently tests inline-host presence
for CALL_HOST even though the borrowed helpers execute only admitted nonallocating
operation kernels. This capability mismatch is the next confirmed call-proof
boundary; do not widen it to effectful root-frame host behavior. Root host
handoffs (2,630) and array handoffs (916) need separate allocation/effect attribution.

Five source-cold and five fresh artifact startup rounds retain complete raw
health/shutdown evidence. Internal listener medians are 43.825 ms (sample SD
1.190 ms) and 10.303 ms (sample SD 0.216 ms). Internal phases and instrumented
execution counts do not establish full ready/first-response, throughput, p95,
CPU per validated response, memory, optional AOT or Node acceptance. Those
metrics and all Node ratios remain unknown. Older cohorts are historical.
