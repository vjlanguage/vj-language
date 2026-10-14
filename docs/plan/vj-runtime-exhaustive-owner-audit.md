# VJ Runtime Exhaustive Owner Audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Active execution contract  
**Language:** English  
**Objective:** Make `vj run app.vj` reach Node.js-class startup and server
execution performance through direct root-cause redesign.  This audit does not
accept a workaround, a narrow benchmark win, or a passing unit test as closure.

## Evidence rule

An item is complete only when all four fields are present:

1. an owning source path and implementation change;
2. a focused correctness test, including failure behavior where relevant;
3. an opt-in timing or counter measurement for the owning phase;
4. an equivalent Node.js comparison in the required benchmark matrix.

If any field is missing, the item remains **OPEN**.

## Main execution matrix

| ID | Boundary | VJ owner to audit | Required evidence | Status |
|---|---|---|---|---|
| START-001 | Launcher decision | `src/main.cpp`, run artifact selector | Source, linked, prepared, and invalid-artifact paths show exclusive decisions; valid prepared hit never parses source | PARTIAL — ReleaseFast selector matrix passes; Node startup comparison remains |
| START-002 | Startup image restore | `src/runtime/application_runner.cpp`, `src/runtime/startup_trace.cpp` | Restore enters deserialize-main without source-main; cold/warm timing split | PARTIAL — clean-process restore checker passes; cold/warm Node matrix remains |
| START-003 | Module identity | `src/module/`, bytecode serialization | Canonical module identity is identical across source, linked, prepared, and native paths | PARTIAL — compiler content/timestamp identity checker passes; cross-lane native/linked identity evidence remains |
| START-004 | Dependency invalidation | compiler/module cache owners | One changed leaf module does not re-run unrelated semantic/codegen queries | OPEN |
| START-005 | Artifact validation | startup-image and bytecode loaders | Version, ABI, compiler, source, graph, and native-code checks reject independently | PARTIAL — artifact-class, compiler/runtime identity, target identity, deleted-module fail-closed, startup-image header, and linked-manifest corruption checks pass; remaining corruption dimensions are still open |
| START-006 | Runtime initialization | `src/runtime/application_runner.cpp`, VM creation | Startup trace attributes VM, runtime, module, and listener costs separately | PARTIAL |
| FRAME-001 | Listener accept/read | `src/runtime/vj_native_net.cpp` | Accept, parse, route, and response phases have per-phase counters with no default logging | OPEN |
| FRAME-002 | Request frame | `src/runtime/vj_native_net.cpp` | Normal handler path does not materialize public `Request`/`Response` aggregates | PARTIAL |
| FRAME-003 | Route dispatch | integrated route-plan owner | Cached route/middleware classification is used without per-request scans | PARTIAL |
| FRAME-004 | Middleware transition | native and VM middleware entry points | Frame-to-VM transition count and cost are measured; managed fallback is explicit | OPEN |
| ASYNC-001 | Async invocation | `src/vm/vm_stdlib_net.cpp`, native net entry | Async handler invocation has a fixed continuation contract | OPEN |
| ASYNC-002 | Await suspension | VM continuation/frame owner | Suspension stores exact roots, slots, exception state, and resume depth | OPEN |
| ASYNC-003 | Promise settlement | `src/runtime/js_promise.cpp`, `src/runtime/vj_native_promise.cpp` | Settlement preserves HTTP response completion under real async routes; allocation and lock costs measured | PARTIAL |
| ASYNC-004 | Owner-thread resume | net poller/task scheduler | IO completion never blocks listener loop; wakeup and queue transfer are measured | OPEN |
| ASYNC-005 | Failure/deoptimization | VM runtime and native tier | Async/native failure exits to a valid baseline path without replaying suspended body | OPEN |
| JIT-001 | Baseline tier | `src/vm/`, bytecode/native entry | Baseline execution is faster than interpreter for representative handlers | OPEN |
| JIT-002 | Feedback sampling | `src/vm/runtime_feedback.cpp` | Feedback is low-overhead, thread-safe, and independently persisted | PARTIAL |
| JIT-003 | Tier-up scheduling | `src/vm/mid_tier_compiler.cpp`, native JIT | Tier-up is asynchronous and never blocks listener/request critical path | PARTIAL |
| JIT-004 | OSR/frame compatibility | VM/native frame contracts | OSR enters at a valid frame state and survives guards/side exits | OPEN |
| JIT-005 | Code identity/invalidation | native artifact and feedback cache | Native code is rejected when function, ABI, graph, or profile identity changes | OPEN |
| IO-001 | Network backend | libuv owner | Listener, readiness, read/write, and wakeup behavior is equivalent under load | PARTIAL |
| IO-002 | Blocking IO separation | runtime task/IO owner | Database and filesystem operations do not execute synchronously on listener loop | OPEN |
| IO-003 | Scheduler scalability | runtime scheduler | Concurrency 1/4/16/64 does not collapse through one shared queue or lock | OPEN |
| API-001 | Static endpoint | VJBlog and Node control | Same bytes/status/headers; cold, warm, and steady-state measurements | OPEN |
| API-002 | Async endpoint | VJBlog and Node control | Same await/response semantics and equivalent operation count | OPEN |
| API-003 | Database endpoint | VJBlog and Node control | Same SQL work, connection behavior, and response semantics | OPEN |
| API-004 | Full server matrix | benchmark harnesses | Cold startup, warm startup, static, async, database at c=1/4/16/64 | OPEN |
| OPS-001 | Reproducible profiling | benchmark scripts and trace schema | One clean process per round, proxy-free localhost requests, stale-port checks | PARTIAL |
| OPS-002 | Regression gate | CI/local checks | Performance and correctness thresholds are machine-checkable | OPEN |

## Current evidence boundary

The repository currently proves only partial closure for startup-image restore,
read-only cache behavior, cached route-plan classification, native handler
promotion, and selected async/Promise regressions. Those results are useful
inputs, not completion of this audit. In particular, the existing prepared
`/health` comparison is not sufficient because the VJ and Node controls must be
shown to perform equivalent asynchronous database work.

## START-001 investigation note — 2026-09-22

The existing artifact-selection regression was executed against the current
ReleaseFast binary. The invalidated-prepared-image source-fallback case reached
semantic analysis and then crashed with `SIGSEGV` while refreshing the cached
module graph. The output also reported an active module-cache prewarm. This is
not accepted as a selector pass: artifact invalidation, cache publication, and
foreground source execution currently have an unresolved ownership or
publication race. The ASAN binary exposed a separate assertion that the split
run-cache lane was not selected in one cache-preparation scenario, so the
selector contract needs a clean, isolated reproduction before any status can
be promoted.

An attempted isolation change that forced every compiler worker through a
read-only loader view did not remove the crash and was reverted. This rules out
the single-entry loader shortcut as the sole cause. The next required evidence
is a native stack from the changed-entry refresh path, followed by ownership
instrumentation around worker result adoption, staged-module publication, and
old-generation destruction.

The diagnostic harness now supports `VJ_KEEP_RUN_SELECTION_TMP=1`, preserving
the exact cache generation for debugger replay. A fresh ASAN/lldb replay
confirmed that the worker publishes the changed entry artifact successfully;
the failing execution reaches `mem.findSentinel` with a null sentinel-string
pointer. The first symbolized caller observed in the launcher is the ordinary
`has_suffix(source, ".vj")` check at `src/launcher_main.cpp:150`, so this is
also an argument/exec-boundary invariant to audit, not merely a compiler-worker
failure. The preserved replay must next distinguish the initial compiler
process from the runtime exec process and capture the failing invocation's
actual `argv` before changing ownership code.

The harness now also preserves `source-before-invalidated-run.vj`. A fresh
failure was preserved successfully, including the source and cache artifacts.
Replaying the exact directory under lldb did not crash: it observed
`changed=1, dirty=0`, loaded the newly published linked cache, and executed the
changed source successfully. This proves the first failing process can publish
the replacement cache generation before it faults, so the remaining defect is
likely in post-publication foreground cleanup or result ownership rather than
inability to compile the changed module. The audit remains open until the
faulting process itself is stopped and its worker/owner stack is captured.

The next optimized lldb replay produced a more specific stack: after the
changed-module worker published its artifact, `run_link_entry_from_module_cache`
entered relink and a null C string reached `std::string` construction. The
immediate unsafe error propagation was a direct assignment from
`module_loader_get_error(loader)` without a null check. That path now reports a
stable fallback error instead of dereferencing null. The same replay exposed a
second ownership defect: worker refresh can clear loader CLI-entry bookkeeping
before the second complete-link call. Relink now accepts the caller-owned entry
identity, and the foreground changed-entry test passes in ReleaseFast with one
worker: worker publication, entry relink, complete-link reuse, and VM execution
all succeed. This is progress evidence only; `START-001` remains OPEN until the
full selector matrix, ASAN run, invalidated prepared fallback, corrupt-artifact
rejection, and valid-hit no-source proof all pass from a clean fixture.

The maintained selector checker was rerun after the relink ownership fix on the
current ReleaseFast artifact. It passed linked/prepared selection,
compiler/source-fingerprint invalidation, run-cache reuse, invalid-manifest
rejection, native control, and source-fallback scenarios. The run reported
`VJ run artifact selection: PASS` after reusing 56 unchanged module artifacts
without rebuilding them. This removes the previously observed ReleaseFast
foreground crash from the current reproduction, but it does not close
`START-001`: the ASAN lane, an explicit valid-prepared-hit no-source trace, and
the required Node comparison remain outstanding.

The same selector checker was then run against a fresh Debug ASAN/UBSAN
artifact. It also reported `VJ run artifact selection: PASS` across the linked,
prepared, invalidated, corrupt-manifest, cache, source-fallback, and native
control cases. No sanitizer finding was emitted by this focused lane. This
closes the previously missing sanitizer reproduction for the current selector
fix, but `START-001` remains OPEN until the valid prepared hit is proven
source-frontend-free with an explicit trace and the equivalent Node startup
comparison is recorded.

The first current two-round ReleaseFast Node/VJ HTTP comparison was also
recorded. With 100 requests per round, VJ source reached 7,213/16,209 requests
per second at concurrency 1/4 versus Node Express at 5,420/11,583; the VJ
native route-plan lane reached 9,705/37,475. Native spawn-to-application-ready
was nevertheless 501.5 ms at concurrency 1 versus 86.1 ms for Node, while the
VJ internal listener trace was only about 6.5 ms. At concurrency 4 the native
ready time was 28.6 ms and the internal trace about 3.4 ms. This is evidence
that the c1 discrepancy is after listener publication and before the first
successful application response: the first native c1 record reached the
listener trace at about 9.7 ms but its readiness response at about 974.9 ms.
A direct three-start probe of a smaller generated native fixture reached its
external ready marker in 12–13 ms. The earlier pre-main/native-loader
hypothesis is therefore not established. The next owner is first-request
instrumentation across accept, route-plan lookup, middleware/handler entry,
Promise settlement, and response write. `START-001` remains open because this
is not yet a prepared-image Node comparison.

## Required order

The execution order is deliberately dependency-first:

1. close `START-001` through `START-006`;
2. close `FRAME-001` through `FRAME-004`;
3. close `ASYNC-001` through `ASYNC-005`;
4. close `JIT-001` through `JIT-005`;
5. close `IO-001` through `IO-003`;
6. run and close `API-001` through `API-004`;
7. promote only evidence-backed thresholds into `OPS-002`.

## START-004 focused evidence — 2026-09-23

The maintained checker
`scripts/checks/stages/check_stage12_2_leaf_dirty_closure.py` now exercises the
module-cache product directly with `--prepare-module-cache`. The checker does
not require a linked entry artifact because linked-entry publication belongs
to the separate entry-link/startup-image owner.

Against the five-module diamond fixture, the first preparation publishes all
module artifacts. After editing only `diamondLeaf.vj`, the second preparation
reports `reused=4, rebuilt=1`, and both the bytecode VM fixture and the native
fixture exit successfully. This is focused evidence that the dirty closure is
not broad recompilation.

This does not close `START-004`. The required timing/counter evidence for
semantic and code-generation query reuse, plus the equivalent Node comparison,
remain outstanding. The task therefore stays **OPEN**.

The reproduction then exposed and fixed a publication defect: module keys are
content-addressed, so an edited leaf receives a new artifact path, but
`--prepare-module-cache` was preserving the previous `entry.manifest`. The
entry graph therefore continued to point at the old leaf manifest even though
the worker had published the new artifact. Explicit module-cache preparation
now republishes the entry manifest after the module transaction; only an
implicit detached producer with a potentially partial graph may preserve the
existing complete entry generation.

The checker now also verifies that the selected leaf module manifest describes
the current source fingerprint. The rebuilt result remains `reused=4,
rebuilt=1`; its reason file records the leaf as `source-changed/rebuild` and
all four clean modules as `valid-artifact/reuse`. The checker also requires
non-zero semantic, worker, IR, and bytecode timing fields for the rebuilt
generation, then confirms VM/native execution. This is phase evidence for the
changed module, not yet proof that semantic queries for clean modules are
zero-cost; the full Node comparison remains outstanding.

## START-004 API-closure evidence — 2026-09-23

The exported-API fixture now runs through explicit module-cache preparation so
the invalidation owner is tested independently from linked-entry publication.
After changing only `apiDirtyLeaf.vj`, the result is:

```text
dirty_closure_size=5 rebuilt_modules=5 reused_modules=2 relink_result=rewritten
```

The machine-readable reason file classifies the leaf as
`exported-api-changed`, its actual reverse dependents as
`reverse-dependent-api-change`, and the unrelated stable branch as
`valid-artifact/reuse`. VM and native executions both pass. This closes the
API-closure correctness portion of `START-004`; semantic/code-generation
zero-query measurement and the Node comparison remain open.

## START-005 validation evidence — 2026-09-23

The invalidation matrix passes against the current ReleaseFast artifact:

```text
runtime-core-input dirty=5 rebuilt=5 reused=0
native-target host!=macos-x64 object identity
deleted-module returncode=1 fail-closed
```

The artifact-class checker also passes for development cache, VJBC bytecode,
VJIM startup image, and native executable. Its environment disables adjacent
artifact selection so the test exercises the cache-class owner rather than an
unrelated neighboring image. The startup-image loader now recomputes and
verifies the stored module fingerprint; the header checker passes all nine
pre-VM mutation cases. The linked-bytecode v2 manifest corruption matrix now
also passes: every mutated manifest field is rejected before VM initialization.
The mmap fast path previously discarded the checksum-specific error and
reported only `invalid bytecode artifact`; the loader now propagates the same
checksum-mismatch diagnostic as the heap fallback path. Remaining `START-005`
work is limited to any corruption dimensions not yet represented by the
focused checker, not manifest/checksum binding.

## JIT-002/JIT-003 admission evidence — 2026-09-23

The baseline-tier gate initially exposed a real admission defect in
`branchValue`: it crossed the 32-call baseline invocation threshold but had
only eight sampled baseline executions, so the old policy also required the
unrelated 1024-execution threshold and never submitted an asynchronous
mid-tier job. This conflated invocation heat with loop/backedge heat and
stranded short, repeatedly-called functions at baseline.

The VM now treats the two signals independently. A function with the baseline
invocation threshold and at least one completed baseline execution can enter
the bounded background tier-up path; loop/backedge-heavy functions retain the
separate execution threshold. The full baseline-tier acceptance gate now
passes, including branching, calls, loops, closures, deoptimization, GC
safepoints, asynchronous scheduling, and the source cold-start budget:

```text
source cold-start median ms: baseline_off=158.758, baseline_on=46.508,
main_compile_median=0.038
```

This closes one concrete feedback-admission defect but does not close the
broader `JIT-002`/`JIT-003` rows: persistence, request-handler coverage, and
listener-critical-path measurements remain required.

## Default source-run artifact admission — 2026-09-23

An isolated two-process run exposed a product-level cache selection defect. With
automatic images enabled and adjacent-artifact selection disabled, a small
importing application completed its first source run in approximately
271.20 ms, but the second run repeated parsing, semantic analysis, IR, and
bytecode generation at approximately 267.30 ms. The image producer had not
published a usable startup image, while its presence nevertheless suppressed
the portable module-cache producer.

The launcher now suppresses the module-cache producer only after a complete
entry artifact has actually been published. If automatic image publication is
not confirmed, the source run produces the authenticated module/entry cache as
the portable fallback. The same application then measured approximately
271.20 ms on the first run and 13.62 ms on the second run; the second trace
entered `bytecode-ready` directly and contained no source parse, semantic, IR,
or bytecode phases. The default cache-reuse checker and VM/native parity gate
pass after this repair.

## Current long-batch Node comparison — 2026-09-23

The current ReleaseFast source lane was rerun against the Node Express control
with the same shape workload, 1,000 requests per cell, one round, and
concurrency 1/16/64. All cells returned successfully:

```text
concurrency   Node Express       VJ source
1             10,048 req/s       14,763 req/s
16            28,327 req/s       46,836 req/s
64            26,719 req/s       46,775 req/s
```

VJ source p95 latency was 0.095/0.430/5.657 ms at c=1/16/64, while Node was
0.154/0.990/6.744 ms. VJ reached the listener in approximately 54--56 ms in
the runtime trace, but process/port readiness remained approximately 147--149
ms because the benchmark includes launcher/process setup. This supersedes the
older short-batch results that reported a VJ c=64 transport deficit; the
remaining startup work must separate process readiness from listener readiness
before changing the transport owner again.

An end-to-end default server launch was also measured with cache and image
selection enabled. The first process reached `Server listening` in 91.49 ms;
the second reached it in 41.33 ms. The second trace admitted the cached split
artifact as `bytecode-ready` and contained no source parse, semantic analysis,
IR generation, or bytecode generation. This is the product-relevant warm
`vj run` path; the 147--149 ms figures from the benchmark's explicit
cache-disabled source lane must not be presented as the default warm-start
cost.

## Cold-start owner trace — 2026-09-23

The next cold source trace for the same five-module diamond isolated the
remaining first-run cost:

```text
semantic.analysis                    12.368 ms
ir.generate                           0.648 ms
bytecode.generate                     1.295 ms
run.dependency-metadata-admission   252.680 ms
vm.create                             0.271 ms
```

The current owner opens and fully deserializes the installed standard-library
bytecode aggregate solely to register dependency type descriptors, even when
the application graph itself does not use standard-library types. This is the
dominant cold-start defect now measured; changing parser, JIT, or VM code would
not address it. The replacement must provide an authenticated metadata-only,
demand-driven descriptor artifact (or an equivalent mmap index) and must not
deserialize executable bodies on the source startup path. The aggregate
loader remains open until that replacement has correctness, ABI, and cold/warm
timing evidence.

The first complete metadata container now exists as
`stdlib-express-aggregate.vjbc.vjmd`. Its header contains a versioned `VJMD`
magic, record count, and container checksum; the generated artifact currently
contains 55 independently sized metadata/graph records. An independent parser
recomputed the checksum and consumed exactly the file length. The runtime
continues to require each record's existing metadata validator after the
container check. This closes sidecar structural integrity, but not yet the
semantic-pack-missing executable-owner split.

The first demand-driven repair is now implemented in `src/main.cpp`. The
launcher scans the authenticated semantic-ready dependency set and admits the
standard-library aggregate only when a resolved dependency is actually a
stdlib module. A five-module application diamond with no stdlib dependency
therefore avoids aggregate deserialization entirely: the same trace reports
`run.dependency-metadata-admission=0.001 ms` instead of `252.680 ms`, while
semantic analysis remains approximately 16 ms. Standard-library applications
retain the aggregate admission and still require a separate metadata-only
artifact before this owner can be considered fully closed.

## START-006 root-cause finding — 2026-09-22

The source-run path was admitting the installed standard-library aggregate
before it knew whether the entry program imported any module.  This made a
minimal arithmetic program pay for aggregate loading and initializer-closure
filtering even though no standard-library module could be observed by the
program.  The startup trace showed `vm.initialize.aggregate-filter` in the
pre-user-code path; the aggregate filter itself reported roughly 54 ms in the
representative ReleaseFast trace, and the whole source process ended at about
49 ms of internal startup time / 80 ms wall time.

The owner fix is in `src/main.cpp`: separate aggregate admission is now
demand-driven by `ast->import_count > 0`.  Builtin language operations remain
provided by the runtime ABI; imported stdlib modules still take the aggregate
path.  A rebuilt ReleaseFast binary ran the no-import control with no aggregate
or aggregate-filter event and ended at about 29 ms internal startup / 50 ms
wall time.  The imported `std.math` control still completed with
`MATH_PRNG_OK`, using the split dependency path.  This is a confirmed startup
root-cause fix, but the broader startup and frontend work remains open.

No later benchmark result may mark an earlier owner complete indirectly.

