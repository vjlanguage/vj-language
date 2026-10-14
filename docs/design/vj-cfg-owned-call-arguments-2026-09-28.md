# Owned Call Arguments in Typed CFG

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Status

Implemented in typed CFG and the interpreter. The final direct-frame
construction change has a 20-pair cold-source VJBlog route-slice result: the
latest trace-disabled throughput ratio is 0.569 and CPU per validated response
is 2.444x Node. The
former clears its gate; the latter still fails. This is not full-application
equivalence or evidence that this change alone caused an end-to-end gain.

## Problem evidence

An active VJBlog route-workload sample showed `RuntimeValue::clone`,
`RuntimeValue` destruction, dynamic argument-vector construction, and frame
creation on the interpreter's hot stacks. An earlier 20-pair checkpoint
measured 2.706x Node CPU per validated response; the final call-frame replay
measured 2.444x. The profiles locate plausible costs but do not apportion
exclusive CPU or prove argument copying is the dominant cost. The
implementation therefore targets one unnecessary ownership copy
whose safety can be established statically, and keeps the larger CPU diagnosis
open.

## Design

Each typed CFG call operand records its SSA value and whether it may be
transferred into the callee. A CFG liveness pass marks an operand transferable
only if that value has no use after the call along any reachable successor,
including phi incoming edges and loop backedges, and the operand appears only
once in that call. Otherwise execution clones the value as before. The portable
artifact loader independently recomputes this fact and rejects inconsistent
metadata.

At direct VJ function and closure calls, the interpreter removes transferable
values from the caller's dense SSA slots and moves them into callee arguments.
Borrowed/live values are cloned. Host callables and enum constructors continue
through their normal single materialization path. This optimization removes a
clone only when the caller no longer owns a later use; it does not change
language-visible aliasing or closure capture semantics.

## Invariants and safety

1. Ownership transfer is permitted only at a unique call operand proven dead
   after the call by CFG liveness.
2. Duplicate operands remain borrowed so consuming one cannot invalidate
   another occurrence in the same call.
3. Phi edges and loop backedges participate in liveness; values needed on a
   later iteration are not consumed.
4. No managed collection safepoint occurs between removing call operands and
   installing them into the callee activation/task frame. Any future safepoint
   in this interval must root the in-flight argument set explicitly.
5. Host-callable and enum construction operands are consumed exactly once by
   their existing dispatch path.
6. Artifact transfer bits are derived facts, validated against the CFG before
   execution. CFG artifact format and compiler ABI are version 6.

## Mature implementation comparison

- Go's internal ABI assigns call arguments and results to registers or stack
  locations to avoid unnecessary packing and unpacking. VJ adopts the general
  principle that call-boundary representation should follow ownership and
  liveness; it does not copy Go's machine-register ABI into an interpreter.
  Source: [Go ABIInternal](https://go.dev/src/cmd/compile/abi-internal).
- Lua 5.4's register VM places a function and its arguments in a contiguous
  activation area, then prepares the callee call frame from that area. VJ's
  dense frame slots make moving a final-use operand direct, while VJ keeps its
  own typed CFG and async activation model. Source: [Lua 5.4 VM](https://www.lua.org/source/5.4/lvm.c.html).
- Swift SIL makes owned and guaranteed conventions explicit and verifies
  ownership lifetimes. VJ uses CFG liveness to derive a narrower consuming
  call-operand fact because its runtime values are dynamically represented.
  Source: [Swift SIL Ownership](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md).

The common mechanism is explicit ownership at call boundaries backed by
verifiable liveness. Its tradeoff is additional compiler analysis and portable
artifact validation; incorrect ownership facts could cause use-after-move, so
the validator and edge-case tests are part of the runtime contract.

## Validation

The engine has tests for dead unique call operands, values used after calls,
duplicate operands, and loop-backedge use. The complete engine and CLI suites,
strict Clippy, and Release build passed for this change. The ordinary source
lane was measured against Node on the fixed 16-path VJBlog fixture; exact
parameters, raw pairs, and results are recorded in the benchmark evidence
report. The run established all measured response bodies, statuses, and
relevant headers, but the full applications are not yet behaviorally
equivalent.

## Removal and migration

This is the typed-CFG call ownership contract. It adds no legacy runtime
adapter. The versioned portable artifact carries the ownership fact and is
revalidated when loaded. If future ownership semantics replace this encoding,
the CFG and artifact contract should be changed directly rather than adding a
parallel dispatch path.
