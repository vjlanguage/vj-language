# C++ write tails: file lifecycle and bounded observer attribution

Status: independently replayed diagnostics from unchanged ordinary products on
ARM64/macOS. No production fix or new comparative performance score. Rust and
Cargo remain unchanged.

## Qualification and acquisition

The external observer now forwards fsync, pwrite, close, ftruncate and unlink
once with unchanged arguments and preserved return values and errno. Schema 2
records inner original-call intervals and outer observation intervals. The outer
bound includes classification, metadata probes, admission and publication-lock
waiting. Record stores, active-counter release, final clock read, unlock and errno
restoration remain outside it. This is bounded observer attribution, not complete
instrumentation overhead or exclusive storage service time.

The first fixture attempt failed before injection: its read-only ftruncate oracle
expected EBADF, while Darwin returned EINVAL. The failed stage retains its logs
and exact fixture source. The fresh qualifier uses EINVAL, consistent with
[Apple's ftruncate contract](https://developer.apple.com/library/archive/documentation/System/Conceptual/ManPages_iPhoneOS/man2/ftruncate.2.html).
Plain and injected fixture behavior agrees on results, errno, persisted bytes,
journal deletion, missing-file errors and unrelated regular-file/pipe operations.
The qualified fixture records 212 calls across five threads. It establishes
observer behavior; it does not qualify language performance.

AOT and native each complete 20 alternating VJ/Node pairs, 10,000 authenticated
category edits per process, concurrency 16 and persistent HTTP connections.
Ordinary VJ cold-source execution has source caching disabled. Response status,
bodies, required headers, exact database state before and after graceful shutdown,
public reads and normal exits independently replay: 800,000 valid responses and
80 normal application exits. Node v24.14.1 and Express 5.2.1 identities remain
pinned to the accepted five-policy matrix.

All 80 application observer ledgers complete with zero unknown classifications,
dropped records or active callbacks. There are no auxiliary observer processes
and no failed observed original calls. Each process has 230,332 calls:
30,051 fsync, 180,246 pwrite, 10,018 close, zero ftruncate and 10,017 unlink.
Total observed calls: 18,426,560. Identical counts support this fixed observed
file work, not complete VFS coverage or identical runtime configuration.

The 40 VJ service ledgers contain 1,602,920 complete jobs, of which 1,602,880
have accepted worker intervals. Independent replay uniquely contains 9,213,240
VJ calls within same-PID worker intervals. Each VJ process also has one database
file close outside those intervals; all 40 unmatched calls remain unassigned,
with maximum inner wall 0.007 ms. Temporal containment is not an HTTP request ID
or a cross-clock client/server association.

## Long worker intervals

All eight non-open worker jobs at least 20 ms are listed below. Values are
milliseconds; columns form a disjoint wall partition. Truncate contributes zero
in every row. CPU is exact worker thread CPU and is not part of that partition.

| Policy / round / PID / job | Worker wall | Worker CPU | fsync | pwrite | close | unlink | Bounded observer-only | Residual |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| AOT / 18 / 50000 / 15022 | 30.326 | 0.461000 | 0.145 | 0.103 | 0.003 | 0.052 | 0.034 | 29.989 |
| AOT / 20 / 50252 / 17224 | 24.112 | 0.353750 | 12.113 | 0.070 | 0.004 | 0.066 | 0.028 | 11.831 |
| Native / 2 / 50775 / 38324 | 48.588 | 0.434167 | 0.137 | 0.111 | 0.002 | 0.040 | 0.049 | 48.249 |
| Native / 7 / 51430 / 8040 | 75.801 | 0.299791 | 23.470 | 0.048 | 0.003 | 52.189 | 0.028 | 0.063 |
| Native / 7 / 51430 / 8050 | 30.358 | 0.369583 | 0.107 | 0.089 | 0.003 | 0.046 | 0.032 | 30.081 |
| Native / 9 / 51756 / 12582 | 69.230 | 0.525833 | 0.193 | 66.359 | 0.005 | 0.064 | 2.485 | 0.124 |
| Native / 12 / 52271 / 19252 | 61.225 | 0.288708 | 61.010 | 0.057 | 0.004 | 0.061 | 0.031 | 0.062 |
| Native / 13 / 52332 / 26086 | 84.729 | 0.400125 | 84.049 | 0.070 | 0.003 | 0.485 | 0.028 | 0.094 |

Every listed operation is DbExecuteOrNull (host identity 49). The 75.801 ms job
identifies a journal unlink boundary in addition to synchronization; the 69.230 ms
job mainly lies inside positioned writes. Other jobs are dominated by sync.
A syscall wall interval can include descheduling; it is not pure device latency.
Close contributes little in these rows and no truncate call occurs in the capture.
Several jobs still have substantial unexplained wall, including 48.249 ms. That
residual includes unobserved work, scheduling and the omitted observer tail; it
cannot be declared VM overhead, lock wait or exclusive SQLite CPU.

Diagnostic p95 ranges, excluded from scores:

| Policy | VJ p95 range (ms) | Node p95 range (ms) |
| --- | ---: | ---: |
| AOT | 5.292750–5.992791 | 9.149208–9.465209 |
| Native | 5.323625–5.787166 | 9.389834–10.054458 |

These new processes do not explain the previous 112.245 ms residual or the original
scored AOT process retrospectively. Instrumented RSS and timing include observer
costs and cannot replace the ordinary uninstrumented acceptance matrix.

## Source audit: omitted directory synchronization

A concrete coverage gap is now identified. The observer's descriptor classifier
only admits regular files matching the database or sidecars. It intentionally
skips nonregular descriptors, including directories. Consequently its zero
unknown-classification count does not establish coverage of directory fsync.

The vendored SQLite implementation in `src/vendor/sqlite/amalgamation/sqlite3.c`
has two relevant paths:

- `unixSync` (line 41743) may open and fsync the parent directory when
  UNIXFILE_DIRSYNC is set, then close the directory descriptor.
- `unixDelete` (line 44505) may fsync the parent directory after journal unlink
  when its dirSync argument requests it.

SQLite's [atomic commit description](https://www.sqlite.org/atomiccommit.html)
explains the durability role of journal creation/deletion and synchronization.
This source establishes that omitted directory work is possible, not that any
particular residual interval used those branches. Runtime flags, actual directory
calls and their durations remain unobserved. fcntl lock/full-sync calls, other VFS
operations and scheduling also remain outside the current capture.

The next probe must include canonical database-parent directory sync/close with
an explicit directory tag, while keeping sockets, pipes and unrelated directories
outside the target. It must qualify directory success/failure forwarding and
errno before fresh application acquisition, then independently partition worker
intervals again. Do not edit or reinterpret this sealed capture to add coverage.

A production persistence redesign must follow that attribution and preserve
transaction isolation, durability, error handling, connection ownership and
shutdown draining. [WAL](https://www.sqlite.org/wal.html) is a mature comparison
with reader/writer concurrency and checkpoint obligations; FULL retains commit
synchronization, and NORMAL changes power-loss durability. WAL is not selected or
implemented here. Increasing worker count cannot remove one exclusive connection
lease or a storage barrier. Removing sync or changing transaction grouping is not
an equivalent performance fix.

## Evidence and acceptance

`../plan/evidence/cpp-sqlite-file-lifecycle-qualified-2026-10-04/` retains source,
fixture/build records, exact guarded acquisition commands, response reports,
per-PID syscall files, service ledgers and three passing independent replays.
`replayed-syscall-worker-boundaries.json` records the strict schema, clock and
containment checks, distributions, disjoint partitions and unmatched calls.

The original uninstrumented AOT category-edit p95 failure remains 22.904917 ms
versus Node 8.877875 ms (2.580000x). No production source changed in this stage;
there is no measured improvement and the broader goal remains active. After an
owning replacement, repeat correctness and ordinary uninstrumented comparisons.

## Subsequent directory-inclusive capture

A [fresh qualified replay](vj-cpp-write-directory-sync-results-2026-10-04.md)
observes 10,017 directory syncs per process, with VJ maximum 0.018 ms. This
rules out large directory-sync waits in those new processes; it does not explain
this report's older 48.249 ms residual. Its four DbExecuteOrNull long jobs are
mostly inside file sync/write. The sealed snapshot of this report is retained.