## START-003 baseline evidence - 2026-09-22

The source-loader canonicalization baseline was rerun from the current
worktree. The focused module tests covering canonical path resolution, cache
ownership, non-canonical aliases, and ready-module ordering passed. This
establishes source-loader consistency only. It does not establish that the
same identity is preserved across linked bytecode, prepared startup images,
and generated native artifacts, because those artifact formats currently carry
separate path, relative-identity, graph, and function-index representations.

The broader `zig build test -- test-unit` invocation remains non-green because
several independently assembled test executables fail to link against existing
unresolved symbols, including GC registration and deferred metadata entry
points. Those failures are recorded as an infrastructure boundary and are not
used as evidence for START-003. The next required test is a single fixture
compiled through source, linked, prepared, and native lanes, with the emitted
canonical identity and invalidation key compared byte-for-byte.

## Shutdown-source probe — 2026-09-22

The VJ HTTP fixture was run directly with `VJ_NATIVE_LIFECYCLE_TRACE=1`, a
successful `/health` request was sent, and SIGTERM was then delivered to the
same process. It returned `rc=0` and emitted
`application-return exit_code=0 shutdown=1 signal=15 active_servers=0
wait_for_active=1` with one trace PID. This proves the signal field and
application-return instrumentation work and that explicit SIGTERM is consumed
as a graceful VJ shutdown. The generated-native anomaly still needs a separate
standalone executable reproduction: it must produce the native integrated-loop
exit marker before application return.

The retained generated-native executable was then launched outside the
benchmark on port 39431 with the same integrated-native environment. Samples
at 20, 100, 200, 500, and 1000 ms showed one stable PID, the same listening
socket, and no process exit. Its trace reached listener ready and
`native.owner.loop.first-turn` without an early process-end event. This rules
out a natural native-loop exit in the runtime. The earlier benchmark result
therefore belongs to lane orchestration or readiness/child observation and
must not be used as a VJ startup measurement.

The benchmark ownership check had a second defect: its `lsof -F p` parser did
not match a PID record at the beginning of the output. After fixing that
parser and requiring the readiness socket owner to match the current child,
the smoke matrix reported matching PIDs for Node Express (`41118`), VJ source
(`41204`), and VJ native (`41287`). The corrected c=1 native readiness was
347.7 ms in this small run, not the earlier 1.1 s proxy/observation value.
This is now a valid measurement boundary, though still not a production
benchmark; full cold/warm and c=1/4/16/64 runs remain open.

The first full one-round matrix was then executed with 100 requests at
concurrency 1/4/16/64 using the corrected owner-PID check and an Xcode 26.4
SDK. Results (requests/s, application-ready ms) were:

| Lane | c=1 | c=4 | c=16 | c=64 |
|---|---:|---:|---:|---:|
| Node Express | 4,449 / 85.4 | 10,584 / 56.1 | 10,490 / 55.7 | 8,665 / 55.5 |
| VJ source | 6,623 / 82.3 | 14,858 / 80.7 | 15,172 / 80.5 | 11,864 / 80.0 |
| VJ native route-plan | 9,164 / 319.7 | 30,042 / 27.3 | 35,067 / 27.0 | 19,799 / 27.1 |
| Node raw frame | 7,263 / 55.4 | 16,975 / 55.3 | 17,243 / 55.4 | 12,781 / 55.2 |
| VJ raw-frame native | 9,510 / 344.7 | 34,058 / 27.0 | 35,309 / 26.9 | 23,651 / 27.2 |

All lanes completed successfully with matching readiness ownership. This is
not yet the required cold/warm/database matrix, but it proves the corrected
benchmark can measure the concurrency curve: VJ native is faster in steady
state and has a distinct c=1 startup penalty that remains an open product
issue.

The two-round cold/warm matrix was then completed with 100 requests per lane.
Native route-plan readiness changed from approximately 319 ms to 26 ms at c=1
and remained approximately 26--27 ms at c=4/16/64. Native route-plan
throughput was 10,133 to 10,938 req/s at c=1, 31,135 to 32,585 at c=4,
31,673 to 31,959 at c=16, and 18,821 to 19,044 at c=64. The raw native lane
showed the same startup transition, from 345 ms to 27 ms at c=1. This proves
the large c=1 penalty is a cold native process/artifact condition and is
eliminated on the next launch; it is not listener steady-state cost. The
remaining work is to make the first `vj run app.vj` launch enter the same
compiler-free prepared/native boundary without paying that cold build cost,
then repeat the matrix for static, async, and database workloads.

The executable-level audit does not support a simple "VJ binary is too large"
explanation. The retained VJ native executable is about 12 MB and links only
`libz`, `libc++`, and `libSystem`; the local Node executable is about 117 MB
and has more framework dependencies. Direct five-start probes of the VJ
native executable reached a listening socket in 19--47 ms, including with
`VJ_NATIVE_WORKERS=1`. This is materially below the 319--946 ms first-lane
benchmark values, so the remaining cold discrepancy is caused by benchmark
lane sequencing/host scheduling or a startup condition induced by the prior
source/build lane, not executable size alone. The benchmark must therefore
record spawn-to-listener independently for each lane and isolate the native
lane from build and source activity before any runtime redesign based on that
number.

The benchmark now supports `BENCHMARK_ONLY=node|source|native|node-raw|vj-raw`
to isolate lane orchestration. Native-only validation exposed a reproducible
sequence effect: when the benchmark built the native executable and immediately
spawned it, round one readiness was about 1,024 ms and round two about 89 ms.
After the benchmark finished, the same newly built executable was started
directly three times and reached listener ownership in 18.2--18.7 ms. This
proves the large first-lane value is not the native runtime's steady startup;
it is induced by the build-to-spawn handoff or the Node benchmark process. The
benchmark must report build completion, child spawn, trace main entry, and
listener-owner timestamps separately. `vj run app.vj` still needs a product
path that does not synchronously build a native executable on the user launch
critical path.

## Current selector evidence — 2026-09-22

The current ReleaseFast selector checker passed automatic linked-image
publication, compiler and source fingerprint invalidation, linked/prepared
selection, run-cache selection, invalid-manifest rejection, the native control,
and source fallback. The valid prepared path produced the application result
without re-entering the source parsing phase. This supersedes the earlier
stale crash reproduction as current evidence, but START-001 remains PARTIAL
until the explicit source-free trace is archived and the equivalent Node
startup comparison is recorded.

The HTTP benchmark launcher was then made artifact-root aware: when
`VJ_ARTIFACT_ROOT` is absent it discovers the unique executable under Zig's
target artifact tree, while `VJ_BINARY` remains an explicit override. A
10-request smoke run now completes all five lanes instead of failing before
the server starts. Its c=1 results were Node Express 890 req/s with 125 ms
application readiness, VJ source 1,753 req/s with 121 ms readiness, VJ native
route-plan 4,121 req/s with 1,005 ms readiness, Node raw-frame 2,872 req/s,
and VJ raw-frame native 4,705 req/s with 523 ms readiness. A subsequent probe
found that the readiness helper inherited an HTTP proxy and was measuring the
proxy rather than localhost; the helper now bypasses proxy configuration and
uses the direct Node HTTP client. The corrected probe still shows a native
process-lifetime anomaly: startup trace records listener and internal request
completion within roughly 100 ms, while external readiness sees repeated
connection refusal before a later response. Therefore the earlier 0.5--1.0 s
native readiness values are not valid startup measurements. The current owner
is listener lifetime/child-process observation in the native runner and
benchmark, not handler optimization; no Node comparison may use those values
until the PID and socket ownership sequence is resolved.

## Source-run lazy promotion investigation — 2026-09-22

The source-run trace initially attributed a roughly 21 ms startup delay to
repeated semantic body materialization. The owning path is the lazy bytecode
provider in `src/main.cpp`: each function request could re-enter semantic type
resolution and validation for the owning AST. The provider now batches
feedback-selected functions per source module and records the completed
semantic admission, so later functions do not repeat the same semantic pass.

The same investigation verified that the entry profile contains the qualified
`api.vj::startApiApplication` identity. The IR builder receives that identity
and marks the entry body eager; `main` remains eager by its language entry
contract. This closes the earlier false diagnosis that the entry profile was
being dropped. Dependency bodies still remain demand-driven, and their first
promotion remains measurable work. No audit status is promoted until the
change is validated by clean cold/warm startup runs and the required Node.js
matrix.

An isolated warm run with adjacent-artifact selection disabled but validated
run-cache reuse enabled selected the complete linked cache entry without source
frontend work. Its startup trace measured approximately 5.27 ms to listener
readiness and 0.24 ms for VM creation; the process wall time was approximately
44 ms because it includes host/process teardown and server lifetime handling.
This is evidence that the source-free cache path can meet the intended startup
boundary, but it is not a Node.js comparison or a cold-start result.

A deliberately cache-disabled source run on the same VJBlog entry measured
approximately 754 ms to `listener.ready`: semantic analysis was 47.7 ms,
frontend/interface-pack loading contributed roughly 32.5 ms, VM creation was
4.3 ms, and top-level route/bootstrap execution contained the remaining large
portion. The trace also showed about 39.8 ms for one lazy body and roughly
100 ms between route-registration milestones. This establishes that cold
source startup is still materially different from the 5 ms linked-cache path;
the next owner is startup-graph preparation and dependency body admission, not
the already-fixed entry identity mapping.

The first cold-run owner fix removed full reachable-graph hydration from the
targeted lazy-promotion path. A request for one source implementation now
hydrates only that owner; full graph hydration remains available to explicit
prehydrate and cache-producer lanes. On a fresh temporary cache, the same
VJBlog run changed from approximately 754 ms listener readiness and 1040 ms
wall time to approximately 356 ms listener readiness and 354 ms wall time.
The run succeeded, and the artifact-selection regression remained passing.
The remaining cold cost is therefore distributed across semantic-pack startup,
the first set of required owner promotions, and application route setup; the
removed 49-module foreground hydration is no longer the dominant owner.

## Cold listener boundary investigation — 2026-09-22

The Express implementation was audited before changing its server lifecycle.
`stdlib/express/appServer.vj::startServer` already calls the native non-blocking
`net.listen` operation, and the native worker path already uses
`dispatchRequestNative` with the integrated native route plan. Moving the
socket bind alone would therefore not remove the cold-start delay.

The remaining delay occurs before `startServer`: application construction and
route registration execute through the VM, materialize deferred functions, and
register dependency metadata before the first listener-ready event. A fresh
cache-disabled trace measured approximately 231 ms to listener readiness. The
trace included repeated `lazy-bytecode.materialize` and
`vm.load.metadata.registry` events while the application was building its route
table. After readiness, deferred publication and additional body materializing
continued for approximately 150 ms.

The repository already contains `NativeIntegratedRoutePlan`, exact-route
classification, fixed-frame handler entry, and generation checks in
`src/runtime/vj_native_net.cpp`. The missing owner is persistence and early
admission: the route plan is currently built from the fully executed `App`
object after route registration, rather than being restored as an authenticated
artifact section before top-level route registration runs.

The authoritative design for this boundary is
`docs/design/vj-route-startup-artifact-contract-2026-09-21.md`. It already
defines the payload, restore phases, invalidation rules, and the important
ownership correction that the artifact must not duplicate the restored VJ
`App`/`Router` graph. The execution queue below is therefore implementation
work against that contract, not a second design proposal.

The next implementation boundary is therefore:

1. Implement the authenticated serialized route-plan section defined by the
   design contract in the bytecode/image format, including source/graph/compiler
   identity and handler identities.
2. Emit the section from the compiler/linker after route-plan-relevant calls are
   known, without serializing live VM pointers or public Request/Response data.
3. Restore the section before top-level application execution and reject it on
   any identity, ABI, route-generation, or handler-signature mismatch.
4. Let the native listener use the restored immutable plan immediately; resolve
   only the selected handler body on first request.
5. Preserve the existing VM route-registration path as the authoritative
   rebuild path when no valid plan exists, then publish a new plan atomically.

This is an implementation task, not a benchmark-only optimization. The route
plan artifact must have focused corruption, identity-mismatch, and handler
invalidation tests before any startup result is promoted.

The repository does contain a partial route-artifact implementation:
`include/vj/route_artifact.hpp` defines the versioned relocatable header and
route records, while `src/runtime/route_artifact.cpp` implements CRC-protected
file write/read, target and ABI checks, and graph-fingerprint admission. The
implementation is not yet connected to `NativeIntegratedRoutePlan`: no owner
exports the live plan into these records, no startup path reads the artifact,
and no process-local plan is rebuilt from the records. The route artifact task
therefore remains OPEN, but its current state is PARTIAL rather than
documentation-only.

The production hook is now exercised in the integrated linked lane. With
`VJ_NATIVE_INTEGRATED=1`, `VJ_ROUTE_ARTIFACT_WRITE`, and an explicit target, a
ReleaseFast VJBlog run wrote a 3816-byte artifact. The first 16 bytes decode to
the expected little-endian `VJRA` magic, version 1, and 88-byte header. This
proves the live `NativeIntegratedRoutePlan` can export records through the
existing authenticated writer. The native executable lane is a separate AOT
owner and does not exercise this VM integrated-plan hook.

The restore/admission foundation is now connected. `src/runtime/vj_native_net.cpp`
exports the live plan when `VJ_ROUTE_ARTIFACT_WRITE` is set, and the same
integrated listener can authenticate, decode, and compare a saved plan when
`VJ_ROUTE_ARTIFACT_READ` is set. The comparison covers route order, method,
path, base URL, stable handler identity, and registration index; a target,
ABI, fingerprint, checksum, or route mismatch rejects integrated admission
instead of silently using stale bindings. The fingerprint layout was also
fixed to a deterministic 8-byte route hash plus 8-byte metadata generation;
the earlier implementation attempted to write beyond the 16-byte fingerprint
field. This is restore correctness evidence, not yet a cold-start speed claim:
the current reader runs after the live plan has been built, so the next owner
task is to move authenticated route-record admission before top-level route
registration and bind records to restored VM identities.

ReleaseFast verification on 2026-09-22 rebuilt the VJBlog native artifact and
ran the startup check twice: once with `VJ_ROUTE_ARTIFACT_WRITE` and once with
`VJ_ROUTE_ARTIFACT_READ` pointing at the generated artifact. Both runs reached
HTTP readiness, stayed compiler-free, and exited gracefully. The route decoder
and admission path compile cleanly and `git diff --check` passes.

## Prepared route-plan ownership boundary - 2026-09-22

The current code inspection identifies why the admission reader cannot yet
remove cold-start route work. `__vj_prepare` constructs the application graph
inside the isolated preparation VM (`vjblog/api.vj` assigns
`startupApplication`), but the native route-plan owner is created later in the
live listener entry in `vj_native_net.cpp`. The prepared image therefore stores
the VJ object graph but not a native plan, and the restore runner has no API that
can bind route records to the restored VM before `__vj_deserialize_main`.

The next implementation slice is consequently fixed: expose a preparation-VM
route export that writes only relocatable route identities, carry that artifact
or its authenticated payload as prepared-image metadata, and add a restore-time
binding step that resolves each saved handler identity against the current VM
and builds the process-local `NativeIntegratedRoutePlan` before deserialize-main
opens the listener. The live listener must reject the plan on identity,
generation, or middleware mismatch and fall back to the canonical owner. Until
that binding step exists, route-artifact work is correctness groundwork and
must not be counted as a startup-speed win.

## Prepared route-plan backend registration - 2026-09-22

The restore probe initially reported `host_backend=0` because the VM host
published the `NativeNetHostBackend` only from the first `net.listen` call.
That ordering made a pre-listener route-plan restore impossible. The network
backend ABI is now version 10 and carries an explicit C-ABI
`install_host_backend(VjVM*)` entry. The VM network loader invokes that entry
during backend registration, before any listener call; no cross-library C++
symbol is required. The existing listener installation remains idempotent.

ReleaseFast verification used a freshly prepared VJBlog image with the
canonical state global and a migrated SQLite root. The runtime emitted:

```text
[VJ_ROUTE_PLAN] prepared_plan_cached vm=...
Server listening at http://0.0.0.0:3119
[VJ_ROUTE_PLAN] prepared_plan_consumed vm=...
```

This proves the prepared restore owner now builds the process-local plan before
`deserialize-main` opens the listener and the listener consumes that plan
instead of rebuilding it. The run also reached the real listener boundary;
the next measurement task is to compare this path against the same prepared
image with route-plan preparation disabled, separating route-plan construction
from readiness and database validation costs.

## Linked artifact admission fix - 2026-09-22

The linked application runner previously loaded deployment artifacts through
`bc_read_file`, even though the artifact boundary already had a checksum-
authenticated admission path. That forced deserialization to run the full
metadata validator for every call-type graph. On the VJBlog linked artifact,
`vm.load.module.call-type-graphs` measured 45.921 ms and listener-ready
measured 125.846 ms in the same run.

`src/runtime/application_runner.cpp` now uses `bc_read_file_verified` for the
non-startup-image linked-artifact path. This preserves fail-closed checksum
validation while allowing the deserializer to use its authenticated borrowed
mapping path and its boundary-only graph checks. This is a root-cause fix for
repeated validation, not a timing workaround.

ReleaseFast verification on 2026-09-22:

| Lane | Concurrency | Ready ms | Throughput req/s | p50 ms | HTTP 200 |
| --- | ---: | ---: | ---: | ---: | ---: |
| VJ linked | 1 | 42.076 | 3032.37 | 0.264 | 30/30 |
| VJ linked | 4 | 36.452 | 5115.60 | 0.590 | 30/30 |
| VJ linked | 16 | 39.355 | 4564.76 | 2.878 | 30/30 |
| VJ linked | 64 | 38.690 | 4102.94 | 5.032 | 30/30 |

The trace now reports `vm.load.module.call-type-graphs=0.142 ms`,
`artifact.load=6.918 ms`, and `listener.ready=18.738 ms` for the first
concurrency run. The comparable Node lane in the same benchmark reported
42.379 ms at concurrency 1 and 37.759 ms at concurrency 64 in this sample.
The linked startup admission item is therefore CLOSED for this root cause;
the remaining startup work is the source cold path and the route-plan
artifact/snapshot work, which are separate OPEN owners.

## Source cold aggregate ownership fix - 2026-09-22

A fresh `source` lane with `VJ_RUN_CACHE=0` exposed a second independent
owner. The source entry was relinking the installed aggregate into the entry
module even though the process had no reusable cache artifact. The trace
reported `module.aggregate.entry-link=1470.853 ms` and then failed startup
image publication with `Duplicate canonical function identity`.

The source cache-off path now admits the installed aggregate as a separate
runtime dependency. It does not merge two executable owners of the same
canonical functions. This preserves the VM's module identity boundary and
removes the redundant link from the cold listener path.

ReleaseFast source verification on 2026-09-22, one `/health` request:

| Lane | Ready ms | HTTP 200 | Aggregate admission | Result |
| --- | ---: | ---: | --- | --- |
| Before fix | 1805.098 | 1/1 | 1470.853 ms entry link | publication identity collision |
| After fix | 351.739 | 1/1 | separate dependency | successful startup |

The after-fix trace reports `module.aggregate.separate-admit` at 208.157 ms,
`vm.create` at 208.752 ms, and `listener.ready` at 317.356 ms. The remaining
source cold cost is now the authenticated source-implementation hydration and
the first application route/bootstrap execution; the duplicate aggregate link
is no longer on that path.

The historical trace encoded the aggregate-filter event's duration field as a
discarded-initializer count, so its earlier `20 ms` interpretation was not a
valid timing measurement. The trace owner has now been corrected to report
actual elapsed time and a separate `.count` event. New evidence below must use
the corrected field.

## Default lazy route-registration probe - 2026-09-22

The benchmark source lane intentionally forces eager bytecode, so a direct
default-policy probe was also run with `VJ_RUN_LAZY_BYTECODE` unset,
`VJ_RUN_CACHE=0`, and no adjacent artifact. The default lazy path reached
`vm.create` at 80.803 ms and `listener.ready` at 232.308 ms. Its profile showed
that route registration promoted approximately fifty distinct source-owned
modules one owner at a time.

An explicit `VJ_RUN_PREHYDRATE_APPLICATION=1` control was then run against the
same entry. It moved source hydration before VM execution but made readiness
worse: `vm.create=193.112 ms` and `listener.ready=282.998 ms`. This rejects
whole-graph foreground hydration as the next optimization. The remaining gap
is structural: route registration needs an authenticated persisted execution
index or startup snapshot so it can restore handler identities without asking
the source compiler to promote every route owner.

This is now the active implementation boundary. The artifact must persist
route identity, canonical source/function owner, handler mode, middleware
identity, request/response shape identity, and the relevant compiler/runtime
ABI fingerprints. It must not persist VM pointers, closures, sockets, task
state, or Request/Response objects. Acceptance requires a fresh process to
reach listener readiness without the repeated source-owner promotion sequence,
while preserving canonical VM route registration as the invalid-artifact
rebuild path.

