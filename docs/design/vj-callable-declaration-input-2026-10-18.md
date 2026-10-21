# One callable declaration input for instance construction

## Measured boundary and design choice

The sealed indexed-topology checkpoint has six required portable consumers and
zero passes. All six stop at the concrete external-callable export index before
template instance construction. The ordinary pack reader already retains checked
declaration rows, canonical binder types and indexed bodies. The instance collector
instead obtains binders and their arity from a source analyzer and AST function.
This is an architecture gap, not an execution cost measurement.

Rust's [monomorphization collector](https://doc.rust-lang.org/stable/nightly-rustc/rustc_monomorphize/collector/index.html)
distinguishes locally instantiated functions from upstream linked functions.
Apply that distinction to VJ's existing collector: concrete linked exports and
checked templates have different admission obligations, but must share instance
and lowering contracts. Do not infer template identity from exported names,
argument occurrences, reconstructed paths or executable export positions.

First replace the collector's repeated source binder reconstruction with one
admitted callable declaration record. Source checking and admitted semantic-pack
rows provide that same record. It contains a checked signature, ordered canonical
outer-to-inner parameter variables and the own-parameter count. These remain
declaration binders even when an instance signature substitutes their uses.
Keep the external execution gate closed until decoded body materialization and
the existing construction owner can consume the complete input. Declaration
admission is not executable admission and earns no portable-consumer pass.

## Invariants, lifetimes and failure

Source admission requires a completed checked declaration in its source graph,
an equivalent canonical checked signature and exact declared binder identities;
the existing explicit installed-concrete-owner case remains non-generic. Only
that producer may read AST parameter metadata. Package admission requires exact
symbol and declaration membership in the loader's retained body store, consistent
symbol/declaration signature rows, in-range type references and matching ordered
canonical binders. A same-named or copied symbol has no membership. Complete
outer-to-inner parameters must be unique, canonical Type variables, and their
own suffix must equal the signature's declared binder vector. Missing, reordered,
duplicated, non-variable or foreign references fail before instance publication.

The record owns its parameter vector and borrows Type/Symbol identities from the
existing source graph or loader/TypeContext generation. It cannot outlive those
owners. There is no new arena, synthetic execution AST, scheduler, runtime,
fallback tier, GC root, effect, cancellation or shutdown protocol. Collection is
single-owner before publication; deferred consumers retain the existing compiler
owner and immutable record. Failure does not mutate a declaration or type table.
There is no source recovery for a failed package binding.

## Migration and acceptance

Use the admitted record in ordinary instance parameter checking and both own-
arity decisions; remove the old parameter cache/reconstruction from the collector.
Verify source and ordinary package-read records for real generic, phantom,
nullable/default and concrete declarations, including after producer destruction.
Reject copied symbols, declaration/signature retargeting and binder corruption.
Requalify applicable product/database Fast/Safe tests on frozen source identities.
Preserve the six portable consumer failures and performance unknowns. Next,
materialize authenticated indexed body rows into the same lowering input and
register template instances under the existing construction owner; only a real
consumer result can close that exit.

Backend/automation benefit: portable checked dependencies with preserved generic
semantics. Agent benefit: one inspectable binder contract with explicit rejection
causes. Placement: internal checked compiler admission, with no public language
API. Complexity cost: one value record and two producer admissions replacing the
collector's source-specific parameter cache. Expected speedup and effort remain
unknown; no Node comparison is permitted at this stage.
