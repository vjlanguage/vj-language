# Checked Continuation Object Catalog

Status: dated 2026-10-03 component and integration investigation. Its linked component and acquisition evidence is absent from this checkout; implementation and suite results below are historical report claims, not current qualification.

## Boundary

The recorded design targeted replacing hot asynchronous continuation compilation with one relocatable object catalog. Current source ownership should be read from the current architecture and checked against the selected product build.

The first component shares one checked-function emitter between JIT and object
generation. A synchronous immutable list of fully materialized function pointers
defines the catalog ordering. The caller owns and authenticates those bodies.
The emitter borrows them only until compilation returns. It retains no source,
frame, scheduler or host pointers. Each entry uses the existing canonical
activation borrow and authenticated action protocol.

[LLVM object compilation](https://llvm.org/docs/tutorial/MyFirstLanguageFrontend/LangImpl08.html)
and [ORC resource ownership](https://llvm.org/docs/ORCv2.html) provide the object
generation/loading mechanism. VJ must still prove checked entry completeness and
executable lifetime independently.

Object generation uses the loader's host target and data layout. The compiler
loads one object under a private resource tracker, resolves every ordered entry,
and publishes the result vector only after all lookups succeed. Failure publishes
no vector and removes only that transaction's resources. Existing successful
entries remain alive under their compiler owner. Destruction requires the caller
to have retired every activation and Task using those entries. Compilation on
the same owner is serialized by its external runtime owner.

The provider ABI changes strictly; old providers are rejected, with no adapter.
The provider receives caller-owned result storage and writes it only after the
complete catalog succeeds. Exceptions remain contained by the provider boundary.

## Recorded migration and acceptance plan

First qualify multi-entry object execution, shared action emission, failure with
no partial entry publication, retry, and survival of previously compiled entries.
These component fixtures are not complete admitted application programs.

Then wire AOT admission to all checked synchronous/asynchronous functions,
closures and initializers before effects; move body/root materialization ahead
of emission, require every entry, and remove runtime JIT/interpreter fallback
from that policy. Validate full opcode/service, suspension, GC, Task, failure and
teardown coverage. Preserve complete uncalled-body checking and diagnostic
timing. Artifact persistence and compatibility remain a separate open contract.

Cold source benchmarks must include object emission and loading. LLVM compilation
may increase startup time; this design assigns no predicted performance gain.
Retain all five flagged policies, disclose executed coverage, compare unchanged
real read/write contracts, and retain individual failures. Current frozen scores
do not transfer to this source generation.

## Historical component checkpoint

Native/tiered/trace/AOT Debug each pass 60/60; typed-slot passes 58/58, with
assertions active. C++ review approves the component. Exactly seven C++ files
changed; Rust/Cargo and workload sources are unchanged. No current-generation
product performance result is claimed.

The dated source audit identified a next replacement boundary. `cpp_product_runner.cpp`
constructs `StrategyCallExecutor` and installs its direct-call/eligibility
callbacks before creating the scheduler. `strategy_call_executor.cpp` still
submits AOT synchronous subsets to its asynchronous compiler and falls back
while pending. `typed_slot_interpreter.cpp` separately compiles asynchronous
continuations at 64 entries. Both AOT production mechanisms must be replaced
by the complete catalog; retaining either would leave runtime compilation or
partial interpreter coverage under the AOT label.

Complete materialization and root-map preparation must finish before
`create_program_execution` publishes an initial activation or runs an
initializer. The catalog must include every admitted function and resolve all
entries before invocation. Install canonical function/signature/result-type
identities first; eliminate alternate synchronous AOT dispatch and use the
same authenticated action owner for synchronous and asynchronous entries.
The acquisition later reported implementation of ordinary AOT integration; the current source state and selected route are not established by this absent snapshot.

The retained component evidence path is absent from this checkout; the preceding component results are historical claims.

## Ordinary AOT product integration reported in 2026-10-03

Implemented after the component checkpoint: `prepare_aot_catalog` materializes
all registered bodies and root maps before initial execution. A private compiler
emits/loads every entry and validates source bindings before nonthrowing pointer
and owner publication. A serialized RAII guard rejects recursive admission and
resets on failure. Missing bodies or entries fail admission before effects.

All synchronous/asynchronous AOT activations require object entries. The AOT
build excludes the 64-entry runtime compilation branch and alternate synchronous
executor invocation. Alternate executor registration fails explicitly. The
ordinary runner no longer constructs/installs `StrategyCallExecutor` for AOT.
Its obsolete no-scheduler AOT branch is deleted; unsupported builds fail at
compile time. Legacy standalone subset compilation APIs and their tests still
exist as component mechanisms; they do not qualify application AOT coverage or
valid artifacts and require a separate retirement audit.

The shared fixture now verifies alternate-executor rejection, zero calls to that
hook and the checked function result. A new AOT fixture verifies uncalled-body
admission before host effects, rejected reentry with untouched output, failed
admission with no host effect, and successful retry. The initial complete AOT
Debug suite passes 60/60; final cleanup passed five-policy Debug, five ReleaseFast builds, frontend,
fifteen route smoke checks and 155 ordinary-source gates on a separately frozen
source generation.

### Initial ordinary source diagnostic

An instrumented `vj run vjblog/api.vj` acquisition qualifies 1,000 response bodies
and headers across the fixed nineteen read routes and exits normally. Its census
covers all 455 functions: every root map is ready; each of the 186 entered
functions has compiled continuation calls. Alternate native attempts and
continuation compilation failures are zero. The census records 195,906 compiled
entry calls. Entry calls include authenticated service/return boundaries, so they
are not request counts or distinct function invocations.

First valid response is 2,236.125 ms, all sampled paths ready 2,242.270 ms.
The instrumented scheduler-setup scope is 2,186.213 ms, source dependency
preparation 19.198 ms, lowering 5.263 ms and typed setup 1.787 ms. Root-build
census scopes sum to 2.165 ms. Scheduler setup includes catalog preparation,
emission, object loading and execution-state setup; emission and loading are not
yet separately timed. These are one instrumented observation, not a Node ratio,
accepted performance score or causal regression measurement.

This exposes a substantial cold preparation cost that must remain in the ordinary
source score. Current frozen source already shares straight-line LLVM blocks and
adds instruction-dispatch cases only at block entries, terminators and positions
after common-owner operations. It does not create a resume block for every
arithmetic instruction. Repeating that structural change is not a new candidate.

The next diagnostic must separate checked-body materialization, root preparation,
compiler-owner creation, LLVM IR construction, module verification, target-machine
creation, machine-object generation and ORC loading/entry lookup. Record both
elapsed time and the emitted function, LLVM block, instruction and object-byte
counts. Parent scopes remain inclusive; do not add nested scopes or attribute the
entire scheduler-setup scope to machine-code generation.

Select a replacement only after these costs are measured. If object generation
dominates, compare general compiler policies and the native representation. If
body preparation dominates, investigate repeated program construction and the
checked-program ownership boundary. If loading dominates, investigate relocation
and symbol publication. Every candidate retains complete static checking before
effects, atomic entry publication, canonical roots and the common invocation
owner. Compiler policy and valid native-artifact loading are distinct alternatives,
not permission to hide compilation behind a prepared path. No expected saving is
assigned yet.

The initial diagnostic's exact source snapshots and manifests are retained under
`zig-out/performance/cpp-aot-product-catalog-2026-10-03`; final qualification uses
`zig-out/performance/cpp-aot-product-catalog-final-2026-10-03`. Initial diagnostic
results do not transfer to the later cleanup generation.

### Candidate mechanisms after cost attribution

These are alternatives to investigate, not measured improvements or selected
implementations. The current five-policy acquisition must finish before any
production source, build or workload changes.

| Candidate | Mature mechanism and fit | Cost and acceptance condition |
|---|---|---|
| Fast general object compiler | V8 Sparkplug generates baseline machine code directly from bytecode, avoiding an optimizing compiler IR and sharing interpreter-compatible frames. VJ can preserve its canonical activation layout while evaluating a cheaper object compiler. First compare LLVM machine-code optimization levels on the same full catalog to establish whether machine-code optimization explains the cost. | A direct emitter requires architecture-specific code, relocations and unwind/debug support. A lower optimization level may lose throughput. Neither may omit checked functions or change the AOT policy into lazy JIT. Validate full object admission and ordinary cold startup plus sustained performance. |
| Checked-program owner redesign | If body materialization or IR construction dominates, eliminate redundant checked representations and rebuilding at the program boundary. Full semantic checking remains eager; execution preparation is a separately measured responsibility. | Requires measured repeated work and explicit ownership/lifetime evidence. Deleting semantic checks or merely moving costs outside the reported startup interval is invalid. |
| Compatible native product artifact | ORC separates object loading from IR compilation and supports runtime symbol binding without embedding process addresses. Use that separation for a versioned product artifact containing checked metadata, relocatable code and compatibility identities. | Current source constants may contain runtime handles; a raw object is insufficient. Specify constant reconstruction, roots, target/CPU, ABI, source/dependency identities and failure ordering before implementation. Report genuine cold compilation and validated hot artifact startup separately through ordinary product selection. |

The shared lesson is to separate semantic validation, execution representation,
code generation and artifact loading. Full static checking does not itself
require an optimizing machine-code compiler to run before application readiness.
For the AOT policy, however, every registered object entry must remain admitted
before user effects; a lazy stub would change the scheme being compared.

Primary references: [V8 Sparkplug](https://v8.dev/blog/sparkplug) describes direct
baseline generation and interpreter-compatible frames;
[LLVM ORC](https://llvm.org/docs/ORCv2.html) distinguishes materialization,
object-linking layers, resource tracking and runtime symbol binding. These
mechanisms motivate experiments; they do not establish VJ speedups.

## Measured phase attribution (later diagnostic generation)

The C++ collector is applied and reviewed. AOT Debug builds and passes 60/60;
ReleaseFast builds and passes three route smoke gates. Three ordinary source
VJBlog runs each validate 1,000 bodies/headers across nineteen routes and exit
normally. Every run has exactly two completed profile records, with fixed counts
of 455 functions, 47,685 LLVM blocks, 266,704 LLVM instructions and 1,017,800 object
bytes. Source/product/resource/comparator hashes match before and after each run.
These diagnostics belong to the later instrumented generation, not the preceding
13M-response comparative source generation.

| Scope | Median ms | Range ms |
|---|---:|---:|
| Runtime admission, inclusive | 1874.445167 | 1863.548750–1876.256583 |
| Body materialization | 0.007007 | 0.006879–0.007279 |
| Root preparation | 2.129224 | 2.110455–2.170499 |
| Compiler-owner creation | 10.203500 | 9.958042–10.260959 |
| LLVM IR construction | 15.294458 | 15.097042–15.330167 |
| Module verification | 11.471750 | 11.363292–11.536833 |
| Target setup | 0.037375 | 0.033584–0.039042 |
| Machine-object generation | 1820.065334 | 1809.564250–1822.442916 |
| Object loading and entry lookup | 1.826958 | 1.826791–1.855791 |
| Object catalog unassigned residual | 13.005459 | 12.855125–13.081625 |

The per-run median share of machine-object generation in admission is 97.1031%.
This identifies the dominant measured startup stage. It does not isolate an LLVM
internal pass or establish the cause of retained RSS. The generation scope covers
SimpleCompiler construction/destruction and synchronous backend work. Parent
catalog time includes child record formatting/I/O; residuals include untimed
setup/teardown and observer work. Do not add nested scopes or publish these runs
as comparative performance scores.

### Selected next experiment: fast complete object generation

The current catalog uses `CodeGenOptLevel::Default`, while the existing fast
continuation compiler uses `None`. Compare `None` for the same full registered
catalog through the ordinary AOT product. Keep LLVM IR, semantic validation,
entry order, root layouts, named actions, publication and failure rules unchanged.
This is a general compiler-policy experiment, not a selected-function shortcut or
lazy JIT fallback. Capture the exact codegen policy in generation evidence.

The experiment is justified by measured machine-generation dominance and V8's
separation of fast baseline compilation from later optimization. It does not
predict a speedup: compare phase distributions, ordinary cold startup, object size,
end RSS, sustained throughput, p95 and CPU on equivalent workloads. Correctness
must pass before accepting any performance result. If LLVM fast generation still
exceeds the startup budget, evaluate a direct baseline emitter and its canonical
frame/action contract; another round of semantic-loader tuning would target a
small measured fraction of this AOT problem.

[Applied collector, full diagnostic evidence and limitations](../plan/evidence/cpp-aot-cost-attribution-2026-10-03/README.md) (unavailable).

### Fast complete-catalog implementation checkpoint

The selected experiment is now applied in `NativeContinuationCompiler::compile_object_catalog`:
only its target machine policy changes from `CodeGenOptLevel::Default` to `None`.
The checked module, registered function set, root layout, continuation ABI, entry
ordering, ordinary source path and publication/failure rules are unchanged. No
lazy compilation, interpreter fallback or prepared artifact is introduced. The
existing `cpp-whole-program-aot` build flag selects this policy in the new source
generation; other four policy implementations and Rust/Cargo are unchanged.

C++ review approves the delta. Debug build/tests and ReleaseFast qualification
passed in the fresh stage. Potential runtime/code-size regression must be
measured alongside startup. No speedup is claimed before fresh acquisition.
Before/candidate snapshots and the 7,390-source manifest are retained under
`zig-out/performance/cpp-aot-fast-object-2026-10-03`.

### Fast-generation diagnostic result

The new AOT Debug suite passes 60/60; ReleaseFast and three route gates pass.
Three validated ordinary-source diagnostics retain exactly the same 455 functions,
47,685 LLVM blocks and 266,704 LLVM instructions. Machine-object generation is
204.700–431.637 ms, median 257.117 ms; admission median 327.474 ms. Object size
increases to 1,637,040 bytes, compared with the preceding Default-policy 1,017,800.
The earlier Default diagnostic median machine generation was 1,820.065 ms.
These separate instrumented cohorts are mechanism evidence, not a randomized
causal control or new Node acceptance. First-valid diagnostic observations remain
301.940–533.841 ms; cold startup is still an open gate.

All five Debug suites pass on the new source (60/58/60/60/60). Five ReleaseFast
builds, frontend qualification, 15 route checks and 155 ordinary-source gates
pass. Equivalent uninstrumented read/write acquisition and final audit are
complete: 13M valid responses, 200 normal exits, 560/600 individual and 56/60
central/interval gates pass. All failures concern complete-AOT startup. The new driver binds the
recorded absolute Node executable and the Node control uses process.execPath.
No predecessor live-process sample is used as evidence for this new cohort.

The compiler-policy definition is provided by
[LLVM CodeGen.h](https://github.com/llvm/llvm-project/blob/release/22.x/llvm/include/llvm/Support/CodeGen.h).
This is still LLVM object generation, not V8's direct bytecode-to-machine-code
compiler. If its remaining cold cost fails the gate, compare a direct baseline
emitter with the existing canonical frame/action contract or separately qualified
native artifact loading; do not remove static checks or omit catalog entries.

[Fast object experiment, snapshots and diagnostics](../plan/evidence/cpp-aot-fast-object-2026-10-03/README.md) (unavailable).


### Next design: direct baseline object emission

Status: selected next experiment, not implemented or benchmarked. The completed
comparison and final audit confirm that complete-catalog cold generation still
fails both startup gates in every AOT pair. Read first-valid is 4.9751x Node and
mutation first-valid is 4.6492x. All sustained and endpoint RSS gates pass. See
[the complete fresh results](vj-cpp-aot-fast-object-five-policy-results-2026-10-03.md).

The owning replacement boundary would be checked continuation CFG to a complete
relocatable native catalog. A baseline emitter would traverse checked operations
and emit fixed target instruction sequences, labels and relocations directly,
without constructing LLVM IR or running LLVM instruction selection and register
allocation. LLVM MC/object support and ORC object loading are candidates for
encoding and linking; their suitability and cost are not established. The
optimizing tier is a separate owner and need not use this baseline algorithm.
V8 [Sparkplug](https://v8.dev/blog/sparkplug) demonstrates direct baseline emission,
compatible frames and shared builtins; VJ must implement its own checked CFG,
continuation and resource semantics rather than copy JavaScript behavior.

Before implementation, specify these contracts:

- The compilation session owns the fully checked program. Function identities,
  types, edges and liveness are resolved once before emitter admission. Every
  registered function receives native code before effects in this complete-AOT
  policy; an omitted function or hidden interpreter fallback is a failure.
- The first comparison keeps canonical frame slots, initialization bits, shared
  local cells, cursor state, roots and common-owner actions equivalent. Phi inputs
  are read before any destination is written. Integer wrapping, signed comparisons,
  error returns, host failures, async suspension and resumption retain their
  checked behavior. Those contracts can be redesigned later if measured costs
  justify it; compatibility alone is not evidence to preserve an abstraction.
- Code and relocation buffers belong to one unpublished catalog owner. Publication
  is atomic only after every entry and relocation validates. Failure releases the
  whole unpublished catalog. Runtime entries cannot outlive executable storage;
  reclamation requires the runtime owner's safepoint and no active continuations.
- Executable memory uses the platform's write/execute transition, instruction-cache
  synchronization and applicable signing rules. Target calling conventions, stack
  alignment, callee-saved registers and unwind/source maps need explicit contracts.
  ARM64 host success cannot establish x86-64 or Windows parity.
- Process-local string handles, frame addresses and runtime pointers cannot be
  serialized as reusable native constants. Native artifact identity, relocation
  and validation are a separate product contract; artifact reuse cannot replace
  the cold-source acceptance case.

Compare the new emitter with the current baseline catalog using the same complete
registered program, ordinary command, response contracts and runtime owner. Record
checked-operation count, emitted instructions/bytes, compile time, publication
cost, retained memory, and both startup and sustained metrics. Existing LLVM block
counts establish generated size, not a causal attribution to any particular
cursor or safety check. Removing validation requires proof of a stronger owning
invariant, not merely a smaller output count.

Acceptance requires differential execution of all supported operations and failure
boundaries, complete static rejection before effects, lifecycle/root correctness,
and fresh equivalent cold read/write measurements. Derive a compilation budget
from the observed Node startup distribution and other VJ startup phases; do not
promise a fixed emitter time before measurement. A faster compiler that worsens
sustained metrics beyond their independent gates does not pass. Retire the replaced
baseline LLVM-IR catalog path after the new owner passes these gates; do not keep
it as a permanent selector or benchmark-only alternative.


### Direct text-assembly experiment: observed regression

The direct baseline implementation now emits ARM64/SysV x86-64 instruction
templates to text assembly and uses LLVM MC to build the complete object. The
ordinary AOT catalog path no longer constructs LLVM IR. macOS ARM64 Debug 60/60,
ReleaseFast and three route gates pass; other target execution, Windows and
arm64e remain incomplete. This is not qualified platform parity.

Three ordinary diagnostics validate 3,000 responses and normal exits. The complete
455-function catalog contains 3,614 checked blocks and 19,469 checked instructions,
yet emits 9,608,042 assembly bytes and a 2,243,312-byte object. Text emission median
is 16.840 ms; the combined parser/encoder/layout/writer interval is 836.203 ms.
The LLVM-None predecessor diagnostic median was 257.117 ms. First-valid diagnostic
observations are 908.879–924.305 ms. This experiment regresses; no performance gain
or predecessor acceptance applies. Parsing and final object writing are not yet
separately attributed.

Next remove the text assembly intermediary and emit structured MC instructions
directly, measuring emission and final object writing separately. The checked
program and complete publication contract remain the owning boundary. Native
instruction size, pointer access/register ownership, independent arithmetic/phi/
callback oracles and target ABI coverage require validation before new scoring.
[Failed candidate source, commands, diagnostics and checks](../plan/evidence/cpp-direct-baseline-object-2026-10-03/README.md) (unavailable).

## Structured MC replacement checkpoint

The text experiment above is retired from production. The whole-program catalog
now submits typed `MCInst` records to LLVM's object streamer directly. It does not
construct LLVM IR or parse assembly text. This adopts the narrow fast-baseline
principle described by [V8 Sparkplug](https://v8.dev/blog/sparkplug): generate code
from an already checked execution representation and reuse canonical frames and
shared operation owners. VJ's all-entry startup admission is its own policy; this
change does not imply equivalence to V8 tiering or compilation semantics.

The native emitter owns target instruction selection, ABI frames, branch dispatch,
phi staging and callback preservation. LLVM MC owns encoding, relocation and
object finalization; ORC owns executable allocation, relocation loading and symbol
lookup. Every catalog symbol must resolve before publication. Failure keeps the
private transaction unpublished. No interpreter or runtime-JIT fallback is added.

Three macOS ARM64 ordinary-source diagnostics retain 455 functions, 3,614 checked
blocks and 19,469 checked instructions. Emission/loading median is 45.591 ms
(range 44.986–47.035); native emission/encoding median is 35.966 ms, final layout/write
3.516 ms and symbol loading/lookup 4.694 ms. MC setup and metadata maps contribute
to the inclusive residual, alongside copying, teardown and observation. First valid
response is 100.683–101.661 ms. All 3,000 responses pass body/header checks and all
children exit normally. There are 542,885 native instructions and 2,243,312 object
bytes; LLVM instruction and assembly-text counts are zero.

This cohort is instrumented diagnostic evidence, not formal Node acceptance or
randomized old/new causal evidence. Reviewed Debug 60/60, ReleaseFast and three
routes pass on this generation. The following test-only generation strengthens
independent arithmetic expectations and must pass fresh five-policy qualification
before new formal results. SysV x86-64 and ELF are implemented but execution parity
is unverified. Windows/COFF, arm64e and ILP32 are explicitly rejected. Independent
unwind qualification, full semantic parity and source-free artifacts remain open.

[Archived commands, source identities and diagnostics](../plan/evidence/cpp-direct-mc-object-2026-10-03/README.md) (unavailable).

### Frontend attribution in the retained MC diagnostic cohort

The three retained MC startup traces have medians of 16.751 ms for complete
`semantic.analysis`, 4.823 ms for checked-program lowering, and 2.082 ms for the
function-body lowering child scope. Source-interface preparation (16.223 ms)
is nested under semantic analysis and must not be added to it. Checked graph
admission takes 0.018 ms. Scheduler setup (58.189 ms) includes the AOT catalog
admission profiled above. Listener readiness is an elapsed event (86.656 ms
median), distinct from harness-observed first valid response.

These values supersede the older 44 ms semantic/75 ms generic-IR diagnosis for
this source generation only. Ordinary C++ product execution returns from the
checked-source path before the legacy IR builder. The catalog itself additionally
bypasses LLVM IR via structured MC. This evidence moves the current AOT startup
investigation to native emission/admission; it does not establish a request-path
cause or claim causality across non-randomized historical cohorts.
