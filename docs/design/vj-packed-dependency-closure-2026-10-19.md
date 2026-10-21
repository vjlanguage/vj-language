# Packed semantic dependency closure

Status: implemented in working source; build and runtime qualification pending.
The contract below was defined before implementation. Current-product diagnostics
establish the baseline failures; syntax checks and review grant no repair credit.

## Baseline and attribution

The Fast/Safe products qualified by the applied nominal identity checkpoint execute
a legal imported nominal constraint in source mode, publish its provider program
and interface, then reject checked-provider consumption because the foreign record
has no admitted canonical declaration owner. The type-only variant contains no
foreign function. A profile confirms that the semantic pack decoded foreign.vj;
the consumer's checked package member trace omits it. Raw evidence is in
`docs/plan/evidence/cross-module-nominal-probe-20261018T164149Z`.

`CheckedCompilationGraph::admit` expands packed owners through function export
bindings and body-catalogue declaration rows. A nominal referenced only through a
type argument/constraint is not necessarily a declaration row in that catalogue.
Pack loading restores import spellings but does not restore their canonical
`VJImportDecl::resolved_module` edges. Thus loaded metadata and the admitted owner
graph disagree. Keep nominal authentication strict; a resolvable pathname alone
cannot authorize a declaration.

Separate source failures remain: adding an unused same-name local record to an
otherwise passing foreign-value fixture causes an Item/Item argument mismatch.
The control differs only by that declaration. A related validated factory-call
variant fails concrete call-signature consistency during execution-instance
construction. These are not proven fixed by dependency closure and must remain
separate observations until their owning binding paths are attributed.

## Mature implementation comparison

Go's [package import metadata](https://go.dev/src/go/types/package.go) retains
dependencies supplying referenced package objects even when loaded from export
data. Rust's [crate metadata](https://rustc-dev-guide.rust-lang.org/backend/libs-and-metadata.html)
retains types/items and dependency/version identities separately from whether a
particular function is emitted or invoked. The applicable principle is that
semantic ownership follows checked dependencies, not executable call discovery.
These references are design inputs, not delivered VJ progress.

| Option | Consequence | Disposition |
|---|---|---|
| Relax nominal owner checks | Unadmitted metadata can grant nominal authority | Reject |
| Force a function call or reopen source | Changes the application or revives source hydration | Reject |
| Admit every cached module or global pack type | Broadens ownership beyond the checked dependency closure | Reject |
| Preserve the checked dependency graph in semantic packages | Nominal-only and re-export dependencies retain canonical owners | Selected direction |

## Contract before implementation

1. One checked generation owns the semantic dependency graph. Source and packed
   entry points consume the same canonical owner relation, including imports,
   re-exports and nominal dependencies; callable discovery cannot define it.
2. Bind each retained dependency to the admitted module/package generation and
   manifest resolution. Names, source offsets and load order alone are insufficient.
   Determine the exact persistent edge schema before changing the wire format;
   use one new format version if required, without a permanent compatibility path.
3. Hydration resolves owner edges against unpublished candidate modules or exact
   authenticated existing owners. Validate the entire publication before exposing
   new bindings. Never patch an accepted owner's graph through a consumer alias.
4. Bound node/edge counts and cycles. Canonical module deduplication must preserve
   distinct generations and reject conflicting identity rows deterministically.
5. Borrowed source/module pointers live only within the loader/compiler generation.
   Persist identity data, never arena addresses. Runtime packages retain their
   existing owned tables; no new scheduler, GC, value or fallback owner is introduced.
6. Semantic admission must not execute imported initialization or host effects.
   Existing source-order and initializer-once rules remain authoritative. Do not
   change cancellation, task, root, shutdown or deoptimization contracts.
7. Missing or conflicting dependency proof rejects before user effects and artifact
   publication. Existing producer/dependency invalidation remains the migration
   boundary. A rejected package cannot fall back to source or a legacy runtime.

## Acceptance and migration

### Acquisition identities and storage

Current ordinary matrices authenticate program manifest sidecars as inputs, beside
source, package manifests, programs and semantic interfaces. A declared output's
sidecar is an output too, not a frozen input. Producer/checker identities are
captured before copying; each retained snapshot and its unchanged source must
match that identity. APFS uses COW clones rather than repeated physical producer
copies. Other platforms retain the prior copy implementation with the same byte
checks. This changes evidence acquisition only, with no runtime selector or
semantic oracle change. Earlier acquisitions lacking sidecar authentication remain
historical; do not claim stronger provenance retroactively. Backend/automation
behavior is unchanged; agents gain reproducible proof within the declared storage
budget. Real command matrices, not snapshot helper success alone, qualify behavior.

### Named import edges retain the imported facade

