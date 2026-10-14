# VJ Runtime Corruption: Root-Cause Evidence and Design Gate

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-24
**Status:** The first invalid write is still not caught. The mid-tier worker's
copied feedback snapshot still contains raw `VjFunction*`/closure identities,
and `GraphBuilder` dereferences them while the worker compiles; this is a
confirmed ownership-contract defect, not a confirmed cause of the corruption.
The actual
`vjblog/migrate.vj` source path reproduced sanitizer-detected corruption in
feedback hash-table and mid-tier frame-storage objects; 20 ordinary async-tier
runs failed 11 times while 20 same-binary tier-disabled controls failed 0
times. This is strong lane association plus a source-level ownership-contract
violation, not yet proof that a specific raw-pointer dereference is the corrupting
write. Earlier fixes to one raw-profile escape and IR parameter ABI metadata
remain independently valid, but neither closes this corruption.
**Scope:** Intermittent allocator corruption observed while running the real
`vjblog/migrate.vj` source path. This record does not claim a performance result.

## Decision

Mid-tier workers are designed to consume an owner-thread-created immutable
feedback snapshot. A worker path that dereferences a cloned call target's live
`VjFunction::runtime_profile` violates that ownership contract, independently
of whether this defect is the allocator corruption's first invalid write. The
compiler now resolves the callee by `(module, function_index)` in the caller's
related snapshot only. If the owner did not capture that dependency, the
specialization has no callee feedback and proceeds conservatively. A focused
regression test removes the live profile pointer after cloning and requires the
graph to use the captured callee feedback.

This fixes the demonstrated snapshot escape. It does **not** establish that the
unordered-map allocator failure is fully resolved; the ordinary source
reproduction and teardown checks below remain required.

## Evidence ledger

### Confirmed observations

1. With `MallocScribble=1`, an earlier build reported allocator failure while
   destroying the feedback manager. That first stack did not prove manager
   teardown was the corruption site.
2. A later direct `vj-compiler` LLDB capture stopped in
   `vj_runtime_feedback_destroy_clone` called by `mid_tier_poll`, while a
   completed worker's clone was being released on the VM owner thread. The
   clone contained a related profile for `markdown.vj`, function index 1, with
   21 or 23 operation records in the captured runs. `malloc_error_break`
   reported invalid allocator metadata in its operation index. The first
   invalid write remains unknown.
3. In interleaved ordinary source invocations of
   `vj run vjblog/migrate.vj`, using one ReleaseFast source-built binary,
   `MallocScribble=1`, separate runtime/cache roots, source cache off, lazy
   bytecode on, adjacent artifact off, and background source hydration off,
   the enabled arm (`VJ_VM_MID_TIER=1`) failed 4/30 times with SIGSEGV; the
   disabled arm (`VJ_VM_MID_TIER=0`) failed 0/30. This establishes a strong
   association with the mid-tier lane under these conditions, not the exact
   corrupting write. Binary SHA-256:
   `105102b8d4f9b5c8b233a732dd3e1462d5cd41add66f374db62a63afde42610b`.
4. An independent stack/source audit found that
   `try_inline_direct_field_load_leaf` followed a cloned call-target entry's
   raw `VjFunction*` into `runtime_profile`, then queried its live
   `operations` vector on a worker. This did not query `operation_slots`, so
   it was a proven snapshot-ownership violation and a plausible source of
   undefined behavior, but not proof of the specific allocator metadata
   failure.
5. Disabling background source hydration did not eliminate earlier failures;
   hydration is therefore not a sufficient explanation or a fix.
6. The Zig 0.16 Darwin libc++ `INFINITY` error is in Zig's separate libc++ and
   libtsan sub-compilation, which does not inherit VJ's `cpp_flags`. A direct
   `zig build test-vm -Dtsan=true` reproduced the undeclared identifier in
   `libcxx/include/__random/clamp_to_integral.h`; a standalone `zig c++`
   probe with VJ's `-DINFINITY=__builtin_huge_val()` succeeded, proving that
   the product C++ flag does not reach the failing sub-compilation. Comparing
   Zig's bundled header with current LLVM libc++ source showed the root defect:
   the older Zig snapshot uses the `INFINITY` macro where upstream now uses
   `numeric_limits<_RealT>::infinity()`. The overlay now backports that
   source-level expression instead of defining a macro, and fails explicitly
   if the expected stale expression changes. The canonical
   `scripts/maintenance/vj_build.sh -Dtsan=true test-vm` passed libc++ and
   libtsan compilation; a raw Zig invocation still bypasses this overlay and
   reproduces the known toolchain defect.
7. The generated TSAN VM test executable runs when given Xcode's matching
   `libclang_rt.tsan_osx_dynamic.dylib` directory in `DYLD_LIBRARY_PATH`.
   The focused frozen-feedback regression passes under that runtime. Running
   the parallel-heap VM test under TSAN no longer reports the previously
   observed races in `gc_diagnostics` counters after those shared counters
   were changed to relaxed atomics. It instead reports writes to the global
   network owner VM and DB VM count/cleanup state. Those reports establish
   separate cross-VM global-state races; they do not identify the first write
   corrupting the runtime-feedback map.
8. The Zig `test-vm` run step drops the parent's dynamic-library path, so it
   previously terminated before test output even when the shell environment
   had the Xcode TSAN directory. `scripts/maintenance/vj_build.sh` now resolves
   Xcode's TSAN runtime for `-Dtsan=true`, and the VM run step receives that
   directory explicitly. The parallel-heap test then ran under TSAN and
   surfaced the independent network-owner and database-global races below.
