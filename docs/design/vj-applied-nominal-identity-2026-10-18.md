# Applied nominal type identity

Status: pre-implementation decision. The counterexamples are current product
failures; this document grants no implementation or acceptance credit.

## Baseline and owning cause

The pinned Fast and Safe products from the dependent-parameter qualification
accept `Box<int>` as the actual type for `U: Box<string>`. Ordinary source,
checked-provider, program and AOT paths print HOST/DONE. Provider publication also
admits the invalid call in an uncalled exported generic body. The strongest
control pair reads `result.value == 7` in both programs and changes only the
required type from Box<int> to Box<string>. Raw inputs, product identities and
commands are in `nominal-constraint-probe-20261018T154940Z`.

`type_satisfies_constraint` compares structure names after checking the category.
`type_equal_impl` authenticates a structure declaration but omits its applied
arguments. Consequently, changing only the constraint branch to ordinary equality
would retain the same acceptance failure. These are two uses of an incomplete
nominal identity, addressed together at the existing type-relation owner.

A separate cross-module same-name probe admits source/provider publication but
fails checked replay with a missing canonical owner. An earlier value-argument
variant fails argument compatibility. Retain both results; neither establishes
an isolated replay repair or complete cross-module acceptance.

## Implementation comparison

The Rust compiler represents an applied ADT using its declaration and a separate
ordered generic argument list, rather than a substituted field graph as identity:
[ADTs and Generic Arguments](https://rustc-dev-guide.rust-lang.org/ty-module/generic-arguments.html).
VJ already retains declaration ownership and applied arguments. Adopt that complete
identity principle using the existing model; do not add another type system or
transport representation. This reference is design input, not delivered progress.

| Option | Consequence | Disposition |
|---|---|---|
| Compare short names in constraints | Cross-declaration and argument identity can disappear | Retire |
| Patch only a generic call site | Candidate, direct-call, nominal and compatibility relations can diverge | Reject |
| Replace constraints with current equality unchanged | Declaration matches still erase applied arguments | Reject |
| Complete existing nominal equality and consume it in structure constraints | All ordinary consumers share declaration and argument identity | Selected |

## Boundaries and invariants

1. Distinguish declaration identity from applied type identity. Preserve the
   existing authenticated owner comparison across source and restored arenas.
   Same spelling or equal fields never establish a nominal declaration match.
2. Two structure types are equal only if their ordered applied-argument counts
   match and every corresponding argument is equal, in addition to the existing
   declaration/qualifier checks. A missing argument is not a wildcard. A bare
   declaration may still participate in explicit inference/compatibility rules;
   it is not identical to an applied type.
3. Compare nested arguments through the existing recursive equality owner,
   preserving canonical variable identity, alias resolution, nullability and
   recursion protection. Do not infer variance or permit numeric conversion
   within strict equality. Malformed pointer/count metadata cannot grant proof.
4. A structure constraint requires the same nominal declaration and complete
   applied-type equality. It must not fall back to name or field matching. No
   inheritance relation is introduced by this repair.
5. Leave field materialization out of identity for authenticated declarations;
   shared/recursive fields and arena placement are representation details.
   Synthetic structural descriptors retain their existing explicit equality
   scope; they cannot authorize distinct nominal declarations by short name.
6. Candidate and selected calls already share completed argument proof. Change
   their relation owner, not selectors or fallback paths. Validate before user
   effects and checked publication, including uncalled static-import bodies.

## Lifetimes, concurrency and failure

Inputs borrow immutable compiler type generations. Comparison creates no type
nodes, mutates no declarations and retains no arena pointers after return. Use
existing equality recursion state and scope cleanup; no mutable process-wide
assumption cache is added. Existing compiler-session concurrency boundaries stay
unchanged. Unequal declarations/arguments, incomplete argument metadata and
unsupported nominal proofs fail closed. Existing argument/constraint diagnostics
remain the user-facing failure boundary.

Scheduler, GC/root ownership, cancellation, host effects and shutdown are not
changed. Their required current regressions still run after compiler changes.
Existing producer compatibility must refuse old unsafe artifacts; inspect this
boundary before proposing a wire-format bump. Do not accept old products merely
because their metadata parses. No source hydration or legacy runtime fallback.

## Migration and acceptance

First add nonvacuous type-owner regressions: same declaration with int/string,
nested applications, same declaration across arenas, alias/nullable forms,
different declaration with the same name and fields, and same-owner same-argument
positive controls. Require ordinary assignment/call paths to reject incompatible
applications wherever exact equality previously bypassed compatibility.

Then qualify the exact original observed invalid-bound pair before effects in
source, checked-provider, program and AOT on Fast/Safe. Require invalid uncalled
bodies to prevent program/interface/AOT publication; retain explicit same-owner
and same-argument success controls and checked replay identities. Keep the
separate missing-owner counterexample open if it remains.

Requalify all applicable current package cases, product/database suites, real
Express/Blog service lanes, target promotion and active computation/lifecycle
checks on new product identities. Recheck old unsafe artifact refusal. Record
any newly exposed failure without weakening its oracle. Complete package,
invalidation and lifecycle acceptance remains broader than this change.

## Product placement and quantitative disposition

This correction benefits backend and automation libraries that use typed generic
records. It belongs in compiler type relations, not the runtime, a standard-library
adapter or a platform package. Agents can verify exact declarations, argument lists
and before-effect diagnostics. Complexity is one complete relation rule reused by
existing consumers; no extra execution owner is introduced. Expected performance
improvement, total remaining work and delivery time are unknown. No Node comparison
is permitted until complete replacement correctness passes.

## Qualifier-preserving equality amendment

Before product qualification, source inspection found that equality's initial
`type_resolve` peels aliases before its later alias/nullability branch. Thus an
applied argument that is a nullable alias can collapse into the nonnullable
underlying argument even after adding ordered argument comparison. Include this
case in the owning equality repair rather than accepting an incomplete identity.

Normalize each equality operand to a borrowed terminal type plus effective
qualifier bits. Accumulate nullable, const, reference and optional modifiers while
following aliases and resolved variables, bounded by the existing1024-step
resolution domain. Terminal structural/builtin/generic flags retain their existing
meaning; inferred flags remain excluded. Invalid transparent cycles cannot prove
equality. Compare effective flags before pointer equality, and key the existing
recursion guard by terminal pointers and effective flags. Do not allocate copied
type nodes or insert stack addresses into a type-generation cache.

Require nullable aliases to equal equivalent nullable underlying types, differ
from their nonnullable forms, and remain distinct inside applied/nested arguments.
Retain plain aliases, canonical unresolved variables and recursive structural
controls. This changes equality's normalization owner; it does not claim complete
caller-bound inference, every constraint form or full package acceptance.

The common parameter-proof owner must consume the same normalized operands.
Otherwise its earlier raw alias resolution can still drop a nullable alias before
calling corrected equality. Carry borrowed operand views through recursive proof,
key active proof obligations by canonical nodes and effective flags, and propagate
a nullable required intersection to its component requirements. Following a caller
bound preserves the required view, so a nullable bound can satisfy a nullable
requirement while still failing a nonnullable one. The concrete constraint owner
uses the same views; stripping permitted outer nullability changes view flags,
never copied type nodes. Require candidate controls for nullable actual aliases,
nullable required aliases and nullable caller bounds as well as direct equality.

Route the public concrete constraint entry through the same checked proof owner
with an empty caller environment. This keeps union and interface-base recursion
inside its existing obligation budget and active-cycle checks. Concrete terminal
predicates remain private; there is no second unbounded direct recursion policy.
Require cyclic union/interface rejection and a valid interface-base control.
