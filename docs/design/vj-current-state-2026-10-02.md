# Product cutover checkpoint — 2026-10-11

## Authenticated interface-pack attribution checkpoint (2026-10-12)

The installed standard-library semantic pack now has VJ-only startup evidence
for the representative Express-shaped source check. With the same ReleaseFast
compiler and entry source, authenticated pack loading reduced semantic analysis
from 8.762 ms to 0.681 ms and the traced check from 12.716 ms to 4.451 ms.
The raw traces and reproduction are retained in
`docs/plan/evidence/semantic-pack-startup-20261012/`. This is attribution and
correctness evidence, not a Node.js parity result. Application dependency
owners still require the next body-complete checked-package boundary.

## Trusted artifact digest accounting correction (2026-10-12)

The ordinary adjacent-package path already reused the authenticated artifact
digest recorded by its publication manifest, but its startup trace measured a
zero-work digest section as if it had performed hashing. The diagnostic was
therefore nonzero on some Debug builds and incorrectly failed the package
invalidation gate. The loader now starts and accumulates digest timing only
when content hashing is actually requested. The strict path still hashes the
complete artifact, while the ordinary path retains size/mtime invalidation and
trusted digest authentication. The full VJ Blog GA gate passes after this
correction.

## Physical retirement of the historical execution backends (2026-10-11)

The unreachable five-strategy C++ implementations and their supporting native
codegen, trace-codegen, continuation, scalar ABI, and strategy-provider files
have been removed. The guarded direct-code graph now builds only executable
memory and the component baseline owner. A product-owner check rejects those
retired files if they are reintroduced. Their mechanisms are now tracked as
future tiers over one checked-program package/runtime contract; the retired
owners must not return as independent selectors. Current product and VJ Blog GA gates
still prove representative correctness only; complete language, standard
library, platform, and performance acceptance remain open.

The component host binding path now materializes the process-environment
capability only when the admitted program declares an environment operation.
Programs without that capability no longer capture and copy the process
environment during startup. The semantic contract is unchanged; the design and
verification record is [component host capability materialization](vj-component-lazy-host-capabilities-2026-10-11.md).

The source lowering boundary also keeps complete semantic admission separate
from executable discovery. The transitive module graph is still statically
checked, including uncalled bodies, while component lowering follows the
admitted entry and global-initializer references. Unreachable exported helpers
are validated but do not receive execution IR or runtime layouts. This change
is verified by the guarded product and VJ Blog GA gates; it is not yet a
performance result.

The next startup boundary is now explicit: the repository has an authenticated
semantic interface pack format and a matching producer command,
`vj build <entry.vj> --emit semantic-pack -o <pack.vjsi>`. Standard-library
imports still use source parsing and semantic analysis when no authenticated
pack is installed. The ordinary launcher now discovers a pack from fixed
installation locations, while explicit `VJ_STDLIB_SEMANTIC_PACK` configuration
takes precedence; source/fallback equivalence is still required before claiming
a startup improvement. The boundary is tracked in [semantic interface startup
boundary](vj-semantic-interface-startup-boundary-2026-10-11.md).
The C++ semantic and type-checking owners now accept authenticated interface
modules as definition-owned signature snapshots, so packed imports are not
mistakenly rejected for lacking source bodies.

## Package declaration-owner migration checkpoint — 2026-10-11

The `PackageCompilationSession` migration seam is now created by the ordinary
source launcher and attached to the existing formal module loader. Discovery
and semantic admission therefore share one loader cache and source lifetime.
The session is not yet a body-complete immutable checked image: dependency
bodies still use loader-owned analyzers. Standard-library and intrinsic
providers remain outside application package discovery. This is a correctness
cutover milestone, not a startup performance claim.

The remaining source-cold cost is visible in the current diagnostic lane:
stdlib modules such as `std/httpRouter.vj` still enter the legacy semantic owner
path, and package dependencies still require checked source owners before the
root can publish its execution image. A profile run measured approximately
3.60 ms semantic time for `std/httpRouter.vj` and 1.41 ms for `std/http.vj` in
that lane. These values are attribution evidence, not a benchmark result. The
next owner boundary is a package checked graph or authenticated semantic
interface for those dependencies, with source fallback and full static-check
equivalence preserved.

## Cargo execution-owner cleanup (2026-10-11)

The separate Rust `engine` package no longer exposes the three historical C++
execution features (`solution-cpp-typed-slot-interpreter`,
`solution-cpp-native-baseline`, and `solution-cpp-tiered-jit`). Its build script
no longer invokes the retired `engine/cpp` CMake project or emits links to the
old C++ execution library. The Rust package keeps its Rust interpreter and
Cranelift-owned features as a separate scope. The ordinary product remains the
guarded Zig/C++ `component-runtime` graph described below; this cleanup does
not claim that the Rust package is the ordinary product owner.

The guarded product graph now selects `component-runtime` for the ordinary
launcher. The maintained component scheduler regression graph passes queue,
direct-call, Await, spawn, environment/shared-cell capture, native-operation,
allocation-failure, and product-session gates. The full guarded test entry also
passes. The current HTTP and VJ Blog entry closures contain no `vj-express`
imports, and the VJ Blog API closure contains 20 modules with typed database
and HTTP owners.

The maintained module contract now uses the conventional `export { ... } from
"module"` form for named re-exports. Both the Rust source parser and the C++
product parser accept this form. Standard-library facade modules keep a local
import when their own function bodies use the re-exported type, and publish a
separate re-export for downstream modules. This keeps source-checkout and
clean-machine product runs on one language rule instead of relying on an
implementation-specific `export import` spelling. The Rust library suite has
199 passing tests, and the VJ Blog clean-machine and GA gates pass after this
contract was restored.

The component product no longer publishes the legacy global variadic I/O names
(`print`, `println`, `eprint`, and `eprintln`) into its semantic environment.
Product source must import the typed `std.io` capability. The maintained
`hello.vj` smoke path now completes through the component engine after that
migration. Floating-point literals, arithmetic, unary negation, and the basic
ordering/equality comparisons now use explicit component CFG operations over
IEEE-754 binary64 bits. Scalar compound `+=`/`-=`/`*=`/`/=`/`%=` and prefix/postfix
increment/decrement now use the same checked Place load/commit path, including
the component product's normal source execution. Integer `for i in start..end`
and `start..=end` ranges now lower to checked CFG loops with explicit bounds
and loop-local bindings. C-style `for` loops now share the same header/body/
latch/exit CFG shape and preserve loop-local scope. Other execution owners
still require separate opcode coverage and are not hidden behind a compatibility
path.

This proves routing and the tested replacement boundaries for the current
representative products. It does not prove complete VJ Blog lifecycle or
whole-language acceptance. Historical `vj-express` examples and
compatibility code remain outside the maintained product closures and must not
be used as evidence for the replacement. The VJ Blog GA gate, including its
Linux-container check, is now verified. The maintained Express-shaped HTTP
cutover gate, including captured middleware, is also verified. The
representative replacement lifecycle gates now pass. The first current
generation Node comparisons are retained as historical evidence only. They
are not current startup/runtime acceptance because the full replacement and
legacy-owner retirement gate was not closed when they were acquired. No new
Node comparison is authorized until that gate passes.