9. A TSAN-instrumented full product compile identified an invalid read in
   `translate_function_signature_type` for lambda
   `__lambda_3e1f34b3_2`. At IR-builder return, `param_count` and the parallel
   native ABI flag array both had length 2. Native capture promotion then
   replaced `params` and raised `param_count` to 4 without resizing or
   reclassifying the flag array; LLVM read beyond its allocation. A central
   `ir_function_replace_params` operation now replaces parameter storage,
   rebuilds ABI flags by `IRValue` identity, and regenerates the function
   signature from those parameters; ordinary parameter growth keeps parallel
   storage in lockstep. All three lambda parameter-rewrite sites use that
   owner operation. The targeted IR regression passes (31/31 IR utility tests), the
   TSAN `install` build succeeds, and the focused frozen-feedback VM regression
   passes under TSAN (1/1). The invalid-read diagnostics used to isolate the
   defect were removed before these final checks. This proves and closes the
    parameter-array mismatch defect only; it does not prove that it caused the
    feedback map corruption.
10. After adding temporary snapshot-index invariant checks, the invariant
    remained valid through clone construction and destruction in the runs
    where execution reached those boundaries. A 15-run ASAN+UBSAN reproduction
    of the isolated migration workload failed twice (one allocator SIGTRAP
    during nested `GraphBuilder::classify_natural_loops` vector allocation and
    one UBSan misaligned hash-node access in `mid_tier_compile_one` while
    inserting the compiler-module snapshot). These are heap-corruption
    detection sites inside the mid-tier compiler worker; neither is yet the
    first invalid write. The temporary invariant logging was removed after
    confirming it did not localize the write. This narrows the current owner to
    graph construction/compiler-worker state and leaves the defect open.
11. The previously reproduced Zig 0.16 Darwin libc++ `INFINITY` defect is
    covered by `scripts/maintenance/vj_build.sh`, which passes an isolated
    upstream-header overlay through `--zig-lib-dir`. A direct `zig build`
    bypasses that repository wrapper and still reproduces the upstream defect;
    therefore this is not closed for arbitrary build entrypoints. Repository
    instructions and entrypoint policy must stop recommending raw `zig build`
    for the affected TSAN route, or the Zig toolchain itself must be upgraded
    to a verified fixed version. Do not call the wrapper-level mitigation a
    universal toolchain fix.
12. The earlier claimed hydration-off experiments used the wrong variable:
    the product reads `VJ_RUN_BACKGROUND_SOURCE_HYDRATION`, not
    `VJ_BACKGROUND_SOURCE_HYDRATION`. Those runs do not establish hydration
    independence. Repeating with the correct variable set to `0`, while a
    temporary diagnostic prevented mid-tier code publication but kept the
    compiler worker active, still failed 10/20 ASAN+UBSAN runs. Therefore
    background source hydration is not a sufficient explanation. Several
    failures occur during owner-thread feedback recording or lazy-body loading;
    others occur while reclaiming completed feedback snapshots. The common
    evidence remains heap corruption associated with the active mid-tier worker
    lane, with the first invalid write still unidentified.
13. Repeated the paired lanes against the repository's actual
    `vjblog/migrate.vj` entrypoint with `VJ_RUN_BACKGROUND_SOURCE_HYDRATION=0`,
    separate `VJBLOG_ROOT` directories, and run cache disabled. With the
    existing ASAN+UBSAN binary and normal mid-tier publication, 9/20 processes
    failed; with mid-tier disabled, 0/20 failed; with mid-tier compilation
    still active but publication suppressed by the diagnostic control, 14/20
    failed. The common failures still involve malformed operation-feedback
    hash storage, and several stacks show the first *detected* fault while
    cloning or reclaiming feedback during `mid_tier_request`/`mid_tier_poll`.
    This strengthens the association with the asynchronous compile lane and
    shows that publishing generated mid-tier code is not required. It does
    not distinguish compiler-worker memory corruption from a race/lifetime
    defect in the clone handoff.
14. The TSAN-built ordinary-publish lane completed 10/10 migration runs with
    no TSAN reports. This is not closure: ASAN/UBSAN still fails in the paired
    workload, and this does not prove that generated code writes are
    instrumented. The TSAN diagnostic no-publish lane instead failed 20/20 at
    shutdown in `metadata_clear_deferred_impl`, reading the same invalid
    address pattern (`0x10000001a`) observed in feedback-map faults. That
    shutdown stack is a detection site, not evidence that the metadata
    registry performed the original write.
15. Removed the temporary feedback-index logging and no-publish source gate
    after the paired runs. Existing local sanitizer binaries still contain
    diagnostic instrumentation and must not be treated as clean product
    binaries; rebuild from the cleaned source before accepting new evidence.
16. With the same ASAN+UBSAN binary, disabling lazy bytecode did not change the
    failure association: with no-publish and lazy bytecode disabled, 11/20
    runs still failed. The active lazy-body load path is therefore not a
    sufficient cause. A fresh diagnostic build now checks immutable feedback
    snapshots at clone completion, queue admission, worker entry, after
    compiler-module snapshot construction, and after graph compilation. Runs
    show snapshots valid at clone completion and the request handoff, then
    malformed while the worker lane is active; in some failures the first
    detection is after `mid_tier_clone_compiler_module`, and in others after
    `vj_mid_tier_compile_with_runtime_module`. This narrows the owner to the
    worker-side module-snapshot/compile interval but does not yet establish
    which operation performs the first invalid write. The diagnostic build is
    investigation-only and has not been benchmarked or accepted as a fix.

