# VJ startup and request performance: root-cause design checkpoint

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** GC page reuse and process-wide allocation-observation-chain removal are implemented. Regression tests, ReleaseFast builds, ordinary-path diagnostics, and counterbalanced workloads are recorded below. The latest mixed-route experiment observed Node's eight-worker control at 4.07x VJ throughput and VJ at 1.93x Node CPU per validated response, but a later audit found a health-route mismatch: the measured VJ source performed up to ten filesystem `stat` calls per health request, while Node performed four. These numbers are diagnostic observations, not an equivalent-workload performance conclusion. The source tree was also dirty, so this is not a frozen-release result. Separate profiles show VJ's DB executor threads mostly waiting while its owner thread remains active; they do not establish a stage-level cause. The default timed runs lack per-run selector traces. A separate same-build run confirmed linked-image admission, but earns no timing credit. The value/owner/root redesign remains the correctness-driven migration for the distinct generic-tag provenance defect and is not claimed to close the Node gap. No request-runtime redesign is accepted until the async work stages are separately attributed and a complete cross-layer design selects the owning mechanism.

**Evidence:** health-equivalent calibration (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/health-equivalent-calibration.json`), raw runs, and CPU sample (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/vj-request-cpu-sample.txt`). Diagnostic runs and uninstrumented timing runs are explicitly distinguished below.

## Warm artifact dependency-closure defect (2026-09-26)

A new ordinary-path correctness reproduction uses a small entry that imports
`std.reflect` and calls `reflect.typeId(42)`. The first `vj run` succeeds. An
immediate second invocation can accept a run-cache manifest, load an entry
with zero dependency initializers, and fail with `Undefined variable
'stdlib/std/reflect.vj::typeId'`. After the detached producer completes, both
the ordinary warm selector and a direct run-cache diagnostic succeed. The
focused check is `scripts/checks/runtime/check_vj_warm_reflect_dependency.py`.
This is a transient publication defect, distinct from the server launcher's
hardcoded capability mask.

Source execution passes a semantic module loader into `run_execute_bc_module`.
The VM can materialize a qualified imported module on demand through that
loader. Warm manifest execution calls the same function with no loader. Its
linked entry must therefore contain the complete executable import closure,
including initializers and function bodies. A manifest that validates source
fingerprints but omits an executable dependency is not a complete artifact.
The diagnostic trace narrows the boundary. The first run loads the installed
`modulePackEntry.vj` bytecode image (1,831 functions) beside the three-function
entry, then starts a detached cache prewarm. The producer's module-only stage
publishes `entry.manifest` when no older manifest exists, even when the same
process is configured to continue into complete entry linking. An immediate
second run can therefore select the intermediate manifest while its entry
points to a three-function candidate with no executable dependency owner.
The final entry-preparation stage later writes the complete manifest and
artifact; waiting for that stage makes the reproduction pass. This is a
publication-order race, not evidence that the settled linked product always
omits `std.reflect`.

The chained producer must publish the entry manifest only after complete
linking and artifact validation. The module-only stage may publish its own
content-addressed module records, but it must leave the entry manifest
unpublished until the executable closure exists. The loader should also
validate qualified-symbol ownership before marking a cache hit, so old partial
manifests fail closed. The immediate two-process race and the settled warm
path are separate acceptance cases; neither may depend on a source-backed
resolver to complete a cache hit.

The producer now suppresses the module-only entry-manifest write when entry
preparation is chained. The complete entry stage remains the publication
owner. An isolated ReleaseFast build succeeded, and the focused check passed
12 consecutive fresh temporary workspaces. Each trial exercised an immediate
second ordinary invocation, a settled ordinary warm invocation, and a direct
run-cache diagnostic after producer completion. This verifies the observed
publication race under those trials; a separate loader-side executable-closure
validator is still needed to reject older malformed artifacts in general.

### Executable-closure admission design

The existing linked artifact format has an ordered initializer list and a
merged function table. The linker rejects duplicate canonical function names,
but it does not record which statically qualified references each module
requires. The warm loader can therefore verify that function bodies exist
without proving that every imported function or global has an executable
owner. A manifest listing source dependencies is insufficient: source identity
and executable-symbol resolution are different contracts.

The compiler should emit a versioned required-symbol table from resolved IR
references. Each record needs symbol kind, canonical defining module identity,
declaration identity, and the required call/value contract. The linker should
resolve those records against the provided-symbol tables of its input modules,
record exactly one owner for each static reference, and validate initializer
predecessors for imported globals. The resulting linked artifact should carry
the resolved closure summary and a digest binding it to the function table,
initializer order, dependency artifact identities, and compiler ABI. The
loader validates that summary before execution. Split images validate the
same relation across the admitted module set. Dynamically constructed names
remain dynamic lookup operations and are outside this static closure; their
failure is a runtime result under the language contract.

This data belongs to compiler-owned, immutable artifact storage until the
linker publishes a complete generation. The loader creates process-local
module/function handles only after all references and initializers validate.
No partial table or pointer from a producer process crosses that boundary.
Concurrent producers publish to private generation paths and atomically move
one complete manifest into view. A missing, duplicate, mismatched, or
unresolved required symbol rejects the artifact and returns to authoritative
source compilation; it never becomes a deferred first-request compiler job.
Older artifacts without the required-symbol schema must be rebuilt under a
new artifact format version.

