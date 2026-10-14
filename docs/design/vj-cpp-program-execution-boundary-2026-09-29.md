# C++ Checked-CFG Program Execution Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-29
Status: C++ B executes checked synchronous direct calls and host calls through
an owned program descriptor. C++ slots support primitive operations and
owner-scoped handles for non-primitive runtime values. Managed values, including
recursive JSON values, can cross host calls; Task handles retain their separate
TaskArena identity. CFG liveness now supplies typed root maps at call
safepoints and suspension edges, while arbitrary unmapped root queries retain a
conservative initialized-slot scan. Async product integration, closures,
general operations over managed values, application coverage, and benchmarks
remain incomplete.

## Problem

The ordinary CLI bridges for C++ A and C currently send only one checked
`main` CFG, so those product paths cannot execute another VJ declaration. The
standalone program APIs for A, C, and E now compile non-capturing indirect calls
as well as direct calls. C++ B receives a program of reachable declarations,
ordered module initializers, and typed global descriptors. It still covers only
scalar CFG and a synchronous host-call slice; that is not yet a usable
application execution boundary.

## Initial contract

Status: this prototype contract is superseded for the C++-only execution
comparison. The user has prohibited all Rust source changes until the five C++
solutions have been evaluated. The Rust-owned descriptor translation below is
historical integration evidence; it is not an accepted dependency for the
target C++ product path.

The C++ B prototype will accept one flattened program descriptor containing
the entry identity and the CFG descriptors for the direct-call-reachable
functions. Rust remains the owner of parsing, whole-program static checking,
source spans, and typed CFG lowering. C++ copies and validates every descriptor
before execution; it does not resolve source names or retain Rust pointers.

Int, Bool, and Float remain immediate values; non-primitive values cross the C
ABI as owner-scoped generational handles. `VjValue.auxiliary` identifies the
native-value arena or TaskArena according to the tag. Rust validates the owner
and slot before exposing its `RuntimeValue`. The ordinary `vj run` path now
round-trips JSON objects, numbers, and `null` through `Any` values from
`std.json.parse` to `std.json.stringify`, checking dynamic value preservation
across the C++/Rust boundary.
Before host calls, C++ snapshots live String/managed-value and Task slots from
active frames using typed CFG root maps; initialized globals remain roots.
Suspended frames use their predecessor-edge liveness, including phi inputs and
the awaited Task handle. Rust scopes those roots to the host call. The callback
still uses the shared Rust `ExecutionState::call_host` owner
and carries the checked result type and source call-site span. C++ cannot yet
inspect or mutate opaque aggregates, transfer function values through host
calls, or suspend/resume Tasks. Mutable globals begin uninitialized and must
be assigned by the checked initializer before a load.

The C ABI carries a dense program table, function-ID/direct-call/indirect-call/
host-call opcodes, argument ranges, and parameter local-slot metadata. C++ B
tags program function IDs in its internal slots so they cannot alias packed
host function IDs; the ABI rejects host-module identities that would overlap
the tag. Indirect calls validate that a program target exists with the call
site's arity, parameter types, and synchronous or Task result type, then check
the selected target again at runtime. Rust discovers
reachable declarations, assigns dense IDs, lowers their checked CFGs, and keeps
all descriptor storage alive until C++ copies and validates it. C++ checks each
target, function-value identity, arity, argument type, and return type before
execution. It executes calls with a bounded explicit activation vector; caller
SSA/local slots and the next instruction remain owned in the suspended frame.
The 512-frame limit matches the replacement interpreter's current limit.

The ordinary CLI covers nested direct calls with caller values live across the
call, Int/Bool/String parameter local-slot initialization, recursion,
activation-limit rejection, imported-module initialization order and global
reads/writes, a
standard-library clock wrapper reaching its host intrinsic, and a
`std.string.toUpper` result passed to `std.string.startsWith` through the
checked host ABI. Another case stores a dynamic String host result in a global
during initialization and reads it after another host call, exercising global
roots at safepoints. JSON parse results for an object, a number, and `null`
cross the host boundary as opaque managed handles and survive until
`stringify` consumes them. It also confirms that a callable stored in a local is
rejected at the backend boundary rather than sent to a second engine. Release
CTest calls the C ABI directly to verify direct-call argument transfer, host
callback argument/result transfer, and call-site metadata. These checks
establish only this partial execution slice; no product benchmark or
performance claim follows from them.

