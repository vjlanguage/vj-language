# VJ VM garbage collector architecture design checkpoint

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-25
**Status:** design/evidence gate; no collector behavior changed in this checkpoint.
**Authority:** this document records the GC architecture decision behind the
performance root-cause investigation. It does not add an execution queue or
certify a performance gain.

## Decision problem

Matched ordinary VJBlog runs put VJ roughly 2.6x to 3.0x behind the Node
control in sustained throughput, depending on the request window. A separate
500k VJ diagnostic recorded 140 VM collections and 10.17 seconds cumulative VM
GC elapsed time. GC cost is workload-scale-sensitive: one 100k Time Profiler
capture assigned 49 ms (0.73% of service-owner samples) to sweep, while a
separate 300k capture assigned 514 ms (6.07%). These are different processes,
heap sizes, and capture intervals, so they cannot be added or treated as an
A/B. The newer 100k profile also ranked registry validation and feedback
recording above sweep. Together, the evidence supports continued GC work for
sustained heaps, but does not establish GC as the leading cost at every request
window or prove it is the largest causal component of the Node gap.

The broader profile ranking is recorded in the
[value-boundary redesign](../design/vj-runtime-value-boundary-redesign-2026-09-25.md)
and [request root-cause checkpoint](../design/vj-startup-and-request-performance-root-cause-2026-09-25.md).
GC must be evaluated against both short and sustained service windows; a design
that only improves the 500k sweep count is not sufficient evidence of a general
runtime win.

The implementation must retain VJ semantics and host safety. In particular,
`VjValue` contains direct pointer payloads; callers can receive `VjObj*`, values
cross C/FFI/native boundaries, optimized code embeds or guards object identity,
and task/Promise/runtime subsystems keep values outside ordinary VM stacks.
Moving objects without an end-to-end relocation or pinning contract is not a
valid local collector optimization.

## Current heap versus the standalone `GenGC`

The VM collector is a non-moving, VM-owned heap. Each managed object starts
with `VjObj`, allocations are tracked in the owning `VjGcHeap::objects` chain,
and a collection marks roots/reachable objects before sweeping that complete
chain. The 64 KiB page allocator now reuses dead size-class slots, but that
solves allocator fragmentation; it does not reduce the number of full-heap
mark/sweep traversals.

The separate public `GenGC` implementation has a different contract and
representation: a `GenGCObject` header precedes its payload; it owns a copying
nursery, an old-generation mark/sweep space, large-object space, roots,
remembered-set/card-table structures, and callbacks. The production VM's
`VjValue`/`VjObj` allocator does not call this API. `GenGC` is therefore neither
a compatible collector switch nor evidence that VM values already support
moving collection. Reuse of its source must be selective and algorithmic, not
by wiring its allocator into VJ objects.

## Mature-runtime mechanisms and what transfers

