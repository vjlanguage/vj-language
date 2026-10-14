# Node Persistent Journal Contract Qualification

Status: implemented and component-qualified; fresh application performance is
unmeasured. Scope: Node comparator and benchmark contracts. Fresh C++ product
and ordinary application qualification are recorded in the
[application results](vj-cpp-persistent-journal-application-results-2026-10-04.md).
Rust is excluded.

## Ownership and measured boundary

An immutable CommonJS policy table owns the three canonical identities:
DELETE/FULL, PERSIST/FULL and WAL/FULL. The Node connection owner and ESM
benchmark contract share it. Unknown identities, including prototype property
names and nonstring values, fail strict lookup. Application default and `auto`
still resolve to DELETE/FULL; benchmark requests require explicit identities.

File connections configure and verify journal mode, FULL synchronization, WAL
autocheckpoint, busy timeout and NORMAL locking before publication. In-memory
rollback connections retain MEMORY/FULL and native ephemeral locking. WAL
rejects memory. The application performs this work during measured startup.

Both rollback comparisons prepare the same DELETE file state before child
spawn. PERSIST is a connection setting; fixture preparation does not install it
on the later application connection. Fixture reports now distinguish
`preparationJournal`, `applicationJournal`, the application configuration boundary
and the journal mode scope. This changes the report contract: historical replay
drivers and scores must remain attached to their original source generation.
Fresh acquisition and replay must use this explicit contract.

## Failure found and repaired

The first qualification passed eleven tests and failed one: closing a WAL
connection with an active write transaction attempted checkpoint before rollback.
The closing owner now checks the actual transaction state, rolls it back and
verifies retirement before checkpoint. Native close is attempted after failure;
rollback and checkpoint errors remain visible. This uses the tagged Node
[DatabaseSync contract](https://github.com/nodejs/node/blob/v24.21.0/doc/api/sqlite.md),
not a benchmark-only exception. The initial failure and source snapshots remain
in `../plan/evidence/node-persist-policy-qualification-2026-10-04/`.

## Executed checks and limits

The revised pinned Node v24.21.0 invocation passed twelve tests, with zero skips
or cancellations. It covered all three policies, active-transaction close and
reopened committed contents, FULL settings, normal file locking, PERSIST journal
inode reuse and cleared headers, independent-reader BUSY and subsequent success,
DELETE interoperability, in-memory behavior, worker drain and failure propagation,
truthful fixture state, strict diagnostics and connection counts. Read-only
source review approved the exact revised JavaScript identities; it ran no tests.

Receipts, raw output and reviewed source snapshots are retained in
`../plan/evidence/node-persist-policy-qualification-revised-2026-10-04/`.
These are component checks, not HTTP performance evidence. They do not close the
historical DELETE/FULL write p95 failure or prove physical power-loss behavior.

The backend benefit is an explicit durable-storage configuration and reliable
shutdown. Agent understanding improves through one policy owner and observable
connection settings. Placement remains database runtime configuration and the
comparator harness. Complexity is one additional policy plus lifecycle and
measurement-contract validation; no language syntax or execution lane is added.
