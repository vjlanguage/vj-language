# Demand-loaded C++ trace code generation owner

## Decision and current scope

Implement one production owner for LLVM trace compilation, separate from trace
execution and the checked program. The selected `cpp-trace-jit` build flag stays
unchanged. No Rust input changes. This component is a first implementation of
the startup dependency-boundary experiment; native, tiered and AOT still have
their existing distinct compiler owners. All five strategies require comparative
validation before selecting a broader migration. Implementation and measured
results must be recorded separately; no benefit is assumed from the split.

Backend services and automation benefit if processes that execute checked code
without generating traces avoid loading LLVM. The narrow boundary gives agents
an explicit compiler input, native-code owner and failure surface. It belongs in
the implementation core, not a language feature or user package. Complexity is
one internal versioned API, one loader and one build artifact; no alternate
execution semantics, benchmark-specific selector or cache is added.

## Boundary and invariants

The runtime owns validated Function objects, trace paths, execution counters,
frames, value roots and scheduling. Compilation synchronously borrows a checked
Function and path, then retains no input pointer. The provider owns its LLVM
session and generated entries; it cannot execute host I/O or retain frames.
The executable contains no LLVM references for the trace strategy. LLVM is a
dependency of the installed trace-codegen provider only.

The internal query API has version/size fields and three operations: create,
compile and destroy. It is a same-build product ABI using a checked C++ Function
borrow, not a public cross-toolchain FFI. Producer and consumer use the same
compiler, standard-library ABI and headers. Only the query entry is exported as a project API. The current Zig-produced
macOS library also has twelve standard C++ allocation/deallocation exports and
two linker metadata definitions. These are toolchain symbols, not additional VJ
entry points. No claim of an otherwise
empty dynamic export table is made.
No mutable runtime owner or collector is replicated in the provider.

A compiler session retains shared ownership of the loaded module. Compilation
creates the session only on the first genuine trace compilation. Generated
entry pointers are valid only while that session is alive. Runtime execution is
synchronous and single-owner; no compiler worker or suspended invocation can
outlive the session. Session destruction destroys LLVM/code first and releases
the module last. A synchronized weak module cache shares concurrently live
sessions without pinning the backend forever or allowing unload during use.

Provider lookup is restricted to the product's executable-relative installed
library locations; no environment path override or system-library fallback is
introduced. Query/ABI/load/create/compile failures populate the existing trace
compilation error surface. The existing checked execution policy remains, and
acceptance must demonstrate actual native trace execution so missing codegen
cannot silently count as an equivalent implementation.

## Migration and validation

Move the existing LLVM trace emitter into the provider and remove LLVM includes,
LLJIT state and linkage from the execution owner. Preserve the emitter's guards,
phi/side-exit behavior and loop thresholds. Change the root guarded build and
CMake component build to install the same provider, with sanitizer and target
settings matching the consumer. Preserve the provider as a required shipped
artifact for the trace strategy, even if a particular application never loads it.

Before scoring: review ownership and loading, build a fresh ordinary product,
verify the executable dependency graph, exercise genuine trace compilation and
its error/lifetime behavior, and run applicable semantic/application gates.
Then freeze source/build/resource identities and compare all five flags with
Node through ordinary source startup and equivalent write workloads. Record all
rounds and outliers; a compile-only benchmark cannot establish startup benefit.
Normal startup stability and the previous delayed readiness samples remain open.
