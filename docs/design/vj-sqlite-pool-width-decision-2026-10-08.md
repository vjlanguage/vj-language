# SQLite pool width: confirmed serialization and replacement design

Status: Implemented in the default native C++ product; selected component and application correctness gates pass. Ten-round uninstrumented source-read acquisition and independent replay pass. Throughput improves 24.9%, but CPU per response increases 47.1%; other C++ strategy and fresh installation qualification remain pending. See [completed comparison](../plan/evidence/cpp-bounded-pool-20261007T165321Z/read-benchmark/README.md) (unavailable).

## Evidence and owning boundary

The D14K paired diagnostic executes all 31 admitted read cases 200 times on each
product, with 16 keep-alive client connections and validation of every response.
All three lanes pass, retain unchanged inputs and database bytes, and exit their
process groups normally. Evidence: [paired profiles](../plan/evidence/cpp-d14k-paired-profile-20261007T164221Z/README.md) (unavailable).

| Diagnostic owner | Validated responses | Sampled running CPU, seconds | Sampled CPU per response, milliseconds | Client diagnostic phase, seconds |
|---|---:|---:|---:|---:|
| Ordinary native C++ source | 6,200 | 59.754 | 9.638 | 60.063 |
| Node synchronous SQLite | 6,200 | 56.197 | 9.064 | 57.368 |
| Node two-worker SQLite | 6,200 | 60.395 | 9.741 | 30.529 |

These are profiler diagnostics, not scored benchmark results. Node backtraces
frequently include unsymbolized JIT frames; known native leaves remain available,
and explicit unknown totals are retained. This workload is database dominated:
97.8% of VJ running CPU is on its two database workers. It does not retrospectively
explain the historical small-fixture 1.402–1.487 CPU ratios.

`DatabaseTaskService` defaults to two native workers, but its `DbOpen` request
constructs `SqliteWorkerQueue::OpenOptions` with exactly one connection.
`dispatch_waiting` requires an exclusive pool lease before submitting each
nontransaction statement. The pool therefore permits at most one statement per
database at a time, even with multiple waiting requests and multiple workers.
Both worker threads alternate use of that one lease. This is a confirmed
serialization boundary; the diagnostic duration difference is consistent with
it, but its quantitative contribution requires an ordinary-product before/after
comparison. No gain is claimed before that comparison.

## Mature mechanism and alternatives

Go's `database/sql` uses a connection pool to serve concurrent work, with an
explicit maximum acting as a semaphore. Its documentation also identifies
deadlock risks when retained transactions exhaust that limit. The useful
mechanism is bounded connection ownership and backpressure, not an unbounded
connection default. [Go connection management](https://go.dev/doc/database/manage-connections).

SQLite permits simultaneous read transactions on separate connections while
serializing writes. Multiple connections do not create multiple concurrent
writers. Private `:memory:` databases belong to one connection, so multiplying
connections would create independent databases. [SQLite transactions](https://www.sqlite.org/lang_transaction.html),
[SQLite in-memory databases](https://www.sqlite.org/inmemorydb.html).

| Option | Benefit | Cost or limitation | Decision |
|---|---|---|---|
| Retain one connection for every database | Lowest connection startup/memory cost | Serializes file-backed reads despite available workers | Reject as the generic file-backed policy |
| Unlimited lazy pool | Adapts to demand | Unbounded resources; exceeds bounded service capacity and complicates retirement | Reject |
| Bounded pool aligned with service worker capacity | Enables available read parallelism; reuses existing exclusive leases and cleanup owner | Extra connection initialization/cache memory; wider SQLite busy/interleaving behavior must pass gates | Select |
| Separate read and write pools | Specialized isolation and contention control | Additional policy/ownership layers without evidence they are currently necessary | Defer |

## Selected contract and invariants

File-backed databases receive a bounded connection count aligned with the service's
worker count, capped at the existing 64-connection pool limit. Private in-memory
databases retain exactly one connection. Do not enable shared cache, change journal
or synchronous settings, alter SQL/business work, or introduce a benchmark selector.
The policy applies to the ordinary product's `std.db.open` ownership boundary.

Each connection has one exclusive lease. Transactions pin their lease until a
terminal result or deterministic retirement; statements on a transaction remain
ordered on that connection. Nontransaction requests wait in the bounded service
admission queue when all leases are held. A rejected or cancelled owner must not
leave a lease unavailable until GC. Closing stops new admission, drains accepted
work, and closes every connection through the existing native cleanup owner.

Eagerly opening the bounded pool adds real startup and memory cost. Measure both
costs. Lazy expansion is a separate possible design only if those costs justify
its extra failure and lifecycle states; do not hide them behind a warm benchmark.

## Implementation and acceptance

The ordinary `DbOpen` owner now derives file-backed connection capacity from its
bounded worker count (up to 64), while exact private `:memory:` retains one.
The component suite checks private memory with two workers, two file-backed
leases sharing committed data, pool exhaustion/release, and successful cleanup
of both connections before fixture deletion. A fresh native ReleaseFast product
passes 1,116 selected D14K read responses and all 32 selected post cases across
source/artifact and both Node modes. These are correctness results, not measured
speedups. Evidence: `docs/plan/evidence/cpp-bounded-pool-20261007T165321Z/`.

The uninstrumented read acquisition uses ten alternating-order rounds of the old
ordinary source product, the new ordinary source product, Node synchronous and
Node two-worker execution. Each process completes the same 6,200 admitted
responses with 16 keep-alive clients. It records monotonic complete-response p95,
client-phase throughput, observer-bracket CPU per response, lifetime peak RSS,
and readiness/first-valid-health as one operational startup observation. The CPU
bracket includes client startup/teardown; the client phase includes validation and
evidence flushing. Cold source means a fresh source process with no prepared
language artifact; OS file-cache coldness is not asserted. Artifact, other
concurrencies, full-write performance and the original small-workload CPU gap
remain separate required acquisitions.

1. Replace the hardcoded file-backed width at `DatabaseTaskService::DbOpen`.
2. Prove private memory still uses one database; file-backed work can acquire a
   second lease while one is retained; excess requests backpressure correctly.
3. Preserve transaction ordering, busy failures, deterministic rollback, all
   connection cleanup results, and interruption/source-before-effect gates.
4. Build the ordinary product and replay D14K reads plus all 32 selected post
   lifecycle/fault/busy/concurrent-writer cases. Requalify applicable shared-runtime
   gates for the other C++ strategies.
5. Run uninstrumented alternating comparisons against both Node modes, with
   startup, CPU, RSS, throughput and p95 disclosed individually. Keep original
   and replacement product/input identities separate; no profiler duration is
   a scored throughput result.

This work improves backend read concurrency and makes resource limits explicit
for agents to verify. The engine owns pool admission and lease lifetime; SQL
business plans remain application-owned. Public cancellation, concurrent HTTP
read snapshots, wider mutations, and the full production matrix remain required.