### Relevant implementation facts

- `VjRuntimeFeedbackManager::functions` owns profiles with
  `std::unique_ptr<VjRuntimeFunctionFeedback>`.
- `VjRuntimeFunctionFeedback` owns `operations` and the derived
  `operation_slots` index. Recording paths call `get_or_create_operation`,
  which mutates both containers; feedback clone copies the profile and later
  rebuilds `operation_slots` during deserialization.
- Mid-tier admission clones feedback on the VM owner thread. Compiler workers
  consume the clone, and `mid_tier_destroy` joins workers before pending clone
  and manager destruction.
- The clone copies call-target feedback entries, including raw `VjFunction*`
  identities. The corrected graph path treats those pointers as identity only
  and resolves feedback through `vj_runtime_feedback_related_function` on the
  clone. Since the clone has no live manager owner, absent dependencies remain
  absent; no worker-side live fallback is permitted.
- The manager and live feedback recording have no visible internal mutex.
  Source inspection alone does not prove a race: the call graph must establish
  whether every live-profile mutation and manager access is owner-thread-only.
- `IRFunction::params`, `param_count`, and
  `native_fixed_struct_params` are coupled storage. Parameter rewrites must go
  through `ir_function_replace_params`; direct writes recreate the proven
  out-of-bounds condition. The repository-wide implementation search found no
  remaining direct parameter-array/count assignments outside the owning IR
  implementation and the three converted lambda rewrite sites.
- Module hydration has its own worker loaders but shares an interface-loader
  pointer. The cache uses mutable hashtable/list storage with no visible lock.
  The hydration-off failures show that this path alone cannot account for all
  observed failures.
- `docs/design/architecture-decisions.md` still states that multithreading is
  not used in the compiler main path and that runtime threading is future work.
  Current VM tier workers and source hydration make this decision record stale
  as a description of the running architecture. The missing artifact is an
  up-to-date ownership/concurrency decision, not another general survey.

## Remaining root-cause questions, in decision order

1. **Which profile is corrupt?** At the earliest destruction stop, capture
   manager vector index, profile address, `module`, `function_index`, map
   bucket pointer/count, operations size, and owning VM identity.
2. **When does the invariant first fail?** Compare `operation_slots` to
   `operations` at profile creation, immediately before/after each recording
   mutation, clone construction, worker completion, and teardown. The required
   invariant is a one-to-one mapping from each operation bytecode offset to
   its current vector index, with no out-of-range index or duplicate offset.
3. **Are there other worker snapshot escapes?** Trace every use of cloned call
   targets and prove no compiler worker follows raw identities back into live
   `VjFunction`, feedback profile, VM, or GC-owned mutable state. The direct
   leaf path is corrected and has a snapshot-isolation regression; the full
   worker call graph still needs audit.
4. **Who can mutate the live profile?** Trace every call to feedback recorders
   and manager lookup from interpreter, baseline, native code, callbacks,
   allocation hooks, and workers. Establish the actual thread/isolate at each
   call. In particular, inspect whether the thread-local native-allocation
   context can retain a live profile pointer across an owner handoff or teardown.
5. **Which concurrency lane is necessary for failure?** From the same rebuilt
   binary and workload, compare owner-thread execution with (a) source
   hydration, (b) mid-tier workers, (c) async/native callbacks, and (d) GC/task
   activity independently suppressed as diagnosis-only controls. Repeat each
   lane enough to quantify an intermittent failure; suppression results are
   not accepted as fixes or performance claims.
6. **Can a sanitizer observe the invalid access?** Resolve the Zig/Clang
   toolchain's `INFINITY` libc++ build failure without changing product
   semantics. Then run a sanitizer-enabled reproduction. If sanitizers remain
   unavailable, use debugger watchpoints or allocator poisoning against the
   identified profile/map storage and record the first invalid write.
7. **Does the VM actually support independent concurrent instances?** The
   parallel-heap TSAN test creates complete VMs concurrently, and registration
   reaches process-global network ownership and DB handle state. Decide the
   ownership contract and redesign those registries at their owner boundary;
   do not silence TSAN with atomics around only the observed counters. Re-run
   TSAN after that structural correction, then return to the feedback-map
   reproduction.

## Ownership choice

Do not select between these by taste or by importing another language's
surface syntax:

- **Selected: owner-thread confinement plus immutable worker snapshots.** This
  matches the existing admission/clone/join design and avoids sharing the
  mutable feedback vector with compilation workers. Missing snapshot data
  reduces optimization opportunity, never correctness.
- **Rejected: adding a lock around the live-profile read.** It would preserve
  a worker's dependency on mutable VM state, spread synchronization into the
  compiler, and leave object lifetime and shutdown ownership unresolved.
- **Still open: broader ownership redesign** if audit finds any feedback,
  module, or VM pointer outliving its owner. A mutex cannot repair that case.

Rust's ownership discipline, Go's small synchronization contracts, Swift's
task lifetime/cancellation, and Lua's compact per-state runtime are useful
comparison lenses. The VJ design decision must follow the observed access and
lifetime graph.

## 2026-09-25 worker target-identity audit

The first raw-profile escape was not the complete worker boundary. A source
audit of `GraphBuilder` found additional paths that receive call-target
snapshots and then consult process-local VM objects during compilation:

