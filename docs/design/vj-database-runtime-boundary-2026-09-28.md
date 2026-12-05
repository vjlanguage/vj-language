# VJ Database Runtime Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.

Date: 2026-09-28
Status: Initial typed SQLite operations run through ordinary replacement `vj run`; full lifecycle and VJBlog parity remain incomplete
Scope: Database ownership, asynchronous operations, and migration away from the legacy `std.db` ABI

## Selected boundary

The host owns SQLx SQLite pools, connections, row decoding, cancellation, and
shutdown. VJ receives process-local database and transaction tokens plus
detached `SqlValue` snapshots; native connections and borrowed rows do not
enter the VJ heap. This is a trusted-code API, not an isolation boundary.

## Decision

Implement a typed SQLite service around one process-owned asynchronous pool.
VJ code receives an opaque nominal database capability and uses a small set of
parameterized operations. The host owns pool connections, SQL statement
execution, row decoding, cancellation, and shutdown. SQL text, parameter
values, and returned rows cross the interpreter boundary as owned values;
database connections, borrowed row views, driver objects, and native pointers
never enter the VJ heap.

The service contract is:

- `Database` is a process-local nominal handle whose monotonically allocated
  token must exist in the live host pool registry. Stale and invalid tokens are
  rejected. The current VJ record exposes its integer token, so it is not yet
  an opaque language capability and must not be treated as a security boundary.
- `open` returns `Task<Database>` from the shared host-service owner. The
  current pool maximum is configured in the database runtime; its value is
  implementation policy, not a selected workload optimum.
- `query` and `execute` accept SQL plus an ordered array of typed `SqlValue`
  parameters. They return tasks whose failures propagate as host task errors;
  a stable typed database error value is not implemented. Query rows are
  detached owned scalar values but currently omit column names.
- `begin` returns a transaction capability bound to one pool connection.
  `commit` and `rollback` consume that capability. Closing its database rolls
  back outstanding transactions before draining the pool. Process shutdown
  rolls back remaining transactions before closing pools.
- Database failures never become empty rows or successful no-op results;
  stable typed error categories remain unimplemented.
- Command admission and supervised service tasks are bounded. Query result
  size has no language-level cap. Cancellation interrupts active SQLite work
  where supported; cancelled transactions are retired or rolled back.
  Shutdown closes pools and rolls back remaining transactions.

The shared host-service runtime, bounded admission, detached completion DTOs,
transaction rollback, and cancellation behavior are defined by the executable
database runtime and lifecycle fixtures. Pool limits and result-size policy
remain implementation and workload decisions; no performance claim is made
here.

## Current status

The Rust replacement engine exposes async pool operations and transaction
scoped query/execute through `std.db`. Database and transaction tokens are
validated in the live registry. Transactions reserve one pool connection and
are consumed by commit/rollback; database close and process shutdown roll back
remaining transactions. Cancellation hooks interrupt supported SQLite work
and retire cancelled transactions. Service and pool operations are bounded.
Typed database errors, blob values, capability opacity, result-size policy,
and full VJBlog/Node differential coverage remain open. Product-route status
belongs to the VJBlog composition record.

Row decoding uses actual SQLite storage classes, including expression results
without declared column metadata. The production-shaped route fixture checks
this through typed JSON serialization.
