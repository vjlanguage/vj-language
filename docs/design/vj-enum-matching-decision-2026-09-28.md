# Enum Matching Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Parser, name resolution, body checking, typed HIR, CFG, and interpreter support implemented; JSON standard-library migration remains pending
Scope: Exhaustive source-level inspection of closed nominal enums

## Decision

VJ uses `match` as the single source construct for inspecting closed enum
values. The initial supported patterns are enum variant patterns with positional
payload bindings, `_` payload discards, and a wildcard arm. Nested patterns,
guards, or-patterns, and matching non-enum scalar values are not part of this
first semantic slice. These features can be considered independently after the
core enum contract is implemented and exercised by the standard library.

Example:

```vj
func jsonKind(value: JsonValue) -> string {
    match value {
        JsonValue::Null => { return "null"; }
        JsonValue::Bool(flag) => { return "boolean"; }
        JsonValue::Int(_) => { return "number"; }
        JsonValue::Float(_) => { return "number"; }
        JsonValue::String(_) => { return "string"; }
        JsonValue::Object(_) => { return "object"; }
        JsonValue::Array(_) => { return "array"; }
    }
}
```

Every match arm names a variant belonging to the scrutinee's exact nominal enum
declaration. The number of payload patterns must equal the variant's declared
payload count. A binding receives the corresponding declared payload type and
is immutable, local to that arm, and initialized only on that arm's entry. `_`
discards one payload without creating a binding. A wildcard arm covers all
variants not explicitly listed. Without a wildcard, every declared variant
must appear exactly once; duplicate or unreachable variants are errors.

The scrutinee is evaluated exactly once before dispatch. Since supported enum
variant patterns are disjoint and duplicate patterns are rejected, source arm
order cannot affect selection. CFG lowering uses the variant ordinal to select
the corresponding arm directly. Runtime dispatch compares enum declaration
identity and variant ordinal, then makes the selected payload available to that
arm. A checked CFG carries the resolved declaration and ordinal; runtime
source-name lookup is not allowed. Invalid enum representation is a runtime
invariant failure, not a fall-through to a different arm.

## Pipeline ownership

- The parser owns the match/arm/pattern syntax and source spans.
- Name resolution resolves each variant pattern to a stable enum declaration
  identity and ordinal; payload names receive arm-local binding identities.
- The body checker checks the scrutinee's nominal enum type, variant ownership,
  payload arity, exhaustiveness, and arm-local payload types before execution.
- Typed HIR stores resolved variant identities and typed payload bindings. Later
  phases do not inspect source spellings.
- CFG lowering evaluates the scrutinee once and emits a dense variant-indexed
  dispatch table plus payload extraction into arm-local bindings.
- The interpreter validates the runtime enum identity and ordinal and copies
  the selected payload values into the checked bindings.

All arms must be checked, including unreachable arms. No initializer or host
effect runs unless the entire compilation graph passes static checking and CFG
lowering.

## Evidence from Rust

Rust enums define nominal types and constructors that can both create and
pattern-match values. Rust `match` checks that patterns cover all possibilities,
and variables bound by a pattern are scoped to the selected arm. VJ adopts these
three mechanisms—nominal variant identity, exhaustiveness, and arm-local payload
bindings—because together they permit safe inspection without erasing a tagged
value to `any`. VJ does not copy Rust's ownership binding modes, guards, nested
pattern grammar, or full pattern matrix algorithm in this initial slice.

The cost is a new control-flow construct across the compiler pipeline and
explicit runtime discriminant/payload operations. This is the right cost for
the target because recursive `JsonValue` must be constructible, inspectable,
and serializable as a nominal type.

Source: [Rust Reference: match expressions](https://doc.rust-lang.org/reference/expressions/match-expr.html),
[Rust Reference: enumerations](https://doc.rust-lang.org/reference/items/enumerations.html).

## Migration and acceptance

1. Parse match statements and enum/wildcard patterns with precise spans.
2. Implemented: resolve patterns to enum declaration identity and variant
   ordinal, with arm-local payload binding identities.
3. Implemented: reject non-enum scrutinees, foreign variants, wrong payload arity, duplicate
   variants, and non-exhaustive matches without a wildcard.
4. Implemented: accept wildcard-complete matches and exact exhaustive matches;
   type each payload binding from the enum declaration, including generic
   substitutions.
5. Implemented: lower and execute matches with single scrutinee evaluation,
   variant-indexed dispatch, and correctly typed payload values.
6. Test errors in uncalled functions to preserve complete static checking.
7. Migrate recursive `JsonValue` ingress and egress to enum construction and
   matching, including nested arrays and explicit `Null`.
8. Run the ordinary replacement CLI and equivalent application tests before
   replacing the legacy standard-library owner.

This decision establishes no startup or throughput improvement. The matching
implementation and JSON migration must be followed by the fixed workload
benchmark; performance remains `Unknown` until measured.