- `typed_integer_call_node` unwraps `VjClosure::function` to validate a closure
  target even though the immutable target already carries a module and function
  index;
- `call_may_suspend` follows `target.function` (or unwraps the closure) to
  recover a module before reading the function's async flags;
- `build_call` follows the target function/closure to get the module before
  reading the callee's call contract;
- additional graph validation, direct-call expansion, and module-lease
  discovery paths use `call_target_function` after `attach_call_target` copies
  that pointer from feedback.

These are confirmed violations of the selected snapshot boundary, but they are
not proof that any one of them performs the first invalid write. Their shared
root is that compiler structures store both stable artifact identity
(`module`, `function_index`) and a borrowed `VjFunction*`, then worker code is
allowed to switch back to the process-local object. The preferred structural
fix has two ownership layers. The compiler-facing target descriptor must
retain its `BCModule` lease and carry module identity, function index, target
kind, and an opaque runtime identity used solely by emitted guards. The graph
builder must not unwrap `VjClosure` or dereference `VjFunction`. Separately,
when generated code embeds a function or closure address for a guarded call,
the `VjMidTierCode` object must own a GC-visible strong root for that target
until its code is reclaimed. The current `VjMidTierCodeImpl` has module leases
but no target-root collection/visitor; function-object marking only marks its
name. Feedback-manager roots are not an adequate ownership contract for code
that can outlive or become invalid independently of the profile entry that
created it. The implementation choice is either per-code target roots visited
by GC while the owning function/code is live, or stable owner-VM handles with
generation checks. Prefer per-code roots if their lifetime and marking edge
can be made explicit without introducing a VM/code ownership cycle. Before
implementing, audit every `call_target_function` use and move genuinely
runtime-only checks to the owner VM boundary or emitted identity guard.

## Verification still required

The source-level regression must pass and the ordinary migration reproduction
must be repeated on the newly built binary with the same paired settings,
including VM teardown. If allocator corruption persists, investigate the
earliest invalid map invariant/write rather than treating the snapshot fix as
complete. Audit sibling worker code for the same raw-pointer escape before
closing this defect.

No startup or runtime speedup may be claimed from these diagnostic controls.
Performance validation remains the populated, response-validating,
equivalent VJBlog/Node workload, with cold source, ordinary artifact restore,
readiness, first request, and steady-state timing separated.

## 2026-09-25 follow-up: sanitizer teardown reproduction

- Rebuilt the current diagnostic tree with ReleaseFast + ASAN + UBSAN. The
  resulting `vj` binary SHA-256 is
  `d3cf67ba4dcafa02cb8c485944d1702f5993591786c50d3e39cce9bf77784022`.
- The first paired batch accidentally allowed prepared adjacent images; its
  results are not used as source-path evidence. Repeated with
  `VJ_RUN_USE_ADJACENT_ARTIFACT=0`, `VJ_RUN_CACHE=0`, and background source
  hydration disabled, running `vj run vjblog/migrate.vj` with distinct runtime
  roots.
- In the 10-run owner-thread diagnostic compile lane, 3 runs failed during
  shutdown. Two reported Zig's UBSAN alignment trap while destroying
  `VjRuntimeFunctionFeedback::operation_slots` from
  `vj_runtime_feedback_manager_destroy`; one ended with SIGTRAP without a
  sanitizer diagnostic. In 10 unmodified asynchronous compile-lane runs,
  zero failed. This is an isolation signal, not proof that asynchronous
  execution is the cause: the owner-thread lane changes scheduling and is not
  a production execution mode.
- The failed comparison did not report an earlier feedback invariant. The
  confirmed crash boundary remains too late: the hash table's internal
  first-node pointer is already misaligned at destruction. The next step is
  to identify the first write that corrupts the live profile/map, with
  mutation-owner instrumentation or a debugger watchpoint; do not remove the
  map or disable tiering as a substitute for that evidence.
- Added temporary env-gated checks for profile/manager owner-thread identity
  and the live `operation_slots` mapping after each feedback mutation and
  before manager destruction. A fresh 10-run normal-async source-lane sample
  had one SIGTRAP with no stderr; the other nine exited successfully. No
  owner violation or live-map invariant failure was reported. Eight LLDB
  reruns did not reproduce, consistent with the failure being sensitive to
  scheduling. This narrows but does not close the issue: the unreported
  SIGTRAP's signal source and first invalid write remain unknown.

### 2026-09-25 follow-up: worker snapshot still reads live callable objects

- The diagnostic IR-param guard was not useful for localizing the first write
  and has been removed. The existing stack at `ir_module_destroy` remains a
  late cleanup observation, not the corruption origin.
- Rebuilt the actual `vj-compiler` artifact with ReleaseFast + ASAN + UBSAN
  (the `vj` executable is only the launcher; the compiler contains the C++
  runtime under investigation). The correct artifact included the temporary
  IR-param diagnostic string, confirming the rebuilt binary was used.
- On the ordinary `vj run vjblog/migrate.vj` source path, with adjacent
  artifacts and run cache disabled, source hydration disabled, `MallocScribble`
  enabled, and a distinct `VJBLOG_ROOT` per process, 11/20 async-mid-tier runs
  failed. Seven failed on a UBSAN misaligned `operation_slots` hash-node access
  during `vj_runtime_feedback_record_branch` or `record_call`; one failed
  during mid-tier `FrameStorage` destruction with address `0xffffffffffffffff`;
  three terminated with SIGTRAP and no sanitizer text. Twenty runs against the
  same binary and workload with `VJ_VM_MID_TIER=0` failed 0/20. This confirms
  a strong association with enabling mid-tier, not the precise corrupting
  instruction.
