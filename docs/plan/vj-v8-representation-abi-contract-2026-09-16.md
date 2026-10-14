# VJ Internal Representation and Public ABI Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-16

## Purpose

VJ must keep optimized scalar values unboxed inside a compiled region while
preserving the exact public `VjValue` contract at managed call boundaries.
This document defines the boundary before the next return-value optimization
is implemented.

The design is informed by V8's separation of machine representations, tiering
decisions, and deoptimization recovery. The relevant primary references are
the [V8 instruction representation definitions](https://github.com/v8/v8/blob/main/src/compiler/backend/instruction.h),
the [V8 tiering manager](https://github.com/v8/v8/blob/main/src/execution/tiering-manager.cc),
and the [V8 deoptimization reason definitions](https://github.com/v8/v8/blob/main/src/deoptimizer/deoptimize-reason.h).

## Terms

- `InternalRepresentation` is the value format used by an optimizing graph
  and its spill slots. For integers this is raw signed `INT64`.
- `PublicValue` is the managed `VjValue` format visible to the interpreter,
  native helpers, ordinary calls, and the VM result slot.
- `ReturnBoundary` is the only operation allowed to convert an internal
  representation to the public value format for a function result.
- `RecoveryBoundary` is a deoptimization or suspension point that rebuilds
  public interpreter slots from internal spills using frame representation
  metadata.
- `InlineBoundary` is a graph splice. It must remove a child-only return ABI
  conversion without changing the representation recorded by any recovery
  frame.

## Invariants

1. A standalone compiled function must always publish a `PublicValue` in the
   VM result slot.
2. A child return that is spliced into a parent graph must carry its internal
   representation, not its standalone result-slot encoding.
3. Every frame descriptor that observes a value must agree with the spill
   representation of that value. Changing a graph node representation without
   changing all observing frame descriptors is invalid.
4. A return-only `BOX_INT64` may be removed only when the box has no other SSA
   consumer and no recovery-frame, virtual-object, or root-publication
   consumer.
5. A raw integer may cross a native helper only through an operation whose
   signature explicitly declares a raw integer input and output. Generic
   managed helpers must receive a `PublicValue`.
6. Deoptimization must reconstruct the same language-visible value whether
   execution came from the interpreter, baseline code, or an optimized graph.
7. A candidate graph that violates any invariant is rejected as a compilation
   result; the installed graph remains executable.

## Required lowering model

The compiler must model the following transitions explicitly:

```text
typed source value
    -> internal INT64 spill
    -> inline/splice uses the same INT64 value
    -> explicit managed escape or recovery boundary
    -> boxed VjValue
```

The compiler must not infer the final transition solely from the static
function return type. The decision requires both the graph use-def chain and
the recovery-frame use chain.

## Failure evidence from 2026-09-16

Two direct experiments were rejected by the existing regression suite:

- Making `BC_RETURN` emit an `INT64` return for statically typed integer
  functions and boxing only in the machine-code emitter caused
  `mid_tier_nested_typed_managed_call_preserves_scalar_frame` to return a
  non-integer public result.
- Removing return-only integer boxes during branched CFG splicing produced the
  same public-result failure. This proves that the current splice path has an
  unupdated representation observer, most likely a managed call or recovery
  frame boundary.

Both experiments were reverted. No unverified return ABI change remains in the
working tree.

## Implementation order

1. Add an internal compiler helper that enumerates all observers of a value:
   SSA inputs, frame locals, frame stack entries, virtual-object fields, and
   root-publication sources.
2. Add a single `can_remove_return_box` predicate owned by the graph builder.
   It must fail closed when an observer cannot be classified.
3. Add an explicit internal-to-public boundary node or equivalent emitter
   contract for standalone returns. The boundary must be visible to graph
   profiling and recovery validation.
4. Make branched splicing use the predicate and update every representation
   observer atomically before changing the continuation PHI.
5. Add positive and negative tests for direct inline, branched inline, nested
   managed calls, forced GC, deoptimization, async continuation, and public
   result publication.
6. Re-run the complete VM suite, ReleaseFast build, VJBlog continuous gate,
   and the boxed-value/typed-field trace before committing the implementation.

## Acceptance criteria

The implementation is accepted only when all of the following hold:

- standalone integer functions still return valid `VjValue` integers;
- direct and branched inlining removes only proven child ABI conversions;
- nested managed calls preserve public results through GC and deoptimization;
- the VJBlog high-budget candidate reduces unnecessary boxing without losing
  typed field loads or introducing a dynamic boundary;
- `zig build test-vm` passes all registered tests;
- the VJBlog continuous mid-tier gate remains `120/120` HTTP 200; and
- the evidence document reports graph profiles before and after the change.

This contract is an implementation prerequisite, not evidence that the return
boundary or GA performance target is complete.
