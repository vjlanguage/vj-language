# Runtime Literal Ownership

Status: implemented in ordinary component execution. Targeted correctness and
paired telemetry comparison passed; overall language acceptance remains open.

## Verified defect and alternatives

Ordinary component StringConstant execution creates a new heap String every time
an immutable source literal is evaluated. Two existing real telemetry diagnostics
count approximately 709 literal boundaries per valid response. These are counts,
not uninstrumented CPU shares. Repeated literal allocation is a representation
lifetime error: a program constant is treated as a transient expression result.

[V8 Ignition](https://github.com/v8/v8/blob/main/docs/interpreter/interpreter-ignition.md)
loads heap constants from a bytecode-owned constant pool. [Lua's String owner](https://www.lua.org/source/5.4/lstring.c.html)
interns short strings; general interning requires a hash table and collection rules
for arbitrary runtime strings. VJ needs program literal ownership here, not a
process-wide interning policy. A second possibility is read-only static String
storage, but that would add a representation and reference authority to every
String primitive. Use canonical heap Strings and one explicitly registered pool.

## Contract

Create a pool for each exact component program/runtime before initializers or main.
Discover StringConstant instructions in all admitted functions, including uncalled
bodies. Materialize each (canonical shape, literal index) once; retain it with one
root registration. Do not pool arbitrary runtime strings or compare source text at
request time. Source and artifact execution use this same ordinary mechanism.

The pool pins the exact program, heap, reference authority and root registry. It is
immutable after successful admission. A load checks its canonical key and returns
the existing payload; publication into an activation still verifies its authority.
GC enumerates every pool reference while the runtime is alive. Root enumeration,
loads and retirement require the owning thread; collection/enumeration reentry is
rejected. Destruction unregisters before releasing reference and heap ownership.
No handle is stored in a process-global or disk cache or reused across runtimes.

Preparation is noncollecting and has no user callbacks or effects. A failed
allocation, invalid owner or capacity exhaustion publishes no usable pool; already
created heap objects remain ordinary unreachable values after failed admission.
A fixed heap must accommodate all referenced literals. This moves those allocation
failures before effects and retains pool memory until runtime retirement; disclose
and test that startup/resource tradeoff. Dynamic Strings remain collectable.

## Validation and product comparison

Test repeated loads with allocation disabled, GC with no active literal frame,
independent runtimes and stale handles after pool retirement, Unicode and embedded
NUL, cloned/foreign authority, thread and root enumeration rejection, and failed
preparation. Run ordinary source/build/artifact correctness and the unchanged real
HTTP response contract. Compare three paired source/artifact/Node rounds, including
first responses, CPU, throughput, p95 and RSS. No priming run, special prepared
entry, warm-only result or isolated literal benchmark establishes product parity.

Expected effect is fewer transient heap allocations and reduced GC debt. Startup
may increase because admission materializes even uncalled-function literals. The
remaining instruction, intrinsic and managed-call costs are separate. This core
owner benefits backend and automation execution; one immutable root pool gives
agents an explicit lifetime contract. Complexity is one pool owner and immutable
key table; the per-evaluation String allocation route is removed.

## Verified comparison

Nine normal and nine ASan/UBSan targets, fifteen ordinary source/build/artifact
checks, invalid uncalled-body rejection, all HTTP qualifications and independent
response/resource replay passed. Review found and resolved foreign-thread guards
that originally read mutable busy state too early; the initial candidate is
retained as rejected evidence.

Three uninstrumented 15-second rounds per source/artifact/Node lane, concurrency
16, used the unchanged real application. Source CPU fell from 0.409707 to
0.389556 ms/valid response (4.92%), throughput rose 5.09%, p95 fell 2.13%, and
RSS rose 3.37%. First business response changed from 22.779 to 22.548 ms with
overlapping ranges; no startup improvement is established. Artifact startup
median increased slightly, also within overlapping ranges. Filesystem coldness
and independent listen-ready remain unknown.

Source CPU remains 13.69× paired Node; artifact CPU is 13.79×. The literal
lifetime defect is confirmed but does not explain the dominant remaining gap.
Operation counts alone were insufficient to rank CPU costs. Prioritize quantifying
common builtin boundaries and managed-call/frame work before further redesign.
Node throughput remains a client-bound lower bound, not an accepted capacity ceiling.

The [comparison](../plan/evidence/component-literal-pool-performance-stage-1791584472117670000/derived-comparison.json) (unavailable)
and [scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md) record
all absolute values, round ranges, ratios and remaining gates.
