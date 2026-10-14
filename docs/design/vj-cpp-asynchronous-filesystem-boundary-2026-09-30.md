# C++ asynchronous filesystem and host-loop boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: detached native filesystem operations, program-owned host-loop lifetime,
bounded source submissions and checked Boolean Task completion are implemented
and qualified in B. The application's media handlers use awaited filesystem
operations. Complete application execution and performance remain unqualified.

## Historical application blocker before source Task integration

The ordinary C++ source path rejects `fs.exists(path)` in the async media deletion
handler at mediaMutationRoutes.vj:410. The same expression checks file kind and
removes the file. Other media handlers perform directory creation, exclusive
creation, replacement writes, and cleanup. Migrating only the diagnosed call
would leave the underlying handler I/O boundary inconsistent. The synchronous
APIs must retain their synchronous meaning and truthful effect declarations.
They must not be marked asynchronous without actual worker dispatch.

## Mature implementation mechanism

[libuv filesystem design](https://docs.libuv.org/en/v1.x/guide/filesystem.html)
separates blocking native filesystem work from completion on the loop thread.
Its [worker contract](https://docs.libuv.org/en/v1.x/threadpool.html) makes this
separation explicit. Its [cross-thread notification contract](https://docs.libuv.org/en/v1.x/guide/threads.html)
allows notifications to coalesce: completion storage must be authoritative,
and a wakeup must drain it rather than assume one wakeup means one result.
VJ adopts those ownership and completion principles. The chosen implementation
must integrate with the existing native transport loop instead of introducing a
second polling loop or borrowing VM objects on worker threads.

## Native operation owner

`native_filesystem.hpp` owns ten filesystem operations and detached outputs:
boolean, owned path string, native metadata, or error code. The existing checked
host validates identities and value types, invokes that owner, and publishes its
result into ValueStore on the execution thread. Workers can call the same native
owner using owned path and byte inputs. There is no second filesystem algorithm
or legacy-runtime adapter. Descriptor lifetime, exclusive creation, complete
writes, NUL rejection, relative paths, and regular-file removal retain their
existing semantics. Unsupported platforms fail explicitly.

Native operation spans are borrowed only for the synchronous duration of a call.
Future worker requests must own their path and byte storage; no borrowed source
String/Bytes view may outlive submission. Metadata and errors contain no VM
reference. The current extraction does not itself submit asynchronous work.

## Required product ownership

One execution must own its host loop, scheduler, values, admission state, and I/O
services. The current HTTP transport owns and frees its thread-local loop, while
ordinary execution has no general external-completion pump before HTTP listen.
That lifetime is insufficient for filesystem work awaited before a listener,
filesystem-only programs, or simultaneous database and filesystem completion.
Move loop lifetime to a program host owner before source async integration.
HTTP sockets then borrow that owner; a service must not free a shared loop.

Submission on the owner thread validates the source contract, copies or transfers
native arguments, reserves a bounded admission slot, and creates a typed external
Task. Failed submission releases all reservations and reports a failure. Workers
operate detached native state and store exactly one completion per accepted job.
The owner wakeup drains all completions, publishes checked values, settles or
rejects tasks, then schedules continuations and HTTP response draining. Neither
worker callbacks nor completion threads may access ValueStore or the scheduler.

Queued, running, and completed-but-undrained requests share one capacity budget.
Completion production does not release admission. Queue saturation is an explicit
failure or a designed backpressure state, never unbounded allocation. Worker
count/capacity remain configurable design parameters to measure on real workloads.

Shutdown closes admission, wakes the loop, finishes or explicitly cancels queued
work, joins workers, drains completion ownership, settles outstanding tasks, and
only then destroys sockets, scheduler, values, and the loop. Cancellation cannot
free bytes while an active write uses them. Aborting HTTP output does not undo
already submitted filesystem effects. Error codes must become source failures,
not apparently successful false/empty values unless a public contract explicitly
selects that meaning.

## Migration and acceptance

1. Qualify the detached operation extraction and existing synchronous source path.
2. Move native loop lifetime to the execution owner and qualify wakeup/shutdown.
3. Add exact async filesystem Task contracts and bounded detached submissions.
4. Migrate every media handler filesystem operation to awaited equivalents while
   preserving request inputs, outputs, ordering, and failure cleanup.
5. Qualify filesystem-only startup awaits, concurrent HTTP/database/filesystem
   work, queue exhaustion, cancellation, failures, and shutdown under A–E.
6. Run the complete fixed application and record equivalent Node.js comparisons.

Component correctness is prerequisite evidence, not evidence of faster startup
or requests. All A–E application metrics remain Unknown until the final gate.

## Native extraction qualification

Fresh component builds and focused tests pass under all five C++ selections.
Coverage includes NUL/empty paths, missing-file distinctions, directory creation,
exclusive binary writes, truncation, exact NUL-containing bytes, symlink
canonicalization/removal, detached metadata after deletion, and four concurrent
native callers without any VM access. The initial canonical-path assertion
incorrectly treated macOS's temporary-directory alias as canonical; the corrected
test canonicalizes its root. Initial and corrected results are retained in
[native evidence](../plan/evidence/cpp-native-filesystem-boundary-2026-09-30.json).

B's fresh product/frontend build passes. Its existing complete filesystem source
fixture returns 42 with its required directory/environment setup. Missing metadata
and NUL-path probes reject without the sentinel side effect. The NUL probe exposed
an independent service setup bug: the runner attempted to bind unused metadata
layouts because it initialized services from all imported hosts. Service setup now
follows the lowerer's retained host signatures after complete declaration checks.
The same source probe now reaches the actual NUL-path rejection. Markdown ordinary
source still returns 42. Read-only C++ review found no actionable issues in the
native extraction or retained-service setup.
[Source evidence](../plan/evidence/cpp-filesystem-native-extraction-source-2026-09-30.json)
retains failed setup and pre-correction results. Native concurrency is component
correctness evidence, not source asynchronous execution or a performance benchmark.
The full application still stops at its blocking existence call. Source async
contracts, shared loop ownership and completion remain mandatory next work.

## Program host-loop ownership checkpoint

HostLoop now owns the thread-local native loop; HTTP transports borrow it
explicitly and destroy only their own sockets. B creates the loop only for a
retained asynchronous HTTP host. Pure/synchronous programs do not initialize
unused native eventing. Extending this owner to filesystem and database work is
still required. A–E share the native owner component, but only B currently has
the source asynchronous scheduler/service integration.

Accepted native work keeps the loop alive through a referenced unarmed native
timer, without timer polling. The last owner-thread retirement closes that timer.
Cross-thread notification stores callbacks under an RAII mutex and wakes the
native loop; the loop thread drains authoritative stored callbacks. Pending
callback storage rejects more than 65,536 queued notifications. This limit is
not a substitute for bounded I/O admission. Producers must be joined before
loop destruction; services and retained work must be gone. Affinity, recursive
run, duplicate loop ownership and count underflow are checked explicitly.

Callbacks own operation retirement and must release it on all paths using RAII.
A throwing callback does not discard later accepted notifications: the first
exception is retained and reported after run finishes. An active service still
determines when run returns. This does not implement autonomous cancellation,
Task failure settlement or graceful application shutdown. Future I/O completion
adapters must settle/reject their typed Task and retire work even when result
publication fails. Callback allocation failure releases the queue mutex and
remains an explicit producer failure, not an apparently successful submission.

HTTP deferred close holds a weak service state; destroying a service before that
notification runs cannot leave a dangling pointer. Destruction closes sockets
synchronously and does not run or free the shared program loop. Tests cover
independent coexisting services and stale deferred-close notification processing.

Fresh A–E focused loop/transport/configuration tests pass. Coverage includes 400
no-listener cross-thread completions, owner-thread delivery, repeated loop use,
callback failure with subsequent completion and reuse, service destruction and
existing HTTP transport semantics. B's scheduled request/service regression and
fresh product/frontend build pass. Ordinary awaited HTTP source returns real
201/201/429 binary responses; detached service source returns 200 with exact NUL
bytes. Harness termination ends these source probes; graceful application shutdown
and complete application performance are not qualified.
[Native evidence](../plan/evidence/cpp-host-loop-2026-09-30.json) and
[source evidence](../plan/evidence/cpp-host-loop-source-2026-09-30.json).

Read-only C++ review identified callback-batch loss on an exception; the corrected
owner preserves later callbacks and the new regression verifies error propagation
and reuse. All application performance remains Unknown. No Rust/Cargo files were
changed or built.

## Shared worker algorithm and allocation-free completion checkpoint

NativeWorkerQueue now owns the bounded admission and preallocated request/result
rings used by both SQLite and filesystem adapters. The previous SQLite-specific
queue algorithm was removed; SQLite retains only request-shape validation and
its domain operation/error mapping. This is one queue algorithm, not a claim that
all domains already share one process-wide thread pool. Worker counts/capacities
remain service configuration, and source services have not been bound yet.

Each filesystem request owns its captured absolute working directory, path and
binary contents. Admission validates operation, NUL/empty paths, directory shape
and payload relevance before moving caller state. The shared core preserves
rejected ownership and counts queued, running and undrained completions against
one budget. Request/Completion moves and default domain execution construction
are statically nonthrowing; domain execution maps allocation/OS failures into a
detached native completion. A finite request count alone does not bound payload
bytes: source admission still needs a documented payload budget/backpressure
contract before production memory qualification.

Completion notification occurs after committing the result and outside the queue
mutex. Workers call HostLoop::wake without allocating a callback. An owner-thread
persistent completion source drains authoritative results on loop iterations,
including coalesced wakeups. Registration/removal are prohibited during run;
producers must stop/join before source removal or loop destruction. This avoids
allocation-dependent notification in the worker path. Work retirement and source
Task publication remain the future completion adapter's responsibilities.

Fresh A–E focused filesystem-worker, SQLite-worker and loop tests pass. Native
filesystem coverage includes exact binary writes, undrained-result saturation,
rejected ownership, invalid paths/payloads, exclusive creation, missing metadata,
accepted work during shutdown and repeated stop. Thirty-two real concurrent
writes wake and drain a listener-free program loop on its owner thread. Existing
SQLite tests retain lease/transaction/open and allocation-failure coverage.
Read-only review found no actionable issues, and B's fresh product/frontend build
passes. [Commands and source hashes](../plan/evidence/cpp-native-worker-completion-2026-09-30.json)
record component scope. Source asynchronous filesystem contracts, Task settlement,
application migration, cancellation and application performance remain incomplete.

## Checked source Task integration checkpoint

B now publishes seven asynchronous operations returning checked `Task<bool>`:
existence, file kind, directory kind, directory creation, binary writing, exclusive
binary writing, and file removal. The C++ service owns copied native requests,
bounds admission by count and aggregate path/content bytes, and retains program
loop work until owner-thread settlement. Native workers never access VM values.
Destruction joins workers and rejects outstanding source Tasks before scheduler
teardown. Settlement errors become terminal service failures rather than leaving
pending Tasks without a producer. An allocation-safe completion guard closes HTTP
when diagnostic publication throws; detached HTTP failures remain observable.

The fresh B product/frontend build and two focused component tests pass. Ordinary
source execution returns 42 and writes exact `a\0b` bytes; error cases reject
before subsequent effects. Uncalled invalid arguments and private host access
fail static checking. Four real HTTP requests return exact binary responses; a
failing filesystem await closes the connection and the process exits 1 without
harness termination. Read-only review found no remaining actionable issue in the
completion cleanup correction.

[Component evidence](../plan/evidence/cpp-filesystem-task-service-2026-09-30.json)
and [ordinary source evidence](../plan/evidence/cpp-filesystem-task-source-2026-09-30.json)
record the qualification scope. The migrated VJBlog graph passes static checking
and reaches C++ lowering, which rejects non-scalar global storage. This is the
next confirmed execution blocker, not a measured startup bottleneck.

Async canonicalization/metadata, general cancellation, Task reclamation, database
source capabilities, crypto, timers and A/C/D/E async service qualification remain
incomplete. All complete-application performance metrics remain Unknown. Rust
and Cargo code were not modified or built in this checkpoint.
