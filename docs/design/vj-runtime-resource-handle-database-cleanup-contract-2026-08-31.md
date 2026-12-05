# VJ Runtime database handle cleanup contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

This contract records the database slice of P3-02 deterministic cleanup. It
does not claim completion for the other externally-owned resource classes.

## Native database registry

`native_db_init_tables` already installs the database cleanup hook for process
exit. The aggregate native runtime teardown now calls the same
`native_db_cleanup_impl` owner in its ordered transaction. That owner releases
statements and results before connections, then releases private/public pools
and resets the initialized state.

After cleanup, the handle tables contain no live connection or result. A stale
connection token cannot close again, and a later connection starts from the
reset table state. Cleanup remains idempotent and does not add a global release
API or change the domain-specific database error shape.

## Required evidence

The focused native ABI test opens an in-memory SQLite connection, runs runtime
cleanup, verifies the active-handle count is zero and stale close is rejected,
then repeats cleanup. The source-backed VM and separately built native
`testDbCloseAbandoned` fixture also passes; the existing composite script's
unrelated `zig build test-vm` tail is separately sensitive to the stale local
Zig cache runner.

The remaining P3-02 cleanup work covers FFI, tasks, workers, watchers, and
debug-server resources separately.