- Enabling full live-feedback invariant logging altered scheduling: the run
  trapped without an invariant report after roughly 12.5k valid observations;
  LLDB also made the workload pass. These are timing-sensitive results and do
  not establish that the feedback table is the first damaged object.
- The existing TSAN `vj-compiler` binary ran the same source entrypoint once
  when supplied Xcode's `libclang_rt.tsan_osx_dynamic.dylib` directory through
  `DYLD_LIBRARY_PATH`; it completed without a ThreadSanitizer race report.
  This single successful TSAN run does not outweigh the repeatable ASAN/UBSAN
  tier-on association and is not evidence that worker inputs are race-free.
- The owner-thread/immutable-snapshot contract is violated beyond the already
  corrected leaf-profile path. `vj_runtime_feedback_clone` copies call-target
  entries containing raw `VjFunction*` and closure identities. On the worker
  path (`mid_tier_compile_one` -> `GraphBuilder::build_call` and helper paths),
  source reads still dereference `target->function`,
  `target->function->module`, or cast `target->identity` to `VjClosure*` and
  dereference its function. `call_may_suspend` does the same. These compile
  inputs are supposed to be immutable owner-published snapshot data. Module
  and function indices are also carried, so most such reads can be replaced by
  stable `(BCModule*, function_index)` resolution; opaque callable identity
  should be used only as a guarded runtime comparison token, never followed on
  the compiler worker. A complete call-site audit and replacement is the next
  architectural repair, followed by focused snapshot-isolation tests and the
  paired sanitizer reproduction. This is an independent architectural defect,
  not the leading proven cause of the corruption.

### 2026-09-25 follow-up: publication filter failed to isolate

- Added and removed a temporary allowlist around mid-tier publication to test
  one candidate function at a time. With synchronous compilation, the first
  several filters still produced 7-9 failures in 10 migration runs, commonly
  at the existing feedback-map misalignment. Since no matched no-publication
  control was run alongside that batch and failures appeared under unrelated
  allowlists, the experiment is inconclusive and must not be used to blame a
  particular generated function.
- A diagnostic log at the baseline feedback call boundary showed plausible
  heap addresses for the VM-owned objects in a failing invocation. This moves
  the open question from a plainly malformed argument to corruption of
  feedback state or a lifetime/ABI error elsewhere; it does not identify which.
- Current leading task: capture the first invalid mutation of the live profile
  or map, with a bounded invariant check or debugger watchpoint that records
  the owning function/profile and stops at the first transition. The worker
  snapshot DTO redesign remains required for its confirmed ownership violation,
  but implementation must not be represented as the fix for this crash until
  the same ordinary source reproduction passes repeatedly after the change.

### 2026-09-25 follow-up: split compiler-module snapshot boundary

- Rebuilt the diagnostic ReleaseFast + ASAN + UBSAN compiler with feedback
  snapshot validation enabled. In one failing `vj run vjblog/migrate.vj`
  process, `worker.before_compile` validation passed. A temporary additional
  check immediately after `mid_tier_clone_compiler_module` and before
  `compiler_modules.emplace` also passed. The next feedback validation, after
  inserting the candidate into `VjMidTierState::compiler_modules`, trapped on
  the misaligned `operation_slots` node. This bounds that occurrence to the
  interval containing the shared-map insertion, or to earlier damage first
  observed at that boundary; it does not prove `emplace` performed the write.
- With the existing compiler-module map diagnostics enabled as well, some
  processes traversed and reported valid map sizes before and after insertion,
  then trapped later in feedback validation or with an unclassified SIGTRAP.
  The diagnostic is timing-sensitive and still does not identify the writer.
- The after-clone checkpoint was removed after this comparison. Do not replace
  the current `std::unordered_map`, move snapshot copying to the request thread,
  or accept a worker-snapshot rewrite as a fix based only on this boundary
  correlation. The next experiment must establish whether memory changes
  during `emplace` or merely become observable there, preferably by watching
  the damaged profile's internal map link across that exact critical section.
- A separate failing run with live-profile checks enabled produced 6,961 lines
  before trapping. Its worker snapshot checks completed, but the failure stack
  was on the VM owner thread in `builtin_record_baseline_branch_feedback`; the
  last live profile was `vjblog/src/services/markdown.vj`, function index 1,
  branch offset 614. The profile had 21 operation records and 21 slot entries
  when the invariant walk began, then libc++ trapped while traversing the map.
  This proves the observed damage can reach an owner-thread feedback profile,
  while the worker's copied snapshots pass their boundary checks in that run.
  It does not prove the branch recorder made the corrupting write; worker
  activity was concurrent, and other runs first detected corruption in worker
  snapshots.
- Enabling the full live-profile logger changed the outcome: one run passed
  after emitting 98,580 lines. That pass is timing-perturbed and is not evidence
  that the profile or worker path is safe. The current model must account for
  corruption observed in both live profiles and compile snapshots, rather than
  treating the feedback clone as the sole damaged object.