## Readiness-probe correlation correction - 2026-09-22

The preserved native c1 probe correlated the runtime first-request events:
dispatch begin, response commit, handler return, and first complete all
occurred at roughly 3.2–3.3 ms, with 21/21 route-plan hits, zero managed
materializations, and zero managed handler calls. The parent benchmark's first
successful `/health` response was reported at about 853.7 ms. This is an
observation-boundary mismatch, not proof of an 853 ms VJ handler. The benchmark
now records request-attempt and failed-attempt counts and can preserve the
generated native build root for correlation. The next required evidence is a
single request identity joined across client response, runtime commit/write,
and first-complete timestamps.

The owner timeline probe adds a stronger boundary result. In one current
native c1 run, `native.listener.bound` was 9.87 ms, the owner loop's first turn
was 10.20 ms, request dispatch was 19.42 ms, response commit was 19.62 ms,
handler return was 19.71 ms, and first complete was 19.75 ms. The parent
benchmark nevertheless observed the first successful response at 399.7 ms
after 15 `ECONNREFUSED` attempts. This proves the VJ execution path completed
well before the client-side readiness result. The remaining investigation must
join the actual socket endpoint and connection-attempt timeline; it must not
credit the 380 ms difference to compilation, route dispatch, or handler code.

## Client-probe isolation - 2026-09-22

A same-process control was run against the preserved native executable while
recording the child PID, listening socket, and external probes. `lsof` showed
the expected child owning the listening socket; repeated IPv4 `curl` requests
completed in 12--16 ms and an independent Node TCP connect completed in about
0.9 ms. This rules out a kernel listen delay and a general VJ accept delay.

The benchmark readiness path therefore no longer uses a separate bare TCP
probe or the Node `http.Agent` as its startup oracle. Readiness is defined by a
successful IPv4 `curl` response containing the expected body; the Node agent
is reserved for the measured load phase. The report keeps runtime listener and
owner-loop trace timestamps as separate evidence. A direct child-spawn control
using the same native executable and the same curl command completed in about
23 ms, while the full multi-lane harness still showed an inflated native
readiness value. That remaining discrepancy belongs to the sequential harness
or its environment and is not yet admissible as a VJ startup result.

Until the full harness is corrected, no claim about the native cold-start gap
will use its inflated readiness field. The next acceptance step is a fresh
single-lane harness run with a unique port and a request identity joined across
child spawn, curl response, runtime commit, and owner PID.

## Bounded owner-poll experiment - 2026-09-22

A root-cause experiment replaced the indefinite `UV_RUN_ONCE` in the HTTP
facade with a one-millisecond bounded poll. It did not remove the multi-lane
first-request delay: the native readiness result remained about 381 ms, while
the direct single-child control remained about 20 ms. It also reduced the
native raw-frame throughput in that run. The experiment was reverted. This
rejects a simple timeout-boundary explanation; the next investigation must
trace the libuv handle that wakes the shared loop and the exact connection that
produces each pending request, rather than adding a shorter polling interval.

## Source top-level trace boundary correction - 2026-09-22

The earlier interpretation of `vm.top-level.run` as a startup owner was
incorrect. In the source server lane this function contains the long-running
service loop and is only closed when the benchmark terminates the child. Its
late timestamp therefore includes request processing and shutdown, not merely
pre-listener application bootstrap. The trace must use `listener.ready` and
the first externally correlated response as startup boundaries; `vm.top-level.run`
must not be used to claim a source cold-start regression.

The trace still proves that lazy framework bodies are materialized during
request handling, but that is a separate steady-state/tier-up concern. The
startup-image task remains focused on the actual pre-listener phases and on a
request identity joined to runtime transport events.

## Repeated single-process cold-start control - 2026-09-22

Three independent source and Node processes were started on unique ports with
the same IPv4 curl probe. Node completed in 124.2--126.1 ms; VJ completed in
123.5--125.4 ms. VJ's internal listener trace was 37.0--41.1 ms and its first
complete request trace was 106.3--107.0 ms. This repeated control does not
show a meaningful source cold-start gap against the Node control. The earlier
multi-lane 300--900 ms readings remain invalid for startup comparison until
their connection-state discrepancy is explained.

## ReleaseFast concurrency control - 2026-09-22

A one-round ReleaseFast run with 100 requests per lane produced the following
steady-state results. The source and native lanes use the same workload and
keep-alive client; the native route-plan lane is reported separately because
it is an explicit specialization.

| Concurrency | Node Express req/s | VJ source req/s | VJ native route-plan req/s |
| ---: | ---: | ---: | ---: |
| 1 | 3,753 | 6,353 | 8,546 |
| 4 | 9,963 | 14,415 | 31,321 |
| 16 | 10,231 | 17,124 | 35,283 |
| 64 | 8,257 | 12,823 | 27,716 |

VJ source p95 latency was 0.17, 1.63, 3.90, and 7.05 ms for those four
levels, versus Node's 0.39, 1.25, 7.90, and 11.06 ms. The native route-plan
lane remained below 2.9 ms p95 at concurrency 64. The native c1 readiness
field was again inflated by the multi-lane harness (534 ms) while its runtime
listener trace was 9.95 ms; it is excluded from startup conclusions but does
not affect the completed load window. This matrix is performance evidence,
not final acceptance: database, async, warm-start, and repeated rounds remain
open.

## VJBlog application workload control - 2026-09-22

The real VJBlog source workload was run against the Node-equivalent server with
`/health`, `/api/posts`, and `/api/metadata`. The Node control reached readiness
in 37.9 ms and sustained 1,994 req/s for the five-request smoke load. The VJ
source lane reached readiness in 328.1 ms and sustained 94 req/s. All VJ
responses were HTTP 200, but the source trace attributes about 156 ms to
hydrating 50 source-owned implementation modules and the application still
publishes deferred startup-image work. This is a genuine application workload
gap, unlike the earlier synthetic multi-lane readiness anomaly.

The attempted warm source-cache control also exposed a correctness defect: the
installed split image was selected but had no resolvable entry artifact while
the aggregate artifact existed. The process failed closed before serving. This
keeps the warm-cache path open and makes split-image selection/entry ownership a
blocking implementation task before warm performance can be claimed.

## Split-image entry ownership fix - 2026-09-22

The warm failure was rooted in `src/main.cpp`: an installed semantic-pack
loader does not necessarily carry the application CLI entry in
`pack_loader->cli_entry_path`. The split-image publisher treated that null
pack-local field as proof that the entry artifact was missing, even though the
current run's `filename` was the authoritative application entry. The owner
now falls back to that current entry path when resolving the module-cache
record; it does not synthesize an alias or bypass artifact validation.

ReleaseFast VJBlog verification after the fix, two processes using one cache:

| Round | Cache mode | Ready ms | Throughput | Status |
| ---: | --- | ---: | ---: | --- |
| 1 | cold-cache | 2,132.2 | 1,871 req/s | 5/5 HTTP 200 |
| 2 | warm-cache | 59.0 | 2,127 req/s | 5/5 HTTP 200 |

The warm split image now restores successfully instead of failing before the
listener. This closes the previously observed entry-ownership correctness bug;
full multi-round and database acceptance remains open.

## Warm VJBlog concurrency matrix - 2026-09-22

The repaired split-image path was exercised for two rounds with 30 requests at
each concurrency and compared with the Node-equivalent VJBlog server. Every
lane returned 30/30 HTTP 200 responses and shut down gracefully.

| Concurrency | VJ warm req/s | Node-equivalent req/s | VJ p95 ms | Node p95 ms | VJ ready ms | Node ready ms |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 3,899 | 4,314 | 0.48 | 0.38 | 60.2 | 40.0 |
| 4 | 5,556 | 6,818 | 1.50 | 1.32 | 59.6 | 40.0 |
| 16 | 5,032 | 5,911 | 5.46 | 4.71 | 60.5 | 39.9 |
| 64 | 4,452 | 5,059 | 6.37 | 5.44 | 59.3 | 40.6 |

Warm VJBlog is now within roughly 10--15% of the Node control for this
database-backed workload, with a stable approximately 20 ms readiness gap.
The remaining gap is no longer artifact failure or source hydration; it is the
warm launcher/restore and application database bootstrap boundary. Database
operation-count parity and async endpoint coverage remain open.

## Bounded multi-request startup profile - 2026-09-22

The runtime research review identified that a first-request profile is not
representative for a multi-route server, while an unbounded profile would
pollute the request hot path. The startup profile hook now consumes a bounded
`startup.request.complete` event window and closes after four completed
requests. VM and integrated-native listener paths publish the same event; the
existing first-request event remains a diagnostic boundary.

ReleaseFast VJBlog verification with `/health`, `/api/posts`, and
`/api/metadata` produced 120 authenticated function identities after the
fourth completed request, including request/query and database helper bodies.
The warm process restored and returned 5/5 HTTP 200 responses. The source-cache
cold process showed a child `SIGSEGV` during shutdown, but the same fault was
reproduced with `VJ_HTTP_PROFILE` disabled and with one, three, and four
requests. Therefore it is not evidence against the bounded profile change;
it is an existing source-cache cold publication/teardown defect that remains
open separately. The profile-only cold control without source-cache
publication exited normally.

The bounded window is an implementation step, not a completed startup claim.
The next owner task is to make profile publication and split-image teardown
failure-atomic, then repeat the two-round warm matrix and compare lazy
materialization counts rather than only readiness and throughput.

## Cold-cache crash-owner hardening - 2026-09-22

Crash reports were inspected instead of treating the benchmark signal as an
opaque harness failure. Historical native reports identified two unsafe
boundaries: native HTTP frame string boxing and module-cache relink string
inputs. The runtime now clamps a null borrowed text slice to zero length before
native string allocation, and the relink path rejects incomplete module-cache
records before `access`, bytecode loading, or linker admission.

ReleaseFast cold source-cache verification still reproduces a child `SIGSEGV`
after one successful HTTP 200 response, so these guards are safety hardening,
not proof that the cold publication/teardown owner is fixed. The remaining
investigation must capture a current crash report or an in-process backtrace
for the exact foreground/ detached-prewarm process and then repair its
lifetime owner directly.

An attempted bounded owner-queue drain after integrated server stop was
reverted: in an isolated cold-cache run it changed the failure from `SIGSEGV`
to `SIGBUS` and still produced no `response.delete` or `response.recycle`
event. This falsifies a simple post-stop drain as the fix and points instead
to the response-lifetime pool's thread-affinity and ownership contract. No
teardown performance result is accepted until that contract is redesigned.

The first registry-backed isolated run now records two response lifetimes
created and still active immediately after `server.stop` (`active=2`), with no
delete/recycle event before the process fault. This is the first direct
shutdown-state evidence, and it confirms that the registry is observing the
same ownership leak rather than merely adding diagnostic noise. The next
implementation must transfer or cancel those two lifetimes before VM
destruction; a post-stop queue drain without ownership transfer is
insufficient.

## Warm async/database profile - 2026-09-22

An instrumented warm VJBlog round confirmed that database work is already
running off the listener owner: representative `db_query_url` worker time was
0.001--0.010 ms and owner resume time was 0.010--0.168 ms; `db_i64_pair` had
0.001--0.075 ms worker time and 0.018--0.062 ms owner-after time. The native
execution profile recorded 12 bounded transport polls, 6 completed writes,
and no managed handler calls. The warm five-request run sustained about 2,196
req/s. Remaining first-use lazy materialization was limited to request/query
and DB result helpers, so the next optimization should not move database work
again; it should persist or batch the small first-use handler/helper set.

## Direct source-run execution trace - 2026-09-22

An LLDB-assisted direct `vj run vjblog/api.vj` launch removed the benchmark
harness from the startup observation. The process served `/health`, but the
runtime trace showed source-owned hydration and lazy compilation after the
startup image had already been selected. Examples included `config/app.vj`,
`config/apiRoutes.vj`, `src/api/routes.vj`,
`src/public/processes/publicRouteSupport.vj`,
`src/public/processes/readApiRouteSupport.vj`, and `src/api/handlers.vj`.
Each path emitted `source_hydration_load`, `source_hydration_publish`,
`lazy_module_loaded`, and semantic/IR/bytecode materialization events.

This is direct evidence that the current `vj run app.vj` path is not a true
source-free startup path. It may select a startup image for the entry module,
but the image still permits runtime source re-entry for dependency bodies and
handler functions. That is a structural difference from the intended Node-like
launch contract, not merely a JIT throughput gap.

The trace also showed native calls reaching
`interpreter.native.return.value`, `interpreter.native.leave`, and
`interpreter.native.stack-restored` before termination. The previous shutdown
fault therefore remains after native-call stack restore; the LLDB child lost
its connection on termination before a usable backtrace was emitted. A real
in-process crash handler or an LLDB launch with an externally controlled stop
must be added before claiming that owner is known.

### Required architectural correction

The startup image contract must become transitive. Restoring an image must
either contain every reachable module interface, implementation body, and
startup initializer needed by the selected entry, or fail before entering user
code with an explicit missing-body diagnostic. It must not silently fall back to
source hydration during `run`.

The implementation order is:

1. Build an image-closure manifest from the entry module and its reachable
   startup/handler graph.
2. Serialize required semantic, IR, bytecode, and baseline metadata into the
   image with per-body content identities.
3. Make image restore reject incomplete closures in production mode; retain a
   separately named development rebuild command for cache generation.
4. Add a runtime counter asserting zero `source_hydration_load` and zero lazy
   compiler invocations for a restored image.
5. Only after that invariant passes, optimize Tier0/JIT and compare Node.

## Source-free execution gate implementation - 2026-09-22

The loader now has an explicit `require_source_free_execution` contract. The
flag is propagated to read-only loader views and compiler-loader clones. The
lazy provider rejects a missing mapped body instead of reopening retained IR or
source compilation, and the application implementation-preparation path emits
`source_hydration_rejected` when the contract is violated.

The gate is enabled with `VJ_RUN_REQUIRE_SOURCE_FREE=1` while the image closure
is being completed. A ReleaseFast smoke run against `vjblog/api.vj` failed at
the first missing entry body with:

`[VJ_HTTP_PROFILE] source_hydration_rejected source_free=1 module=.../vjblog/api.vj function=main`

This is an intentional diagnostic failure, not a workaround or a fallback. It
proves that the current cold source path does not satisfy a source-free image
contract and gives the exact first missing owner. The switch must remain off for
cold source compilation until the image producer stores the transitive entry
closure; it must become the default for validated warm image restore.

The gate was also exercised through the benchmark's prepared-image setup. It
rejected the schema-migration source entry at its first lazy initializer
(`__vj_init`, function index 0) before the prepared VJBlog server was started.
This confirms that the contract is enforced below the HTTP harness and applies
to every source entry, not only the main API process. The next producer change
must therefore include migration/startup initializers as well as request
handlers in the image closure.

## Prepared-image source-free acceptance - 2026-09-22

After provisioning the isolated VJBlog schema without the gate, a complete
`prepared-startup-image` was generated with the application initializer and
state selectors. The image was then launched with
`VJ_RUN_REQUIRE_SOURCE_FREE=1` and no run cache or adjacent artifact. It
reached:

`Server listening at http://0.0.0.0:3421`

within the bounded smoke window and emitted no
`source_hydration_rejected`, `Source-free`, or runtime-error diagnostic. The
command was terminated only by the five-second observation timeout because it
is a long-lived server. This proves the prepared image can currently satisfy
the source-free contract for the VJBlog startup selection; the ordinary
`vj run app.vj` producer/restore path still needs to publish and select the same
complete closure by default.

An ordinary-run two-stage acceptance then used the same isolated runtime and
the benchmark's actual dependency-cache directory. The first source run
published the cache, served one HTTP 200, and still ended with the known cold
teardown `SIGSEGV`. The second command was launched as
`VJ_RUN_REQUIRE_SOURCE_FREE=1 vj run vjblog/api.vj` with that cache selected.
It emitted `Cache hit (.../entry.manifest)` and reached
`Server listening at http://0.0.0.0:3341` without source-free rejection or
lazy bytecode compilation failure. The five-second observation ended the
long-lived server with timeout status `124`; this is not a server failure.

This is the first direct proof that the ordinary cached `vj run` path, not only
an explicitly built prepared image, can restore without source re-entry. The
remaining work is to eliminate the first-run teardown fault and measure the
restored path against Node across the full matrix.

## Cold teardown crash owner and fix - 2026-09-22

An opt-in in-process crash tracer produced a native backtrace for the previous
cold-run failure. The fault was not in response lifetime finalization. The
foreground VM was entering
`run_materialize_all_lazy_bodies_for_startup_image`, then semantic type
resolution, then `module_loader_load` after the long-lived server had already
completed its shutdown path. The failing operation accessed the loader's
resolution cache while completing deferred image publication.

The root cause was ownership inversion: foreground execution was responsible
for a post-run image publication transaction that mutates retained semantic/IR
state after native server teardown. The direct source execution calls now leave
that transaction to the detached module/entry prewarm owner. The foreground
VM no longer performs post-run deferred-body materialization.

ReleaseFast cold-source verification after the change returned one HTTP 200 and
exited with code 0, with no crash signal. The crash trace environment remained
enabled for this verification and emitted no `[VJ_CRASH]` record. This closes
the known cold teardown crash owner; full multi-round startup/image publication
and Node matrix verification remain open.

## Post-fix full HTTP matrix - 2026-09-22

The cold teardown fix was followed by a two-round VJBlog source/cache matrix
with 30 requests at concurrency 1, 4, 16, and 64. Every round returned 30/30
HTTP 200 responses, exited with code 0, and reported no signal.

| Concurrency | VJ cold/warm ready ms | VJ cold/warm req/s | VJ cold/warm p95 ms |
|---:|---:|---:|---:|
| 1 | 2,159 / 63 | 2,915 / 3,050 | 0.816 / 0.837 |
| 4 | 60 / 59 | 4,378 / 4,714 | 1.910 / 1.895 |
| 16 | 62 / 58 | 4,184 / 4,403 | 6.522 / 6.262 |
| 64 | 57 / 58 | 3,848 / 4,288 | 7.438 / 6.481 |

The Node-equivalent control also returned 30/30 HTTP 200 responses and exited
cleanly. Its two-round ranges were 39--49 ms ready, 3,559--4,310 req/s at c1,
6,665--7,043 at c4, 5,258--5,582 at c16, and 5,170--5,471 at c64. VJ is now
within the same order of magnitude and has no teardown signal, but remains
slower in warm readiness and throughput at c4/c16/c64. This is a valid
post-fix baseline, not a completion claim; the next optimization owner is the
remaining runtime dispatch/DB path gap rather than crash recovery.
# Continuation-tier audit evidence - 2026-09-22

The async continuation path is not missing entirely. A fresh one-lane
`/api/posts` trace showed that the real VJBlog handler and its database helper
publish `continuation_mid_tier_compiled` events, while ordinary
`mid_tier_rejected` events carry the explicit reason
`continuation_owned_activation`. The same trace also published ordinary
`mid_tier_compiled_async` events for `handlePostsListAsync` after the
continuation-specific body was available. This confirms that the ordinary-tier
rejection is an ownership split, not proof that the async handler is permanently
stuck in the interpreter.

The continuous-tier gate itself had two evidence defects. It did not enable
`BENCHMARK_TIER_TRACE=1`, and it only recognized the historical
`handlePostsListAsync$asyncBody` name while the current trace uses
`handlePostsListAsync`. Both defects were fixed in
`scripts/checks/product/vjblog/check_vjblog_continuous_mid_tier_region.sh`.
With tracing enabled, the 120-request diagnostic lane reached a client timeout
at request 32. This is not accepted as a performance result: trace overhead or
an async/DB fairness problem must be isolated before the gate can claim a
stable 120-request run. The successful smaller trace did return 120/120 HTTP
200 responses and proved handler plus continuation publication, but it is
not a replacement for the required no-instrumentation throughput benchmark.

Next owner actions are therefore concrete:

1. Keep the trace gate for compilation/continuation proof, but separate it from
   the high-volume latency lane.
2. Add a bounded continuation trace counter and publication timestamp so the
   runtime can prove reuse without serializing every event to JSON.
3. Re-run the no-trace 120-request lane and compare it with the trace lane to
   quantify instrumentation cost and determine whether request 32 is a real
   scheduler/DB stall or only trace backpressure.
4. Do not remove the ordinary continuation rejection: it protects distinct
   frame ownership. Change it only if the continuation entry and deoptimization
   contract are unified at the owner implementation.

