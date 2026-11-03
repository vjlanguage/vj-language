# Comparable Blog SQLite pool

Status: shared-pool implementation and scoped tests are in place; full cross-runtime
qualification is pending. No performance comparison is accepted until the changed
Node application has passed the complete current correctness gate.

The previous ARM64 public-read observations used seven Node read-only handles and
one write handle, while the VJ service used two shared handles. They are historical
diagnostics and do not establish controlled-condition performance. Matching the
total handle count while reserving one for writes would still leave unequal read
capacity.

The Node application will use two shared SQLite connections for both reads and
writes. Each request owns exactly one lease until its native callback and any
rollback finish. The ordinary application path uses this pool; no benchmark-only
database path is introduced. Read operations must prepare a statement and reject a
non-read-only statement before stepping it. A prepared statement is finalized on
success, rejection, and cancellation. Transactions exclusively own their connection.
The rollback-journal policy drains conflicting reads before a writer and prevents
later readers bypassing that writer; WAL retains legal concurrent readers and a
single writer. Cancellation interrupts only the owning connection and cannot return
it to the pool before completion. Close waits for every active lease and reports
cleanup failures.

SQLite documents the connection threading boundary and the rollback-journal lock
phases: <https://www.sqlite.org/threadsafe.html> and
<https://www.sqlite.org/lockingv3.html>. VJ's checked pool and writer intent are
implemented in `engine/cpp/include/vj/sqlite_pool.hpp`; a matching count alone is
not evidence of equivalent scheduling. The implementation must record actual pool
and storage settings and rerun the HTTP, Blog, worker, drain, cancellation and
four-profile concurrency correctness matrix with the new Node source. A changed
comparator invalidates earlier current-comparator gates and ratios.