The retained acquisition reports are [the HTTP shape baseline](../plan/evidence/http-replacement-baseline-20261011/component-shape-source-program-node-5x400-coalesced-retry.json), [the VJ Blog source baseline](../plan/evidence/http-replacement-baseline-20261011/vjblog-source-node-10x1000-coalesced-retry.json), and [the VJ Blog checked-program baseline](../plan/evidence/http-replacement-baseline-20261011/vjblog-program-node-10x1000-coalesced-retry.json). Earlier native-lane reports in the same directory are explicitly invalid provenance and are not current measurements.

The maintained async HTTP route source and checked-program lanes now pass
success, cross-`await` request state, allocation pressure, parameter
propagation, rejection, and clean shutdown checks. The old native LLVM
frame-bridge check is retired from the active product gate; its fixture remains
historical evidence. The representative HTTP source/program contract also
passes health, path-parameter JSON, POST JSON echo, malformed-JSON `400`,
explicit `404`/`405` errors, response headers, content length, and clean
termination. Product-wide host parity and performance acceptance remain open.
The same contract now rejects malformed JSON with an explicit `400
invalid_request` response, and the control Node fixture uses the same oracle.
Unknown paths and unsupported methods now use the same explicit `404 not found`
and `405 method not allowed` transport oracle on both control and VJ fixtures.

The maintained VJ Blog database boundary now has a product-level source/program
contract at `vjblog/tests/integration/schemaLifecycleProductContract.vj`. It
passes ordinary `vj run` and checked-artifact execution for idempotent schema
bootstrap, readiness after reconnect, transaction rollback, commit persistence,
invalid-query failure, and recovery after failure. The contract is part of the
VJ Blog GA gate. It does not establish complete database or host-service parity.

The VJ Blog host-effects boundary now has a source/program product contract at
`vjblog/tests/integration/hostEffectsProductContract.vj`. It exercises
asynchronous filesystem writes and removal, byte construction, SHA-256, Ed25519
key loading/signing/verification, and cleanup through the ordinary product
runtime. This closes one concrete host-service gap; it does not establish full
standard-library parity or performance acceptance.

The Linux container client gate now uses bounded npm dependency acquisition and
passes with the same distribution hash as the macOS build. The complete VJ Blog
GA gate therefore passes its current native, release, client, clean-machine,
database lifecycle, publish-worker, HTTP, security, and Linux-container checks.
This remains correctness evidence only. It does not authorize or validate a
Node comparison under the current sequencing rule; broader language, platform,
legacy-owner retirement, and sustained-load acceptance remain open.

The current publish worker also passes source and checked-program execution for
due scheduling, future-task retention, idempotence, and reconnect. Its
long-lived source/program loop contract additionally verifies timer effects,
`SIGTERM` cancellation, scheduler cleanup, and clean process exit. The retired
configuration-based worker fixture is not used as replacement evidence. These
are lifecycle results, not performance results.

# Internal async admission correctness checkpoint — 2026-10-10

## Flat retained capture acceptance (2026-10-10)

All 41 normal and 41 ASan/UBSan component gates pass.
[Evidence](../plan/evidence/job-flat-capture-gates-1791626600390422000/README.md)
authenticates the exact test populations and 66 selected source pins/copies.
This is selected-input stability; complete compilation/tool/SDK provenance is
not established by that acquisition. Generated products totaling 694,362,073
bytes are retired with binary hashes and command ownership receipts retained.
Independent zero-width capture acceptance has separate dependency/tool evidence.

Closure retention now owns one flat payload, replacing per-capture owned objects.
Temporary creation snapshots, direct job closure creation/capture installation,
indirect/native integration and ordinary-product selection remain incomplete.
New product performance remains unknown; preceding telemetry CPU/p95/throughput
ratios remain 7.2007x/4.2844x/0.1758x Node. Full goal acceptance remains open.


## Job shared-local execution acceptance (2026-10-10)

Five normal and five ASan/UBSan component gates pass.
[Evidence](../plan/evidence/job-shared-local-complete-gates-1791626152757938000/README.md) authenticates 64 source pins,
first-load record promotion, allocation-disabled distinct writes and loads,
cell identity, exact root ownership, inline exclusion, joint collection and
capacity-failure preservation. Generated products totaling 63,432,632 bytes are
retired, including the preceding acquisition lease.

This qualifies shared-local execution only. Flattened copied captures, closure
creation, indirect job calls, native events and capacity collection/retry remain
incomplete. The prior forty-test checkpoint belongs to its older generation.
New-owner product performance is unknown; preceding telemetry CPU/p95/throughput
ratios remain 7.2007x/4.2844x/0.1758x Node. Full goal acceptance remains open.


## Flat shared-cell storage acceptance (2026-10-10)

The candidate passes 40 normal and 40 ASan/UBSan component gates.
[evidence](../plan/evidence/job-environment-cell-root-gates-1791624396289299000/README.md) authenticates 63 source
pins and retained copies. Generated products totaling 694,925,887 bytes are retired;
source snapshots, failures, logs, JUnit and binary hashes remain archived.
Shared-cell writes now commit preallocated flat words and consume construction
inputs after publication; canonical job assignment requires exact owners and types.
Leak detection and emitted-instruction sanitizer coverage are not accepted.
The job capture/indirect/native integration and ordinary-product performance
remain incomplete. Latest measured telemetry CPU/p95/throughput ratios remain
7.2007x/4.2844x/0.1758x Node for the preceding product.


[Exact-source acquisition](../plan/evidence/job-scheduler-spawn-gates-1791621302280369000/validation.json)
passes 35 normal and 35 ASan/UBSan executables. Public and in-job admission share
one private reservation/preparation/commit kernel, preserving external Reservation
ownership/reentrancy checks. Actual async Effects create independently owned children,
commit Task/cursor/FIFO publication without allocation and continue the same quantum.
Uncommitted preparation rolls back before automatic parent failure settlement.

Reference/generated gates exercise real record/Void parent spawn/Await at quantum1/32,
capacity1 failure, thirty-two allocation budgets, child authority/bad_alloc/standard/
unknown failures, observed-output/joint roots, independent children draining after
parent failure and full capacity recovery. Child OOM is recorded at its producer;
consuming its rejected Task is parent Execution failure under the current contract.
Source review accepted implementation and fixture scope. Fifty-five source pins/copies
were authenticated. The reused-build lease ended and 601,015,255 generated bytes
were retired after exact handle checks, retaining predecessor/final binary identities
and all evidence. Sanitizers cover hosts/helpers, not emitted instructions; leak
detection was disabled.

Indirect/captured calls, native event roots and host Effects remain pending. The
old native invocation owner constructs registered frames/activations; it is behavioral
evidence, not a permitted permanent adapter for the job replacement. Ordinary product
selection and new-owner performance remain unverified. Last measured telemetry ratios
remain CPU 7.2007x, p95 4.2844x and throughput 0.1758x Node. These gates do not establish
full product parity, startup coldness or cross-workload acceptance.