The follow-up gate now accepts both ordinary and continuation compilation
events and records the selected tier. Its current failure is still retained as
an open finding because the isolated shell gate did not observe a matching
handler event in one fresh run, even though a direct retained-trace run did
observe `continuation_mid_tier_compiled` for `handlePostsListAsync`. This
disagreement means the benchmark result transport or trace-file discovery is
not yet deterministic; it must be fixed before the tier-up claim is promoted.

## Continuation admission diagnosis - 2026-09-22

A retained-trace run with the current ReleaseFast artifact recorded 126
`resume_dispatch` events for `handlePostsListAsync` but no continuation compile
event. The continuation admission code previously emitted no event when it
decided not to enqueue a promotion, so this was indistinguishable from a
missing resume path. The owner now emits `continuation_not_scheduled` with a
reason such as `continuation_frame_missing`, `parked_stack_depth_invalid`,
`continuation_feedback_insufficient`, or `continuation_code_already_current`.
This is diagnostic instrumentation only; it does not relax admission or claim
an optimization. The next run must use these reasons to fix the first failing
owner condition directly.

## Prepared artifact startup comparison - 2026-09-22

The prepared startup-image lane was rerun with the current ReleaseFast runtime,
50 `/health` requests, and concurrency 1/4. It returned HTTP 200 for every
request and exited without a signal. Readiness was 38.1 ms and 34.2 ms at c1,
and 39.3 ms and 39.0 ms at c4; throughput was 2,643.7/3,267.0 req/s at c1
and 4,714.8/4,659.5 req/s at c4. The comparable source lane previously needed
about 2.2 s on its first cold process and about 58--62 ms after cache warm-up.

This proves that the serialized artifact boundary removes most startup work. It
does not yet prove that the default `vj run app.vj` path reaches the same
validated artifact directly. The remaining design task is to promote the
prepared-image admission decision into the ordinary launcher without treating
an invalid or stale image as valid, and to retain source compilation only as
the explicit invalidation fallback.

## Real VJBlog default launcher verification - 2026-09-22

The repository's real `vjblog/api.vj` was then launched with the adjacent
prepared image and an isolated free port. `/health` returned the expected
SQLite/database readiness payload. The trace contained prepared-image mmap,
header, checksum, deserialize, and `listener.ready` at 9.3 ms, with no source
parse or semantic-analysis phase. With adjacent artifacts, run-cache, and
auto-image disabled, the same source command reached `/health` in 313.7 ms;
the prepared default path reached it in 41.6 ms. This confirms the prepared
startup contract on the real 55-module VJBlog graph, not only the small fixture.
The remaining gap is automatic image publication/refresh after source changes,
not prepared-image loading itself.

## START-003 artifact identity evidence - 2026-09-22

The current VJBlog artifacts expose why an explicit identity contract is still
required. `api.vjimg.manifest` records a source hash, graph hash, and compiler
identity, while a retained linked-image manifest records only a source hash
and compiler identity. Runtime bytecode also carries `metadata_identity`,
while the feedback cache derives a code identity from bytecode contents and
function records. These values should not necessarily be identical: mature
runtimes deliberately separate source/dependency identity, serialized-artifact
identity, runtime metadata identity, and executable-code/profile identity.

START-003 is therefore a contract gap, not a request to collapse every hash
into one value. It remains open until one fixture proves that each layer has a
named owner, an explicit input set, and correct cross-layer invalidation across
source, linked, prepared, and native lanes. A source edit must invalidate the
source/dependency layer; an ABI or compiler change must invalidate the artifact
layer; a code/profile change must invalidate native feedback without requiring
unrelated source recompilation.

## Prepared database workload comparison - 2026-09-22

The VJBlog baseline harness was run against the prepared image and the
Node-equivalent control with the same `/health`, `/api/posts`, and
`/api/metadata` workload, 10 requests per concurrency, and concurrency 1/4.
All responses were HTTP 200. Prepared VJ reached readiness in 45.1 ms at c=1
and 36.7 ms at c=4, with 2,027.5 and 2,981.8 requests/s respectively. The
Node-equivalent control reached readiness in 40.7 ms and 36.9 ms, with 2,252.7
and 4,129.9 requests/s. This confirms that prepared startup is now close to the
Node control, while the remaining c=4 gap is in request execution and the
async/database path rather than source parsing or image restore.

The current VM source inspection narrows the async gap further. VJ already has
`vm_task_try_mid_tier_continuation`, which can execute a compiled continuation
after an await resume. That facility is not the same as a fast first-entry
contract: the initial request still enters through the async wrapper and the
general callable/continuation protocol before the first suspension. Therefore
the existence of continuation machine code must not be counted as closure for
ASYNC-001 or FRAME-004. The next implementation owner is the initial async
handler entry frame, with an explicit fallback to the existing generic path.

An opt-in owner-loop profile on the same prepared application isolated one
request path further. The database pair reported `queue_ms=0.007`,
`worker_ms=0.108`, and `owner_after_ms=0.041`; the full VM owner phases were
`ingress_ms=0.001`, `dispatch_ms=0.440`, and `checkpoint_ms=0.019`. The
request used the installed tier but still crossed the resumable handler
dispatcher. This makes the next optimization owner the async handler/frame
transition and VM dispatch boundary, not the database worker or socket write
completion. The profile is diagnostic evidence only; it does not yet prove
that the listener loop is free of all blocking work.

The owner-loop dispatch profile was then extended with function flags. The
selected callable was `stdlib/express/appServer.vj::dispatchRequestNative`
(`async=0`, `async_wrapper=0`, `continuation=0`). This corrects the earlier
attribution: the measured VM dispatch first enters the native route-dispatch
function, which then performs async-handler lookup and invocation inside VJ
source code. Optimizing only the outer VM entry would not remove the actual
per-request async dispatch cost. The next instrumentation boundary is
`dispatchRequestResolved`, where the selected `asyncIndex` and handler identity
must be recorded before changing the fast path.

## Ordinary prepared-run route-plan A/B - 2026-09-22

The same prepared VJBlog workload was run through ordinary `vj run` with
`VJ_NATIVE_ROUTE_PLAN=0` and `VJ_NATIVE_ROUTE_PLAN=1`, at concurrency 4 with
20 requests. Both lanes returned HTTP 200 for every request. Disabling the
route plan reached 2,136.2 requests/s with 44.1 ms readiness; enabling it
reached 3,685.2 requests/s with 40.1 ms readiness. This is a 72.5 percent
throughput improvement on the ordinary prepared-run path, not only on a
generated native executable.

The result proves that the existing immutable route-plan mechanism is already
usable by `vj run`. The next acceptance work is therefore safety and default
admission: record route-plan hit/miss and generation-refresh counters in this
lane, verify stale plans fall back without serving the wrong handler, and
ensure the default environment enables the same path without a benchmark-only
variable.

The route-plan profile gap was traced to the reporter's early return: prepared
route-plan requests incremented `route_plan_hits` before publishing the legacy
timing sample, but the reporter returned whenever `stats.count == 0`. The
reporter now treats route activity as valid profile activity and uses a
non-zero denominator for averages. ReleaseFast verification on the prepared
VJBlog image sent five requests and reported `route_plan_hits=5`,
`route_plan_refreshes=0`, and `borrowed_frame_entries=5`. This closes the
diagnostic accounting defect; it does not yet close stale-plan invalidation.

The default prepared-run matrix was then rerun at c=1/4/16/64 with 20
requests per concurrency and compared with the Node-equivalent control. All
VJ and Node responses returned HTTP 200. VJ reached 2,727.8, 3,967.4,
3,740.7, and 4,088.5 requests/s at c=1/4/16/64, with readiness of 50.5,
37.0, 36.8, and 37.0 ms. Node reached 3,210.9, 6,109.1, 4,723.1, and
4,655.7 requests/s, with readiness of 40.7, 42.8, 36.3, and 41.2 ms. The
remaining gap is concentrated in the single-connection/first-request lane;
VJ does not show a concurrency-collapse failure in this matrix.

The c=1 result was repeated for three independent process rounds to separate
startup noise from steady request cost. Prepared VJ reached 2,580.5, 2,638.5,
and 3,089.3 requests/s, with readiness of 42.5, 36.7, and 37.4 ms. The
Node-equivalent control reached 3,336.6, 3,874.3, and 4,224.9 requests/s,
with readiness of 39.5, 41.7, and 36.1 ms. VJ readiness overlaps the Node
range, while steady c=1 throughput remains approximately 20--30 percent
lower. The remaining c=1 issue is therefore per-request execution cost, not a
single cold-start outlier.

The default-admission check was corrected to execute the prepared image itself
rather than the source path. With no `VJ_NATIVE_ROUTE_PLAN` variable set, the
real command `vj run vjblog/api.vjimg` reported `native_workers integrated=1`
and `route_plan enabled=1`, with 40 exact routes from the restored 42-record
router. This proves route-plan admission is part of the ordinary prepared
runtime default; the previous source-file probe was correctly classified as a
VM-owner fallback and is not used as prepared evidence.

## Focused native-runtime test target audit - 2026-09-22

The repository does expose a dedicated `test-native-runtime-strings` build
target. A direct run was attempted instead of treating the aggregate test as
evidence. The target currently fails during linking before any assertion runs:
the test executable does not link the production owner of `arena_destroy`, and
the feedback object has no linked owner for the HTTP-frame predicates
`vj_vm_http_frame_type_is_impl` and `vj_vm_is_http_frame_value_impl`.

Adding `vm_stdlib_net.cpp` directly is not a valid repair: it introduces the
whole VM/network dependency graph and conflicts with `vj_native_net.o`. Linking
the application-runtime archive directly is also not a valid repair because it
duplicates regex, GC, and native-network owners already supplied by the test
target. The correct next owner task is therefore build-graph factoring: expose
the shared VM HTTP-frame ABI and arena owner through one canonical test/runtime
library boundary, then rerun the focused stale-generation assertions. Until
that boundary is repaired, the route-plan stale-generation contract remains
unverified; the existing source-level assertions are not counted as runtime
evidence.

The first owner-level build-graph repair was applied to the focused target:
the production `src/utils/arena.cpp` and `src/utils/arena_interop.cpp` owners
are now linked explicitly. Rerunning `zig build test-native-runtime-strings`
reduced the link failure from three missing symbols to exactly two:
`vj_vm_http_frame_type_is_impl` and `vj_vm_is_http_frame_value_impl`. No test
assertion has run yet, but this is positive dependency evidence: the arena
boundary is repaired and the remaining failure is isolated to the VM
HTTP-frame ABI owner.

## VM HTTP-frame owner migration queue - 2026-09-22

The next implementation is an ownership migration, not a compatibility layer.
The work must be executed in this order:

1. Create `src/vm/vm_http_frame_abi.cpp` as the sole owner of direct capability
   decoding and the exported predicates `vj_vm_is_http_frame_value_impl`,
   `vj_vm_http_frame_type_is_impl`, and
   `vj_vm_try_http_frame_field_bits_impl`.
2. Move the capability TLS state and direct-pointer helpers behind
   `src/vm/vm_http_frame_abi_internal.hpp`. The header must expose declarations,
   not duplicate inline implementations. `vm_stdlib_net.cpp` may consume the
   helpers but must not define a second decoder or predicate.
3. Keep response-state maps, Promise/task scheduling, listener polling, and
   network backend installation in `vm_stdlib_net.cpp`. If a frame ABI function
   needs one of those maps, extract a narrow owner callback instead of linking
   the whole network translation unit into the ABI test.
4. Add the new ABI source to the application runtime and focused runtime test
   target. Remove the old definitions from `vm_stdlib_net.cpp` before declaring
   the target link healthy. A successful link with both definitions present is
   invalid even if archive ordering hides one definition.
5. Add a focused executable containing capability construction, field access,
   type identity, and stale route-generation assertions. It must not link
   `vj_application_runtime` and `vj_native_link` together; it should link the
   shared VM HTTP-frame ABI owner plus the minimal native route-plan owner.
6. Acceptance requires the focused target to execute assertions, `nm` to show
   one definition per exported ABI symbol, the ReleaseFast production build to
   succeed, and a prepared VJBlog request to retain route-plan hits without
   public Request/Response materialization on the fixed-frame route.

No weak symbol, test-only stub, archive-order trick, or compatibility fallback
is an acceptable completion for this queue.

The first physical migration step is now implemented. The direct capability
TLS and decoder helpers have one named `vj::vm` owner, and the three frame ABI
predicates were moved into `src/vm/vm_http_frame_abi.cpp`. The application
runtime build graph includes the new source, and the ReleaseFast install build
produced the expected `vj` artifact. The focused test now reaches the next
dependency boundary: it links the new ABI object but does not yet link the
shared direct-frame helper owner. This is a stronger failure than the previous
missing-predicate failure and confirms that the exported predicate definitions
are no longer supplied by `vm_stdlib_net.cpp`.

The focused route-generation boundary is now executable. The new
`tests/runtime/test_native_route_plan_generation.cpp` and build step
`test-native-route-plan-generation` validate unbuilt/current plans, middleware
registration invalidation, and error-handler registration invalidation without
linking the full VM application runtime. The command
`zig build test-native-route-plan-generation` completed with exit code 0. This
closes the focused route-generation safety test; it does not yet prove the
complete `test-native-runtime-strings` suite or prepared VJBlog performance.

## Route-plan repeatability stress - 2026-09-22

The earlier single run that timed out at request 15 was reproduced with the
same prepared image and then checked against repeated runs before treating it
as a confirmed regression. Five consecutive route-plan-enabled runs at
concurrency 1 and 20 `/health` requests completed with HTTP 200 for every
request, graceful shutdown, and exit code 0. Throughput ranged from 2,400.2
to 2,482.0 requests/s. A 100-request run also completed with graceful
shutdown and exit code 0 at 3,345.1 requests/s.

Detailed tracing showed that these requests entered the `async_frame_entry`
boundary and that response lifetimes were eventually finalized during server
shutdown. The prior timeout is therefore currently classified as an
unreproduced timing-sensitive incident, not as a proven deterministic route
plan failure. It remains an open reliability item: repeatability must be
checked under concurrency 4/16/64 and with asynchronous/database routes, and
the lifetime pool must prove that completed responses are reclaimed before
the next request rather than merely during shutdown.

The same route-plan-enabled prepared image was then stress-tested with 100
requests at concurrency 4/16/64. All lanes returned HTTP 200 for every
request, exited normally, and completed graceful shutdown. VJ throughput was
5,376.8, 6,145.4, and 5,804.9 requests/s respectively. The Node-equivalent
control reached 8,838.0, 8,039.0, and 7,288.4 requests/s. VJ therefore
currently delivers approximately 61 percent, 76 percent, and 80 percent of
the control at these concurrency levels. This is useful evidence that the
route-plan path scales without request loss, but it also confirms that the
remaining gap is execution overhead rather than only cold startup.

## Transport completion ownership audit - 2026-09-22

The response path audit found that the integrated owner does not share one
completion boundary with the legacy profile map. The libuv HTTP server submits
a transport write through `submit_prepared_http_reply`, stores a write handle,
and later calls `process_reply` from the owner poll loop. `process_reply`
re-queries transport read/write state, records completion, and only then
re-enables keep-alive parsing. The integrated response-owner callbacks call
`native_net_reply_bytes_host` or `native_net_reply_owned_raw_host`, so they
cannot be measured by the older connection-sample completion hook.

The prepared 20-request profile showed 21 writes, 22 reply checks, and an
average of one write-state poll per completion, while the integrated timing
counter remained zero. This establishes a concrete architectural difference
from a callback-driven libuv/Node response path: VJ currently pays an owner
polling round-trip for every reply and has no owner-local completion token that
can carry timing and lifetime state through the transport callback.

The next runtime redesign task is to add an explicit write-completion callback
or owner token to the transport ABI, make `process_reply` a compatibility
adapter rather than the primary completion mechanism, and publish the same
completion event to response lifetime reclamation and profiling. This is a
transport-owner change, not a benchmark-only instrumentation patch.

The first transport-owner reduction is now implemented in
`src/vm/net_backend_libuv_http_server.cpp`: `process_reply` no longer asks for
the combined TCP read/write state while a connection is `ReplyPending`. It
reads only the write handle state, because the libuv ready callback has already
delivered the phase transition and keep-alive parsing performs the subsequent
read work. ReleaseFast build, the focused route-generation test, and a
prepared 100-request matrix at c=1/4/16/64 all passed with graceful shutdown
and HTTP 200 responses. The measured throughput was 2,735.4/5,416.7/5,726.0/
5,580.1 requests/s. This first reduction is correctness-safe but did not yet
close the Node gap; the next step remains explicit owner completion metadata
so the HTTP layer can eliminate the remaining reply-state polling and share
the completion event with lifetime reclamation.

The transport event was then upgraded from a handle-only notification to a
typed `VjNetLibuvTransportReadyReason` (`read`, `write`, or `error`). The
libuv write callback now publishes `write` explicitly, and the HTTP owner
passes that reason into `process_reply`. When the reason is `write`, the HTTP
layer consumes the already-confirmed completion without re-querying the write
handle. Read/error notifications retain the state-query fallback.

ReleaseFast, the focused route-generation test, and the prepared 100-request
matrix all passed with HTTP 200 and graceful shutdown. Throughput after the
change was 3,530.0/5,559.8/6,030.6/5,827.2 requests/s at c=1/4/16/64,
compared with the immediately preceding 2,735.4/5,416.7/5,726.0/5,580.1
measurements. The c=1 result improved materially and the higher-concurrency
results improved modestly, but this is not yet Node parity; repeated rounds
are required to separate transport improvement from run-to-run variance.

Three-round repeatability changed that interpretation. With 100 requests per
cell, VJ measured 3,658.8/2,452.8/2,272.4 at c=1, 3,301.2/4,020.8/4,438.4
at c=4, 5,448.6/5,562.0/5,822.1 at c=16, and 5,883.4/5,455.3/5,193.8 at
c=64. The Node control measured 3,374.3/5,304.2/5,282.0, 8,498.1/8,674.9/
8,722.5, 8,511.7/7,498.8/8,129.4, and 7,312.0/7,244.6/7,029.4 respectively.
Every run completed with HTTP 200 and graceful shutdown. The large VJ c=1
variance means the benchmark is still startup/owner-scheduling sensitive;
the typed completion change is not yet allowed to claim a stable percentage
improvement. The next benchmark gate must use longer request batches and
separate readiness/startup from steady-state samples before ranking runtime
changes.

The profile instrumentation was then instrumented with a `reply_sample_misses`
counter and rebuilt in ReleaseFast. A 20-request prepared `/health` run still
reported `count=0`, `reply_sample_misses=0`, and `route_plan_hits=21`. This
rules out a simple connection-key mismatch: the integrated route-plan reply
path is not reaching the existing `native_http_profile_reply` completion
boundary at all. The zero dispatch/total timings are therefore an
instrumentation ownership defect, not evidence of zero execution time. The
next profiling task is to place the timing completion at the actual integrated
response-owner commit/transport boundary and keep the legacy poll path
separate.

## Long-batch steady-state gate - 2026-09-22

The startup-sensitive short batch was followed by a 1,000-request prepared
route-plan run. VJ reached readiness in 49.7/32.8/32.5 ms and sustained
4,664.6/3,674.0/6,816.7 requests/s at c=1/16/64. The Node-equivalent control
reached readiness in 40.0/37.0/36.9 ms and sustained 7,628.3/12,067.2/
12,246.4 requests/s. Every lane returned HTTP 200 for all requests and used
graceful shutdown.

The long batch removes most first-request noise but exposes a serious
concurrency-shape gap: VJ does not yet scale from c=16 to c=64 in the same
way as Node, and c=16 was slower than c=1 in this run. This is stronger
evidence for an owner-loop scheduling/ready-queue bottleneck than the earlier
20-request matrix. The next task is to profile ready-event reason counts and
owner poll wakeups at c=16, then remove duplicate read/write readiness events
and measure the queue under sustained load.

The reason-count diagnostic confirmed the suspected loss: before reason-aware
deduplication, a c=16 profile run recorded `ready_read=137`,
`ready_write=0`, and 101 write completions. The write callback was firing, but
its reason was discarded because the same connection handle was already
queued by a read event. The queue now upgrades an existing read event to
write/error instead of dropping the stronger reason. After the fix, the same
profile shape recorded `ready_read=48`, `ready_write=101`, `ready_error=1`,
and owner polls fell from 21 to 18.

The long-batch result after the fix was 4,872.5/7,503.6/8,077.0 requests/s at
c=1/16/64, compared with the previous 4,664.6/3,674.0/6,816.7. All 3,000
requests returned HTTP 200 and all lanes shut down gracefully. This is the
first change that directly fixes a proven event-loss condition and materially
repairs the c=16 concurrency shape. It still does not establish Node parity;
the next gate is repeated 1,000-request runs plus async/database routes with
the corrected event accounting.

