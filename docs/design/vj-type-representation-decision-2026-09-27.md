# Replacement Type Representation Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-27
Status: Session-local type interning, source type resolution, transparent alias lowering, finite inline-layout checks, and non-generic enum-variant construction typing are implemented; generic enum construction, complete expression typing, and physical layout remain unimplemented
Scope: Session-local identities for types produced by the replacement checker

## Problem

The replacement parser represents type syntax directly as recursive `Type`
trees. That is appropriate for source preservation and diagnostics, but it is a
poor semantic identity: repeated types need recursive comparisons, named types
cannot safely be identified by spelling, and generic instantiations need an
explicit owner for their arguments. The checker must establish these facts for
every reachable body before execution, including bodies that are never called.

The syntax accepted today includes named and qualified types, generic
applications, arrays, pointers, optionals, unions, and function types. This is
an inventory of the replacement parser, not a commitment that every form has
finalized language semantics.

## Decision

Represent resolved types by compact `TypeId` indices into a compilation-session
type arena. The arena interns structural types by their exact constructor and
child IDs. A separate declaration table records named nominal declarations by
`DeclarationId`, generic parameter identities, and their source spans.

The initial semantic type constructors are:

- builtin types identified by a closed `BuiltinType` enum;
- type variables identified by their declaring function/type and parameter
  ordinal, never by source spelling alone;
- nominal applications identified by declaration identity and ordered type
  arguments;
- structural array, pointer, optional, union, and function types, interned by
  exact constructor and ordered child IDs.

Type aliases are transparent names for their target type, not nominal
identities. An alias may refer to other aliases only when the complete alias
dependency graph is acyclic. Cycles are rejected even when an array, pointer,
optional, union, or function constructor appears between references. Recursive
data uses nominal structs or enums and must pass finite-layout validation;
reference-bearing containers such as dynamic arrays are the ordinary recursive
edge. Generic arity is checked before constructing an alias application.

`Any` is an explicit source-level dynamic/interoperability type only where the
language contract permits it. It is never a stand-in for an unresolved name,
uninferred expression, unsupported rule, or checker failure. Invalid checking
state is represented as a failed result/diagnostic and cannot be interned as a
valid type or published in a successful checked program.
Gradual compatibility applies only when the complete source or target type is
`Any`; it does not recursively widen array element types or function
signatures. For example, `[any]` is not assignable to `[int]`, and
`(any) -> int` is not interchangeable with `(int) -> int`. A contextual array
literal still checks each element independently against its explicit expected
element type.

The arena is owned by one semantic-check session. `TypeId` values are valid
only for that arena and must not be serialized, cached across compilations, or
treated as stable artifact identities. A checked program owns or borrows the
arena for at least as long as all type facts that refer to it.

Resolved type roots borrow their syntax nodes from the immutable module graph
rather than cloning type subtrees. The declaration-analysis session owns the
resulting `TypeStore`; downstream checking may add interned types while the
session remains alive.

## Why this representation

Go's `types2` separates source identifiers from semantic `Type` values and
keeps package-checking state in a `Checker`; its invalid operand lets checking
continue after an error without turning the package valid. This supports a
session-owned type graph and an error state outside the valid type domain. VJ
does not adopt Go's nominal/interface type rules.

Rust's compiler centralizes type interning in `TyCtxt`; compact interned type
handles allow many compiler structures to share canonical semantic types. VJ
adopts arena-scoped handles and explicit declaration identity, but not Rust's
regions, traits, ownership rules, or global query architecture.

Swift distinguishes syntax sugar from canonical formal types and uses a
constraint-based checker for bidirectional inference. This confirms that source
type syntax and semantic type identity should be separate. VJ does not select
Swift-style constraint solving: inference strategy remains open until the
language contract and representative corpus establish its required behavior.

Sources: [Go `types2` organization](https://go.dev/src/cmd/compile/internal/types2/README),
[Go compiler type checking](https://go.dev/src/cmd/compile/internal/types2/check.go),
[Rust `rustc_middle::ty`](https://doc.rust-lang.org/stable/nightly-rustc/rustc_middle/ty/index.html),
[Swift type checker design](https://github.com/swiftlang/swift/blob/main/docs/TypeChecker.md),
[Swift SIL and canonical types](https://github.com/swiftlang/swift/blob/main/docs/SIL/SIL.md).

## Costs and rejected alternatives

- Keeping recursive syntax trees as semantic types duplicates subtrees, makes
  identity dependent on recursive structural equality, and cannot distinguish
  two same-spelled declarations from different modules without repeatedly
  consulting the graph.
- Treating every user type as structural would incorrectly merge distinct
  declarations with the same fields or spelling. VJ needs declaration identity
  for records/enums before it can settle representation or assignability.
- Treating every type as nominal would make builtins and function/container
  types awkward and would prevent structural sharing of compiler-generated
  types.
- Hash-consing exact constructors adds a session-local map and allocation cost.
  It is selected for semantic simplicity; startup impact must be measured on
  real module graphs before further caches or global interning are considered.
- A global interner would complicate isolation, memory reclamation, parallel
  compilation, and ID validity without current evidence of benefit; it is
  rejected.

## Required invariants

1. Equal `TypeId`s denote exactly equal normalized representations within one
   session; different nominal declaration IDs remain different.
2. A `TypeId` from one arena is never accepted by another arena.
3. User-controlled nesting, generic arity, and alias expansion are subject to
   explicit resource limits; exhaustion is a diagnostic/fatal checker result,
   never a successful fallback.
4. Type resolution never performs user-code execution or external I/O.
5. Only a fully successful all-module check can publish the semantic program.
6. Deterministic diagnostics sort by canonical path, byte offset, diagnostic
   code, then message.

## Next implementation gates

1. Build the session-local interner and test identity, structural deduplication,
   nominal separation, and foreign-ID rejection.
2. Resolve builtin and generic parameter paths, then imported/local named type
   paths and generic arity against the module graph.
3. Materialize acyclic transparent aliases in the declaration/type table and
   validate finite inline layouts for nominal recursive types.
4. Infer generic enum constructor arguments from payloads and expected result
   types, then check constraints and arity before publishing the constructed
   nominal type. Until then, generic enum constructors fail closed.
5. Define physical layout sizes, offsets, and alignment with the value ABI.
6. Add expression and control-flow rules from representative positive and
   negative application fixtures; check every body before execution.
7. Measure the full source-checking pass on the fixed VJ/Node workload. This
   representation decision is not a performance result.

## Enum construction slice

The parser preserves `::` as a scoped-name separator distinct from ordinary
member access. The value resolver recognizes variants only when the scoped
receiver resolves to an enum declaration and the variant exists. The body
checker gives unit variants their nominal enum type and payload variants a
constructor function type lowered from the declared payload types. This slice
supports local, imported, and namespace-qualified non-generic enums; payload
arity and types are checked by ordinary call analysis. Generic enum
construction, pattern matching, runtime representation, and serialization are
not implemented by this slice. It establishes no application or performance
parity claim.
