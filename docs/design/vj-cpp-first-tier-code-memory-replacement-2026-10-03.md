# Direct first-tier code memory replacement

Status (2026-10-04): direct checked-continuation emission and code-memory
ownership are integrated into the ordinary C++ product on ARM64/macOS. The
superseded first-tier MC/object/ORC production owner has been removed. The
post-retirement generation passes 69 native tests, five product builds and 175
ordinary-source gates; its fresh five-policy application matrix and independent replay are complete.
An archived pre-retirement generation has completed equivalent comparisons and
causal startup controls. Results belong to their exact source/product generation.
Scope: C++ execution components only. Rust source and Cargo remain untouched.

## Problem and evidence

The predecessor first tier emitted directly from checked CFG, but its machine-code
owner still constructed LLVM MC instructions, creates Mach-O/ELF objects, admits them to
ORC and resolves entries through LLJIT. Removing general LLVM IR did not remove
this downstream pipeline. The AOT policy prepares the complete catalog before any
initializer or user activation; the ordinary native policy compiles checked bodies
through its bounded background owner. These are distinct admission policies.

[Twenty ordinary-source diagnostic processes](vj-cpp-aot-cpu-owner-results-2026-10-03.md)
locate approximately 25 ms of normal catalog preparation and a fresh exceptional
provider-loading interval. Neither duration is a promised saving. The older generic
IR trace is historical and must not drive current implementation choices.

## Mature mechanisms

