# Rooted host kernels and reference publication

Date: 2026-10-14. Status: implemented; scoped correctness and ordinary Blog acquisition pass. Full performance acceptance remains unknown.

The current Blog diagnostic records module 12 Construct/Copy handoffs of 477
and 1,234. Both are checked variant kernels. Current allocation classification
is authoritative in `requires_allocation`: inline variant construction and copy
do not allocate managed heap entries. Rooted host entry nevertheless rejects
reference-bearing results; rooted synchronous and batch entries already publish
them through the same checked frame. This is an execution-boundary mismatch,
not a reason to widen borrowed callee proofs.

[LLVM's non-relocating collector discussion](https://www.llvm.org/docs/Statepoints.html#simplifications-for-non-relocating-gcs)
requires live reference locations at collection boundaries even without pointer
relocation. VJ uses checked slots, initialization flags and frame roots. Importing
LLVM stack maps or introducing a second host executor is unnecessary here.
Reuse the rooted synchronous helper for nonallocating host operation plans;
remove its redundant reference-free branch. Preserve the stricter borrowed
helper/predicate for callees without a durable cursor.

## Boundaries and invariants

- A rooted job retains its exact checked program, body, frame, reference owner
  and cursor. Native operation identity and the defensive kernel/frame checks
  remain unchanged. The shared entry executes the same checked operation once.
- Nonallocating host kernels may publish reference-bearing values to rooted
  slots. This includes inline tagged construction, copying and projection;
  no variant-specific execution selector or alternate host implementation exists.
- Kernel operand/scratch spans end before returning. Scratch is not a root;
  collection is excluded during the serialized noncollecting kernel. Metadata
  scratch allocation can fail and must unwind through the existing exception
  boundary. No managed collection or general host effect executes in this kernel.
- Publication validates the exact shape, initialized active alternative and
  reference authority before setting destination initialization. On success the
  instruction commits and advances; on error the job fails. Unsupported/allocating
  operations keep the current uncommitted cursor and existing host/managed path.
- At a later yield or effect boundary, checked liveness and active-alternative
  traversal expose every live reference, including a copied variant's payload.
  A generated String that is not in the literal pool must survive when its old
  source values are dead and only the copied variant remains live.
- Promotion/JIT/trace/image code binds the same checked frame. No ABI or artifact
  format change is required; fresh producer/binary/artifact identities are still
  acquired. Background compilation gets no mutable heap/root state. Cancellation,
  job retirement, root-owned results and shutdown retain their existing owners.
- Borrowed native calls keep the nonallocating, reference-free result proof.
  Rooted permission never enters that proof/cache. No new whole-body eligibility
  cache, duplicate runtime, compatibility adapter or benchmark path is added.

## Acceptance and disposition

Use a reference-bearing tagged value over a dynamically allocated String,
construct/copy it under promotion, stop after the copy, and collect at the
quiescent cursor. Verify active payload survival with its source dead, collection
of unrelated garbage, no managed allocation for the copy, and the projected
result. Retain an owned product result through close/collection. Keep borrowed
host/GC/cursor regressions and validate source/artifact ordinary Blog behavior.
Run Fast/Safe product, scheduler/GC, compiler/product owners, middleware and Blog
GA; reacquire validated real requests and separate source/artifact startup.

This runtime-core change makes backend/automation result and error values use
one rooted kernel contract and reduces agent-visible dispatch inconsistency.
Complexity decreases by reusing an existing helper. Expected sustained effect
is unquantified. Instrumented counters are execution evidence only. All full
performance metrics and Node ratios remain unknown; no Node comparisons until
complete replacement correctness passes.

## Verified implementation and evidence

The rooted host callback now delegates nonallocating operations to its existing
synchronous helper. Borrowed permission and emitter ABI are unchanged. Fast and
Safe product, Safe scheduler/GC, product/compiler owner, middleware and complete
Blog GA checks pass in [gate evidence](../plan/evidence/rooted-host-references-20261014T112050Z/) (unavailable).
The isolated fixture records three direct host completions with zero handoffs;
the generated-string fixture records 27 variant completions and nine allocating
String handoffs. The copied payload remains live across collection after its
original source is dead; unrelated garbage dies and retained results survive
close and collection. C++ review reports no findings. Failed fixture acquisitions
and their corrections are retained, including the missing collection lease.

[Ordinary Blog evidence](../plan/evidence/rooted-host-reference-blog-20261014T114444Z/) (unavailable)
validates 65 responses, unchanged logical SQLite content and exit zero. Variant
host declines are zero; historical Construct/Copy counts were 477/1,234. Total
native handoffs change from 3,592 to 1,902. CALL_HOST handoffs change from 2,630
to 919, while array-opcode handoffs change from 916 to 937: changing native
instruction progress affects scheduling/promotion coverage, so total reduction
must not be equated to a fixed per-operation saving. Direct completions remain
1,281 and direct fallbacks remain 46. Managed activations are 3,677. This is
instrumented correctness/attribution evidence, not a throughput or CPU result.

[Separate startup evidence](../plan/evidence/rooted-host-reference-startup-20261014T114445Z/) (unavailable)
retains five source and five fresh-artifact rounds. Internal listener medians
are 44.376 and 10.425 ms respectively. Full application-ready, first-response,
throughput, p95, CPU, memory, AOT and all Node ratios remain unknown. No new
Node performance comparisons were acquired.
