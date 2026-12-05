# C++ JIT code attribution boundary (2026-10-03)

Status: implemented in C++ and qualified on macOS with LLVM 18.1.8. No performance improvement is claimed. Broader platform/provider coverage and fault injection remain incomplete.

## Evidence and purpose

The current ordinary-source five-product checkpoint qualifies fifteen million fixed-workload responses. Longer nineteen-path reads retain CPU/response ratios of 1.34–1.43 versus Node. Native wall-stack diagnostics contain unnamed generated-code addresses. Those samples cannot reliably rank checked source functions, and blocked threads cannot be counted as active CPU.

This component records executable address ownership so that diagnostic stacks can be resolved without guessing a function's extent from neighboring entry pointers. It does not change execution policy, semantic checking, backend selection or program work.

## Mature mechanisms

[LLVM JITLink](https://llvm.org/docs/JITLink.html) provides linker passes and publication/removal/transfer notifications; finalized symbols provide loaded addresses and symbol extents. [V8 profiling](https://v8.dev/docs/linux-perf) records generated code identity for resolving executable samples. The product selects LLVM 18.1.8; its installed headers and the LLVM 22 headers are the API authorities for this implementation; Linux perf integration is not a macOS implementation requirement.

## Owners and invariants

A process-local optional append sink owns only diagnostic records and its file descriptor. LLVM's existing JIT and resource trackers continue to own executable memory. The observer attaches to the existing JITLink layer; it does not replace that layer or memory manager. Disabled diagnostics allocate no sink, install no plugin and add no request-loop callbacks.

The link observer stages named callable symbol ranges after fixups and publishes them only when LLVM reports successful emission. Failed materialization drops staged ranges. Resource removal and transfer are recorded so offline consumers can reject stale or ambiguous address matches. The observer holds no borrowed graph, function-body or symbol-name pointers beyond the linker callback. Pending state is synchronized; transferred resource identity is acquired through LLVM's resource tracker API.

Source catalog records identify the checked program layout, canonical function index and name. Native body bindings connect exact loaded entries to that identity; async continuation bindings are recorded after successful compilation in the runtime owner. Object-only compilation cannot claim loaded code. Unidentified helpers remain explicitly unidentified rather than assigned to the closest function.

The sink serializes record writes and uses append-only single-system-call records. An enabled diagnostic with unavailable I/O or unsupported LLVM linker fails explicitly; diagnostic data must not silently appear complete. Environment configuration is read once per component image. Profiles do not affect ordinary correctness or performance conclusions; instrumented acquisitions are excluded from comparative scoring.

## Qualification and migration

Build the current C++ native product and run its existing ordinary-source semantic contracts. Acquire a fresh native/Node nineteen-path diagnostic with clean, recorded Node environment, code events and external thread samples. Validate every response and normal exit. Check loaded ranges, catalog bindings, resource lifecycle, failed materialization handling and address-resolution ambiguity. Report wall-stack counts separately from CPU cost. Preserve the previous generation and sample files.

Only the C++ code changes. Rust/Cargo, source syntax, checked CFG ABI and runtime execution policy remain unchanged. LLVM 18 JITLink on macOS is the initial diagnostic platform; unqualified linker/platform configurations are reported explicitly. Trace/scalar-only provider registration and full profiler tooling remain separate coverage work.

## Terminal validity and failed units

Review requires explicit completion independent of compiler fallback. Every component-image sink records its PID, identity, contiguous sequence, opening and normal close. Acquisition rejects missing completion or interrupted sequences. Enabled-profile I/O, attachment and callback allocation errors terminate the instrumented process with an explicit diagnostic; an interpreter fallback cannot conceal them. This failure policy applies only to opt-in diagnostics.

Each materialization gets a unique observer unit identity. Callable ranges are emitted only after successful linking; a subsequent materialization failure invalidates that unit's records. Removal/transfer events retain resource ownership. Local callback exception boundaries prevent allocation exceptions escaping LLVM's link/session protocol. No production speedup is claimed for the observer.

## Qualified evidence

All five ReleaseFast products build, their fifteen route smoke checks pass, and the existing hundred ordinary-source semantic/runtime gates pass. The production observer and conservative offline resolver received read-only review. An invalid opt-in profile path terminates before the source fixture's success marker. Deliberate short-write, allocation and LLVM materialization-failure injection remain unqualified; normal acquisitions exercise resource transfer/removal and owner destruction.

Two independent native/Node nineteen-route diagnostic acquisitions validate 800,000 response bodies and headers and complete graceful shutdown. Comparative scoring is disabled. The first acquisition records 455 checked catalog entries, 297 loaded ranges and 102 source bindings; both component sinks and both linker owners close normally. Of 260 exclusive anonymous-code wall observations on the main thread, 225 resolve to checked functions, 22 to named generated helpers and 13 remain unresolved. A second acquisition independently resolves 196/32/7. These are wall observations, including blocked time, not CPU percentages.

Aggregated stack records have no individual observation timestamp. Resolution therefore requires that each matching range and its source binding cover the entire sampling window. Competing generations, differently bound ranges, mixed bound/unbound candidates and partial-window lifetimes remain ambiguous. Nine bounded resolver cases exercise these rules. No nearest-entry attribution is used.

Twenty alternating retained predecessor/current native pairs validate 4,800,000 responses on the original nineteen routes, at concurrency sixteen and 120,000 requests per child. All diagnostics and source artifact reuse are disabled. Current/predecessor paired medians and bootstrap 95% intervals are:

| Metric | Paired median | Bootstrap 95% interval |
| --- | ---: | --- |
| First valid readiness | 0.9990 | 0.9761–1.0286 |
| All sampled routes ready | 0.9960 | 0.9814–1.0201 |
| CPU per valid response | 0.9990 | 0.9955–1.0030 |
| Throughput | 1.0007 | 0.9958–1.0074 |
| p95 latency | 0.9992 | 0.9963–1.0023 |
| End RSS | 1.0077 | 0.9985–1.0106 |

Every interval includes one. This control finds no measured change and does not establish a speedup, an equivalence margin or fresh five-product Node qualification. The preceding generation's Node comparisons remain attached to that generation.

## Current startup cost boundary

Three complete, explicitly instrumented current native acquisitions validate another 30,000 nineteen-route responses. Full child-stream capture is required: the benchmark report retains only a stderr tail and cannot establish all-module pass counts. The preliminary tail-only capture is retained separately and excluded from complete-pass attribution.

All three complete captures contain 53 dependency modules and one record per module for each of declaration collection, type resolution and validation. Source graph preparation is 18.441–18.748 ms. Graph loading/parsing is 9.792–10.044 ms; subsequent admission/publication is 8.626–8.704 ms. Module load time, 6.252–6.363 ms, is nested in graph preparation. Import resolution, 2.423–2.598 ms, is nested in edge scanning. Summed function/type validation passes take 3.819–3.825 ms; they are nested in module semantic time, 7.878–7.946 ms. Do not add nested scopes or treat three semantic passes as three complete type checks.

The historical 75 ms generic IR owner is absent from the selected ordinary C++ path. The next startup design boundary remains a canonical checked-program owner separated from executable materialization, with complete uncalled-body checks and capability rejection before effects. This observer does not implement that proposal or claim its benefit. [Checked-function ownership proposal and implemented GC metadata component](vj-cpp-checked-function-materialization-2026-10-03.md).

## Request CPU owner boundary

The second diagnostic brackets external stack sampling with macOS `proc_pidinfo` snapshots. The [official XNU private header](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/sys/proc_info_private.h) defines unique thread inventory flavor 28; the installed SDK defines thread-info flavor 15 and its 112-byte layout. [XNU thread accounting](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/kern/bsd_kern.c) converts thread user/system values to nanoseconds. The observer fails explicitly if these interfaces are unavailable; it is not a portable product dependency.

Only stable IDs are subtracted, decreasing counters are rejected, and sequential readout start/end bounds are retained. Both processes have unchanged thread inventories in this acquisition. In the approximately 5.30-second VJ bracket, stable threads consume 5,271.533 ms CPU: the main thread consumes 3,017.977 ms (57.25%), and the two SQLite workers consume 1,126.864 and 1,126.692 ms (42.75% combined). Other observed threads have zero counter increments at the accounting resolution. Exact thread IDs connect the workers to `SqliteWorkerQueue::Perform` stacks.

The Node bracket is approximately 5.20 seconds; its main thread contributes 98.71% of stable-thread CPU. These windows do not contain equal recorded request counts, so their absolute CPU totals cannot be used as a cross-runtime ratio. Neither thread shares nor wall stacks establish that SQL preparation accounts for the overall Node gap.

Current source prepares/finalizes SQL per operation in `SqliteConnection::query/execute`. Repeated preparation and parsing appear in both measured SQLite worker stacks. The next cost decomposition must separate SQL preparation, stepping, row conversion and task/result handoff using thread CPU on the normal path. Select a replacement owner only after this decomposition; do not alter response semantics, cache query results or introduce benchmark-specific prepared routes.

[Frozen identities, commands, diagnostic records and retained comparison](../plan/evidence/cpp-jit-code-attribution-2026-10-03/README.md) (unavailable). The overall goal remains active: hot artifacts, complete application/language parity, peak memory, additional workloads/platforms and long-duration acceptance are not established here.