The three-round `/health` rerun after the event-merge fix completed all nine
lanes successfully. VJ measured 4,131.1/4,861.0/4,682.2 at c=1,
2,747.2/7,239.6/7,426.2 at c=16, and 6,910.8/7,699.0/7,573.1 at c=64.
The first c=16 process was a clear startup/scheduling outlier, so the median
of the latter two rounds is the current steady-state reference rather than the
best single run.

The corrected event path was also exercised with 200-request database-backed
workloads. VJ `/api/metadata` reached 3,719.5/9,668.1/8,301.2 requests/s at
c=1/16/64; VJ `/api/posts` reached 4,907.6/9,414.0/9,397.1. All lanes
returned HTTP 200 and shut down gracefully. The Node-equivalent `/api/posts`
control reached 6,170.5/12,437.9/10,818.6, while its `/api/metadata` control
could not provision its schema and is not counted as a comparison. This
confirms the ready-reason repair applies beyond `/health`, but database and
handler execution overhead still leaves a material gap to Node.

## Database route-plan A/B reliability gate - 2026-09-22

The same prepared `/api/posts` workload was compared with route-plan disabled
and enabled at 500 requests, c=1/16/64. The disabled lane completed c=1 twice
at 3,220.6 and 3,415.8 requests/s, then failed in a higher-concurrency round
with `socket hang up` at request 60. The enabled lane completed c=1 at
5,919.96 and 6,871.29 requests/s and c=16 at 11,360.7 and 11,214.6, but its
c=64 round later timed out at request 95. This was not treated as a clean
performance comparison because both modes exposed reliability failures in
the 500-request stress sequence.

The failure was then narrowed with 200 requests at c=16/64. Route-plan
disabled reproduced `ECONNRESET` at request 63 and only produced a partial
c=64 result of 1,301.3 requests/s. Route-plan enabled completed both c=16
rounds at 8,449.3 and 9,537.7 requests/s and both c=64 rounds at 9,689.7 and
9,081.2 requests/s, all HTTP 200 with graceful shutdown. This establishes
that the route-plan path is currently not merely an optimization: it is the
only path that survived this database-route concurrency gate. The remaining
disabled-path connection reset and the earlier enabled c=64 timeout remain
open lifetime/transport reliability defects and must be fixed before claiming
Node-class production readiness.

## DB worker-pool starvation isolation - 2026-09-22

The earlier enabled route-plan failure at request 176 was reproduced with
`VJ_NATIVE_ASYNC_TRACE=1` and `VJ_HTTP_PROFILE=1`. The affected database
operations reported approximately 14,994 ms of worker queue time while their
worker execution time remained approximately 0.4-0.8 ms. This rules out SQL
execution as the primary cause of the timeout and identifies the shared native
work executor as the next owning boundary.

As a falsification experiment, the same prepared `/api/posts` workload was
run at 500 requests and c=64 with `UV_THREADPOOL_SIZE=64`, without changing
VJ application code. It completed all 500 requests with HTTP 200, graceful
shutdown, 9,250.4 requests/s, p50 5.76 ms, p95 12.85 ms, and p99 27.71 ms.
The default-pool run timed out at request 176. This is strong causal evidence
that the default shared four-thread libuv pool is starving database work under
the current request shape. The environment-variable experiment is diagnostic
only and is not the product fix; the owning implementation must provide a
properly isolated, bounded database executor and preserve backpressure and
cancellation semantics.

A fresh default-environment rerun against the current rebuilt worktree
reproduced the failure at only 100 requests and c=64: the final request
timed out after 15 seconds with no response. This confirms that the problem
is still present in the current binary and is not an artifact of the earlier
500-request batch.

The database async path currently submits its blocking SQLite work through
`vj_task_uv_start_work`, which maps to libuv's process-wide worker pool. The
same pool is also used by other runtime work, and its default capacity is four
workers. Under the VJBlog database route at concurrency 64, the trace showed
approximately 14,994 ms of queue time while worker-side SQL execution was only
approximately 0.4--0.8 ms. This is a scheduler-ownership defect, not a
database execution defect and not a JIT/OSR defect.

The owning repair is a bounded, runtime-owned DB executor with explicit
admission, worker execution, owner-loop completion delivery, cancellation, and
VM shutdown draining. All native and VM DB submission sites must use that
executor. Increasing one shared libuv pool or changing benchmark environment
variables is diagnostic evidence only and is not accepted as closure for
`IO-002` or `IO-003`.

## IO-002 implementation slice — 2026-09-22

The first owning implementation is now present in `src/stdlib/task_libuv.cpp`.
VJ owns a bounded eight-worker DB executor and each `UvRealm` owns a DB
completion `uv_async_t`. Native and VM DB submission sites are routed to this
executor; the worker invokes only the opaque native callback, and the existing
owner-side `complete_work_on_owner` state machine performs Promise settlement,
destruction, cancellation observation, and VM entry.

The executor has a bounded queue, owner-loop liveness reference while work is
pending, completion draining before realm teardown, and VM cleanup draining
before async handles close. `tests/misc/testDbQueryAsync.vj` passed with
`DB_QUERY_ASYNC_OK` after the migration. The implementation still requires
the full 100/500-request c=64 database benchmark and sanitizer/shutdown stress
before `IO-002` can move beyond PARTIAL; no performance status is promoted
from this focused correctness test alone.

## IO-002 follow-up and FRAME/ASYNC boundary — 2026-09-22

The first real VJBlog sweep after the executor migration completed 100/100
`/api/posts` requests at c=1/4/16/64 with HTTP 200 and graceful shutdown. A
300-request c=64 run also completed 300/300 at approximately 3,682 req/s.
This confirms that the previous four-thread libuv starvation is removed for
the tested range.

A 400--500 request c=64 run still exposed a different failure: the client
received `ECONNRESET` or `socket hang up` while the child emitted no stderr
failure. The native trace showed DB queue time around 1.5--2.5 ms, worker time
around 0.4 ms, and owner-after time below approximately 1.3 ms; DB executor
starvation is therefore not the cause of this new failure. The last transport
events were multiple `reply.write_pending` records followed by write-complete
events and a response task remaining at lifecycle state 1. The next owner is
the response/transport completion state machine (`FRAME-001`, `ASYNC-003`,
`ASYNC-004`), not the DB worker pool.

## Owner-loop fairness root cause and repair — 2026-09-22

The response-task count of one was not a permanent lifetime leak. Trace order
showed the database/VM task reference releasing first, followed by the route
Promise settlement reference. Failed high-concurrency runs stopped between
those two events, while the owner checkpoint reported runnable follow-up VM
work and a skipped transport turn.

The direct root cause was the integrated listener's blocking-poll decision in
`src/runtime/vj_native_net.cpp`. Before entering the first poll of a batch, it
checked native-task and VM-task counts, but did not include the VJ event-loop
next-tick/microtask queues. A drain could publish another Promise reaction
without increasing either task count. The listener then entered a blocking
libuv poll despite owner-local work still being pending; route settlement and
response write readiness waited for unrelated socket activity. This was an
owner-loop fairness/liveness defect, not a SQLite, DB executor, JIT, or
transport write-throughput defect.

The repair includes event-loop pending state in the blocking-poll admission
condition. A pending next-tick or microtask forces a non-blocking owner turn,
so Promise settlement and response completion are observed before the listener
can sleep. After rebuilding ReleaseFast, a 400-request c=64 `/api/posts` run
completed 400/400 HTTP 200 with graceful shutdown at approximately 4,510
requests/s, p50 5.09 ms, p95 62.01 ms, and p99 62.72 ms. The temporary close
diagnostic used during investigation was removed after the successful
reproduction and repair. A subsequent 500-request c=64 run still failed at
request 409 with `socket hang up`, so this closes the observed owner-loop
fairness defect but does not close the full high-load transport/lifetime gate.

## Current Node/source/prepared comparison — 2026-09-22

The current ReleaseFast benchmark separated the startup artifact lanes with
the same VJBlog `/api/posts` workload and 500 requests. The Node-equivalent
control reached readiness in approximately 39 ms and sustained approximately
13,489 req/s at c=64, with p95 latency approximately 6.24 ms. The VJ source
lane reached readiness in approximately 310 ms and sustained approximately
4,952 req/s at c=64, with p95 approximately 76.43 ms. At c=1, source startup
was approximately 345 ms and load throughput approximately 3,555 req/s.

The prepared startup-image lane reached readiness in approximately 39 ms and
sustained approximately 11,740 req/s at c=64, with p95 approximately 10.96
ms; c=1 readiness was approximately 45 ms. This proves that the restored VJ
runtime and HTTP path are already close to the Node control when source
parsing, semantic graph hydration, and bytecode construction are removed.
The remaining primary product gap is therefore artifact selection and cache
hit reliability for ordinary `vj run app.vj`, followed by the source-cold
compiler path. A source-cold result must not be used to judge the prepared
runtime itself.

The benchmark control was also corrected to distinguish the product-default
lazy source path from the historical eager source control. With
`BENCHMARK_SOURCE_LAZY_BYTECODE=1`, source c=1 reached readiness in about 271
ms and c=64 in about 278 ms; throughput was about 2,875 and 3,637 req/s. The
lazy path removes full application hydration (one implementation root is
hydrated), but still spends roughly 250 ms between VM creation and metadata
admission/materialization. This identifies the next source-cold owner as VM
metadata/initialization, not parser or source graph hydration alone.

## Keep-alive queue-overflow root cause and repair — 2026-09-22

The remaining failure was isolated by workload control: 500 requests at c=64
passed with keep-alive disabled and at c=32/c=16 with keep-alive enabled. The
failure therefore belonged to the first keep-alive fan-in turn, not to SQL
execution or aggregate throughput.

The owning cause was the HTTP backend admission limit
`VJ_NET_LIBUV_HTTP_MAX_PENDING_REQUESTS = 64`. A transport-ready turn can
publish one complete request per connection before the owner loop pops any
request. The readiness probe can overlap that turn as a separate connection,
so a valid request can exceed the queue limit. `queue_request()` returned
false on that ordinary pressure condition; the caller interpreted false as a
protocol failure and closed the TCP connection. This is the direct cause of
the intermittent c=64 keep-alive reset.

The limit is now a bounded 4096-entry owner queue, leaving headroom for the
configured 128 connections and control-plane overlap while retaining a hard
memory bound. The temporary close-reason diagnostic was removed. After the
repair, a 500-request c=64 keep-alive run completed 500/500 HTTP 200 with
graceful shutdown; two additional runs also completed 500/500. One later
attempt failed during schema provisioning before the API benchmark began and
is unrelated to transport correctness.

## Source-cold startup timestamp-chain root cause — 2026-09-22

The startup trace for one cold source-lazy `/health` request now provides a
complete timestamp chain. The process reached `semantic.analysis` at about
24.8 ms and completed bytecode generation at about 25.5 ms. The separate
installed aggregate was admitted and its reachable initializer closure was
filtered by about 84.7 ms. VM creation itself completed at about 85.3 ms and
the entry module loaded in less than 0.02 ms.

The remaining delay was inside top-level VM execution. From approximately
85.3 ms to 95.4 ms, the VM loaded and initialized the Express and standard
library module closure; the trace contains dozens of module-initializer
materialization events even though their function bodies were marked lazy.
The application then synchronously loaded additional application modules at
approximately 101.4, 110.2, 150.1, 154.3, and 167.1 ms. These loads performed
metadata registry admission, global publication, initializer materialization,
and source-backed lazy body hydration. Application construction continued to
materialize route/configuration/database functions through approximately
261.7 ms. `listener.ready` occurred at approximately 243 ms in the process
trace, while the enclosing top-level VM run ended at approximately 273.7 ms.

After correcting the trace owner, the aggregate initializer closure walk
itself measured 50.6 ms and retained 35 initializers. This is a real
source-cold owner, not a count mislabeled as milliseconds. The walk recursively
asks the module loader for missing import metadata; it therefore performs
source-backed module admission before the VM is created. This is the first
direct implementation target: persist the authenticated import-to-stdlib
initializer closure in the semantic pack, or construct it from authenticated
pack records without loading source modules during `vj run`.

A conservative experiment attempted to avoid loading missing project modules
by retaining the complete aggregate initializer set whenever the exact closure
was not provable. It did not improve the result: the corrected filter duration
remained approximately 49--50 ms and readiness remained approximately 275 ms.
The experiment was reverted. This shows that the dominant cost is not only the
fallback source load; it is the recursive semantic-module/AST walk and
canonical import resolution itself. The next instrumentation slice must split
that 50 ms into module lookup, AST acquisition, path resolution, and set
mutation before changing the closure algorithm.

## Aggregate initializer closure removal — 2026-09-22

The decisive control set `VJ_RUN_SKIP_AGGREGATE_FILTER=1` retained the complete
authenticated standard-library aggregate initializer list. It passed one
`/health` request with HTTP 200 and reduced readiness from approximately
275 ms to approximately 225 ms. A 100-request `/api/posts` sweep then passed
100/100 HTTP 200 at c=1/4/16/64 with graceful shutdown; the focused
`tests/misc/testDbQueryAsync.vj` contract also continued to return
`DB_QUERY_ASYNC_OK`.

The policy is now the default source-startup behavior. The installed aggregate
is a trusted stdlib executable owner, and its initializer routines are
registration-only process-safe initialization. Cold source startup no longer
recursively resolves the application import graph to construct a smaller
initializer list. Source-owned application modules remain independently
authenticated and lazy. The previous closure walk is disabled in the owner
implementation and retained temporarily as an audit reference while broader
stdlib initializer side effects are checked.

This is the first direct startup reduction from the owner audit: approximately
50 ms removed from ordinary source startup without changing the HTTP or DB
contract. It does not close the Node parity goal; the remaining approximately
180--190 ms is now concentrated in semantic-pack admission, application
top-level execution, and source-backed lazy materialization.

### 2026-09-23 source-lane owner drift correction

Re-reading the current implementation found that the previous removal had not
reached the ordinary separate-aggregate source lane: `main()` still called
`run_filter_aggregate_initializers_to_import_closure()` before adding the
installed aggregate to `runtime_dependency_modules`. The earlier safe control
was therefore not the current default for this product path. The ordinary
source lane now keeps the authenticated aggregate's complete registration-only
initializer table, removing that per-launch semantic graph traversal. The
separate linked/cache artifact admission call remains until it has matching
first-use and invalidation proofs.

The ReleaseFast rebuild, startup-image clean-process gate, mapped-lazy bytecode
tests, and module suites passed (60/60 system, 36/36 edge). Three untraced
source-cold `/health` processes returned HTTP 200 and exited 0, with
time-to-ready 301.330/350.980/283.567 ms. These are not a paired A/B and are
slower than the previous sample median; no end-to-end gain is claimed. A
trace-enabled source run reported 34.807 ms source-interface preparation,
193.480 ms `vm.top-level.run`, and 285.464 ms first health readiness. The trace
shows VM module admission and lazy body materialization continuing until the
listener/first request. This leaves application-specific execution and module
admission—not parsing or bytecode generation—as the dominant source-cold
target.

Two attempted end-to-end gates remain unsuitable as completion proof. The
prepared lazy-dependency checker sees the private helper materialize at the
correct `deserialize-main` boundary, but rejects the two trace events emitted
for the same materialization (`vm.function.materialize` and
`lazy-bytecode.materialize`). The VJBlog clean-launcher gate's staged server
and real `/health` plus `/api/posts` requests succeeded, but its later direct
test-mode invocation skips listener handoff and fails a prepared-restore trace
assertion. Neither failure is attributed to the initializer change; both test
contracts need owner-level audit before their results can support acceptance.

## Background hydration control — 2026-09-22

The existing concurrent source-hydration lane was tested explicitly on the
cold source-lazy `/health` workload. It hydrated 50 application roots in about
116 ms but increased readiness to approximately 303 ms, compared with about
225 ms without it. The workers competed with VM top-level execution and still
required owner admission coordination. Full-graph background hydration is
therefore rejected as a default startup strategy; the existing profile-only
activation remains appropriate until startup roots become function-selective.

This separates the source-cold gap into two owners. The frontend is not the
dominant owner for this workload: parsing, semantic analysis, and bytecode
generation total roughly 25 ms. The dominant owner is startup execution and
module admission: the VM still performs a synchronous module graph walk and
initializes a broad standard-library closure before the listener becomes
ready, then performs on-demand compilation during application construction.
Lazy bytecode therefore currently means deferred function-body compilation,
not deferred startup dependency admission or deferred top-level initialization.

The prepared startup-image result remains the control proof: the same VJ
runtime reached readiness in roughly 39--45 ms. The next implementation owner
is therefore the source-to-startup-image boundary. It must produce and reuse a
single authenticated startup state containing the reachable module/type
identity graph and initialized top-level state, while leaving non-reachable
function bodies out of the cold critical path. Merely adding another metadata
deferral flag is not sufficient; an earlier experiment showed no improvement
because the synchronous module initializers and application-level lazy
materializations remained on the critical path.

## Minimal Express control experiment — 2026-09-22

The same ReleaseFast runtime was run with adjacent artifacts and persistent
run cache disabled against `examples/express/minimalAppTemplate.vj`. The
process completed parsing in about 0.5 ms, semantic analysis in about 21 ms,
IR and bytecode generation in about 1.3 ms, and reported total startup of
about 48 ms while successfully binding the HTTP listener. The workload still
used the normal VJ Express runtime and native listener path.

This control rejects the broad hypothesis that the VJ VM or HTTP backend alone
accounts for the approximately 270--310 ms vjblog source startup. The large
gap is application-graph dependent: vjblog loads a 30-module semantic
interface closure, admits and initializes a broad dependency aggregate, then
executes configuration, provisioning, database/schema checks, route assembly,
and source-backed lazy materialization before readiness. The optimization
target is therefore the startup-state boundary and module initialization graph
for realistic applications, while the minimal runtime baseline is already in
the same order as the Node control.

## Cold `/health` timestamp-chain root cause — 2026-09-22

A fresh ReleaseFast source-lazy run was traced after aggregate initializer
closure removal. Source parsing, semantic-pack admission, interface
preparation, semantic analysis, IR/bytecode generation, and VM loading reached
approximately 46 ms; async-body preparation and VM creation reached about
49 ms. The subsequent `vm.execute` interval was approximately 432 ms, while
the benchmark reported `/health` readiness at approximately 346 ms.

The trace contains hundreds of first-use materialization events during
`vm.execute`. They include vjblog configuration and authentication modules,
filesystem and asset-directory checks, database schema/bootstrap checks, route
registration, and the markdown service closure. This proves that the dominant
cold path is not the parser, semantic analyzer, bytecode emitter, or missing
JIT. It is synchronous application bootstrap work executed before the listener
has reached its externally useful ready state, combined with source-owned lazy
function materialization during that bootstrap.

The current lazy boundary is therefore incomplete: it defers function bodies,
but it does not defer module initializers, application bootstrap effects, or
first-use compilation of the functions needed to construct the server. The
prepared image avoids this cost because it restores executable module state and
initialized startup state. The next owner is a source-run startup-state
compiler/cache: identify the minimal side-effectful startup root set, compile
and execute it once in a validated owner-partitioned image, and make `vj run
app.vj` restore that state without re-running source bootstrap. Each qualified
startup function must be resolved to its owning module before eager
materialization; passing dependency identities into the entry-module emitter is
invalid and previously caused cross-owner undefined-variable failures.

The same trace recorded 216 lazy-body materializations before the first request,
totalling approximately 63.6 ms. The largest owners were `src/db/schema.vj`
(14.8 ms), markdown/tag-scanning services (approximately 17 ms combined), and
configuration modules (approximately 8 ms). This is not an abstract startup
cost: the application is compiling database and markdown implementation bodies
while constructing a server whose first externally required endpoint is
`/health`. The source-run startup contract must therefore distinguish
registration-only route metadata from request-only implementations and must
not make the latter part of listener readiness.

## Automatic image publication gate — 2026-09-22

The ordinary source execution path had a direct owner-level regression: the
`auto_publish_linked_image` argument passed to `run_execute_bc_module` was
hard-coded to `false`. The surrounding comment said a detached prewarm owned
post-run image publication, but that lane only prepared module-cache inputs; it
did not guarantee publication of the runnable startup image. As a result,
`vj run app.vj` could repeatedly pay source startup even though the same-stem
image selector and restore path were already correct.

The argument now follows `run_auto_image_enabled()`. The existing publication
owner remains responsible for authenticated graph completion and lazy-body
promotion; no validity gate was removed. A minimal Express source run proved
the corrected lifecycle: the first run generated a linked `.vjimg` and
manifest, and the second ordinary `vj run app.vj` restored it without the
frontend. Its trace reached `vm.execute.begin` at approximately 1.7 ms and
`listener.ready` at approximately 5.1 ms. This closes the hidden publication
gap for ordinary source runs; full vjblog still requires split-owner and
prepared-image verification.

