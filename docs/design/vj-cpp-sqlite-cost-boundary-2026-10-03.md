# SQLite CPU ownership decomposition

Status: the C++ compiled statement lifetime replacement is implemented and has passed read-only review, five ReleaseFast builds, one hundred source gates and three Debug component tests. A retained native comparison qualifies a sustained improvement on the original nineteen-route workload. Fresh five-product Node and authenticated mutation qualification passes on the fixed workloads. No Rust code is changed.

The preceding ordinary nineteen-route diagnostic attributes 42.75% of stable-thread CPU to two SQLite workers. This is a component budget, not proof that SQL preparation explains the Node gap. Existing `SqliteConnection::query/execute` prepares and finalizes each operation. The [SQLite statement lifecycle](https://www.sqlite.org/c3ref/stmt.html) explicitly separates compilation, parameter binding, stepping, reset and destruction; [prepare](https://www.sqlite.org/c3ref/prepare.html) constructs the executable SQL program and can be repeated implicitly during stepping after schema or plan-sensitive binding changes.

## Measurement owner

A connection-local optional observer records thread CPU for preparation, binding, stepping, row decoding and finalization, plus query/execute parent intervals under the held connection mutex. Its owner lives with the existing connection; the connection mutex serializes all counter mutation. Statement RAII retains finalization ownership. Scope destruction records failures and early returns as well as success. Parent intervals include child scopes and must not be added to them.

Configuration is read at connection construction through `VJ_CPP_SQLITE_COST_PROFILE_FILE`. Disabled observation opens no file, reads no CPU clock and records no data. Enabled observation aggregates fixed-size integer counters. Each connection records one opening and one completion using PID plus a monotonic epoch. Fixed-size buffers avoid C++ allocation during cleanup; pointer reuse cannot conceal missing completion. It records no SQL, parameters or returned data. Invalid files, clock failures, incomplete writes and counter overflow explicitly invalidate the diagnostic. Initial qualification uses POSIX thread CPU clocks; unsupported enabled configurations fail explicitly.

The observer changes neither SQL admission, authorizer, transactions, pool leases, statement lifetime, row ownership, source syntax nor any backend policy. No result cache or prepared benchmark route is introduced. Row conversion into runtime values and task handoff are outside this connection owner and remain separate costs. Per-phase clock-call overhead is retained as a measurement limit; instrumented acquisitions cannot score performance.

## Qualification

Review the observer and statement destruction ordering, run connection/transaction/error ownership checks and ordinary-source gates, then acquire complete connection summaries through the normal product command on the unchanged nineteen-route workload. Validate every response, normal shutdown, connection completion and phase/parent counters. Compare disabled observation against the retained predecessor before adopting the observer. Preserve source/product identities and report absolute CPU costs, operation counts, variability and unresolved costs.

Only after these measurements can a replacement statement ownership policy be selected. Any later reuse mechanism must independently preserve schema invalidation, parameter isolation, error recovery, authorizer checks, transaction visibility, bounded memory and connection shutdown. A faster diagnostic or fewer statement objects alone cannot qualify a workload speedup.

## Measured component cost

Three native ordinary-source acquisitions each validate 40,000 original nineteen-route responses at concurrency sixteen. All exit normally with graceful shutdown, comparative scoring disabled and source artifact reuse disabled. Each child records exactly one complete connection lifecycle and 56,874 query operations, including readiness/warmup and shutdown. Every operation has one prepare, one binding and one finalization; stepping records 113,748 calls, and row decoding records 56,874 calls. These counters describe this fixture, not arbitrary application behavior.

| Thread CPU scope | Run 1 (ms) | Run 2 (ms) | Run 3 (ms) |
| --- | ---: | ---: | ---: |
| Query parent | 1,379.858 | 1,356.738 | 1,364.753 |
| SQLite prepare | 775.470 | 760.855 | 768.864 |
| Parameter binding | 8.846 | 8.908 | 8.801 |
| SQLite step | 498.232 | 490.650 | 490.295 |
| Row decoding | 18.183 | 18.248 | 18.295 |
| Statement finalization | 31.841 | 31.273 | 31.423 |

Preparation is 56.08–56.34% of the measured query parent, approximately 13.38–13.64 microseconds per compilation. It is the largest confirmed child cost within this SQL owner. Stepping is approximately 36%; binding and decoding are smaller. This narrows the next action to executable SQL lifetime; it does not establish SQL preparation as the unique overall runtime root.

Phase CPU covers the complete connection lifetime. The benchmark's process CPU is a delta over the load interval only; dividing these unmatched intervals would produce a false whole-process percentage. Parent scopes include child scopes, and thread-clock overhead is not subtracted. Transaction controls, pool/queue activity, mutex acquisition, runtime SqlValueCodec publication and task settlement remain outside this owner.

## Mature implementation comparison

[SQLite](https://www.sqlite.org/c3ref/stmt.html) permits repeated bind/step/reset cycles on one compiled statement. [Node StatementSync](https://nodejs.org/api/sqlite.html#class-statementsync) provides an explicit reusable compiled owner. [Go database/sql](https://go.dev/doc/database/prepared-statements) ties prepared execution to connection/transaction semantics. [rusqlite's statement owner](https://github.com/rusqlite/rusqlite/blob/master/src/cache.rs) retains bounded connection-local compiled statements and clears bindings on return. These mechanisms retain executable SQL; they still execute each query and observe current database data. The linked current Node documentation is design research; it does not change the frozen benchmark runtime version or introduce its newer APIs into the benchmark.

| Candidate | Effect and cost | Decision |
| --- | --- | --- |
| Connection-owned bounded compiled SQL | Replace operation-owned compilation/destruction with connection-owned executable lifetime; ordinary query APIs still bind, step and detach rows on every call | Selected design direction; implementation and benchmark benefit unproven |
| New explicit public Statement capability | Expose executable lifetime to applications; requires new APIs and application migration | Not selected for the internal owner replacement |
| More compilation workers | Distribute repeated compilation while retaining its CPU cost, synchronization and memory | Does not address the measured repeated work |
| Startup-specific precompilation or response retention | Depends on selected benchmark statements or can skip current database reads | Rejected under the ordinary-path and equivalence contract |

## Selected replacement invariants

One connection owns one bounded statement catalog. Exact admitted SQL bytes identify executable SQL; parameters and rows never enter the identity. The existing connection mutex serializes borrowing, binding, stepping, cleanup and catalog mutation. A borrowed statement cannot outlive its synchronous operation or connection. Every call retains parameter-count/type admission and executes the real statement.

Compile on the first ordinary operation that needs the SQL, never from a benchmark preload. Publish catalog entries only after single-statement admission and successful compilation. Entries represent the same validated SQL source; NUL/length checks remain per call. Authorizer policy stays connection-owned and must not be bypassed by reuse. Trusted transaction controls remain service-owned.

After an operation, reset execution and clear all bindings before an entry can be borrowed again. Cleanup must not allocate C++ memory. Reset/clear failures retire the entry rather than publishing incomplete state. Failure remains visible through the existing operation result; neither a stale row nor successful fallback can conceal it. Detached rows retain their independent ownership.

Use SQLite's supported schema/plan invalidation protocol. A compiled statement must observe schema changes, changed parameters, current time and transaction visibility. Recompute idle memory charges after automatic recompilation. Bound both entry count and retained SQL/executable memory; exceeding the idle budget retires executable ownership without changing accepted SQL or executed work. Eviction and connection close finalize retained statements before closing SQLite. Unused entries cannot keep a closed connection or transaction alive.

All five backend policies share this SQL owner; no additional benchmark selector or prepared application route is introduced. Correctness gates must cover changing bindings, wrong parameter counts, schema replacement, errors followed by reuse, BLOB rejection, writes/RETURNING, triggers, transaction rollback/commit, concurrent callers, eviction and allocation failures. Retained/current ordinary nineteen-route and authenticated mutation comparisons must include cold readiness, first valid responses, sustained CPU/throughput/p95 and memory. Only those comparisons can establish benefit or reject the selected policy. No frontend startup reduction is predicted from this SQL owner replacement.

## Observer correctness and disabled control

The qualification in this section belongs to the diagnostic predecessor, which
still compiled each operation. It must not be transferred to the statement
lifetime replacement described below.

All five ReleaseFast builds and fifteen route smoke checks pass, followed by one hundred ordinary-source semantic/runtime gates. Three assertion-active Debug component tests pass: SQLite connection, worker queue and database task service. The same three tests pass again with observation enabled, validating 25 complete connection lifecycles and preserving the existing allocation-free C++ cleanup checks. This is a three-component qualification, not a full engine suite.

Twenty alternating retained predecessor/current native pairs validate 4,800,000 original nineteen-route responses, 120,000 per child, concurrency sixteen. Observation and source artifact reuse are disabled. The control does not demonstrate SQL optimization because executable lifetime is unchanged. Full application parity and fresh five-product Node qualification remain unmeasured for this diagnostic generation.

| Disabled-observer control metric | Paired current/predecessor median | Bootstrap 95% interval |
| --- | ---: | --- |
| First valid readiness | 1.006895 | 0.977572–1.021439 |
| All sampled routes ready | 1.001591 | 0.982146–1.021246 |
| CPU per valid response | 1.000000 | 0.998518–1.001485 |
| Throughput | 1.000259 | 0.999554–1.001730 |
| p95 latency | 0.998301 | 0.997588–1.000078 |
| End RSS | 0.996845 | 0.991554–0.999904 |

Startup, CPU, throughput and p95 intervals include one; no measured change is established for those metrics. The end-RSS interval is below one, but its cause is unmeasured and this observer is not claimed as a memory optimization. End RSS is not peak memory. [Frozen builds, source gates, complete connection events and retained controls](../plan/evidence/cpp-sqlite-cost-owner-2026-10-03/README.md).

## Implemented statement lifetime owner

`SqliteConnection::Impl` now owns `CompiledStatements`, shared by all five C++
backend policies. A stable list owns exact SQL strings and idle SQLite programs;
a string-view index borrows those list-owned strings. The connection mutex
serializes checkout and return. A synchronous operation lease moves the program
out of its idle entry and returns it only after successful reset and binding
clearance. No request parameters or rows are retained in the index.

Initial idle limits are 64 entries and 2 MiB of SQL bytes plus SQLite's reported
statement memory. These are explicit bounded design choices, not measured optimal
settings or a bound on total process memory. Oldest idle entries are finalized
when a return exceeds either limit. An oversized program remains operation-owned
and executes the same SQL. Memory charges are refreshed after execution, including
automatic schema/plan recompilation. No SQL is compiled before its first ordinary
use, and no application or benchmark API has changed.

Publication allocations precede execution. If index publication throws, the
unpublished entry is removed and RAII still owns the compiled program. Return,
eviction and close perform no C++ allocations. Reset or binding-clear errors
retire the program; successful operations explicitly inspect cleanup status
before reporting success. Existing failures keep their operation diagnostics.
Close finalizes idle programs before closing the database. Transaction controls
and authorizer policy remain connection-owned.

Diagnostic schema 2 adds `reset` and `close` scopes. Finalization can now occur at
connection close, outside a query parent. Analyses must therefore include the
close parent when accounting for finalization; the old query-only phase-sum rule
is inapplicable. The retained schema-1 measurements remain historical evidence
for per-operation compilation. Neither diagnostic version scores performance.

Three assertion-active Debug components pass after the replacement: connection,
worker queue and database task service. Additional connection checks cover
changing/null/text/float bindings, wrong parameter counts followed by recovery,
constraint failure followed by success, ALTER/DROP/recreation, detached rows,
more than 64 distinct statements, oversized SQL, and allocation-free close and
destruction. Existing concurrency, transaction, authorizer and RETURNING gates
also execute. These behavioral checks do not directly measure retained entry
count or charged memory. Allocation-failure injection and cross-platform
qualification remain open. Read-only C++ review reports no blocking findings.

The frozen replacement stage is
`zig-out/performance/cpp-sqlite-statement-owner-2026-10-03`. The completed native
control below establishes a scoped runtime improvement; fresh five-product Node
and mutation qualification is documented separately. This replacement does not resolve
or qualify the frontend startup ownership work.

### Replacement mechanism acquisition

Five ReleaseFast products and fifteen route smoke checks pass. One hundred
ordinary-source gates pass without source or installed-resource identity changes.
The three Debug database components also pass with schema-2 observation enabled,
recording 26 complete connection lifecycles. This remains three executed Debug
components; checking assertion flags for 59 test translation units does not mean
all 59 tests were executed.

Three original nineteen-route acquisitions validate 120,000 responses in total.
Every connection executes 56,874 query operations and 56,874 resets. Each records
twenty explicit preparations and twenty finalizations, rather than 56,874 of each
in the predecessor. This establishes ordinary executable retention without
removing queries or current database reads. It does not count SQLite's internal
automatic recompilations, whose CPU remains within stepping.

| Instrumented whole-connection CPU | Run 1 (ms) | Run 2 (ms) | Run 3 (ms) |
| --- | ---: | ---: | ---: |
| Query parent | 770.577 | 711.469 | 712.765 |
| Explicit prepare | 0.698 | 0.766 | 0.773 |
| Bind | 16.654 | 15.718 | 15.603 |
| Step | 650.150 | 599.863 | 598.299 |
| Decode | 19.179 | 17.149 | 18.976 |
| Reset and clear bindings | 8.558 | 8.299 | 8.356 |
| Finalize | 0.029 | 0.035 | 0.031 |
| Close parent | 0.065 | 0.072 | 0.068 |

The change in instrumentation density and the unmatched load/connection intervals
prevent deriving a comparative process speedup from this table. In particular,
the step cost does not disappear and is higher than in the predecessor diagnostic.
Its cause is not isolated. The disabled-observation product acquisition below is
the evidence for sustained improvement.

### Retained native product comparison

Twenty alternating predecessor/current native pairs validate 4,800,000 responses,
120,000 per child at concurrency sixteen. All forty children exit normally and
gracefully. Both products use ordinary source compilation without source artifact
reuse, on unchanged nineteen-route inputs, datasets and response oracles. All
instrumentation is disabled. The frozen source difference consists of the two
SQL owner/profiler implementation files and the connection test; Rust, application
sources, benchmark logic and other runtime components are unchanged.

| Metric | Predecessor median | Current median | Paired current/predecessor median [bootstrap 95%] |
| --- | ---: | ---: | --- |
| First valid readiness, ms | 43.246917 | 43.066396 | 1.002940 [0.984135, 1.008109] |
| All sampled routes ready, ms | 51.454688 | 51.264958 | 0.996039 [0.983318, 1.008110] |
| CPU per valid response, ms | 0.084250 | 0.065667 | 0.779368 [0.777338, 0.780863] |
| Throughput, responses/s | 17,413.366 | 20,408.996 | 1.172317 [1.170869, 1.176487] |
| p95, ms | 1.855396 | 1.553271 | 0.836931 [0.834741, 0.838695] |
| End RSS, bytes | 85,073,920 | 84,942,848 | 0.999132 [0.993742, 1.002315] |

This owner replacement reduces measured process CPU per response by about 22.1%,
raises closed-loop throughput by about 17.2%, and reduces p95 by about 16.3% on
this fixed workload. Startup and end-RSS intervals contain one; neither is an
established improvement. Paired ratio medians need not equal the quotient of
absolute medians. Bootstrap resamples twenty pairs 10,000 times with seed 42.
Complete ranges and commands are retained in the stage summary. End RSS is not
peak memory, and this is not maximum-capacity or multi-hour qualification.

Fresh five-product Node acquisitions now qualify 13,000,000 responses across
the fixed nineteen-route read and authenticated category-edit workloads, including
persistence checks. All 600 individual ratios and 60 central/interval metric gates
pass. [Absolute values, ranges, intervals and policy limits](vj-cpp-sqlite-statement-five-policy-results-2026-10-03.md). These results do not qualify other workloads or full application parity.