# Internal async admission candidate — 2026-10-10

External and in-job admission now share private slot reservation, preparation and
commit kernels. Public Reservation APIs preserve their idle-thread and external
lease checks; internal execution uses a scoped rollback under its existing Busy
scope. At actual direct async Effects the dispatcher prepares an independent child,
atomically publishes its Task/advances the parent/enqueues it and continues within
the remaining quantum. Uncommitted children roll back before parent failure is
settled. Actual capacity/preparation exceptions use automatic execution/OOM rejection.

The 35-target normal/generated and ASan/UBSan acquisition is running in
[the exact-source directory](../plan/evidence/job-scheduler-spawn-gates-1791621302280369000/validation.json).
New gates use real async parent/child spawn and Await with record/Void results,
quantum1/32, capacity1 failure, thirty-two allocation budgets, child authority/
exception failures, rooted joint GC, independent-child draining and full slot reuse.
This candidate is not accepted or selected by ordinary product execution.

The preceding intrusive FIFO acquisition passed 33 normal and 33 ASan/UBSan tests,
with 54 authenticated pins/copies and source review approval. Its 541,628,523 generated
bytes remain explicitly leased to the successor for incremental correctness builds;
prior binary identities are retained and successor acceptance requires fresh ones.
Indirect/captured calls and native host effects remain pending. New-owner performance
is unknown; last measured product CPU/p95/throughput ratios remain 7.2007x/4.2844x/
0.1758x Node. Instruction FIFO rotation does not establish wall-clock fairness.

# Runnable owner redesign candidate — 2026-10-10

The runnable ring was replaced by an intrusive FIFO embedded in preallocated job
slots. Commit, notification admission and both Yield paths share one nonallocating
enqueue kernel. Release unlinks in constant time before changing generation or
destroying execution storage; cancellation now accepts Ready/Running/Waiting jobs.
Yield returns the job to the tail and requires another pop before execution.
Source review accepted queue/count ownership and the new fixture scope.

The 33-target normal/generated and ASan/UBSan acquisition is running in
[the exact-source directory](../plan/evidence/job-scheduler-queue-gates-1791620460293682000/validation.json).
Six scheduler queue/call/Await gates run before the full matrix. New cases cover
three distinguishable quantum1 jobs, head/middle/tail and single-entry removal,
capacity/stale-generation reuse, allocation-disabled successful queue mutations,
notification-admitted cancellation and shutdown. This candidate is not accepted
or selected for ordinary product execution. Internal async admission, indirect/
captured calls and native host effects remain pending. New-owner performance is
unknown; last measured telemetry ratios remain CPU 7.2007x, p95 4.2844x and
throughput 0.1758x Node. Instruction FIFO rotation is not a wall-clock latency claim.

# Nested scheduler dispatch correctness checkpoint — 2026-10-10

[Exact-source acquisition](../plan/evidence/job-scheduler-call-root-gates-1791619899958525000/validation.json)
passes 31 normal and 31 ASan/UBSan executables. Scheduler dispatch derives the
deepest job cursor, automatically enters admitted synchronous direct calls and
retires non-root Returns within one cumulative quantum. Actual call capacity/OOM
and leaf execution errors reject the root producer; Await/resume uses the deepest
cursor. Reference/generated fixtures cover record/Void results, 1/3/24 helper frames,
quantum1/128, collection between yields, capacity/segment OOM and authority/standard/
unknown exceptions. Runtime and corrected fixture source reviews accepted this scope.

Two failed predecessor fixtures remain retained: undefined SSA declaration counts
and missing immutable FunctionId tracing authority. Corrected heap code policy pins
the admitted program; execution signature checks and failure injection remain separate.
Fifty-three source pins/copies were authenticated. The bounded reused-build lease
chain ended, and 537,599,898 generated bytes were retired after exact handle checks,
with prior and final binary identities plus success/failure evidence retained.
Sanitizers cover C++ hosts/helpers, not emitted instructions; leak detection was disabled.

This does not establish round-robin scheduling: Yield currently retains Running
ownership. Internal async admission, indirect/captured calls, native effects and
ordinary product selection remain pending. Nested suspension itself is not accepted
by these direct-call fixtures. New-owner performance is unknown; last measured
telemetry product ratios remain CPU 7.2007x, p95 4.2844x and throughput 0.1758x Node.

# Nested-call normal gates passed — 2026-10-10

The corrected nested-call candidate passes all 31 normal executables, including
reference/generated nested dispatch, bounded quantum, stack-capacity/OOM and leaf
failure cases. ASan/UBSan gates are running in
[the exact-source directory](../plan/evidence/job-scheduler-call-root-gates-1791619899958525000/validation.json).
This is normal correctness evidence, not full sanitizer or product acceptance.

A second failed fixture acquisition exposed its missing immutable code-root policy:
quantum1 retains direct FunctionId roots, which joint GC correctly refuses without
an admitted code authority. The fixture now pins its CheckedComponentProgram in
ComponentCodePolicy and authenticates direct code leaves; shape/signature validation
and injected failures remain separate. Both predecessor failures and snapshots are
retained. Ordinary product selection and new-owner performance remain unverified.

# Nested scheduler fixture correction — 2026-10-10

The initial nested-call acquisition failed in full CFG admission before execution:
its fixture declared three SSA values even when a terminal body defined only its
parameter or a Void call had no result. Required counts are now 1 for a terminal
without fault instructions, 2 for a nonterminal Void call and 3 for the remaining
cases. Initial source snapshots, failure logs and disposition remain retained.
C++ review found this fixture defect and no runtime ownership/quantum blocker.
The corrected 31-target acquisition is running in
[the exact-source directory](../plan/evidence/job-scheduler-call-corrected-gates-1791619789335855000/validation.json).
This is not nested-dispatch or product performance acceptance.

# Nested scheduler dispatch candidate — 2026-10-10

Scheduler advance now derives the deepest frame from job storage, enters admitted
synchronous direct calls and retires non-root Returns within one shared instruction
quantum. Only root Return reaches producer completion. Actual call allocation/capacity
and execution failures route through producer rejection. Await/resume addresses the
current deepest frame rather than assuming the producer root. The 31-target normal
and ASan/UBSan acquisition is running in
[the exact-source directory](../plan/evidence/job-scheduler-call-gates-1791619654785726000/validation.json).
New gates cover record/Void results, 1/3/24 helper frames, bounded quantum, GC,
capacity/OOM and leaf authority/exception failures. This candidate is not accepted
or selected by ordinary product execution; performance remains unknown.

The preceding scheduler Await acquisition passed 29 normal and 29 ASan/UBSan
executables with 52 authenticated source pins/copies and source review approval.
Its 504,992,156 generated bytes remain explicitly leased to the nested-call successor
for incremental correctness builds; previous binary identities are retained and
rebuilt binaries require fresh identities. Products must be retired after the final
lease ends. Sanitizers cover C++ hosts/helpers, not emitted instructions; leak detection
is disabled. Last measured product ratios remain CPU 7.2007x, p95 4.2844x and
throughput 0.1758x Node; component correctness does not establish product parity.

