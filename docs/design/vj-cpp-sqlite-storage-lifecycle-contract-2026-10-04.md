# C++ SQLite storage configuration and asynchronous lifecycle

Status: selected implementation contract, not implemented or performance-qualified.
Scope: the ordinary C++ product and its five execution strategies. Rust, Cargo,
and Rust FFI remain unchanged. This refines the
[durable-storage candidate](vj-cpp-sqlite-durable-storage-owner-decision-2026-10-04.md).

## Evidence and implementation boundary

The [fixed-dependency matrix](vj-cpp-fixed-sqlite-five-policy-results-2026-10-04.md)
qualifies SQLite 3.53.4 applications but retains an AOT write p95 failure. Its
aggregate data identifies extra elapsed time, not the exact waiting operation.
Earlier instrumented captures identify file sync/write waits and connection-queue
amplification. This design targets that measured class of persistence work; it
does not retrospectively explain either uninstrumented failure.

Current source has these responsibilities:

| Owner | Current behavior | Replacement responsibility |
| --- | --- | --- |
| `SqliteConnection::open` | Filename and timeout; implicit journal settings; request authorizer | Validate typed options, configure and verify effective settings before publication |
| `SqliteWorkerQueue::OpenOptions` | Filename, count, timeout | Carry one immutable storage configuration from service to connection |
| `SqlitePool::begin_close` | Changes admission and directly closes idle SQLite connections | Change admission only; worker-owned finalization is separate |
| `SqlitePool::Lease` destructor | May roll back and close on whichever thread destroys the lease | No blocking SQLite cleanup on HostLoop or value-finalizer threads |
| `DatabaseTaskService` | Creates open requests, tracks close waiters, retires transactions | Own resource registry, accepted-work draining and asynchronous close completion |

The source-facing C++ runtime uses the generated `std.db` module, whose
`open(url)` returns `Task<Database>` and `close(database)` returns `Task<void>`.
The historical `stdlib/std/db.vj` integer-handle API is not this boundary.
Intrinsic declarations live in `src/module/intrinsic_module_provider.hpp`.

SQLite documents that last-connection close can checkpoint WAL. Consequently,
the present pool/lease cleanup design must be replaced before WAL product
integration. Merely setting two PRAGMAs would introduce new disk work into the
event-loop cleanup path. This is an integration hazard found in source, not proof
that close caused the scored steady-load p95 failure.

## Storage policy

Use one typed `SqliteStorageConfig`, validated before worker admission and copied
into each open request. Its resolved profiles are:

- **Ephemeral:** private `:memory:` database, one connection; no durable-file claim.
- **RollbackFull:** explicit verified DELETE journal and FULL synchronization;
  portable control profile, subject to the filesystem's locking/durability contract.
- **WalFullLocal:** explicit verified WAL, FULL synchronization and automatic
  PASSIVE checkpoint threshold of 1,000 pages; supported same-host local storage.

No NORMAL/OFF synchronization, request grouping, journal sidecar deletion or
fallback to a different journal profile is included. PERSIST remains a later
controlled comparison, not an additional implementation prerequisite.

The normal product selector is `vj run --sqlite-profile=<profile> app.vj`, with
`auto`, `rollback-full`, and `wal-full-local` values. Parse it once in the C++
command owner and pass typed configuration to the product runner and database
service. Do not read environment selectors inside SQLite or add benchmark flags.
An explicit WAL profile rejects private memory databases; explicit rollback uses
the ephemeral profile for a private memory database rather than claiming durability.

The target `auto` policy selects ephemeral memory and WAL/FULL for qualified local
files. The default must change only after component, lifecycle and ordinary-product
gates pass. During component development, retained DELETE products remain immutable
controls; they are not adapters inside the candidate. Rollback remains a public
storage policy, not a second executor or legacy compatibility implementation.
The benchmark for the final default must still invoke ordinary `vj run app.vj`.

WalFullLocal publication requires the supported native VFS and a platform-owned
local-filesystem qualification result for the actual database path. Unsupported
platforms, uncertain storage and failed effective-mode checks reject open. Do not
advertise network-filesystem WAL support or infer local storage from a suffix.
The first platform gate is ARM64/macOS; support for other platforms is unproven.
Directory/path ownership and filesystem stability remain deployment assumptions,
not guarantees against concurrent external path replacement.

