# Execution Solution Benchmark Stages

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28; current C++ status updated 2026-09-30.

Current status: C++ A–E have separate build selections and execute a checked
synchronous source subset through the ordinary command. Record and string
semantics have cross-strategy source evidence. Typed array construction is
normalized at the compiler boundary; array execution, production application
hosts and source async integration remain incomplete. All full-application
startup and runtime performance metrics are Unknown. Rust implementation work
is excluded until all completed C++ strategies have qualified comparative results.

Historical checkpoint (2026-09-29; not current C++ performance evidence): Rust B's matched 16-route block-loop result is 2.033x Node CPU per valid response (95% CI 1.994–2.060) in a fresh 10-pair control; two earlier 16-route windows measured 2.014x and 2.027x. The new interval straddles the 2x CPU threshold, so the CPU gate remains Unstable at the threshold, with the point estimate above target. A previously reported 1.920x result used only three routes and cannot be compared with or substituted for the 16-route score. Static-route-index treatment and its same-window control also used those three routes; their within-window result is scoped to that slice. The matched 16-route B score is now updated below. These route-slice results do not establish full-application equivalence. Rust A has constrained suspend/resume CFG support but lacks application-wide semantic coverage; its latest full Release library run passed 223/226 tests, while its last recorded CLI run passed 14/68 and has not been rerun after the current slice. Checked function identities propagate through local stores, loads, same-target phis, and known direct-call arguments into function-typed parameters; mutable locals with multiple known targets dispatch among synchronous, non-capturing functions with supported signatures. Safepoint liveness now drives generated stack-linked root records at supported synchronous calls and source-string allocation helpers, and the host thunk snapshots linked records. Immutable string literals lower through owner-scoped handles into typed host-call arguments. A shared execution-owner closure constructor now validates typed capture layouts and passes forced-collection root tests, but generated `MakeClosure` lowering and invocation are still unsupported. Arbitrary dynamic results and generated-code survival across forced collection are not yet supported or proven. Indexed callables, module globals, dynamic aggregates, and non-scalar continuations remain unsupported. Rust C passes 202 library, 1 binary, and 60 CLI tests, but the representative workload has recorded zero JIT promotions; Rust D–E remain unimplemented. C++ A–C each have standalone build selections and partial implementations; D has a guarded loop-trace prototype; E now emits and links a whole-program host object in an independent CMake test executable. None of the five C++ strategies is connected to the representative ordinary `vj run` workload, and none has a qualified product benchmark. A compile-time `ExecutionSession` factory gives each Rust backend a run-lifetime owner. The required full session boundary and migration order are recorded in the [native baseline design](../design/vj-typed-cfg-native-baseline-and-value-architecture-2026-09-28.md).
Owner: C++ execution solution comparison.

Rust A already has native child-Task creation and scalar continuation spills.
Native CFG values are still lowered as `i64`; resolved function values carry
checked declaration IDs through locals and same-target phis. Mutable locals
with multiple statically known targets now lower to checked function-ID branch
dispatch for synchronous, non-capturing Int/Bool functions. Product tests cover
two-target dispatch through the ordinary CLI. This is not general dynamic call
support: indexed array values, closures, aggregate helpers, module globals, and
non-scalar continuations remain unsupported. VJBlog needs general callable and
value semantics in `std.httpRouter`, so the ordinary route gate still fails
before serving. The current design direction is typed scalar registers plus
session-owned handles for managed values and closures, with a signature-safe
indirect-call mechanism. No A performance result is qualified.
The `NativeBaselineSession` now owns one `Interpreter`, so module state,
host-link ownership, tasks, cancellation, callback completion, and the host
event pump have one run-lifetime owner. A native entry can return a checked
`Task<T>` and use the same root completion pump as the interpreter. A focused
test verifies this path and that the host is linked once. The backend now emits
a constrained CFG `Suspend`/`ResumeValue` state machine. Its generated native
continuation is owned by the shared scheduler, which validates the dependency,
parks the activation, and resumes it when the host Task settles. Product-path
tests for `await fetch()` and warm-artifact replay pass. The full VJBlog route
workload remains unsupported and unmeasured; A's performance metrics remain
Unknown.

## Purpose

Build and compare five execution strategies (A–E) from the [solution review](../design/vj-execution-bottleneck-solution-review-2026-09-28.md), completing and comparing all five C++ variants before deciding whether any Rust implementation is needed. Rust is a conditional second stage, not a parallel ten-entry matrix: enter it only if every C++ strategy has passed the same full-equivalence benchmark gates and none shows a repeatable, statistically supported improvement on the target metrics. If any C++ strategy demonstrates such an improvement, continue improving and validating the C++ track; do not start its Rust counterpart. Stage 0 is the shared reference baseline, not a solution variant. Every C++ implementation must have a distinct compile-time selection, ordinary `vj run vjblog/api.vj` execution, semantic and response-contract gates, a verified binary identity, and raw benchmark evidence before it can be judged effective. Existing Rust measurements remain historical evidence and do not count as execution of the conditional Rust stage.

## C++ implementation stage (first)

The C++ variants must implement the same A–E strategy contracts against the
replacement checked-program boundary. Existing `src/vm/` interpreter, baseline,
mid-tier, and LLVM code belongs to the legacy product and is behavioral or
profiling evidence only; it does not count as a replacement variant because it
does not consume the replacement typed CFG through the selected strategy
boundary. Do not wire it in as a permanent compatibility backend.

| Variant | Strategy | C++ compile-time selection | Current execution scope | Qualified application result |
| --- | --- | --- | --- | --- |
| A | Native baseline | Product `zig build vj-compiler -Dcpp-solution=cpp-native-baseline`; standalone CMake `-DVJ_EXECUTION_SOLUTION=cpp-native-baseline` | Partial: LLVM ORC compiles the checked synchronous program. Common source coverage includes checked synchronous calls, scalar/string operations, nullable strings and records. Complete application hosts, typed source arrays and source async execution remain incomplete. | Unknown |
| B | Typed-slot interpreter | Product `zig build vj-compiler -Dcpp-solution=cpp-typed-slot-interpreter`; standalone CMake `-DVJ_EXECUTION_SOLUTION=cpp-typed-slot-interpreter` | Partial: Typed slots execute the checked synchronous program; standalone continuation and closure capabilities do not yet establish source async coverage. Common source coverage includes checked synchronous calls, scalar/string operations, nullable strings and records. Complete application hosts, typed source arrays and source async execution remain incomplete. | Unknown |
| C | Tiered JIT | Product `zig build vj-compiler -Dcpp-solution=cpp-tiered-jit`; standalone CMake `-DVJ_EXECUTION_SOLUTION=cpp-tiered-jit` | Partial: Interpreter entry with invocation-driven native promotion; source tests alone do not establish promotion. Common source coverage includes checked synchronous calls, scalar/string operations, nullable strings and records. Complete application hosts, typed source arrays and source async execution remain incomplete. | Unknown |
| D | Trace JIT | Product `zig build vj-compiler -Dcpp-solution=cpp-trace-jit`; standalone CMake `-DVJ_EXECUTION_SOLUTION=cpp-trace-jit` | Partial: Interpreter with guarded hot-loop traces; host helpers remain trace boundaries. Common source coverage includes checked synchronous calls, scalar/string operations, nullable strings and records. Complete application hosts, typed source arrays and source async execution remain incomplete. | Unknown |
| E | Whole-program AOT | Product `zig build vj-compiler -Dcpp-solution=cpp-whole-program-aot`; standalone CMake `-DVJ_EXECUTION_SOLUTION=cpp-whole-program-aot` | Partial: Whole-program object emission and execution; the ordinary source command includes compilation work. Common source coverage includes checked synchronous calls, scalar/string operations, nullable strings and records. Complete application hosts, typed source arrays and source async execution remain incomplete. | Unknown |

The initial standalone checkpoint below is historical. The five CMake-selected C++ targets each built independently in Release mode and
pass their own CTest (A–E: 1/1 each); B also passes ASan/UBSan. A validates
the nested scalar host-call ABI and failure/result-tag paths. C verifies host
callback execution across its interpreter-to-native tier transition, including
root forwarding and callback/result failures. E emits and runs a host callback
from its linked object, which has no LLVM/JIT dynamic dependency and no
undefined symbols. These are semantic and artifact-path checks only; all five
product benchmark metrics remain Unknown.

### C++ strategy build revalidation (2026-09-29)

Reconfigured and rebuilt all five C++ selections from this worktree with
AppleClang 21.0.0.21000334 and the installed LLVM CMake package, using separate
Release build directories under `/tmp/vj-goal-cpp-*`. Each selected target
passed its own CTest: A native baseline, B typed-slot interpreter, C tiered
JIT, D trace JIT, and E whole-program AOT (1/1 each). These checks establish
that all five current C++ implementations still build and pass their focused
semantic/artifact tests. They do not exercise equivalent VJBlog application
behavior, ordinary app startup, or sustained request load, so they do not
qualify a performance winner or establish an effect on the Node.js gap. No Rust
source was changed for this revalidation.

### C++ LLVM 22 build and ordinary-app boundary check (2026-09-29)

The native baseline, typed-slot interpreter, tiered JIT, trace JIT, and
whole-program AOT were each configured in separate Release directories with
AppleClang 21.0.0.21000334 and LLVM 22.1.8. All five builds completed, and each
solution-specific CTest passed 2/2, including the shared C++ value-store test.
The LLVM 22 API now receives an explicit `llvm::Triple` when setting the
generated module target triple. Before this fix, both Cargo-selected C++ A and
C builds stopped at that same C++ compile error. No Rust source was changed.

The ordinary VJBlog application attempt remains blocked before C++ execution:
C++ B's bridge rejects a reachable async function while constructing the
checked-CFG descriptor; C++ A and C reject the application's async,
parameterized entry at their scalar-entry guard. D and E still have no ordinary
CLI selection. These are integration failures, not performance measurements.
No C++ variant has a qualified VJBlog result; startup, throughput, CPU per
valid response, p95, and RSS remain Unknown. The adapter boundary must be
resolved before an equivalent application benchmark can compare the five
strategies, while the current implementation constraint remains C++ only.

### C++ A/C/E checked-program indirect calls (2026-09-29)

The LLVM checked-program backend now accepts non-capturing `FunctionId`
definitions through phi and local load/store operations. A forward CFG dataflow
computes the possible identities reaching each indirect call; validation
requires every such target to match the call site's result type, arity, and
argument types. LLVM emits a switch only for those possible targets, and an
invalid runtime identity returns a structured failure. This extends the same
typed CFG slice already implemented in C++ B to the native baseline and
whole-program AOT paths. C++ C's typed-slot interpreter can now tier this
program and execute the same indirect call after promotion.

Release CTest passes for A, B, C, D, and E. A and C exercise both branches of
a function-ID phi; C also checks the dispatch before and after invocation 32.
E emits and links an object that exercises both indirect targets without
linking LLVM into the runner. Builds use the separate CMake selections
`cpp-native-baseline`, `cpp-typed-slot-interpreter`, `cpp-tiered-jit`,
`cpp-trace-jit`, and `cpp-whole-program-aot`, with LLVM 21.1.8 for A/C/D/E.
This remains checked-CFG semantic coverage: capturing closures and host-callable
transfer are absent, the ordinary VJBlog path is still not equivalent, and all
product performance metrics remain Unknown.

### C++ A typed-local lowering update

The C++ LLVM ORC baseline now lowers Int and Bool CFG locals to native stack
slots. Parameter values initialize their declared local slots, `StoreLocal`
writes the typed value, and `LoadLocal` reads it. Validation rejects missing,
out-of-range, or type-conflicting local slots before LLVM IR generation. The
focused C++ ABI tests pass, and ordinary release `vj run` smoke cases for a
mutable Int local and a Bool conditional local both return the expected process
result 42. This broadens A's scalar single-function path but does not implement
direct calls or make the VJBlog workload benchmarkable. A's performance result
remains Unknown.

The [program-level direct-call contract](../design/vj-cpp-native-baseline-program-calls-2026-09-29.md)
now has a C++ implementation: one whole-program LLVM module, typed internal
calls, self and mutual recursion with a depth bound, local slots, and a single
`VjValue` entry boundary. Focused C++ API and C ABI tests pass. Ordinary CLI call integration is still missing because
the current CLI bridge uses the single-function C ABI; no Rust source was
changed to connect it. This is a C++ implementation milestone, not an app-level
performance result, so A remains Unknown.

The C++ C tiered JIT now also exposes a standalone program API. Its focused
C++ CTest passes (1/1), and the ordinary CLI smoke passes with the `cpp-tiered-jit`
build selection. It copies the
program tables, executes the supported stateless Int/Bool CFG through the C++
typed-slot interpreter for 31 successful invocations, and attempts whole-module
LLVM compilation before invocation 32. A direct-call program test confirms 31
interpreted calls followed by native execution. This validates strategy
selection and transition, not a performance win: invocation-count testing is
not an application benchmark, and the ordinary CLI has not been switched to
this program API.

### C++ D: guarded loop-trace prototype

