# VJ Database Result Ownership Rebuild Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-22 (updated 2026-09-23)
Status: Active owner plan; design/build gates are evidence requirements, not
reasons to defer source investigation. Implementation proceeds in bounded
owner slices, each with focused tests and a verified toolchain.

**Cross-language priority:** P0 owner task under the standard-library
conformance audit. This plan owns the canonical DB resource and result contract;
do not create a parallel DB API cleanup plan. The public boundary must be
rebuilt around typed resources and outcomes; the legacy public integer/sentinel
implementations are to be removed, not retained as a second preferred API.

## Current root-cause status — 2026-09-23

**Current source correction — 2026-09-23:** The former VM-only
`VjDbConnectionObject` wrapper directly finalized via `vj_db_close`, which is
incorrect for a pooled lease. That unused type, constructor, finalizer, and
enum entry have been removed; no public behavior depended on them. The current
source contains no `VJ_OBJ_DB_CONNECTION`, `VjDbConnectionObject`, or
`vj_db_connection_wrap`. References to that experiment elsewhere in this plan
are historical evidence, not an available foundation to extend.

The entry gate is satisfied for investigation and bounded implementation:
Zig 0.16.0 is installed, the guarded ReleaseFast build has passed in this
checkout, and focused DB/async tests have passing evidence in this plan. A
long-lived `vj-compiler` integration process was observed during the latest
audit, so do not start a competing broad build/test run until that process is
confirmed finished. This is a resource-serialization constraint, not a reason
to leave the source-level defect unaudited.

The public representation defect remains present in the current source:

- `stdlib/std/db.vj` exports `connect() -> int` with `-1` failure and
  `connectResult() -> Result<int, object>` as a parallel checked spelling.
- `src/vm/vm_stdlib_db.cpp` allocates VM integer slots for connections.
- `src/runtime/vj_native_db.cpp` allocates a separate native slot/token table;
  `include/vj/runtime/vj_native_db_impl.hpp` still declares connection ABI
  values as `int64_t`.
- `src/codegen/llvm_backend.cpp` declares and lowers these DB calls through
  integer ABI shapes.
- An earlier VM-only `VjDbConnectionObject` experiment directly finalized via
  `vj_db_close`, even though pooled connections must terminate through
  `vj_db_pool_release`. This turn removed that unused type, constructor,
  finalizer, and enum entry before they could become a misleading public
  migration path. No public behavior depended on it. The current source no
  longer contains `VJ_OBJ_DB_CONNECTION`, `VjDbConnectionObject`, or
  `vj_db_connection_wrap`.

Therefore the root repair is **not** “return a wrapper around the physical
`VjDbConnection*`.” The resource must represent a logical lease owner, with a
pool-return action or a direct-close action, async lease-transfer state, and a
terminal/idempotent close transition. VM and native lanes must share those
semantics without exposing registry indices as language values. The canonical
operation should return one typed resource and one structured failure
contract; the old integer and checked-integer forms are deleted after all
consumers and generated artifacts migrate. Do not create another
`connectResource`/`connectValue` parallel API.

### Next root-owned slice: prove and consolidate native token lifecycle

The native lane already implements a domain/kind/sequence token in
`include/vj/runtime/native_resource_token.hpp` and applies it to DB connection
entry points in `src/runtime/vj_native_db.cpp`. This is safer than exposing a
slot number: callers cannot forge a valid token from a small integer, and slot
reuse receives a new sequence. It remains an `int64_t` ABI token, not a typed
VJ DB resource; do not mistake it for public type safety or shared VM ownership.

The native resolver currently linearly scans at most 32 entries for each DB
operation. That bounded table scan is not a credible explanation for the
startup gap; optimizing it is lower priority than removing the public dynamic
representation and duplicate owner models. The existing `VJ_DB_CLEANUP_ONLY`
native-runtime regression now tests arbitrary integer rejection, close, slot
reuse with a fresh sequence token, stale-token rejection without affecting the
replacement connection, and teardown cleanup. On 2026-09-23, the guarded
`VJ_BUILD_AUTO_PRUNE=0 scripts/maintenance/vj_build.sh
test-native-runtime-strings` run passed 383/383 tests. This is native runtime
evidence only; it does not prove VM parity. Keep this compatibility hardening
only as an internal ABI boundary while the canonical VJ resource type is built.
Wrong-domain/kind and pooled lease-count assertions remain required before
declaring the token owner lifecycle slice closed.