- A fresh LLDB source-path run with `VJ_DIAGNOSTIC_FEEDBACK_OWNERSHIP=1`
  observed no cross-thread live-feedback mutation before aborting during VM
  teardown. One captured abort was traversal of
  `VjMidTierState::compiler_modules` in `mid_tier_destroy`, with an invalid
  hash-node pointer reported as `0x10000003c`. A second run with per-insert
  compiler-map validation enabled instead aborted while destroying a live
  `VjRuntimeFunctionFeedback::operation_slots` map, with pointer
  `0x10000002c`. The affected container varies, so this does not support
  blaming either map's lookup/insert implementation in isolation; it is
  consistent with earlier heap corruption or lifetime damage affecting
  unrelated hash nodes. The manager teardown stacks are detection locations,
  not first-write locations.
- A direct source-path run with live-feedback invariant validation enabled
  completed after 97,660 validation records, with no reported ownership
  violation or index invariant failure. The heavy logger changes timing; this
  is only a clean sampled run and does not negate the intermittent failure.
  Continue toward a first-write watchpoint/sanitizer that avoids relying on
  destructor traversal, rather than adding map-specific validation or changing
  runtime architecture on this evidence alone.

### 2026-09-25 follow-up: fresh isolated sanitizer reproduction

- Built a distinct `ReleaseSafe-asan` product artifact with both ASAN and
  UBSAN enabled, leaving the user-owned `ReleaseFast-asan` LLDB artifact
  untouched. Used its ordinary `vj run vjblog/migrate.vj` source path with
  adjacent artifacts disabled, an empty per-process run-cache directory,
  background source hydration disabled, a distinct runtime root, and
  `MallocScribble=1`.
- Ten interleaved tier-on/tier-off pairs all exited successfully (10/10 each)
  when tier tracing was disabled. These runs do not falsify the earlier
  ReleaseFast failures: this is a different optimization mode, the observed
  failure is timing-sensitive, and no trace in this arm confirmed that each
  tier-on process reached compilation.
- A separate trace-enabled source-path run exited with SIGABRT after recording
  both `mid_tier_scheduled` and `mid_tier_compiled_async` events. The captured
  failure was on the VM owner thread in `vj_runtime_feedback_record_call` ->
  `get_or_create_operation`, where libc++ followed a misaligned
  `operation_slots` hash-node pointer (`0x10000002c`). Thus the compile worker
  had completed before this particular fault was detected. Trace I/O changes
  scheduling, so this single run proves path coverage and continued
  reproducibility only; it does not estimate the ordinary failure rate or
  identify the first invalid write.
- This run keeps two hypotheses open: earlier worker-side damage that becomes
  visible only on a later owner mutation, or an independent lifetime/ownership
  defect in the profile's concurrent users. The next step is a low-perturbation
  first-write capture of the live profile map, paired with a source audit of
  every worker read of live call-target/module state. Do not attribute the
  corruption to the publication stage just because it is where the abort
  surfaces.

### 2026-09-25 follow-up: isolate worker compilation from owner overlap

- On one rebuilt ReleaseFast + ASAN + UBSAN compiler, repeated ordinary source
  runs used `vjblog/migrate.vj`, disabled run/adjacent artifacts, background
  source hydration and lazy bytecode, enabled mid-tier, used per-run data roots,
  and recorded the ordinary tier trace. Across two interleaved batches, the
  asynchronous arm failed 3/30 times (SIGABRT); the synchronous diagnostic
  arm failed 0/30. Every process in both arms recorded mid-tier compile or
  rejection events. The failures did not retain a UBSAN/ASAN text report, and
  the trace-enabled next 20 async runs all passed. This is a low-frequency
  worker-lane association, not a stable rate estimate or a causal proof.
- Added a temporary diagnostic-only `VJ_DIAGNOSTIC_MID_TIER_WAIT_WORKER`
  control: the ordinary compiler worker performed the job while the VM owner
  waited at admission, then the owner polled the result. It was removed after
  the experiment. This worker-but-no-owner-execution-overlap arm trapped with
  SIGTRAP 3/40 times across two batches; the other 37 passed. Failed traces
  ended after scheduling
  `markdown.vj::markdownMoreSeparatorSourcePatterns` and before that
  promotion's compile-completion event. No sanitizer log or stack was emitted.
  This shows owner VM execution overlapping compilation is not necessary for
  the observed failure; it narrows the candidate to worker compilation or
  worker-specific input/thread state, but does not identify the first invalid
  operation.
- The TSAN ReleaseFast source-path comparison completed 5/5 async and 5/5
  synchronous runs with tier events and no TSAN reports. This sample is too
  small and TSAN scheduling too perturbing to exclude a race. LLDB runs in this
  batch passed and changed timing; they are not counted as sanitizer evidence.
- The temporary wait control has been removed and the ASAN + UBSAN `install`
  build was repeated successfully. The rebuilt compiler no longer contains the
  diagnostic control string, and `git diff --check` passed. No product fix or
  performance claim is made from these diagnostic runs.
- Next discriminator: reduce/audit the worker compiler input call graph and
  capture the failing promotion's first worker-side invalid access. In
  particular, worker compilation still follows feedback `VjFunction*` and
  closure identities and receives a borrowed runtime `BCModule*`; these are
  confirmed ownership-contract defects and the current highest-priority
  candidates, not yet proven corruption writers. A closed immutable compile
  snapshot remains the architectural direction, but implementation must be
  evaluated by the ordinary source sanitizer reproduction rather than treated
  as a presumed repair.
- The worker-wait SIGTRAP trace ended after scheduling
  `markdown.vj::markdownMoreSeparatorSourcePatterns` and before any completion
  record for that promotion. The VJ body is a tiny cross-module wrapper around
  a helper that builds and returns a two-string array. This makes an
  array/aggregate graph or emission path worth checking in the failing worker
  stack; it is a candidate chosen by the last trace event only, not proof that
  this function or its array operations performed the invalid access. LLDB
  attempts with UBSAN/panic breakpoints changed timing and passed; the batch
  did not capture a trap stack.

