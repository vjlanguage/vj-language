# C++ Persistent Journal Component Results

Status: canonical storage policy implementation and eight native component gates
passed. This is not full application acceptance or a measured performance gain.
Rust and Cargo inputs remain unchanged; all 124 retained five-policy product files
still match their original identities.

## Implemented owner

The immutable `sqlite_storage_policy.hpp` table now owns profile identity, CLI
name, effective journal mode, setup SQL, autocheckpoint and local-storage
requirements. CLI parsing and product admission use that identity directly,
replacing the duplicate product enum and Boolean translation. Connection setup
and database completion diagnostics consume the same table. Headers and runtime
must be rebuilt together; previously built products retain their own interfaces.

Ordinary selected C++ source execution now recognizes
`--sqlite-profile=rollback-persist-full`. Persistent connections select and verify
PERSIST/FULL/NORMAL before publication. Ephemeral connections retain MEMORY/FULL
and native SQLite locking. The existing default remains DELETE/FULL. Unknown
profiles fail before opening a file. Transaction authority, connection leases,
worker-owned rollback/close and configuration authorization remain the same owners.

The [design decision](vj-cpp-persistent-journal-owner-decision-2026-10-04.md) records
the mechanism and remaining acceptance. PERSIST invalidates a synchronized journal
header rather than routinely deleting the file. NORMAL-mode Unix connections
still close and reopen the journal; it is not an open-elimination mechanism.

## Verified behavior

A fresh native Debug build passes exactly eight requested tests, with no skips:

- SQLite connection and persistent journal behavior.
- Product option parsing.
- Database task service.
- SQLite worker queue and cleanup queue.
- Existing WAL lifecycle and statement-owner regressions.
- Persistent journal abrupt-process-exit recovery.

The connection fixture verifies PERSIST, FULL sync and zero autocheckpoint;
repeated writes leave a cleared journal header and the same journal inode on the
tested Unix filesystem. An independent read transaction blocks a writer; releasing
the read transaction permits a later successful write. An unfinished transaction
rolls back on close. A DELETE owner can remove the journal, and the next PERSIST
owner recreates it correctly. These are correctness checks, not throughput results.

The recovery fixture creates 2,000 rows, then a fresh executable child updates
each payload to 16 KiB inside a transaction and exits directly without destructors.
The unfinished case enlarges the actual database and leaves a nonzero journal
header, establishing real pager spill. Independent reopening recovers all original
revisions and 512-byte payloads. A second child exits after successful commit;
independent reopening preserves all new revisions and 16 KiB payloads. Native
read-only reopening reports `integrity_check=ok` after both cases. This is abrupt
process-exit evidence; it does not prove behavior during physical power loss.

The child PID has cleanup ownership, interrupted wait retries and bounded normal
wait/retirement attempts. The overall recovery test has a 45-second CTest timeout.
Source review approves the final policy and fixture scopes. Independent JUnit
inspection verifies the exact eight names and absence of failures/skips; all
changed source identities, Rust inputs and retained product identities are checked.
No fixture process remains after the completed gates.

## Retained failures and corrections

The initial component generation configured NORMAL locking on memory databases.
SQLite returns exclusive locking for that request; four existing memory tests
failed. The owning boundary now restricts persistent file-lock validation to file
databases. The failed sources, seven binaries and logs remain retained.

The first recovery execution passed its data assertions, but review rejected its
child lifetime handling around interrupted waits and timeout cleanup. Its source,
binary and logs remain retained and are not accepted recovery evidence. The final
reviewed generation reruns all eight tests from a separate build directory.
A missing-target build before CMake regeneration is also retained as a command
failure, followed by explicit regeneration and a successful build.

## Performance and next gates

No application score applies to these modified sources yet. Original immutable
five-policy measurements and the unresolved 2.148858 rollback write-p95 failure
remain historical evidence for their exact products.

Next: implement matching Node and fixture/runtime profile qualification; qualify
ordinary application lifecycle; rebuild all five ReleaseFast policies in fresh
product roots; perform matched uninstrumented startup/read/durable-write cohorts.
Operation-count diagnostics must remain separate from scored comparisons. Any
PERSIST result remains a distinct declared storage profile and cannot silently
replace the fixed DELETE/FULL gate. Default-build cutover, warm artifact startup
and broader workload/platform acceptance remain incomplete. The goal stays active.

Evidence:

- `../plan/evidence/cpp-persistent-journal-component-2026-10-04/`: failed initial component generation.
- `../plan/evidence/cpp-persistent-journal-component-revised-2026-10-04/`: seven component passes and unaccepted initial recovery fixture.
- `../plan/evidence/cpp-persistent-journal-recovery-revised-2026-10-04/`: accepted eight-test generation, sources and products.
