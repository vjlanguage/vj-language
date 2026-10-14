# C++ Write-Worker VFS Open Attribution

Status: ordinary application diagnostic acquisition and five independent replays
passed. No production source changed and no new performance score is established.
Rust and Cargo inputs remain unchanged. The goal remains active.

## Scope and verification

The retained literal-owner products execute ordinary source with complete static
checking and source caching disabled. Three cohorts each retain ten alternating
VJ/Node pairs: trace-JIT rollback-FULL, native rollback-FULL, and trace-JIT local
WAL-FULL. Each application performs 10,000 validated persisted category writes at
concurrency 16. Response, committed-state, independent reopen and normal shutdown
contracts remain unchanged. Application-only observer injection excludes helpers.

The capture validates 60 application processes and 600,000 load responses. Strict
source-bound replays reconstruct 30 database services, 1,202,190 database jobs,
1,202,160 accepted workers and 17,034,210 recorded calls. All terminal owners report
success without timeout or residual process groups. Three final database archives
retain reopened committed-state and integrity evidence.

The schema-6 observer is qualified separately against actual SQLite VFS calls.
Hierarchical accounting sums root observations only. Nested calls are diagnostic
children already contained in their parent. Original xOpen invocation intervals
are partitioned by immediate child observations; conservation is independently
checked. Node has no VJ worker ledger or typed VFS-open hook, so these observations
cannot establish a fair VJ/Node performance ratio.

## Confirmed current waiting boundaries

The independent largest-worker replay retains each process's ten largest workers
and all workers at least 20 ms: 300 selected workers, including two threshold
workers. Selection is not a population distribution or an HTTP latency metric.

| Policy / profile / PID / round / job | Worker wall, ms | Worker CPU, ms | Dominant recorded invocation | Worker residual, ms |
|---|---:|---:|---|---:|
| trace-JIT / rollback-FULL / 84294 / 10 / 22741 | 44.657 | 0.481125 | Journal xOpen: 44.143 ms | 0.044 |
| native / rollback-FULL / 86314 / 9 / 7981 | 31.820 | 0.337750 | Journal unlink: 30.197 ms; journal xOpen: 1.370 ms | 0.026 |

The first open is sequence 266925, tag 2, flags 2054
(`READWRITE | CREATE | MAIN_JOURNAL`), and succeeds. Its original invocation uses
0.065916 ms thread CPU and has no observed child calls. The full 44.143 ms remains
unpartitioned inside xOpen, rather than outside recorded worker operations.
The second worker's successful journal unlink uses 0.064750 ms CPU. Its journal
open is sequence 93526, uses 0.058375 ms CPU, and also has no observed children.

These records locate current large elapsed costs at the journal file-lifecycle
boundary. They do not distinguish libc open/stat/fchown/fstatfs, SQLite internal
work, kernel waiting or descheduling within xOpen. Low CPU does not prove exclusive
disk service time. The record-copy and publication observations are bounded, but
callback return is not bounded. No HTTP request/job identity mapping is available.

## Owning design decision

The next runtime comparison must target journal file lifecycle and its interaction
with serialized connection leases. Changing the execution backend or removing
semantic checks cannot directly remove the observed journal invocations.
This is a concrete candidate boundary, not proof that it explains every latency
failure. The earlier scored trace-JIT rollback write-p95 ratio of 2.148858 remains
unresolved; current PIDs cannot explain an older process retrospectively.

SQLite's [atomic commit design](https://www.sqlite.org/atomiccommit.html) explains
journal creation, synchronization and invalidation. Its
[WAL design](https://www.sqlite.org/wal.html) uses a different persistent write
lifecycle, with checkpoint and filesystem constraints. The selected products
already expose separately qualified rollback and local WAL profiles. Merely
activating that existing alternative is not a new implementation gain.

Compare remaining portable journal-reuse mechanisms against the existing profiles
at the storage owner. Preserve FULL synchronization, atomicity, recovery, failure
propagation and worker-owned close/checkpoint settlement. Any profile change must
use the same effective profile and durability contract on VJ and Node, with fresh
uninstrumented application evidence. It must not replace the fixed rollback-FULL
gate silently or be presented as repair of its retained failure. Detailed xOpen
sub-boundary attribution is needed if retaining that exact lifecycle is the chosen
product requirement. No expected speedup is assigned yet.

Backend value is durable-write predictability. Agent verification gains a bounded
file-lifecycle cost owner. Placement belongs to database/runtime storage and
external diagnostics; no new core language feature or permanent execution adapter
is justified by these observations.

## Startup remains a separate owner

The historical 44 ms semantic / 75 ms general-IR trace is obsolete for selected
C++ products. Complete checks now feed direct typed CFG; first-tier machine-code
publication bypasses LLVM IR, object generation and ORC. Current fixed-application
[uninstrumented startup results](vj-cpp-literal-owner-five-policy-results-2026-10-04.md)
retain VJ first-health medians of 44.033–50.119 ms against Node 59.065–62.827 ms,
with paired ratios of 0.718997–0.856985 across five policies in rollback-FULL.
These are source-generation and workload-specific results, not a universal claim.

Further frontend work must use the measured graph/check/publication owners in the
[semantic census](vj-cpp-semantic-startup-owner-results-2026-10-04.md), rather than
optimizing the retired general-IR stage. Default-build cutover, ordinary valid
artifact startup and broader workload/platform acceptance remain incomplete.

## Evidence

Raw capture, source identities, reviews and terminal independent replay receipts:
`../plan/evidence/cpp-current-write-vfs-open-attribution-2026-10-04/`.
The original product binaries and previous failed scores remain retained.
