# Mid-tier Compile Snapshot Ownership Design

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-25
**Status:** Architecture proposal based on a static audit of worker inputs.
This remains a separate hardening concern; the migration crash root cause and
direct correction are recorded in the 2026-09-25 evidence below.
**Scope:** Ownership and lifetime boundary between the VM owner thread and
mid-tier compiler workers. This proposal addresses a concrete ownership
boundary and is a prerequisite to trusting tier-up behavior or performance data.

## Decision to make

The mid-tier worker must receive a closed, immutable compilation input that it
owns for the full compile. A `const` pointer to a copied struct is not enough
when fields inside it point into the mutable VM heap or to objects whose
lifetime is managed by the VM. The worker must not dereference `VjVM`,
`VjFunction`, `VjClosure`, `VjNative`, live feedback manager/profile objects, or
owner-held `BCModule` objects.

The owner thread constructs a **compile snapshot** containing:

1. An owned, immutable graph of bytecode modules, keyed by snapshot-local
   module IDs. Each module includes the validated bodies and metadata needed by
   graph construction, inlining, and code generation.
2. Immutable feedback records containing site/type/shape/call observations.
   Managed targets are module ID plus function index. Native targets use a
   copied immutable ABI descriptor and a stable native registry ID.
3. An opaque callable guard ID for dynamic function/closure identity. The ID
   refers to an owner-managed rooted handle; compiler code may copy and emit the
   ID but must not resolve it to a GC object. Generated code checks it through
   the VM's stable identity mechanism on the owner execution boundary.
4. A compilation generation and dependency version set. These are returned
with the compile result and validated by the owner before code publication.

### Required tightening: capture before enqueue; no live-module escape

The current clone is not a closed snapshot. Source inspection confirms three
additional boundary leaks:

1. `mid_tier_compile_one` calls `mid_tier_clone_compiler_module` on the worker.
   It reads owner-held module tables, code, body-slice metadata and artifact
   metadata after job admission. This can race with legal module mutation,
   including lazy body materialization. The migration reproduction disables
   lazy materialization, so this is a proven ownership defect, not a proven
   cause of that crash.
2. `runtime_module_for` maps copied modules back to live modules through TLS.
   GraphBuilder stores those pointers in recovery frames, virtual-object
   recipes and node metadata; emission can embed them in generated code.
   Moving the initial copy to the owner thread alone would not close the graph.
3. The worker inserts snapshots into mutable
   `VjMidTierState::compiler_modules`. Its mutex protects map operations, but
   worker execution still mutates VM-owned compiler state and couples image
   lifetime to reset and teardown.

The decision is stronger than “copy before compile”: **capture all inputs
before enqueue, and give workers no route back to the VM/module graph.** A
`shared_ptr<const CompileSnapshot>` is valid only when every transitively
referenced value is immutable and snapshot-owned. Worker TLS may not translate
snapshot IDs into live modules.

Use two immutable layers. A validated module compilation image owns the
bytecode and metadata needed for graph construction and emission. Create it
when linked data becomes stable, or from the validated artifact/body
repository; represent lazy bodies as owned authenticated slices. If a compile
needs a body not yet materialized, the owner validates/materializes it and
publishes a new image generation before enqueue. A promotion captures a bounded
dependency closure of these images plus value-only feedback.

Remove the worker-side pointer-keyed `compiler_modules` cache. If images are
shared across jobs, cache them in the owner/module-artifact layer by artifact
fingerprint and ABI/image version, with immutable values and explicit
generation lifetime. Products refer to modules only by snapshot-local IDs.
The owner resolves those IDs during publication; generated code and recovery
recipes may retain only owner-relocated module references protected by a
module lease, never borrowed `BCModule*` values obtained by a worker.

