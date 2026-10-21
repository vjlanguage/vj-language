# Imported callable signature ownership

Status: contract recorded before implementation; repair qualification pending.

## Baseline and root

The exact current Fast/Safe producers fail the foreignBoundValue source and
provider build with an Item/Item mismatch. The factory witness variant fails
execution-instance signature consistency. Removing an unused local Item, using
a namespace call, or returning a foreign alias makes the source control pass.
Evidence: docs/plan/evidence/nominal-binding-attribution-20261019T030954Z.

The indexed named-import path calls semantic_build_imported_function_type with
no owner. Its closed-shape attempt correctly declines nominal names, but then
falls through to caller-scope annotation resolution and caches a concrete yet
incorrect signature. Later canonical-owner publication cannot repair checked
body facts already formed with that signature.

## Design comparison

Rust ties names to declarations in their lexical scope:
https://doc.rust-lang.org/reference/names/scopes.html . Go's go/types retains
canonical function origins and package objects:
https://pkg.go.dev/go/types#Func.Origin . These support retaining a definition's
checked signature rather than interpreting its annotation in each importer.

| Design | Disposition |
| --- | --- |
| Relax nominal equality or execution-instance agreement | Reject; hides conflicting checked facts |
| Add a caller-specific nominal signature cache | Reject; preserves incorrect ownership |
| Reuse checked definition signature; restrict ownerless construction to closed shapes | Select; one declaration owns its signature |

## Invariants and boundaries

- Indexed binding uses the exact declaration and canonical defining module, not
  the facade or local alias, when a ready checked owner exists.
- Ownerless construction may resolve only closed structural shapes. An unresolved
  nominal/generic annotation declines indexed binding before publishing symbols
  or populating signature caches; ordinary checked import admission resolves it.
- No new loader, runtime, selector or compatibility adapter is introduced.
- Canonical signature pointers borrow the existing loader-generation lifetime;
  importer teardown never frees or mutates the definition's type graph.
- Compilation remains within the existing session concurrency contract. No new
  shared mutable state or cache lifetime is introduced.
- Missing ownership uses normal import admission and its existing errors before
  effects/publication. It never weakens admission or retries a rejected artifact
  through source. Strict nominal and concrete execution-signature checks remain.
- Wire formats, runtime roots, GC, tasks, effects and cancellation are unchanged.

## Acceptance and migration

Add maintained cases for same-name foreign value forwarding and a factory
witness inside a generic body. Record red results on the unchanged producer.
Then qualify source repeats, provider program/interface, checked consumption,
program and AOT replay, canonical identity, and invalid uncalled-body rejection
in Fast and Safe. Existing nominal, generic, composition and component gates
must remain passing for the new source generation. No Node comparison until
complete replacement correctness. Historical checkpoints remain historical after
source changes. A fix is scoped delivery, not final-condition closure.

This core semantic correction benefits backend/package composition and makes
agent diagnosis deterministic. It adds no public API or platform surface; its
complexity cost is an owner lookup plus an explicit fail-closed shape boundary.
