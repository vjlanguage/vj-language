# VJ Database Runtime Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Initial typed SQLite operations run through ordinary replacement `vj run`; full lifecycle and VJBlog parity remain incomplete
Scope: Database ownership, asynchronous operations, and migration away from the legacy `std.db` ABI

## Problem

The replacement Rust engine cannot yet load the VJBlog source graph using its
default standard library. Pointing it at the legacy standard library exposes
hundreds of unresolved runtime names, including connection, query, cursor,
statement, pool, and worker-specific database functions. Copying those wrappers
would preserve an API organized around integer handles and operation-specific
intrinsics rather than defining database behavior for the replacement.

The selected diagnostic workload uses file-backed SQLite. Existing VJ code
also needs parameter binding, multi-row and single-row queries, affected-row
counts, generated row IDs, explicit transactions, and resource cleanup. The
legacy API inventory is evidence of reachable behavior, not a required host
function list.

## Decision

Implement a typed SQLite service around one process-owned asynchronous pool.
VJ code receives an opaque nominal database capability and uses a small set of
parameterized operations. The host owns pool connections, SQL statement
execution, row decoding, cancellation, and shutdown. SQL text, parameter
values, and returned rows cross the interpreter boundary as owned values;
database connections, borrowed row views, driver objects, and native pointers
never enter the VJ heap.

The initial Rust driver candidate is SQLx SQLite. Its pool is an asynchronous,
bounded connection pool with fair acquisition and explicit close. SQLx's
SQLite connection uses a background worker thread because SQLite is a blocking
in-process API. This provides a bounded, asynchronous boundary without
blocking the interpreter owner or the Tokio HTTP reactor. The driver remains
replaceable behind the VJ database ABI if full-equivalence measurements,
platform support, or failure semantics show it is unsuitable.

The service contract is:

- `Database` is a process-local nominal handle whose monotonically allocated
  token must exist in the live host pool registry. Stale and invalid tokens are
  rejected. The current VJ record exposes its integer token, so it is not yet
  an opaque language capability and must not be treated as a security boundary.
- `open` creates a pool with a fixed initial limit of eight file-backed
  connections (one for `:memory:`) and returns `Task<Database>`. This limit is
  provisional and must be measured/configured before performance acceptance.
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
- Command admission is bounded and the service owner caps supervised tasks at
  128. Pool size is currently fixed. Query result size is not yet bounded,
  cancellation is not propagated, and shutdown behavior is only partially
  bounded.

The VJ API will not expose prepared statements as a benchmark-only shortcut.
Any statement reuse must be an ordinary pool/driver behavior or explicit
source-level API with identical semantics in both cold and warm execution
paths. Database setup, pool creation, schema validation, and data access remain
visible in the normal application lifecycle and benchmark attribution.

## Mature implementation evidence

