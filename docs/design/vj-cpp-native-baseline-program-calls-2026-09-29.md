# C++ Native Baseline Program Calls

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-29
Status: The C++ program compiler and C ABI owner support the scalar slice,
statically resolved direct calls, and synchronous scalar host calls. JIT and
AOT host-call paths pass focused C++ tests. Product CLI integration and
performance are not established by this implementation.

## Problem

The C++ A backend compiles one typed CFG function per `LLJIT` owner. Its Rust
caller selects only a scalar entry, and the single-function path cannot execute
program-level direct calls. This prevents the native baseline from executing
ordinary applications whose checked entry calls another VJ function. The
recent Int/Bool local-slot lowering does not remove that boundary.

The work stays in C++ for this stage. A separate C ABI program owner will accept
the checked scalar CFG function table, compile it, and execute the selected
entry. The existing single-function API remains a one-function convenience
entry over the same implementation. No Rust source change is part of this
increment.

## Design decision

Compile one checked program into one LLVM module owned by one `LLJIT`. Declare
all function bodies before lowering any body so direct recursion and
cross-function references resolve as ordinary LLVM calls. Keep each body in a
typed native calling convention: a hidden depth value, statically typed scalar
parameters, and a compact `{status, payload}` result. A direct call passes
its scalar SSA operands to the target body using those native types. It does not
construct `VjValue` arrays, look up a function at runtime, or return to an
interpreter.

Only the exported entry wrapper reads or writes the public `VjValue` ABI. It
validates argument count, tags, auxiliary fields, and Bool payloads, decodes
arguments once, invokes the typed entry body, and encodes the result. The
program owner keeps the `LLJIT`, module, function table, and entry wrapper alive
through every invocation.

Each typed body enforces the existing 512-frame language execution limit using
the invocation's call depth. The caller passes depth plus one to a child, and a
body returns failure before executing when the depth reaches the limit. A failed
child result propagates unchanged to the caller. This avoids mutable shared
counter cleanup paths while preserving a bound on active language calls.

## Accepted first slice

- Synchronous, named, statically resolved direct calls.
- Int and Bool parameters, locals, and results.
- Branches, loops, phi nodes, and recursive call graphs.
- A checked program entry with no arguments or captures at the ordinary CLI
  boundary; the C ABI program API may accept scalar entry arguments for tests.
- Synchronous scalar host calls through an explicit per-execution C ABI
  context. The generated call passes checked host identity, source location,
  arena IDs, caller-provided roots, and tagged scalar arguments. The context
  carries an ABI version and structure size. The result tag and auxiliary field
  are validated before the typed value is installed.
- Explicit compilation failure for globals/module initializers, closures,
  aggregate values, and async suspension.

Unsupported features fail before the program handle is published. The C++ A
owner does not delegate unsupported functions to B or another runtime.

## Invariants and failure behavior

- Function indices are unique and every `FunctionId`/`CallDirect` edge targets a
  function in the same compiled program.
- The caller's argument count and each native scalar type match the target's
  checked parameter signature; result type matches the checked call result.
- All function symbols and signatures are declared before any function body is
  emitted, so self recursion and mutual recursion use the same direct-call path.
- The C++ program owner outlives every generated call; destroying it invalidates
  its entry handle and releases the complete JIT module as one ownership unit.
- Runtime ABI validation applies at the external entry. Direct VJ calls do not
  round-trip through boxed values or external function dispatch.
- Host callbacks execute synchronously on the caller thread. The callback
  context and root snapshot must outlive the native invocation; a non-OK
  callback status propagates to the entry, and malformed result tags fail.
- Depth accounting is balanced on success, child failure, invalid entry
  arguments, and recursion-limit rejection.
- Invalid CFG identities, duplicate function indices, unresolved calls, or
  mismatched signatures are compile errors. No panic or C++ exception crosses
  the C ABI.

## Mature implementation evidence

LLVM ORC models JIT code using linker-like symbol resolution. `LLJIT` eagerly
materializes code when symbols are looked up; placing mutually referring code
in one JITDylib lets ORC resolve its internal references as one program unit.
This is a better fit for the current synchronous A baseline than one isolated
`LLJIT` per function or a runtime dispatch trampoline. See the [LLVM ORCv2
design](https://llvm.org/docs/ORCv2.html).

Go's compiler preserves typed SSA operations through machine-dependent
lowering, while Go's internal ABI specifies a register-oriented calling
convention for compiled functions. The transferable mechanism is to carry the
checked scalar signature into native calls instead of rebuilding a boxed
runtime call frame at each boundary. VJ keeps a small explicit status result
because its native entry ABI must report invalid arguments and recursion-limit
errors. See the [Go compiler pipeline](https://go.dev/src/cmd/compile/README),
[SSA lowering](https://go.dev/src/cmd/compile/internal/ssa/lower.go), and
[internal ABI](https://go.dev/src/cmd/compile/abi-internal).

## Implementation order

1. Add a C++ program model and whole-program signature/target validator.
2. Predeclare typed LLVM function bodies, then lower CFG bodies and direct calls
   into one module.
3. Add the public-value entry wrapper and shared recursion-depth accounting.
4. Expose a C ABI program owner and retain the single-function API by delegating
   to a one-function program.
5. Test argument/result ABI validation, nested calls, self recursion, mutual
   recursion, local mutation across calls, and the 512-frame boundary.
6. Add product bridge support only after the C++ program ABI and C++ suite are
   stable; that bridge is intentionally deferred under the current C++-first
   constraint. Until then, keep the standalone C++ API distinct from ordinary
   CLI coverage and performance Unknown.

## Acceptance boundary

The C++ program compiler now passes focused in-process and C ABI tests for
typed cross-function calls, self and mutual recursion, the depth limit,
arithmetic, CFG branches, local slots, and malformed entry pointers. A C ABI
test also validates nested host-call dispatch, metadata/root forwarding,
callback failure propagation, and result-tag rejection. The AOT object fixture
executes a callback through the emitted object. Invalid context versions and
truncated context sizes fail before callback invocation. Ordinary CLI call
execution is not yet verified. This does not claim VJBlog coverage: general
host values, module state, and async remain separate product blockers.
Performance remains Unknown until this backend runs the same validated,
ordinary application workload as Node.js and records cold-source startup, first
business response, sustained CPU per valid response, throughput, p95, memory,
variance, and the exact C++ build selection.
