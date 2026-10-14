# Native Global Access Through the Canonical Execution Owner

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: selected component design; product admission and
performance remain unverified.

## Boundary

Generated synchronous code must load and store the same `ProgramInstance`
used by checked execution. A compiled unit retains the canonical immutable
`ProgramStateLayout`; it never copies mutable initial values or executes module
initializers. The scheduler remains the initializer and lifetime owner.

The versioned native context borrows an instance and its authenticated layout.
The managed execute entry validates layout identity and both arenas before
entering generated code. A runtime-owned global access operation uses the
existing instance load/store implementation. Generated native frames preserve
these borrowed identities. Invalid slots, types, values, uninitialized reads,
foreign layouts and foreign arenas fail before subsequent instructions or host
effects. Store success is visible to later native and checked accesses.

Collecting host calls enumerate current managed globals at the safepoint, after
any native stores; a snapshot taken before native entry is insufficient.
Native globals containing function values require dynamic capture-root ownership
and canonical callable identities before their admission. This component rejects
function global accesses rather than assuming that a scalar function payload is
a complete closure. Tasks and asynchronous resumption are separate acceptance
boundaries. No product admission predicate changes before integration checks.

## Mature mechanisms and tradeoffs

[V8 Sparkplug](https://v8.dev/blog/sparkplug) keeps interpreter-compatible state
and calls shared builtins to avoid duplicating semantics in each compiler tier.
VJ adopts shared execution ownership and runtime operations; it does not infer
V8 performance from using LLVM or copy V8's dynamic type policy.
[Lua's VM](https://www.lua.org/source/5.4/lvm.c.html) reads and writes through
owned runtime values and maintains collection barriers around managed updates.
VJ uses its existing validated instance store and explicit safepoint root
publication. Its current collector has no concurrent write barrier contract.

A helper call has overhead; it removes opcode dispatch and operand decoding but
is not proof of faster requests. Direct slot access is a later choice only if
profiles justify it and layout/tag/root invariants remain enforced. No expected
speedup or fraction of the Node gap is estimated.

## Component and migration acceptance

Exercise actual generated global loads/stores, nested native calls, initialized
and uninitialized state, two isolated executions, type/slot/arena rejection,
foreign layout rejection, and managed collection after a new global store.
Verify that failure preserves result sentinels and suppresses later host calls.
Compiled unit/session publication must not share code across different layouts.
Process pointers cannot be serialized as portable artifact identity; detached
stateful objects require a validated artifact layout before admission.

Then carry the canonical layout through product subset compilation, cover each
backend's execution and collection boundary, and remove its global exclusion.
Rebuild the five flags and rerun ordinary application equivalence, lifecycle,
startup and sustained measurements before claiming a performance change.
The earlier generic IR bottleneck was removed in previous revisions; this
component targets remaining execution coverage, not that historical phase.

## Implemented boundary and verification scope

Native-baseline and AOT now retain the canonical layout through asynchronous
function-unit compilation and bind the shared instance at strategy dispatch.
Their supported synchronous global load/store instructions are admitted;
Function and Task global operations remain excluded. Tiered and trace global
admission remains unchanged pending their own shared-state integration. Compiled
units do not copy global initialization descriptors or run initializers.

Generated wrappers reject missing instance, layout and access pointers after
validating the context header. Managed execution authenticates exact layout and
both arenas before entering code. The emitted guard's placement was reviewed;
missing-instance tests exercise managed entry, not that LLVM branch directly.

The safepoint liveness owner now records StoreGlobal's source operand as a use,
not an SSA definition. Actual collection tests cover stores before collection,
stores after collection, and successor-block stores. Native/AOT strategy tests
also combine entry RootSource publication, a new native global store, and actual
collection. Source review approves the component. Five Debug backend/strategy
checks and native plus checked-runtime ASan/UBSan checks pass in the final
revision; ordinary workload performance is recorded separately after completion.

## LLVM dependency ownership correction

The first native sanitizer candidate failed during LLVM DebugCounter static
initialization before the tests entered main. The executable mixed uninstrumented
LLVM static archives with instrumented libc++ vector instantiations. The
[sanitizer project's explanation](https://github.com/google/sanitizers/wiki/AddressSanitizerContainerOverflow)
documents this mixed-annotation failure mechanism. Relinking the same object
files against the installed LLVM shared library passed without suppressions.

The installed LLVMConfig exports LLVM_LINK_LLVM_DYLIB=ON and all components in
that shared library. CMake now follows that distribution contract using LLVM's
own llvm_config USE_SHARED operation across the four LLVM strategies, with the
official component linkage when the distribution selects static linkage. This
is the normal dependency boundary, not a sanitizer-only selector. LLVM's
prebuilt internals are not instrumented; VJ runtime and component checks retain
ASan/UBSan. Zig ReleaseFast product linkage is unchanged by this CMake correction.

The initial missing-layout test failure, static-link sanitizer failure, and
terminated pre-guard build tree are retained as rejected evidence. None supplies
accepted performance scores. Source and binary identities are frozen before
final ordinary-product measurements. No Rust or Cargo changes are included.
