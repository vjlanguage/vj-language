# C++ SQLite Checkpoint I/O Failure Qualification Design

## Status and purpose

The one-shot native pool and true service-owned configuration/failure fixtures
are implemented and qualified on macOS ARM64; see
[the component results](vj-cpp-sqlite-checkpoint-io-failure-results-2026-10-04.md).
The earlier frozen performance acquisition and independent replay completed
before these code changes. Normal-product WAL rollout remains gated.

The PASSIVE cleanup integration already retains checkpoint and native-close
outcomes separately. Its success/partial-progress tests do not prove operational
I/O-error handling. This fixture must force an actual main-database checkpoint
write failure, require explicit close to report the retained error, and prove
native handles and committed data survive the cleanup sequence correctly.

## Mature implementation mechanism

SQLite provides optional VFS-version-3 system-call substitution interfaces for
fault testing. Check the interface version and each callback before use. Preserve
the actual registered Unix VFS, its name, file admission and native file methods;
do not introduce a VFS wrapper that impersonates an admitted production backend.

References:

- [SQLite VFS API](https://www.sqlite.org/c3ref/vfs.html): optional testing hooks and
  their version/availability requirements.
- [SQLite testing strategy](https://www.sqlite.org/testing.html): real I/O error
  and recovery testing.
- Qualified SQLite 3.53.4 amalgamation, `src/vendor/sqlite/amalgamation/sqlite3.c`:
  `aSyscall` exposes `pwrite`; `unixSetSystemCall` replaces/restores it;
  `seekAndWrite` preserves the actual error; `unixWrite` maps non-ENOSPC write
  failures to `SQLITE_IOERR_WRITE`.

## Fixture ownership and boundaries

Use a dedicated native test process on the qualified macOS ARM64/local APFS
platform. Require native Unix VFS version 3 with `xGetSystemCall` and
`xSetSystemCall`, and a non-null `pwrite` entry. Unsupported configurations are
unqualified, not a silently passing fault test.

A fixture owner saves the exact original `pwrite` pointer and installs a callback
before creating SQLite worker threads. The callback delegates to that pointer
unless a one-shot atomic fault is armed and `fstat` identifies the exact target
main-database device/inode. It never selects by descriptor number alone. WAL and
unrelated files continue normal I/O. The fault sets `errno=EIO` and returns `-1`.
Preserve incoming `errno` across descriptor classification before delegation.
Consume the atomic one-shot only after an exact device/inode match. Count any
classification failure and fail qualification rather than treating unknown target
identity as a successful test. It records an allocation-free failure count and
enough identity to assert that
the failure occurred on the cleanup worker.

Do not replace registered VFS fields directly. Use only the supported system-call
substitution interface. The installed callback and its fixture storage must
outlive every SQLite operation. Drain/join all relevant workers before restoring
the exact saved pointer. Avoid any function-table mutation while a worker is
using it. Run one fixture instance at a time in that test process.

The target file is created and its committed data are established before arming
the fault. Commit through the real production pool/lease methods under WAL+FULL.
Then release the lease, arm the one-shot failure, and close through the actual
pool cleanup owner. The independent-reader case is not used here: this fixture
requires an eligible main-database checkpoint write, not merely partial progress.
Require exactly one intercepted failure; a test that never reaches the callback
must fail.

## Service configuration prerequisite

The service now owns a const typed storage configuration and copies it through
its ordinary worker-open request. Its default remains rollback. The service-level
WAL fixture uses that configured service and its own cleanup queue. This is a host configuration
contract for the target product architecture; do not add a test-only selector.
Normal command-line WAL rollout still waits for all required gates.

The service-level fixture must open its WAL database through that configured
service so its pool reservation belongs to the same cleanup queue inspected by
service shutdown. Passing a separately opened WAL pool into another service would
not prove shutdown error aggregation: the native error could belong to a different
cleanup mailbox. Do not use that path to satisfy the required service gate.

## Required observations

1. PASSIVE checkpoint was attempted and retained `SQLITE_IOERR_WRITE` (or the
   exact verified extended code produced by this qualified backend).
2. Initial native close and any retry results remain distinct. Successful native
   cleanup must not erase the earlier checkpoint error.
3. The database capability becomes closed only after all native handles retire;
   cleanup reservations return to zero after queue acknowledgment.
4. Explicit source `DbClose` rejects with the retained operational error. After
   successful error delivery, shutdown must not report it again as unobserved.
5. Repeat with an unpublished close Task at shutdown: a deterministic paused failure callback
   must establish pending status before cleanup completes, and shutdown must
   retain/report the error exactly once.
6. Restore the syscall hook after worker retirement. Reopen normally, verify
   exact committed values and SQLite integrity. Let SQLite own journal recovery
   and sidecar lifecycle; the fixture must not delete or rewrite sidecars.

Begin with the native pool outcome to qualify the injection mechanism. Extend the
same fixture to source-Task publication only after the pool failure is real and
repeatable. This staging does not reduce the required service-level acceptance.

## Validation and limits

Retain exact source/dependency identities, commands, output and terminal status.
Repeat ownership/error checks and run the eligible native fixture with the pool,
connection and SQLite instrumented under TSan. No fault-injection result is a
performance measurement. Source changes require a new product generation before
any later benchmark applies to them.

One-shot checkpoint write failure does not qualify repeated I/O failure, ENOSPC,
allocation failure, crash recovery, concurrent-checkpointer BUSY or native-close
fail-stop. Those remain separate gates. Do not enable normal-product WAL on the
strength of this proposed fixture or the existing successful checkpoint tests.
