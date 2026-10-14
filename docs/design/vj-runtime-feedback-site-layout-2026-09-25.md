# VJ Runtime Feedback Site Layout Design

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-25
**Status:** design proposal based on current ordinary-path profile; implementation not started.
**Scope:** feedback recording and lookup shared by the interpreter, baseline tier, optimizing compiler, continuation admission, and artifact pipeline.

## Decision to make

The ordinary VJBlog request profile still spends measurable owner-thread CPU in feedback bookkeeping after continuation admission was reordered. The design question is whether VJ should replace bytecode-offset hash lookup with compiler-assigned feedback site IDs, and how to do so without allocating a full optimizer record for every possible site.

This is not an HTTP optimization. It is a common runtime/compiler data-layout decision. A winning change must improve the ordinary default `vj run` workload and retain all current tier-admission evidence.

## Evidence

A fresh 8-second Apple Time Profiler diagnostic was captured on the current ordinary default VJBlog path: 300,000 requests, concurrency 16, populated fixture, full body validation, graceful shutdown. The CPU-only time-profile table contained 9.963 seconds of running-thread sample weight: 8.469 seconds on the service owner and 1.494 seconds on the SQLite worker. The profile perturbed the workload; its timing is excluded from every performance claim. The linked benchmark record confirms 300,000/300,000 bodies validated and a clean exit, but artifact selection was unverified in that run.

The leading exclusive service-owner entries were:

| Frame | Sample weight | Share of service-owner sample weight |
|---|---:|---:|
| `vj_gc_sweep_unmarked_impl` | 514 ms | 6.07% |
| `_pthread_mutex_firstfit_unlock_slow` | 315 ms | 3.72% |
| `registered_object_contains` | 297 ms | 3.51% |
| `vj_runtime_feedback_record_call` | 191 ms | 2.26% |
| `get_or_create_operation` | 149 ms | 1.76% |
| `baseline_tier_invoke` | 172 ms | 2.03% |

These are self-sample weights from one diagnostic interval, not independent end-to-end costs and not speedup estimates. The feedback recorder and operation lookup account for about 4.0% of service-owner sample weight in this interval; that makes a stable-site design measurable, but cannot close the whole VJ/Node gap. The old 100k profile contained continuation feedback walkers; this current capture had no samples in either walker across 9,963 running rows, consistent with the separate continuation-admission reorder. Do not use the old profile to rank current work. The root-cause context is in [the root-cause checkpoint](vj-startup-and-request-performance-root-cause-2026-09-25.md); sanitized current evidence is the profile workload record (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-current-default-300k-profile-workload.json`) and CPU-only time-profile table (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-after-current-300k-feedback-design-time-profile.xml.gz`).

A later current-binary capture on 2026-09-26 selected the ordinary linked image,
validated 300,000 bodies and headers at concurrency 4, and recorded 10,199
sampled stack rows across the server process during an eight-second Time
Profiler interval. `vj_runtime_feedback_record_call` was the leaf frame in 207
rows and `get_or_create_operation` in 181 rows. Those are attribution samples,
not owner-thread CPU percentages. The separate full-path benchmark record and
sanitized call-stack aggregation are
`vjblog-current-linked-attribution-run-2026-09-26.json` (unavailable retained target: `../research/evidence/vj-value-boundary-2026-09-26/profile-diagnostics/vjblog-current-linked-attribution-run-2026-09-26.json`)
and
`vjblog-current-linked-attribution-profile-2026-09-26.json` (unavailable retained target: `../research/evidence/vj-value-boundary-2026-09-26/profile-diagnostics/vjblog-current-linked-attribution-profile-2026-09-26.json`).
The capture confirms that recorder and site lookup remain present on the
current ordinary request path; it does not update the prior 4% owner-sample
estimate or claim an end-to-end gain. No code/layout A/B has yet established
that compiler-assigned site IDs improve the full workload.

A fresh current-tree ReleaseFast default run used a warm linked image, the full
100,000-request three-route workload, concurrency 16, full response validation,
and graceful shutdown. A separate shutdown feedback snapshot for the same
linked-artifact identity contained 248 functions and 1,165 distinct observed
operation payloads: 455 call sites, 269 branches, 151 binary operations, 138
field stores, 126 field loads, and 26 allocation sites. The snapshot payload
was 940,248 bytes; the serializer emits a fixed 796-byte record per observed
site. These are persisted observed sites, not the linked module's complete
static feedback-site catalogue. Observation counters can include earlier runs
and are not attributed to this diagnostic sweep. The raw feedback file and its
parser summary are
`the current layout inventory` (unavailable retained target: `../research/evidence/vjblog-current-performance-2026-09-27/raw/diagnostic-profiles/vj-feedback-layout-inventory-20260927.json`).
The static site count, unobserved sites, and current per-function hash bucket
capacity remain unknown; they remain prerequisites to implementation.

