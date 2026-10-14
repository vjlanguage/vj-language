# C++ Transaction Retirement Contract

Status: implementation in progress; production acceptance is not established.

## Confirmed failure

The transaction cancellation acquisition `cpp-transaction-cancellation-v1-20261008T000309Z` configured and built successfully but failed the database task service test. After cancellation, the transaction state was Done and its lease and cancellation work pin were absent, while the pool had not restored its available connection. The retained terminal receipt reports exit codes `[0, 0, 8]` and unchanged acquisition inputs.

`SqlitePool::Lease` destruction returns ownership and requests cleanup. Active transaction rollback runs later on the cleanup worker. A destructor is therefore not a cleanup acknowledgement. The current service also discovers root cancellation through a later loop drain, rather than receiving a cancellation notification. An artificial test event conceals that missing notification and must be removed from the final acceptance test.

## Required ownership boundary

1. The scheduler owns cancellation-domain state and mutates it only on the execution thread.
2. The database service admits and retains a transaction retirement record before native transaction ownership can escape. The record survives source capability collection and transaction-state destruction.
3. A pool receipt identifies the exact lease generation. Reuse of a connection must not revoke or accidentally satisfy a different generation's receipt.
4. Releasing an active lease requests rollback. The cleanup worker publishes retirement after rollback succeeds or the unusable connection has been closed. Readiness certifies completed native work, not successful transaction commit; cleanup errors remain independently observable.
5. The execution owner consumes readiness and acknowledges cancellation work. The worker never accesses the scheduler or cancellation registry.
6. Scheduler cancellation notifies registered service owners. The database owner stops affected admission and releases idle transaction leases immediately, without SQLite calls on the execution thread.
7. Outstanding cleanup keeps the host loop alive. Worker notification wakes the existing owner drain; no artificial test post or polling sleep is part of production cancellation.
8. Service shutdown stops admission, drains statement workers, releases transaction leases, joins cleanup, consumes retirement receipts, unregisters notifications, and clears borrowed loop references.

## Failure and admission rules

Retirement ownership and any required bookkeeping capacity must be established before publishing native work. Allocation failure must not leave an active transaction without a retained cleanup obligation. Cleanup errors prevent a success claim but do not prevent native handle retirement. Cancellation preserves the original task cause. Duplicate completion cannot acknowledge work twice. Cancellation callbacks must not execute while the scheduler is borrowing a task execution frame.

## Acceptance

Component cases must cover an idle uncommitted transaction with a retained capability, capability collection before cleanup, an in-flight statement, successful commit, explicit rollback, cleanup failure, late completion, duplicate completion, pool-slot reuse, and service shutdown. Cancellation alone must arrange progress; quiescence must follow completed rollback and connection retirement. Ordinary source, artifact, and installed-product cases must then establish the same contract. A component pass alone does not qualify production or performance.

## Current implementation checkpoint

The pool has an allocation-free lease retirement receipt backed by synchronized per-slot generation counters. The database service creates a retirement owner before BEGIN dispatch and keeps it through capability collection. The scheduler notifies service subscriptions after root cancellation, including unwinding from failure propagation; admission checks the actual task domain as well as observer state. The owner loop retains cleanup work and acknowledges it only after readiness. Repeated retirement of an acknowledged record cannot recreate loop work.

The final component acquisition `cpp-transaction-cancellation-v8-20261008T001816Z` passed all four selected ASAN/UBSAN targets with unchanged inputs. It includes idle transaction cancellation, waiting COMMIT, waiting standalone INSERT, waiting BEGIN, and capability-GC cleanup, plus disconnect/reentrant notification checks. Earlier failures are retained independently. Ordinary product acquisition is still pending. Public scoped cancellation, full native-operation cancellation coverage, and allocation-failure cause fidelity remain outside this checkpoint's proof.

## Mature implementation comparison