### 2026-09-25 follow-up: paired Markdown semantic and allocator failure

- Re-ran the retained `tests/debug/reproMarkdownTierLoop.vj` against the
  existing `ReleaseSafe-asan` launcher/compiler artifact
  (`4d3bd913297137a592f5464dab9269beb6fba865823ec2d0287d0314fc8fe2e6`),
  with distinct empty run-cache roots, adjacent artifact selection disabled,
  and the empty stdlib semantic pack. The ordinary tier-off arm completed the
  300-call Markdown loop successfully in 2.74 seconds. The tier-on arm exited
  with SIGTRAP before emitting a VJ diagnostic; a trace-enabled repeat also
  exited with SIGTRAP after recording tier activity. These outcomes are
  specific to this retained reproducer and binary, not a performance result.
- Under LLDB, the same tier-on source path consistently reached a language
  failure: `Dynamic argument 2 does not satisfy the declared parameter type`
  in `markdownHtmlSliceSupport.vj::sliceFound`, with callers in Markdown HTML
  normalization/heading handling. One run using `MallocScribble=1` instead
  reached a different helper (`markdownHtmlHeadings.vj::injectHeadingIds`)
  before the same argument error. LLDB and malloc scribbling alter scheduling;
  this is evidence of a tier-on semantic divergence, not proof of the exact
  offending compilation or value write.
- In a tier-on LLDB run without malloc scribbling, after the VJ runtime error
  the process stopped in macOS allocator freelist validation at
  `_xzm_xzone_malloc_freelist_outlined` (`brk #1`). The available optimized
  artifact produced only the allocator top frame, not a useful caller unwind.
  This confirms that allocator metadata damage is present in this execution,
  while leaving open whether it is caused by the same defect as the earlier
  bad argument. A tier-off control under the same artifact succeeds.
- Re-inspection of the current implementation narrows the ownership claim:
  feedback snapshots do retain raw callable identities, but pending snapshots
  are included in VM GC root traversal; generated mid-tier code owns embedded
  managed roots and retains module leases. Thus “raw pointer in snapshot” is a
  confirmed boundary-design concern, but is not by itself evidence of a
  dangling-pointer write. The highest-value next discriminator is a symbolized
  first-fault capture on this exact tier-on source path, preserving the failing
  schedule; separately track the dynamic argument mismatch until evidence
  connects it to the allocator damage.

### 2026-09-25 follow-up: linked-call argument-window root cause

- Rebuilt the current worktree with ReleaseSafe + ASAN + UBSAN and reproduced
  the fixed-length Markdown wrapper failure on the ordinary source path.
  Baseline-only and mid-tier-only both passed; baseline + mid-tier failed in
  `separatorLengthAt -> array.at` with a dynamic argument type mismatch.
- The failing helper received tagged values `[int(0), bool(false)]` instead of
  `[array, int]`. Source inspection explains the positional error: `BC_CALL_LINKED`
  inserts a synthetic callee into the SSA build stack, while its recovery frame
  intentionally retains only the real bytecode arguments. Call emission had
  continued to compute the argument pointer as if that synthetic callee were
  present. This is an off-by-one call-frame contract defect, distinct from and
  not yet connected to the earlier allocator abort.
- Added explicit `call_argument_stack_index` metadata to the mid-tier recovery
  frame. The typed-word eligibility check, inlining argument mapping, native
  and managed call emitters now consume that metadata. Generic linked calls
  dispatch from the SSA callee plus the published argument window rather than
  reading a nonexistent callee from interpreter slots.
- Current ReleaseSafe + ASAN + UBSAN build succeeded. The fixed-length
  reproduction passes with both tiers enabled and in each single-tier control.
  At the time of this entry, the larger 300-call `reproMarkdownTierLoop.vj`
  still appeared to fail with an array bounds error. The later LLDB/source audit
  below supersedes that conclusion: the failing index was the `-1` sentinel
  returned by `nextNonEmptyLineIndex`, and the caller checked only the upper
  array bound before indexing. The linked-argument correction and this caller
  bounds correction address separate defects; neither constitutes a general
  performance result.
- The observations above supersede the earlier binary-specific runtime results
  in this document for current-source claims. No Node-class performance claim
  follows from these correctness checks.

### 2026-09-25 follow-up: complete Markdown tier matrix and sentinel guard

- LLDB stopped at `vj_vm_throw_value` and showed `stdlib/std/array.vj::getAt`
  receiving a negative integer index (`-1`), rather than a corrupted array
  pointer. The caller chain reached `prepareOrderedListBoundaries`.
- `nextNonEmptyLineIndex` intentionally returns `-1` when no subsequent
  non-empty line exists. `prepareOrderedListBoundaries` previously tested only
  `nextIndex < array.len(lines)`, which accepted `-1`. It now requires
  `nextIndex >= 0` before indexing. A durable integration regression exercises
  an ordered list followed by trailing blank lines.
- After that source correction, the complete 300-call reproducer exited
  successfully in all three tier configurations: baseline+mid-tier (VM
  execution 83.20 ms), baseline only (270.71 ms), and mid-tier only (877.11
  ms) on a fresh rerun with the current ReleaseSafe + ASAN + UBSAN binary,
  source-entry selection, and distinct run-cache roots. These figures are
  diagnostic timings from one sanitizer run, not a controlled Node comparison
  and not evidence of a performance improvement.
