# C++ SQLite durable persistence owner: next candidate

Status: selected candidate for controlled implementation, not an accepted
production replacement or a measured gain. C++ only; no Rust, Cargo or language
FFI changes are selected. The existing five execution strategies remain intact.

The fixed SQLite 3.53.4 prerequisite and a fresh DELETE-mode five-policy matrix
are now qualified; the new matrix still has an AOT write p95 failure. The older
dependency versions below describe the evidence at the original decision boundary.
The [storage/lifecycle contract](vj-cpp-sqlite-storage-lifecycle-contract-2026-10-04.md)
refines configuration, worker-owned cleanup, draining, checkpoint outcomes and
first-platform admission. Neither document claims a WAL implementation or gain.

## Evidence and purpose

The [directory-inclusive replay](vj-cpp-write-directory-sync-results-2026-10-04.md)
qualifies 800,000 responses, 80 exits and 20,029,280 calls from unchanged products.
Parent-directory sync is at most 0.018 ms in this capture. Four new DbExecuteOrNull
write tasks are instead dominated by file fsync/pwrite; both VJ and Node have the
same observed journal-cycle counts. Earlier unexplained residuals and the original
scored p95 failure are not retrospectively resolved.

The candidate targets repeated persistence work and connection configuration
ownership. It is not a claim that C++ causes long syscalls or that storage accounts
for all execution CPU. Reducing file-operation counts can reduce exposure to waits;
a remaining commit sync or checkpoint can still pause. No expected percentage
startup, throughput or p95 improvement is assigned without a controlled test.

## Mature mechanisms compared

| Mechanism | Transferable design | Cost and restriction | Decision |
| --- | --- | --- | --- |
| DELETE rollback journal | Established baseline with per-transaction journal lifecycle | Create, sync, close and delete repeat | Retain as immutable control evidence |
| PERSIST rollback journal | Reuse journal; commit by clearing its header | Header clearing is itself synchronized; rollback locking remains | Portable alternative to compare, not a promised sync-count reduction |
| WAL with FULL sync | Append committed page frames; separate checkpoint lifecycle | Commit sync remains, one writer, sidecars and checkpoints; same-host restriction | First controlled candidate |
| WAL with NORMAL sync | Fewer commit barriers | Weaker power-loss durability | Excluded from this candidate |