# Scheduler Await integration candidate — 2026-10-10

Scheduler advance now issues an authenticated wait at actual Await boundaries,
parks the execution slot and resumes only after the notification pump authenticates
its domain, slot, generation, Waiting phase and exact token. Wait completion precedes
further instructions; actual issuance/resume failures use automatic producer rejection.
Cancellation releases Running/Waiting jobs, and shutdown releases queued and suspended
jobs. The 29-target reference/generated normal and ASan/UBSan acquisition is running
in [the exact-source directory](../plan/evidence/job-scheduler-await-gates-1791619249006160000/validation.json).
The candidate is not accepted yet and is not selected by ordinary product execution.
New-owner performance remains unknown; last measured telemetry ratios remain CPU
7.2007x, p95 4.2844x and throughput 0.1758x Node.

The preceding immutable-route acquisition passed 27 normal and 27 ASan/UBSan
executables; 51 source pins/copies were authenticated before implementation changed.
Its 446,027,616 generated bytes remain explicitly leased to this successor acquisition
for incremental correctness builds. Old binary identities are retained separately;
rebuilt binaries require new identities. Evidence is retained independently of these
products, which must be released when the successor no longer needs them.

# Automatic failure routing checkpoint — 2026-10-10

[Exact-source acquisition](../plan/evidence/job-automatic-failure-gates-1791617625988745000/validation.json)
passes 27 normal and 27 ASan/UBSan executables. Scheduler advance distinguishes
normal boundaries from rejected-task outcomes; only actual failed execution frames
trigger rejection. Finish automatically routes result-escape failure before slot
retirement. Invalid IDs and zero quantum leave Task state unchanged. Tests inject
authority rejection, bad_alloc, standard/unknown exceptions and diagnostic-copy
OOM through actual used function references, and verify automatic result OOM,
observer notification, stale IDs and GC in reference/generated execution. The
redundant manual scheduler rejection entrypoints were removed. Source review
accepted the routing and expanded gates. Fifty-one source pins/copies were
authenticated; 446,038,363 generated bytes retired with evidence/identities retained.
Sanitizers cover C++ hosts/helpers, not emitted instructions; leak detection was
disabled.

Await wake/resume routing, nested-call orchestration, native-effect integration
and ordinary product selection remain pending. These gates do not establish
complete product failure handling. New-owner performance is unknown; last measured
telemetry ratios remain CPU 7.2007x, p95 4.2844x and observed throughput 0.1758x Node.

# Explicit failure settlement checkpoint — 2026-10-10

[Exact-source acquisition](../plan/evidence/job-failure-settlement-gates-1791616308456273000/validation.json)
passes 27 normal and 27 ASan/UBSan executables. Task rejection accepts moved owned
diagnostics, and OutOfMemory failure is represented without allocating diagnostic
text during settlement. Job rejection requires an actual failed execution and exact
unsettled producer; scheduler rejection releases its execution slot afterward.
Tests cover allocation-disabled settlement/notification, diagnostic copy failure
atomicity, input/output aliasing, Await failure propagation and escaping-result OOM
in reference/generated execution. Source review accepted this explicit boundary.
Fifty-one source pins/copies were authenticated; 445,481,835 generated bytes were
retired with evidence and identities retained. Sanitizers cover C++ hosts/helpers,
not emitted instructions; leak detection was disabled.

Automatic dispatch failure routing, Await scheduling, nested calls, native hosts
and ordinary product selection remain pending. New-owner performance is unknown.
Previous telemetry product ratios remain CPU 7.2007x, p95 4.2844x and observed
throughput 0.1758x Node; correctness acceptance does not establish product parity.

# Scheduler admission correctness checkpoint — 2026-10-10

[Exact-source acquisition](../plan/evidence/job-scheduler-admission-gates-1791615342894655000/validation.json)
passes 26 normal and 26 ASan/UBSan executables. Bounded slot reservation precedes
child preparation; commit publishes the Task, advances the parent and queues the
child without allocation. Tests exercise duplicate commit/preparation, full capacity,
foreign reservation/parent threads, frozen mutation rejection, prepared/admitted
roots, parent retirement, actual child Return, result lifetime, stale identities,
explicit cancellation and reservation lifetime beyond scheduler shutdown in
reference and generated execution. Source review accepted the thread-first and
null-context corrections. Fifty source pins/copies were authenticated and
440,049,663 generated bytes retired with identities/evidence retained. Sanitizers
cover C++ hosts/helpers, not emitted instructions; leak detection was disabled.

Await routing, nested-call orchestration, execution-error rejection, native hosts
and ordinary product selection remain incomplete. The new owner's performance is
unknown. Previous telemetry product ratios remain CPU 7.2007x, p95 4.2844x and
observed throughput 0.1758x Node; this checkpoint does not establish product parity.

# Async call preparation checkpoint — 2026-10-10

[Exact-source acquisition](../plan/evidence/job-async-preparation-final-gates-1791614447955555000/validation.json)
passes 26 normal and 26 ASan/UBSan executables. Actual pending direct async calls
prepare independent child jobs, copy canonical parameters, inherit program/service
owners and bind producer Tasks while leaving parent destinations/cursors untouched.
The opaque preparation is not runnable and owns cancellation when abandoned. Tests
cover record/Void calls, twenty-four allocation budgets, unchanged parent state,
foreign/frozen root rejection and child-only GC after parent frame retirement in
reference and generated execution. Source review accepted both corrections. Initial
private-access build failure and incorrect pending-Effect test expectation are
retained as failed evidence. Forty-nine source pins and copies were authenticated;
451,607,270 generated bytes were retired with identities preserved. Sanitizers cover
C++ hosts/helpers, not emitted instructions; leak detection was disabled.

Scheduler capacity reservation, atomic caller publication/queue admission, execution
failure propagation, capture/native hosts and ordinary product selection remain
pending. New-owner performance is unknown. Last measured telemetry product ratios
remain CPU 7.2007x, p95 4.2844x and observed throughput 0.1758x Node; this correctness
checkpoint does not establish product performance progress or completion.

# Cross-job argument preparation checkpoint — 2026-10-10

[Exact-source validation](../plan/evidence/job-cross-transfer-corrected-gates-1791613428547265000/validation.json)
passes 24 normal and 24 ASan/UBSan executables. The shared staged transfer kernel
supports distinct job storage with exact canonical/reference ownership and dual
lexical guards. Tests establish allocation-disabled successful transfer, unchanged
visible destinations on partial/duplicate/type failures, frozen/stale/foreign owner
rejection, zero-width values and destination-only managed-reference GC retention.
The synchronous call/return regression matrix also passes. Source review accepted
the corrected call-site migration; the cancelled predecessor remains retained.
Forty-eight source pins and copies were authenticated; 413,169,055 generated bytes
were retired with binary identities retained. Sanitizers cover C++ hosts/helpers,
not emitted code, and leak detection was disabled. Actual async call preparation,
scheduler commit and native/product integration remain pending. New-owner performance
is unknown; prior telemetry ratios remain CPU 7.2007x, p95 4.2844x and observed
throughput 0.1758x Node. This is correctness acceptance, not product parity.

