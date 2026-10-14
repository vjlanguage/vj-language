# VJ Lazy Bytecode Architecture

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Initial source-entry implementation landed; production default remains gated
**Date:** 2026-09-12  
**Reference:** Node.js v26.8.2 / V8 14.6.202.34

## Objective

Reduce cold source-entry startup by separating function discovery and entry
execution from compilation of function bodies that have not yet been called.
This is the VJ analogue of V8's lazy compilation boundary. It is not a
permission to execute incomplete bytecode or to bypass declaration and
signature validation.

The default source run preserves the complete validation order. The opt-in
lazy source run uses a narrower body-validation boundary:

```text
default: parse -> semantic validation -> function metadata -> entry bytecode -> VM

lazy:    parse -> declaration/signature validation -> function metadata
                                      -> entry bytecode -> VM
                                                        |
                                      first call -> body validation -> body bytecode
```

An already validated prepared or linked image remains the fastest path. Lazy
bytecode is the fallback for a source run that has no reusable image.

## Current implementation slice

When `VJ_RUN_LAZY_BYTECODE=1` is enabled for a source run, non-entry function
bodies now remain as IR declarations with published signatures and source
metadata. The semantic analyzer validates declarations and callable signatures
up front, while function-body type resolution and validation are deferred. The
VM lazy-bytecode provider retains the owner `IRBuilder`, rebuilds and validates
the requested body on its first call, and then publishes the resulting bytecode
into the stable function-table slot. `main` and `__vj_init` remain eager.

This means a body error in lazy source mode is reported when that body is first
materialized, rather than during process startup. Prepared images, native AOT,
and the default non-lazy source path retain eager body validation.

The implementation is intentionally opt-in while cross-module methods,
closures, aggregate linking, and startup-image serialization complete their
separate acceptance work. It is a real deferred-body path, but it does not yet
remove semantic analysis or all dependency hydration from cold source startup.

## Existing constraints

`BCModule` currently owns one function table, one constant pool, one code
section, metadata, and optional retained IR. `BCFuncDef::code_offset` points
into the module code section. Direct calls use a stable function-table index,
while closures are materialized from that index. The following invariants must
remain true:

1. function indices never change after the module is published to the VM;
2. a materialized function has a valid definition before entering a frame;
3. bytecode operands refer to constants in the same module;
4. jump and exception offsets are local to the emitted function body;
5. a serialized module contains complete executable bodies only;
6. lazy compilation runs on the VM owner thread and is not concurrent with
   mutation of the module code section;
7. an in-flight lazy compile cannot publish after module teardown or identity
   replacement.

## Representation

Add an explicit process-local function state instead of overloading a zero
code size:

- `BC_FUNC_BODY_READY`: `code_offset` and `code_size` identify executable
  bytecode;
- `BC_FUNC_BODY_LAZY`: the function has metadata and retained compiler state,
  but no executable body;
- `BC_FUNC_BODY_FAILED`: compilation was attempted and failed; the VM reports
  the owning compiler error and does not retry indefinitely.

The state is process-local and must not be serialized as executable artifact
metadata. A lazy source module must fail closed if a caller requests artifact
publication before all required bodies are materialized.

`BCModule` receives a process-local lazy compiler provider and an immutable
module identity. The provider receives the module and function index, verifies
that the module identity still matches, emits exactly that function into the
module-owned code/constant/debug tables, and changes the function state to
`READY` only after all offsets and tables are consistent.

## Compilation transaction

Lazy emission is a transaction:

1. acquire the VM owner-thread lazy-compile guard;
2. recheck module identity and function state;
3. build the function from retained IR using a fresh emitter context;
4. stage new constants, code, jump patches, exception metadata, and debug
   records in temporary storage;
5. remap staged constant indices into the module constant pool;
6. append staged code and adjust the function's absolute offset;
7. publish the complete `BCFuncDef` with release ordering;
8. release the guard and resume the call.

If any step fails, discard the staged transaction and mark the function failed.
The existing executable code and other functions must remain untouched.

## Entry policy

The first implementation is source-only and conservative:

- always emit the entry function and required top-level initialization bodies;
- keep exported functions, initializer functions, and functions referenced by
  startup metadata eager until reachability is proven safe;
- mark only non-entry, non-initializer function bodies lazy;
- retain the owner IR and compiler context for the lifetime of the VM;
- disable lazy mode for serialized output, native AOT, watch replacement, and
  any module lacking an authenticated source/compiler identity;
- do not classify functions by framework or function name.

The first request may compile a route handler synchronously if it was not
called during startup. Later work may add background compilation, but only
after owner-thread publication and request-latency behavior are measured.

## Runtime call boundary

Before `enter_closure_frame`, direct function entry, tail-call entry, or native
tier promotion, the VM calls `ensure_bytecode_body(module, function_index)`.
The check is cheap for `READY` functions and must not materialize public
`Request`/`Response` objects. It must preserve ordinary arity, exception,
async-suspension, cancellation, and deoptimization behavior.

Lazy compilation is forbidden while the VM is suspended, inside a native
callback that does not own the VM, or while another lazy transaction is active.
Those cases return a checked compiler/runtime error rather than recursively
mutating the module.

## Verification gates

The implementation is not accepted until all of the following pass:

1. a source fixture with an uncalled function shows no body emission for that
   function before the first call;
2. the first direct call compiles and executes it correctly;
3. the first closure call compiles and executes captures correctly;
4. recursive and mutually recursive calls preserve stable function indices;
5. try/catch/finally, async/await, cancellation, and deoptimization retain
   correct frame and exception state;
6. VM and native source lanes produce identical results;
7. a lazy module cannot be serialized as a complete artifact;
8. source, compiler identity, runtime ABI, and module graph invalidation still
   reject stale state;
9. real VJBlog startup-to-listener and first-request latency are measured
   separately from steady-state throughput;
10. the full VM suite and the clean-process startup-image gate remain green.

## V8 mapping

This design uses V8's separation of function metadata, initial interpreter or
baseline execution, lazy function compilation, and later optimized-code
publication. It does not copy V8's internal object layout or assume that a VJ
bytecode module can be mutated from compiler workers. The owner-thread
transaction is required by VJ's current module and GC ownership model.

Primary references:

- https://github.com/v8/v8/blob/14.6.202/src/interpreter/interpreter.cc
- https://github.com/v8/v8/blob/14.6.202/src/baseline/baseline-batch-compiler.cc
- https://github.com/v8/v8/blob/14.6.202/src/compiler-dispatcher/optimizing-compile-dispatcher.cc
- https://github.com/v8/v8/blob/14.6.202/src/snapshot/snapshot.cc
