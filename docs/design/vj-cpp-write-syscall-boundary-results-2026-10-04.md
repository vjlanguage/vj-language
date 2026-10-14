# C++ write tails: independently replayed syscall boundaries

Status: diagnostic attribution from unchanged ordinary products on ARM64/macOS.
No production fix or new comparative performance score. Rust and Cargo are unchanged.

## Acquisition and correctness

The external observer forwards `fsync` and `pwrite` once, preserves arguments,
return values and errno, captures bounded numeric intervals during the calls,
and flushes them at process shutdown.
It is never linked into a VJ product. The installed SDK lacks the initially
referenced dyld header; that failed build remains in its original evidence stage.
The qualified candidate uses typed replacement/original pointers in the Mach-O
interpose section and rejects arm64e and other architectures. This follows
[Apple's interpose layout](https://github.com/apple-oss-distributions/dyld/blob/main/include/mach-o/dyld-interposing.h).

Observed/unobserved fixtures preserve persisted bytes and successful/failed call
results and errno. Qualification records 203 calls across five threads. That
fixture qualifies instrumentation, not language performance.

Two unchanged policies, AOT and native, each run 20 alternating VJ/Node pairs of
the populated authenticated category-edit workload: 10,000 writes per process,
concurrency 16, persistent HTTP connections, ordinary cold-source VJ execution.
Status, body, required headers, exact database state before and after graceful
shutdown, public reads and normal exits all pass. Independent replay validates
800,000 response spans and 80 normal application exits. The comparator remains
Node v24.14.1 and Express 5.2.1 from the accepted product matrix.

Every measured process has one complete external ledger. Independent replay
checks exact source/product/comparator identities, file inventories and hashes,
PID/role mapping, schemas, sequences, counts, clocks, per-thread nonoverlap and
zero unknown classifications, dropped records and active callbacks at completion.
No auxiliary process activates the observer in this capture. The 80 ledgers
contain 16,823,760 calls, with no failed observed calls. Every process has 30,051
sync calls and 180,246 positioned writes. VJ's 40 complete database service ledgers
contain 1,602,920 jobs; every observed VJ syscall has unique temporal containment
inside a same-PID worker interval. This is not an HTTP request identity.

The observer adds file classification, metadata probes, clock reads, locking and
a preallocated buffer. Its process resources and diagnostic timings cannot be
scored against Node or substituted for the uninstrumented acceptance matrix.

## Long worker intervals

Times are milliseconds. Sync and positioned-write sums cover disjoint observed
intervals within each worker interval. CPU is the exact job's thread CPU.
Residual wall includes all unobserved work and observer bookkeeping; it is not
automatically VM overhead, database locking or OS descheduling.

| Policy / round / PID / job | Host operation | Worker wall | Worker CPU | Sync wall | Positioned-write wall | Residual wall |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AOT / 18 / 37870 / 16277 | DbExecuteOrNull | 106.769 | 0.451417 | 92.828 | 0.079 | 13.862 |
| Native / 12 / 39936 / 35058 | DbExecuteOrNull | 57.708 | 0.294000 | 57.506 | 0.059 | 0.143 |
| Native / 15 / 40255 / 7 | DbExecute | 34.371 | 0.861209 | 5.952 | 27.246 | 1.173 |
| Native / 17 / 40501 / 21579 | DbExecuteOrNull | 73.366 | 0.300750 | 73.160 | 0.055 | 0.151 |
| Native / 18 / 40689 / 31476 | DbExecuteOrNull | 26.174 | 0.423041 | 12.644 | 13.292 | 0.238 |
| Native / 19 / 40750 / 35144 | DbExecuteOrNull | 112.565 | 0.545750 | 0.180 | 0.140 | 112.245 |

These are all six non-open worker jobs at least 20 ms in this capture. The
DbExecute record is job 7 and must not be promoted into an identified load-phase
HTTP request; the service ledger also includes readiness and qualification.

The longest individual observed VJ sync is 92.740 ms under AOT and 73.100 ms
under native. Node's respective diagnostic maxima are 16.645 and 9.799 ms.
Positioned-write maxima are 14.007/27.043 ms for VJ and 12.328/13.027 ms for Node.
The unequal maxima do not establish an engine-induced syscall difference: calls
occur at different times and can include descheduling. Identical per-process
observed call counts support comparable sync/write work in this fixed capture,
not complete VFS equivalence or an observed connection configuration.

The previous 137–144 ms worker examples and the original AOT p95 failure came
from different processes without these syscall intervals. Their exact causes
remain unproven. This capture reproduces the low-CPU long-worker family and
narrows several new instances; it does not explain those older instances
retrospectively.

## Root-cause decision

There are at least two measured ownership boundaries to investigate:

1. A synchronization/positioned-write boundary accounts for most of several long
   worker intervals. SQLite's [atomic commit protocol](https://www.sqlite.org/atomiccommit.html)
   explains why synchronization belongs to durability; removing it would change
   the work contract. A long syscall boundary can itself include scheduling.
2. Another long worker interval remains almost entirely outside those hooks.
   The next observer must measure file close, delete, truncate and lock boundaries,
   together with its own classification/admission overhead. Until those costs
   are bounded, this residual cannot justify a production runtime rewrite.

The exclusive connection lease remains an observed queue amplifier in the prior
service captures. Increasing worker threads cannot make one leased connection
execute simultaneous operations, and replacing the execution backend does not
remove a synchronous storage barrier. A database concurrency replacement must
specify transaction isolation, connection ownership, error handling and shutdown
draining before implementation.

[SQLite WAL](https://www.sqlite.org/wal.html) provides a mature design comparison:
readers and a writer can overlap, but only one writer exists and checkpointing
adds lifecycle obligations. FULL synchronization retains a per-commit sync;
NORMAL has a different power-loss durability contract. WAL is not yet selected
as a fix, and it does not explain the large residual above. Any candidate must
preserve required durability and filesystem support, expose configuration
failures, pass equivalent correctness gates, and rerun the ordinary uninstrumented
five-policy application matrix. Neither lowering durability nor batching requests
with different transaction semantics is an accepted shortcut.

## Evidence and next acceptance gate

`../plan/evidence/cpp-sqlite-syscall-wait-sdk-qualified-2026-10-04/` retains qualified
observer sources/build/fixture records, the guarded acquisition, exact commands,
response reports, per-PID syscall files, database ledgers and three reviewed
independent replays. `replayed-syscall-worker-boundaries.json` contains per-process
distributions, long calls, matched jobs and explicitly unexplained intervals.

The existing uninstrumented AOT write p95 failure remains 2.580000x Node. This
diagnostic capture does not clear it. Next: distinguish unobserved VFS work,
observer overhead and scheduling, choose the owning production replacement from
that evidence, then repeat correctness and uninstrumented performance gates.

## Subsequent expanded capture

The [file-lifecycle replay](vj-cpp-write-file-lifecycle-results-2026-10-04.md)
adds close/truncate/unlink and bounded observer intervals. New jobs show journal
unlink and positioned-write waits, while substantial residuals remain. Its source
audit identifies parent-directory synchronization omitted by regular-file-only
classification. These are new processes and do not explain this capture's
112.245 ms residual retrospectively. The sealed snapshot of this report is retained.
