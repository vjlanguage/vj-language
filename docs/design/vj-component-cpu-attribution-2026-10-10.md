# Component Execution CPU Attribution

Status: version 2 diagnostics implemented and validated; diagnostic timings are
excluded from product performance scores.

The ordinary component product still exceeds the Node CPU gate. Native stack
acquisition previously timed out without a stack. Version 1 therefore added
exclusive clocks to every owner boundary. That experiment performed tens of
millions of clock reads and materially perturbed execution. Its raw function and
phase percentages are historical diagnostic observations, not current
uninstrumented cost attribution.

Version 2 replaces dense timing with [coalesced function accounting](vj-component-function-accounting-2026-10-10.md).
A lexical capability covers each runnable job turn. Consecutive boundaries in the
same source function share one CPU interval; switching or retiring the turn closes
it. Waiting and another job's work cannot leak into a retained interval. Function
metadata and segment counters are bounded and admitted before effects.

High-frequency scalar, local/phi, aggregate, literal, String, call, return and
unspecialized boundary scopes count work without reading clocks. Dispatch, JSON,
collection, other Hosts and external HTTP conversion keep coarse timing. Untimed
phase CPU is null. Function intervals include nested phase work; function and phase
views overlap and must not be added together. Function names are emitted as hex
bytes. Counts are not a source-call trace or a complete instruction census.

The kernel owns the optional profiler. `VJ_COMPONENT_COST_PROFILE_FILE` admits a
regular append-only file before effects. Without it, no clock or output is used.
Enabled scopes and turns enforce owner-thread retirement, monotonic CPU clocks,
bounded identities, overflow guards and file publication. Live count-only scopes
prevent close or metadata rebinding just as timed scopes do. Failed metadata
allocation publishes neither vector nor borrowed names.

The corrected pre-String acquisition uses approximately 2.8 million clock reads
per five-second real workload and changes CPU by 11.8–12.8% against the same binary
without profiling. The post-String acquisition changes CPU by 10.0–11.8% and
preserves the source-function ranking. These are still perturbed measurements,
not native stack samples or estimates of exact uninstrumented percentages.
They exclude startup, unscoped transport and native-worker CPU.

Deterministic tests cover zero-clock repetition, nested coarse phases, function
switch/return accounting, independent owners, arbitrary-byte names, count-only
close rejection and metadata allocation failure. Real acquisitions retain all
qualified and timed response bytes, process retirement and source/binary custody.
The collector's explicit diagnostic flag labels compressed lane records before
execution. Older records require their outer diagnostic disposition; a saved flag
based only on native sampling does not authorize scoring an instrumented run.

A root-cause result must connect ownership observations to the actual algorithm and
lifecycle, implement a general correction, then compare uninstrumented ordinary
product generations. The synchronous aggregate and String changes follow that
loop. Their partial gains do not resolve the remaining whole-product gap; the
[scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md) retains
absolute values, ranges, ratios, unknown metrics and exact acceptance evidence.

## Direct host call-site binding intervention

The component host owner previously looked up every direct `CALL_HOST` operation
in its global binding map and repeated the complete operand/result signature walk
on every activation. The checked program already fixes those call sites before
effects, so this duplicated admission work was moved into a per-function,
per-instruction binding table. Indirect calls and dynamically materialized
environment bindings retain runtime validation.

The binding directory uses stable node storage because lazy environment binding
materialization may occur after the direct table is published; a relocating hash
table would invalidate cached pointers. This ownership detail is part of the
execution contract, not an optional container optimization.

The ordinary VJ Blog async product gate passed after the change, including source
and checked-program success, rejected-handler HTTP 500 isolation, abort cleanup,
listener lifetime, and shutdown. The startup trace and component product-owner
gates also passed. A diagnostic-only timed profile on the same gate changed the
source server record's dispatch interval from 4.515 ms to 4.099 ms and the
checked-program record from 3.484 ms to 3.044 ms. These records are instrumented,
contain startup and qualification work, and are not performance scores. The
temporary profile was removed after inspection. An uninstrumented representative
workload comparison is still required before attributing product-level CPU gain.

## Native synchronous host boundary intervention

The native baseline previously handed every `CALL_HOST` instruction to the
scheduler, including host operations already classified by
`ComponentInlineHost` as synchronous and non-suspending. That forced an extra
native-exit, scheduler boundary, host completion, and resume for operations such
as scalar string/bytes/integer functions, clock reads, filesystem metadata, and
supported synchronous crypto.

The native frame now carries an authenticated host-operation callback. The
baseline invokes it only for an admitted `CALL_HOST`; `Completed` publishes into
the current frame and advances the native cursor, `Unsupported` returns to the
scheduler effect boundary, and `Failed` rejects the job. Async database,
filesystem, timer, and other unsupported operations therefore retain the exact
old handoff and ownership protocol.

This is a structural execution change, not a benchmark result. The guarded
build and VJ Blog async route correctness gate passed after the change. A
cost-profile acquisition still showed the expected 41 database awaits and no
change to the diagnostic dispatch count; those records remain excluded from
performance scoring because instrumentation perturbs execution and the route is
host-effect dominated. An uninstrumented representative workload comparison is
still required after the replacement correctness gate closes.