Source inspection explains the hash work. `VjRuntimeFunctionFeedback` stores observed operation payloads in `operations` and maps absolute bytecode offsets to payload indices with `std::unordered_map`. Every `vj_runtime_feedback_record_*` path reaches `get_or_create_operation()`, which hashes the bytecode offset before updating a known site. Baseline call feedback then updates bounded arity, argument-type and call-target evidence. That evidence is required by tiering and cannot simply be disabled.

A host C++20 layout probe reports `sizeof(VjRuntimeOperationFeedback) == 1680` bytes on the current arm64 build. Preallocating that object for each statically possible site would be the wrong design: most sites are not observed, and each record contains bounded type, shape, argument, and target arrays even when only a small summary is needed. V8's feedback-vector mechanism provides a stable compiler-assigned slot and indexed access, but VJ should not copy V8's object layout or assume the memory economics match. V8's `FeedbackVectorSpec` creates typed call/load/store/binary slots and its bytecode/compiler carry slot identities; its `FeedbackVector` accesses a slot by index ([V8 feedback-vector source](https://github.com/v8/v8/blob/main/src/objects/feedback-vector.h), [V8 bytecode operands](https://github.com/v8/v8/blob/main/src/interpreter/bytecodes.h)).

## Cross-language design audit: what is shared, what is not

The relevant question is not “which VM is fastest,” but how each runtime binds mutable execution evidence to stable code identity without making every event pay a generic lookup/allocation cost. The primary-source audit yields four different mechanisms:

| Runtime | Identity / storage mechanism | What it usefully establishes for VJ | What must not be copied blindly |
|---|---|---|---|
| V8 | Compiler/interpreter metadata assigns typed feedback slots; bytecodes and compiler use `FeedbackSlot` indexes into per-function feedback vectors. | Static site identity can be dense and direct-indexed while observed state lives beside code and remains tiering input. | V8's heap-object feedback vector layout, tagged fields, GC integration, and slot kinds are coupled to V8's object model and bytecode pipeline. |
| CPython adaptive interpreter | Compiler-reserved inline-cache code units follow selected bytecodes; cache width is defined per opcode family, and specialized opcodes update local cache state. | Reserve metadata only where an opcode needs it; encode the static footprint with the instruction, and keep a clear generic/de-specialize path. | CPython changes/interprets adaptive bytecode in place and uses fixed-size code units. VJ's linked bytecode and tier compiler need stable original offsets and immutable shared code metadata. |
| .NET Dynamic PGO | JIT-generated `PgoInstrumentationSchema` describes typed counters/histograms and associates data with IL offsets; instrumentation payload layout is schema-driven. | Separate stable code coordinates/schema from typed runtime payload; preserve profile format/version and identity validation. | The schema machinery targets method/block PGO and cross-run persistence; it is broader than VJ's in-process per-op feedback and does not prove a dense table is memory-efficient here. |
| LuaJIT | Hot counts are associated with bytecode/prototype execution; the trace recorder walks bytecode PCs into SSA IR and records guards/exits. | Preserve bytecode PC as diagnostic/deopt identity; hotness and trace evidence are distinct from a static site catalogue. | Trace JIT's side-exit/trace graph model differs from VJ's baseline and function-tier feedback. Replacing per-op records with trace state would be an architecture change unsupported by this profile. |

