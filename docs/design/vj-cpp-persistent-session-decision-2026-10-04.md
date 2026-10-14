# Persistent selected C++ execution sessions

Status: architecture decision with component implementations and a live product
entry audit on 2026-10-05. Public interactive and debug execution remain incomplete. This decision does not change
the default execution owner, the standard library, or Rust sources.

## Owning problem

Selected no-argument execution is rejected before the common REPL entry in
`src/main.cpp`. Explicit `repl` uses `src/repl/repl.cpp`, which emits legacy
bytecode and creates a fresh VM for each input. Debug transports enter the legacy
runtime in `src/debug/diagnostics_runtime_session.cpp`.

The selected `vj_cpp_product_run` is also a one-shot owner: it creates the checked
source program, value store, compiled program, scheduler, environment and host
services, then destroys them. Reusing this function for each line would lose
state. Recompiling accumulated source and running its initializers would repeat
effects. The missing boundary is a persistent execution session with separately
admitted submissions, not another CLI selector.

## Mature implementation comparison

The [Node 24 REPL implementation](https://github.com/nodejs/node/blob/v24.21.0/lib/repl.js)
retains an execution context and evaluates new scripts in it. VJ can borrow the
separation between persistent context and individual submissions; JavaScript's
dynamic binding rules do not replace VJ's complete static checking contract.

Clang's [incremental parser](https://github.com/llvm/llvm-project/blob/main/clang/lib/Interpreter/IncrementalParser.cpp)
retains parser and semantic state, tracks partial translation units and cleans
up declarations after parse errors. Its [interpreter](https://github.com/llvm/llvm-project/blob/main/clang/lib/Interpreter/Interpreter.cpp)
separates parsing from execution. VJ adopts that separation and explicit
submission ownership. Compiler cleanup cannot undo arbitrary external effects.
LLVM main is a research reference accessed on 2026-10-04, not a pinned VJ build
dependency or evidence of VJ acceptance.

## Selected design

Use one session identity domain with an append-only catalogue and immutable
candidate revisions. Keep function, global, checked-type, aggregate-layout and
literal identities stable. Retain code and its revision while a frame, closure,
task, host callback or compiler job can reference it.

| Alternative | Assessment |
|---|---|
| Fresh runner per submission | Discards globals, heap and task ownership; rejected |
| Accumulated source replay | Repeats initialization and effects; rejected |
| Independent programs with shared binding cells | Requires new cross-program call, task and nominal-type identities; more ownership changes than a binding table resolves |
| One session with immutable append revisions | Selected; stable identities and one heap/scheduler domain, with explicit incremental publication |

This choice uses existing ownership contracts as evidence of integration cost,
not as a requirement to preserve incorrect abstractions.

## Boundaries and invariants

- The frontend retains accepted declarations, source buffers and type owners.
  Candidate checking reads those owners without mutating them.
- Admission checks every body in the new submission and its complete transitive
  static-import graph before effects. Previously admitted declarations retain
  their checked identity; dependency/source replacement requires new admission.
- Lowering emits only new bodies, literals and initializers. Previously executed
  initializers are never scheduled again.
- The runtime retains one value store, global instance, scheduler and service
  lifecycle. Session growth occurs only at a serialized publication boundary.
- Compile-time rejection preserves accepted bindings, globals and executable
  owners. Publication reserves all required storage before committing.
- Existing immutable program views remain pinned. Growing vectors must not
  invalidate backend pointers or asynchronous compilation inputs.
- Whole-program AOT compiles an admitted tail privately and retains earlier
  code owners; the first activation prepares the entire catalogue if no compiled
  owner exists yet. Publication does not execute the older initialization list. Other strategies
  retain their selected compilation policy and authenticated revision ownership.
- Global layout identity remains exact for ordinary one-shot execution. Older
  session code will need a separate authenticated revision validation contract;
  matching scalar prefixes is insufficient authority.

## Failure and interaction policy

The session accepts one submission at a time. Declarations cannot redefine an
existing accepted binding; assignment updates an existing mutable value through
normal language rules. Reset creates a fresh session after retiring the old one.

After publication, runtime failure preserves mutations and external effects
already performed. It reports the failed submission without replay or automatic
retry. A global whose initializer did not complete remains uninitialized; reads
fail. A later assignment may initialize a mutable global. Immutable bindings
remain governed by frontend assignment rules. A failed submission does not rerun
its initialization when another submission is accepted.

Background work is session-owned. A completed submission must not destroy its
tasks or use a fake external keepalive to make the scheduler admit new work.
The scheduler needs explicit submission-entry admission and must continue to
drive existing background work while awaiting input. Reset/exit cancels and
drains services and tasks, joins compiler jobs, then retires code and heap owners.
Resource failures must remain observable. This lifecycle is specified here and
is not yet implemented by the current REPL.

## Initial implementation: authenticated global revisions

`ProgramStateLayout::extend` constructs an immutable child by sharing the initial
flat type table and adding validated storage types in an immutable radix-32 tail.
Only append-path nodes are copied. Private revision tokens authenticate direct
ancestry without retaining every earlier layout object.
Equal types in unrelated layouts confer no relationship. Empty and invalid
extensions are rejected; submissions with no new globals reuse their layout.
Each token owns no ancestors; a layout retains only its own and its direct
parent token. Long sequences therefore do not recursively destroy token chains.
Future validation of pinned old code belongs to the session's revision ledger;
this component does not grant arbitrary ancestor execution compatibility.

`ProgramInstance::append_globals` accepts only a direct child of its current
layout. It reserves storage before changing logical state, appends uninitialized
slots and publishes the new layout. Existing values, initialization bits, arena
identities, heap attachment and GC roots remain intact. Allocation errors
propagate to the owning caller with the instance unchanged; they are not reported
as successful publication. The existing exact `matches` contract is unchanged.

The first component generation copied its complete type prefix on each extension.
That construction has been replaced with shared flat base storage and path-copy
tail nodes. Batches fill leaf spans rather than copying a path for each element.
The 32-bit checked program count limit bounds traversal and teardown depth to
seven nodes. Runtime slots cache their scalar type, keeping ordinary global
load/store type checks constant-time. Mutable slots use geometric capacity growth.
These are storage and algorithm properties, not application performance results.
[Replacement evidence](vj-cpp-session-radix-catalogue-results-2026-10-04.md).

## Product-boundary audit: 2026-10-05

The [live audit](../plan/evidence/cpp-product-tool-boundary-audit-2026-10-05/README.md)
queried the identities of all five previously accepted ordinary products. Every
product rejected no-argument execution with status 2. Every explicit REPL lost
`x` between `let x = 7` and the next submission and returned process status 0
following the error. Source snapshots establish legacy REPL VM ownership and
legacy debug-server routing. The debugger was inspected in source only; no debug
protocol acceptance or performance conclusion follows from this acquisition.

| Boundary | Current evidence | Remaining integration |
|---|---|---|
| Global and code revisions | Prepared publication and authenticated layouts exist | Coordinate with frontend, types, values and service owners |
| Type identities | `SessionTypeCatalogue` exists | Remap every candidate reference into the session domain |
| Scheduler entries | `vj_cpp_task_scheduler_submit` exists | Reserve the new root within the combined publication transaction |
| Ordinary runtime | `vj_cpp_product_run` owns one invocation | Extract a persistent product session, retaining the same run policy |
| REPL frontend | Fresh analyzer and VM per input | Accepted scope plus isolated candidate checking and tail lowering |
| Debug state | Instruction source fields exist; retained source/lexical maps are missing | Checked source map admission and resumable pause/inspection |
| Default product | Explicit five-flag products qualified for fixed run/build cases | Public tools and fresh representative performance before default cutover |

The missing product boundary cannot be repaired by another backend selector.
Do not reimplement the qualified revision components merely because the public
owner is missing. Reuse them only where their invariants satisfy the following
combined contract.

## Combined submission publication contract

A product session owns the source identity domain, accepted declaration scopes,
checked type catalogue, aggregate and literal registration, compiled catalogues,
value store, global instance, scheduler, host services and optional debug state.
CLI code sees an opaque session; it must not include either runtime's value ABI.
Source buffers and declaration owners remain pinned for accepted references.
Runtime resources and callback contexts remain at stable addresses.

The frontend checks a candidate in an isolated scope whose read-only parent is
the accepted scope. Resolution must not mutate accepted symbols, inferred types
or declaration catalogues. A rejected candidate releases its own declarations,
AST, source and diagnostic ownership. Imported modules are session-owned checked
source generations; reuse requires their accepted identity, not a matching path.
A session never silently swaps source bytes beneath an accepted declaration.
New dependencies undergo full graph checking before candidate effects.

The cell has separate declaration and execution regions. Accepted user names
enter the session scope; top-level executable statements and the final expression
are checked in a generated internal entry with an inaccessible compiler identity.
This entry executes only the new cell's initializers and statements. Existing
initializers are excluded from the tail, including initialization of shared imports.
The generated entry is ordinary checked code, not a bypass of semantic admission.

Publication uses one serialized owner and this order:

1. Parse and completely check the candidate and its new dependency graph.
2. Lower the new bodies, globals, literals and entry; assign stable session IDs
   and remap calls, captures, type words, nominal tokens and aggregate references.
3. Prepare type/layout/literal registration, global/code revision, source metadata,
   required host bindings, accepted frontend lookup and the scheduler root slot.
   Every potentially failing allocation or validation occurs during preparation.
4. Commit all prepared logical state without allocation, callbacks or execution.
   No scheduler drive or diagnostic inspection observes a partially committed cell.
5. Run the new entry through the selected strategy and retained host owner.
   Report its result or failure; never repeat the entry automatically.

The existing scheduler submit call alone is insufficient for step 3: it enqueues
against an already published program. Add a prepared submission lease rather than
committing declarations and hoping a subsequent task allocation succeeds. The
lease must authenticate the exact candidate entry and scheduler owner and must
abandon without changing the previous root or accepted state.

Publication failure preserves accepted logical state; private capacity growth is
allowed. Runtime failure after publication preserves already performed mutations
and effects, reports the failed cell and leaves failed initializer slots
uninitialized. This distinction must be visible to callers. Process exit status
for scripted input records whether any cell failed, even if later cells succeed.
Reset first closes the current session through its full lifecycle, then creates a
new identity domain; a failure to close is reported instead of hiding it.

Input waiting must coexist with host eventing. Buffer terminal input on the same
serialized event owner, or use a reader that publishes immutable input messages;
the reader must never touch language state. Avoid blocking `getline` while Tasks
need event-loop progress. Input cancellation clears only the unsubmitted buffer.
Execution cancellation requests scheduler cancellation at a checked boundary and
must not be represented as an external Task settlement or process-wide abrupt kill.

## Debug execution contract

[Lua's hook API](https://www.lua.org/manual/5.4/manual.html#lua_sethook) separates
call, return, line and instruction-count events, with inspection of the current
activation. VJ borrows explicit execution events and frame inspection, while its
Task scheduler needs an additional session-wide pause boundary. Lua hook rules
are reference mechanisms, not VJ suspension semantics.

The first debug profile executes canonical checked CFG with resumable activations.
The `debug` command explicitly selects this diagnostic policy in a C++ product;
normal `run` retains its build-selected strategy. This is not qualification of
native/JIT instruction-level debugging, and debug timings never substitute for
ordinary five-strategy performance. A later native debugging design requires real
source and location maps or deoptimization, not fabricated interpreter frames.

The instruction ABI already carries numeric source module/start/end fields. These
fields alone do not own source buffers or define lexical live ranges. The new
metadata owner must authenticate them instead of inventing a second coordinate
format. Compiler-owned metadata maps stable source identities and byte ranges to function,
block and instruction identities. Local names map to checked slots with lexical
live ranges. Admit map bounds and source identities with the corresponding code
revision; pin metadata while a frame, breakpoint, value reference or compiler job
uses it. Debug metadata is optional for ordinary execution; its absence means no
source breakpoint, not a guessed line number. Artifact schema compatibility must
be versioned if metadata is serialized.

Pause before executing a mapped statement, on entry/return, or on an execution
failure. The scheduler stops user activations in the session while paused; host
completion notifications may queue but may not resume language callbacks. Host
workers cannot generally be paused halfway through an external side effect.
Expose pending Tasks separately from the active checked call stack.

Step-in enters the next callable statement; step-over stays on the selected
activation until its next statement or terminal state; step-out waits for that
activation to return. Await creates a Task transition rather than a fictitious
synchronous frame. Inspection reads initialized slots and publishes managed roots
without calling getters or executing user code. Object references carry session
and stop-generation identities; resume/reset rejects stale references. Expression
evaluation and value mutation require a separate checked evaluation contract and
must not route through the legacy VM.

Transport parsing and response formatting remain outside execution ownership.
The stdio/TCP protocol can reuse proven framing code, but its borrowed VM/debugger
pointers must be replaced by an opaque checked-session interface. EOF, disconnect,
reset and termination cancel/drain Tasks and services, join compiler work and only
then retire code, metadata and heap owners. Runtime shutdown failures remain
observable.

[LLVM ORC resource tracking](https://llvm.org/docs/ORCv2.html#how-to-remove-code)
provides explicit code removal ownership. VJ applies the lifetime principle by
pinning a code generation until its users retire; a resource removal call does
not by itself prove the absence of active frames or callbacks.

## Product session owner extraction: 2026-10-05

The ordinary C++ runner now uses an opaque, stable-address
`VjCppProductSession`. Creation instantiates the admitted checked program, binds
values and host services and compiles the selected catalogue without executing
user code. Initial execution runs the existing scheduler root once. A subsequent
submission can invoke an already admitted zero-argument ordinary function without
repeating module initialization. Incremental source admission is not implemented
by this API and public REPL/debug routing has not changed.

The session retains checked bindings, the value store, environment, host dispatch,
execution context, optional strategy owner, compiled program, scheduler and native
services. Service callbacks capture the session address, not initialization locals.
Services retire before the scheduler; the checked program retires its strategy
borrow before that strategy owner; bindings and values retire last. Only Tiered
and Trace own the existing `StrategyCallExecutor`; Native retains its checked
baseline compiler and AOT retains its canonical compiled catalogue.

Operations reject a foreign thread and reentrant drive/close. Destruction requires
an idle owner thread; trace callbacks must not destroy the session they are
observing, and the borrowed trace context must outlive it. Moving the opaque owner
does not move the session or its callback context. Each drive resets transient
completion state. Persistent service failures reject submission before scheduler
mutation. Ordinary runtime failures preserve scalar outputs and permit a later
admitted entry when its root has reached a terminal state. Explicit close records
shutdown errors and retains the diagnostic for repeated close calls. Destruction
also retires resources when creation fails or a caller abandons the owner.

`vj_cpp_product_run` creates this same owner, executes, closes and only then
publishes successful scalar outputs. There is one product execution owner, not a
separate interactive VM or a prepared execution path. The extraction adds a stable
owner allocation and entry-operation checks; it is an integration change with no
claimed application performance gain. Fresh ordinary-product measurement is needed
to determine its cost.

A focused link exposed frontend and artifact dependencies in the old runner object.
Compilation publication now lives in `cpp_product_compile.cpp`, artifact I/O in
`cpp_product_artifact.cpp`, and runtime session ownership in the runner. Both Zig
and CMake register all three sources. The shared private diagnostic helper retains
the previous bounded error copying and phase timing. The runtime component can
link without adding frontend stubs, artifact SHA dependencies or a legacy fallback.

[Retained acquisition](../plan/evidence/cpp-product-session-owner-2026-10-05/)
contains the initial failed link and successor component builds. Component tests
are separate from public tool acceptance and ordinary source/artifact performance.
Full candidate publication, background input driving, checked debugger ownership
and default selection still require the gates below.

## Implementation sequence and gates

1. Extract the ordinary runtime into a stable product session owner; keep its
   existing host selection, strategy and shutdown policy. Prove that one-shot
   `run` uses this owner and preserves current fixed source/artifact workloads.
2. Add coordinated candidate preparation and scheduler-entry reservation, then
   incremental frontend admission and cell lowering. Exercise failure injection
   before every publication boundary, with existing state and effects unchanged.
3. Wire explicit and no-argument REPL through that session; verify retained
   scalars, aggregates, closures, Tasks, imports and exactly-once initialization.
   Scripted failures must produce a nonzero exit status without losing later input.
4. Admit source/slot maps, implement checked pause/step/inspection, then replace
   debug transport ownership. Test actual protocol requests, stop identity,
   malformed input, async boundaries and disconnection with outstanding work.
5. Qualify public tools on all five products, repeat ordinary cold source and
   valid artifact startup plus representative service workloads, and select the
   default only from the resulting evidence. Remove replaced production owners
   after their applicable acceptance gates pass.

No step is complete merely because a component API exists. Standard-library
redesign and Rust changes remain outside this integration.

## Acceptance

The initial component requires direct-child publication; rejection of unrelated,
stale, sibling and skipped revisions; preservation of managed/function roots,
values and heap attachment; unreadable new slots until initialized; and injected
allocation-failure recovery. Component tests do not qualify the public REPL.

Public qualification must use actual build-selected products for all five
strategies. Cover retained scalar/aggregate/function/task values, imports and
uncalled invalid bodies, exactly-once initialization and effects, runtime errors,
background work, reset, EOF, interruption, resource release and teardown. Then
repeat ordinary source startup and representative service workloads on delivered
products to exclude integration regressions. No performance result is inferred
from this decision or component implementation.

## Product disposition

Backend and automation benefit: persistent inspection and debugging of actual
selected-engine state. Agent benefit: explicit submission, publication and
failure boundaries that can be checked independently. Placement: compiler and
runtime execution ownership; input editing and history remain CLI facilities.
Complexity cost: stable catalogue identities, revision pinning and incremental
admission. Standard-library redesign remains deferred.

## Declaration reference isolation: 2026-10-05

Active compiler reference resolution no longer stores a USED bit on declarations. A repository-wide source/header/test search found no semantic warning, validation, lowering or runtime consumer of this bit; only symbol dumping and its own setter tests consumed it. The bit, mutating setter, view enum, interop entry and resolver/checker writes are removed. No duplicate usage map is introduced. Checked reference bindings remain candidate AST evidence. This eliminates one accepted-symbol mutation path, not all shared Type/AST mutation paths. Other symbol flag values retain their numeric positions.

The regression uses a fully analyzed concrete variable/function owner and separate candidate arenas, type contexts and symbol tables. It checks lookup identity, checked AST bindings, rejected operand diagnosis, unchanged accepted Symbol bytes and unchanged metadata after candidate retirement. Borrowing a parent scope in this fixture does not implement a public incremental frontend. Generic inference, incomplete imported-signature hydration and candidate-owned schema resolution still require the immutable accepted/candidate design.

The first broad gate exposed a verification-owner mismatch: the semantic test executable did not receive VJ_CPP_PRODUCT_EXECUTION under a cpp-solution selection, while the ordinary CLI and core did. The legacy semantic branch performed its own body-resolution walk, producing collected-local owners that differed from subsequent checking. The valid enum fixture reported lexical-owner errors. The test target now follows the ordinary product's semantic-owner definition. Expectations and complete body checking are unchanged. Historical failed attempts remain evidence of their own generation; success requires a fresh selected-owner acquisition.

This change belongs to the compiler core: backend and automation sessions need rejection isolation, and agents need candidate reference evidence that does not alter accepted declarations. Removing redundant bookkeeping reduces state complexity. It does not add language syntax or standard-library behavior and establishes no performance gain.

### Selected-owner acceptance

The fifth acquisition passed 25 symbol-table and 45 semantic test methods for
each of the five C++ build selections (350 test-method executions). The selected
semantic target checks real std.http, std.json and std.fs imports and admits their
complete transitive checked graph. Host signatures are compared recursively with
the selected compiler contracts, including Task completion, nullable storage,
nominal identity, exact callback arity and absence of generic parameters.
Filtering by source authority includes both synchronous and asynchronous std.fs
contracts. The six legacy private-ABI fixtures remain confined to the explicitly
legacy test owner; they are replaced by three selected host-family fixtures.
Missing enum coverage now identifies the missing variant while retaining the
rejection requirement.

[Retained acceptance evidence](../plan/evidence/cpp-declaration-reference-isolation-v5-2026-10-05/README.md)
records source and executable identities, review, complete logs, terminal receipts
and independent process-group retirement. The five selections reuse one cached
symbol executable and one cached selected semantic executable: these are common
frontend gates, not five runtime-backend execution qualifications. All 44
Rust/Cargo pins match. Earlier failed acquisitions remain preserved.

The reference-isolation generation proves isolation for its concrete references.
At that generation, incomplete imported-signature hydration still wrote
Symbol::type. The later definition-owned signature implementation below replaces
that selected path. Generic inference and shared Type/AST payload ownership still
need complete incremental-admission contracts. Public source submissions, REPL,
debugging and default cutover remain incomplete. Current ordinary application
performance is unknown.

## Canonical build parent ownership correction: 2026-10-05

The guard's earlier direct-parent tests did not cover the canonical shell entry.
That entry retained Bash while waiting for the guard, so terminating an acquisition
driver could leave Bash alive and conceal the driver's disappearance from the
guard. The canonical script now uses exec for its final guard invocation. The
guard replaces Bash and observes the actual caller as its parent; there is no
additional ancestor-polling mechanism or acquisition-specific signal workaround.

The regression copies the exact launcher and guard into their relative repository
layout and uses inert dependency/compiler fixtures to create a process tree. It
checks parent identity, kills only the driver with TERM or KILL and verifies a
terminal parent-exited receipt and detached-group retirement. This qualifies the
launcher's ownership chain, not a compiler's behavior. Five guarded runs passed
all eleven test methods (55 executions). Direct guard, waiting-lock, timeout,
permission and receipt-preservation coverage remains included.

[Retained evidence](../plan/evidence/build-canonical-parent-ownership-2026-10-05/README.md)
includes exact source snapshots, commands, logs, receipts and independent group
inspection. Rust/Cargo pins remain unchanged. Abrupt KILL of the guard itself
remains unqualified. No application performance claim follows from this fix.

## Definition-owned imported function signatures

Status: selected C++ implementation with shared frontend acceptance, 2026-10-05.

Imported functions must expose the signature published by their fully checked
source owner. A valid Any return or parameter is a language type, not a marker
that a declaration is unresolved. Caller-side reconstruction allocates a second
signature in the caller's arena and can overwrite an accepted Symbol with a
shorter-lived pointer. This is an ownership defect even when the reconstructed
shape compares equal.

Go's [declaration checker](https://go.dev/src/go/types/decl.go) tracks unresolved,
pending and checked declaration states and returns immediately for checked
objects. Its declaration environment determines resolution. Rust's
[type query](https://rustc-dev-guide.rust-lang.org/query.html) obtains an item's
type through its definition identity; its
[type context](https://rustc-dev-guide.rust-lang.org/ty.html) owns interned types.
The applicable mechanism is definition-owned resolution with explicit readiness,
not adoption of either compiler's implementation language or lazy body policy.
VJ still checks complete imported bodies before effects.

The selected C++ frontend uses its existing declaration catalogue to resolve
a function by exact AST identity. Admission requires a loaded source module,
matching analyzer/AST/symbol-table ownership, completed analysis, signature and
body checks, and a function Symbol whose declaration is that exact record.
No name scan, caller-arena reconstruction or substitute Any signature is allowed
for a selected imported source function. Reexports and methods resolve through
the defining owner and catalogue identity. Local syntax construction remains a
separate declaration-checking operation.

The module arena and its analyzer must outlive every borrowing importer and
session. A candidate reads the accepted signature; generic instantiation and
reference evidence remain candidate-owned and must not change its source graph.
A missing or incomplete owner is an admission error, never a request to hydrate
an accepted declaration from a candidate. Tests must cover inferred returns,
explicit Any, generic signatures, aliases, valid/rejected references and candidate
retirement. Ordinary selected frontend and representative product gates remain
required. This change does not alone freeze every Type/AST mutation path.

### Implemented boundary and acceptance

`checked_module_function` performs constant-time catalogue lookup by exact
function identity. It verifies loaded source state, completed analysis and passes,
matching analyzer/program/symbol-table owners and completed signature/body records.
It returns the existing Symbol's signature without scanning names or rebuilding
types in an importer. Selected semantic import construction and checker import
construction use that owner. Imported identifiers verify the defining owner and
exact signature identity before narrowing or recording candidate evidence. An
unready owner diagnoses rejection even when a previous Type pointer exists.

The first acquisition incorrectly depended on `semantic_signatures_validated`, a
legacy parsed-interface flag absent from normal full-source loading. That
dependency was removed in favor of actual checking state. A subsequent fixture
failure identified invalid `pub func` exports; the accepted fixture uses the
existing explicit `export func` contract. All failures retain their exact source
and logs rather than being overwritten as successful evidence.

[The fifth acquisition](../plan/evidence/cpp-imported-signature-owner-v5-2026-10-05/README.md)
passed 25 symbol-table and 46 selected semantic methods under each flag (355
executions). It performs actual candidate calls of inferred-return, explicit Any
and generic functions and checks results and accepted signature-child bytes after
candidate retirement. Missing/unready owners and foreign declarations reject.
The selected public-import graph and host-contract gates also pass. Source review
found no actionable findings. All 44 Rust/Cargo pins match and all five build
groups independently retired.

The selections reuse common cached frontend test executables. They do not prove
runtime-backend or ordinary application acceptance. The earlier reference-only
generation remains separately scoped. Current application ratios remain unknown.
Generic/alias payload ownership outside these exercised signatures, a read-only
accepted declaration index, stable-ID tail lowering and joint source publication
still require implementation before public source/REPL integration.

## Accepted declaration index and source ownership

Status: C++ component implemented and reviewed, 2026-10-05; public frontend
integration remains incomplete.

The serialized frontend needs one append-only accepted name index. It does not
need a copied scope tree or a chain of prior cell scopes. Choose an ordered map
with private prepared node batches: lookup and insertion are logarithmic in the
number of names, preparation touches only the new cell, and C++ node transfer
publishes without allocating or relocating existing records. Immutable functional
tries would add path-copy and revision ownership here without a reader requiring
an older name-index snapshot. Hash maps complicate allocation-free batch commit
and worst-case name collision behavior. Revisit this choice only with measured
frontend costs or a changed concurrent-reader contract.

A checked source owner retains source bytes, source path, arena, type context,
parser lifetime during parsing, analyzer/module ownership and the admitted graph.
No mutable analyzer is exposed by its accepted interface. Graph admission still
checks complete bodies and transitive dependencies before any execution. An index
reference pins that source owner; index destruction cannot invalidate a retained
reference. The existing AST/Type representation is not transitively const, so this
interface alone does not prove every generic/alias payload mutation is removed.

Preparation extracts non-builtin bindings in the checked owner's global scope,
rejects an existing accepted name, and retains canonical declaration identity and
source ownership. A same-cell overload set remains one checked source binding;
a later cell cannot append to or replace an accepted overload set. Builtin
provenance is excluded from user publication. Preparation is leased to one owner
thread; reads continue to observe only accepted entries. Abandonment publishes
nothing. Commit transfers the prepared nodes and pins the new source without
allocation, user effects or callbacks. Failure preserves prior accepted bindings.
If the index closes with a preparation alive, that preparation cannot publish;
its private owners retire when it is released.

This is compiler-core state for backend/automation sessions. It reduces history
copying and makes rejection/lifetime behavior independently verifiable. It adds
one name index and checked-source owners; it adds no language syntax or standard
library APIs. Candidate lookup integration, stable-ID tail lowering and Runtime
joint publication remain separate required integration steps. Standalone index
tests must not be described as public REPL acceptance or startup speedups.

The [retained frontend acquisition](../plan/evidence/cpp-accepted-declaration-index-v1-2026-10-05/README.md)
passed 25 symbol-table and 47 selected semantic methods under each of the five
ReleaseFast flag selections (360 executions). Each frontend executable has one
shared binary identity across those flags; this is not five-strategy Runtime
acceptance. Source and Rust/Cargo pins match, retained binary hashes match, and
all build groups independently retired. Source review found no actionable
ownership or publication-invariant findings.

Index construction, preparation and checked-source construction may allocate and
must fail before joint publication. Index and prepared-batch destruction belong
to the creating thread; foreign-thread destruction terminates rather than racing
the owner's state. Foreign-thread lookup, preparation and commit reject. A batch
keeps its exclusive preparation lease until destruction, including after commit,
so a joint publisher can finish its other prepared components without another
frontend preparation interleaving. Retained declaration references may outlive
the index because they independently pin the source owner. This does not qualify
concurrent access to the borrowed AST or Type payloads.

### Candidate resolution integration boundary

The pre-migration symbol-table API returned mutable Symbol pointers even when
its table argument was const. The current C++ migration makes const table/scope
lookup return const Symbol pointers; mutable overloads require a mutable
table/scope. Identifier and namespace checked references, call targets, overload
selection targets and the IR identity map also retain const Symbol pointers.
These changes passed the [five-flag compiler/IR acquisition](../plan/evidence/cpp-const-declaration-lookup-v5-2026-10-05/README.md)
but do not yet connect the accepted index to complete candidate admission. A mutable table still has
pointer-valued scope fields and Symbol still has mutable Type/AST payloads; this
step does not establish transitive immutability. Do not connect the index by
casting away const, copying accepted scopes, or linking previous source scopes
as parents.

Const lookup and checked reference propagation passed 26 symbol-table and 47
selected semantic methods per flag (365 executions), plus the complete selected
C++ checked type graph suite under every flag. The new lookup regression checks
compile-time return types, identity, lexical shadowing and byte-preserving reads.
Selected IR parameter types still come from checked signatures; lowering no
longer rewrites semantic parameter metadata during its recovery path. Match
variant refinement can modify only the current-scope pattern binding. Mutable
temporary export copies and newly constructed catch bindings remain local
construction sites. Variable declaration/type recovery still writes candidate
metadata and requires its owning-boundary migration before it could consume
accepted declarations.

The acquisition retains complete commands, failed predecessor generations,
source snapshots, test-binary inventories and terminal receipts. Its shared
cache inventories contain earlier variants' frontend binaries; newly observed
hashes are inventory differences, not direct executable-launch traces. These
component results establish no application performance or public-tool acceptance.

Separate candidate-owned definition access from read-only reference resolution.
The former may return mutable bindings only from candidate scopes; the latter
must retain canonical accepted identity and its source-owner pin. Checked AST
binding records must retain that ownership through admission and lowering.
Visibility, overload selection, alias expansion and generic instantiation must
consume the same resolved identity. Inference results, narrowing and instantiated
types belong to the candidate, never to the accepted declaration payload. Missing
or incomplete accepted metadata must be rejected before execution.

The next gate must completely check a second source that references an accepted
variable, calls accepted concrete and generic functions, and uses accepted
aliases and nominal types. It must also reject an invalid uncalled body, duplicate
name and illegal private-module access. Compare accepted declaration and Type
state before and after accepted and rejected checking, retain references after
candidate retirement, and verify rejection does not change the published index.
Only after that gate should stable session IDs and tail lowering connect this
frontend to the retained product session. Ordinary product execution and the
fresh equivalent Node matrix remain required after integration.