Node `fs/promises` and `FileHandle` distinguish asynchronous close from owner
state, prevent duplicate close dispatch, and keep resources tracked by an
Environment until teardown; Rust `File` is an owning resource with `Drop` as
fallback cleanup; Go `database/sql` separates the logical DB pool from
individual connections and rows, and Rows.Close releases resources early.
For VJ, the transferable property is one logical owner with explicit terminal
state and cleanup registration. It is not a direct copy of their syntax or
memory model. See the official source evidence linked in the cross-language
audit.

### Following root-owned slice: connection resource owner contract

Before changing the public `db.vj` signature, implement and test the shared
resource owner/lifecycle primitive with at least these cases:

1. private in-memory connection closes exactly once;
2. pooled connection returns its lease exactly once (never raw-closes a
   pool-owned connection);
3. close is idempotent and all aliases observe the closed state;
4. failed wrapper/object allocation releases the acquired direct connection or
   pool lease correctly;
5. async handoff does not leave the wrapper pointing at a transferred or
   already-released physical connection;
6. VM GC/shutdown and native request/process teardown run the same terminal
   ownership action;
7. VM and native paths reject wrong-kind and closed values with the same stable
   error identity.

This slice is allowed to add internal ownership machinery and focused tests,
but MUST NOT add a second public connection spelling or preserve a new integer
compatibility layer. Public API replacement starts only once both execution
lanes can represent the same owner and the existing caller inventory has an
atomic migration plan.

## Objective

Remove the current implicit contract in which an integer result handle keeps a
SQLite result, prepared statement, and physical pool connection alive across an
`await`. Replace it with an explicit ownership model that cannot exhaust the
pool silently under concurrent HTTP requests and that preserves SQLite thread
rules.

## Implemented slice — single VM result termination path

The first implementation slice is complete in `src/vm/vm_stdlib_db.cpp`:

- VM teardown and public `resultFree` now share `release_result_slot()`.
- Detached results, live SQLite results, pooled statements, pooled connections,
  and transferred public statements are cleared in one terminal order.
- Repeated release attempts fail without touching native objects.
- The DB test lane passed 31 tests / 62 assertions with zero failures.
- The ReleaseFast guarded build passed through the automatic Darwin Zig 0.16
  libc++ overlay.

This slice does not claim that integer handles are retired; it removes one
duplicate ownership implementation before the typed `DbQuery` migration.

## Implemented slice — all VM asynchronous query families detach before publication

The VM previously detached only the two-integer parameter query family. The
ordinary URL query and general parameterized query families still published a
live `VjDbResult`, statement, and pooled connection to the owner continuation.
That violated invariant 1 even though the specialized path appeared correct.

The VM path now applies the same worker-side sequence to all three families:

1. Execute and materialize the result into `VmDbDetachedResult` on the worker.
2. Free the SQLite result and statement on the worker.
3. Return the pooled connection before owner publication.
4. Publish only the detached result slot to the owner continuation.
5. Destroy detached state if publication or task completion fails.

Focused ReleaseFast verification passed for ordinary async state, URL query
with an integer pair, ordinary URL query, URL parameterized query, URL
execution, abandoned close, and typed `next` option fixtures. The URL query
fixture now exercises both the direct and general parameterized detached paths.
This closes a VM cross-thread lifetime defect, but it does not retire
the public integer result handle or provide bounded streaming. The next slice
remains the typed `DbQuery`/`DbCursor` migration described below.

## Implemented slice — bounded detached materialization

The VM and native detached-copy paths now reject a result before publication
when it exceeds 100,000 rows or 64 MiB of copied row/value storage. The limit
is deliberately applied before the owner continuation receives a result, so a
failed query cannot expose a partially detached cursor or retain its SQLite
lease. Existing failure cleanup releases the SQLite result, statement, and
connection on the worker side.

This is a safety bound for the complete-result compatibility path, not a
replacement for streaming. Large-result workloads must still migrate to the
bounded `DbCursor` design; the complete-result API must not become an implicit
unbounded transport.

