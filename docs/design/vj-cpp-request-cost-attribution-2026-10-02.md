# C++ request cost attribution

## Status and scope

This is measured diagnostic evidence, not a runtime optimization or a new
performance score. The frozen products and source inputs are identical to the
[database-write baseline](vj-cpp-database-writes-2026-10-02.md). No production,
Rust, Cargo or build input changed during acquisition. Postchecks verify 7,328
source inputs, 15 product binaries and 100 runtime resources byte-for-byte.

The historical 75 ms generic-IR startup region is absent from the current
ordinary C++ source path. It cannot explain the current revision's costs.
Complete static checking remains required, including uncalled function bodies.
The current request profiles do not establish its exclusive startup CPU cost.

## Acquisition and validity

Native baseline and Node each ran the ordinary authenticated category-edit
application with 100,000 measured writes at concurrency 16. Response bodies,
headers, persistence and graceful shutdown passed for both processes. The normal
source lane used source-cache mode 0. The application process behind the ordinary
launcher was profiled; no prepared execution path was selected.

Time Profiler attached to each application one second after PID discovery for
one ten-second window. Both recordings and benchmark drivers exited 0. Exported
`time-profile` rows contain positive weighted CPU samples in the Running state.
The parser checks the schema, resolves XML references, verifies the target PID,
and conserves the sample weights across categories and threads.

Attachment was not synchronized with authentication or measurement milestones.
The exact number of valid responses inside each sampled window is unknown.
Consequently, these totals are neither per-response CPU nor an A/B speedup.
CPU totals can exceed wall duration because multiple threads run concurrently.

## Weighted CPU observations

Each sample is assigned once using ordered ancestor-name ownership rules. These
categories include descendants and are not exclusive subsystem CPU. SQLite
ownership includes filesystem and kernel work. Runtime wrappers can absorb other
work, and VJ/V8 symbol visibility differs. Do not subtract language categories
to infer the extra CPU per response.

| Ownership category | C++ native weighted CPU, ms | Share | Node weighted CPU, ms | Share |
| --- | ---: | ---: | ---: | ---: |
| SQLite execution and descendants | 8,214 | 62.17% | 6,756 | 71.13% |
| Execution and scheduler | 1,507 | 11.41% | Not separately attributed | Unknown |
| Signature verification | 906 | 6.86% | 1,293 | 13.61% |
| Value and aggregate runtime | 851 | 6.44% | Not separately attributed | Unknown |
| HTTP and loop | 840 | 6.36% | 1,200 | 12.63% |
| String runtime | 367 | 2.78% | Not separately attributed | Unknown |
| GC and root tracing | 366 | 2.77% | 36 | 0.38% |
| JSON runtime | 161 | 1.22% | 65 | 0.68% |
| Other or unresolved | 0 | 0.00% | 148 | 1.56% |
| Total | 13,212 | 100% | 9,498 | 100% |

Native database worker threads account for 4,124 and 3,951 ms of SQLite-owned
CPU. Main-thread SQLite ownership is another 139 ms. This identifies substantial
actual database/filesystem work, but does not establish database execution as
the cause of the language performance gap.

Exclusive leaf samples inside native execution ownership include
`execute_program_step` (104 ms), `call_product_runtime` (91 ms),
`execute_primitive_instruction` (65 ms), and `call_continuation_host` (52 ms).
The plain product-host dispatcher leaf accounts for about 0.69% of total sampled
CPU. This excludes callees and potentially inlined work; it is not an upper
bound for dispatch costs. It does not support dispatch as the sole CPU root cause.
Allocation, vector growth, value decoding and root handling also appear beneath
execution owners; replacing the dispatcher does not automatically remove them.

## Five-strategy execution census

Each strategy separately completed 10,000 measured writes and the same response,
persistence and shutdown checks. Counts include startup, authentication, warmup
and final reads. Instrumented timings are not performance acceptance evidence.
Logical heap entries are not bytes, native allocation calls or persistent nodes.

Each of the five strategies recorded 5,010,488 host calls, 2,557,146 logical allocations,
8,395,947 value primitive calls and 80,146 suspensions.

