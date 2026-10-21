# Canonical dependency bindings in decoded checked bodies

## Confirmed cause and design

The external-template-construction generation qualifies six portable consumers
but an ordinary generic function calling std.io.print fails before effects.
Decoded body projection retains its own canonical symbols, while a nonlocal
reference becomes a copied Symbol without definition ownership. The existing
export relocation map correctly rejects that copy.

Recover the original canonical binding in the decoded-body producer. One
immutable reference scope per compiler indexes actual checked source/package
declarations by retained declaration identity. Materialization resolves nonlocal
rows through that scope before the ordinary collector sees them. It must not
guess an owner by name, relabel copied symbols as imports, bypass export
admission or introduce another runtime/lowering path.

The separation between cross-crate metadata and compiler-owned definitions in
the [Rust compiler guide](https://rustc-dev-guide.rust-lang.org/backend/libs-and-metadata.html)
informs this choice. For VJ, serialized rows describe a reference; the current
checked compilation closure supplies its canonical compiler binding. This is
a design inference, not a performance or equivalence claim.

## Invariants, lifetime and failure

Only compiler-admitted graph nodes can contribute candidates. Package candidates
require exact reader-published declaration and Symbol membership, canonical type
table agreement, module-path mapping and generation. Source candidates require
their completed declaration catalogue and the graph's exact semantic owner.
Ambiguous identities reject. Resolution requires the exact retained declaration
identity, kind, module generation, canonical path, overload, effects and semantic
type agreement. A compatible signature or spelling cannot authorize a target.

Named imports preserve caller-local spelling separately from definition linkage.
After exact declaration admission, reference agreement compares each side's
effective linkage (explicit link name, otherwise declaration name). It does not
require the local alias to equal the defining name. Keep serialized local names
as provenance; do not rewrite them or use them to discover a definition. The
ordinary `print as emit` provider reproduces the prior over-rejection. Require
that case alongside a mismatched-linkage rejection before qualification.

The field-specific ordinary reproducer also confirms signature disagreement.
The named-import path calls `semantic_imported_owner_type` for functions, but
that helper previously excluded every non-type export, forcing a second type
graph from synthesized syntax. Admit the exact canonical function declaration
there and borrow its checked type. Likewise, imported effect publication must
prefer that same exact declaration in its admitted owner instead of replacing
its effects through an incomplete standard-library category table. Keep strict
signature and effect agreement in decoded reference resolution. These changes
belong to compiler import publication, share the loader lifetime, add no new
capability, and require the ordinary named-import and re-export regressions.

An additional ordinary provider with a private overload before the exported
string overload fails even from source: named import `write` retains disagreeing
call signatures. Canonical import publication must select the exact exported
declaration within the owner's overload chain, never its name lookup head or a
compatible signature. Preserve its overload index along with type, effects and
host metadata. Use the same exact declaration helper for linkage, effects and
owner-type publication. Require this private-first generic dependency scenario
through source, checked source and both artifact modes; never treat correct
rejection of this legal program as successful acceptance.

Source Symbols can precede final graph-owner annotation. For those candidates,
canonical ownership is proved by the admitted module analyzer's exact completed
declaration-catalogue record and Symbol membership; a null `definition_owner`
alone is neither authority nor a reason to reconstruct the signature. Packed
candidates continue to require their exact published definition owner. A
conflicting nonnull owner rejects. This uses the existing source ownership
boundary and does not mutate a candidate merely to satisfy the lookup.

After the source ownership fix, the private-first reproducer passes source but
fails its checked dependency: the external registrar visits scope-name heads
only, omitting the authenticated exported overload behind a private head.
Enumerate each canonical overload in that existing registrar and require the
same package export lookup for each member. Do not alias the head to another
entry or authorize a function absent from the authenticated export index.

External graph nodes close over already admitted cached owners referenced by
their decoded declaration rows. This adds binding ownership, not invented
initialization edges. The provider's admitted module graph still owns effect
ordering and reachability. No source is reopened or parsed to recover a missing
binding. Missing owners fail closed when the reference is required.

The scope is private, immutable and noncopyable; projected bodies retain it.
Its canonical Symbols and Types borrow the existing loader/compiler generation,
which must outlive collection and deferred lowering. Materialization caches
cannot cross scope identities. Publication stays under the collector's existing
body mutex; no mutable global registry or new concurrent owner is introduced.
Failed resolution publishes no executable body. Local slots retain the existing
metadata projection. Serialized host numbers still grant no capability;
declaration-free compiler-host binding remains a separate, unqualified boundary.
The existing scheduler, GC/roots, ownership, cancellation, fallback and shutdown
contracts are unchanged.

## Acceptance and placement

Require the original generic dependency-print scenario in Fast and Safe, plus
an application that imports only its provider and validates the returned value
through a provider verifier. Source, checked source, program and AOT must
produce HOST/DONE; artifact replay must not enter source compilation. Add
the provider-only variant with a renamed named import. Add
same-signature declaration retarget, generation/type mismatch, foreign scope and
copied canonical-symbol rejection controls. Requalify the six portable consumers,
product/database, representative re-exports/diamond and backend services.

This compiler/package mechanism supports backend and automation libraries that
call dependencies from generic bodies. Complexity is one shared declaration
index and authenticated binding restoration in the existing body producer.
No new language API, selector, execution AST, runtime or wire schema is selected.
Expected speedup remains unknown. Complete host/private/nominal/outer-binder,
invalidation, lifecycle and tier acceptance remain required beyond this scope.