For the first macOS implementation, obtain the effective main-database filename
from SQLite after open, require the qualified native Unix VFS, and inspect that
file's filesystem with the native `statfs` interface. Require `MNT_LOCAL` and a
qualified APFS filesystem for the first published platform profile; missing,
remote or unrecognized results reject WAL before changing journal mode. Validate
the identity again after setup. This is a conservative platform support boundary,
not a proof that every filesystem marked local implements durable locking. Other
filesystems can use explicit rollback under their documented storage assumptions;
expanding the WAL support set requires its own qualification.

## Connection setup and publication

On the worker: open; enable extended errors and busy timeout; validate storage;
apply journal mode and check its returned value; apply FULL and read back its
effective value; set the WAL automatic checkpoint threshold; record an immutable
effective-configuration snapshot; then install the request authorizer. Finalize
all setup statements on every exit. Publish no connection capability on failure.

Request SQL continues to reject PRAGMA, SAVEPOINT and unauthorized transaction
control, and additionally rejects ATTACH/DETACH during preparation. A database
capability owns one persistent main database and temporary connection-local data.
Independent databases require independent capabilities. Rejection must precede
opening an attached file; test the absence of that file and associated state.

The first candidate retains one leased connection per service pool and transaction
pinning. It does not claim reader/writer concurrency within that one-connection
pool. Independent connections are correctness gates, not new benchmark workers.
Expose the selected/effective profile through ordinary product diagnostics;
configuration must be observable without permitting mutable request PRAGMA.

## Lifecycle and concurrency invariants

1. HostLoop owns capability admission and task settlement. Worker jobs own SQLite
   operations that can perform I/O: open, statements, rollback, checkpoint and close.
2. The service registry keeps every live native database state reachable until a
   worker finalizes it. It pins the internal state, not the public capability
   wrapper. Jobs retain wrappers until their accepted work completes. The last
   wrapper's destructor sets an embedded retirement flag and signals a shared,
   lifetime-safe retirement mailbox; it performs no SQL and allocates nothing.
   The mailbox outlives source wrappers, becomes closed during service teardown,
   and never exposes a dangling borrowed HostLoop pointer. Retirement schedules
   cleanup promptly rather than retaining abandoned databases until shutdown.
   Remove the registry pin only after acknowledged native closure and consumption
   of its queued retirement node. Closed capabilities retain metadata only.
3. Close acceptance changes `Open` to `Draining` and rejects new source operations.
   Previously accepted statement jobs still dispatch; do not reject them merely
   because internal pool admission is now closing. No lease can be destroyed while
   another worker owns its statement or transaction.
4. A pinned transaction drains its already accepted operations and is rolled back
   by a worker if no accepted terminal operation consumes it. Never perform that
   rollback by resetting a lease on HostLoop.
5. After accepted operations and transaction cleanup finish, dispatch one close
   owner. Concurrent close callers share its outcome. Do not repeatedly schedule
   finalization or settle close before native cleanup completes.
6. Close admission and cleanup must survive ordinary work-queue saturation. The
   service allows at most 64 reserved database states in this first product profile,
   each with one connection. The reservation includes opening, unpublished,
   draining and finalizing states, and lasts until native cleanup and retirement
   queue acknowledgment both finish. Release a failed pre-dispatch reservation
   only when no native handle or queued cleanup obligation exists.
   Reserve one embedded cleanup record per state before
   native open. Its intrusive ready queue does not allocate on retirement and is
   separate from normal task capacity. Coalesce rollback/close requests in that
   record and reuse it after each phase's acknowledgment. Do not fall back to
   blocking cleanup on HostLoop or abandon a native handle. Opening a 65th reserved
   database rejects before native open; publication failure uses the reserved
   cleanup record for the unpublished connection as well.
7. Normal service shutdown drains cleanup before stopping workers. Failure to
   publish a result and native allocation failure still retire resources through
   the same cleanup owner. Cleanup errors are retained without allocating an error
   string in a destructor, and are surfaced through explicit close/service shutdown.
8. SQLite connection destructors are not the normal cleanup mechanism. Worker
   failure handling must leave no live SQLite state for later event-loop finalizers.
   Native-close failure retains `FailedFinalization` and the live handle on the
   cleanup worker. After finalizing all owned statements, retry native close once.
   A second failure to release the handle is an internal ownership failure: emit
   its retained diagnostics and terminate on that worker. It cannot be reported
   as `Closed` or delegated to a later destructor. Ordinary checkpoint I/O errors
   with successful native close reject the task without this fail-stop behavior.

The normal flow is `Open -> Draining -> Finalizing -> Closed`, with a retained
cleanup outcome; native-close failure enters `FailedFinalization`. The pool's
host-visible state and worker-owned connection data
must be separated enough that their destructors cannot accidentally cross this
boundary. A mutex alone does not establish thread ownership.

