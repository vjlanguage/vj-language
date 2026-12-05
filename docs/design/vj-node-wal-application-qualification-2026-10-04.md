# Node Storage Owner and Five-Policy Application Qualification

## Status and scope

The Node comparator storage/lifecycle owner and ordinary benchmark configuration
are implemented and reviewed. Eleven component tests and ten paired ordinary
application gates pass. This is correctness and measurement admission, not a
performance result. No C++ strategy is retired and no Rust/Cargo code is changed.
Ordinary VJ storage defaults remain rollback + FULL; WAL is explicitly selected.

## Implemented ownership

Every Node authentication, direct and worker connection now uses one verified
storage factory. Both profiles retain FULL synchronization and a 100 ms busy
timeout. Worker launch belongs to a shared asynchronous readiness owner.
Partial launch and initialization failures terminate and await launched workers
before readiness rejects. Signal handlers precede startup awaits. Close drains
accepted jobs, requires a worker close acknowledgement and zero exit, attempts
checkpoint and native close, and reports failures instead of suppressing them.

`BENCHMARK_SQLITE_PROFILE=rollback-full|wal-full-local` passes the normal VJ
`run --sqlite-profile=... app.vj` option and the normal Node application setting
`VJBLOG_SQLITE_PROFILE`. Explicit profile comparisons reject artifact lanes.
The driver retains actual command arguments and checks effective configuration
diagnostics. The benchmark-only expected VJ connection count is an evidence gate;
it does not select another product execution path.

## Verified matrix

All five retained ReleaseFast C++ products run both storage profiles against
the Node application with one actual database worker. Each pair uses the fixed
populated 19-path public-read fixture and 40 validated load responses per process.

| Evidence | Result |
|---|---:|
| SQLite, worker, startup-signal and profile-contract component tests | 11 passed |
| Strategies times storage profiles | 5 times 2 |
| Ordinary application processes | 20 normal zero exits |
| Load response status/body/header qualification | 800 valid responses |
| Representative warmup paths per process | 19 |
| Effective connections per C++ application | 1 |
| Effective Node connections | 2: one worker and one authentication owner |
| Retained C++ source identity checks | 72,860 inputs unchanged |
| Fresh Node/harness/workload identity checks | 11,098 inputs unchanged |
| Rust/Cargo preservation | 3,399 inputs unchanged |

The WAL factory reports journal `wal`, synchronous `2`, autocheckpoint `1000`,
and a file database. Rollback reports `delete`, synchronous `2`, autocheckpoint
`0`. Actual runtime directories and database files are independently admitted
on the same internal APFS device using filesystem/device metadata. A filename
or the comparator's settings alone does not establish this filesystem contract.

The real-process startup test pauses at native worker readiness using a test-only
preload, sends SIGTERM, verifies actual worker/main connection cleanup, observes
that native `Server.listen` was not called, and requires normal exit. Module
mocking injects only partial worker launch failure in tests. Neither mechanism
appears in the ordinary application qualification commands.

## Evidence limitations and next work

The initial acquisition was excluded from acceptance because its supervising
process did not own descendant cleanup or complete input provenance. Its records
remain retained. A fresh reviewed run owns a process group, verifies its exit,
pins inputs before and after commands, and checks exact lanes, connection counts,
responses and lifecycle outcomes. A separate post-acquisition recheck passes.

Diagnostic mode explicitly disables performance scoring. These short application
runs do not measure sustained performance or qualify the persisted-edit response
contract. Transaction/persistence unit tests do not substitute for that contract.
The historical 2.896680x trace write-p95 outlier remains unresolved. Default WAL,
power-loss behavior, broader applications/platforms and the overall goal are not
accepted by this result.

Next qualify persisted edits through the same ordinary options, then collect
separate ten-round alternating cold-start, sustained-read and persisted-write
comparisons for each strategy. Publish absolute values, variation and Node ratios
for that new generation. The earlier DELETE results cannot establish a causal
gain for these changed Node/harness inputs.

## Retention and reproduction

[Evidence directory](../plan/evidence/node-wal-storage-owner-2026-10-04/) (unavailable)
contains the provisional attempt, review disposition, reviewed driver, exact
commands/environments, input manifests, component output, raw application reports,
filesystem checks and independent recheck. Application databases remain under
`zig-out/qualification/node-wal-storage-owner-2026-10-04/`.

The component command uses the pinned Node 24.21.0 executable with `--test` and
`--experimental-test-module-mocks`; ordinary application commands omit those
flags. To reproduce, copy the driver to a fresh evidence generation, select a
fresh runtime-root namespace, retain its identity, and execute from the repository
root. Existing output paths deliberately reject reruns. Preserve sealed records.
