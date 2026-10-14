# Source representation ownership for C++ lowering

Status: implemented source contracts; partial product acceptance, five-strategy qualification pending.

## Current evidence and root boundary

The retained isolation runs in `cpp-conversion-isolation-2026-10-04` separate a
working imported generic box from failures in generic alias calls and nested
member access. The checked type graph assigns a distinct terminal partition to
every record descriptor, even when descriptors retain the same canonical source
declaration and instantiated arguments. Aggregate binding similarly allocates a
layout for each record node. The expression producer then mixes semantic
`type_equal` checks with separately bound graph/layout identities. This is an
identity ownership inconsistency; the exact failing conversion must still be
validated by the resulting ordinary source execution.

Multi-field enum schemas already have synthetic record nodes in the checked
source graph. Construction and matching cannot consume their bound layouts;
variant helpers correctly accept only a tag and one optional payload. Removing
arity checks or choosing another execution backend cannot repair that mismatch.

## Selected design and invariants

Source graph partition refinement will label nominal nodes by canonical source
declaration, payload alternative, exact schema labels and generic argument edges.
Field and payload edges participate in exact refinement, including recursion.
Distinct declarations never merge, and incompatible schemas never merge. Origins
are borrowed only during capture/admission, not retained as executable IDs.
Capture without canonical origins retains distinct nominal identities. Low-level
IR graphs retain their existing nominal terminal contract.

Aggregate binding uses the resulting canonical nominal representative for one
physical layout, including arrays of equivalent records. Complete semantic
checking and nominal origin authentication remain prerequisites to ordinary
runtime binding. The producer may treat a contextual conversion as representation
preserving only with equal captured type identities and matching scalar/layout
representation. This does not introduce a new semantic assignability rule.
Aggregate consistency checks use exact captured identity plus layout equality;
uncaptured low-level fixtures retain their existing semantic equality checks.

A temporary compile-owned variant payload table associates each source enum type
and tag with its synthetic payload layout. Constructors evaluate arguments in
source order, construct one record for tuple/record payloads, and pass that record
to the existing variant helper. Matching checks the variant tag before projecting
fields from that same record layout. Checked identifier/wildcard bindings are
supported through this shared table; unsupported pattern semantics still reject.
Struct shorthand patterns are normalized into arena-owned identifier nodes by
semantic checking. Their checked type/binding remains on the AST; stack-only
shorthand nodes and duplicate symbol-definition logic are removed. Allocation
failure records a diagnostic before admission. Executable CFG retains layout IDs
only. Source arenas and this borrowed table outlive lowering, while the value owner
retains layouts throughout execution.

Publication is one-shot in this change. Allocation failure aborts source lowering
before any user execution. No retained-session append behavior is claimed. Source
schema disagreement remains a failure, not a layout cast. Runtime tag/layout
validation remains unchanged. No new backend flag, fallback or runtime arity is
introduced.

## Alternatives and mature mechanisms

An alias-specific no-op branch without identity/layout proof would allow an
unchecked representation mismatch. Passing many fields directly to the variant
helper would conflict with the existing aggregate payload schema. Both are
rejected in favor of one type/layout owner and one payload record.

[Go alias unwrapping](https://raw.githubusercontent.com/golang/go/master/src/go/types/alias.go)
provides a real underlying type rather than assigning executable meaning to alias
display text. [Rust ADT metadata](https://raw.githubusercontent.com/rust-lang/rust/main/compiler/rustc_middle/src/ty/adt.rs)
retains definition and variant metadata separately from instantiated type arguments.
VJ adopts explicit definition/argument identity and shared variant field metadata;
it retains its checked CFG and value-store representation. Exact graph refinement
costs more than pointer comparison, but is bounded and replaces duplicate layouts.
No performance gain is assumed before equivalent application measurement.

## Migration and acceptance

First qualify canonical source graph equivalence and distinct/foreign declarations,
then bind shared physical layouts and the producer's representation checks, then
implement payload construction/projection using the shared table. Run the unchanged
imported generic/enum and inline-module scenarios through actual selected products,
plus database, recursive JSON and rejection-before-effects checks. Exercise all
five flags and repeat equivalent Node workloads after functional acceptance.

Backend/automation benefit: consistent generic and enum value transport. Agent
benefit: one explicit identity/layout/payload contract. Placement: compiler lowering
and runtime layout binding; no standard-library redesign or Rust/Cargo change.

## Scope callable ownership discovered during product acceptance

The unchanged inline-module fixture failed in `main` before reaching its enum body.
A fresh Native build with separated admission diagnostics proved that the failing
scope expression had no checked variant binding. Source tracing showed that
qualified namespace lookup returned the function type but discarded its binding;
call selection did not consume scope bindings, and lowering classified every
scope value as a variant. This is a callable identity publication defect, not an
enum representation defect.

The qualified lookup now publishes the selected symbol, scope checking retains it,
and ordinary overload selection consumes and updates that binding. Lowering uses
checked function identity for callable scope values; enum scope values continue
through their existing constructor contract. Host signature discovery includes
scope bindings. No spelling-based runtime lookup, new selector or fallback is
introduced. Correctness acceptance must use the same inline fixture and all five
products. Nested namespace and arbitrary first-class scope expression coverage
remain separate requirements until tested.

Source review additionally identified typed-but-unbound imported type static-member
and re-export function reconstruction branches. Their resolvers currently return
only a Type pointer. These require an explicit resolved symbol/type result and
imported ordinary-source fixtures; the inline fixture cannot establish that
coverage. They remain product integration work, not an accepted compatibility
exception. The current capture freezes source while testing the changed routes.
