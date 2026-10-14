# C++ Compilation Lifecycle Attribution

Status: diagnostic implementation under qualification. No engine performance gain or root-cause conclusion is established. Rust/Cargo is outside scope.

## Question and source owners

The current startup cohort exposes native and tiered early-load p95 failures near three times Node. Both policies build a reachable checked-program subset on the runtime thread before submission. The existing worker profile measures compilation duration but cannot align preparation, queuing, execution and publication with slow requests. Owner identity alone does not quantify the bottleneck.

[V8's optimizing compile dispatcher](https://raw.githubusercontent.com/v8/v8/main/src/compiler-dispatcher/optimizing-compile-dispatcher.cc) separates queued background execution from runtime installation and keeps teardown synchronization explicit. VJ must first observe these existing boundaries rather than assume moving every operation to a worker is safe.

## Observation ownership and invariants

One optional compilation timeline belongs to each async compiler. The runtime owner admits and retires bounded numeric rows. Jobs and completions carry detached observations by value through existing queues. The worker reads no timeline vector, writes no timeline stream and adds no observer lock. The compiler joins before timeline destruction. The file is created exclusively by one compiler owner; reuse or another owner fails diagnostic admission. Every record carries PID and epoch. Rejected preparation/admission, failed compilation, redundant output, deferred installation and shutdown remain visible.

No file I/O occurs between enabled admission and retirement. Rows are flushed at owner teardown; the opening record identifies PID, epoch, clock and capacity. Dropped records or incomplete retirement invalidate attribution. Disabled observation reads no clock and opens no file; numeric job metadata remains zero. It does not change compilation thresholds, function selection, semantics or publication policy.

Deferred installations retain the first publication-start timestamp and accumulate active thread CPU across attempts. The wall span includes gaps between attempts; it is not a CPU cost. Shutdown retires queued jobs and drained completions after joining the worker. Source inputs and ABI ownership are unchanged. Allocation exceptions after admission can leave a missing retirement; the resulting incomplete epoch is rejected rather than described as a complete failure row.

## Cross-process alignment

The diagnostic client optionally retains every request's original start/end timer values and index/path, with explicit truncation counters. The same captured end timestamp supplies latency. This is client-perceived overlap, not proof of server-exclusive causality.

On macOS, the compiler uses nanoseconds derived from mach_continuous_time. [Node 24.14.1's bundled libuv](https://raw.githubusercontent.com/nodejs/node/v24.14.1/deps/uv/src/unix/darwin.c) uses the same clock for process.hrtime. The admitted acquisition must pin that Node binary and require complete span and timeline matrices. Other platforms require their own clock qualification before cross-process attribution.

## Measurement gate and next implementation

Compilation/request timelines require client-diagnostic mode; the benchmark driver rejects their use in comparative-score mode. Fixture migration executes its normal product binary with diagnostic environment removed. Acquire the ordinary application without source/artifact caches, qualify its health response and all populated routes, validate every load response and graceful shutdown, then independently replay PID, lifecycle order, bounded record counts and phase overlap.

Quantify total and maximum preparation/publication spans, rejected repeated work, worker-active/fallback windows and slow-request overlap. Do not add nested wall scopes or declare worker CPU contention from overlap alone. Select the owning redesign only after these observations explain the failure, and require uninstrumented old/new equivalent comparisons across all five build-selected policies before reporting a performance gain.

## Qualified asynchronous-path result

All five ReleaseFast builds and 175 ordinary-source gates pass. Focused observer/JavaScript contracts pass (26 tests, four platform skips). Six sequential native/tiered processes validate 6,000 responses, their exact request spans and normal exits. Independent replay binds the measured PID and complete compilation lifecycles. No comparative performance score is produced.

Across the six captures, runtime-thread subset preparation totals 0.104–0.198 ms per application, with a maximum individual preparation of 0.020 ms. Runtime publication totals 0.001959–0.005953 ms. These measured foreground scopes cannot explain multi-millisecond request stalls. Background compilation totals 110.324–147.616 ms wall and 110.320–143.870 ms thread CPU. Every measured request overlaps some background compilation, so overlap alone cannot discriminate slow requests or prove worker contention. The provisional foreground-subset hypothesis is rejected as the main explanation for this cohort.

The unmeasured owner is synchronous continuation compilation in typed_slot_interpreter.cpp: after 64 async-function entries, the runtime calls NativeContinuationCompiler::compile. Unlike the AOT catalog's direct MC path, that method still creates and verifies an LLVM IR module, adds it to LLJIT and forces compilation with lookup. This is a current source fact, not yet a quantified cause. Extend attribution to that owner before selecting its replacement.

[Retained asynchronous diagnostic evidence](../plan/evidence/cpp-compilation-timeline-2026-10-03/README.md) is a separate immutable generation. Later source changes require new builds and gates; these observations do not transfer automatically.

## Combined observation generation

A separate schema-2 generation observes both the background compiler and synchronous continuation owner. The record names compilation start/end/CPU explicitly and its opening record labels the executing thread. The runtime compilation span includes first compiler-owner creation and entry pointer assignment; the publication span contains source binding and census bookkeeping. Machine-code installation occurs inside compilation. These labels must not become exclusive subsystem CPU claims.

The synchronous observer opens only when a TypedSlotProgram actually reaches its existing async hot64 compilation site. Scalar tiered fallback programs never open this file. Disabled observation allocates no timeline, reads no clock and performs no file I/O. Enabled observation setup is outside the per-compilation row and remains diagnostic overhead. A single explicit output admits one observed owner; multiple independent async programs sharing it fail admission.

The fixture wrapper removes both observer environment variables. This extension changes observations only; thresholds, business workload and compiled/interpreted selection are preserved. New builds and fresh source gates are required for this generation.