The CMake selection `-DVJ_EXECUTION_SOLUTION=cpp-trace-jit` builds a standalone
typed scalar CFG interpreter with a hot-loop recorder and LLVM ORC trace
compiler. It follows the mechanism used by LuaJIT's trace recorder: observe a
runtime path through a loop, compile that path, and guard the assumptions made
by the trace. VJ's current prototype returns a failed path guard to the
interpreter with the current block and predecessor so the interpreter can
continue from the same state. It does not yet emit snapshots or compile side
traces, so it avoids the complexity and code growth of side-trace trees at the
cost of repeatedly interpreting paths not covered by the root trace. See the
[LuaJIT recorder](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_record.c)
and [runtime JIT controls](https://luajit.org/running.html) for the mature
implementation's recording and trace-limit design.

The prototype accepts synchronous Int/Bool CFGs with reducible, non-nested
loops, scalar operations/locals, and direct calls between program functions.
It validates complete phi predecessor sets and direct-call signatures, records
the observed loop path, then compiles it once after 32 interpreted backedges.
The program interpreter uses an explicit owner-local activation vector,
preserves the caller's instruction position while executing a child, and
enforces a 512-activation limit. The independent CMake Release build and CTest cover
summation through the hot trace, trace activation, interpreter exit when the
loop condition changes, and the shared multi-function call fixture. This is
implementation correctness evidence only: the strategy is not wired into
ordinary `vj run`, does not execute the representative app, and has no startup
or throughput benchmark result. Its performance metrics remain Unknown.

### C++ E: whole-program AOT object prototype

The CMake selection `-DVJ_EXECUTION_SOLUTION=cpp-whole-program-aot` emits a
relocatable object for the complete checked scalar program during the build,
then links that object into a separate executable. The generated executable
starts without parsing VJ source or linking LLVM/JIT libraries and calls the
exported program entry directly. A C ABI emitter accepts the whole-program
checked CFG descriptor used by the other C++ backends. The test program has two functions and a typed direct
call; the independent Release CTest runs the linked artifact and verifies the
result. LLVM's `TargetMachine` emits the relocatable object directly through
its native code-generation pass pipeline; AOT no longer creates an `LLJIT` and
intercepts its object layer. The target triple uses the CMake macOS deployment
version, and the object uses PIC relocations so it can be linked into a PIE
executable. The generated two-function object has no undefined symbols, and
`otool -L` on the runner lists only the system C++ and OS libraries, with no
LLVM or JIT dependency. LLVM documents target-machine object emission in the
[code generator guide](https://llvm.org/docs/CodeGenerator.html); its
[ORC design](https://llvm.org/docs/ORCv2.html) separately describes JIT
compilation and relocatable-object linking. Go's build IDs similarly
separate build-action identity from output content identity; a production VJ
artifact still needs versioned input identity, compatibility validation, and
atomic publication before this prototype can participate in normal `vj run`.

On 2026-09-29, the Release CMake build and AOT CTest passed after switching to
direct target-machine emission. The separate `cpp-native-baseline` Release
build and CTest also passed, confirming the ORC JIT path still works. This
change separates the AOT build mechanism from JIT; it does not establish an
application startup or request-performance gain.

This is an artifact-path correctness test, not an application benchmark. It
does not include VJ parsing, complete static checking, runtime helpers, host
calls, async, source diagnostics, imports, or VJBlog. Cold `vj run app.vj`
performance remains Unknown, and the object artifact lane is not yet a
supported product path.

### Existing 16-route CPU sample attribution (2026-09-29)

The checked-in Time Profiler summary
`docs/plan/evidence/vjblog-public-routes-2026-09-28/solution-rust-b-16route-timeprof-summary-2026-09-29.json`
contains 14,838 weighted CPU sample milliseconds from the matched 16-route
workload. The interpreter's `run_frame_until_suspend` accounts for 18.03% of
inclusive process CPU samples. Closure invocation and captured-function
execution account for 10.35% and 10.28%; Task settlement and advancement account
for 8.96% and 8.91%. These are nested inclusive frames and must not be summed.
The interpreter frame loop itself is 4.52% self time. Allocator and free leaves
are 6.94% combined self samples across the two largest allocator symbols.
The host-services thread accounts for 21.63% of sampled process CPU, while
SQLite worker threads also contribute measurable CPU.

This profile identifies interpreter dispatch and the closure/Task execution
path as the first execution mechanisms the C++ comparison must replace. It
does not establish that those mechanisms explain the full Node.js CPU-per-valid-
response gap: there is no matched Node.js CPU profile in this evidence set,
inclusive frames overlap, and host-service/database costs remain in the same
workload. The 2.03x VJ/Node point estimate remains a workload-level measurement,
not a root-cause attribution. The C++ A--E routes still need the same ordinary
application path before their impact can be measured.

### C++ B: checked IR scalar globals (2026-09-29)

`CheckedScalarProgramSet` now lowers C++ `IR_LOAD` and `IR_STORE` operations
whose addresses are module-owned Bool or Int globals into the typed-slot
backend's `LOAD_GLOBAL` and `STORE_GLOBAL` operations. It preserves the
module's global-slot order, initializes each descriptor as uninitialized, and
rejects mismatched value/global types or references outside the module table.
A C++ fixture builds an `IRModule` whose entry calls a void initialization
function; that function stores `23` to a global, and the entry reads and
returns it through C++ B. All five CMake selections rebuild and pass their
three CTests after the shared lowerer change.
The C++ B configuration also passes all three CTests with AddressSanitizer and
UndefinedBehaviorSanitizer enabled.
Only C++ B executes this global fixture. A, C, D, and E do not yet implement
program-global state, and this scalar fixture does not connect the backend to
the ordinary CLI, generated module initializers, host calls, or VJBlog. The
existing CLI's checked-CFG adapter is a separate Rust-owned translation path;
it was not changed as part of this C++ lowerer work. This is semantic coverage
progress, not application equivalence or performance evidence.

### C++ native Float value ABI (2026-09-29)

The C++ native baseline and its shared whole-program LLVM lowering now carry
`Float` parameters, return values, direct-call results, and synchronous host-call
arguments/results as IEEE-754 binary64 payload bits in `VjValue`. The C ABI tag
is checked as `VJ_VALUE_FLOAT64`; the generated code bitcasts between the
LLVM `double` value and the ABI's 64-bit payload, rather than numerically
converting the value to an integer. This is ABI representation support, not
floating-point arithmetic lowering or managed-value support.

The C++ A Release test passes single-function Float argument/result round-trip
and nested whole-program Float host-call round-trip cases. C's Release test
passes the same host-call round-trip through both the typed-slot interpreter
and the native tier after invocation 31. The E Release target rebuilds and its
existing object/link CTest passes against the shared native lowering; its
generated fixture does not yet contain a Float callback. A–E CTest passes
after this change. This does not unblock the checked-CFG adapter's
reachable async/capturing-function rejection, connect C++ D/E to ordinary
`vj run`, establish VJBlog parity, or produce a product benchmark. All five
performance result rows remain Unknown.

### C++ native managed roots across call safepoints (2026-09-29)

The shared whole-program LLVM lowering computes managed-value liveness across
CFG blocks, including phi-edge uses and local slots. At direct, indirect, and
host-call safepoints, it builds a frame-local `VjValue` root snapshot that
extends the caller-provided roots. Managed locals are checked for initialization
before they are read into a snapshot; an invalid uninitialized live local fails
the native call. The snapshot is passed into nested native calls and host
callbacks, so roots remain visible across native frame boundaries.

The C++ A Release CTest passes a managed Handle through an indirect native call
and confirms the callback receives the external root plus the caller and callee
frame roots. All five Release CTests pass after rebuilding the affected
configurations; only A runs this managed-root case, and the other suites do not
independently exercise the fixture.
This verifies ABI root forwarding for the tested Handle case, not a forced-GC
survival test, arbitrary managed-value semantics, ordinary `vj run` integration,
or a performance improvement. All five strategy performance rows remain
Unknown.

### C++ B ordinary product-path boundary (2026-09-29)

The existing ordinary VJBlog integration test was run with
`solution-cpp-typed-slot-interpreter`, without changing Rust sources. It failed
before the C++ C ABI was called: the Rust CFG adapter rejected reachable
`async main()` (module 0, item 28) because it filters every asynchronous
function. The C++ typed-slot runtime has standalone continuation and Task
scheduler APIs, but this path cannot reach them. This is an integration-boundary
failure, not a C++ backend execution failure or a performance result. Under the
current C++-only source-change constraint, it remains unresolved; a full
ordinary-path gate cannot pass until the bridge sends async CFGs and drives the
C++ scheduler.

### C++ program ABI boundary found by source audit (2026-09-29)

The async-entry rejection is not the only C++ integration gap. At the time of
this source audit, the checked-CFG translator rejected every reachable
function with captures before calling the C ABI. The standalone C++ program
descriptor supported non-capturing `FunctionId` values and indirect calls, but
had no closure-construction opcode or closure-code/capture layout table. Its
`FunctionId` identified a declaration and could not carry an environment.
Capturing callables such as `middlewarei (unavailable retained target: `composed`)` therefore lacked a C++
ABI or runtime representation at that point; the following C++ B closure step
records the partial runtime implementation.

The next C++ capability gate identified then was a general callable value with
explicit code identity and environment, plus capture ownership and root tracing
across direct, indirect, and suspended calls. C++ B now has a partial version,
validated by standalone ABI tests; A, C, D, and E and the product bridge still
need equivalent support. This source audit is not evidence that all closure or
async semantics, VJBlog behavior, or any performance metric is complete.

### C++ B current ordinary-path recheck (2026-09-29)

After adding the C++ v2 closure ABI and capture handling, the ordinary product
invocation was rechecked with `engine/target/release/vj run vjblog/api.vj`. It
still exits before the C++ ABI is called. The checked-CFG adapter rejects
reachable declaration `ModuleId(0), item_index: 28` for
`asynchronous=true, captures=0`. The narrow ordinary CLI suite was also
re-run with Cargo feature `solution-cpp-typed-slot-interpreter`; it passed
12/12 selected tests for checked scalar execution, direct calls, host calls,
globals, imports, and managed-value roots. These tests do not exercise the
complete VJBlog workload. This turn changed only C++ runtime/test code and the
English stage record; the Rust adapter remains untouched. C++ B still needs an
async-entry path and capture-bearing checked-CFG translation before the
representative app can reach the backend. Until then its product benchmark
cannot pass.

### C++ B liveness-derived host roots (2026-09-29)

The typed-slot interpreter now computes backward value and local-slot
liveness over checked CFG blocks, including phi inputs on predecessor edges.
It materializes typed root maps at host-call/direct-call safepoints, closure
allocation safepoints, and suspension edges. Safepoint snapshots include live managed values and Task
handles; a roots query at an unmapped point retains the conservative initialized
slot scan. This removes dead initialized handles from routine host-call root
snapshots without dropping values used by child calls or after an await.

The C++ B Release CTest passes regressions for an unused managed parameter,
which is omitted from the host root set; a Task value used after an async call,
which stays rooted while the scheduler callback runs; and a managed value used
after await, which remains visible while another task invokes a host callback.
The complete C++ B CTest also passes under AddressSanitizer and
UndefinedBehaviorSanitizer. C++ C's shared typed-slot sources compile and its
Release CTest passes. This validates root-map correctness and cross-selection
build compatibility only. No application benchmark was run, so no startup,
throughput, CPU, or latency gain is claimed.

### C++ B scalar lexical closure step (2026-09-29)

The versioned C++ program ABI now describes closure construction through an
explicit capture table. The typed-slot interpreter stores closure code identity
and capture payloads in its execution-global owner. Value captures snapshot the
local value at construction; shared-cell captures promote the local into an
owner-held cell so later local stores and closure loads observe the same value.
Indirect calls dispatch either a normal checked function identity or a closure
identity, then initialize the closure code's capture locals before execution.
The compiler validates target code, source and destination local types,
non-overlapping parameter/capture slots, and consistent capture layouts across
constructors. At `MakeClosure` safepoints, backward CFG liveness creates a
precise root map for Function values and captured locals. The owner scans roots
from all registered live executions, marks reachable closure records and shared
cells, then reuses unmarked slots. This follows Go's separation of precise root
enumeration from mark/sweep ([`runtime/mgc.go`](https://go.dev/src/runtime/mgc.go)
and [`runtime/mgcmark.go`](https://go.dev/src/runtime/mgcmark.go)), while
keeping collection stop-the-world on the current single-owner scheduler thread;
Go's concurrent collector and write barrier are intentionally not implied by
this implementation. The cost is a synchronous pause at the allocation
safepoint. The single-function ABI reports closure operations as requiring a
program owner.

The C++ B Release CTest includes a value capture created at 40 and invoked after
the source local changes to 41, plus a shared-cell capture invoked after that
same mutation; the combined result is 81. A second test allocates 257 closures
while retaining one live closure, forcing collection and then invoking the
survivor. A third test captures a managed Handle and verifies that a later host
call receives that captured handle in its root snapshot. A fourth test invokes
an async closure after mutating its shared capture; the C++ Task scheduler
resumes the root with the expected value 41. Release CTest passes
for all five C++ selections after this B extension (A–E: 1/1 each), and B also
passes its AddressSanitizer/UndefinedBehaviorSanitizer CTest. This establishes
the tested value/shared-cell semantics, handle-root forwarding, liveness-based
reclamation, and cross-selection build compatibility; it does not prove all
capture kinds or cyclic-closure behavior.
The C++ runtime supports internal async closure calls and closure arguments
between executions sharing the same owner. It still rejects closure escape from
the execution owner and host-callable transfer. The Rust CFG adapter still
rejects async and capturing reachable functions before this C ABI is called.
Therefore this does not complete VJBlog semantic coverage, ordinary application
integration, or any performance gate. All C++ product metrics remain Unknown,
and no Rust source was changed.

### C++ B/C phi scratch storage reuse (2026-09-29)

The shared typed-slot interpreter previously constructed and destroyed separate
phi destination and phi value vectors on every CFG block entry. A loop backedge
re-entering a block with phi instructions therefore repeated these temporary
allocations. The execution step now keeps both vectors for its full invocation,
clears them at each block entry, and reuses their capacity. Phi inputs are still
read before any destination is written, preserving simultaneous phi semantics.

Activation slot, local, and initialization arrays now allocate from an
execution-owned unsynchronized pool. The execution owns the resource for longer
than its activation vector, and the execution's scheduler-thread ownership
avoids allocator locking. Popped frame storage can be reused by later calls;
the resource retains memory up to its high-water demand until the execution is
destroyed, so peak-memory impact remains an explicit measurement requirement.
Synchronous direct calls also initialize the child frame directly from the
caller's argument slots, removing an intermediate `uint64_t` argument vector
and copy. Async calls construct only the `VjValue` array required by the
scheduler ABI instead of first building a second argument vector.

The C++ B typed-slot interpreter and C tiered-JIT Release CMake selections both
rebuilt and passed their complete focused CTest (1/1 each). This establishes
semantic and cross-selection build correctness. It is not an application
benchmark: all startup, throughput, CPU, latency, and memory metrics remain
Unknown, and no performance gain is claimed.

A separate C++ B Debug build with AddressSanitizer and UndefinedBehaviorSanitizer
also passes its complete CTest (1/1), covering allocator lifetime and activation
storage use under instrumentation.

The ordinary C++ B CLI test for nested direct calls with live caller values
passes after removing the synchronous argument copy. The existing C++ B and C
focused suites also exercise direct calls, recursion, phi values, and tier
transitions. These checks establish behavior only; there is no C++ product
profile or equivalent application benchmark yet to quantify the removed call
path work.

The ordinary C++ B CLI scalar-entry and synchronous direct-call regressions
pass after this change. Re-running the ordinary VJBlog product-entry process
test still exits before readiness: the Rust CFG adapter rejects reachable
`async main()` (module 0, item 28) before calling the C++ ABI. The C++ B
standalone continuation/scheduler tests do not bridge that rejected CFG into
the C++ runtime. This confirms that product integration remains a blocker while
the Rust bridge is held unchanged; it does not establish any C++ performance
result.

### C++ B indirect callable dispatch (2026-09-29)

The C++ checked-program ABI adds `CALL_INDIRECT`. Program-function values use
an explicit high-bit identity tag, separate from packed host-function IDs;
the C++ boundary rejects host-module identities that would overlap that tag.
At compile time, the indirect call must have at least one program target with a
matching arity, parameter types, and sync/async result type. At runtime, the
selected value must carry the program-function tag, name an in-range function,
and match the call site's signature. Dispatch uses the C++ program's activation
vector or Task scheduler; it does not call a Rust function body.

Release CTest covers phi-selected dispatch between two same-signature program
functions, rejects a host-function identity that numerically collides with
program function zero, and confirms the C++ scheduler preserves a function ID
passed to an async function. Synchronous program returns and asynchronous task
completion also preserve the `VJ_VALUE_FUNCTION_ID` ABI tag. Release CTest
passes for C++ B and the shared C++ C typed-slot source, and B also passes under
AddressSanitizer and UndefinedBehaviorSanitizer. This expands a checked-CFG
semantic slice only; it does not implement capturing closures, qualify a
product path, or establish a performance improvement. All product metrics
remain Unknown.

The existing Rust CLI regression `cpp_native_baseline_rejects_unsupported_locals_without_fallback`
still asserts that local CFGs must fail. That assertion is stale after the C++
backend change and was not edited during this C++-only stage. The positive
ordinary-path smoke was run directly, but the full native-baseline Cargo CLI
suite is not yet green against the expanded feature contract.

All three C++ CLI variants call the selected host's ABI link hook before backend
compilation or execution. C++ B lowers statically resolved host-function
identities and invokes the existing Rust `ExecutionState::call_host` through a
fixed `VjValue` callback ABI; C++ A and C still reject host-call CFG. Source
String values use checked generational handles in the shared execution-owned
value store; C++ slots retain 64-bit payloads and pass arena identity at the
host boundary. Before each host call, C++ snapshots initialized String slots and
locals from all active frames. Rust validates that snapshot, reclaims unrooted
handles, and publishes scoped roots while the host function executes. The
ordinary CLI covers `std.clock.now()` and a String result from
`std.string.toUpper()` flowing into `std.string.startsWith()`. C++ B also runs
module initializers, reads and writes scalar globals, and publishes String
globals as safepoint roots. Targeted C++ B CLI regressions now pass 11/11,
including imported-module initialization order and String-global host-call cases. Release CTest for
the C++ B ABI passes 1/1. This proves the current host and global-root slices,
not general host-effect support or app equivalence.

The C++ scalar CFG ABI carries typed function IDs, direct-call argument ranges,
per-parameter local slots, and a program descriptor. C++ B now lowers and
executes reachable direct-call programs and ordered module initializers.
Targeted ordinary-CLI regressions pass for C++ B (11/11), including nested calls with caller values live across a child
call, recursion, activation-limit rejection, dynamic-call rejection, and clock
and String host paths. Release CTest covers direct-call and host callback ABI
transfer (1/1); the Rust handle-store suite passes 7/7. The full CLI semantic
gate has not been rerun since extending the String root protocol and remains
unqualified; unsupported application features still prevent a VJBlog benchmark.
Earlier A and C CLI regressions passed after the ABI layout extension (2/2 and
1/1 respectively). No benchmark was run, and these correctness checks do not
change any qualified performance result.

The first ordinary C++ B attempt on `vjblog/api.vj` now reaches backend
selection and identifies the earliest checked-CFG blocker precisely:
`api.vj`'s `async main()` (root `DeclarationId` item index 28). The function
awaits database and HTTP tasks, so synchronous-only C++ B cannot serve the
representative application. The next design boundary is a resumable C++
continuation integrated with the shared Rust Task scheduler, not a blocking
host call or interpreter fallback. See the [C++ async continuation design](../design/vj-cpp-async-continuation-design-2026-09-29.md).

The C++ B scheduler now has a standalone C++ CTest pass (1/1) covering its
continuation and Task-state behavior. Source inspection confirms the product
bridge still performs one `execution.step()` and converts `STATUS_PENDING` into
`C++ typed-slot entry suspended before resumable scheduling is enabled`. The
C++ scheduler C ABI is therefore not on the ordinary product execution path.
Under the current C++-only implementation constraint, this integration gap is
recorded without editing the Rust bridge. The standalone scheduler result does
not establish async application coverage or a performance result.

C++ A currently owns an `LLJIT` instance for the complete compiled-function
lifetime, validates its indexed scalar CFG before IR generation, and verifies
the generated LLVM function before symbol materialization. This follows Go
SSA's dense value/block identities and LLVM ORC's explicit JIT/code-resource
owner. Its focused C++ acceptance tests pass for integer arithmetic, a loop
with predecessor-complete phi nodes, ABI type rejection, and build identity.
Its Cargo feature links this implementation into ordinary `vj run`; CLI
regressions check the build identity, a checked integer-arithmetic entry, and
explicit rejection of local-load/store opcodes without backend fallback. The
native validator rejects those opcodes before interpreting their no-result
ABI shape, so the diagnostic identifies the unsupported operation instead of
misreporting an invalid result identity.
This remains a scalar subset. It does not yet consume a `PortableCfgArtifact`,
execute VJBlog, or qualify startup/request performance.

### C++ B: typed-slot interpreter prototype

The CMake selection `-DVJ_EXECUTION_SOLUTION=cpp-typed-slot-interpreter`
builds a separate implementation without linking LLVM. Cargo's mutually
exclusive `solution-cpp-typed-slot-interpreter` feature builds that target and
links its C ABI into the ordinary replacement CLI. The driver still performs
normal source loading, full static checking, and typed-CFG lowering before the
selected C++ backend runs. It copies and checks a
flat scalar CFG descriptor once into a retained function owner, stores each
statically typed SSA value in a dense `uint64_t` array and mutable locals in a
separate typed-slot array, requires dense block IDs for direct vector-indexed
dispatch, executes blocks with explicit predecessor tracking for phi inputs,
and checks the `VjValue` argument/result boundary. It supports the same current
scalar operations and control-flow forms as C++ A, but uses a
switch-dispatched interpreter instead of LLVM IR generation and ORC code
materialization. Its checked arithmetic uses modulo-2^64 slot operations to
match LLVM's current unflagged integer operations; signed comparisons
reinterpret those bits as `int64_t`.

The selected C++ backend now runs through ordinary `vj run` for checked scalar
entries and reachable host calls. CLI regressions verify the reported build
identity, local-variable/arithmetic/branch results, the standard-library clock
wrapper reaching `intrinsic.clock.unixSeconds`, and explicit rejection of
unsupported aggregates and dynamic calls without falling back to Rust. This is
a deliberately incomplete semantic slice, not application equivalence. Focused Release CTest cases pass
for typed argument addition, a loop with two phi slots, parallel updates of
mutually dependent phi slots at a self-loop, branch selection, reusable
compiled-function ownership, return encoding, and runtime-tag rejection. This
validates the standalone descriptor and scalar callback ABI only. The
implementation does not yet consume `PortableCfgArtifact`, preserve general VJ
values, support general host effects or module initialization, or run VJBlog;
product benchmark metrics remain Unknown.

### C++ C: invocation-counted interpreter-to-native tiering prototype

The mutually exclusive Cargo feature `solution-cpp-tiered-jit` selects the C++
`cpp-tiered-jit` CMake target and reports that identity through `vj build-info`.
Each retained function owner copies its checked scalar CFG, starts with the C++
typed-slot interpreter, and attempts LLVM ORC native compilation immediately
before invocation 32. Successful compilation routes that and later invocations
to native code. If native compilation rejects the function, the owner keeps
using the interpreter and retains the native-tier rejection reason; it does
not retry or change semantics. This adopts V8's invocation-feedback mechanism for
deciding when a function is hot enough to tier up, while keeping the first tier
cheap. It does not implement V8's frame-compatible baseline layout, optimizing
tier, deoptimization, or concurrent compilation.

Release CTest verifies that 31 calls run interpreted, the 32nd call transitions
to native code, subsequent calls remain native, and a function with local slots
continues correctly in the interpreter when the native tier rejects it. The
Cargo CLI test verifies the selected build identity and ordinary cold execution.
The current driver executes only a scalar `main` once and does not retain VJ
function handles across application callbacks, so ordinary `vj run` cannot
reach this prototype's tier-up threshold on the representative server workload.
It is not benchmark-eligible and has no qualified performance result.

Reproduce the separate C++ selections with distinct build directories:

```sh
cmake -S engine/cpp -B /tmp/vj-cpp-native-baseline \
  -DLLVM_DIR=/opt/homebrew/opt/llvm/lib/cmake/llvm \
  -DCMAKE_BUILD_TYPE=Release \
  -DVJ_EXECUTION_SOLUTION=cpp-native-baseline
cmake --build /tmp/vj-cpp-native-baseline --parallel
ctest --test-dir /tmp/vj-cpp-native-baseline --output-on-failure

cmake -S engine/cpp -B /tmp/vj-cpp-typed-slot \
  -DCMAKE_BUILD_TYPE=Release \
  -DVJ_EXECUTION_SOLUTION=cpp-typed-slot-interpreter
cmake --build /tmp/vj-cpp-typed-slot --parallel
ctest --test-dir /tmp/vj-cpp-typed-slot --output-on-failure

cmake -S engine/cpp -B /tmp/vj-cpp-tiered-jit \
  -DLLVM_DIR=/opt/homebrew/opt/llvm/lib/cmake/llvm \
  -DCMAKE_BUILD_TYPE=Release \
  -DVJ_EXECUTION_SOLUTION=cpp-tiered-jit
cmake --build /tmp/vj-cpp-tiered-jit --parallel
ctest --test-dir /tmp/vj-cpp-tiered-jit --output-on-failure

cmake -S engine/cpp -B /tmp/vj-cpp-trace-jit \
  -DLLVM_DIR=/opt/homebrew/opt/llvm/lib/cmake/llvm \
  -DCMAKE_BUILD_TYPE=Release \
  -DVJ_EXECUTION_SOLUTION=cpp-trace-jit
cmake --build /tmp/vj-cpp-trace-jit --parallel
ctest --test-dir /tmp/vj-cpp-trace-jit --output-on-failure

cmake -S engine/cpp -B /tmp/vj-cpp-whole-program-aot \
  -DLLVM_DIR=/opt/homebrew/opt/llvm/lib/cmake/llvm \
  -DCMAKE_BUILD_TYPE=Release \
  -DVJ_EXECUTION_SOLUTION=cpp-whole-program-aot
cmake --build /tmp/vj-cpp-whole-program-aot --parallel
ctest --test-dir /tmp/vj-cpp-whole-program-aot --output-on-failure

cargo test --manifest-path engine/Cargo.toml --release --no-default-features \
  --features solution-cpp-typed-slot-interpreter --test cli \
  cpp_typed_slot_interpreter

LLVM_CONFIG=/opt/homebrew/opt/llvm/bin/llvm-config \
  CARGO_TARGET_DIR=/tmp/vj-cpp-native-rust-target \
  cargo test --manifest-path engine/Cargo.toml --release --no-default-features \
  --features solution-cpp-native-baseline --test cli \
  cpp_native_baseline

LLVM_CONFIG=/opt/homebrew/opt/llvm/bin/llvm-config \
  CARGO_TARGET_DIR=/tmp/vj-cpp-tiered-rust-target \
  cargo test --manifest-path engine/Cargo.toml --release --no-default-features \
  --features solution-cpp-tiered-jit --test cli \
  cpp_tiered_jit_runs_ordinary_cli_with_interpreter_first_tier
```

The representation follows Go SSA's dense sequential value identities, which
avoid general name-to-value maps, and LuaJIT's use of dense register slots for
the interpreter. It deliberately does not copy CPython's adaptive opcode
specialization into this first B prototype: specialization introduces mutable
inline-cache state and miss/deoptimization behavior, and should be considered
only after the baseline covers the measured application CFG. CPython's own
design guidance calls for usage instrumentation and for keeping both the
specialized operation and cache footprint cheap. These references motivate
representation choices; they are not evidence that this C++ prototype is
faster:

- [Go compiler SSA backend](https://go.dev/src/cmd/compile/internal/ssa/README)
- [LuaJIT VM value and register definitions](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_obj.h)
- [CPython interpreter design](https://github.com/python/cpython/blob/main/InternalDocs/interpreter.md)
- [V8 Sparkplug baseline compiler](https://v8.dev/blog/sparkplug)
- [V8 invocation counters and tier-up](https://v8.dev/blog/javascript-code-coverage)

Do not publish C++ flags for a row until its distinct implementation exists.
Complete all five C++ rows first. A row is not evidence of an ineffective
strategy while it is incomplete, semantically inequivalent, or missing a
qualified end-to-end result. A C++ strategy is effective when its ordinary
product path passes the full semantic and response gates and shows a repeatable
improvement in at least one core startup or runtime metric without an
unexplained regression in another. If any strategy is effective, keep the
implementation effort on C++ and continue toward the Node.js-level acceptance
threshold. Only when all five completed C++ strategies are benchmark-eligible
and none shows a supported improvement may the Rust fallback stage begin.
Preserve the same workload contract if that gate is reached.

Rust builds use Cargo features and separate Cargo target directories. The
typed-slot interpreter represents the checked-CFG interpreter with dense
local/value slots and liveness-proven call-argument ownership transfer. The
native-baseline feature is a real but incomplete Cranelift lowerer. Its
top-level entries currently take no arguments; reachable synchronous helpers
use non-variadic Int/Bool signatures. Statically resolved async child calls
also support Int/Bool arguments, liveness-based scalar continuation spills,
and suspension through the shared production scheduler. Broader application
operations remain unsupported.
The supported CFG subset includes Int/Bool locals, scalar operations, branches,
scalar returns, and host calls using supported scalar or task values. Its
session shares the interpreter's runtime owner, task scheduler, and
host-completion pump. A constrained `Suspend`/`ResumeValue` path is integrated;
CFG liveness now drives spills for live Int/Bool locals and SSA values.
Statically resolved async calls create scheduler-owned native child tasks with
Int/Bool arguments. A child-awaits-host, parent-awaits-child regression passes.
Broader application semantics required by VJBlog remain incomplete, so A is not
eligible for a performance comparison.
The tiered-JIT prototype starts in the interpreter
and uses Cranelift for repeated synchronous, uncaptured Int functions with
supported scalar CFG. It rejects recursive call graphs so native code cannot
bypass the interpreter activation-depth limit. The ordinary VJBlog route
workload did not reach this compiled tier; its exploratory score is therefore
not an eligible tiered-JIT result. No unavailable variant may silently alias
another.
Rust feature names are:

| Variant | Planned feature | Implementation represented |
| --- | --- | --- |
| A | `solution-native-baseline` | Native code generated from fully checked typed CFG; scalar live locals and SSA values survive suspension, and statically resolved async calls create child tasks with Int/Bool arguments; dynamic application operations remain incomplete |
| B | `solution-specialized-interpreter` | Typed-slot interpreter with liveness-driven owned arguments; further operation fusion remains open |
| C | `solution-tiered-jit` | Interpreter startup followed by profiled Cranelift compilation for eligible synchronous scalar functions; unsupported functions stay interpreted |
| D | `solution-trace-jit` | Guarded hot-path trace compilation with side exits |
| E | `solution-aot` | Native whole-program artifact emitted before process startup |

Each variant build must use `--no-default-features --features <feature>` and a
distinct Cargo `--target-dir`. `vj build-info` reports the compiled execution
identity, and the benchmark harness compares it with
`BENCHMARK_EXPECTED_VJ_SOLUTION` before collecting timings. The current Cargo
default selects B; A, B, and C select distinct implementations. C is a
limited prototype, not a full-workload implementation. D–E must only be
exposed as build flags together with their real implementations.

The Rust driver currently constructs `Interpreter` for variant B. The legacy
`VJ_VM_BASELINE_TIER` environment variable is not referenced in `engine/src`;
it cannot distinguish Rust engine builds. The existing Node benchmark's V8
tier variables are not selectors for these variants.

## Shared measurement contract

- Host: macOS 27.0, Apple M4, 10 CPUs.
- Node control: v24.14.1.
- Application: `vjblog/api.vj`; source lane, ordinary `vj run`, source/run caches disabled.
- Dataset: populated `response-contract-v2` SQLite fixture.
- Workload: the exact 16 GET routes recorded in the raw result; concurrency 4; keep-alive; 10,000 measured requests per process; one valid warm-up per path.
- Pairing: at least 10 interleaved VJ/Node pairs per qualified run (the current B run used 20); 10,000 bootstrap resamples; seed `20260928`.
- Every response is checked for expected status, exact body, required headers, and correct execution path before inclusion.
- The fixture database and migration/provisioning are outside measured process startup. The current Rust compiler cannot compile the legacy migration graph, so this run used the existing schema migration executable (SHA-256 `d855d6505575f321fbc118e654efdbc1eb095c67880aa2f8908ed246f65d4af2`) to provision an isolated runtime database before fixture seeding. The measured application still ran through ordinary Rust `vj run vjblog/api.vj`.
- Primary reported metrics: listener-ready time, all-path-ready time, sustained throughput, p95, CPU per validated response, and end-of-sample RSS. Peak/steady memory, first valid non-health business response, full-app equivalence, and warm-artifact startup remain separate gates and currently Unknown.

Any source tree, Node version, workload, fixture, build profile, runner, or response-contract change requires a new benchmark identity. Cold source and warm artifact results must not be combined.

## Stage 0: Current-worktree reference

This stage establishes the reference for the five alternatives; it is not one of the five solutions.

| Field | Value |
| --- | --- |
| Repository HEAD | `4101f7a97417cbd108d906148a93a40a5a78b0f7` |
| Source state | HEAD `4101f7a97417cbd108d906148a93a40a5a78b0f7` plus working-tree edits across 31 modified/untracked paths at measurement time |
| Build | `cargo build --release --manifest-path engine/Cargo.toml` using the then-default `solution-current-interpreter` build identity |
| Build identity | `current-interpreter` (pre-variant identity marker) |
| Binary SHA-256 | `a304a9339d12e5b8138e46cc6b0b834c4bdfadce0bb3aee5cc99b07a7956c928` |
| Dataset DB before seed | `57446d8b2ef4e26aa779f8fe4b18f3d3310a7ff23b2c963b1888ea38b7a1fe70` |
| Raw data | solution-stage-0-current-reference-raw.json (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-stage-0-current-reference-raw.json`) |
| Qualification | 10/10 pairs; all 16 routes and response/execution-path checks passed |

| Metric | VJ median | Node median | VJ/Node (95% CI) | 2x performance gate |
| --- | ---: | ---: | ---: | --- |
| Listener ready | 24.237 ms | 61.045 ms | 0.397 (0.387–0.402) | Pass |
| All paths ready | 30.500 ms | 67.690 ms | 0.447 (0.434–0.451) | Pass |
| Throughput | 8,799 req/s | 15,374 req/s | 0.570 (0.566–0.574) | Pass |
| p95 latency | 0.673 ms | 0.427 ms | 1.575 (1.557–1.604) | Pass |
| CPU per valid response | 0.181 ms | 0.074 ms | 2.439 (2.419–2.466) | Fail |
| End-of-sample RSS | 27.90 MiB | 91.20 MiB | 0.305 (0.303–0.306) | Pass; peak/steady Unknown |
| First valid business response | Unknown | Unknown | Unknown | Unknown |
| Warm artifact / full application | Unknown | Unknown | Unknown | Unknown |

The source-cold route slice continues to pass readiness, throughput, p95, and
end RSS gates while CPU per response fails. These results are not full-app
parity. A first attempt at this replay failed during excluded migration
provisioning and yielded zero qualified pairs; the valid replay used a clone
of the previously schema-verified database. Failed attempts never enter the
paired result table.

## Rust variant results

`Unknown` means no qualified run exists; it is not an estimate. A result is
eligible for this table only after its feature-selected executable passes the
complete shared semantic and route contract. Record exact numbers and ranges
in a variant's linked evidence file, then copy medians, paired ratios, and
confidence intervals here.

| Variant | Feature/build identity | Semantic and route gate | Cold source | Throughput | p95 | CPU/valid response | RSS | Status |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| A. Native baseline | `--no-default-features --features solution-native-baseline`; identity `native-baseline` | `NativeBaselineSession` owns one `Interpreter`, shares runtime/task ownership and host-event completion, and links host ABI once. Generated suspend/resume continuations spill and restore live Int/Bool locals and SSA values. Statically resolved async calls create scheduler-owned child tasks with Int/Bool arguments. Checked function IDs propagate through locals, same-target phis, and known direct-call arguments into function-typed parameters; mutable locals with multiple known targets dispatch among synchronous, non-capturing functions with supported signatures. `NativeValueStore` belongs to `ExecutionState`; parked native continuation slots are traced through GC, with regressions proving nested closure/cell survival and reclamation. Safepoint liveness drives generated stack-linked root records at supported synchronous calls and source-string allocation helpers. A shared execution-owner closure constructor validates typed captures and passes a forced-collection test, but generated `MakeClosure` lowering and invocation are still unsupported. Immutable string literals lower to owner-scoped handles and pass through typed host-call arguments; arbitrary dynamic values and generated-code closure survival across forced collection remain unimplemented/unproven. Latest Release library suite: 223/226; last recorded CLI suite: 14/68. Ordinary VJBlog execution still fails at `middlewarei (unavailable retained target: `composed`)` before startup. | Unknown | Unknown | Unknown | Unknown | Unknown | Prototype incomplete; not benchmark-eligible |
| B. Specialized interpreter with frame reuse and block-local dispatch | `--no-default-features --features solution-specialized-interpreter`; binary SHA-256 `455efd3d0a724259eafd13abd84311d8ac6f6cfc01a75e004f45966da93b39df` | Full B Release suite passed 196 library + 1 binary + 60 CLI tests before the route-index experiment; fresh matched run passed 10/10 16-route response and execution-identity checks. Full-app semantic parity remains Unknown. | 25.628 ms (0.418x Node; 0.404–0.424) | 10,978 req/s (0.730x; 0.725–0.749) | 0.539 ms (1.208x; 1.165–1.241) | 0.154 ms (2.033x; 1.994–2.060) | 28.17 MiB end RSS (0.309x; 0.304–0.312) | CPU point estimate remains above 2x; its interval straddles the threshold. Prior 16-route windows were 2.014x and 2.027x. The 1.920x three-route result is not comparable. |
| C. Tiered JIT (historical prototype) | `--no-default-features --features solution-tiered-jit`; historical measured binary SHA-256 `b365346ed902048fe8c26a421a07fd07e95564c8239a9a05911eb53560e4095c` | Historical 20/20 route pairs validated status/body/headers and execution identity; current source Release suite passes 202 library + 1 binary + 60 CLI tests. Historical route instrumentation observed 1 eligible call, 0 compile attempts, and 0 native calls. | Unknown for current tree | Unknown for current tree | Unknown for current tree | Unknown for current tree | Unknown for current tree | Historical timings below are diagnostic only; no qualified C-tier score |
| D. Trace JIT | `cpp-trace-jit` standalone CMake prototype; not connected to ordinary `vj run` | Focused Release CTest only; no app run | Unknown | Unknown | Unknown | Unknown | Unknown | Partial implementation; benchmark gate not eligible |
| E. AOT artifact | `cpp-whole-program-aot` CMake fixture object linked into an executable | Two-function scalar artifact executes correctly; no product app run | Unknown | Unknown | Unknown | Unknown | Unknown | Partial implementation; benchmark gate not eligible |

### Variant C prototype: tiered synchronous scalar calls

Rust C now has a distinct Cargo feature and backend identity. It starts with the
checked-CFG interpreter, profiles direct synchronous calls, and after 16 calls
attempts Cranelift compilation for functions with non-variadic Int parameters,
Int results, no captures, and the compiler's supported scalar CFG. Unsupported
functions remain in the interpreter. Recursive call graphs are rejected until
generated calls can preserve the interpreter's activation-depth limit. The
native wrapper accepts an argument pointer plus an output slot; a separate
Cranelift owner remains alive with each compiled function.

The current source passes the Rust library, binary, and CLI suites (202, 1,
and 60 tests). Its historical exploratory ordinary source-lane measurement used the same
populated 16-route workload, concurrency four, 10,000 requests per process,
20 interleaved pairs, and exact response validation. It is recorded to show
where the current design fails, not to claim a C solution score:

| Metric | C VJ median | Node median | Paired ratio (95% CI) |
| --- | ---: | ---: | ---: |
| Listener ready | 24.964 ms | 60.613 ms | 0.404 (0.335–0.423) |
| All paths ready | 31.017 ms | 67.085 ms | 0.447 (0.386–0.472) |
| Throughput | 9,484 req/s | 15,468 req/s | 0.615 (0.611–0.619) |
| p95 latency | 0.615 ms | 0.422 ms | 1.451 (1.429–1.472) |
| CPU per valid response | 0.171 ms | 0.074 ms | 2.311 (2.288–2.320) |
| End-of-sample RSS | 27.81 MiB | 91.16 MiB | 0.305 (0.305–0.306) |

A separate instrumented replay validated one 10,000-response sample and
reported `tiered_eligible_calls=1`, `tiered_compile_attempts=0`,
`tiered_compile_successes=0`, and `tiered_native_calls=0`. It is diagnostic
evidence only and its timings are excluded from the comparison. The main
workload's calls run through async functions, captured closures, and host
boundaries that this tier cannot compile. The current C performance sample is
therefore effectively the interpreter tier and is not evidence for the
steady-state behavior of a functioning tiered JIT. Its CPU ratio (2.311x) and
throughput ratio (0.615x) also trail the current B result (2.212x and 0.658x).
Do not advance this design by lowering the hotness threshold; the
missing mechanism is native coverage for the async/captured-call path and its
runtime helpers, not a higher profile count.

Evidence:

- 20-pair exploratory route run: raw JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/rust-tiered-jit-16routes-paired-20pairs-raw.json`), SHA-256 `ddce1e350a07812fd88d01c5a6fa3dee6b91f16a027a0e137b9150aeba158b9e`.
- One-pair instrumented diagnostic: raw JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/rust-tiered-jit-diagnostics-16routes-1pair-raw.json`), SHA-256 `59ad5d5de04cc92e983ea87165e5020357820416f536b27ef3d903f68d6b0718`.
- Uninstrumented executable: `engine/target/solutions/rust/tiered-jit-artifacts/bin/vj`, SHA-256 `b365346ed902048fe8c26a421a07fd07e95564c8239a9a05911eb53560e4095c`.
- Diagnostic executable: `engine/target/solutions/rust/tiered-jit-diagnostics-artifacts/bin/vj`, SHA-256 `cd28dc2e12eacfa3aeb9a42a4a58fbfb205f04859e59250cab08bc1ccb44ad48`.
- Build identity was confirmed with `vj build-info` as `tiered-jit`.

#### Current source coverage diagnostic, 2026-09-29

To locate the request-path coverage gap, current dirty source revision
`4101f7a97417cbd108d906148a93a40a5a78b0f7` was built twice in Release with
`execution-diagnostics`, once as B and once as C. Each build ran the ordinary
source lane for 10,000 validated `GET /api/categories` responses at
concurrency four. The diagnostic builds validated every response body and
header; their timings are not benchmark scores.

| Diagnostic variant | CFG instructions | CFG calls | Host calls | Task advances | Tiered native calls |
| --- | ---: | ---: | ---: | ---: | ---: |
| B specialized interpreter | 22,614,856 | 1,190,571 | 360,175 | 30,006 | Not applicable |
| C tiered JIT | 22,616,904 | 1,190,667 | 360,207 | 30,006 | 0 |

C recorded one eligible call, zero compile attempts, zero compile successes,
and zero native calls. Therefore its existing scalar synchronous JIT does not
cover the async response workload; the C timing from this instrumented run is
excluded from all performance comparisons. The comparable work counts show
that C executed the same interpreter path as B for this route. This narrows the
next design requirement to native coverage of async response execution,
including suspend/resume, captured closures, host calls, and managed roots.
The route's interpreter work and the distinct route-table scan also need
separate CPU attribution before their relative contributions can be claimed.

Source audit identifies why this cannot be fixed by widening the hotness
threshold. C's `ExecutionBackend` still creates an `InterpreterSession`, and
the tiered hook compiles only synchronous scalar functions. ABI v3 carries
resume-state fields, but the generated entry wrapper accepts only the initial
state and the native signature validator rejects async functions. Runtime task
records store `Option<ExecutionFrame>`; `advance_task_inner` always calls
`run_frame_until_suspend`, and task-root traversal knows only interpreted
frames. Thus native async execution lacks an end-to-end owner path: the
continuation representation, selected-session dispatch, generated resume
entry, and precise root visitation all need to be connected. These are
verified source boundaries, not speculative profile attributions.

The implementation sequence is now: (1) make task continuations engine-neutral
and preserve roots, cancellation, result settlement, and waiter scheduling;
(2) let the selected C session resolve a function identity to its compiled
native entry and resume a native activation from the ordinary ready queue;
(3) lower CFG suspend/resume edges and host calls through the fixed ABI, with
unsupported reachable operations rejected before application effects; (4)
validate a real async host-callback request end to end before measuring. Keep
B's behavior as a compatibility reference during this migration, then remove
the interpreter-only continuation owner from the replaced C path.

Raw evidence:

- B counters: raw JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-categories-runtime-counters-2026-09-29-raw.json`), SHA-256 `93b961844ec0db19e12b08b648ea7e35608d376f90a645e8058da13648a71625`; diagnostic executable SHA-256 `e214e4b8ed0e9e65df0b4768cb74ab3ed0aaf85eec8be00d50104ae84796c143`.
- C counters: raw JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-c-categories-runtime-counters-2026-09-29-raw.json`), SHA-256 `dbbb8ddd1e01cac396320a9d2b45de4bb31f3adc0bfde4a4b4644a856f83b64f`; diagnostic executable SHA-256 `d3c30e9d418fd0c79d99c3381783ae3050b38f9939f0e252a82e8bfdbbf8c73e`.

This does not finish Rust C. The next C design decision must cover how native
code re-enters the existing scheduler for awaits, passes closure environments,
preserves errors/cancellation/GC roots, and calls host functions without
copying a second runtime. Until that boundary is implemented, C remains a
prototype and its final performance is Unknown.

### Variant B initial current-worktree paired run (historical)

The initial B artifact was measured in an ordinary source-cold
`vj run vjblog/api.vj` lane. The run used 20 alternating VJ/Node pairs,
concurrency four, 10,000 requests per process, the 16 fixed public routes,
10,000 bootstrap samples, and seed `20260928`. Every VJ and Node response
passed status, body, header, and execution-path validation. The route slice is
not complete cross-runtime application parity.

| Metric | VJ median | Node median | Paired VJ/Node ratio (95% CI) | Gate |
| --- | ---: | ---: | ---: | --- |
| Listener ready | 24.124 ms | 60.497 ms | 0.396 (0.389–0.404) | Pass |
| All 16 paths ready | 29.940 ms | 67.282 ms | 0.442 (0.436–0.453) | Pass |
| Throughput | 8,557 req/s | 15,258 req/s | 0.558 (0.556–0.563) | Pass |
| p95 latency | 0.693 ms | 0.435 ms | 1.595 (1.580–1.613) | Pass |
| CPU per valid response | 0.184 ms | 0.0745 ms | 2.473 (2.460–2.486) | Fail |
| End-of-sample RSS | 27.84 MiB | 91.18 MiB | 0.305 (0.304–0.307) | Pass; peak/steady Unknown |

This is the initial B checkpoint, not the latest result. A follow-up reduced
repeated HTTP policy header scans in the real VJBlog middleware and was
retested through ordinary source-lane `vj run`. It is an application-level
optimization of B, not a sixth solution or a change in execution strategy.
The focused category and full-route results below superseded this checkpoint
at the time. The later exact-tree B refresh after adding Rust C is recorded
separately; the original row remains historical evidence.

#### B follow-up: single-pass HTTP policy metadata and response headers

Before the change, the middleware repeatedly searched request headers for
request ID, correlation ID, origin, and host. Response policy construction
called `addHeader` six times; each call rescanned existing headers and
lowercased both existing names and the policy name. The change gathers request
metadata in one case-insensitive pass and filters/replaces policy response
headers in one pass, preserving first-value and case-insensitive replacement
behavior. The diagnostic build counted `toLower` falling from about 49 to 4
per category request; `startsWith` remained about 24 per request, identifying
router candidate matching as a separate remaining cost. Diagnostic timings are
not acceptance measurements.

The uninstrumented build is the ordinary Rust B feature and uses the ordinary
source runner. Both runs interleaved VJ and Node, used concurrency four and
10,000 requests per process, and validated every response's status, exact
body, required headers, and execution path. The 16-route run used 20 pairs;
the focused category run used 10. Bootstrap intervals use the fixed benchmark
seed. Full-app parity and other unmeasured startup/memory gates remain Unknown.

| Metric | 16 routes: VJ median | Node median | Paired VJ/Node ratio (95% CI) | Gate |
| --- | ---: | ---: | ---: | --- |
| Listener ready | 24.205 ms | 60.612 ms | 0.401 (0.396–0.403) | Pass |
| All paths ready | 29.907 ms | 67.344 ms | 0.448 (0.440–0.451) | Pass |
| Throughput | 9,892 req/s | 15,418 req/s | 0.640 (0.636–0.647) | Pass |
| p95 latency | 0.5885 ms | 0.4264 ms | 1.378 (1.373–1.390) | Pass |
| CPU per valid response | 0.165 ms | 0.074 ms | 2.238 (2.224–2.257) | Fail |
| End-of-sample RSS | 27.93 MiB | 91.21 MiB | 0.307 (0.306–0.309) | Pass; peak/steady Unknown |

That checkpoint improved full-route CPU from 2.473x to 2.238x Node and
throughput from 0.558x to 0.640x. CPU still exceeded the 2x threshold. The
focused
`/api/categories` replay measured 0.123 ms versus 0.0595 ms CPU per response
(2.076x, 95% CI 2.033–2.101), also still failing the threshold. These are
qualified route-slice measurements, not proof that the full 2.34x gap is
explained or that the overall goal is met.

Evidence:

- Full 16-route paired result: raw JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/policy-single-pass-16routes-paired-20pairs-raw.json`), SHA-256 `e8ad6ba7266f78354e1dde363bd823d7cd9500a3f1c2a7d3af35414f77772f18`.
- Focused category paired result: raw JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/policy-single-pass-categories-paired-10pairs-raw.json`), SHA-256 `9cc6034f45192453fb1dcecead1f845eb311748771989d4e7a517f1ed724c4ec`.
- Diagnostic host/CFG counters: raw JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/policy-single-pass-counters-raw.json`), SHA-256 `11ed7d1183a5fb87ebc16749a799988bbe1df7d68c54ac905794f629a6af8639`.
- Tested executable: `engine/target/solutions/rust/specialized-interpreter-policy-single-pass-artifacts/bin/vj`, SHA-256 `6d3343d5346b21445586e9dd52b6ecfd3ebc881c5418262930bb596641d054b6`.
- Targeted middleware semantics gate: `cargo test --release --manifest-path engine/Cargo.toml --test cli ordinary_run_starts_the_vjblog_product_entry_through_the_replacement_router` (1 passed).

#### B current-tree refresh after the Rust C implementation

The tiered-JIT work changed `execution.rs`, so the previous B result no longer
described the exact current source tree. B was rebuilt in a separate release
target and rerun through ordinary source-lane `vj run` with the same 16 routes,
dataset, Node version, concurrency, request count, and response contract.
All 20 interleaved pairs validated status, body, required headers, and
execution path.

| Metric | B VJ median | Node median | Paired ratio (95% CI) | Gate |
| --- | ---: | ---: | ---: | --- |
| Listener ready | 20.402 ms | 60.820 ms | 0.337 (0.330–0.362) | Pass |
| All 16 paths ready | 26.107 ms | 67.710 ms | 0.387 (0.379–0.407) | Pass |
| Throughput | 10,157 req/s | 15,522 req/s | 0.658 (0.648–0.662) | Pass |
| p95 latency | 0.573 ms | 0.420 ms | 1.357 (1.336–1.380) | Pass |
| CPU per valid response | 0.162 ms | 0.073 ms | 2.212 (2.176–2.233) | Fail |
| End-of-sample RSS | 28.19 MiB | 91.32 MiB | 0.308 (0.307–0.311) | Pass; peak/steady Unknown |

The refreshed score replaces the preceding B row for current status. It remains
a route-slice result, and CPU still misses the 2x threshold. Raw evidence is
the 20-pair JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/b-after-tiered-implementation-16routes-paired-20pairs-raw.json`),
SHA-256 `46d066c94ac1b68f94060bff3ac9b7c4b5023e3400e8dce2370af27fbb631d95`.
The measured ordinary B executable has SHA-256
`ea937e6dc59a41773dffc407d892f013d3c7d8a15d943fd07b27273ffaf7c2e1` and
reports `specialized-interpreter` from `vj build-info`.

Next measured target: general route selection in `std.httpRouter`. The
diagnostic count still shows roughly 24 `startsWith` host calls per request
because dispatch linearly checks candidate route segments. Any redesign must
preserve registration precedence and parameter semantics, then pass the same
response contract before timing. This does not replace completing the Rust
variant matrix; only B currently has an eligible application benchmark.

The raw 40-process record is
solution-rust-b-specialized-interpreter-current-raw.json (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-specialized-interpreter-current-raw.json`)
(SHA-256 `5c61f34391bb627fefbbf740ac94b561f502de2edbe4fb8ddb72c61da1b69dfd`).
The measured binary is SHA-256
`7f6d450afa718ac05a9b2632ff6071ddeed294b4d2b98dc19b7b134101cc8887`.
The worktree source was HEAD `4101f7a97417cbd108d906148a93a40a5a78b0f7` plus
37 modified or untracked paths. Schema setup used the existing migration
binary outside measured process time; the benchmark itself did not use the
legacy runtime executable.

The post-measurement database SHA-256 was
`df4f57d7271dc8bf149133ac3664fe74fed8c7b967f232b21c42bd8eb21f1933`. The
raw result, including every pair and response qualification, is the
authoritative reproducibility record. To repeat the same setup from the same
worktree, use a fresh run root:

```sh
VJ_BENCH_ROOT=/tmp/vj-b-current-reproduction
mkdir -p "$VJ_BENCH_ROOT/runtime"
VJ_ENV=development VJBLOG_ROOT="$VJ_BENCH_ROOT/runtime" VJBLOG_PACKAGE_ROOT=/Users/linkworld01/lab/vj/vjblog VJ_RUN_CACHE=0 /Users/linkworld01/lab/vj/vjblog/.vjbuild/migrate
cargo build --release --no-default-features --features solution-specialized-interpreter --manifest-path engine/Cargo.toml --target-dir engine/target/solutions/rust/specialized-interpreter
mkdir -p engine/target/solutions/rust/specialized-interpreter-artifacts/bin
cp engine/target/solutions/rust/specialized-interpreter/release/vj engine/target/solutions/rust/specialized-interpreter-artifacts/bin/vj
BENCHMARK_VJBLOG_LANE=source BENCHMARK_COMPARE_NODE=1 BENCHMARK_EXPECTED_VJ_SOLUTION=specialized-interpreter BENCHMARK_ROUNDS=20 BENCHMARK_REQUESTS=10000 BENCHMARK_CONCURRENCIES=4 BENCHMARK_STATISTICS_SEED=20260928 BENCHMARK_WORKLOAD_PATHS=/health,/api/categories,/api/tags,/api/archive,/api/archive/2020,/api/archive/2020/02,/api/archive/2020/03,/api/archive/2099,/api/feed,/api/metadata,/api/posts,/api/posts/fixture-one,/api/posts/fixture-absent,/api/pages/fixture-page,/api/pages/fixture-absent,/api/search?q=Quoted VJ_ARTIFACT_ROOT=engine/target/solutions/rust/specialized-interpreter-artifacts BENCHMARK_OUTPUT="$VJ_BENCH_ROOT/result.json" BENCHMARK_RUN_ROOT="$VJ_BENCH_ROOT" node scripts/benchmarks/run_vjblog_api_baseline.mjs
```

The following B paired replay is historical evidence for its recorded binary
and source identity; it is not the current-tree score. Its raw 40-process record is
solution-rust-b-specialized-interpreter-post-state-raw.json (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-specialized-interpreter-post-state-raw.json`)
(SHA-256 `4101f7a97417cbd108d906148a93a40a5a78b0f7`). The run used ordinary
`source-compiled:cold-cache` execution of `vjblog/api.vj`, 20 alternating
VJ/Node pairs, concurrency four, 10,000 requests per process, and the populated
response-contract-v2 fixture. All 20 pairs qualified. These results cover the
same 16-route slice, not complete application equivalence. The binary was
built from the worktree at HEAD `4101f7a97417cbd108d906148a93a40a5a78b0f7`
plus its then-dirty working-tree changes; the binary hash identifies the
measured executable exactly.

### Latest B category-route replay and same-binary profile

The category replay uses the exact B executable from the latest 16-route
result (SHA-256
`7f6d450afa718ac05a9b2632ff6071ddeed294b4d2b98dc19b7b134101cc8887`). Ten
interleaved pairs ran the same one-query `GET /api/categories` path, fixture,
and concurrency with 10,000 requests per process. All 10 pairs qualified.
VJ used 0.142 ms CPU per validated response versus Node's 0.060 ms: 2.367x
(95% CI 2.347-2.407). Throughput was 10,161 versus 18,997 req/s (ratio 0.535,
95% CI 0.530-0.541), and p95 was 0.417 versus 0.344 ms (ratio 1.206, 95% CI
1.181-1.231). This is a diagnostic single-route result, not a substitute for
the 16-route aggregate or proof of full-app equivalence. Raw data:
paired category replay (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-current-categories-paired-raw.json`),
SHA-256 `371bc27e24982b1c2c7aea7107710d1d1f95e2d5b48aafa1bdcb6bfb04b37c14`.

An eight-second macOS `sample` profile of that exact binary covered 250,000
validated category responses at concurrency four. `run_frame_until_suspend`
appeared on 1,965 of 3,422 main-thread samples (57.4%) and was the top frame in
1,246 samples (36.4%). This supports interpreter/task dispatch as the primary
identified request-path target; allocation and dynamic-value copy/drop remain
visible secondary costs without exclusive attribution. The diagnostic run
reported 0.143 ms CPU per response and 8,698 req/s, which are not paired scores.
Evidence:
profile-run JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-current-categories-profile-run-raw.json`),
SHA-256 `c6bacb28aa9316a3413c96eb2d1fff51a07b05763910e78043ef6bff7a9d7116`,
and compressed sample (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-current-categories-profile.sample.txt.gz`),
SHA-256 `aec9565b065b3d34783b05dd3e52bb7adfa9cb168c095c6258f30c7ba630a7cf`.

### Variant A implementation boundary

The A feature compiles checked CFG through Cranelift JIT into a native entry
point. The current lowerer supports integer and boolean literals, Int unary
`+`/`-`, Bool `!`, Int `+`/`-`/`*`, Int comparisons, Int/Bool local
loads/stores, direct calls between reachable named synchronous functions with
non-variadic Int/Bool signatures, jumps, Bool branches, and Int/Bool returns.
It declares the reachable function set before lowering bodies, so direct
recursion works. Native direct-call edges enforce the interpreter's 512-frame
activation limit; the frame-entry helper returns `RecursionLimit` before an
excess frame enters, and caller cleanup unwinds the native depth counter. A
recursive CLI execution and the unbounded-recursion error case both pass.
Function identities come from resolved declaration IDs; the emitted call
operands use Cranelift's native calling convention. The ordinary CLI test
covers a mutable Int local, nested calls, and recursive summation. Cranelift's
JIT module owns the emitted executable memory.

This is a lowering-surface milestone, not an application implementation.
Async suspension now runs through the production scheduler, including prelude
host calls, task outcomes, and liveness-driven Int/Bool local and SSA spills.
Statically resolved async calls create native child tasks with Int/Bool
arguments. Module initializers/globals, indirect calls/closures, aggregates,
non-scalar live values across await, enum matching, and host
nominal/dynamic values remain unsupported; they fail explicitly and never fall
back to B. Product-path regression tests cover child arguments, a child await,
and parent continuation. At this historical milestone the A Release library suite was 209/212 and its
CLI suite was 9/63 at that historical milestone; the current result is 220/223
library tests and 14/68 CLI tests. Unique function values flowing through local
slots and same-target phis are supported, as is generated dispatch among
multiple statically known function IDs stored in a mutable local. Indexed
middleware remains a hard compile error, so the ordinary VJBlog route gate
cannot run and every A performance metric remains Unknown. Scalar smoke tests do
not establish application parity.

The shared native ABI v3 layout is defined in
`engine/include/vj/native_abi.h` and mirrored in `engine/src/native_abi.rs`.
Rust size/alignment/offset tests pass, and the header's assertions compile as
C11 and C++20. The generated Cranelift entry wrapper writes its Int result
through the `VjValue` ABI record. Persistent continuation slots and
call-scoped arguments occupy separate pointer/count pairs in `VjNativeFrame`,
so caller arguments cannot be mistaken for heap-scanned or suspended state.
A registered C ABI thunk routes synchronous host calls through shared runtime
state; Int/Bool values cross the boundary and host failures return through the
native call chain. General dynamic-value conversion, async continuations,
nominal host values, and VJBlog execution remain unimplemented.

`ExecutionState::new` owns construction of the heap, task arena, callback
registry, initialization state, and suspension liveness. Both the specialized
interpreter and native baseline use it, so synchronous native host calls share
runtime ownership instead of creating a second state. The native callback
contains panics and propagates host errors, while dynamic object handles,
source-aware errors, async suspension, and collector root integration remain
open.

### Variant B historical paired measurements

Raw pairs and validation results are in
solution-rust-b-specialized-interpreter-raw.json (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-specialized-interpreter-raw.json`).
The binary reported `specialized-interpreter`, matching the requested
`BENCHMARK_EXPECTED_VJ_SOLUTION`; all twenty interleaved pairs qualified.
The measured source identity was HEAD
`4101f7a97417cbd108d906148a93a40a5a78b0f7` plus a working tree with 33
modified/untracked paths. The build command was
`cargo build --release --no-default-features --features solution-specialized-interpreter --manifest-path engine/Cargo.toml --target-dir engine/target/solutions/rust/specialized-interpreter`;
the product binary SHA-256 was
`cffb19c6bcfbb8de8f119f0af5dd9f98ced8ba3104d1fee1d699958c94df24b8`. The
schema-verified database was cloned from SHA-256
`57446d8b2ef4e26aa779f8fe4b18f3d3310a7ff23b2c963b1888ea38b7a1fe70` before
the response fixture was seeded.

| Metric | VJ median | Node median | Paired VJ/Node ratio (95% CI) | Gate |
| --- | ---: | ---: | ---: | --- |
| Listener ready | 22.337 ms | 60.654 ms | 0.380 (0.346–0.419) | Pass |
| All paths ready | 28.628 ms | 67.658 ms | 0.435 (0.399–0.470) | Pass |
| Throughput | 8,569 req/s | 15,433 req/s | 0.554 (0.553–0.557) | Pass |
| p95 latency | 0.688 ms | 0.425 ms | 1.621 (1.605–1.630) | Pass |
| CPU per valid response | 0.183 ms | 0.074 ms | 2.473 (2.459–2.490) | Fail |
| End-of-sample RSS | 27.83 MiB | 91.17 MiB | 0.305 (0.304–0.306) | Pass; peak/steady Unknown |

That specialized-interpreter binary satisfied readiness, throughput,
p95, and sampled RSS gates on this route slice, but CPU per response was 23.6%
over the 2x ceiling. A preceding ten-pair replay of the then-same feature
measured 2.446x CPU/response and 0.569x throughput. The 20-pair result is the
latest qualified result for its exact binary and source identity, not the
current post-`ExecutionState` build score. No full-application, peak/steady
memory, first business response, or warm-artifact startup conclusion follows
from that old slice.

### Variant B current-worktree paired measurement (2026-09-29, superseded)

The current-worktree rerun used the ordinary source lane for
`vjblog/api.vj`, Node v24.14.1, the populated response-contract-v2 fixture,
the fixed 16-route workload, concurrency four, 10,000 measured requests per
process, 20 interleaved pairs, 10,000 bootstrap samples, and seed `20260928`.
Source/run caches were disabled. All 20 pairs validated response status,
exact body, required headers, and the selected execution identity. Full
application differential equivalence remains incomplete, so this is a
qualified route-slice result rather than a full-application claim.

The VJ executable reports `specialized-interpreter` and has SHA-256
`05d36405efca6c5a6ddce59a59d9bd29503a89566e8b3b861a72759a5ca99f14`. The
source was HEAD `4101f7a97417cbd108d906148a93a40a5a78b0f7` plus the then-dirty
working tree. The isolated database was provisioned before measurement under
`engine/target/solutions/rust/b-current-20260929/runtime`; setup time is
excluded. The complete 40-process result and route validation record is
solution-rust-b-current-2026-09-29-raw.json (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-current-2026-09-29-raw.json`),
SHA-256 `3a48cf250da2a584336c81890b8804516e8b353b35542e852e180b32ae462133`.

| Metric | VJ median | Node median | Paired VJ/Node ratio (95% CI) | 2x gate |
| --- | ---: | ---: | ---: | --- |
| Listener ready | 20.612 ms | 60.655 ms | 0.344 (0.336–0.416) | Pass |
| All paths ready | 27.062 ms | 67.317 ms | 0.402 (0.389–0.461) | Pass |
| Throughput | 10,008 req/s | 15,730 req/s | 0.636 (0.632–0.646) | Pass |
| p95 latency | 0.583 ms | 0.412 ms | 1.415 (1.395–1.425) | Pass |
| CPU per valid response | 0.164 ms | 0.072 ms | 2.269 (2.221–2.283) | Fail |
| End-of-sample RSS | 27.94 MiB | 91.28 MiB | 0.307 (0.305–0.308) | Pass; peak/steady Unknown |

This confirms the current interpreter's CPU-per-response gap remains near the
previously observed 2.3x range after the current shared-source changes. Startup
and sampled memory remain within the initial 2x gate on this route slice; CPU
per response remains the blocking measured metric. It does not identify the
current exclusive CPU cost by itself.

The post-extraction B rebuild passed 192 library tests, one binary test, and
60 CLI integration tests. The first rerun attempt used the Rust executable to
compile the legacy `migrate.vj` graph and stopped before starting a server. Its
242 unresolved-import/name diagnostics belong to that migration graph; they do
not establish that `api.vj` fails. The valid rerun prepared the isolated schema
with the separately built migration executable, then launched the measured
application with the current Rust B executable through the ordinary source
lane. A one-pair preflight and the 20-pair run both passed all 16 route response
checks. The failed provisioning diagnostic is retained as
solution-rust-b-state-extraction-integration-failure-raw.json (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-state-extraction-integration-failure-raw.json`)
(SHA-256 `c5c439cd25b3cff0905f82c6f8bc280370e878cbe8086217f816b3cda6b105bd`);
it contains no request timing samples and is not a performance result.

### Variant B tail-await fusion replay (2026-09-29)

The interpreter now recognizes only an async call whose result is immediately
awaited and directly returned from the function. In that shape, the parent
task record is reused as the callee frame; non-tail awaits keep their distinct
child task and parent continuation. Focused tests verify both paths, including
that the fused child waits on the original pending task and returns its value.
The complete B suite passed 195 library tests, one binary test, and 60 CLI
tests. The shared Rust C suite also passed 200 library tests, one binary test,
and 60 CLI tests.

The new B binary reports `specialized-interpreter`, has SHA-256
`e2a4cd5c6c0409e0848fb11fcf31f515443dc09c60278c97b697af1b0a844dd8`, and was
measured through ordinary cache-cold `vj run vjblog/api.vj`. The same 16-route,
populated-fixture, 20-pair, 10,000-request-per-process workload qualified all
20 pairs. Full-app differential equivalence remains incomplete. The raw
40-process evidence is
solution-rust-b-tail-await-current-2026-09-29-raw.json (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-tail-await-current-2026-09-29-raw.json`),
SHA-256 `3db0e4e352230a6c5da937bcb3672269cb9044ca080c10f4efe39a8f01353cb5`.
The isolated database was provisioned outside the measured interval and has
SHA-256 `d91f00d8cfffe6b28e52aa71195ca6ee45afceab9c6c2c0d36062c2210e50185`.

| Metric | VJ median | Node median | Paired VJ/Node ratio (95% CI) | 2x gate |
| --- | ---: | ---: | ---: | --- |
| Listener ready | 20.485 ms | 61.319 ms | 0.335 (0.330–0.396) | Pass |
| All paths ready | 26.816 ms | 67.876 ms | 0.393 (0.382–0.437) | Pass |
| Throughput | 10,375 req/s | 15,741 req/s | 0.659 (0.653–0.668) | Pass |
| p95 latency | 0.567 ms | 0.412 ms | 1.359 (1.346–1.385) | Pass |
| CPU per valid response | 0.160 ms | 0.072 ms | 2.205 (2.181–2.236) | Fail |
| End-of-sample RSS | 28.09 MiB | 91.13 MiB | 0.308 (0.306–0.310) | Pass; peak/steady Unknown |

The preceding B replay measured 2.269x CPU per response; this replay measured
2.205x. That cross-run difference is small and has no paired before/after
control, so it does not establish a causal speedup from tail-await fusion.
The 2x CPU gate still fails. Do not treat this change as the main solution to
the workload gap.

### Variant B iterative-dispatch correctness repair and current replay (2026-09-29)

The B dispatcher had two identity-loss defects on ordinary asynchronous call
paths. When synchronous dispatch advanced into a callee and then encountered an
async call, the suspended continuation restored the child function identity in
place of the actual caller. Separately, a closure CFG suspension was parked
using a stale outer function identity, so liveness lookup did not match the
frame being suspended. These defects could lose the awaited value or fail to
find the correct live slots. The repair carries the caller identity through
async-call outcomes and the exact suspending function through suspension
outcomes. Runtime tasks now retain declaration-versus-closure identity, and
async closure invocation starts a task with its captures. Liveness analysis
includes suspending closure CFGs. This is a correctness repair to B, not a new
execution solution.

The repaired source passed the full B suite (195 library tests, one binary
test, and 60 CLI tests) and the full C feature suite (200 library tests, one
binary test, and 60 CLI tests). The B release executable reports
`specialized-interpreter` and has SHA-256
`de47083188490856fed20b23411713728ef16b34a2f213ac611ce902576f1eaf`. Its
ordinary cache-cold source run used the shared 16-route workload and 20
interleaved 10,000-request pairs; all 20 pairs passed response and execution
identity validation. Raw evidence:
solution-rust-b-current-dispatch-2026-09-29-raw.json (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-current-dispatch-2026-09-29-raw.json`),
SHA-256 `78954801f1c1a1e2a5a0b799c8f7555cbd518ee62e7f5fd07e6b730c18f4a0fc`.

| Metric | VJ median | Node median | Paired VJ/Node ratio (95% CI) | 2x gate |
| --- | ---: | ---: | ---: | --- |
| Listener ready | 20.498 ms | 60.649 ms | 0.343 (0.335–0.410) | Pass |
| All paths ready | 26.745 ms | 67.599 ms | 0.395 (0.391–0.454) | Pass |
| Throughput | 10,242 req/s | 15,804 req/s | 0.648 (0.641–0.661) | Pass |
| p95 latency | 0.567 ms | 0.412 ms | 1.375 (1.362–1.386) | Pass |
| CPU per valid response | 0.161 ms | 0.072 ms | 2.229 (2.194–2.243) | Fail |
| End-of-sample RSS | 28.05 MiB | 91.21 MiB | 0.307 (0.306–0.307) | Pass; peak/steady Unknown |

This replay is a fresh qualified result for the repaired executable. The
previous 2.205x CPU result belongs to the earlier tail-await binary and is
retained as historical evidence. The new result does not establish a causal
performance regression or improvement because it has no same-session paired
before/after control. The confirmed next cost target remains CPU per validated
response; the score stays failed at 2.229x Node.

### Variant B earlier dense-slot build CPU profile (historical diagnostic)

An eight-second macOS `sample` recording was collected from the exact Rust B
binary during a separate ordinary source-lane run serving 500,000 validated
`/api/categories` responses at concurrency four. The diagnostic replay
validated all 500,000 response statuses, bodies, and headers. It is not a
paired VJ/Node result, and none of its elapsed time, throughput, or CPU values
is eligible for the score table.

The main thread contributed 3,406 samples in the capture. Its sorted
top-of-stack counts included:

| Top frame | Samples | Share of main-thread samples |
| --- | ---: | ---: |
| `Interpreter::run_frame_until_suspend` | 1,262 | 37.1% |
| macOS tiny allocator | 275 | 8.1% |
| `RuntimeValue::clone` | 223 | 6.5% |
| macOS free path | 207 | 6.1% |
| `RuntimeValue` drop glue | 170 | 5.0% |

These are mutually exclusive top-frame counts for this sampled window, not
stable per-request costs or whole-process exclusive percentages. They confirm
that the current Rust B path still spends a substantial part of sampled
main-thread CPU in interpreter dispatch and dynamic-value lifetime work.
Native baseline A must therefore remove repeated CFG dispatch from the actual
VJBlog async request path, while its typed value lowering should avoid carrying
boxed `RuntimeValue` traffic through statically typed scalar operations. The
profile does not predict the resulting speedup; only the paired full route
benchmark can establish it.

The raw recording and its paired workload diagnostic record are
compressed sample output (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-category-500k-profile.sample.txt.gz`)
and
500,000-response diagnostic JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-category-500k-diagnostic.json`).
The measured executable SHA-256 is
`cffb19c6bcfbb8de8f119f0af5dd9f98ced8ba3104d1fee1d699958c94df24b8`; this is
not the current iterative-dispatch binary.
The diagnostic JSON SHA-256 is
`7a9875dc66b3c1470fddfad6b6de22c0769abe64d6f732ca77cdd2c0cb9ad7c0`; the
compressed sample SHA-256 is
`adafa3eaad2c04e5383818760ac1ae69bb7cfda59d551ce360ab532f381c1b37`.
This one-process diagnostic measured 9,423 req/s and 0.1428 ms CPU per
validated response, but has no interleaved Node control and is not a gate
result.

### Variant B tail-await build CPU profile (diagnostic only, 2026-09-29)

The exact binary from the tail-await paired replay was profiled during an
ordinary source-lane run of 250,000 validated `GET /api/categories` responses
at concurrency four. Status, body, header, and execution identity validation
passed for every response. The 8-second `/usr/bin/sample` recording contained
3,367 main-thread samples. This was not a paired Node run, and its request CPU
(`0.12088 ms`), throughput (`10,551 req/s`), and p95 (`1.308 ms`) are
diagnostic only.

`Interpreter::run_frame_until_suspend` occurred in 2,256 main-thread stacks
(67.0% inclusive) and was the top frame in 1,199 samples (35.6%). The nested
call path repeatedly returned through `call_value`, `invoke`,
`advance_task`, and another interpreter frame. Top-of-stack counts also
included tiny allocation (273; 8.1%), `RuntimeValue::clone` (239; 7.1%), free
(190; 5.6%), `RuntimeValue` drop (185; 5.5%), and SipHash (97; 2.9%). These
counts overlap with inclusive call paths and are sampled stack evidence, not
per-request operation counts or causal CPU shares. The profile confirms that
tail-await fusion did not remove the dominant general CFG dispatch path for
this route. It also shows `parse_integer` and string replacement nested inside
that path, so application-level parsing and allocation remain candidates for
cost attribution alongside VM dispatch.

The profiler output is
compressed sample (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-tail-await-categories-profile-2026-09-29.sample.txt.gz`),
SHA-256 `6a8241b947265e7c064aea2dc06dd124018d4d347dfc87cd7a651d3c25030aa7`;
the validating diagnostic JSON is
profile run record (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-tail-await-categories-profile-2026-09-29-raw.json`),
SHA-256 `413ae84ab7cb70691ce3f38bcf92fbcb69a40bc21233075d24a8c6dd96a66f79`.
The profiled executable SHA-256 matches the paired binary:
`e2a4cd5c6c0409e0848fb11fcf31f515443dc09c60278c97b697af1b0a844dd8`.

### Variant B repaired iterative-dispatch CPU profile (diagnostic only, 2026-09-29)

An eight-second macOS `sample` capture was collected from the exact repaired B
binary during an ordinary source-lane run of 250,000 validated
`GET /api/categories` responses at concurrency four. Every response passed
status, body, header, and execution-identity validation. The paired benchmark
table above remains the only qualified VJ/Node result; this single-process
profile run's 0.12164 ms CPU per response, 10,458 req/s, and 1.337 ms p95 are
diagnostic only.

The main thread contributed 3,440 samples. The interpreter's
`run_frame_until_suspend` was the top frame in 1,352 samples (39.3%). The
process-wide top-frame counts also included tiny allocation (303),
`RuntimeValue::clone` (221), `RuntimeValue` drop glue (200), free (182), and
SipHash (104). These are sampled top-frame counts, not exclusive component
costs or per-request operation counts. The repaired dispatcher therefore
restores correct async/callback frame identity without removing the generic
CFG instruction loop or dynamic-value lifetime costs. It does not change the
backend decision: direct native execution of the real async request path is
still the strongest experiment for eliminating repeated CFG dispatch; scalar
boxing and allocation need separate attribution after that path exists.

The exact binary SHA-256 is
`de47083188490856fed20b23411713728ef16b34a2f213ac611ce902576f1eaf`. The
compressed sample (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-current-dispatch-categories-profile-2026-09-29.sample.txt.gz`)
SHA-256 is
`168c2af3ddfe75f98c0307cd95645ca93ed2c8ff859d91c7b6366bfb0da89e75`; its
validated diagnostic run record (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-current-dispatch-categories-profile-run-2026-09-29-raw.json`)
SHA-256 is
`89952f0cfa95e353c3a4ec019cb1006b4e80d95df66593283b9674d6ddcfc04e`.

### Variant B broad-route Time Profiler capture (diagnostic only, 2026-09-29)

A 15-second macOS Instruments Time Profiler capture covered one ordinary,
source-cold Rust B process serving the same 16 populated public routes used by
the paired benchmark. The load replay issued 100,000 requests at concurrency
four and validated all response statuses, bodies, and headers. Its standalone
runner record reports 9,975 requests/second and 0.1656 ms process CPU per
validated response. This was one unpaired diagnostic replay under Instruments;
these timings are not score-table results and must not be compared directly to
the uninstrumented Node median.

The profiler sampled the VJ process for 14,838 weighted CPU milliseconds. Its
largest self frame was `Interpreter::run_frame_until_suspend` at 671 ms (4.52%
of process sample weight). The largest inclusive VJ frames were the same
interpreter loop at 2,675 ms (18.03%), `call_value` at 2,056 ms (13.86%),
`invoke_closure_value_with_scope` at 1,535 ms (10.35%),
`execute_function_with_captures` at 1,525 ms (10.28%), `settle_task` at 1,329
ms (8.96%), and `advance_task` at 1,322 ms (8.91%). Inclusive weights overlap
and must not be added. The process CPU was distributed across the main thread
(8,968 ms, 60.44%), `vj-host-services` (3,209 ms, 21.63%), and five SQLite
workers combined (2,661 ms, 17.94%). No one self frame dominates this capture.

This broad-route result strengthens the architectural diagnosis: this workload
spends CPU across repeated generic frame dispatch, dynamic function/closure
calls, async task settlement, host services, and value allocation/lifetime.
The synchronous scalar JIT in C cannot address that path; its separate
diagnostic still records zero native calls for the representative request.
These samples narrow the implementation target to native coverage of the real
async closure and host-call path, including suspension/resumption and shared
scheduler ownership. They do not establish that interpreter dispatch alone
explains the 2.219x paired CPU ratio, nor predict a speedup. The next A/C gate
must count actual generated native calls on this exact route workload, preserve
all task/GC/cancellation semantics, and then rerun the counterbalanced paired
benchmark.

Reproduction used the Release `specialized-interpreter` binary with SHA-256
`3bfb782b69860cb730916aa5f3933f91dfe8f613cae735805f7e2ef3f40189fb`, built
from source HEAD `4101f7a97417cbd108d906148a93a40a5a78b0f7` plus the dirty
worktree. The 16-route source-lane runner command and complete response
validation record are in the
raw diagnostic JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-16route-timeprof-diagnostic-2026-09-29-raw.json`),
SHA-256
`0eec6c24cd8964c3af58c24ad4e5d8d7f7a80eaafcb7aa922e76e1a652dd8845`.
The process-filtered profile summary (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-16route-timeprof-summary-2026-09-29.json`),
SHA-256
`dda6591dedeb17b7fd303ea8724a56cd15fede9247578d4c87e1bbe49cd953c2`, was
generated by `scripts/benchmarks/analyze_xctrace_profile.py`. To reproduce a
capture, build and expose the exact feature-selected binary:

```sh
cargo build --release --manifest-path engine/Cargo.toml --no-default-features --features solution-specialized-interpreter --bin vj
mkdir -p /tmp/vj-current-b-profile/bin
ln -sf "$PWD/engine/target/release/vj" /tmp/vj-current-b-profile/bin/vj
```

Start the profiler, then run the benchmark in another terminal with the exact
16-route workload and one 100,000-response round:

```sh
xcrun xctrace record --template 'Time Profiler' --all-processes --time-limit 15s --output /tmp/vj-b-profile.trace
env VJ_ARTIFACT_ROOT=/tmp/vj-current-b-profile BENCHMARK_VJBLOG_LANE=source BENCHMARK_COMPARE_NODE=0 BENCHMARK_POPULATED_FIXTURE=1 BENCHMARK_ROUNDS=1 BENCHMARK_REQUESTS=100000 BENCHMARK_CONCURRENCIES=4 'BENCHMARK_WORKLOAD_PATHS=/health,/api/categories,/api/tags,/api/archive,/api/archive/2020,/api/archive/2020/02,/api/archive/2020/03,/api/archive/2099,/api/feed,/api/metadata,/api/posts,/api/posts/fixture-one,/api/posts/fixture-absent,/api/pages/fixture-page,/api/pages/fixture-absent,/api/search?q=Quoted' BENCHMARK_OUTPUT=/tmp/vj-b-profile-run.json node scripts/benchmarks/run_vjblog_api_baseline.mjs
```

After the runner reports its VJ process ID, export and isolate that process:

```sh
xcrun xctrace export /tmp/vj-b-profile.trace --xpath '/trace-toc/run[@number="1"]/data/table[@schema="time-profile"]' --output /tmp/vj-b-time-profile.xml
python3 scripts/benchmarks/analyze_xctrace_profile.py /tmp/vj-b-time-profile.xml --pid <vj-process-pid> --output /tmp/vj-b-summary.json
```

The source tree was dirty during this capture, so the binary hash, build
identity, workload record, and filtered summary define this diagnostic; it is
not a clean-checkout reproduction or a performance gate result.

### Variant B bounded synchronous-frame reuse replay (2026-09-29)

The B interpreter now recycles empty synchronous call frames within one
execution state. It reuses only frames whose retained local and value slot
capacities fit the callee, clears values and per-activation state before reuse,
and bounds retention to 32 frames and 32,768 combined slots. The Release B
suite passed 196 library, one binary, and 60 CLI tests. `cargo fmt --check`
and `git diff --check` passed.

The treatment binary was built with
`--no-default-features --features solution-specialized-interpreter` into the
distinct target directory
`engine/target/solutions/rust/specialized-interpreter-frame-pool`; its SHA-256
is `fce7257d700639b572ac572dd2ae809975f629b6376518c1553aacc4da784891`. The
retained pre-change binary SHA-256 is
`9e64f538d5d694f4573fafd09ad3335b285bc00dc2914a41e56bd5cc4d60e131`. Each was
run through ordinary cold-source `vj run vjblog/api.vj`, with the same
populated response-contract-v2 fixture, 16 routes, 20 alternating VJ/Node
pairs, 10,000 requests per process, concurrency four, and bootstrap seed
20260929. All 20 pairs qualified on exact response status/body/headers and
execution identity. The retained binary is the control; the source tree was
HEAD `4101f7a97417cbd108d906148a93a40a5a78b0f7` plus dirty working-tree
changes.

| Metric | Frame-pool VJ | Node | VJ/Node ratio (95% CI) |
| --- | ---: | ---: | ---: |
| First health readiness | 25.396 ms | 60.800 ms | 0.373 (0.331–0.422) |
| All 16 paths ready | 30.585 ms | 67.616 ms | 0.412 (0.381–0.459) |
| Throughput | 10,704 req/s | 15,835 req/s | 0.680 (0.669–0.684) |
| p95 | 0.547 ms | 0.413 ms | 1.334 (1.310–1.343) |
| CPU per validated response | 0.156 ms | 0.072 ms | 2.161 (2.137–2.181) |
| End RSS | 27.75 MiB | 91.31 MiB | 0.304 (0.303–0.306) |

The same-seed control measured CPU at 0.1595/0.072 ms and 2.207x (95% CI
2.181–2.234), throughput at 10,330 req/s, and p95 at 0.565 ms. The CPU gate
still fails, and the delta is too small to explain the dominant gap. Because
the two VJ/Node sweeps were run separately rather than alternating treatment
and control within one sweep, treat the shift as directional evidence, not a
final causal estimate. The profile still points to generic CFG dispatch as
the largest sampled path. Full-app equivalence, peak/steady memory, first
business response, and warm-artifact startup remain Unknown.

Raw treatment:
JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-frame-pool-2026-09-29-raw.json`),
SHA-256 `3a83b9c48d7008730711a20b9bbdbb9a8098a3bc8b9b9a4647d4b02ef091332b`.
Raw control:
JSON (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-frame-pool-control-2026-09-29-raw.json`),
SHA-256 `b348089da4565a2a553d781e19da966e60834d4e0c62dc852c45b7f428e1f054`.

A separate 15-second `xctrace` Time Profiler capture overlapped one ordinary
100,000-response sweep on the same binary and 16-route workload. The selected
request-serving PID accumulated 14,330 sampled CPU-ms. On its 8,655 ms main
thread, `run_frame_until_suspend` was present inclusively in 2,546 ms (29.4%)
and was the leaf in 702 ms (8.1%). Tiny allocation and free leaves were 3.7%
and 3.2%; `RuntimeValue` drop glue was 1.9% and clone was 1.5%. The host-service
thread used 3,108 sampled CPU-ms, while three SQLite workers each used about
645–650 ms. 62.2% of main-thread leaf samples were unknown or deduplicated, so
this is diagnostic call-path evidence, not exclusive CPU attribution and not
a performance gate. Archive and summary:
compressed xctrace XML (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-frame-pool-time-profile-2026-09-29.xml.gz`),
profile summary (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-frame-pool-time-profile-summary-2026-09-29.json`),
raw benchmark run (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-frame-pool-profile-run-2026-09-29-raw.json`).

### Variant B block-local dispatch profile (2026-09-29)

The block-local dispatch binary was profiled separately using `xctrace` during
one ordinary source-cold `vj run vjblog/api.vj` process serving 100,000
validated requests across the same 16 routes at concurrency four. The build
identity was `specialized-interpreter`, binary SHA-256
`455efd3d0a724259eafd13abd84311d8ac6f6cfc01a75e004f45966da93b39df`. This is
a diagnostic capture, not a paired benchmark or an updated score. The runner
reported 0.1619 ms process CPU per validated response during profiling; that
instrumented value must not be compared with unprofiled acceptance runs.

The selected serving PID accumulated 15,826 weighted CPU-ms. The interpreter
dispatch method was a 4.88% self leaf and appeared in 17.31% of sampled stacks
inclusively. The main thread accounted for 56.95% of process samples, the host-
services thread for 20.75%, and five SQLite workers together for 22.30%.
Allocation and free leaves were 4.16% and 3.00%; `RuntimeValue` drop and clone
were 1.07% and 1.00%. Sampling shows that dispatch remains material but is no
longer the only visible cost center. Inclusive stack shares overlap and cannot
be summed as exclusive subsystem costs. The profile does not establish that
host services, SQLite, or the interpreter alone causes the remaining CPU gap.

The archive contains the compressed xctrace XML (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-block-loop-time-profile-2026-09-29.xml.gz`),
filtered profile summary (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-block-loop-time-profile-summary-2026-09-29.json`),
and raw 100,000-request run (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-block-loop-profile-run-2026-09-29-raw.json`).
The profile was exported from PID 65265 with
`scripts/benchmarks/analyze_xctrace_profile.py`. The run validated all 100,000
response bodies and headers and completed the configured status checks.

### Variant B block-local dispatch benchmark (2026-09-29)

The interpreter now resolves and validates a CFG block once, then executes its
instructions in an inner loop until control leaves that block. Calls, returns,
suspension, and other control transfers return to the outer dispatch loop. This
removes the repeated block lookup and validation from each instruction without
changing the public runner or using a prepared execution path. The targeted
change is in `engine/src/execution.rs::run_frame_dispatch`.

The B Release suite passed 196 library, one binary, and 60 CLI tests. Shared
feature validation also passed C (201 library, one binary, 60 CLI); A was
210/213 library tests at that historical benchmark stage and later reached
221/224 library tests plus 14/68 CLI tests. The latest full A Release library
run is 223/226; 14/68 remains the last recorded CLI result. The
two treatment sweeps each used the ordinary source-cold 16-route workload, 20
interleaved pairs, 10,000 requests per process, concurrency four, response-
contract-v2 fixture, and exact response plus execution-identity validation.
The treatment binary identity is `specialized-interpreter`, SHA-256
`455efd3d0a724259eafd13abd84311d8ac6f6cfc01a75e004f45966da93b39df`.

| Metric | First treatment VJ / Node | Ratio (95% CI) | Repeat treatment VJ / Node | Ratio (95% CI) | Gate |
| --- | ---: | ---: | ---: | ---: | --- |
| First health readiness | 24.313 / 64.860 ms | 0.375 (0.366–0.387) | 25.773 / 61.248 ms | 0.413 (0.386–0.425) | Pass |
| All paths ready | 29.491 / 71.454 ms | 0.413 (0.406–0.425) | 30.923 / 68.069 ms | 0.453 (0.433–0.457) | Pass |
| Throughput | 11,307 / 15,197 req/s | 0.743 (0.740–0.746) | 11,291 / 15,244 req/s | 0.741 (0.736–0.746) | Pass |
| p95 | 0.526 / 0.438 ms | 1.201 (1.194–1.207) | 0.527 / 0.437 ms | 1.208 (1.195–1.216) | Pass |
| CPU per valid response | 0.1495 / 0.074 ms | 2.014 (2.000–2.027) | 0.150 / 0.074 ms | 2.027 (2.020–2.040) | Fail |
| End RSS | 28.07 / 91.23 MiB | 0.308 | 27.77 / 91.11 MiB | 0.305 (0.304–0.307) | Pass; peak/steady Unknown |

#### Matched 16-route control replay

A fresh replay of the same block-loop binary used the fixed 16-route workload,
10 interleaved pairs, 10,000 requests per process, concurrency four, Node
v24.14.1, the populated response-contract-v2 fixture, and seed 20260929. All
10 pairs passed exact status/body/header and execution-identity checks. It
measured 25.628 ms to first health readiness (0.418x Node), 31.206 ms to all
paths ready (0.458x), 10,978 versus 15,050 req/s (0.730x), 0.539 versus
0.444 ms p95 (1.208x), 0.154 versus 0.076 ms CPU per valid response (2.033x,
95% CI 1.994–2.060), and 28.17 versus 91.30 MiB end RSS (0.309x). The CPU
point estimate is above 2x and the interval straddles that threshold. This
matches the prior 16-route windows far more closely than the 1.920x three-route
control; route count and route mix must be treated as part of benchmark
identity. Full-app parity remains Unknown.

Raw record: matched replay (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-block-loop-16routes-revalidated-2026-09-29-raw.json`), SHA-256 `7a3f6061fd4c0de10c643a8545b724cc33adc1e3361cbe25bb2749fcf6fae743`.

The repeated frame-pool-only control measured 0.155 / 0.0745 ms CPU per
response, ratio 2.094 (2.067–2.109), and 10,700 / 15,201 req/s, ratio 0.703
(0.698–0.708). The treatments are directionally better than this separate
control in CPU and throughput, but their source runs were not a fully
interleaved treatment/control experiment. The repeat treatment interval is
still above the 2x CPU gate. This change therefore reduces measured CPU cost
but does not close the target. Do not treat profiler shares as causal
confirmation; see the separate post-change profile above.

The complete pair records, raw data, and hashes are linked from the matrix row
above. The repeated treatment raw record is
here (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-basic-block-dispatch-repeat-2026-09-29-raw.json`);
the first treatment and repeat control are linked there as well.

### Variant B static-route index experiment (2026-09-29)

The experiment added a stable sorted `(method, path)` index for static routes,
used binary search for exact matches, retained only dynamic routes in the
fallback candidate list, and preclassified dynamic segments at route-table
construction. This was a normal `std.httpRouter.serve` path; it did not bypass
source compilation, request parsing, handlers, or response validation. The
Release B binary had SHA-256
`c56691d97c70778bb0fe46f51a53013ec8a66c84242c22a389e877bfb75f8ec4` and the
same `specialized-interpreter` execution identity. The full engine test suite
passed while the index was present: 196 library tests, one binary test, and 60
CLI tests, including the HTTP test for dynamic parameters and static-route
precedence.

The control was the retained block-loop binary (`455efd3d...`), built before
the route-index source change. Each run used 10 paired source-cold rounds over
the exact same three-route slice (`/health`, `/api/posts`, `/api/metadata`),
10,000 requests per process, concurrency four, Node v24.14.1, the same
response-contract-v2 fixture and seed, exact sampled response checks, and
execution identity validation. Each measured window independently validated
all 10 pairs. This experiment is separate from the 16-route B score above.

| Metric | Block-loop control | Route index treatment 1 | Route index treatment 2 |
| --- | ---: | ---: | ---: |
| First health readiness | 24.302 ms (0.401x; 0.387–0.406) | 24.263 ms (0.396x; 0.383–0.401) | 24.352 ms (0.400x; 0.366–0.403) |
| All paths ready | 25.412 ms (0.406x; 0.391–0.410) | 25.252 ms (0.399x; 0.389–0.403) | 25.367 ms (0.403x; 0.370–0.406) |
| Throughput | 15,875 req/s (0.959x; 0.941–0.984) | 16,391 req/s (0.986x; 0.981–0.991) | 16,002 req/s (0.967x; 0.947–0.982) |
| p95 | 0.338 ms (0.870x; 0.855–0.908) | 0.330 ms (0.855x; 0.847–0.866) | 0.337 ms (0.866x; 0.851–0.892) |
| CPU / valid response | 0.133 ms (1.920x; 1.884–1.957) | 0.129 ms (1.870x; 1.857–1.884) | 0.132 ms (1.913x; 1.884–1.929) |
| End RSS | 27.85 MiB (0.300x; 0.298–0.302) | 27.80 MiB (0.298x; 0.297–0.300) | 27.72 MiB (0.299x; 0.296–0.301) |

The first treatment's CPU interval only touches the control's lower bound; the
second treatment overlaps the control. Its 0.001 ms CPU median change, repeat
result, and overlapping throughput intervals do not justify keeping the extra
route index. The index implementation was removed. This is a rejected
experiment, not an accepted B speedup. Because these three-route samples do
not match the earlier 16-route workload, they neither confirm nor explain its
2.027x CPU result. The matched 16-route rerun controls the 2x-gate status.

The exact raw records are control (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-route-index-control-2026-09-29-raw.json`),
SHA-256 `5e186defb273e9892213a73aa25e023a1bdce4339ac908720ca81ef57f8b136f`;
treatment 1 (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-route-index-2026-09-29-raw.json`),
SHA-256 `4813bfc601cb197b1a21045391bb75f4a38542ba95c5a575e9f9733baa46a1e6`;
and treatment 2 (unavailable retained target: `evidence/vjblog-public-routes-2026-09-28/solution-rust-b-route-index-repeat-2026-09-29-raw.json`),
SHA-256 `d5466da156106b922bf30380b052757dddd8f02164cb1102040255350a78b023`.
Only the configured three sampled routes are response-equivalence validated;
full-application parity, artifact-warm startup, peak/steady memory, and first
business response remain Unknown.

## C++ variant results

The C++ phase is active and is the only current implementation phase. Its live
per-strategy status is the C++ implementation table at the beginning of this
document. All five C++ strategies have distinct CMake selectors. A, B, and C
also have existing Cargo selectors and run through ordinary `vj run` for
partial subsets. D and E are standalone C++ implementations but are not
connected to ordinary `vj run`. None is application-complete or
benchmark-eligible. The historical Rust
measurements below remain historical evidence; they do not satisfy the C++
comparison gate or authorize new Rust implementation work.

### C++ B Task-handle ownership gate (2026-09-29)

Before allowing the C++ engine to retain a VJ Task across a suspension, task
handles now carry their owning `TaskArena` identity in `VjValue.auxiliary`;
the scheduler rejects handles from another interpreter even when slot and
generation match. Active engine roots and parked native continuations trace
Task handles separately from managed heap-value handles. This establishes an
ownership and GC prerequisite for a shared C++/Rust scheduler boundary; it
does not implement C++ suspension or change any performance score.

Release validation after the change: the targeted Rust native-baseline task
continuation tests passed (6 tests across the focused filters), the native
baseline ordinary-CLI subset passed 8/8, and the C++ B ordinary-CLI subset
passed 11/11. The full native-baseline library suite passed 225/228; its three
remaining failures are async-entry result lowering, computed indirect calls,
and native direct-call result typing. The full C++ B library suite passed
201/211; asynchronous entry and other unsupported semantic forms remain open.
`cargo fmt --check` and `git diff --check` passed. These are correctness and
integration checks only.

The C++ B ABI now has a retained execution owner with create/step/resume/root
enumeration operations. A direct C-ABI regression suspends on a Task handle,
checks the parked roots, injects a correctly typed result, resumes through
`ResumeValue`, rejects invalid or duplicate resume attempts, and checks that
the awaited VJ type index survives the suspension ABI. The Rust Task scheduler
does not yet own these C++ execution handles, so product execution
still rejects reachable async functions. Ordinary
`vj run vjblog/api.vj`, full-route parity, and all C++ B performance metrics
remain unmeasured. The measured 2.367x CPU-per-response Rust B category-route
ratio belongs to a different executable and is not a score for C++ B. Its
same-binary profile found the interpreter/task-dispatch call path in 57.4% of
main-thread samples, but that inclusive sample share does not prove exclusive
cost or explain the entire ratio. C++ B's pending work remains resumable
activation and Task-owner integration, followed by the ordinary full-workload
benchmark; no speedup is claimed here.

### C++ ordinary-entry reachability probe (2026-09-29)

The same VJBlog entry was invoked through both existing native C++ feature
selections without changing Rust sources. C++ A stops with
`C++ scalar backend requires a synchronous entry without parameters or
captures`. C++ B builds and reaches its checked-CFG adapter, then rejects a
reachable asynchronous function before calling the C++ scheduler. This matches
the adapter's current reachable-function gate; the standalone C++ B scheduler
tests do not prove that the VJ compiler's async CFG can be translated into its
descriptor ABI.

These probes identify the immediate integration boundary: the current
Rust-owned checked-CFG-to-C++ descriptor adapter declines VJBlog's async entry
before C++ execution. They are not startup measurements and do not support a
performance comparison. The C++ engine variants remain under test, but a
full-equivalence VJBlog benchmark is not eligible until a C++-owned path can
consume the checked program including its async functions and captures. No Rust
source was changed for these probes.

The awaited VJ type index is carried beside the scalar ABI tag at the
suspension boundary. The C++ B ABI test passed 1/1, its ordinary CLI subset
passed 12/12, and Cargo Release checks passed for C++ A and C. C++ A and C
standalone CTest suites also passed 1/1 each after the shared ABI layout
change. These checks establish compilation and local behavior only; they do
not qualify any variant for the application benchmark.

The C++ function descriptor carries an explicit checked async flag. C++ B
accepts valid async metadata and rejects values outside the boolean contract.
At that point in the sequence, async direct-call scheduling was not yet exposed
by the C++ execution ABI. After the descriptor change, C++ A, B, and C CTest
suites passed 1/1 each, Cargo Release checks passed for A/B/C, and the C++ B
ordinary CLI subset passed 12/12. No application benchmark or speedup is
claimed.

### C++ B managed-value host-call gate (2026-09-29)

The C ABI tags primitive results directly and transfers other non-primitive
`RuntimeValue`s through the owner-scoped generational value store. Task handles
carry and validate the TaskArena identity independently. C++ host-call root
snapshots include initialized managed values and Tasks in SSA slots, locals,
and globals. The ordinary CLI regression performs
`std.json.parse` -> opaque `Any` value -> `std.json.stringify` for an object,
number, and `null`, then checks all three serialized results through
`std.string.startsWith`; no Rust interpreter fallback is used.
The C++ B CLI subset passed 12/12, and the standalone C++ ABI suite passed
1/1. This proves these real managed host-value round trips, not async continuation,
general aggregate operations, VJBlog parity, or a performance gain. The
current execution slots are still 64-bit payloads, so exact cross-boundary
type identity beyond runtime tag/owner/result checks remains an ABI hardening
item before arbitrary untrusted descriptors are accepted.

### C++ B async direct-call boundary (2026-09-29)

C++ B now exposes a new `execution_step_with_spawn_task` ABI while preserving
the existing `execution_step` signature. When a checked callee is async, the
interpreter requires a Task result slot and asks the supplied scheduler callback
to create the child Task instead of pushing the callee onto the synchronous
activation stack. It passes typed arguments and active roots collected by the
same root enumerator used for host calls and parked executions. A C++ Release
ABI regression verifies an Int argument, a live Task root, function and arena
identities, and the returned Task handle. The callback creates a C++ child
execution from its parent; both share the same per-run module-global state. The
regression writes an Int global in the parent and reads it in the async child.
CTest passed 1/1; the ordinary C++ B CLI subset passed 12/12 after the previous
ABI change. The product runner still does not supply the callback or retain C++
continuations in a Task scheduler. VJBlog parity and performance remain
unmeasured.

## Implementation and measurement stages

1. Freeze the stage-0 binary, route list, dataset, Node control, and acceptance checker.
2. Complete distinct C++ implementations for A through E with separate CMake selections and build identities; do not expose unimplemented selectors.
3. Connect each C++ variant to the checked-program and runtime ownership boundaries, then pass full semantic and 16-route differential gates before product benchmarks.
4. Build Release in separate target directories and archive the executable hash, source revision/dirty state, dependency lockfile, selected strategy, and exact build command.
5. Run the shared cold-source lane with 10 or more interleaved pairs. Reject any pair with a response or execution-path mismatch. Repeat after any code, configuration, workload, or environment change.
6. Measure artifact-warm/AOT execution in a separate lane only after a validated artifact exists. Include artifact generation time separately and retain cold-source results.
7. After all five C++ variants are complete and benchmark-eligible, enter the Rust fallback stage only if none demonstrates a repeatable, statistically supported improvement on any core target metric. If any C++ variant is effective, continue refining the C++ track instead.
8. Update per-strategy results and evidence links. If a metric misses its gate, profile the same ordinary workload and explain the next root cause before proceeding to a more complex tier.

## Completion rule

The required first comparison is five distinct C++ implementations, each
passing the same semantics and workload gates with qualified benchmark
records. Do not treat an incomplete or unmeasured strategy as ineffective. If
all five are complete and none shows a supported improvement, then implement
the five Rust counterparts with distinct Cargo features and target
directories and compare them under the same gates. If at least one C++ strategy
is effective, Rust counterparts are out of scope while the C++ track continues
toward the target. A compile-only feature, a runtime alias to another variant,
a microbenchmark, or a subset of the 16 routes does not qualify as a result.

## C++-only verification update (2026-09-29)

All five CMake selections configured and built in separate Release directories
and passed three CTests each: native baseline, typed-slot interpreter, tiered
JIT, trace JIT, and whole-program AOT each pass their strategy suite, the shared
checked-scalar-lowering suite, and the shared value-store suite. The four LLVM-backed selections
use the installed Homebrew LLVM 22.1.8 package through
`-DLLVM_DIR=/opt/homebrew/opt/llvm/lib/cmake/llvm`; an initial configure attempt
without this argument failed, and configuring with the recorded path succeeded.
These are backend build and unit-test results only. They do not compare startup
or sustained application performance.

The new `CheckedScalarProgram` C++ lowering converts checked legacy C++ IR for
synchronous scalar functions into the common backend ABI. Its fixture contains
integer constants and addition: A, B, C, and D execute that same lowered program
and return 42; E emits a non-empty object from it. Trace JIT now accepts a
function with no eligible loop and executes its interpreter path, while still
compiling traces only for eligible loops. This validates one scalar IR slice,
not a complete source frontend or application workload.

The rebuilt C++ product CLI parses `vjblog/api.vj` but its current legacy module
loader cannot resolve the replacement standard library's ten compiler-owned
imports (`intrinsic.fs`, `env`, `db`, `http`, `string`, `url`, `crypto`,
`markdown`, `bytes`, and `clock`), so the VJBlog graph does not reach execution.
The next boundary is a C++-owned complete module graph, static checker, and
lowering for the application's calls, values, aggregates, closures, and async
operations, followed by ordinary `vj run` integration. Adding isolated aliases
is not an application gate. No Rust source, build glue, CLI translation, or FFI
adapter may be changed during this C++ stage. All five product startup and
request performance rows remain `Unknown`.

### C++ reachable direct-call lowering (2026-09-29)

The C++ lowering now collects the synchronous direct-call graph reachable from
an `IRModule` entry and assigns dense program-local function IDs. A shared
two-function fixture passes 19 to `helper`, which adds 23 and returns 42. C++
A/B/C/D execute the program descriptor and return 42; C++ E emits a non-empty
object from it. D now owns a program API and validates cross-function argument
and result types. Calls use an explicit activation vector with a 512-frame
limit, preserving caller instruction state across child execution.

All five separate Release CMake selections rebuilt and passed their three
CTest targets after this change. These tests establish a backend boundary and
basic call semantics only. Ordinary `vj run`, VJBlog correctness, and every
startup/request performance metric remain unverified or `Unknown`. No Rust
source, build glue, CLI translation, or FFI adapter was changed.

### C++ A native function-result ABI correction (2026-09-29)

The native program validator rejected `Function` as a function result even
though function identities are already represented as program-local `i64`
values. It also tagged a returned function identity as `Int` at the C ABI.
Native program results now accept `Function` result types and use the
`VJ_VALUE_FUNCTION_ID` tag. A C ABI regression returns function ID 1 from the
entry program and validates the tag, owner field, and payload. The native
baseline CTest suite passes 3/3, and all five separately configured CMake
selections rebuild and pass 3/3 CTests. This correction establishes function
identity result tagging for C++ A's native program API; direct or indirect
calls whose result is itself a Function remain unsupported. It does not
qualify a source application or change any performance result, which remains
`Unknown`.

### C++ source-path gate recheck (2026-09-30)

The guarded Zig build produced the C++ `vj-compiler` executable but failed
later while generating `libvj_stdlib_native.o` from the legacy
`src/runtime/nativeLinkEntry.vj` graph. The errors are broad semantic and
module-resolution failures in `stdlib/express`; they are not failures in any
of the five C++ engine libraries. Running the produced C++ CLI directly on
`vjblog/api.vj` with the replacement `engine/stdlib/std` and `--no-cache`
parses the entry successfully, then fails semantic analysis because its C++
module provider lacks `intrinsic.fs`, `intrinsic.env`, `intrinsic.db`,
`intrinsic.http`, `intrinsic.string`, `intrinsic.url`, `intrinsic.crypto`,
`intrinsic.markdown`, `intrinsic.bytes`, and `intrinsic.clock`. Route-module
read failures are downstream of those unresolved imports. The failed analysis
reported 220.06 ms; this is diagnostic output from an unsuccessful source
attempt, not a startup measurement. No application correctness or performance
result changes: all five product metrics remain `Unknown`. The next C++ gate
is a product-owned source-to-program path that does not depend on the legacy
Express bundle or Rust translation layer, before any C++ backend can be
ranked on application performance.

### C++ ordinary CLI scalar-entry integration (2026-09-30)

The Zig product build now accepts `-Dcpp-solution=cpp-native-baseline`,
`cpp-typed-slot-interpreter`, `cpp-tiered-jit`, `cpp-trace-jit`, and
`cpp-whole-program-aot`. The selected C++ source is linked into the ordinary
`vj-compiler` executable, and `vj run` sends its checked C++ IR to that backend
before legacy bytecode generation. Each selection uses a distinct artifact
fingerprint. This path does not edit or call the Rust checked-CFG translation
layer.

The persistent fixture
`engine/cpp/fixtures/productRunnerLocals.vj` is parsed, statically checked, and
lowered through ordinary `vj run --no-cache`. With the same source and current
Debug build settings, A, B, C, and D each completed successfully and returned
the same C++ scalar result (`tag=3`, `payload=42`). The B CMake Release tree
`.zig-cache/cpp-product-b` built successfully and all three CTests passed. The
reproduction command for each selected artifact is:

```sh
VJ_CPP_EXECUTION_TRACE=1 VJ_STDLIB_PATH="$PWD/stdlib" \
  <selected-artifact>/bin/vj-compiler run \
  engine/cpp/fixtures/productRunnerLocals.vj --no-cache
```

E also builds with the ordinary CLI selection, parses/checks/lowers the same
fixture, then fails explicitly because the ordinary runner has no AOT object
loader. This is an integration gap, not evidence that E is slower or
ineffective. The A-D smoke checks cover only a synchronous scalar entry with
one local store/load. The reported backend compile-and-execute times are
single-run diagnostics and are not benchmark results. None of these checks
covers async scheduling, application module graphs, HTTP routes, or sustained
requests; every VJBlog metric and every performance result remains `Unknown`.

The selected C/D strategy instances are currently created for an entry run;
this scalar smoke does not demonstrate useful tier-up across repeated request
calls or a hot loop. Product-lifetime backend ownership and C/D tiering must be
established before those strategies can enter the application benchmark.

The VJBlog source gate was rerun with the legacy loader's correct standard
library directory (`VJ_STDLIB_PATH="$PWD/engine/stdlib/std"`). This resolves
`std.*` source files; checking then stops on the missing C++ owner for
`intrinsic.fs`, `intrinsic.env`, `intrinsic.db`, `intrinsic.http`,
`intrinsic.string`, `intrinsic.url`, `intrinsic.crypto`, `intrinsic.markdown`,
`intrinsic.bytes`, and `intrinsic.clock`. This confirms the module-provider
boundary rather than a bad standard-library root. Those modules represent
filesystem, environment, SQLite, HTTP, string, URL, cryptography, Markdown,
bytes, and clock host contracts. Implementing them requires the matching C++
host capability and value/task ABI; declaring source-only aliases would not
make VJBlog executable or benchmark-equivalent.

### C++ product-runner timing correction (2026-09-30)

The CLI's C++ backend diagnostic previously used `std::clock()`, which reports
process CPU time while the output label read like elapsed time. It now uses
`std::chrono::steady_clock` and labels the value as backend wall time. A rebuilt
C++ B CLI run of the same scalar fixture returned `tag=3, payload=42`; its
reported backend wall time was 1.24 ms, and the B CMake CTest suite passed
3/3. This single smoke value is diagnostic only. Earlier values printed by the
old timing code are process CPU measurements and must not be compared as
wall-clock timings. The whole `vj run` startup, full application startup, and
request throughput remain unmeasured for the C++ variants.

After this timing change, all five `zig build -Dcpp-solution=<strategy>
vj-compiler` selections rebuilt successfully. Fresh A-D CLI invocations again
returned `tag=3, payload=42`; the A, C, and D backend wall-time diagnostics
were 8.39 ms, 1.28 ms, and 0.99 ms in those single runs. Their large and
variable Phase 3 IR-generation diagnostics (about 297–312 ms in these runs)
reinforce that the scalar path is not stable benchmark evidence. E still
reaches the explicit missing-object-loader error. These measurements are not
compared or ranked; they exclude most CLI startup and do not exercise an
application workload.

### C++ cold-source trace root-cause correction (2026-09-30)

The new subphase trace showed that the previous A `vj-compiler` scalar run
spent 287.6 ms in cache-path preparation and 290.4 ms in startup-function
profile loading. These were not parser, semantic-analysis, or C++ backend
costs. Inspection found two causes: the `vj-compiler`-only build output has no
sibling `vj-server`, so compiler/runtime identity computation failed closed
and repeated the full compiler-file digest; and `--no-cache` still entered
cache-path and profile lookup helpers even though cache use had been disabled.
The full ordinary package layout contains `vj-server`, so the repeated-missing-
sidecar path is specific to this focused compiler-only artifact and cannot be
used to estimate installed-product startup.

The C++ source-run path now skips cache directory/key preparation whenever
the run cache is disabled and skips startup-function profile reads in that
state. On the same A compiler-only scalar fixture, one diagnostic trace went
from 595.1 ms total startup-trace elapsed time to 17.3 ms; cache-path and
profile-load events fell to 0.0 ms. Parse, semantic analysis, IR generation,
and backend behavior remained successful, with the same `tag=3, payload=42`
result. This is a single-run diagnostic on a scalar fixture, not an application
benchmark or evidence of a Node.js performance improvement. The underlying
compiler/runtime identity algorithm and installed `vj` launcher path were not
changed. A full `install-vj-release` attempt remains blocked by the legacy
Express stdlib semantic/module errors recorded above, and all VJBlog and
request-performance metrics remain `Unknown`.

### C++ current VJBlog source-path blocker (2026-09-30)

The current C++ A `vj-compiler` was invoked directly through `run` on
`vjblog/api.vj` with `VJ_STDLIB_PATH` set to `engine/stdlib/std` and cache
disabled. The entry parsed successfully in 8.00 ms. Semantic analysis then
reported unresolved compiler-provided modules `intrinsic.fs`, `intrinsic.env`,
`intrinsic.db`, `intrinsic.http`, `intrinsic.string`, `intrinsic.url`,
`intrinsic.crypto`, `intrinsic.markdown`, `intrinsic.bytes`, and
`intrinsic.clock`; route-module read errors follow those missing dependencies.
The C++ virtual-module provider currently supplies only `intrinsic.io` and
`intrinsic.task`.

This narrows the next C++ integration boundary to owned standard-library host
modules and their C++ runtime bindings. It does not yet prove that the C++
semantic checker accepts the complete VJBlog graph: unresolved imports prevent
that conclusion. The C++ checked-IR product runner is still limited to a scalar
subset, so after the module boundary is implemented the next gate is full
lowering and execution of host calls, aggregate operations, closures, and async
continuations through each C++ solution. No Rust source was changed, and all
application startup and request metrics remain `Unknown`.

### C++ AOT relocatable-object loading (2026-09-30)

Implemented `CompiledProgram::load_object` in the C++ engine. LLVM ORC owns
the loaded object, relocation state, executable memory, and entry address for
the lifetime of the returned program. This path loads emitted machine code;
it does not regenerate LLVM IR or invoke the source compiler. Read, object
loading, and entry lookup errors are propagated to the caller.

The AOT code-generation acceptance check now loads its emitted object and
executes the indirect-call branch, checking the full integer result. It also
checks rejection of a missing object. An initial execution failed because the
fixture omitted the required native execution context; providing the existing
versioned context corrected the fixture without weakening runtime validation.
The CMake AOT build and all three existing CTests passed. `git diff --check`
passed. No Rust files were edited.

This is a component acceptance result, not an application performance result.
The ordinary product runner still needs object emission/loading integration,
and the shared application boundary still lacks complete aggregate, host,
and async lowering. No C++ application metric is established by this check.

### C++ AOT source-run integration and formal-parameter correction (2026-09-30)

The C++ product runner now emits a relocatable object to an exclusively created
temporary file, loads it through the C++ ORC object loader, and executes its
entry with the versioned native context. Scoped ownership removes the temporary
object on success and failure. This implements the cold-source execution route;
it does not establish a persistent warm artifact or full application support.

A real source run with a helper function exposed two shared integration defects:
legacy deferred function-body generation produced declarations instead of a
complete program, and the lowering boundary rejected the definition-free
register parameters produced by the source IR builder. C++ product execution
now requests eager function bodies. Lowering accepts the explicit formal-
parameter table's definition-free registers and indexed argument nodes, and
rejects defined registers and duplicate parameter identities. Static checking
still runs before IR execution.

Validation: all five CMake configurations built and their three CTests passed
(15 tests in total). The AOT lowering test executes the product runner and checks
missing-entry rejection. The actual AOT `vj-compiler run --no-cache` source path
executed `addOne(41)` and reported integer payload 42. The reproducible fixture
is `tests/fixtures/cppProgramDirectCall.vj`; build with
`zig build vj-compiler -Dcpp-solution=cpp-whole-program-aot`, then run that
artifact with `VJ_CPP_EXECUTION_TRACE=1` and `--no-cache`. The focused compiler
build passed. These checks cover scalar direct calls, not HTTP application
semantics or performance. All equivalent C++ application metrics remain
unknown. No Rust source was edited.

### C++ environment host ownership component (2026-09-30)

Implemented `EnvironmentHost` as a shared C++ host component with an explicitly
supplied, independently owned environment snapshot and a borrowed stable value
owner. It implements get, nullable lookup, set, and remove with native tagged
values. Missing and empty values remain distinct. Invalid names, embedded NUL,
wrong arity, foreign/non-string/stale handles, and unknown operations fail
without publishing a result. Mutations affect only the execution snapshot.
Snapshot construction rejects duplicates rather than silently choosing a value.
The existing `engine/stdlib/std/env.vj` snapshot contract is the design basis.

The component is included in all five CMake libraries and the C++ compiler build
graph. The typed-slot test executes an actual checked CFG host call through
the backend's callback ABI and validates the returned string from the owning
value arena. The other four configurations currently exercise the shared host
component directly; their environment calls through generated code are not yet
verified. These checks do not establish source-level intrinsic registration.

The full frontend provider still has no `intrinsic.env` registration. Product
initial environment capture, checked host declaration identities, nullable
value lowering, and string constant ownership remain integration work. No
placeholder exports were added to make the application static gate pass. The
full application benchmark remains unavailable and all related C++ performance
metrics remain unknown. No Rust source was edited.

Validation for this component: all five CMake builds passed with the final
source, and all four CTests in each configuration passed (20 tests total).
The focused Zig C++ typed-slot compiler build also passed. `git diff --check`
passed. No application performance measurements were taken.

### C++ owned string literals and backend acceptance (2026-09-30)

The checked C++ program owner now owns a value arena and a constant-root table.
String literals are copied by explicit byte length, including embedded NUL,
and string parameters/results and locals retain typed handle payloads. Moving
the checked program preserves the value owner address. Production arenas use
monotonically allocated identities; explicit live identities advance that
allocator and cannot collide with automatic owners. Native execution contexts
now receive the actual arena identity and constant roots. The product C ABI
also catches allocation and unexpected C++ exceptions instead of unwinding
into the legacy compiler caller.

Native baseline and AOT code generation now implement string constants in
validation, liveness, and LLVM emission. The tiered program no longer rejects
that opcode and tests check correct string contents both before and after
native promotion. Trace JIT still rejects string programs explicitly; this
is an incomplete capability, not a fallback or evidence of poor performance.

The component test copies `A\0B`, mutates the original source bytes, moves
the program owner, collects using its literal roots, executes, and verifies
all three bytes and the returned owner identity. The source fixture
`tests/fixtures/cppProgramStringCall.vj` also runs through both the actual
typed-slot and AOT `vj-compiler run --no-cache` paths and returns integer 42.
That source fixture is an integration smoke check, not a workload benchmark;
content correctness is checked in the component test.

Objects containing embedded runtime string handles are valid only with their
original program/value owner. They are not persistent warm artifacts. A future
persistent artifact must reconstruct or relocate its literal identities;
reusing these objects across execution owners would be invalid. Intrinsic
source registration, complete host-call lowering, aggregate operations, async
application execution, and equivalent application measurements remain open.
All C++ application performance metrics remain unknown. No Rust source was
edited.

Final validation: all five CMake builds passed and all four CTests in each
configuration passed (20 total). The trace-JIT string test proves rejection,
not execution. The tiered string test verifies nonzero interpreted and native
invocation counts and byte equality across 64 executions. Focused Zig builds
for typed-slot and AOT passed, and both final binaries executed the source
string-call fixture successfully. `git diff --check` passed. No equivalent
application benchmark was run.

### C++ trace-JIT string ownership and hot-trace execution (2026-09-30)

The trace program now accepts typed string slots, string constants, locals,
parameters, results, and direct calls. A context-aware program entry carries
the same versioned value-owner identity as the other C++ strategies. Missing
value owners, malformed context snapshots, and foreign entry handles fail
before execution. Scalar callers still use the same executor with a null
context. String payloads remain owned externally by the checked program's
value store; no host allocation or collection occurs inside current traces.
The required-owner flag is computed during validation and aggregated once
when constructing the program, avoiding a full type-table scan per invocation.

The hot-loop test overwrites a string local with an owned embedded-NUL literal,
records and compiles its trace, runs more than 900 native trace iterations,
and checks the complete returned contents. Its zero-iteration case returns
the initial argument instead. It also checks rejection of a foreign arena and
an invalid context version. Aggregate program trace counters provide evidence
that the native path actually ran. The checked-lowering string test now executes
under all five backends rather than treating trace-JIT rejection as acceptance.

All five CMake configurations built and passed their four CTests (20 total).
`git diff --check` passed. The focused trace-JIT compiler build passed. These
are capability and correctness checks; the hot loop is not an application
performance benchmark. Full intrinsic source registration, host calls, module
state, aggregate operations, and async application execution remain incomplete.
All equivalent C++ application performance metrics remain unknown. No Rust
source was edited.

The final trace-JIT compiler also executed
`tests/fixtures/cppProgramStringCall.vj` with `--no-cache` and
`VJ_CPP_EXECUTION_TRACE=1`, returning integer payload 42. This verifies the
source/compiler/backend integration for this fixture, not the full installed
`vj` launcher or HTTP application benchmark.

### C++ checked external-declaration lowering (2026-09-30)

Implemented explicit `CheckedHostBinding` inputs to the C++ program lowering
boundary. Each binding references the canonical external declaration in the
supplied module and carries a checked host identity and result-type index.
The lowering boundary rejects foreign declarations, definitions masquerading
as externals, duplicate declarations or host identities, unsupported signature
shapes, mismatched argument/result types, and unbound external calls. The
module's unique symbol table resolves function references; runtime host IDs
are supplied by the binding registry rather than inferred from link names.
Bound externals are excluded from the native function graph and emitted as
`HOST_FUNCTION_ID` plus `CALL_HOST` with their copied identity/type metadata.

A component fixture lowers an owned string argument through a canonical
external declaration and invokes the actual C++ environment snapshot host.
It validates the complete returned string under native baseline, typed-slot,
tiered interpreter/native execution, and emitted/loaded AOT code. The tiered
fixture verifies nonzero native and interpreted invocation counts across 64
calls. Trace JIT still rejects host calls; its test establishes rejection only.
Negative fixtures cover unbound declarations, duplicate identities, foreign
owners, non-external declarations, and signature mismatches.

All five CMake configurations built and passed all four CTests each (20 total).
`git diff --check` passed. This closes the IR-to-host lowering component gap,
not source-level intrinsic registration. The frontend still needs to publish
checked host bindings, the product runner needs to construct and dispatch the
actual host registry, and call-site byte-span attribution is not implemented
by this legacy IR bridge. Nullable results, async hosts, aggregate values,
and full application execution remain incomplete. No equivalent application
benchmark was run; C++ application metrics remain unknown. No Rust source
was edited.

The focused Zig typed-slot C++ compiler build passed with the final binding
implementation. This does not establish source-level host invocation.


### C++ host safepoints and shared root analysis (2026-09-30)

The user prohibits changes to any Rust code, including FFI translation. The current implementation work remains in C++ and its build integration. Pre-existing Rust worktree changes are outside this work.

Trace execution now supports synchronous typed host calls at interpreter safepoints. Host calls terminate trace recording; native traces do not yet execute host calls. This supersedes the earlier statement that strategy D rejects all host calls.

Native and trace execution share CFG safepoint analysis. Return operands participate in liveness, and root maps use instruction identity so separate void calls cannot collide through a shared absent-result ID. Edge-specific phi uses remain part of the analysis. Strategy B retains its existing analysis.

Verification: all five CMake configurations passed five CTest entries each (25 entries total). Tests cover distinct void-call root sets, edge-specific phi roots, host-triggered collection in checked environment calls, and collection during a nested trace call that preserves the suspended caller's return-only string while reclaiming a dead argument. These are correctness tests, not application performance measurements.

Source-level intrinsic registration, product host dispatch, full application execution, and equivalent startup/runtime benchmarks remain incomplete. Application performance metrics remain Unknown.


### C++ process environment capture (2026-09-30)

`EnvironmentHost::capture_process` now creates an owned environment snapshot for the C++ execution owner. Capture must occur during startup before concurrent process-environment mutation. Runtime reads and writes remain confined to the copied map. This follows the environment boundary's existing ownership and valid-Unicode contract; it is not an application throughput optimization.

POSIX capture copies valid UTF-8 names and values and omits invalid-Unicode entries. Explicit snapshots and runtime mutations reject invalid UTF-8, NUL, and invalid names. Windows capture uses `GetEnvironmentStringsW`, owns its allocation through RAII, converts strictly to UTF-8, and excludes native drive-directory records. The Windows branch has source review and a platform-specific test, but has not been compiled or executed on Windows in this run.

Verification on macOS ARM64: all five CMake configurations passed all five CTest entries each. Capture tests verify non-ASCII values, literal equals signs in values, independence from subsequent process mutation, runtime writes not affecting the process environment, invalid-Unicode OS values being absent, and rejection of malformed UTF-8 snapshots. The focused trace product compiler build passed. C++ review found two Unicode issues in the initial implementation; both were corrected and the follow-up review reported no remaining concrete findings. `clang-tidy` and `cppcheck` were unavailable.

This factory is not yet called by the product runner. The next integration boundary is compiler-owned host declaration provenance, checked binding publication, and host-state creation/dispatch by the C++ product execution owner. The runner must not infer capabilities from printable function names or create dummy source implementations. No Rust code was changed for this work. All complete-application performance metrics remain Unknown.


### C++ source-to-host product integration (2026-09-30)

All five build-selected C++ product compiler configurations now execute checked source imports calling the C++ environment Get and Remove host implementations. The compiler publishes explicit capability identities from trusted builtin symbols to external IR declarations; symbol cloning preserves them, and imported user spelling cannot acquire them. The frontend and runner receive the same build selection.

A confirmed execution-ownership mismatch previously left imported functions external for the legacy per-module bytecode linker. C++ now emits its reachable source call graph under one program owner. Legacy executable artifacts and caches cannot select a VM execution path before the C++ runner. Explicit legacy artifact inputs reject. C++ reusable warm artifacts remain unimplemented.

A linked-product ODR defect caused native argument payload loss: the legacy eight-byte and native sixteen-byte values shared the global struct tag `VjValue`, allowing incompatible C++ container instantiations to collide. The native underlying tag is now `VjNativeAbiValue`; its C typedef and ABI layout are unchanged. A permanent two-translation-unit test links both value contracts and checks payload preservation. A temporary pre-fix control restores the old tag, compiles successfully, and aborts at the native payload assertion. See control evidence (unavailable retained target: `evidence/cpp-value-identity-control-2026-09-30.json`).

Validation on macOS ARM64:

| Build flag | Product source checks | CTest entries | Application performance |
| --- | --- | --- | --- |
| `cpp-native-baseline` | 4 passed | 6 passed | Unknown |
| `cpp-typed-slot-interpreter` | 4 passed | 6 passed | Unknown |
| `cpp-tiered-jit` | 4 passed | 6 passed | Unknown |
| `cpp-trace-jit` | 4 passed | 6 passed | Unknown |
| `cpp-whole-program-aot` | 4 passed | 6 passed | Unknown |

The 20 product checks run the selected `vj-compiler run` source entry without `--no-cache`: environment Get, Remove with a present variable, Remove with an absent variable, and an imported ordinary function whose spelling matches a private host builtin. Each check verifies the expected main tag and payload. These are focused correctness fixtures, not equivalent application benchmarks. Commands, source hashes, selection identities, and outputs are retained in product integration evidence (unavailable retained target: `evidence/cpp-host-product-integration-2026-09-30.json`). The symbol-table suite separately passed all 23 tests, including identity initialization and cloning. C++ review approved the final changes after provenance and legacy-execution-selection findings were fixed.

Remaining gates: nullable and Void host calls, aggregate/dynamic source lowering, complete source async execution, remaining application hosts, installed ordinary `vj` launcher packaging, and equivalent full-application cold/hot startup and runtime measurements. This checkpoint does not explain or improve the historical application CPU/request ratio by itself. No Rust code was changed.

## Void source-to-host gate (2026-09-30)

A temporary EnvironmentSet binding compiled in all five schemes but failed
source execution in each. The binding was withdrawn; Set remains unsupported
in the product. This establishes a shared Void call/return contract gap, not
a performance result. String equality in the fixture is a separate lowering
gap. The required cross-backend design and acceptance gates are recorded in
[the Void call contract](../design/vj-cpp-void-call-contract-2026-09-30.md);
experimental outputs (unavailable retained target: `evidence/cpp-environment-set-product-2026-09-30.json`)
are explicitly historical diagnostics. No Rust files were edited.

## Implemented Void execution checkpoint (2026-09-30)

The previously withdrawn Set binding is now enabled following a cross-backend
Void implementation. A separate source fixture isolates Void execution from
String equality. All five schemes passed nested source Void calls, two-string
host argument transfer, environment mutation/removal, and existing Get/Remove
regressions: 15 source runs and 30 CTest entries. Native regressions additionally
cover indirect Void calls, malformed host completion, failure propagation and
invalid result-slot rejection. Native host argument addressing and storage
ownership were corrected at their LLVM emission owner.

Current evidence (unavailable retained target: `evidence/cpp-void-call-validation-2026-09-30.json`) supersedes
the failed temporary-binding experiment for this isolated Void fixture. The
original String-equality lifecycle fixture remains unsupported; exact string
content verification is not claimed by the isolated fixture. All full
application performance metrics remain Unknown.

## String value-owner primitive (2026-09-30)

The shared C++ ValueStore now compares validated String content, including
embedded NUL and distinct equal allocations. Invalid, foreign, stale and
moved-from values fail explicitly. The regression is built under all five
selected C++ schemes. Source IR comparison lowering and backend transport
remain incomplete; the environment lifecycle fixture containing equality does
not yet pass. [Contract](../design/vj-cpp-string-equality-contract-2026-09-30.md)
and correctness evidence (unavailable retained target: `evidence/cpp-string-value-equality-2026-09-30.json`)
record this boundary. Application performance metrics remain Unknown.

## Source String equality integration (2026-09-30)

String EQ/NE now lower to compiler-owned private runtime operations with checked
two-String/Bool signatures. All five selected C++ builds passed four source
checks each, including exact Set/Get/Remove content validation and binary String
comparisons: 20 source executions and 30 CTest entries. Source capability-name
spoof regression still passes. The common ValueStore owner performs content
comparison; no Rust source or ABI layout was changed. Conservative runtime
call boundaries remain and are not claimed as a performance optimization.

Evidence (unavailable retained target: `evidence/cpp-source-string-equality-2026-09-30.json`) records commands,
outputs and source hashes. [Contract](../design/vj-cpp-string-equality-contract-2026-09-30.md)
records the selected mechanism and its trace limitation.

A fresh `vj-compiler run vjblog/api.vj` application probe failed before execution
because multiple standard modules could not resolve, starting with std.db,
std.http, std.httpRouter and std.crypto. The probe's commands and complete
diagnostics are in the application probe (unavailable retained target: `evidence/cpp-full-source-probe-2026-09-30.json`).
This is an application integration blocker; it does not explain the historical
CPU ratio or yield an application startup measurement. All application metrics
remain Unknown. Investigate the product standard-module ownership/resolution
and required host contracts next.

## C++ standard source resources (2026-09-30)

Selected C++ builds now install the shared replacement VJ standard sources to
cpp-runtime/stdlib and discover that root relative to the compiler executable.
All five builds passed the std.env content lifecycle from an unrelated working
directory with no standard-root override. Installed module filename/content
hashes exactly match the 16 source modules.

Evidence (unavailable retained target: `evidence/cpp-standard-resource-validation-2026-09-30.json`) and
[ownership decision](../design/vj-cpp-standard-resources-2026-09-30.md) record
the root cause and current limits. The full VJBlog source graph now reaches
installed standard files and stops on missing intrinsic host modules. Full
application metrics and ordinary launcher acceptance remain incomplete.

## Checked type boundary audit (2026-09-30)

The inventory of 16 standard modules and 88 public signatures shows why adding
missing intrinsic module names is insufficient. Required contracts include
nullable values, recursive alternatives, aggregates, capabilities and async
functions. The common scalar product adapter does not support them; upstream
nullable/union lowering previously erased alternatives into Any.

[Audit and implementation order](../design/vj-cpp-checked-type-boundary-audit-2026-09-30.md)
prioritize preserving checked type identity before host registration and
execution representation. Source inventory (unavailable retained target: `evidence/cpp-required-standard-interfaces-2026-09-30.json`)
retains original signatures and hashes. This is root-cause investigation, not
a claim that the required type graph or host modules are implemented. All
application metrics remain Unknown.

## C++ checked type preservation checkpoint (2026-09-30)

The C++ IR now preserves explicit Null, Nullable and Union metadata. Recursive
union nodes are published before child conversion, and module cleanup follows
the owned graph with cycle protection. Malformed child lists are rejected.
The compiler-API regression passed for identity, recursive edges, cache reuse,
ownership after builder teardown, and partial-graph cleanup.

All five C++ compiler selections built successfully. Each passed source String
comparison, Void host-call and standard environment fixtures: 15 source runs.
Evidence (unavailable retained target: `evidence/cpp-checked-type-preservation-2026-09-30.json`) records commands,
outputs and source hashes. These are correctness checks, not workload results.
Runtime representations for the new types and complete frozen semantic
ownership remain incomplete. Full application performance remains Unknown.
No Rust implementation or FFI code was changed by this checkpoint.

## Owned C++ signature shapes (2026-09-30)

`CheckedScalarProgramSet` now retains a pointer-free type shape graph for its
reachable signatures, host signatures and globals. The owner preserves cycle
edges, nominal origins, generic arguments and field order. Iterative capture
rejects erased or malformed types and avoids native stack recursion.
[Design](../design/vj-cpp-owned-type-shapes-2026-09-30.md) identifies the remaining
semantic/effect coverage and execution binding explicitly; this owner does not
yet authorize nullable or aggregate source execution.

The new CMake test covers ownership after compiler storage disappears, cycles,
moves, malformed shapes, function metadata and a 50,000-node chain. The lowering
suite verifies that executable program owners retain signatures.
Validation evidence (unavailable retained target: `evidence/cpp-owned-type-shapes-2026-09-30.json`) records the
five selected build and regression runs. Application performance is still
Unknown; these changes do not explain the historical 2.34 CPU ratio.

## C++ nullable reference execution checkpoint (2026-09-30)

All five implementations now transport nullable heap references using the
invalid zero handle for Null. Interpreter/trace reconstruction and native
emission retain tags and owner IDs across direct calls, host calls and roots.
The source bridge binds the real standard environment Lookup operation with
a checked optional String signature. Function signature conversion no longer
erases Nullable/Union into Any in C++ builds, and ignored non-Void calls retain
SSA result definitions.

[Layout and scope](../design/vj-cpp-nullable-reference-layout-2026-09-30.md)
record the mature-language mechanism, invariants and remaining gaps.
Current validation (unavailable retained target: `evidence/cpp-nullable-source-2026-09-30.json`) includes the
five selected builds, maintained CTest suites and ordinary source fixtures.
The corrected pass built all five product selections and passed 40 CTest
entries plus 30 source runs. Optional source results were checked for canonical
Null versus a nonzero heap handle; the backend regression additionally verified
empty/nonempty contents after forced collection.
The first pass (unavailable retained target: `evidence/cpp-nullable-source-first-pass-2026-09-30.json`)
retains the trace primitive-context regression found and fixed during testing.
The full application probe (unavailable retained target: `evidence/cpp-nullable-full-application-probe-2026-09-30.json`)
still fails standard-library loading/semantic preparation; it is not a benchmark.

Optional numeric values, general union payloads, narrowing, aggregates,
capabilities and async product coverage remain incomplete. Application startup,
throughput, p95, CPU and memory remain Unknown. No Rust code or FFI was changed.

## C++ internal types and indexed records checkpoint (2026-09-30)

The checked program now retains internal instruction and value shapes alongside
signatures. Internal type evidence (unavailable retained target: `evidence/cpp-internal-type-capture-2026-09-30.json`)
records five builds and 40 CTest entries, including erased metadata and missing
value-table rejection.

The shared C++ value store now supports immutable record layouts and indexed
fields, complete construction, declared-field validation, nested COW isolation
and collector traversal. [Record design and limits](../design/vj-cpp-indexed-record-storage-2026-09-30.md)
describe ownership and the remaining checked-CFG integration.
Record storage evidence (unavailable retained target: `evidence/cpp-indexed-record-storage-2026-09-30.json`)
records all five builds and 40 CTest entries. These are storage correctness
checks, not application benchmarks or proof of source-record execution.

Next, bind checked type graph identities to runtime layouts and normalize source
record construction into a complete operation, then implement record CFG
operations in each backend. Source arrays, capabilities, async execution and
production host I/O remain required for the full application. All application
performance metrics remain Unknown. No Rust implementation or FFI was changed.

## Checked C++ record layout binding checkpoint (2026-09-30)

Checked record nodes now receive store-local layouts before descriptor edges
are resolved. Atomic batch registration supports mutual recursion and preserves
distinct graph identities. The executable program owner performs this binding
before lowering functions. The regression destroys compiler IR before binding
and validates recursive values, collector reachability, rejected-batch
atomicity and owner moves. Evidence (unavailable retained target: `evidence/cpp-checked-record-layout-binding-2026-09-30.json`)
records five builds and 40 CTest entries.

Source record construction/access/copy operations, arrays, async application
execution and production host I/O remain incomplete. This is a checked layout
boundary, not a source-record execution result or application benchmark. Startup,
throughput, latency, CPU and memory remain Unknown. Rust remains unchanged.

## Complete C++ source record construction checkpoint (2026-09-30)

C++ source record literals now emit `IR_RECORD_INIT` after evaluating every
field, with operands in declaration order. Failed fields retain errors instead
of being replaced with undefined values. A formal `test-cpp-frontend` build
target owns its compiler/runtime dependencies; it replaces manual test links
that depended on archives left in installed artifact directories. The first
manual-link attempt is retained in
first-pass evidence (unavailable retained target: `evidence/cpp-source-record-construction-first-pass-2026-09-30.json`).

Current evidence (unavailable retained target: `evidence/cpp-source-record-construction-2026-09-30.json`)
records all five product builds, five compiler frontend tests, five real IR dump
checks and 40 CTest entries. The frontend tests cover field evaluation order,
declared operand order, failure retention, ownership and a 300-field record.
[The construction contract](../design/vj-cpp-record-construction-2026-09-30.md)
states the remaining producer and runtime integration work.

This is compiler construction progress. The record source fixture is not yet
executable by the selected backends. Record CFG operations and copy boundaries,
arrays, async execution and real host I/O remain required for the full
application. Application performance remains Unknown; no Rust or Rust FFI
code was changed.

## C++ record source execution checkpoint (2026-09-30)

This supersedes the earlier record-construction checkpoint stating that the fixture was not executable. Complete construction, reads, writes, and copies now use compiler-owned C++ runtime helpers backed by checked store-local layouts. All five build flags passed four ordinary source fixtures and eight backend tests each. Nested lvalue writeback and independent record values were checked explicitly. Evidence (unavailable retained target: `evidence/cpp-record-source-execution-2026-09-30.json`) includes the failed complete-application probe and source hashes.

The source tests establish semantic coverage, not comparative performance or optimized-tier coverage. VJBlog still fails before execution on missing standard interfaces. Array/dynamic value transport, captured calls, source async execution and production hosts remain required integration work. No C++ strategy is qualified as effective or ineffective; every full-application performance metric remains Unknown. No Rust code was edited in this increment.

## C++ dynamic string concatenation checkpoint (2026-09-30)

Dynamic `string + string` now publishes the same checked compiler-owned
capability boundary used by string comparison. It no longer relies on a legacy
`_string_concat` reference in the selected C++ product. The shared store validates
string handles and publishes a complete immutable concatenated value; comparison
and concatenation share compiler declaration construction.

The new lifecycle regression exposed a moved-from public string-read null
dereference. The owning `string_view` API now rejects that state. The
first-pass failure record (unavailable retained target: `evidence/cpp-source-string-concat-first-pass-2026-09-30.json`)
is retained with its source-hash limitation stated. A separate validator initially
expected Bool from the existing comparison fixture, which actually returns Int
42; the expectation-correction record (unavailable retained target: `evidence/cpp-source-string-concat-expectation-correction-2026-09-30.json`)
retains those outputs. The final validation record (unavailable retained target: `evidence/cpp-source-string-concat-2026-09-30.json`)
uses explicit correct expected tags and values.

All five product builds, five formal frontend checks, 40 backend test entries,
and 15 ordinary source runs passed after the repair. The
[string contract](../design/vj-cpp-string-concatenation-contract-2026-09-30.md)
records ownership, copying costs and the deferred representation decision.
These checks do not establish native promotion, trace execution of host helpers,
or application performance. The complete application still needs standard host
interfaces, arrays/dynamic values and source async execution. Full-application
metrics remain Unknown, and Rust code was not changed.

## C++ complete array construction checkpoint (2026-09-30)

The compiler retains checked array element types and emits one complete
`IR_ARRAY_INIT` after source-ordered element evaluation. Typed empty arrays,
including a record's empty Header array, no longer invent an integer element
type or publish an unfilled allocation in the selected C++ path. Unsupported
spread construction fails explicitly. The implementation and required shared
runtime owner are specified in the
[array contract](../design/vj-cpp-array-construction-contract-2026-09-30.md).

All five product builds, five formal compiler checks, 40 backend test entries,
five real source IR dumps and five string-execution regressions passed.
Compiler tests additionally cover 300 operands and retained expression failure.
The evidence (unavailable retained target: `evidence/cpp-array-construction-2026-09-30.json`) includes five
ordinary array execution probes that correctly reject the unsupported runtime
boundary after IR generation. Those rejected probes do not establish successful
array execution. Allocation failure cleanup has source review, without fault
injection. Rust code was not changed.

The next required integration is a checked aggregate descriptor owner covering
records and typed arrays, followed by array operations and nested writeback in
all five backends. HTTP Request/Response transport depends on that boundary.
Full application startup and runtime metrics remain Unknown; no strategy has
qualified as ineffective.

## Shared C++ record/array layout checkpoint (2026-09-30)

The record-only binder has been removed. `CheckedAggregateLayouts` binds records
and arrays into one immutable registry with `ValueType` member descriptors and
kind-checked references. Recursive record/array edges are assigned identities
before batch publication. Typed arrays retain their descriptor through copying;
construction and mutation enforce element identity. Dynamic runtime arrays cannot
satisfy typed array fields. GC traverses the same owned aggregate values.

Integration also exposed lost fixed-length metadata. Explicit IR metadata now
distinguishes dynamic arrays from fixed zero length. A shared declared-array
constructor is used by semantic and both AST annotation paths, including function
parameters and returns. Array descriptors enforce exact fixed construction
length and reject length-changing append.

All five builds, five formal frontend checks, 40 backend test entries and 15
ordinary record/string/nullability source regressions passed against the final
source. The maintained tests cover recursive graph ownership, typed/dynamic
separation, cross-kind/nominal rejection, atomic publication, nested COW, GC,
store moves, fixed zero and fixed positive extents, and source signatures.
Evidence (unavailable retained target: `evidence/cpp-aggregate-layout-owner-2026-09-30.json`) includes five
expected unsupported source-array execution probes. They establish the remaining
lowering boundary, not successful array execution.

The [aggregate owner contract](../design/vj-cpp-aggregate-layout-owner-2026-09-30.md)
records current invariants and remaining canonicalization/source transport gates.
Next work must establish structural array identity across equivalent compiler
types, then lower array construction/access/mutation/copies through the normal
five backend paths. Complete application hosts and async execution still follow.
All full-application performance metrics remain Unknown. Rust files were not
changed.

## C++ array identity checkpoint (2026-09-30)

Structural array identities now share one descriptor within the checked-program aggregate binding. Nominal record identity, fixed extents and nullable element distinctions remain preserved. All five C++ backend suites passed (40 checks); evidence is in `evidence/cpp-array-type-identity-2026-09-30.json`. No Rust files were changed in this increment. Source array execution and full application measurements remain incomplete. The next integration boundary is array construction, access and value transport in checked CFG execution.

## C++ array helper checkpoint (2026-09-30)

The shared product runtime now dispatches compiler-private checked array helpers for construction, read, write, copy, length and append. All five CMake builds and 40 backend checks passed; read-only C++ review found no actionable issue. Evidence: `evidence/cpp-array-runtime-boundary-2026-09-30.json`. Source CFG does not yet emit array helper calls, so ordinary source array execution and full application metrics remain incomplete. No Rust changes were made.

## C++ ordinary source array checkpoint (2026-09-30)

All five product builds, five backend builds, 40 backend checks, five ordinary source construction/read runs (result 5), and five function transport runs (result 23) passed. Source lowering now handles complete literals, indexed reads, lengths, parameters, stores, returns and explicit copies through checked array layouts. Review found and resolved a record-versus-array metadata guard issue. Evidence: `evidence/cpp-source-array-execution-2026-09-30.json`. Array mutation and full application execution remain incomplete; full application performance is unknown. No Rust code or build files changed.

## C++ nested aggregate mutation checkpoint (2026-09-30)

Array SET and record SET now share parent writeback across mixed array/record access chains. All five product builds, five backend builds, 40 backend checks and 15 ordinary source runs passed. Mutation returned 57891; record nested semantics returned 1753; array transport returned 23 in every strategy. Read-only C++ review found no actionable issue. Evidence: `evidence/cpp-source-array-mutation-2026-09-30.json`. Append, slices, nullable aggregate transport and complete application execution remain incomplete. No Rust changes or application performance claims.

## Confirmed array member-call blocker (2026-09-30)

The real application uses `headers.append`. A normal source reproduction is rejected during semantic checking before CFG creation. Existing private runtime Append is therefore insufficient. Evidence: `evidence/cpp-array-append-language-gap-2026-09-30.json`. The next owning change is shared lvalue validation and checked intrinsic array method lowering, specified in `../design/vj-cpp-array-method-boundary-2026-09-30.md`. This is a confirmed frontend coverage gap; no execution-strategy or performance conclusion is drawn.

## Checked source append and eager validation checkpoint (2026-09-30)

Dynamic array member append now has a Void checked semantic contract and explicit IR_ARRAY_APPEND operation. Assignments and append share ancestor-aware mutation validation. Ordinary C++ source execution disables inherited deferred semantic bodies; invalid unused local and imported bodies are rejected before IR. Five product builds, five backend builds, 40 backend checks, 15 positive source executions and 35 expected static rejections passed. The semantic analyzer suite passed 47/47, including both installed stdlib resource sets. Evidence: `evidence/cpp-source-array-append-2026-09-30.json`. Initial failures and resource-review runs are retained separately. The mutation fixture now uses a mutable local copy rather than illegally modifying an immutable parameter. Full HTTP application performance remains unknown; no Rust files changed.

## Checked array length and iteration checkpoint (2026-09-30)

The C++ frontend lowers readonly array length and snapshot for-in directly into typed CFG. Record-element traversal, empty/nested arrays, break/continue and mutation isolation passed in all five strategies. Five product builds, five formal frontend checks, five backend builds, 40 backend checks, 20 positive source runs and five expected length-assignment rejections passed; semantic suite 47/47. Evidence: `evidence/cpp-checked-array-iteration-2026-09-30.json`. Shared IR builder allocation handling was hardened and reviewed; allocation fault injection was not performed. The ordinary full application probe still fails static service module loading (`evidence/cpp-full-source-after-array-iteration-2026-09-30.json`); no HTTP response or application performance result exists. No Rust files changed.

## Compiler host registry and stdout checkpoint (2026-09-30)

All five C++ product builds, five frontend checks, five backend builds, 40 backend tests and 25 source executions passed. Compiler-owned host contracts now drive builtin registration and runtime binding for environment, internal strings and stdout. Source replacement of builtin symbols clears the previous owner's capability and linkage metadata; ordinary same-name functions retain ordinary behavior. Evidence: `evidence/cpp-host-registry-stdout-2026-09-30.json`; initial failures are retained separately. Semantic regression also passed (47 semantic analyzer checks). Rust source hashes remained unchanged during validation.

The ordinary full application probe remains rejected during static service loading; all 18 paths reported as unreadable exist. Evidence: `evidence/cpp-full-source-after-host-registry-2026-09-30.json`. The next investigation must distinguish actual read failures from propagated dependency failures while implementing genuine required services. Full application startup and sustained performance remain Unknown for all five strategies. Passing these source checks does not establish JIT activation or benchmark equivalence.

## Implicit async dependency diagnosis (2026-09-30)

A rebuilt typed-slot C++ product identifies the actual failed open as `std/promise`, not the 18 importing files that exist on disk. The shared semantic frontend injects that legacy dependency during async preparation and rewrites async declarations into Promise wrappers. This is an execution-owner integration gap, not evidence against a C++ strategy. Evidence: `evidence/cpp-module-read-diagnosis-2026-09-30.json`.

Source reads now validate filesystem operations, reject incomplete reads, support empty owned source and retain actual path/operation diagnostics in all read lanes. The module test command passed, including a new empty-file regression (`evidence/cpp-module-read-regression-2026-09-30.json`). The final product rebuilt successfully and reproduced the implicit dependency failure. This reader change has only been revalidated in typed-slot so far. C++ review approved it; no Rust files were edited. Next, audit and replace the source async/Task typing and lowering boundary before wiring the shared C++ scheduler into the product runner. Full-application performance remains Unknown.

## Source Task architecture boundary (2026-09-30)

Source inspection confirms three disconnected owners: legacy Promise AST rewriting, no independent source Task type, and a checked IR adapter that rejects async functions. A normal application-independent fixture stores a child task into a local and awaits it; current typed-slot compilation reports operand and return type errors. Evidence: `evidence/cpp-async-source-boundary-2026-09-30.json`. The chosen implementation contract is `../design/vj-cpp-source-task-contract-2026-09-30.md`: distinct Task result types, preserved async declarations, explicit checked suspension edges, shared scheduler ownership and per-strategy suspension implementation. Source integration remains unimplemented. No benchmark conclusions or Rust changes follow from this design checkpoint.

## C++ Task type-core checkpoint (2026-09-30)

The C++ semantic type core now owns an opaque Task result edge, invariant completion identity, substitution, nullable assignment direction and inference/occurs traversal. Final typed-slot validation passed 63 type tests, 37 inference tests, 55 compatibility tests, semantic regression and product build. Evidence: `evidence/cpp-task-type-core-2026-09-30.json`. Source Task signature resolution, preserved async checking, await IR and product scheduler integration are still incomplete. Other strategies were not rebuilt for this checkpoint. Full-application metrics remain Unknown; Rust was not changed.

## C++ source Task semantic checkpoint (2026-09-30)

C++ source Task applications, async callable/body result separation and typed await now replace Promise AST rewriting for the validated shapes. Four positive semantic fixtures reach unfinished IR; six invalid unused-body/arity/result/context/name/flattening cases reject before IR and effects. Evidence: `evidence/cpp-task-source-checking-2026-09-30.json`. Product build and semantic regression passed; source review approved the increment. The full application no longer reports implicit std/promise failure but still fails missing intrinsic services. Next implement exact Task IR edges and suspension translation, then shared product scheduler integration and all-five revalidation. No successful async execution or performance result is claimed. Rust was not edited.


## Ordinary C++ Task scheduler integration (2026-09-30)

Strategy B now executes the validated checked async subset through the ordinary
C++ product scheduler. Thirteen positive source probes passed, including nested
and imported Tasks, string completion, repeated suspension across a loop, queued
stdout ordering and synchronous host/aggregate regressions. Six invalid source
probes rejected before IR and user effects. Product/frontend build and eight
backend tests passed. Evidence: `evidence/cpp-product-task-scheduler-2026-09-30.json`.

| Strategy | Current product evidence | Full application startup/runtime |
| --- | --- | --- |
| A: native baseline | Prior synchronous component evidence; async product unqualified | Unknown |
| B: typed-slot interpreter | Ordinary checked async subset and synchronous regressions passed | Unknown |
| C: tiered JIT | Prior component evidence; async product unqualified | Unknown |
| D: trace JIT | Prior component evidence; async product unqualified | Unknown |
| E: whole-program AOT | Prior component evidence; async product unqualified | Unknown |

Remaining work includes Void await, real host completion/event pumping, lifecycle
coverage, closures and full application services. Other strategies must implement
their own suspension execution; routing them through B is not qualification.
Debug trace timings and correctness fixtures are not performance measurements.
Rust remains unchanged and unavailable as a fallback absent qualified evidence
that all five complete C++ strategies are ineffective.


### C++ B Void await correctness checkpoint (2026-09-30)

Strategy B now executes source `Task<void>` awaits through the ordinary C++
product scheduler without a result register. Eight backend suites, five positive
source probes, and one static rejection probe passed. See
`evidence/cpp-task-void-await-2026-09-30.json`. This is a correctness gate only;
all five strategies' full-application startup and runtime metrics remain
Unknown. The next application blockers include real host I/O/event pumping and
captured handler execution; the other four async product paths remain open.


### C++ source admission checkpoint (2026-09-30)

The ordinary strategy B application probe failed before execution: the C++
intrinsic source registry does not yet provide all imported standard services.
Previously a failed graph-preparation attempt silently retried recursive semantic
loading, yielding an aggregate set of unresolved imports. C++ product builds now
require successful graph admission and stop on failure, retaining the owning
loader error; failed canonical resolution reports its import and importer.
The historical product's recursive fallback remains outside the C++ product
selection.

After rebuilding B, the full VJBlog source reports the first missing edge as
`intrinsic.string` from `std/string.vj`. A missing local dependency also fails
before effects. Imported Tasks, Void await and actual stdout still pass through
the ordinary product path. Evidence:
`evidence/cpp-static-import-admission-2026-09-30.json`.
This corrects failure ownership and avoids retrying a rejected source graph;
it neither implements the missing services nor establishes a startup improvement.
All full-application performance metrics remain Unknown. The next admission
owner is the actual String intrinsic contract, including Unicode scalar indexing
and array-valued split, followed by the remaining application services.


Review identified that the legacy lazy-execution eligibility predicate could
skip this boundary. C++ source admission now depends directly on the entry's
imports or exports and never skips installed-library edges. Ten probes passed
across the default environment and `VJ_RUN_LAZY_BYTECODE=0`: missing local source
and VJBlog fail at admission, while imported Tasks, Void await and stdout execute
successfully. The evidence above records both environments and the rebuilt
binary/source hashes. Other strategy products were not rebuilt in this checkpoint.


### Shared String host boundary checkpoint (2026-09-30)

Three-parameter exact signatures and owned aggregate-result layouts are now
available to C++ host implementations. A/B/C/D/E backend builds and all forty
CTest suites passed. B ordinary source execution remains validated; other product
binaries were not rebuilt. Evidence: `evidence/cpp-string-host-boundary-2026-09-30.json`.
`intrinsic.string` source exports and operation implementations remain incomplete,
and all full-application startup/runtime metrics remain Unknown.


### C++ B String source integration (2026-09-30)

Fourteen String hosts now execute through the ordinary C++ source product.
B build/frontend and eight backend suites passed; a source probe exercises all
fourteen and returns42. VJBlog's next missing admission edge is intrinsic.url.
The original comprehensive fixture still exposes an unsupported comparison
opcode. Other product selections were not rebuilt at this checkpoint. Full
application performance remains Unknown. See
`evidence/cpp-string-source-integration-2026-09-30.json`.


### Shared comparisons and Bool negation checkpoint (2026-09-30)

A/B/C/D/E backend builds and forty suites pass the shared NotBool extension;
the selected product runner verifies both Bool input outcomes in every build.
B's original String source fixture now passes unchanged, alongside signed I64
comparison and async regressions. Other CLI binaries were not rebuilt. See
`evidence/cpp-integer-comparisons-2026-09-30.json`. All five full-application
startup and runtime metrics remain Unknown; intrinsic.url remains the next
recorded application admission gap. Rust source and build configuration were
not modified.
