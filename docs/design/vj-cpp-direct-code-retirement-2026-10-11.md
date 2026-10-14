# C++ Direct-Code Owner Retirement Contract

## Status

This document defines the next replacement boundary for the maintained C++
product. It is a migration contract, not a performance result. No benchmark
may use this boundary until its product gates pass.

## Current source fact

The ordinary guarded product enters `ComponentProductSession` and uses
`ComponentJobRuntime`, `ComponentJobScheduler`, `ComponentJobFrames`, and the
optional `ComponentBaselineCode` catalog. The following files are absent from
`build/runtime.zig` and must not become product dependencies:

- `ProgramInstance` and `program_instance.cpp`;
- `typed_slot_interpreter.cpp`;
- `native_root_dispatch.cpp`;
- the tiered and trace execution owners; and
- the historical strategy selector family.

Those files are still referenced by the separate Cargo execution package and
by historical C++ tests. That is a separate owner boundary, not evidence that
the ordinary product still uses them. Deleting them before the Cargo owner has
an independent replacement would break an active boundary without advancing
the maintained product.

## Replacement design

The component runtime must have one code owner for an admitted program:

```text
CheckedComponentProgram
  -> ComponentBaselineCode (optional machine-code catalog)
  -> ComponentJobFrames (stable frame and cursor storage)
  -> ComponentJobScheduler (submission, suspension, cancellation)
  -> ComponentJobPump (host-effect completion)
```

`ComponentJobFrames` owns execution state and borrows immutable code by an
authenticated program identity. A machine-code entry may borrow frame words
only during its synchronous call. It may not create a `ProgramInstance`, copy
the global store into a second activation, or publish a second root array.
Suspension returns a typed scheduler boundary and retains the frame in the job
slot; it never retains a native stack pointer.

The direct-code allocator remains an implementation detail of
`ComponentBaselineCode`. It owns executable bytes, relocation metadata, and
the destruction order of generated code. It does not own language values,
globals, tasks, or collection roots. The maintained CMake graph links only
this memory owner and the component baseline owner; historical continuation
compilation is not built into the product archive.

The admitted CFG data protocol is now maintained separately in
`component_scalar_cfg_abi.h`. It contains only scalar tags, opcodes,
terminators, and immutable CFG/table views. The legacy
`cpp_scalar_cfg_abi.h` retains native-context and compiler entry points for its
separate Cargo owner, but component and checked headers must not include it.
This prevents a backend API from becoming a hidden dependency of the product
execution model.

The scheduler's execution storage follows the same bounded-lazy-growth rule as
the task store. The product still enforces a hard execution-slot limit, but it
does not materialize that limit during startup. A slot is created when the
first job needs it, released slots are reused, and admission fails at the
configured limit. This is the required ownership model for a long-running
service: capacity is a safety bound, not an eager allocation request.

## Invariants

1. One `CheckedComponentProgram` identity is shared by every admitted job.
2. A job has exactly one frame owner and one scheduler slot generation.
3. Managed values are rooted through the job root source and module state;
   generated code cannot register an independent root owner.
4. A native entry either completes synchronously or returns a typed effect;
   it cannot call a legacy interpreter as a fallback.
5. Collection freezes scheduler, frames, module state, and heap together.
6. Failure releases executable borrows before the slot or program owner is
   retired.

## Migration order

1. Complete direct-code entry/return, aggregate, string, global, and host
   effect operations for `ComponentJobFrames`.
2. Add allocation-failure, forced-collection, nested-call, suspension, and
   cancellation gates at the component owner boundary.
3. Remove any remaining product-only declarations from
   `cpp_native_baseline.hpp` and the legacy native ABI surface.
4. Move the Cargo backend to an explicitly owned replacement or retire that
   package; do not silently share the old C++ owner.
5. Delete `ProgramInstance`, typed-slot, tiered, trace, and native-root files
   only after their owner-specific gates and build manifests are gone.

## Acceptance

The owner is eligible for ordinary product selection only when source and
checked-artifact entries pass the same language, host-effect, collection,
failure, cancellation, and shutdown matrix. Repository search must show no
ordinary product construction or include of the retired owners. Only after
that correctness gate may new cold-source, artifact-start, and steady-state
Node comparisons be acquired.

The current repository satisfies the first routing condition and the static
product-graph guard. It does not yet satisfy complete direct-code replacement
or legacy-owner retirement.

## Current diagnostic evidence

A single ordinary `vj run examples/demos/hello.vj` trace on the maintained
component artifact (11 October 2026, Apple Silicon debug build) was captured
after the lazy-slot change. It observed semantic analysis at 12.458 ms,
checked-program admission at 3.988 ms, component-session admission at
7.355 ms, and scheduler execution at 4.515 ms. The scheduler-construction
phase itself was 0.164 ms.

The previous implementation constructed 65,536 scheduler slots and populated
the free-slot index during every session construction because the configured
limit was treated as an initial vector size. That was an architectural startup
cost, not language work and not useful capacity. The new implementation keeps
the same limit and reuse semantics while growing storage only on demand. The
trace therefore verifies the suspected owner-level cause and the intended
design correction; it is still a diagnostic sample, not a benchmark and does
not establish Node.js parity.

The first lazy-growth implementation exposed a second ownership invariant:
child admission can append a slot while the parent slot is borrowed. Vector
reallocation invalidated that borrow and caused allocation-failure tests to
crash. Scheduler slots now use stable-address segmented storage, and the free
index is grown before a slot is published so cancellation and retirement stay
allocation-free. The focused scheduler suite and the complete guarded test
entry both pass after this correction.

The trace also confirms that the current product path uses direct checked CFG
lowering. The historical generic `cpp_checked_scalar_lowering.cpp` path is
absent from the product build. The next performance study must use the fixed
representative workloads only after the remaining language and standard-library
acceptance gates close.