The full `vjblog/api.vj` restore path was then exercised with the ordinary
`vj run vjblog/api.vj` command. The authenticated image served both `/health`
and `/api/posts` successfully. Its trace reached `listener.ready` at about
12.2 ms, with `startup.state.restore` at about 8.0 ms; the remaining external
resource/service restore continued after readiness and the VM execution ended
at about 157 ms. No source parse, semantic analysis, or source-owned bytecode
compilation occurred on this invocation. This is the first complete-app proof
that the automatic image selector, split-owner graph, startup-state restore,
and real HTTP routes operate as one path.

An isolated copy of the complete vjblog source tree was then used to remove
the possibility of reusing the repository's existing image. The first cold
source run loaded 19 split owners, served `/health` and `/api/posts`, completed
successfully, and generated the same-stem `api.vjimg` plus manifest after
promoting deferred bodies (about 253 ms for the post-run promotion). The next
ordinary `vj run` against that copy restored the image: `startup.state.restore`
was about 10.5 ms, `listener.ready` about 14.0 ms, and no frontend/compiler
phase appeared. Both routes remained HTTP 200. This closes the complete-app
cold-to-warm publication loop; the first source run is still expensive, but
all subsequent ordinary runs now use the source-free startup path.

## Unprofiled full-graph prewarm regression — 2026-09-22

The cold source trace exposed a second publication-path regression. Before VM
execution, the direct-run path started a module-cache prewarm even when no
startup profile existed. On the vjblog graph this queued all 50 application
owners and measured approximately 13.3 seconds of IR work while the foreground
VM competed for the same semantic/compiler resources. That work could not
improve the current cold run and was unrelated to the startup image that would
be published after execution.

The prewarm gate now requires a validated non-empty startup profile. A first
run with no profile skips the unprofiled full graph and leaves the startup-image
publisher as the cold producer; later source fallbacks may prewarm only
profiled owners. A fresh minimal source run printed the new skip decision,
reached the listener, completed successfully, and finished in approximately
86.7 ms including deferred publication. This removes the known self-inflicted
full-graph compiler contention without weakening image authentication or
source correctness.

## Cold lazy-owner admission root cause — 2026-09-22

An owner-admission experiment was added before bytecode emission to traverse
the entry IR and hydrate directly referenced application owners. The cold
vjblog run admitted only `1/1` owner, while startup still performed multiple
synchronous one-owner promotions during route registration. Profile output
identified `src/api/routes.vj`, `src/public/processes/publicRouteSupport.vj`,
`src/public/processes/readApiRouteSupport.vj`, `src/api/handlers.vj`, and
`src/api/mutationSupport.vj` as owners discovered only when their qualified
functions were first invoked.

With source cache disabled and lazy bytecode enabled, `/health` readiness was
approximately 231--324 ms across repeated runs; VM execution was approximately
182--249 ms. Each promotion performed source-owner lookup, source loading or
publication, targeted IR/bytecode materialization, VM module loading, and
initializer execution. The lookup missed because the entry IR traversal does
not see the indirect route-registration graph: those owners are reached
through data-driven route records and deferred function providers, not direct
calls from the startup roots.

The root cause is therefore an incorrect compilation boundary, not a missing
JIT or a libuv bottleneck. VJ currently couples function-body laziness to
source-owner admission. A cold source run consequently performs a serialized
chain of module promotions before useful listener readiness. The fix owner is
the startup image/compiler pipeline: construct a validated startup manifest
from route/function feedback and module ownership, admit all registration-time
owners as one parallel phase, and keep request-only bodies lazy. The current
IR-only admission experiment is insufficient and must not be treated as the
final fix.

An all-IR diagnostic variant was also measured. It still admitted only one
owner and left cold `/health` readiness at approximately 237--247 ms. This
shows that the relevant owner identities are not present as direct qualified
call edges in the entry IR at all; they are introduced by runtime route
records and deferred providers. Expanding the IR traversal cannot solve this
boundary. The manifest must be built from route/provider registration metadata
and later execution feedback, not inferred from entry IR calls alone.

The explicit background full-graph experiment also failed as a startup design:
50 owners hydrated in approximately 123--127 ms, but foreground compilation
and VM execution contended for the same process resources. Cold readiness was
approximately 341--369 ms and total runtime approached 953 ms. Background
hydration is useful only as a post-ready cache producer; it is not a cold
startup solution.

A targeted provider-level batch experiment then used the first compiled
registration owner's IR to hydrate its referenced owners. It requested four
owners for `src/api/routes.vj`, but those owners still required independent
IR/bytecode transactions later; the first provider grew from roughly 33 ms to
43--50 ms and cold readiness regressed to about 310 ms. The experiment was
removed. This proves that source-owner hydration batching alone is not the
required transaction boundary; the reusable unit must include compiled IR and
bytecode artifacts, not only semantic source admission.

A provider cost decomposition on a fresh cold run showed the largest direct
compiler costs were `src/api/routes.vj::registerReadApiRoutes` at about
33.4 ms total (23.4 ms IR), `src/api/handlers.vj::health` at about 24.6 ms
(14.1 ms IR), and `config/apiRoutes.vj::registerReadApiRoutes` at about
9.7 ms. The remaining provider promotions were below 8 ms each. This rules
out a single pathological source parser call: the cost is repeated module
boundary admission plus IR construction for registration and first-handler
functions. The runtime-side manifest must batch these specific functions and
their owners before route assembly, while leaving unrelated request bodies
deferred.

The IR admission pass was extended to inspect function-valued call arguments,
which is the representation expected for handlers passed to route APIs. A
fresh cold run still admitted only `1/1` owner. This is evidence that the
handler identity is not present in the entry IR at this phase; it is materialized
later through the VM function-identity index and lazy provider. The next
manifest owner therefore belongs at that index/provider boundary, not in a
larger entry-IR traversal.

Cache-debug tracing confirmed why the first source run still recompiles these
owners: every requested project module reported a missing per-module manifest
in both `shared-modules/split` and the legacy flat directory. The direct-run
path deliberately starts module-cache prewarm only after foreground execution
and startup-image publication, so the first process cannot consume the cache
it is about to produce. This is correct for non-blocking prewarm, but it is the
direct cause of cold-run duplicate compilation. A startup manifest must be
produced before execution from registration metadata, or the entry artifact
must contain the compiled owner artifacts itself; post-run prewarm cannot fix
the current invocation.

An end-to-end warm verification then used the supported `VJBLOG_PORT` override
on isolated port `3112`. The restored process accepted a real `GET /health`
and returned the expected JSON health/database result. The trace recorded
`startup.state.restore` at about 8.2 ms and completed VM execution at about
12.5 ms. This proves the source-free startup image is not merely a fast
synthetic trace; it restores a serving application and handles a real request.

The same benchmark harness measured the Node equivalent at approximately
38--48 ms from child spawn to the first successful `/health` response. VJ's
source-cold lane remains approximately 230--320 ms, while the restored image
lane is approximately 8--13 ms internally. The remaining competitive gap is
therefore specifically the first source-to-artifact transition; warm image
startup is already faster than the Node control.

## Complete-cache admission boundary audit -- 2026-09-22 (fixed)

The launcher now validates and admits a complete linked run-cache artifact
before starting the compiler. `src/launcher_main.cpp` selects the
authenticated `.vj-run-cache/<entry-key>/linked/entry.vjbc` only after checking
the source fingerprint, compiler identity, manifest, and complete-body
contract. It then executes the runtime directly, so an unchanged source does
not allocate the frontend or repeat semantic analysis.

The paired benchmark showed a real HTTP `GET /health` from the selected
artifact with no compiler phases. The remaining source-cold gap is therefore
not caused by late complete-cache admission when a valid artifact exists; it
is the first source-to-artifact transition and the application startup graph.

The selector remains fail-closed: an invalidated graph is rejected and returns
to source compilation instead of silently executing a stale artifact.

## Source-cold measurement correction and current root cause -- 2026-09-22

The startup trace previously encoded the aggregate initializer count as
`duration_ms`. A value such as `55` therefore looked like a 55 ms phase even
though it meant 55 initializer records. The event is now named
`metric.vm.initialize.aggregate-filter.count`; benchmark phase analysis must
exclude `metric.*` events from timing totals.

With an isolated, schema-provisioned VJBlog run, the corrected source-cold
trace measured approximately 24.9 ms for semantic analysis and 11.2 ms for
bytecode generation. The large remaining cost is inside the first VM execution
and the first HTTP readiness path: `vm.top-level.run` was about 277 ms and
`listener.ready` occurred at about 237 ms. The largest deferred bodies included
`registerReadRoutes`, `buildBlogApiApplication`, `apiRequestGuard`, and
`appHealthState`. This proves that the primary remaining cold-start defect is
not aggregate initializer filtering or lack of JIT; it is repeated source-owner
admission and lazy body materialization on the startup route graph.

The next implementation owner is therefore the startup route/provider graph.
The compiler must persist an authenticated first-listener function set, and the
runtime must restore that set in one batch before application initialization.
The set must include route registration, health/readiness, configuration,
database readiness, and async resume bodies, while leaving request-only route
handlers deferred. Measuring only parse/semantic/bytecode phases is insufficient
because the current source-cold gap is dominated by `vm.top-level.run`.

## Function-profile publication and application-closure evidence -- 2026-09-22

The startup function profile previously allowed a short-lived process to save
its partial observation after listener readiness. That could replace a complete
profile with a one- or two-request sample and make later launches regress into
first-request materialization. Publication now requires the bounded request
window to close. A complete four-request sample followed by a one-request run
preserved the profile at 75 records.

Function-level execution evidence also separates the remaining cost from the
frontend. A source-cold VJBlog run measured approximately 24--25 ms semantic
analysis, while the application execution boundary contained roughly 240--250
ms. The largest managed activations were `startApiApplication`,
`buildBlogApiApplication`, route registration, configuration validation, and
the first `postsListAsync` request. A minimal Hello World source run completed
in roughly 10--30 ms with cache disabled. The current defect is therefore the
application startup closure being executed and materialized inside the VM
startup transaction, not a universal VJ parser or VM creation cost.

The architectural owner must now move immutable route/module state into the
startup image and leave only environment-dependent validation, database handles,
and listener handoff in `__vj_deserialize_main`. A broad Router prewarm is not
an acceptance fix because it compiles unrelated request handlers and does not
change the startup ownership boundary.

## Full source prehydration negative control -- 2026-09-22

An explicit `VJ_RUN_PREHYDRATE_APPLICATION=1` A/B was run against the same
isolated VJBlog source lane. Full application prehydration reduced the measured
`vm.top-level.run` interval from approximately 178 ms to 115 ms, but increased
time to ready from approximately 239 ms to 360 ms. The source hydration work
therefore costs more than the demand-driven path when it is placed before the
listener, even though it removes some later materialization.

This is a required negative control: “hydrate everything earlier” is not an
accepted startup optimization. The implementation must derive a minimal,
authenticated startup-owner closure containing only configuration, validation,
route registration, listener admission, and readiness handlers. Request-only
handlers and their source owners remain outside that closure. The closure must
be persisted in the startup image so the source compiler is not asked to
rediscover it on every cold process.

## Profiled startup-owner admission A/B -- 2026-09-22

With a valid 75-record startup function profile, exact profiled source-owner
admission reduced `vm.top-level.run` from approximately 284 ms to 184 ms in a
four-request source run. This proves that the persisted function feedback
identifies real startup work rather than merely recording diagnostic noise.
However, time to ready changed from approximately 250 ms to 256 ms because
the profiled hydration itself still runs on the source/VM startup path.

The result rejects both extremes: demand-driven admission leaves too much
work in top-level execution, while foreground profiled admission moves that
work before readiness. The correct owner is a startup image producer that
materializes the profiled closure once and a runtime restore path that maps it
without reparsing or re-running source-owned hydration. Profile feedback must
select image contents; it must not be the runtime operation that constructs
those contents on every process launch.

## Ordinary `vj run` source-free selector proof -- 2026-09-22

After removing stale diagnostic processes that had kept an old
`compiler-service` and `vj run` instance alive for more than six hours, the
ordinary product command was executed without cache-disabling environment
variables:

```text
vj run vjblog/api.vj
```

The launcher selected the validated adjacent startup artifact and entered the
runtime directly. The child output contained the application configuration,
validation, listener admission, and HTTP request records, but no parse,
semantic-analysis, IR-generation, or bytecode-generation phase. A real
`GET /health` request returned HTTP 200 and reported `schema_ready=true`,
`connected=true`, and the expected VJBlog data counts. This proves the
ordinary command now has a working source-free artifact path; it is not merely
a benchmark-only selector.

The earlier `HTTP listen failed` result was caused by the stale process
occupying port 3101 and is recorded as test-environment contamination, not a
runtime performance result. Future startup comparisons must assert that no
prior VJ process owns the selected port before measuring readiness. The source
cold path remains a separate owner and still requires the startup-image closure
work described above.

## Clean source-cold dependency initialization trace -- 2026-09-22

An isolated one-request source-cold run with the cache disabled reproduced
`timeToReady` at approximately 347.9 ms. The frontend remained bounded:
semantic analysis completed in approximately 24.8 ms and IR/bytecode
generation completed in approximately 6.5 ms. The dominant post-frontend
interval was VM dependency admission and startup execution: 55 installed
standard-library initializer bodies were published and materialized, repeated
metadata registry admissions occurred for the dependency graph, and listener
readiness was reached at approximately 311.5 ms. The first successful request
completed at approximately 330.3 ms.

This trace changes the implementation priority. The source compiler is not the
primary cold-start owner for this application. VJ is paying to reconstruct
runtime-independent standard-library/module state that the installed aggregate
already owns. The correct fix is a trusted aggregate startup-state snapshot or
equivalent precomputed initialization archive, restored before application
execution; moving these 55 initializers to background work without preserving
their registration ordering is not valid. The existing linked-image path
proves that this state can be avoided on a warm ordinary `vj run`, while the
source-cold path still lacks that restore boundary.
## Cache producer lifecycle and artifact-switch root causes — 2026-09-22

The artifact-selection regression exposed two independent defects in the
startup contract:

1. The detached module-cache producer waited for
   `VJ_STARTUP_PROFILE_READY_FILE` for up to 60 seconds even when the
   foreground command was an ordinary non-listening CLI program. Such a
   process can never publish `listener.ready`, so the producer remained alive
   and kept `.prewarm.lock` active. The producer now exits the readiness gate
   when its foreground parent has exited and it has been reparented to the
   system supervisor; listener-based runs still retain the readiness gate.
2. `VJ_RUN_AUTO_IMAGE=0` accidentally disabled split module-cache admission
   and metadata loading because both paths called `run_auto_image_enabled()`.
   Startup-image production and persistent bytecode-cache consumption are
   separate artifact classes. The module-cache paths now use the cache switch
   and read-only policy instead of the image switch.

The focused artifact-selection test was also corrected to synchronize at the
actual entry-specific `*/.prewarm.lock` publication boundary before asserting
warm cache reuse. Remaining failure investigation must distinguish selector
validity from cache publication timing; a source fallback while that lock is
live is expected, but a completed manifest must be selected without frontend
re-entry.

## Async continuation baseline investigation — 2026-09-22

The isolated prepared `/api/posts` benchmark produced a continuation trace for
`posts.vj::listPublicSummaryPageWithTotalResultAsync$asyncBody` with a valid
baseline entry at resume offset `87370`, but the entry was not selected. The
previous owner-side condition rejected every continuation whose function had a
later possible suspend boundary, even though the baseline executor already
reports a later await through `await_suspended`, parks the active owner task,
and returns control to the normal subscription path.

The rejection was removed so exact bytecode-boundary baseline entries can be
attempted for multi-await bodies. ReleaseFast build,
`testDbAsyncTypedState.vj`, and `testVmAwaitMultiResumeReuse.vj` pass. A
prepared c=64 `/api/posts` run also validated 100/100 bodies and returned 100
HTTP 200 responses. The trace still shows the continuation entry as not
executed, so this is an identified and partially corrected owner path, not a
completed JIT item. The next proof must explain why the resumed call remains
unselected after the guard removal, then demonstrate baseline execution and
compare c=1/4/16/64 against the Node control without a correctness regression.

## DB continuation profile — 2026-09-22

`VJ_HTTP_PROFILE=1` was used on the isolated prepared `/api/posts` workload.
The database worker itself is not the dominant remaining cost: at concurrency
1, the first query measured approximately `queue=0.046 ms`,
`worker=0.093 ms`, and `owner-after=0.230 ms`; reused requests measured roughly
`worker=0.001 ms` and `owner-after=0.020--0.039 ms`. At concurrency 16, owner
completion wait rose to approximately `0.04--0.62 ms` while worker execution
remained about `0.001--0.002 ms`.

The same profile showed zero managed materializations on the native frame path,
but the VJ handler still performs twelve per-column result reads and constructs
a typed row object for every returned post. Therefore the next performance
owner is the VM continuation/row-projection boundary, not SQLite execution or
libuv worker capacity. Any optimization must be a general typed detached-row
API or a verified mid-tier field-load specialization; a vjblog-only fused
projection is not accepted.

## Typed-row implementation cross-check — 2026-09-22

The source and compiler audit found that VJ already has a general typed DB-row
lowering, not merely an application-specific optimization: the bytecode
emitter can produce `BC_A_PUSH_DB_ROW`, the baseline compiler has an entry for
that opcode, and the LLVM backend has direct typed-row and typed-row-stream
paths. Therefore the next task is not to invent a second row API. It is to
prove why the prepared VM execution of the async handler does not activate the
existing lowering at the continuation boundary, or why its materialization
still falls back to per-column loads.

This distinction prevents an invalid redesign: adding another fused vjblog
projection would duplicate an existing language/runtime contract. The owner
audit must instead connect typed-row metadata, continuation baseline entry,
and detached-result storage across interpreter, baseline, mid-tier, and native
paths, with counters showing which path executed.
## Startup capability registration root cause — 2026-09-22

An opt-in `VJ_STDLIB_PROFILE=1` trace was added around the VM standard-library
registration gates and run against `examples/demos/hello.vj` in a ReleaseFast
build. The program does not use the network module, yet the default VM profile
registered all enabled capability groups, including `VJ_VM_STDLIB_NET`.

Observed registration time for the network group alone was approximately
7.211 ms. The remaining groups also ran for the same minimal program. This is
direct evidence that capability gates are not demand-driven: the default
configuration selects `VJ_VM_STDLIB_ALL`, and the application/startup defaults
copy that value.

The safe fix is not to change the default to an arbitrary small mask. Existing
compiled artifacts do not yet carry a required-capability contract. The owner
task is therefore:

1. derive the required capability mask from the compiler's resolved native
   references;
2. serialize and authenticate that mask in the linked artifact/startup image;
3. select that mask before VM creation;
4. reject an artifact whose required capability is unavailable, with a named
   diagnostic; and
5. retain an explicit all-capabilities mode for tooling and compatibility
   tests only.

Until this contract exists, `VJ_VM_STDLIB_ALL` remains a correctness-preserving
default but is a confirmed startup performance defect.

## Capability-mask linked-artifact verification — 2026-09-22

The first real linked artifact was generated through the VJBlog compiler
service, not through a source-only `vj run` path. Running that artifact with
`VJ_STDLIB_PROFILE=1` registered the selected groups only:

```text
0x1  0x2  0x4  0x8  0x10  0x40  0x80  0x200
0x800 0x1000 0x2000 0x4000 0x8000 0x10000 0x20000 0x40000
```

The groups absent from the trace included collections, regex, bytes, GC,
socket, host, mailbox, and reflection. The process then reached the VJBlog
listener and failed only because the fixed port was already occupied. This is
strong evidence that the new artifact-derived mask is being consumed before VM
registration; it is not yet a full performance acceptance because the server
must be rerun on a clean port and compared with the legacy `ALL` and Node
controls.

The observed mask also exposed a design limitation: selecting by imported
stdlib source modules is conservative and can over-register a group when a
module contains unused exports. The next refinement is compiler-resolved
native-reference collection, while keeping the manifest mask as the
authenticated runtime contract.

The artifact was then migrated into an isolated runtime root and started on
port 3317. It reached `Server listening at http://0.0.0.0:3317`, and a real
`GET /health` returned HTTP 200 with a valid database/schema payload. This
closes the correctness portion of the new capability-selection path. The
performance delta against the old `ALL` mask and Node remains a separate open
benchmark item.

## Capability-mask startup A/B on a real VJBlog artifact -- 2026-09-22

The same linked artifact, binary, runtime root, database, and VJBlog entrypoint
were started twice on clean ports. The only intentional variable was the
standard-library capability mask:

