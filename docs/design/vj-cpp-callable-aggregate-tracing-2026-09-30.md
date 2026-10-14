# Callable aggregate tracing boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Verified product failure

The ordinary B command rejects `tests/fixtures/cppCapturedHandlerRecord.vj` with `checked aggregate field has an unsupported runtime representation`. The source passes static checking and constructs a Route whose Handler field captures an offset. The expected result is Int(42). This is a capability failure, not evidence about startup or throughput cost.

`CheckedAggregateLayouts::bind` has no Function field representation. `ValueStore::collect` follows only heap handles within aggregate fields. `collect_closures` follows Function slots, environment captures, and shared cells, but cannot follow a Function stored inside a heap aggregate. Adding only a Function field enum would leave reachable handlers subject to premature closure reclamation.

## Required ownership and tracing design

One product execution must own the checked program, heap values, callable identities, shared cells, and task results. A callable field carries its checked signature identity and execution owner identity. Generation checks establish object validity; signature checks establish call compatibility. Neither check substitutes for the other. Plain code identities and environment identities use the same checked callable contract.

Collection must compute reachability over the combined object graph before either store sweeps. Edges include aggregate-to-callable, callable-to-aggregate, callable-to-cell, cell-to-callable, and task-result-to-callable. Cycles require a shared mark worklist or a coordinated fixed point with no intervening sweep. Separate collections cannot safely infer each other's surviving roots after destruction.

The coordinator owns tracing order. ValueStore exposes checked, non-mutating tracing of reachable aggregate children; callable storage exposes checked, non-mutating environment and shared-cell children. Allocation failure aborts tracing without sweeping either domain. The coordinator must prepare sweep capacity before committing reclamation. Traversal never invokes user code or host callbacks.

Aggregate write validation requires a callable validator owned by the execution, covering identity, live generation, owner, and exact checked signature. Do not teach an otherwise standalone ValueStore to accept arbitrary FunctionId payloads or retain compiler pointers. Descriptors remain program-owned after source IR destruction. Existing non-callable ValueStore users retain their complete current contract.

## Implementation order and acceptance

### Ordinary B handler records execute

Checked non-nullable Function fields now bind to their canonical signature identity. B host argument/result transport admits owner-tagged callables; resumed/host-returned closure values pass generation validation. The product's attached execution disables the old independent closure sweep, and task dispatch triggers coordinated collection for heap allocation or closure pressure. Standalone executions without an attached heap retain their existing closure-only collector.

Fresh B product/frontend and CMake builds pass. Ordinary `cppCapturedHandlerRecord.vj` returns Int(42) after an escaping Route factory. `cppHandlerRecordAcrossCollection.vj` constructs 300 discarded captured routes, awaits an immediate child, then calls the handler retained through the original Route field and returns Int(42). Eight CTests pass. Nullable Function fields, cross-domain cycle tests, complete host signature verification, continuous synchronous safepoints, other backend handler support, and HTTP remain incomplete. Debug times are diagnostics only, not equivalent application benchmark results. No Rust changes were made.

### Owner-bearing callable ABI checkpoint

Function values reconstructed from machine slots now carry the execution value-arena identity in their auxiliary word. Typed-slot closure entry/resume decoding and the attached validator require that owner; coordinated collection rejects foreign callable roots and aggregate children. Native ABI reconstruction uses the same value owner. Native and trace callable entry parameter/result transport requires a nonzero owner context; native checks header size before loading owner metadata.

Fresh B, native A, and trace D CMake builds each pass all eight CTests (24 total). Shared reconstruction tests accept a callable for its arena and reject a different arena. Native result tests reject absent and zero-owner contexts and verify owner 19 in the exported value. The ordinary rebuilt B async captured factory returns Int(42). Read-only review identified and confirmed fixes for native context validation ordering and trace context requirements. C/E have not been rebuilt for this ABI checkpoint. These checks do not qualify all callable transfer boundaries or enable source Function fields; forced cross-domain cycle collection remains incomplete. No Rust changes were made.

### Owned callable signatures and local validator

The source program owner now exports canonical complete Function identities from the owned checked type graph, separately from Task completion identities. B copies that table into its program before scheduler creation. The attached heap validator checks local closure generation, target bounds, and canonical signature identity; plain code values require the program-code tag and bounded target.

The existing auxiliary-zero FunctionId ABI cannot distinguish coincident identities from different executions. Source Function fields remain rejected until execution identity is carried through the callable ABI and checked at every transfer boundary. Current local validation is not cross-owner validation.

Review found a validator lifetime defect: the heap outlives the scheduler but retained its context pointer. Scheduler destruction now invalidates that context, callable matching rejects an invalidated context, and a binding tombstone prevents rebinding. Fresh B CMake tests pass all eight cases, including invalidation and rebinding rejection. Read-only review approved the fix under the requirement that the attached heap remain at the same address and outlive the scheduler. Ordinary async factory execution passed after signature integration; its product binary was not rebuilt after the final invalidation change. No Rust changes were made.

### Callable storage validation interface

ValueStore now has Function member descriptors with an independent nonzero checked signature identity. A one-time execution-owned validator binding controls callable admission; an unbound store rejects all callable values. Record construction and writes consult the validator, and array descriptor matching includes the signature. Non-callable descriptors require zero signature metadata. Tracing reports stored callable children.

Fresh B CMake tests pass all eight cases, including a mock validator that rejects an unbound store, repeated binding, wrong identity, and wrong signature, then verifies a stored callable appears in tracing output. The mock is storage-interface evidence only. The production identity/generation/signature validator is not implemented, checked source aggregate layout binding still rejects Function fields, and ordinary handler records remain unavailable. Validator context lifetime belongs to the execution owner. No Rust changes were made.

