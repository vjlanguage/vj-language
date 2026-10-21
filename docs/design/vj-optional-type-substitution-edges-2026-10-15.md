# Optional edges in checked type substitution

Status: optional-edge repair implemented with scoped acceptance; generic executable admission remains failed.

## Confirmed boundary and design comparison

Ordinary generic source calls fail before executable publication. The generic
call checker constructs a definition-owned substitution, then substitutes the
whole signature through TypeSubstitutionGraph. Its parameter metadata includes
optional constraints and defaults. The graph's construction traversal currently
calls required-node resolution for absent optional metadata, setting its terminal
failure flag and returning TYPE_ERROR for a valid signature. Discovery also ignores
failure when an optional field is present but structurally invalid.

Rust's fallible type folding traverses optional containers as optional values,
separately from required type nodes:
https://doc.rust-lang.org/nightly/nightly-rustc/rustc_type_ir/trait.TypeFoldable.html
LLVM IR separates optional metadata from required structural operands:
https://llvm.org/docs/ProgrammersManual.html#the-core-llvm-class-hierarchy-reference
VJ applies that distinction at its existing canonical type graph. Globally allowing
null in required-node resolution would weaken every signature/layout boundary.
Name-based fallback or suppressing caller errors would preserve the wrong contract.

## Invariants, lifetime and failure

Function result/parameter nodes and aggregate field edges are required. An absent
required edge fails discovery before graph construction. Constraint/default fields
are optional: absence remains null; presence is validated and transformed through
the same definition-owned substitution. Invalid present metadata fails even when
the enclosing graph is unaffected by the requested substitution. Construction
preserves parameter names, arity, generic scopes and declaration variable identity.

Source nodes remain immutable. Output nodes and parameter arrays belong to the
caller's existing TypeContext arena, and recursive anchors retain the existing
graph algorithm. Allocation/shape/environment failure remains terminal for that
substitution transaction; no partial result becomes an execution signature. No
runtime selector, secondary type universe, compatibility recovery, GC/root,
scheduler, host-effect, cancellation or shutdown change is required. Migration
removes only the mistaken traversal behavior; all tiers still consume checked
signatures and cannot bypass source checking.

## Acceptance

Archive a producer and failing ordinary generic source case. Before changing
product code, run a focused C++ matrix for all four presence combinations, source
immutability, malformed present optional metadata and missing required edges.
After replacement, rerun that gate and ordinary generic source, checked artifact
and AOT with exact output/status validation. Restore the three-package generic
provenance case that failed in the preceding cohort, rather than claiming that
monomorphic tests establish generic support. Check existing constrained, alias,
nested/recursive and closure behavior proportionately to the affected boundary.
Review current C++/test changes before scoped acceptance. Any additional failures
remain open and retain their evidence.

This is a correctness gate, not a performance measurement. Extra graph costs,
startup, sustained execution, latency, CPU, memory and Node ratios remain unknown.
No new Node comparison is permitted until the complete replacement gate passes.

## Next boundary exposed by corrected type substitution

The type matrix passes after the optional-edge repair. Ordinary generic source
then reaches execution-instance collection and fails on a static callee treated
as a separate generic function value. Checked call facts already own the exact
ordered type arguments and signature, but the collector visits callable uses
before retaining those calls. Establish call-site references from the existing
authenticated per-owner fact index before processing callable uses. The callee of
that call must reuse its exact instance-local reference; genuine independent
function values still require a checked concrete contract. Do not infer erased
arguments, add another fact cache or reopen AST bodies. Each instance keeps its
own type/reference view, and publication failure remains a compiler failure with
no user effects. Global-call and multi-instance forwarding behavior require
separate checks; retain any newly exposed semantic/type-root failures.

## Remaining executable type-root boundary

The call-fact order change is intermediate. Three pinned ordinary source cases
now fail with `source function type is not instantiated`, rather than missing
checked concrete call arguments. The executable type graph correctly rejects a
function with remaining generic binders; that guard must stay strict. General
substitution deliberately preserves binder metadata and cannot become an implicit
whole-signature instantiation operation. Function instance publication already
constructs a concrete signature, but subsequently installs the checked-use
signature. Flat body roots also retain semantic template signatures from static
callee expressions. Attribute which root first fails before changing either owner.

The next admission design must distinguish a declaration template from a concrete
call/instance and from a runtime function value. Preserve nested generic scopes,
exact declaration-variable identity, receiver arguments and instance-local facts.
Independent generic function values must not acquire arguments from unrelated
call sites. Check global initializers and a generic caller instantiated more than
once; template-wide cached references must not own instance-specific identities.
No AST rescan, name-based argument inference, permissive type-graph admission or
compatibility selector is an acceptable recovery. Source/artifact/AOT and exact
package provenance are required before this generic boundary can be accepted.