- **Go `database/sql`:** the public `DB` is a long-lived, concurrency-safe
  handle over a managed connection pool. A transaction reserves one connection
  and returns it to the pool on commit or rollback. VJ adopts the managed pool
  and pinned transaction lifetime, while using typed async operations because
  its request scheduler has one interpreter owner. See the official
  [database guide](https://go.dev/doc/database/),
  [connection-handle contract](https://go.dev/doc/database/open-handle), and
  [package design notes](https://go.dev/src/database/sql/doc.txt).
- **Rust SQLx:** `Pool` is intended to be created once per application, is
  cheap to share, applies a configurable maximum connection count, fairly
  queues acquisitions, and supports explicit close that wakes waiters and
  drains checked-out connections. The SQLite driver moves the blocking SQLite
  API behind a background thread and channels. VJ adopts these ownership and
  lifecycle mechanisms, but exposes only the SQL and row contract needed by
  its standard library. See the official [pool API](https://docs.rs/sqlx/latest/sqlx/struct.Pool.html),
  [pool module](https://docs.rs/sqlx/latest/sqlx/pool/), and
  [SQLite connection documentation](https://docs.rs/sqlx/latest/sqlx/struct.SqliteConnection.html).
- **Node.js:** the active Node comparison control can use `DatabaseSync` in
  worker threads, but Node documents that worker threads mainly target
  CPU-intensive JavaScript and are not generally an I/O optimization. VJ will
  match the selected control's observable work and database concurrency while
  using its own SQLite driver's supported async ownership model. Worker count
  and database mode must be fixed and disclosed for each benchmark. See the
  official [worker threads guide](https://nodejs.org/api/worker_threads.html).

These mechanisms define an implementation candidate, not a performance claim.
The VJBlog pool size and admission limits must be measured on the fixed
request fixture; the historical eight-worker Node control is a comparison
configuration, not an assumed optimum.

## Runtime integration requirements

HTTP and database operations share one process-owned host-service runtime and
one bounded completion bridge. The interpreter remains the sole owner of VJ
state; Tokio owns asynchronous I/O service tasks. Database work must attach to
this owner rather than add a private runtime or event queue. Its invariants are:

1. All VJ task state and callback invocation stay on the interpreter owner.
2. Host commands contain owned SQL strings, typed parameter snapshots, and
   generation-checked resource IDs.
3. Service completions contain owned DTOs and settle a task exactly once.
4. Queue capacity and connection acquisition are bounded; overload and
   cancellation have explicit outcomes.
5. Closing a database or the process cancels queued work, settles waiters,
   rolls back open transactions, closes pool connections, and joins service
   threads within a configured deadline.

## Rejected designs

- **Call SQLite synchronously on the interpreter owner:** blocks unrelated
  HTTP callbacks, prevents the scheduler from servicing other requests, and
  makes database latency appear as VM execution time.
- **Spawn one OS thread for every query:** has no admission bound and repeats
  thread scheduling and connection setup under load.
- **Copy each legacy `_db_*` intrinsic into Rust:** reproduces integer cursor
  handles and special-case worker methods while leaving ownership and failure
  rules implicit.
- **Return live result cursors to VJ:** pins database connections to language
  values, complicates cancellation and collection, and makes response
  serialization retain native resources.
- **Treat every database URL as an unrelated pool cache entry without a
  canonical identity and lifecycle:** permits duplicated pools and
  unpredictable shutdown for equivalent URLs.

## Replacement sequence

1. **Implemented foundation:** one lazy Tokio host-service runtime supervises
   HTTP listener and database tasks through the shared bounded completion
   bridge.
2. **Implemented initial ABI and SQLite vertical path:** nominal `Database`
   and `SqlValue`, host layout validation, SQLx pool creation, scalar parameter
   binding, owned query rows, affected-row results, close, and ordinary CLI
   end-to-end coverage.
3. Implemented transaction pinning, transaction-scoped query/execute,
   consuming commit/rollback, and rollback on database close or process
   shutdown. Add typed error values, explicit result limits, cancellation
   propagation, capability opacity, and configurable pool limits from the real
   workload contract.
4. Replace only the database behavior required by the fixed VJBlog workload;
   do not port the old cursor and statement APIs as a compatibility layer.
5. Run correctness and lifecycle tests against isolated SQLite fixtures, then
   migrate the three-route diagnostic workload and compare every response
   through the shared Node/VJ oracle.
6. Measure both ordinary cold source and validated artifact execution only
   after the application, database mode, schema, and response semantics match.

## Current status

The replacement engine now has an initial SQLx SQLite service on the shared
host-service owner. `std.db` exposes async open, parameterized query/execute,
and close operations; database capabilities use monotonically allocated,
process-local tokens validated against the live pool registry. Parameters and
detached query cells use the nominal `SqlValue` enum. A transaction capability
owns an SQLx transaction returned by `Pool::begin`, keeping one connection
reserved for its lifetime. Transaction operations serialize on the transaction
registry and run on that connection. Commit and rollback consume the capability;
database close and process shutdown roll back outstanding transactions before
pool close. Ordinary `vj run` tests verify transaction-local reads, committed
updates, explicit rollback, and rollback during database close. Pool connections
and supervised service operations are bounded; pool close has a five-second
wait bound. This is an initial vertical slice, not full VJBlog support. Typed
database errors, blob values, configurable pool/admission limits, capability
hardening, cancellation propagation, and differential DB tests remain
incomplete. The VJBlog startup command still fails at
standard-library import resolution; the earlier
legacy-root diagnostic found 465 unresolved names across 86 loaded source
modules. Those counts are not call frequency or performance evidence. The
ordinary CLI HTTP path and VJ-owned exact-match router pass real request and
404 process tests, but VJBlog's handler graph has not been migrated. Full
database correctness and all VJ/Node performance metrics are `Unknown`.

The migrated public-taxonomy routes add a production-shaped expression-result
check. SQLite decoding inspects each non-NULL cell's runtime storage class
through SQLx `ValueRef::type_info()` rather than relying on declared column
metadata. This matters for expressions such as `COUNT(*)`, whose declaration
metadata may be absent. SQL NULL remains decoded through the explicit null
branch. The ordinary `vj run` route process test verifies the result through
typed VJ JSON serialization. This is correctness coverage, not a performance
result.
