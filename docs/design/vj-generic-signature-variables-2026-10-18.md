# Generic signature variable ownership

Status: first implementation boundary of portable checked templates, defined
before implementation on 2026-10-18. This does not provide portable template bodies.

The ordinary checked-consumer reproducer currently fails generic substitution
because canonical parameters live only in source declaration catalogues. A
signature owns ordered parameter metadata but omits the corresponding canonical
variables, including unused phantom parameters. Source/body admission and signature
substitution are different boundaries and must remain independently authenticated.

## Selected representation and invariants

Add an ordered variable array to `TypeFunction`, parallel to `type_params`. The
function signature owns the array in its type arena; variable nodes belong to the
same retained checked generation. Source declaration resolution publishes the exact
canonical variables already used by its parameter/result graph. Never recover them
by spelling or by scanning imported analyzers. Shared validation requires complete
arity, canonical TYPE_VAR self-origins, and distinct variables. Rebinding a published
signature to different variables fails without changing its array.

Function type substitution preserves the binder array: declaration variables are
identities, not type occurrences to replace with concrete values. Existing concrete
execution signatures are built separately and contain no generic parameter array.
Structural signature compatibility remains separate from declaration ownership.

The semantic-pack writer must serialize the admitted signature without modifying
it. Retire its old nullable-return AST/name reconstruction: the source signature
publisher already owns nullable types, and reconstructing a function there drops
generic binders. Require a nullable generic/default-arity roundtrip and the maintained
optional-return application gate before accepting this removal.

The semantic type graph transports every binder variable explicitly, even if it
does not appear in ordinary arguments/results. Semantic-pack version 18 adds an
explicit binder count and indexed references after function parameter metadata.
Count must be either zero (a signature without declaration binders) or complete.
Any published named generic function must have complete binders. All referenced
variables must pass canonical-origin and uniqueness checks after graph hydration.
Old versions reject; there is no adapter or source-based binder reconstruction.

Generic named-call substitution and the function's own execution-instance parameter
list consume this signature array. Enclosing impl/struct ownership remains under
its current exact source declaration check until the complete portable owner-chain
product replaces it. Missing template bodies still fail admission; parameter
transport cannot turn a bodyless signature into executable code.

## Lifetimes, concurrency and failures

Binding validates before allocating/publishing. Arena allocation failure leaves the
signature unchanged. Source generation and restored loader arenas outlive signatures
and all borrowers. Publication occurs during single-owner semantic admission;
consumers only read the completed array. Substitution borrows unchanged binders from
the retained generation. Decode checks complete reference closure before module
publication. Missing, duplicate, non-variable, noncanonical, out-of-range or wrong
arity binders fail explicitly, before effects. No runtime, GC or scheduler contract
changes in this boundary.

Named-function binder completeness must be checked after selected type hydration
and before allocating modules or heap symbol tables. Retain named-function type IDs
in the existing structural module index; they remain part of its ordinary type-root
closure. Preserve existing zero-ID/non-function-type policy. This prevents the new
missing-binder rejection from acquiring unpublished symbol-table owners; it does
not claim to repair every preexisting staged-loader cleanup path.

## Migration and acceptance

1. Add shared signature binder validation/publication and publish from source named
   functions, methods and existing generic signature builders.
2. Extend semantic type transport and bump only its owning pack version. Verify
   phantom binder inclusion, canonical restored variables, malformed binder rejection
   and unchanged recursive substitution behavior.
3. Switch named-call and own-function instance substitution to these exact binders.
   Keep full body admission and external generic rejection until template bodies
   become portable. Do not claim full package acceptance if failure merely moves.
4. Run source generic/phantom, signature, numeric/re-export and maintained product
   regression checks on fresh producers; qualify actual semantic-pack roundtrip.
   Preserve before/after checked-consumer failures and the next exact admission
   boundary. Requalify application evidence before using it as current acceptance.

This is compiler/checked-package core work: backend dependencies gain a source-neutral
signature contract; agent tooling gains one inspectable parameter owner and explicit
failures. It adds one pointer per function type and one arena array per bound generic
signature, plus type-graph edges in semantic packages. It adds no standard-library,
platform or runtime path. Speedup and remaining effort are unknown. The complete
template contract remains in `vj-portable-checked-templates-2026-10-18.md`; its final
declaration keys/body transport, argument mapping, invalidation and tier acceptance
are not replaced by this first signature boundary.
