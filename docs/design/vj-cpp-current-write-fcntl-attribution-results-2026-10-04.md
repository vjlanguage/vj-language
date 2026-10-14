# C++ current persisted-write fcntl and pre-write gap results

Status: full application acquisition and independent client, server, syscall and residual-gap replays passed. Diagnostic evidence only; no runtime fix or scored performance improvement. The mainstream-performance goal remains active.

## Acquisition and qualification

The exact qualified schema-4 external library ran only in measured application children. Three ten-pair cohorts cover trace-JIT/rollback FULL, native-baseline/rollback FULL and trace-JIT/local-WAL FULL. All 60 application processes completed normally with 600,000 validated responses, exact storage/persistence contracts and retained final database archives. Independent server replay covers 30 services and 1,202,190 jobs. Strict syscall replay validates 16,833,830 calls, complete bounded lifetimes and exact measured-PID coverage; no helper captures are expected. No retained C++ product or Rust source changed.

Node explicitly remains outside the SQLite fcntl hook. Its other file-call records are retained. This instrumentation asymmetry and observer overhead prohibit cross-runtime performance scoring. Ordinary source application execution and complete static checking are retained.

## Largest uncovered intervals

All six worker tasks at least 20 ms have their largest uncovered interval between the end of a database-file F_SETLK observation and the beginning of a journal pwrite observation at offset zero. These are observed call boundaries, not measured journal-open durations.

| Policy / PID / round / job | Worker wall ms | Worker CPU ms | Captured fcntl ms | Residual ms | Largest gap ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| cpp-trace-jit / 28573 / 8 / 32341 | 139.615000 | 0.539666 | 0.008000 | 139.169000 | 139.105000 |
| cpp-trace-jit / 28573 / 8 / 17433 | 113.056000 | 0.689917 | 0.011000 | 112.530000 | 112.444000 |
| cpp-trace-jit / 28573 / 8 / 32359 | 22.709000 | 0.491125 | 0.008000 | 21.877000 | 21.820000 |
| cpp-native-baseline / 30304 / 4 / 35034 | 22.204000 | 0.726167 | 0.018000 | 21.715000 | 21.640000 |
| cpp-native-baseline / 29810 / 2 / 5945 | 20.418000 | 0.648417 | 0.010000 | 19.896000 | 19.827000 |
| cpp-trace-jit / 28573 / 8 / 31284 | 20.028000 | 0.551334 | 0.011000 | 19.614000 | 19.552000 |

In the longest worker, file calls total 0.326 ms: fsync 0.103, pwrite 0.172, close 0.005, unlink 0.038 and fcntl 0.008. Bounded observer-only time is 0.120 ms. Together they account for 0.446 ms of 139.615 ms, leaving 139.169 ms; one gap contains 139.105 ms. These particular long waits are not dominated by captured fcntl calls.

Across VJ processes, 5,412,160 F_SETLK calls total 4.534068 seconds with a maximum elapsed call of 5.816 ms. Fifty F_GETLK calls total 0.067 ms. The capture has no target F_SETLKW or F_FULLFSYNC calls. This distinguishes the fixture's qualified ABI inventory from the actual application's inventory. Kernel-call wall is not exclusive lock or disk waiting.

## What remains unresolved

The pre-write gap may include journal opening/creation, database metadata, reads, internal synchronization, allocation-related waiting, scheduling and observer bookkeeping after the observation-end timestamp. In particular, the observer publishes its record and releases its gate after that timestamp; this unbounded tail is not automatically SQLite cost. Bound that tail before assigning the gap to product behavior. The [next-boundary decision](vj-cpp-journal-prewrite-wait-boundary-2026-10-04.md) prioritizes that correction and typed VFS journal-open observation, followed by lower-level partition only if justified.

The pinned SQLite source and [official atomic-commit description](https://www.sqlite.org/atomiccommit.html) place journal preparation between locking and journal writes; the [VFS API](https://www.sqlite.org/c3ref/vfs.html) gives a typed opening boundary. This is a source-informed experiment selection, not proof that open or metadata consumed the gap. No pool, VM, GC, compiler or durability rewrite is selected from these observations.

There is no HTTP-request/job mapping or exclusive end-to-end cost attribution. New process observations cannot retrospectively identify the older scored 2.148858 p95 pair or an older 74.422 ms worker. Those findings remain unresolved. Existing scored ratios are unchanged, and default selection, valid-artifact warm startup and broader workloads remain unqualified.

## Retained corrections

The initial full-app attempt injected the library into the whole child process tree. The legacy schema migrator linked a different SQLite identity and was rejected before any measured application. That failed generation retains 27 sealed files and a hash-verified old harness source. The injection owner is now the measured application spawn: paired selectors require diagnostic mode, reject inherited conflicts, disclose the boundary and require exact ledger-PID equality. Provisioning semantics and workload do not change.

The initial schema-4 syscall replay passed numerical checks but inherited obsolete coverage prose listing fcntl as unobserved. Its complete source/receipt/summary/log closure remains archived. The owning replay source was corrected and rerun; numerical output matches exactly except the corrected limitation string. Residual gaps have their own reviewed source-bound independent replay.

Command journals record only allowlisted execution configuration through the shared environment recorder. Prior credential-bearing journals have authenticated private originals and explicit public substitutions, documented by the evidence-environment recording decision. No credential values are published.

## Provenance and disposition

Evidence: `docs/plan/evidence/cpp-current-write-fcntl-application-owner-2026-10-04/`. Client, server, syscall and gap replay command receipts bind terminal exit zero to unchanged drivers and exact summary identities. Raw ledgers, reports, command environments, persisted databases, input manifests, review records and failed attempts remain retained.

Backend benefit is narrowing real persisted-write wait attribution. Agent verification improves with executable identity, exact PID coverage and independently reconstructable gaps. Placement is external diagnostic tooling and a measurement harness boundary, with no language feature, Rust change or product compatibility layer. This round advances diagnosis and measurement correctness; it does not claim a faster runtime.
