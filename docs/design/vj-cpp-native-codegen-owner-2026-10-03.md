# Demand-loaded C++ native compilation ownership

## Status and purpose

Implemented in the C++ source. All five guarded ReleaseFast products and 85
ordinary-source checks pass. Native, trace and AOT CMake suites each pass 44
tests; three focused ASan/UBSan gates also pass. The three installed native
providers pass a Zig-built scalar/program/continuation lifecycle probe.
Fresh short-write, extended-write and public-read Node comparisons plus
predecessor/new controls qualify 6,200,000 comparative responses. Worker and
startup replays qualify another 980,000 diagnostic responses, counted separately.
Startup medians improve, but slow startup and short-load gate failures remain;
first-use cost transfers into compilation and AOT has a small measured regression.
See [absolute results, failures and remaining gaps](vj-cpp-native-codegen-results-2026-10-03.md).
These are workload-specific results, not completion of the full language goal.
The preceding trace component is implemented and measured in
[vj-cpp-trace-codegen-results-2026-10-03.md](vj-cpp-trace-codegen-results-2026-10-03.md).
This design covers the remaining `cpp-native-baseline`, `cpp-tiered-jit` and
`cpp-whole-program-aot` flags. Preserve their distinct compilation policies and
normal source command. Do not add a sixth selector or change Rust inputs.

Backend and automation processes should pay compiler loading costs when they
request compilation. An explicit owner makes agent inspection and verification
possible without reconstructing LLVM ownership from runtime files. Placement is
an internal compiler component, not a public language feature or package.
Complexity is one native provider, one internal API and strong lifetime handles;
share product-library lookup mechanics with trace instead of copying a second
loader. Correctness gates and measured startup/resource effects decide whether
the split qualifies. No throughput benefit is assumed.

## Pre-migration implementation evidence

Before this migration, `native_program.cpp` combined independent responsibilities:

| Responsibility | Current owner | Required target owner |
| --- | --- | --- |
| Checked function/program ABI admission | `copy_program_view`, scalar/program validators | Process facade plus immutable compiler admission |
| LLVM IR and relocatable object emission | `CompiledFunction::compile`, `CompiledProgram::compile_impl` | Native provider |
| LLVM sessions and stable call stubs | `NativeProgramJitSession` | Provider, pinned by a process session handle |
| Version resource tracker and replacement addresses | `CompiledProgram::Impl` | Provider code-version handle |
| Canonical mutable globals and heap capability checks | `CompiledProgram::execute_function`, `ProgramInstance` | Process runtime |
| Compiler worker queue, copied jobs and completions | `StrategyCallExecutor::AsyncCompiler` | Process runtime policy |
| Promotion admission and safepoint installation | `StrategyCallExecutor` | Process runtime policy |
| Compiled asynchronous activation emitter | `CompiledContinuationOwner` | Provider session |
| Activation slots, roots, cursor, host callbacks and settlement | `TypedSlotProgram` and scheduler | Process runtime |

Source inspection establishes boundaries, not their CPU percentages. Current
compiler initialization is already demand-driven: the worker is created on
submission, its native session on compilation, and the continuation owner after
64 asynchronous entries. Nevertheless, the executable directly links LLVM for
these three flags. Moving worker creation later would not remove that direct
loading dependency. Loading a component and requesting its first compilation
are separate operations and must be measured separately.

`CompiledProgram::Impl` shares LLJIT and stubs with its symbol session and owns
its resource tracker. Publication preflights every entry; failed publication
removes the transaction's resource tracker and can poison the session. Successful
resource-tracker handle destruction alone is not evidence of code reclamation.
Installed stable entries can still target earlier modules. In particular, the
executor destroys a temporary replacement handle immediately after successful
installation, while its stub targets remain live in the shared session. Install
must preserve that code and provider lifetime in the symbol session; it cannot
make the temporary handle the sole pin. Preserve existing session-lifetime code
retention until safe retirement is independently designed.

The executor stops and joins its compiler worker, drains completions, destroys
installed handles, then destroys the session. The typed program retains compiled
continuation code while activations borrow its entries. These lifetimes forbid a
load-call-unload facade and forbid unloading when the compilation request ends.

CodeGraph currently resolves these names primarily to archived evidence files;
known production files were read directly. Do not use archived graph results as
current production ownership evidence.

