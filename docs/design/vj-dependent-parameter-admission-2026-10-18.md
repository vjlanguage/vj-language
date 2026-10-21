# Dependent generic parameter admission

Status: implementation in progress; product qualification pending. The design
was recorded before implementation. No repair or final-condition credit yet.

## Product placement and cost

This belongs in the core semantic checker: backend services and automation must
reject invalid imported code before database or host effects. A shared binding
result makes source, overload and artifact failures easier for agents to explain
and reproduce. It adds no public API or platform package. Complexity cost is
ordered prefix normalization plus bounded checked-type graph traversal; the
duplicate candidate/final default and constraint policies are removed. Existing
declaration-owned binder transport is reused, including enum constructors.

## Observed contract violation and owner

The ordinary product must check the complete static import graph, including
uncalled bodies, before effects. In the diagnostic cohort
`docs/plan/evidence/dependent-parameter-probe-20261018T145648Z`, both pinned
ReleaseFast and ReleaseSafe products accept a program containing
`forward<string, int>(7)` for `forward<A, B: A>`. Source, checked-provider,
program and AOT replay print
`HOST` then `DONE`. Provider factory compilation also publishes products while
the invalid call remains in an uncalled exported body. These are required
failures, not successful semantic acceptance. Artifact replay authenticates
loading and does not re-enter source compilation.
This proves effects from an invalid program; it does not prove the optimizer
retains execution of the unused forwarding call itself.

Valid generic dependent-bound and dependent-default controls fail on the same
products. Concrete independent bounds and explicit default expansion controls
pass. This differential points to declaration scope and call instantiation,
rather than a missing execution tier or host capability. It is correctness
evidence; no timing profile or performance conclusion is inferred.

Current owning boundaries:

- `type_checker_build_imported_function_type` and `type_check_func_decl`
  resolve bounds before establishing their parameter scope. The declaration
  collector and checked method scope already establish variables first.
- `probe_call_candidate` and direct generic call checking independently fill
  raw defaults and prove raw constraints before applying actual arguments.
- `type_satisfies_constraint` returns true for unsupported constraint kinds;
  an error constraint can therefore accept a concrete argument.
- `TypeSubstitutionGraph` intentionally returns supplied replacement values
  without substituting the environment into itself. Changing that rule would
  capture caller variables and is not a valid default-expansion repair.

## Implementation comparison and selected design

[Go's specification](https://go.dev/ref/spec#Instantiations) substitutes type
arguments into a generic declaration before checking the instantiated
constraints. [Swift's generic argument resolution](https://download.swift.org/docs/assets/generics.pdf)
also separates substitution from requirement checking and handles error types
explicitly. These support the ordering decision, not a claim that VJ adopts
either language's constraint syntax or inference rules.

Three alternatives were considered. Patching diagnostic text leaves incorrect
acceptance intact. Recursively chasing substitution replacements can capture
unrelated caller parameters or expand self bindings. The selected design uses
canonical declaration binders, ordered default expansion and a complete actual
environment for constraint checking. Candidate selection and final call
checking must consume the same binding result; they must not implement separate
default or constraint policies.

## Boundaries and invariants

1. Install all declaration-owned variables before resolving bounds or defaults.
   Their identities come from the checked declaration owner. Name lookup only
   resolves source spelling within that scope; it cannot replace owner identity
   during substitution. Preserve the exact parent context on every exit.
2. Keep explicit/inferred arguments as caller-owned values. Process omitted
   defaults in declaration order, substituting earlier actual arguments into
   each default before binding it. Later or cyclic unresolved defaults cannot
   become executable signatures. Do not recursively rewrite replacement values.
3. Once actual arguments are complete, instantiate every constraint through
   the callee's canonical binder-to-argument mapping. Prove each actual argument
   against that instantiated constraint using the caller's canonical facts.
4. Retain declaration binders in generic signature metadata; binder declarations
   are not substitution occurrences. Return types, value parameters, defaults
   and constraints use the correct scoped environment without mutating shared
   declaration types.
5. Error or unsupported constraints cannot grant admission. Supported compound
   constraints require their declared structural/nominal proof; changing the
   permissive tail to another universal success predicate is not a repair.
6. A failed or incomplete binding returns a distinct failure/needs-context
   result. Allocation failure cannot degrade to `any` or an applicable overload.
   No user effects or executable artifact publication follow failed admission.
7. Candidate and selected-call results must agree on arguments, constraints and
   instantiated signature. Checked imports and source declarations obey the same
   rule; no new selector, compatibility path or eligibility cache is introduced.

## Lifetimes, concurrency and failure handling

Parameter contexts and substitution results belong to the checking arena.
Parent scopes are borrowed and restored; published checked signatures remain
immutable. A failed temporary context is never published. No runtime references
may outlive the checked package owner, and no mutable inference result is shared
between simultaneous package checks. The existing scheduler, GC roots, host
effects, cancellation and shutdown protocols remain unchanged by this compiler
repair. Their current qualification must nevertheless be renewed for changed
product binaries where applicable.

Reject invalid semantic inputs at their owning boundary. Fallback is a compile
diagnostic or candidate inapplicability, never execution through an older owner.
No artifact-format change is assumed: inspect existing binder/default/constraint
transport first. If representation changes are needed, version and invalidate
affected artifacts explicitly before admission.

## Migration and acceptance

Implement the shared binding/proof result and parameter-scope ordering together;
remove duplicate candidate/final-call policy. Review constructor, anonymous and
method ownership before routing them through the common contract; do not use
same-name substitution as a permanent ownership adapter.

Required acceptance includes valid dependent bounds with concrete and caller
generic arguments; observable default result types; chained defaults; explicit
arguments overriding defaults; same-spelling distinct owners; nested scopes;
unsupported/error constraints; invalid concrete and unbounded generic callers;
uncalled invalid bodies; and default cycles/forward references. Validate source,
checked-provider, program and AOT paths in both Fast/Safe builds. Invalid inputs
must reject before effects and leave no executable output. Valid artifact replay
must retain logical identity and avoid source re-entry.

Rerun the applicable existing package, invalidation, product/database,
Express/Blog, promotion and lifecycle checks on exact new products. Preserve
failed receipts and report newly qualified versus requalified populations
separately. Full G4/G5 acceptance remains open until their complete contracts
pass. New Node comparisons remain disabled.

Build precondition: obtain the guarded build's required free space without
lowering thresholds or altering sealed evidence. At this investigation's check,
available space was about31 GiB versus the35 GiB start requirement. This is a
resource precondition, not evidence that a build or compiler repair passed.