# Root producer correctness checkpoint — 2026-10-10

Job-owned async root results pass 24 normal and 24 ASan/UBSan executables in
[the exact-source acquisition](../plan/evidence/job-producer-corrected-gates-1791612740455097000/validation.json).
Producer Task roots survive settlement until root retirement; owned results survive
stack release. Source snapshots were authenticated and 414,733,970 generated bytes
retired. Sanitizers cover C++ hosts/helpers, not emitted code; leak detection was
disabled. Parent async admission, preparation OOM, failure propagation, scheduler
and native hosts remain pending. The new owner is not selected by ordinary product
execution; its performance is unknown. Previous product CPU/p95/throughput ratios
remain 7.2007x/4.2844x/0.1758x Node for the fixed telemetry workload.

# Await correctness checkpoint (2026-10-10)

The C++ job owner pins its Task store and keeps wait notifications inline. It authenticates dequeued notifications, checks terminal Task state and publishes directly before entering the resume block. Twenty-four normal and twenty-four ASan/UBSan gates passed the [final acquisition](../plan/evidence/job-await-corrected-gates-1791611786939212000/validation.json), covering immediate resume GC, multiword results, terminal states, same-site replay rejection and cancellation. Source archives were authenticated and generated products retired. Scheduler, async producer/capture/native host/result orchestration and complete product selection remain pending. New-owner startup/CPU/p95/throughput are unknown; component gates do not satisfy performance acceptance.

# Module state correctness checkpoint (2026-10-10)

The new C++ module storage retains typed globals and validation scratch once per session. Job global completion authenticates pending instructions, publishes directly and advances only after success. Twenty-one normal and twenty-one ASan/UBSan gates passed the [final acquisition](../plan/evidence/job-module-final-gates-1791611207873407000/validation.json). Source archives were authenticated and products retired. Initializer orchestration and complete session singleton/root-chain integration remain pending, along with Await/capture/native host/result lifecycle. This owner is not yet selected by ordinary product execution; new-owner startup/CPU/p95/throughput are unknown. Component correctness is not performance acceptance.

# Latest allocating job checkpoint (2026-10-10)

The C++ job owner completes admitted allocating String/Array kernels at authenticated pending Effects. One capacity retry is allowed; persistent shortage fails terminally. Twenty normal and twenty ASan/UBSan component/regression gates passed the [final acquisition](../plan/evidence/job-array-failure-gates-1791610300168936000/validation.json), including OOM, oversized split, invalid dynamic/fixed array updates and collection retention. Source archives were verified and products retired. This owner remains outside ordinary product selection; module globals, hosts, indirect/capture/task/result lifecycle and complete application qualification remain pending. New-owner performance is unknown. Sanitizers cover hosts/helpers, not generated code; leak detection was disabled.

# Latest component checkpoint (2026-10-10)

The C++ job owner shares lexical typed value access with nonallocating aggregate
and String kernels in reference and generated execution. Nineteen normal and
nineteen ASan/UBSan component/regression gates passed in the
[exact-source acquisition](../plan/evidence/job-shared-kernel-corrected-gates-1791608608773522000/validation.json).
Source copies were verified and generated products retired. This owner is still
outside ordinary product selection. Allocating kernels, indirect/capture/task
lifecycle and complete application qualification remain pending. No new owner
performance result is available. Sanitizers cover C++ hosts/helpers, not generated
instructions; leak detection was disabled.

# VJ Current Direction and Source State

Date: 2026-10-02
Status: Source-inspected documentation reference; no runtime, release, or performance requalification.

Historical snapshot: the product ownership and legacy-default statements below were superseded by the [2026-10-05 C++ legacy execution retirement](../completed/vj-cpp-legacy-execution-retirement-2026-10-05.md). They describe the October 2 source generation, not the current build graph.

## October 10 job native invocation foundation checkpoint

Job frames now invoke the retained generated catalog directly using their own
stable storage and inline cursors. Program/code ownership resides in the job;
per-call cursors reference it. Fifteen normal and fifteen ASan/UBSan gates pass,
including actual generated calls, real ValueStore GC, exceptions, catalog identity
and existing baseline/code-memory regressions. Sanitizers cover C++ hosts/helpers,
not emitted instructions; leak detection was disabled. Evidence:
[final gate receipt](../plan/evidence/job-native-accepted-gates-1791606762668177000/validation.json).

This is unintegrated execution-owner migration. Shared aggregate/String helpers,
indirect/capture/async and task/result owners remain required. Ordinary-product
correctness/performance have not been requalified for this generation. The following
checkpoints describe preceding migration stages and product measurements.

## October 10 job cursor and collection foundation checkpoint

Job frame records now own synchronous call state and admitted scalar/local/phi
execution cursors. Bound call completion requires an executed Return. Collection
acquisition automatically prunes dead values using admitted cursor root maps.
Cyclic phi-edge root analysis was corrected to kill all simultaneous definitions
before adding predecessor uses. Eleven normal and eleven ASan/UBSan component
gates pass, including actual cyclic-loop collection and real ValueStore call/result
retention and dead-local reclamation. Evidence and generated-product retirement:
[exact-source receipt](../plan/evidence/job-cursor-gc-gates-1791605761114523000/validation.json).

The job owner is not yet connected to ordinary product execution. Native helpers,
generated code, captures, indirect/async/task and result escapes remain required.
The common root-analysis change is not a newly qualified product generation;
ordinary-product correctness/performance require fresh acquisition. The following
measured storage checkpoint describes the preceding product only.

## October 10 admitted storage dimension checkpoint

Frame layout admission now retains immutable component/flag/traversal dimensions;
frame construction consumes them without a repeated range scan. Six normal and
six ASan/UBSan frame/call/activation/spawn/callback/storage gates, fifteen ordinary
source/build/artifact checks and exact uncalled semantic rejection pass. New
job-owned stable storage, pair borrowing and frozen visitation are foundations
only; production typed frames and per-frame ownership are not yet replaced.

Three unchanged uninstrumented telemetry rounds yield source CPU median
0.205407 ms/valid response, median paired Node ratio 7.2007; p95 ratio 4.2844
and observed throughput ratio 0.1758. All 1,650,995 load responses passed replay.
CPU/p95/throughput floors remain unmet. Compared with the preceding acquisition,
source CPU is 1.83% lower and Node is 1.73% lower; no causal improvement or material
relative-gap reduction is claimed. Full filesystem coldness, separate listen
readiness, Node capacity, representative breadth and other platforms remain open.
See the scoreboard and job-owned storage contract for custody and migration scope.

The following resolved-operation checkpoint is the preceding generation.

## October 10 resolved operation checkpoint

