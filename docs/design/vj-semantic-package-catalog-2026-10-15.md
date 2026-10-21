# Manifest-owned semantic package catalog

Status: semantic catalog and input identity implemented; scoped gate passed,
2026-10-15. Physical runtime package integration remains unimplemented.

## Confirmed boundary and design comparison

PackageTypedProduct currently hashes all module paths/bodies together with an ad
hoc four-lane byte hash. Manifest identity is absent. Runtime publication consumes
that aggregate as one application package. Three manifests do not create three
runtime package owners. Reusing directory/module stems or relabeling the aggregate
would keep the wrong owner. Establish one immutable package catalog inside the
already checked product, then integrate it with function/generation publication.
Do not clone AST/type universes or introduce another resolver or tier selector.

Cargo distinguishes package name/version/source identity from dependency metadata:
https://doc.rust-lang.org/cargo/reference/pkgid-spec.html
LLVM modules may share a context; explicit entity ownership is distinct from type
context isolation:
https://llvm.org/docs/ProgrammersManual.html#achieving-isolation-with-llvmcontext
VJ retains one checked type universe and records package membership explicitly.
Research is not implemented acceptance until the catalog and its checks pass.

## Invariants and migration

A sealed product has one sorted catalog of local source packages. Each body-complete
local module belongs to exactly one catalog entry: the nearest named manifest in the
same admitted resolver snapshot. Workspace-only manifests grant no package name.
An explicit standalone source graph has an entry-anchored identity; authenticated
external modules keep their existing executable owner and are not guessed from paths.
Package records own name/version/location/manifest input identity and module indices;
module records point back to a package index. No second semantic/source owner is built.

SHA256 replaces the ad hoc hash. An input closure digest covers deterministically
ordered module bodies/interfaces, admitted manifest bytes and canonical paths, and
sorted resolver edges. Checked package generation identity binds that closure to each
package location/name/version and local membership. This conservatively invalidates
all local generations when any dependency input changes, including cycles. Independent
SCC/interface invalidation is a later cost optimization, not an assumed guarantee.
Publish a complete staged catalog/indices/digests only after validation; failed input
admission exposes no partial catalog. Input bytes must remain stable in the compilation
generation; concurrent external mutation is not sanctioned. Catalog lifetime is the
existing checked product lifetime. Runtime GC/value/scheduler contracts do not change.

Compiler diagnostics may report actual catalog count and digests on existing trace.
They are not runtime package ownership or performance evidence. The existing runtime
aggregate will consume the stronger input identity temporarily while physical function
owner publication migrates; do not call that partition integration complete. Remove
the raw-path recovery after failed entry discovery at its owning boundary.

## Acceptance and scope

Baseline manifest-only version change leaves the current aggregate identity unchanged.
After replacement, current ordinary source/artifact/AOT still validate the distinct
same-shaped package function values. Source trace must show three semantic packages
with exact local module counts; manifest-only version change changes generation and
closure identity. Repeated identical inputs reproduce digests. Standalone and external
owner paths remain valid. Fresh v4 invalidation, compiler/product owner and product
Fast/Safe gates pass. Add current-source review before claiming scoped completion.
Runtime manifest-owned function IDs, globals/initializers, package-local symbol binding,
portable GC/cancellation/effects and all independent performance gates remain open.

## Verified implementation and remaining owner

Evidence: docs/plan/evidence/semantic-package-catalog-20261014T232205Z/.
The baseline blue1.0.0/2.0.0 artifacts are byte-identical (478046 bytes), confirming
manifest identity was absent from the encoded checked generation. Current catalog
retains immutable admitted manifest snapshots and deterministically sorted module
membership, with a back-link in each local module. Tagged, length-delimited SHA256
replaces the ad hoc four-lane hash. The direct vendored crypto_hash_sha256 C ABI
uses the already mandatory product library; unavailable legacy global crypto
wrappers and include-path attempts were not retained. Cross-platform linkage and
allocation-failure acceptance remain unverified.

Current ordinary source traces identify exactly app/blue/red with one module each;
a private helper gives blue two members without another owner. Identical inputs
reproduce identities, while a manifest-only version change changes all conservative
local generation identities, the closure digest and checked artifact bytes.
Standalone source remains explicitly entry-anchored. Authenticated external modules
remain excluded from local membership; broader external sentinel tests are pending.
Product publication now requires a sealed package session and real entry membership;
it cannot synthesize an owner from a raw source path. Failed entry discovery is
terminal. Current source/artifact/AOT, capture/reference, compiler/product owner,
fresh v4 identity oracle and product Fast/Safe checks pass. Reviews have no scoped
blockers; clang-tidy/cppcheck are unavailable. No performance claim follows.

The runtime still publishes a local aggregate package keyed by the stronger closure
digest. This is not three physical owners or completed package-local function IDs.
Next integrate exact defining-module package membership into the canonical function
catalog and shared package views, including globals/initializers and materialization,
then retire the aggregate app-unit and std name-guessing boundary. Do not clone
complete checked tables merely to label multiple packages. Full language, lifecycle,
HTTP workloads and every independent metric/Node ratio remain unproven or unknown.