| Run | Selection | Groups registered | Sum of registration traces | Readiness |
|---|---|---:|---:|---|
| A | authenticated artifact-derived mask | 15 | 1.552 ms | `GET /health` HTTP 200 |
| B | explicit diagnostic `0x3ffffff` (`VJ_VM_STDLIB_ALL`) | 26 | 0.185 ms | `GET /health` HTTP 200 |

This result is not a valid claim that registering all capabilities is faster.
Run A was the first process after the ReleaseFast rebuild and therefore paid
first-touch/linker/cache effects; Run B was the second process. The result does
prove three narrower facts: the artifact mask is consumed before VM
registration, both configurations preserve real VJBlog/SQLite readiness, and
capability registration is not the dominant startup cost in this warm-cache
sample. A fair startup benchmark must randomize run order, repeat each arm,
separate process/image creation from registration, and include source cold,
linked cold, linked warm, and Node controls.

The next owner is therefore not another registration micro-optimization. The
main unresolved startup cost must be measured at the boundary between process
startup, artifact loading, VM construction, module hydration, and server
readiness. The capability mask remains required for correctness and for future
minimal-image work, but it is not yet the explanation for the large observed
VJ-versus-Node startup gap.

## Prepared-image package portability and clean-launcher acceptance -- 2026-09-22

The clean-launcher gate initially failed before it could validate the runtime.
The package fixture copied live `.compiler-service` Unix sockets and stale
generated `api.vjimg`/manifest files from the source checkout. The stale
prepared manifest contained absolute paths from the original checkout, so the
launcher correctly rejected it and fell back to the source/VM path. The gate
also required the stdout string `Prepared artifact:`, which is not a stable
contract when `vj` is a lightweight launcher delegating execution to
`vj-server`.

The root test-fixture repair excludes service state and generated VJ artifacts
from the staged package. The direct-run assertion now uses the startup trace as
the authority: it requires `deserialize-main` and
`module.initialize.skipped`, rejects `source.parse`, `semantic.analysis`,
`ir.generate`, and `bytecode.generate`, and does not depend on a banner.

After rebuilding the Debug artifact, the complete gate passed:

```text
VJBlog clean launcher: PASS
staged package, migration, listener, real request, graceful shutdown
```

This closes one concrete source-main re-entry defect in the acceptance path.
It proves that a fresh package's prepared image can be selected by direct
`vj run` even with `VJ_RUN_CACHE=0`, without replaying source compilation.
It does not eliminate the separate first-time image-production cost; that
cost remains a build/deployment concern and must stay outside the steady-state
source-free startup measurement.

## Prepared VJBlog startup phase attribution -- 2026-09-22

The ReleaseFast prepared benchmark was run with one round, one client, five
requests, a real SQLite fixture, and an opt-in startup trace. It reached the
first successful readiness response in **48.66 ms**, served all five requests
with HTTP 200, and measured **1,607 requests/second** for this small sample.
The trace reached `listener.ready` at approximately **26 ms**; the remaining
time includes process/client readiness polling and request setup.

The largest trace phases were:

| Phase | Duration |
|---|---:|
| `deserialize-main` aggregate | 23.868 ms* |
| `vm.load.module` | 6.732 ms |
| prepared-image checksum | 5.903 ms |
| `vm.load.metadata` | 4.966 ms |
| prepared-state deserialize | 0.818 ms |
| startup state restore | 0.692 ms |

`deserialize-main` is a lifecycle interval, not a startup-only interval. In a
long-lived server it begins before the listener handoff and returns only when
the listener exits. A direct traced `vj run` confirmed this: the listener was
ready at 26.348 ms, while `deserialize-main` returned 7.368 seconds later
after the process was terminated. Therefore the 23.868 ms value above is not a
valid startup bottleneck and must not be optimized as if it were one.

The corrected optimization order is: measure to `listener.ready`, then
separately measure process-local configuration/schema validation, listener
activation, and post-ready request work. Standard-library capability
registration is not the dominant prepared-startup cost, and current evidence
does not justify redesigning `deserialize-main` yet. Any future snapshot split
must preserve the existing live-resource rejection and resource-rehydration
contracts.

The VJBlog entry now emits trace-only markers around configuration completion,
database/schema validation, and restored-versus-cold listener handoff. The
clean-package acceptance was rerun after this instrumentation and still
passed. The next measurement must use a newly generated prepared image so the
markers are present in the restored graph; no timing credit is assigned until
that trace is captured and compared with the startup boundary rather than the
long-lived `deserialize-main` aggregate.

\* The aggregate is retained for lifecycle accounting only; startup acceptance
uses `listener.ready`, not `deserialize-main.return`.

## Source-cold VJBlog versus Node-equivalent -- 2026-09-22

The shared benchmark harness was run with one round, one client, five
requests, keep-alive enabled, ReleaseFast VJ, and the same SQLite fixture.
The source lane explicitly disabled adjacent artifacts and the persistent run
cache; the Node lane launched the equivalent server as a fresh Node process.

| Lane | Time to first readiness | RSS | Throughput sample |
|---|---:|---:|---:|
| VJ source-cold | 975.08 ms | 556.3 MB | 30.54 req/s |
| Node-equivalent | 108.40 ms | 70.6 MB | 1,943.38 req/s |
| VJ prepared image | 48.66 ms | 77.3 MB | 1,607.39 req/s |

The VJ source-cold trace attributes the compiler-side cost to semantic
analysis (**303.01 ms**), IR generation (**228.44 ms**), and bytecode
generation (**52.21 ms**). The remaining VM/application path was about
**592 ms**, including cold route/application construction and lazy body
materialization. All five VJ requests returned HTTP 200, so this is a valid
performance gap rather than a failed readiness lane.

This gives the exhaustive optimization order:

1. Make the normal unchanged `vj run app.vj` path consume a valid prepared or
   linked artifact before entering the frontend; the prepared result is already
   faster than the Node sample.
2. Replace whole-closure source semantic/IR work with dependency-keyed,
   relocatable compiler state that can be reused on the first launch after a
   source change. The current 531.45 ms semantic-plus-IR total is the largest
   compiler-owned source gap.
3. Move cold route/application construction behind a persisted immutable
   application graph or compact route plan, while retaining process-local
   database and socket activation. The current approximately 592 ms
   VM/application bucket must be split before changing it.
4. Only after those owners are closed, compare request throughput at c1/c4/c16/c64;
   the one-client source-cold throughput is contaminated by startup and is not
   a valid claim about steady-state VM speed.

This evidence prevents two incorrect fixes: removing semantic analysis without
replacing its type-identity contract, and deleting process-local validation
from prepared startup merely to improve a misleading lifecycle timer.

The source-cold benchmark also confirms why the default launch policy must
promote validated artifacts aggressively: the same application is **975.08 ms**
from source but **48.66 ms** from a prepared image. The artifact lane is not a
benchmark-only optimization; it is the only currently measured path that beats
the Node readiness control. The remaining product work is to make artifact
production/reuse transparent and reliable for ordinary `vj run app.vj`, then
reduce the first-run compiler cost through persistent semantic/IR state rather
than forcing users to invoke a separate build command.

## Duplicate startup-owner repair -- 2026-09-22

The source-cache experiment exposed a concrete publication failure after
deferred bodies completed: the startup linker received the same canonical
module owner through multiple lazy-import paths and rejected the graph with
`Duplicate canonical function identity`. This prevented post-run linked-image
and cache publication and could leave a source run with no reusable next-launch
artifact.

The root fix is in `src/main.cpp`: startup graph admission now deduplicates
lazy-loaded modules by canonical source path before linking, while still
filtering installed-aggregate-owned standard-library modules. It does not
weaken the linker uniqueness invariant; it removes duplicate handles for one
owner before the invariant is checked.

After rebuilding ReleaseFast, the same source-cache benchmark completed with
HTTP 200, clean shutdown, and no duplicate-canonical-identity failure. The
one-request run still took 2.218s because the cache producer compiled 51
modules and reported high IR worker time. This repair closes a correctness and
artifact-publication defect; it is not yet a Node-parity performance result.
The next owner is preventing that producer's full-graph IR work from delaying
the first source run.

## Source-cache foreground graph admission repair -- 2026-09-22

The next trace identified why the previous producer repair did not reduce
readiness. `run_has_cached_module_graph` was initialized from the existence of
the entry manifest alone. A stale or partially published manifest therefore
looked like a usable graph and routed the foreground source process into
`run_materialize_module_bytecode_cache`, rebuilding the entire 51-module VJBlog
closure before the first listener.

The root fix is in `src/main.cpp`: manifest presence no longer establishes
graph readiness. A verified source-free graph is admitted by the cache-hit path;
otherwise source execution remains entry-first. Explicit pack seeding and watch
bootstrap can still set graph readiness after they establish a real graph.

The follow-up trace also found a lifecycle defect: an unprofiled lazy source
run started the full-graph producer synchronously after the server returned,
which made the benchmark wait for the producer and could force shutdown. Lazy
imported applications now pass through the producer's post-readiness detached
mode. The producer waits for the listener-ready marker and is no longer part of
the foreground startup or shutdown boundary.

Evidence after ReleaseFast rebuild:

| Measurement | Before repair | After repair |
|---|---:|---:|
| Source-cache listener readiness | 2,189--2,265 ms | **392.52 ms** |
| Foreground module-pack materialization | ~2,060 ms, 51 modules | **absent** |
| Foreground IR generation | full-graph worker work | **0.62 ms** entry IR |
| Foreground bytecode generation | full-graph worker work | **6.98 ms** entry bytecode |
| HTTP result | 200 | **200** |
| Shutdown forced | first lifecycle control forced | **false** |

The clean-package acceptance check also passed:

```text
python3 scripts/checks/product/vjblog/check_vjblog_clean_launcher.py
VJBlog clean launcher: PASS (staged package, migration, listener, real request, graceful shutdown)
```

This closes two startup owners: stale-manifest admission and synchronous
producer coupling. It does not yet close the full objective. The remaining
major gap is the first source launch itself: the current source-cold path still
needs semantic/IR reuse or a trusted relocatable application image so ordinary
`vj run app.vj` can approach the Node startup boundary without a prior build.

## Warm source-free run-cache comparison -- 2026-09-22

The normal `run-cache` lane was measured separately from the source-first lane
with one request and one client against the same VJBlog fixture:

| Lane | Time to ready | RSS | Throughput sample | HTTP |
|---|---:|---:|---:|---:|
| VJ run-cache/source-free | **124.78 ms** | 41.7 MB | 1,221 req/s | 200 |
| Node-equivalent control | 108.40 ms | 70.6 MB | 1,943 req/s | 200 |

The VJ trace shows the remaining warm-start owners are artifact/process
boundaries rather than source compilation: artifact load 4.75ms, VM module load
8.06ms, prepared-state deserialization 1.46ms, and listener readiness 0.42ms.
The long `deserialize-main` interval remains a lifecycle interval and is not
used as the startup boundary; acceptance uses listener readiness.

This establishes a meaningful intermediate product invariant: after the first
source run publishes a valid source-free artifact, ordinary `vj run app.vj` is
already within 16.38ms of the Node readiness sample and does not enter parse,
semantic analysis, IR generation, or bytecode generation. The remaining
source-first gap is therefore an application-graph snapshot problem, not a
general VM dispatch problem.

## Minimal source-first control measurements -- 2026-09-22

To separate language/runtime startup from application construction, the same
ReleaseFast executable was run with adjacent artifacts and the run cache
disabled:

| Program shape | Total runtime | Semantic | IR | Bytecode | Result |
|---|---:|---:|---:|---:|---|
| `examples/demos/hello.vj` | **2.05 ms** | 0.29ms | 0.24ms | 0.06ms | succeeded |
| `examples/demos/importAliasTest.vj` | **76.64 ms** | 23.60ms | 37.12ms | 2.29ms | succeeded |
| VJBlog API source-first lazy | **392.52 ms** listener-ready | 25.03ms | 0.62ms | 6.98ms | HTTP 200 |

The controls rule out a universal frontend or VM startup defect. The dominant
source-first cost is specific to the application's imported framework and
route/application graph: VJBlog executes route registration, middleware graph
construction, configuration checks, and lazy body materialization through the
VM before `listener.ready`. The correct next redesign is a relocatable
application-graph snapshot/route-plan contract that can be restored before
those VJ calls, while leaving environment, database, socket, and validation
effects process-local.

## Fresh source-first and restored-startup measurements -- 2026-09-22

After the cache publication repair, a ReleaseFast VJBlog API source-first run
was measured with one request and concurrency one:

| Boundary | Measurement |
| --- | ---: |
| Source-first time to listener readiness | **421.86 ms** |
| Semantic interface-pack work | about **19 ms** |
| Semantic analysis | **26.54 ms** |
| Source-owned implementation hydration | **177.02 ms** |
| IR generation | **9.03 ms** |
| Bytecode generation | **0.11 ms** |
| HTTP result | **200** |
| Forced shutdown | **false** |

The trace contains 55 aggregate initializers and still materializes the
application/framework bootstrap graph before `listener.ready`. The dominant
source-first owners are therefore not bytecode emission or dispatch: they are
source-owned implementation hydration and VM execution of application
bootstrap/route registration. JIT or OSR cannot remove this cost because it
occurs before stable request hotness exists.

The restored prepared-image trace reaches listener readiness in roughly **25
ms** after artifact admission, with mmap/checksum/deserialize and restore
boundaries visible separately. The benchmark's outer process time can be much
larger when it first creates the prepared image; that image-production cost is
not a valid restore-startup measurement.

This narrows the next implementation owner: promote the existing snapshot
boundary from the VJBlog-specific prepared path into a generic relocatable
application-graph artifact containing immutable implementation indexes, route
records, middleware topology, and handler identities. Restore must rebind VM
ownership and process-local resources without replaying source-owned bootstrap
calls. The existing route artifact is currently a native integrated-plan
validation/write path; it is not yet the generic source/VM snapshot consumer
needed to close this gap.

## Fresh default-lane comparison -- 2026-09-22

The current benchmark was also run with the source lane's eager/debug control
to isolate the cost that the ordinary lazy policy is designed to avoid. That
control reached listener readiness in **421.86 ms**, returned HTTP 200, and
shut down gracefully. Its trace recorded about **177 ms** of source-owned
implementation hydration and about **150 ms** of VM top-level application
execution. This is intentionally not treated as the final default-lane
number: `vj run` defaults to lazy bytecode unless `VJ_RUN_LAZY_BYTECODE=0` is
explicitly supplied.

The restored prepared-image path reached listener readiness in roughly **25
ms** after artifact admission. This gap is the direct quantitative case for
automatic, validated promotion of a source run into a relocatable application
snapshot. The current automatic linked image removes frontend work but still
replays application bootstrap; only the prepared application-graph boundary
removes that replay.

## Snapshot design constraints from V8, Node.js, and Java CDS -- 2026-09-22

The external implementation research confirms that the next redesign must be
an explicit two-part snapshot, not an attempt to serialize a live server:

