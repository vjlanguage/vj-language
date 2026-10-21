# Sealed declaration construction authority

Decision before implementation. This replaces post-lowering declaration ownership
rediscovery with a package-owned checked catalog. Independent package identities,
package-owned executable lowering and template transport remain unfinished; this
step does not close B2 or an original final condition.

## Baseline and comparison

The logical-global checkpoint proves binding transport while the required source
diamond still fails after19 supporting commands. Source function binding rebuilds
an AST-to-module index after lowering. No immutable package declaration inventory
exists at the point when executable instance discovery starts.

[Rust stable identifiers](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation-in-detail.html#a-question-of-stability-bridging-the-gap-between-compilation-sessions)
separate persistent declaration identity from session-local numeric IDs. VJ adopts
the separation of declaration authority and physical body placement. VJ's selected
initial key is generation-bound: exact canonical module path, own source SHA256,
declaration kind and source offset. Editing that source invalidates its declaration
keys. It does not promise Rust's across-edit DefPath stability. Incoming importers,
AST addresses, module traversal indices and executable instance counts are excluded.
[LLVM global declarations](https://llvm.org/docs/LangRef.html#global-variables)
remain the model for later typed definition/import linking, already implemented.

Rejected alternatives: add another post-lowering eligibility cache; infer owners
from names; change only package hashes; slice functions out of mixed data owners.
The existing mixed executable owner remains explicitly unaccepted until complete
package lowering replaces it.

## Boundary and invariants

The sealed PackageTypedProduct owns one declaration inventory for local source
packages, before any ordinary executable lowering. Each record names one exact
AST declaration, checked module/package membership and full declaration digest.
Each package has canonical module/declaration order and an explicit global
initializer declaration inventory. This inventory does not authorize execution
order; the existing checked graph still owns dependency initialization order. Generic function and
nominal declarations stay template authority, independent of concrete uses.
Exports and nested modules are traversed structurally; method declarations retain
their enclosing declaration. Imported executable modules contribute no new local
AST definitions. Local aliases cannot invent declaration records.

Build vectors and AST-pointer lookup indexes privately. Reject missing checked
programs, malformed children, duplicate canonical AST ownership or duplicate digest
keys before sealing. Publish catalog/index by move only after all allocations.
The semantic product owns catalog storage; AST/module pointers borrow its existing
loader/semantic lifetime. No catalog pointer enters runtime tables or wire images.
Source publication copies package/global identities and authenticates the exact
graph analyzer against the catalog. Immutable sealed reads require no locks;
reset and construction are exclusive compiler-session operations. Failure leaves
no sealed partial plan; allocation failure propagates through existing boundaries.

GlobalID uses a domain-separated digest derived from the full declaration identity.
FunctionID traversal counters are not relabeled as stable instance IDs: canonical
argument and lambda instance keys remain required migration work. Package identities
still include importing closure input until complete package plans replace that
owner. No runtime, scheduler, GC, cancellation or fallback contract changes here.
No wire-layout compatibility adapter is introduced; fresh producer identities and
current source invalidation rules apply.

## Migration and acceptance

Seal declaration records with the semantic product, consume that exact authority
in ordinary source binding and remove the duplicate AST ownership walk. Validate
known/missing declaration lookup, canonical package grouping, template/method/nested
membership, same-source stability under different importing entry points, own-source
mutation invalidation, initializer order, and reset lifetime. Run Fast/Safe core,
ordinary semantic/artifact/application/promotion controls and the original shared
source gate on the current producer. Its remaining failure stays visible.
Allocation/concurrency coverage must be stated exactly; existing tests are not an
automatic proof of all new catalog allocation boundaries.

Backend/automation benefit is inspectable package declaration/initializer authority.
Agent benefit is one owning catalog and precise missing-membership diagnostics.
Placement is compiler semantic package construction. Complexity is one immutable
record per declaration, one package inventory and one lookup index; startup/memory
cost and expected improvement remain unknown until measured. No Node comparison or
completion percentage is authorized by this design.