The [Go specification](https://go.dev/ref/spec#Import_declarations) makes
imports dependency relations and specifies dependency-first, once-only
package initialization. The [JVM linking specification](https://docs.oracle.com/javase/specs/jvms/se25/html/jvms-5.html)
uses symbolic references that resolve against a defining class before their
instructions can rely on runtime entities. These are different runtime
models, but both avoid treating a source-file list as proof that a referenced
definition is executable. VJ should adapt the symbolic-reference and ordered
initializer invariants while preserving its content-addressed artifacts and
lazy function bodies. The cost is an artifact schema change and a bounded
link/load validation pass; the benefit is rejecting incomplete warm images
before user code runs.

Acceptance requires a deliberately incomplete old-style entry with a valid
source fingerprint to fail admission, a complete image to execute the
`std.reflect` fixture on an immediate and settled ordinary rerun, dependency
edits to invalidate only the affected closure, and VM/native parity. Measure
the validation cost as part of ordinary warm `vj run` startup. Do not count
this correctness design as a performance gain without an equivalent Node
control and the full product benchmark.

## Current request-path evidence and priority (2026-09-26)

The newest isolated ReleaseFast build from the current working tree completed on
2026-09-26. Five uninstrumented, counterbalanced mixed-route pairs, with
300,000 requests per process and full response validation, measured median
throughput of 9,692 req/s for ordinary VJ versus 39,457 req/s for the Node
worker control. Median process CPU per response was 127.7 µs versus 66.1 µs.
The source tree was not frozen, timed selector choice remains unverified, and
the health-route filesystem work was not equivalent. The measured ratio must
not be used as an equivalent-runtime performance conclusion.
A separate same-binary default-lane diagnostic selected a linked image with no
source frontend events. A five-second sample of the actual VJ server child
again showed distributed object-registry, mutex, feedback, memory, and tier
work. Its timing is excluded from the paired comparison. The independent
[current baseline record](../research/evidence/vj-current-mixed-baseline-2026-09-26/README.md)
preserves per-run data, binary identity, selector counts, and the CPU sample.

A same-build concurrency diagnostic kept the populated mixed workload and
validated every response. Three alternating-order pairs at concurrency one
measured median VJ/Node process CPU of 128.5/68.3 µs per response and
throughput of 5,973/11,334 req/s. Three pairs at concurrency four measured
131.0/63.1 µs and 10,131/32,138 req/s. Single-pair controls at concurrency
16 and 64 show VJ near 10,000 req/s while its p95 rises; they are directional
only. The repeated concurrency-one CPU gap rules out an explanation based
solely on high-concurrency queueing. VJ's early throughput plateau makes
owner-path saturation a candidate, but this curve does not apportion owner
CPU between VM calls, value checks, HTTP framing, Promise activation, and
database handoff. The next decision requires stage attribution on the ordinary
listener path. A later source-level HTTP integration diagnostic showed that
this build used the VM owner loop when the native provider was unavailable;
the measurement must not be described as an integrated-native listener run.
The existing `VJ_HTTP_PROFILE` takes a global
mutex and emits per-operation text, so its timing is not suitable for that
decision. Design a bounded, owner-local and worker-local aggregate diagnostic
with explicit operation identity and lifecycle before changing dispatch or
adding VM execution workers. The [request-stage attribution design](vj-request-stage-attribution-design-2026-09-26.md)
specifies its boundaries, ownership, failure behavior, cost limits,
migration, and acceptance gates.

The latest mixed-route JIT self-attribution capture maps generated-code ranges
to native profile leaves over 8.473 seconds of owner-thread sample weight.
Its largest individual native leaves are distributed: mutex unlock slow path
256 ms (3.02%), runtime call-feedback recording 200 ms (2.36%), tiny
allocation 197 ms (2.33%), registered-object validation 193 ms (2.28%),
`memmove` 187 ms (2.21%), free 180 ms (2.12%), operation-map lookup 168 ms
(1.98%), baseline tier invocation 166 ms (1.96%), and scalar-call mismatch
checking 135 ms (1.59%). These are sampled CPU weights, not operation counts
or counterfactual savings. Related native leaves may belong to one larger
mechanism; do not add them as an end-to-end speedup estimate.

The top mapped VJ generated-code leaf, `findMatchedRouteIndex`, has 29 ms
(0.34%) of self sample weight in this capture. No individual mapped VJ
function dominates the owner profile. That weakens a single-source-function
or route-loop explanation, but it does not prove that VJ code itself is
cheap: the profile has limited address coverage, and inclusive listener and
startup frames cannot be treated as request-exclusive work.

The linked profile summary records its execution mode and artifact selection
as unverified. A separate boundary-attribution capture verifies linked-image
selection and no source parse, but it is also diagnostic-only and is not the
same self-attribution run. Keep these evidence lanes separate. Neither
profile timing nor its attached 11,982 req/s diagnostic benchmark is valid
for a product performance claim.

The independently counterbalanced mixed-route timing set remains the
strongest product evidence: 300,000 populated requests per process, full
response validation, concurrency 16, graceful shutdown, and ordinary VJ
selection; its median was 10,633 req/s for VJ versus 42,086 req/s for Node's
eight-worker control, with VJ using 1.845x process CPU per validated response.
The default timed rounds lack per-run artifact-selection traces, so the
separate selector diagnostic does not retroactively prove selector choice in
those timing rounds. This is a workload-specific 3.958x throughput gap, not
a language-wide parity result.

**Priority decision:** keep the owner-thread request/runtime path as the
highest-level performance investigation, but do not select a standalone route,
GC, Promise, or async-activation rewrite from inclusive stacks or one profile
leaf. The next change needs a same-build, ordinary-path counterfactual for a
cross-cutting candidate (trusted internal value provenance or stable feedback
site identity), then a counterbalanced product A/B. Any such candidate must
be evaluated against the distributed profile cost and the full request/async
correctness contract. Startup remains a separate track: linked-image
application readiness is competitive in the measured fixture, while
source-cold startup is still materially slower and lacks complete stage
attribution.

## What current measurements say

The benchmark audit found two flaws in the previous measurements: the Node `/health` control performed weaker predicates than VJ, and the runner enabled expensive startup tracing by default. The old timing summaries are therefore retained as historical diagnostics, not accepted as uninstrumented ordinary-path comparisons. Startup trace is now opt-in and separately used to prove artifact selection.

The calibrated workload now checks the same fixture-backed response bodies and HTTP statuses, the same mounted-directory readiness, and the same health predicates: required tables, migration version 1, admin role, published posts, and nonempty site title. Both implementations return and validate all corresponding public fields. VJ uses the ordinary default `vj run` selector; a separate trace-only default run confirms linked-image selection and no source parse. Five uninstrumented ReleaseFast runs, 3,000 requests per run at concurrency 16, produced these medians:

| Measure | VJ default | Node control |
|---|---:|---:|
| Readiness | 32.70 ms | 62.12 ms |
| Throughput | 6,729 req/s | 17,756 req/s |
| p95 request latency | 3.748 ms | 1.522 ms |
| Process CPU per 3,000-request run | 930 ms | 230 ms |
| RSS | 83.84 MB | 93.11 MB |

All ten timing runs validated 3,000/3,000 response bodies, returned HTTP 200 for every workload request, and shut down gracefully. This application/workload shows VJ's restored-artifact readiness is faster than the Node control, while steady-state throughput is about 2.64x lower and p95 about 2.46x higher. The comparison is materially better calibrated than the earlier one, though it is not a claim of universal language-level parity: Node uses synchronous `node:sqlite`, while VJ deliberately performs SQLite work through its async worker/pool path; the control also models unmeasured application routes with the same registration graph rather than implementing their business logic.

Five counterbalanced paired Mid-tier off/on runs using the identical workload found median throughput 6,822 req/s off vs 6,798 on (on 0.35% lower), p95 3.489 vs 3.663 ms (on 5.0% higher), process CPU 490 vs 920 ms (on 87.8% higher), and RSS 67.13 vs 83.77 MB (on 24.8% higher). This is evidence of high tier cost and no measurable short-window benefit on this workload. It does not justify changing the product default: the tier must be made correct and its compile work redesigned or admitted according to value, then validated on short- and long-lived programs.

Five uninstrumented source-cold runs measured VJ median readiness at 293.687 ms versus Node at 56.261 ms (~5.22x); the same body/status/graceful checks passed. Thus complete artifact restore is already in range for this app, while the no-valid-artifact source path remains substantially slower. Per-stage decomposition is required before attributing the gap to parsing, semantic analysis, artifact publication, or another frontend stage.

The older 100k-request CPU sample showed `vj_interpret` only as an inclusive ancestor: the outer application frame enters the blocking server loop. That is not evidence that each route request executes in the interpreter. Top-of-stack samples included Mid-tier `GraphBuilder`, frame/feedback observation, allocation/free, and environment lookup. Sampling does not provide full weighted attribution. The clean tier A/B now independently confirms material process CPU/RSS cost, but causal localization among repeated rejection attempts, compile graph expansion, worker scheduling, and request dispatch still needs a fresh trace/profile matched to the current build.

### Long-run tier economics and current request stack

The first 100k comparison had only three rounds and an unbalanced order. It is superseded by five counterbalanced pairs at concurrency 16 (fixed seed `20260828`, three off-first and two on-first). Mid-tier off/on medians were 6,854/7,799 req/s (+13.8%), p95 2.168/2.011 ms (-7.3%), CPU 16.38/16.45 s (+0.4%), and RSS 1.304/1.272 GB (-2.4%). Every run validated all bodies and exited gracefully. The long window repays tier cost in this workload; this rules out a global tier disable and points to admission/amortization, while remaining short-versus-long behavior must be measured separately.

Five corresponding clean Node runs measured 23,671 req/s, 1.207 ms p95, and 4.41 s process CPU. Mid-tier-on VJ therefore remains about 3.03x behind in throughput and 1.67x higher in p95. The tier improves VJ itself but does not explain or close the whole language/runtime cost. The initial three-round data remains in the evidence folder but is explicitly superseded in the calibration JSON.

### Owner-correct heap evidence

The first 100k stats snapshot reported zero heap/live objects because `gc_diagnostics_fill_from_vm_impl(vm, ...)` called value-memory accessors that consult thread-local `vj_vm_current()`. At application shutdown, the requested VM is still alive but is no longer the thread-local current VM. The diagnostic therefore read the process fallback, not the supplied VM. This was a measurement defect, not evidence of a zero-sized heap.

The first owner-aware snapshot queried live object bytes correctly but did not include reserved GC pages. A follow-up clean ReleaseFast run added owner-specific page metrics and validated 100,000/100,000 response bodies plus graceful shutdown. It reported 59,046,268 live heap bytes and 583,531 objects, but 14,540 live GC pages reserving 937,422,880 bytes; bump high-water usage was 936,396,328 bytes and direct allocations were zero. Therefore about 878 MB of reserved page space is dead-object holes and page overhead, not live objects. `page_acquisitions == page_count` means none of these pages had become empty enough to release. Per-type survivors include 170,028 JS Promise wrappers, 265,907 strings, and 80,837 objects. A separate MallocStackLogging run independently attributed about 847.5 MB across 10,848 still-allocated aligned blocks to the `allocate_object` stack; its timing and RSS were heavily perturbed, so that stack report is corroboration only, not performance data.

This locates a concrete GC allocator algorithm defect. Small objects (up to 4 KiB) are bump-allocated into heterogeneous 64 KiB pages. Sweep removes dead objects from the managed list and decrements each page's live-object count, but it does not put reclaimed slots back into an allocator free structure. A page is returned only when its last object dies. Long-lived survivors scattered across those pages pin nearly a gigabyte of mostly dead space, and future allocations keep acquiring new pages. This is the measured memory root cause for the 100k workload; it is not a generic native allocator-retention explanation.

### Process-wide observation chain: structural cost removed, throughput effect unproven

Source inspection found a cross-cutting mechanism on the allocation path. Before the change, every GC-managed object allocation linked the object into both its owner heap's `objects` chain and a process-wide `g_all_objects` doubly linked observation chain under `g_all_objects_mutex` (`src/vm/value.cpp`, `allocate_object`; the externally registered allocation path duplicated this). Object retirement took the same process-wide mutex to unlink it. Collection traverses the VM-owned heap chain; the extra process-wide chain served only no-current-VM enumeration and was not a collector root or ownership structure. The chain, mutex, and object-header links have now been removed; owner heaps and registered-object validation remain.

For the recorded 100k diagnostic workload, the VM allocated about 988 MB of value-object bytes and reclaimed roughly 8.5 million objects. That implies substantial repeated observation-chain maintenance in addition to page allocation, registration, and destruction. The raw stack profile contains unlock samples with `allocate_object` as the caller, and free/destruction samples pass through `vj_free_object_impl`; the source has only one `std::mutex` operation in `allocate_object`, the `g_all_objects_mutex` lock around this chain insertion. Thus the profiler does confirm this lock participates in the sampled allocation path. It does not isolate the total time spent on this mutex: the 267 ms generic mutex-unlock total also includes unrelated locks, so it is not a valid chain-lock percentage. The global chain also imposes a process-wide serialization point across otherwise independent VM heaps.

The same path also performs process-global accounting for every allocation and free. `gc_total_bytes_add/sub()` updates a process-wide atomic, while `gc_diagnostics_note_alloc_impl()` increments global byte/object counters and calls `update_peak_heap_bytes()`, which reads the current heap and may CAS the global peak; free updates two more global counters. The 500k profile contains samples in `gc_diagnostics_note_alloc_impl`, including a nested steady-clock read, although those samples do not measure its complete cost. With millions of allocations, this is another global cache-line traffic candidate and it must be assessed with the observation lock rather than optimized in isolation. Preserve public process-wide totals and GC diagnostic semantics; the architectural option is owner-local counters with aggregation at query/snapshot boundaries, if all cross-thread allocation/free and VM-destruction lifetimes can be made explicit.

The C++ `vj_get_all_objects()` declaration is outside the stable C embedding ABI in `include/vj/*.h`; repository consumers were audited before the semantic change. It now enumerates the current VM's owner chain, or the null-owner heap when no VM is current. It does not enumerate unrelated VM heaps. V8's one-managed-heap-per-Isolate model ([V8 embedded builtins](https://v8.dev/blog/embedded-builtins)) and Go's heap-level span registry ([Go `mheap.go`](https://go.dev/src/runtime/mheap.go)) reinforce that process-wide per-object enumeration is not required for allocator ownership. Cross-VM inspection must use explicit owner snapshots rather than an always-maintained global object list.

The change deliberately removed the observation chain only; process-wide byte/object accounting remains because it is part of the diagnostics contract and has separate ownership and synchronization requirements. The counterbalanced product comparison below shows no reliable sustained throughput or latency gain from the list removal. The profile proves that the removed mutex was on a heavily exercised allocation path, but does not prove that it accounted for a material part of the Node gap. The GC owner-list A/B result is separate: that change removed per-node owner lookup during sweep, not per-allocation observation-list maintenance.

#### Consumer and ownership audit

The current repository call graph narrows the two contracts:

- `vj_get_all_objects()` returns only the current VM's owner chain, or the null-owner heap when no VM is active; it no longer aggregates across VMs. Owner-specific diagnostic snapshots read owner heap stats directly. A process-level live-object diagnostic without an owner uses the existing allocation/free counters as a best-effort snapshot. The declaration is in `value.hpp`, outside the stable C headers under `include/vj/*.h`.
- `vj_get_bytes_allocated()` returns the current owner heap's byte count with an active VM and the process aggregate without one. `gc_diagnostics_note_alloc()` also updates process-lifetime byte/object totals and the global high-water mark. Those counters are exposed by the `VJ_API` diagnostics interface; `vj_gc_diagnostics_fill_from_vm(vm, ...)` currently reports those process totals even though its live heap bytes/object count are VM-specific. This API contract cannot silently become per-VM.
- There are already owner-local byte counts (`VjGcHeap::bytes_allocated` and the VM's `bytes_allocated`), plus thread-local allocation meters for scoped L5 work. Allocation also updates the process-wide total-byte atomic and diagnostics atomics; retirement updates global totals. A meter pointer is stored in each object and later decremented on free, so a future owner-local scheme must retain meter lifetime correctness and handle frees that occur on a different thread.
- `gc_diagnostics_note_alloc_impl()` runs after every value allocation and calls `update_peak_heap_bytes(current_heap_bytes())`; that does a peak CAS loop. This is not the diagnostic snapshot-only path. `objects_allocated` and `objects_freed` are likewise advanced per object. The current profile contains frames from this function, but the sample does not rank its exact exclusive cost.

The relevant mature-runtime analogy is allocation locality, not copying an implementation wholesale. Go's `mcache` holds per-P small-object caches and local allocation statistics with no lock on that cache ([Go `mcache.go`](https://go.dev/src/runtime/mcache.go)); .NET's allocation contexts are thread-dedicated regions whose ordinary allocations need no lock until refill ([CoreCLR GC design](https://github.com/dotnet/runtime/blob/main/docs/design/coreclr/botr/garbage-collection.md)). VJ currently has a VM-owned size-class page list, but does not have a declared rule that all VJ object allocation/free occurs on one VM owner thread. Therefore do not substitute TLS counters or thread-local pages yet: first enumerate off-owner object construction/destruction, task completion, FFI, no-VM allocation, and VM teardown. The likely coherent design boundary is a heap-owned allocator/accounting context with explicit owner transfer at runtime boundaries, while process-wide diagnostics aggregate at snapshot/query time. This is a design candidate only; it must preserve diagnostics' documented process totals, no-VM allocation behavior, and cross-thread correctness, then earn performance credit from an ordinary-path A/B.

The ownership audit confirms the gap is real in the enforcement structure. VM creation registers the creating thread in `vm_owner_threads`; task runtime records the same owner, and GC sweep's internal contract explicitly requires the owner thread. The libuv pool-work callback is deliberately native-only, and its `after` callback re-enters the recorded VM only on the completion loop; Promise reaction jobs are consumed through the owner event loop. These are good boundaries for the ordinary asynchronous path. However, `vj_vm_native_enter_impl()` currently only writes thread-local `current_vm`; it does not check that the caller is the registered owner. `allocate_object()` treats that TLS value as the allocation owner and mutates its non-atomic heap lists and byte counters. Thus the invariant “a VM heap has one mutating owner thread” is relied upon by GC/allocation data structures but is not enforced at the common VM-entry boundary. The public C++ free operation also has no owner assertion; internal collector calls are owner-thread by contract, while external/manual free has no general cross-thread safety guarantee. Do not describe worker callbacks as permitting VJ heap access: worker callbacks are specifically forbidden from touching VJ values.

Before adopting owner-local plain counters or allocator state, define and enforce the VM mutation boundary: owner registration, enter/leave, allocation, object destruction, event-loop resume, FFI ingress, and VM shutdown must agree on one owner. Then inventory legitimate cross-thread APIs and route their VJ-visible work through owner queues. If `vj_vm_native_enter()` is intended as an internal trusted boundary, make that explicit and validate at its callers; if it is public, reject wrong-thread entry before TLS makes subsequent allocators believe ownership transferred. Any API contract change must preserve supported embedding behavior or be versioned. This is a correctness prerequisite to removing process-global synchronization, not a performance tweak.

### GC page allocator redesign and implementation evidence

VJ's pointers are stable NaN-boxed values and are embedded in VM stacks, globals, object fields, closures, and runtime handles. A moving compactor would require a precise end-to-end reference rewrite protocol, so it is not the first safe fix. The direct root fix is reusable non-moving slots: sweep must make each freed object's storage allocatable again while any unrelated object still pins its page.

The design to implement is a VM-owned, size-segregated page allocator for small GC objects. Round each object request to the existing max-alignment quantum (16 bytes on this host), with one size class per quantum through the existing 4 KiB threshold. Each page stores its class, slot count, next never-used slot, a free-slot head, and the existing object-start bitmap. Sweep returns dead slots to the page-local free chain; a class-level list tracks pages with reusable slots; full pages leave that list and a page is released only when its live count reaches zero. A freed slot's first two bytes can hold the next slot index (copied with `memcpy`, after the object destructor has run); the minimum slot is 16 bytes and the page has fewer than 4,096 slots, so the index fits in `uint16_t`. Objects above 4 KiB remain direct allocations. Go's `mspan` uses size classes, an allocation bitmap, and `freeindex` to find reusable slots ([Go mheap.go](https://go.dev/src/runtime/mheap.go), [Go malloc.go](https://go.dev/src/runtime/malloc.go)). V8 combines reusable free lists with page sweeping and can evacuate selected pages to compact, but evacuation relies on pointer-update machinery VJ does not yet have ([V8 garbage-collection design](https://github.com/v8/v8/blob/main/docs/heap/garbage-collection.md)). LLVM documents bump allocation as region-lifetime storage that cannot deallocate individual objects, which is the right model for compiler arenas but the wrong lifetime model for request objects ([LLVM BumpPtrAllocator](https://github.com/llvm/llvm-project/blob/main/llvm/include/llvm/Support/Allocator.h)).

The sparse-survivor regression was first run red against the bump-only allocator, then passed after the root fix. It verifies the second wave adds no page acquisitions despite exceeding all old page-tail slack, preserved survivors retain identity/content across collection, and dropping roots releases every page. `zig build test-vm` now passes 433/433 and `zig build --release=fast` succeeds.

The next GC question is whether full-list sweep work is large enough to justify changing the collector architecture. Collection-boundary counters now report examined and reclaimed objects/bytes without per-request or per-allocation instrumentation. On the ordinary default `vj run vjblog/api.vj` lane with populated fixtures, 100,000 requests, c16, complete response-body validation, and graceful shutdown, the diagnostic run recorded 102 collections, 18,645,648 object-list entries examined, 8,545,015 objects and 927,712,757 bytes reclaimed, and 1,372,483 us cumulative GC elapsed time. The last collection examined 787,961 entries and reclaimed 358,353 objects. Final owner-heap state was 593,710 live objects / 60,151,383 bytes. This is diagnostic data, not a performance run: its counters add work inside sweep, the single harness result says artifact selection is unverified, and elapsed GC time is not process CPU attribution. It establishes repeated full-list work volume, not that GC causes the Node throughput gap. Raw evidence: GC counters (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-sweep-counters-100k.json`), default-lane workload record (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-sweep-default-benchmark-100k.json`).

The ordinary default `vj run vjblog/api.vj` path was then measured with populated fixtures, 100,000 requests, concurrency 16, five rounds, complete response-body validation, and graceful shutdown. Median throughput was 7,932 req/s, p95 1.907 ms, process CPU 16.09 s, and RSS 357 MB. A separate instrumented one-round diagnostic reported 963 pages / 62.1 MB reserved for 51.2 MB of live managed values, versus the prior 14,540 pages / 937 MB for 59.0 MB live. The 500,000-request diagnostic validated all bodies and graceful shutdown; it reported 4,687 pages / 302 MB reserved for 259.8 MB live, RSS 1.18 GB, and 10.17 s cumulative GC time. The pre-fix 500k RSS was about 4.73 GB. Raw data is in the calibration JSON and its `raw/health-equivalent-gc-reuse-*` files. The large, directly supported improvement is memory/page utilization. Throughput versus the prior five-pair Mid-tier-on median (7,799 req/s) differs only slightly, so no causal throughput gain is claimed from this unpaired comparison. MallocStackLogging remains corroboration only and was not used for timing claims.

A follow-up 15-second macOS `sample` was collected during an ordinary default-path 500,000-request c16 workload after GC slot reuse. Every body validated and shutdown was graceful. Its call tree again traverses baseline dispatch into `native_promise_from_async_body`, owner activation, `vm_task_process_call`, `vj_vm_call_value_impl`, and `vj_interpret`. The generated-code frames are partly unresolved and `sample` tree counts are inclusive, so this confirms the activation/call path is hot but still does not rank its exclusive CPU cost. The profiled run is diagnostic only; its timing is excluded from performance claims. Raw profile: `raw/health-equivalent-vj-sample-gc-reuse-500k.txt` in the calibration evidence folder.

A separate five-second macOS `sample` capture was taken from an uninstrumented VJ server during a 500,000-request c16 workload. All 500,000 response bodies validated and the process exited cleanly. The inclusive server-loop branch appeared in 1,059 samples; under it, a recurring async activation chain included `native_promise_from_async_body` (530 samples), owner task activation (524), `vj_vm_call_value_impl` (472), and `vj_interpret` (469). These nested sample counts are not exclusive CPU percentages or calls per request, but now localize a concrete path to investigate: each Express async route enters a compiler-generated Promise wrapper, creates/submits a VM task activation, then calls through the generic VM value-call API and interpreter to run the async body. Top-of-stack samples also include registered-object ownership/containment locks and runtime-feedback recording. Full profile and aggregates are retained in the evidence folder.

This is where V8 research now directly informs a VJ design question. V8's async-function object carries the suspended activation and Promise state; its `AsyncFunctionAwait` fast path for an already-fulfilled canonical Promise can enqueue an `AsyncResumeTask` directly, avoiding await-context, closure, reaction-job allocation, and indirect closure dispatch. VJ cannot copy that exact fast path for an outstanding database I/O Future, but the mechanism suggests a testable architecture direction: one owner-tracked async activation object should own the continuation, Future/Promise association, roots, and response capability across park/resume, and entry/resume should avoid re-entering a generic language-call dispatcher when the target and ABI are already known. See [V8 async-function builtins](https://github.com/v8/v8/blob/main/src/builtins/builtins-async-function-gen.cc), especially `AsyncFunctionEnter` and `AsyncFunctionAwait`.

### Value classification is a measured lock-heavy path; its throughput impact remains unproven

Inspection of the shared value contract found a deeper issue behind the registered-object samples. In `include/vj/value.hpp`, `vj_is_obj()` sends only the generic `VJ_TAG_OBJECT` case through `vj_gc_is_registered_object_any()`, which acquires the global recursive registry mutex and checks the page directory or external-object hash table. `vj_is_object()` and boxed `vj_is_int()` perform typed registry checks too. By contrast, strings, arrays, functions, and closures are classified from their NaN-box tag alone. The native runtime's separate `vj_is_obj()` in `src/runtime/vj_native_runtime.cpp` accepts object/string/array tags directly, while other native helpers consult a separate boxed-object table. Thus classification cost and validity guarantees are not expressed by one cross-tier value invariant.

The native ownership path is more fragmented than a single boxed-object table: request-local boxed objects and dynamic handles use thread-local sets, while escaped/process-lifetime boxed objects live in a mutex-protected `std::vector<VjObj*>`. `native_boxed_object_type_for_payload()` and `native_object_payload_registered()` linearly scan that vector. This is amortized away for some request-local values but remains an O(number of escaped boxed objects) validation path after promotion. The current three-bit NaN-box tag space is already full (null, bool, small int, generic object, string, array, function, closure), and wide integers reuse generic-object tagging. The sign bit is not spare: `QNAN_TAG_MASK` includes it, `vj_value_double()` canonicalizes NaNs into the negative-sign half of the NaN space, and VJ tags use the positive quiet-NaN half. An additional tag would require an explicit representation tradeoff, such as reducing the payload, proving a narrower reference space through a cage, or replacing NaN-boxing. No encoding change is approved here. Regardless of representation, an extra tag cannot validate stale or caller-forged payload addresses or replace the ownership contract.

The registry check is not safely removable as a local optimization: generic OBJECT payloads overlap managed boxed integers and object payloads, and registry membership rejects foreign or retired addresses before VM code dereferences them. Existing tests assert that retired addresses fail registration queries; that safety property must remain. The actual design question is where validity belongs. Mature runtimes generally make ordinary in-heap value classification cheap from tags/header metadata, while validating external handles at an explicit boundary; V8's tagged values/pointer cage are one example ([V8 pointer compression](https://github.com/v8/v8/blob/main/docs/heap/pointer-compression.md)), and Lua uses direct TValue tags in `lobject.h` ([official Lua source](https://github.com/lua/lua/blob/master/lobject.h)). Node's startup speed likewise comes from restoring initialized runtime state rather than a special Express algorithm ([Node startup snapshot documentation](https://github.com/nodejs/node/blob/main/doc/api/single-executable-applications.md)).

The profiler stack context narrows the leading registry candidate further. In the 15-second/1-ms ordinary 500k sample's “Sort by top of stack” section, `registered_object_owner_locked` appears 311 times, `registered_object_contains` 135 times, and `__findenv_locked` 287 times. Summing the listed collapsed top-stack rows gives 50,999 samples; 45,993 are `__psynch_cvwait`, leaving 5,006 listed running/top-of-stack samples. The owner lookup is 311/5,006, about 6.2% of this sampled running set; this is a sampling estimate, not an exact CPU-time percentage, and the thresholded report omits rows below five samples. Inspecting the actual stacks shows most owner-lookup samples are nested under `vj_gc_sweep_unmarked_impl`; the source confirms sweep calls it for every node while holding the registry mutex. That per-node owner lookup exists because GC object chains are exposed as mutable heads and the regression test deliberately injects foreign nodes into one VM's list. The separate `registered_object_contains` samples occur in runtime feedback/type observation as well as other checks. Therefore the owner-check/sweep pair merits a controlled root-cause A/B, while its approximately six-percent sampled share cannot explain the full roughly threefold throughput gap; the async dispatch, feedback, native/SQLite and other CPU costs still need attribution.

The owner-list contract is now enforced by the collector's data structure choice: it validates the requested heap once, then trusts that the private heap chain contains only its owner's objects. The test that injected foreign nodes into an owner chain was removed and replaced with natural multi-VM isolation coverage. `vj_get_all_objects_ref_impl()` still exposes a mutable owner-list head to internal runtime tests through `include/vj/value_memory_impl.hpp`; that header is not part of the stable C ABI, but it remains physically reachable under the installed `include/vj/` tree. Closing the shipped-header boundary is a separate part of the value-boundary redesign. Historical P4-03 evidence on 2026-09-06 explicitly left the external embedder contract unresolved before changing this internal C++ surface ([mutable-head ownership repair](../plan/evidence/vj-gc-mutable-owner-head-2026-09-06.md)). The old observation-unlink reproduction measured removal from the now-deleted process-wide chain (prefix median 62.0 ms vs suffix 17.2 ms with 16,384 unrelated strings); it is not evidence for the current owner-list or sweep cost. The supported mutation surface remains limited to internal implementation code and tests; replacing it with an owner-checked unlink operation or moving it behind source-private headers is still an API-boundary cleanup, not a reason to reintroduce per-node owner lookups in sweep.

## Owner-list architecture decision

The repository's supported stable C ABI is in `include/vj/*.h`; `vj_get_all_objects_ref()` is declared only in the C++-only `include/vj/value.hpp`, lacks `VJ_API`, and the current ReleaseFast product executable's global symbol table contains `vj_get_all_objects()` but not `vj_get_all_objects_ref()`. This is enough to classify mutable-head access as an internal/unstable C++ convenience rather than a supported cross-language ABI. The historical “external contract unresolved” note remains valid for unknown source consumers, but it does not require preserving the API against the user's explicit architecture-reset authorization.

Decision: VM collection will trust the invariant already implied by `VjGcHeap::objects`: every node linked on that owner-specific chain is owned by that heap. Remove public mutable-head access and the collector's per-node owner lookup; keep registry membership checks on untrusted `VjValue`/FFI paths, where they provide a distinct safety contract. Keep heap-existence/identity validation once at collector entry. Replace the test that forges foreign nodes into the internal chain with natural multi-VM isolation coverage; retain tests for valid external allocations, unowned-object cleanup, owner heap mismatch rejection, destructor order, and stale-address rejection. The cost is deliberate: arbitrary mutation of internal `VjObj::next` chains is not a supported embedding feature. This is not a local unchecked predicate fast path; it makes the owner-list invariant the data structure contract and removes repeated proof of that invariant from every sweep iteration.

The owner-list optimization still requires implementation, focused correctness tests, and ordinary-path benchmark A/B before receiving performance credit. The same sample shows this can address only one part of the CPU gap; async activation, feedback and DB/runtime work remain independent.

## Process-wide object observation-chain decision

The allocation-path audit establishes that `g_all_objects` is not a heap-ownership or collection structure. The actual owner list is `VjGcHeap::objects` (or the null-owner list), and the registered-object page/hash index remains responsible for validating untrusted object addresses. The additional intrusive `all_next`/`all_prev` list exists only to let `vj_get_all_objects()` enumerate every registered object when no VM is current. That behavior is not part of the stable C embedding ABI, and in-repository product diagnostics already have process-wide allocation/free counters plus owner-specific live-heap statistics.

Decision: remove the process-wide observation list, its mutex, and its two pointer fields from both public and native object-header mirrors. `vj_get_all_objects()` will enumerate only the current owner heap; with no current VM it will enumerate the null-owner heap, matching `vj_get_all_objects_ref_impl()` and the allocator's actual ownership domain. It will no longer aggregate objects from unrelated VM heaps. Diagnostics that need the process-wide live-object count without a VM will read a dedicated atomic counter maintained at successful object registration and retirement; VM-specific snapshots continue to read the owner heap directly. The registry index and its stale/forged-pointer rejection remain unchanged. A diagnostic needing cross-VM object inspection must request explicit owner snapshots at a quiescent boundary rather than force every allocation and retirement through a global list lock.

This is an API semantic change in a C++ implementation header, not a compatibility shim: callers that need a VM heap must enter that VM or use an explicit owner-specific inspection API. Mutable owner-list access is not a supported embedding operation, although its implementation declaration still sits under the installed `include/vj/` root and remains a physical-boundary debt. Allocation and destruction order, object-registration publication/retirement, GC root tracing, page ownership, global byte totals, per-VM heap statistics, and external-object validation must remain unchanged. Removing the fields also changes the in-memory `VjObj` layout, so every duplicated native header mirror and generated/native object offset must be compiled and checked together.

The expected mechanisms are structural: remove one process-wide mutex acquisition and two intrusive pointer stores from every registered object allocation, remove the corresponding global unlink on retirement, and shrink each managed object header by two pointers. These changes predict less serialization and lower object memory traffic; they do not predict a specific throughput gain. Acceptance requires focused multi-VM/null-owner enumeration and diagnostics tests, stale-address and destructor-order regression coverage, a ReleaseFast build, then counterbalanced ordinary default-path VJBlog 3k and 100k comparisons against the unchanged current binary. Report CPU, RSS, throughput, p95, body/status validation, and graceful shutdown. Keep Node's synchronous SQLite and worker-thread controls separate. If the ordinary-path benefit is within run spread, retain the correctness/API simplification but assign no performance credit and move to the next measured cost.

### Process live-object diagnostics after removing the observation list

The first replacement attempt derived live objects from cumulative `objects_allocated - objects_freed`. A focused test disproved that equivalence: at the same point in the VM suite, owner/list traversal saw 7,348 live objects while the cumulative-counter difference was 553. These counters have different update semantics and cannot replace a live-object query.

The implemented design keeps one process-wide atomic live-object count. It increments only after successful registration in either allocation path and decrements only when `registered_object_take()` confirms a registered object is being retired. It does not use the cumulative GC diagnostic allocation/free totals, whose update semantics do not define object liveness. No process registry, extra per-heap counter, or registry mutex is needed for this diagnostic. VM-specific diagnostic reads continue to inspect their owner heap directly. The atomic snapshot is observational under concurrent allocation and retirement; it does not affect GC decisions or language semantics.

The existing cumulative allocation/free totals remain separate historical counters. Do not infer live objects from them. The regression covers allocations across multiple owner heaps, external registration, retirement, and a process snapshot returning to its prior count before heap destruction. Failed registration does not increment the live count because publication never succeeds. This keeps the observation path free of a global lock while retaining one atomic increment/decrement per managed object lifecycle.

### Implementation and counterfactual result (2026-09-25)

The global observation list, its mutex, and `VjObj::all_next/all_prev` were removed from the VM and native object-header mirror. `vj_get_all_objects()` now follows only the current owner heap (or the null-owner heap), and registered-object validation remains in place for untrusted values. Process live-object diagnostics now use an atomic count incremented after successful registration and decremented after successful retirement. The VM suite passes **434/434**, including the process live-count retirement regression, and ReleaseFast rebuilt successfully. The saved paired HTTP measurements below were collected before the final atomic-counter correction and therefore do not measure the final candidate; they remain historical evidence only. The before binary and temporary run artifacts are no longer present, so a final counterbalanced comparison cannot be claimed from the available artifacts.

The earlier ordinary-default startup trace selected `linked-image`, recorded `artifact.accepted.linked-image`, had no `source.parse` event, validated 10/10 response bodies, and exited gracefully. The trace is diagnostic only and is not included in timing. Five counterbalanced before/after pairs were run for both the 3,000-request short window and the 100,000-request sustained window, at concurrency 16 with the populated fixture, keep-alive, full response-body and status validation, and graceful shutdown. Every timed run validated every response body and exited with status 0. Timing instrumentation was disabled; artifact selection in the individual timing rounds remains explicitly unverified. Full per-round data and order are in the historical counterfactual benchmark record (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-object-observation-chain-ab-20260925.json`), with the independent startup-selection trace summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-object-observation-chain-startup-trace-20260925.json`). These measurements apply to the pre-correction candidate only and cannot establish the final atomic-counter change's performance.

| Window and measure | Before | After | Change |
|---|---:|---:|---:|
| 3k throughput median | 9,358 req/s | 9,700 req/s | +3.7% |
| 3k p95 median | 2.582 ms | 2.372 ms | -8.1% |
| 3k process CPU median | 690 ms | 660 ms | -4.3% |
| 3k RSS median | 54.3 MiB | 56.0 MiB | +3.2% |
| 100k throughput median | 10,154 req/s | 10,224 req/s | +0.7% |
| 100k p95 median | 1.587 ms | 1.581 ms | -0.4% |
| 100k process CPU median | 12,790 ms | 12,750 ms | -0.3% |
| 100k RSS median | 300.9 MiB | 290.3 MiB | -3.5% |

The sustained throughput, p95, and CPU differences are within the observed run-to-run spread; this experiment therefore assigns **no reliable throughput or latency credit** to removing the observation chain. RSS was lower in the sustained set but higher in the short set, so this pair also does not establish a general RSS win. The deterministic structural changes remain real: the global per-object lock and two object-header pointers are gone. Keep this as an ownership simplification and object-layout reduction, not as an explanation for VJ's Node throughput gap. The default 100k workload still runs at roughly 10.2k req/s here, far below the matched Node control; continue with the largest remaining measured request-path costs rather than expanding this optimization.

The redesign must first state whether every live `VjValue` is trusted by construction inside VM/native execution, how a public/FFI value is validated exactly once, how VM ownership and GC liveness remain distinct, and how stale/forged pointers are rejected before dereference. Candidate directions include changing the tag/payload budget, placing managed objects in a bounds-checked cage with per-page/object-start metadata, or using generation-checked handles for native-owned values and cross-runtime boundaries. The IEEE sign bit is not a spare fourth tag bit in the current encoding: `QNAN_TAG_MASK` includes it, `vj_value_double()` canonicalizes NaNs into the negative-sign half of the NaN space, and VJ tags use the positive quiet-NaN half. Any extra tag therefore requires an explicit encoding redesign, such as reducing the payload or constraining references through a cage; it must not be described as a free sign-bit optimization. These mechanisms can be combined, but their pointer-dereference and GC-root costs differ; compare them against V8's cage/tag design, Go's span/page metadata and pointer bitmaps, and the existing VJ owner/page structures before selecting. Go's runtime uses span/object metadata and pointer bitmaps for GC scanning, not a general-purpose proof that arbitrary user-supplied pointers are live ([Go heap bitmap source](https://go.dev/src/runtime/mbitmap.go)); Rust makes pointer provenance and dereference validity explicit in its unsafe boundary rather than paying for a global membership lookup on every typed use ([Rust pointer provenance](https://doc.rust-lang.org/std/ptr/)). Startup images already serialize a relocatable graph rather than raw `VjValue` pointers, so image compatibility is a format/version concern rather than a reason to retain process-local pointer encoding. Public `VjValue` is a one-word C++-visible struct accepted by exported VM APIs, so raw caller-constructed bits and native-tier artifacts still need an explicit compatibility and validation plan. No representation is selected until the costs and trust transitions are specified end-to-end.

The current trust map is incomplete, but source inspection already rules out a blanket “everything inside the VM is trusted” assumption:

| Producer / boundary | Current representation and ownership | Design consequence |
|---|---|---|
| VM object constructors | `vj_value_obj()` places a process pointer in the 48-bit payload; GC registration records owner/page and is queried by generic-object predicates. | Fast internal classification is possible only if VM safepoints/roots guarantee liveness and no unchecked external bits enter these paths. |
| Wide integers | `vj_value_int64_boxed()` allocates `VJ_OBJ_INT64` but encodes it with the generic `OBJECT` tag. | A distinct encoding can remove the need to probe “is this a boxed int?” in common numeric predicates; it does not validate an arbitrary payload. |
| Native tier objects | Generated ABI transports `int64_t` value bits; native runtime owns boxed values and request-local dynamic array/object handles in separate registries, promoting escaped values to process lifetime. | VM and native must either share a canonical heap/reference contract or use explicit typed conversion at tier boundaries. Same-width bits alone do not imply same provenance. |
| Public VM API | `VjValue` is publicly constructible as raw bits; for example, `vj_vm_define_global()` stores the supplied value, and `vj_vm_call_value()` accepts argument arrays. | Validation/rooting must be specified for every value-ingress API, not only FFI. The validation contract must prevent invalid references from reaching GC scans or dereferences. |
| FFI pointer return | `ffi_marshal_to_vj_impl()` converts a C pointer result to a VJ integer (or null), not a managed object reference. | Raw native addresses must stay distinct from GC object references; only an explicit wrap/handle API can change provenance. |
| Startup image restore | The relocatable image codec reconstructs a value graph and never serializes process-local `VjValue` pointer bits. | Image restore can materialize the chosen current-process representation; bumping image identity/version is enough, no legacy raw-pointer decoding should be retained. |

Provisional direction for evaluation: first make VM GC ownership lists structurally private and stop doing a registry owner lookup for every item during sweep, if the mutation API has no required downstream consumer. Preserve current checks where they exist and add complete validation at every untrusted/public value boundary; current tag-only families are not covered by a universal membership check. Separately, make managed-reference families explicit in the value representation; any additional tag must come from a redesigned encoding budget, not the already meaningful sign bit. If native request objects cannot enter the VM heap without costly copying, represent them as generation-checked native handles with explicit ownership rather than smuggling native addresses under the VM object tag. Keep checked public entrypoints and trusted internal operations as distinct contracts in the type system or API naming; do not add a HTTP-only fast path. No perf claim is accepted until ordinary-path load tests show the per-request and GC effects.

This remains a design hypothesis, not a code-change authorization or performance claim. Before implementing it, build a call-boundary cost breakdown for `/health`, `/api/posts`, and `/api/metadata`, and specify the unified activation's error propagation, cancellation, GC roots, owner-thread rules, task shutdown, HTTP response-sink lifetime, and exact Promise observation semantics. Then benchmark the architecture against the ordinary Node/VJ workload, including a long-lived run; preserve async worker I/O on the owner-safe boundary. The stable task allocation and generic re-entry are candidates from a real workload profile, not a justification for a special HTTP path.

The separately measured generic-object validation cost and inconsistent VM/native value rules now have their own architecture checkpoint: [VJ runtime value and trust-boundary redesign](vj-runtime-value-boundary-redesign-2026-09-25.md). It records why removing registry checks locally is unsafe and why the host handle and NaN format must be designed before changing the execution ABI.

## Root-cause model to test

There are two distinct problems, not one:

1. **Cold source startup:** the frontend/build path remains on the critical path when there is no valid complete artifact. Measure parse, semantic analysis, IR/codegen, linking/publication, image validation/restore, and runtime handoff independently. Do not infer a parser bottleneck from the end-to-end 295 ms alone.
2. **Request CPU and tail latency:** candidate costs include route/VM callable dispatch, async/Promise continuation machinery, database worker handoff, Mid-tier compilation and feedback tracking, and allocation/GC. Current inclusive sampling cannot rank these by request CPU share. Tier A/B indicates Mid-tier work deserves a bounded, fair-CPU investigation, but not a default-flag change. GC page reuse/fragmentation is now independently measured as the dominant memory defect, and should be fixed before interpreting RSS or pursuing speculative async lifecycle redesign.

The source-level path worth examining is Express route invocation through `dispatch.call2Value` and the generic native `vj_vm_call_value` boundary, followed by Promise handling for async routes. This is a hypothesis about boundary overhead, not a demonstrated dominant cost. The current outer `dispatchRequestNative` enters at native tier with `continuation=0`; this rules out the simplistic explanation that all requests are interpreted or that every handler is continuation-only.

### Why the Node/Express comparison points at the runtime, not an Express algorithm

Express is a small application/middleware/router layer. Its normal `app.handle()` path delegates to a router; Node owns process/bootstrap, HTTP parsing, sockets, and the event loop. Node's core bootstrap is captured in a build-generated V8 startup snapshot and deserialized on process initialization, avoiding re-running the bootstrap scripts ([Node bootstrap source](https://github.com/nodejs/node/blob/main/lib/internal/bootstrap/node.js)). Node's HTTP parser uses llhttp and hands parsed request data to JS callbacks ([Node parser source](https://github.com/nodejs/node/blob/main/src/node_http_parser.cc), [llhttp](https://github.com/nodejs/llhttp)). Express does not provide a special startup or execution algorithm that explains the observed gap.

### Matched Node CPU profile: application work versus runtime overhead

A separate diagnostic run used the `node-equivalent` VJBlog lane with the same populated fixture, three GET paths, 100,000 requests, concurrency 16, keep-alive, full response-body validation, and graceful shutdown. Node's `--cpu-prof` captured the server process for 4.491 seconds and 3,477 V8 samples. The leading self-sampled JS/native-attributed frames were `listPosts` (1,147), `health` (255), and `metadata` (137); Express `router.next` appeared in 11 samples. These are V8 profiler samples, not precise function CPU percentages: synchronous SQLite native calls may be attributed to their JS caller, sampling can miss short work, and instrumentation changes timing. The saved inputs are `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/node-express-equivalent-profiled-100k.json` and `node-express-equivalent-100k.cpuprofile`.

The same workload's VJ native `sample` profile has a different shape: allocator entry/free, GC sweep, feedback map insertion/recording, object registration checks, and mid-tier graph construction appear as top-of-stack work. This supports a runtime/heap-work hypothesis over an inherently expensive Express routing algorithm, but the Node V8 profile and macOS native stack sampler have different attribution models and must not be compared as percentages. The ordinary counterbalanced benchmark remains the performance evidence: current VJ default-lane Mid-tier-on median is about 10.1k req/s versus the three-run Node control median about 24.1k req/s; all bodies validated and both shut down gracefully. This comparison still carries an execution-model caveat: Node uses synchronous `node:sqlite`, while VJ crosses its async database worker and VM-owner resume boundary.

### Benchmark design decision: separate product performance from runtime attribution

The current `node-equivalent` control performs SQLite calls synchronously on Node's event-loop thread. The VJBlog handlers under test use `db.*Async`; their SQLite calls run on VJ's dedicated, bounded eight-worker `DbExecutor`, then publish a completion onto the owning libuv realm so the VM continuation resumes on its owner. The SQL and response contract can match while scheduling, parallelism, and CPU placement differ. This is a useful comparison of these two complete product implementations, but it cannot isolate VM/runtime overhead and must not be used to claim that the VJ interpreter, allocator, GC, or dispatcher accounts for the full ratio.

The next benchmark design has two independently named controls:

1. **Product control (keep):** ordinary `vj run vjblog/api.vj` against the current Node/Express VJBlog-shaped application. Preserve each runtime's idiomatic database path. This answers the end-user question, “How does this deployed application perform?” Keep its existing response validation and call the result product-level evidence.
2. **Async execution-model control (add before attributing VM costs):** retain the same Express registration/middleware graph, fixture database, SQL text, bind values, result projection, response bytes/status, and graceful shutdown, but run Node SQLite operations through a bounded `worker_threads` executor and return detached rows to the event-loop owner. Match the worker count and admission bound to VJ's eight database workers / bounded queue, and record queue wait, worker execution, completion transfer, and main-thread CPU separately. This answers whether the VJ async DB/owner-resume boundary or VM request execution accounts for the remaining difference. It is an application-level control, not a microbenchmark and not a replacement for the product control.

The async control uses `node:worker_threads`, so workers share the spawned process PID and address space. On this macOS host, process-level `ps -o time= -p <pid>` includes worker-thread CPU: a focused control burned about 1.8 CPU seconds in one worker and the process reading rose from 0.05 to 1.86 seconds. Process RSS likewise includes the shared process address space. The existing PID-level CPU/RSS boundary therefore does not omit these workers; it cannot split main-thread from worker-thread cost. If a future control uses child processes, process-tree accounting will be required. Readiness must wait for the same database/bootstrap predicates, and no warm/prepared-only Node path may be compared with the ordinary VJ selector. Keep the two control labels separate in raw data and reports; never merge their medians. Readiness must wait for the same database/bootstrap predicates, and no warm/prepared-only Node path may be compared with the ordinary VJ selector. Keep the two control labels separate in raw data and reports; never merge their medians.

**Design consequence:** do not implement an async activation/call-dispatch optimization based solely on the current product-control ratio. First establish whether the async execution-model control preserves a material gap, then use matched owner-thread/worker profiles to rank VM activation, value/heap work, JSON/HTTP, and database execution. The already captured VJ exclusive profile is actionable for ranking VJ self-costs, but Node's current V8 profile has a different attribution model and synchronous SQL caller attribution; compare stacks structurally and operation-by-operation, not as percentages.

### Collector architecture audit: the old generational collector is not the VM heap

The production VM in `src/vm/vm.cpp` runs a VM-owned non-moving mark/sweep heap: object data are direct `VjObj*` payloads in NaN-boxed `VjValue`s, GC scans VM roots and then the complete owner object chain, and collection is triggered from the live-byte threshold. A separate public `GenGC` implementation exists in `src/runtime/gen_gc.cpp`, but it owns a different object representation with a `GenGCObject` header immediately before each payload, its own nursery/old-generation lists, and an independent root/callback API. The build exports this API, but the VM allocation and `VjValue` paths do not call it. It is therefore not a dormant switch that can be enabled to speed the VM; wiring it in would invalidate current pointer/tag/header assumptions and would require a heap/value/FFI ownership redesign.

This separation matters because the production VM's measured allocator, sweep, and free work consume a meaningful share of sampled CPU, and an independent 500k diagnostic recorded 4.70 GB cumulative allocation, 140 collections, and 10.17 seconds cumulative VM GC time. Those numbers establish a large cost center, not that a generational collector automatically wins. The next collector design must compare a non-moving generational collector that preserves stable pointers against a representation-wide move/pin/handle redesign. It must first inventory every VjValue/raw-pointer/FFI/native-code store and establish a correct remembered-set barrier protocol; the existing `GenGC` prototype is relevant source material but is not evidence of VM correctness or performance.

For VJ, restored-image readiness is already in range on this app; source-cold startup is not. For requests, the matched short workload shows a gap but the Node control's `node:sqlite` calls are synchronous while VJ's database path crosses an asynchronous worker/owner-resume boundary. The long run also shows a gap, but current evidence does not isolate the runtime from this execution-model difference. The trustworthy current observation is the sampled VJ call chain through async-body activation, task execution, generic VM call, and interpreter/native-tier transition—not a conclusion that Express's router algorithm is slow or that all route code runs interpreted.

### JIT attribution design before runtime redesign

The present macOS `sample` reports generated VJ code addresses as `??? (in <unknown binary>)`. V8 solves the equivalent profiler problem with code lifecycle events carrying code start, size, function/script identity, and code type ([V8 `CodeEvent` API](https://chromium.googlesource.com/v8/v8/%2B/refs/heads/main/include/v8-profiler.h)); on Linux it can emit JIT symbol records that `perf inject --jit` joins with CPU samples ([V8 Linux perf integration](https://v8.dev/docs/linux-perf)). VJ's baseline and Mid-tier code objects already retain executable allocation start and machine-code length (`VjBaselineCodeImpl`, `VjMidTierCodeImpl`), so the missing piece is profiler identity/lifetime metadata, not a new compiler representation.

Before changing async activation or call dispatch, add an explicitly opt-in diagnostic code-lifecycle stream with these records:

- `add`/`remove`, wall-clock and monotonic timestamps, process and VM identity, startup-image/module identity, function identity/name, tier, executable start, executable body length, and a generation id;
- one event at successful publication and one immediately before code memory is unmapped/retired, including Mid-tier eviction and VM teardown;
- no allocation, lock, environment lookup, or file IO on ordinary execution/dispatch. The diagnostic switch is read at code publication/retirement boundaries only, and normal benchmarks run with it disabled;
- `sample` produces aggregate stacks for a capture interval rather than an exact timestamp per individual sample. The capture wrapper therefore records wall-clock start/end around `sample`; an offline joiner maps an instruction pointer only when exactly one generated-code identity can account for it throughout the captured lifetime evidence. If the same address was reused by multiple code generations during that interval, mark it ambiguous and exclude it from per-function ranking. Preserve unknown/out-of-range samples instead of guessing. The first acceptance check is that known generated-code IPs from one saved `sample` profile fall inside unique event ranges. If macOS address normalization/PAC or sample formatting prevents an unambiguous join, switch to a supported JIT symbol interface or a Linux `perf` run rather than weakening the match.

Function/tier range names are the first step, not source-line attribution. Once mapped, classify **self** samples by function/tier and separate them from inclusive native callers; then compare owner-thread VM work, async activation/resume, feedback/tier work, GC, JSON/HTTP and SQLite worker CPU. This decides whether the candidate common activation ABI is the largest root cause. Do not infer per-request call counts by dividing inclusive stack samples, and do not optimize Promise/task structure merely because it appears repeatedly in a nested trace.

The first implementation passed a real `vjblog/api.vj` ordinary-default benchmark run (100,000/100,000 response bodies validated, graceful shutdown) and a concurrent 10-second macOS `sample`. The call-tree join found 1,056 distinct unknown JIT IPs: 820 uniquely mapped to a function/tier, 180 explicitly rejected as address-reuse ambiguous, and 56 unmatched. Mapped inclusive frames most often included `dispatchRequestNative` (4,119), `dispatchRequestResolved` (4,087), `dispatchRoutePhase` (3,850), `dispatchMatchedTypedRouteCore` (3,118), and `fromAsyncBody` (2,004), as well as `__vj_init` (6,299). These counts are aggregated inclusive stack entries, not requests, self samples, or CPU shares. The benchmark runner reported artifact selection as unverified, so this capture establishes request-path symbolization only; it is neither an artifact-startup proof nor performance comparison. Raw event/profile/benchmark inputs and the replay command are in [JIT code-map evidence](../research/evidence/vj-jit-code-map-2026-09-25/README.md).

The exclusive-sample gap is now closed for native frames. An 8-second Apple CPU Profiler capture during the ordinary default `vj run vjblog/api.vj` workload exported 33,617 running samples / 30.56 billion cycle-weight units. 95.2% of the weight was on the service owner thread. The diagnostic run validated 100,000/100,000 bodies and shut down cleanly; its timings are excluded. The highest exclusive costs were tiny allocation (5.00%), GC sweep (4.96%), `__findenv_locked` reached through `getenv` (4.80%), allocator free (3.94%), runtime-feedback hash insertion (2.99%), mutex unlock (2.99%), and generic-object registration checks (2.69%). These are sample-weight shares from one diagnostic window, not benchmark speedup claims.

The profile revealed one root pattern rather than one isolated function: disabled diagnostic controls are queried with `getenv()` from repeated runtime paths. `VJ_STRUCT_DEBUG` checks inside lazy-field materialization alone account for about 1.58% of total sampled cycle weight; `VJ_VM_BASELINE_TIER_TRACE_FILE` probes in tier tracing account for another ~0.64%; async/lifetime tracing probes appear in task dispatch and native calls. Caching only the continuation-resume trace path removed that particular probe, but the follow-up five-round ordinary benchmark showed no measurable end-to-end change (median throughput +0.15%, process CPU −0.06%, p95 −1.2%). The other repeated probes remained, so this does not falsify the broader cause or establish a gain.

The consolidated implementation is in `include/vj/runtime/diagnostic_config.hpp`; runtime hot paths now share a launch-time snapshot for the measured async/lifetime/struct/tier/HTTP diagnostic switches. `startup_trace_process_event` uses the snapshotted path, while startup/launcher lifecycle reads remain dynamic because those paths deliberately set and unset trace variables internally. ReleaseFast build, `test-vm` (433/433), and the source-to-bytecode baseline tier check passed, including trace-on behavior. A post-change 8-second CPU Profiler capture exported 33,531 running samples / 30.68 billion cycle-weight units: `getenv`/`__findenv_locked` fell from 4.80% to 0.54%. Remaining largest self costs were tiny allocation 5.06%, GC sweep 4.52%, allocator free 4.19%, feedback hash insertion 2.89%, registered-object checks 2.78%, feedback call recording 2.59%, and operation lookup 1.94%. Profile timings are excluded.

The ordinary default lane was rerun for five 100k-request rounds at concurrency 16 with populated fixtures, full body validation, and graceful shutdown. Median throughput was 8,309 req/s, p95 1.887 ms, and process CPU 15.47 s; every round validated 100,000 bodies and exited cleanly. Artifact selection is still reported as unverified. The prior comparable set was not run as a counterbalanced pair on the same binary/environment, so this is a current measurement point only: no end-to-end performance credit is assigned to the diagnostic snapshot. Raw benchmark: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/health-equivalent-diagnostic-config-100k-5round.json`; raw Instruments capture remains in `/private/tmp` and is not durable repository evidence.

Another per-allocation root cause is confirmed in `gc_diagnostics_note_alloc_impl`: `ensure_start()` called `steady_clock::now()` before every compare/exchange, even after the process start timestamp had already been published. The fix first loads the timestamp and reads the clock only while it remains unset. `zig build --release=fast` and `zig build test-vm` (433/433) pass after this change. A new 8-second profile has 34,225 running rows / 30.53 billion cycle-weight units; `mach_continuous_time` dropped from 2.05% of exclusive weight to 0.37% of inclusive weight, so the clock cost is greatly reduced but not absent from unrelated callers. The largest exclusive costs remain tiny allocation 5.76%, GC sweep 4.80%, allocator free 4.65%, feedback hash insertion 3.11%, mutex unlock 2.80%, object registration checks 2.52%, and feedback call recording 2.02%. The new five-round ordinary 100k run measured 8,372 req/s median, 1.830 ms p95, 15.08 s process CPU; every response body validated and shutdown was graceful. This does not establish a causal end-to-end gain: before/after runs were not counterbalanced on the same binary/environment, so no performance credit is assigned to either recent change. Raw benchmark is `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-diagnostic-clock-fix-100k-5round.json`; its sanitized CPU sample export is `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-after-gc-diagnostics-clock-fix.cpu-profile.xml.gz`. The original Instruments bundle contained process-environment metadata and was removed after preserving this CPU-only export.

The profile's allocation stacks expose a more structural candidate: two hot callers, `vm_continuation_field_feedback_ready` and `vm_continuation_call_feedback_ready`, repeatedly construct `std::vector` worklists and `std::unordered_set<uint32_t>` visited sets from `vm_task_park_active_call`. The stack showed 803 allocator top-frame samples inside those two functions; hash insertion was a separate 2.89% top-frame entry and overlaps those allocation stacks, so these costs must not be added as if independent. Both walks also repeatedly query feedback by bytecode offset. These checks guard continuation-tier compilation, but are currently performed before looking up whether a compatible continuation body already exists. The next design slice is therefore: move admission-only checks behind the exact code/tier-up decision, then replace repeated bytecode decoding/offset hashing with immutable per-resume-segment CFG/site metadata and dense feedback-slot indexing. V8's bytecode encodes fixed feedback-slot operands in the bytecode stream; Go's allocator demonstrates the broader hot-path principle of local, lock-free state with shared/global coordination only on refill. For VJ, keep dynamic branch counts as runtime admission evidence, but represent static instruction/edge/site topology densely and prove no semantic change to hot-edge selection. Any implementation must compare ordinary default request behavior with full correctness parity; no startup image/prepared-only lane is acceptable.

### Continuation admission evaluation order

**Observed defect:** `vm_task_park_active_call` walks the continuation suffix twice for field/call readiness before it computes the exact parked frame-state key and queries `vm_task_find_continuation_code`. The readiness results are consumed only by `continuation_admission_ready`, whose first condition already requires `!existing_continuation_code || continuation_tier_up_required`. When an exact compatible continuation exists and is current, the expensive walks cannot change the decision to compile; they only produce the later `continuation_code_already_current` trace reason.

**Decision:** retain the exact frame-state lookup, but evaluate readiness only when a continuation compile/tier-up candidate exists. The order becomes: park/materialize roots; derive the parked representation key; find the exact continuation and evaluate its tier age; if no compile/tier-up is needed, do not inspect feedback; otherwise perform the existing field/call readiness walks and preserve their current admission gate. No profile result or cache entry controls semantics. The branch/call feedback contents continue to control whether new optimized code is admitted exactly as before.

**Longer-term design boundary:** `BCAsyncResumePoint` already stores artifact-resident suspend/resume offsets, but readiness currently rediscovers instruction sizes, control-flow edges, and feedback sites at each park. If post-reorder profile still shows the walks as material, extend compiler-owned module metadata with an immutable CFG/site descriptor for each resume segment. Keep observed branch counts and polymorphic call/field facts in mutable runtime feedback, addressed by stable dense site IDs rather than `unordered_map<bytecode_offset, slot>` on this path. Any artifact serialization change must bump/validate the bytecode format and preserve linked-module relocation rules. Traversal state must be owner-local and allocation-free after module admission; do not put mutable visitation state into shared `BCModule` data. V8's fixed bytecode feedback-slot operands support the stable-site principle, while Go's P-local allocator path supports avoiding shared or heap-backed work on each event; neither is evidence that a VJ metadata encoding is already correct.

**Acceptance for the first reorder:** preserve compilation admission semantics for missing field feedback, missing call feedback, and tier-up. A current exact continuation should now be reported as `continuation_code_already_current` without running feedback checks. Focused VM continuation tests pass; trace/profile proves current-code parks no longer enter either readiness walk; ordinary default 100k request benchmark validates all bodies and graceful shutdown. Report medians and spread, and only credit a gain after a counterbalanced same-build A/B.

**Implementation and evidence (2026-09-25):** `vm_task_park_active_call` now performs the exact continuation lookup and tier-age check before either readiness walk; the walks execute only when compilation or tier-up is actually required. Focused tests `vm_continuation_handler_closes_ordinary_request_admission` and `mid_tier_async_continuation_deopts_on_object_shape_miss` both pass (1/1 each), and the real-source baseline tier gate passes. The full `test-vm` run is not green: `vm_mid_tier_inlines_http_frame_i64_field` failed in its timing-sensitive tier-materialization/recovery assertions, including when run alone; this remains unresolved and prevents claiming broad VM validation. A 100k/concurrency-16/default-lane profile after the change attributes only 0.052% combined sample weight to the two readiness functions, down from prominent per-park allocation/hash stacks before the reorder. The prior trace showed 5,988 of 6,002 continuation parks already had current code.

A counterbalanced ordinary-path comparison then used separately built ReleaseFast artifacts with only the readiness-check ordering differing. It ran the populated VJBlog workload at 100k requests/concurrency 16/keep-alive, with source cache and diagnostic tracing disabled, in old/new/new/old/old/new order (three fresh processes per version). Median throughput was 8,534.70 -> 10,034.04 req/s (+17.6%); process CPU was 15.30 -> 12.99 s (-15.1%); p95 was 1.835 -> 1.541 ms (-16.0%). Per-version ranges did not overlap for any of those three measures. Every run validated 100k response bodies, exited 0, and shut down gracefully. Raw reports and the ordered summary are in `docs/research/evidence/vj-default-http-node-runtime-2026-09-25/raw/continuation-admission-ab-*.json` and `continuation-admission-ab-6run-summary.json`. This supports a real steady-state improvement from eliminating readiness walks on already-current continuations; it does not establish Node parity or a startup improvement. Artifact selection is still marked `unverified`, and the separate attempted tier-trace run produced no tier trace, so neither supports startup or tiering claims.

### Next measured root: GC work and object lifetime

The post-reorder request profile leaves GC sweep as one of the largest exclusive costs. Separate default-lane VJBlog runs with `VJ_VM_STATS_FILE` enabled (not used for timing credit) measured this progression:

| Requests | Collections | VM GC time | Objects at stats capture | JS Promise objects |
|---:|---:|---:|---:|---:|
| 1,000 | 14 | 6.557 ms | 8,827 | 1,678 |
| 10,000 | 52 | 82.562 ms | 88,408 | 17,560 |
| 100,000 | 102 | 1,467.727 ms | 595,363 | 170,300 |

The 100k run recorded 12,840 ms process CPU, 941,145,274 bytes total allocation, 271,071 strings, 81,972 generic objects, and 37,547 upvalues. The corresponding stats and workload records are `docs/research/evidence/vj-default-http-node-runtime-2026-09-25/raw/continuation-admission-gc-stats-{1000,10000,100k}.json` and `continuation-admission-gc-stats-bench-{1000,10000,100k}.json`. The nearly proportional Promise count (~1.7 per request) makes async/Promise ownership a high-priority investigation. These are snapshots before VM destruction: list counts can include not-yet-collected objects, so they show strong request-volume scaling but do not alone prove a leak or identify which owner should have released them.

**Current mechanism:** managed objects are kept in a VM-owned singly linked list. Every collection marks all registered roots and recursively follows object edges, then scans the entire owner list in `vj_gc_sweep_unmarked_impl`. The sweep holds the process-wide recursive GC registry mutex while unlinking all dead objects, then runs destructors outside that lock. GC is triggered when live `bytes_allocated` reaches `gc_next_threshold`; after a collection the threshold is reset to `max(2 * live_bytes, configured_minimum)`. The measured profile also includes separate tiny-allocation/free and registry-check costs, so do not collapse these into “the GC is slow.”

**Design decision before collector changes:** scaling has established the symptom but not the owner. Next measure counts for future result roots, live task calls, Promise handle records (pending/settled/ref count/reaction count), and request/server state, then trace which owner keeps the ~1.7 Promise objects/request alive after response completion. Add only missing ownership counters to diagnostic stats; do not instrument the timed lane. Decide whether live-object growth is reachable application state, an overlong runtime owner lifetime, or a missed release before selecting a collector change. If most request objects are truly short-lived, compare a generational non-moving design and a copying nursery against VJ's actual contracts. V8's young-generation Scavenger reduces frequent collection to young objects and uses remembered sets plus old-to-young write barriers; Go spreads span sweeping across background work and allocation demand. VJ currently exposes raw `VjObj*` through `VjValue`, C APIs, FFI, async ownership hooks, and native code, so a moving nursery cannot be chosen without first proving how every such pointer is tracked or pinned. Do not tune thresholds, add request-specific arenas, or claim a collector improvement until the live-object ownership path is identified and a default `vj run` benchmark plus correctness/VM-native parity demonstrate the result. See [V8 GC source design](https://github.com/v8/v8/blob/main/docs/heap/garbage-collection.md) and [Go runtime GC phases/sweeping](https://go.dev/src/runtime/mgc.go).

**New root-graph finding (2026-09-25):** `js_promise_for_each_root_for_vm_impl` enters `for_each_root_locked` in `src/runtime/js_promise.cpp`; the latter walks every registered Promise record for the VM on every collection and presents every settled result plus every reaction callback as a root. `vj_vm_mark_roots` in `src/vm/vm.cpp` invokes this global-registry traversal as part of ordinary root marking. The JS Promise wrapper is itself a managed `VJ_OBJ_JS_PROMISE`, and its finalizer releases the handle; nevertheless, the registry roots the record's outgoing values independently of whether that wrapper has been reached in the current mark phase. This means an unreachable wrapper's result/callback graph can survive one extra collection cycle, while root-marking cost scales with all registered records rather than only reachable Promise objects. The code proves the traversal shape, not how many records are dead or what share of measured GC CPU it consumes.

**Design implication:** before changing GC policy, separate two questions: (1) which live handles are intentionally retained by reactions/subscribers/native futures, and (2) which settled Promise records are only awaiting wrapper finalization. Then prototype tracing Promise-owned edges from the managed wrapper during mark traversal, with a separate explicit root set only for genuinely external owners (pending native completions, reaction jobs, host handles). This is analogous to V8 representing Promise result/reaction edges inside heap objects and letting the ordinary object graph tracer visit them; it is not permission to copy V8's moving collector. The design must preserve cross-thread settle safety and callback rooting, and avoid calling managed marking while holding `promise_lock()` if marking can re-enter Promise APIs. A diagnostic-only count of per-VM handles by pending/settled state, refs, reaction/subscriber counts, plus live task calls/future roots, is still needed to establish the retained population. Only then is a tracing-boundary redesign justified; validate Promise/await/error/GC correctness, VM/native parity, and ordinary default-path counterbalanced request performance.

**Confirmed Promise-owner defects and repair (2026-09-25):** a diagnostic-only `VJ_VM_STATS_FORCE_GC=1` probe snapshots GC and per-VM Promise registry state, runs two full collections after execution, then snapshots again. It is opt-in via `VJ_VM_STATS_FILE` and excluded from timing claims. Under ordinary default `vj run vjblog/api.vj` with populated fixtures, 10,000 HTTP requests, concurrency 16, keep-alive, full body validation, and graceful shutdown, the first audit found 10,001 settled Promise records still holding native Future aliases. Both `promise_from_task_value` completion branches now unbind those aliases. A second owner audit found internal temporary Promise handles created by `awaitValue` whose initial reference was never released after consumption; the fix releases them at the await-consumption boundary while the queued microtask or suspended callback holds the required temporary root until result transfer. In the latest 10k diagnostic, after two full collections there are 16,667 Promise records, exactly matching 16,667 live `js_promise` wrappers; native-Future-bound records, pending records, reactions, subscribers, owned results, and reaction jobs are all zero. This is strong evidence that the excess 10,001 internal records were orphaned handles and are now reclaimed, not a performance claim. The latest diagnostic run validated all 10,000 bodies and shut down gracefully; its times are excluded. The earlier ordinary default 10k old/new/new/old/old/new timing comparison showed overlapping throughput, CPU, and p95 ranges and earns no performance credit. Raw first-fix, second-fix, and timing artifacts are under `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/`. `testAwaitNotWaitFor.vj` passed on VM and native with the latest build. The task lifecycle parity matrix failed at `Assertion failed: parity: pending state`; rerun did not yet establish whether that is a race or a deterministic failure. The broader A1 checker previously reached a native `Promise.allSettled` `row0 value` assertion reproduced by both compared builds; full Promise-gate success is not claimed.

**Design decision:** runtime diagnostic environment is launch configuration, not request state. Add one immutable process diagnostic-settings snapshot, read before or on first runtime use, and have profiled hot paths consult its typed booleans/path instead of libc environment lookup. Preserve each control's existing unset/empty/`0` semantics, preserve trace-file contents and ordering, and leave language `process.env` APIs dynamic. Before widening this refactor, inventory the measured call sites and check which environment controls are read inside request/GC/dispatch operations; do not turn every configuration lookup in the compiler into a global cache. Acceptance requires trace-on checks, a post-change CPU profile proving the disabled diagnostic probes are gone, and a counterbalanced ordinary 100k-request A/B. No throughput gain is claimed until that A/B exceeds the existing run spread.

## Design constraints and candidate mechanisms

Node/V8 startup speed is not one clever parser algorithm. The relevant mechanisms include embedded/bootstrap snapshots and a separation between build-time initialization and post-restore entry. At runtime, V8 uses a fast baseline compiler (Sparkplug) to remove interpreter dispatch overhead while keeping frames compatible, then a compact optimizing tier (Maglev) before more expensive optimization. Those tiers have explicit compile-time and CPU-budget tradeoffs. See [V8 Sparkplug](https://v8.dev/blog/sparkplug), [V8 Maglev](https://v8.dev/blog/maglev), and [Node's event-driven runtime overview](https://nodejs.org/en/about).

Apply the mechanisms only where VJ evidence supports them:

- Preserve the existing product contract: ordinary `vj run` validates and restores a complete artifact before source frontend work; invalid artifacts fail closed. Do not shift compilation or route materialization to the first request.
- Treat source-cold compilation as a separate workload from artifact startup. First establish per-stage timings and compare the same source/project closure against Node's corresponding startup operation.
- Treat baseline execution, optimizing compilation, and runtime image restore as separate products and budgets. The tier diagnostic suggests investigating whether VJ's current Mid-tier graph construction and feedback bookkeeping do more work than useful during a short-lived server's request window.
- Consider a compact, bounded-cost baseline/code-entry representation and a small SSA/CFG optimization pipeline only after stage and profile evidence locates waste. V8's frame compatibility is a useful constraint: optimized/baseline transitions should not require reconstructing unrelated VM state.
- Specify call effects precisely. A function that returns a Promise, a call graph containing async calls, and an activation that actually suspends are distinct properties. Keep `has_async_calls` and `requires_continuation` semantics aligned with the actual control-flow contract; avoid using a broad async bit to select expensive execution paths.
- If measurements identify callable-boundary overhead, define one typed callable ABI and entry protocol shared by VM, baseline native code, optimized code, Promise resume, and FFI. Do not add a special HTTP handler fast path. The optimization must preserve errors, receiver/argument semantics, ownership, cancellation, and VM/native parity.

## Decisions that need evidence before implementation

1. **Benchmark oracle:** the fixture response/health oracle and directory/schema predicates are now aligned. Keep recording DB execution model explicitly; determine how much of the remaining CPU gap is SQLite worker/pool overhead versus VJ dispatch, serialization, GC, and runtime compilation.
2. **Cold-start decomposition:** uninstrumented ordinary linked-image and source-cold runs now exist. Next collect detailed per-stage timings in separate diagnostic runs, especially source-interface preparation and semantic analysis. Report medians and spread; never combine diagnostic traces with latency samples.
3. **CPU attribution:** native exclusive samples and JIT address mapping are available. After diagnostic env snapshotting, getenv cost is down to ~0.54% in one 8-second capture, while tiny allocation (5.06%), GC sweep (4.52%), allocator free (4.19%), feedback hash insertion (2.89%), object registration checks (2.78%), and feedback recording (2.59%) remain larger. The continuation/dispatch stack still appears, but redesign must target the measured dominant mechanisms and verify owner-thread versus worker contribution. Do not equate sample-weight percentages with precise wall-clock or speedup.
4. **GC owner-list design:** implemented as an internal invariant: the public mutable-head declaration was removed, public traversal is const, collection validates heap identity once, then traverses its owner-private chain without per-node global owner lookup. Focused VM coverage passes (433/433), including multi-VM isolation, heap mismatch, external allocations, and sweep behavior. A 3-pair ordinary default-path 100k benchmark did not demonstrate a benefit: old/new median throughput was 7,313/7,191 req/s (-1.7%); process CPU 17.12/17.38 s (+1.5%); p95 2.342/2.433 ms (+3.9%). Every run validated all 100k bodies and shut down cleanly. The spread is too large and sample count too small to claim a regression or gain; treat the change as an invariant/API cleanup with no performance credit, and do not spend more optimization time on this lookup absent stronger profiling evidence. Raw results: `/tmp/vj-owner-list-baseline-100k.json`, `/tmp/vj-owner-list-current-100k.json`, and `/tmp/vj-owner-list-pair-*.json` (local diagnostic artifacts, not repository evidence).
5. **Value/handle architecture:** map all value producers/consumers and owner transitions across VM GC objects, native boxed objects, request-local dynamic handles, public `VjValue` APIs, FFI, native code, and startup restore. Compare a unified cage/page-metadata design against generation-checked boundary handles and a new tagged encoding. Preserve stale/forged-value rejection and prove VM/native parity. Quantify VM registry mutex checks and native escaped-object linear scans before choosing a replacement.
6. **Async activation architecture:** design a single explicit owner-tracked activation lifecycle for callable entry, suspension, resume, settlement, cancellation, GC roots, and response-sink ownership. Compare it with V8's `JSAsyncFunctionObject` and direct async-resume task path. Only then prototype the common ABI; no route-specific shortcut.

   The source-level root-cause checkpoint and proposed activation lifecycle are
   now recorded in [the async activation design](vj-async-activation-root-cause-design-2026-09-25.md).
7. **GC page reuse:** completed for the measured non-moving free-slot/size-class allocator defect. Keep page reservation, live bytes and survivor type counts in the diagnostic snapshot; watch memory and GC time under more object-size mixes and long-running production workloads.
8. **Tier policy:** clean 3k and counterbalanced 100k A/B show a real short/long amortization difference. Keep optimizing-tier semantics available; redesign admission/work budgeting against expected benefit and CPU cost, then verify both short-lived and long-lived windows.

## Acceptance for a root-cause change

A proposed change must identify the measured dominant cost, show the relevant mature-runtime mechanism and why it applies, specify the VJ semantic/ABI change, and include focused correctness tests plus VM/native evidence. Performance acceptance uses the ordinary `vj run app.vj` selector and a reproducible semantically matched application workload. Report cold source, valid artifact readiness, first request, steady-state throughput/p95, CPU, and RSS separately. No cache-only lane, tier toggle, prepared-only shortcut, or microbenchmark substitutes for that evidence.

## Current conclusion

The evidence supports: default linked-image readiness is faster than Node on this app; source-cold VJ startup is about 5.2x slower; Mid-tier repays its cost in a counterbalanced 100k-request window; and VJ long-run throughput remains about 3x behind Node. Exclusive CPU samples now show repeated disabled diagnostic probes were real but not the largest cost; the launch-config snapshot removes most measured getenv work. The larger remaining costs are allocator activity, GC sweep, feedback maps/recording, and generic-object registration validation; dispatch/tiering and DB handoff still need contextual stack attribution and owner-versus-worker split. The NaN sign bit is already part of VJ's numeric/tag discriminant and is not a spare tag bit; any wider tag namespace requires a redesigned payload/encoding budget and does not solve stale-pointer validation by itself. GC page reuse reduced reserved GC pages from 937 MB to 62 MB at 100k requests and to 302 MB at 500k; the application validated every response at 500k with 1.18 GB RSS. Owner-private sweep lists remove the per-node owner lookup by construction, but a counterbalanced ordinary-path A/B showed no measurable performance gain, so it receives no performance credit. The diagnostic snapshot has not yet earned performance credit because no same-build counterbalanced A/B has been run. Source-cold stage decomposition remains required. None of these findings establishes Node-level performance parity.

### Design order from the current evidence

The successive benchmark records in this document are not interchangeable.
The calibrated 2026-09-25 control is the latest product-level point here:
ordinary VJ linked-image readiness median 28.8 ms, 9,388 req/s, and 690 ms
process CPU per 3,000 requests; synchronous Node SQLite measured 51.9 ms,
19,060 req/s, and 200 ms CPU. The separately matched eight-worker Node SQLite
control measured 71.4 ms, 27,812 req/s, and 300 ms CPU. The first VJ readiness
observation was 402 ms, so the five-run median is reported with the
individual-run spread retained. The worker control is an execution-model
experiment, not a replacement for either product result. These data say that
restored-artifact readiness is competitive for this application while VJ
steady-state request CPU remains materially higher; they do not identify one
subsystem as the cause. Source-cold VJ remains about 5.2x slower in its
separate five-run comparison, and needs fresh stage decomposition before any
compiler rewrite.

Order the next architecture work by measured scope and proof dependency:

1. **Close the value trust-boundary design before touching predicates.** The
   registry is reached from feedback/type observation and JSON/runtime paths,
   while raw external values still require forged/stale-pointer rejection.
   Specify internal-value provenance, host ingress/egress handles, native
   value ownership, GC roots, and VM-owner transitions as one contract. Then
   test whether this boundary removes repeated registry membership work from
   trusted internal execution without weakening any external check. Do not
   change the tag encoding first: any additional tag requires an encoding
   tradeoff and cannot prove pointer validity or liveness.
2. **Keep the full-sweep collector correct until store ownership closes.**
   Page-slot reuse fixed the observed memory fragmentation. Remaining sweep
   samples and 18.6 million inspected nodes justify a generational design
   study, but the incomplete barrier inventory and publicly mutable object
   fields make enabling a minor collector unsafe. Finish the write/root
   inventory and quantify mark versus sweep CPU before selecting barriers or
   generations. The standalone `GenGC` is not a drop-in candidate.
3. **Treat feedback-site indexing as a bounded follow-up, not the headline
   fix.** The latest profile puts recorder plus offset lookup near 4% of owner
   sample weight. First get linked-program static-site/live-payload counts and
   prove the canonical compiler-to-artifact site identity. Even perfect
   elimination cannot by itself explain the remaining product gap.
4. **Do not redesign async activation from inclusive stacks.** The stack
   confirms that async activation is on the request path, but current evidence
   does not isolate its exclusive cost. Retain the product and matched
   worker-thread Node controls, then use a same-workload owner/worker profile
   and phase counters to split dispatch, Promise resume, DB queue/execution,
   and response serialization before choosing an activation ABI.

This order starts with a cross-cutting correctness boundary that can remove a
measured repeated check, while keeping GC and feedback as separate design
decisions. Every candidate has an explicit ceiling or missing proof; none is
allowed to become a large rewrite merely because a mature runtime uses a
superficially similar mechanism.


## Evidence refresh: matched Node worker model and default startup trace (2026-09-25)

A counterbalanced five-pair Node control now keeps the same fixture, SQL,
response contract, paths, concurrency 16, keep-alive, and full body validation,
while changing only database scheduling between synchronous `node:sqlite` and
an eight-thread `worker_threads` pool. Each mode validated 15,000/15,000
responses across five rounds and exited cleanly. The medians were:

| Runtime/control | Throughput | p95 | Process CPU | RSS | Readiness |
|---|---:|---:|---:|---:|---:|
| VJ ordinary default `vj run` | 9,388 req/s | 2.455 ms | 690 ms | 55.7 MB | 28.8 ms median* |
| Node synchronous SQLite | 19,060 req/s | 1.370 ms | 200 ms | 93.5 MB | 51.9 ms |
| Node SQLite in 8 worker threads | 27,812 req/s | 0.947 ms | 300 ms | 179.2 MB | 71.4 ms |

`*` The VJ timing set's first readiness observation was 402 ms; the remaining
four were 26.7–29.2 ms. Timing runs had tracing disabled and did not themselves
prove artifact selection. A separate trace-only run through the same ordinary
default selector admitted `artifact.accepted.linked-image`, emitted no
`source.parse`, served and validated ten real fixture-backed requests, and
exited gracefully. This verifies the selected path without treating its
instrumented 64.8 ms readiness as performance evidence.

The worker-thread control changes the Node product result materially: Node's
throughput rises from 19.1k to 27.8k req/s while CPU rises from 200 to 300 ms
per 3k-request round, and RSS nearly doubles. The product comparison remains
ordinary VJ versus idiomatic synchronous Node SQLite; the worker mode is a
separate scheduling control, not a substitute or a language-only verdict. In
this run VJ's ordinary path used about 2.3x the process CPU per request of the
Node worker control and delivered about one-third its throughput. The similar
SQL and response contract make this useful evidence, but not a proof that the
remaining difference belongs to any single VM component.

A fresh eight-second Apple Time Profiler capture was also taken during the
ordinary default 100k-request, concurrency-16 workload. Its time-profile table
contained 10.135 CPU-seconds of running-thread sample weight: 8.372 on the
service owner and 1.763 on the SQLite worker. The leading owner-thread
exclusive sample weights were GC sweep 441 ms (5.27% of owner-thread weight),
mutex-unlock work 267 ms (3.19%), `registered_object_contains` 242 ms (2.89%),
`vj_runtime_feedback_record_call` 229 ms (2.74%), `get_or_create_operation`
167 ms (2.00%), and `baseline_tier_invoke` 141 ms (1.68%). The worker's top
entries included SQLite execution (145 ms) and allocation/memory-copy work.
This is a sampled diagnostic, not timing credit or a direct per-request cost
model; the benchmark run under profiling is excluded from latency comparisons.
It refreshes the priority ordering: full sweep, global object-validity lookup,
and per-call feedback bookkeeping all remain measurable after the earlier
continuation-admission reorder. Do not sum allocator/mutex entries into parent
routines as though the sample stacks were independent costs.

The next design work should compare two cross-cutting contracts before another
hot-path edit: (1) V8-style stable, compiler-assigned feedback slots so common
feedback recording/query avoids bytecode-offset hash lookup; and (2) one
internal tagged-value / checked external-handle boundary so valid in-VM values
do not repeatedly enter the global object registry while forged, stale, and
foreign handles remain rejected. Keep the non-moving collector's root and
sweep costs as a separate candidate: measured sweep is material, but a
correct generational design still requires a complete write-barrier/embedding
mutation contract. Do not combine all three mechanisms into a broad rewrite
before their ownership and ABI boundaries are specified. Primary mechanism
references: [V8 feedback vector source](https://github.com/v8/v8/blob/main/src/objects/feedback-vector.h), [V8 bytecode feedback operands](https://github.com/v8/v8/blob/main/src/interpreter/bytecodes.h), [V8 tagged values](https://github.com/v8/v8/blob/main/src/objects/tagged.h), and [Go PGO's representative-profile guidance](https://go.dev/doc/pgo).

### Current owner-thread profile with JIT self-sample attribution

A follow-up diagnostic attached Apple's Time Profiler to the ordinary default
`vj run vjblog/api.vj` server during the populated 100,000-request,
concurrency-16 workload. The benchmark validated all 100,000 response bodies
and exited gracefully. Artifact selection was unverified in this capture, and
the profiler plus JIT range-event recording perturbs execution; its reported
throughput, CPU, RSS, and readiness are therefore excluded from performance
comparisons.

The exported Time Profiler table has 7,824 ms of sampled running-thread CPU:
6,676 ms on the service owner and 1,148 ms on other threads. JIT address ranges
were recorded in the same process and matched conservatively to the sampled
instruction pointer. Of owner samples, 288 ms (4.31%) mapped uniquely to a VJ
baseline or Mid-tier function; 67 ms (1.00%) landed in address ranges whose
reuse overlapped the capture and were excluded as ambiguous. These are
exclusive sample weights, not elapsed request time or an A/B speedup.

The leading identifiable owner-thread exclusive weights were
`registered_object_contains` 294 ms (4.40%),
`vj_runtime_feedback_record_call` 246 ms (3.68%),
`get_or_create_operation` 178 ms (2.67%), `baseline_tier_invoke` 148 ms
(2.22%), and `scalar_call_mismatch_index` 98 ms (1.47%). The offset lookup's
178 ms was called from call, branch, object-load, and object-store feedback;
78 ms came from call feedback and 44 ms from branch feedback. Registry checks
occurred under call-feedback classification, JSON static-object writes,
forwarded native feedback, GC validation, and explicit registered-object
queries. A second pass resolved the exported XML frame references and grouped
exclusive mutex-symbol samples by their full caller stacks. It attributed
1,243 ms of owner-thread sample weight to mutex symbols; 934 ms (14.0% of the
6,676 ms owner total) occurred in stacks containing
`registered_object_contains` or `vj_gc_is_registered_object_impl`, 299 ms in
feedback/baseline-dispatch stacks, and 10 ms in other stacks. This is CPU
sample-weight attribution, not mutex acquisition count or measured lock-wait
time. The 934 ms are distinct leaf samples from the 294 ms sampled directly in
`registered_object_contains`; together they locate a lock-heavy global
registry call path. It crosses the runtime's value-trust boundary and is not
an HTTP route-matching hotspot. The evidence raises the process-global
registry's synchronization and trust-boundary design above feedback hash
layout as the first runtime architecture decision, while leaving feedback
recording as a separate secondary target. It still does not prove that
removing this cost alone closes the Node gap.

Attributing each of those lock samples to its nearest registry caller gives
362 ms under `vj_gc_is_registered_object_impl`, 133 ms under
`vj_runtime_feedback_observe_call_target`, 111 ms under
`baseline_forwarding_native_target`, 95 ms under VM garbage collection, 88 ms
under `vj_runtime_feedback_record_call`, 34 ms under `builtin_dynamic_tier_call`,
and 16 ms under object-load feedback. These are mutually exclusive nearest-
caller buckets; they show that most cost reaches the registry from internal
dispatch, feedback, and GC paths rather than direct host ingress. The host
boundary still needs checked handles, but it cannot remain the sole policy
behind a predicate used by both trusted runtime values and raw embedder values.

This fresh 100k profile did not rank full sweep among its leading self frames,
while a separate earlier 300k profile attributed 5.27% of owner sample weight
to sweep. Treat that difference as workload/window variation, not proof that
the collector got faster. The next design checkpoint is now narrower: complete
the caller/ownership matrix for `registered_object_contains`, separate the
VM-internal proof of value validity from host/raw-value validation, and
establish whether owner-thread confinement can remove process-wide
synchronization from the trusted path without weakening stale, forged, or
foreign-VM rejection. In parallel, map feedback recording from bytecode site
identity to sparse payload, but do not implement feedback-layout changes
before the registry/ownership contract is decided. The 4.40% direct function
sample and the 14.0% attributed mutex stack weight are different views of the
same call path and must not be added as independent subsystem costs. Neither
by itself proves the 2–3x throughput gap can be closed.

Reproduction used the ordinary benchmark runner with
`VJ_JIT_CODE_MAP=<events.jsonl>`, then attached
`xcrun xctrace record --template 'Time Profiler' --attach <server-pid> --time-limit 8s`.
The profiler table was exported with the `time-profile` XPath only; the full
trace/TOC was deleted because it includes the process environment. Retained
artifacts are the body-validated benchmark record (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-current-default-xctrace-jit-100k-20260925.benchmark.json`), JIT range events (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-current-default-xctrace-jit-100k-20260925.jit-events.jsonl`), filtered Time Profiler samples (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-current-default-xctrace-jit-100k-20260925.time-profile.xml.gz`), and self-sample/JIT join summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-current-default-xctrace-jit-100k-20260925.summary.json`). The summary records that the xctrace command wall duration includes attach/export overhead; the actual sampled running-thread weight is reported separately.

Reproducible records: counterbalanced Node database-model A/B (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/node-db-model-ab-3000-5round-20260925.json`), ordinary VJ default timing (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-default-3000-5round-20260925.json`), and separate ordinary-selector startup trace (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-default-startup-trace-10req-20260925.json`). The records contain runtime/build and workload metadata; the reproducible harness is `scripts/benchmarks/run_vjblog_api_baseline.mjs`. Commands:

```sh
BENCHMARK_VJBLOG_LANE=node-equivalent BENCHMARK_NODE_DB_AB=1 BENCHMARK_REQUESTS=3000 BENCHMARK_ROUNDS=5 BENCHMARK_CONCURRENCIES=16 BENCHMARK_POPULATED_FIXTURE=1 BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN=1 BENCHMARK_OUTPUT=/tmp/node-db-model-ab.json node scripts/benchmarks/run_vjblog_api_baseline.mjs
BENCHMARK_VJBLOG_LANE=default BENCHMARK_REQUESTS=3000 BENCHMARK_ROUNDS=5 BENCHMARK_CONCURRENCIES=16 BENCHMARK_POPULATED_FIXTURE=1 BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN=1 BENCHMARK_OUTPUT=/tmp/vj-default.json node scripts/benchmarks/run_vjblog_api_baseline.mjs
BENCHMARK_VJBLOG_LANE=default BENCHMARK_STARTUP_TRACE=1 BENCHMARK_REQUESTS=10 BENCHMARK_ROUNDS=1 BENCHMARK_CONCURRENCIES=1 BENCHMARK_POPULATED_FIXTURE=1 BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN=1 BENCHMARK_OUTPUT=/tmp/vj-default-startup-trace.json node scripts/benchmarks/run_vjblog_api_baseline.mjs
```


## Current endpoint-isolation and continuation evidence (2026-09-25)

A five-pair, counterbalanced endpoint isolation run used 50,000 fixture-backed
requests per run at concurrency 16, ordinary default VJ selection, and the
Node worker-thread control. Every response body/status was validated and every
server exited gracefully. VJ throughput clustered narrowly across all three
routes: `/health` 11,156 req/s (Node 8-worker control 31,930, 2.86x),
`/api/metadata` 10,449 (Node 43,554, 4.17x), and `/api/posts` 10,155
(Node 38,138, 3.76x). The raw runs and full summaries are in
`endpoint-isolation-final-20260925` (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/endpoint-isolation-final-20260925/`)
and its summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/endpoint-isolation-final-20260925/statistics.json`).
This clustering is evidence for a shared VJ request/runtime cost, rather than
SQLite being the sole cause. It does not identify a specific runtime mechanism.

A fresh ordinary-default diagnostic captured 10,000 populated-fixture
`/api/posts` requests at concurrency 16. All 10,000 bodies returned HTTP 200
and the child exited gracefully. The trace shows the linked startup image was
accepted before VM execution; the paired ordinary startup trace records 9.604
ms to `listener.ready` and 31.848 ms to `startup.end`, with the explicit
linked-image mmap and trusted-no-payload-scan phases. Its measured readiness
was 33.714 ms. This startup trace is instrumented and is not timing evidence
for uninstrumented comparisons. See the startup trace record (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-default-startup-trace-final-20260925.json`).

The same-build continuation trace falsifies the earlier claim that request
traffic repeatedly spends seconds compiling the same rejected async
continuations. Both hot async bodies (`handlePostsListAsync$asyncBody` and
`listPublicSummaryPageWithTotalResultAsync$asyncBody`) repeatedly report
`continuation_code_already_current`, with three published continuation bodies
each. The only recurring compile rejection in this route trace is
`graph_invalid_decode` for `router.vj::nextSegmentIndex`: 55 attempts and
7.741 ms cumulative compiler time. It is a real compiler rejection to
investigate, but this measured cost is too small to explain the multi-fold
HTTP gap. The previous multi-second rejected-continuation figure is stale for
the current build and must not drive the redesign. See the
compact current-build tier summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-tier-trace-summary-20260925.json`)
and the full diagnostic report (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-tier-trace-20260925.json`).

The first captured tier trace contained 66 malformed JSONL lines. Two separate
causes were identified and corrected. Tier, continuation, and dispatch events
used independent writers for the same file; they now share one process-wide
record lock. The remaining invalid `callsite_sampled.target` values came from
the stats accessor dereferencing a weak cached `VjNative*` to read its managed
name after that object had retired. Baseline callsites now copy a dynamic
target name when it is first observed, and the stats accessor reads that owned
snapshot without dereferencing a cached runtime target. A final concurrent
ReleaseFast trace recorded 22,768 valid JSONL records and zero invalid lines;
all 2,000 `/health` responses were validated and the server exited gracefully.
The integrity summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-tier-trace-validated-2000-20260925.json`)
and compressed raw trace (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-tier-trace-validated-2000-20260925.jsonl.gz`)
are retained. Trace-enabled throughput is diagnostic-only because per-event
file I/O perturbs the workload. The VM regression suite passed 434/434 after
the change and `make release` completed successfully. This diagnostic repair
receives no runtime-performance credit; request CPU remains the unresolved
product bottleneck.

The current next step is a design review of the shared runtime hot path using
exclusive CPU attribution: object validity/ownership checks, feedback-site
lookup and update, interpreter/baseline dispatch, value representation, and
allocation/GC. The endpoint evidence rules out focusing solely on SQLite or
route matching. No further continuation-admission redesign should be made
unless a fresh trace shows a material cost after trace integrity is fixed.

## Current-worktree startup and request baseline (2026-09-25)

The current dirty worktree built successfully with `zig build --release=fast`.
All measurements below use that ReleaseFast binary on an arm64 Mac mini with
Node.js v24.14.1. The benchmark uses the ordinary VJ default selector, a
populated deterministic database fixture, the same three GET paths, 100,000
requests per round, concurrency 16, keep-alive, complete response-body
validation outside the timed load interval, and required graceful shutdown.
Every timed round validated all 100,000 bodies and exited with status 0.

| Runtime lane | Median readiness | Median throughput | Median p95 | Median process CPU | Median RSS |
|---|---:|---:|---:|---:|---:|
| VJ default selector | 29.0 ms | 10,455 req/s | 1.585 ms | 12.66 s | 290.8 MiB |
| Node, synchronous SQLite | 57.4 ms | 24,081 req/s | 1.191 ms | 4.34 s | 104.4 MiB |
| Node, counterbalanced 8-worker SQLite control | 71.2 ms | 41,247 req/s | 0.531 ms | 6.43 s | 222.2 MiB |

The Node sync/worker pair is counterbalanced; the VJ sweep was collected
separately, not interleaved with it. VJ therefore remains about 2.30 times
slower than the synchronous Node control and 3.94 times slower than the
asynchronous worker control on sustained throughput. The request and response
contract is matched, but the database scheduling modes differ by design; keep
the two Node controls separate. These measurements establish the current gap,
not a causal comparison of any one VJ change.

The ordinary default VJ selector was separately traced and admitted a
`linked-image` before VM execution. That traced process reported 34.0 ms to
external health readiness and 9.6 ms to the internal listener-ready event.
The trace is diagnostic and is not used as timing evidence. In a separate
forced source-cold lane, five uninstrumented rounds had a median 282.5 ms to
external readiness; Node's synchronous control median was 57.4 ms. A separate
source trace measured 123.4 ms in semantic analysis, of which 95.8 ms was
source interface preparation; parsing took 0.44 ms, IR generation 0.83 ms,
and bytecode generation 0.93 ms. The trace's top-level application run took
192.5 ms, an inclusive interval that overlaps initialization work. This
rules out the parser as the current cold-start target. Warm linked-image
startup and forced source-cold startup are separate execution modes and must
not be combined into one average.

The current 500,000-request default-lane diagnostic validated every body and
shut down gracefully. It measured 9,834 req/s and 61.64 s of process CPU; the
benchmark's per-round artifact field was unverified, while the observed
server command used `vj-server --trusted-local-image` and the separate
ordinary-selector trace confirmed linked-image admission. A 5.615-second
Time Profiler sample collected 4.874 s of owner-thread sample weight and
0.726 s on other threads. Its leading owner self frames were GC sweep (5.11%),
object free (4.14%), registered-object validation (3.53%), and runtime call
feedback (2.50%). Generated-code ranges were not joined in this capture. The
inclusive `vm_task_process_call` stack share was 41.36%; this includes work
performed underneath the call, so it is not the task wrapper's exclusive
cost. The same applies to other inclusive stack shares. Filtered samples and
the compact summary are retained in the current 500k profile (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-500k-time-profile-20260925.xml.gz`)
and its attribution summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-500k-time-profile-summary-20260925.json`).

An unprofiled 100,000-request diagnostic run with VM counters recorded
102 collections, 18,680,964 swept-object examinations, 8,499,983 reclaimed
objects, and 1.232 s cumulative GC time. It allocated 794.9 MB and freed
786.8 MB over the process lifetime, despite only 54.8 MB of managed bytes
being live at the snapshot. The separate force-GC probe ran two additional
full collections after request timing; after them 436,816 objects and 166,667
fulfilled Promise records remained. The Promise registry had no pending
records, reactions, settlement subscribers, native-Future bindings, or owned
results at that snapshot. These counts do not identify the roots that keep the
managed Promise wrappers reachable, nor do they assign the extra handle
references. They are not evidence of a leak by themselves.

The evidence raises two architecture-level candidates for the next design
pass: high object churn/full-heap scanning, and the generic task-call layer
used to start ordinary async functions. The profile and counters do not prove
which one contributes more exclusive CPU. The 100k force-GC snapshot reports
166,667 live `js_promise` wrapper objects and 166,667 registry records, with
100,001 records at one reference and 66,666 at two references. Source tracing
shows that the registry root visitor marks settled results and reaction
callbacks, while `vm_mark_object` treats Promise wrappers as leaves. Registry
rooting can keep a result graph alive without directly rooting its wrapper;
it does not explain why all wrappers remain reachable. The actual VM root
paths and extra reference owners remain unassigned. Before implementation,
trace those wrapper roots and per-endpoint activation lifecycle, and collect a
fresh JIT-range-mapped CPU profile over the same ordinary workload. Do not
prioritize the 2.5% feedback self-frame over these broader costs without a
causal A/B. Raw benchmark records, counter snapshots, startup traces, and the
ReleaseFast binary identity are listed in the 2026-09-25 evidence manifest (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-performance-baseline-summary-20260925.json`).


## Source interface preparation profile (2026-09-26)

One instrumented source-cold VJBlog run measured 280.63 ms to external
readiness, validated 10/10 response bodies, and exited gracefully. The run
selected the `source-compiler` lane with the source-cache benchmark disabled;
its timing is diagnostic, not an ordinary-default startup comparison.

The trace attributed 90.64 ms to preparing 50 source interfaces across 112
dependency edges. The command reported 117.41 ms for semantic analysis,
including that interface-preparation interval. Parsing took 0.44 ms, IR
generation 0.73 ms, and bytecode generation 0.92 ms. This confirms that
front-end semantic work remains the source-cold startup cost center; it does
not prove that all of the semantic cost can be eliminated or cached safely.

The module pass profiler assigned 23.21 ms of `transport.vj` promotion to
`DeclCollection`. A separate declaration-detail trace localized most of that
pass to five imports. Cache-hit module-load checks and the instrumented export,
owner, effect, and signature-snapshot operations accounted for only small
fractions of the cost. The remaining time inside import declaration binding
is not yet attributed. Hash-table changes, eager-export removal, and
parallelization are therefore hypotheses, not implementation decisions.

The next experiment must isolate each major import-binding sub-operation and
repeat it on the same source module graph. It must identify the exact work
before choosing whether to remove it, encode it in an authenticated module
interface, or change the compiler's query boundary. Any resulting design must
distinguish module API data from implementation bodies and preserve
dependency-granular invalidation. Go's indexed export data and Swift's indexed
serialized modules demonstrate lazy access to module declarations; Rust's
stable dependency fingerprints support incremental query reuse. Those
mechanisms are relevant design evidence, not proof of VJ correctness or a
measured VJ speedup. Detailed observations and reproduction are in the
[source-interface profile record](../research/evidence/vj-source-interface-profile-2026-09-26/README.md).

A follow-up module-load profile found a second frontend pass in the
source-implementation hydration path. After the 50-module interface
preparation, hydration emitted 22 source-load records across 18 paths, with
four paths repeated. The per-module diagnostic durations sum to 15.74 ms
(2.33 ms parsing and 9.64 ms semantic binding); these are instrumented nested
durations, not a separate wall-time delta. An exact-process CPU sample shows a
hydration worker entering `module_loader_load_source`, then
`module_bind_source_declarations_to_interface` and
`semantic_collect_import_declarations_impl`. This proves overlapping source
and interface work for a subset of modules, but not that the overlap explains
the full cold-start gap. The 100,000-request profile run validated every
response but exceeded its graceful-shutdown deadline and was force-killed;
its timings are rejected. The next design question is how one immutable,
loader-independent semantic-interface owner can serve both the source graph
and hydration workers without reparsing or rebinding dependency interfaces,
while keeping each requested implementation's AST and mutable compiler state
worker-owned.

The ownership audit now resolves the design direction: a cloned worker symbol
table still borrows `Type*`, AST declaration, and module pointers from its
semantic owner, while ordinary semantic preparation mutates parsed ASTs through
macro expansion and async/await lowering. The current loader-lifetime retention
keeps some owners alive but does not establish immutability or safe concurrent
sharing. The new [source interface ownership redesign](../plan/vj-source-interface-ownership-redesign-2026-09-26.md)
defines separate parsed-source, immutable interface, implementation, and
runtime-instance products; stable identities; publication and invalidation
invariants; migration gates; and correctness/performance acceptance. This is a
design decision, not an implementation or speedup claim. It does not resolve
the exact expensive sub-operation inside import `DeclCollection`, which still
requires focused attribution before implementation scope is expanded.

## Follow-up CPU profile: GC root traversal dominates owner-thread samples (2026-09-26)

**Historical diagnostic; its GC attribution is not representative of the current
ordinary profile.** The run below enabled JIT code mapping and reported a much
slower workload than the ordinary timing lane. A later Time Profiler capture
without JIT mapping is recorded in the next section and does not reproduce the
39.8% mark/root share. Do not use the earlier profile alone to select or justify
a collector redesign.

An 8-second macOS Time Profiler capture was attached to the ordinary default VJ
server while it served 300,000 populated mixed-route requests at concurrency
16. Every response body was validated and shutdown was graceful. The capture
was diagnostic: JIT code mapping was enabled, so its 7,493 requests/s and
46.52 seconds of process CPU are not performance-comparison results. The
full trace bundle was removed after export because it contains host
environment metadata. The compact profile attribution summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-current-default-300k-time-profile-summary-20260926.json`)
was retained; the filtered XML itself was not retained.

Across 8.444 seconds of sampled running owner-thread weight, self samples
attributed 1.770 seconds (21.0%) to `for_each_root_locked` and 1.587 seconds
(18.8%) to `vm_mark_value`. These frames represent the VM mark phase and total
39.8% of owner-thread samples. The leading stack reaches them through
`vj_vm_collect_garbage_impl`, often from baseline object/array allocation and
safepoints. By comparison, `vj_gc_sweep_unmarked_impl` accounted for 1.3% of
owner self samples, managed-object registry validation for 1.1%, and runtime
call feedback recording plus operation lookup for 3.4% combined. SQLite's
`sqlite3VdbeExec` accounted for 11.6% of the much smaller worker-thread sample
weight; worker samples are not directly comparable to owner samples because
those represent different thread populations and activity.

The source confirms a structural candidate: the VM's active value collector
marks its VM stack, frames, globals, runtime feedback, standard-library roots,
and Promise roots, then sweeps the VM heap's linked object list. A separate
generational collector implementation exists under `src/runtime/gen_gc.cpp`,
but the VM's object creation and collection path uses `vj_gc_heap_*` and
`vj_vm_collect_garbage_impl`; the generational collector is not currently the
VM's active heap. This is not yet proof that replacing the collector is the
correct fix. The immediate design task is to establish collection frequency,
bytes allocated between collections, live-set size, root counts by family,
and mark work per collection on an uninstrumented ordinary run. Then compare
the existing VM collector with mature generational designs, including V8's
young-generation collection and Go's concurrent mark accounting, before
choosing a root-set, heap-layout, or collection-policy redesign. Do not change
the threshold alone: it can reduce pauses while allowing excessive retained
memory, and the current profile does not establish that trade-off.

The implementation change that removed the owner-activation Future-reference
leak remains a correctness fix; its paired ordinary benchmark still measured
10,689 req/s median against 23,178 req/s for the synchronous SQLite Node
control, with 6.96 seconds versus 2.34 seconds of median process CPU. This
confirms that the overall performance goal remains unmet and does not attribute
the remaining gap to that ownership fix. Readiness measurements from that
benchmark are not used to certify artifact-selection behavior because the
benchmark metadata marked artifact evidence unverified.

## JIT self-time attribution for the mixed request path (2026-09-26)

The previous profile established native C++ helper costs but could not tell
which VJ functions were represented by anonymous JIT addresses. A same-process
capture now records Time Profiler leaf samples together with the existing
`VJ_JIT_CODE_MAP` add/remove events and joins addresses only to code ranges
whose lifetime overlaps the sample window. The run served 300,000 populated
mixed-route requests at concurrency 16; all responses validated and shutdown
was graceful. Time Profiler and the JIT event log were enabled, so its benchmark
timings are diagnostics only. The ordinary default lane's artifact-selection
evidence remains `unverified`.

The capture contained 8.473 seconds of owner-thread samples. It uniquely
mapped 348 JIT leaf addresses; 123 addresses were ambiguous because multiple
code generations overlapped the window, and 6 were unmapped. Across the 63
mapped VJ functions, leaf/self samples total 348 ms (4.11% of owner-thread
sample weight): 270 ms (3.19%) in baseline code and 78 ms (0.92%) in Mid-tier
code. The highest VJ self-time was `router.vj::findMatchedRouteIndex` at 29 ms
(0.34%), followed by `appServer.vj::dispatchRoutePhase` at 15 ms (0.18%) and
`responseCore.vj::buildCustomHeaders` at 14 ms (0.17%). These are sampled CPU
weights, not a complete execution census; the ambiguous code-address share is
left unattributed.

The corresponding C++ leaf samples were materially broader: runtime call
feedback 200 ms (2.36%), feedback-site hash lookup 168 ms (1.98%), managed
object validation 193 ms (2.28%), baseline invocation 166 ms (1.96%), call
shape checking 135 ms (1.59%), and `vm_cached_global_cell` 110 ms (1.30%). The
two pthread lock slow-path symbols accounted for 439 ms combined (5.18%); that
is symbol attribution, not proof those samples all belong to one lock or one
subsystem. `vm_task_process_call` self time was 24 ms (0.28%), and active-call
parking was 19 ms (0.22%). Their frequent inclusive appearances show that
async task activation is exercised, but do not establish it as the dominant
exclusive CPU cost. GC mark/sweep symbols likewise remain well below the
earlier JIT-mapped 39.8% claim in this capture.

### Root-cause decision

The evidence rejects three tempting narrow diagnoses as the lead performance
target: route matching has low VJ self time, the generic task-call functions
have low exclusive self time, and current profiles do not reproduce GC mark
dominance. The strongest confirmed cluster is the execution boundary between
baseline-generated code and VM services: calls that are not lowered by a
proven inline case enter shared baseline call machinery; feedback is looked up
by bytecode offset; value classification can consult a process-wide object
registry; and call shape/target validation runs around tier entry. Some
dynamic sites have guarded inline lowering, so this is not a claim that every
dynamic call re-enters the generic dispatcher. The profile does not prove
that this cluster causes the whole throughput gap. It does show that changing
the router algorithm, GC threshold, or activation queue first would not
follow the current self-time evidence.

Source inspection confirms that the baseline emitter generates native
instructions for locals, branches, integer operations, and selected aggregate
operations, while several general operations call C++ builtins and dynamic
calls use `builtin_direct_call`/`baseline_call_value`. This mixed lowering
strategy preserves general semantics through a shared runtime boundary, but
also means the baseline tier does not eliminate all per-operation VM helper
cost. V8's Sparkplug design addresses interpreter bytecode decode/dispatch
overhead by cheaply translating bytecode to native code; V8 reports that this
baseline tier improves real workloads by roughly 5–15%, with workload
variation ([V8 Sparkplug design and measurements](https://v8.dev/blog/sparkplug)).
The VJ lesson is not to add another tier: VJ already has native baseline code.
The design question is whether its common operation/call boundary can preserve
generic semantics while avoiding repeated generic classification, feedback
lookup, and frame re-entry on stable sites. V8's feedback vectors, CPython's
inline bytecode caches, and Go's read-mostly interface tables remain relevant
mechanisms, but each must be evaluated against VJ's GC roots, deoptimization,
artifact format, and public raw-value boundary.

### Baseline execution contract: current state and unresolved decision

Source inspection closes part of the control-flow question. A baseline
activation reserves a VM value-stack window and generated code keeps the slot
base and stack depth in host registers. A helper transition publishes the
current depth and bytecode offset in `VjBaselineFrame`, calls a C++ function
with that frame plus an immediate, then reloads the slot base and depth. The
helper reports success or failure through a boolean; exceptional, suspended,
and unsupported paths must be distinguished through frame/VM state or a
transfer to the interpreter. This is a concrete machine/runtime ABI, not an
abstract claim that baseline code is simply “native.”

The lowering categories observed in `src/vm/baseline_compiler.cpp` are:

| Operation family | Current execution path | State made visible at the boundary |
|---|---|---|
| Locals, constants, branches, selected integer operations | Emitted machine instructions over the VM slot window | Backedges publish a safepoint before polling; branch feedback uses a helper. |
| General bytecodes | Generated call to a C++ builtin selected at compile time | Stack depth and bytecode offset are published; slot base and depth are reloaded after the helper. |
| Direct or linked calls without a proven inline lowering | `builtin_direct_call` or a linked-call helper, then call-site resolution and baseline/native/interpreter dispatch | Caller slots are published before nested execution; result, error, suspension, and fallback state must survive re-entry. |
| Guarded dynamic inline cases | Target/contract checks followed by inline machine operations | Guard failure must resume with the exact pre-operation bytecode state; GC roots must cover values live across the check. |

This maps the contract boundary but does not establish its aggregate cost.
The earlier profile's 4.11% VJ leaf/self share bounds only work sampled
directly in mapped VJ machine-code ranges. C++ helper self samples can be
called by baseline code, the VM, or other runtime layers, so they do not bound
generated-code overhead. The follow-up attribution capture below now maps
these helper leaves to their nearest mapped VJ frame and verifies linked-image
selection on the default command. That connects the shared helpers to many
baseline and Mid-tier call sites, but it does not prove a single direct caller
or a single owning lock. The data now supports a candidate comparison; it
still does not select one mechanism by itself.

The candidate mechanisms must be compared against the same semantics: a
shared C++ operation ABI with fewer state conversions, per-function
compiler-assigned feedback slots, and a baseline frame/call ABI that reduces
repeated dispatcher work. Each candidate must state its behavior for arity
and type contracts, owner-thread access, root publication at allocating
safepoints, exceptions, async suspension, deoptimization, code invalidation,
artifact identity, and interpreter re-entry. The runtime value/root/owner ledger in
[`vj-runtime-value-boundary-redesign-2026-09-25.md`](vj-runtime-value-boundary-redesign-2026-09-25.md)
owns provenance and lifetime; this document owns performance attribution and
the decision about which call-boundary mechanism is worth changing. That
separation resolves the design overlap without duplicating either contract.

### Mature-runtime mechanisms and their VJ trade-offs

The relevant designs solve different parts of this boundary and should not be
collapsed into a generic inline-cache proposal:

| Runtime | Mechanism and reason | VJ adaptation candidate | Cost or mismatch |
|---|---|---|---|
| V8 Sparkplug | Baseline frames mirror interpreter frames to make tier transitions cheap. Sparkplug maps generated-code ranges back to bytecode offsets and reuses a frame slot for the function feedback vector. | Compare repeated frame publication with a stable baseline frame, a code-offset map, and directly addressable feedback metadata. | VJ helpers and GC currently rely on published stack depth and bytecode offset at safepoints. A PC map adds metadata and lookup/validation work; it cannot replace root maps or exact exception positions. [V8 Sparkplug](https://v8.dev/blog/sparkplug) |
| CPython 3.11 adaptive interpreter | PEP 659 specializes individual instructions, stores family-specific cache entries alongside quickened bytecode, and rapidly returns to adaptive/generic behavior when assumptions fail. | Give eligible VJ operations compiler-assigned, function-local feedback indexes and bounded payloads to avoid hashing by bytecode offset. | VJ already emits native baseline code; replacing it with opcode quickening is not implied. Payload layout, image serialization, invalidation, and atomic publication still need design. [PEP 659](https://peps.python.org/pep-0659/) |
| Go runtime interface dispatch | Common itab lookup is read without the table lock; mutation is protected on a miss. This favors immutable/read-mostly dispatch metadata. | Preserve owner-local reads and move feedback metadata mutation/allocation out of repeated observations where possible. | An itab is narrower than VJ callable values. A faster global lookup cannot replace stale/forged/foreign-value checks or GC liveness. [Go runtime `iface.go`](https://github.com/golang/go/blob/master/src/runtime/iface.go) |

These sources motivate candidates; none establishes that its corresponding
mechanism is VJ's bottleneck or that adopting it will close the product gap.
The latest profile still shows costs distributed across feedback,
object-validation, tier dispatch, locks, allocation, and copying. Candidate
ranking must account for both the measured self-time ceiling and the distinct
correctness contracts.

No runtime implementation should begin from the current profile alone. Once
the design selects a mechanism, correctness acceptance must cover VM/native
parity, stale/foreign-value rejection, and collection at every changed
safepoint. Performance acceptance must use counterbalanced ordinary default
`vj run` and semantically matched Node workloads, verified artifact selection,
full response validation, and uninstrumented timing. Cold source startup,
restored-image readiness, first request, sustained throughput, CPU, and RSS
remain separate reported measures.

Evidence records:
JIT self-time attribution summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-jit-self-attribution-mixed-300k-20260926.summary.json`),
JIT code range events (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-jit-self-attribution-mixed-300k-20260926.events.jsonl`),
profiled benchmark record (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-jit-self-attribution-mixed-300k-20260926.benchmark.json`),
and inclusive JIT frame map (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-jit-symbol-map-mixed-300k-20260926.summary.json`).

## Default-selector call-boundary attribution (2026-09-26)

A second capture fixes the main evidence gap in the prior profile: this run's
ordinary `vj run app.vj` process has an explicit startup-trace record proving
that it admitted the linked image and did not observe `source.parse`. It served
300,000 populated mixed-route requests, validated every response body, and
shut down gracefully. The build identity is recorded with the result. Startup
tracing and Time Profiler were enabled, so the reported readiness, throughput,
and CPU timings are diagnostic only.

The Time Profiler export contains 8,404 one-millisecond owner-thread samples.
The largest exclusive leaf groups were mutex slow-unlock (286 ms), tiny
allocation (266 ms), free (216 ms), memory copy (199 ms), runtime call
feedback (194 ms), registered-object validation (187 ms), mutex slow-lock
(177 ms), and feedback-site lookup (169 ms). Those categories are spread
across many code paths. For example, mutex slow-unlock samples' nearest
mapped VJ frames included `stableAsyncRequest`, response construction,
`dispatchMatchedTypedRouteCore`, and route matching; feedback samples also
mapped to multiple request, response, and repository functions. This supports
a cross-cutting runtime-cost diagnosis, not one route-specific defect.

Mapping all frames inclusively is not a valid way to rank VJ functions here:
the long-lived listener is nested under the top-level VJ entry, so that outer
frame appears in most request stacks. Inclusive counts overlap by definition.
The retained profile summary therefore separates exclusive leaf weights,
nearest mapped VJ caller examples, and inclusive ancestry, and labels the last
as non-additive. The allocator and copy samples also cannot yet be assigned to
VJ object creation, SQLite, response serialization, or another source-level
operation from this profile alone.

This capture closes artifact-selection and caller-attribution gaps but does
not close causal attribution. It confirms that feedback, object validation,
call/tier dispatch, locks, allocation, and copying all participate in the
ordinary workload; no single sampled function explains the measured Node
gap. Source tracing does establish one architecture-level cause behind part
of the feedback/object-validation cluster: a generic object tag serves both
trusted VM values and raw pointer-shaped host values, so runtime type
classification consults the global registry; feedback classification can
repeat that check for a generic object. The value/ownership contract is
therefore the first correctness-driven architecture migration, not a claim
that it is the largest or sufficient performance fix. Keep registry
validation at host boundaries until the internal owner/root ledger closes.
Do not replace it with a faster global index, and do not prioritize a
baseline-frame rewrite without evidence that frame publication is material.

Feedback-site indexing remains a separate measured follow-up: the current
bytecode-offset hash lookup is real, but its sampled self cost is bounded and
does not justify bundling a bytecode/artifact format change into the value
migration. Allocation/free/copying is another large profile group whose
concrete VJ, SQLite, and response-serialization sources remain unresolved.
After the ownership contract passes correctness gates, an ordinary-path A/B
must measure its actual effect; then the next profile should identify the
largest remaining source-level cost before another architecture decision.
The complete sanitized analysis is in the [default-selector boundary
attribution summary](../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-boundary-attribution-mixed-300k-20260926.summary.json).

## Ordinary mixed-workload profiles without JIT mapping (2026-09-26)

To test whether the earlier GC result was caused by the profiler/JIT-map lane,
Time Profiler was attached for eight seconds during separate 300,000-request
mixed `/health`, `/api/posts`, and `/api/metadata` runs at concurrency 16. Both
runs used the same populated fixture, keep-alive clients, full response-body
and status validation, and graceful shutdown. The VJ runner used its `default`
lane; the Node control used synchronous SQLite. Neither run enabled VJ tier
tracing, JIT address mapping, forced GC, or Promise diagnostics. The harness
reported the VJ artifact-selection evidence as `unverified`, so this profile
does not close the ordinary-selector acceptance gate. The profiled timings are
diagnostic and are not performance-comparison evidence.

| Profiled run | Main-thread samples | GC mark/sweep self samples | Leading self samples |
|---|---:|---:|---|
| VJ | 7,249 | `vm_mark_object`: 26 (0.36%); `vj_gc_sweep_unmarked_impl`: 31 (0.43%); `for_each_root_locked`: 1 | mutex unlock slow path: 289 (3.99%); `vj_runtime_feedback_record_call`: 250 (3.45%); `registered_object_contains`: 217 (2.99%); `get_or_create_operation`: 196 (2.70%); mutex lock slow path: 190 (2.62%) |
| Node | 5,444 | GC-related frames were sparse across V8 collection work | `sqlite3VdbeExec`: 181 (3.33%); allocator free: 153 (2.81%); allocator tiny allocation: 136 (2.50%); `memmove`: 82 (1.51%); V8 keyed-load IC megamorphic: 77 (1.42%) |

The VJ profile contains 10,188 total samples across its service and worker
threads, with 7,249 on the owner/main thread. The Node profile contains 8,544
total samples, with 5,444 on its main thread. These totals are not directly
comparable as CPU time across different thread populations; the percentages in
the table are within each runtime's main-thread samples. The paired benchmark
artifacts show 300,000/300,000 validated responses and graceful exit for both
runs. They report 10,871.9 req/s and 34.30 seconds process CPU for VJ versus
23,978.2 req/s and 12.75 seconds for Node. Because Time Profiler was active and
the VJ artifact-selection result was unverified, those numbers describe the
profiled reproductions only; do not treat them as accepted parity measurements.

This profile **does not reproduce GC mark/root traversal as the leading
ordinary-path cost**. It shifts the active investigation to the combined
per-call runtime path: baseline tier invocation and call-shape checks, feedback
recording/site lookup, object validity checks through the global registry, and
mutex/allocation traffic. The direct self samples of any one named helper are
only a few percent, so deleting one helper cannot be assumed to close the
roughly 2.17x throughput gap from the separate counterbalanced benchmark. The
async activation/task-call chain remains an architectural candidate because it
is exercised repeatedly, but inclusive frames do not establish its exclusive
CPU cost. The next implementation decision requires a design that traces these
costs back to shared ownership and dispatch boundaries, then validates the
largest combined contributor with a same-workload ordinary-path A/B. Do not
start a generational-GC rewrite or an isolated feedback-map optimization from
the previous profile alone.

Compact profile and body-validation records:
VJ Time Profiler summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-uninstrumented-mixed-300k-20260926.summary.json`),
VJ benchmark record (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-uninstrumented-mixed-300k-20260926.benchmark.json`),
Node Time Profiler summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-node-sync-uninstrumented-mixed-300k-20260926.summary.json`),
and Node benchmark record (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-node-sync-uninstrumented-mixed-300k-20260926.benchmark.json`).

## Counterbalanced async-worker mixed-route comparison (2026-09-26)

The preceding mixed-route comparison used synchronous SQLite in Node and could
not answer whether VJ's async worker boundary itself was competitive. Five new
counterbalanced pairs now compare the ordinary default `vj run vjblog/api.vj`
lane with the equivalent Node application using eight SQLite workers. Each
process handled 300,000 populated `/health`, `/api/posts`, and `/api/metadata`
requests at concurrency 16 with keep-alive. Every response body and status was
validated, all processes exited gracefully, and diagnostics were disabled
during timing.

| Median | VJ default | Node workers | Ratio |
|---|---:|---:|---:|
| Throughput | 10,633 req/s | 42,086 req/s | Node 3.958x |
| Process CPU per validated response | 115.8 µs | 62.7 µs | VJ 1.845x |
| p95 latency | 2.454 ms | 0.524 ms | VJ 4.684x |
| Application readiness | 58.540 ms | 95.366 ms | VJ faster in this setup |
| RSS at readiness | 101.2 MiB | 279.5 MiB | — |

Paired throughput ratios ranged from 3.550x to 4.091x. The run set contains
3,000,000 validated responses across ten processes. The complete records,
summary, and reproduction script are in the
[mixed-worker evidence directory](../research/evidence/vjblog-health-route-node-comparison-2026-09-26/).
The timed VJ reports did not record artifact selection. A separate three-
request diagnostic on the same default lane and build admitted a linked image
and emitted no `source.parse`; it is selector evidence only, not timing
evidence. The result establishes a workload-specific product-path gap, not a
language-wide parity figure. Its readiness comparison is application-level
and does not establish source-cold startup parity.

### Matched owner/worker profile result

Separate eight-second Time Profiler captures during 600,000-request mixed runs
show different execution distributions. In Node, the main-thread stack
included worker `MessagePort` callbacks and V8 Promise microtask execution;
the eight database worker threads showed message handling and SQLite
execution. In VJ, the owner thread's sampled stacks frequently included
`native_net_server_run_native_workers`, while each of the eight DB executor
threads spent approximately 98% of its thread samples in condition-variable
waits. SQLite execution appeared sparsely on those VJ workers. The profiled
throughput and CPU figures are excluded from all comparisons. Sample counts
are stack-presence evidence, not additive time or a direct cross-runtime CPU
decomposition.

This updates the leading hypothesis: the current bottleneck is more likely in
VJ's owner-thread request execution and async activation/resumption than in
SQLite compute capacity. It remains a hypothesis because a sleeping worker
profile does not reveal how much time the request spent before submission or
after completion publication. Node's official runtime guidance assigns
JavaScript callbacks to the event loop and work to worker threads or the
libuv pool ([Node.js event-loop and worker-pool guidance](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop)).
VJ already has the same broad ownership split, so the candidate is the cost
and scheduling contract across that boundary, not the absence of a worker
pool.

### Measurement contract before scheduler redesign

Do not change the request scheduler or DB pool until one ordinary workload
attributes the async path across these boundaries:

1. HTTP request arrival, VJ route/handler entry, and DB-work submission on the
   owner thread.
2. DB submission to executor start, including queue depth and active-worker
   count.
3. Executor start to connection acquisition, separating pool wait from
   preparation, SQLite execution, and result materialization.
4. Worker completion to owner-visible completion publication.
5. Owner-visible completion to VM task dequeue, async continuation resume,
   and response commit.

The diagnostic design must keep all mutable VM state on the owner thread and
send only immutable numeric operation IDs and timestamps across the worker
boundary. Use preallocated, worker-local counters and bounded histogram
storage; aggregate only at a quiescent shutdown boundary. A deterministic
sample of operations may carry timestamps through the phases, while exact
submitted/completed/rejected counts and queue high-water marks remain
available without per-event output. Do not allocate a record, format a log,
or acquire a process-global profile mutex per request. The existing
`VJ_HTTP_PROFILE` path takes a global mutex for request counters and prints
per-query phase records, so its timings cannot answer this question.

Compare a diagnostic build/run against the uninstrumented median and spread
before using its phase timings. If the sampler measurably changes ordinary
throughput or CPU, reduce its sampling rate and repeat. Keep CPU profiling
separate from timing runs. Reuse the same populated mixed workload, normal
`vj run` selector, Node worker lane, response checks, concurrency, and
graceful-shutdown gate.

The measurement result selects the next architectural target: high executor
queue delay points to submission/worker scheduling; high pool-acquisition
delay points to connection ownership or pool policy; high query/materialize
CPU points to the database boundary; high worker-to-owner or owner-to-resume
delay points to completion and continuation scheduling; dominant owner CPU
with low worker utilization points to request dispatch, VJ call/tier entry,
value handling, or Promise activation. Only then should the cross-tier call
and async continuation ABI be redesigned. Any redesign must remain generic
for managed async handlers and preserve cancellation, roots, exceptions,
resource shutdown, and response ordering.

## Current profile reconciliation and hot-path boundary (2026-09-26)

A fresh ReleaseFast run on the ordinary default lane handled 300,000 populated
mixed-route requests at concurrency 16, validated all 300,000 response bodies,
and exited cleanly. It measured 10,552.9 requests per second and 35.36 seconds
of process CPU. Its VM snapshot recorded 4,402 full collections, 2.524 GB
allocated, 48.60 million objects examined by sweep, and 3.546 seconds of
cumulative GC elapsed time. A separate profiled 300,000-request run recorded
4,612 collections, 2.641 GB allocated, 51.10 million objects examined, and
4.365 seconds of GC elapsed time. Its profiled throughput is diagnostic only.
The unprofiled five-pair median remains 10,633 requests per second and 115.8
microseconds of process CPU per validated response. The diagnostic run is
close to that median, but it is one sample rather than a counterbalanced
instrumentation-overhead experiment.

The new eight-second `sample` capture from the current ReleaseFast server did
not reproduce the earlier profile that attributed 39.8% of owner samples to
root visitation and marking. It sampled 2,638 main-thread points; the GC
collector appeared only sparsely in the captured call graph. The two current
GC snapshots also report materially lower cumulative GC time than the older
17.45-second record despite comparable collection and sweep counts. Retain
that older capture as historical evidence, but do not use it to select a GC
redesign until the measurement discrepancy is explained. Current evidence
does not justify treating GC as the leading CPU cause.

The current profile's repeatedly sampled costs instead include process-wide
mutex slow paths, `registered_object_contains`,
`vj_runtime_feedback_record_call`, `get_or_create_operation`,
`scalar_call_mismatch_index`, and baseline tier invocation. Source inspection
connects one of these observations to a concrete architecture boundary:
`vj_is_obj`, `vj_is_object`, and boxed-integer classification can call
`vj_gc_is_registered_object*`; the implementation takes the recursive
`g_gc_registry_mutex` before consulting the VM heap-page index or fallback
registry. This is a safety check for values whose payload provenance is not
encoded in the value itself. The profile shows that this checked boundary is
exercised from ordinary tier/call paths, but samples alone do not show how
much of the total 1.845x process-CPU-per-response gap it explains.

The feedback path is a separate owner-local cost. Every baseline call
observation can locate operation feedback through an
`unordered_map<bytecode_offset, vector_index>`, then update call-target and
argument observations. The owner check is explicit, but the per-observation
lookup and mutation still execute on the request path. V8 bytecode call sites
carry feedback-slot operands, while CPython's adaptive interpreter places
operation-specific inline cache data next to bytecode. These are evidence for
statically assigned site identity, not proof that either layout should be
copied into VJ. Go's PGO instead makes representative runtime profiles build
inputs, avoiding the assumption that every production call must mutate rich
compiler feedback forever. VJ must choose between bounded online feedback,
preassigned site slots, and build-time feedback only after measuring the
correctness and tiering consequences.

The caller map confirms that JSON serialization can reach the managed-object
registry, but a new current-binary call-stack capture shows that it is one of
several request-path callers. Across an ordinary linked-image VJBlog run with
300,000 validated responses, an eight-second profile recorded 10,199 stack
rows; 1,357 rows (13.31%) contained `registered_object_contains()`. The
symbol-only attribution classified 540 rows under other runtime-feedback
operations, 204 under object-shape feedback, 117 under JSON object lookup, 70
under VM object mutation, 15 under GC collection/safepoints, and 411 as other
or unresolved internal checks. These are stack-row classifications, not
exclusive CPU percentages. The full workload report and sanitized attribution
are in
`docs/research/evidence/vj-value-boundary-2026-09-26/profile-diagnostics/`;
the raw Instruments bundle was removed after aggregation.

The source path through `stringify_value_owned()`, recursive
`vm_json_stream_value()`, and checked `vj_is_*` predicates remains confirmed,
but the profile does not establish its per-response lookup count or make it
the dominant cost. Runtime feedback's `classify_value()` and object-shape
observation also use checked predicates, and GC root marking calls
`vj_is_obj()`. Therefore the Phase 0 ledger must cover those caller families
in one internal-value trust model. Keep public FFI/embedding inputs validated;
do not change the shared predicate globally or add a serializer-specific
bypass.

The `vj_is_obj()` callers also include FFI marshalling, reflection,
collections, task/resource helpers, and string/stdlib dispatch. They cannot be
treated as one trust domain: some inspect VM-rooted values, some cross a host
boundary, and some receive values from callback or native-runtime storage. The
current call graph establishes this split and the JSON path; the remaining
caller families still need value-origin and safepoint-root closure before the
first internal trusted dereference is implemented.

### Root-cause decision and design gate

The next design target is the **trusted-value and call-site observation
boundary**, not a standalone Promise or GC rewrite. The value redesign already
proposes separating compact VM-internal values from scope-bound and retained
embedding handles. Refine that proposal around these constraints:

1. Keep the stable C ABI's external values untrusted until their VM, lifetime,
   and resource domain have been checked. A checked owner execution scope does
   not make an arbitrary payload pointer valid.
2. Let only values created or decoded inside an admitted VM scope enter the
   internal representation. Internal predicates may then use encoded value
   family and the VM/heap ownership invariant without a process-global
   membership lookup; debug builds and external ingress retain explicit
   provenance validation.
3. Never encode native resources or external object handles as managed heap
   pointers. Scope-bound and persistent embedding values need distinct
   lifetime/ownership forms, with generation and VM identity on persistent
   handles.
4. Give bytecode call sites stable feedback-slot identity at artifact/bytecode
   construction time, or remove observations that do not influence an enabled
   tier. The design must define artifact compatibility, profile lifetime,
   invalidation, and behavior when feedback is absent or partial.
5. Preserve tracing, debugging, deoptimization, exceptions, GC roots, VM/native
   parity, and cross-thread completion rules. The ordinary `vj run` path must
   remain the measured execution path.

V8's tagged values and heap references, LuaJIT's tagged `TValue`/`GCRef`, and
Go's interface type/data pair all make runtime type identity available from a
representation with explicit runtime ownership. VJ differs because public and
native boundaries can supply generic object-tag payloads whose provenance is
not established. The transferable lesson is to make trust and ownership
explicit at ingress so internal reads do not repeatedly reconstruct them
through a global registry. This is not authorization to remove validation
from the current `VjValue` API. See the existing
[runtime value-boundary redesign](vj-runtime-value-boundary-redesign-2026-09-25.md)
for the owner-entry and embedding-lifetime contracts.

Before implementation, the design must map each hot registry lookup to its
caller and classify whether that call is VM-internal, a public C boundary, or a
native-host boundary. Then make one controlled prototype with a correctness
proof and compare ordinary default `vj run` performance using the same
populated mixed workload, response validation, startup selector, and graceful
shutdown. The counterfactual must show that the eliminated registry/feedback
work is not merely replaced by more copying, rooting, handle-table access,
or failed tiering. Until that experiment succeeds, this is the best-supported
architecture target, not a claimed root-cause fix or performance improvement.

## Stable linked-call dispatch investigation (2026-09-26)

The latest ordinary linked-image profile makes call dispatch a concrete
candidate, but does not prove that it dominates request CPU. Inclusive markers
`baseline_call_cached_closure` and `builtin_linked_tier_call` cover overlapping
parts of a call chain and must not be added or read as self cost. Exclusive
samples are more modest: call-feedback recording was 2.75% of sampled
main-thread self frames, operation lookup 2.55%, and scalar argument mismatch
checking 1.57%. Related registry, copy, allocation, and tier frames are spread
across separate leaves. This excludes the claim that one large call helper is
already demonstrated as the whole bottleneck.

Source inspection of `builtin_linked_tier_call()` identifies work performed
at every linked call site: preserve the argument window in an eight-value
stack array or heap vector; call `vj_vm_load_global_binding_impl()` to resolve
the named binding; verify the result is a closure; check arity and (when the
interpreter boundary is not required) scalar argument types; record target,
arity, and argument feedback; then enter `baseline_call_cached_closure()`.
That later helper still checks async/suspension eligibility and chooses
predicate forwarding, native forwarding, a native-tier/baseline child plan, or
fallback. This means VJ's existing call-site cache reuses part of the child
activation plan, while binding resolution and several guards still precede
that cache on each linked call. Same-module constant-cache lookup already has
a caller-function index fast path, so a generic module-cache search is not a
supported explanation for this path.

The stable-target opportunity is therefore a call-site dispatch record tied
to the mutable binding cell, with a cheap identity/version guard and the
existing full resolver on miss. A raw cached closure pointer is not a valid
design: globals can be rebound; a qualified target may trigger lazy module
materialization and initialization; initialization can grow/relocate VM stack
storage or collect; and linked artifacts can outlive the transient baseline
code generation that produced a call-site plan. Before considering such a
record, the owning design must establish binding-cell lifetime and owner,
rebinding semantics, lazy-load state transitions, code/VM destruction order,
concurrent publication rules, and all error/suspension/deoptimization exits.
The hit path must preserve every observable behavior of the resolver and must
not root or retain a stale target across VM/image generations.

Mature runtimes suggest mechanisms rather than a drop-in implementation.
V8's [callable inline-cache builtin](https://github.com/v8/v8/blob/main/src/builtins/ic-callable.tq)
updates call feedback cheaply for an already-known monomorphic target and
performs the state transition on a changed target. Its
[feedback-vector implementation](https://github.com/v8/v8/blob/main/src/objects/feedback-vector.cc)
associates that state with a stable call-site slot. CPython's
[interpreter design](https://github.com/python/cpython/blob/main/InternalDocs/interpreter.md)
and [bytecode definitions](https://github.com/python/cpython/blob/main/Python/bytecodes.c)
reserve opcode-local adaptive cache state and specialize with guarded fallback;
its Python-to-Python call path also avoids recursive C interpreter dispatch.
These sources support separating stable site identity, a compact hit guard,
and a slow transition path. They do not prove that VJ can elide its resolver
or feedback work without changing global rebinding, lazy initialization, or
VM ownership semantics.

The next useful evidence is a diagnostic-only per-call-site distribution from
the same linked-image workload: executions, stable-target hit/miss counts,
binding identity changes, lazy-materialization occurrences, argument counts,
async/suspension and fallback reasons, and feedback mutation counts. Collect
it outside timing runs, then compare against the current ordinary-path profile
and benchmark spread. If linked sites are mostly stable and the binding
contract can be proven, prototype one general guarded call-site record across
normal linked calls (not a route-specific path). If resolution/guard work is
small or targets frequently change, reject this direction and move to the
next measured leaf. Do not treat feedback-map indexing as a substitute: its
measured self share bounds that isolated opportunity and it cannot by itself
explain the full throughput gap.

The acceptance workload remains the ordinary default `vj run` selector with
the same populated routes, response validation, graceful shutdown, and a
counterbalanced Node control. Correctness must explicitly cover global
rebinding, lazy imported target initialization, cold and warm callees, arity
and dynamic-type errors, async suspension, VM reset/destruction, and artifact
reload. This investigation is design work only; it records no performance
gain and authorizes no shortcut around the owner/root ledger.

## Call-site trace result and rejected synchronous-native fast-path change (2026-09-26)

A separate diagnostic-only default-path trace exercised 20,000 populated
requests at concurrency four. It selected the linked image and validated all
20,000 response bodies and headers with graceful shutdown. The trace contains
4,085 `callsite_sampled` snapshots. Grouping by function, site, bytecode
offset, and target, then taking the maximum cumulative counters from repeated
snapshots, produced 343 observed sites: all were reported monomorphic and
none polymorphic, with 4,935,690 cumulative hits and 60,105 cumulative
baseline misses. These counters describe dispatch state, not time. A miss
means the baseline guard declined the fast path; it does not mean that the
target identity changed or that the request spent equivalent time in a
slow path. The compact counter roll-up is retained in the
call-site trace summary (unavailable retained target: `../research/evidence/vj-value-boundary-2026-09-26/profile-diagnostics/vjblog-callsite-trace-summary-2026-09-26.json`).

The largest miss counts included `_db_query_url_async` (8,192),
`_fs_script_dir` (8,192), and repeated `_json_static_object_*` constructors
and setters (up to 4,096 each). These targets stayed monomorphic. Source
inspection confirms `_db_query_url_async` is registered through
`vj_vm_register_native()`, which sets `may_suspend` to false, and its callback
returns a `VjTaskObject`; the later bytecode `await` owns suspension. It does
not suspend from inside the native callback. The source explains the extra
misses: `builtin_dynamic_tier_call()` only tried a cached native when
`vj_vm_can_await_suspend()` was false, while
`baseline_call_synchronous_native()` independently rejects only a native
whose own `may_suspend` flag is true in an awaitable activation. Thus the
dynamic-call guard was broader than the callback contract for these stable,
non-suspending targets. The actual in-callback suspension primitives are
explicitly registered with `may_suspend` true, including `_promise_await_value`
and `_task_wait_for`, and must retain their continuation-safe interpreter
boundary.

A trial changed that guard to admit a stable native when it cannot suspend,
and added an owner-activation regression checking one native execution and no
additional baseline miss. The focused test passed, and the VM suite passed
439/439 with the trial in place. A five-round, 100,000-request product A/B
then used only warm linked images for VJ and the same Node v24.14.1 control;
every round validated all bodies and headers and exited gracefully. The
post-change medians were 10,333 versus 22,905 requests/s, 0.1320 versus
0.0451 CPU ms per response, and 0.716 versus 0.262 ms p95. A comparable
pre-change five-round set measured 10,392 versus 22,983 requests/s, 0.1317
versus 0.0451 CPU ms per response, and 0.712 versus 0.261 ms p95. The small
differences do not show a repeatable product benefit, so the trial fast-path
change and its optimization-only regression were removed. The exact
post-change runs are retained in
`vjblog-after-async-native-fast-path-warm-linked-100k-2026-09-26.json` (unavailable retained target: `../research/evidence/vj-value-boundary-2026-09-26/paired-benchmarks/vjblog-after-async-native-fast-path-warm-linked-100k-2026-09-26.json`);
the pre-change control is
`vjblog-after-native-call-boundary-100k-2026-09-26.json` (unavailable retained target: `../research/evidence/vj-value-boundary-2026-09-26/paired-benchmarks/vjblog-after-native-call-boundary-100k-2026-09-26.json`).

This experiment rejects the synchronous-native guard as a worthwhile
performance project for this product workload. The frequent database call is
asynchronous at the VJ API level but synchronous with respect to the VM
activation: it queues worker work and returns a task; suspension occurs at a
later `await`. The miss counters therefore do not identify a missing compiled
continuation protocol. The next decision is to attribute ordinary owner-thread
CPU among native-call entry, native callback work, continuation park/resume,
and VM execution for the same HTTP routes. Only a material measured cost at an
actual `may_suspend` callback would justify designing a general resumable
compiled-call protocol. Such a design must preserve one-shot native side
effects, exact frame and root state, owner-loop completion, and first-await
suspension semantics. Do not replace the native call gate based on miss
counters alone.

## Rebuilt default artifact and cold-source root-cause checkpoint (2026-09-27)

The latest standard ReleaseFast build contains the native HTTP provider in
`vj-server`. Five equivalent-workload cold-source runs nevertheless took
2.364–2.430 seconds to the first valid `/health` response, while their Node
worker controls took 70–74 ms. The warm linked-image path starts in 96–99 ms.
This separates two remaining issues: cold-source startup is far outside the
2x limit, while warm p95 and throughput stability also remain outside.

The startup trace does not support a lexer/parser-first optimization. Parsing
was 0.46 ms and IR generation 36.9 ms in the traced run; semantic analysis was
151 ms. VM dependency initialization was 451 ms. Separate VJ app markers
measured 233 ms for schema validation and about 940 ms for app construction.
The route-level diagnostic assigned 224 ms to public-path assembly, 122 ms to
handler-array assembly, and no more than 1 ms to the batched router-index build.
These are instrumented, nested boundaries rather than additive exclusive CPU
measurements. The full listener lifetime sits inside `vm.top-level.run`; that
2.15-second phase must not be misreported as startup.

The design consequence is to investigate module/function materialization and
application graph construction at the compiler/runtime boundary. Node's code
cache can reduce later module compile cost, but its documented first load still
generates that cache. Node's SEA startup snapshot instead executes initializer
code during artifact creation and restores the resulting heap at launch, then
runs a deserialize callback for process-local setup. VJ should use the same
separation: immutable route tables, type/module descriptors, constants, and
callable identities may belong in its authenticated startup image; filesystem,
environment, database connections, listeners, and event-loop registrations
must be reconstructed after restore. This mechanism can help ordinary
artifact-backed launches; it does not by itself make the first-ever cold
source run fast. See [Node's compile-cache contract](https://nodejs.org/download/release/v22.14.0/docs/api/module.html#module-compile-cache)
and [SEA startup snapshots](https://github.com/nodejs/node/blob/main/doc/api/single-executable-applications.md#startup-snapshot-support).

Before changing implementation, the next attribution must capture exclusive
CPU stacks during the source app's public-path and handler assembly and split
VM module initialization from app-level route construction. The current Node
control implements only the three measured data handlers, with placeholders
for the rest of the matching registration graph, so whole-app cold startup
parity remains provisional. Do not choose a route-list shortcut or parser
rewrite from the current grouped timers alone. Full current evidence is in the
[rebuilt product benchmark record](../research/evidence/vjblog-current-performance-2026-09-27/README.md#rebuilt-default-product-artifact-and-cold-source-attribution-2026-09-27).

### Repeated executable hashing was the next cold-start root cause (2026-09-27)

The requested source-startup CPU sample was captured while the ordinary default
path compiled the application. About 92% of sampled call chains entered
`run_compute_compile_input_identity`, through qualified global resolution and
`run_provide_lazy_module`. Each lazy-module cache admission reread and
SHA-256-hashed both the `vj` executable and sibling `vj-server`. The existing
fingerprint reuse was ineffective because it first recomputed the producer
identity on every request.

The compiler/runtime pair is immutable for the lifetime of its running process.
`run_compute_compile_input_identity` now computes its full-content digest once
per path pair and reuses it thereafter. The initial SHA-256 remains mandatory;
the fix avoids repeating the same file reads and hash work. Startup artifact
selection, source/compiler/ABI/dependency validation, and manifest validation
are unchanged. This is process identity reuse, not application-result caching.

The first post-change evidence is five uninstrumented, counterbalanced
ordinary-default pairs. Each run used a unique copy of the exact same entry
source and a fresh runtime root; all five selected `source-compiler`, validated
all response bodies and headers, and shut down gracefully. Median first-health
readiness is 513.7 ms for VJ versus 76.4 ms for Node; all-path readiness is
577.2 versus 78.8 ms. Throughput, CPU, and p95 remain 13,870 versus 30,191
req/s, 0.1015 versus 0.0720 ms per response, and 0.496 versus 0.220 ms.

These measurements establish the current default cold score but do not isolate
the fix's exact causal contribution: the prior five-run cold result used the
explicit cache-disabled source lane. A same-build A/B is still needed to claim
a numerical speedup. The source-fallback readiness gap is now 6.7x rather than
the earlier 33x diagnostic lane result, but remains well outside the 2x goal.
Next, capture a fresh CPU profile and identify the largest exclusive cost on
this now-shorter path, then run a matched build A/B before further changes. The
complete benchmark method and raw records are in the
[identity reuse evidence](../research/evidence/vjblog-current-performance-2026-09-27/README.md#compiler-identity-hashing-and-ordinary-cold-fallback-2026-09-27).

### Repeated launcher identity work and measured cold-start effect (2026-09-27)

A follow-up source review found that the `vj` launcher repeated the full
compiler/runtime SHA-256 after the adjacent-image lookup missed: it recalculated
identity before complete run-cache lookup, and again before linked-bytecode
lookup. The output buffer already held the verified identity from the first
lookup. `src/launcher_main.cpp` now reuses that value across all selectors.
This preserves the same content validation and all downstream source, ABI,
dependency, and artifact-manifest checks.

After a ReleaseFast rebuild, five counterbalanced pairs repeated the ordinary
default cold-source workload. Each VJ run used a fresh runtime root and unique
path for a byte-identical `api.vj`, so each default selector independently
fell back to source. First-health readiness measured 445.3 ms median
(442.1–464.2 ms), against 78.6 ms for Node. In the immediately preceding
same-method batch, VJ readiness was 513.7 ms (499.3–649.5 ms), against 76.4 ms
for Node. The observed VJ median fell 13.3%; throughput, CPU/response, and p95
did not improve. The change therefore removes measured launcher startup work,
not the remaining request-execution gap.

The remaining VJ source startup is 5.67x Node to first health and 6.27x to
all workload paths. Semantic analysis and module/interface preparation are
still material from the existing startup trace, but it predates this identity
reuse change and is diagnostic rather than scored evidence. Before redesigning
those stages, recapture an exclusive profile from the rebuilt ordinary path
and separate launcher, compiler/frontend, VM creation, module publication, and
application initialization. The benchmark records and limitations are in the
[launcher reuse checkpoint](../research/evidence/vjblog-current-performance-2026-09-27/README.md#launcher-identity-reuse-and-matched-cold-default-recheck-2026-09-27).

The next design question is whether startup compatibility can use a build-time
identity instead of opening executable payloads at launch. V8 exposes a
`cachedDataVersionTag` derived from engine version, runtime flags, and detected
CPU features for code-cache compatibility. Apple documents a linker-generated
Mach-O build UUID, while GNU `ld` explicitly cautions that its ELF build ID is
not a checksum of file contents. These mechanisms are useful references, but
none can replace VJ's full-content check without an explicit compatibility and
trust-contract change. Any future build identity must be generated from all
compiler/runtime source and build inputs, bind the compiler and runtime as a
pair, and reject stale or incomplete artifacts. See the [Node V8 cache tag](https://nodejs.org/download/release/v18.9.0/docs/api/v8.html#v8cachedataversiontag), [Apple build UUID guidance](https://developer.apple.com/documentation/technotes/tn3178-checking-for-and-resolving-build-uuid-problems), and [GNU linker build ID contract](https://sourceware.org/binutils/docs/ld.html).
