# Graph-owned executable providers

Status: disjoint provider admission, exact aliases/file pairing and nearest-manifest
witnesses implemented and scoped-verified; general package acceptance remains failed.

## Confirmed defect and alternatives

The artifact-publication cohort retains six successful ordinary commands followed
by a valid application-interface consumer rejection. The checked graph carries an
authenticated executable owner path; the compiler loads only a standard artifact.
The missing boundary is executable provider admission, not source declaration
checking. The current external instance map also guesses aliases by declaration,
path and filename stem, bypassing canonical export resolution.

LLVM LTO shares one symbol-resolution authority with the linker and carries that
resolution through optimization: https://llvm.org/docs/LinkTimeOptimization.html.
Apply that principle to VJ's checked graph and export catalog. Loading another
provider through a new environment selector, interpreting synthetic declarations
as source, or matching callable spelling would preserve the defect.

## Boundaries and invariants

Enumerate the checked graph's authenticated executable owners before lowering.
Canonicalize and load each distinct provider using the current producer check.
When graph admission already identifies standard-library executable ownership,
do not independently inject an installed standard owner with competing storage.
Standard discovery remains the bootstrap only for graph sessions with an
admitted explicit static `std.*` import and no graph executable provider. It
must not override graph authority. Module display names and file basenames
confer no standard-library authority.

Providers share one export/context/overload-to-CheckedFunctionId authority and a
single deterministic physical mapping. Repeated identical provider contents may
share an owner only when both storage generation and complete linked metadata
agree. Merge disjoint providers through the existing checked storage linker,
retaining all storage/type/global/literal/capture/initializer ownership. Rebuild
relocation signature words in the merged storage type domain. Never concatenate
functions while dropping runtime data or silently pick one conflicting export.

Remove external-instance name/path/stem scans. All checked use-site aliases must
be explicitly registered by canonical export lookup before lowering. A missing
exact alias fails before effects; local source definitions remain source-owned.

## Lifetime, concurrency and failures

Loading, alias publication and linking are synchronous private compile-time
transactions. Shared immutable programs retain table generations, type graphs
and lowering owners through final publication. No runtime scheduler, root, GC,
cancellation or host-effect contract changes. No new concurrent mutation or
fallback path is introduced. Producer errors, missing files, conflicting IDs,
exports or unprovable overlapping ownership fail before main and artifact output.

Current artifacts flatten storage provenance. Different overlapping closed
artifacts cannot safely be deduplicated by functions alone: globals and
initializers lack a cross-artifact ownership proof. Preserve an explicit failure
for such inputs while implementing the required lossless ownership model; this
is an incomplete general acceptance boundary, not a supported final limitation.
Do not count refusal of valid overlaps as completion of package support.

## Migration and acceptance

Replace the single-standard-provider branch, rather than add a permanent
application adapter. Keep existing producer invalidation and canonical export
wire rules. Retain baseline binaries, inputs, positive controls and failures.
Qualify application-interface source/program/AOT, exact aliases, stale source and
manifest contexts, repeated/independent/shared providers and initialization once.
Run current Fast/Safe and representative product checks before claiming parity.
New failures remain evidence; full B2 closure requires valid shared providers and
invalidation, not merely an earlier missing-provider diagnostic disappearing.

Backend and automation benefit: deployable checked dependencies with explicit
ownership and repairable diagnostics. Placement: compiler/provider admission and
existing common linker. Complexity replaces special ownership assumptions;
quantitative performance improvement is unknown. No Node comparisons permitted.

## Retain the admitted aggregate pairing

Scoped review confirms that semantic-pack hydration checked the aggregate's
existing checksum and size but discarded those values, leaving only a path.
Provider loading must retain that admitted fingerprint and compare it with the
same acquired byte buffer that artifact SHA-256 and producer checks consume.
A second filesystem read is not a proof of the bytes being decoded. The graph
loader uses the safe copied-input path, not a mutable mapping. Different claims
for one canonical path fail before publication. This retains the existing pack
checksum domain; it does not claim collision resistance beyond that domain or
replace artifact SHA-256/producer checks. No wire compatibility adapter is added.

