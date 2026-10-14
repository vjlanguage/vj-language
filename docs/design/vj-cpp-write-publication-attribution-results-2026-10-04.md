# C++ Write-Worker Publication Attribution

Status: fresh full-application diagnostic acquisition and five independent
replays passed. This stage establishes no product performance improvement.
Rust and Cargo inputs remain unchanged. The broad goal remains active.

## Why this generation exists

The preceding schema-4 observer stamped its observation end before copying a
record and releasing a publication mutex. Its large database-lock-to-journal-write
gaps therefore included an unbounded recorder tail. Assigning those gaps directly
to SQLite would have been incorrect.

The schema-5 recorder moves the complete payload copy before its final clocks,
reserves one writer per slot, and retires active callbacks through a lock-free
atomic counter. The fcntl start timestamp precedes its admission gate. Optimized
ARM64 assembly review confirms the payload stores, compiler barrier, clocks and
atomic retirement ordering in all eight publication paths. The remaining atomic
retirement, callback epilogue and possible descheduling are still outside the
bounded observation. This is an external diagnostic owner, not a runtime rewrite.

## Qualification and ordinary application scope

The unchanged fixture qualifies 331 calls, including 115 typed fcntl calls,
concurrent operations, original defined outputs and errno, held-lock behavior,
unsupported-command rejection, and terminal process-group cleanup. Twelve
version-only children admit all five retained C++ policies and fixed Node
v24.21.0 against the exact library. Injected and plain stdout agree; C++ admits
the executable-owned SQLite identity while Node declines that hook.

The fresh application capture uses the unchanged literal-owner products and the
ordinary checked-source command. It retains ten alternating VJ/Node pairs in each
of three cohorts: trace-JIT rollback-FULL, native rollback-FULL, and trace-JIT
local WAL-FULL. Each process executes 10,000 valid persisted category writes at
concurrency 16, plus normal bootstrap, authentication and readiness work. Source
caching is disabled. Durability, response status/content/headers, committed state,
independent database reopen and graceful shutdown contracts remain unchanged.
Injection belongs only to measured application children.

Client, server, syscall, threshold-gap and largest-worker-gap replays independently
pass against retained source and raw identities. There are 60 application
processes, 600,000 valid load responses, 1,202,190 database jobs, 1,202,160 accepted
worker jobs, and 16,833,830 recorded calls. No unmeasured helper process enters
the call matrix. All ledgers complete without dropped or unknown-path records.
The three final cohort databases retain source and logical archives with reopened
committed-state and integrity evidence.

These processes are instrumented and explicitly unscored. Node has no VJ worker
ledger or equivalent fcntl hook. Neither these timings nor their difference from
an older acquisition establishes a runtime improvement.

## Full write-worker distribution

Each cohort records 100,160 `DbExecuteOrNull` workers, including warmup work.
The p95 column is the median and range of ten independently reconstructed
per-process worker p95 values, not HTTP request p95. Wall scopes include diagnostic
overhead; CPU observations do not identify exclusive disk or scheduling waits.

| Policy / profile | Worker p95 median [range], ms | Maximum worker, ms | Worker wall total, ms | Worker CPU total, ms |
|---|---:|---:|---:|---:|
| native / rollback-FULL | 0.406 [0.393, 0.418] | 13.277 | 29,229.547 | 25,946.697051 |
| trace-JIT / rollback-FULL | 0.4055 [0.400, 0.435] | 16.541 | 28,970.728 | 25,446.761885 |
| trace-JIT / local WAL-FULL | 0.056 [0.054, 0.064] | 1.212 | 4,762.507 | 3,627.785857 |

No accepted worker reaches the retained 20 ms threshold in this generation.
That negative result is preserved separately. The additional replay selects each
process's ten longest verified workers and unions them with all threshold workers,
checking equality on overlap. Its 300 selected workers retain explicit selection
basis; they are not a population distribution or replacement acceptance gate.

## Remaining measured gaps

Across all application calls, the maximum call-end-to-record-publication-end
span is 2.788 ms. The maximum publication-end-to-observation-end span is 0.019 ms.
These nested spans already belong to bounded observer overhead; they must not
be added to the worker partition again. They do not bound callback return.

Several selected workers have different dominant boundaries:

| Policy / PID / round / job | Worker wall, ms | Worker CPU, ms | Largest uncovered gap, ms | Other measured owner |
|---|---:|---:|---:|---|
| native / 55439 / 5 / 10400 | 13.277 | 0.346750 | 12.944 | captured calls total 0.248 ms |
| native / 55439 / 5 / 30835 | 11.139 | 0.339584 | 10.806 | captured calls total 0.247 ms |
| native / 56045 / 8 / 18202 | 8.890 | 0.388458 | 8.527 | captured calls total 0.275 ms |
| trace-JIT / 52374 / 1 / 29972 | 16.541 | 0.344750 | 0.045 | unlink 10.390 ms; fsync 5.944 ms |
| trace-JIT / 53177 / 4 / 18266 | 13.116 | 0.327875 | 0.035 | pwrite 12.824 ms |

The first three largest gaps still lie between database-file F_SETLK observation
end and journal pwrite observation start at offset zero. In the 13.277 ms native
worker, total residual is 12.971 ms; contained publication-tail spans total only
0.003 ms. Moving the record copy inside observation therefore does not eliminate
this generation's uncovered pre-write region. It does not prove that the older
139 ms region had the same cause.

Among the selected native rollback workers, 97 of 100 have their largest gap
between fcntl and pwrite; the corresponding trace rollback count is 96 of 100.
These selected-order statistics do not establish how often all requests incur
that cost. Maximum selected gaps are 12.944 ms for native rollback, 2.961 ms for
trace rollback, and 0.149 ms for trace WAL. Recorded call boundaries identify a
region, not the duration of a specific unobserved operation.

## Next owning boundary

Observe typed VFS journal opening, then partition its underlying metadata/open
work only if the measured interval explains the residual. The actual amalgamation
opens the journal before writing its first header; that ordering is a candidate
boundary, not causal proof. Continue distinguishing internal SQLite work,
filesystem waiting, allocation and descheduling.

The official [SQLite VFS contract](https://www.sqlite.org/c3ref/vfs.html) prohibits
modifying registered VFS objects or using their `pNext` links in application code.
A typed observer must use supported registration and an explicitly owned
forwarding wrapper, preserve the original file owner and methods, and restore
selection under external quiescence. Directly overwriting a registered `xOpen`
pointer is not selected. Parent/child observations require hierarchical or union
accounting. SQLite's [atomic-commit description](https://www.sqlite.org/atomiccommit.html)
separates journal creation, writes and flushing; removing durable work is not a
permitted optimization.

Backend value is trustworthy persisted-write attribution. Agent verification
gains explicit publication ownership and independently reconstructed intervals.
Placement remains external diagnostics; there is no new core language feature,
permanent execution selector, Rust change, or runtime performance claim.

## Evidence and remaining acceptance

Qualification: `../plan/evidence/cpp-sqlite-publication-observer-qualification-2026-10-04/`.
Application capture and replay: `../plan/evidence/cpp-current-write-publication-attribution-2026-10-04/`.
Each stage retains source, commands, review identities, terminal receipts and raw
records. Earlier captures and failures remain intact.

The scored trace-JIT rollback write-p95 ratio of 2.148858 remains unresolved.
Nonrecurrence of older extreme workers does not close that failure. Default-build
cutover, ordinary valid-artifact warm startup, and broader application/platform
acceptance remain incomplete. The historical 44/75 ms semantic/general-IR trace
does not describe the current selected C++ source pipeline.