### Accepted-work fence

Close acceptance records the service job-ID fence before stopping source
admission. Waiting, queued, running and completion-ready jobs for that database
below the fence remain obligations until native work and result settlement retire
them; there is no new task ID for a duplicate close's native finalizer.

Drain already accepted operations on a pinned transaction first. An accepted
commit/rollback below the fence consumes that pin; otherwise schedule its rollback
after those transaction operations, before unrelated accepted statements waiting
for the same connection. This ordering prevents a waiting statement and an
unterminated transaction from keeping each other alive indefinitely.

An accepted begin whose transaction capability has not yet been published when
close starts is rejected by the close contract. A begin not dispatched performs
no SQL; a queued/running begin must acknowledge its worker outcome and roll back
any resulting transaction before rejection retires its obligation. It must not
publish a fresh active transaction after source admission closes. Already accepted
ordinary statements dispatch after the transaction pin releases. Only after all
these obligations retire may the final checkpoint/native close be dispatched.

## Checkpoint and close outcome

FULL-sync commit establishes the selected durability guarantee before a successful
write result. Checkpoint completion is not an additional per-request condition.
SQLite's automatic checkpoints stay on the database worker and count as ordinary
execution work; no benchmark-time suppression is allowed.

The worker close owner performs a PASSIVE checkpoint for WAL before native close.
Capture its result code and log/checkpoint frame counts. Incomplete PASSIVE progress
with valid remaining WAL is not lost committed data and does not require waiting
for an unrelated reader to disappear. It is a disclosed pending-checkpoint outcome,
not a hidden mode fallback. Operational checkpoint errors reject explicit close;
native cleanup must still be attempted and both checkpoint and close errors retained.
Never overwrite an earlier error with cleanup success. Native cleanup records
retain rollback, checkpoint, initial native close and retry results separately
for each connection. The first operational error remains the source close error.
Checkpoint BUSY contention and successful partial progress are disclosed as
pending WAL outcomes; neither is a durability-mode fallback. Snapshot these
records on demand without adding allocations to ordinary admission/status.

`db.close` promises stopped admission, retirement of accepted users and native
connection closure; it does not promise sidecar removal or a truncated WAL when
independent connections/readers still exist. Sidecars and recovery belong to SQLite.
No explicit FULL/RESTART/TRUNCATE checkpoint is required for successful close.
The Node equivalent must execute the same configured checkpoint/close contract
through normal application startup/shutdown when comparing this candidate.

## Build order and acceptance

1. Preserve the measured control inputs/products and seal new work separately.
2. Implement typed storage configuration and effective-setting checks in the
   connection component; prove mode, sync, failures, authorizer and statement gates.
3. Replace pool/service cleanup ownership; prove saturation, accepted-work draining,
   transaction retirement, copied/collected capabilities, shutdown and error paths.
   A deliberately delayed native close must not stall an unrelated HostLoop task.
4. Prove crash/reopen committed data, rollback, independent-reader/writer behavior,
   WAL/checkpoint lifecycle and supported-local-storage admission. Process killing
   is a recovery test, not a proof of power-loss durability.
5. Wire ordinary product options and effective-profile diagnostics; qualify all
   five strategies and full static checking. Only then consider changing `auto`.
6. Freeze a fresh generation. Run dependency-matched old/new C++ controls and
   equivalent Node startup/read/write cohorts including configuration and cleanup.
   Publish every round, absolute values and paired ratios; retain failures.

No startup, throughput, CPU or p95 benefit is assigned in advance. If this profile
does not improve the measured wait class and full application results, revise the
decision rather than weakening durability or adding request-specific shortcuts.

## Primary references

- [SQLite WAL](https://www.sqlite.org/wal.html): commit, same-host storage,
  automatic checkpoints and last-connection close.
- [SQLite checkpoint API](https://www.sqlite.org/c3ref/wal_checkpoint_v2.html):
  PASSIVE progress, busy readers, frame counts and operational errors.
- [SQLite connection configuration](https://www.sqlite.org/c3ref/db_config.html).
- [libuv filesystem operations](https://docs.libuv.org/en/v1.x/fs.html) and
  [Unix filesystem source](https://github.com/libuv/libuv/blob/v1.x/src/unix/fs.c):
  asynchronous filesystem requests separate blocking work from loop completion.
  The transferable principle is ownership of I/O and completion, not replacing
  VJ's executor with libuv or assuming that Node's synchronous SQLite API is async.