Ordinary macOS ARM64 source/artifact admission now constructs program-owned
immutable operation catalogs. Generated helpers receive exact retained plan
pointers; native/reference synchronous execution shares resolved kinds and
operand spans. String static signatures/result categories bind before effects.
Native record projections directly check initialization, dynamic index and exact
selected child/result identity before complete overlap-safe copy and commit.
Deferred failures preserve cursor, quantum and semantic error ownership. Rust
is unchanged; this is not complete execution, language or platform replacement.

Twelve normal and twelve independent CMake ASan/UBSan targets, fifteen ordinary
source/build/artifact checks and invalid uncalled-body rejection pass. Three
uninstrumented 15-second rounds per lane measure source CPU 0.209244 ms/valid
response (7.21× paired Node), 24.95% below the preceding projection generation.
Observed throughput rises 32.11% and p95 falls 13.55%. CPU/p95/throughput gates
remain unmet. Source startup medians are higher, with narrowly overlapping old/new
ranges; no startup improvement is claimed. Full coldness/listen readiness, Node
capacity, representative breadth and other ports remain unaccepted. Further typed
lowering, constructor validity, allocating/indirect host and managed-call ownership
work remains. See the [current scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md)
and [resolved operation contract](vj-resolved-operation-execution-2026-10-10.md).

The following projection checkpoint describes the preceding generation.

## October 10 canonical projection checkpoint

Ordinary macOS ARM64 execution now preserves canonical validity through lexical
record/variant/optional projections and type-preserving movement. Evidence binds
exact physical borrow, mutation epoch and canonical semantic identity; writes
invalidate earlier views. Dynamic alternatives and exact destination shapes are
checked before commit. Foreign/synthesized words retain full admission. The
private evidence constructor normalizes equivalent raw child nodes; a product
database-write failure exposed and verified this correction. Rust is unchanged.

Twelve normal and twelve independent CMake ASan/UBSan targets, fifteen ordinary
source/build/artifact checks and invalid uncalled-body rejection pass. Three
uninstrumented telemetry rounds per lane measure source CPU 0.278816 ms/valid
response (9.82× paired Node), a 2.29% reduction. CPU/p95/throughput gates remain
unmet; Node capacity, filesystem coldness/listen readiness, other ports and full
representative acceptance remain open. Further value-flow plans/producers and
managed execution ownership need measured redesign; this is not full replacement
acceptance. See the [current scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md)
and [value-flow contract](vj-canonical-value-flow-2026-10-10.md).

The following synchronous checkpoint describes the preceding generation.

## October 10 shared synchronous execution checkpoint

Ordinary macOS ARM64 execution now keeps pooled literal, inline record, tagged,
nonallocating array and nonallocating String operations inside one canonical
execution borrow. One session-owned binding serves native/reference execution
and all activation routes. Host routing uses exact module and ordinal identity.
Allocating operations, IO, source callbacks and suspension retain their required
capacity/collection/effect owners. Native effect handoff through reference execution
remains pending replacement with typed exits. Rust sources were not changed.

Eleven normal and eleven independent CMake ASan/UBSan targets, fifteen ordinary
source/build/artifact checks and invalid uncalled-body rejection pass. Three
uninstrumented 15-second rounds per lane measure source CPU 0.285365 ms/valid
response, 25.08% below the preceding baseline and 10.02× paired Node. The CPU
and p95 gates still fail; throughput is below the target and Node capacity remains
unqualified. Startup ranges overlap; true coldness/listen readiness remain unknown.
Paired diagnostic advance counts fall approximately 86.71%, supporting a material
operation-granularity cost without proving the full remaining cause. See the
[current scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md) and
[synchronous ownership contract](vj-synchronous-execution-granularity-2026-10-10.md).

The following baseline checkpoint describes the preceding generation.

## October 10 ARM64 baseline checkpoint

The ordinary macOS ARM64 root Zig and CMake products now admit one canonical
`ComponentBaselineCode` catalog in the component session before source effects.
Root/initializer, synchronous/asynchronous child and request callback activations
retain that same exact-program owner. Scalar operations, canonical copies, phi and
branches execute directly over the multiword frame. Synchronous builtin/effect
boundaries still return through the kernel; the native handoff currently reenters
reference execution for the boundary instruction and is explicitly pending
replacement. Historical `CompiledContinuationOwner` frame conversion is not used.
Other ports have not passed this new emitter's acceptance.

The current evidence includes ten normal and ten independent CMake ASan/UBSan
targets, fifteen ordinary source/build/artifact checks and invalid uncalled-body
rejection before effects. Root Zig sanitized CLI acceptance remains unavailable.
Three 15-second telemetry rounds per source/artifact/Node lane pass response
qualification and independent replay. Source CPU is 0.380886 ms/valid response,
13.39× paired Node; the 2× gate fails. The improvement against the preceding
version is 4.56%, insufficient to explain the remaining gap. True filesystem-cold
startup, Node capacity and broader language/platform/release acceptance remain open.

See the [current scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md),
[native invocation contract](vj-component-native-invocation-2026-10-10.md) and
[next synchronous ownership design](vj-synchronous-execution-granularity-2026-10-10.md).
The earlier facade checkpoint below remains evidence for its older generation.

## October 10 component facade checkpoint

The ordinary C++ source, artifact and build-run entries now freeze one
`CheckedComponentProgram` and create `ComponentProductSession`. Public execution
returns an opaque retained typed result, replacing the single tag/payload ABI.
Frontend owners retire before source effects. Output, SQLite profile and source
directory identity propagate through the common execution boundary. Runtime
failure is terminal. The obsolete `CheckedProgramSession` facade has been
removed from maintained source; its artifact regression case now uses
`CheckedComponentProgram` and `ComponentProductSession`. The obsolete C++
incremental-source `CheckedSourceSubmission`, `ExecutionSession`, and
`SessionExecutionSlots` owners have also been removed after their isolated
regression tests were retired. The Rust `ExecutionSession` trait is a separate
Cargo scope and is not part of the maintained C++ product path.
The retired `StrategyCallExecutor` implementation, header, and strategy-only
tests have also been removed; no maintained C++ source references that
selector family.
Build strategy labels still describe build configuration, not a second component
execution selector. See [typed product ownership](vj-typed-product-session-2026-10-10.md).

The component product graph now also excludes the retired project-owned C++
crypto facades (`crypto_mbedtls`, `crypto_jwt`, and `crypto_third_party`).
Crypto operations for the maintained product are owned by the component host
executor; the generic build helper retains an explicit opt-in for legacy tools
that still require those facades. The same product graph excludes the legacy
`modern_uuid` bridge because UUID generation is implemented by the component
host with libsodium. This removes accidental duplicate owners and keeps the
product link graph aligned with the selected runtime.

`component-ordinary-cli-1791577766562262000` accepted fifteen ordinary source/build/
artifact checks and rejection of an invalid uncalled body before output.
`component-ordinary-http-qualification-1791577919655486000` and
`component-ordinary-artifact-http-1791578019209377000` accepted 26 HTTP contracts per
source/artifact/Node lane and normal shutdown. Four normal and four ASan/UBSan
product/result suites pass. These gates do not establish all stdlib or language
coverage. The older artifact regression still exercises crypto, Markdown and
rate-limit contracts that need separate canonical Host coverage verification.
Node-relative performance and full replacement acceptance remain separate gates.
The October 2 tables below are historical and must not be used to describe the
current ordinary owner.

