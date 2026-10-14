# Nominal Recursion and Type Alias Rules

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-27
Status: Target language rule selected; transparent alias lowering and finite-layout checking are implemented in the replacement Rust checker; standard-library/runtime migration and byte layout remain pending
Scope: Recursive declarations and transparent type aliases in the replacement language

## Decision

Type aliases are transparent and acyclic. A direct or indirect cycle is an
error even when references pass through arrays, pointers, optionals, unions, or
function types. This avoids assigning an implicit recursive fixed-point
meaning to an alias declaration. Generic alias applications follow the same
rule after resolving their declaration and arguments.

Recursive data uses a nominal `struct` or `enum`. Such a declaration can refer
to itself or another nominal declaration through a representation that does
not require an infinitely sized inline value. Dynamic arrays and pointers are
fixed-size reference-bearing edges. Function values have a fixed-size
code/environment representation. Optional and union payloads are inline and
must themselves have finite size. The checker rejects nominal cycles composed
only of inline edges. This pass establishes finiteness; it does not yet compute
field offsets, alignment, or final byte sizes.

The standard library's recursive JSON value is therefore a nominal enum with
an array payload. JSON null is an explicit enum variant, so JSON has one closed
set of cases instead of a nullable recursive alias:

```vj
export enum JsonValue {
    Null,
    Bool(bool),
    Integer(int),
    Float(float),
    String(string),
    Array([JsonValue]),
    Object([JsonField])
}

export struct JsonField {
    key: string,
    value: JsonValue
}
```

The replacement standard library owns this contract at
`engine/stdlib/std/jsonValue.vj`. `JsonField` stores object members in source
order so parsing and serialization preserve JSON object order. The replacement
host validates this nominal layout before executing a program and performs
recursive conversion at the JSON boundary. This is part of the replacement
implementation, not a compatibility requirement imposed by the legacy
standard library.

This changes the source-level JSON value API. The replacement language must
provide exhaustive enum matching with payload bindings before the standard
library can inspect values without erasing the variant to `any`. A match over a
closed enum must cover every declared variant or include a wildcard arm; each
payload binding has the declared payload type. Nested matching composes through
ordinary expressions and local bindings. Variant construction and matching
must preserve enum declaration identity at runtime.

JSON ingress must validate dynamic values recursively and construct the
corresponding enum cases; egress must inspect those cases and produce the
corresponding dynamic JSON representation. A cast from arbitrary `any` to
`JsonValue` is not a substitute for validation.

The legacy `stdlib/std/jsonValue.vj` still uses its historical recursive union
because the legacy product has not been migrated. It is behavioral evidence
only. The replacement runtime contract above is independently implemented and
covered by a process-level cold-source and warm-artifact round-trip test; this
does not establish VJBlog integration or performance parity.

## Rationale from mature languages

Go distinguishes aliases, which denote the same type, from defined types,
which introduce a distinct type identity. Its type checker can create a named
type identity before its underlying type is complete, let other type
constructors refer to that identity, and finish the mutually recursive type
group together. Checks that need the completed shape are delayed until type
construction finishes. This avoids recursively expanding a type merely to
identify it and gives each recursive edge a stable named target. Go permits
recursive defined types through slices and pointers, while its representation
rules prevent infinite inline values.

VJ adopts that separation of identity from completed shape: name resolution
first records declaration identities, canonical type lowering represents a
recursive `struct` or `enum` by its declaration identity and type arguments,
and layout validation follows field edges only after aliases and field types
have been resolved. Dynamic arrays and pointers break inline-layout recursion;
optional and union payloads do not. The implementation consequence is that
type equality and recursive layout checks must use declaration identity and a
visited path rather than expand recursive declarations into nested type
syntax. VJ does not adopt Go's exact method sets, interfaces, or assignment
rules.

Rust rejects recursive aliases rather than giving them implicit fixed-point
semantics. Recursive nominal types are accepted when a pointer-like type makes
the representation finite. VJ adopts the simple alias-cycle rejection and
finite-layout invariant. Rust's arrays and tuples are inline, so they do not
break recursion; VJ's dynamically sized arrays are reference-bearing runtime
values and do break inline-layout recursion. This difference is intentional
and follows VJ's representation contract, not the spelling of the type
constructor. VJ does not adopt Rust ownership, borrowing, or `Sized` rules
wholesale.

The combined rule is: recursion requires a nominal declaration, transparent
aliases remain acyclic, and every nominal value must have finite inline
representation. The nominal identity stops type-construction expansion;
the representation graph determines whether recursive storage is finite.
This gives recursive aliases no implicit fixed-point semantics while still
supporting ordinary recursive JSON/tree types. It also avoids an arbitrary
recursion-depth allowance being mistaken for a semantic rule: implementation
resource limits may reject pathological input, but they never decide which
type cycles are valid.

This is a semantic rule, not a compatibility workaround for today's recursive
alias. The parser and source APIs may change to represent the selected rule
directly. A recursive alias must not be retained merely because existing code
uses it.

## Implementation consequences

1. Whole-graph name resolution records references from each alias declaration.
2. Alias cycles are rejected before a checked program can be published.
3. A type-definition table materializes acyclic aliases as references to
   canonical target `TypeId`s, substituting generic arguments without making
   aliases nominal.
4. Nominal declarations receive stable declaration identities independent of
   spelling. Their fields and enum payloads are checked separately from alias
   expansion.
5. Layout analysis classifies constructors by representation: dynamic arrays,
   pointers, and fixed-size function values break inline-size recursion;
   optional and union payloads remain inline.
6. JSON conversion and serialization must construct/deconstruct enum variants
   explicitly. Exhaustive matching is the source-level inspection mechanism; a
   cast from arbitrary `any` to `JsonValue` is not accepted as a substitute for
   validating the runtime kind and payload.

## Validation gates

- Reject direct, mutual, generic, cross-module, and structurally guarded alias
  cycles with deterministic source diagnostics.
- Accept acyclic aliases, including generic aliases, and preserve transparency
  in type equality and assignability tests.
- Accept recursive nominal declarations through dynamic arrays and pointers.
- Require exhaustive enum matches and type payload bindings against the
  selected variant declaration.
- Reject direct, mutual, optional-wrapped, alias-mediated, and generic-growing
  nominal inline-size cycles; accept pointer/array-broken recursion and finite
  nested generic values.
- Define field offsets, alignment, and byte sizes together with the value ABI.
- Migrate JSON ingress, egress, and representative application call sites, then
  run the full semantic and serialization suites.
- Do not infer a startup or runtime performance improvement from these rules.
  Measure the ordinary product path against the fixed equivalent Node workload.

## Sources

- [The Go Programming Language Specification: types and recursive types](https://go.dev/ref/spec#Types)
- [Go type construction and cycle detection](https://go.dev/blog/type-construction-and-cycle-detection)
- [The Rust Reference: types and recursive types](https://doc.rust-lang.org/reference/types.html)