The selected runtime relocation model is **two-phase code publication with
retained module leases**, not helper-side lookup through a global registry.
The worker emits code into RW memory plus typed relocation records
`(code_offset, snapshot_module_id)`; recovery frames and dependency manifests
also keep snapshot IDs. The owner validates the result generation, resolves
IDs to runtime `BCModule` instances, acquires a lease for each module, and
patches code and recovery metadata. Only then does it change the mapping from
RW to RX and publish the entry point. Any failure discards the unpublished
product and releases its leases. `VjMidTierCode` owns leases until its
executable mapping and recovery data are destroyed. This fits the current W^X
transition while preventing the worker from resolving or embedding live
module addresses. Split compilation into a worker-only
`compile_unpublished` operation, which returns RW code and relocations, and an
owner-side `publish` operation, which patches, clears the instruction cache,
seals RX, and attaches leases. The public synchronous compile API composes
these operations on its caller thread; it must never expose the intermediate
RW entry point as executable.

The API-level prerequisite is explicit module retention. **This prerequisite
is present in the current worktree:** `bc_module_retain`/`bc_module_destroy`
use a reference lease; successful VM loading retains a module, and compiled
mid-tier products retain the modules they embed. Load failure rolls back its
lease. These leases prove lifetime only. They do not make module tables/code
immutable, turn managed identities into safe worker values, or establish
worker/owner synchronization. The design must preserve the leases where
published code needs runtime module addresses, but it must not use the
existence of leases as evidence that the compile snapshot is thread-safe.

A `BCModule` still exposes one code-relocation callback, so it can be attached
to only one live VM at a time; loading it into a second VM must fail explicitly
until callback ownership is redesigned as per-VM state.

### 2026-09-25 source audit: pointer escape inventory

The worker input is not merely a cloned feedback graph plus a borrowed module.
The compiler graph, emitted code, and recovery products preserve runtime
addresses in several independent ways:

| Escape | Current source evidence | Required redesign |
| --- | --- | --- |
| Worker reads the owner module while making a compiler clone, then caches that clone in VM-owned mutable tier state | `mid_tier_compile_one` calls `mid_tier_clone_compiler_module(promotion->module)` and inserts into `VjMidTierState::compiler_modules` (`src/vm/vm.cpp`) | Capture an immutable module image and dependency closure on the owner before enqueue; workers receive value-owned snapshot storage and mutate only their result |
| Compiler nodes and deopt recipes store `BCModule*` | GraphBuilder sets `owner_module`, `call_target_module`, and `FrameStorage::view.module`; module pointers are copied into function-dependency records (`src/vm/mid_tier_compiler.cpp`) | Store snapshot-local module IDs in graph/recovery data; resolve them only in owner publication |
| Generated machine code embeds module addresses as immediates | x86 and AArch64 emitter paths for object creation, field initialization, and typed runtime helpers pass `owner_module` directly (`src/vm/mid_tier_compiler.cpp`, `object_new`, `object_new_init_fields`, and related emitters) | Emit typed relocation records; owner patches runtime addresses after validating module IDs and acquires leases before sealing/publishing code |
| Generated code embeds callable identity pointers for speculative guards/calls | `tagged_call_target_identity` is emitted into x86/AArch64 code; graph construction also casts feedback identities to function/closure/native objects | Use typed stable guard handles. Compiler workers may copy/compare IDs, never dereference or emit heap-object addresses |
| Compiled code owns traced managed-object roots | `VjMidTierCode::embedded_object_roots` are visited by the VM GC and filled from graph call-target identities | Replace raw pointer ownership with owner-managed strong handles attached only during publication; handles release with code retirement |
| Worker feedback carries live call-target pointers despite a structural clone | `VjRuntimeFunctionFeedback` copy recursively copies `VjRuntimeCallTargetFeedbackEntry`; clone clears `owner` but does not transform `function`, `native`, `module`, or `identity` to value IDs | Use a distinct worker DTO; do not reuse owner feedback structs as compile input |

This inventory also sharpens the publication contract: module leases already
prevent deallocation for selected embedded module addresses, but the snapshot
redesign still needs relocations because a worker must not choose or bake those
runtime addresses. The owner must apply relocations, attach leases/GC handles,
seal executable memory, then publish the code pointer as one transaction. A
failed validation or partial relocation must leave no executable/published
product.

