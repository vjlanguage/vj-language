# C++ WAL Process-Recovery and Concurrency Results

## Scope

The real C++ SqliteConnection/SqlitePool interfaces passed the recovery and
concurrency fixture on macOS ARM64 with local APFS and the pinned SQLite 3.53.4
amalgamation. This is component qualification, not a product benchmark.
Ordinary product storage remains DELETE + FULL. No Rust code changed.

The fixture uses posix_spawn and a bounded readiness handshake, SIGKILLs and
reaps the exact child, and reopens the same file through the normal connection
interface. All 32 committed rows and 8 KiB payloads survive each of:

- Commit with the native connection still open.
- An uncommitted transaction after verified growth of the WAL file.
- A cleanup-worker checkpoint paused before a main-file write returns.

Uncommitted rows remain absent and native integrity_check returns exactly `ok`.
Files are not edited to force recovery. The checkpoint scenario uses the existing
one-shot syscall fixture, but the child dies before that callback returns its
synthetic I/O error; it qualifies interrupted checkpoint recovery, not successful
handling of that returned error. Returned-error handling has separate evidence.

Independent connections also qualify a stable reader snapshot, writer exclusion
with SQLITE_BUSY, stale-reader write rejection with SQLITE_BUSY_SNAPSHOT, rollback,
and PASSIVE checkpoint while another thread holds a write transaction. The old
reader prevents complete checkpoint progress; after writer completion and reader
release, a final PASSIVE checkpoint completes. All 34 final rows and payloads are
checked exactly. This does not qualify two competing checkpoint owners or imply
parallel product database execution with its one leased connection.

These boundaries follow SQLite's documented [WAL commit, snapshot and checkpoint
semantics](https://www.sqlite.org/wal.html). FULL retains commit synchronization;
the work does not select the weaker NORMAL durability setting.

## Retained acceptance

The evidence stage is
`docs/plan/evidence/cpp-sqlite-wal-lifecycle-2026-10-04/`.

| Gate | Result | Retained receipt |
|---|---|---|
| Native fixture, 20 consecutive iterations | Passed | repeat-retained.json/stdout/stderr |
| Eight selected connection, service and lifecycle regressions | Passed | regressions-retained.json and retained-regressions-junit.xml |
| Full lifecycle fixture with connection and SQLite under TSan | Exit 0; no diagnostic | tsan-retained.json/stdout/stderr |
| C++ owner review | Approved | code-review.txt |

Repeat stdout retains all 20 results; repeated CTest JUnit stores only the final
iteration. Additional initial/repeat/regression invocations are supplemental and
are not counted in this retained 20-iteration gate. The fixture has assertions
enabled, a 60-second CTest timeout and explicit unsupported-platform skip code 77.
All child handshakes share a monotonic ten-second bound. Children intentionally
die without destructors or TSan exit reporting, so TSan does not qualify crash-child
exit/leak cleanup or power-loss durability. The live parent/concurrency paths run
to normal instrumented exit.

The first build attempt reported an unknown target because the existing CMake
directory had not been reconfigured. Reconfiguration and the final target build
exited zero. Build history and reproduction commands are retained separately;
the authenticated previous SQLite TSan object was reused without recompiling it.

## Remaining product work

Expose the immutable storage configuration through the ordinary C++ product
owner and publish its effective profile. Rebuild and qualify all five strategies,
then run a fresh equivalent Node/VJ WAL + FULL application matrix. Preserve
response, transaction, durability and shutdown contracts and all measured pairs.
Current changed-generation startup, throughput and latency remain unknown.
The pinned earlier DELETE matrix's trace-JIT p95 outlier remains unresolved.
This fixture adds no speedup claim and does not complete the language goal.