- [V8 Sparkplug](https://v8.dev/blog/sparkplug) consumes already processed language
  facts, emits machine code without an optimization IR and shares interpreter frame
  conventions. VJ already follows the checked-facts and compatible-frame parts;
  the remaining object-generation chain is a different design choice.
- [V8 ARM64 assembler source](https://github.com/v8/v8/blob/main/src/codegen/arm64/assembler-arm64.cc)
  provides a concrete direct-encoding and branch-fixup reference. It is not a library
  boundary that VJ should extract from V8 without its surrounding contracts.
- [LuaJIT code-memory source](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_mcode.c)
  explicitly owns allocation, write/execution protection, cache synchronization and
  release. Those lifecycle obligations remain even when object loading disappears.
- [AsmJit](https://asmjit.com/) provides C++ assemblers for x86-64 and AArch64,
  labels/relocations and code-memory management, including Apple MAP_JIT support.
  Its assembler API is the dependency candidate. Its compiler/register allocator
  and experimental target-independent UJIT are unnecessary for the first experiment.

Sources were reviewed on 2026-10-03. Repository main/v2.1 links are mutable research
references; implementation must pin the dependency revision and record its license,
build options and source identity. Upstream capabilities do not establish VJ ABI,
unwind, profiler, operating-system or performance correctness.

## Selected experiment

Replace first-tier MC/object/ORC publication with a direct assembler and code-memory
owner. Preserve the checked program and its externally observable semantics. Retain
the existing instruction-selection behavior for the first comparison, so emitter
replacement can be distinguished from changing the continuation protocol.

AsmJit is preferred over hand-written encoders for this candidate because both
maintained architectures, relocation validation and protected memory already exist
in one small library. Hand-written instruction encoders would add an ISA correctness
and maintenance obligation. DynASM is another mature design reference but would
introduce a separate preprocessing/generation workflow. There is no measured VJ
result proving one library fastest; the decision minimizes unverified implementation
scope and still requires representative acceptance.

LLVM may remain the owner of the explicitly selected optimizing tiers. It must not
be loaded, initialized, or required by the direct first tier or whole-catalog direct
policy. Moving the same provider load earlier is not a successful replacement.

## Boundaries, invariants and data flow

1. One compilation job borrows an immutable checked function or catalog, layout
   identity and generation. No parser, semantic recheck or general optimization IR
   is introduced by this component.
2. The assembler produces code bytes, unresolved labels and entry offsets in private
   writable buffers. Internal branches, dispatch tables and external callback targets
   are validated before executable publication. Width/overflow/range errors fail the
   job; truncated addresses or partially valid catalogs cannot be published.
3. One `CodeAllocation` owner holds executable mappings, resolved entry offsets and
   unwind/source-map registrations. Entry addresses are derived from that allocation
   and offsets, not looked up through a process-wide symbol registry.
4. Publication is a transaction: complete encoding and relocation, register metadata,
   synchronize instruction caches, establish execution protection, then install all
   entries at the existing scheduler publication boundary. Any earlier failure rolls
   back bytes and registrations. No executing frame borrows writable code.
5. Every compiled entry retains the code owner through its program/function owner.
   Code remains valid until the final activation and compilation/publication borrower
   have ended. Shutdown joins compilation before releasing checked functions or code.

The checked activation ABI, preserved registers, phi parallel copies, suspension
spill locations, host-callback safepoints, initialized-value metadata, failure
locations and resumption semantics are explicit conformance inputs. The emitter
cannot remove writes solely because their static count is high. A later compact
continuation candidate must separately prove which boundary observes each field.

## Concurrency and resources

The existing bounded background first-tier admission remains one serialized compiler
owner. Its submitted/busy/unavailable/closed states and generation validation stay
observable. Whole-catalog admission remains serialized before user effects. Compiler
workers only manipulate private buffers; scheduler publication does not race with
an activation borrowing function entries.

Allocation, protection, relocation, metadata registration and publication failures
must remain visible. Background resource failure follows the selected interpreter
fallback policy; an explicitly requested whole-catalog compilation failure must not
silently run another backend. Every partially prepared allocation has one rollback
owner. Cancellation prevents publication and releases unpublished allocations after
the worker stops borrowing them.

## Platform and tooling obligations

Start implementation on ARM64/macOS, then qualify x86-64 and the supported operating
systems before replacing their product owners. Apple MAP_JIT, hardened runtime and
thread-local write protection require explicit qualification. Linux/Windows need
their own allocation/protection/cache synchronization evidence. Architecture or
operating-system gaps remain declared unsupported, never silently routed to LLVM.

Current CFI/unwind behavior must have an explicit replacement. A library's instruction
encoder does not automatically supply VJ unwind registration. Profilers, crash stack
walking, debugger/source mappings and code invalidation must identify the direct
allocation. A symbol-free publication design still needs source identity and address
ranges. Metadata must remain registered while code is callable. After all borrowers
finish, deregister metadata before freeing its code mapping. These are implementation
gates, not post-benchmark cleanup tasks.

## Migration and acceptance

1. Pin and inspect the assembler dependency, qualify target instruction encodings and
   label/range behavior, then implement allocation/publication/unwind rollback owners.
2. Replace the complete direct first-tier owner in an isolated candidate generation.
   Delete its superseded production MC/object/provider paths once gates pass. Do not
   add a permanent runtime selector, bridge, prepared image or benchmark-only lane.
3. Qualify all checked semantic operations, host reentry, phi transfers, closures,
   shared values, async suspension/failure, GC roots, shutdown, metadata and allocation
   failure. Run the applicable native and ordinary-source gates.
4. Freeze source, five products, dependency and acquisition identities. Run serialized
   uninstrumented alternating predecessor/candidate controls using the fixed ordinary
   cold-source read and write applications. Retain slow rounds. Measure first valid
   response, all-path readiness, throughput, p95, CPU per validated response and memory.
5. Acquire separate diagnostics to verify no first-tier LLVM provider admission or
   object generation remains. Correctness and useful application performance must
   both pass; faster isolated emission is insufficient.
6. Run fresh equivalent Node comparisons and update the scoreboard. Reject/revert a
   candidate whose claimed application benefit is unsupported or whose semantics,
   resources or lifecycle regress. Do not report a percentage of goal completion.

## Subsequent hypothesis

Cursor publication and resume dispatch form 43.163% of the current static emitted
instruction count. After the code-memory owner comparison, investigate a canonical
continuation-point identity and code-address/source-position map that publishes
observable state only at required host, suspension, failure and tier-transition
boundaries. This may reduce both generated-code work and request execution overhead,
but no CPU share or application benefit has been established for it. It must not be
combined with the first emitter replacement to conceal which change helped.

## Historical component checkpoint (2026-10-03)

The first replacement component is implemented in `direct_code_memory.hpp/.cpp`.
It accepts private AsmJit buffers and ordered function ranges, validates layout and
relocations, publishes callable addresses without an object loader or symbol
registry, and retains code and dynamic unwind metadata under one allocation owner.
Its destructor deregisters metadata before returning code memory. The dependency
is pinned at `0d7f01052f2d3f6d6b9bb6714ef32bd7b80177eb`; the source identity
manifest records every vendored file and the Zlib license scope.

The accepted component run is recorded in
`../plan/evidence/cpp-direct-code-memory-2026-10-03/accepted-component-commands.json`
and `accepted-component-junit.xml`. Configure, component build and the one native
test pass. The input manifest guards source identity before and after each command.
The earlier API, mapping-policy and malformed-layout fixture failures remain in
separate immutable drivers and logs. This checkpoint does not qualify the five
product policies or the application benchmark.

The test covers callable scalar entries, an ordered three-entry catalog, concurrent
execution during 100 allocation/publication cycles, retained lifetime after the
factory is destroyed, invalid range/CFI/unresolved-label rejection and reuse after
rejected admission. A callback unwinds through generated code to an independently
identified non-tail-called outer function. On Apple Silicon, a forked child faults
when writing executable code without entering the protected write scope.

Apple Silicon cannot use the dual-mapping policy that this component initially
requested: pinned AsmJit disables that mechanism there, causing allocation to fail.
The corrected owner uses its supported MAP_JIT/per-thread protection mechanism;
x86-64 uses dual mappings. Only macOS LP64, little-endian ARM64/x86-64 is admitted
by the factory, with arm64e excluded. Only ARM64/macOS was executed here. Linux
unwind registration and other platforms remain unqualified. The pinned library
forces text first; a deliberately corrupted section order is rejected by flattening,
not evidence that ordinary negative-order sections can displace text.

Remaining gates include allocation-failure rollback evidence, hardened-runtime
entitlement configurations, continuation ABI/phi/suspension correctness, profiler
registration, product build ownership and ordinary command integration. The next
implementation replaces the checked-continuation emitter and its provider API;
only then can the MC/object/ORC production path be removed and the equivalent
uninstrumented application comparison establish any startup or runtime benefit.

## Historical checked-continuation emitter checkpoint (2026-10-03)

`direct_continuation_emitter.hpp/.cpp` now emits a checked function catalog into
one AsmJit buffer and admits it through the direct code-memory owner. ARM64 and
x86-64 instruction selection are implemented in typed assembler operations;
there is no LLVM opcode/operand adapter, general LLVM IR, machine object or ORC
lookup in this component. The canonical activation ABI, explicit MOVZ/MOVK
selection, callback boundary publication, phi scratch copies, unsigned dispatch
bounds, scheduler actions and optional opcode census are retained for the first
causal comparison. This is not a new product backend selector.

The final executed component driver is
`../plan/evidence/cpp-direct-code-memory-2026-10-03/qualify_direct_continuation_local_callsite.py`.
Its three serialized configure/build/test commands succeed. JUnit records two
executed passing tests: `cpp-direct-code-memory` and `cpp-direct-continuation`.
The source identities include the predecessor generation, assembler dependency,
and all new emitter/test files; each command guards the same identities before
and after execution. The driver, terminal receipt and logs remain retained.

Executed coverage on ARM64/macOS includes ordered catalogs; synchronous return
and suspend actions; all named scheduler request kinds; shared-local request
emission versus ordinary local load/store; null, successful and failing host
callbacks; arithmetic with one ordinary operand pair; conditional control flow;
physical preserved-register sentinels; slot 5000 addressing; dense resume-table
holes; full-width invalid resume and predecessor keys; parallel phi swaps and
opcode census; and duplicate/null input rejection. Synthetic bodies establish
encoding/protocol behavior, not semantic admission or the implementation of the
services requested from the scheduler. x86-64 execution remains unqualified.

Review found and corrected an x86 CFI transition: after subtracting the frame,
RSP-based CFA must update immediately before switching to the initialized RBP.
The ARM64 callback-unwind diagnostic traversed generated code successfully, but
its initial caller oracle incorrectly equated unwind-region start with a C++
function address. [Mach-O compact unwind can fold adjacent entries](https://github.com/llvm/llvm-project/blob/main/lld/MachO/UnwindInfoSection.cpp).
The final test independently bounds the outer caller's actual callsite with
local assembly labels and requires the recovered caller PC in that range.
The intermediary public-label experiment and resume-fixture failures are retained;
none is hidden by discarding a round or silently changing a running driver.

The production `CompiledContinuationOwner` still uses its previous provider.
Next, make the direct allocation owner retain published catalog entries, preserve
profiler/source-map lifecycle and diagnostic attribution, remove continuation
operations from the LLVM provider, and wire the same selected product policies
through the build. Product integration, five-policy gates, broader continuation
semantics, allocation-failure rollback and equivalent application controls remain
required. There is no new startup, throughput or Node comparison result.

## Ordinary-product replacement checkpoint (2026-10-04)

`compiled_continuation.cpp` now owns direct catalog preparation and retained code
allocations. Both ordinary first-tier and whole-catalog compilation use checked
CFG without first-tier LLVM IR, machine objects, ORC or provider lookup. Existing
optimizing tiers and compiler tools retain their distinct LLVM provider; their
build dependencies have not been declared eliminated. Provider ABI version 5
removes the continuation operations. A shared CMake owner supplies the same direct
archives to the native component build and Zig-driven legacy product workflow.
Rust and Cargo remain untouched.

The retired source consists of `continuation_object_emitter.cpp/.hpp`,
`mc_target_bindings.hpp`, its obsolete metadata test and that test's CMake
registration. The final native suite therefore contains 69 tests, compared with
70 before retirement. No semantic gate was removed: all 175 ordinary-source
checks pass across five rebuilt policies. Deleted files and the complete prior
qualified products are retained in immutable archives under
`../plan/evidence/cpp-direct-continuation-owner-2026-10-03/`.

Ten alternating predecessor/candidate ordinary-source AOT application pairs in
the archived generation show first-valid-response medians of 82.005500 and
59.990604 ms. The median paired candidate/predecessor ratio is 0.722659, with
an observed range of 0.609264–0.799268. This is a causal application startup
comparison, not a throughput score or a result for subsequently rebuilt binaries.
Five accepted instrumented application processes locate median direct catalog
preparation at 5.698416 ms wall time, including 4.366042 ms native emission and
1.291375 ms code-memory admission. All 455 function bindings are checked against
live code ranges; lifecycle removal precedes owner closure. Those diagnostic
processes are excluded from comparative performance scores.

Rebuilt products differ in binary identity after retirement. A new guarded
13.1-million-response matrix and independent replay pass under `post-retirement-performance/`;
the earlier scores are not copied into it. Other platforms, hardened-runtime
configurations, full-product sanitizers, valid-artifact startup and CPU-heavy
application qualification remain open. The broader mainstream-language goal
remains active.

[Dated rebuilt-product report; acquisition unavailable](vj-cpp-direct-code-owner-five-policy-results-2026-10-04.md).
