# Rooted capacity-bounded native allocation

Date: 2026-10-14. Status: implemented; scoped correctness and five ordinary Blog acquisitions pass. Precise dead-reference reclamation and full performance acceptance remain unachieved.

Five validated Blog acquisitions attribute array kernels to small instrumented
CPU phases while 937 promoted array operations leave native. Rooted synchronous
entry admits Literal allocation through an existing capacity-bounded helper,
but rejects other checked allocating plans despite identical retained frame,
reference owner and cursor. Reconcile this operation boundary; do not add an
allocator, runtime or eligibility selector.

[LLVM safepoint semantics](https://www.llvm.org/docs/Statepoints.html#simplifications-for-non-relocating-gcs)
require live reference locations even for nonrelocating collectors. VJ's checked
slots and current cursor supply those locations after native returns. Compare
collecting inside a native helper (requires new safepoint/root lifetime support)
with noncollecting bounded execution (existing slot publication and scheduler
collection). Select bounded execution. No GC executes while native scratch or
operand views are borrowed. Host effects remain separate immutable Boundary plans.

## Contract and failure modes

- Only the rooted helper accepts checked plans requiring allocation. The existing
  bounded helper authenticates idle owner/frame/operation and computes demand
  before execution. Success executes and publishes once; native commits one
  instruction debit. Demand exceeding available entries returns Handoff before
  allocation or publication. The emitter refunds the uncommitted debit and
  resumes the same typed cursor. There is no prefix replay or separate executor.
- Handoff creates the existing pending Effect. Quiescent scheduler collection,
  checked liveness, one retry, OOM failure and cancellation retain their owners.
  Allocation metadata may throw; existing helper exception capture and failed
  producer settlement remain unchanged. Publication validates shape/reference
  authority. Any unreachable staged entry after failure is reclaimed by GC.
- Array inputs are immutable. Build/update/append create new entries; original
  payload references stay valid and scratch expires before helper returns. A
  reference-bearing result becomes an initialized checked slot before proceeding.
- String plans use the same demand calculation, including multi-entry Split.
  Zero-entry operations and cached literals remain legal. Boundary hosts keep
  existing inline/effect contracts. Borrowed direct callees keep strict proof;
  neither allocating nor reference-bearing permission crosses that boundary.
- Scheduler quantum and shutdown/cancellation boundaries remain unchanged.
  Background compilation receives immutable plans only. Helper ABI and emitted
  call sequence already support allocation and do not change. Rebuild current
  producer/artifact identities; no migration adapter is needed.
- Keep optional phase attribution at both rooted native and pending completion
  boundaries, using one mapping. Attempts and overlapping instrumented CPU are
  not successful allocations or performance acceptance scores.

## Acceptance and disposition

Before changing the helper, isolate promoted Build/Update/Append over a dynamic
String payload. With enough capacity require Return without an Effect. With
pressure require the exact Append cursor, collect unrelated garbage,
preserve the live array/payload, complete once and validate both elements. Verify
cancellation at that pending cursor, no leaked root/job, and an impossible demand
failure after one collection retry. Retain existing dynamic String/variant,
borrowed host, literal, error and global commit tests. Run Fast/Safe product,
scheduler/GC, owner/compiler, middleware and Blog GA, then repeat five ordinary
65-response acquisitions and separate source/artifact startup. Full language and
five-tier correctness and all independent Node metrics remain unproven.

Runtime-core placement benefits backend/automation aggregate processing. Agent
reasoning improves through one checked operation contract and explicit capacity
fallback. Complexity decreases by removing Literal-only rooted admission;
expected sustained improvement is unquantified until current evidence exists.

## Discovered root-map acceptance gap

The pressure fixture initially required collection of a dead predecessor array.
It failed: before Append, the checked live set excludes that ArrayBuild result,
but prune_roots deliberately leaves every reference-bearing slot initialized.
This existing conservative policy retains the predecessor until frame retirement.
The native-allocation experiment does not repair or claim precise reclamation.
Its capacity fallback instead uses an unrelated unreachable String and preserves
the array/payload. The original failing acquisition is evidence for the next GC
owner audit. Precise root-map completeness, aliases, calls, effects, suspension,
closures and native cursor publication must be proved before removing that guard.

## Verified checkpoint

Fast/Safe product, Safe scheduler/GC, guarded product build, product/compiler
owners, middleware and complete Blog GA pass. Reviewed fixtures show one native
run and no handoff with capacity; one prepublication array handoff under garbage
pressure; one-retry failure with live inputs exceeding capacity; and cancelled
pending allocation followed by full heap reclamation. The generated String
fixture records nine native runs with zero handoffs and 36 host completions.

Five current ordinary Blog runs validate 65 responses each against status/body/
headers/SQLite and exit zero. Native runs are 8,952 (historical 9,889), total
handoffs 47 (historical 1,902), all opcode 12 direct calls. Array and String
handoffs are zero; direct completions remain 1,281. Direct fallbacks are 47 and
managed activations 3,676; shifted progress/promotion changes those counts and
no unexplained one-count delta is described as a performance improvement.

[Gate and acquisition evidence](../plan/evidence/rooted-bounded-allocation-20261014T115324Z/) (unavailable)
retains failed fixtures, the unresolved root-retention reproduction, identities,
commands, review and five round links. Array attempt counts remain 637/889.
Literal counts become 5,169 and String counts 1,042 because native scopes now
cover previously uninstrumented work; their times cannot be compared as equal
coverage to the earlier cohort. Inclusive instrumented native timing increases
as allocating kernels and new clock reads occur inside native; dispatch median
is 24.189664 ms with overlapping variation. No uninstrumented CPU/throughput
benefit is established. All full independent performance metrics and Node
ratios remain unknown.

[Separate current startup](../plan/evidence/rooted-bounded-startup-20261014T120650Z/) (unavailable)
has five source and five fresh-artifact rounds. Internal listener medians are
44.518 and 10.920 ms respectively, not full ready or first-response acceptance.
