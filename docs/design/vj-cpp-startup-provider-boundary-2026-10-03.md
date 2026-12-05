# C++ Startup: Replacing the Compiler Provider Boundary

Status: component-linked provider candidate implemented; native macOS ReleaseFast
isolation probe passes. Five products and all 155 ordinary-source contracts are qualified. Equivalent
persisted-edit acquisition and independent verification passed: all 300 individual
metric gates and 90 reproduced confidence intervals. Current public-read verification also passes all 300 gates. Full
profile/platform acceptance remains open; no exact causal saving is established.
Rust and Cargo are outside this change.

## Current problem, not the historical pipeline

The ordinary C++ product now has one command image: `build/runtime.zig`
installs the compiler owner as `vj`. It lowers the fully checked source program
directly to checked CFG. The historical 75 ms generic-IR stage is not on this
path. Full static checking remains required before application effects.

The [archived constant-address application comparison](vj-cpp-constant-address-five-policy-results-2026-10-03.md)
reports first-valid-response medians of approximately 44–46 ms for four non-AOT
policies against approximately 61 ms for Node. Whole-program AOT is approximately
97 ms. These results belong to that archived generation. The subsequently
rebuilt database-timeline generation is qualified for source correctness and
diagnostic acquisition, but has no new formal performance score.

The [earlier owner attribution](vj-cpp-aot-owner-startup-attribution-2026-10-03.md)
observed median platform library loading of 10.106 ms and LLJIT construction of
0.120 ms. The later direct-MC address-selection diagnostics observed median
native emission of 29.259 ms. These are separate instrumented generations:
do not add their medians into a synthetic startup total or predict an exact
saving. Historical owner-loading spikes remain unexplained.

## Verified predecessor ownership and dependency boundaries

This audit describes the provider before the component-linked candidate below.
Its monolithic-library dependency is historical and no longer describes the new
products. Object-catalog publication and executable lifetime contracts still apply.

1. `NativeContinuationCompiler::compile_object_catalog` emits a catalog with
   `emit_continuation_object`, publishes it with `LLJIT::addObjectFile`, and
   looks up every entry. It does not construct LLVM IR for that catalog.
2. Its owner is nevertheless `LLJIT`, created through
   `JITTargetMachineBuilder::detectHost`. The same provider translation units
   retain scalar and program LLVM IR compilation and replacement APIs.
3. `build/runtime.zig` links that provider against the installed monolithic LLVM
   library. The predecessor `otool -L` audit confirms `libLLVM.dylib`; its authenticated file
   size is 126,559,728 bytes. File size is not mapped memory or loading time.
4. `CodegenModule::load` uses `RTLD_NOW | RTLD_LOCAL` on this platform and pins
   registry owners through process exit. Replacing library ownership must
   preserve those registration and executable-lifetime guarantees.
5. The local LLVM 18.1.8 configuration returns 57 library names for the queried
   LLJIT/native-codegen closure, and 23 for the queried object/JITLink/MC closure.
   The smaller query is a feasibility inventory, not a complete VJ link graph.

[Commands, outputs, dependency identity and source hashes](../plan/evidence/cpp-startup-provider-boundary-audit-2026-10-03/audit.json) (unavailable)
are retained. No application workload or timing was collected in this audit.

## Mature mechanisms and applicability