The file-acquisition regression retains a valid same-producer replacement with
unchanged executable/export semantics but a different encoded origin. It passes
ordinary artifact validation, fails the earlier admitted aggregate pairing, and
passes with its own renewed pairing. Hash and size mismatch controls also reject.
This demonstrates the exact-file binding boundary, not a measured wrong-output
filesystem race or exhaustive adversarial authentication acceptance.

## Manifest-only invalidation: confirmed wrong output

The v5 acquisition changes only the root manifest dependency path from blue to
red. Ordinary source prints NEW; the old disjoint semantic provider prints OLD
with exit0 and empty stderr. This is an actual stale execution failure, not an
unexecuted probe. Source bytes and executable provider pairing alone do not bind
the package-resolution configuration. A cached checked module context cannot
substitute for validating the current inputs that produced it.

Persist the owning manifest witness per semantic module: relocatable manifest
identity and SHA-256 of the admitted manifest bytes, including an explicit absent
manifest state. Use the existing package resolver's nearest-manifest owner; do
not duplicate filesystem/package search or add a runtime selector. Standard
reserved modules retain their existing manifest-independent context contract.
The publisher compares its admitted witness with a fresh observation before
writing; the loader validates the selected module's current nearest witness
before publishing any module into the cache. A new nested manifest, removal,
malformation or byte change must reject, even if module sources are unchanged.

This is a strict new semantic-pack version, without an old-layout adapter.
Retain witnesses on restored modules so republishing an interface cannot assign
old declarations a new manifest identity. Resolver sessions retain immutable
snapshots for their generation. Publication and hydration remain synchronous,
privately staged and before effects; no scheduler or runtime data model changes.
Failure publishes no interface/module cache state and does not promote source
through an explicit stale interface. Validate unchanged and refreshed providers,
manifest-only byte changes and nearest-owner creation/removal; keep shared-flat
provider overlap open independently. Numeric performance remains unknown.

The Rust compiler's incremental model explicitly tracks inputs and fingerprints
for invalidation: https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation.html.
VJ applies that principle at semantic package admission: resolver configuration
is an input witness, rather than an implicit assumption behind a cached context.

During implementation the publisher initially tried to encode each containing
ancestor manifest before completing nearest-owner selection. The retained v8
diagnostic identifies the repository ancestor rather than the fixture's closer
blue manifest. Select the deepest admitted owner first, then encode its witness;
ancestor iteration order cannot alter ownership or reject a valid nearer owner.
This is an implementation correction, not a change to the nearest-owner rule.

## Current qualification and remaining boundary

The final v9 producer passes Fast/Safe prelude/product/database/GC/scheduler/profile,
ordinary services240, separate diagnostic services240, computation nine cases/42
responses and all six real native/JIT/trace promotion cases. The v12 CLI checker
retains51 successful commands, including four provider variants across
source/program/AOT, mutable counter41/42, json/string filename controls, stale
version and dependency-path rejection, refreshed NEW in all three modes and new
nearest-owner rejection. Malformed/new nested manifests reject at the earlier
package-discovery boundary with exact diagnostics; these cases do not claim to
isolate witness hydration itself. Previous failures remain retained.

The full application-interface consumer still fails on overlapping flat storage;
the aggregate CLI gate is failed, not waived. Manifest witnesses qualify the
identified nearest-owner defect, not every workspace/registry/resolution-input,
relocation or concurrent mutation boundary. Those require broader acceptance.

Next architecture work must preserve independently owned package/storage units
through artifact encoding, including global/capture/literal/initializer domains,
canonical function/export references and generation provenance. Shared transitive
units require identical admitted ownership proof and one runtime state instance;
conflicting generations must reject. A function-only duplicate filter or selecting
one larger flat image without a data-ownership proof is not an acceptable fix.
This paragraph is a remaining design requirement, not an implemented format.