### B product attachment and scheduler safepoint

B product execution attaches its ValueStore and copies program constant roots into the scheduler before running. EnvironmentHost retains native strings, not heap handles. At task-dispatch boundaries the scheduler invokes coordinated collection after at least 256 successful heap allocations since attachment or the previous collection. Allocation counting saturates at the uint64 limit. This policy does not bound allocation within one uninterrupted task and is not a tuned performance result.

The async shared-capture test now attaches an explicit String root, allocates 257 temporary Strings, then runs the scheduler. Automatic collection preserves the root and reclaims the unrooted String. Fresh B CMake tests pass all eight cases; the ordinary B product/frontend build passes and the async captured-factory source returns Int(42). Callable aggregate fields and their cycle acceptance remain incomplete. Future hosts retaining heap values must publish persistent roots with a lifecycle contract; the copied constants alone are not a generic HTTP host-retention solution. No Rust changes were made.

### Explicit coordinated collection implemented

`collect_scheduler_values` is a C++ interface accepting a scheduler, its matching ValueStore, and explicit host roots. It traces scheduler frame/task roots without conservatively rooting every live closure's captures, computes heap/callable reachability to a fixed point, prepares both stores, then sweeps. Global Function slots are included in closure tracing. The owner check requires the heap arena to match the scheduler arena. Callers must keep the scheduler idle and prevent graph mutation throughout collection.

A fresh B CMake build passes all eight CTests. The async shared-capture scheduler test invokes collection with an explicit String host root, confirms its survival, and confirms an unrooted String is reclaimed. This is limited coordinator evidence; callable aggregate edges are not admitted yet, so cyclic aggregate/callable reachability remains unverified. Automatic product safepoint invocation, host retention lifecycle, and allocation-failure injection remain incomplete. No Rust changes were made.

### Cross-domain closure trace inputs and outputs

The closure tracer accepts additional callable identities discovered by another domain and returns typed managed references from reachable value captures and shared cells. Pending Function resume values are marked before root-map selection because they have not yet been installed in an SSA slot. A fresh B CMake build passes all eight CTests. The managed-reference outputs and additional roots are not yet consumed by a combined coordinator, so this does not enable Function fields or establish cross-domain GC correctness.

The interpreter currently has arena identities but no ValueStore owner reference. Production ValueStore belongs to the product host context. Integration must establish an explicit execution-owned collection boundary rather than cast opaque host_context to a particular host implementation. Native and trace selectors must share that ownership contract. No Rust changes are permitted.

### Closure trace and prepared sweep implemented

The typed-slot closure collector now computes reachability in local closure/cell bitmaps, prepares both recycling lists, and performs a non-allocating sweep. Object mark fields were removed. Allocation failure during tracing or preparation cannot leave persistent marks or partially reclaimed objects. Existing collection calls use the three-phase wrapper; combined aggregate/callable traversal is still incomplete.

A fresh ordinary B product/frontend build succeeds, the async captured-factory source still returns Int(42), and all eight fresh CTests pass, including the existing live-closure collection test. Read-only review approved the local tracing state and capacity bounds. No allocation-failure injection or full-application performance result is claimed. No Rust code changed.

### Non-destructive ValueStore traversal implemented

`ValueStore::trace_reachable` now scans reachable local heap entries without modifying store marks or reclaiming objects. It returns valid reachable heap handles and non-heap children to the caller. Stale or foreign heap handles are ignored, each valid entry is visited once, and failed traversal preserves the previous output. The existing `collect` method consumes this traversal, prepares recycling capacity, then sweeps. A fresh B CMake build and all eight CTests pass; the value-store test verifies aggregate traversal, scalar child reporting, and survival of an unrooted String during traversal alone. Read-only review found no actionable issue.

This supplies a traversal interface, not the combined coordinator or callable storage. No Function field is admitted by this change. The coordinator still needs incremental cross-domain reachability and a prepared sweep boundary for both stores. Allocation-failure injection was not performed; no collection performance claim is made.

### Prepared ValueStore sweep implemented

`prepare_collection` reserves capacity for every heap entry before reclamation. `sweep_traced` validates all supplied heap identities and generations before marking, rejects insufficient capacity or invalid handles, and performs reclamation without allocation. Existing `collect` now follows trace, prepare, sweep. The coordinator must supply complete reachability and prevent graph mutation between tracing and sweeping; this API does not detect every intervening mutation.

Fresh B CMake tests pass all eight cases. The value-store test verifies that a foreign handle rejects the entire sweep without reclaiming an otherwise unreachable String, followed by a valid prepared sweep. An initial test incorrectly called object_get between tracing and sweeping; that operation allocates a COW handle and violated the protocol, so the test now uses non-mutating string inspection. Read-only review approved the reserve bound and no-allocation sweep. Combined closure coordination and callable fields remain unimplemented. No Rust code changed.

1. Establish the coordinator's traversal and failure-atomic sweep interfaces before admitting callable aggregate layouts.
2. Bind Function fields and array elements to owned checked signatures and execution identities. Validate construction, get, set, copy, and indirect invocation through the ordinary runtime operations.
3. Remove the previous unsupported representation rejection only when both storage validation and combined reachability are implemented.
4. Verify escaping Route handlers, handler arrays, sibling mutable handlers, callable/aggregate cycles, independent COW copies, stale generations, wrong owners/signatures, async task results, host retention, and failure cleanup. Force collection while the only root is a Route or handler array.
5. Apply the shared storage contract to each explicitly selected C++ strategy and qualify ordinary application behavior before comparing performance.

HTTP handler registration remains incomplete. No Rust changes are permitted. Application performance remains Unknown. This document is an implementation contract; it does not claim the coordinator or callable aggregate storage is implemented.
