# Incremental frontend and product session ownership

Status: implementation blueprint based on the current-source audit. This is not
an implemented session, runtime acceptance or a performance result. It refines
the persistent-session decision; it does not create a new historical task queue.

## Confirmed blockers

[Audited source identities](../plan/evidence/cpp-incremental-frontend-owner-audit-2026-10-04/audit.json)
retain nine source files with hashes and copied bytes.

`CheckedSourceProgram` currently assigns function indices from zero after fresh
discovery, ordering and executable-closure selection. Global indices similarly
come from a new map. It constructs a fresh value owner, captured type graph,
aggregate bindings and bound literal roots. `CheckedTypeGraph::identity` returns
its local representative plus one. Two separately lowered submissions therefore
cannot share these IDs by concatenating their ABI tables. Offsetting function IDs
alone leaves type, nominal layout, literal, closure and host identities unresolved.

`symbol_table_clone_for_worker` is a worker snapshot utility, not a successful
submission transaction. It shares type, declaration and related pointers. Several
allocation failures cause an early return, skipped scope or shortened overload
chain without a propagated failure. Even a complete symbol copy does not isolate
mutations to shared type payloads or preserve every binding property. Do not use
this helper as the candidate's rollback boundary.

The program and scheduler append APIs exercise runtime function growth only.
They do not jointly publish globals, frontend declarations, types, layouts,
literal roots and host bindings. A rejected publication must not leave some of
those visible. Existing exact state-layout matching must not be weakened to a
scalar-prefix comparison to bypass this missing contract.

## Mature mechanism and selected boundary