- [V8 custom startup snapshots](https://v8.dev/blog/custom-startup-snapshots)
  serialize the engine heap and initialized self-hosted code, but reject
  external interactions such as embedder callbacks and external backing
  stores.
- [Node's `v8.startupSnapshot`](https://nodejs.org/api/v8.html) provides a
  deserialize-main callback and serialize/deserialize callbacks specifically
  to release non-serializable resources and reacquire them after restore.
  Node's documentation also limits snapshots to a single entrypoint; user-land
  code must be bundled into that entrypoint.
- [Java CDS/AppCDS](https://docs.oracle.com/en/java/javase/25/vm/class-data-sharing.html)
  memory-maps trusted read-only class metadata and selected application class
  data, while process-local state remains outside the archive.

The direct VJ mapping is now normative:

1. Snapshot-safe: immutable route records, middleware topology, handler
   identities, type metadata, constants, and compiled/lazy function indexes.
2. Restore-time: VM ownership tables, function pointers/continuations,
   environment-dependent settings, and GC/runtime registries.
3. Process-local: sockets, database connections, file descriptors, timers,
   worker-pool state, random/time values, and external callbacks.
4. Invalidated by: source/API fingerprints, compiler/runtime ABI, target
   architecture, standard-library capability set, route-generation, and any
   captured configuration value that is not explicitly re-applied at restore.

This is why `__vj_prepare` must not capture a live DB/socket or a timestamp,
and why the current VJBlog `__vj_deserialize_main` handoff is the correct
shape. The missing piece is a generic compiler/runtime artifact for the
application graph, so source-first startup can restore route construction
without requiring a framework-specific handwritten workaround.

## Run-cache publication race and profile fallback repair -- 2026-09-22

The default cache verifier exposed a separate correctness race after the
foreground graph-admission repair. A cold imported run published an entry-only
linked artifact into the authoritative manifest before the detached module
producer had emitted the dependency artifacts. The next process accepted that
manifest, loaded one function and zero dependency initializers, and failed with
an undefined cross-module binding. This was not a bytecode serializer defect;
the artifact was published before its ownership closure existed.

The root fixes are in `src/main.cpp`:

- an invalid or absent startup profile now falls back to ordinary complete
  module prewarm instead of terminating the producer before artifact
  publication;
- imported programs no longer publish the foreground entry-only artifact as a
  warm manifest; manifest publication is deferred until the complete
  authenticated module graph has been linked and written.

ReleaseFast verification now passes the repository's default-cache contract:

```text
VJ_ARTIFACT_ROOT=<ReleaseFast artifact root> \
  python3 scripts/checks/stages/check_stage12_2_default_cache_reuse.py
verified default vj run cache reuse: cold source compile, warm cache hit
without compiler phases, explicit cache-disabled negative control, VM/native parity
```

This closes the observed warm-cache initializer/binding failure and proves that
the ordinary cache lane can transition from cold source execution to a warm
source-free run without re-entering compiler phases. It does not close the
larger source-first startup objective: VJBlog still requires a relocatable
application-graph snapshot to avoid constructing its framework graph before
listener readiness.

## Current startup measurement and producer boundary -- 2026-09-22

The current ReleaseFast measurement was repeated after the launch-spec
ownership fix. The source-cold VJBlog lane reached the first successful HTTP
response in approximately **415 ms**. The startup trace attributed roughly
**40 ms** to source frontend and bytecode generation, while
`vm.top-level.run` occupied approximately **200 ms**. This confirms that the
dominant source-cold owner is application bootstrap execution and lazy function
materialization, not the parser or semantic analyzer.

The same workload restored through a valid prepared image reached readiness in
approximately **61 ms**. The Node control reached readiness in approximately
**106 ms**. The prepared image therefore already satisfies the required startup
performance direction; the unresolved product defect is that a normal first
`vj run app.vj` does not reliably produce and consume that image on the next
launch while a long-lived listener remains alive.

The prewarm producer also exposed a process-model defect. Calling the existing
`fork()` producer from a multi-threaded listener callback can inherit runtime
and event-loop state and caused multi-second readiness regressions. The launch
spec is now an owning value, but the remaining implementation requirement is
to execute it through an independent scheduler and `posix_spawn`/equivalent
process creation boundary. A listener callback must never perform a blocking
fork, compiler wait, or image publication transaction.

The first implementation slice is now in `src/main.cpp`: profile-only detached
producers use `posix_spawn` with an explicit environment snapshot and log file
actions, while the producer waits for readiness in its own process. Ordinary
short-lived CLI runs do not opt into that asynchronous profile-only lane and
retain the synchronous publication boundary. ReleaseFast build, default-cache
reuse, startup-image clean-process restore, and `git diff --check` all pass
after this change.

The first-run admission condition is now tied to the actual application
lifecycle contract. An imported entry with both `__vj_prepare` and
`__vj_deserialize_main` may start the producer before VM execution even when
no startup profile exists; ordinary imported scripts still require an explicit
detached profile lane. This removes the first-run circular dependency in which
the producer required a profile that could only be created after the first
server had already run.

The real VJBlog closed-loop reproduction then found and fixed a direct entry
relink ownership bug: the first `--prepare-entry-cache` relink call omitted the
authenticated canonical entry filename, so it failed with
`Relink has no authenticated canonical CLI entry module` after compiling all 51
modules. Passing the entry identity through that call fixed the producer.

Evidence from the retained run root:

- first source launch spawned the producer with `posix_spawn` before VM startup;
- the producer compiled 51 modules and published both linked and prepared
  startup images plus the entry cache;
- a subsequent ordinary `vj run vjblog/api.vj` reached listener readiness in
  approximately **107 ms**;
- its startup trace contained `startup.image.prepared.mmap`,
  `startup.image.prepared.header`, `startup.image.prepared.checksum`, and
  `startup.image.prepared.deserialize`, with no source frontend phases.

## Source-cold versus ordinary-run recheck -- 2026-09-22

A fresh ReleaseFast benchmark separated the product command from the explicit
source-cold control. The source-cold lane reached readiness in **390.6 ms**.
Its trace showed approximately **166 ms** in source-owned implementation
hydration and approximately **204 ms** in VM top-level execution; parsing took
approximately **0.35 ms**. The source-cold gap is therefore not a lexer/parser
problem. It is the cost of constructing the application implementation graph
and executing the bootstrap path without a reusable artifact.

The ordinary `default` lane reached readiness in **57.5 ms** and selected a
prepared startup image. Its restored startup trace completed in approximately
**51 ms**, with no source frontend phases. The prepared-image request path
returned all six control requests successfully at concurrency 1, with a
measured application throughput of approximately **536 requests/second** in
that short run. A separate cache-reuse run restored the same image in roughly
**31 ms** inside the child process and measured approximately **1,199
requests/second** for six requests; the larger reported readiness included
artifact preparation outside the restored child path.

The direct Node-equivalent control was also launched against the same migrated
SQLite fixture and returned successful `/health` and `/api/posts` responses.
The benchmark matrix must still collect a clean, automated Node startup and
throughput result for every concurrency level; these short controls are
correctness checks, not a completed comparison matrix.

This evidence changes the next implementation priority: preserve the fast
ordinary artifact lane, then remove the source-cold foreground hydration and
bootstrap cost by making the first source run publish a valid application
snapshot without requiring the listener process to wait for the full graph.
The result must be verified by a clean-process second launch and by the full
Node/VJ concurrency matrix, not inferred from a single warm run.
## Mixed sync/async VJBlog source-cold failure recheck -- 2026-09-22

The source-cold VJBlog workload still has a correctness failure under mixed
`/health`, `/api/posts`, and `/api/metadata` traffic at concurrency 4. The
failure is not a SQLite file or SQL execution failure: `VJ_DB_DEBUG=1` records
correct schema and count rows immediately before the HTTP response is built.
The failing response can contain a partially preserved aggregate, for example
`requiredTablesPresent=true` and `adminUserCount=1` while
`schemaVersion=0` and `siteTitlePresent=false`.

The failure reproduces after both the synchronous and asynchronous health
paths are exercised, while a health-only source-cold workload remains stable.
This narrows the owner to the VM/native value boundary or aggregate field
binding after an asynchronous route continuation, not SQLite or listener
readiness. A detached-result experiment for synchronous queries did not remove
the failure and was reverted; no workaround was retained.

Required next root-cause check: trace the `SchemaHealthState` return value and
its field reads across the async continuation boundary, then audit aggregate
return storage, field-index metadata, and response JSON conversion for shared
or recycled state. Do not mark the source-cold concurrency gate complete until
the mixed workload is correct at 1/4/16/64.

Follow-up evidence after restoring the route-table arity -- 2026-09-22:

- Mixed source-cold VJBlog at concurrency 4 completed 20/20 HTTP 200 requests.
- The prepared-image lane completed 20/20 HTTP 200 at concurrency 1/4/16/64;
  observed readiness was 441.98/45.46/35.85/36.75 ms and throughput was
  1,795/2,169/2,865/2,717 requests per second.
- The source-cold run still includes a full source compile after the diagnostic
  VM change and measured about 994 ms to readiness; this is not comparable to
  the prepared-image result and remains an open cold-start performance gate.
- The earlier `/api/posts` 404 was caused by an experiment rollback leaving
  `replaceAsyncRouteBatch` with ten method entries for eleven paths/handlers;
  the route-table arity is now restored and the failure no longer reproduces.

Cache-boundary measurement with one fixed dependency cache root:

- First source run with an empty cache: readiness was about 2.58 s and all
  20/20 requests returned 200. The startup trace attributes the dominant cost
  to module-pack materialization and full source-owned compile/IR work.
- A second source run reusing that exact cache root reached readiness in about
  65.9 ms and all 20/20 requests returned 200 at concurrency 4.
- The prepared-image lane reached about 45.5 ms at concurrency 4.

This separates the remaining Node gap: warm source/cache execution is already
near the prepared-image lane, while a genuinely empty source cache still pays
the full module-pack and IR construction cost. The next owner is the compiler
module-pack/IR cache, not the HTTP listener.

Cold-start control and initializer boundary -- 2026-09-22:

- With the source lane's lazy-bytecode policy enabled and cache disabled, the
  VJBlog command reached readiness in about 387 ms for one request; the Node
  control reached readiness in about 90 ms. VJ returned 200 in both controls.
- The VJ trace showed roughly 35 ms for parse/semantic/IR/bytecode generation,
  followed by VM startup and a 55-initializer aggregate before the listener
  became ready. This makes module initialization a separate measured owner,
  not evidence that the frontend alone is slow.
- `run_initializers` now resolves each authenticated initializer through the
  VM global boundary and invokes the resulting callable value directly, rather
  than entering the name-based `vj_vm_call` wrapper for every initializer. The
  artifact name, order, error code, and public ABI behavior are unchanged.
- The normal ReleaseFast build was blocked by the host's macOS 27.0 SDK
  `libSystem.tbd`/`libc++.tbd` architecture parsing failure while probing the
  external CAF build. The same source completed a ReleaseFast build with
  `-Dl5_sanitizer_minimal=true`, which excludes only that optional CAF build;
  full runtime benchmark verification after this change remains pending a
  normal SDK-compatible build.

Artifact-selector deletion and remeasurement -- 2026-09-22:

- A complete ReleaseFast build succeeded with the Xcode 26.4 SDK selected
  explicitly through `SDKROOT` and `DEVELOPER_DIR`.
- The new source-fast binary no longer entered foreground module-pack
  materialization merely because optional artifacts existed.
- It also skipped the duplicate detached module-cache producer when automatic
  startup-image publication was enabled. A five-request source-cold VJBlog
  run then reached readiness in 475.75 ms and returned 5/5 HTTP 200 responses.
- The matching Node control reached readiness in 110.89 ms and returned 5/5
  HTTP 200 responses. The gap remains open, but the measurement is now against
  the corrected default source path rather than a producer-contended path.

Second metadata-admission root-cause fix and remeasurement -- 2026-09-22:

- Owner-level startup trace instrumentation showed a hidden interval after
  `run.dependency-metadata-admission`: the first metadata admission completed
  near 49 ms, while the prewarm gate did not appear until roughly 165 ms.
- The owning condition admitted the persistent per-module metadata directory
  whenever its path was ready, even when `VJ_RUN_CACHE=0` had explicitly
  disabled the run cache. This caused a second metadata scan on the source-fast
  path. The condition now requires `run_cache_enabled` in addition to a ready
  cache path; this is a root-cause deletion, not a timing workaround.
- After the fix, the same trace moved `run.prewarm-gate.skip` from about
  164.8 ms to about 49.7 ms, reducing the unexplained interval to roughly
  0.01 ms. The ReleaseFast build passed with the explicit Xcode 26.4 SDK.
- A current five-request source-cold run reached readiness in 335.55 ms and
  returned 5/5 HTTP 200 responses. The current Node-equivalent control reached
  readiness in 107.24 ms and returned 5/5 HTTP 200 responses. The remaining
  gap is therefore about 228 ms in this run and is not explained by the
  previously identified duplicate metadata scan.
- The remaining trace shows approximately 35 ms for source frontend work,
  followed by VM/runtime admission and application route/bootstrap work. The
  next investigation must attribute that interval by owner and remove work
  that is not semantically required by the first request; it must not merely
  rename or hide module initialization.

Application-owner attribution and minimal-program control -- 2026-09-22:

- A current `VJ_RUN_CACHE=0` run of `examples/demos/hello.vj` completed in
  roughly 30 ms. Its trace measured about 0.5 ms parse, 0.6 ms semantic
  analysis, 0.4 ms IR generation, 0.2 ms bytecode generation, and 0.3 ms
  top-level execution. Therefore the compiler and VM process floor are not
  responsible for the 330 ms VJBlog source-cold result.
- The same VJBlog trace measured about 27.6 ms semantic analysis, 7.5 ms
  bytecode generation, 18.6 ms dependency initialization, and 251.3 ms in
  `vm.top-level.run`. The latter contains application validation, route graph
  construction, native listener setup, and first-request readiness work; it is
  not a generic VM startup floor.
- HTTP profiling showed repeated source-owner hydration during application
  construction and 42 registered route records. It also showed first-request
  lazy promotion of handler and transport functions, including one 6.3 ms IR
  materialization for `apiRequestGuard`. These are concrete application/runtime
  ownership costs that must be removed or made artifact-restorable, not hidden
  behind a different benchmark lane.
- The current Node control is not yet a fully semantic-equivalent Express
  control: it prepares only health, metadata, and posts handlers, while the VJ
  application registers authentication and mutation route groups as well. The
  comparison remains useful as a product target, but the next matrix must also
  include a matched route graph so optimization decisions are not based on
  unequal application work.

Default artifact-selection verification -- 2026-09-22:

- With no forced source lane and the same current ReleaseFast binary, the
  ordinary benchmark `default` lane selected `prepared-image` automatically,
  reached readiness in 37.82 ms, and returned HTTP 200. This is below the
  current Node-equivalent control at 107.24 ms for the same one-request
  control.
- The explicit `prepared` lane reached 52.15 ms and the prepared `run-cache`
  lane reached 65.05 ms in the same measurement batch. The variation is
  startup scheduling and database/process setup, not a semantic difference;
  all lanes returned 200.
- The explicit `source` lane still reached 418.51 ms in that batch. This
  confirms that the default `vj run` product path is already using the startup
  artifact, while the cold source path remains a separate compiler/feedback
  problem. Future acceptance must report both paths instead of allowing a
  prepared-image result to stand in for source-cold performance.

First-run producer/consumer verification -- 2026-09-22:

- A source-cache run with an empty temporary runtime produced a linked startup
  image after the application completed. The producer reported deferred
  function-body completion and wrote `api.linked.<identity>.vjimg`; it also
  skipped the duplicate module-cache producer because the startup image owned
  the next launch.
- The explicit source benchmark intentionally disables adjacent-artifact
  consumption, so two rounds of that lane remain source-compiled by design.
  This is correct for measuring source-cold cost, but it must not be confused
  with ordinary `vj run` behavior.
- The ordinary default lane consumed the generated startup artifact on the
  following verification and reached readiness in 37.82 ms. Therefore the
  artifact producer/consumer boundary is functional. The remaining cold-start
  problem is first-run latency before the producer can publish, not a failure
  to reuse the published image.

Default five-request acceptance recheck -- 2026-09-22:

- After the linked image was available, an ordinary default `vj run` selected
  `prepared-image`, reached readiness in 57.39 ms, and returned 5/5 HTTP 200.
- The Node-equivalent control reached readiness in 89.61 ms and returned 5/5
  HTTP 200. VJ request throughput was 1,402 requests/second versus Node's
  1,771 in this single low-volume round; VJ request latency remained below
  1 ms at p95 (0.98 ms versus 0.70 ms for Node).
- This proves the default artifact path is within the Node startup target for
  readiness, but it does not prove parity for concurrency 4/16/64, memory, or
  a first-ever source-without-artifact launch. Those gates remain open and
  must stay separate in the final matrix.

Relocatable runtime-configuration repair and matrix recheck -- 2026-09-22:

- The multi-concurrency run exposed that restored VJ processes could retain a
  snapshot-era `BlogConfig` cache even after `VJBLOG_PORT` and
  `VJBLOG_ROOT` changed for the next process. The cache validity condition
  previously trusted the restored environment generation and default root
  alone.
- `vjblog/config/app.vj` now includes the effective root override, package
  root, and resolved port in the cache identity. This is a direct fix to the
  relocatable-cache contract: restored application configuration is rebuilt
  when process-local launch inputs differ, rather than reusing a stale snapshot
  value. ReleaseFast compilation and `git diff --check` passed.
- After the fix, the restored listener used the requested per-round port
  instead of the snapshot-era port. A fresh standalone migration also created
  all expected SQLite tables, proving the migration control path itself works.
- The subsequent matrix still encountered intermittent `schema_ready=false`
  responses in later prepared rounds. This is now isolated from the stale-port
  defect and remains an open database-provisioning/lifecycle race; the matrix
  cannot be marked complete until repeated 1/4/16/64 runs have zero 500
  responses.
- A `VJ_DB_DEBUG=1` recheck on the same benchmark shape read the expected
  schema rows (`users/posts/pages/site_settings/vjblog_schema_migrations =
  1`) from the exact runtime path and completed the health/posts queries. This
  weakens the database-migration hypothesis: the remaining intermittent 500
  evidence must now be checked against process/port identity and readiness
  probe ownership, rather than changing schema code blindly.

Database ownership audit -- 2026-09-22:

- The SQLite driver result object borrows a statement that the VM database
  handle/pool releases after `vj_db_result_free()`. An experiment that finalized
  the statement inside `sqlite_result_free()` caused the migration process to
  segfault, proving that driver-level finalization would double-release pooled
  statements.
- The experiment was reverted; no crashing ownership change remains. The
  finding is nevertheless material: the database API currently has split
  ownership rules between direct C queries and VM pooled queries. The correct
  follow-up is a single ownership contract and one release path, not a driver
  workaround or health-level retry.

SchemaHealthState tier isolation -- 2026-09-22:

- A 100-request concurrency-4 run with baseline tier disabled still produced
  an intermittent `/health` 500 with `schemaVersion=-1`.
- The same run with baseline tier enabled produced the same class of failure.
- The failure is therefore not isolated to the baseline/optimized tier switch;
  it remains in the shared VM/native aggregate or pooled-result boundary.
- The DB trace in both investigations showed successful schema and count rows
  immediately around the failing workload. The next owner must compare the
  returned `SchemaHealthState` fields at the VJ function boundary and at JSON
  construction, with request identity attached to each sample.

ASYNC-004 owner-wait finding -- 2026-09-22:

- The keep-alive failure was reproduced against the rebuilt native VJBlog
  artifact. With the same connection reused, `/api/metadata` intermittently
  stalled after a native await resume had been published. The native trace
  showed `await.resume` with both `owner_vm=null` and `current_vm=null`,
  followed by no `task.pump` event. Lifetime, frame-pool,
  database-acquire/release, and HTTP parser traces did not show a leak or an
  invalid response object. The failure belongs to the owner-wait boundary:
  transport polling could block after the asynchronous source stopped being
  visible to the language-work predicate, while the native continuation was
  published later.
- The first direct correction makes the owner wait bounded while any native
  task handle remains live, and restores the unbounded event-driven wait only
  when no native or language asynchronous work exists. A rebuilt native
  artifact completed 50/50 keep-alive requests with status 200; the prior
  failures around requests 11, 14, and 17 did not recur. This is correctness
  evidence, not final architecture: a periodic 1 ms poll is an owner-loop
  guard and must not become the permanent wakeup mechanism.
- The permanent replacement is owner-wakeup unification. The HTTP transport,
  libuv language realm, and native-task scheduler must publish one
  owner-scoped readiness event or epoch. The owner must atomically observe the
  publication before selecting a blocking wait, and the wakeup callback must
  drain all three queues before releasing the wakeup lease. This must be
  tested with a completion racing the poll decision, not only with a
  completion that arrives while the owner is already awake. Node/libuv's
  `uv_async_send` model is the reference boundary: the async signal is attached
  to the same loop that performs the owner poll, while VJ currently uses
  separate transport and native-ready predicates.

ASYNC-005 aggregate-return ABI finding -- 2026-09-22:

- Native LLVM emitted async bodies with an i64 Promise-body ABI while some
  semantic struct returns reached `ret` as an inline LLVM aggregate.
- This was confirmed in generated LLVM for `schemaHealthStateAsync`: the body
  function was declared `i64` but returned `SchemaHealthState` fields directly.
- The compiler now materializes a typed managed object at the async `IR_RET`
  boundary whenever the semantic return is a struct and the native return ABI
  is one managed i64 word.
- Native regression coverage is in
  `tests/misc/testNativeStacklessAggregateStringFields.vj`.
- c=1 health requests are now stable in a 100-request run; c=4 still has a
  separate intermittent empty-result failure, so the aggregate fix is not
  considered complete until concurrent resume ownership is verified.
## Stackless aggregate slot-size root cause and repair — 2026-09-22

The concurrent empty database-state result was traced to the native stackless
continuation spill path. Aggregate live values were stored through
`vj_native_task_stackless_slot`, whose allocation contract reserves one 64-bit
word, even though the code then emitted an LLVM struct store. A struct such as
`SchemaHealthState` therefore overwrote adjacent continuation storage. The
worker-side database query remained correct, while the resumed aggregate became
partially or entirely empty under concurrent execution.

The code generator now uses `vj_native_task_stackless_slot_sized` for aggregate
spill and reload, passing the translated LLVM aggregate size. The focused
`testNativeStacklessAggregateStringFields.vj` native regression passes, and the
compiler plus VJBlog native executable were rebuilt. A subsequent c=4 run still
reproduced a separate intermittent empty aggregate result, so this closes a
confirmed memory-overwrite defect but does not close the full async concurrency
gate; remaining investigation must continue at continuation value recovery and
aggregate ownership rather than treating this partial repair as completion.

## Corrected multi-await aggregate regression and prepared baseline -- 2026-09-22

The new `tests/misc/testDbMultiAwaitAggregate.vj` regression initially appeared
to show that the first value was lost after two database awaits. Native tracing
proved that the continuation slots retained the first value (`11`), the second
value (`22`), and the async body constructed the correct `Probe` object. The
failure was in the test: it cast the Promise returned by `probe(url)` directly
to `Probe` instead of awaiting it. The test now uses an async `main` and
`await result`; it passes in both bytecode VM and native executable modes.

The corrected prepared-image VJBlog baseline, with 20 validated responses per
lane, measured approximately 2,486/3,805/3,687/3,659 requests per second at
concurrency 1/4/16/64. The Node-equivalent control measured approximately
3,352/5,609/4,020/4,206 requests per second under the same harness. Every
response body passed validation and all processes shut down gracefully. This
keeps the performance gap open and points the next owner to the real async
handler/database projection path, not the disproved slot-loss hypothesis.

## VJBlog tier-up coverage finding -- 2026-09-22

A 100-request prepared `/api/posts` run with tier tracing produced only one
baseline compilation (`stdlib/std/string.vj::len`, 0.028--0.035 ms) and one
continuation resume-dispatch record for `schemaHealthStateAsync$asyncBody`.
The hot posts handler, database projection, and response path did not produce a
baseline or mid-tier compilation record. The continuation record reported
`baseline_entry_available=true`, but `baseline_entry_attempted=false` and
`baseline_entry_executed=false`. A mid-tier on/off A/B measured 3,116 versus
3,727 requests per second in this short run, but both arms reported
`midTierCompileMs=0`; the throughput difference is therefore not evidence of a
mid-tier optimization and requires longer randomized runs.

This is a direct JIT coverage defect: the runtime has tiering machinery, but the
production async handler entry is not being admitted as a tiering candidate.
The next owner is `JIT-002/JIT-003` plus `ASYNC-001`: define one stable feedback
identity for the fixed handler frame and async body, count resumed executions
against that identity, reserve the handler admission before generic helper
functions, and publish a compiled entry only after continuation compatibility
is proven. Raising or lowering a global threshold without fixing this identity
and admission boundary is not an acceptable optimization.

### Continuation owner experiment -- 2026-09-22

`vj_vm_request_await_suspend()` records the frame that requests suspension, but
that frame can be `stdlib/std/promise.vj::awaitValue`, an implementation helper
rather than the user async body. A short native `/api/posts` trace after giving
this field priority changed the resume identity to `stdlib/std/promise.vj::awaitValue`;
the owner was semantically wrong, so the experiment was reverted. The owner
contract must filter runtime await helpers and retain the nearest user async
body from the parked call stack before continuation feedback or admission is
recorded.

### Cross-runtime design evidence -- 2026-09-22

The external design comparison confirms that the current split is not a normal
tiered-runtime tradeoff. V8 lowers async functions into ordinary local-control
bytecode so its optimizing compiler can optimize the lowered state machine;
the async machinery remains a scheduling boundary rather than a second
language execution ABI. HotSpot similarly separates profiled lower tiers from
optimized tiers and carries feedback across transitions. Go keeps a logical
goroutine activation while allowing the physical user stack to grow and move.
VJ should adopt the same separation: one logical activation and feedback key,
multiple physical execution backends only behind that key.

The owner-filtered native rerun (40 prepared `/api/posts` requests, 1 worker)
reported 40/40 valid responses and approximately 3,267 requests per second.
Its resume identity was again the real
`schemaHealthStateAsync$asyncBody`, not `promise.awaitValue`, but the trace
still contained only one `compiled` event and one `resume_dispatch` event. This
separates owner identity correctness from admission failure: the owner is now
correct, while the park-to-continuation compilation request is still missing.