## C++ and checked-CFG coverage audit (2026-09-29)

The VJBlog probe showed that async reachability is only the first rejected
form. Comparing `CfgInstructionKind` with the C++ ABI and the current adapter
gives this concrete boundary:

| Checked-CFG feature | C++ ABI/runtime | Current product adapter |
| --- | --- | --- |
| Bool/Int/Float/String slots, local loads/stores, phi edges, branches, direct calls, and host calls | Supported in the applicable C++ program APIs, with managed values represented by owner-scoped handles at host boundaries | Translates a restricted scalar subset; rejects unsupported operator/type combinations |
| Known function declaration values and direct targets | Dense function IDs and direct dispatch are supported; the standalone B ABI also has indirect dispatch | Resolves only statically known declaration targets; array-loaded or runtime-selected callables are rejected |
| Capturing closures | C++ B ABI v2 carries capture descriptors; the interpreter stores value/shared-cell captures and invokes closure values | Does not translate `MakeClosure`; reachable functions with captures are rejected before C++ compilation |
| Async calls and continuations | C++ B ABI carries async metadata, `Suspend`/`ResumeValue`, child executions, and a Task scheduler | Rejects reachable async functions before creating a C++ execution |
| Arrays, objects, templates, indexing, field access, enum payloads, and array mutation/length | No corresponding checked-CFG opcodes or aggregate operations in the C++ typed-slot runtime | Rejected by the adapter's unsupported-instruction boundary |

Removing the asynchronous-function guard would still not make VJBlog
executable. The application needs captured middleware values stored in an
array and invoked by index, and its route pipeline uses managed aggregate
construction and access. Those cases need a general value/operation contract
whose owner remains valid across C++ frames, async suspension, GC root
publication, and Rust host callbacks. Adding one middleware-specific dispatch
or mapping each unsupported operation to an implicit Rust execution fallback
would leave the common checked-program boundary incomplete.

The next C++ implementation gate is therefore a versioned dynamic-value and
aggregate ABI with explicit ownership, root enumeration, and checked operation
semantics, plus complete lowering for closure construction, dynamic calls, and
async suspension. Its acceptance fixture should combine an array-held captured
closure, a host-produced managed value live across suspension, indexed
dispatch, and a resumed result; it must verify the same values and host-call
effects before any application benchmark is considered. C++ B's existing
closure and scheduler suites cover those mechanisms separately, not this
combined lifetime path. The C++ A/C/E managed-root forwarding tests also do not
establish aggregate ownership or forced-GC survival.

## C++-only source-path gate (2026-09-29)

The C++ comparison cannot reach a representative application by expanding the
existing backend ABI alone: the current checked-CFG adapter is Rust source and
rejects reachable async functions and closures before calling C++. Editing that
adapter is outside the authorized C++ phase. Therefore a successful C++
solution must own the complete source-to-execution path, including module
resolution, full static checking, lowering, runtime values, and host services.

The existing legacy C++ frontend is not currently a usable drop-in owner. A
ReleaseFast build from the current worktree reached the C++ compiler but failed
while semantically compiling `stdlib/express`. The newly added parser
regression identified and fixed one contributing source-parsing defect:
`KW_AWAIT` was omitted from expression-statement starts even though prefix
await was supported by expression parsing. The focused LL(*) control-flow
suite now passes 6/6, including an async function with a standalone awaited
call. The full application source path remains unverified because module-pack
construction stops at the semantic-analysis failures. The standalone `dump`
path does not load the complete imported module graph, so its unresolved
imported types are not evidence about normal module resolution.

