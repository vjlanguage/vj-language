# Decoded checked bodies use the existing compiler input

## Boundary and design comparison

The callable-declaration checkpoint admits source and package binder contracts,
but six portable consumers still stop before executable template construction.
The collector's typed-body lookup accepts only source semantic summaries. In
addition, closure discovery, placement and deferred lowering use AST lambda
addresses even though the package already stores exact expression indices.

Materialize admitted ordinary-package named callable rows as the same CheckedTypedBody
consumed by source collection, discovery, CFG lowering and runtime publication.
Replace closure address identity with (retained body, expression index) throughout
those consumers. Source sealing may retain syntax provenance; it must not grant
execution authority through that provenance. Do not allocate execution ASTs,
reparse source, introduce a second lowerer or provide a package-only runtime.

The design follows the separation between stored IR references and source/debug
metadata in [LLVM bitcode](https://llvm.org/docs/BitCodeFormat.html). This is a
design inference for VJ, not a claim of equivalent compiler coverage or cost.
Serializing source bodies merely to lower them would add startup cost; source
sealing and package materialization instead produce the same indexed body input.

## Invariants and ownership

Only exact membership in the reader's admitted body store can select a named
body. Declaration/signature/binder admission remains mandatory and distinct
from executable publication. All body image structure and universe checks must
pass before allocating/publishing compiler metadata. Package type references use
the reader's one canonical type table. Retained global symbols retain exact row
membership; local symbols are compiler metadata projected from admitted rows,
not reconstructed declarations or source syntax. Missing callable declaration
metadata rejects instead of inventing an executable owner. Statement declaration
syntax is provenance only; copied checked kind/binding/type/index fields own
execution semantics.

One body owns local metadata, strings and vectors; Type identities still borrow
the retained loader/TypeContext generation. The existing compilation owner must
outlive collection and deferred lowering. Published runtime tables retain their
normal independent ownership. Closure keys are body-local, remain stable through
discovery and deferred lowering, and cannot alias equal indices in unrelated
bodies. Invalid, duplicate, non-lambda or wrong-owner keys reject. Generic
instances may share one immutable body while keeping distinct placement maps.
No pointer from a destroyed syntax arena is needed for closure execution.

The ordinary reader attaches private as well as exported enum nominal owners;
constructor links are restored only against that owner's ordered checked
constructor signatures and canonical qualified variant name. A discriminant or
name alone cannot pick a same-signature alternative.

Materialization is immutable after publication under the collector's existing
body mutex. Instance substitution keeps its existing transaction lock. Failed
binding or malformed input publishes no body/CFG. Host identities still require
their compiler contracts and admitted package facts; no metadata may invent a
host effect. Scheduler, GC/root model, ownership, cancellation, native promotion,
fallback and shutdown continue to use the existing runtime contract.

## Acceptance and remaining integration

Exercise real ordinary semantic-pack input after producer destruction with the
existing collector, CFG and component runtime. Require decoded scalar, generic
and closure behavior plus invalid member/reference/closure-key controls. Recheck
source closures with all lambda provenance pointers and maps cleared. Requalify
Fast/Safe product/database and real service paths; retain failed acquisitions.
Decoded compiler-host Symbol binding is not implemented: a catalogue containing
such a row fails with a missing authenticated compiler-binding diagnostic.
Known numeric IDs and matching signatures cannot grant authority. Add equal-
signature forged-host rejection controls and a real decoded enum payload case.
Decoded initializer construction, complete host capability binding and nominal
package graph authentication remain required integrations, not accepted features.
Continue to report all six portable consumers independently. Their construction
catalogue/module ownership and external callable registration remain required;
materialization alone cannot close their exit or any final condition.

Placement is compiler/package internals, benefiting backend and automation
dependencies. The agent-verifiable boundary is exact authenticated row selection
and shared indexed execution. Complexity is a metadata projection into the
existing body representation and one closure identity type, with no additional
runtime or wire schema. Expected performance improvement remains unknown.