- **V8** records old-to-young references in remembered sets with store write
  barriers so minor collection can avoid tracing the complete old generation.
  V8 also removes barriers for safe initialization stores and scalar/readonly
  values. Its default scavenger copies survivors, which VJ cannot safely
  adopt while direct pointers cross generated-code and runtime boundaries. V8
  also has a non-moving minor mark-sweep collector, a closer comparison for
  VJ. Transfer the remembered-set invariant, not pointer relocation or V8's
  page machinery.
  [V8 GC and write-barrier design](https://github.com/v8/v8/blob/main/docs/heap/garbage-collection.md)
- **Go** makes pointer stores compiler-visible, emits hybrid deletion/insertion
  barriers, and has bulk barrier paths for aggregate writes. This is possible
  because Go's compiler and runtime jointly own pointer-store semantics.
  [Go runtime barrier](https://go.dev/src/runtime/mbarrier.go), [compiler
  write-barrier pass](https://go.dev/src/cmd/compile/internal/ssa/writebarrier.go)
- **Lua 5.4** uses object age and backward barriers that re-gray old tables
  when their contents change. This is a useful alternative to per-slot
  remembered-set entries, but still depends on all relevant writes passing
  through barrier-aware VM operations.
  [Lua collector source](https://github.com/lua/lua/blob/master/lgc.c)

The constraint VJ must solve before choosing among these mechanisms is broader
than the bytecode store opcode. Managed values are written by VM setters,
interpreter operations, baseline/Mid-tier generated code, JSON and DB helpers,
debugger paths, async completion code, and embedding/native APIs. A store that
can put a young pointer into a tenured object must either execute a barrier or
be covered by an explicit, safe rescan/root rule. A partial barrier is a
memory-safety bug, not a performance trade-off.

## Deferred collector candidate, pending inventory closure

The current collector remains **non-moving full mark/sweep** until a safe
generational implementation is fully designed and verified (see
[the integrated runtime-core decision](../design/vj-runtime-value-boundary-redesign-2026-09-25.md#integrated-runtime-core-architecture-decision-2026-09-25)).
The value/ownership boundary decision is already made: the supported embedding
surface will become C++20 opaque scoped/persistent values in the next major API
line. The collector candidate is a **non-moving generational extension**. It
must preserve object addresses and satisfy all of the following before any
implementation begins:

1. Keep young/old/large allocation and age metadata beside stable objects or
   in the VM page index. Do not prefix-shift payload addresses or copy live
   values.
2. Run minor collections over young objects, VM roots, external roots, and a
   remembered set of old owners that may reference young objects. Sweep only
   young objects; promote survivors in place or retain age in side metadata.
3. Keep a full major mark/sweep as the correctness backstop and for old-space
   reclamation. No adaptive threshold or generational speed claim is accepted
   until a real application A/B proves it.
4. Use one owner-aware barrier contract shared by interpreter, baseline code,
   Mid-tier code, runtime helpers, and public mutation APIs. Barrier work may be
   omitted for scalar values and for a provably unpublished young owner.
5. Treat async registries, Futures, task results, runtime feedback, returned
   roots, and FFI-retained values as explicit roots or pinned external owners;
   the collector must not infer these lifetimes from VJ heap layout.

The public-boundary choice is already resolved by the value-boundary redesign:
the supported embedding surface is C++20, and the next-major API line removes
raw `VjValue` and mutable VM object layouts from that surface in favor of
opaque scoped/persistent values and typed callbacks. This follows the
maintained [C++20 embedding contract](../api/cpp20-embedding.md), completed
[native-source migration ledger](../plan/cpp20-native-source-purge-matrix.md),
and [version policy](../project/VERSIONING.md). Current headers include a mix
of C++ and C-linkage declarations; `value.hpp` object functions are exported
C++ symbols, not a stable C ABI. The stale repository guidance that described a
stable C API has been corrected. Accordingly, support for generations must be
designed against the curated opaque next-major API. Do not preserve raw-layout
mutation as a compatibility path or implement a partial barrier in the current
surface.

## Measured existing full-sweep work

The existing sweep now records, at collection boundaries only, total and last
collection objects examined, objects reclaimed, and bytes reclaimed. The
ordinary `vj run vjblog/api.vj` default lane was run with the populated
equivalent fixture at 100,000 requests and concurrency 16; all response bodies
were validated and shutdown was graceful. This was an instrumented diagnostic
run, not a timing claim and not a Node comparison. The harness reports artifact
selection as `unverified` because no startup trace was collected.

This run performed 102 full collections, examined 18,645,648 object-list
entries, reclaimed 8,545,015 objects and 927,712,757 bytes, and ended with
593,710 live objects / 60,151,383 owner-heap bytes. The last collection examined
787,961 entries and reclaimed 358,353 objects. Recorded cumulative GC elapsed
time was 1,372,483 microseconds. These counts confirm substantial repeated
full-list work; they do not establish its share of process CPU or prove that a
generational collector would improve the matched workload.

Raw evidence: VM stats with sweep counters (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-sweep-counters-100k.json`), default-lane run record (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-sweep-default-benchmark-100k.json`).

Profile evidence: the 100k JIT-mapped Time Profiler summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-current-default-xctrace-jit-100k-20260925.summary.json`) and the separate 300k feedback-design profile (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-after-current-300k-feedback-design-time-profile.xml.gz`). Both are diagnostic captures with profiler overhead; use them for hotspot ranking only, not timing claims.

## Reference-store inventory: initial source findings

This is an ownership map, not a closed barrier audit. A repository-wide search
found the following write families; each still needs call-site proof for
publication state, managed owner identity, and whether its backing storage is
VM-owned or merely a native view.

| Store family | Current owners / representative sources | GC implication |
|---|---|---|
| `VjArray::elements` tagged values | Constructors and generic setters in `src/vm/value.cpp`; bytecode writes in `src/vm/interpreter.cpp`; collection helpers in `src/stdlib/array_lib.cpp`; tier helpers in `src/vm/baseline_compiler.cpp` and `src/vm/mid_tier_compiler.cpp`; DB row construction in `src/vm/vm.cpp` | A published old array can receive a young `VjValue`; every mutation API and generated store needs a barrier or a documented owner rescan. Scalar values need no remembered edge. |
| `VjObject::fields` plus managed field names | Generic setters in `src/vm/value.cpp`; interpreter/tier stores; `src/vm/vm_stdlib_json.cpp`; debugger/introspection writes; native frame/object views in `src/runtime/vj_native_runtime.cpp` | Same old-to-young risk. The frame/native-view assignments are not automatically managed heap edges; storage ownership must be established per constructor. |
| Closure/upvalue/interface references | Closure creation in `src/vm/value.cpp`; closure capture installation in `src/vm/vm.cpp`; closing captured slots in interpreter, baseline, and stack/callframe code; interface construction in `src/vm/value.cpp` | Initial unpublished closure/interface construction may omit a barrier only if publication is proven later. Closing an upvalue mutates an already-published GC object and can create an old-to-young edge. |
| JSON wrapper and typed DB sidecar values | Dynamic/static key/value writes in `src/vm/vm_stdlib_json.cpp`; typed-row growth and field writes in `src/vm/vm.cpp` | Both are traversed by the current marker. Their dynamic append/growth paths need barriers if owner objects can outlive inserted values. |
| VM-external roots and registries | VM stacks/globals/returned roots/caches in `src/vm/vm.cpp`; Promise/task/event-loop/net/collection root visitors | These are roots rather than ordinary heap owners. A minor collector must visit these root classes every cycle or maintain a separately correct root protocol. |
| Public embedding writes | `VjArray::elements`, `VjObject::fields`, closure/upvalue and interface members are declared in public `include/vj/value.hpp` | Native clients can mutate fields without a VJ setter. A generational collector cannot assume compiler ownership of every store, unlike Go. This ABI boundary is presently the central design blocker for a complete write barrier. |

`rg` results are useful for triage but do not prove exhaustiveness: stores can
be hidden behind aliases, bulk copies, generated machine code, callbacks, or
public C/C++ clients. The next audit must trace each managed object constructor,
mutation API, opcode/tier emitter, and external mutation contract before a
minor collector is safe. If direct field mutation is supported ABI, either it
must be redesigned/versioned or those externally mutable objects must remain
covered by a correct full-scan rule. A partial barrier is not acceptable.

### 2026-09-25 direct-store classification follow-up

A source-level follow-up traced representative write sites rather than treating
every `elements[index] = value` match as a heap edge. This narrows the blocker:

| Write path | Verified owner and publication status | Consequence for a future barrier design |
|---|---|---|
| `vj_array_set` / append and `vj_object_set_field` in `src/vm/value.cpp` | Canonical mutation APIs can write values into an already-published VM object. The current APIs do not expose a generational barrier contract. | These are suitable central barrier owners only for callers that actually use them. |
| `OP_INDEX_SET` / `BC_A_SET` in `src/vm/interpreter.cpp` | The interpreter writes directly to an existing array after bounds and representation checks. | The opcode implementation must invoke the same owner-aware store operation as public setters. |
| `baseline_array_set` and emitted baseline array-set machine code in `src/vm/baseline_compiler.cpp` | The C++ helper writes directly; the emitted x64 path also stores to the element slot directly. The optimized path cannot inherit a barrier added only to `vj_array_set`. | Baseline code generation needs an explicit barrier/store ABI or must stop emitting raw managed-pointer stores. Stack maps and deoptimization state must remain valid across the call. |
| `mid_tier_array_set`, `mid_tier_object_set`, and lazy-field materialization in `src/vm/mid_tier_compiler.cpp` | Helpers directly mutate existing arrays/objects or publish a lazily loaded field into an existing object. | Mid-tier stores and lazy publication need the same barrier semantics; tier parity is part of collector correctness. |
| Mutating operations in `src/stdlib/array_lib.cpp` | Append, unshift, indexed replacement, reverse, and range fill can mutate caller-owned arrays; slice/concat/map/filter-style result writes construct new arrays before returning them. `shift`/`unshift` also use `memmove`. | Separate mutation of published owners from initialization of unpublished results. A bulk move can change which slots contain young references, so a future card-based barrier must account for the destination range. A blanket rule that all array writes are safe initialization is invalid. |
| `native_json_object_set_value` and `native_json_static_object_set_string_value` in `src/vm/vm_stdlib_json.cpp` | Both include direct writes into ordinary VJ object fields. JSON-wrapper mutation is a separate representation and does not by itself prove a managed `VjObject` edge. | Ordinary object writes must be barrier-aware; wrapper-owned values require a distinct root/ownership classification. |
| `introspection_field_set_state` and debugger field mutation in `src/runtime/introspection.cpp` and `src/vm/vm_debug.cpp` | These are mutation entry points for objects that already exist and may be reachable. | Diagnostic/reflection APIs are part of the mutation surface, not an exemption from the store contract. |
| Typed DB row construction/materialization in `src/vm/vm.cpp` | `VjTypedDbRows::fields` is sidecar storage holding `VjValue`s; materialization later moves values into newly created objects and appends those objects to an existing result array. | The sidecar's GC root ownership must be specified independently. Materialization has both initialization stores and a published-array mutation. |
| Socket/DB/filesystem/process/reflect payload assembly and interpreter literals/slices/variants | The inspected sites allocate a new payload/array/object and fill fields before returning or publishing it. | These stores may omit a generational barrier only if the construction path proves the owner is unpublished until all child references are installed. That proof must cover allocation-triggered collection and temporary rooting. |
| `VjArray::elements`, `VjObject::fields`, closure/upvalue members in `include/vj/value.hpp` | The current public C++20 header exposes writable representation fields; current consumers can bypass every VJ setter. The next-major embedding contract removes these layouts from the curated public surface. | The barrier must cover every internal mutator and generated store. The next-major API closes the external bypass; do not retain a raw-layout compatibility path. |

The native runtime also contains direct writes in `src/runtime/vj_native_runtime.cpp`,
including request-frame views and native dynamic arrays/objects. Those sites are
not yet counted as VJ-heap edges: each must first be mapped to its storage
owner, allocation domain, and root visitor. Treating every native `VjArray`-shaped
view as a VM-managed array would conflate layouts and could introduce invalid
barriers. This follow-up is still a representative source audit, not proof of
repository-wide exhaustiveness; aliases, bulk copies, third-party C++ callers,
and all generated store templates remain in the closure scope.

## Candidate mechanism for design review

The candidate is an **incremental, non-moving generational collector with an
object-level remembered-owner list**. This is a design candidate, not an
implementation decision: it is simpler than a card table, does not relocate
objects, and can be rejected if workload measurements show that root scanning
or remembered-owner rescanning costs more than the full-heap traversal it
replaces.

- Preserve the existing all-object ownership chain for major collection,
  accounting, and destruction. Add separate young and old ownership chains;
  keep generation, age, and remembered-list membership in private `VjObj`
  metadata or an equally direct VM-owned page index. Do not introduce a pointer
  lookup table on every store without evidence that inline metadata is
  infeasible.
- A minor collection stops the owning VM at its safepoint. Visit all explicit
  VM roots and external-root visitors, but trace only young objects. Old
  objects are not recursively traversed from roots. Instead, scan each
  remembered old owner and trace its young children. This is sound only if
  every old-to-young write, including bulk moves and generated stores, records
  the owner before the next minor collection.
- The barrier is owner-aware: when a published old object receives a young
  pointer, add that owner to the remembered list once. Repeated stores by the
  same owner do not allocate or add duplicate entries. Scalar values and
  initialization of a provably unpublished young owner do not enter the list.
  Worker threads must transfer completed values through the owning VM boundary
  before publishing them.
- Survivors remain at the same address. Promote a survivor after a small,
  configurable number of minor survivals. On promotion, conservatively add the
  object to the remembered list for one scan; retain it only if it still
  contains a young reference. Promotion age and the young-byte trigger are
  workload parameters, not language semantics, and must be selected by
  counterbalanced application measurements.
- A major collection traces the complete reachable graph, reclaims unreachable
  objects from both generations, normalizes survivors, and rebuilds remembered
  membership. It remains the correctness backstop and bounds stale remembered
  state. No major scheduling policy is accepted until sustained-service data
  covers both short-lived request objects and long-lived state.
- Add collection-boundary counters for young/old object and byte counts,
  promoted objects, roots by category, remembered owners visited, candidate
  young slots examined, and owners retained or removed from the remembered
  list. These counters are diagnostic only and must not run on every ordinary
  store or request in timed benchmark builds.

An object-level owner list is the first candidate because it has bounded
metadata per object and matches the existing tracing model. It may rescan
unrelated scalar slots in a dirty object. If diagnostics show that this rescan
dominates, compare a field-range/card design with the same workload before
adding card metadata and bulk-store complexity. Do not assume a card table is
faster for VJ's small-object distribution without measuring dirty-owner and
slot counts.

Reject or redesign this candidate if the external-root protocol cannot be
made exhaustive, a mutator cannot publish through a barrier-aware owner
operation, safepoint coordination cannot be proven, remembered-owner and root
scanning fail to reduce ordinary-path CPU, or promotion/major collection
increases tail latency or peak RSS outside the measured baseline spread. In
that case, retain the correct full collector and investigate root-volume
reduction, allocation lifetime, or sweep representation as separate measured
causes.

## Required closure before collector implementation

The next investigation needs authoritative, measured answers to four things:

1. Existing full-sweep examined/reclaimed totals and last-cycle counts are
   recorded. Still needed: marked/retained object counts independent of sweep,
   bytes examined, generation breakdown (there are no generations yet), and
   root slots by owner category captured at the collection boundary. Keep these
   counters diagnostic and collection-boundary scoped; do not add per-request
   or per-allocation instrumentation to timed runs.
2. Every VJ-managed reference store: object fields, arrays, upvalues,
   closures/interfaces, typed DB sidecars, generated code, module/runtime
   caches, Promise/Future/task records, and all C/FFI APIs. Classify each as a
   managed-heap edge, external root, non-GC storage, or scalar.
3. Barrier completeness: for each managed-heap edge store, name its owning
   API/opcode/emitter and test that an old-to-young reference survives repeated
   minor collections, then dies after the owner reference is removed.
4. Baseline economics: use the ordinary default `vj run vjblog/api.vj` lane,
   populated equivalent fixtures, full body validation, graceful shutdown,
   counterbalanced processes, and separate cold source / valid-image startup
   reporting. Retain the Node control's synchronous-SQLite versus VJ async
   database caveat.

The initial diagnostic confirms repeated full-chain traversal occurs at high
volume. Before implementing the candidate, close the store/root inventory,
capture candidate counters in a separate diagnostic run, correlate collection
work with an instrumentation-free CPU profile, and establish a counterbalanced
ordinary-path baseline. A scan count alone does not establish material CPU cost
or a speedup. Before implementation begins, pin the exact V8, Go, and Lua
source revisions used for detailed design review; the links above currently
point to moving upstream branches.

## Acceptance gates

No collector architecture is accepted based on source resemblance or a
microbenchmark. Correctness requires: multi-VM isolation; stale/foreign pointer
rejection; all VM/native value operations; closures/upvalues; arrays and
objects; finalizers/resources; Promise/Future/task roots; FFI/embedding stores;
GC stress; and repeated minor/major collection. Performance requires ordinary
default-path A/B showing reduced process CPU and/or throughput/tail-latency
improvement outside the existing spread, with RSS and peak heap reported. Both
short-lived and sustained services must be measured because promotion and major
collection economics differ by lifetime.

The current evidence does not establish Node-level parity and does not justify
removing the production full collector or enabling `GenGC`.


## 2026-09-26 default-path diagnostics: frequent full collections and rising pause cost

Two ReleaseFast default-lane runs used the same populated mixed-route workload,
concurrency 16, keep-alive, full response-body validation, graceful shutdown,
and `VJ_VM_STATS_FILE`; one served 100,000 requests and the other 300,000.
Enabling VM stats also activates native-result and async-activation counters on
hot call paths. These runs therefore support GC work/count diagnosis only.
Their throughput, process CPU, and readiness values are diagnostic-only, not
product-performance comparisons. The benchmark reports artifact selection as
unverified in both runs.

The 100k benchmark (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-scopefix-default-100k-20260926.json`),
100k VM snapshot (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-scopefix-default-100k-vm-stats-20260926.json`),
300k benchmark (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-scopefix-default-300k-20260926.json`),
and 300k VM snapshot (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-scopefix-default-300k-vm-stats-20260926.json`)
are retained. The compact 8-second Time Profiler summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-current-default-300k-time-profile-summary-20260926.json`)
comes from a separate JIT-map diagnostic capture; its 39.8% owner-thread mark/root
sample share is a hotspot ranking, not a timing comparison.

Reproduction from the repository root (repeat with `BENCHMARK_REQUESTS=300000`
and matching output paths for the longer window):

```bash
BENCHMARK_OUTPUT=/tmp/vj-gc-scopefix-default-100k-20260926.json \
BENCHMARK_ROUNDS=1 \
BENCHMARK_REQUESTS=100000 \
BENCHMARK_CONCURRENCIES=16 \
BENCHMARK_POPULATED_FIXTURE=1 \
BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN=1 \
VJ_VM_STATS_FILE=/tmp/vj-gc-scopefix-default-100k-vm-stats-20260926.json \
node scripts/benchmarks/run_vjblog_api_baseline.mjs
```

| Measure | 100k requests | 300k requests | Normalized or scope note |
|---|---:|---:|---|
| VM full collections | 1,537 | 4,402 | 15.37 vs 14.67 per 1,000 requests |
| Swept-object examinations | 17,029,404 | 48,601,611 | 170.3k vs 162.0k per 1,000 requests |
| VM GC elapsed time | 1.190 s | 17.453 s | 11.90 vs 58.18 ms per 1,000 requests |
| Final live VM objects | 8,030 | 7,543 | Similar end-of-process live sets |
| Final managed VM bytes | 866,552 | 823,923 | Similar end-of-process live bytes |
| Process-wide managed bytes allocated | 880.8 MB | 2,523.7 MB | Includes object headers and auxiliary buffer growth |
| Process-wide managed bytes freed | 880.0 MB | 2,522.9 MB | Totals now balance against current live managed bytes |

The frequency and sweep work scale nearly linearly with request count, and the
final live VM heap remains similar. However, measured VM GC elapsed time per
request is about 4.9 times higher in the longer run, while sweep examinations
per request and objects examined per collection remain similar. This indicates
that sweep-list size alone does not explain the cost. Root enumeration,
reachable-graph traversal, cross-thread lock waiting, or another per-collection
cost that grows during sustained service remains unmeasured. The separate
profile's leading frames (`for_each_root_locked` and `vm_mark_value`) point to
root visitation and marking as the first mechanisms to instrument; they do not
identify which of these mechanisms explains the window-length effect.

The preceding 100k populated snapshot from before the Future ownership fixes
reported 102 collections and 638,762 live objects, compared with 1,537
collections and 8,030 live objects in the current 100k snapshot. The current
300k run reported 4,402 collections and 7,543 live objects. This is consistent
with ownership cleanup removing a large retained population and exposing a
high-frequency full-collection regime under the existing 1 MiB minimum and
post-collection `2 * live_bytes` threshold. The old and new binaries were not
counterbalanced with identical artifact identity, so the ownership fix's
causal contribution remains strongly indicated but not isolated.

A stats-schema audit also found that the prior `total_gc_time_us` field was
process-wide while `gc_collections` was VM-specific. The runner now adds
`vm_gc_time_us` from `VjVMStats::gc_total_time_us`; these new snapshots show it
matches the process total in the captured runs. The allocation counter audit
fixed a separate mismatch: `total_allocated_bytes` previously omitted managed
buffer growth, which made historical free totals exceed allocation totals.
Do not use pre-fix allocation totals as workload allocation rates.

The current architecture hypothesis is therefore narrower but still not fully
proven: low post-fix live memory drives frequent full-heap collections, and
sustained runs accumulate additional per-cycle mark/root cost not represented
by the sweep counters or final live-set size. Do not restore leaked references,
raise the threshold in isolation, or implement a partial remembered set. First
measure root counts by family, marked-object counts, Promise registry size and
lock wait, and GC phase time per collection across both windows. Then choose
between a non-moving generational collector, improved root publication/indexing,
or a broader allocation/lifetime redesign based on which cost scales. Every
candidate must close the full store-barrier and root-ownership contract before
implementation.

### Cross-runtime design implications

V8's documented generational hypothesis and scavenger design avoid tracing the
old generation on each young collection by recording old-to-young references
with write barriers. This is a plausible mechanism for VJ because its profile
points to repeated full-root marking and the heap is dominated by high object
churn. V8's moving evacuation cannot be copied directly: VJ exposes stable
`VjObj*` addresses across VM, generated code, and native boundaries. A
non-moving young mark-sweep design with a complete remembered-set protocol is
the nearer candidate. V8 also documents the trade-off: survivor-heavy young
heaps can make scavenges expensive, and remembered roots themselves need
balanced work distribution.

Go's GC guide frames collection pacing as a CPU-versus-memory trade-off and
includes GC roots in its heap goal. That reinforces why changing VJ's fixed
minimum threshold is not a root-cause solution: the policy must account for
live heap, root scanning work, allocation rate, and memory limits. Lua's
backward barrier is another design family worth comparing, but it also relies
on all relevant mutations obeying barrier invariants.

Primary sources: [V8 generational GC overview](https://v8.dev/blog/trash-talk),
[V8 parallel scavenger design](https://v8.dev/blog/orinoco-parallel-scavenger),
[Go GC guide](https://go.dev/doc/gc-guide), and
[Lua 5.4 collector source](https://www.lua.org/source/5.4/lgc.c.html).

### Design gate

Do not implement a collector change yet. Close these evidence gaps first:

1. Record compiler/runtime build identity, selected startup artifact, baseline
   and mid-tier settings, and the exact VM configuration alongside every GC
   snapshot.
2. Explain why VM GC time per 1,000 requests rises from 11.9 ms at 100k to
   58.2 ms at 300k while collection frequency, sweep work, and final live-set
   size stay similar.
3. Add per-collection histograms for mark roots by family, marked objects,
   Promise registry size and lock-wait duration, bytes allocated since the prior
   collection, and mark/sweep duration. Keep measurement overhead out of
   ordinary timing runs.
4. Inventory and prove a common write-barrier contract across interpreter,
   baseline, mid-tier, runtime helpers, async/DB completion, and the curated
   embedding API. The current public raw-layout surface cannot be allowed to
   silently bypass a remembered set.
5. Compare a non-moving generational design against the existing full collector
   using identical correctness tests and the ordinary product benchmark. Report
   latency, CPU, RSS, collection work, and first-request behavior separately.

This is an evidence and design checkpoint. It does not authorize a threshold
change, a partial write barrier, or a claim that the generational candidate is
already proven to close the Node.js performance gap.

### 2026-09-26 root-scan complexity finding

Source inspection found a second candidate cost inside mark-root enumeration,
separate from full-heap sweep. In `src/vm/vm.cpp`, the physical value-stack
loop checks every slot against the active baseline-frame chain. For each
candidate frame it walks that chain again to detect overlapping windows. A
subsequent interval loop repeats frame validation and overlap checks against
both the baseline chain and generic call frames. The source therefore contains
work proportional to stack slots multiplied by frame depth and, for overlap
validation, another frame-depth factor. This establishes an avoidable
worst-case complexity in root enumeration; it does not establish that the
measured HTTP workload has enough live stack slots or baseline frames for this
path to explain its GC-time growth.

The prior 100k/300k diagnostic comparison remains unresolved: VM GC time was
11.90 ms versus 58.18 ms per 1,000 requests even though collection and sweep
rates and final live sets were similar. Existing profiles rank marking and
Promise-root traversal as candidates, but their captures were separate
diagnostic processes and cannot quantify this stack algorithm's contribution.
Do not change the collection threshold or collector policy based on this
finding alone.

The design direction is to make root ownership explicit at activation
publication, then enumerate each root class once at a safepoint. The collector
must not rediscover frame ownership by comparing every physical stack slot to
every frame. Before implementation, the design must specify how interpreter
operand ranges, generic call frames, baseline locals, precise JIT maps, scalar
bitmap slots, re-entrant/overlapping activations, return roots, and malformed
or stale frame metadata are represented and validated. Overlap must remain
conservative for correctness, but detection belongs in bounded frame/range
normalization rather than a slot-by-frame nested scan. The implementation
must avoid allocating collector metadata during collection or define a
preallocated bounded representation with a verified capacity/failure rule.

This direction follows the explicit frame/safepoint-root model in mature
runtimes without copying their machine-stack assumptions. V8 uses frame
iterators and safepoint tables to determine roots for each active tier ([V8
stack-walking design](https://chromium.googlesource.com/v8/v8/+/main/docs/runtime/stack-walking.md));
Go snapshots root classes and schedules stack roots as explicit mark jobs
([Go root preparation](https://go.dev/src/runtime/mgcmark.go#L105)). Both
separate identifying a frame/root range from scanning its pointer-bearing
slots. VJ's value stack is VM-managed, so the applicable principle is
activation-owned root maps and a single-pass visitor, not copying native stack
walking or Go's concurrent collector.

The next evidence step is an opt-in diagnostic capture that reports, per GC
cycle, physical stack slots, active baseline frames, overlap comparisons,
validated root windows, stack/frame roots visited, Promise registry entries
examined, and mark versus sweep elapsed time. Collect a distribution across
matched 100k and 300k ordinary HTTP runs, with artifact identity and tier
settings recorded. Diagnostic timings remain excluded from performance
claims. Only if counts and samples establish material root-enumeration cost
should the explicit activation-root redesign proceed to implementation; then
rerun VM correctness and the ordinary Node-equivalent benchmark.

#### Diagnostic contract for the next capture

The current `VjVMStats` reports total/max collection time and pause buckets;
the application stats writer adds sweep totals. It does not separate marking
from sweeping or count root-enumeration work. Add an opt-in, VM-owned diagnostic
snapshot, enabled once at VM creation and read only at the final stats boundary.
When disabled, no counters, clocks, environment lookups, or root-path branches
may be added to ordinary collection. When enabled, the record must include:

- mark and sweep elapsed time per completed collection, reported as count,
  total, maximum, and fixed histogram buckets;
- stack slots considered, active baseline frames, frame-chain comparisons,
  overlap comparisons, valid precise windows, and skipped physical slots;
- values submitted to marking, unique objects marked, and outgoing references
  traversed, separated by root family where practical;
- Promise registry records and pending jobs examined, owner matches, callback
  visits, and time waiting to acquire the Promise root lock versus time holding
  it while visiting roots;
- collection count and allocated bytes since the preceding collection.

Counters must be cycle-local while collecting and merged into VM totals once
the cycle completes, so failed or reentrant collection cannot publish a
partial sample. Promise instrumentation must measure lock acquisition and
locked traversal separately; a single elapsed interval would conflate
contention with registry size. The runner must label these records diagnostic
and retain the exact binary identity, ordinary `vj run` selector decision,
startup artifact identity, tier settings, and benchmark contract result. The
first capture may use one run per size to obtain work counts, followed by
counterbalanced repeated captures only if those counts identify a material
scaling candidate. It must not use instrumented throughput as a speed claim.

#### Root representation design constraints

The current baseline frame has a physical `slots` span, `local_count`, a
published JIT spill-root span, a scalar-slot bitmap, and an authority mode.
The collector must preserve these semantics while replacing ad hoc overlap
recovery. A candidate root-set design must explicitly answer:

1. Which activation owns every physical slot at each safepoint, including
   interpreter re-entry and continuation frames?
2. Whether a frame publishes a complete root map or only a subset, and how
   stale stack values are excluded without losing borrowed arguments or
   deoptimization roots.
3. How overlapping spans are detected once, how ambiguous spans fall back to
   conservative marking, and how each fallback is bounded.
4. How frame publication and retirement stay paired through normal return,
   exceptions, await parking/resume, OSR, deoptimization, and native helper
   calls.
5. How root maps remain valid if value-stack storage grows, moves, or is
   reused, and how collector scratch storage avoids allocation during GC.
6. How root ownership is isolated per VM and synchronized with external
   Promise/Future/task owners without holding a global registry lock during a
   long recursive object traversal.

Do not select a sorting scratch array or a cached interval index just because
it shortens the current loop. Its publication cost, capacity/failure behavior,
invalidation, and worst-case complexity must be compared with deriving
disjoint root ranges from the authoritative activation model.

#### Two-pass stack scan semantics

The two physical-stack passes cannot be collapsed by deleting either loop in
isolation. The first pass handles local-window authority per slot: mode 1 skips
the published local span, while mode 2 skips bitmap-designated scalar slots
and marks the remaining VJ values. The later range pass handles generic
call-frame overlap conservatively and scans physical ranges outside accepted
precise windows. The second pass therefore protects correctness when a
baseline window overlaps generic frame storage, and it excludes an entire
accepted window after the first pass has handled its live local values.

However, for every physical stack range outside accepted precise windows, the
first pass already submits each value to `vm_mark_value`, and the later range
pass submits that same range again. Mark bits make the second object traversal
semantically idempotent, but the value classification and marker call are
repeated. In an execution with no accepted precise windows, the full physical
stack is visited by both passes. This is source-proven duplicate root work; its
request-level CPU share still needs measurement. Any replacement must combine
per-slot mode-2 scalar handling, frame-window exclusion, and generic-frame
overlap fallback into one root enumeration so each physical value is
classified at most once. Regression coverage must retain the existing
precise-local reclamation, neighboring-root retention, malformed-window
fail-closed, nested-window, and stack-growth overlap cases.

#### Single-pass root enumeration design

Do not perform a per-slot walk of the baseline chain and then a second interval
walk. Normalize the active root description once at the VM safepoint:

1. Enumerate valid precise baseline windows and generic call-frame slot
   addresses into VM-owned scratch storage. Validate VM identity, alignment,
   stack bounds, `local_count`, `slot_capacity`, root count, and root pointer
   before admitting any precise window. Keep the current generic-frame
   exemption only when both `slots` and `closure` identify the same activation.
   In mode 2, a missing `jit_roots` pointer makes the whole window
   non-authoritative even when `jit_root_count` is zero; the physical range
   must then be scanned conservatively. Mode 1 may represent an explicitly
   published empty root set.
2. Sort the precise windows by stack offset. Mark every window participating
   in an overlap component as non-authoritative; preserve the conservative
   physical stack scan for that component. A generic call-frame start inside a
   precise window also makes that window non-authoritative, matching the
   existing fallback rule. Do not infer a disjoint range from a frame pointer
   that is outside the validated physical stack.
3. Walk the physical value stack once in increasing slot order. Outside
   accepted precise windows, mark every slot. Inside a mode-1 window, skip the
   physical slot because its published root list is authoritative. Inside a
   mode-2 window, skip bitmap-designated scalar slots and mark all other
   physical values. Explicitly published JIT roots, return roots, closure
   roots, and deoptimization roots continue through their existing visitors.
4. Keep malformed or overlapping windows conservative. If scratch capacity
   cannot be established before collection, run the existing conservative
   enumerator for that collection and record the capacity failure; never drop
   roots or allocate through the VJ heap while collecting.

The expected work becomes O(F log F + G log G + S), where F is active
baseline-frame count, G is generic call-frame count, and S is physical stack
slots. The current slot-by-frame overlap checking can approach O(S F^2), and
the accepted-range pass adds repeated scans. This is a complexity target, not
a speedup claim. The scratch descriptor must be small, per-VM, owner-thread
confined, and grown before frame publication; stack relocation does not
invalidate it because addresses are rebuilt from live frame descriptors at
each collection. Centralize baseline-frame publication/retirement so scratch
capacity and active-frame lifetime cannot diverge across normal return,
exception, await, OSR, and deoptimization paths. The current stack has a
64-Ki-slot limit, but valid precise frames and empty-local frames have
different bounds; do not assume `VJ_FRAMES_MAX` bounds the baseline chain.

#### Implementation and current evidence (2026-09-26)

The production collector now constructs this normalized plan in per-VM scratch
storage and uses it for physical-stack marking. Scratch capacity is requested
before a baseline frame is published. If capacity is unavailable or frame
metadata cannot be collected completely, the collection uses the conservative
enumerator. The collector does not allocate from the VJ heap while building a
root plan. Existing GC tests cover precise-local reclamation, neighboring-root
retention, malformed windows, nested windows, and interpreter overlap.

The `test-vm` target passed 437/437 tests, and a `ReleaseFast` build completed.
An instrumented ordinary VJBlog run validated 100,000/100,000 response bodies
and shut down gracefully. Its VM snapshot recorded 1,467 collections, 1,467
normalized plans, zero conservative fallbacks, 823,854 physical slots
classified, and 395 normalized windows. These counts confirm that the ordinary
workload exercised the normalized path. Because VM statistics were enabled,
this run's timing is diagnostic only.

An uninstrumented 300,000-request run also validated every response body and
shut down gracefully. It recorded approximately 51.08 seconds of process CPU
time in one run. The runner reported artifact selection as unverified, and
there was no counterbalanced prior-implementation control. This result is a
workload smoke measurement, not evidence of a speedup or Node.js parity.

A separate 8.28-second Time Profiler interval on the same 300,000-request
ordinary workload sampled 8,603 service-thread rows. It observed collector,
marking, sweeping, and object-registration work, alongside SQLite execution,
allocation, and runtime-feedback work. Some generated native frames were not
symbolized, and this short diagnostic interval is not a whole-run cost profile.
It does not establish that physical root scanning is the dominant application
bottleneck. The current implementation is therefore validated for exercising
the intended path and preserving the existing GC suite, but its end-to-end
performance contribution remains unmeasured. Any performance claim still
requires an equivalent, counterbalanced comparison with verified artifact
selection and diagnostics disabled.

One correctness-design gate remains open: add a test-only reference enumerator
that compares selected physical slots and explicit roots with the normalized
plan across generated valid, invalid, nested, overlapping, and foreign-VM frame
combinations. The existing behavioral tests do not provide that exhaustive
set comparison. The normalized-plan implementation should not be considered
fully accepted until this comparison and the ordinary-path performance study
are complete. Diagnostic counters may report normalization work and unique
physical slots classified, but their timing is not eligible for performance
claims.


### GC byte-counter audit: managed allocation totals now include buffer growth

The counter mismatch was confirmed in `src/vm/value.cpp`: base object
allocation called `vj_gc_diagnostics_note_alloc(size)` separately, while
managed array/object/closure buffer growth updated `obj->allocation_bytes`
and `gc_total_bytes_add(extra)` without incrementing diagnostic allocation
bytes. Object retirement reported the full per-object byte reduction through
`vj_gc_diagnostics_note_free`. This made historical `total_allocated_bytes`
and `allocation_rate_bytes_per_sec` too small and allowed `total_freed_bytes`
to exceed `total_allocated_bytes`.

The accounting root was fixed by moving the diagnostic allocation increment
into `gc_total_bytes_add(size)` and removing the two duplicate base-object
notifications. The focused `vm_gc_diagnostics_count_embedded_array_storage_once`
regression verifies that an array's object header plus element buffer are
counted exactly once on allocation and retirement. `zig build test-vm`
passed 437/437. Follow-up 100k and 300k default-lane diagnostic snapshots both
have allocated bytes greater than freed bytes. Their process-wide allocated
minus freed deltas exceed the owner VM live bytes by the same 506 bytes in both
runs, so the residual global/null-owner live bytes still need attribution.
Current values are recorded in the
100k VM snapshot (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-scopefix-default-100k-vm-stats-20260926.json`)
and 300k VM snapshot (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-scopefix-default-300k-vm-stats-20260926.json`).
These counters describe cumulative process-wide managed bytes, not system
allocator traffic or resident memory. The fix makes future allocation totals
usable; it does not repair historical snapshots or provide a standalone
performance gain.

### Per-VM versus process-wide time counter scope

A stats-schema audit found that `gc_collections` comes from the selected
`VjVMStats`, while the existing `total_gc_time_us` comes from process-wide
atomics in `VjGcDiagnosticSnapshot`. Pairing them created a VM collection
frequency with a process-wide time numerator. The runner now preserves the
existing process-wide field for continuity and adds `vm_gc_time_us` from
`VjVMStats::gc_total_time_us`. This allows new records to pair VM collection
counts with time spent in the same VM. The 100k and 300k post-fix snapshots
contain both fields. This is an observability correction only; no runtime
collection behavior changes.
