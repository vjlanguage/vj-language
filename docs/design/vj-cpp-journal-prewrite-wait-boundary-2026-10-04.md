# C++ rollback journal pre-write wait: next observation boundary

Status: proposed next diagnostic boundary. The current full-application capture, call partition and residual-gap replay passed independently. This document selects no runtime or durability change.

## Measured region

The current schema-4 generation records a 139.615 ms worker with 0.539666 ms thread CPU and only 0.008 ms in captured SQLite fcntl calls. Independent reconstruction places 139.105 ms between the end of a database-file F_SETLK observation and the beginning of the first journal pwrite observation. Another worker has 112.444 ms between the same kinds of boundaries. These are gaps between observed calls, not measured durations of an unobserved API. The source-bound gap replay validates these values; it does not attribute their unobserved cause.

The existing low-level observations cannot distinguish journal creation, metadata lookup, reads, internal synchronization, allocation-related waiting, and descheduling within this region. The observer also writes its record and releases its gate after its observation-end timestamp; that unbounded tail belongs to the gap and must not be misattributed to SQLite. They also cannot retrospectively explain an older scored process.

## Mature mechanism and exact source evidence

SQLite separates filesystem behavior through its [VFS interface](https://www.sqlite.org/vfs.html). Its [atomic commit description](https://www.sqlite.org/atomiccommit.html) distinguishes locking, journal creation and journal flushing. The [typed VFS API](https://www.sqlite.org/c3ref/vfs.html) provides xOpen separately from file I/O methods. These boundaries permit observation without changing the durability contract.

In the pinned 3.53.4 amalgamation, pager_open_journal checks the database identity, opens the journal and writes its first header. unixOpen's journal permission path queries the database metadata before opening the journal. This source ordering makes journal-open and metadata work the priority candidate boundary for the observed gap. It does not prove which operation consumed the gap. Consult the actual amalgamation, not the older sibling os_unix.c tree.

## Comparison and selected experiment

1. A connection-pool or owner-handoff rewrite does not directly observe this already-running worker interval. It is not justified by these samples.
2. Additional fcntl tracing is unnecessary for these audited target calls; the existing callback already captures them.
3. Bound and disclose the observer record-publication/return tail, then observe the typed VFS journal-open boundary. Then, only if its duration explains the gap, partition its actual open/create and metadata work using the pinned unix syscall table. If it does not explain the gap, inspect reads, internal synchronization and scheduling within the remaining interval.

The experiment must retain the exact admitted executable/source identity, constructor and restoration quiescence, typed single forwarding, original return values, output fields and errno, unrelated-file behavior, bounded complete records, and no live callback at retirement. Add exact file/object ownership and failure-path gates for any VFS wrapper. Do not adopt an unaudited variadic libc-open interposition or a new permanent product VFS selector.

Higher-level VFS intervals may contain already-recorded low-level calls. Their accounting must be hierarchical or use interval unions; never add both parent and child wall time. The scoped library remains external diagnostic tooling, injected only into the measured application child. It must be qualified against successful, failed, concurrent and cleanup paths before the full application capture.

## Acceptance and disposition

Reproduce ordinary application writes with matched rollback/WAL FULL storage, full static checking, validated responses and persisted state, graceful lifecycle, immutable product identities and independent raw-record replays. Preserve failed attempts. No instrumented acquisition scores performance.

Backend benefit is explaining persisted-write tail waits before choosing a runtime change. Agent verification gains explicit call boundaries and testable interval accounting. Placement is diagnostic tooling, not the language core or a permanent runtime compatibility layer. The next runtime design decision remains conditional on measured cost attribution.