The accepted implementation direction is a C++-owned frontend/runtime path
that produces a validated, backend-neutral program representation consumed by
each selected C++ solution. Legacy parser, semantic, and IR components may be
reused only where parity tests show they preserve the current language
contract; the legacy bytecode/runtime pipeline is not an implicit fallback.
Before benchmarking, the C++ path must compile the same VJBlog source graph,
pass the existing source-level response/effect checks, and run the ordinary
application entry through each solution flag. Until then all application
startup and throughput scores remain Unknown.

### C++ legacy frontend recheck (2026-09-29)

The legacy semantic analyzer previously treated the presence of `math.vj` as
proof that a directory was a usable standard-library root. This excluded the
current replacement library, which has core `io.vj` and `string.vj` modules but
does not provide `math.vj`. The C++ path check now validates those core module
files instead; its dedicated semantic-analyzer test passes as part of the
47/47 focused test run.

With `VJ_STDLIB_PATH` set to `engine/stdlib/std`, the rebuilt C++ compiler no
longer selects the legacy `stdlib/std` tree. It still cannot compile VJBlog:
the legacy parser reports syntax errors in current import forms, and the
legacy loader cannot resolve several compiler-owned `intrinsic.*` imports from
the replacement standard library. Its analysis phase finishes in 99.55 ms for
this failed source attempt; that number is not a startup benchmark. A separate
ReleaseFast product build also stops while semantically compiling the legacy
`stdlib/express` sources, with widespread array/member and module-resolution
errors. These results rule out treating the old frontend as a drop-in C++
owner of the replacement language contract. The C++-only route needs a new
source frontend and checked-program representation, not another backend-only
adapter or a workload-specific syntax patch.

### C++ module-provider boundary recheck (2026-09-29)

A fresh `vj run vjblog/api.vj` attempt with `VJ_STDLIB_PATH` set to
`engine/stdlib/std` separates parsing from module resolution. The C++ `dump
--ast` command parses both `vjblog/api.vj` and an affected imported route module
into complete ASTs, including their named imports, async expressions, arrays,
and closure literals. The normal run then reports `Could not resolve module
path` for each standard-library module that imports `intrinsic.*` (including
`std.io`, `std.fs`, `std.db`, `std.crypto`, and `std.string`). This is the
primary error; `Could not read module file` on route modules is downstream
cascade after dependency loading fails.

The legacy C++ module resolver originally had only filesystem source loading
for imports. Its semantic analyzer registers process builtins under legacy
owners such as `std.io` and `std.fs`, but the replacement standard library also
imports compiler-provided `intrinsic.*` modules. A first C++ provider is now
implemented for `intrinsic.io`: it has a stable virtual path and source identity,
and its exported `writeStdout` function passes through the normal parser,
semantic checker, export finalizer, and module cache. A focused test loads a
temporary `std.io` module with a named import from `intrinsic.io`; all 63 module
tests pass.

The provider table currently covers only `intrinsic.io`. The rebuilt C++ CLI
now gets past `std.io`, but VJBlog still fails while loading `intrinsic.fs`,
`intrinsic.env`, `intrinsic.db`, `intrinsic.crypto`, `intrinsic.string`, and
other compiler-provided modules; the application has not reached C++ A--E.
This confirms that a provider registry is the right ownership boundary while
also keeping the application gate closed until each intrinsic has a checked
signature and a behaviorally equivalent C++ runtime binding. No startup or
throughput conclusion follows from this front-end progress.

### C++ intrinsic task provider follow-up (2026-09-29)

The provider now also supplies `intrinsic.task` as checked virtual source.
`closeTask` delegates to the existing C++ `_task_close` VM builtin, whose
contract accepts a Task value and returns whether its handle was closed. The
provider records `std.task` as the builtin owner for that source. The type
checker consults provider ownership metadata after its filesystem-module owner
check, so this intrinsic can use its owning private builtin without granting
that access to arbitrary source modules or hard-coding the virtual path in the
type checker.

The first test run exposed that ownership boundary: module loading rejected
`_task_close` in the virtual intrinsic source. After moving the owner relation
into provider metadata, `zig build test-module` passes all 63 module tests and
37 edge-case tests. A full `zig build` still fails while compiling the legacy
`stdlib/express` aggregate, with broad member/type and unresolved-module errors.
Therefore the modified CLI was not rebuilt for another VJBlog run, the C++
execution strategies remain unreachable from the ordinary application path,
and all app-level performance metrics remain Unknown. No Rust source was
changed.