## Non-negotiable invariants

1. A live SQLite connection and every statement derived from it are used by one
   executor at a time. No live `VjDbResult` crosses from the worker executor to
   the owner executor.
2. Every connection lease has exactly one terminal transition: returned,
   closed, or failed. Double return and return-after-close are diagnosed.
3. Every cursor has an explicit terminal state: `open`, `eof`, `failed`, or
   `closed`. `close` is idempotent and immediately releases its lease.
4. Query cancellation closes the cursor/statement and returns the lease before
   the Promise is settled. Cancellation must not leave a worker or pool waiter
   behind.
5. A query cannot silently block forever. Pool exhaustion is observable as a
   typed error or a bounded wait with cancellation.
6. Materialization is explicit. A complete-result operation has a row/byte
   budget and fails before unbounded memory growth.
7. The public canonical API does not expose raw integer connection, statement,
   or result handles. Integer IDs may remain only in the native ABI during the
   migration and must have generation/lifetime validation.

## Canonical object model

### `DbQuery<T>`

Represents an asynchronous operation, not a result set. It owns cancellation,
deadline, worker admission, and completion publication. Completion returns
either an owned `DbCursor<T>` or a typed database error.

### `DbCursor<T>`

Represents a bounded pull-oriented row producer. The first implementation may
be backed by a worker-owned batch queue, but the public contract must expose
`next`, `close`, `state`, and error/EOF distinction. The cursor owns no live
SQLite object on the owner thread.

### `DbLease`

Is an internal executor-owned capability. It is acquired before SQLite work,
and is released when the worker finishes the statement or when a cursor batch
has been transferred into independent storage. It must never be retained by a
VJ integer result handle.

## Two implementation modes

### Mode A: bounded detached batches

The worker executes SQLite and copies at most `batchRows` or `batchBytes` into
an independent VJ-native batch. It finalizes the statement and returns the
connection before publishing the batch. The owner consumes the batch and asks
for the next batch through a new query operation. This is the first migration
target for small HTTP endpoints because it makes lease duration measurable.

### Mode B: executor-affine cursor

The worker executor retains the connection and statement, but all `next` calls
are scheduled onto that executor. The owner receives only immutable row values.
Backpressure limits pending batches to a fixed number. `close`, EOF, error, and
cancellation all finalize the statement and release the lease on the same
executor.

The implementation must choose one mode per API. It must not mix the current
live-result handle with either mode.

## Migration order

1. Add native lifecycle state and generation validation for leases, statements,
   cursors, and queries.
2. Add focused native tests for normal completion, EOF, explicit close,
   cancellation, worker failure, pool timeout, double close, and VM shutdown.
3. Implement Mode A for the small URL-backed metadata query and prove that the
   lease is returned before owner continuation publication.
4. Migrate the VJBlog metadata and posts repositories to the canonical typed
   cursor/batch API.
5. Remove the old URL async result-handle path; do not add an alias or wrapper.
6. Migrate parameterized URL queries and refresh-token queries.
7. Implement Mode B only if a measured large-result workload requires true
   streaming; otherwise keep the bounded batch design.
8. Retire raw public DB handles and sentinel returns after all callers move to
   `Result`/`Option` and typed resources.

## Required diagnostics

Every benchmark run must record:

- worker queue wait;
- pool acquire wait and active/idle/waiting counts;
- SQLite execution time;
- rows/bytes copied per batch;
- lease-held duration;
- owner publication and continuation time;
- cancellation and close counts;
- socket errors and incomplete responses.

## Acceptance matrix

Run cold startup, warm prepared startup, and steady-state HTTP tests at
concurrency `1`, `4`, `16`, and `64` against the Node control. Test `/health`,
`/api/posts`, `/api/metadata`, and a large-result fixture. Every response must
pass status and body validation. No run is accepted if it has a socket hang-up,
pool timeout, leaked lease, or hidden retry.

The performance gate is not merely aggregate throughput: VJ must keep request
tail latency bounded under pool saturation and must not regress the existing
startup-image and fixed-frame gates.

## Explicitly rejected approaches