SQLite documents [journal modes and returned effective mode](https://www.sqlite.org/pragma.html#pragma_journal_mode).
A requested mode may fail to take effect, so verification must read the returned
mode. The vendored `zeroJournalHdr` synchronizes the cleared PERSIST header; it is
not correct to call PERSIST a synchronization-free change. [WAL documentation](https://www.sqlite.org/wal.html)
explains commit synchronization, writer serialization and checkpoint obligations.
[Checkpoint API results](https://www.sqlite.org/c3ref/wal_checkpoint_v2.html)
separate checkpoint completion, busy readers and operational errors.

## Fixed upstream dependency prerequisite

The current bundled amalgamation declares SQLite 3.45.2. The pinned Node
v24.14.1 reports embedded SQLite 3.51.2. SQLite's [WAL-reset advisory](https://www.sqlite.org/wal.html#walreset)
places those declared versions in its affected range and identifies fixed
releases from 3.51.3 onward (with specified older backports). Concurrent writing
and checkpointing from independent connections is within the proposed gates.
No existing backport has been authenticated in either retained product.

Before WAL publication, use an authenticated fixed upstream SQLite release and
qualify it under the actual C++ build flags. Obtain a comparator with authenticated
fixed embedded SQLite as well; a version string or local race test alone cannot
prove an undocumented backport. Preserve the old source/product/comparator freeze
as DELETE-mode evidence. A dependency upgrade must be measured separately from
journal configuration so its effects are not attributed to WAL alone. Official
[upstream downloads](https://www.sqlite.org/download.html) publish source hashes;
prefer a supported complete release over a handwritten runtime workaround.

## Ownership, lifetime and configuration contract

1. One typed C++ open configuration belongs to the database service and travels
   through worker open options and the pool into SqliteConnection. It is not
   mutable request SQL, an environment-triggered fast path or benchmark setup.
2. Configure and verify persistent connection journal mode, FULL synchronization
   and checkpoint policy before publishing any pool/connection capability. Install
   the request authorizer after trusted setup; continue rejecting request PRAGMA,
   unauthorized transaction control and multiple statements. Reject SQLITE_ATTACH
   and SQLITE_DETACH during preparation in the candidate: each capability governs
   one persistent main database, plus connection-local temporary storage. Separate
   databases require separate capabilities; cross-database atomic transactions
   are not a supported implicit SQL feature. This explicit contract change prevents
   unmanaged attached files and silent loss of rollback-mode multi-file atomicity.
   Add rejection tests that prove no attached file or state was created.
3. The first candidate covers local persistent files. In-memory databases have an
   explicit ephemeral profile, not a hidden rollback fallback. Unsupported VFS,
   storage or effective-mode outcomes must report open failure. Do not silently
   substitute a different persistence policy. A portable rollback profile must be
   explicit if it is exposed; WAL must not be advertised for network filesystems.
4. Keep one leased connection and existing transaction pinning for the first
   candidate. This isolates the journal change; it does not claim reader/writer
   overlap with the current one-connection service. Increasing workers is not the
   proposed fix. No SQL statements are grouped across request boundaries.
5. Prepared statements, copied parameters/results, transaction scopes and failure
   propagation retain a single connection owner. Every setup statement is finalized
   on success/failure. A partially configured connection is never published.
6. Committed data is durable in SQLite's WAL contract before success is reported.
   Checkpoint writes belong to SQLite on the worker, including automatic checkpoints;
   their cost is included in ordinary execution. Sidecars are owned by SQLite and
   must not be deleted manually or copied separately as a substitute for recovery.
7. Closing stops admission, drains accepted jobs and pinned transactions, finalizes
   statements, then closes the connection. Define whether explicit checkpoint is
   required and how busy/readers/I/O errors are reported before changing close code.
   Do not equate closing one connection with removal of sidecars held by another.
8. Product configuration and diagnostics must disclose the effective profile.
   A normal product selector, if needed, selects persistence configuration rather
   than another executor or an alternate admission path. Do not ship an unsupported
   local-file default without the corresponding product-boundary qualification.

The implementation must settle the public selection and local-file qualification
boundary before product integration. This is a design obligation, not permission
to insert a benchmark-only selector. Existing DbOpen's checked signature can remain
unchanged if normal command/service configuration owns the profile; no Rust bridge
modification is needed for that implementation choice.

## Failure and correctness gates

Validate the fixed upstream version/provenance and actual link identity; exact
mode and synchronization, unsupported/effective-mode rejection,
invalid/read-only files, ephemeral profiles, SQL authorizer restrictions including ATTACH/DETACH rejection, binding
and statement reset, transaction isolation and rollback, simultaneous independent
connections, crash/reopen recovery, sidecar/checkpoint lifecycle, lease retention,
close admission and shutdown draining. Power-loss durability derives from SQLite's
specified protocol and filesystem assumptions; killing a process alone is not a
power-loss proof. Preserve all failure artifacts and propagate configuration errors.

## Migration and performance acceptance

First authenticate/qualify the fixed dependency and comparator, then implement
and verify the connection owner in isolation; then integrate the
normal product configuration into all five C++ builds. Replace implicit durable
configuration ownership, not SQLite itself or the existing executor selection.
Existing file-format transitions use SQLite's verified mode operation; concurrent
mode changes may fail and must remain visible. Document sidecar and filesystem
contracts before exposing the candidate as a supported default.

Create a fresh source/product/comparator freeze. Run the existing ordinary-source
semantic/lifecycle gates and fresh uninstrumented paired startup/read/write cohorts
for all five policies. Use both a controlled old/new C++ comparison and a comparator
configured through ordinary Node application startup for the same FULL-sync WAL
profile. Any Node setup time belongs inside spawn-to-ready measurement. Do not
preconvert benchmark databases or use a prepared source lane. Publish old DELETE
and new WAL profiles separately; configuration changes invalidate direct reuse of
historical ratios. Check responses and database state before/after shutdown and
reopen. Record cold startup, readiness, sustained throughput/p95, CPU per valid
response and peak memory with absolute values and all rounds.

Accept only if semantic gates pass and the measured candidate's full metrics
support it. A reduction in syscall counts alone is not language performance proof.
Failure to improve the observed problem requires revising the design, not adding
sync suppression, request batching or filesystem shortcuts. The historical scored
failure stays in its generation; new results must qualify their own generation.
