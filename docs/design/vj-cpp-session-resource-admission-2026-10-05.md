# C++ source-session resource admission

## Status and problem

The immutable C++ product session owns environment, filesystem, HTTP, JSON,
routing and asynchronous native services. Source-session admission now includes
environment, filesystem, JSON, database, bcrypt, native route and rate-limit
owners. HTTP listener/protocol admission is now qualified on the recorded platform;
ordinary frontend routing remains incomplete. Adding a callback
without its resource owner would admit code whose contract cannot execute safely.
This design extends the same host publication transaction; it does not select a
new standard-library API or replace existing native service implementations.

## Boundaries and invariants

Compiler host signatures are authenticated before resource planning. Candidate
layouts/type identities remain provisional; resource plans may retain their
validated bindings but must not allocate values in unpublished layouts. Every
service borrows the session's exact ValueStore and separate Task arena. Scheduler
and services stay at stable addresses on the serialized owner thread.

Preparation may allocate private metadata and acquire a read-only snapshot. It
cannot execute language host operations, open a listener/database, issue a write,
start a Task or mutate an accepted resource. Withdrawal destroys only candidate
state. Publication performs no allocation after the source declaration commit:
layout/type commit, resource/binding commit, then scheduler activation. Calls are
rejected during preparation and require a committed binding and exact arenas.

Existing services survive later submissions. New submissions stage additions,
not cloned accepted resource maps. Unsupported service contracts are rejected
before publication until their owning integration is implemented. This keeps the
failure explicit while replacement proceeds component by component.

## Environment owner: first implementation

Reuse EnvironmentHost's private copied environment and its checked UTF-8/value
operations. Introduce one shared contract dispatcher for ordinary products and
source sessions, retiring product-local duplicate dispatch. The first candidate
that references environment hosts stages a snapshot and publishes it only on
commit. Later submissions reuse it, including mutations made by earlier executed
code. A withdrawn first candidate publishes neither bindings nor snapshot. VJ
calls never mutate the enclosing host process environment.

Snapshot acquisition remains an owner-thread operation; callers must serialize
external process-environment mutation with capture. This is the existing native
capture requirement. EnvironmentHost move publication must be statically proven
nonthrowing. Destruction releases its copied strings/map before ValueStore dies.
No environment snapshot is captured for a source session without environment use.