The first installed Fast product passes type-only, constraint, alias and explicit
foreign-value matrices, but checked-provider re-export/diamond membership omits
the intermediate facade modules. Their declarations execute correctly; strict
package membership rejects the incomplete graph. The indexed named-import
admission loop assigned its static edge from each symbol's terminal declaration
owner, overwriting the imported module selected by canonical module resolution.
Source and checked-provider closures therefore differ.

Keep these identities distinct: a symbol binds to its canonical declaration owner;
an import edge binds to the canonical module actually imported, even if all names
are re-exported. Validate that module's readiness before publishing the edge.
Do not reconstruct it from names during loading or weaken the membership oracle.
This preserves facade context invalidation, transitive dependencies and ordered
initialization. Existing graph cycle/owner checks remain authoritative. The change
belongs to indexed semantic admission, not the pack codec or runtime. Its lifetime
and failure publication contract remain those of the existing checked edge table.
Acceptance requires the unchanged strict re-export/diamond matrices and actual
initializer, re-export, package invalidation and application regressions on new
Fast/Safe products. No completed repair is credited before qualification.

The first edge correction passes re-export and diamond matrices but regresses the
unchanged explicit-value control: unconditional edge publication duplicates an
edge already recorded by ordinary admission. Indexed admission must publish an
edge only when it actually handles an indexed binding, as before. Resolve/check
the canonical facade on the first such binding and retain it for the whole import;
imports handled entirely by the ordinary path must not publish a second edge.
Do not add graph deduplication to hide duplicate ownership publication.

### Compiler capability edges

The first actual v20 standard-library publication rejects `std/clock.vj`'s edge
to `/__vj_intrinsic__/clock.vj`: the compiler-owned virtual provider has no
relocatable package path. Source graph checking is correct; treating a compiler
capability as a file-package row is not. Raw failure attribution is retained in
the resumed qualification cohort. This is not permission to drop ordinary imports.

Compiler providers already have an independent authority: exact registered virtual
owner/source, immutable compiler producer identity, checked context generation,
and body catalogue host identity/signature/effect validation. Persisting their
wrapper AST as another package would duplicate that authority and reopen source
hydration. Inventing a second package resolver for virtual paths is rejected.

Validate every checked edge's owner and context first. A provider recognized by
the existing `module_compiler_intrinsic_owner` proof is represented by that compiler
capability contract, not by a relocatable module row. The importing module's
context hash already includes its static intrinsic edge and generation. Every
ordinary std, project and declared-dependency module still requires its retained
identity/generation row. A virtual spelling alone, modified wrapper source or
unknown provider grants no exception. Host catalogue validation and exact producer
compatibility remain mandatory at publication/loading. No new runtime owner,
fallback, selector, ABI or format variant is introduced.

Acceptance includes the ordinary complete standard-library install, existing host
forgery/signature tests, all new nominal dependency fixtures and applicable
source/program/AOT service and initialization gates. Until these pass, the earlier
component-only pass does not qualify dependency publication or installation.

### Selected wire and publication boundary

Semantic pack version 20 adds one ordered dependency table per module after its
body catalogue. A row contains the relocatable module identity and its 64-digit
checked context identity. Source rows come from checked static edges, including
re-exports; republished packed rows retain the same proof through the loader's
admitted identity mapping. Repeated targets coalesce at first occurrence only
when their generation proof agrees. Both publication and decoding enforce one
package-wide limit of 2^20 dependency rows. Unknown, duplicate or conflicting wire
rows reject before cache publication.

The loader retains these immutable rows in the existing SemanticBodyStore, using
its shared module-path bindings. Candidate modules and exact existing owners must
satisfy every target generation before any new module enters the cache. Application
pack selection follows these rows rather than reconstructing closure from import
spelling. CheckedCompilationGraph follows the same rows and verifies the live
canonical owner again. Borrowed loader pointers never enter the wire or runtime
contract. Version 19 is retired; no dual decoder is added.

The dependency table codec owns row validation for both writing and scanning.
Module identities must be nonempty, bounded strings without embedded NUL; context
generations are exactly 64 lowercase hexadecimal digits. Duplicate wire identities
reject. Reading stages rows locally and commits its output and shared row budget
only after the complete table validates. Reader position may advance on failure;
the enclosing unpublished pack is then discarded. Primitive integer/string readers
retain the semantic pack's existing byte bounds. Format-level truncation and
malformation tests exercise this production codec; they do not replace full pack
hydration, canonical cache collision or initialization acceptance.

Partial allocation failure destroys unpublished row owners and leaves accepted
module graphs unchanged. Metadata admission remains synchronous within the
compiler generation; concurrent runtime sessions retain their existing immutable
owned programs. These changes do not execute initialization. Initializer ordering,
exactly-once effects and failure-before-publication require explicit regression
qualification, not an inference from node deduplication.

First seal exact current-product failures and passing controls. Implement the
owning dependency representation and admission together; add direct bounded
metadata/graph controls plus maintained ordinary package regressions. Require
nominal-only private modules, aliases, re-exports, repeated/diamond references,
same-name distinct declarations and actual value calls to behave consistently.
Keep the observed source shadow/signature failures explicit if they remain.

