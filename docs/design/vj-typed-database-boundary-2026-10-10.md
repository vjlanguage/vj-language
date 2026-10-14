# Typed Database Boundary

Status: typed database service and execution-session integration correctness accepted; ordinary cutover remains open.

## Verified replacement gap

The current `DatabaseTaskService` owns native connection and transaction work but
its language boundary uses `ValueStore` and `SqlValueCodec`. That codec looks up
boxed enum payloads for parameters and allocates a boxed variant for every result
cell. Reusing it in the component engine would restore the representation that
the replacement is removing. The native SQLite connection/pool/worker ownership
is a separate concern and must preserve its accepted writer admission, exclusive
leases, statement lifetime, cancellation acknowledgement and cleanup outcomes.
This gap blocks complete product replacement; it is not measured attribution of
the whole telemetry CPU difference.

## Mature mechanisms and selection

[Go's driver value contract](https://pkg.go.dev/database/sql/driver#Value)
separates database-driver data from a language execution stack. VJ's existing
native `SqliteValue`/`SqliteRows` similarly own primitive data and String bytes;
workers can use them without touching managed frames or heap authority.
[SQLite binding](https://www.sqlite.org/c3ref/bind_blob.html) has explicit byte
length and ownership rules. [Column access](https://www.sqlite.org/c3ref/column_blob.html)
is tied to the current statement row; native results must own their bytes before
reset, finalization or cross-thread delivery. Copying at this required ownership
boundary is appropriate; boxing each language result cell is unnecessary.

Use exact compiler-selected SqlValue/parameter-row/result-rows shape identities.
Bind semantic alternatives once, including reordered declarations and signed
tags. Do not scan every type against every array, rediscover types per value, infer
SQL types from workload names, or pass managed handles to database workers.

## Ownership and failure invariants

- The execution thread detaches checked parameters into native owned values
  before job publication. Integer/Float bits, Bool, Null, byte-counted String
  content and parameter order are preserved. Budgets include native value objects
  and String bytes with overflow-safe arithmetic.
- Result publication uses inline SqlValue components in typed row arrays. Only
  Strings and arrays require managed heap entries. No `ValueStore`, boxed record
  or per-cell heap variant participates.
- Partial native publication registers all newly created Strings/row arrays in
  one scoped root buffer. Reserve its maximum handle count before managed
  allocation. The destination is written only after the entire result graph is
  ready. Failure leaves the destination unchanged; candidate entries become
  collectible after the scoped roots retire.
- Exact heap, shape and construction-registry authority is required. Foreign
  destinations, stale/wrong-shape handles, invalid tags and noncanonical Bool
  payloads are rejected. Publication never executes source or initiates GC.
- Native capabilities remain session-owned opaque Database/Transaction resources.
  Logical cancellation does not release a physically executing connection lease.
  Close stops admission, drains/cancels accepted work, observes cleanup results and
  joins producers before disconnecting native completion wakeup.
- Transactions serialize their jobs and exclusively own their connection lease.
  Uncommitted retirement rolls back through the native cleanup owner. Existing
  storage profiles and durable write semantics remain part of qualification.

## Implementation and acceptance order

Implement the typed SQL codec and validate real native SQLite query results,
empty/ragged rows, all alternatives, reordered/signed tags, explicit byte budgets,
embedded NULs, invalid UTF-8, foreign authority, collection and allocation failure.
Then bind all thirteen database hosts to native task publication, connection and
transaction ownership. Validate query/execute/OrNull/close/begin/commit/rollback,
errors, cancellation, writer contention and cleanup using full source programs
before replacing the ordinary facade. Do not introduce an alternate boxed path.

Correctness validation is not performance acceptance. Ordinary source/artifact
startup and fixed equivalent database/telemetry comparisons remain required.
Expected whole-product benefit is unknown until those paths are integrated.

Placement: typed native standard-library boundary. Backend and automation code
need database ownership and exact row values. A single checked transport improves
agent understanding and repair. The complexity cost is a fixed schema mapping,
detached native buffers and scoped partial-publication roots; native connection
and scheduling policy remain in their own owners.

## Implemented codec and evidence (2026-10-10)

`ComponentSqlCodec` binds the compiler-selected schema once, detaches native
parameters and publishes inline result cells. Binding requires the exact heap
reference owner, including rejection of a different owner with the same arena
number. Publication keeps candidates rooted until the complete result is written.

| Acquisition | Result and scope |
| --- | --- |
| `component-sql-codec-1791568265904522000` | Eight sanitizer commands passed, but review rejected the authority gate and the pre-policy SQLite build. Retained as rejected evidence. |
| `component-sql-codec-1791568455225193000` | Eight ASan/UBSan/TSan compilation and execution commands passed with exact owner authority and the shared SQLite build policy. |
| `component-sql-native-build-1791568803838815000` | Configure, native build and focused CTest commands passed; all three codec, construction and heap tests passed. The codec target links native SQLite/value storage support, without the legacy execution library. This test revision precedes the enhanced capacity assertions below. |
| `component-sql-codec-retirement-1791569024601501000` | Four ASan/UBSan/TSan compilation and execution commands passed for enhanced assertions, using authenticated native objects borrowed from the corrected acquisition. |

Coverage includes a real in-memory SQLite parameterized query, all native
alternatives, signed/reordered tags, ragged rows, embedded NUL bytes, invalid
UTF-8, byte budgets, foreign authority and collection. Two ten-cell rows require
only six String entries, two row arrays and one outer array. The nine-entry heap
and eighty allocation-failure budgets verify that successful publication keeps
those entries live and failed publication leaves every candidate reclaimable.
This is a representation and correctness property, not a performance benchmark.

The corrected sanitizer acquisitions pin 178 source files; the native build pins
438. Each retains its own source archive, commands, logs and terminal receipt.
Storage closeout verifies archives and product identities before retiring generated
products; the borrowed-object acquisition closes before its parent.

The thirteen database hosts, native job completion and connection/transaction
resources are not yet wired into the component host executor. Ordinary facade
cutover and equivalent startup/runtime measurements remain open. No whole-product
CPU, throughput or memory improvement is claimed from these tests.

## Typed external completion boundary

Source inspection found that `ComponentServiceTask` and the session service-task
factory admit only `Task<void>`. Database operations require checked Database,
Transaction, row, integer and nullable completions. Reusing the old scheduler to
settle these results would restore the boxed execution boundary.

Use one execution-owned external Task lease for all checked completion types.
The [TaskCompletionSource contract](https://learn.microsoft.com/en-us/dotnet/api/system.threading.tasks.taskcompletionsource-1)
separates external work from typed task settlement and exposes result, rejection
and cancellation. VJ should keep that separation while retaining its execution
thread and canonical reference authority. Native workers return detached data;
the execution owner constructs and settles the checked result.

The lease factory must verify exact shape, Task store, reference owner and root
registry before creating a pending Task. The lease retains the exact Task store independently of its opaque reference
context. Its own registered root keeps that Task live until the lease retires. Typed fulfillment accepts only a complete private
construction from the same registry and expected completion type. Rejection and
cancellation settle once. Validation/allocation failure must leave a pending
lease retryable. Destruction cancels pending work logically, but does not release
any native physical lease; the database service must retain that resource until
worker acknowledgement. Timer and HTTP Void completion remain ordinary instances
of this contract, with no second Task representation.

Implement the generic lease and use its single factory in session and timer
owners. Validate managed result collection, foreign authority/registry/type,
wrong thread, duplicate settlement, rejection, destruction and allocation failure.
Native database scheduling and full-source database integration remain separate
required work. This boundary enables replacement and provides no performance score.

## External Task implementation and qualification

The shared factory now admits any canonical checked Task completion and retains
the exact Task store, reference authority, shape catalogue and construction roots.
Session and timer owners use that factory. Typed fulfillment and rejection settle
once; unfinished or foreign constructions and failed sealing leave the Task
pending. Void fulfillment remains the timer/HTTP instance of the same lease.

Independent lifetime tests use a reference context containing only a weak
Task-store link. Dropping external store, heap, context and reference owners still
permits typed settlement or pending-lease destruction; releasing the lease then
releases the store. Managed row-like array/String results remain reachable through
Task roots and are reclaimed after lease retirement. Allocation tests cover
creation, sealing and rejection retry. Native three-target CTest validation also
covers the underlying Task store and SQL codec.

Three preliminary acquisitions passed their commands but were rejected after
review found missing independent Task-store retention:
`component-service-task-1791569531741238000`,
`component-service-native-build-1791569588332484000`, and
`component-service-product-1791569679182984000`. Their rejection records remain
with their original receipts and source archives. Final qualification uses
`component-service-owner-1791569766381845000` and
`component-service-owner-native-1791569770910363000`. The sanitizer acquisition
uses authenticated native objects from the preliminary parent, with fresh C++
compilation against the corrected source. No rejected C++ executable is reused.

This qualifies an external completion boundary, not database host integration or
ordinary product performance. The native database service must still bind all
thirteen hosts, retain physical resources until acknowledgement, preserve writer
admission and transaction serialization, and pass complete-source lifecycle and
equivalent workload gates before ordinary cutover.

Final results: sixteen ASan/UBSan/TSan compilation and execution commands pass
for external Tasks, clocks, bounded event sessions and persistent product/HTTP
sessions. Native configure/build/CTest commands pass, with all three tests passing.
The sanitizer source archive pins 170 files; the native source archive pins 439.
These are component correctness acquisitions, not authenticated ordinary benchmark
input closures. Generated storage is retired only after both final acquisitions
and the borrowed-object consumers become terminal.

## Native capability authority

Current source inspection shows that session heaps use an empty native publication
policy. Database/Transaction values therefore cannot yet enter typed storage.
A resource kind alone cannot establish its issuing service: a foreign resource
can have the same concrete class and kind.

Bind a database capability authority to exact compiler-selected opaque resource
shapes, heap policy, reference owner and construction registry. Issue existing
native pool/transaction payloads directly into typed heap entries, without
`ValueStore` records or source-visible token fields. A bounded weak catalogue
authenticates the actual issued native object. It does not retain unreachable
connections; heap roots and active native jobs own their payloads.

[Go's DB and Tx contracts](https://pkg.go.dev/database/sql) distinguish a shared
connection pool from a transaction bound to one connection. VJ preserves that
ownership distinction and its existing physical retirement receipts. Publishing
a transaction must name a database issued by this authority and an active native
lease. Publication does not begin SQL or move a lease to a worker.

The capability owner consumes an adopted pool on every publication attempt.
Private output/type/registry and capacity checks precede heap publication; failed
publication never initializes the destination. Heap allocation failure drops the
owned candidate through existing native cleanup. Failure after heap publication
leaves a collectible candidate, not a partial source result. Catalogue expiration
cleanup is bounded by an explicit live-capability limit.

Authority revocation forbids future native publication/use but does not pretend
to close a physically leased connection. Heap shape validation and GC remain
pure after revocation. The database task service must stop admission, release
workers/transaction leases, observe native cleanup and join producers before
retiring its cleanup queue. The capability authority is one boundary in that
service, not a replacement scheduling policy or a performance result.

Qualification must cover real SQLite pool adoption, transaction ownership and
retirement receipts, foreign same-kind payloads/policies/reference owners,
private output construction, collection, bounded catalogue reuse, revocation
and allocation failure before native database host integration.

## Capability implementation and evidence (2026-10-10)

`ComponentDatabaseCapabilities` now issues native Database/Transaction payloads
directly into typed heap entries. A bounded weak catalogue verifies object
provenance, while exact compiler-selected type, policy, reference and private-root
checks protect publication. Unreachable native payloads remain collectible.
Revocation forbids native use while pure heap validation and collection remain
valid. The component target links native value/SQLite/Unicode support, without
the legacy execution library.

Transaction publication requires an issued database, exact pool/lease state
identity, the worker-sampled active transaction flag, no in-flight operation and
no retained native query. Observation numbers are not used as authority.
`SqlitePool::Lease::Activity` already samples native transaction state after each
operation; its new read-only accessor avoids execution-thread SQLite inspection.

Native transaction retirement no longer directly calls HostLoop. The native
service owner holds a borrowed context and explicit nonthrowing wake callback.
The existing service installs the callback and clears its context on shutdown;
transaction destruction and retirement use that owner boundary. This removes a
linkage dependency exposed by standalone native adoption, while retaining the
existing second-turn wake and physical cleanup behavior.

| Acquisition | Disposition |
| --- | --- |
| `component-database-capabilities-1791570238141719000` | Rejected: standalone compilation exposed the direct HostLoop wake dependency. Compilation failure retained. |
| `component-database-capabilities-1791570365801639000` | Eight sanitizer commands passed, but review rejected missing pending-query lease checks. Superseded source and receipts retained. |
| `component-database-native-1791570379861231000` | Rejected: build requested a nonexistent pool test target; the full regression did not execute. Preliminary capability revision was also superseded. |
| `component-database-capabilities-1791570488144964000` | Eight ASan/UBSan/TSan compile/run commands pass; 292 primary source files pinned. |
| `component-database-native-1791570489350053000` | Configure/build/CTest pass; all four capability, database-service, SQLite-connection and writer-admission tests pass; 441 primary source files pinned. |

Coverage includes a real in-memory table and transaction, GC abandonment followed
by acknowledged rollback, scoped native borrows, no-BEGIN/foreign-pool/retained-query
rejection, fresh unbound authority checks, same-kind unissued objects, nominal
shape mismatch, output registry mismatch, revocation and bounded catalogue reuse.
Twenty-four allocation-failure budgets verify retry after candidate reclamation;
repeated publication leaves the original initialized output intact.

All five generations retain source archives, exact acquisition recipes, logs,
terminal receipts and rejection dispositions. Generated storage is authenticated
and retired only after its acquisition owner releases it. Native build warnings
from existing strategy code and vendored CMake configuration are retained; they
do not change command success. This is component/native regression evidence,
not root Zig CLI, full-source database or performance acceptance.

Remaining work: native database job scheduling, all thirteen checked hosts,
connection/transaction cancellation and cleanup integration, complete-source
acceptance, ordinary facade cutover and equivalent startup/runtime measurement.

## Native database scheduling owner

Extract the scheduling boundary from managed representation. A native database
operation owner accepts detached SQL/parameters and authentic native pool or
transaction state. It returns owned native outcomes identified by job ID. The
typed Host adapter alone creates checked Tasks and constructs their results;
no `ValueStore`, scheduler C ABI or source callback runs in this native owner.

Keep FIFO writer tickets, execution-intent draining, classified writable queries,
retained BUSY read frames and their finite wait budgets. Transactions move one
exclusive lease through one job at a time. Begin retains the writer grant in the
transaction retirement record; commit acquires execution intent; grant release
follows a physical retirement receipt. Cancellation is logical first, and a
terminal native outcome is retained until its lease cleanup is acknowledged.
Close stops new admission, drains previously accepted work, retires idle
transactions, and reports native close/cleanup outcomes.

Create worker and cleanup queues lazily on first native submission. Admission
bounds input bytes, ordinary job count and separately reserved close slots.
Store completed outcomes in the already admitted job node, avoiding a second
fallible completion queue publication. A native wake only signals queued state.
Expose the nearest retained-read retry deadline for the ordinary execution loop;
no workload-specific polling lane or callback continuation bypass is introduced.

Shutdown cancels logical jobs, joins the worker queue, releases accepted and
transaction leases, drains physical retirement, closes pools and joins cleanup
before disconnecting wake/retirement callbacks. A native transaction destructor
can request retirement while the owner remains alive. Source/Host integration and
ordinary performance acceptance remain required after this owner is qualified.
Native row acquisition still uses the current materializing SQLite contract;
input admission bounds do not establish a streaming result-memory bound.

## Native scheduling implementation and evidence

`NativeDatabaseOperations` implements detached Open/Query/Execute/Begin/Commit/
Rollback and asynchronous close outcomes. Queues start on first accepted native
submission. Completed outcomes remain in their admitted job node. Native failures
are classified as worker, admission, publication, cancellation or cleanup so the
future nullable Host adapter need not conflate SQL errors with cancelled or
rejected work. There is no managed value storage or scheduler C ABI in this owner.

A transaction catalogue retains weak state identities and a reserved job ID.
Reservation serializes a whole operation independently of physical worker
`in_flight` state. Grant release follows the captured physical receipt, including
queued or paused-operation cancellation. Expired identities are pruned during
completion collection and before issuing another transaction. Completed state
aliases may remain live intentionally; historical expired entries do not grow
with repeated operation count.

Completion collection (`drain`) and admission (`advance`) are ordinary separate
phases; `poll` combines them for callers without managed work between phases.
Each operation has its own retained-read wait budget, independent of a shared
transaction retirement record. Retained-read deadlines are exposed to the driver.
Current SQLite source parks only readonly, zero-row autocommit reads. Explicit
transactions use native finite waiting and error/rollback behavior; qualification
does not change that safety contract to create a parking fixture.

| Final acquisition | Result |
| --- | --- |
| `native-database-operations-1791572300979404000` | Eight ASan/UBSan/TSan compile/run commands pass; 294 primary source files pinned. |
| `native-database-regression-1791572302161202000` | Configure/build/CTest pass; all six native-operation, capability, cleanup-queue, writer-admission, connection and existing database-service tests pass; 443 primary source files pinned. |

Coverage includes real memory/file databases, writable RETURNING classification,
serialized queued transaction work, commit/rollback/abandonment, cancellation
without fresh open-capability delivery, idle-transaction close, shutdown with
worker-held leases, input/capacity rejection, wrong-thread access and sixteen
allocation-failure budgets. An external real SQLite exclusive lock verifies
paused autocommit cancellation separately from explicit-transaction BUSY failure
and rollback. Sixty-four Begin/Rollback cycles keep stored transaction identities
bounded by one between turns and reclaim them completely on the following drain.
These are lifecycle properties and not a throughput, startup or RSS measurement.

Six preliminary acquisitions are rejected and retained with their original
commands, source and failures: compilation defects; invalid use of the protected
execute API for transaction control; an incorrect expectation of explicit-
transaction parking; and an overly strict catalogue check between owner turns.
The diagnostic BUSY phase led to source verification and correction of the
fixture contract. No failed fixture is promoted as an accepted performance or
production root-cause finding. All generated products are authenticated before
retirement, independently of retained evidence.

### Remaining typed Host integration

Bind thirteen checked Host signatures and exact SQL/resource/nullable completion
shapes. Prepare a rooted external Task and a preallocated pending-map node before
native admission; publish only through its private checked Task output. After
admission, inserting the prepared node must not allocate. Retain an owned native
outcome in that node before attempting result construction or Task settlement.
Managed allocation failure must not lose the native outcome or its cleanup owner.

Only worker SQL failures belong to OrNull conversion; admission, cancellation,
publication and cleanup outcomes retain their distinct contracts. A cancelled
observer must never receive a fresh Database/Transaction capability. Its pending
record remains owned until native work and physical cleanup are acknowledged.
Close native scheduling before revoking capability authority and disconnecting
wakes. Then qualify complete source programs and replace the ordinary facade;
fixed equivalent product/Node measurements still determine performance acceptance.

## Typed service publication and root-cause fixes

`ComponentDatabaseService` now binds all thirteen compiler database contracts to
native scheduling, typed external Tasks, exact capability authority and inline
SQL result construction. This is a standard-library execution boundary; native
workers never retain managed operands or mutate language Tasks. It is not yet
connected to `ComponentHostExecutor` or the ordinary product facade.

Two defects were found and corrected at their owning boundaries:

- Native admission originally followed a write into the caller's Task output.
  Rejection or an allocation exception left a sealable Cancelled Task despite
  failed submission. `ValueConstruction::adopt_after` now validates a separately
  rooted complete child and the unchanged destination before noncollecting
  admission. All potentially allocating Task and pending-map preparation occurs
  first. Successful native admission inserts a preallocated map node; publication
  then uses nonthrowing component copying. Failure leaves the destination
  uninitialized and reusable. Ordinary nested adoption shares this contract.
- Nullable result publication confused the present discriminator with the child
  index. A Nullable uses discriminator 1 but child index 0. Publication now reads
  both from `component_optional_layout`, preserving canonical type layout instead
  of creating a database-specific representation. Construction failure details
  are captured before rejection clears the temporary diagnostic.

Only native Worker SQL errors become absent OrNull results. Admission, native
publication, cancellation and managed result-publication failures retain distinct
failure behavior. Allocation gates distinguish submission rejection from an
accepted native job that later rejects; the latter must have a nonempty diagnostic
and cannot succeed as an absent nullable value. SQL is not replayed during result
publication retries.

| Evidence | Result |
| --- | --- |
| `component-database-service-corrected-1791573530366916000` | All six ASan/UBSan/TSan compilation and execution commands passed. The ASan native objects were authenticated borrows from the retained rejected predecessor; TSan objects were built in this generation. Primary source pins remained unchanged. |
| `typed-database-regression-1791573539648993000` | Configure, native build and focused CTest passed. All nine service, native scheduling, capability, construction, heap, cleanup, writer, connection and previous service regression tests passed. Primary source pins remained unchanged. |

Coverage includes all thirteen successful/error contracts, present/absent nullable
results, closed-database rejection with reusable output, twenty-eight allocation
budgets, cancellation, managed Task/result collection and execution-thread affinity.
C++ review accepted transactional publication and the final failure gates. Earlier
compile and fixture failures remain retained with their own source archives and
rejection reasons. The allocation fixture originally required every accepted Task
to fulfill, although the native scheduler explicitly reports post-admission
allocation failure as a rejected Task. Correcting that fixture did not weaken
native runtime failure semantics.

These are component correctness results, not startup, throughput, CPU, latency or
RSS measurements. Expected whole-product improvement remains unknown. Next:
connect the service to the checked execution host with capability policy established
before heap creation, shared producer wakeup, managed collection safepoints and
full-source database/lifecycle gates. Ordinary facade replacement and equivalent
product performance qualification remain required.


## Execution integration contract

Create database capability policy before the session heap, then bind the issuing
service to that exact heap, references, Task store and construction registry.
Compiler-selected Host signatures determine availability; an application without
database hosts creates no database service or workers. Native completion buffers
are detached owned data. The execution thread publishes checked results and owns
all managed collection safepoints.

Use one retained producer wake gate for filesystem and database completions,
including standalone execution. [libuv's async handle contract](https://docs.libuv.org/en/stable/async.html)
allows coalesced wakeups: the queue owns events; a wake only requests a drain.
VJ's gate uses a mutex-protected predicate and condition variable for standalone
waits, and forwards notification to a borrowed driver wake when attached. Reset
the predicate before draining all producers, never after their drain, so a
concurrent publication remains visible. Wait until a notification or the earliest
actual timer/SQLite retry deadline; do not poll a service-specific mailbox.
The cost is one small shared gate and mutex per notification. It replaces separate
waiting decisions, preserves source semantics, and has no claimed benchmark gain.

Producer shutdown must join filesystem and database workers/cleanup before the
gate disconnects. Driver detachment may disconnect its borrowed external receiver
while the gate remains live for later drivers or standalone execution. A collector
runs at the session safepoint before native result draining when heap/Task/capture
allocation debt requests it; partially constructed results remain registered roots.
Quota exhaustion still reports a failure; no source effects are repeated to retry
publication.

Acceptance requires gate notification races/coalescing/deadlines/disconnection,
existing filesystem/timer/HTTP session regressions, and full checked-source
SQLite query, execution, nullable errors, transaction control and shutdown.
Component gates remain separate from ordinary product performance acceptance.


### Integration discoveries

Full-source database execution found capability copies passing through the record
aggregate handler even though opaque resources have managed-reference storage.
The owning execution rule is now representation-independent value transfer:
record/array Copy instructions use canonical frame transfer, with exact shape and
reference validation. The aggregate owner no longer publishes copies. This also
removes temporary output vectors and boundary construction from ordinary record
and array copies; expected whole-product benefit is unmeasured.

A transaction policy mismatch was also found: the native replacement retired
transactions after every statement error, while the public OrNull contract allows
explicit rollback when SQLite keeps the transaction active. [SQLite's autocommit
contract](https://sqlite.org/c3ref/get_autocommit.html) requires observing actual
native state because some errors roll back automatically. Nonterminal SQL Worker
errors now preserve the exclusive lease only when the worker confirms an active
transaction. Cancellation, admission/publication failures, terminal control and
automatic rollback retire it. Tests must prove both recoverable errors followed by
rollback and automatic rollback followed by a new transaction. Historical native
component acceptance did not prove this public lifecycle behavior.


## Execution-session integration evidence

All thirteen database hosts are now bound in `ComponentHostExecutor`. The session
creates exact database capability policy before its heap, derives available
operations from checked Host signatures, and shares a retained producer wake with
filesystem work. Native completion, pending work and actual retry deadlines feed
the same execution loop. Shutdown joins producers before disconnecting that gate.

Recoverable SQL statement errors retain a transaction only while native observation
confirms it remains active; explicit and automatic rollback cases pass. Opaque
resource and ordinary aggregate copies use canonical frame transfer. New precise
root maps prevent dead row/Task retention. See
[Component Root Liveness](vj-component-root-liveness-2026-10-10.md) for the mechanism,
64-entry source gate, final regression evidence and retained failure history.

`component-database-integrated-sanitizers-1791574232945853000` passed all twelve
ASan/UBSan/TSan compile/run commands for the shared wake and typed service. This
precedes precise root pruning and establishes those owners only. Final root and
session acceptance is the separately recorded ASan/UBSan qualification.

The ordinary `cpp_product_runner.cpp` facade still uses the previous checked
program session. This integration is therefore not ordinary CLI cutover, and no
whole-product performance result is claimed. Profile selection and output policy
must be preserved at the new product boundary before replacement.


## Product storage policy propagation

The replacement service previously constructed native operations with default SQLite
configuration. The ordinary facade accepts an explicit profile. The replacement now
passes one immutable `SqliteStorageConfig` from product creation through execution
and Host binding into native database operations. Validate profile identity and
nonnegative busy timeout before any session allocation or source effects. Each
service retains its own configuration; no global setting or secondary selector
participates. Native SQLite continues to validate filename/profile compatibility
and enforce its existing FULL synchronization policy.

Acceptance requires actual file-backed DELETE, WAL and PERSIST modes, FULL
synchronization, configured lease busy timeout, independent sessions and invalid
configuration rejection. This preserves workload durability semantics; it provides
no standalone throughput or startup score.


### Storage propagation acceptance

`component-storage-policy-regression-1791576612363798000` passed the product
session, database service and SQLite connection regression executables (3/3).
File-backed service tests inspect native setup results verified by actual SQLite
reads: DELETE/WAL/PERSIST, FULL synchronization, autocheckpoint and 37 ms configured
busy timeout. Product creation rejects invalid profile identities and negative
timeouts. Review confirms unchanged value propagation through all four layers;
valid-profile execution through the ordinary CLI has not been accepted yet.

The preceding acquisition `component-storage-policy-regression-1791576491571850000`
failed because the new test queried PRAGMA through request SQL. The existing
request authorizer intentionally denies PRAGMA. The corrected test observes native
verified setup metadata and also checks that configuration inspection and mutation
through request SQL remain rejected. No authorization exception was introduced.

This is correctness evidence for the replacement storage contract. Startup,
throughput, latency, CPU and memory effects remain unmeasured.
