# C++ SQLite execution boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: the connection layer and bounded native pool leases are implemented and
tested under all five C++ build selections. The native bounded worker queue is
also qualified at component scope. Source host binding, event-loop completion,
source SqlValue coverage, cancellation, and application performance remain unqualified.

## Ownership and data flow

All five C++ strategies will call the same database service. A bounded worker pool
owns SQLite connections. A connection is used serially by its worker; transactions
reserve that connection until commit, rollback, failure cleanup, or service shutdown.
Only detached native values cross the worker boundary. A worker never reads or
writes the execution ValueStore, task scheduler, or source closure arena. The
execution owner converts checked SqlValue parameters into native values, submits
work, and publishes detached results when it receives completion.

The first component is a noncopyable connection object with serialized methods.
It performs exact parameter binding, one-statement execution, detached row copying,
and explicit close. It uses no statement cache. The native value is a tagged
Null/Bool/Int64/Double/String alternative; SQLite integer results remain integers,
including when a Bool parameter was bound as integer. Blob results are rejected
because the current public SqlValue contract has no Blob alternative.

## Failure and lifecycle invariants

No statement steps until the entire SQL tail and parameter count are validated.
The tail scanner accepts only ASCII whitespace, empty delimiters, and SQLite
comments; it never prepares a second statement. A SQLite authorizer denies PRAGMA
statements because their preparation can change connection settings before tail
validation. Connection configuration belongs to the service rather than request
SQL. This restriction is explicit and is not a claim of arbitrary SQLite SQL
coverage.
Embedded NUL in SQL or filename is rejected, while bound text preserves embedded
NUL with an explicit byte length. Every prepared statement is finalized through
RAII. Query results own their strings after stepping, finalization, and connection
close. Errors carry SQLite codes and text; database failures are mapped to source
null only by the explicit OrNull entry points. Close rolls back an active
transaction. Raw SQLite pointers and connection-local column buffers never escape.

The connection mutex establishes serialization; it does not make a source
transaction portable across pool connections. Transaction tokens must bind one
reserved connection and use generational identities. Database close first closes
admission, drains or rejects queued work, rolls back reserved transactions, closes
connections, and settles the close task. Cancellation cannot free a connection
while a worker uses it. These service-level rules remain implementation gates.

## Mature mechanisms and tradeoffs

