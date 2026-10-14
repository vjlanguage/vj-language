# Replacement Type-Name Resolution Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-27
Status: Name and generic-arity resolution, transparent alias-cycle checks, alias lowering, and finite inline-layout checks are implemented; broader expression type semantics remain open
Scope: Resolve source type names and generic arity across the complete reachable module graph

## Problem

The syntax tree can express primitive and user-defined types, imported qualified
types, generic applications, pointer/array/optional/union/function types, and
type annotations inside bodies. Parsing proves only that these forms are
syntactically well-formed. Before execution, every name in those forms must
resolve to a real type declaration, builtin, or generic parameter. This includes
types inside uncalled functions and nested expressions such as casts and
closures.

## Selected rules

1. Type parameters are scoped to their declaring function, struct, enum, or
   alias. Their identity is `(declaration ID, parameter ordinal)`, not spelling.
   Duplicate parameters in one declaration are errors.
2. For a single-segment name, lookup checks the active generic-parameter scopes,
   then the module's local/import bindings, then the builtin type set. A module
   binding shadows a builtin; if it names a value or namespace, using it as a
   type is an error rather than a fallback to a builtin.
3. The initial builtin set is `int`, `float`, `bool`, `string`, `void`, `any`,
   and `object`, based on the replacement workload's current annotations.
   `any` is an explicit dynamic type, not a recovery value for unknown names.
4. A type declaration is a struct, enum, or alias. Functions and variables
   cannot be used as types. Generic applications require exactly the declared
   number of arguments; builtins and generic parameters take none.
5. A qualified type has exactly two name segments: an imported module namespace
   followed by an exported struct, enum, or alias. Private and missing exports
   are errors. This matches current forms such as `jsonValue.JsonValueOrNull`.
   Deeper nested module qualification is not currently present in the selected
   workload and is rejected pending explicit module semantics.
6. A struct-construction expression must name a struct. Generic argument
   inference at construction sites remains open; the name-resolution phase
   does not invent a type argument rule.
7. Every type syntax node in every reachable module is visited: signatures,
   fields, enum payloads, aliases, local annotations, function expressions,
   lambdas, and casts. A failure prevents publication of all type-resolution
   results.

This resolver builds the complete alias dependency graph and rejects direct or
indirect cycles, including cycles hidden behind structural constructors. A
following type-definition pass transparently lowers valid aliases, and a
finite-layout pass validates nominal recursive data. These passes are composed
by one atomic declaration-analysis entry point. They do not yet establish
assignability or expression typing.

## Evidence and tradeoffs

The replacement frontend already resolves value names and type names from
separate syntax forms. Go places package declarations in lexical scopes and
resolves identifiers to objects before compiler IR construction; VJ adopts
resolved declaration identity and rejects using a value declaration as a type,
without adopting Go's exact scope or type rules. Rust's resolver distinguishes
several namespaces and associates generic parameters with their owners; VJ uses
owner-based generic IDs but keeps this initial language's documented lookup
order. Swift's semantic type checking resolves syntax into formal types before
lowering; VJ follows the phase boundary, not Swift's overload or inference
algorithms.

Sources: [Go compiler phases](https://go.dev/src/cmd/compile/README),
[Go `types2` organization](https://go.dev/src/cmd/compile/internal/types2/README),
[Rust name resolution](https://doc.rust-lang.org/stable/nightly-rustc/rustc_resolve/index.html),
[Swift type checker design](https://github.com/swiftlang/swift/blob/main/docs/TypeChecker.md).

This policy keeps type lookup deterministic and produces precise failures before
user code runs. Its costs are whole-graph traversal and declaration lookups;
those costs have not been measured. A separate type namespace could permit a
value and type with the same spelling, but there is no replacement-language
requirement for that behavior yet. The initial shared declaration lookup keeps
name shadowing explicit instead of silently accepting an ambiguous fallback.

## Failure behavior

- Unknown type names produce `UnresolvedTypeName`.
- A value/namespace used as a type, or a non-struct used for struct
  construction, produces `InvalidTypeName`.
- Wrong generic arity produces `TypeArgumentCount`.
- Invalid namespace qualification produces `InvalidQualifiedTypePath`.
- Duplicate type parameters produce `DuplicateTypeParameter`.
- Invalid compiler-owned graph/symbol references produce
  `InvalidSemanticInput`; resource exhaustion remains a failure.
- Independent diagnostics are sorted by canonical source path, byte offset,
  diagnostic code, and message. Any error prevents successful publication.

## Acceptance

Tests cover builtins and user types, generic parameter identity and scope,
generic arity, aliases, imported and qualified exported types, private exports,
value-as-type misuse, struct-construction names, duplicate type parameters,
and errors in uncalled bodies, plus direct, mutual, and structurally guarded
alias cycles, transparent generic lowering, and nominal recursive declarations.
The next gate is to define expression and control-flow typing. Performance
remains unknown until the complete ordinary
application path can be profiled and paired with Node.
