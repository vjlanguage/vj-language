# Canonical runtime literals

Date: 2026-10-14. Status: implemented with scoped gates; native helper execution acceptance remains open.

## Confirmed boundary and cost

The current five-round Blog artifact startup has operation-owner construction
median 3.687 ms, versus 0.228 ms for source startup. The constructor reaches
`ComponentLiteralPool::create`, which scans every function, copies the entire
string snapshot for each one, and eagerly allocates literals under a key that
contains the function. Executable instructions already use relocated program
literal identities. Function identity is therefore duplicated storage ownership.

Source bodies can appear after startup; the existing first-load fallback already
allocates a string, although Literal operations are classified as nonallocating.
Simply deleting eager construction would expand that allocation-contract defect.

## Comparison and selected design

[JVM constant pools](https://docs.oracle.com/javase/specs/jvms/se24/html/jvms-5.html#jvms-5.1)
separate encoded constants from runtime references and canonicalize strings.
[V8 lazy deserialization](https://v8.dev/blog/lazy-deserialization) avoids realizing
unused startup objects. Apply those mechanisms within VJ's checked program and
root model: one runtime pool keyed by canonical shape and relocated program
literal identity; realization occurs on first use for both source and artifacts.
This is not process-wide text interning or Java string-identity semantics.

A reference-only fix removes one copy but retains eager/per-function ownership.
Preallocating every artifact literal while lazily allocating source literals
retains different initialization contracts. Remove the eager loop and the
function field from storage keys, retaining function bounds as load authority.

## Invariants, lifetimes and failure

- Program metadata validates literal reference type/range and UTF-8 before
  execution. Lazy heap realization cannot become the first check of malformed
  artifact text, including constants in uncalled materialized bodies.
- A literal key belongs to one retained checked program/runtime, canonical String
  shape and global literal ID. Different functions referencing that key receive
  the same rooted immutable handle; separate runtimes do not share heap handles.
- Pool construction attaches one empty root owner and does not scan functions,
  snapshot strings/value types or allocate managed entries. Program/source owners
  retain encoded bytes. A first load borrows/copies the admitted text only then.
- Literal plans are allocation-capable. Demand is one entry on a miss and zero
  on a hit. Managed completion uses the existing capacity/collection retry;
  native helpers perform the same bounded allocation check and hand off at the
  current instruction when capacity is unavailable. No collector runs while a
  frame is borrowed; native active frames remain registered roots.
- Reserve the map node before allocating the heap string. Remove its unpublished
  placeholder on any failure. After successful heap publication, installing its
  handle cannot allocate. Enumeration/reentry are blocked while publication is
  active, so GC cannot see a placeholder or lose a newly published literal.
- Loads, demand inspection and enumeration use the serialized owner thread and
  exact heap/reference/root domain. Realized handles remain rooted until pool
  destruction; retiring the runtime detaches its root. Cancellation/shutdown
  retain the existing scheduler and runtime ownership protocol.
- Allocation failure propagates through existing managed/native failure handling;
  no partial cache entry or user effect is committed. A capacity handoff performs
  no literal allocation and resumes through the existing checked instruction.
- The artifact format/opcodes and tier owners are unchanged. Fresh artifacts use
  the updated operation allocation classification and ordinary producer identity.
  No legacy selector, eager adapter or separate artifact runtime remains in this
  pool. Existing semantic checking of all source bodies remains required.

## Acceptance

Test empty construction, shared cross-function identity, cache hits at capacity,
root survival across collection, failed publication cleanup, invalid function,
shape, literal and UTF-8 metadata rejection. Verify literal plans advertise
allocation, and exercise the existing bounded native and managed collection
retry paths. Run both component configurations, component job/kernel tests,
compiler-owned modules, middleware and full Blog GA. Reacquire independent
source/artifact startup after builds finish; keep all failures and exact inputs.
Node comparisons remain ineligible until the complete replacement gate passes.

This runtime-core design benefits backend/automation startup and memory use and
gives agents one literal identity/allocation contract. It removes a constructor
scan and per-function cache ownership. Expected performance and memory effects
are unquantified until equivalent current-generation measurements.

## Collection handoff investigation

The full-capacity native-root test exposed an existing scheduler retry defect:
an in-turn demand probe set `allocation_retry` and yielded a collection request.
The quiescent pump then probed the same pending instruction before collection
and treated it as exhausted. Diagnostic evidence confirms the unrooted entry
was still alive and capacity remained zero. Inline probing must leave the
retry budget untouched; the quiescent collection boundary consumes it. Root
Fast and Safe tests pass with this boundary correction.

Review also found that `run_inline_child` discards a yielded Effect boundary
while leaving the child Running and unqueued. A yielded child must transition
back to Ready and reenter the same scheduler queue before its parent continues.
The child retains its exact pending instruction and roots; the ordinary pump
then owns collection and completion. No collector may run inside the borrowed
inline scheduler turn. Validate this with a bounded pump and a parent awaiting
an async child whose literal demand meets a full heap of reclaimable garbage.
This child correction is implemented and its non-fused bounded regression passes in ReleaseFast and ReleaseSafe.

The non-fused child regression reproduces a pending root after sixteen bounded
pump turns. Requeueing alone is insufficient: frame advancement rejects an
already pending Effect. The Ready slot must retain a non-owning delivery flag;
on its next Running turn, the scheduler returns the existing pending boundary
with zero newly executed steps before frame advancement. The pump completes
that boundary normally. Slot retirement clears the flag, and the retained frame
remains the sole instruction/root owner. This avoids duplicated boundary storage
or re-executing an instruction. Verify both queue delivery and collection in
the same regression before measuring this generation.

## Verified scope and remaining admission gap

The final product, scheduler and GC gates pass in the recorded configurations;
compiler-owner, product-owner, middleware and complete Blog GA also pass. The
active tests cover canonical identity, empty construction, OOM rollback, rooted
literals, capacity hits, invalid inputs, UTF-8 ingestion, root GC retry and
non-fused inline-child delivery. Review found no issues after fixing child
requeue and pending-Effect delivery. All failures remain archived.

Diagnostic counters prove one scheduler child and zero fused entries for the
child regression. The published-baseline root test reports zero native runs:
`native_direct_call_eligible` rejects Literal's allocating/reference result and
is also used to gate a rooted top-level activation. Thus this test verifies
conservative typed-slot fallback, not native literal helper execution. The
bounded helper implementation is not a verified native capability yet. Do not
remove this conservative guard or widen its shared cache without distinguishing
rooted scheduler frames from borrowed direct-call activations. That separation
is the next confirmed runtime admission investigation.

Five independent startup rounds per lane report artifact operation construction
0.001 ms at trace precision, and internal listener median 11.004 ms, range
10.588–11.229 ms, sample SD 0.272 ms. Source listener median is 46.169 ms, range
43.294–49.140 ms, sample SD 2.352 ms. These VJ-only attribution results are
sequential cohorts, not randomized causal evidence or Node parity. The artifact
load median is 6.945 ms. All independent performance acceptance metrics and
Node ratios remain unknown. See the current continuation record and acquisition
identity; complete replacement acceptance remains open.
