# Compiled Async Execution Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, tests, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: selected design direction; a partial canonical-frame implementation now has scoped long-run evidence. Full compiled-async acceptance remains pending. This record concerns the C++ product. Rust and Cargo are unchanged.

## Evidence and scope

The five ordinary-product execution censuses in `zig-out/performance/cpp-request-cpu-attribution-2026-10-02` qualify 50,000 public-read responses. Every backend executes `std.httpRouter.dispatch` through the interpreter: 10,020 entries, 14,669,280 interpreted operations and zero native attempts per run. Its share of remaining interpreted operations is 78.71% for native baseline and 77.27% for AOT. These are operation counts, not CPU fractions or predicted speedups. Counts include startup and qualification requests.

`strategy_call_executor.cpp` rejects asynchronous functions with `async_function`. Direct native admission in `typed_slot_interpreter.cpp` also excludes asynchronous callees. Consequently, synchronous computation inside an async function cannot benefit from native compilation. This is a confirmed coverage limitation shared by the backends; it is not proof that this limitation explains the entire Node CPU gap.

The accompanying macOS `sample` traces include waiting threads and are wall-clock snapshots. They identify stacks but must not be reported as CPU-time percentages. The earlier running-only CPU attribution record remains a separate experiment.

## Mature mechanism and alternatives

[LLVM coroutine lowering](https://llvm.org/docs/Coroutines.html) separates initial entry, suspended state, resumption and destruction; values live across suspension reside in a frame. VJ should adopt these boundaries while preserving its own hot-task semantics, checked CFG and collector.

| Option | Benefit | Cost / decision |
| --- | --- | --- |
| Rewrite the router as synchronous helpers | Existing native admission can compile helpers | Leaves the general async exclusion intact; rejected as the engine solution |
| Compile isolated synchronous CFG regions | Enables incremental coverage with explicit boundary state | Repeated materialization and transitions can erase gains; useful only as a migration step using the canonical frame contract |
| Compile resumable checked functions | Removes the function-wide async exclusion and exposes loops to native optimization | Requires complete continuation, root, call and failure ownership; selected target |

No LLVM-specific object layout, allocation-elision assumption or runtime semantics is adopted automatically. Using LLVM coroutine intrinsics versus explicit state-machine lowering remains an implementation comparison, to be resolved against the same frame contract and workloads.

## Ownership and invariants

1. One immutable authenticated program owns function identities, checked types, CFG edges, liveness and code metadata. Each mutable program instance owns globals and host capabilities. Compiled code must receive that instance; it cannot reconstruct it through source names.
2. A task owns its logical activation and suspended storage. The scheduler is the sole owner of state transitions. Native execution borrows an activation while running; neither callbacks nor workers may concurrently resume it.
3. Entry runs immediately until completion or a real suspension, retaining existing hot-task semantics. Results are explicit completion, suspension or failure states, never an untyped native return mistaken for a task.
4. Suspension records resume identity, edge-specific phi state, live values and failure context before exposing a completion callback. Already-settled awaits and asynchronously settled awaits follow the same checked contract without duplicate continuation execution.
5. Running native roots are published before any allocating host call or safepoint. Suspended roots come from the checked suspension liveness map. A native machine stack cannot retain the only reference to a suspended value.
6. Captures, dynamic calls and globals retain canonical identities and instance ownership. Calls use the common checked execution ABI; unsupported operations cannot silently change argument conversions, task identity or exception behavior.
7. Failure propagation, caught failures, cancellation, shutdown and reclamation retain a single settlement owner. Frames and compiled code remain alive until no active execution, queued continuation or outstanding host completion can reference them. Cleanup is idempotent and stale completion cannot resume a reclaimed task.
8. Region migration, if used, materializes the same logical activation at each boundary. It must not create a permanent second interpreter state model or an application-specific selector.

## Startup remains an independent obligation

The quoted 44 ms semantic / 75 ms generic-IR trace is historical evidence, not the current product baseline. The body-owner record now measures approximately 17.168 ms semantic admission, containing 16.655 ms dependency preparation, 6.183 ms direct checked-CFG lowering and 4.082 ms typed preparation. Timers are nested and must not be added indiscriminately. Parent-observed readiness is a different boundary.

Package-resolution diagnostics identify 19 calls and a median 1.644 ms, including 1.293 ms exact-case directory scanning. This is insufficient to justify selecting package caching as the main startup intervention. Complete dependency parsing/checking and execution preparation need exclusive cost attribution before the next frontend replacement.

Full static checking of every transitive static import and uncalled body remains mandatory before effects. Machine-code generation can be demand-driven after checking. Compiled async execution must not eagerly add more startup work without reporting and qualifying its cold-start cost. Shared checking metadata should flow into executable admission rather than being reconstructed by competing owners.

## Migration and acceptance

1. Establish canonical activation/root/resume ABI in the program-instance owner before expanding native eligibility. Inventory current failure and cancellation behavior; missing behavior blocks acceptance rather than being silently dropped.
2. Lower general checked async control flow, including loops, phi edges, nested awaits, closures and dynamic handler calls. A function-specific router rewrite is not acceptance.
3. Verify immediate completion, genuine suspension, repeated suspension, caught/uncaught failures, cancellation, collector safepoints, stale callbacks, shutdown and independent instances. Preserve rejection of invalid uncalled bodies before effects.
4. Run the unchanged public-read application through ordinary `vj run`; validate status, bodies, headers and graceful lifecycle. Demonstrate that dispatch computation uses compiled execution, and disclose remaining fallback reasons and transition counts.
5. Measure frozen old/new products and Node serially over multiple equivalent runs. Publish cold-source readiness, first effective response, throughput, p95, CPU per valid response and memory, including absolute values and uncertainty. A lower opcode count alone is not a performance result.
6. Remove the replaced scalar-only production boundary after semantic and benchmark acceptance. Maintain one canonical execution contract throughout migration.

## Provenance correction

The earlier 7,287-input manifest omitted `engine/stdlib` resources. Retained binaries lacked their adjacent installed standard library and could load the repository fallback. Current installed copies match current source, but historical resource identity cannot be reconstructed from the old manifest alone. Previous scores therefore have a resource-provenance limitation and must not be called completely frozen-product evidence.

`zig-out/performance/cpp-complete-product-freeze-2026-10-02` retains all five binaries with adjacent ordinary `cpp-runtime/stdlib` resources and records 7,307 source identities, including 20 standard-library inputs. These bundles were subsequently requalified with 50 ordinary source checks and five ten-round Node sweeps totaling 1,000,000 validated responses. Copying resources itself was not a performance result. The corrected baseline and partial compiled-continuation implementation are recorded in [the current compilation experiment](vj-cpp-checked-continuation-compilation-2026-10-02.md).