[Node's process.env documentation](https://nodejs.org/api/process.html#processenv)
distinguishes process environment from a worker's copied environment. Its useful
mechanism here is explicit environment ownership/isolation. VJ's existing private
snapshot policy is preserved; this is not a claim of identical Node semantics.
Benchmarks using environment access must align actual externally observable work.

## Remaining resource integrations

The qualified filesystem, JSON, bcrypt, database and native route/rate-limit
scope is recorded below. Remaining HTTP plans need authenticated nominal anchors
and provisional layout validation, including checked request/response/
config/handler bindings, listener lifecycle and task draining.
They must share the existing native helpers and services, not duplicate native
I/O engines or add a test-only execution lane. Failed preparation must release
candidate handles; accepted workers join before loop/scheduler/value destruction.
An I/O operation's runtime failure does not roll back already executed user effects.

## Acceptance and product disposition

This belongs in Runtime/compiler admission core: backend/automation submissions
must retain resource state across accepted revisions and remain diagnosable at
one ownership boundary. Environment acceptance covers first late introduction,
withdrawal, committed set/get/lookup/remove, persistence across submissions,
independent sessions, process isolation and rejection of incorrect ABI/arguments.
Run the normal frontend suite and all five actual selected C++ libraries; compile
the ordinary product runner after extracting its shared dispatcher. These are
correctness gates, not a whole-product or Node performance conclusion. Rust
remains unchanged. The later resource integrations and ordinary routing remain
required for the complete product switch.

## Implemented and qualified scope — 2026-10-05

The environment admission owner and shared dispatcher are implemented. The normal
frontend suite and five full frontend suites linked to freshly built selected
execution libraries passed. Each selected library also compiled the ordinary
product runner. This establishes environment transaction and dispatch coverage,
not ordinary CLI/REPL/debug routing or application performance acceptance.

The acquisition retained 17,967 source/build/vendor pins and 44 unchanged Rust/Cargo
pins. Both guarded acquisition groups completed and were independently checked
for surviving members. See [the final evidence](../plan/evidence/cpp-session-environment-admission-v3-2026-10-05/README.md).

## Prepared host record bindings — 2026-10-05

The record binder previously exposed only compilation-layout bindings, while
source admission uses a graph-authenticated session layout lease. Requiring
published session layouts during resource preparation would force early heap
publication and break withdrawal. The binder now shares one field/provenance
validation implementation and accepts the exact graph/owner lease for metadata
planning. A binding does not authenticate a host nominal declaration: compiler
anchor authentication remains mandatory at the caller. Candidate numeric layout
IDs remain private and confer no value-allocation authority.

[LLVM ORC](https://llvm.org/docs/ORCv2.html) separates symbol resolution from ready
materialization and tracks resource ownership. The applicable principle is that
knowing an identity does not establish execution readiness. VJ retains its
serialized source transaction rather than introducing ORC or a second lifecycle.

This core boundary supports backend resource continuity and makes preparation
failures attributable to one owner. It adds no public VJ feature or stdlib API.
Tests must reject foreign graph/owner, invalid node/field/type, preserve accepted
state on withdrawal, and prove allocation rejection before commit plus stable
layout reuse afterward. Full host resource admission remains subsequent work;
this binding gate alone does not prove ordinary product integration or performance.

The targeted aggregate publication suite, typed product library rebuild and normal
frontend suite passed for this boundary; see [qualification evidence](../plan/evidence/cpp-prepared-host-record-20261005T100005/README.md).
The prepared binding is a prerequisite, not complete resource admission.

## Synchronous filesystem admission plan — 2026-10-05

The session pins its original entry source path. First filesystem admission stages
captured directory paths without issuing an operation. FileMetadata authentication
uses the compiler's standard-module resolver, then requires the exact declaration
to belong to the admitted source graph. Its captured origin must match that
canonical declaration; shape matching alone never supplies host authority.

The source submission passes one authenticated nominal map to CFG lowering and
signature/schema checks. Metadata binding consumes the exact provisional layout
lease. Existing filesystem paths survive later revisions; late metadata admission
stages only a binding and publishes it without allocation. Withdrawal releases
candidate state, never writes files, and preserves accepted paths/layouts. Calls
remain blocked while preparation is active. Async filesystem service integration
is separate and remains explicitly rejected until its scheduler owner is present.

Validation must exercise public std.fs calls through source sessions, withdrawal
before writes, late metadata publication, retained aliases and stable entry paths.
This reuses the existing native filesystem owner and keeps resource behavior in
Runtime/stdlib, supporting backend and automation tasks without new language API.

## Synchronous filesystem qualified scope — 2026-10-05

The implementation pins the entry path at session creation, stages filesystem
paths and late metadata bindings, authenticates exact checked standard declaration
origins, and passes the host nominal map to CFG lowering. The normal frontend and
five full selected-library suites passed. Each product runner was rebuilt; all
17,967 source/build/vendor and 44 Rust/Cargo pins stayed stable. The discriminating
nested-CWD regression, no-effects-before-execution checks and later metadata/alias
reuse passed on macOS. See [final evidence](../plan/evidence/cpp-session-filesystem-admission-v6-20261005/README.md).

This establishes synchronous filesystem admission only. Async resource services,
ordinary product routing, Windows filesystem implementation and equivalent Node
application performance remain unqualified. No performance gain is inferred.

## Async filesystem service transaction — 2026-10-05

The selected product remains one native program loop per owner thread. uWebSockets
uses an implicit thread-local loop; libuv's run contract is non-reentrant. Sharing
that loop across independent program drivers would also share listener liveness
and therefore requires a separate embedding design. This change does not claim
same-thread multi-program async support.

A host lease records the canonical boolean completion identity from its exact
prepared type graph. After the candidate code/scheduler exists, preparation may
construct an idle worker service and loop privately. It starts no source Task and
performs no filesystem operation. Commit moves these stable-address owners without
allocation; later revisions reuse them. Withdrawal joins candidate workers before
retiring their loop or scheduler. Source-session destruction joins accepted workers
and settles shutdown failures before destroying the scheduler and ValueStore.

The session driver pumps its exact scheduler, drives native completion events and
propagates native/source/service failures. Submission preparation is rejected while
that driver is active. Worker jobs retain detached native inputs; only the owner
thread publishes typed Task completion. No polling loop or prepared benchmark lane
is introduced. This is Runtime ownership for backend/automation resource tasks,
using the existing filesystem worker/service implementation and no public VJ API
change. Correctness gates cover first admission/withdrawal, actual awaits, later
service reuse, native failure propagation and session teardown. Node performance
remains unqualified.

Sources: [libuv loop API](https://docs.libuv.org/en/v1.x/loop.html),
[libuv worker scheduling](https://docs.libuv.org/en/v1.x/threadpool.html), and the
pinned local uWebSockets Loop.h implementation. libuv's lazy worker initialization
supports preparing idle workers; VJ retains its own serialized publication rules.

## Async filesystem qualified scope — 2026-10-05

Idle service preparation, owner publication, source-session scheduler/native drive
and service-before-scheduler teardown are implemented. The normal frontend and
five full selected-library suites passed with actual async filesystem operations,
withdrawal, later reuse, failure propagation and loop reacquisition after teardown.
All 17,967 source/build/vendor pins and 44 Rust/Cargo pins stayed stable. See
[final evidence](../plan/evidence/cpp-session-async-filesystem-admission-v1-20261005/README.md).

This qualifies the existing per-thread single-program loop contract on macOS.
Same-thread multi-program async embedding, Windows filesystem, remaining resource
services, ordinary product routing and equivalent Node performance remain open.

## Typed JSON session binding plan — 2026-10-05

JsonValue's recursive Object payload requires the compiler-authenticated JsonField
anchor in addition to the directly visible JsonValue signature type. Declare that
hidden nominal dependency in the two typed JSON host contracts, using the same
required_nominals mechanism as other aggregate host schemas. Generic source
admission then resolves/captures/authenticates both declarations without JSON-
specific traversal rules or recursive alias expansion.

The JSON binder shares its existing enum/record/payload validation between ordinary
compilation layouts and exact session layout leases. A candidate codec retains only
arena/layout identities, tags and field positions. It performs no parse/stringify
or value allocation during preparation. Commit publishes it without allocation;
withdrawal leaves the accepted codec and layouts intact. Later revisions must reuse
compatible published identities. Runtime uses the existing yyjson parser and checked
ValueStore encoder. Erased dynamic JSON hosts remain outside this typed boundary.

Validation covers public typed parse/stringify/isValid, recursive arrays/objects,
invalid-input behavior, withdrawal and later aliases/value reuse. This is Runtime
admission for ordinary backend JSON workloads, with no standard-library API change
or application performance claim.

## Typed JSON qualified scope — 2026-10-05

The explicit JsonField dependency and prepared codec binding are implemented.
Normal plus five complete selected-library frontend suites passed, including
recursive roundtrip, withdrawn layout state, global value reuse and unchanged
invalid-input behavior. All 17,967 source/build/vendor and 44 Rust/Cargo pins
remained stable. See [final evidence](../plan/evidence/cpp-session-json-admission-v1-20261005/README.md).

Database completion binding currently mutates its accepted table through bind().
Its source-session integration must stage additions and publish them after layout
commit without restarting accepted pools/workers. SqlValueCodec also needs the
exact provisional layout boundary. These are next owning design boundaries;
ordinary routing and equivalent Node application performance remain unqualified.

## Database binding publication plan — 2026-10-05

DatabaseTaskService owns a fixed twelve-operation completion table. Preparation
will stage additions, not clone that accepted table or restart native pools. It
requires idle owner-thread admission and rejects conflicting accepted identities,
conflicting candidate entries and unsupported completion/layout combinations.
Submission is blocked while a binding lease is active. Withdrawal discards only
candidate entries; commit copies fixed metadata without allocation. Existing bind
APIs use this same publication implementation rather than separate mutation rules.

SqlValueCodec shares its schema validator between compilation layouts and an exact
prepared session lease. Compatible codec extensions preserve variant/parameter
layout, owner and tags while allowing a previously absent row-result layout to be
introduced. A capture lacking a previously known result layout cannot erase it.
The codec contains scalar metadata only. Publication may merge that bounded
metadata; it does not copy accepted resources or perform database I/O.

Regression gates cover candidate rejection/withdrawal/publication and retained
native database operations, plus provisional codec layout authority and compatible
result-layout extension. This is the Runtime boundary needed for backend database
sessions and diagnosable rollback; source-session wiring and ordinary product
performance remain subsequent gates. Rust remains unchanged.

## Database publication boundary qualified — 2026-10-05

Prepared database completion additions and SQL codec layout/extension validation
are implemented. All five selected builds passed both full owning test suites,
including original real database operations and new withdrawal/publication checks.
All 17,967 source/build/vendor and 44 Rust/Cargo pins remained stable. See
[final evidence](../plan/evidence/cpp-database-binding-five-v1-20261005/README.md).

Source-session std.db still needs to derive canonical completion identities and
provisional database/transaction/row layouts, stage these leases around its stable
service owner, publish after source/layout commit, and qualify actual source tasks.
This boundary gate alone does not establish product switching or performance.

## Database source-session admission plan — 2026-10-05

Capture canonical completion identities from the authenticated Task result edge.
Database/Transaction completions bind their exact provisional token record layout;
statement hosts bind the authenticated SqlValue parameter codec and query result
layout. Standard nominal validation and CFG host types remain the existing source
boundary. Host result ABI words remain distinct from completion type identities.

Service preparation constructs an idle owner only on first use, sharing the
session's native loop with other accepted services. It creates no connection or
source Task. A binding lease targets either that private service or the existing
accepted service. Commit first moves stable owners, then publishes completion
bindings after type/layout/source commit. Withdrawal destroys the binding lease
before a candidate service and joins workers before loop/scheduler destruction.
Native failure reaches the session driver. Database service teardown precedes
scheduler teardown; explicit source close operations retain their existing error
contract. No accepted pool or worker is restarted for a later submission.

The source regression must cover no database creation on preparation/withdrawal,
actual open/execute/query, later connection and codec reuse, transactions, nullable
failure and close. Full ordinary routing/application performance remain separate.

## Canonical module identity across submissions — proposed repair

Database query admission exposed two distinct `Database` declaration owners for
the same accepted standard module. The candidate created a fresh loader and
checked that module again. Symbol-name reuse alone cannot preserve nominal
identity. No type-ID coercion or ABI relaxation is permitted.

The [Go source importer](https://go.dev/src/go/internal/srcimporter/srcimporter.go)
retains a map of completed package objects and returns the existing object on
reimport. VJ will retain fully checked module owners in a read-view snapshot and
index those borrowed objects in the candidate loader without modifying their
paths, declarations, arenas, or semantic tables. Candidate-only modules remain
independently owned. A snapshot pins the accepted source generations and excludes
future publication. One canonical path with conflicting owners must fail rather
than merge nominal types by spelling. Retirement destroys only candidate-owned
objects; the snapshot outlives the candidate loader. This is session identity
reuse, not an on-disk startup cache or a performance result.

Acceptance requires exact module/declaration pointer reuse, a frozen frontier,
retention after index retirement, independent loader destruction, and real
open/execute/query/transaction/close calls across source revisions under all five
C++ selections. Placement is compiler admission core: backend and automation
sessions require stable capability identities; diagnostics remain at the owning
module boundary. Rust remains unchanged.

## Database source integration and canonical module reuse — qualified

Source-session admission now derives SQL codec and all required completion
bindings from authenticated checked signatures and provisional layout leases.
It stages an idle database service or extends the accepted service metadata;
publication does not perform database operations or replace the retained pool.
Workers retire before loop, scheduler and value storage.

The Database identity mismatch was repaired at module ownership. Read views pin
a publication-frontier snapshot of complete module objects and their source
generations. A candidate indexes those borrowed owners without renormalizing
paths or transferring destruction ownership. New modules remain candidate-owned.
Exact declaration identity is preserved, and same-path conflicting objects fail
borrowing. No nominal-name merging or checked-argument exemptions were added.

The normal frontend suite plus all five build-selected complete frontend suites
passed real file-backed SQLite open/execute/query/transaction/queryOrNull/close
across revisions. Exact module/analyzer pointer reuse, frozen frontier, retained
source lifetime, withdrawal and no-precommit-effect checks also passed. 17,967
source/build/vendor pins and 44 Rust/Cargo pins remained stable. Both acquisition
groups were independently retired. See [qualification evidence](../plan/evidence/cpp-session-database-admission-v6-20261005/README.md).

The snapshot currently retains accepted source generations and copies declaration
identity metadata. No startup or sustained performance benefit is claimed;
session metadata scaling remains subject to representative workload measurement.
Remaining native services and ordinary product routing are still required before
equivalent five-strategy application comparison. Rust remains unchanged.

## Bcrypt source admission — proposed integration

The ordinary immutable runner already owns bounded bcrypt workers, but source
session admission rejects the same authenticated host. Reuse BcryptTaskService
with the source session's exact scheduler, ValueStore, native loop and canonical
boolean completion identity. Preparation registers an idle private service; it
performs no hashing and starts no workers until an executed call is submitted.
Withdrawal retires only the candidate service. Commit moves the prepared owner
before publishing its host binding without allocation or hashing.

The service retains accepted bindings across revisions and shares the loop with
filesystem/database services. Worker completions settle Tasks only on the owner
thread. Retirement stops workers and rejects unfinished tasks before releasing
the loop, scheduler and values. Native failures propagate through the same drive
status boundary. Existing password/hash validation, bounded queue, resource limit
and zeroization remain owned by the shared provider.

This is Runtime admission for backend password verification and automation; no
new language feature or standard-library API is introduced. Acceptance covers
withdrawal, real correct/wrong/malformed verification, retained Task use, later
reimport, shared filesystem completion, and retirement/fresh-loop acquisition
under the normal frontend suite and all five selected C++ builds. No startup or
request performance claim follows from these correctness gates. Rust is unchanged.

## Bcrypt source-session owner — implemented and qualified

The source host catalogue now owns the existing BcryptTaskService. Preparation
stages an idle service on the candidate scheduler and shared native loop; commit
moves it before publishing bindings. Later revisions verify the canonical bool
completion identity and retain the same service. Drive propagates service failure,
and explicit retirement joins workers before destroying loop/scheduler/values.
The normal frontend dependency owner supplies bcrypt and libsodium headers.

The normal frontend suite plus five complete suites against build-checked
selected libraries passed abandoned preparation, correct/wrong/malformed inputs,
retained Task reuse, late reimport and filesystem completion on the shared loop.
Following resource fixtures confirm fresh loop acquisition after retirement.
Read-only ownership review found no critical issue. All 17,967 source/build/vendor
and 44 Rust/Cargo pins stayed stable; both acquisition groups independently
retired. See [qualified evidence](../plan/evidence/cpp-session-bcrypt-admission-v1-20261005/README.md)
and [the retained red acquisition](../plan/evidence/cpp-session-bcrypt-admission-red-20261005/README.md).

HTTP protocol/routing/limit bindings and listener lifecycle remain required for
the complete product session. The ordinary frontend switch and equivalent
five-selection application measurements remain open. No performance gain is
claimed from this correctness gate. Rust remains unchanged.

## HTTP route and rate-limit admission — proposed integration

Before listener admission, reuse HttpRouteIndexValues and HttpRateLimitValues
with the exact provisional session layout lease. Shared CheckedHostRecordBinding
validation remains authoritative. Compiler-derived nominal anchors authenticate
the schema; matching field names alone never grant a native route capability.
Preparation allocates only binding metadata. Route compilation and limiter
bucket mutation occur only during executed host calls.

The session owns immutable route resources in ValueStore and one fixed-window
HttpRateLimitStore, preserving bucket state across source revisions. Scratch
buffers remain owner-thread and cannot survive a suspend or callback. Publication
moves prepared binders without allocation; withdrawal leaves accepted layouts,
host bindings, routes and bucket state intact. Wrong heap/layout identities are
rejected at existing shared boundaries. This belongs in Runtime admission for
backend dispatch and middleware, introduces no language API, and keeps native
algorithms shared with the ordinary product.

Acceptance covers actual route capability creation/use across revisions, limit
state continuity, withdrawal and independent sessions under normal plus all five
C++ frontend suites. These host ownership fixtures are not HTTP listener or
equivalent application performance evidence. Rust remains unchanged.

### Rate-limit result failure atomicity — repair design

Review found that the shared host consumed a quota before allocating its decision
record. A failed result allocation could consume quota while returning failure.
The store now prepares a move-only stack lease. New bucket/deadline nodes are
allocated privately, and existing live buckets are borrowed under an exclusive
serialized preparation flag. Expired buckets and the clock frontier remain
unchanged until commit. The host allocates its complete VJ result before the
allocation-free node transfer/count update. Withdrawal releases the lease without
mutation. Product consume/consume_at and source admission share this mechanism;
no alternate algorithm or test-only runtime path is added.

Acceptance includes one-shot scalar-new failures throughout both new/existing
bucket host operations, verifying failed calls preserve count for the retry,
and expired-bucket preparation withdrawal preserving the prior clock frontier.
This is failure atomicity evidence, not an application performance conclusion.

## Native route and rate-limit source admission — qualified

The source catalogue prepares both binders against its exact provisional layout
lease and authenticated compiler nominals, verifies stable accepted layouts,
and publishes them without allocating native route resources or consuming quota.
Execution calls the shared native implementations. Route capabilities live in
ValueStore; the serialized catalogue owns scratch and persistent limiter state.

The shared limiter's failure atomicity repair passed new/existing bucket
scalar-new failure iteration, retry-quota checks, expired preparation withdrawal
and overlapping-consume rejection. The normal complete frontend suite, five
complete selected frontend suites and ten selected limiter test executions passed.
Source fixtures verify retained native capability matching, no-match results,
quota continuity across revisions and independent sessions. Read-only source
review found no remaining critical issue. All 17,967 source/build/vendor and
44 Rust/Cargo pins stayed stable; the guarded group independently retired.

See [final qualification](../plan/evidence/cpp-session-http-resources-atomic-v3-20261005/README.md).
These fixtures do not qualify public listener/router middleware composition or
whole application performance. Remaining work is HTTP protocol and handler
bindings, listener lifecycle, ordinary frontend routing and the equivalent
five-selection application comparison. Rust remains unchanged.

## HTTP protocol metadata admission — design

Request, response and listener config binders must support the exact provisional
source-session layout lease before listener publication. Keep one nested-schema
validator for both immutable product layouts and prepared session layouts. The
record binder validates field kinds and provenance; shared protocol validation
checks Header/MultipartPart declarations, nullable text and nested array element
identities. Layout lookup differs by owner, while schema rules remain shared.

Prepared binders retain only numeric metadata and the ValueStore arena identity.
They do not open sockets or grant authority to allocate values before layout
commit. Withdrawal preserves heap/type catalogues. Foreign owner/graph leases
fail. After publication, the same codecs construct decoded requests, read checked
responses and validate listener config. Runtime protocol remains shared; no new
standard-library API is introduced. Placement is native Runtime admission for
backend request handling, with diagnostics at the schema/owner boundary.

Acceptance requires exact provisional lease checks, withdrawal, precommit value
rejection, nested schema negatives, binary/text preservation, and parity with the
existing committed binders across all five C++ builds. Listener lifecycle and
ordinary frontend routing remain separate required gates. Rust stays unchanged.

### Next listener-owner boundary — design investigation

Source-session scheduler pumping must hand completed HTTP handler results to
HttpRequestDispatch as well as advance Tasks. The existing HttpService pump
already owns response draining and graceful service completion. A new session
callback must integrate that owner instead of independently running the scheduler
and forgetting response delivery. Initial drive, async filesystem/database/bcrypt
completion, transport callbacks, shutdown and final root-result observation must
agree on one drive/status contract. The listener service can be staged idle with
prepared protocol metadata, canonical Handler signature and void completion ID;
no socket or external Task is created until executed serve. Candidate teardown
must precede loop/scheduler/heap destruction.

This investigation is not an implemented listener switch. Select the exact drive
interface after tracing service start/drain callbacks and process-shutdown owner;
then qualify real requests, async handler settlement, drain/cleanup and failed
listener startup through the ordinary session before retiring the old runner.

## Prepared HTTP protocol bindings — implemented and qualified

Request and response binding now share one nested-schema validator between
committed product layouts and the exact prepared session graph/layout lease.
Server config preparation uses the same checked host record validation. Bindings
retain only metadata and arena identity, and publication does not construct
request values or open a listener. ValueStore rejects construction before layout
commit. The caller must still authenticate compiler-owned nominal anchors.

The normal complete frontend suite, five complete selected frontend suites,
and 20 selected HTTP protocol test executions passed. Prepared fixtures cover
foreign graph/owner, invalid nodes, withdrawal, precommit construction rejection,
postcommit binary/text/header preservation and listener config reading. Synthetic
fixture identities test the lease boundary; they are not source-origin evidence.
Existing committed binder tests also pass through the shared validators.
17,968 source/build/vendor pins and all 44 Rust/Cargo pins stayed stable;
the guarded acquisition group independently retired. Source review found no
critical issue. See [qualified protocol evidence](../plan/evidence/cpp-http-protocol-prepared-v1-20261005/README.md).

Source-session HttpServe publication, listener lifecycle and unified response/Task
drive are not implemented by this binder gate. Ordinary frontend routing and
equivalent five-selection application measurements remain required. Rust remains
unchanged.

## Source-session listener publication and drive — implementation contract

Stage one idle HttpService with prepared config/request/response metadata, the
canonical Handler signature and void completion identity. Stage no socket or
external Task. Move the service before publishing HttpServe. Failed preparation
or withdrawal retires private metadata/service before the private loop. Retire
accepted listener callbacks before workers, loop, scheduler and ValueStore.

The shared HttpService pump will optionally return its observed root status/value
to the enclosing execution owner. Source-session pumping uses that same response
drain rather than a separate scheduler-only driver once a listener has started.
After native-loop exit, observe the final root state so resumed cleanup is visible.
On scheduler or service failure, close the listener and preserve the first error.
Transport callbacks keep their current shared response pump.

Standalone execution explicitly opts into the existing ProcessShutdown owner
while embedded execution installs no process signal handlers. A requested signal
begins shared HttpService drain, allowing responses and resumed async source
cleanup to finish. The process shutdown owner is run-scoped and retires before
the loop. Windows standalone signal shutdown remains an existing unsupported
boundary; this integration must not claim platform parity.

Acceptance uses checked public std.http source, an actual TCP request including
a NUL body, an async filesystem await inside the handler, SIGTERM drain and async
post-serve cleanup, abandoned preparation and an occupied-port failure. A child
process isolates real signal policy; no test-only transport or execution route
is installed. Normal plus all five selected frontend suites must pass. Ordinary
CLI/REPL/debug routing and equivalent application performance remain separate
required gates. This is backend Runtime admission, with no standard-library API
expansion and no Rust change.

## Source-session listener — implemented and qualified

HttpServe admission now stages HttpService from exact prepared protocol binders
and canonical Handler/void identities, and publishes it before host activation.
Preparation/commit do not open a socket or create a service Task. Source drive
uses the shared response pump and observes its root status/value, closes the
listener on failure, and observes final root state after native-loop exit.
Standalone process policy installs run-scoped graceful shutdown; Embedded does
not install process signals. HTTP is retired before other asynchronous owners.

The normal and five complete selected frontend suites passed real public-source
HTTP requests with async handlers, exact NUL-body/201/header checks, SIGTERM
drain, async cleanup returning 42 and occupied-port failure preserving output.
20 selected protocol and 25 existing shared lifecycle test executions also
passed, including slow/async drain and destruction while open. Exact source,
selected library and process retirement evidence is retained in [the final
acquisition](../plan/evidence/cpp-session-http-listener-v2-20261005/README.md).
Rust remains unchanged.

This does not complete the ordinary CLI/REPL/debug switch, public router/middleware
application acceptance, Windows signal support, concurrent embedded loops or
listener restart semantics. Next, route ordinary product frontends through this
qualified owner, establish representative application equivalence and acquire
fresh five-selection startup/runtime/resource measurements against Node.

## Ordinary frontend migration audit — 2026-10-05

At this pre-cutover audit, the ordinary cold source branch in src/main.cpp published an immutable
CheckedSourceProgram, destroys compiler storage, and invokes VjCppProductSession.
Build/artifact routes use the same immutable transport owner. REPL/debug still
had separate legacy compiler/VM owners; none was routed through CheckedSourceSession.
This is source evidence, not a completed switch.

A direct switch would lose product SQLite profile selection and explicit close
failure reporting. Source sessions currently construct DatabaseTaskService with
its default storage config and expose only destructor retirement. First forward
one immutable validated SqliteStorageConfig per source session into the shared
service; verify all three file-backed journal policies using the connection-owned
effective storage snapshot after real public std.db operations. Public PRAGMA
queries are correctly rejected by the database authorizer and are not an
acceptance observation channel. Then establish explicit idempotent close, pending-preparation rejection,
shutdown-error observation and managed resource retirement order. Only after
those contracts pass should frontend ownership move.

Cold source must transfer the already checked compiler generation or use the
new compiler owner from initial parsing. Rechecking accumulated text or retaining
borrowed arenas after the old caller frees them is rejected. Artifact bootstrap
needs the same runtime owner with a sealed immutable declaration domain; do not
merge nominal identities by names/paths. REPL needs syntax-based submission
construction and accepted declaration continuity, while debugger controls must
operate on that same owner. These migration boundaries remain required, with
no permanent duplicate selector, Rust edit or premature performance claim.

## C++ source-session storage and close gate — 2026-10-05

Evidence: `docs/plan/evidence/cpp-source-product-storage-v4-20261005/`.
The ordinary frontend suite and five real C++ strategy frontend suites pass with
stable source; 20 protocol test executions pass. All 44 pinned Rust/Cargo inputs
are unchanged. Source sessions now forward validated immutable SQLite configuration
and expose idempotent owner-thread close with preparation rejection and retained
shutdown diagnostics. All three file-backed storage profiles are observed after
real std.db work. Injected WAL checkpoint failure and committed-revision destruction
after close pass. Database binding leases retire at commit before their service can
be closed. Failed and interrupted acquisitions remain archived separately.

Disposition: these contracts belong to the core execution owner because backend
and automation callers require configured durability and observable resource
retirement. A single explicit close boundary simplifies agent verification and
repair; it adds no public VJ feature or alternate execution path. Ordinary CLI,
artifact, REPL and debug migration remains incomplete. The next owner work is
transfer of the already checked cold-source generation into the source session,
followed by frontend convergence and equivalent workload measurement. Current
startup, throughput, p95, CPU and memory ratios to Node remain unknown.

## Ordinary C++ cold-source owner cutover — 2026-10-05

Evidence: `docs/plan/evidence/cpp-cold-source-owner-v4-20261005/`.
The selected ordinary source branch now transfers its already checked generation
into CheckedSourceSession, retaining the original source, analyzer, arena-owned
type context and owned module loader. Parser retirement precedes transfer; failed
transfer leaves caller ownership intact. No reparse or copied AST span is used.
The source wrapper validates outputs before consuming handles, forwards SQLite
configuration, explicitly observes close, retains both failure diagnostics and
publishes outputs only after successful execution and close.

The full frontend suite, actual tiered-JIT CLI build and six ordinary vj run cases
pass. Cases cover valid source execution, uncalled semantic error rejection before
user effects, three storage profiles, HTTP binary body/header/status, signal drain
and async cleanup. Startup traces confirm the new ordinary source owner/session
phases. All five selected strategy frontend suites and 20 protocol test executions
pass with 17,968 pinned source inputs stable; 44 Rust/Cargo inputs remain unchanged.
All three acquisition groups are independently observed retired.

Disposition: generation ownership belongs to the compiler/execution boundary.
Keeping one explicit owner supports backend/automation correctness and makes
lifetime validation and agent repair clearer, at the cost of retaining checked
frontend storage for the session. The incremental migration adds no VJ feature
or alternate source selector. Artifact, REPL, debugger, other-strategy CLI and
release/default-owner gates remain incomplete. Their owners must converge before
complete product cutover. Representative equivalent Node comparisons must be
reacquired for this source; startup, throughput, p95, CPU and RSS ratios are unknown.

## Five actual C++ cold-source products — 2026-10-05

Evidence: `docs/plan/evidence/cpp-cold-source-four-products-v1-20261005/` and
its reverified same-generation tiered-JIT acquisition. Four additional real
build-selected CLI products compile and pass six ordinary vj run checks each.
With tiered JIT, all five products pass 30 correctness/integration checks. Their
binary hashes are distinct; exact build commands, banners, source-session traces,
responses/semantic-effect checks, storage selection and shutdown outcomes are
retained. Independent retained-record verification covers HTTP backend/phase
assertions omitted from the original HTTP script. All 17,968 source pins match
across the two acquisitions; 44 Rust/Cargo inputs remain unchanged. The new
acquisition group is independently observed retired.

This qualifies public cold-source entry correctness on the recorded macOS host,
not representative workload coverage or performance. Instrumented small fixtures
are not Node benchmarks. Current startup/throughput/p95/CPU/RSS ratios are unknown.
Artifact, REPL, debugger, release and default-owner acceptance remain pending.
The next implementation boundary is the shared execution owner described in
[the convergence proposal](../design/vj-cpp-execution-owner-convergence-2026-10-05.md).
The proposal compares mature ownership/identity mechanisms but has not replaced
the duplicate artifact ProductRuntime.

## C++ execution-owner extraction — 2026-10-05

Evidence: `docs/plan/evidence/cpp-execution-owner-extraction-v5-20261005/`.
Source frontend declarations/slots now compose an ExecutionSession that owns heap,
type/layout catalogues, Task arena, host services, scheduler, strategy and close.
Runtime handle/context storage cannot be copied or moved. Destruction rejects
foreign-thread/non-idle ownership before retiring referenced state. Mutable raw
state is private; Task-handle query rejects a foreign thread before publication
reads. Static interface checks and real pending-lease/committed-handle fixtures
verify these boundaries. No production test flag, fallback or alternate runtime
was introduced by the unit inspection friend.

The full frontend suite, five strategy frontend suites, 20 protocol tests, actual
tiered-JIT CLI build and six ordinary CLI cases pass with stable source and 44
unchanged Rust/Cargo inputs. Three acquisition groups are independently retired.
Other four actual CLI products are not refreshed for this new generation. No
startup or throughput benefit is claimed from ownership extraction; Node ratios
remain unknown. Next: shared executable-generation admission for source/artifact,
then replacement of duplicate artifact ProductRuntime and REPL/debug convergence.
The artifact owner has not yet been replaced. This core boundary improves backend
and automation resource correctness and makes agent verification/repair clearer;
its cost is an explicit execution-owner composition and tighter internal API.

## Shared runtime bootstrap factory — 2026-10-05

Evidence: `docs/plan/evidence/cpp-shared-bootstrap-v1-20261005/`.
ExecutionSession now owns program/context/strategy/scheduler/service bootstrap
creation. Source preparation takes that single owner and delegates runtime
construction. One prepared bootstrap jointly owns its host-service lease and
runtime, withdrawing services before scheduler on all failures. Exact-owner,
thread/open-state and complete metadata checks precede creation. Publication
remains source slots, layouts, host metadata, then noexcept runtime transfer.

The full frontend suite, five selected strategy frontend executions, 20 protocol
test executions, actual tiered-JIT CLI build and six ordinary CLI cases pass.
All pinned source inputs are stable and 44 Rust/Cargo inputs remain unchanged;
all three acquisition groups are independently observed retired. This core
factory removes repeated construction/rollback responsibility from the source
frontend and provides the next artifact admission boundary. It does not yet
replace artifact ProductRuntime or qualify other-strategy CLI builds for this
new source generation. The transaction token costs one small allocation; no
performance gain is claimed. Current Node startup/throughput/p95/CPU/RSS ratios
remain unknown. Next: scoped artifact identity and explicit type/layout operand
binding, then removal of the duplicate artifact runtime.
