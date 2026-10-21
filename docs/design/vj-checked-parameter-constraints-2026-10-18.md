# Checked parameter constraint environment

## Baseline and ownership

The compiler-host checkpoint's exact Fast producer accepts a constrained generic
function through source, checked provider, program and AOT and rejects an int
argument against a string bound before effects. The same producer rejects valid
inline structure and impl methods of Box<U: string>: generic type application
tests the unresolved U against string without the declaration's assumption.
Evidence is retained in checked-constraint-composition-20261018T130247Z. Two
earlier acquisition-script manifest errors are diagnostics, not product failures.

The nominal instantiator receives no in-scope bounds. Function-call checking has
a separate name-based generic-context lookup. These paths must share a proof
model keyed by canonical declaration variable identity.

## Comparison and decision

Rust explicitly supplies a ParamEnv containing in-scope caller bounds to type
system operations:
https://doc.rust-lang.org/nightly/nightly-rustc/rustc_middle/ty/struct.ParamEnv.html
VJ adopts the principle of explicit assumptions, not Rust's trait semantics.

Do not allow arbitrary unresolved variables, match parameter names, add mutable
global assumptions, or introduce another runtime/type-variable wire contract.
Pass borrowed (canonical variable, resolved bound) facts to the existing type
constraint and nominal instantiation owners. Semantic declaration resolution
uses a scoped environment; body checking derives the same facts from its checked
generic contexts. Ordinary concrete callers have no assumptions. Function and
nominal calls use the same identity-based implication rule.

## Invariants, lifetimes and failure

Facts borrow one compiler arena and exist only during synchronous checking.
Nested declaration scopes restore the exact prior environment on every exit.
Publish facts only after all scope variables exist and their explicit bounds
resolve. Never obtain facts from a same-spelling variable, a wire label, or a
consumer-selected substitution. Nullable modifiers preserve variable origin but
must still obey nullability constraints. Intersection bounds require every target
component; a source intersection may supply an individual required component.
Cycles cannot prove themselves and fail closed. Missing, mismatched or conflicting
facts reject; no name fallback or permissive unresolved-variable acceptance.

Constraint validation remains before instantiation-cache lookup. Parametric
instances remain uncached under the existing unresolved-variable rule. Facts do
not enter scheduler, GC, roots, ownership, host effects, cancellation or shutdown.
No new mutable shared state or concurrency protocol is introduced. Checked
package signatures retain their existing constraint metadata; no source hydration
or legacy execution fallback is permitted. Failure prevents checked publication.

## Implementation and acceptance

Extend the existing semantic type operations with an explicit borrowed assumption
view. Carry declaration assumptions across structure, impl, function and method
signature resolution, then replace body-checker's name-based bound proof with
the shared identity proof. Preserve concrete rejection behavior and diagnostics.

Require the original two failing fixtures through source, checked provider,
program and AOT in Fast/Safe. Require wrong concrete arguments, absent bounds,
same-name different owners, nested scopes, nullable mismatch and cyclic facts to
reject before effects; exercise cache reuse without an assumption leak. Maintain
provider identity/replay, semantic, product/database and representative service
gates on the changed producer. Record additional failures without narrowing scope.

This boundary benefits backend/automation libraries that compose bounded generic
data and methods. Complexity belongs to compiler type checking. Agent verification
uses explicit identities and exact rejection oracles. No performance improvement,
final-condition closure or full constraint-language acceptance is claimed by this
design or by research alone.
