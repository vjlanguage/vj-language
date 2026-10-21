# Nullable checked conversions across generic packages

## Reproduced boundary failures

The generation-lease Fast product passes recursive and default-parameter private
helpers through source, checked provider, program and AOT. A generic helper taking
U? rejects a non-null T argument after successful semantic checking because no
contextual conversion was retained. Introducing an explicit T? local reaches a
second failure: optional injection compares stack copies through the frozen
instance type view. That view rejects unseen addresses. A concrete nullable helper
called from a nongeneric body passes the same full package pipeline.

Raw commands, inputs, producers and failures are retained under
`docs/plan/evidence/package-composition-probe-20261018T142828Z/`.

## Comparison and decision

Clang represents implicit semantic conversions explicitly and separates immutable
canonical types from qualifier views. See the official
[Clang internals manual](https://clang.llvm.org/docs/InternalsManual.html#the-ast-library),
including ImplicitCastExpr, canonical types and QualType. VJ will preserve its
existing sealed conversion records and canonical instance graph. It will not
introduce another qualifier representation or infer conversions in the VM.

After generic parameter binding and the existing compatibility check, retain the
accepted actual-to-parameter conversion at the argument use. If a conversion chain
already exists, its final target is the next source; identical types add no record.
Do not recheck arguments or replace their source expression type.
Refresh the existing checked expression fact when the chain changes, so its
conversion records and discovery roots are published together. Updating only the
AST leaves the earlier sealed body snapshot unchanged and is insufficient. Collect
conversion source/target discovery roots before the publication refresh path can
return; signature reachability alone does not prove this direct root obligation.

Separate checked-instance resolution from pure structural equality of resolved
types in the CFG owner. The immutable resolved graph already owns its children.
Nullable injection/narrowing may compare temporary qualifier views structurally,
but must never submit their addresses to the frozen instance lookup. Preserve
flags, nested nullability, nominal identities and existing layout checks.
The same rule applies to coalesce completion. A strengthened existing-context
control must read the optional payload and require its value to be 7, alongside
the numeric conversion result 9.0. Presence alone is insufficient. The retained
Fast/Safe coalesce failures are additional instances of this same frozen-address
root, not another repaired-root count.

## Invariants and lifetimes

- Compatibility remains semantic authority. Invalid arguments fail before effects
  and before artifact publication; the CFG must not accept unrecorded coercions.
- Each retained conversion chain is ordered and type-contiguous. Repeated identical
  context does not append another conversion.
- Resolution uses only source-generation-owned types; concrete graph comparison
  does not mutate the graph, register pointers or cache temporary addresses.
- Temporary qualifier views live only for synchronous comparison. No pointer to
  them escapes into checked bodies, artifacts, deferred lowering or runtime state.
- Every tier consumes the same resulting checked CFG and existing Optional
  operations. Value representation, roots, GC, scheduler, effects, cancellation,
  shutdown and concurrency protocols are unchanged.
- Missing facts, incompatible types, mismatched optional identities or unresolved
  graphs reject. There is no legacy fallback or alternate execution selector.

## Migration and acceptance

Keep the original failed inputs and exact old products as RED evidence. Add
maintained recursive, default, direct nullable, explicit nullable-local and concrete
nullable-owner controls. Check exact HOST/DONE output, defining-package instance
identities, checked-provider admission, authenticated program/AOT replay without
source reentry, and uncalled-invalid-body rejection. Require Fast and Safe, then
requalify affected product/database and actual service/promotion/cancellation gates.
Add negative wrong-payload and nullable-to-nonnullable controls before claiming
semantic rejection coverage. Any further failure remains open; this change alone
cannot close G4/G5 or justify performance comparison.

The benefit is composable optional inputs in backend and automation packages.
Complexity belongs to semantic checking and checked CFG lowering; no new language
feature, standard-library API or platform integration is needed. Agent repair is
supported by explicit conversion records and reproducible before/after fixtures.
Expected performance improvement remains unknown.