## Authority

The [accepted agent-first direction](vj-agent-first-direction-2026-10-02.md)
owns product priorities and functional change review. Backend services and
automation tools are the first workloads. Foundations precede ecosystem expansion.
The [repository rules](../../AGENTS.md) govern work scope and verification.
Complete static checking before user-visible effects remains the selected
[semantic timing rule](vj-semantic-validation-timing-decision-2026-09-27.md).
Detailed dated decisions retain their explicit scope; the newest filename or
an implementation's existence is not authority to change language policy.

## Implementation scopes reconciled

| Scope | Inspected source | What this proves |
| --- | --- | --- |
| Existing product build | [Makefile](../../Makefile), [guarded wrapper](../../scripts/maintenance/vj_build.sh), [options](../../build/options.zig) | Make build/test targets invoke the guarded Zig wrapper. The canonical product accepts only `component-runtime`; the standalone CMake strategy matrix is retired. |
| C++ selected-product path | [launcher](../../src/main.cpp), [runtime build](../../build/runtime.zig), [product runner](../../engine/cpp/src/cpp_product_runner.cpp) | With the selected `component-runtime` build, the launcher freezes one `CheckedComponentProgram` and enters `ComponentProductSession`; the ordinary path no longer calls the legacy `CheckedProgramSession` facade. This proves source routing and ownership selection only, not complete language coverage or performance acceptance. |
| Rust experimental/replacement scope | [Cargo manifest](../../engine/Cargo.toml), [Rust driver](../../engine/src/main.rs) | A separate Rust package/binary and solution features exist. The September Rust decision documents this owner; it does not describe every binary built by the root Makefile. |
| Package identity policy | [package decision](vj-package-resolution-decision-2026-09-27.md), [workspace manifest](../../vj.json) | The selected manifest-v1 policy and workspace members are explicit. Remote distribution, lockfile behavior, and all product resolver paths cannot be inferred from this policy. |
| Existing C++ package resolution | [resolver header](../../src/module/package_resolver.hpp), [resolver implementation](../../src/module/package_resolver.cpp) | The source exposes a compilation-session root owner and an npm-style filesystem resolver. It must not be presented as already implementing every manifest-v1 policy. |
| Existing package CLI | [package CLI](../../src/package/vjpm.cpp) | An auxiliary CLI implementation exists. This is not proof of a public registry or a certified installer. |
| VJBlog application path | [API entry](../../vjblog/api.vj), [typed schema owner](../../vjblog/src/db/schemaTyped.vj), [route table](../../vjblog/src/api/applicationRoutes.vj) | The API, migration, and publish worker use typed database capabilities and the component runtime. The API performs read-only schema validation; `migrate.vj` remains the sole schema/seed owner. A reachable import audit from `api.vj` found 20 VJBlog files and no legacy repository/schema/support owner. This is a cutover result, not full product or Node-relative performance acceptance. |
| Editor/application surfaces | [editor manifest](../../vscode-vj/package.json), [VJBlog entry](../../vjblog/api.vj) | These source products exist; editor support and complete VJBlog feature coverage require version-specific evidence. |

The Rust/Cargo decision and C++ source path are different scopes. Neither this
cleanup nor the new product direction makes a new permanent host/build selection.
Future architecture proposals must state the owner being changed and reconcile
applicable accepted decisions explicitly. Avoid presenting historical Rust
coverage gaps as current C++ gaps, or C++ results as Rust acceptance.

## Capabilities and evidence limits

Dated implementation records describe their own binaries, fixtures, and workloads.
A passing public-read benchmark does not prove authentication, writes, full language
coverage, source-free artifacts, other platforms, or complete lifecycle behavior.
Missing historical evidence is explicitly marked unavailable instead of replaced
with a different result. Current performance and release readiness require fresh,
applicable evidence; this page makes no new support or speed claims.

Older reference/manual examples are historical until admitted to a version-specific
verified example set. The checked-in source includes mechanisms and tests for more
than one path; do not combine their feature lists into a single support promise.
No new examples were promoted to verified in this documentation cleanup.

## Next semantic work

Reconcile values/sharing, errors, task lifecycle, and resource release into coherent
contracts before adding features. Existing records are inputs, not instructions to
invent replacement rules here. Open decisions include shared mutation, failure and
cancellation propagation, deterministic resource cleanup, interoperability, stable
machine diagnostics, package/toolchain compatibility, and deployment artifacts.
These are language-development work, distinct from completing documentation cleanup.

## Navigation and maintenance

Use the [documentation index](../README.md), [cleanup plan](../plan/vj-documentation-cleanup-2026-10-02.md),
and audit report (unavailable retained target: `../completed/vj-documentation-reconciliation-audit-2026-10-02.md`).
Historical bodies are retained for evidence with applicability notices. They cannot
resume retired queues. New current guidance must cite actual owners and distinguish
source inspection from executed acceptance.

## Replacement product correctness checkpoint (2026-10-12)

The complete VJ Blog GA gate and the maintained Express-shaped HTTP cutover
gate passed with the guarded C++ component product. The GA gate covered build,
package invalidation, cycle rejection, database lifecycle, publish worker and
loop, host effects, real HTTP, JWT security, and the Linux-container client.
The HTTP gate covered retired-import inventory, representative request and
response semantics, asynchronous route settlement and rejection, and captured
middleware dispatch. The detailed command boundary is retained in
`docs/plan/evidence/replacement-correctness-gates-20261012/`.
These gates close representative replacement correctness only; full language,
standard-library, platform, and Node.js performance acceptance remain open.

## Coordinated tier contract checkpoint (2026-10-12)

The component tier gate now passes with one immutable checked-program owner for
interpreter, native baseline, AOT publication, native promotion, optimized
publication, trace preparation, and asynchronous JIT publication. The gate also
covers product-session lifecycle and allocation-failure cleanup. A stale test
assertion that rejected the valid AOT optimized publication was removed at the
owning contract boundary. Evidence is retained in
`docs/plan/evidence/component-tier-contract-20261012/`. This closes tier
correctness, not performance acceptance.

## Mature mechanism and startup-boundary checkpoint (2026-10-12)

The non-async redesign now has an explicit mechanism map covering package
metadata, dependency invalidation, value representation, tier promotion, native
code ownership, memory/resource ownership, typed failure, cancellation, and
tooling. These decisions are recorded in
`docs/design/vj-mature-runtime-mechanism-map-2026-10-12.md`.

The next owning boundary is authenticated artifact hydration. The current
instrumented VJ Blog artifact path still validates an image and then rebuilds
value layouts, function layouts, frame/block plans, operation plans, and call
site structures. That reconstruction is the dominant startup cost observed in
the latest Debug run; it is independent of the async scheduler and HTTP
dispatch path. The replacement must retain fail-closed validation while
adopting immutable serialized execution metadata through bounded views and only
relocating process addresses and host capabilities. No Node.js comparison is
claimed by this checkpoint.

