# SQLite global allocation statistics: configuration and contention audit

Status: Confirmed configuration difference and candidate mechanism. Ten-round source-read scoring and a subsequent matched diagnostic profile have completed. No allocation-statistics implementation change or causal gain claim has been made.

## Observation

The completed ten-round bounded-pool comparison improves paired throughput24.9% but increases CPU per response47.1%. All selected Node floors pass; full production qualification remains incomplete. The
configuration audit therefore investigates shared costs exposed by concurrent
database work, rather than assuming that a second connection doubles throughput.

The exact Node v26.10.0 executable reports SQLite 3.53.4 and
`DEFAULT_MEMSTATUS=0`, `THREADSAFE=1`, `TEMP_STORE=1`. The ordinary new VJ product's
source probe also reports SQLite 3.53.4; neither explicit `DEFAULT_MEMSTATUS=0`
nor `DEFAULT_MEMSTATUS=1` is listed by its compile-option interface. Absence of an
option is not a runtime boolean measurement. The selected CMake owner declares
no memory-statistics override, the bundled source defaults it to one, and the
selected connection implementation does not turn it off at initialization.
Commands and output are retained under
`docs/plan/evidence/cpp-bounded-pool-20261007T165321Z/sqlite-config-*`.

An initial probe with an implicit async-main result failed before execution with
`source type graph kind is not implemented: 16`. The explicit `-> int` probe
passes. Both source revisions and failures are retained. Implicit async-main
coverage remains a separate static/entry acceptance gap; this audit does not
change that language contract.

The same implicit-result source passes ordinary `vj check` (exit zero). Type kind
16 is `TypeKind::TYPE_UNKNOWN`, not a supported execution shape. This establishes
a check/run admission disagreement: unresolved result metadata reaches checked
type-graph capture. Resolve or diagnose it at semantic result completion before
publishing a checked source owner; converting arbitrary unknown graph nodes to
void/any at lowering would conceal the owning defect. The current benchmark uses
the unchanged explicit-result application and is unaffected. Record:
`implicit-async-check.json` with the retained run failure.

## Mature implementation and mechanism

