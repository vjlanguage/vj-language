# C++ SQLite PASSIVE Close Checkpoint Integration

## Implemented scope

The production pool cleanup worker now performs rollback, an explicit PASSIVE
checkpoint for a WAL connection, and native close in that order. The product's
ordinary database service still selects DELETE + FULL. WAL has not been enabled
for normal source applications by this component change.

`SqliteConnection::passive_checkpoint` owns the connection mutex, releases cached
statements, and calls `sqlite3_wal_checkpoint_v2` for `main`. It records whether a
checkpoint was attempted, its result code, WAL log frames and copied frames. A
rollback-profile connection returns a non-attempted result without a SQLite
checkpoint call. The profile diagnostic attributes this work to the close phase.

The pool retains a distinct fixed record for each connection: rollback result,
checkpoint result, initial native close result and retry result. Native close is
attempted even after checkpoint failure. The first operational error remains the
source close error; later success cannot erase it. Both close failures still
trigger the existing numeric diagnostic and fail-stop rule.

Successful partial PASSIVE progress and BUSY checkpoint-lock contention are
pending WAL outcomes. They do not change durability, wait for readers, delete
sidecars, or select a fallback mode. Operational checkpoint errors reject close.
The records are copied only when a host requests `cleanup_results`; ordinary
admission/status does not allocate additional outcome vectors.

Reference: [SQLite checkpoint API](https://www.sqlite.org/c3ref/wal_checkpoint_v2.html).
The governing contract is
[vj-cpp-sqlite-storage-lifecycle-contract-2026-10-04.md](vj-cpp-sqlite-storage-lifecycle-contract-2026-10-04.md).

## Actual validation

Seven affected native regression tests passed after the final source changes:
database resource, database task service, cleanup queue, worker queue, connection,
statement owner and statement-owner profile. The real pool/connection fixture and
SQLite amalgamation were also instrumented with Apple Clang ThreadSanitizer; the
final run exited zero with no diagnostics. This does not qualify the entire task
service/runtime under TSan.

The macOS ARM64/local APFS WAL test establishes an independent read transaction
that sees committed value `7`, then commits `8` through the pool. The pool closes
while that read snapshot remains alive. Assertions prove:

- PASSIVE returns success with fewer copied frames than log frames.
- The pending checkpoint record survives native connection closure.
- The independent snapshot still sees its original row count.
- After releasing that snapshot, the reader sees both committed rows.
- Closing/reopening connections yields exactly `[7, 8]`.

A separate WAL database with no independent reader records full positive frame
progress, no pending checkpoint, native close success, and exact persisted value
`42` after reopen. Existing real native BUSY/retry tests now also assert separate
initial close and retry result codes with no checkpoint attempted for memory.

C++ review approved the worker ordering, outcome ownership and both WAL fixtures.
Evidence: `docs/plan/evidence/cpp-sqlite-passive-close-checkpoint-2026-10-04/`.

## Performance and remaining gates

No performance result applies to this integration yet. Fresh ordinary ReleaseFast
builds for all five C++ strategies completed and were retained separately in
`docs/plan/evidence/cpp-cleanup-owner-five-products-2026-10-04/`. All five builds exited zero and their retained binary/library/standard-library
hashes were independently checked. All 180 ordinary-source qualification checks passed. Product build-info also
confirms each requested C++ policy. Equivalent startup/read/write measurements
remain pending. Historical
fixed-upstream benchmark scores remain historical.

Before normal-product WAL rollout, checkpoint I/O-error injection, concurrent
checkpointer BUSY coverage, partial-open allocation failure, recovery and the
remaining storage-profile gates are still required. Shutdown while native close
remains blocked and two consecutive native close failures are also unqualified.
Rust/Cargo sources remain unchanged against the frozen baseline.