The compiler executable produced by the build graph was then invoked directly
with `VJ_STDLIB_PATH=engine/stdlib/std` on `vjblog/api.vj`. The normal source
`run` path now resolves `intrinsic.io` and `intrinsic.task`, but stops during
parse/module analysis: the C++ parser reports current VJBlog import forms as
parse errors, and the provider still lacks `intrinsic.fs`, `env`, `db`,
`crypto`, `string`, `url`, `markdown`, `bytes`, and `clock`. Analysis took
223.76 ms for this failed attempt; this is not an application startup result.
The evidence rules out continuing to add isolated runtime bindings as a route
to the five-strategy app comparison. The next C++ gate must replace or
substantially redesign the legacy source frontend/module contract so it can
produce the checked program consumed by A–E. Until that C++ frontend exists,
the five CMake selections prove only separate backend prototypes, not five
ordinary `vj run` strategies.

### C++ export function-type parser correction (2026-09-29)

The generic VJBlog module errors were hiding a narrower parser defect. With
`VJ_DEBUG_MODULE_LOADS=1`, the C++ loader's parser diagnostic identified the
first failures precisely: `std/http.vj:65` and `std/httpRouter.vj:15`, both
exported function-type aliases without trailing semicolons. The type-alias
grammar required a semicolon even though the current declaration grammar and
the VJ source contract allow it to be omitted. The rule now makes the
semicolon optional, and `test_llstar_control_flow` adds two exported function
type aliases using the same `func(...) -> ...` shape.

The parser test passes 7/7. `zig build install-vj-workflow-verify` rebuilt and
installed the C++ CLI and runtime dependencies without invoking the failing
legacy Express module-pack build. The C++ CLI module suites pass 63/63 and
37/37. Running that rebuilt compiler on `vjblog/api.vj` no longer reports
parser failures; it advances to the unresolved provider modules
`intrinsic.fs`, `env`, `db`, `http`, `crypto`, `string`, `url`, `markdown`,
`bytes`, and `clock`, followed by dependent module-read errors. The failed
analysis took 232.27 ms, which is diagnostic only, not startup performance.
The optional module-load debug path now records parser message and location
without logging source lexemes, so subsequent source-graph failures can be
distinguished from parser failures without inferring from their cascades.

This correction removes the reported parse-error cause; it does not make the
legacy C++ frontend application-complete. The C++ A–E checked-CFG backends are
still not selected by the legacy CLI, and the VJBlog source did not execute.
All five application performance results remain Unknown. No Rust source was
changed.

## Runtime ownership and invariants

- One C++ program owner contains the copied checked CFG and dense function
  table for the complete invocation lifetime.
- Each activation owns its typed SSA slots, mutable local slots, current block,
  predecessor identity, instruction position, and pending return destination.
- Calls push an activation onto an explicit owner-local activation vector;
  returns pop exactly one activation and deliver one checked Int, Bool, or
  String result to its caller. No language recursion is implemented with native
  C++ recursion.
- The activation limit is 512, matching the replacement interpreter's current
  `MAX_ACTIVATION_DEPTH`. Exceeding it is a structured execution failure.
- Call arguments are copied as typed 64-bit slot payloads into the child
  activation. Managed handles remain backed by the invocation-owned Rust value
  table, while Task handles decode only in their matching TaskArena. Active C++
  frames publish managed-value and Task slots at host safepoints; unrooted
  handles and no-longer-live source-literal handles are reclaimed. Function
  values are rejected at the host ABI until their cross-engine identity is
  defined.
- All direct targets, arities, argument types, result types, block/value IDs,
  and phi predecessor sets are validated before the first entry instruction.
- A host call carries a fixed tagged-value array, a liveness-derived active
  managed/Task-root snapshot, the resolved host module and ordinal, checked result type, source
  span, and String arena identity. Rust validates roots and arguments, catches
  panics at the FFI boundary, and invokes the same execution-owned host
  dispatcher as the Rust interpreter. The C++ executor validates the runtime
  tag, owner identity, and checked result type before installing the result.
