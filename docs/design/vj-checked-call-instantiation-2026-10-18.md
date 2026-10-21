# Checked call instantiation authority

Status: implementation contract, 2026-10-18. Portable template body transport
remains incomplete. This change removes a prerequisite source dependency.

The current signature-variable checkpoint passes its scoped checks, but all six
checked generic consumers still reject missing external callable authority. The
body publisher also omits generic arguments and receiver substitutions: the
instance collector reads those fields from `ASTCallExpr`, using a separate
whole-program call-fact index. A serialized body would therefore lose the
information needed to specialize its calls.

## Design and boundaries

Keep one checked expression structure as the call authority. Publish owned,
ordered own-type arguments, receiver variable/value pairs, and a callee identity
with the already checked target and signature. Static direct calls retain no
callee alias; member/indirect calls authenticate it against operand zero. Function and global summaries
use the same representation. Copying a summary or sealing a typed body copies
these vectors; it never borrows the AST's argument arrays or substitution object.
Type, symbol and expression identities still borrow the retained checked source
generation. They are not yet durable wire identities.

Reject incomplete argument arrays, null arguments, noncanonical or duplicate
receiver keys and incomplete call publication. Collection requires exactly the
target declaration's parent-key set, without foreign or extra canonical keys. Parameter argument values may
remain parametric until instance collection. Keep own arguments separate from
receiver arguments, including unused own arguments. Calls to indirect values,
host operations and enum constructors retain their existing lowering contracts.

Instance collection traverses checked call structures before callable values,
substitutes the copied arguments and publishes the usual concrete references.
Remove the collector's duplicate call-fact maps and all AST call-field recovery
from this boundary. Do not replace missing metadata with a source fallback or a
factory-created concrete instance. Preserve authenticated external export lookup;
missing portable template bodies must continue to fail before effects.

The selected design follows the separation of explicit typed operands from
syntax in [Rust MIR](https://rustc-dev-guide.rust-lang.org/mir/index.html).
Keeping AST reads or introducing a second generic evaluator would retain the
wrong authority. This is one implemented boundary, not full MIR/template parity.

## Lifetime, concurrency and failure

Publication occurs during semantic checking. Completed summaries are immutable;
instance collection consumes a private summary copy. Deferred lowering retains
the existing checked source generation and frozen instance view. No runtime,
GC, host effect, scheduler, cancellation or shutdown contract changes.

Missing or malformed call metadata fails collection before executable
publication. Allocation failure follows the existing compilation failure path;
no partially collected instance is executable. There is no new shared mutable
cache or concurrent publication. No artifact layout change is justified until
this source-owned product receives the complete portable codec.

The first guarded product test exposed an additional owning defect: global
initializer collection consumed checked summaries, but initializer CFG lowering
still used AST call metadata. Seal initializers through `CheckedTypedBody` too,
with an explicit initializer declaration owner and indexed root expression.
Semantic completion binds each initializer summary to that declaration; sealing
rejects swapped sibling summaries, including same-type global declarations.
Each initializer record retains its immutable sealed body. Both initializer CFG
lowering and its deferred lambdas borrow that same body while the retained
generation owns its identities. Function owners and initializer owners are
exclusive; reject a mismatched root/owner rather than synthesizing a function
AST or installing a summary-shaped fallback. This broadens the necessary
implementation boundary, without changing the runtime or artifact wire format.

## Migration and acceptance

1. Publish call instantiation metadata at both semantic expression publication
   sites and validate it at typed-body sealing and collection.
2. Switch function and initializer discovery to checked structures and remove
   the old call-fact indexes from the collector.
3. After semantic checking, poison the AST call target, signature, generic array,
   receiver substitution and callee fields. Ordinary collection and execution
   must still obtain the original concrete instances. Include phantom arguments,
   nested generic calls, recursion, global initializers and generic receivers.
4. Mutate the checked record itself and require explicit rejection. Retain an
   unmodified passing control and verify sealed copies own their argument lists.
5. Run guarded Fast/Safe product and database checks, source/program/AOT generic
   regressions and current representative services. Reacquire the six required
   portable-template failures without treating them as acceptance.

Backend services and automation benefit from portable specialization metadata;
agents gain one inspectable failure boundary. Placement is compiler checked-body
core. Complexity is two small owned vectors per call and validation, offset by
retiring duplicate call indexes. Runtime improvement, final-condition closure,
major-blocker closure and Node ratios remain unknown/unproven.
