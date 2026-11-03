# Rooted x86 global transfer through the module owner

## Baseline and root cause

Producer85b20c1e passed its complete product suite and three matched service
rounds. Source Blog retains about2,080 checked attempts. Its final round includes
1,058 ARRAY_PRIMITIVE and584 RECORD_PRIMITIVE attempts. Global operations are
LOAD_GLOBAL16 andSTORE_GLOBAL17, with0 and18 checked attempts respectively. AOT
retains about1,716 checked attempts. The original draft mislabeled23/24 as globals;
this attribution was corrected after acquisition. The global emission omission is
a real capability gap, but not the dominant remaining dispatch cost. Causal CPU
cost is unknown.

The x86 emitter implements only LOAD_GLOBAL. ComponentNativeFrame already has one
global_operation callback, and ComponentModuleState::execute_native_admitted
already supports both directions with the same checked global routes and typed
publication. The omission belongs to emission, not module storage design.

## Mature design comparison

[V8 Sparkplug](https://v8.dev/blog/sparkplug) keeps interpreter-compatible frames
and delegates semantics to shared builtins. Follow that principle with the existing
VJ typed frame and module owner. The ARM emitter is source-design evidence for the
same callback protocol, not execution qualification for x86.

Reject raw native global word writes, a second managed representation or a separate
scalar-only module path. Reuse indexed callback emission for both read and write.
No replacement module owner, new selector or compatibility adapter is needed.

## Invariants and failure boundaries before implementation

* Authenticate immutable operation/frame/instruction bounds. LOAD_GLOBAL uses
  result; STORE_GLOBAL uses left and may have result=UINT32_MAX. Never index a
  store's absent result. Image code retains indexes, not module addresses.
* The existing module owner keeps package generation, global identity/domain
  routing, initialization, typed reference validation and atomic publication.
  Managed words remain in checked slots; no raw managed stores or allocation.
* Success commits once and advances once. Uncommitted Handoff refunds its one
  reservation, retains the cursor and reports appended GlobalDeferred13.
  Missing callback reports OperationHelperMissing6 with no consumption. Failure,
  Exception and unexpected activation statuses terminate through HelperRejected;
  no suffix executes after any failed callback. A committed prefix is not replayed.
* GlobalDeferred is a dynamic owner/context boundary, not a permanent opcode
  eligibility fact. Existing checked completion remains available. Neither the
  native frame ABI nor existing diagnostic numeric identities change.
* Global operations remain outside trace regions. A trace version may execute
  them as ordinary rooted boundaries between pure regions; mutation must never be
  batched or speculated inside a trace.
* Execution and module mutation remain scheduler-thread operations. Background
  compilation sees immutable plans, never live module storage. The module,
  scheduler and construction roots must be leased/frozen together for collection.
  Cancellation before store preserves old state; cancellation after committed
  store preserves that effect and isolates other package domains.
* Borrowed/native/image tiers share this callback. Strict borrowed proof,
  invalidation, publication epochs, cancellation, async and shutdown are unchanged.

## Acceptance and storage

Raw runtime/image fixtures cover scalar, string and multiword record globals,
void-result stores, all callback statuses, zero budget, missing callback, exact
cursor/remaining budget and prefix commit followed by read decline/retry. Verify
trace regions exclude global instructions. Establish actual RED before emission.

A real linked two-package module test must store/read actual strings across
checked/native/image with one-step and large quanta. Collect jointly at quiescent
boundaries, prove global retention, old-value reclamation, package isolation and
cancellation before/after commit. Existing initializer, uninitialized global,
package invalidation, cold-callee, PHI/frame and complete product tests must pass.

Freeze producer/source/tests after full GREEN. Acquire three unchanged source/
program/AOT coordinated GC-stressed service rounds. Check all responses/effects,
tier records and retirement receipts against85b20c1e's exact input/oracle corpus.
Keep checked attempts and native charged quantum separate. Overall completion,
performance, Node ratios and performance confidence intervals remain unknown.
No new Node comparison before complete current correctness. Retain evidence within
256MiB, monitor live at224MiB with32MiB shutdown reserve, and deduplicate verified
completed immutable payloads under the repository lock. Reuse current x86 roots;
do not acquire another per-run cache, artifact root or ARM environment.
