# VJ Typed Activation ABI Redesign

## Status

This document records the current root-cause decision for the ordinary
`vj run app.vj` execution path. It is a design contract, not a performance
claim. The existing checked package admission and body-complete owner rules
remain the authority for semantic validation.

## Evidence that drives the redesign

The ordinary VJ Blog `/api/posts` source workload is response-equivalent to the
Node workload, but its execution profile is dominated by checked function
dispatch. A traced acquisition recorded approximately 466,204 checked
instructions and 12,584 native instructions in the runtime process. The most
frequent checked functions were `publicPostListRoutes::text`,
`publicPostListRoutes::summary`, `publicPostListRoutes::field`,
`httpPolicies::requestMetadata`, and `httpPolicies::applyApiPolicies`.

Three real native-admission experiments were rejected by paired product
measurements:

* admitting asynchronous direct calls: `0.786x` Node throughput;
* admitting nonallocating reference results: `0.799x`;
* admitting the existing direct `RecordRead` emitter: `0.813x`.

The experiments reduced checked work in some cases, but the replacement native
boundaries were slower. The root problem is therefore the activation and call
ABI, not an omitted opcode admission rule.

## Target execution model

The package publisher must emit one immutable typed activation image for every
function. The image contains:

1. a fixed value-slot table with offsets, widths, shapes, binding ownership and
   reference classification;
2. a direct call convention containing the callee image, argument moves,
   result move, and the exact suspension/return continuation;
3. a root map for every safepoint and suspension edge;
4. operation records that refer to prevalidated slots rather than value IDs;
5. a deoptimization record that can reconstruct the checked cursor at the
   last committed instruction.

The hot path must execute a typed activation directly. It must not construct a
general managed child frame merely because a synchronous function returns a
record, array, string handle, or other managed value. A call either remains in
the current activation under the published calling convention or reaches one
explicit scheduler boundary for allocation, external effects, cancellation, or
await.

## Ownership and safety invariants

* Package admission authenticates all slot ranges, call targets, result shapes,
  and continuation records before execution.
* A native activation is enumerated as a root at every operation that can
  publish or retain a managed reference.
* Reference writes use the package's typed write barrier. Raw word copies are
  allowed only for an authenticated equal-shape move whose source and
  destination are in the same reference owner.
* Allocation and collection never occur inside a borrowed activation. The
  activation records its committed instruction before handing control to the
  managed allocator or scheduler.
* An asynchronous call publishes one continuation object and one Task
  producer. Resumption uses the continuation record; it does not rediscover a
  call site, rebuild argument maps, or re-admit the callee.
* Deoptimization is monotonic: a failed native capability resumes from the
  next uncommitted instruction and cannot replay a side effect.

## Replacement order

1. Build the immutable slot/call continuation records during package
   publication and validate them in the execution-image loader.
2. Replace the current generic managed synchronous-call path with the typed
   direct-call convention for one synchronous, nonallocating function family.
3. Add reference-safe result moves and root maps to that convention.
4. Extend the same convention to string and aggregate helpers only after the
   call family passes correctness and ordinary product measurements.
5. Retire the old per-call frame path after all selected product callers use
   the new owner.

## Acceptance for each replacement slice

Each slice must pass the complete VJBlog GA gate, response equivalence, and a
ten-round ordinary `/api/posts` paired acquisition. The slice is retained only
if throughput, p95 latency, CPU per validated response, and RSS improve as a
group relative to the maintained baseline. Startup must be measured separately
and must not regress beyond the goal's two-times Node threshold.

