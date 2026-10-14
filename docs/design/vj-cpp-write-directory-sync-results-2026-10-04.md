# C++ write tails: parent-directory synchronization replay

Status: accepted diagnostic attribution from unchanged ordinary C++ products on
ARM64/macOS. No production fix or comparative performance gain. Rust and Cargo
remain unchanged. This capture rules out a proposed owner in these new processes;
it does not retrospectively explain older outliers.

## Qualification and application contract

Schema 3 adds a separate directory tag to the preceding regular-file observer.
Descriptors require directory metadata and exact F_GETPATH equality with the
canonical VJBLOG_ROOT/data parent. Database and sidecars retain their four file
tags. Sockets, pipes, unrelated directories and unrelated regular files remain
outside the target. Original fsync/pwrite/close/ftruncate/unlink arguments,
results and errno are forwarded once unchanged.

The fixture compares plain/injected directory sync, close, rejected writes and
truncation, unrelated-directory sentinel errno, regular-file lifecycle, missing
unlink, concurrent sync and persisted bytes. Qualification passes 216 target
calls across five threads. Directory identity and the four directory operations
are checked explicitly. This qualifies the observer, not language performance.

AOT and native each run 20 alternating VJ/Node pairs of the unchanged populated
category-edit contract: ordinary cold-source VJ, source caching disabled, 10,000
authenticated writes per process, concurrency 16 and keep-alive. Status, bodies,
required headers, exact per-client database state before and after graceful
shutdown, public reads and normal exits all independently replay. Node v24.14.1
and Express 5.2.1 remain pinned. There are 800,000 valid responses and 80 normal
application exits, with no auxiliary observer processes.

The 80 complete application ledgers contain 20,029,280 calls and no failed
observed original calls. Active, dropped and unknown-path counts are zero.
Every process has 250,366 calls: 40,068 fsync (30,051 regular-file plus 10,017
parent-directory), 180,246 pwrite, 20,035 close (10,018 file plus 10,017 directory),
zero ftruncate and 10,017 unlink. Counts are identical for VJ and Node; they do
not prove complete VFS/configuration equivalence.

The 40 VJ service ledgers contain 1,602,920 complete jobs, including 1,602,880
accepted worker intervals. Independent replay assigns 10,014,600 observed calls
uniquely to same-PID worker intervals. One database file close per VJ process
remains outside those intervals: 40 unmatched calls, maximum 0.007 ms. No
unmatched event is assigned to a request. The clock association is temporal
containment, not an HTTP request ID or client/server clock bridge.

## Result: directory synchronization is small in this capture

| Policy | VJ longest directory fsync (ms) | Node longest directory fsync (ms) |
| --- | ---: | ---: |
| AOT | 0.006 | 0.006 |
| Native | 0.018 | 0.014 |

Each process actually invokes directory sync 10,017 times. The maximum 0.018 ms
rules out a tens-of-milliseconds directory-sync explanation in these new
processes. It does not prove that directory sync is always cheap or explain the
48.249 ms / 112.245 ms residuals in earlier processes with missing coverage.
Those historical residuals remain unproven. Zero displayed values are rounded
observations, not proof of zero implementation cost.

## All long worker jobs

Times are milliseconds. Every non-open worker job at least 20 ms is listed.
Sync includes both file and directory fsync. Directory sync is a nested subset,
not an additional partition column. Truncate is zero in all rows. Close includes
file and directory closure. Operation totals, bounded observer and residual wall
form the disjoint partition; thread CPU is separate.

