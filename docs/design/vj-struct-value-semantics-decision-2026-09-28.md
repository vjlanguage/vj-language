# Nominal Struct Value Semantics

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Initial construction, read semantics, and checked host ABI construction implemented; mutation and generic initializer inference remain incomplete
Scope: Struct construction, static field checking, typed lowering, runtime identity, and host-owned values

## Problem

The replacement parser and declaration checker already recognize nominal
struct declarations, but the body checker rejected struct construction and
member access. The HTTP boundary needs ordinary typed request and response
records, and the JSON host already needs struct-shaped `JsonField` values.
Treating records as untyped objects would erase nominal identity and move
field errors to runtime.

## Decision

- A struct value carries its source declaration identity and named, owned
  field values. It is distinct from a dynamic `object` and from every enum.
- A struct initializer names fields. Every declared field must appear exactly
  once; unknown and duplicate fields are static errors. Initializer
  expressions are evaluated in written source order. The runtime retains the
  field names, so initializer order does not alter field selection.
- The checker resolves each initializer to the declaration's canonical field
  type and checks the complete reachable source graph before execution.
- Field reads are resolved statically against the receiver's nominal struct
  declaration. Runtime field lookup is a defensive check for malformed
  artifacts or invalid host values; it does not provide dynamic duck typing.
- Structs are immutable values in the implemented language subset. Field
  mutation, methods, embedded fields, and field defaults are not currently
  part of the replacement contract.
- A generic struct initializer may use type arguments supplied by an expected
  nominal type. Inference of missing type arguments from field expressions
  remains unsupported and must fail static checking.

## Implementation boundary

`TypeDefinitionTable` lowers named field types with the nominal type's generic
substitution. Body analysis validates field presence, uniqueness, names, and
types. Typed HIR carries the resolved declaration and source-ordered field
initializers. Typed CFG has explicit struct construction and field-read
operations. The runtime stores declaration identity, generic type arguments,
and owned named values;
task/closure/cell root traversal and host-event ownership checks descend into
struct fields. The JSON host continues to accept only its explicit `JsonValue`
contract; an arbitrary nominal struct is not silently treated as JSON.
Host adapters may construct only nominal structs declared by a linked external
type key. Construction validates the exact field set and each value against
the linked layout, then stores fields in canonical layout order. Session-local
declaration and generic argument identities come from the linked `TypeStore`;
host code cannot invent them.

The current runtime representation is a correctness boundary, not a selected
performance ABI. Profiles and equivalent workload measurements must precede
any representation change.

## Mature implementation evidence

- **Go:** structs are named-field products; keyed composite literals select
  fields by name, and fields in one struct must be unique. The replacement
  adopts nominal identity, explicit field selection, and static uniqueness
  checks. It intentionally does not copy Go's zero-value omission rule because
  VJ has not selected a universal zero-value policy. See the official [Go
  specification](https://go.dev/ref/spec#Struct_types) and [`go/types`
  struct implementation](https://go.dev/src/go/types/struct.go).
- **Rust:** struct expressions may list fields in any order while producing
  one value of the declared nominal type. The replacement adopts order-
  independent field selection while preserving source evaluation order, and
  keeps runtime declaration identity explicit. It does not copy Rust layout or
  ownership guarantees into a dynamic interpreter. See the [Rust Reference on
  struct types](https://doc.rust-lang.org/reference/types/struct.html) and
  [struct expressions](https://doc.rust-lang.org/reference/expressions/struct-expr.html).

## Invariants and failure modes

- Each checked initializer maps one-to-one to the declared field set.
- Field expressions run in source order; later execution may not reorder
  observable host calls or failures.
- A field read receiver must have a nominal struct type and the field must
  exist on that declaration.
- Runtime values preserve their nominal declaration through local storage,
  calls, returns, async spills, and owned host messages.
- A malformed runtime receiver or missing field produces a runtime error;
  it cannot be converted into a success-shaped null value.
- Struct fields cannot contain interpreter-owned handles in a host event
  value unless a future explicit callback/handle contract allows them.

## Validation and remaining work

End-to-end tests construct a struct with fields written out of declaration
order, read fields through checked member access, verify generic runtime type
identity, and run a generic struct through cold-source and validated-artifact
paths. Negative checks cover missing, unknown, duplicate, and mistyped fields
and duplicate field declarations. A host ABI test also verifies canonical
field order and rejection of a mistyped field. Still needed before using
records in `std.http`: nested structs and arrays, async spills, construction
through the actual HTTP event producer, and corrupted artifact rejection.