Primary source anchors: [V8 `feedback-vector.h`](https://github.com/v8/v8/blob/main/src/objects/feedback-vector.h) and [`bytecodes.h`](https://github.com/v8/v8/blob/main/src/interpreter/bytecodes.h); [CPython interpreter/cache design](https://github.com/python/cpython/blob/main/InternalDocs/interpreter.md) and [`Python/bytecodes.c`](https://github.com/python/cpython/blob/main/Python/bytecodes.c); [.NET `PgoInstrumentationSchema`](https://github.com/dotnet/runtime/blob/main/src/coreclr/inc/corjit.h) and [Dynamic PGO design](https://github.com/dotnet/runtime/blob/main/docs/design/features/DynamicPgo.md); [LuaJIT trace recorder `lj_record.c`](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_record.c) and [hot-count dispatch `lj_dispatch.c`](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_dispatch.c).

### VJ mechanism distilled from the comparison

All four preserve an instruction-, offset-, or method-relative coordinate for runtime evidence, but differ in where the payload lives and how optimization consumes it. The common principle suitable for VJ is **stable compile-time coordinates plus mutable, schema-checked observation state**. For VJ, the offset must remain the canonical externally diagnosable/deoptimization coordinate; a dense function-local ID can become the internal access key, with sparse large payloads so cold static sites consume only compact index space. This is stronger than “replace a hash map”: site catalogue generation/validation, feedback kinds, clone/snapshot behavior, linking, serialization, and tier readers form one data contract.

This survey does not yet prove that stable IDs win end-to-end. The 2026-09-25 request profile attributed about 4% of owner sample weight to recording and offset-map lookup together; the 2026-09-26 current-binary capture independently found `vj_runtime_feedback_record_call` and `get_or_create_operation` among its leading leaf frames, but did not measure owner-only CPU. A perfect removal is bounded by that local cost, before instruction-cache and memory-layout effects, and cannot close the full VJ/Node gap. The exact linked workload's static-site count and sparse payload count are still missing before coding.

Feedback-site indexing and the `VmValue` trust boundary are separate changes
with shared call sites. The recorder must consume trusted VM values only after
the value/root contract is proven; its site coordinate can then move from
bytecode-offset hashing to a validated compiler-assigned ID. Keep their
correctness proofs and performance counterfactuals separate. The combined
architecture dependency is recorded in the
[runtime value-boundary redesign](vj-runtime-value-boundary-redesign-2026-09-25.md).

## Current semantics that must remain unchanged

1. Each observed operation remains tied to its bytecode offset for diagnostics, deoptimization, artifact/profile serialization, and source mapping.
2. Missing feedback remains distinguishable from an observed site whose type/target is unknown or polymorphic.
3. Call arity mismatch, bounded argument-type prefix, target identity, shape counts, branch taken/not-taken counts, miss counts, and allocation counts preserve current update behavior.
4. Feedback remains advisory. It can affect whether/what code is tiered, but never language results, errors, ownership, or async scheduling semantics.
5. Feedback mutation remains owner-thread confined. Background compilation receives an immutable clone/snapshot and cannot race the mutable owner profile.
6. Invalid site IDs, opcode/site-kind mismatches, stale artifact identities, and invalid offsets fail closed; they cannot alias another feedback record.

## Candidate layouts

| Layout | Hot lookup | Memory model | Decision |
|---|---|---|---|
| Current offset hash map | Expected O(1) hash + pointer-rich probing | Hash buckets plus observed payload vector | Measured baseline; retain only until an indexed design proves correct and faster |
| Dense `VjRuntimeOperationFeedback[site_count]` | Direct index | 1,680 bytes per possible site before observations | Reject; structurally over-allocates large optimizer payloads |
| Full code-byte offset array | Direct index | At least 4 bytes per byte of every profiled function, including operands/non-sites | Reject absent module-size evidence; wastes memory on non-feedback bytes |
| Compiler site ID + dense small index + sparse payload | Direct index for runtime recording; one payload allocation on first observation | `4 * static_site_count` bytes per active profile plus observed payloads | Leading candidate; measure site population and validate artifact/linker integration before implementation |
| Sorted sparse offset table + binary search | O(log static sites) lookup | Low metadata footprint | Fallback candidate if dense small-index memory exceeds budget; not the preferred hot path |

## Leading candidate design

### Static site catalogue

The bytecode compiler assigns a function-local dense `FeedbackSiteId` to each bytecode instruction that records feedback. A site descriptor records at least the function-local bytecode offset and `VjRuntimeFeedbackSiteKind`. IDs are local to a function so linking does not need to rebase them; the function and offset remain the canonical identity.

The catalogue must be shared by interpreter dispatch, baseline code generation, Mid-tier feedback consumption, continuation admission, and serialization. Baseline call-site records should carry the assigned ID as a compile-time constant, rather than reconstructing it from an absolute offset on every call. Interpreter feedback recording receives the same ID from validated instruction metadata. The offset is passed separately wherever deoptimization or diagnostics require it.

Before selecting the artifact representation, measure two implementation costs: (a) building this table while loading current bytecode and (b) storing it in bytecode/startup artifacts. If per-process reconstruction adds material default startup cost, emit and serialize the table at compile time, bump the bytecode/image identity, and make the loader validate offset range, uniqueness, dense ID range, and opcode/site-kind agreement. Do not keep two independently maintained site catalogues.

### Mutable profile storage

Keep large `VjRuntimeOperationFeedback` payloads sparse. Replace the hash map with a function-local `std::vector<uint32_t> operation_index_by_site`, sized to the static feedback site count and initialized to an explicit invalid-index sentinel. On a record:

1. validate the site ID against the function's catalogue;
2. load the payload index directly;
3. if absent, append one full `VjRuntimeOperationFeedback` carrying the canonical bytecode offset and set the index;
4. update the same payload fields and counters as today.

The index stores integers, not pointers, so growth of `operations` does not invalidate the mapping. Serialization continues to write canonical bytecode offsets and feedback fields; deserialization rebuilds the per-site index after validating each offset against the function catalogue. There is no second HTTP-specific profile, cache-only benchmark mode, or compatibility fallback that retains the hash map in the hot path.

The initial memory estimate is `4 * feedback_site_count` bytes per active function profile plus approximately 1,680 bytes for each observed operation payload, excluding vector capacity. This must be compared against current hash bucket capacity, observed operation count, profile creation frequency, and peak RSS on the real application before accepting the layout.

## Ownership and artifact boundaries

- The compiler owns immutable site identity and opcode/site-kind validation.
- Each `VjRuntimeFunctionFeedback` owns its mutable dense index and sparse payload vector; only its mutation owner thread writes them.
- Tier compiler snapshots clone the same canonical site identities and payloads. Clone/restore tests must prove observations still resolve to the same offset and site kind.
- Linked bytecode must preserve function-local IDs while relocating absolute code offsets. Relocation may update offsets but must never change the identity/order of sites within a function.
- Startup-image and linked-artifact loaders must reject malformed or mismatched metadata before publishing the module. Old artifact formats fail closed and rebuild under the existing selector contract.
- Diagnostic reports, JSON feedback snapshots, stability checks, invalidation, and GC root visitors must enumerate observed payloads exactly once; the direct index table itself contains no managed roots.

## Rejected shortcuts

- Do not reserve 1,680-byte operation objects for all static sites.
- Do not remove call/type/shape observations to make the map cheaper; that changes tiering evidence and hides the cost rather than fixing its lookup structure.
- Do not use offset-based memoization, prepared-only execution, or a route/handler-specific recorder.
- Do not change feedback thresholds, tier policy, or mid-tier compilation as part of this layout change. Those are separate measured decisions.
- Do not accept a primitive lookup microbenchmark as product evidence.

## Work needed before implementation

1. Measure the actual static feedback-site count per function and the number of async/hot function profiles in the ordinary VJBlog workload. The current `vj dump --bc` source-dump path cannot resolve this imported application because it builds a parser/analyzer without the application's module loader; do not substitute entry-file source counts for linked-artifact counts. Add an opt-in diagnostic snapshot at the owning runtime/profile boundary or a linked-artifact inspection path, and exclude its timing.
2. Measure current profile memory accurately: static sites, observed payloads, hash bucket count/capacity, and peak process RSS at 1k/10k/100k requests. Keep memory instrumentation out of timed runs.
3. Define one canonical `FeedbackSiteId` flow from bytecode compiler to interpreter, baseline call sites, Mid-tier reads, continuation admission, link/load, and snapshot persistence. Inspect every `vj_runtime_feedback_record_*` and `vj_runtime_feedback_get_operation` caller before touching signatures.
4. Set format and startup policy. If metadata is serialized, specify its ABI/version/hash and invalidation rules. If reconstructed, prove its load cost fits the startup budget on an untraced default-path timing run.
5. Only then implement one owning change. No concurrent changes to tier thresholds, GC, value tagging, HTTP dispatch, or DB scheduling.

## Acceptance after implementation

Correctness must cover all feedback kinds, interpreter/baseline recording, immutable compile clones, call target roots, deoptimization offsets, continuation readiness, malformed artifact rejection, link relocation, and feedback serialize/restore. VM/native language results and errors remain identical.

Performance acceptance requires all of the following:

- A post-change profile of the same ordinary workload shows the offset-hash lookup removed from feedback record/query paths and identifies the remaining cost of updating feedback payloads.
- A counterbalanced old/new ReleaseFast comparison changes only this layout, uses ordinary `vj run vjblog/api.vj`, the populated fixture, concurrency 16, keep-alive, full response-body/status validation, and graceful shutdown. Use enough rounds to establish spread at short (3k) and sustained (100k) windows.
- Report throughput, p95, process CPU, RSS, and startup readiness separately. Pair one cold-source result and one ordinary-selector artifact-restore result; no trace is enabled in timing rounds. A separate trace verifies artifact selection before source frontend work.
- Compare with the current matched Node product control and keep the Node worker-thread scheduling control separate. No claim of parity follows from removing one 2–5% sampled component.

## Current recommendation

Proceed to implementation planning only after the linked workload's static-site and live-payload memory counts are available. The likely target is stable indexed identity plus sparse 1.68-KB payloads, not a fully dense vector of large records. If index memory or artifact/startup cost is high, choose a compact per-instruction catalogue or sorted sparse lookup using measured counts. The real objective is to reduce repeated generic bookkeeping without weakening tier evidence or making ordinary artifact startup slower.