The current reset regression was found to have tested the wrong state. It had
already published `original_materialized->mid_tier_code` before reset (the
pending queue was empty), while expecting reset to remove installed code.
`vj_vm_reset` advances the generation and drains completed/unpublished jobs;
it does not unload modules or revoke published code. That test now covers
published-code/module lifetime across reset and replacement. It does not cover
stale unpublished-result rejection; a deterministic owner-publication-boundary
regression remains required before treating that gate as tested.

Owner-side capture has a cost and that cost must be measured. Amortize module
image creation through immutable image reuse; do not move parsing, semantic
analysis or dependency discovery onto first request. First close ownership,
then optimize the largest measured capture/compile cost without reintroducing
live-pointer access.

The worker returns an owned compilation product: generated code, deoptimization
recipes, and the module/function dependencies it actually embedded. The owner
thread validates generation and dependency versions, publishes atomically, or
retires the stale product. Worker completion never directly edits VM object
fields.

## Evidence and present defect boundary

The real `vj run vjblog/migrate.vj` source path was run on the same ReleaseFast
ASAN+UBSAN binary with adjacent artifacts and run cache disabled, source
hydration disabled, `MallocScribble=1`, and distinct runtime roots. The async
mid-tier lane failed 11/20 processes. Seven stopped on a misaligned feedback
hash-node pointer during call/branch feedback recording, one stopped while
destroying mid-tier `FrameStorage` through address `0xffffffffffffffff`, and
three ended in SIGTRAP without sanitizer text. The identical workload and
binary with `VJ_VM_MID_TIER=0` failed 0/20. This is strong association with the
mid-tier lane, not proof of the first invalid write.

The worker path begins with `mid_tier_request` cloning feedback and enqueueing
the clone, then `mid_tier_compile_one` invokes the compiler on a worker. The
clone is structurally copied, but `VjRuntimeCallTargetFeedbackEntry` still
contains `VjFunction*`, `VjNative*`, and untyped `identity` pointers. The
compiler uses those fields in `GraphBuilder::build_call`, `call_may_suspend`,
typed-call checks, cross-module safety checks, and emitter validation. Some
paths dereference `VjFunction::module/func_idx`, cast closure identity and read
`closure->function`, or cast native identity and inspect runtime-owned
metadata through an object whose lifetime is not owned by the compile job. The
feedback values are copied; the referenced runtime objects are not.

This violates the intended worker-input ownership contract and is a concrete
architectural defect that must be fixed on its own merits. It is not currently
proven to cause the migration corruption. The synchronous-compile comparison
still failed frequently, while one diagnostic no-publication comparison had a
much lower rate; neither lane is a clean enough control to distinguish compile,
publish, execution, and unrelated runtime activity. A per-function publication
filter experiment also failed to isolate a function: failures remained common
across different filter values, so those results are discarded for causal
attribution. One TSAN run completed without a race report; that does not
establish safety. No speedup is claimed.

## Cross-language mechanisms that inform the boundary

