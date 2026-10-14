# C++ write latency variance: measured ownership

Status: reproduced diagnostic mechanism, not a production fix or a new performance
score. ARM64/macOS, ordinary cold-source C++ products. Rust and Cargo are unchanged.

## Generation and scope

The unchanged 7,706-input generation and five product identities are guarded by
the accepted post-retirement performance manifest. This investigation runs its
AOT and native products against the same Node counterpart, populated fixture,
authenticated category-edit route, 16 persistent clients and 10,000 writes per
process. Responses, headers, exact database state before and after graceful
shutdown, public reads and normal exits remain required.

Two independent acquisitions each contain 20 alternating VJ/Node pairs per
policy. Together they validate 1,600,000 responses and 160 normal application
exits. Client observations reconstruct every request span and completion-window
percentile. The second acquisition also validates 40 measured VJ database
services and 1,602,920 complete job lifecycles without dropped records.

All captures are explicitly instrumented and excluded from performance scoring.
They do not replace the uninstrumented five-policy matrix. Its AOT write round
10 remains a failed p95 pair: 22.904917 ms versus Node 8.877875 ms, or 2.580000x.
That original process has no database timeline; its exact cause remains unknown.

## Observations

| Acquisition | C++ policy | VJ request p95 range across 20 processes |
| --- | --- | ---: |
| Client observations only | AOT | 4.618666–5.122584 ms |
| Client observations only | Native | 4.618542–4.838667 ms |
| Client and database observations | AOT | 4.677875–5.381416 ms |
| Client and database observations | Native | 4.692584–26.951875 ms |

Two native processes reproduce a similar long-tail symptom. These are retained
observations, not evidence that instrumentation caused or removed the symptom.

| Native process | Round | Request p95 | Slowest write worker wall | CPU of that exact write job | Maximum client loop delay |
| --- | ---: | ---: | ---: | ---: | ---: |
| PID 19832 | 14 | 18.308791 ms | 137.445 ms, job 34500 | 0.243709 ms | 2.058239 ms |
| PID 19974 | 16 | 26.951875 ms | 144.260 ms, job 11162 | 0.198541 ms | 2.228223 ms |

Both jobs have compiler-host identity 49, `DbExecuteOrNull`, not an explicit
`DbCommit` operation. Their worker scopes encompass SQLite execution. The low
thread CPU establishes that those long worker wall intervals are mostly waiting
or descheduling; it does not identify a syscall. In the same processes, ordinary
query jobs execute quickly but wait for the service lease: `DbQuery` maximum lease
waits are 138.538 ms and 145.347 ms. Nullable queries show the same pattern.
Client GC maxima are 1.207416 ms and 0.945959 ms, respectively.

The records localize a server-side write wait and the resulting connection
queue. They do not provide a request-to-job identity map or correlate client
`hrtime` with server `CLOCK_MONOTONIC`; no exact end-to-end decomposition is
claimed. Overlapping job sums are not exclusive request latency. Job coverage
also includes startup, authentication and qualification.

## Owning design

`DatabaseTaskService::submit` opens each database handle with one connection and
a 100 ms busy timeout. The service has two worker threads, while `SqlitePool::Lease`
admits exclusive use of the connection. Additional workers cannot make that one
connection execute concurrently. A slow write can therefore delay subsequent
reads and writes through the lease owner.

Relevant source owners:

- `engine/cpp/include/vj/database_task_service.hpp`: admission, handle ownership
  and connection options.
- `engine/cpp/include/vj/sqlite_pool.hpp`: exclusive connection leases.
- `engine/cpp/src/sqlite_connection.cpp`: prepare, bind, step and finalize scopes.
- `engine/cpp/include/vj/database_task_timeline.hpp`: complete phase records.
- `include/vj/compiler_host_identity.hpp`: authoritative operation identities.

This shared path reproduces the symptom under native execution. Selecting another
compiler tier alone is therefore not a supported remedy for this observation.
The remaining split is filesystem synchronization, database lock/busy waiting,
other SQLite/VFS work, or operating-system descheduling inside the worker scope.

## Mature mechanisms and next decision

SQLite's [atomic commit design](https://www.sqlite.org/atomiccommit.html) explains
rollback-mode journal, locking and storage synchronization obligations. It makes
VFS synchronization and locking useful probe boundaries; it does not establish
the journal mode or cause in these processes. Its
[synchronous contract](https://www.sqlite.org/pragma.html#pragma_synchronous)
ties synchronization policy to durability. Disabling synchronization or reducing
durability cannot count as an equivalent language performance improvement.

Before changing the connection or persistence design:

1. Record the actual VJ and Node connection journal/synchronous settings, SQLite
   versions and VFS identities. Source defaults alone are insufficient.
2. Observe write-worker wall and CPU alongside bounded VFS sync, write and lock
   intervals and busy callbacks. Preserve return values, flags, retry semantics,
   lifetime and failure behavior. Keep observer work out of scored captures.
3. Distinguish measured I/O or lock intervals from residual off-CPU time. A VFS
   call can itself include descheduling; use scheduler evidence if needed.
4. Compare candidates against the measured cause and application transaction,
   visibility, ordering and durability contracts. Multiple connections, WAL or
   transaction grouping require that comparison; none is selected yet.
5. Replace the owning production design only after its invariants are explicit,
   then repeat ordinary uninstrumented equivalent workloads and retain every pair.

This runtime result does not explain startup semantic analysis. The
[startup investigation](vj-cpp-startup-next-owner-investigation-2026-10-04.md)
keeps semantic traversal and checked-fact ownership as a separate work item.

## Evidence and correction

Evidence lives in
`../plan/evidence/cpp-write-latency-variance-2026-10-04/`:

- `replayed-client-diagnostics.json`: first acquisition and reconstructed spans.
- `replayed-server-client-diagnostics.json`: second acquisition client replay.
- `replayed-server-ledgers-host-identities.json`: authoritative service replay,
  per-process operation distributions and individual slow-job wall/CPU pairs.
- Acquisition and independent replay `*-command.json` receipts record terminal
  completion; per-cohort journals pin reports, ledgers, inputs and drivers.

The original ledger analyzer used a worker-operation number to exclude open jobs.
Its raw lifecycle validation remains useful, but its non-open explanatory subset
is superseded. The corrected analyzer reads compiler-host identities from source,
excludes `DbOpen` identity 46 and names operations from that same owner. Original
files are retained; `operation-identity-oracle-correction.md` records the correction.