- Increasing the hidden pool size as the primary fix;
- moving a live SQLite result or statement between threads;
- generalizing the special integer-pair detached path without lifecycle tests;
- copying an unbounded complete result by default;
- retaining compatibility wrappers after the canonical API exists;
- declaring success from a benchmark that did not validate every response body.

## Public connection migration gate — 2026-09-23

The repository audit found that an earlier VM-only
`VJ_OBJ_DB_CONNECTION` wrapper experiment directly finalized through
`vj_db_close` and therefore could not represent pooled-lease ownership. That
unused experiment was removed. The current public DB contract still exposes
integer connections, while the native and LLVM paths use an `int64` transport
ABI. A VM-only object conversion would not be sufficient for this migration.

The first public DB resource slice must therefore be a cross-lane ABI change:

1. Define the VJ value representation and ownership rules for a DB connection.
2. Add matching VM builtin contracts and native compiler lowering for that
   representation.
3. Make synchronous and checked DB operations consume the same resource value
   in both VM and native execution.
4. Preserve no public integer connection path after the migration; integer IDs
   may remain only inside the native registry during the transition.
5. Add positive, invalid-kind, closed-resource, double-close, GC-abandonment,
   VM/native parity, and startup-image rejection tests before changing callers.

Changing only `connectResult`, adding `connectResource`, or accepting both
integer and object connections in the public API would create another
compatibility layer and is explicitly not an accepted implementation. The
current blocker is an implementation boundary that must be redesigned, not a
missing wrapper in the VJ source module.

## Cross-language root-cause priority — 2026-09-23

The current implementation confirms a split-owner representation defect:

1. The current `VjValue`/GC model has no DB-specific logical resource owner;
   the incorrect direct-close experiment was removed. The existing native
   token validator protects native identity but does not establish VJ type or
   shared ownership.
2. `src/vm/vm_stdlib_db.cpp`'s `native_db_connect` and
   `native_db_connect_checked` still return integer slot IDs, and VM DB
   builtins consume those IDs.
3. `src/codegen/llvm_backend.cpp` lowers the public DB functions through `i64`
   signatures; `include/vj/runtime/vj_native_db_impl.hpp` and
   `src/runtime/vj_native_db.cpp` also expose integer-slot parameters.
4. `stdlib/std/db.vj` consequently offers sentinel integer APIs beside
   `Result<int, object>` variants. The latter distinguish failure better but
   still leave the resource itself untyped.

This is an early owning repair because query, async, transaction, statement,
pool and result lifecycles all inherit the connection representation. Fixing
only VJ declarations would make the contract lie; fixing only the VM would
break native parity. The migration must establish one typed connection across
VJ, VM, baseline/tiered compilation, LLVM-native ABI and startup-image lanes;
then migrate query/cursor/statement ownership and delete the obsolete public
integer/sentinel functions and lowering. Existing native token hardening is an
internal safety measure, not completion of the public gate.

### Legacy-removal exit criteria

- No public `std.db` operation accepts or returns integer connection,
  statement, pool, or result handles.
- No recoverable DB failure is encoded as `-1`, `false`, or mutable
  connection-global last-error state.
- VM and native lanes transport identical typed DB values and outcomes.
- Await ownership, cursor EOF/close, cancellation, pool-lease return, VM
  teardown and GC abandonment have focused lifecycle tests.
- All repository and vjblog callers migrate before obsolete registrations and
  lowerings are deleted; no compatibility wrapper remains.
- A checker proves the old public signatures are absent, and VM/native tests
  prove replacement behavior. Deprecation labels do not pass.

## Verification evidence — 2026-09-23

The native connection slice now uses a domain- and kind-validated resource token
at the public native ABI boundary. Synchronous, asynchronous, transaction,
prepare, and public-pool connection entry points normalize the token before
accessing the internal slot registry. Forged plain integer connections are
rejected, and asynchronous connection restoration receives a fresh token.

Evidence completed:

- `./scripts/maintenance/vj_build.sh test-native-runtime-strings` — 383 passed,
  0 failed.
- `make release` — passed.
- `git diff --check` — passed.

This evidence does not close the public migration gate: the VM standard-library
path still exposes integer connection slots and has no shared typed resource
owner. The native token result is therefore an
internal lane milestone, not public DB API completion.

## Cross-language design resolution — 2026-09-23