[V8 Sparkplug](https://v8.dev/blog/sparkplug) motivates direct baseline code
generation with shared runtime operations. VJ already applies that mechanism
to its complete checked catalog; another intermediate executable language
would reintroduce work that this path removed.

[LLVM 18 ORC](https://releases.llvm.org/18.1.8/docs/ORCv2.html) exposes object
linking independently of higher-level IR compilation layers. This supports a
dedicated object publication owner. It does not establish that rebuilding the
ORC owner will produce a meaningful timing improvement: observed LLJIT
construction itself is small.

[LLVM component linking](https://llvm.org/docs/CMake.html) supports selecting
components instead of the monolithic shared library. VJ can compare a provider
containing its actual code-generation dependencies. Static linking may increase
provider size, relocation work or startup cost, and must be measured.

## Ordered design comparison

| Candidate | Work it changes | Evidence required before selection |
|---|---|---|
| Component-linked existing provider | Removes the external monolithic dependency while keeping current execution and publication | Actual resolved component closure, no accidental duplicate registry, ordinary application correctness and equivalent cold-source comparison |
| Dedicated checked-catalog object owner | Removes scalar/IR compiler obligations from the whole-program AOT provider and replaces the mixed owner | API consumer inventory, object publication/lifetime contracts, direct-MC target support, unwind and failure qualification, startup and runtime measurements |
| Deferred native materialization for ordinary execution | Moves emission out of startup while retaining full source checking | First use of every representative route and sustained costs, bounded lifetime and failure semantics; this must not be reported as whole-program AOT |

First compare component linking with an otherwise unchanged ordinary product.
This separates dependency loading from an execution architecture rewrite.
Then select the dedicated object owner only if the measured dependency and
ownership costs justify its implementation. Retire the replaced AOT owner
after qualification; do not retain competing production paths or add a runtime
fallback selector. The five existing build policies remain separate experiments.

## Replacement invariants

- One admitted checked catalog supplies every function identity, frame layout,
  continuation action, root obligation and executable capability decision.
- The native owner publishes the complete required catalog atomically. A
  failed emit, link, lookup or admission exposes no callable partial catalog.
- Published entries borrow their executable generation. Active callbacks and
  suspended tasks keep that generation alive until their final use.
- Host symbols, target registration and unwind resources have explicit owners.
  Hidden static LLVM registries must not be identified through an interposed
  symbol from another LLVM image. A registry has one initialization authority.
- Object publication owns executable allocation, W^X transitions, instruction
  cache synchronization, relocation and reclamation. No handwritten loader is
  selected without satisfying these obligations on each supported platform.
- The ordinary command, diagnostics, resource lookup, shutdown and failure
  behavior remain part of acceptance. Loader observation cannot move before the
  measured process launch or into another process.

## Acceptance and measurement

Use a fresh product generation and retained evidence directory. Record exact
source, binaries, compiler components, Node dependencies and installed resources.
Qualify complete static rejection and the existing ordinary-source contracts
before acquisition. Run serialized equivalent application comparisons with
diagnostics disabled, then separate diagnostic launches for owner attribution.

Report first valid response, all representative routes ready, load throughput,
p95, CPU per valid response and memory independently. Compare absolute values,
paired ratios and every retained round. Do not replace startup cost with worse
first-use latency, drop functions, change application durability or use a
prepared-only path. Cold-source and valid-artifact startup remain separate.

If linking does not improve ordinary startup, retain that negative result and
investigate native emission and the checked frontend rather than preserving
an unhelpful packaging change. Full goal acceptance, startup CPU, peak memory,
broader workloads and platform qualification remain open.

## Implemented component-provider candidate

The first static-link experiment built successfully, but exported 22,305 external
symbols, including LLVM registry functions. Zig's `export_symbol_names` is a
WebAssembly export mechanism, not a native export allowlist. That experiment is
rejected and its symbol inventory and binary identity are retained; it has no
performance score.

The current candidate uses one CMake provider recipe shared by ordinary product
packaging and focused backend tests. The recipe maps LLVM components explicitly
and uses a Mach-O export list, ELF version script, or explicit Windows exports.
The ordinary product delegates compilation and native linking to that owner.
It no longer compiles another provider recipe through Zig.

The first current macOS ReleaseFast provider probe finds exactly the two public
query functions and no monolithic LLVM dependency. Its file is 38,420,880 bytes;
this is file size, not a memory measurement or timing improvement. The ordinary
macOS build pins Apple Clang, libc++ ABI version 1 and Unix Makefiles. A read-only
review accepts this bounded candidate for qualification, not final adoption.
Cross-boundary application compilation, execution and lifetime checks remain
required because the runtime image is built with Zig's libc++ implementation.

Non-macOS ordinary products and sanitizer product profiles currently fail
configuration explicitly rather than silently using an unqualified C++ or
sanitizer ABI. This is an incomplete candidate limitation, not established
platform/profile parity. Debug and ReleaseSafe provider compilation use undefined
behavior traps; ReleaseSmall selects the corresponding size build profile.

[Current candidate build and qualification evidence](../plan/evidence/cpp-component-provider-five-policy-2026-10-03/session.json) (unavailable)
is separate from all previous scores. Both equivalent ordinary application
acquisitions followed source qualification with diagnostics disabled and passed
independent verification. Full adoption still requires platform/profile
qualification; a smaller library is not a performance acceptance criterion.

## Next emission question: target instruction identity

Source inspection finds that `Emitter::inst` looks up a string opcode and checks
its operand count for every emitted instruction. `r` similarly looks up register
names, while ARM64 `reg` constructs register strings. These operations are
inside native emission; their contribution is not independently measured.
They must not be declared the dominant startup cause from source appearance.

[V8 baseline ARM64 assembly](https://raw.githubusercontent.com/v8/v8/main/src/baseline/arm64/baseline-assembler-arm64-inl.h)
uses typed register and instruction methods.
[LLVM 18.1.8 ARM64 encoding](https://raw.githubusercontent.com/llvm/llvm-project/llvmorg-18.1.8/llvm/lib/Target/AArch64/MCTargetDesc/AArch64MCCodeEmitter.cpp)
dispatches numeric instruction identities. A corresponding VJ design could bind
a bounded required target-operation catalog once per emission owner, validate
operand contracts at that boundary, and use typed identities during emission.
Do not hard-code installed LLVM opcode numbers across versions or silently
substitute an unavailable instruction.

This is a candidate, not an implemented change or a forecasted saving. First
remeasure current provider loading, emission and publication independently. If
emission warrants the next investigation, quantify instruction binding, symbol
management, operand construction, streaming and encoding costs before choosing
a replacement. Preserve emitted code, frame/root/phi contracts, failure
atomicity and unwind metadata; qualify targets and repeat equivalent application
benchmarks after implementation. Startup cost changes do not imply request-path
CPU or throughput improvements.

## Current provider attribution: measured next boundary

Ten serialized instrumented ordinary-source AOT processes validate 10,000
read responses and normal exits after both formal cohorts completed. Exact
source/products/dependencies remain authenticated. Every admission includes
455 functions, 19,469 checked instructions, 444,228 emitted machine instructions
and a 1,848,960-byte object. No generic or LLVM IR instructions are generated.
These counts demonstrate scale, not that any specific instruction is redundant.

| Boundary | Median ms | Observed min–max ms |
|---|---:|---:|
| Provider library loading | 1.967 | 1.881–2.066 |
| LLJIT creation | 0.128 | 0.119–0.155 |
| Native instruction emission | 32.574 | 31.829–45.538 |
| Object finalization | 3.779 | 3.419–4.094 |
| Object loading and entry lookup | 5.886 | 4.186–6.929 |
| Root preparation | 2.238 | 2.192–2.462 |
| Inclusive catalog compilation | 44.463 | 42.317–57.284 |

Catalog compilation includes emission, object finalization, publication and
lookup. Parent and child scopes overlap; do not sum their medians or combine
them with formal startup timing. These are diagnostic costs, not new Node
comparison scores. The frozen harness marks its client-instrumentation flag
`performanceScoringEnabled=true` even when no Node comparison runs; the verifier
explicitly requires `compareNode=false` and `pairedSummary=null` and records
`comparativeScoreAdmitted=false`.

The current largest measured AOT preparation stage is native emission, not
provider loading or LLJIT creation. The old provider-loading median of 10.106 ms
belongs to another instrumented generation. Its difference from 1.967 ms here
is an observation, not a controlled causal estimate of the linking change.

Investigate two boundaries separately before the next implementation: target
operation binding inside the emitter, and the generated continuation/frame ABI.
The emitter currently saves nine incoming arguments, reloads state-array bases
from its stack frame and maintains explicit cursor/initialization state. Determine
which work is required by roots, failures, suspension and callbacks, and which is
repeated because of the interface. Compare a typed target-operation catalog and
a compact activation descriptor with mature baseline frame designs. No gain is
assigned yet; frame-layout changes require explicit liveness, root, ownership,
callback clobber, phi, failure and unwind contracts before replacing the old ABI.

This investigation addresses AOT startup and generated-code scale. It does not
explain the entire common request-path CPU gap, nor establish the cause of old
untraced p95 spikes. Those remain separate questions.