Reproduce all original valid inputs in both builds through source, checked
provider, program and AOT. Verify nominal owners in admitted package members,
no source re-entry during replay, exact payloads, no invalid publication, and
existing stale-source/manifest/producer refusal. Requalify applicable package,
product/database, service, promotion and lifecycle populations on new identities.
No repair, B2 or G4 closure is earned by design, syntax or a successful build alone.

## Placement and quantitative disposition

This belongs in compiler semantic-package publication/admission and its checked
owner graph. It benefits backend and automation packages exposing nominal types;
agents can inspect canonical dependency rows and compare exact source/packed
behavior. Complexity must be confined to one retained dependency contract, not
another selector or cache. Expected speedup, remaining effort and delivery time
are unknown. Performance and Node comparisons remain closed until complete
replacement correctness passes.

## Provider composition attribution after phase8

The current Fast and Safe products pass all 41 dependency callable cases, but the
ordinary artifact-reference regression rejects `providerDirect-source` with
`external module changes its sealed provider generation`. The retained provider
program and semantic interface carry matching helper and dependency context
generations. Package namespace reassignment from the consumer's incomplete
resolver manifest inventory is a candidate cause, not yet a confirmed repair.

Before changing ownership, extend that existing rejection diagnostic with the
canonical module and whether context generation, provider package namespace or
local package namespace disagrees. This changes diagnostics only; all equality
checks remain mandatory. Rebuild and rerun the exact retained input with the same
ordinary provider composition. Do not add a selector, relax owner equality or
credit this diagnostic as a semantic repair. Existing products/matrices remain
phase8 evidence.

### Confirmed namespace root and selected repair boundary

The diagnostic-only producer identifies `blue/value.vj (local package namespace)`.
Its semantic context agrees with the program graph. Pack loading authenticates
the nearest `blue/vj.json` through a local resolver session, but retains only its
path/digest on the module. Typed package construction searches the consumer
resolver's manifest inventory. That inventory need not contain an imported
provider's transitive manifest; it assigns the blue module to the parent's
publication package. The final strict owner check correctly rejects the mismatch.
This is a semantic package ownership defect, not a runtime tier defect.

[Go's export-data import contract](https://pkg.go.dev/go/types#Package.Imports)
retains referenced package objects, and [Rust metadata loading](https://rustc-dev-guide.rust-lang.org/backend/libs-and-metadata.html)
retains external crate information independently of the importing source query.
For VJ, the implemented application will retain the already authenticated immutable
manifest snapshot with its semantic module metadata. Reopening manifests during
construction, merging partial pack state into a global resolver before publication,
and exempting namespace equality are rejected alternatives.

Before implementation, require these invariants:

- SemanticBodyStore shares the exact immutable manifest parsed and authenticated
  by pack admission. Its shared ownership outlives the local resolver session; no
  arena pointer or disk lookup is introduced. A forward declaration keeps the
  manifest parser outside the metadata header. The wire format stays v20.
- Source modules still use their checked resolver snapshot. Packed modules use
  their retained nearest owner, whose canonical path, digest and containment must
  match the module's authenticated witness. A proved absence remains absence; an
  incoming parent manifest cannot fill it. Missing/conflicting proof rejects.
- Candidate stores remain unpublished until the existing complete pack checks
  pass. Failed admission destroys the candidate snapshot without mutating the
  consumer resolver or accepted module graph. Compilation remains synchronous;
  no scheduler, runtime ownership, host effect, GC, cancellation or fallback
  contract changes. Existing cache collisions still compare manifest path/digest.
- Keep strict provider/module owner equality. Remove the diagnostic branch that
  compares a package to the identical package used to construct its witness.
  Canonical path plus context/local namespace diagnostics remain useful.
- Qualify the original artifact-reference command matrix in both builds, including
  transitive ownership, state and stale manifest rejection. Repeat dependency,
  initializer/re-export, diamond/invalidation, product/database and representative
  service/promotion/cancellation checks on fresh products before repair credit.

This compiler metadata change benefits composable backend/automation dependencies
and gives agents a stable owner witness. It adds one shared immutable snapshot
reference per packed module, reusing the existing manifest value; no duplicate
manifest parser, resolver or runtime is added. Speedup and final completion time
remain unknown. The source-shadow/signature failures are separate obligations.

The direct namespace unit control will use the existing real restored declaration
pack and its explicitly synthetic paired-owner precondition. It must seal from
the retained manifest after the loader's local manifest-validation session has
ended, then reject a lost snapshot, changed source bytes and changed manifest path
without sealing. Each candidate uses a scoped copied store and restores the module
pointer before the borrowed copy dies. Real aggregate pairing remains qualified
by the ordinary artifact-reference matrix, not by that unit precondition.