## Mature mechanisms and fit

[LLVM ORC](https://llvm.org/docs/ORCv2.html) separates symbol materialization,
sessions and removable code resources. Adopt explicit session and version owners;
resource removal requires proof that entries are no longer callable. ORC's
compilation facilities do not determine VJ scheduler safepoints or DSO lifetime.

[V8 Sparkplug](https://v8.dev/blog/sparkplug) keeps interpreter-compatible frames
and shares builtin semantics. Keep the canonical VJ activation and runtime
primitive callbacks; a provider must not create a second interpreter frame,
collector or implementation of host behavior. VJ's suspension contract differs
from JavaScript stack frames, so preserve explicit cursor and settlement rules.

[V8 background compilation](https://v8.dev/blog/background-compilation) describes
isolating worker compilation from mutable runtime heap objects. VJ jobs must own
immutable checked inputs and source identities. A worker may generate code but
must not inspect live `ValueStore`, `ProgramInstance`, tasks, roots or listeners.
These mechanisms address ownership and compilation placement, not evidence that
VJ's sustained CPU gap is caused by compiler loading.

## Internal boundary

Use a same-build versioned query API. Consumer and provider must use matching
headers, compiler, standard-library ABI, sanitizer configuration and target.
This is not the public VJ FFI contract. Version, structure size and every required
operation are validated before creating a compiler session. Use a single project
query export and disclose toolchain exports separately.

Operations must cover all existing native owners, rather than retaining a direct
LLVM fallback for uncommon calls:

1. Create/destroy scalar compilation owner and compile a checked `Function`.
2. Create/destroy program symbol session with fast or optimizing policy.
3. Compile checked `Program` into a standalone or shared-session code version.
4. Prepare a replacement version without changing installed stable entries.
5. Install a prepared replacement at a caller-proven runtime safepoint.
6. Emit, load and compile-with-session relocatable objects for AOT.
7. Create/destroy continuation session and compile checked asynchronous functions.
8. Read immutable version entry tables and compilation/session diagnostics.
9. Destroy code versions without invalidating another live owner.

The provider synchronously borrows immutable compiler inputs for each operation.
The worker owns those inputs through completion. Generated code retains no
Function, CFG table, source span or request pointer. The provider may retain
copied scalar signatures, symbol identities, generation state and code resources.
The implemented provider retains the same canonical immutable
`shared_ptr<const ProgramStateLayout>` as the process facade. This metadata
describes slot types and layout identity; it contains no live values or mutable
runtime heap. Sharing this owner preserves replacement identity and lifetime
without copying runtime state. The facade synchronizes its one-time layout
binding and reads, including a canonical null layout. Execution checks remain
in the process.

Provider results contain an opaque code owner and immutable generated entry
metadata. The process facade copies entry addresses only while retaining that
owner. Execution validates canonical layout/arena capabilities and initializes
runtime callbacks in the process, then calls the generated entry directly.
Runtime execution must not enter a dynamic-loader lookup or require an extra
provider forwarding call per request.

Pure compiler analyses, including aggregate admission and safepoint-root
calculation, may move with their compilation callers. Mutable runtime functions,
primitive execution and canonical storage must have one process owner. Do not
link `value_store.cpp`, `program_instance.cpp`, the scheduler or host services
into the provider to satisfy unresolved compilation symbols. Split pure
analysis from runtime execution where their existing source file combines them.
Use an explicit borrowed compile input if an immutable analysis needs layout
types; do not inject arbitrary process-symbol resolution as a substitute.

## Lifetimes and concurrency

| Handle | Strong ownership | Borrow constraints |
| --- | --- | --- |
| Loaded provider | OS module and validated operation table | No raw operation pointer survives it |
| Scalar compiled function | Provider plus opaque generated-code owner | Active scalar call completes before destruction |
| Native symbol session | Provider plus LLVM session and stable stubs | Compilation serialized by its compiler owner |
| Pending/installed program version | Provider plus opaque code version; facade retains canonical layout | Entry table valid until version retirement; session code remains live as required by stable stubs |
| Compiler job | Immutable subset and identities; session capability | No live heap, task or activation borrow |
| Completion | Code version and session capability | Retains module even before runtime installation |
| Continuation owner | Provider plus continuation LLVM/code session | Typed program outlives all activation calls |
| Borrowed continuation frame | Canonical scheduler slots and cursor | Synchronous only; provider retains no pointer |

A synchronized weak module cache may share live module ownership without pinning
it forever. Each session and every generated-code owner pins the module
independently. Destroy opaque provider state before releasing its module handle.
Never call provider destructors after unloading. Moves transfer strong ownership;
allocation, validation or lookup failure destroys partially constructed state
through its own loaded provider.

Worker compilation and runtime execution can overlap; mutable session state is
written by the compiler owner. Prepared replacements do not update stable stubs.
Runtime installation checks session identity, canonical layout, expected
installed generation and poison state. Installation runs with no executing VJ
frame and no concurrent publication transaction on that session. Stale
completions are discarded through their retained provider. Existing admission
serialization must remain until a stronger concurrency contract is proved.
Enforce this in the provider session: compilation/publication and installation
share a transaction guard. Runtime installation uses a nonblocking acquisition
and returns an explicit busy result while compilation owns the transaction; the
process retains and retries that completion at a later safepoint. Busy is neither
stale nor failed, and must not force interpreter fallback or block HTTP dispatch
behind a complete compilation. Generation and poison checks occur inside the
guard. ORC internal work must quiesce before session destruction and DSO unload.

Teardown order is: stop admissions; join compiler worker; drain/discard pending
completions; finish/cancel tasks under the runtime contract; retire borrowed
activation execution; destroy installed versions and continuation owners;
destroy symbol sessions; release the final module reference. Existing runtime
owners may achieve this across different enclosing objects; component tests
must prove the order rather than infer it from declaration order alone.

## Failure and product loading

Resolve providers only through executable-relative installed library layouts.
No working-directory, environment override or system-path fallback. A required
provider is packaged for each of the three native flags even if an application
never reaches compilation. The interpreter flag has no native provider; trace
retains its separate emitter/policy and shares only library-loading mechanics.

Missing files, loader failure, missing query, ABI mismatch, unsupported target,
compilation failure, invalid generation and rollback failure have explicit
errors. Exception boundaries use bounded nonallocating diagnostic writes. No
exception crosses a provider API. Do not count a failed native compiler silently
running every request in the interpreter as qualification of a native strategy.
Host/runtime callbacks must contain exceptions before they can unwind through
generated code. A nonthrowing provider API does not by itself establish that
callback property; retain and exercise the runtime containment boundary.
Existing checked fallback policy remains only where it is the documented
execution policy; qualification must demonstrate real selected native execution.

## Migration and acceptance

1. Freeze predecessor source, products and resources; retain equivalent workload
   commands and failing long-load evidence.
2. Factor reusable installed-module ownership from the proven trace loader,
   preserving its error/lifetime qualification.
3. Move scalar, program, replacement, continuation and AOT emitters to the native
   provider. Replace all direct LLVM facade owners in one coherent build stage;
   keep policy and runtime execution in the process. Remove old emitters after
   component correctness gates pass, rather than keeping permanent adapters.
4. Build both guarded product and CMake component layouts with matching settings.
   Check direct dependencies and, if claimed, recursively inspect the full
   dependency graph. Inspect project exports and unresolved runtime references.
5. Cover shared sessions, recursive calls, canonical globals, rejected foreign
   layouts/arenas, genuine native execution, pending/stale/failed replacements,
   destroy-one/use-another lifetime, worker teardown, suspended continuations,
   missing/wrong providers and AOT object write/load/error cleanup. Run focused
   sanitizers and existing semantic/application gates.
6. Freeze qualified products and compare all five flags against Node. Alternate
   predecessor/new controls for changed flags. Measure source startup, readiness,
   first valid response, throughput, p95, CPU/response and memory. Retain all slow
   rounds. Extended equivalent load must revisit historical readiness failures.
7. Record absolute values, paired ratios, variation, uncertainty and remaining
   gaps. No microbenchmark, diagnostic run or dependency list proves product
   performance. No Rust fallback is selected while C++ mechanisms remain useful.

Expected benefit is avoiding eager LLVM loading for ordinary checked execution;
its magnitude is unknown for these three flags. First-compilation time may rise
because loading moves to demand. Measure that latency and CPU as well as startup.
The trace result is prior evidence for the boundary, not a transferred score.