Node's official SQLite build defines `SQLITE_DEFAULT_MEMSTATUS=0`.
[Node SQLite build](https://github.com/nodejs/node/blob/main/deps/sqlite/sqlite.gyp).
The actual executable's compile-option result establishes that setting for the
measured control, independently of the current upstream branch.

SQLite documents that disabling global memory statistics avoids a mutex on each
allocation and deallocation while retaining per-connection statistics.
[SQLite memory allocation](https://www.sqlite.org/malloc.html).
The bundled implementation's `sqlite3Malloc` and `sqlite3_free` enter `mem0.mutex`
when `sqlite3GlobalConfig.bMemstat` is enabled. This shared lock remains relevant
even when distinct connections are exclusively leased and opened with NOMUTEX.
It is separate from connection safety and write transaction locking.

## Evidence required before implementation

1. Finish and replay every bounded-pool cohort, preserving CPU regressions and
   all failed floors. Do not discard inconvenient rounds.
2. Profile the ordinary two-connection product and matched Node work separately
   from scored timing. Quantify allocation/statistics paths, lock waits and unknown
   samples; do not infer CPU contribution from this configuration difference alone.
3. Audit the selected owner for global memory-statistics and soft/hard SQLite heap
   limit consumers. Turning off statistics changes those interfaces and cannot be
   described as free. Preserve ordinary process RSS accounting, bounded admission,
   detached-result budgets and required per-connection state.
4. Compare a consistent dependency build default with early runtime configuration.
   The latter is process-global and must precede initialization, so repeated
   per-connection `sqlite3_config` calls are unsuitable.
5. If evidence selects a change, bind it to all C++ strategies' actual SQLite build
   owner and dependency identity tests. Retain thread safety, durability, SQL,
   transactions, errors and actual work. Rebuild and rerun ordinary correctness
   and uninstrumented comparisons with fresh product identities.

This candidate addresses backend concurrency at the dependency allocation owner.
It is not a benchmark-only bypass or an explanation of the historical small-app
CPU gap. Broader execution, scheduling and value-representation attribution remains
required where SQL does not dominate the workload.

## Matched ordinary-product profile checkpoint

[Current product attribution](../plan/evidence/cpp-function-completion-v5-20261008T011500Z/paired-profile/README.md) (unavailable)
passes6,200 responses per lane with process/request-bound replay. Native sampled
CPU87.690s; Node sync55.281s; Node workers60.606s. Native exclusive mutex-leaf
CPU18.306s (20.876%), versus0.089s/0.168s. Native query ownership contains98.35%
of running samples, with direct malloc/free-path mutex stacks retained.
Inlined frames and other mutex owners remain distinct unknown attribution;
these weights are not elapsed waits or an established removable benefit.

A scoped consumer audit found no selected runtime caller of global SQLite
memory-statistics or soft/hard heap-limit APIs. One statement-owner regression
uses `sqlite3_memory_used` to detect setup-failure leaks. Disabling global counters
would make that assertion vacuous. Replace that test's observation with an
independent test-only allocator ledger before any default change; retain failure
injection and verify the ledger is nonzero during an owned connection. Keep
per-connection measurements, process RSS and engine result/admission budgets.

## Selected default and correctness prerequisite

Use `SQLITE_DEFAULT_MEMSTATUS=0` on the shared `vj_cpp_sqlite` build target,
matching the measured Node dependency default. Keep thread safety, storage
profiles, durability, SQL, statement caching and worker/pool widths unchanged.
There is no runtime selector or repeated per-connection reconfiguration.

Global SQLite allocation counters and their soft/hard heap-limit mechanisms are
not part of the selected public VJ resource-budget contract and have no selected
runtime consumer in the scoped audit. Disabling the counters changes those
optional SQLite interfaces; per-connection/statement accounting and process RSS
remain required. Embedders may explicitly configure SQLite before initialization,
but product benchmarks use the ordinary dependency default.

The statement-owner test now observes native allocations through wrappers around
the original SQLite allocator callbacks. It preserves size/rounding/init/shutdown
callbacks and application data, counts successful allocations and null-origin
reallocations, and keeps an allocation live when positive-size realloc fails.
The callbacks exist only in that test executable. A nonzero connection increment
prevents a vacuous zero-counter leak assertion. With global statistics explicitly
disabled, both statement-owner and statement-profile regressions pass.
Evidence: `docs/plan/evidence/cpp-sqlite-allocation-ledger-20261007T183135Z/`.

Next gates: linked compile-option identity, selected SQLite/database resource
components, representative source/artifact reads and complete admitted post cases,
then ten alternating uninstrumented rounds against the frozen stats-enabled
product and both Node modes. Retain every metric and individual failure. No causal
CPU improvement or broader acceptance is claimed until that comparison passes.

## Product build-owner correction

A CMake-only definition built successfully but the ordinary product probe still
reported neither explicit MEMSTATUS compile option. The failure is retained in
`docs/plan/evidence/cpp-sqlite-memstatus-20261007T183238Z/`; no performance capture
was started from that ineffective configuration. Inspection found that Zig's
`addCheckedHostLibraries` compiles the amalgamation directly for the CLI and
frontend test artifact, while component tests use the CMake target.

Both owners now force-include one project-owned SQLite policy header before
amalgamation compilation. This replaces duplicated numeric definitions and
ensures the compile-option table sees the same default. The first Zig attempt
used an include-search spelling; its cache checker required a concrete file path
and returned CacheCheckFailed. That failed acquisition is retained under
`cpp-sqlite-policy-20261007T183539Z`. The Zig flag now uses `b.pathFromRoot` to bind
the exact header file for dependency hashing. No cache clearing or retry with an
unchanged command was used. Fresh product probe and correctness remain required.

## Current shared-policy product admission

[Admission evidence](../plan/evidence/cpp-sqlite-policy-v2-20261007T183834Z/README.md) (unavailable) verifies ordinary `vj run` uses SQLite3.53.4 with explicit default0; all1,116 selected read responses and all32 post cases pass across source/artifact/Node controls. Four shared-policy components pass and44 Rust/Cargo pins remain unchanged. Ten-round scoring now compares this product against frozen stats-enabled v5 and both Node modes. Causal benefit and full production acceptance remain unproved until complete replay and the remaining matrix gates.