Clang's
[incremental parser](https://github.com/llvm/llvm-project/blob/main/clang/lib/Interpreter/IncrementalParser.cpp)
creates partial translation units and cleans failed declarations from lookup and
redeclaration chains. The lesson for VJ is explicit candidate ownership and complete
withdrawal, including indirect references. VJ will use private candidates with
frozen accepted declarations, avoiding dependence on undoing mutations to accepted
semantic objects. Clang's C++ declaration/redefinition policy is not adopted.

One `CheckedFrontendSession` owns accepted source buffers, AST arenas, declaration
identities, semantic type owners and authenticated import units. Each submission
has a private candidate arena, symbol overlay, diagnostics and dependency records.
Lookup checks that overlay then the accepted binding index. Accepted declarations
and type objects are immutable. Mutation-based type inference belongs to the
candidate; references to accepted types must not solve or rewrite those objects.
All transitive static imports and uncalled candidate bodies are checked before
publication or effects. Failed candidates retain diagnostics and are otherwise
released. Imports already accepted by the same authenticated identity are shared;
changed dependency content requires new admission, never implicit reuse.

The overlay rejects source redefinition of accepted names under the selected
session policy. Normal assignment to mutable accepted globals remains executable
code. Compiler-provided bindings follow existing source provenance rules. New
module exports and overload members require explicit candidate ownership rather
than editing an accepted chain.

## Identity domains

| Identity | Owner and publication rule |
|---|---|
| Source declaration | Session-issued immutable ID; aliases resolve to one retained definition; source locations do not determine later numbering |
| Executable function | Append-only runtime index assigned once when a checked definition becomes executable; already checked cold definitions can be materialized on later admission |
| Global | Append-only slot tied to retained declaration; initializer scheduled once after successful publication |
| Checked type | Session type catalogue identity, separate from capture-local node or partition representative |
| Nominal type | Retained declaration identity, including generic arguments; equal names or layouts do not establish equality |
| Aggregate layout | One value-owner layout catalogue; private descriptors reserve recursive IDs before commit |
| Literal | Compilation-owned bytes plus execution roots in the same value owner; old tables and roots stay valid |
| Task/closure/code | Existing session arenas and pinned code owners; no cross-program ID translation |

Type catalogue admission must explicitly translate every candidate node, edge,
callable signature, host signature and aggregate callable field. New structural
types may be equivalent to accepted types; recursive equality must be established
by graph comparison, not names or hash equality. Hashes can select comparison
candidates but cannot prove equality. Accepted IDs never change after later
partition refinement. Choose and review this interner before implementing the
frontend overlay; do not encode fresh local representatives directly in ABI fields.
The current `SessionTypeCatalogue` assigns immutable session IDs and translates
all stored edges before publication. Dependency-ordered exact child-ID keys
handle acyclic structural types; recursive components use exact iterative graph
comparison. Tokens identify session declarations; ordered arguments and enum alternative
ordinals select immutable instances. Recursive bucket comparisons may remain
superlinear. Checked source token authentication is qualified below; ordinary
compiler wiring remains incomplete.
[Current component results](vj-cpp-session-type-scc-index-results-2026-10-04.md).

## Atomic publication

Use a serialized `PreparedSubmission` owned by the session:

1. Parse and check privately; authenticate dependencies and retain accepted owners.
2. Assign private declaration/type/function/global/literal identities against the
   exact current revision. Lower only newly executable bodies and initializers.
3. Prepare aggregate descriptors, bound literals and roots, host bindings, global
   storage, typed function tables, selected strategy code and scheduler entry.
4. Reserve all publication storage and validate lifetime/layout authority. Any
   failure abandons every candidate without publishing bindings or scheduling code.
5. Commit all catalogues and the new revision with allocation-free owner transfers;
   enqueue only the candidate initializer chain and entry.
6. Drive execution. Runtime failure reports completed effects and preserves them;
   it does not undo or rerun an already published submission.

The function catalogue now exposes `prepare_program_functions`, a serialized
owning staging lease with abandonment and allocation-free commit. Fresh component
tests pass for all five selected C++ builds;
[results](vj-cpp-function-preparation-results-2026-10-04.md).
`ProgramInstance::prepare_globals` now provides a second serialized lease,
reserving capacity without publishing slots or layout;
[results](vj-cpp-global-preparation-results-2026-10-04.md). Remaining catalogue
append APIs must expose preparation to this common owner before participating in
step 5. Candidate functions now retain their admission layout, while compiled subsets and
pending jobs retain their actual compilation layout. `prepare_program_revision`
authenticates the current instance and stages global and function/strategy leases
under one owner; publication does not run initializers. This runtime boundary is
implemented, with qualification recorded separately in the
[code revision results](vj-cpp-code-revision-publication-results-2026-10-04.md).
It does not yet prepare frontend, aggregate, literal, host or scheduler publication.
Calling several existing mutating append APIs in order is insufficient: a failure in a later operation would leave earlier publication
visible. `ProgramInstance` now records the exact layout objects committed to that
instance and exposes explicit code-layout authority while preserving strict current
`matches`. Old accepted code and mixed accepted root frames have fresh component
gates across all five strategies;
[results](vj-cpp-accepted-layout-authority-results-2026-10-04.md). Code revision publication now advances the program layout with retained per-code
bindings. Authenticated frontend declarations remain incomplete.
Unrelated, unadmitted, sibling and skipped revisions remain rejected. This authority belongs to the session,
not a global relaxed `ProgramInstance::matches` predicate.

## Product owner and migration

Extract retained compiler/runtime/service ownership from `vj_cpp_product_run`
into one selected C++ session. Ordinary one-shot execution creates that owner,
admits the application, drives it and retires it. REPL input admits another
candidate to that same owner. The CLI chooses the built strategy through existing
flags; no independent REPL backend selector or legacy VM fallback is added.

Host services retain the same value owner and checked metadata throughout their
lifetime. New required host bindings are prepared as part of publication.
Background work can be driven while waiting for input. Reset, EOF and interruption
cancel and drain tasks/services, join compilation jobs, then release executable
owners, globals, heap and frontend sources in dependency order. Debug transports
need checked source maps and pause/step hooks on this owner before legacy debug
execution can be retired.

Implement and qualify in this order: session type identity; frontend candidate
lookup and frozen ownership; coordinated runtime prepare/commit; retained product
session; public interactive routes; checked debug routes. Existing component
results remain useful gates but do not establish any of these product boundaries.

## Acceptance and measurement

Require independent tests for recursive/nominal/callable identity stability,
new-to-old and old-to-new references where semantically available, rejected
uncalled bodies and changed imports, candidate allocation failures and untouched
accepted state, exactly-once initialization, runtime failure recovery, managed
roots, pending compiler work, EOF/reset/interruption and complete resource release.
Run real products for every build flag. Verify ordinary file execution and
interactive source submissions; a hand-built CFG fixture cannot qualify frontend
admission. Then repeat the fixed equivalent Node application measurements and
record new absolute values, variability, ratios and exact product identities.

Expected effect: remove repeated accepted-source compilation and runtime/service
reconstruction from interactive work. Cold one-shot startup or service throughput
benefit is unknown until measured. This work must not be described as fixing the
historical service performance gap without new application evidence.

Backend/automation benefit: retained inspection and execution state with explicit
failure contracts. Agent benefit: one identity owner and observable commit versus
execution boundaries. Placement: frontend/runtime/product infrastructure, not
standard-library syntax or platform features. Complexity cost: a stable recursive
type interner, immutable semantic candidates and cross-owner publication. Rust
and standard-library redesign remain outside this task.


## 2026-10-05: canonical accepted reads in complete candidate checking

The selected C++ frontend now connects a borrowed `ReadOnlyDeclarations` interface
to const symbol lookup. Mutable lookup remains confined to candidate declarations.
`CheckedSourceOwner` retains its read view through graph, analyzer and arena
teardown. The view freezes an append-only index revision and pins only referenced
source owners; its index link is weak to avoid index/source ownership cycles.
Earlier declarations remain outside the candidate initialization list. Exact
external declaration-owner resolution is available to the checked graph.

Canonical completed types are borrowed from their accepted definition. Candidate
inference and recovery write through the candidate definition table. Interface
relation insertion validates actual target-Type arena ownership, including when
an alias spelling resolves to a foreign node; an identical existing relation is
read-only. Semantic admission reports rejected relation writes. This is not a
session-wide relation catalogue or general cross-generation extension support.

The cost is a per-view referenced-name map, source-owner pins and declaration-owner
metadata. A frontier does not copy accepted name history. The relation-write guard
scans arena blocks only when adding a new relation; no application timing benefit
is measured. All Type/AST payloads have not been made transitively immutable.
Namespace/import reuse, inference mutation and external declaration visibility
still need their applicable session integration gates.

This compiler boundary belongs in core: it supports persistent backend/automation
execution without replaying old initialization, gives agents explicit failed-cell
ownership to inspect, and adds no package or platform feature. Complexity is the
separation of accepted reads from candidate writes and the retained-owner graph.

[Authenticated five-strategy frontend gates](../plan/evidence/cpp-candidate-read-scope-v4-2026-10-05/README.md)
passed 375 symbol/semantic method executions and five complete frontend suites.
The complete candidate regression includes alias, nominal and generic references,
uncalled-body rejection, frozen revisions, owner retention and final release.
All 44 Rust/Cargo pins remain unchanged. These results do not qualify public REPL,
debugger or application performance. Executable-tail lowering must now consume
stable session declaration/function/global/type identities and join the existing
runtime publication transaction; concatenating capture-local indices is invalid.


## 2026-10-05: stable declaration identity publication

Status: implemented semantic identity boundary; five-strategy frontend gates passed. Runtime-tail and public product acceptance remain pending.

The current executable lowering starts its function/global maps at zero and its
reachable-definition validation rejects a prior-source function. A session tail
therefore requires stable semantic declaration identity before runtime slot
assignment. Declaration IDs are not function indices, global slots or captured
type-graph words; none may be substituted for another.

Extend the owning accepted-declaration transaction with nonzero, append-only
64-bit declaration IDs. The checked graph retains canonical declaration order
and exact defining-analyzer membership. Include struct and implementation method
declarations so their identity does not depend on namespace spelling. Each source
publication prepares only its own graph records and accepted-name records. It
reuses an existing ID only for the identical retained AST declaration pointer.
The source owner remains retained even when it exports no global name.

Preparation owns private ID/name/source map nodes; duplicate source/name rejection
or abandonment publishes none. Commit transfers those nodes and advances counts
without allocation or callbacks. IDs from an abandoned preparation may be reused;
accepted IDs never change. A source's immutable identity batch accompanies its
name references, enabling a frozen read view to resolve retained declaration IDs
after the central index closes without copying name history on each check.

Failure modes include missing canonical owner, exhausted ID range, duplicate
source admission and retained-lifetime cycles. The read view retains referenced
sources and immutable ID batches but links weakly to the central index. The
serialized frontend owns publication; foreign-thread preparation and lookup
remain rejected. Runtime-tail slots and type-catalogue nominal tokens must consume
these IDs through their separate typed boundaries; this stage alone cannot
execute a new cell against an old runtime.

Required gates: private preparation, rejection/abandonment, stable earlier IDs,
new nonzero IDs, method owner membership, no-name source retention, frozen views,
retention after index closure and owner release, plus the five existing complete
selected frontend suites. Current application performance remains unknown.


### Accepted identity evidence and remaining boundary

[Authenticated v6 acquisition](../plan/evidence/cpp-session-declaration-identities-v6-2026-10-05/README.md)
passes 380 symbol/semantic method executions and five complete frontend suites.
It includes struct and impl methods, duplicate-name rollback after ID staging,
frozen old/new IDs, alias-only transitive nominal identity after index closure,
foreign-session rejection and final source release. All 44 Rust/Cargo pins match.

Read views deduplicate referenced source batches and cache only queried IDs. A
shared declaration-session token survives state closure without owning the state,
so a new index cannot accidentally authenticate an old candidate through address
reuse. Source references may carry earlier IDs only through their retained,
frozen accepted-view chain. The token is not a serialized artifact identifier.

Empty-source checking exposed a false completion path: semantic analysis returned
before pass statuses and module/export seals were established. Removing that early
return makes the same pass driver and sealing path own empty and nonempty sources.
The checked graph's admission checks remain intact.

The complexity cost is permanent source-owner retention and two prepared ID maps
(one accepted index and one immutable per-source batch), plus queried read-view
entries. Declaration indexing covers current graph declarations and struct/impl
methods; it is not an arbitrary nested AST statement catalogue. Imported-unit
reuse still needs authenticated session ownership, and transitive Type/AST
immutability is not established. No application performance benefit is measured.

Next, executable lowering must consume a session-owned binding assignment for
function/global slots and translate captured type/nominal identities into the
existing session catalogue. A private declaration preparation must join that
runtime transaction before any new initializer or user-visible effect executes.
The current zero-based whole-program lowering cannot serve as an incremental
publication tail, and this ID index does not make it one.


## Session aggregate layout binding (2026-10-05)

Status: implemented candidate owner; five selected Release component builds
passed three gates each. This is not ordinary-product integration or performance
acceptance.

The standalone checked binder appends every captured aggregate descriptor and
adds the current store size to each local layout ID. Repeating a previously
accepted array or nominal record therefore produces a different runtime layout.
That behavior is valid for independent complete programs but cannot own a session
submission: existing values retain their original layout IDs.

`SessionAggregateLayouts` owns an append-only map from session type ID to the
actual layout ID in one retained `ValueStore`. It accepts only the issuing type
catalogue's live preparation for the exact captured graph. Raw caller-provided
numeric type maps are not an admission authority. The graph, type catalogue,
value owner and layout owner must outlive their preparation leases. Successful layout preparation consumes the type lease. Layout commit publishes
types first and then the prepared layouts, without a failure point or callback
between them. Abandoning the layout preparation abandons its type lease too. The
enclosing submission must still jointly publish code and frontend bindings; this
component does not provide that full product owner.

Preparation first assigns every recursive layout edge, reuses accepted entries,
and stages only descriptors for new session types. It translates nested layout
references and callable signature identities before runtime registration. No
accepted map is copied or renumbered. It reserves the value-store registration
and map nodes before publication. Abandonment releases both preparation leases
without publishing descriptors. Commit transfers reserved descriptors and map
nodes without allocations and is idempotent.

The new owner belongs to the runtime session boundary: it supports repeated
backend and automation submissions while preserving existing values and provides
one verifiable type-to-layout mapping for frontend agents. Its cost is a retained
map entry per aggregate session type and candidate graph/layout traversal; it is
not a new language feature. Nominal token authentication, frontend lowering with
these bindings, bootstrap integration and joint product publication remain
required. The standalone binder remains behavioral evidence until its product
owner is replaced and qualified.

Regression acquisition:
`../plan/evidence/cpp-session-aggregate-layouts-v2-2026-10-05/`.
The selected gates cover reordered captures, old-value layout retention, new
layout tails, foreign graph/session rejection, abandoned preparations, recursive
array edges, callable signature translation, scalar allocation-failure injection
and allocation-free commit. They do not establish frontend nominal authority,
public REPL/debug behavior, end-to-end submission atomicity or Node equivalence.


Review boundary: the type catalogue still exposes standalone type admission for
its existing consumers. The integrated submission must supply an uncommitted
type lease and must not publish it independently before layout preparation.
Failure preserves that caller-owned lease for abandonment; successful layout
preparation exclusively owns it. This closes stale type-to-layout ID reuse, but
only the future full submission owner can enforce atomic frontend/code/task
publication. A direct type-only commit is not full submission acceptance.


## Nominal session identity decision (2026-10-05)

Status: five selected Release component builds passed three gates each. Checked
source authority is qualified in the following section; ordinary product
integration remains incomplete.

Rust represents an ADT type as its definition plus generic arguments; fields are
retrieved through that definition rather than treated as structural identity.
[Official compiler guide](https://rustc-dev-guide.rust-lang.org/ty-module/generic-arguments.html).
Go's type checker likewise compares a named instance's origin and type arguments.
[Official predicates source](https://go.dev/src/cmd/compile/internal/types2/predicates.go).
These mechanisms separate declaration identity from instantiated schema. VJ's
selected adoption uses its session-issued semantic declaration ID, a synthetic
enum alternative ordinal when present, and ordered generic argument identities.
Equal names, source offsets or field shapes do not establish nominal equality.

The prior catalogue demanded a different opaque token for each instantiation.
That moved generic and enum identity policy into callers and could not directly
consume the retained frontend declaration IDs. Tokens now denote declarations.
The catalogue compares argument graphs iteratively, treating nested nominal nodes
as declaration/alternative/argument anchors without expanding their fields. After
all IDs are assigned, it validates every instantiated field and argument edge
against the immutable accepted schema. An incompatible field change is rejected,
not admitted as a second instance with the same identity.

Accepted nominal buckets are keyed by declaration and alternative. Preparation
stages new instances, reserves existing bucket tails and the record vector, and
commit transfers those nodes without allocation. It never copies accepted history.
Candidate abandonment publishes no instance. The cost is exact graph comparison
within a declaration/alternative bucket; large instance families may require a
reviewed canonical-argument index later. No startup or request-speed gain is
claimed from this identity correction.

This belongs to the compiler/runtime session contract, supporting generic data
and enum values in backend and automation submissions. One owner of instance
identity improves verification and avoids caller-specific numbering policies. The
frontend must still authenticate each declaration token against the exact
retained checked source owner and session domain before this API is used in the
ordinary product. Raw numeric tokens in component tests do not satisfy that gate.


## Checked source nominal authority (2026-10-05)

Status: implemented admission bridge; five selected flags passed complete
frontend suites plus symbol and semantic gates. Ordinary product compiler wiring
and full frontend/runtime publication remain incomplete.

`checked_session_nominal_declarations` accepts the retained declaration
preparation, the frontend's pinned session domain, a captured graph and its
borrowed source origins. It authenticates every nominal origin against that
preparation's exact checked source graph, requires the captured enum alternative
to match, and resolves the declaration through the staged/retained semantic ID
index. Graph-local declaration numbering must map bijectively to those session
IDs. Structural nodes receive zero. The returned numeric map owns no AST pointer;
source-origin pointers are consumed only while the source preparation is alive.

A wrong frontend domain, unrelated declaration, missing origin table or
inconsistent captured numbering rejects before any type/layout publication.
The outer submission remains serialized, owns its uncommitted declaration lease,
and must jointly control code/task publication. The bridge does not relax source
checking, infer identity from paths, or admit unchecked nominal schemas.

The source gate parses and fully checks a real record and two enum tuple
payloads, authenticates their IDs, and feeds that map through the actual session
type and layout preparations. A later alias-only generation reverses root order,
resolves earlier canonical declarations, retains type/layout IDs and preserves an
existing record value after withdrawal. An invalid uncalled body still rejects.
This connects previously separate identity owners under real source admission;
function/global tail lowering and ordinary source/artifact/REPL/debug integration
remain separate unimplemented gates.


Accepted source-authority evidence:
[Combined five-flag results](../plan/evidence/cpp-session-nominal-source-v2-2026-10-05/README.md).
The qualified generation matches 1,021 current source pins and 44 Rust/Cargo pins.
It records 380 symbol/semantic method executions, five complete frontend suites,
15 authenticated executable launches and five independently retired process
groups. AOT's earlier resource refusal is retained separately and contributes no
passing result. The prior nominal component generation retains its own 15
executions and source identities. Source review found no actionable blocker.


## Execution slot authority decision (2026-10-05)

Status: slot owner implemented. The real checked-source initializer/Task fixture
is accepted under the native frontend build selection, with the runtime submission
boundary tested in all five selected CMake configurations. Ordinary-product
source submission and application performance remain unqualified.

One serialized `SessionExecutionSlots` binds to the pinned frontend session domain
and keeps separate declaration-to-function and declaration-to-global maps. It
assigns a slot once when a checked concrete function is first materialized or a
global is first admitted. Semantic IDs and execution indices remain separate.
The candidate holds its declaration publication lease, new canonical definition
lists and only the Symbol mappings referenced by this submission. No accepted
symbol-map or code prefix is cloned. Equivalent checked aliases resolve through
the retained canonical declaration, not through names or numeric offsets.

Preparation validates each exact source owner and canonical signature before
reserving its new slots. It reserves a bounded synthetic function tail for new
lambdas and global initializers after named functions. Existing functions and
globals may be referenced but cannot enter the new definition lists. An
unmaterialized reference must first receive a candidate slot. This initial owner
covers concrete checked declarations accepted by the existing direct CFG
producer; generic source specialization needs its own checked definition identity
and cannot be inferred from a generic declaration's name.

Commit first publishes the owned declaration lease; a closed frontend rejects
before any slot mutation. It then transfers preallocated map nodes and counters
without execution or allocation. Abandonment publishes neither declarations nor
slots. The source owner and accepted read views pin every borrowed Symbol until
lowering finishes; numeric CFG tables retain no source pointer. The future full
submission must also coordinate types, layouts, literals, code, globals and Task
publication under one commit authority.

The current regression uses fully checked initial and subsequent VJ sources,
lowers only new bodies with preassigned maps, and appends a new function and
initializer. A checked async entry mutates the old global from 7 to 11 before
append. The new initializer fills its new global from the old synchronous
function; the new async entry only reads the resulting state and returns 33.
Withdrawal preserves names, slots and state. Publication leaves the new global
uninitialized until its queued Task runs. Setting that slot to 99 and repeating
the entry returns 121, demonstrating neither initialization sequence replays.
The older execution-tail v5 fixture did not schedule the new initializer; that
limitation is superseded only for this tested runtime/source-fixture boundary.
The joint product-owned transaction is still required.

`Prepared` pins shared slot state. Owner closure rejects publication; same-thread
withdrawal remains safe after owner destruction. Prepare, bind and commit reject
foreign-thread mutation. Prepared bases are snapshots and remain stable after
commit. The owner and its lease must be destroyed on their owning thread, matching
the checked declaration catalogue's serialized lifetime contract.

Evidence: `docs/plan/evidence/cpp-session-execution-tail-v5-2026-10-05/` contains
76 passing symbol/semantic method executions, one full frontend suite, three
verified launches, source/Rust pins and independent build-group retirement.
The next typed selection was refused before launch by the configured disk
watermark; other flags were not attempted. The test uses the common typed runtime,
so no selected-strategy execution or Node performance claim follows.

This supports backend/automation state retention and gives agents one explicit,
inspectable mapping. It belongs to compiler/runtime session ownership, not the
standard library or a platform package. Its persistent cost is one map entry per
materialized source declaration plus the submission's referenced Symbol maps.
No bounded lookup or performance improvement is claimed from this fixture.

## Per-submission initialization authority (2026-10-05)

Status: runtime implementation accepted by five selected Runtime test builds and
one real checked-source/common-typed-runtime frontend gate. Full product-owned
submission and ordinary application performance remain unqualified.

The program's initial initializer list describes bootstrap only. Reusing that
list for every subsequent activation cannot represent new modules without
replaying accepted initializers. Each execution therefore borrows its bootstrap
sequence or owns only the ordered initializer indices of its current submission.
The existing return continuation advances that execution's sequence, then enters
its exact root. Child/ordinary repeated submissions carry an empty sequence.
No accepted initialization history is copied into a new submission.

`prepare_scheduler_submission` receives an ordered list of initializer slots.
Every slot must belong to the newly staged tail, differ from the entry, appear
once, and denote a materialized zero-argument synchronous void function without
closure captures. This runtime boundary checks numeric executable shape; the
compiler must additionally prove checked declaration ownership and dependency
order. Preparation validates the sequence, reserves code/global/Task/FIFO/root
storage and builds the first activation. It executes no instruction. Commit
publishes the owned code/global state and queues the Task without allocation.
Withdrawal removes all provisional code and leaves accepted state unchanged.

Initializer classification belongs to each stable runtime function row. The
bootstrap compiler marks its listed rows; a staged submission marks only its
new initializer rows before publication. Ordinary Task submission rejects these
rows, including initializers from older incremental revisions. Classification
is withdrawn with provisional code, without a separate permanent selector.

An initializer failure settles the submission as failed before the new entry
runs. Completed user effects are not rolled back; cancellation likewise follows
ordinary Task behavior. Uninitialized globals remain uninitialized. Retrying an
accepted initializer as an ordinary entry is rejected. Compiler/session policy
must still define later source admission after a failed initialization.

Validation must use real fully checked sources where the new entry only reads
its new global. The new initializer must perform the write, in order, before the
entry returns 33; the old mutated global must remain 11. Separate runtime tests
must check duplicate/old/entry/nonvoid initializer rejection, withdrawal,
allocation failures, publication without allocation, later ordinary submissions
without replay, and initializer failure before entry. These changes serve
backend/automation sessions and agent-verifiable lifecycle ownership. They belong
to Runtime submission, not the standard library. The new per-submission storage
cost is proportional to its own initializer count; no performance gain is claimed
without equivalent ordinary application benchmarks.

Initializer acceptance evidence:
`docs/plan/evidence/cpp-submission-initializers-v1-2026-10-05/` records 15 runtime
test executions, 76 frontend symbol/semantic methods, one full frontend suite,
18 verified executable launches, exact strategy macros and library identities,
source/Rust pins, review, and independent process-group retirement. The selected
CMake configurations are actual flag-specific runtime builds; the frontend gate
uses the common typed runtime. No optimized-tier coverage or application
performance conclusion follows. Go initialization ordering and Node ModuleJob
state were compared in that generation's research.md; compiler ordering and
failed-module admission remain open acceptance items.


## Joint checked-source submission decision (2026-10-05)

The joint source-session component is qualified by `docs/plan/evidence/cpp-joint-source-submission-v8-2026-10-05/`: five frontend selections, 380 symbol/semantic method executions, five full frontend suites, 100 source CFG admissions and 15 verified executable launches. These use the common typed Runtime; no ordinary CLI, selected optimized-tier or performance acceptance follows.
A nonmovable CheckedSourceSession constructs and retains the declaration index,
execution slots, type catalogue, ValueStore, layouts and Runtime together. Its
private bootstrap factory lowers the exact slot order used to build the Runtime;
subsequent submissions cannot accept external identity catalogues or Runtime
instances. Nominal numeric declaration IDs are scoped by this private per-session
type/layout owner. The submission factory consumes an exact frontend declaration preparation and
uses its checked graph to discover the new entry's executable closure and all
new dependency-ordered module globals. Accepted materialized definitions retain
their slots; accepted checked but unmaterialized functions can receive a slot
when first referenced. It never lowers an accepted execution prefix.

One nonmovable preparation owns the source/slot lease, captured graph, generated
types, session type/layout lease, numeric function and capture tables, literal
binding and runtime Task lease. The layout owner fixes the type catalogue and
ValueStore; the scheduler must already own that exact heap and have a terminal
root. Bootstrap creates its exact ProgramInstance from the same private compiler
tables; equal function/global counts do not establish Runtime ownership. Numeric signatures,
layouts and initializer indices are derived inside
this factory, not supplied by a caller joining unrelated leases. Body metadata
discovery is shared with the existing direct-source producer.

Publication checks the source/slot lease first. If its owner is closed, no type,
layout, code, global or Task publication occurs. After that check, the remaining
prepared commits cannot allocate or execute callbacks. Destruction withdraws the
Runtime lease before layouts, graph and source ownership. All enclosing owners
remain alive on one serialized thread until the lease is released. Literal
allocation failure can leave unreachable heap objects for ordinary collection;
withdrawal promises no published roots or execution, not physical heap rollback.
Host service/nominal admission remains a separate required integration boundary;
unsupported host references must reject privately. Bootstrap, interactive routes,
debug routes and the equivalent ordinary-product benchmark remain required.

This belongs to compiler/runtime ownership. It supports retained backend and
automation state, gives agents one publication contract, and adds storage
proportional to the candidate's executable closure and new globals. No startup or
throughput gain is claimed before ordinary-product measurement.

Committed declaration, slot, type and layout preparations release their own
serialization guards during publication. Their destructors release a guard only
if that preparation remains uncommitted; retaining or later destroying an old
committed wrapper cannot block or unlock a newer candidate. Nested lexical
module globals participate in iterative source-ordered discovery, in addition to
static-import dependency ordering. Selected strategy dispatch and host-service
admission still require product-owner integration; this owner currently builds
the shared typed Runtime, not every selected optimized tier.

The private bootstrap and joint publication fixture supersede the earlier manually
composed source-tail fixture for this tested boundary. Current-source Node ratios
remain unknown. Active preparations must not outlive their enclosing session;
public reset, EOF and resource-retirement integration must enforce that lifetime.

## Selected strategy ownership (2026-10-05)

The private bootstrap factory now constructs StrategyCallExecutor only for
Tiered and Trace selections, from the exact materialized views, canonical
ProgramStateLayout and compiler-derived names. It binds direct-call dispatch,
eligibility and FunctionCatalogueOwner before creating the scheduler. Subsequent
source submissions therefore enter the existing coordinated strategy catalogue
transaction. Scheduler and typed program destruction precede strategy retirement,
including partially constructed failure paths. Native baseline and whole-program
AOT retain their Runtime-owned compiled-continuation paths; this change introduces
no alternative executor for those selections.

Current selected-owner qualification is recorded in
`docs/plan/evidence/cpp-source-strategy-binding-v6-2026-10-05/`: three complete
frontend suites, 60 source CFG admissions and three authenticated executable
launches using common typed, actual retained Tiered and actual retained Trace
runtime archives. Exact strategy macros, library flags and full archive link
closures are retained. This is not a whole-product rebuild or proof of native
promotion. Earlier v1/v5 passing observations are superseded because frontend
-UNDEBUG and library -DNDEBUG produced different StrategyCallExecutor class
definitions. The fixture now preserves engine header configuration and supplies
always-active local checks after all includes, with an executed startup guard.

The next product boundary is host admission. Existing product host setup consumes
standalone graph node identities; the new session uses stable catalogue identities.
Host signatures, nominal origins, schemas and result identities must be admitted
against the same private declaration/type/layout/heap owner before service
construction. Old local node numbers must not be reinterpreted as session IDs,
and equal numeric counts must not establish ownership. New host services must
remain private until the submission can publish; failures retire services before
the scheduler and heap. Source bootstrap, later submissions and artifact loading
must expose one applicable product contract without retaining a permanent
compatibility selector. Ordinary CLI, REPL and debugger acceptance and current
Node comparisons remain required after that integration.

### Build-input ownership prerequisite

Selected-cache builds must not depend on compiler inputs in a separate root
cache. build.zig now derives the Zig 0.16 libc++ overlay path from cache_root
and resolves it against the repository root before opening it. This preserves
the normal default-cache behavior and gives explicit --cache-dir builds their
own overlay lifetime. Failed acquisitions v3 and v4 retain the missing-overlay
and missing-header evidence before this owning-boundary repair. Qualification
must inspect the actual compiler arguments and completed build, not merely
confirm that the new directory exists.

The completed v6 normal build qualified the selected-cache overlay through all
24 frontend build steps; directory existence alone was not used as acceptance.
The C++ strategy and test-assertion boundary changes and the Zig cache path
change passed source review. Host-service/product integration and current
equivalent application performance remain unqualified.

## Source-session synchronous host admission (2026-10-05, implementation under validation)

The source session owns a host catalogue alongside its canonical type catalogue, heap layouts, values and distinct Task arena. A submission stages only newly discovered compiler host signatures; signature IDs come from the same prepared type graph and array result words come from the same prepared heap layouts. An exact graph and layout-owner check precedes admission. Withdrawal publishes no bindings and performs no host calls. Commit merges prepared additions after type/layout publication and before executable publication, without rebuilding accepted host history. Borrowed output streams must outlive the session and its pending submissions.

Compiler scalar result words, canonical callable signature IDs, heap layout IDs and Task completion identities occupy different ABI roles. They are not interchangeable. Synchronous stdout, clock, datetime, bytes, string and URL helpers share the existing product implementations. Resource services, including sleep Tasks, remain rejected until their service owners and lifecycle transactions are integrated. This is an explicit incomplete integration boundary, not a replacement product acceptance claim.

Language-emitted string operators, integer division/remainder, optionals and variants have no source host declarations. They use a shared language runtime dispatcher, with operation/arity/value/layout validation at their existing owners. Both the product and source-session callback call that dispatcher after their own arena checks. Compiler-published named host calls require published signature/result bindings. Unknown modules and operations fail; no source-name fallback is introduced.

This core integration supports backend and automation code by preserving checked host calls and managed results across submissions. Sharing the product dispatcher removes duplicate implementation logic and gives agents one owning boundary to inspect. No public language feature is added or removed, and no standard-library redesign is selected. Acceptance requires actual checked-source direct and indirect calls, array results, withdrawal, binding reuse, managed-root collection, primitive operations and rejection before effects. Full resource-service coverage and ordinary product integration remain required for the performance goal.

### Task namespace ownership refinement

A separate source-session counter is insufficient: existing product schedulers use their live ValueStore namespace for Task handles. The selected implementation reserves source Task identities through the same process registry as heap owners, using a noncopyable ArenaIdentity without constructing a second heap. The reservation outlives the Runtime and host owner. A live Task namespace cannot be explicitly registered as a ValueStore, and automatically allocated identities remain monotonic. Source-session creation accepts no external Task ID and reports identity exhaustion through its error result.

The source owner initializes the normal builtin environment before complete semantic analysis. Standalone checked text may use a virtual source identity without a workspace; semantic_analyze retains responsibility for source context and import diagnostics. No execution or host effects occur in source checking. Failed acquisitions remain separate evidence generations; they are not acceptance results.

### Qualified host boundary

The fresh cpp-source-host-admission-v6-2026-10-05 acquisition passed six complete frontend suite launches: a build-owned common typed fixture and actual retained archives for all five C++ strategy selections, with current ValueStore/arena implementation compiled into each selected test. A fresh Tiered-configured product-runner object also compiled. This qualifies the reached source-session string/stdout hosts, split-array layouts, shared language primitive boundary and cross-owner Task identity rejection. It does not qualify all shared hosts, optimized JIT promotion, resource services or ordinary product execution. See the generation README for exact commands, source/archive/binary identities and limits.

User-authorized evidence cleanup removed provenance from earlier generations during overlapping work. Their surviving descriptions are historical observations; current acceptance uses the new compact generation rather than reconstructed old identities. Current-source Node performance ratios remain unknown.