| Strategy | Interpreted opcode events | Compiled continuation opcode events |
| --- | ---: | ---: |
| Native baseline | 2,354,438 | 15,021,163 |
| Typed slot interpreter | 62,627,024 | 0 |
| Tiered JIT | 4,925,507 | 15,020,715 |
| Trace JIT | 62,546,856 | 0 |
| Whole-program AOT | 2,071,747 | 15,020,715 |

Synchronous native instructions are not counted by these opcode counters.
Changing execution strategy reduces interpreted dispatch events but leaves the
recorded shared host, value and suspension events unchanged. This supports
investigating common execution and representation boundaries; counts alone do
not select an optimization or establish its CPU benefit.

Allocations by logical kind are strings 1,073,962; arrays 330,789; objects 0;
records 551,154; bytes 10,019; optional scalars 10,016; variants 581,206.
Read/copy primitive allocation counts are zero. Current immutable value copies
validate and retain the same identity; the historical deep-copy explanation
does not apply to these products.

## Mechanisms considered and decision gates

| Mature mechanism | Problem addressed | VJ applicability and required evidence |
| --- | --- | --- |
| [V8 shapes and indexed properties](https://v8.dev/blog/fast-properties) | Repeated dynamic property lookup and layout discovery | Compare checked layout access with current repeated runtime validation; retain handle lifetime and bounds correctness. Measure attributable CPU before replacement. |
| [Go checked switch lowering](https://go.dev/src/cmd/compile/internal/walk/switch.go) and [Rust MIR SwitchInt](https://doc.rust-lang.org/nightly/nightly-rustc/rustc_middle/mir/enum.TerminatorKind.html) | General comparisons after a discriminator is already known | Investigate canonical discriminator dispatch instead of repeated variant tests. Preserve ordered guards and exhaustiveness. Host call counts alone are insufficient justification. |
| [LLVM stack maps](https://llvm.org/docs/StackMaps.html) | Locating live references at explicit safepoints | Compare current continuation/root materialization with stable metadata and ownership. Current liveness and parked-frame roots already exist; do not assume the whole subsystem must be rebuilt. |

The next implementation decision needs measured operation ownership inside
execution, value materialization and root handling, plus startup profiling from
process creation. Establish exclusive costs and expected whole-application
benefit before selecting a representation or scheduler rewrite. Preserve complete
static checking, collection safety, async failure propagation and observable
application semantics in any replacement.

Reject a host-dispatch-only rewrite as the principal remedy on this evidence.
Also reject relaxed SQLite durability, fewer authenticated operations or changed
transaction work as performance shortcuts. Startup checking cost and sustained
application acceptance remain open; the overall goal is active.

## Reproduction and retained evidence

[Evidence archive](../plan/evidence/cpp-request-cost-attribution-2026-10-02/SHA256SUMS.json) (unavailable)
contains CPU XML, weighted attribution, complete category leaf tables, census
records, acquisition commands, benchmark reports, parsers and postchecks.
Raw Instruments trace bundles and the environment-bearing trace TOC remain local
and are excluded from the project archive.

Acquisition scripts require the original frozen database-write product stage.
They refuse to overwrite existing acquisition records. Use a fresh local stage
for a new acquisition; product versions and source hashes must be recorded anew.
For retained evidence, rerun the CPU parser against the archived XML and rerun
the census summarizer with the retained database build metadata available.
The hash manifest checks retained files independently of acquisition reruns.

The execution census has no completion footer. Truncation at a complete JSON-row
boundary cannot be independently excluded. Normal exit, qualified responses and
the complete host-census footer corroborate acquisition but do not prove complete
execution-event coverage. Counts remain diagnostic; no acceptance gate depends
on them. The standalone summarizer rechecks benchmark qualification and frozen
identities, and acquisition guards reject stale census, host, value-flow and log
files before a rerun.

Earlier wall-clock `sample` captures include blocked threads and must not be
interpreted as CPU percentages. An initial PID-selector failure and rejected
wall-attribution parser output remain local historical diagnostics and are not
used by the CPU conclusions above.