The first part of that boundary is implemented: artifact hydration now aliases
the authenticated `CheckedTypeGraph` retained by `CheckedSourceProgram` into
`CheckedValueLayouts` instead of copying the complete graph. The component tier
gate remains green after this change. Evidence is retained in
`docs/plan/evidence/artifact-graph-alias-20261012/`; the remaining per-function
hydration costs are still open.

The next slice also removes a duplicated artifact representation: execution
image operations now retain ABI operand records directly, and hydrated plans
borrow them while the component retains the authenticated image owner. This
eliminates the prior per-operation conversion vector. The component tier gate
passes after the change; a performance improvement remains unclaimed until a
fresh compatible ordinary artifact run is captured.

A compact block-edge table was tested against the same artifact workload. It
changed frame/block hydration from `26.416 ms` to `26.218 ms`, within noise, so
the experiment was removed and is retained only as negative evidence. The
remaining target is direct adoption of authenticated frame/layout metadata.

## Artifact startup root-cause checkpoint (2026-10-12)

The current VJ Blog API artifact was rebuilt and launched through ordinary
`vj run`. It reached `/health` successfully and exited cleanly after SIGTERM.
The listener-ready trace elapsed time was `448.981 ms`; complete artifact load
was `401.430 ms`. The largest measured hydration phases were value layouts
(`84.660 ms`), function layouts (`40.166 ms`), frame/block plans (`26.416 ms`),
and operation plans (`12.534 ms`). The raw trace and reproduction context are
retained in `docs/plan/evidence/artifact-startup-root-cause-20261012/`.

The source-to-artifact path also exposed a package identity defect: relocated
installed stdlib symbols such as `trim` were not matching the external function
map and were incorrectly rejected as outside the checked definition graph. The
owner boundary now matches the authenticated module stem and callable name,
then the artifact rebuild succeeds. This is a correctness fix, not a
performance claim.

The full VJ Blog GA gate passed after these changes, including clean-machine
startup, package invalidation, schema lifecycle, worker lifecycle, host effects,
real HTTP, JWT security, and the Linux client build. This confirms product
correctness for the covered scope; startup and steady-state Node.js parity are
still open.

The frame-image overlap validator was then redesigned from quadratic pairwise
checking to sorted interval validation. A fresh artifact run reduced
frame/block hydration from `26.218 ms` to `8.725 ms`, artifact load from
`404.073 ms` to `387.929 ms`, and listener-ready elapsed time from `452.441 ms`
to `436.820 ms`. This is a VJ-only measured improvement; Node.js ratios remain
unknown until the complete replacement benchmark gate is eligible.

The next trace split the former value-layout attribution and identified the
actual dominant owner: `cpp.restore.linked-program.metadata` spent `81.237 ms`
copying authenticated package, body, and relocation hash tables into a second
runtime owner. Artifact hydration now retains the immutable authenticated
metadata through shared ownership and builds only the function-index view.
The reverse index also makes per-function index conflict checks O(1).

A fresh ordinary artifact run measured linked metadata ownership at `0.013 ms`,
function-index bindings at `0.603 ms`, complete artifact load at `312.761 ms`,
and listener readiness at `364.494 ms`. Compared with the immediately prior
compatible run (`395.591 ms` artifact load and `445.552 ms` listener ready),
this removes about `83 ms` from VJ artifact startup. It is a VJ-only result;
Node.js parity remains unmeasured. The raw trace is retained in
`docs/plan/evidence/artifact-startup-root-cause-20261012/`.


The post-cutover hydration trace further splits the remaining function cost:
frame restore `7.634 ms`, block plans `1.615 ms`, operation restore `3.799 ms`,
and native-instruction decode `8.295 ms`. The next target is direct adoption of
a validated native instruction representation, while retaining cross-table slot
checks and fail-closed rejection.

The native tier now uses one `ComponentNativeInstruction` representation for
source publication, authenticated image storage, and runtime access. Image
hydration validates slots against the retained frame and borrows the immutable
image vector instead of constructing a second instruction vector. A fresh run
measured native decode/validation at `5.946 ms`, artifact load at `309.056 ms`,
and listener readiness at `360.350 ms`. Component and VJ Blog GA gates pass
with this change; Node.js parity remains unmeasured.

The artifact table reader now uses bounded native-endian loads for 32/64-bit
fields with a portable big-endian fallback. The wire format and validation
rules are unchanged. A fresh run reduced table decode from `27.669 ms` to
`20.732 ms`, artifact load from `309.056 ms` to `298.983 ms`, and listener
readiness from `360.350 ms` to `349.720 ms`. The artifact was 9.5 MB and its
file-read plus integrity pass remained `51.242 ms`.

Artifact file loading is now split into allocation, I/O, and digest evidence.
The former 9.9 MB `std::vector<uint8_t>::resize` zero-fill was the dominant
part of the `52.221 ms` file-read phase; actual I/O was `0.706 ms` and hashing
was `3.226 ms`. The loader now uses a bounded uninitialized input buffer whose
lifetime covers decode. A fresh ordinary run measured file-read at `3.768 ms`,
artifact load at `217.558 ms`, and listener readiness at `266.468 ms`. All
artifact bounds and integrity checks remain fail-closed.

Detailed artifact decode tracing found linked metadata validation was still
quadratic: each relocation scanned the complete relocation vector for duplicate
caller/instruction identities. A hashed relocation-key set now preserves the
same fail-closed rejection in O(1) per record. A fresh run reduced linked
metadata decode from `80.787 ms` to `2.606 ms`, artifact load from `219.965 ms`
to `144.772 ms`, and listener readiness from `270.171 ms` to `196.221 ms`.

The artifact codec readers now use bounded native-endian loads for 32/64-bit
fields on little-endian targets, with explicit big-endian conversion. This
removes per-byte integer reconstruction from the function-certificate,
execution-image, native-image, and linked-codec readers without changing the
little-endian wire format or fail-closed validation. A fresh ReleaseFast
checked-artifact run measured function-certificate decode at `0.902 ms`,
execution-image decode at `0.981 ms`, native-image decode at `0.335 ms`,
linked-metadata decode at `0.235 ms`, artifact load at `11.311 ms`, and
listener readiness at `15.087 ms`. This is not directly comparable with the
earlier Debug traces and does not establish Node.js parity. The raw trace is
`docs/plan/evidence/artifact-startup-root-cause-20261012/api-startup-trace-after-codec-read-fast.jsonl`.

## 2026-10-12: package-closure caller authentication guard

The component package closure is authoritative for direct-call relocation
validation. A direct site with a package-local target but without an
authenticated caller identity is now rejected instead of bypassing both the
closure validator and the legacy fallback. ReleaseFast rebuilt successfully,
and the complete VJ Blog GA gate passed after the change. This closes a
correctness boundary; it is not a Node.js performance result.