Go's [`database/sql` transaction implementation](https://go.dev/src/database/sql/sql.go) links transaction lifetime to its begin context: `awaitDone` initiates rollback after cancellation, and rollback coordinates outstanding query access before invoking the driver and releasing the connection. The applicable mechanism is an explicit transaction owner and ordered cleanup; VJ does not adopt Go's goroutine or locking arrangement because its cancellation registry belongs to one execution thread.

[libuv's handle contract](https://docs.libuv.org/en/v1.x/handle.html#c.uv_close) separates an asynchronous close request from its completion callback, retaining handle memory through that callback. VJ applies this distinction to lease release and worker retirement acknowledgement. A synchronized generation receipt avoids a callback allocation for every ordinary database lease; the service retains the transaction work record and consumes readiness on the execution thread.

The cost is one retirement owner for each admitted transaction, synchronized receipt observation during retirement, and event-loop work retention while native cleanup is outstanding. This buys truthful quiescence, capability-independent cleanup, and safe late completion. It is a correctness mechanism, not a measured performance improvement.


## Ordinary product and installation evidence

The fresh guarded product `20a0a827a293bf9a12b8583de46157517551a86b0ae187731dd9f9f8f071c1f4` passes 121 semantic/source/build/artifact commands, 1,116 selected D14K reads, and 32 post write/fault cases under `cpp-transaction-retirement-product-20261008T001909Z`. Its packaged external installation repeats the selected read/write gates under `cpp-transaction-retirement-clean-install-v2-20261008T002624Z`. These app gates do not exercise a public scoped cancellation API.

Fresh ten-pair small-read performance under `cpp-transaction-retirement-small-read-score-v2-20261008T002152Z` validates 2,400,000 responses and all 50 per-round metric floors. The score is confined to ordinary source reads and cannot be attributed causally to this correctness mechanism. Expanded workload, artifact/write/installed timing and complete production acceptance remain open.


## Cancellation commit design

The next implementation change removes task-by-task allocating failure propagation from root cancellation. The registry first prepares the immutable domain cause and subtree worklist before changing any state. Once that commit succeeds, the scheduler marks each nonterminal task Cancelled, releases its activation roots, clears wait relationships, and acknowledges its task membership without allocating. Native-operation pins remain outstanding until actual completion. Already terminal failures remain unchanged.

Cancelled task diagnostics borrow the domain's first cause only for the synchronous error-buffer write. They do not create another owned string or retain a view across registry mutation. Root and task observations use the same cause lookup. Notification runs after terminalization, with the existing stable subscription/reentrancy contract. Repeated domain cancellation returns without allocating because a committed subtree is already canceled and cannot admit new descendants.

Required fault-injection gate: repeatedly create an independent scheduler and native task, permit a bounded number of owner-thread allocations during cancellation, and verify every rejected attempt leaves the domain active and observer pending; every successful attempt terminalizes all observers, preserves the domain cause, retains native work until late acknowledgement, and supports allocation-free repeated cancellation. This gate does not claim allocation-free native service callbacks or a public scoped cancellation API. Ordinary product and performance evidence must be refreshed after implementation.


### Cancellation commit component acceptance

The implementation now takes a borrowed `string_view` cause at the registry boundary, owns copies only before state commit, terminalizes all nonterminal scheduler tasks without allocating failure propagation, and diagnoses canceled tasks from the domain's first cause. `cpp-cancellation-commit-v2-20261008T003058Z` passes all five selected ASAN/UBSAN component targets with unchanged inputs, including sixteen allocation-budget attempts and zero-allocation repeated cancellation/late acknowledgement. The first attempt failed because a temporary owning argument allocated before the idempotent return; that evidence is preserved.

This resolves the component's partial-terminalization/cause-fidelity defect. It does not resolve allocation failure inside native callbacks that retain HostLoop work, nor prove source-level scoped cancellation. The new ordinary product acquisition is pending; the `20a0a827...071c1f4` product and its performance score belong to the preceding generation.