- The new trailing-blank-line assertion in
  `vjblog/tests/integration/testMarkdownSecurityContract.vj` passed. The full
  integration script still exits unsuccessfully because two existing external
  link assertions (`target="_blank"` and `rel="noreferrer"`) fail; those
  failures are outside this sentinel fix and remain visible rather than being
  reported as a green suite.
- This resolves the observed correctness failure for this reproducer. The
  broader startup/runtime parity goal remains open; the next performance step
  must use an equivalent ordinary product workload and profiling evidence.

### 2026-09-25 current ReleaseFast tier-interaction re-open

- The earlier three-way tier pass used the ReleaseSafe + ASAN + UBSAN artifact.
  It is not representative of the optimized ReleaseFast product configuration
  and does not close the mid-tier correctness issue.
- With the current ReleaseFast artifact, the 300-call
  `tests/debug/reproMarkdownTierLoop.vj` fails only when baseline and mid-tier
  are both enabled. Baseline-only and mid-tier-only controls pass. The real
  VJBlog benchmark could not start: schema provisioning hit the same
  `markdown.vj::moreSeparatorLengthAt -> std.array::at` bounds exception.
- LLDB stopped at `vj_vm_throw_value` with the `array.at` interpreter frame and
  the caller chain through `stripMoreSeparators`. A separate breakpoint at the
  baseline-child argument boundary, on the same failing optimized configuration,
  caught `std.array::at` entered from `moreSeparatorLengthAt` with raw argument
  words encoding `int(0), int(0)`. The source call requires `[patterns, index]`,
  where `patterns` is a string array. This localizes the defect to the
  mid-tier-generated call argument construction/publication boundary; current
  evidence does not yet distinguish incorrect GraphBuilder inputs from an
  emitter spill/root-window offset error.
- Do not add a tier-policy exclusion or alter Markdown source to accommodate
  this failure. The next discriminator is to compare the call node's SSA input
  identities and recovery-frame stack values against the exact root-spill
  offsets loaded by the x86-64/AArch64 call emitters, then add a focused
  regression that invokes this exact cross-module call shape with both tiers
  enabled under ReleaseFast. Re-run the equivalent HTTP A/B only after that
  ordinary product configuration passes.

### 2026-09-25 follow-up: call arguments are coupled to compact GC roots

- Source inspection now identifies a concrete invariant mismatch in both
  x86-64 and AArch64 emitters. `call_linked_value` computes the argument address
  as `root_spill_start + live_local_count + call_argument_stack_index`, which
  assumes every recovery-stack slot has a corresponding published slot.
  `publish_frame_roots`, however, is a precise-root publisher and deliberately
  emits only `NODE`, `PARENT_SLOT`, and `ENTRY_ARGUMENT` frame values from the
  stack. It omits `NULL` and virtual frame values, including
  `VIRTUAL_JSON_KEYS`; the validator accepts those values in a recovery frame.
  Any omitted value before or inside the argument window shifts the physical
  pointer away from the logical argument positions. The same packed-root
  address assumption appears in other call emitters and in direct-graph
  inlining's argument mapping.
- This proves the current representation contract is unsound for call frames;
  it does **not** yet prove that an omitted virtual/null value occurred in the
  specific ReleaseFast Markdown failure. The exact observed `[int(0), int(0)]`
  remains consistent with a shifted packed window, but must be tied to the
  failing call's recovery-frame kinds and emitted root indices before calling
  this the incident's confirmed root cause.
- Design decision for the fix: separate the positional call-argument staging
  area from the compact precise-GC-root map. The argument area must preserve
  every logical slot and materialize virtual/null values according to their
  language value; the GC map may compact roots independently. Do not patch
  individual call opcodes with offset exceptions. Add compile-time invariants
  tying each argument index to its staging slot, then regress normal and
  linked calls with null, parent/entry slots, and virtualized values under
  ReleaseFast with both tiers active. Only after these checks pass should the
  product HTTP benchmark run.
- Rebuilt the current worktree with the canonical `scripts/maintenance/vj_build.sh
  -Doptimize=ReleaseFast` path (compiler SHA-256
  `ceb20549cbb7fe7d52d62b706d34c0aacedfcf29ca08016cb5eaffa54e13f27e`) and
  reran the retained 300-call ordinary `vj run` reproduction with adjacent
  artifacts and persistent run cache disabled. Baseline+mid-tier reproduces
  `Array index out of bounds`; baseline-only and mid-tier-only both pass with
  separate run-cache roots. This reconfirms the tier-interaction correctness
  failure on a binary built from the current source. These runs are not a
  performance comparison.
- A fresh LLDB capture on that same source path stopped in
  `vj_vm_throw_value_impl`; its stack runs through interpreter dispatch for a
  linked call and nested baseline-tier invocations. Breakpoints on
  `mid_tier_call_linked_value` and
  `vj_vm_invoke_baseline_child_values_impl` did not trigger before the failure.
  This is new evidence that the compact-root/positional-window invariant is a
  proven latent contract defect, but not yet the demonstrated failing edge in
  this reproduction. At the stop, the baseline call site was a direct two-
  argument call whose recorded and cached target both resolved to
  `markdown::moreSeparatorLengthAt`; the exception occurred deeper in that
  function's nested array path. Keep the two findings separate until the
  failing baseline/mid-tier call site's actual argument slots and tier identity
  are captured.
