# Component Exception Control Flow

## Status

This document defines the replacement design for language-level `throw`,
`try/catch/finally`, and `defer` in the component execution path. It is a
design contract, not an implementation or performance result.

## Current boundary

The checked component CFG currently represents `throw value` as a terminal
`FAILURE` terminator. `ComponentJobFrames` converts that terminator into a
rejected task and stops the current execution. A direct call has no admitted
exception continuation, so a failure in a callee cannot be caught by its
caller. `try`, `catch`, `finally`, and `defer` are therefore rejected by the
component producer instead of being lowered through a partial compatibility
path.

## Replacement model

The component CFG will make exceptional control flow explicit. A function's
admitted body will contain:

1. normal basic-block edges;
2. exceptional edges carrying one typed thrown value;
3. handler regions with an ordered matching rule;
4. cleanup edges owned by lexical scopes.

The scheduler and frame owner will treat an exceptional edge as a normal
control transfer with a different edge class. The edge transfers ownership of
the thrown value to the handler frame before any user code in the handler
runs. If no handler matches, the value is propagated to the caller. Only the
outermost unhandled failure is converted into task rejection.

## Design evidence from mature runtimes

The design follows three established constraints rather than copying a single
runtime:

- [LLVM exception handling](https://llvm.org/docs/ExceptionHandling.html)
  separates normal code from exception tables and searches handlers across
  activation frames. This supports a cold path for rare failures, but requires
  explicit per-function region metadata and a target ABI boundary.
- [Rust panic semantics](https://doc.rust-lang.org/stable/reference/panic.html)
  require cleanup while unwinding and distinguish recoverable unwinding from
  aborting foreign or unsafe boundaries. VJ therefore keeps cleanup ownership
  in the frame model and rejects opaque host exceptions at the host boundary.
- [Go's `defer`, `panic`, and `recover`](https://go.dev/ref/spec#Handling_panics)
  executes deferred work while a panic walks callers and permits recovery only
  at an explicit recovery point. VJ adopts the cleanup ordering and caller
  propagation rule, while keeping handler selection statically typed in the
  checked CFG.

The resulting design uses LLVM's table-driven cold path, Rust's cleanup and
foreign-boundary discipline, and Go's lexical cleanup ordering. The mechanism
is suitable for VJ because the component runtime already owns frames, roots,
task cancellation, and direct call continuations; no language-level exception
may bypass those owners.

## Invariants

- A thrown value has one canonical checked type identity and one admitted value
  representation.
- A handler can be entered only from an exceptional edge in its protected
  region; ordinary branches cannot jump into a handler.
- A catch variable is initialized before the first handler instruction and is
  immutable unless the language contract explicitly permits mutation.
- Handler selection is deterministic: clauses are checked in source order and
  the compiler rejects overlapping clauses whose order would be ambiguous.
- A `finally` body executes exactly once for normal completion, handled
  failure, unhandled failure, return, break, and continue from its protected
  scope.
- Cleanup execution is non-reentrant with respect to the same scope. A second
  failure during cleanup replaces the pending normal completion and carries the
  new failure outward.
- Frame collection sees pending thrown values, handler records, and cleanup
  continuations as roots until the transfer is completed.
- Cancellation and allocation failure use the same cleanup protocol as
  language failure; they must not bypass `finally` or `defer` ownership.

## Data-flow design

The checked program will carry an exception-region table separate from normal
block successors. Each region records its protected block set, ordered handler
clauses, optional `finally` entry, and cleanup continuation. A call site points
to the region active at that instruction. The callee returns either a normal
value or an exception record containing the thrown value and the next handler
search position.

The frame owner stores the pending completion in the frame record while it
executes cleanup. The pending completion is not placed in an untyped global
slot and is not encoded as a magic integer. The value is transferred through
the admitted frame layout so GC and cancellation can enumerate it.

## Lowering order

1. Add an ABI versioned exception-region table and explicit exceptional edge
   metadata. Keep the old terminal `FAILURE` representation only as the final
   unhandled outcome during migration.
2. Extend admission, dominance, liveness, frame transfer, interpreter, and
   baseline code generation to validate and preserve exceptional edges.
3. Implement same-function `throw` to `catch` lowering and verify typed value
   transfer.
4. Add direct-call propagation and caller handler selection.
5. Add `finally` and lexical `defer` cleanup lowering, including early return
   and loop control.
6. Remove the terminal-only producer fallback after representative product
   and failure-injection gates pass.

## Acceptance gates

The implementation is not accepted until all of the following pass through
ordinary `vj run`:

- a handled scalar throw;
- an unhandled throw that rejects the task exactly once;
- a callee throw caught by its caller;
- ordered typed catch clauses;
- `finally` on normal return, handled throw, unhandled throw, `break`, and
  `continue`;
- nested `defer` execution in LIFO order;
- cancellation and allocation failure during cleanup;
- GC root enumeration while a thrown value and cleanup continuation are live.

No Node.js performance comparison may use exception or cleanup workloads until
these semantic gates pass. A passing normal HTTP benchmark cannot establish
exception-path correctness or parity.
