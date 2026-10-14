# C++ WAL Recovery and Concurrency Qualification

Status: implemented component qualification; see the
[retained results](vj-cpp-sqlite-wal-recovery-results-2026-10-04.md).
C++ only. Normal product RollbackFull selection remains unchanged.

## Required owner behavior

Use the real SqliteConnection and SqlitePool interfaces, the authenticated
SQLite 3.53.4 amalgamation, and the admitted macOS ARM64/local APFS profile.
Create isolated files through ordinary open/configure/execute operations.
Never manually edit or delete WAL/shared-memory files to obtain recovery.

A dedicated native executable spawns a fresh copy of itself with posix_spawn.
Do not fork a process containing SQLite/cleanup threads. The child writes a
one-byte readiness handshake only after reaching the selected boundary. The
parent waits with a bounded poll, sends SIGKILL, reaps that exact PID and verifies
the signal status before reopening the same file normally. Rejected handshakes
also kill/reap the child before failing. The three boundaries are: committed
WAL with native handle still open; a large uncommitted transaction after WAL
spill; and a cleanup-worker checkpoint paused before a main-file write using
the already qualified native syscall fixture. Verify all committed rows and
payloads and absence of uncommitted rows, then run trusted integrity_check.
This establishes process-crash recovery, not power-loss durability.

Use separate native connections for readers, writer and checkpointer. Verify
reader snapshot stability, a second writer receiving BUSY during an active
write transaction, stale-reader write rejection, rollback and later visibility.
Two barriers establish an active writer while a separate thread runs PASSIVE
checkpoint; retain BUSY/partial-progress outcomes, then verify completion and
exact data after writer completion and reader release. Do not infer reader/writer
parallelism for the current one-connection product service from this component.

Add an explicit CTest timeout and unsupported-platform skip status. Repeat the
fixture and instrument connection/pool/SQLite under TSan where applicable. Child
SIGKILL intentionally suppresses destructor/TSan exit reporting; live parent and
concurrency checks remain separate from crash-child leak qualification.

After correctness gates, ordinary product profile selection and five flagged
product/source/application gates still precede a fresh equivalent performance
matrix. Neither fixture elapsed times nor successful recovery are a speedup.

SQLite [WAL documentation](https://www.sqlite.org/wal.html) supplies commit,
snapshot, one-writer and checkpoint semantics. Existing one-shot fault qualification
is retained in [the checkpoint failure report](vj-cpp-sqlite-checkpoint-io-failure-results-2026-10-04.md).
