# Authenticated dependency export binding

Status: implementation in progress; no acceptance or performance claim.

## Transitive-context counterexample

The v5 producer passes both direct wrong-owner regressions and the 20-command
alias/function-value/generic matrix. It still executes an old helper after a new
semantic package is paired with the old executable: the consumer control prints
`NEW`, while the paired execution prints `OLD`. Exact records are under
`context-probe-v5/consumer-control.*` and `consumer-context.*` in the cohort.
The unchanged exporting file's hash is insufficient. This observation prevents
closing the export-identity blocker.

Replace the file-only digest with a domain-separated checked-context digest:
canonical module origin, exact admitted source, and every canonical static edge's
specifier and target context identity. The semantic analyzer's immutable
checked_module_edges is the authority; do not resolve import text again. Include
the nearest admitted nonstandard package manifest snapshot. Reserved standard
and intrinsic roots retain their existing producer-owned namespace contract.
Packed interfaces retain the complete digest; local recursive computation treats
it as an immutable dependency leaf. Reject missing checked owners and cycles
under the currently admitted acyclic module contract. A future cyclic-module
design needs an explicit SCC identity, not an arbitrary recursion cutoff.

The context probe must reject the mismatched pair, then execute `NEW` after
rebuilding the executable and interface together. Source-only and artifact
checks remain independent. All earlier direct-owner and lifecycle checks still
apply; no package-wide acceptance follows from a single-file hash.

The expanded function-value check also fails on the retained baseline:
`let operation: func(string) -> string = text.trim` records the compile-time
module namespace as a runtime operand without a semantic value fact. Namespace
lookup must publish the canonical member binding and no receiver operand;
record/array receivers still require checked operands. Executable lowering must
resolve that checked function binding before demanding record operand topology.
No AST recovery, synthetic namespace value, receiver effect or alternate evaluator
is permitted. Source and artifact function-value regression checks are required.

## Observed failure and attribution

The retained b963f504 producer accepts a semantic/executable pair whose
`std.string.trim` resolves to an unrelated bare `trim`. A second acquisition
uses a foreign module named `string` and returns `SAME_NAME_FOREIGN` through
the exact display-name lookup. Expected output is `BLUE` in both cases.
Raw commands, packages and outputs are in
`../plan/evidence/dependency-binding-20261017T173624Z/`.
This is a binding correctness defect, not measured runtime overhead. No new
Node comparison is authorized by these experiments.

## Comparison and decision

The [Go specification](https://go.dev/ref/spec#Qualified_identifiers) resolves a
qualified identifier through its imported package. The
[Rust path model](https://doc.rust-lang.org/reference/paths.html) scopes canonical
paths to crates; spelling alone is not a global identity. VJ adopts explicit
module provenance and a checked function identity rather than searching display
names. Deleting only the plain-name fallback is rejected by the second observed
failure. A fallback to source for an authenticated but mismatched owner would
hide the defect and is rejected.

## Boundary and invariants

The loader computes a length-delimited SHA256 module-context identity. Standard
modules use the reserved standard root plus relative path; other modules retain
their canonical admitted location. Source bytes and canonical checked static dependency contexts participate. This is a compiler
generation identity, not a signature against a malicious artifact producer.
The existing producer and package envelope checks remain required. Canonical
nonstandard locations preserve the current checked-closure location contract;
this change does not claim general application-package relocation.

The immutable linked metadata records module-context identity, declaration link
name, overload ordinal and exact CheckedFunctionId. Source publication obtains
the record from the canonical declaration owner, never from a display-name
stem. Imported aliases query their canonical definition owner's source identity
and declaration link name. A missing or ambiguous export cannot execute.
Generated lambdas/initializers and generic instances are not ordinary exported
declarations; generic source instantiation retains its existing checked owner.

Linking preserves export targets while relocating physical table slots.
Serialization authenticates this catalog with the rest of linked metadata and
rejects duplicate keys, unknown targets, oversized fields and truncated rows.
All five tiers consume the same admitted linked owner; no tier-specific lookup
or host-effect behavior is added.

## Lifetimes, concurrency and failure

The semantic package also retains an independent own-source SHA256 so republishing
an already admitted interface can verify file freshness without reconstructing or
reopening a different dependency context. Its writer checks stable before/after
size and write-time plus own-source SHA equality.

The compiler reads source-owned snapshot bytes when available; interface-only
owners reuse the source identity serialized with the admitted interface. They
never reopen a live file to assign an identity after interface admission. Per-compilation module digest caching
avoids repeated reads per function. The published export catalog owns strings
and function IDs, with no AST, loader or symbol pointers. It is immutable after
publication and shared by runtime generations. Construction failure discards the
unpublished owner. No scheduler/GC/cancellation operation is introduced.
Missing files or identities reject compilation before execution. A package
update must rebuild metadata; an obsolete format is rejected without adapters.

## Migration and acceptance

Advance semantic-pack, linked metadata and artifact revisions, rebuild installed dependencies
using the exact producer, and retain old artifacts as historical evidence.
Required checks: both wrong-output cases reject before effects; valid std exports,
aliases and function values execute identically from source and checked artifacts;
same-basename packages cannot substitute for standard modules; catalog
round-trip preserves identities and rejects malformed ownership; Fast/Safe product
checks and representative applications pass. Package invalidation and tier/lifecycle
qualification remain separate requirements. Backend/automation code benefits from
deterministic dependency behavior; agent repair gets an explicit missing-owner
diagnostic. This belongs in compiler/package admission, with one bounded catalog
and no added user-facing configuration.

## Cross-package artifact acquisition follow-up

The retained `manifest-probe-v6b/` fixture runs as ordinary source and returns
OLD on both v6 and the preceding baseline producer. Building its checked package
fails on both with `function value has no exact authenticated package reference`.
Earlier malformed-manifest and alias-name setup failures remain retained and do
not count as product failures. Manifest-only invalidation is not yet observed:
artifact production must work before that experiment can test its intended gate.

The source inspection identifies a candidate ownership gap. The CLI artifact
writer calls `CheckedSourceProgram::materialize_all_bodies_for_artifact` before
component freezing for a standalone source generation. That source helper
publishes bodies without reference rows, whereas ordinary component demand
materialization binds and publishes logical caller/target reference rows. The
artifact encoder already requests complete component materialization. The next
change must verify this attribution and route package production through the
common checked body-publication contract. Do not weaken cross-package function
reference admission or introduce a package-only reference bypass. AOT must
optimize complete canonical bodies and preserve export identity as well as
relocations. Define publication/lifetime/failure checks before implementation.
