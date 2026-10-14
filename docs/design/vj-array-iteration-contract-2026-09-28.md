# Array Iteration Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Implemented for arrays in the Rust replacement checker, typed HIR, CFG,
and interpreter. The current body binding is a single activation slot;
distinct per-iteration binding identity is required when closure capture is
implemented, but is not observable while function literals are rejected.
Generic user-defined iterator protocols, maps, strings, and indexed iteration
remain unimplemented.

## Scope

This contract covers `for binding in expression { ... }` when the expression
has a statically known array type. It records the semantic and runtime boundary
for the first supported iterable kind; it does not select a permanent limit on
which types may be iterable.

## Semantics

1. Evaluate the iterable expression exactly once, before the first iteration.
2. Visit array elements in increasing index order. Empty arrays execute zero
   iterations.
3. Bind the current element to an immutable loop-local name for the body.
   The element type is the array's checked element type.
4. `continue` begins the next iteration; `break` exits the loop. The iterable
   and current index belong to this loop execution and do not leak into a later
   execution of the same loop statement.
5. Each iteration has a distinct lexical binding instance. A closure created
   during one iteration will capture that iteration's element, not a later
   iteration's value. This becomes observable when closure execution is
   implemented.
6. If the body suspends at `await`, resumption continues at that point with the
   same iterable, loop position, and live local values.
7. A non-array iterable is rejected by static checking. Runtime array shape
   checks remain as defense against an invalid host value.

Arrays are immutable values in the implemented language subset. Copying an
element into the binding follows the existing `RuntimeValue` semantics: scalar
values are copied and shared immutable aggregates retain their reference-counted
storage.

## Compiler and runtime ownership

The body checker resolves the iterable's `Array<T>` type, gives the loop
binding type `T`, treats it as initialized and immutable inside the body, and
restores definite-initialization facts after the loop because the array may be
empty. The typed HIR carries the resolved binding, checked iterable, and
element type.

CFG lowering evaluates the iterable once and emits a dedicated
`ForEachArray` terminator with body and exit edges. The interpreter owns the
current index in the activation frame, keyed by that loop header. The array
itself remains a normal typed SSA value, so existing liveness analysis retains
it across suspension whenever the loop backedge needs it. The exit block clears
the activation's iteration state, including when `break` reaches that block.
This keeps the state local to one recursive activation and avoids hidden global
iterator state or synthesized source-visible bindings.

Invariants:

- only statically checked `Array<T>` values enter this terminator;
- one loop activation advances monotonically by one element per body entry;
- the iterable SSA value is evaluated once and stays live across an in-loop
  suspension when needed by the backedge;
- break, natural exhaustion, task failure, and cancellation cannot leak an
  iteration index into a later activation;
- CFG successor and terminator-use metadata expose both control-flow edges and
  the iterable root to liveness analysis.

## Mature implementation comparison

Go's range specification evaluates a range expression before the loop, visits
array and slice elements in increasing index order, and gives loop variables
explicit iteration semantics. Rust models `for` as a protocol over
`IntoIterator`, with the yielded value matched before each body execution. VJ
adopts the explicit one-time evaluation and ordered element traversal now. It
starts with arrays because VJ does not yet define the ownership, borrowing,
effects, or failure contracts required for a general iterator protocol. Adding
other iterable kinds will require evidence from selected applications and a
designed protocol, not ad-hoc runtime cases.

Sources: [Go specification: for statements](https://go.dev/ref/spec#For_statements),
[Rust Reference: iterator loops](https://doc.rust-lang.org/reference/expressions/loop-expr.html).

## Verification and limits

Engine tests cover typed HIR, ordered traversal, `break`, `continue`, nested
loop re-entry after `break`, and consecutive `await` operations inside array
iteration. Full engine tests and performance checks must still be run after
changes to this component. No application-level performance claim follows
from these correctness tests.