The remaining blocker is the lack of one correct logical resource owner across
the language/runtime lanes. The repo has a native token validator, but no
current shared typed DB resource representation; public VM registration and
LLVM lowering still use integer slot values. That split is the root cause to
remove. Do not add another `connectResource` API or keep integer and object
signatures in parallel.

The design borrows properties rather than syntax:

- Rust ownership/borrowing informs non-forgeability and alias rules, but VJ's
  GC does not provide compile-time affine ownership. Explicit `close` must
  invalidate the shared resource value, and GC cleanup is only a fallback.
- Go `database/sql` separates a shareable pool from a connection-bound
  transaction/connection and returns the lease on transaction completion.
  VJ's physical SQLite connection and URL-backed pool therefore need distinct
  ownership concepts; an async result may not secretly retain a cross-thread
  SQLite lease.
- Java `AutoCloseable` informs deterministic close scopes. VJ should add
  lexical cleanup only after the language proves cleanup on all exits,
  exceptions, and cancellation; until then explicit idempotent close is the
  enforceable contract.
- Node's event-loop/worker-pool model requires DB calls to state executor,
  cancellation, lease-return, and owner-wakeup semantics. A task return type
  without these rules is not a complete async API.
- Rust typed error categories and Go contextual errors inform a stable DB
  error kind plus operation/resource/cause context. `Result<T, object>` alone
  is not a typed database error contract.

### Next implementation checkpoint

Design and make a single opaque runtime connection value cross all public
execution lanes. No general-purpose public opaque-resource facility has been
established by this audit. The earlier DB object/finalizer claim described the
now-removed, incorrect direct-close experiment; it is not current evidence.
The native domain/kind/sequence token is an internal native ABI safety
mechanism only. Before choosing the VJ representation, inspect the current
`VjValue`/GC model, nominal type capabilities, closure/copy/alias semantics,
tagged-value ABI, LLVM lowering, baseline/tiered transport, startup-image
serializer, and resource shutdown registry. Choose the smallest design that
meets every gate; do not assume an `int64` token itself provides a VJ nominal
type.

1. First prove whether VJ has a nominal/opaque public type facility. The current
   type guide documents `type Name = T` as a transparent alias, so
   `type DbConnection = int` is not an acceptable fix. If no nominal resource
   type exists, add the smallest compiler-owned opaque resource type mechanism
   and test that `int` and other resource domains are rejected at source
   boundaries. `connect` must then construct that type in both VM and native
   execution; LLVM/baseline/tiered ABI may transport a tagged 64-bit token, but
   its representation must not make the VJ value an `int`.
2. `close`, synchronous operations, transactions, and async submission validate
   the resource kind and closed state at the owner boundary and return the same
   typed outcome in VM/native lanes.
3. GC abandonment and VM shutdown close an unclosed value exactly once; explicit
   close is idempotent and invalidates every alias.
4. Startup-image serialization rejects live external DB resources and restores
   only program metadata, never a connection/descriptor/thread.
5. Delete the old public integer signatures, sentinel registrations, and
   obsolete lowering after all repository callers have moved. The token may
   remain an internal native transport only if it is not independently exposed
   as a second public contract.

Only after this checkpoint is closed should the implementation proceed to
statement/cursor ownership and bounded asynchronous row transfer. This sequence
is intentionally narrower than refactoring all DB APIs at once: every later
DB lifetime depends on the cross-lane connection identity, so building the
cursor contract on today's split representation would create throwaway work.

Primary-source design references:

- Rust ownership and borrowing: <https://doc.rust-lang.org/book/ch04-00-understanding-ownership.html>
- Go pool/connection/transaction implementation: <https://github.com/golang/go/blob/master/src/database/sql/sql.go>
- Java deterministic-close contract: <https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/AutoCloseable.html>
- Node event-loop/worker-pool constraints: <https://nodejs.org/learn/asynchronous-work/dont-block-the-event-loop>

The representation decision is deliberately not "put the C++ pointer in the
native word." Native code needs a stable cross-tier ABI and stale-handle
protection; VJ needs a statically distinguishable domain type. A validated
tagged token can satisfy the former while a compiler-owned opaque nominal type
satisfies the latter. The token may remain an internal transport detail; the
public source surface and type checker must never treat it as an integer.
