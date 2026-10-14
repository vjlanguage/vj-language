# Node Comparator Storage and Worker Ownership

Status: implementation design; no performance result.

One normal application setting, `VJBLOG_SQLITE_PROFILE`, selects rollback-full
(default and auto during qualification) or wal-full-local. A common connection
factory applies and verifies journal mode, FULL synchronization, 100 ms busy
timeout and automatic checkpoint threshold 0/1000. Explicit WAL rejects private
memory. Configuration failure closes the unpublished connection and reports the
failure. Every direct, authentication and worker connection uses this factory.
Normal diagnostics expose effective settings. The controlled comparison must
independently qualify the actual database filesystem as local APFS; Node's
built-in SQLite interface does not expose the native VFS pointer or VJ's filesystem
admission contract. Do not infer this platform evidence from a filename.

Worker initialization publishes readiness only after connection configuration
and statement preparation succeed. The pool dispatches accepted work only to
ready healthy slots. Initialization failure rejects readiness and pending work;
failed slots cannot leave queued jobs permanently waiting. Keep the configured
worker count and existing SQL/response work unchanged.

Construction validates configuration without launching threads. One shared
readiness promise owns actual launch. Partial launch or preparation failure
terminates and awaits every created worker before rejecting readiness. The
application installs signal handlers before its first startup await, so a
startup SIGTERM follows the same owner cleanup as a running application.

One shared close promise stops admission, drains accepted jobs and waits for each
exact worker's exit. Success requires a close acknowledgement and zero exit;
an unexpected
exit, startup failure, protocol failure or checkpoint/native-close error remains
visible. Terminal slots are observed without sending them new work. A failed live
slot is terminated and reaped through its exit promise. Closing again returns the
same outcome. Close all authentication/direct owners even if pool close fails.

Each connection close attempts PASSIVE checkpoint for WAL, then native close
regardless of checkpoint error. Pending/BUSY checkpoint progress is not an
operational failure. Retain distinct errors and report all failed close owners.
SIGTERM shutdown is idempotent and exits zero only after these owners finish.

Acceptance uses actual SQLite and native worker threads: both effective profiles,
memory/invalid-profile rejection, transaction persistence/rollback, queued work
draining, repeated close, startup failure, worker failure and exact exit behavior.
Fault-only unit coverage is not application performance evidence. The normal
HTTP response and application persistence gates follow before measurement.

The implementation uses the documented Node 24
[DatabaseSync timeout and close API](https://nodejs.org/download/release/latest-v24.x/docs/api/sqlite.html)
and SQLite's [WAL/checkpoint semantics](https://www.sqlite.org/wal.html).