| Policy / round / PID / job | Operation | Worker wall | Worker CPU | All sync | Directory sync (nested) | pwrite | All close | unlink | Bounded observer | Residual |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| AOT / 8 / 59213 / 7 | DbExecute | 27.906 | 0.601750 | 13.822 | 0.000 | 0.095 | 0.003 | 6.346 | 0.035 | 7.605 |
| AOT / 10 / 59463 / 13709 | DbExecuteOrNull | 39.590 | 0.349083 | 39.326 | 0.000 | 0.064 | 0.005 | 0.081 | 0.035 | 0.079 |
| AOT / 17 / 60338 / 580 | DbExecuteOrNull | 58.927 | 0.348625 | 0.154 | 0.000 | 58.290 | 0.004 | 0.388 | 0.029 | 0.062 |
| Native / 1 / 61100 / 5606 | DbExecuteOrNull | 78.436 | 0.520625 | 78.091 | 0.001 | 0.077 | 0.007 | 0.097 | 0.044 | 0.120 |
| Native / 3 / 61344 / 20531 | DbExecuteOrNull | 56.361 | 0.268833 | 56.187 | 0.001 | 0.058 | 0.005 | 0.033 | 0.027 | 0.051 |

The first row is readiness/setup job 7 and must not be presented as an identified
load request. The four DbExecuteOrNull jobs localize almost all worker wall to file
sync/positioned-write boundaries. Their remaining residuals are 0.051–0.120 ms.
Such syscall intervals may include OS descheduling; they are not exclusive device
service times. The setup row retains 7.605 ms unexplained.

Longest individual regular-file sync is 37.922/77.759 ms for AOT/native VJ,
versus 12.766/15.067 ms for Node. Longest positioned write is 58.226/12.937 ms
for VJ and 13.879/63.076 ms for Node. Node also observes a 63.076 ms positioned
write, so these unequal maxima cannot establish a C++-specific defect or a
fixed execution-backend penalty. Process timings and resources include observer
costs and remain excluded from scores.

Diagnostic p95 ranges: AOT VJ 5.314250–5.878708 ms, Node 9.006125–9.483625 ms;
native VJ 5.397042–5.739750 ms, Node 9.176166–9.551209 ms. These results do not
clear the original uninstrumented AOT p95 failure at 2.580000x Node.

## Owning design and next action

The parent-directory hypothesis is not selected as a corrective target. The
confirmed repeated work is the rollback-journal file lifecycle: per-process counts normalized by 10,017 journal unlinks are four syncs, 18
positioned writes, one journal close and one directory close, plus final database
closure. These aggregate counts do not map journal cycles to HTTP requests. Both
runtimes perform the same observed counts. This supplies a concrete persistence
protocol comparison, not proof of per-request CPU attribution or a guarantee
that another protocol eliminates OS stalls.

The next candidate is a normal C++ connection-owned durable WAL configuration,
with FULL synchronization retained and checkpoint/close ownership specified.
[SQLite WAL](https://www.sqlite.org/wal.html) replaces rollback-journal recreation
with append/checkpoint work; commit synchronization remains under FULL. Compare
it with portable persistent rollback journaling rather than removing durability
barriers. Node must use the same durability profile in the new comparator; old
DELETE-mode scores cannot serve as current candidate results.

See the [candidate design and acceptance contract](vj-cpp-sqlite-durable-storage-owner-decision-2026-10-04.md).
No default, runtime or application source is changed by this diagnostic stage.
The ordinary five-policy uninstrumented matrix remains authoritative, including
its failed round. Warm artifacts, broader workloads and other platforms remain
unqualified. The full goal is still active.

## Evidence and reproduction

`../plan/evidence/cpp-sqlite-directory-sync-2026-10-04/` retains qualification
sources/results, exact guarded commands, response reports, complete per-PID
ledgers, database jobs and three passing independent replays. Independent replay
checks source/product/comparator identities, schemas, clocks, thread nonoverlap,
PID inventories, hashes and containment. Directory subtotals are nested within
operation totals and are never added again. Final record stores, active-counter
release, final clock read, unlock and errno restoration remain outside bounded
observer timing; fcntl, other VFS calls and scheduling are also unclassified.

The subsequent design review requires a fixed upstream SQLite/comparator before
WAL adoption and rejects unmanaged ATTACH/DETACH under the single-database
capability contract. No dependency or production source has been changed in this
diagnostic capture; its retained products remain the old DELETE-mode generation.