- Unsupported reachable operations fail compilation. They never execute in
  Rust or in a second C++ backend as an implicit fallback.

## Mature implementation comparison

Go SSA assigns sequential IDs to values and blocks so the compiler can avoid
general maps in those hot compiler structures, and models each function as a
body with an entry block. VJ applies that idea at the runtime boundary by
resolving source declarations once and passing dense program-local function
IDs; C++ dispatch then indexes a vector instead of resolving source names on
each call. This does not copy Go's compiler or claim that Go uses this
interpreter frame layout. Separately, VJ's replacement interpreter already uses
an explicit activation vector for synchronous calls; C++ B adopts that same
frame ownership principle so recursion limits and caller state stay visible
and bounded. These are correctness and lookup-structure choices, not evidence
of a performance gain.

Go's package initialization rules initialize imported packages before the
importing package and order package-level variable initialization by
dependency, preserving source order where dependencies do not decide the
order. VJ does not copy Go's source-language rules wholesale: the checked
compiler already produces `initialization_order`, so C++ B consumes that
authoritative order and executes each present initializer once before entry.
Constants are available before those procedures run. The program descriptor
owns the global table and initializer IDs for the full invocation. See the
[Go specification: package initialization](https://go.dev/ref/spec#Package_initialization).

V8's `HandleScope` groups local handles by a bounded lifetime and treats active
handle slots as GC roots; scopes prevent helper-created handles from
accumulating for the lifetime of an isolate. VJ adopts the lifetime and root
publication principle, but uses generational arena handles because C++ slots
cannot contain Rust `RuntimeValue`s or raw pointers. VJ sweeps unrooted slots at
host safepoints instead of retaining every helper-created value. The root
snapshot costs a scan proportional to active C++ slots and should later be
replaced by liveness-derived root maps before it can be considered efficient.
See [V8 handles and HandleScope](https://chromium.googlesource.com/v8/v8/%2B/refs/heads/lkgr/docs/heap/handles.md).

Lua's C API defines a deliberate argument/result protocol at its host boundary,
while Rust's FFI guidance requires panics not to cross a non-unwinding ABI. VJ
uses fixed `VjValue` records instead of Lua's stack API because checked CFG
already owns typed SSA slots, and catches Rust panics inside the callback. The
callback reuses the Rust execution owner rather than creating a second
task/heap owner. These are boundary and correctness choices, not evidence of a
performance gain.

V8 tagged values keep common immediates cheap and distinguish them from heap
references; its pointer-compression design records the runtime and virtual
address-space costs of making references compact. Go's internal ABI permits a
direct interface payload only when the value fits one pointer word and uses an
indirect pointer otherwise. VJ currently keeps typed 64-bit slots in C++ and
uses tagged generational handles only at the engine boundary, avoiding a
16-byte tagged record for every C++ CFG value. This is an interoperability
starting point, not a final layout decision: per-host-call root snapshots still
scan active slots and should become liveness-derived root maps. See [V8 value
tagging and pointer compression](https://v8.dev/blog/pointer-compression) and
[Go ABIInternal](https://go.dev/src/cmd/compile/abi-internal).

## C++ reachable direct-call lowering (2026-09-29)

`CheckedScalarProgramSet` now starts from one `IRModule` entry, walks only its
statically reachable `IR_CALL` graph, assigns deterministic dense function IDs,
and owns the resulting function descriptors and call-argument tables for the
backend lifetime. Each direct call materializes an explicit `FunctionId` SSA
instruction before `CallDirect`; the typed-slot verifier requires this
identity value and checks that it names the call target. The lowering still
rejects indirect calls, external/missing targets, closures, async functions,
host effects, aggregate values, and non-scalar operations.

The shared fixture is a two-function C++ IR module: `entry` passes integer 19
to `helper`, which adds 23 and returns 42. A, B, C, and D execute the same
program descriptor and return 42; E accepts the complete reachable program and
emits a non-empty object. D now has a program compile/execute API and validates
cross-function argument and result types. Its program executor now owns an
explicit activation vector, preserves each caller's block/instruction state
while a child runs, delivers the typed result back to the caller slot, and
rejects growth beyond 512 activations. It does not recurse through native C++
function calls for VJ direct calls.

This fixture closes the single-function backend gap only. It does not connect
the C++ product CLI, exercise module initialization, cover dynamic/aggregate
values or async execution, or provide product/performance evidence.

The test also exposed and fixed two backend contract mismatches: storing only
the direct target index satisfied A but failed B/C validation, which requires
a function-valued SSA identity at the call site; and B requires a local slot
for each parameter. The common lowering now emits function identity values,
maps arguments to distinct local slots, and indexes call arguments and results
in the dense program owner. The five Release CMake selections each rebuild
successfully and pass their strategy, shared lowering, and value-store CTest
targets (3/3 per selection).

Sources: [Go SSA backend](https://go.dev/src/cmd/compile/internal/ssa/README),
[Lua 5.4 C function protocol](https://www.lua.org/manual/5.4/manual.html#lua_CFunction),
[Rustonomicon FFI and unwinding](https://doc.rust-lang.org/nomicon/ffi.html),
[VJ execution architecture](vj-runtime-architecture-2026-09-28.md).

## Acceptance

1. C++ Release tests validate direct-call argument/result typing, nested calls,
   caller state across a child call, recursive calls up to the activation
   limit, limit rejection, host callback argument/result transport, and invalid
   program/function identities.
2. The Cargo-selected C++ B binary reports its identity and runs checked
   multi-function programs, module initializers, and scalar global access
   through ordinary `vj run`.
3. C++ A, B, C, and E test non-capturing indirect dispatch from function IDs;
   C++ D tests scalar loop traces and synchronous direct-call programs. B also
   tests dispatch through the C++ async scheduler. Every selection rejects unsupported
   operations before execution; selectors do not alias each other.
4. This slice receives no VJBlog benchmark score. Product benchmarks require
   general host values/effects, module initialization, closures/dynamic values,
   and the full representative route contract.


## Compiler-owned host publication and native value identity (2026-09-30)

C++ product builtin registration publishes an explicit `VJCompilerHostIdentity` on its checked semantic symbol. Ordinary source declarations receive identity zero. Symbol cloning preserves this field. IR reference construction publishes a module-owned, body-free external declaration with the same identity and checked signature. Imported source spelling does not grant a capability: rebinding to a capability-bearing builtin requires matching existing identity, and compiled-declaration collisions fail.

The intrinsic environment source module contains ordinary checked wrappers around these compiler-owned facilities. It is not a dummy implementation. The C++ product runner currently binds environment Get and Remove through an explicit host primitive-result registry and validates their exact signatures. Nullable Lookup and Void Set remain unbound until their value and execution contracts are supported. The runner creates an owned process environment snapshot borrowing the program's stable ValueStore; both outlive execution, and host errors propagate to the CLI.

The selected C++ product owns one reachable checked program, including imported source bodies. It does not use the legacy per-module bytecode linker as an executable owner. Legacy executable cache selection is disabled for C++ product builds, and explicit legacy bytecode/startup-image inputs fail. This is a correctness boundary, not a warm-start performance result. A future C++ artifact format needs its own validation and ownership before admission.

### Native ABI type-identity defect

The legacy `include/vj/value.hpp` defines a global eight-byte `VjValue`. The replacement native ABI originally defined another global struct with the same name but a sixteen-byte layout. Separate translation units compiled, but C++ container template instantiations shared mangled type identities and violated ODR in the linked product. During a real source host call, the trace activation retained payload 4294967297 while the materialized argument vector contained payload zero; tag and arena remained intact. Standalone engine tests did not reproduce this linked-product failure.

The native ABI now uses the distinct underlying struct tag `VjNativeAbiValue`. The public C typedef and sixteen-byte ABI layout remain unchanged, while C++ template identities no longer collide with the legacy type. The same ordinary source host call succeeds after this change. This fixes an integration correctness defect; it does not establish the cause of the historical application CPU/request gap. Temporary diagnostic instrumentation was removed.
