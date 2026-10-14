# Persistent Journal Ordinary Application Qualification

Status: five fresh C++ products and equivalent ordinary applications qualified.
New performance ratios remain unknown. Scope: C++ products and pinned Node
v24.21.0; Rust is excluded.

## Implemented mechanism

The [storage ownership decision](vj-cpp-persistent-journal-owner-decision-2026-10-04.md)
replaces duplicated profile enums and binary mode selection with one immutable
C++ policy table. The [Node contract](vj-node-persistent-journal-contract-results-2026-10-04.md)
uses a corresponding immutable table shared with benchmark qualification.
PERSIST/FULL is an explicit general storage configuration on ordinary source
execution. The default remains DELETE/FULL. File locking remains NORMAL;
successful writes still finish SQLite's durable commit before responding.

Both rollback fixtures begin in DELETE file state. Each measured application
connection installs its own selected mode, so PERSIST configuration remains part
of startup. Fresh reports distinguish preparation state from connection policy.
The previous report schema and sealed replay drivers remain historical evidence.

## Fresh build and correctness evidence

Five serialized ReleaseFast builds used distinct `-Dcpp-solution` flags and fresh
canonical prefixes. All completed successfully. Their 1,394 installed product
files were pinned and independently reverified. The five policies were native
baseline, typed-slot interpreter, tiered JIT, trace JIT and whole-program AOT.
These counts include installed headers, libraries and runtime files; they are
not five language implementations or performance measurements.

The revised qualifier and independent replay passed:

| Check | Executed result |
|---|---:|
| Ordinary persisted-source storage gates, including default and `auto` | 25 |
| Ordinary full VJ/Node application runs | 30 |
| Validated durable-write load responses | 1,200 |
| Separately archived application databases and sidecars | 30 |
| Terminal zero-exit producer commands with confirmed process-group exit | 55 |
| Rust/Cargo input identities unchanged | 3,399 |

Every execution policy ran DELETE/FULL, PERSIST/FULL and WAL/FULL. Each profile
ran the ordinary C++ source application and synchronous Node comparator in
separate invocations. The workload authenticated, performed real category edits,
checked response bodies and headers, observed exact committed state before and
after shutdown, and required graceful zero-exit shutdown. No prepared path or
source execution cache was used. Client diagnostics explicitly disabled score
admission; timings from this qualification are not performance results.

Each runtime's original database and existing sidecars were copied and byte
verified before another acquisition. Independent SQLite reads operated on a
derived copy, preserving the raw archive even if a read-only WAL connection
created sidecars. Complete raw file inventories and hashes were rechecked.
Internal APFS admission was recorded before launch and for the actual database.

## Retained failures and review limits

The first full-application qualifier falsely rejected a valid C++ result because
a reviewer recommended the wrong Python string escaping for the independent
mutation expectation. Actual decoded bytes were checked: newline byte 10 and
one backslash byte 92. The normal Python literal matches the JavaScript contract.
The original producer, reviewer error, failed receipt, report and raw database
remain retained. The corrected producer used a fresh acquisition directory.

Earlier review also corrected paired archival that would have overwritten the
C++ database, unbounded inspection probes, incomplete policy admission and raw
archive verification that could miss new sidecars. The final revised producer
was approved by source review before execution. Reviewer approval is separate
from executed acquisition and independent replay.

All receipts, commands, source identities, logs, failed records and archives are
in `../plan/evidence/cpp-persist-five-products-2026-10-04/`. Fresh installed
products remain under `zig-out/performance/cpp-persist-five-products-2026-10-04/`.
The prior 124 retained product files were also reverified unchanged.

## Performance boundary and next measurement

The confirmed earlier diagnostic samples put 44.143 ms in a journal open and
30.197 ms in a different journal unlink. They establish expensive operations in
those captures; they do not establish the exact cause of the earlier scored
trace-JIT p95 failure or exclusive kernel attribution. PERSIST removes routine
commit unlink and repeated creation metadata, while NORMAL locking still permits
journal closes and subsequent opens. Its HTTP and startup benefit is unmeasured.

The next acquisition must compare uninstrumented ordinary cold-source startup,
sustained reads and durable writes for all five policies and three separately
reported profiles. It must retain all per-pair gates and absolute values.
PERSIST success cannot replace the historical DELETE/FULL failure. Default
cutover, valid-artifact warm startup and broader workload/platform acceptance
remain open. No overall completion percentage or performance-floor claim is made.