SQLite's [binding contract](https://www.sqlite.org/c3ref/bind_blob.html) provides
explicit text lengths and SQLITE_TRANSIENT ownership. Its
[preparation interface](https://www.sqlite.org/c3ref/prepare.html) exposes the
uncompiled tail and requires explicit finalization. VJ uses those mechanisms to
validate the complete statement before execution and detach outputs. Copying
parameters/results costs memory and CPU, but removes borrowed runtime pointers
from asynchronous I/O. A bounded queue and connection leases will bound concurrency;
no performance benefit is claimed before an equivalent application benchmark.

## Integration and acceptance order

### Pool lease implementation contract

The native pool has an explicit finite connection count and nonblocking checkout.
Exhaustion is returned to the service admission owner; it must not allocate extra
connections or block the execution thread. Each noncopyable lease owns exclusive
access to one slot. Native query and execute outputs remain detached. A private
`:memory:` database permits one connection because independent connections would
otherwise expose different datasets.

Returning a lease checks SQLite autocommit under the connection mutex and rolls
back any active transaction before publishing the slot as idle. This uses the
[SQLite autocommit contract](https://www.sqlite.org/c3ref/get_autocommit.html):
errors can automatically roll back transactions, so application flags are not an
authoritative transaction owner. A cleanup failure retires the connection and is
retained in pool status; it must not become an apparently successful reuse.

Closing first stops admission and closes idle connections. Leased connections
remain alive until release, when they roll back and close rather than reentering
the idle pool. Shared pool state outlives its public owner while leases exist.
Close admission is not close completion: the service can settle its close Task
only after status reports zero leases and no cleanup error. The future bounded
worker queue and owner-thread completion follow the separation used by
[libuv worker completion](https://docs.libuv.org/en/v1.x/threadpool.html).
This component itself creates no worker threads and exposes no source token or
Task; asynchronous host integration remains a separate required implementation.

### Worker queue implementation contract

The native worker queue bounds all admitted work, including completed results
that the execution owner has not drained. Its preallocated request and completion
rings share that capacity budget. A request owns its SQL bytes, detached native
parameters, and an exclusive pool lease. Exactly one worker operates that lease;
completion returns it to the submission owner. A transaction can retain the
returned lease across operations without acquiring another connection. Workers
never access ValueStore or source Task state.

Admission failure leaves the caller's request and lease intact. Draining a
completion releases its admission slot; completion production does not. Stop
closes admission, drains accepted work, and joins workers before queue resources
are destroyed. Worker exceptions become error codes with no additional message
allocation during exception handling. Cancellation and execution-loop wakeup
integration remain mandatory later gates; native stop is a synchronous teardown
operation, not the implementation of a source close Task.

1. Validate the connection layer with real SQLite: binding, NUL text, large
   integers, transactions, RETURNING, errors, multiple-statement rejection,
   detached results, and serialized concurrency.
2. Implement checked sum-type identity, storage, construction, and matching for
   SqlValue. Do not replace it with untyped dynamic values or a special DB enum.
3. Bind canonical Database/Transaction/SqlValue declarations and exact host Task
   signatures, with before-effects static checking.
4. Implement bounded worker dispatch, pinned transactions, capability retirement,
   task settlement, cancellation, and shutdown.
5. Run ordinary source database applications, then the fixed VJBlog workload with
   every C++ build flag. Component tests do not qualify application metrics.


## Connection qualification checkpoint

The native connection component passes its focused test under A, B, C, D, and E
CMake selections. Coverage includes embedded-NUL text, exact Int64 payloads,
Float/Null, parameter count, UNIQUE errors, statement-tail rejection without
preparing trailing PRAGMA, first-statement PRAGMA rejection, comment tails,
trigger-body delimiters, execute/query separation, INSERT RETURNING, rollback,
commit, serialized concurrent updates, detached strings after close, closed-owner
errors, and active on-disk transaction rollback on close/reopen.

B's full CMake suite has 22 passing tests. Fresh B product/frontend builds include
the connection implementation; it has no source host binding yet. The five
focused binaries test the shared component rather than executing a complete
application with each strategy. They therefore establish neither strategy parity
for database applications nor performance differences.
[Commands, output, and source hashes](../plan/evidence/cpp-sqlite-connection-2026-09-30.json)
preserve that distinction. Review found a real SQLite preparation-side-effect
hazard; the tail scanner and authorizer correction precede final qualification.

## Native pool lease qualification checkpoint

The native pool implements finite checkout, exclusive lease lifetime, admission
close, leased-connection drain, and shared state surviving the public pool owner.
Rollback checks authoritative SQLite autocommit while holding the connection
mutex. Connections with failed cleanup are retired and their error code remains
in status. Destructors use code-only SQLite cleanup APIs and integer error storage;
explicit status inspection constructs diagnostic text outside destructor cleanup.

All five CMake selections pass the connection/pool regression. Coverage includes
exhaustion, rejected zero/excessive capacity and multiple private-memory
connections, rollback on lease return, commit preservation, SQLite automatic
rollback after a constraint failure, admission close with a live lease, repeated
close, four real file connections performing 400 updates, pool destruction with
an active transaction, and rollback verified after file reopen. Allocation-count
checks observe no C++ allocation during lease return, admission close, pool
destruction, or last surviving lease destruction. A closed-connection cleanup
error code is also verified without C++ allocation; SQLite internal allocation
and arbitrary SQLite I/O-error injection are not covered by that check.

The B product builds successfully and its component suite passes 23/23.
Read-only C++ review found and required correction of destructor error-message
allocation; the corrected delta has no remaining actionable findings. Commands,
output, and source hashes are in
[pool evidence](../plan/evidence/cpp-sqlite-pool-leases-2026-09-30.json).
The initial pre-correction attempt remains separately recorded.

This pool is a native ownership component, not a source database host. It creates
no threads or source Tasks. Worker admission, result completion, generational
Database/Transaction tokens, pinned source transactions, cancellation, and close
Task settlement still require implementation. Full application performance
remains Unknown for A–E. No Rust or Cargo files were changed or built.

## Native worker queue qualification checkpoint

The worker queue uses preallocated request/completion rings and bounds queued,
running, and undrained completed work with one admission count. Each native
request owns an exclusive connection lease; completion returns that same lease,
allowing a transaction to stay pinned across operations. Worker threads operate
only detached native SQL values. Rejected admission leaves the request intact.
Native stop closes admission, finishes accepted operations, and joins workers.
It does not implement source cancellation or a source close Task.

All five CMake selections pass the focused worker test. Coverage includes exact
embedded-NUL detached text, undrained-completion saturation, rejected lease
retention, same-lease transaction operations and rollback, SQL errors, accepted
work during stop, repeated stop, invalid capacity, two-worker multi-job drain
with unique completion identities, and a one-shot C++ allocation failure during
worker row construction. The latter returns code 7, preserves the lease, emits
no partial rows, and leaves the worker alive. Fault injection is confined to the
component test and is not a benchmark path. B's component suite passes 24/24.
Read-only review found no actionable issues in the implementation and extended
tests. Commands, source hashes, and output are recorded in
[worker evidence](../plan/evidence/cpp-sqlite-worker-queue-2026-09-30.json).

Source capability publication, generational Database/Transaction identities,
execution-loop wakeup, task settlement, cancellation, and complete application
coverage remain required. No equivalent application performance conclusion is
available for A–E, and no Rust or Cargo files were changed or built.

## Asynchronous open ownership contract

Database open must use the same bounded native work queue as SQL operations.
An Open request owns filename bytes, a finite connection count, and a busy timeout;
it owns no connection lease or SQL parameters. Query and Execute requests own a
lease and have no open configuration. Admission validates these disjoint shapes
before moving the request. Invalid requests retain their resources.

The worker constructs the native pool. Its completion transfers exclusive pool
ownership to the execution owner, which will publish a generational Database
capability and settle the source Task. Failed opens transfer no pool; partially
opened connections are cleaned up by native RAII. Completed opens consume the
same admission budget until drained. Shutdown finishes accepted opens and joins
workers before destroying undrained completions. No worker accesses source values.
This change alone does not publish source capabilities or settle source Tasks.

## Source contract and asynchronous open checkpoint

Canonical Database, Transaction, and SqlValue declarations now live in std.dbTypes
and are re-exported by std.db. The C++ intrinsic provider publishes all twelve
checked database Task signatures. Enum host types require canonical declaration
identity and a checked variant schema; a record cannot impersonate that schema.
Anonymous semantic-analysis clients retain enum declaration offsets without being
required to provide a filesystem source path. The checked type-graph regression
passes, including anonymous-source analysis. Read-only review confirmed the fix.

The public database import/variant fixture executes with result 42 under B. Wrong
SqlValue parameters and direct private host calls in unused functions are rejected
before IR execution. These probes do not perform database I/O. The application
probe advances beyond intrinsic.db resolution and stops at missing intrinsic.crypto.
[Source contract evidence](../plan/evidence/cpp-database-source-contract-2026-09-30.json)
records the exact tested binary and outputs; it predates the final anonymous-source
guard, whose separate frontend regression passes.

The native queue now supports Open with detached filename/configuration and returns
exclusive native pool ownership. All five freshly rebuilt focused worker tests
pass. Tests verify a usable opened database, rejected mixed open/lease requests,
failed multiple-connection private-memory open, recovery, and accepted-open drain
during shutdown. Existing SQL ownership regressions remain in the same tests.
Read-only C++ review found no actionable issues.
[Open evidence](../plan/evidence/cpp-sqlite-worker-open-2026-09-30.json) records
commands and hashes. These checks do not qualify source database execution,
scheduler wakeup, source close/cancellation, or application performance.

## Shared native worker implementation checkpoint

SQLite's duplicate ring/thread implementation has been replaced by
NativeWorkerQueue. Domain request validation and lease/pool/result/error mapping
remain in SqliteWorkerQueue. Rejected admission still retains caller resources;
queued, running and undrained completions share one capacity budget. Native
notification is optional, noexcept and invoked after result commit outside the
queue mutex. The filesystem adapter uses this same algorithm with detached bytes.
All five fresh worker regressions pass, including existing fault-injection,
transaction lease and Open behavior. This does not integrate source Database
capabilities or Task settlement and does not claim a shared global thread pool.
[Evidence](../plan/evidence/cpp-native-worker-completion-2026-09-30.json).

## Native database capability owner (2026-10-01)

DatabaseResource now owns the native pool behind a trusted ValueStore resource
attachment. Source record copies share the same resource; a forged token record
has no authority. Lookup checks store ownership, live generation, resource kind
and concrete C++ type. A native resource with a colliding kind is rejected.
Closing admission rejects new leases while existing leases retain independent
connection state. Lease return rolls back active transactions and closes the
connection when its pool is closing. Resource destruction does not invalidate an
in-flight lease. B's registered lifecycle regression passes, including resource
destruction before final lease release. Review found no actionable issues.
Evidence: `../plan/evidence/cpp-database-resource-2026-10-01.json`.

### Source Task integration contract (implementation pending)

The owner will bind canonical Database/Transaction records and SqlValue variants
from the checked program. Each retained host signature supplies its exact Task
completion identity; no arbitrary record layout or inferred scalar identity may
substitute for it. Open submits detached filename and pool configuration to the
existing bounded SQLite queue. Owner-thread completion transfers the native pool
into DatabaseResource and settles the checked Task. Queries copy checked variant
parameters into native SqliteValue inputs, and convert detached rows only on the
owner thread. Accepted jobs retain the HostLoop until publication or rejection.

Connection exhaustion must queue within a finite owner admission budget; it must
not reject normal concurrent requests merely because every connection is leased.
Transaction jobs serialize on one pinned connection. Commit/rollback consume the
transaction capability only after completion; SQL failure policy and cleanup must
remain explicit. Close stops admission, drains accepted work and releases pinned
transactions before settling. OrNull APIs map database failures only, not invalid
capabilities, shutdown errors or publication failures. Cancellation and allocation
failure must never orphan a Task or free a worker's lease. These rules remain
unimplemented gates; the current source app still fails at database Open.

## Asynchronous source open integration (2026-10-01)

B's ordinary source path now submits Open through DatabaseTaskService and the
existing bounded SQLite worker queue. URL parsing accepts nonempty sqlite: paths
without NUL. The current pool configuration is one connection with a 100 ms busy
timeout, explicitly recorded rather than presented as a tuned performance choice.
The service binds the canonical Database layout and exact Task completion identity
from the checked program; no worker accesses ValueStore or the scheduler. The
execution owner transfers the worker-created pool into a native capability and
settles its Task. Pending filenames have finite count and byte admission budgets.

Accepted work retains HostLoop until settlement or rejection. Teardown stops and
joins workers, rejects unfinished source Tasks, then unregisters the watcher.
Publication failure records a terminal service error and rejects the Task. Review
found an admission-cleanup exception bug; cleanup now sits outside the diagnostic
allocation catch region, and final review found no remaining issue. Scheduled
dispatch checks scheduler ownership and both arenas; generic host dispatch rejects
database operations. Filesystem and database completions share one scheduler pump
and HTTP failure cleanup callback.

Two B registered service tests pass. Database lifecycle modes cover successful
open, pre-settled Task, scheduler cancellation, owner teardown with admitted work,
and real native open failure. Source memory-open returns 42; failed file-open
rejects before subsequent output. Filesystem source regression passes when its
required VJ_FS_TEST_ROOT points to a fresh temporary directory and preserves a NUL
byte. An initial run omitted that fixture environment and is retained as a failed
setup observation, not a product regression conclusion. Evidence:
`../plan/evidence/cpp-database-open-source-2026-10-01.json`.

The complete application now passes database opening and rejects Query operation
47. SQL parameter/row conversion, query/execute, transactions, source close, and
all-five asynchronous execution remain pending. No complete-app performance claim
is supported; all metrics remain Unknown.

## Asynchronous source query integration (2026-10-01)

This checkpoint supersedes the Open-only limitation above. B now supports ordinary
source Query through DatabaseTaskService. The checked SqlValue codec detaches SQL
parameters before worker admission and publishes rows on the execution owner. The
exact Task completion identity and nested array layout are bound from the retained
Query signature. The worker never touches checked frontend objects or source
handles. SQL text, parameter storage, and parameter strings share the existing
finite byte budget; pending, running, and completed jobs share the count budget.

Accepted queries retain the native Database owner. Requests waiting for an
exclusive lease remain in admission order and consume the same service budget.
Worker completion releases its lease before dispatching waiters. Normal connection
contention is not a database error. When cleanup has retired every connection and
no lease remains, acquisition failure is terminal: reject waiting Tasks instead of
retaining loop work forever. Teardown joins workers, rejects returned completions,
and rejects requests still waiting for leases. Both task and loop retention retire
before the service disappears. Connection cleanup still follows the existing pool
contract; this checkpoint does not introduce transactions or source Close.

Native tests cover concurrent single-connection queries, detached embedded-NUL
parameters and results, SQL rejection, pending worker/waiter teardown, finite byte
admission, and existing Open lifecycle modes. Both registered codec/service tests
pass. Ordinary source concurrent Query returns 42; invalid SQL rejects before the
following output. Review identified and resolved the retired-pool waiter hang and
found no remaining actionable issue. HTTP completion pumping now preserves the
runtime host diagnostic rather than overwriting it with scheduler diagnostics.

The full VJBlog application passes startup queries and opens its real listener.
GET /health then fails in crypto operation 64 (UUID), before any valid HTTP
response. This is listener evidence, not application readiness or performance
qualification. The earlier 30-second process probe expired because a server keeps
running; the final probe observes the listener, requests /health, and captures the
terminal host failure. Evidence:
`../plan/evidence/cpp-database-query-source-2026-10-01.json`.

Execute, nullable results, transaction capabilities, source Close, and A/C/D/E
asynchronous source integration remain incomplete. All complete-application
startup and sustained performance metrics remain Unknown. No Rust code or Cargo
configuration was changed or built for this checkpoint.

## UUID host operation qualification (2026-10-01)

C++ operation 64 is now implemented as the general CryptoUuid contract. It uses
libsodium cryptographic random bytes and formats a canonical lowercase RFC 4122
version 4 UUID, with the version and variant bits set before formatting. The
contract checks operation identity, zero arguments, and the checked String result.
The native UUID test and ordinary source fixture pass. The fixture calls the
standard-library API twice, validates length and distinct values, and returns 42.

The VJBlog request probe advanced beyond UUID, then the application runner failed
at unimplemented database Close operation 52. The listener alone is not considered
a valid response. Evidence: `../plan/evidence/cpp-crypto-uuid-source-2026-10-01.json`
and `../plan/evidence/cpp-vjblog-health-after-uuid-2026-10-01.json`. Database Close
must drain accepted database work and close admission before source capability use
is retired. Correct behavior and design remain pending. All full-application
performance metrics remain Unknown.