- **V8:** a `Isolate` owns its heap, objects are accessed through handles, and
  persistent handles explicitly extend object references across scopes. VJ
  should likewise make cross-thread object lifetime explicit rather than
  copying untracked object pointers into compiler jobs. See [V8 embedding and
  handles](https://v8.dev/docs/embed).
- **Rust:** `Send` and `Sync` distinguish ownership transfer from safe shared
  references; raw pointers do not receive these guarantees automatically. VJ's
  C++ DTO boundary should emulate this review gate in types and APIs: only
  owned immutable data crosses to a worker. See [Rust Send/Sync](https://doc.rust-lang.org/book/ch16-04-extensible-concurrency-sync-and-send.html)
  and the [Rustonomicon contract](https://doc.rust-lang.org/nomicon/send-and-sync.html).
- **Go:** its compiler separates syntax/type checking, IR construction,
  optimization, and machine-code output, while its memory model requires
  synchronization for concurrently accessed mutable state. Its warning about
  races tearing multiword pointer/length structures is especially relevant to
  corrupted C++ container internals. See the [compiler architecture](https://go.dev/src/cmd/compile/README)
  and [Go memory model](https://go.dev/ref/mem).
- **Swift:** `Sendable` makes safe transfer across isolation domains a property
  of the value, while actors serialize access to mutable state. VJ can adopt the
  same distinction: compile DTOs are transferable values; the VM owner remains
  the sole actor that resolves runtime identities and publishes code. See
  [Sendable](https://docs.swift.org/latest/documentation/swift/sendable/) and
  [Swift concurrency](https://docs.swift.org/swift-book/LanguageGuide/Concurrency.html).
- **Zig:** allocator and thread behavior are explicit design inputs; allocator
  choices do not substitute for ownership correctness. See the standard
  library's [allocator implementations](https://github.com/ziglang/zig/blob/master/lib/std/heap.zig).

These are mechanisms to adapt to VJ's GC and gradual typing, not evidence that
VJ should copy another language's surface design.

## Required ownership invariants

1. Every pointer crossing the worker boundary points either into the
   immutable compile snapshot's owned storage or to a documented process-wide
   immutable code/data object. No pointer may lead back to VM heap state.
2. The compile snapshot is transitively closed: all module/function data used
   for dependency traversal or inlining belongs to the snapshot graph. There
   are no fallback reads from the live module graph.
3. Runtime callable identity is represented as a typed opaque ID. The compiler
   may compare/copy IDs but cannot turn one into `VjFunction*`, `VjClosure*`,
   or `VjNative*`.
4. Native specialization consumes copied ABI facts. Native function entry
   addresses may be emitted only when their lifetime is process-wide and
   immutable; the snapshot records that contract explicitly.
5. The worker only reads the immutable input and writes its own result. It does
   not mutate feedback, module caches, VM function state, or publication tables.
6. The owner thread validates execution generation, module fingerprints, and
   guard-handle generation before publication. Stale products are rejected
   without inspecting freed runtime objects.
7. Tiering may change optimization quality only. Missing or stale snapshot
   facts choose a conservative compiled/interpreted path and never alter
   language semantics.

## Implementation sequence

1. Introduce explicit `VjMidTierCompileSnapshot` and `VjMidTierCompileResult`
   value types. Keep existing live feedback observation types on the VM-owner
   side; do not reuse them as worker payloads. The result contains RW code and
   typed relocations, never executable code with runtime addresses already
   installed.
2. Move module-image creation and dependency-closure capture before enqueue.
   No worker may clone from a live `BCModule`, access `VjMidTierState`, or
   insert into a snapshot cache. Assign stable local module IDs and validate
   each copied module and dependency edge.
3. Convert live call observations to snapshot targets on the owner thread:
   managed `(module_id, function_index)`, native ABI descriptor plus registry
   ID, and opaque callable guard ID. Callable identity roots and module leases
   remain owner-managed for at least as long as published code refers to them.
4. Change `GraphBuilder` and emission validation to accept only snapshot
   target/module types. Remove `runtime_module_for` and its TLS bridge, every
   `target->function`, closure cast, and `BCModule*` fallback dereference from
   worker code. Use stable IDs for compiler reasoning; encode module addresses
   only as typed relocations for owner-side patching after compilation.
5. Return relocations and a dependency manifest with generated code. Resolve
   IDs, acquire module leases, patch code/recovery metadata, seal RW memory RX,
   and publish only on the owner thread after generation/fingerprint checks.
   Retire the complete result on any failure.
6. Add focused tests: snapshot completeness; callable metadata remains stable
   after source objects mutate; worker cannot resolve opaque IDs; module graph
   dependencies resolve only within the clone; stale-generation products are
   rejected; relocation failure releases leases and never publishes RW code;
   loaded-module caller release is safe while VM/code leases remain; ordinary
   VM behavior remains correct with tier-up on and off.
7. Repeat the sanitizer reproduction on the ordinary migration path, then run
   an adequate paired ASAN/UBSAN sample and TSAN runs. If corruption remains,
   the new ownership boundary will have removed pointer escapes as a confounder;
   continue to the next first-write candidate rather than calling the fix done.
8. Only after correctness closes, return to real equivalent VJBlog/Node
   benchmarks. Report cold source, ordinary artifact restore, readiness, first
   valid request, steady-state throughput/latency, and tier-up work separately.

## Exit criteria

This design is not implemented until the worker-facing compiler API cannot
accept live runtime feedback objects or owner VM pointers. The migration Guard
Malloc failure described below is fixed independently; it does not validate
this broader ownership boundary. This design does not claim the overall
Node.js performance goal is complete.

## 2026-09-25 allocator-stop evidence

An LLDB run with the ReleaseSafe ASAN/UBSAN artifact and `MallocScribble=1`
stopped before the prior `operation_slots` UBSAN failure, inside Apple's
`_xzm_xzone_malloc_freelist_outlined` on an `EXC_BREAKPOINT`. The backtrace
shows the allocator detecting a damaged freelist while `GraphBuilder::snapshot`
allocates the recovery-frame stack vector (`mid_tier_compiler.cpp:7245`). The
active compile was linked-artifact function index 2025, identified by the
ordinary tier trace as
`vjblog/src/services/markdownTagScanner.vj::findOpeningTagStart`; the path
entered `splice_branched_calls` recursively and was compiling synchronously on
the VM owner thread. This is a useful detection location, not the first
corrupting write.

Controlled ReleaseSafe samples with tier switches varied: baseline-only 5/5
and all tiers disabled 5/5 passed; mid-tier-only 10/10 passed; baseline plus
mid-tier with native optimizing tier disabled had 3/10 abnormal exits. In the
mixed configuration, an allocator stop occurred during graph construction
and a UBSAN stop surfaced while recording live call feedback. These samples
are diagnostic only, and the rates are too small and the abnormal signal mix
too unstable to establish causality. Debug ASAN/UBSAN passed 5/5 and did not
reproduce the fault. Reordering result-code and feedback clone destruction
yielded no stable A/B difference, so cleanup order is not a supported
root-cause claim.

Follow-up with Apple's Guard Malloc and LLDB on the ordinary ReleaseSafe
`vjblog/migrate.vj` path located the first invalid write at
`GraphBuilder::build_call`, in the typed-argument recovery-frame update. For a
`BC_CALL_LINKED`, the compiler snapshots the bytecode stack, then inserts a
synthetic callee into the graph state. Argument graph indices are consequently
one greater than their bytecode recovery-frame indices. The compiler wrote a
typed argument to `lazy_frame->stack[index]` without removing that synthetic
slot. Guard Malloc stopped on the out-of-bounds write (`index = 2` with two
arguments); allocator damage and later feedback-map crashes were downstream
symptoms. This disproves the earlier suspicion that the observed corruption
was first caused by mutable feedback ownership. The snapshot-ownership design
above remains a separate architectural risk to address, but is not the cause
of this confirmed invalid write.

The direct repair translates the graph stack index to the recovery-frame index
and rejects an invalid index. The regression test now builds a two-argument
linked call with typed integer parameters and a non-inlineable async target,
then checks that the residual managed call's deoptimization frame carries the
second argument as INT64. The ReleaseSafe ASAN+UBSAN VM suite passed 432/432
with this test. A fresh ordinary ReleaseSafe `vj run vjblog/migrate.vj` under
Guard Malloc then completed successfully with exit status 0 and printed
`VJBlog schema ready`; the tier trace confirmed baseline call feedback and
mid-tier worker activity. This verifies the original failure path for this
reproduction, but does not prove absence of every possible memory error or
complete the broader performance goal. Do not replace the feedback map or
alter tier policy in response to this confirmed bounds error.
