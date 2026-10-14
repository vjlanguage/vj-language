# Persistent Rollback Journal Ownership

Status: selected implementation design; application performance is unmeasured.
Scope: C++ products and the equivalent Node storage owner. Rust is excluded.

## Evidence and mechanism

[Current VFS attribution](vj-cpp-write-vfs-open-attribution-results-2026-10-04.md)
locates 44.143 ms in a journal open and 30.197 ms in a different journal unlink.
The fixed DELETE/FULL profile creates and deletes rollback journals at commit.
SQLite's [PERSIST mode](https://www.sqlite.org/pragma.html#pragma_journal_mode)
invalidates the journal header instead of deleting the file. Header invalidation
remains synchronized. On the vendored Unix implementation, `pager_unlock` closes
the journal in NORMAL locking mode to protect coexistence with DELETE connections.
PERSIST therefore removes routine commit unlink, but does not promise removal of
every open, synchronization call or storage tail. Exclusive locking is rejected
as a candidate because it would restrict independent connections.

## Product contract

Add explicit `--sqlite-profile=rollback-persist-full` on ordinary source execution.
For persistent files it selects PERSIST, synchronous FULL, normal locking and
zero WAL autocheckpoint. Isolated in-memory databases retain MEMORY/FULL and
SQLite's native ephemeral locking; they do not have independent file owners.
The default and `rollback-full` remain DELETE/FULL. The fixed rollback acceptance
gate stays separate. This is a general storage policy, not a benchmark-only lane.
It does not add language syntax or bypass semantic checking.

Replace duplicated C++ profile enums and Boolean mode selection with one immutable
policy table. CLI parsing, connection setup, effective diagnostics and runtime
admission consume that table. Unknown identities fail before file creation.
Node and fixture qualification must select and verify the same effective profile.
PERSIST is connection-local; a newly reopened connection may report DELETE until
it explicitly configures PERSIST. Do not claim fixture preparation persists the
PERSIST connection policy across a child spawn. Application setup stays timed.

## Ownership, failure and concurrency

The existing connection owns SQLite, idle compiled statements and its mutex.
The existing pool owns leases; reserved cleanup workers own rollback and close.
No journal descriptor, SQLite private pager state or native VFS pointer escapes
these owners. Accepted writes still finish durable SQLite commit before success.
Unfinished transactions roll back on close/abandonment. No grouping, weaker sync,
exclusive-lock policy or hidden transaction is introduced.

Setup fully consumes each PRAGMA result and verifies effective mode and FULL sync
before publishing a connection. Refused mode or setup errors close the unpublished
connection and propagate failure. The authorizer continues denying configuration,
ATTACH/DETACH and unmanaged transaction changes. Multi-connection NORMAL locking
remains supported. Header invalidation and recovery are SQLite responsibilities;
the VJ owner must not remove retained journals on normal close.

## Migration and acceptance

1. Introduce the canonical policy table and ordinary CLI selection; update C++
   storage admission and diagnostics without changing the five execution policies.
2. Verify effective settings, independent connections, commit/rollback, close with
   an active transaction, authorization and journal reuse through actual SQLite.
3. Configure the Node counterpart and strict fixture/runtime profile contracts.
   Verify connection-local mode handling, reopen contents and integrity.
4. Qualify failure/recovery and source-level lifecycle on fresh products before
   scoring. Retain immutable previous products and failed acquisitions.
5. Rebuild all five build-flag-selected C++ policies into fresh product roots.
   Compare ordinary startup/read/durable-write on matched profiles; publish all
   absolute values, ranges and per-pair gates. Instrumented operation-count proof
   is separate from uninstrumented application scores.

Expected mechanism: reduce repeated journal deletion and creation metadata in
persisted backend writes. Magnitude and effect on HTTP p95 are unknown. A passing
PERSIST result does not repair or replace the old DELETE/FULL failure. Default
cutover, warm checked artifacts and broader workload/platform gates remain open.

Backend benefit is durable-write lifecycle predictability. Agent benefit is one
auditable C++ policy identity and explicit effective-mode evidence. Placement is
runtime database configuration and comparator contracts; complexity cost is one
additional storage policy with corresponding lifecycle/recovery qualification.
